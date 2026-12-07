# PrecisionDrive — ESP32 DC Motor Speed Control with Encoder Feedback

## Project Documents

- [Corrected Project Report (PDF)](docs/PrecisionDrive_Project_Report.pdf)
- [Corrected Project Presentation (PPTX)](docs/PrecisionDrive_Presentation.pptx)

The report and presentation describe the supplied firmware's actual Encoder A rising-edge GPIO interrupt path (x1). They do not claim PCNT or x4 quadrature decoding. The numeric calibrated CPR value is not included because it was not retained in the project record.


PrecisionDrive is an educational mechatronics prototype that controls a geared DC motor using an ESP32, a BTS7960/IBT-2 motor-driver module, and encoder feedback. The firmware provides fixed-PWM Open-Loop operation and a Closed-Loop PI speed-control mode. A local Wi-Fi access point hosts a browser-based dashboard for configuration and motor commands.

> **Implementation note:** The supplied final firmware counts **rising edges on Encoder Channel A using a GPIO interrupt (x1)**. It does **not** use PCNT or x4 quadrature decoding. Channel B is not consumed by this firmware. The documentation in this repository reflects the source code included here.

## At a glance

| Item | Current implementation |
|---|---|
| MCU | ESP32-WROOM-32 / classic ESP32 target |
| Framework | ESP-IDF **v6.1.0** (identified from the archived build metadata) |
| Language | C |
| RTOS | FreeRTOS |
| Motor driver | BTS7960 / IBT-2 |
| Actuator | GA25-370 geared DC motor with encoder |
| Speed feedback | Encoder A rising-edge GPIO interrupt, x1 |
| Motor PWM | LEDC, 20 kHz, 10-bit resolution |
| Control modes | Open-Loop fixed PWM; Closed-Loop PI |
| Network interface | ESP32 Wi-Fi SoftAP + HTTP server |
| Dashboard | Embedded HTML/CSS/JavaScript page |
| Direction | Forward-only |

## Key features

- Open-Loop motor operation using a configurable fixed PWM command.
- Closed-Loop speed control using a PI controller and encoder-derived RPM feedback.
- Conditional integration to limit integral windup when the PWM command saturates.
- A dedicated FreeRTOS control task with a nominal 50 ms delay between iterations.
- LEDC PWM generation at 20 kHz with 10-bit resolution and an 85% software duty limit.
- Local Wi-Fi access point and ESP-IDF HTTP server.
- Browser controls for mode selection, target RPM, fixed PWM, Kp, Ki, CPR, START, STOP, and fault clearing.
- Software stop behavior on dashboard heartbeat loss and on Wi-Fi client disconnection.

## System architecture

```mermaid
flowchart LR
    U[Phone / Browser] -->|Wi-Fi SoftAP + HTTP| W[ESP32 HTTP Server]
    W --> C[Command and Configuration State]
    C --> T[FreeRTOS Control Task]
    T -->|LEDC: 20 kHz, 10-bit| D[BTS7960 / IBT-2]
    D --> M[GA25-370 DC Gearmotor]
    M --> E[Encoder Channel A]
    E -->|Rising-edge GPIO interrupt, x1| R[RPM Estimation]
    R -->|Feedback in PI mode| T
    C -->|Fixed PWM in Open-Loop mode| T
```

This is a functional architecture diagram, not a wiring schematic. See [`docs/architecture.md`](docs/architecture.md) and [`docs/hardware.md`](docs/hardware.md).

## Hardware

The project materials identify the following main components:

- ESP32-WROOM-32 development board.
- BTS7960 / IBT-2 motor-driver module.
- GA25-370 geared DC motor with encoder.
- DC motor power supply.
- Phone or laptop browser connected to the ESP32 access point.

The motor label shown in the project report is marked **12 V / 280 RPM**. This is a nameplate marking, not an independently measured speed result. Exact motor current, supply behavior under load, and encoder electrical specifications are not documented as measured values.

### Firmware signal mapping

| Signal | ESP32 GPIO | Destination / function |
|---|---:|---|
| RPWM | GPIO25 | BTS7960 RPWM; active forward PWM output |
| LPWM | GPIO26 | BTS7960 LPWM; held at zero in this forward-only firmware |
| R_EN | GPIO27 | BTS7960 right enable |
| L_EN | GPIO14 | BTS7960 left enable |
| Encoder A | GPIO32 | Rising-edge interrupt input used for x1 counts |
| Encoder B | GPIO33 | Defined in source, but not configured or used by the final x1 firmware |

