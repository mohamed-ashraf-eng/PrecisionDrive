
<div align="center">

# PrecisionDrive
### ESP32-Based DC Motor Speed Control with Encoder Feedback

**An Embedded Systems & Mechatronics Project**

<p>
  <img src="https://img.shields.io/badge/ESP32-WROOM--32-E7352C?style=for-the-badge" />
  <img src="https://img.shields.io/badge/ESP--IDF-6.1.0-000000?style=for-the-badge" />
  <img src="https://img.shields.io/badge/FreeRTOS-167D9A?style=for-the-badge" />
  <img src="https://img.shields.io/badge/Embedded-C-00599C?style=for-the-badge" />
  <img src="https://img.shields.io/badge/Control-PI_Controller-6C63FF?style=for-the-badge" />
</p>

<p>
  <a href="docs/PrecisionDrive_Project_Report.pdf">
    <img src="https://img.shields.io/badge/Project_Report-PDF-BE3144?style=for-the-badge&logo=adobeacrobatreader&logoColor=white" />
  </a>
  <a href="docs/PrecisionDrive_Presentation.pptx">
    <img src="https://img.shields.io/badge/Project_Presentation-PPTX-D76B35?style=for-the-badge&logo=microsoftpowerpoint&logoColor=white" />
  </a>
</p>

</div>

---

## Project Overview

**PrecisionDrive** is an educational mechatronics prototype that controls a geared DC motor using an ESP32, a BTS7960 / IBT-2 motor-driver module, and encoder feedback.

The firmware supports two operating modes:

- **Open-Loop Control:** Motor operation using a configurable fixed-PWM command.
- **Closed-Loop Control:** Motor speed regulation using a PI controller and encoder-derived RPM feedback.

A local Wi-Fi access point hosts a browser-based dashboard for system configuration and motor commands.

The project combines embedded firmware development, motor-driver interfacing, real-time task execution, and feedback control in one working hardware prototype.

> **Implementation Note:** The final firmware counts Encoder A rising edges using a GPIO interrupt (x1). It does not use the PCNT peripheral or x4 quadrature decoding. Encoder B is defined in the source but is not configured or used by the final firmware. The calibrated numeric x1 CPR value is not published because a verified calibration record was not retained.

---

## Project Documents

| Document | Description |
|---|---|
| [Project Report](docs/PrecisionDrive_Project_Report.pdf) | Detailed technical documentation |
| [Project Presentation](docs/PrecisionDrive_Presentation.pptx) | Project presentation slides |
| [Testing Plan](docs/TEST_PLAN.csv) | Functional testing checklist |

---

## Project Gallery

### 1. Hardware Prototype

The physical prototype integrates the ESP32 development board, motor driver, geared DC motor, encoder feedback, and power supply.

![PrecisionDrive Hardware Prototype](docs/images/precisiondrive-hardware.jpg)

### 2. Web-Based Control Dashboard

A local browser-based interface hosted by the ESP32 for configuring motor parameters, selecting control modes, and issuing motor commands.

![PrecisionDrive Dashboard](docs/images/precisiondrive-dashboard.png)

### 3. System Architecture

The functional architecture illustrates the command path, embedded control execution, motor actuation, and encoder feedback loop.

![PrecisionDrive System Architecture](docs/images/precisiondrive-system-architecture.png)

> This is a functional architecture diagram, not a wiring schematic. Refer to `docs/architecture.md` and `docs/hardware.md` for additional implementation details.

---

## At a Glance

| Item | Current Implementation |
|---|---|
| MCU | ESP32-WROOM-32 / Classic ESP32 |
| Framework | ESP-IDF v6.1.0 |
| Programming Language | C |
| RTOS | FreeRTOS |
| Motor Driver | BTS7960 / IBT-2 |
| Actuator | GA25-370 Geared DC Motor with Encoder |
| Speed Feedback | Encoder A Rising-Edge GPIO Interrupt (x1) |
| Motor PWM | LEDC, 20 kHz, 10-bit Resolution |
| PWM Software Limit | 85% |
| Control Modes | Open-Loop Fixed PWM / Closed-Loop PI |
| Control Task | FreeRTOS Task, Nominal 50 ms Period |
| Network Interface | Wi-Fi SoftAP + HTTP Server |
| Dashboard | Embedded HTML / CSS / JavaScript |
| Motor Direction | Forward Only |

---

## Key Features

- Open-Loop motor operation using a configurable fixed-PWM command.
- Closed-Loop speed control using a PI controller and encoder-derived RPM feedback.
- Encoder signal acquisition through a GPIO rising-edge interrupt.
- Conditional integration to limit integral windup when the PWM command saturates.
- LEDC PWM generation at 20 kHz with 10-bit resolution.
- Software PWM duty limitation at 85%.
- FreeRTOS-based control task execution.
- Local Wi-Fi access point and ESP-IDF HTTP server.
- Browser controls for mode selection, target RPM, fixed PWM, Kp, Ki, CPR, START, STOP, and fault clearing.
- Software stop behavior on dashboard heartbeat loss and Wi-Fi client disconnection.

