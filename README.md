
# PrecisionDrive — ESP32 DC Motor Speed Control with Encoder Feedback

PrecisionDrive is an educational mechatronics prototype that controls a geared DC motor using an ESP32, a BTS7960 / IBT-2 motor-driver module, and encoder feedback. The firmware supports fixed-PWM Open-Loop operation and Closed-Loop PI speed control. A local Wi-Fi access point hosts a browser-based dashboard for configuration and motor commands.

## Project documents

- [Project Report (PDF)](docs/PrecisionDrive_Project_Report.pdf)
- [Project Presentation (PPTX)](docs/PrecisionDrive_Presentation.pptx)

> **Implementation note:** The supplied final firmware counts **Encoder A rising edges using a GPIO interrupt (x1)**. It does **not** use the PCNT peripheral or x4 quadrature decoding. Encoder B is defined in the source but is not configured or used by the final firmware. The numeric calibrated x1 CPR value was not retained as a verified project record and is therefore not published here.

## At a glance

| Item | Current implementation |
|---|---|
| MCU | ESP32-WROOM-32 / classic ESP32 target |
| Framework | ESP-IDF **v6.1.0** (identified from archived build metadata) |
| Language | C |
| RTOS | FreeRTOS |
| Motor driver | BTS7960 / IBT-2 |
| Actuator | GA25-370 geared DC motor with encoder |
| Speed feedback | Encoder A rising-edge GPIO interrupt, x1 |
| Motor PWM | LEDC, 20 kHz, 10-bit resolution |
| Control modes | Open-Loop fixed PWM; Closed-Loop PI |
| Control task | FreeRTOS task with a nominal 50 ms delay (approximately 20 Hz) |
| Network interface | ESP32 Wi-Fi SoftAP + HTTP server |
| Dashboard | Embedded HTML / CSS / JavaScript page |
| Direction | Forward-only |

## Key features

- Open-Loop motor operation using a configurable fixed-PWM command.
- Closed-Loop speed control using a PI controller and encoder-derived RPM feedback.
- Conditional integration to limit integral windup when the PWM command saturates.
- LEDC PWM generation at 20 kHz with 10-bit resolution and an 85% software duty limit.
- Local Wi-Fi access point and ESP-IDF HTTP server.
- Browser controls for mode selection, target RPM, fixed PWM, Kp, Ki, CPR, START, STOP, and fault clearing.
- Software stop behavior on dashboard heartbeat loss and Wi-Fi client disconnection.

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

This is a functional architecture diagram, not a wiring schematic. See [`docs/architecture.md`](docs/architecture.md) and [`docs/hardware.md`](docs/hardware.md) for additional details.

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

**Electrical requirement:** Encoder signals connected to ESP32 GPIO must remain within the ESP32 input-voltage limits; Encoder A must not exceed 3.3 V. Verify the exact encoder supply voltage, output type, signal level, and common-ground arrangement before wiring. The firmware enables an internal pull-up on Encoder A and internal pull-downs on the motor-enable GPIOs. The source comments also call for external pull-down resistors on R_EN and L_EN; their physical installation has not been confirmed in the project record.

See [`docs/hardware.md`](docs/hardware.md) for wiring notes and hardware limitations.

## Firmware and control

### Encoder acquisition and RPM estimation

The GPIO interrupt service routine increments a counter on each rising edge of Encoder A. The control task snapshots and clears this count approximately every 50 ms. The configured CPR value means **Encoder A rising-edge counts per complete gearbox output-shaft revolution (x1)**.

The raw RPM estimate is calculated using the measured count change and actual elapsed time:

$$
\mathrm{RPM}_{raw} =
\frac{\Delta N}{\mathrm{CPR}_{x1}}
\times
\frac{60}{\Delta t}
$$

Where:

- $\Delta N$ is the number of Encoder A rising-edge counts observed during the sample.
- $\mathrm{CPR}_{x1}$ is the calibrated rising-edge count per complete output-shaft revolution.
- $\Delta t$ is the actual sample interval in seconds, measured by the firmware.

The raw RPM estimate is filtered using a first-order update:

$$
\mathrm{RPM}_{f}[k] =
0.70\,\mathrm{RPM}_{f}[k-1]
+
0.30\,\left|\mathrm{RPM}_{raw}[k]\right|
$$

The absolute value is used in the speed-feedback calculation. Because direction is not decoded, this implementation is not a bidirectional speed controller. The firmware starts with CPR = 0 and rejects Closed-Loop START until a positive CPR is configured. The numeric calibrated CPR value used by the team was not supplied as a recorded value, so it is intentionally not published here.

### PI controller

The controller calculates speed error from the target RPM and filtered measured RPM:

$$
e[k] = \mathrm{RPM}_{target} - \mathrm{RPM}_{f}[k]
$$

It applies proportional and integral terms, conditional integration, and output saturation. The final PWM command is limited to 0–85% and converted to a 10-bit LEDC duty value.

The source defaults are:

| Parameter | Firmware default |
|---|---:|
| PWM frequency | 20 kHz |
| PWM resolution | 10-bit |
| PWM software limit | 85% |
| Initial target RPM | 100 RPM |
| Initial Open-Loop PWM | 35% |
| Initial Kp | 2.5 PWM counts/RPM |
| Initial Ki | 1.0 PWM counts/(RPM·s) |
| Initial CPR | 0 |

Kp and Ki are firmware starting defaults, not documented optimal gains or the result of a recorded tuning study. Runtime configuration is not persisted across power cycles.

See [`docs/control-system.md`](docs/control-system.md) for further equations and implementation details.