**Electrical requirement:** Encoder signals connected to ESP32 GPIO must remain within the ESP32 input-voltage limits. Verify the exact encoder supply and output levels before wiring. The firmware source enables an internal pull-up on Encoder A and internal pull-downs on the motor-enable GPIOs. Its comments also call for external pull-down resistors on R_EN and L_EN; their physical installation has not been confirmed in the project record.

See [`docs/hardware.md`](docs/hardware.md) for the wiring notes and limitations.

## Firmware and control

### Encoder and RPM estimation

The ISR increments a counter on each rising edge of Encoder A. The control task snapshots and clears this count approximately every 50 ms. The configured CPR value means **Encoder A rising-edge counts per complete output-shaft revolution (x1)**.

\[
RPM = \frac{\Delta Counts}{CPR_{x1}} \times \frac{60}{\Delta t}
\]

The actual elapsed time is measured in firmware. The raw RPM estimate is filtered using a first-order update:

\[
RPM_f[k] = 0.70\,RPM_f[k-1] + 0.30\,|RPM_{raw}[k]|
\]

The firmware starts with CPR = 0 and rejects Closed-Loop START until a positive CPR is configured. The numeric calibrated CPR value used by the team was not supplied as a recorded value, so it is intentionally not published here.

### PI controller

The controller calculates speed error from the target RPM and filtered measured RPM. It applies proportional and integral terms, conditional integration, and output saturation. The PWM command is limited to 0–85%.

The source defaults Kp to 2.5 and Ki to 1.0. These are starting defaults in the firmware, not a documented optimum or the result of a recorded tuning study.

See [`docs/control-system.md`](docs/control-system.md) for the equations and implementation details.

## Dashboard and HTTP interface

The ESP32 creates a WPA2-protected SoftAP:

- SSID: `PrecisionDrive`
- Default local address: `http://192.168.4.1`
- Maximum connected stations: 1
- HTTP transport: local, unencrypted HTTP

The current dashboard provides:

- Open-Loop / Closed-Loop PI selection.
- Fixed PWM and target RPM inputs.
- Kp, Ki, and CPR inputs.
- Save Settings, START, STOP, and Clear Fault controls.
- Connection state and fault alerts.

The `/api/status` endpoint returns additional telemetry fields, including RPM, raw RPM, applied PWM, CPR, count delta, and total counts. **The current browser dashboard does not display those telemetry values, live charts, or CSV export.** Those features are not claimed as implemented in this release.

Available endpoints are summarized in [`docs/architecture.md`](docs/architecture.md).

## Build and flash

### Requirements

- Windows, Linux, or macOS development machine.
- Espressif ESP-IDF **v6.1.0** with its supported toolchain and build tools.
- ESP32 development board and a suitable USB data cable.
- Correct serial port and board-specific wiring.

The archived project build metadata identifies ESP-IDF v6.1.0. The tracked `sdkconfig` selects the classic ESP32 target and a **2 MB flash-size configuration**. Confirm the physical flash capacity of your board before using that configuration.

### Windows steps

1. Install ESP-IDF v6.1.0 using the [official Espressif setup guide](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/get-started/).
2. Open the **ESP-IDF 6.1.0 Command Prompt** (or the ESP-IDF terminal configured by the installer).
3. Clone or extract this repository and open the project root, the folder containing the top-level `CMakeLists.txt`.
4. In `main/PrecisionDrive.c`, replace `AP_PASSWORD` with a unique WPA2 password of at least 8 characters. Do not commit a personal password.
5. Confirm the board's flash capacity is compatible with the tracked `sdkconfig` setting.
6. Build the project:

   ```bash
   idf.py set-target esp32
   idf.py build
   ```

7. Flash and open the serial monitor, replacing `COM5` with the actual port:

   ```bash
   idf.py -p COM5 flash monitor
   ```

8. Connect a phone to the `PrecisionDrive` Wi-Fi network using the password you configured, then open `http://192.168.4.1` in a browser.
9. Configure the calibrated x1 CPR value before attempting Closed-Loop operation. The firmware intentionally starts with CPR = 0.

The team confirmed that the supplied firmware was built and flashed successfully on the project hardware. This prepared repository copy has not been independently rebuilt in a separate ESP-IDF environment after packaging.

## Testing and validation

