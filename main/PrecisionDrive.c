/*
 * PrecisionDrive v1.0 — ESP32 classic / ESP-IDF 6.1
 * Educational laboratory prototype. Forward-only speed control.
 * Hardware bench validation, motor/encoder wire identification, CPR calibration,
 * external enable pull-downs and physical fused power disconnect are REQUIRED.
 * Remote/software STOP is not an emergency stop.
 *
 * GPIO mapping:
 * RPWM=25, LPWM=26, R_EN=27, L_EN=14, Encoder A=32.
 * Encoder feedback: GPIO interrupt on A rising edges only (x1), forward-only.
 * Direction detection and x4 quadrature decoding are intentionally disabled.
 * GPIO ISR counting is used as an alternate diagnostic path instead of PCNT.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/portmacro.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "esp_http_server.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_attr.h"
#include "esp_intr_alloc.h"

#define AP_SSID      "PrecisionDrive"
/* Set a unique WPA2 password before flashing. Must be >=8 characters. */
#define AP_PASSWORD  "REPLACE_WITH_YOUR_OWN_PASSWORD"

#define GPIO_RPWM    GPIO_NUM_25
#define GPIO_LPWM    GPIO_NUM_26
#define GPIO_REN     GPIO_NUM_27
#define GPIO_LEN     GPIO_NUM_14
#define GPIO_ENC_A   GPIO_NUM_32
#define GPIO_ENC_B   GPIO_NUM_33

#define CTRL_PERIOD_MS         50
#define PWM_FREQ_HZ           20000
#define PWM_FULL_SCALE       1023
#define PWM_MAX_PCT            85.0f
#define MAX_TARGET_RPM        400.0f  /* UI limit, NOT motor specification */
#define HEARTBEAT_TIMEOUT_US  1500000LL
#define NO_PULSE_TIMEOUT_US   2500000LL

static const char *TAG = "PrecisionDrive";
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
/* ISR increments this counter; the 50 ms control task snapshots and clears it. */
static portMUX_TYPE s_encoder_lock = portMUX_INITIALIZER_UNLOCKED;
static uint32_t s_encoder_pending_counts;

/* No motor motion at boot. CPR intentionally starts at zero. */
typedef struct {
    bool running;
    bool closed_loop;
    bool fault;
    float target_rpm;
    float open_pwm_pct;
    float counts_per_rev;      /* x1 A rising-edge counts per OUTPUT shaft rev */
    float kp;                  /* PWM COUNTS / RPM */
    float ki;                  /* PWM COUNTS / (RPM * second) */
    float integrator;          /* contribution in PWM counts */
    float rpm_raw;
    float rpm_filtered;
    float applied_pwm_pct;
    int32_t last_delta;
    int64_t total_counts;
    int64_t heartbeat_us;
    int64_t last_pulse_us;
    char fault_code[48];
} controller_t;

static controller_t s = {
    .running=false, .closed_loop=false, .fault=false,
    .target_rpm=100.0f, .open_pwm_pct=35.0f,
    .counts_per_rev=0.0f, .kp=2.5f, .ki=1.0f,
    .fault_code="none"
};

extern const unsigned char dashboard_html_start[] asm("_binary_dashboard_html_start");

static float clampf_local(float x, float low, float high) {
    return fminf(high, fmaxf(low, x));
}

/* ONLY the 50ms controller task accesses motor LEDC output. */
static void write_pwm_counts(uint32_t counts) {
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1));
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, counts));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
}
static void write_motor(uint32_t counts) {
    if (counts == 0) {
        gpio_set_level(GPIO_REN, 0);
        gpio_set_level(GPIO_LEN, 0);
        write_pwm_counts(0);
    } else {
        write_pwm_counts(counts);
        gpio_set_level(GPIO_REN, 1);
        gpio_set_level(GPIO_LEN, 1);
    }
}

static void init_motor(void) {
    /* EXTERNAL pulldowns on R_EN and L_EN mandatory during ESP32 reset. */
    gpio_config_t en = {
        .pin_bit_mask=(1ULL<<GPIO_REN)|(1ULL<<GPIO_LEN),
        .mode=GPIO_MODE_OUTPUT,
        .pull_up_en=GPIO_PULLUP_DISABLE,
        .pull_down_en=GPIO_PULLDOWN_ENABLE,
        .intr_type=GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&en));
    gpio_set_level(GPIO_REN, 0);
    gpio_set_level(GPIO_LEN, 0);
    ledc_timer_config_t timer = {
        .speed_mode=LEDC_LOW_SPEED_MODE, .timer_num=LEDC_TIMER_0,
        .duty_resolution=LEDC_TIMER_10_BIT, .freq_hz=PWM_FREQ_HZ,
        .clk_cfg=LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ledc_channel_config_t a = {
        .gpio_num=GPIO_RPWM, .speed_mode=LEDC_LOW_SPEED_MODE,
        .channel=LEDC_CHANNEL_0, .intr_type=LEDC_INTR_DISABLE,
        .timer_sel=LEDC_TIMER_0, .duty=0, .hpoint=0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&a));
    ledc_channel_config_t b = a;
    b.gpio_num=GPIO_LPWM;
    b.channel=LEDC_CHANNEL_1;
    ESP_ERROR_CHECK(ledc_channel_config(&b));
    write_motor(0);
}

