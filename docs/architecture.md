# System Architecture

## Functional overview

PrecisionDrive has four functional layers:

1. **Operator interface:** a phone or laptop browser connects to the ESP32 SoftAP.
2. **Communication and command handling:** the ESP-IDF HTTP server serves the embedded dashboard and processes JSON/status and command requests.
3. **Embedded control:** a FreeRTOS task updates the motor output, estimates speed from encoder counts, and runs the PI algorithm when Closed-Loop mode is selected.
4. **Power and feedback:** the BTS7960/IBT-2 drives the GA25-370 motor; Encoder A returns pulses to GPIO32.

## Architecture diagram

```mermaid
flowchart TB
    subgraph UI[Operator interface]
      Phone[Phone / laptop browser]
      Page[Embedded dashboard HTML / JavaScript]
      Phone --> Page
    end
    subgraph ESP[ESP32-WROOM-32]
      AP[Wi-Fi SoftAP]
      HTTP[ESP-IDF HTTP server]
      State[Command and configuration state]
      Task[FreeRTOS control task - nominal 50 ms]
      Est[RPM estimation and filtering]
      PI[PI controller with conditional integration]
      PWM[LEDC PWM - 20 kHz / 10-bit]
      Page -->|HTTP requests| AP
      AP --> HTTP --> State --> Task
      Task --> Est
      Est --> PI
      PI --> Task
      Task --> PWM
    end
    PWM --> Driver[BTS7960 / IBT-2]
    Driver --> Motor[GA25-370 geared DC motor]
    Motor --> Encoder[Encoder A output]
    Encoder -->|GPIO32 rising edge interrupt - x1| Est
```

The diagram is a functional view. It is not a wiring schematic and does not establish the exact electrical pinout of the motor encoder.

## Firmware execution

- `app_main()` initializes NVS, motor GPIO / LEDC, encoder input, the control task, Wi-Fi SoftAP, and HTTP server.
- The motor is initialized in the stopped state.
- `controller_task()` is created with a 4096-byte stack, priority 8, and pinned to core 1.
- The task delays for a nominal 50 ms, then measures actual elapsed time using `esp_timer_get_time()`.
- The task snapshots the encoder pulse counter, estimates RPM when CPR is positive, checks fault conditions, computes the next PWM command, and updates the motor outputs.
- The control task is the only code path documented as writing the LEDC motor output.

## HTTP endpoints

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/` | Serve the embedded dashboard HTML |
| GET | `/api/status` | Return controller state and telemetry as JSON |
| POST | `/api/action?name=start` | Request motor start if the current state permits it |
| POST | `/api/action?name=stop` | Request software stop |
| POST | `/api/action?name=ping` | Refresh the dashboard heartbeat timestamp |
| POST | `/api/action?name=clear` | Clear a latched software fault while stopped |
| POST | `/api/action?name=zero` | Zero the accumulated count while stopped |
| POST | `/api/config?...` | Update mode, setpoint, PWM, CPR, Kp, and Ki while stopped |

The `/api/status` response includes `running`, `mode`, `fault`, `fault_code`, `target_rpm`, `open_pwm`, `rpm`, `raw_rpm`, `applied_pwm`, `cpr`, `kp`, `ki`, `delta`, and `counts`.

The browser dashboard polls status every 500 ms and sends a heartbeat ping every 400 ms while it believes the motor is running. The current page uses the response for connection and fault indications; it does not render RPM telemetry, charts, or CSV export.

## Communication-loss behavior

- The SoftAP accepts one client.
- When the AP client disconnects, the Wi-Fi event handler clears the running state.
- If heartbeat messages stop while running, the control task records `dashboard_heartbeat_lost` after the configured 1.5-second timeout.
- Reconnection does not automatically restart the motor.

These are software behaviors. They do not provide a safety-rated emergency stop or physical power isolation.