---

## System Architecture

The system is organized into three main functional layers:

1. **Operator Interface:** A phone or laptop communicates with the ESP32 through a local Wi-Fi connection and browser-based dashboard.
2. **Embedded Control:** The ESP32 handles HTTP requests, command configuration, control-mode selection, encoder acquisition, RPM estimation, and PWM generation.
3. **Motor Drive & Feedback:** The BTS7960 drives the DC motor, while Encoder A provides speed feedback to the controller.

### Main Signal Flow

```text
Phone / Browser
      |
      | Wi-Fi SoftAP + HTTP
      v
ESP32 HTTP Server
      |
      v
Command & Configuration State
      |
      v
FreeRTOS Control Task
      |
      +----------------------------+
      |                            |
      v                            v
Open-Loop                    Closed-Loop PI
Fixed PWM                    Controller
      |                            ^
      |                            |
      v                            |
LEDC PWM (20 kHz)                  |
      |                            |
      v                            |
BTS7960 / IBT-2                    |
      |                            |
      v                            |
GA25-370 DC Motor                  |
      |                            |
      v                            |
Encoder Channel A                  |
      |                            |
      v                            |
GPIO32 Rising-Edge ISR             |
      |                            |
      v                            |
RPM Estimation --------------------+
```

The control task operates with a nominal 50 ms delay, corresponding to approximately 20 Hz.

---

## Hardware

### Main Components

| Component | Description |
|---|---|
| ESP32-WROOM-32 | Main microcontroller |
| BTS7960 / IBT-2 | DC motor driver |
| GA25-370 | Geared DC motor with encoder |
| DC Power Supply | Motor power source |
| Phone / Laptop | Dashboard access and control |

The motor label shown in the project report is marked **12 V / 280 RPM**. This is a nameplate marking, not an independently measured speed result.

Exact motor current, supply behavior under load, and encoder electrical specifications are not documented as measured values.

### Firmware Signal Mapping

| Signal | ESP32 GPIO | Destination / Function |
|---|---|---|
| RPWM | GPIO25 | BTS7960 RPWM; active forward PWM output |
| LPWM | GPIO26 | BTS7960 LPWM; held at zero |
| R_EN | GPIO27 | BTS7960 right enable |
| L_EN | GPIO14 | BTS7960 left enable |
| Encoder A | GPIO32 | Rising-edge interrupt input (x1) |
| Encoder B | GPIO33 | Defined in source but not configured or used |

**Electrical Requirements:**

- Encoder signals connected to ESP32 GPIOs must remain within ESP32 input-voltage limits.
- Encoder A must not exceed 3.3 V.
- Verify encoder supply voltage, output type, signal level, and common-ground arrangement before wiring.
- The firmware enables an internal pull-up on Encoder A.
- Internal pull-downs are enabled on the motor-enable GPIOs.
- Source comments also call for external pull-down resistors on R_EN and L_EN; their physical installation has not been confirmed.

See [`docs/hardware.md`](docs/hardware.md) for additional wiring notes and hardware limitations.

---

## Firmware & Control System

### 1. Encoder Acquisition

The GPIO interrupt service routine increments a counter on each rising edge of Encoder A.

The control task snapshots and clears this count approximately every 50 ms.

The configured CPR value represents Encoder A rising-edge counts per complete gearbox output-shaft revolution (x1).

### 2. RPM Estimation

The raw RPM estimate is calculated using the measured count change and actual elapsed time:

\[
RPM_{raw} =
\frac{\Delta N}{CPR_{x1}}
\times
\frac{60}{\Delta t}
\]

Where:

- \(\Delta N\): Number of Encoder A rising-edge counts observed during the sample.
- \(CPR_{x1}\): Calibrated rising-edge count per complete output-shaft revolution.
- \(\Delta t\): Actual sample interval in seconds, measured by the firmware.

The raw RPM estimate is filtered using a first-order update:

\[
RPM_f[k] =
0.70 RPM_f[k-1] +
0.30 |RPM_{raw}[k]|
\]

The absolute value is used in the speed-feedback calculation. Because direction is not decoded, this implementation is not a bidirectional speed controller.

The firmware starts with CPR = 0 and rejects Closed-Loop START until a positive CPR is configured.

The calibrated numeric CPR value is intentionally not published because it was not retained as a verified project record.

### 3. PI Speed Controller

The controller calculates the speed error:

\[
e[k] = RPM_{target} - RPM_f[k]
\]

It applies proportional and integral terms, conditional integration, and output saturation.

The final PWM command is limited to 0–85% and converted to a 10-bit LEDC duty value.