/*
 * GPIO ISR: count only rising edges on Encoder A (x1).
 * Keep the ISR short: no logging, allocation, floating-point math, or network calls.
 */
static void IRAM_ATTR encoder_a_isr(void *arg) {
    (void)arg;
    portENTER_CRITICAL_ISR(&s_encoder_lock);
    s_encoder_pending_counts++;
    portEXIT_CRITICAL_ISR(&s_encoder_lock);
}

static void init_encoder(void) {
    /*
     * Alternate feedback acquisition path for diagnosis:
     * GPIO32 input + rising-edge interrupt. Channel B is not used.
     *
     * IMPORTANT: Encoder A must be electrically safe for ESP32 GPIO:
     * never apply more than 3.3 V to this pin. Confirm sensor supply/output
     * type and common ground before connecting or powering the motor.
     */
    gpio_config_t enc = {
        .pin_bit_mask = (1ULL << GPIO_ENC_A),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE
    };
    ESP_ERROR_CHECK(gpio_config(&enc));

    esp_err_t isr_service_err = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    if (isr_service_err != ESP_OK && isr_service_err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(isr_service_err);
    }
    ESP_ERROR_CHECK(gpio_isr_handler_add(GPIO_ENC_A, encoder_a_isr, NULL));
    ESP_ERROR_CHECK(gpio_intr_enable(GPIO_ENC_A));

    portENTER_CRITICAL(&s_encoder_lock);
    s_encoder_pending_counts = 0;
    portEXIT_CRITICAL(&s_encoder_lock);
}

static void controller_task(void *arg) {
    (void)arg;
    int64_t prev_us = esp_timer_get_time();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(CTRL_PERIOD_MS));
        const int64_t now_us=esp_timer_get_time();
        const float dt=(now_us-prev_us)*0.000001f;
        prev_us=now_us;

        uint32_t encoder_delta = 0;
        portENTER_CRITICAL(&s_encoder_lock);
        encoder_delta = s_encoder_pending_counts;
        s_encoder_pending_counts = 0;
        portEXIT_CRITICAL(&s_encoder_lock);
        int delta = (int)encoder_delta;

        uint32_t next_counts=0;
        bool fault_report=false;
        portENTER_CRITICAL(&s_lock);
        s.last_delta=delta;
        s.total_counts+=delta;
        if (delta != 0) s.last_pulse_us=now_us;
        if (dt > 0.001f && dt < 1.0f && s.counts_per_rev > 0.0f) {
            s.rpm_raw=((float)delta / s.counts_per_rev) * (60.0f/dt);
            s.rpm_filtered=0.70f*s.rpm_filtered+0.30f*fabsf(s.rpm_raw);
        } else {
            s.rpm_raw=0.0f;
            s.rpm_filtered=0.0f;
        }

        if (s.running && (now_us-s.heartbeat_us > HEARTBEAT_TIMEOUT_US)) {
            s.running=false;
            strcpy(s.fault_code,"dashboard_heartbeat_lost");
            s.fault=true;
            fault_report=true;
        }
        if (s.running && s.closed_loop && s.counts_per_rev > 0.0f &&
            s.target_rpm >= 30.0f &&
            now_us-s.last_pulse_us > NO_PULSE_TIMEOUT_US) {
            s.running=false;
            s.fault=true;
            strcpy(s.fault_code,"no_encoder_pulses_or_stall");
            fault_report=true;
        }
        if (s.running && !s.fault) {
            float pwm_percent=s.open_pwm_pct;
            if (s.closed_loop) {
                /* PI with conditional integration and anti-windup; starting gains only. */
                const float error=s.target_rpm-s.rpm_filtered;
                const float candidate_i=clampf_local(s.integrator+s.ki*error*dt,
                                                      0.0f, PWM_FULL_SCALE*PWM_MAX_PCT/100.0f);
                const float provisional=s.kp*error+candidate_i;
                if ((provisional>=0 && provisional<=PWM_FULL_SCALE*PWM_MAX_PCT/100.0f) ||
                    (provisional>PWM_FULL_SCALE*PWM_MAX_PCT/100.0f && error<0) ||
                    (provisional<0 && error>0)) {
                    s.integrator=candidate_i;
                }
                pwm_percent=(s.kp*error+s.integrator)*100.0f/PWM_FULL_SCALE;
            }
            pwm_percent=clampf_local(pwm_percent, 0.0f, PWM_MAX_PCT);
            s.applied_pwm_pct=pwm_percent;
            next_counts=(uint32_t)lroundf(pwm_percent*PWM_FULL_SCALE/100.0f);
        } else {
            s.integrator=0;
            s.applied_pwm_pct=0;
        }
        portEXIT_CRITICAL(&s_lock);

        write_motor(next_counts);
        if (fault_report) ESP_LOGW(TAG,"Motor stopped due to safety fault. Check dashboard.");
    }
}

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg; (void)base; (void)data;
    if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        portENTER_CRITICAL(&s_lock);
        /* Losing the ONLY client stops motor. Reconnection never auto-restarts. */
        s.running=false;
        portEXIT_CRITICAL(&s_lock);
        ESP_LOGW(TAG, "Phone disconnected; motor stop requested");
    }
}
static void init_wifi(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT, WIFI_EVENT_AP_STADISCONNECTED, wifi_event, NULL));
    wifi_config_t ap={0};
    snprintf((char *)ap.ap.ssid,sizeof(ap.ap.ssid),"%s",AP_SSID);
    snprintf((char *)ap.ap.password,sizeof(ap.ap.password),"%s",AP_PASSWORD);
    ap.ap.ssid_len=strlen(AP_SSID);
    ap.ap.channel=1;
    ap.ap.max_connection=1;
    ap.ap.authmode=WIFI_AUTH_WPA2_PSK;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG,"Connect to Wi-Fi '%s', then open http://192.168.4.1",AP_SSID);
}