The team confirmed successful completion of these five functional tests:

| Test | Description | Status |
|---|---|---|
| T1 | Firmware build and flash | PASS — team-confirmed |
| T2 | Wi-Fi SoftAP connection and dashboard access | PASS — team-confirmed |
| T3 | Safe power-up state; motor remains stopped until START | PASS — team-confirmed |
| T4 | Open-Loop motor motion | PASS — team-confirmed |
| T5 | Wi-Fi-loss / dashboard heartbeat stop behavior | PASS — team-confirmed |

The team also confirms that encoder feedback and Closed-Loop PI operation work on the supplied firmware. No numerical CPR record, RPM accuracy dataset, setpoint-tracking log, settling-time measurement, overshoot measurement, or load-disturbance comparison was supplied. Therefore, this repository makes no quantitative performance claim.

The detailed validation record is in [`docs/testing.md`](docs/testing.md) and [`docs/TEST_PLAN.csv`](docs/TEST_PLAN.csv).

## Limitations and safety notes

- Forward-only motor operation; reverse drive and direction detection are not implemented.
- Encoder feedback uses only Encoder A rising edges (x1); no x4 quadrature decoding or PCNT is used.
- CPR and PI gains are configured at runtime and are not persisted across power cycles.
- The dashboard is a control interface, not a live telemetry dashboard; it does not show RPM charts or export CSV.
- The local HTTP interface is not encrypted and is intended for a controlled laboratory network.
- The prototype has no confirmed fuse or dedicated physical motor-power switch / emergency disconnect.
- The software STOP and communication-loss handling are not safety-rated emergency-stop functions.
- Current and temperature sensing are not implemented.

**Do not treat this educational prototype as an industrial drive or safety system.** Secure the motor mechanically, keep clear of rotating parts, verify wiring and signal levels, and isolate motor power before changing connections. A software command is not a substitute for physical power isolation.

## Team and contributions

| Team member | Role | Contribution area |
|---|---|---|
| Mohamed Ashraf Ramadan Ali | Team Leader & Embedded and Control Lead | ESP-IDF firmware integration, encoder acquisition and RPM estimation, LEDC PWM, PI control and anti-windup, FreeRTOS control task, embedded command handling |
| Mohamed Ahmed Tawfik Lahita | Dashboard & Software Engineer | Browser dashboard, local HTTP interaction, operator controls, dashboard-to-firmware integration |
| Ibrahim Mohamed Ibrahim El-Hendy | Hardware & Electrical Engineer | Hardware integration, ESP32 / driver / motor interconnection, encoder signal routing, prototype assembly |
| Youssef Ayman Mostafa El-Nahas | Testing & Validation Engineer | Test planning, execution tracking, observation and confirmation of selected functional tests |

## Repository structure

```text
PrecisionDrive/
├── main/
│   ├── PrecisionDrive.c
│   ├── dashboard.html
│   └── CMakeLists.txt
├── docs/
│   ├── architecture.md
│   ├── hardware.md
│   ├── control-system.md
│   ├── testing.md
│   └── TEST_PLAN.csv
├── .gitignore
├── CMakeLists.txt
├── CHANGELOG.md
├── README.md
└── sdkconfig
```

## Future improvements

- Record and publish the actual calibrated x1 CPR value and calibration procedure.
- Add a live telemetry view and exportable measurement logs if these features are implemented and tested.
- Run repeatable PI setpoint-tracking and load-disturbance tests with recorded data.
- Add appropriate physical power isolation and fuse protection, selected for the actual motor and supply.
- Add current / temperature monitoring if the hardware is extended to support it.
- Persist validated configuration values safely.
- Consider a more secure communication design if the interface is ever exposed beyond a local lab network.

## License

No open-source license is included in this release. The project is a team effort, and permission to publish the repository does not automatically establish agreement on a specific reuse license. All rights remain with the relevant contributors until the team agrees on and adds a license.

## References

- [Espressif ESP-IDF v6.1 — Get Started](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/get-started/)
- [ESP-IDF v6.1 — GPIO & RTC GPIO](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html)
- [ESP-IDF v6.1 — LED Control (LEDC)](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/ledc.html)
- [ESP-IDF v6.1 — HTTP Server](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_http_server.html)
- [ESP-IDF v6.1 — Wi-Fi](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/network/esp_wifi.html)
- [Git documentation](https://git-scm.com/doc)
- [GitHub documentation](https://docs.github.com/)