### Firmware Default Parameters

| Parameter | Firmware Default |
|---|---:|
| PWM Frequency | 20 kHz |
| PWM Resolution | 10-bit |
| PWM Software Limit | 85% |
| Initial Target RPM | 100 RPM |
| Initial Open-Loop PWM | 35% |
| Initial Kp | 2.5 PWM counts/RPM |
| Initial Ki | 1.0 PWM counts/(RPM·s) |
| Initial CPR | 0 |

Kp and Ki are firmware starting defaults, not documented optimal gains or the result of a recorded tuning study.

Runtime configuration is not persisted across power cycles.

See [`docs/control-system.md`](docs/control-system.md) for further equations and implementation details.

---

## Dashboard & HTTP Interface

The ESP32 creates a WPA2-protected local Wi-Fi SoftAP.

### Network Configuration

| Item | Configuration |
|---|---|
| SSID | `PrecisionDrive` |
| Default Local Address | `http://192.168.4.1` |
| Maximum Connected Stations | 1 |
| Transport | Local, Unencrypted HTTP |

### Dashboard Controls

The browser dashboard provides:

- Open-Loop / Closed-Loop PI selection.
- Fixed PWM input.
- Target RPM input.
- Kp and Ki configuration.
- CPR configuration.
- Save Settings, START, STOP, and Clear Fault controls.
- Connection state and fault alerts.

The `/api/status` endpoint returns additional telemetry fields, including RPM, raw RPM, applied PWM, CPR, count delta, and total counts.

**Dashboard Limitation:** The current browser dashboard does not display these telemetry values, live charts, or CSV export. Those features are not claimed as implemented in this release.

### Communication Monitoring

- Dashboard status polling: 500 ms.
- Dashboard heartbeat interval: 400 ms while the dashboard considers the motor to be running.
- If the Wi-Fi client disconnects or the heartbeat is lost, firmware software-stop / fault-handling logic is invoked.

> Software STOP and communication-loss handling are not safety-rated emergency-stop functions.

Available HTTP endpoints are documented in [`docs/architecture.md`](docs/architecture.md).

---

## Build & Flash

### Requirements

- Windows, Linux, or macOS development machine.
- Espressif ESP-IDF v6.1.0 with its supported toolchain and build tools.
- ESP32 development board.
- Suitable USB data cable.
- Correct serial port and board-specific wiring.

The archived project build metadata identifies ESP-IDF v6.1.0.

The tracked `sdkconfig` selects the classic ESP32 target and a 2 MB flash-size configuration. Confirm the physical flash capacity of your board before using this configuration.

### Windows Setup

1. Install ESP-IDF v6.1.0 using the [official Espressif setup guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.0/esp32/get-started/index.html).

2. Open the ESP-IDF 6.1.0 Command Prompt or the ESP-IDF terminal configured by the installer.

3. Clone or extract this repository and open the project root, the folder containing the top-level `CMakeLists.txt`.

4. In `main/PrecisionDrive.c`, replace `AP_PASSWORD` with a unique WPA2 password of at least 8 characters. Do not commit a personal password.

5. Confirm that the board's physical flash capacity is compatible with the tracked `sdkconfig` setting.

6. Set the target and build the project:

```bash
idf.py set-target esp32
idf.py build
```

7. Flash the firmware and open the serial monitor, replacing `COM5` with your actual serial port:

```bash
idf.py -p COM5 flash monitor
```

8. Connect a phone or laptop to the `PrecisionDrive` Wi-Fi network using the password you configured.

9. Open the following address in a browser:

```text
http://192.168.4.1
```

10. Configure the calibrated x1 CPR value before attempting Closed-Loop operation. The firmware intentionally starts with CPR = 0.

**Build Verification Note:** The team confirmed that the supplied firmware was built and flashed successfully on the project hardware. This prepared repository copy has not been independently rebuilt in a separate ESP-IDF environment after packaging.

---

## Testing & Validation

The project team confirmed successful completion of the following functional tests:

| Test | Description | Status |
|---|---|---|
| T1 | Firmware build and flash | PASS — Team-confirmed |
| T2 | Wi-Fi SoftAP connection and dashboard access | PASS — Team-confirmed |
| T3 | Safe power-up state; motor remains stopped until START | PASS — Team-confirmed |
| T4 | Open-Loop motor operation | PASS — Team-confirmed |
| T5 | Wi-Fi-loss / dashboard heartbeat stop behavior | PASS — Team-confirmed |

The team also confirms that encoder feedback and Closed-Loop PI operation work on the supplied firmware.

This is a functional confirmation only.

No numeric CPR record, RPM-accuracy dataset, setpoint-tracking log, settling-time measurement, overshoot measurement, or load-disturbance comparison was supplied.

Therefore, this repository makes no quantitative performance claim.