static esp_err_t send_json(httpd_req_t *req, const char *body) {
    httpd_resp_set_type(req,"application/json; charset=utf-8");
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    return httpd_resp_sendstr(req,body);
}
static esp_err_t bad(httpd_req_t *req, const char *reason) {
    httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,reason);
    return ESP_FAIL;
}
static bool get_param(const char *query, const char *key, char *out, size_t size) {
    return httpd_query_key_value(query,key,out,size)==ESP_OK;
}
static bool parse_float(const char *text, float *out, float low, float high) {
    char *end=NULL;
    errno=0;
    float x=strtof(text,&end);
    if (text==end || !end || *end!='\0' || errno==ERANGE || !isfinite(x) || x<low || x>high)
        return false;
    *out=x;
    return true;
}
static esp_err_t read_query(httpd_req_t *req, char *buf, size_t cap) {
    if (httpd_req_get_url_query_len(req)>=cap) return ESP_ERR_INVALID_SIZE;
    return httpd_req_get_url_query_str(req,buf,cap);
}
static esp_err_t home_handler(httpd_req_t *req) {
    httpd_resp_set_type(req,"text/html; charset=utf-8");
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    return httpd_resp_sendstr(req,(const char *)dashboard_html_start);
}
static esp_err_t status_handler(httpd_req_t *req) {
    controller_t p;
    portENTER_CRITICAL(&s_lock);
    p=s;
    portEXIT_CRITICAL(&s_lock);
    char out[640];
    snprintf(out,sizeof(out),
      "{\"running\":%s,\"mode\":\"%s\",\"fault\":%s,\"fault_code\":\"%s\","
      "\"target_rpm\":%.2f,\"open_pwm\":%.2f,\"rpm\":%.2f,\"raw_rpm\":%.2f,"
      "\"applied_pwm\":%.2f,\"cpr\":%.3f,\"kp\":%.3f,\"ki\":%.3f,"
      "\"delta\":%ld,\"counts\":%lld}",
      p.running?"true":"false",p.closed_loop?"pi":"open",p.fault?"true":"false",
      p.fault_code,p.target_rpm,p.open_pwm_pct,p.rpm_filtered,p.rpm_raw,
      p.applied_pwm_pct,p.counts_per_rev,p.kp,p.ki,(long)p.last_delta,
      (long long)p.total_counts);
    return send_json(req,out);
}
static esp_err_t action_handler(httpd_req_t *req) {
    char query[120],action[24];
    if (read_query(req,query,sizeof(query))!=ESP_OK ||
        !get_param(query,"name",action,sizeof(action))) return bad(req,"Missing action");
    bool accepted=true;
    int64_t now=esp_timer_get_time();
    portENTER_CRITICAL(&s_lock);
    if (!strcmp(action,"start")) {
        if (s.fault || (s.closed_loop && s.counts_per_rev<=0) ||
            (s.closed_loop && s.target_rpm<=0) ||
            (!s.closed_loop && s.open_pwm_pct<=0)) {
            accepted=false;
        } else {
            s.running=true;
            s.integrator=0;
            s.last_pulse_us=now;
            s.heartbeat_us=now;
        }
    } else if (!strcmp(action,"stop")) {
        s.running=false;
    } else if (!strcmp(action,"ping")) {
        s.heartbeat_us=now;
    } else if (!strcmp(action,"zero")) {
        if (s.running) accepted=false;
        else s.total_counts=0;
    } else if (!strcmp(action,"clear")) {
        if (s.running) accepted=false;
        else {
            s.fault=false;
            strcpy(s.fault_code,"none");
        }
    } else accepted=false;
    portEXIT_CRITICAL(&s_lock);
    if (!accepted) return bad(req,"Command rejected. Stop, clear fault, set CPR/setpoint first.");
    return send_json(req,"{\"ok\":true}");
}
static esp_err_t config_handler(httpd_req_t *req) {
    char query[240],mode[16],set_str[24],pwm_str[24],cpr_str[24],kp_str[24],ki_str[24];
    if (read_query(req,query,sizeof(query))!=ESP_OK ||
        !get_param(query,"mode",mode,sizeof(mode)) ||
        !get_param(query,"set",set_str,sizeof(set_str)) ||
        !get_param(query,"pwm",pwm_str,sizeof(pwm_str)) ||
        !get_param(query,"cpr",cpr_str,sizeof(cpr_str)) ||
        !get_param(query,"kp",kp_str,sizeof(kp_str)) ||
        !get_param(query,"ki",ki_str,sizeof(ki_str))) return bad(req,"Missing configuration");
    if (strcmp(mode,"open") && strcmp(mode,"pi")) return bad(req,"Invalid mode");
    float set,pwm,cpr,kp,ki;
    if (!parse_float(set_str,&set,0,MAX_TARGET_RPM) ||
        !parse_float(pwm_str,&pwm,0,PWM_MAX_PCT) ||
        !parse_float(cpr_str,&cpr,0,500000) ||
        !parse_float(kp_str,&kp,0,20) ||
        !parse_float(ki_str,&ki,0,20)) return bad(req,"Invalid parameter range");
    bool accepted=true;
    portENTER_CRITICAL(&s_lock);
    if (s.running) accepted=false;
    else {
        s.closed_loop=!strcmp(mode,"pi");
        s.target_rpm=set;
        s.open_pwm_pct=pwm;
        s.counts_per_rev=cpr;
        s.kp=kp;
        s.ki=ki;
        s.integrator=0;
        s.rpm_filtered=0;
    }
    portEXIT_CRITICAL(&s_lock);
    if (!accepted) return bad(req,"Press STOP before changing settings");
    return send_json(req,"{\"ok\":true}");
}
static void init_http(void) {
    httpd_handle_t server=NULL;
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
    cfg.stack_size=6144;
    ESP_ERROR_CHECK(httpd_start(&server,&cfg));
    const httpd_uri_t endpoints[]={
        {.uri="/",.method=HTTP_GET,.handler=home_handler},
        {.uri="/api/status",.method=HTTP_GET,.handler=status_handler},
        {.uri="/api/action",.method=HTTP_POST,.handler=action_handler},
        {.uri="/api/config",.method=HTTP_POST,.handler=config_handler}
    };
    for (unsigned i=0;i<sizeof(endpoints)/sizeof(endpoints[0]);i++)
        ESP_ERROR_CHECK(httpd_register_uri_handler(server,&endpoints[i]));
}
void app_main(void) {
    ESP_LOGW(TAG,"Prototype only: verify encoder pinout, fused disconnect, external EN pulldowns.");
    esp_err_t err=nvs_flash_init();
    if (err==ESP_ERR_NVS_NO_FREE_PAGES || err==ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err=nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    init_motor();
    init_encoder();
    BaseType_t created=xTaskCreatePinnedToCore(controller_task,"pd_control",4096,NULL,8,NULL,1);
    configASSERT(created==pdPASS);
    init_wifi();
    init_http();
    ESP_LOGI(TAG,"Dashboard active. Motor OFF. Encoder A GPIO ISR x1. CPR=0: closed loop is LOCKED until calibration.");
}