## Dashboard and HTTP interface

The ESP32 creates a WPA2-protected SoftAP:

- **SSID:** `PrecisionDrive`
- **Default local address:** `http://192.168.4.1`
- **Maximum connected stations:** 1
- **Transport:** local, unencrypted HTTP

The current browser dashboard provides:

- Open-Loop / Closed-Loop PI selection.
- Fixed PWM and target RPM inputs.
- Kp, Ki, and CPR inputs.
- Save Settings, START, STOP, and Clear Fault controls.
- Connection state and fault alerts.

The `/api/status` endpoint returns additional telemetry fields, including RPM, raw RPM, applied PWM, CPR, count delta, and total counts. **The current browser dashboard does not display these telemetry values, live charts, or CSV export.** Those features are not claimed as implemented in this release.

The dashboard polls status every 500 ms and sends a heartbeat ping every 400 ms while it considers the motor to be running. If the Wi-Fi client disconnects or the heartbeat is lost, firmware software-stop / fault-handling logic is invoked. These software behaviors are not safety-rated emergency-stop functions. Available HTTP endpoints are listed in [`docs/architecture.md`](docs/architecture.md).

## Build and flash

### Requirements

- Windows, Linux, or macOS development machine.
- Espressif ESP-IDF **v6.1.0** with its supported toolchain and build tools.
- ESP32 development board and a suitable USB data cable.
- Correct serial port and board-specific wiring.

The archived project build metadata identifies ESP-IDF v6.1.0. The tracked `sdkconfig` selects the classic ESP32 target and a **2 MB flash-size configuration**. Confirm the physical flash capacity of your board before using this configuration.

### Windows steps

1. Install ESP-IDF v6.1.0 using the [official Espressif setup guide](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/get-started/).
2. Open the **ESP-IDF 6.1.0 Command Prompt** (or the ESP-IDF terminal configured by the installer).
3. Clone or extract this repository and open the project root, the folder containing the top-level `CMakeLists.txt`.
4. In `main/PrecisionDrive.c`, replace `AP_PASSWORD` with a unique WPA2 password of at least 8 characters. Do not commit a personal password.
5. Confirm that the board's physical flash capacity is compatible with the tracked `sdkconfig` setting.
6. Build the project:

   ```bash
   idf.py set-target esp32
   idf.py build
   ```

7. Flash the firmware and open the serial monitor, replacing `COM5` with the actual serial port:

   ```bash
   idf.py -p COM5 flash monitor
   ```

8. Connect a phone or laptop to the `PrecisionDrive` Wi-Fi network using the password you configured, then open `http://192.168.4.1` in a browser.
9. Configure the calibrated x1 CPR value before attempting Closed-Loop operation. The firmware intentionally starts with CPR = 0.

The team confirmed that the supplied firmware was built and flashed successfully on the project hardware. This prepared repository copy has not been independently rebuilt in a separate ESP-IDF environment after packaging.

## Testing and validation

The project team confirmed successful completion of these five functional tests:

| Test | Description | Status |
|---|---|---|
| T1 | Firmware build and flash | PASS — team-confirmed |
| T2 | Wi-Fi SoftAP connection and dashboard access | PASS — team-confirmed |
| T3 | Safe power-up state; motor remains stopped until START | PASS — team-confirmed |
| T4 | Open-Loop motor motion | PASS — team-confirmed |
| T5 | Wi-Fi-loss / dashboard heartbeat stop behavior | PASS — team-confirmed |

The team also confirms that encoder feedback and Closed-Loop PI operation work on the supplied firmware. This is a functional confirmation only. No numeric CPR record, RPM-accuracy dataset, setpoint-tracking log, settling-time measurement, overshoot measurement, or load-disturbance comparison was supplied. Therefore, this repository makes no quantitative performance claim.

The detailed validation record is available in [`docs/testing.md`](docs/testing.md) and [`docs/TEST_PLAN.csv`](docs/TEST_PLAN.csv).

## Limitations and safety notes

- Forward-only motor operation; reverse drive and direction detection are not implemented.
- Encoder feedback uses only Encoder A rising edges (x1); no x4 quadrature decoding or PCNT is used.
- CPR and PI gains are configured at runtime and are not persisted across power cycles.
- The dashboard is a control interface, not a live telemetry dashboard; it does not show RPM charts or export CSV.
- The local HTTP interface is not encrypted and is intended for a controlled laboratory network.
- The prototype has no confirmed fuse or dedicated physical motor-power switch / emergency disconnect.
- Software STOP and communication-loss handling are not safety-rated emergency-stop functions.
- Current and temperature sensing are not implemented.
- External 10 kΩ pull-down resistor installation on R_EN and L_EN has not been physically confirmed.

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
│   ├── PrecisionDrive_Project_Report.pdf
│   ├── PrecisionDrive_Presentation.pptx
│   ├── TEST_PLAN.csv
│   ├── architecture.md
│   ├── control-system.md
│   ├── document-control.md
│   ├── hardware.md
│   └── testing.md
├── .gitignore
├── CHANGELOG.md
├── CMakeLists.txt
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
- [ESP-IDF — GPIO & RTC GPIO](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html)
- [ESP-IDF — LED Control (LEDC)](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/ledc.html)
- [ESP-IDF — HTTP Server](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_http_server.html)
- [ESP-IDF — Wi-Fi](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/network/esp_wifi.html)
- [Git documentation](https://git-scm.com/doc)
- [GitHub documentation](https://docs.github.com/)
- [GitHub — Writing mathematical expressions](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions)