Detailed validation records are available in:

- [`docs/testing.md`](docs/testing.md)
- [`docs/TEST_PLAN.csv`](docs/TEST_PLAN.csv)

---

## Limitations & Safety Notes

- Forward-only motor operation; reverse drive and direction detection are not implemented.
- Encoder feedback uses only Encoder A rising edges (x1); no x4 quadrature decoding or PCNT is used.
- CPR and PI gains are configured at runtime and are not persisted across power cycles.
- The dashboard is a control interface, not a live telemetry dashboard.
- Live RPM charts and CSV export are not implemented.
- The local HTTP interface is not encrypted and is intended for a controlled laboratory network.
- The prototype has no confirmed fuse or dedicated physical motor-power switch / emergency disconnect.
- Software STOP and communication-loss handling are not safety-rated emergency-stop functions.
- Current and temperature sensing are not implemented.
- External 10 kΩ pull-down resistor installation on R_EN and L_EN has not been physically confirmed.

**Safety Notice:**

Do not treat this educational prototype as an industrial drive or safety system.

Secure the motor mechanically, keep clear of rotating parts, verify wiring and signal levels, and isolate motor power before changing connections.

A software command is not a substitute for physical power isolation.

---

## Team & Contributions

| Team Member | Role | Contribution |
|---|---|---|
| Mohamed Ashraf Ramadan Ali | Team Leader & Embedded and Control Lead | ESP-IDF firmware integration, encoder acquisition and RPM estimation, LEDC PWM, PI control and anti-windup, FreeRTOS control task, embedded command handling |
| Mohamed Ahmed Tawfik Lahita | Dashboard & Software Engineer | Browser dashboard, local HTTP interaction, operator controls, dashboard-to-firmware integration |
| Ibrahim Mohamed Ibrahim El-Hendy | Hardware & Electrical Engineer | Hardware integration, ESP32 / driver / motor interconnection, encoder signal routing, prototype assembly |
| Youssef Ayman Mostafa El-Nahas | Testing & Validation Engineer | Test planning, execution tracking, observation and confirmation of selected functional tests |

---

## Repository Structure

```text
PrecisionDrive/
│
├── main/
│   ├── PrecisionDrive.c
│   ├── dashboard.html
│   └── CMakeLists.txt
│
├── docs/
│   ├── images/
│   │   ├── precisiondrive-hardware.jpg
│   │   ├── precisiondrive-dashboard.png
│   │   └── precisiondrive-system-architecture.png
│   │
│   ├── PrecisionDrive_Project_Report.pdf
│   ├── PrecisionDrive_Presentation.pptx
│   ├── TEST_PLAN.csv
│   ├── architecture.md
│   ├── control-system.md
│   ├── document-control.md
│   ├── hardware.md
│   └── testing.md
│
├── .gitignore
├── CHANGELOG.md
├── CMakeLists.txt
├── README.md
└── sdkconfig
```

---

## Future Improvements

Potential improvements for future development include:

- Record and publish the actual calibrated x1 CPR value and calibration procedure.
- Add a live telemetry view and exportable measurement logs if these features are implemented and tested.
- Run repeatable PI setpoint-tracking and load-disturbance tests with recorded data.
- Add appropriate physical power isolation and fuse protection, selected for the actual motor and supply.
- Add current and temperature monitoring if the hardware is extended to support them.
- Persist validated configuration values safely.
- Consider a more secure communication design if the interface is ever exposed beyond a local laboratory network.

---

## License

No open-source license is included in this release.

The project is a team effort, and permission to publish the repository does not automatically establish agreement on a specific reuse license.

All rights remain with the relevant contributors until the team agrees on and adds a license.

---

## References

- [Espressif ESP-IDF v6.1 — Get Started](https://docs.espressif.com/projects/esp-idf/en/v6.1.0/esp32/get-started/index.html)
- [ESP-IDF — GPIO & RTC GPIO](https://docs.espressif.com/projects/esp-idf/en/v6.1.0/esp32/api-reference/peripherals/gpio.html)
- [ESP-IDF — LED Control (LEDC)](https://docs.espressif.com/projects/esp-idf/en/v6.1.0/esp32/api-reference/peripherals/ledc.html)
- [ESP-IDF — HTTP Server](https://docs.espressif.com/projects/esp-idf/en/v6.1.0/esp32/api-reference/protocols/esp_http_server.html)
- [ESP-IDF — Wi-Fi](https://docs.espressif.com/projects/esp-idf/en/v6.1.0/esp32/api-reference/network/esp_wifi.html)
- [Git Documentation](https://git-scm.com/doc)
- [GitHub Documentation](https://docs.github.com/)
- [GitHub — Writing Mathematical Expressions](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions)

---

<div align="center">

**PrecisionDrive — Bridging Embedded Systems and Control Engineering.**

</div>
