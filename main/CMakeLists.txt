idf_component_register(
    SRCS "PrecisionDrive.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "dashboard.html"
    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_ledc
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        esp_http_server
        esp_timer
        freertos
)
