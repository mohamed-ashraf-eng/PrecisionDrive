# Hardware and Wiring Notes

## Main components

| Component | Role | Evidence / qualification |
|---|---|---|
| ESP32-WROOM-32 development board | Main controller | ESP32 classic target in the supplied `sdkconfig` |
| BTS7960 / IBT-2 module | H-bridge motor-driver stage | Identified in the project report and source documentation |
| GA25-370 geared DC motor with encoder | Mechanical actuator and feedback source | Project report photo shows a 12 V / 280 RPM nameplate marking; not an independently measured speed |
| DC power supply | Motor power source | Exact voltage/current under load is not recorded as a measured result |
| Phone / laptop | Local browser operator interface | Connects to the ESP32 SoftAP |

## GPIO assignment

| ESP32 signal | GPIO | Driver / device signal | Firmware behavior |
|---|---:|---|---|
| RPWM | 25 | BTS7960 RPWM | Carries forward PWM command |
| LPWM | 26 | BTS7960 LPWM | Held at zero in this forward-only implementation |
| R_EN | 27 | BTS7960 R_EN | Enable output; set low when motor output is zero |
| L_EN | 14 | BTS7960 L_EN | Enable output; set low when motor output is zero |
| Encoder A | 32 | Encoder Channel A | Input with rising-edge GPIO interrupt; x1 counting |
| Encoder B | 33 | Encoder Channel B | Macro is defined, but this input is not configured or used |

## Functional wiring overview

```mermaid
flowchart LR
    ESP[ESP32]
    Driver[BTS7960 / IBT-2]
    Motor[GA25-370 motor]
    EncA[Encoder Channel A]
    Supply[Motor DC supply]
    ESP -->|GPIO25 RPWM / GPIO26 LPWM| Driver
    ESP -->|GPIO27 R_EN / GPIO14 L_EN| Driver
    Supply --> Driver
    Driver --> Motor
    Motor --> EncA
    EncA -->|GPIO32; x1 rising-edge input| ESP
    ESP ---|Common logic ground reference| Driver
```

This is a conceptual signal diagram. Confirm every terminal and wire against the exact hardware revision before energizing the system.

## Encoder electrical constraints

- The final firmware uses Encoder A only. It counts rising edges on GPIO32.
- Encoder B is not used for direction detection or x4 quadrature decoding.
- The source comments explicitly warn that Encoder A must be electrically safe for ESP32 GPIO and must not exceed 3.3 V.
- Verify the encoder supply voltage, output type, signal amplitude, and common-ground arrangement from the exact motor/encoder variant before connection.
- The firmware enables an internal pull-up on GPIO32.

## Enable-pin pull-downs

The firmware enables internal pull-downs for GPIO27 and GPIO14 and sets both outputs low at initialization. The source comments additionally state that external pull-down resistors on R_EN and L_EN are mandatory during ESP32 reset. The project owner has not confirmed whether those external resistors are physically installed; do not describe them as installed until visually checked.

## Power and safety limitations

The project owner confirmed that the current prototype has no dedicated fuse and no physical motor-power switch. Therefore:

- Do not claim hardware overcurrent protection or a physical emergency stop.
- Dashboard STOP and Wi-Fi-loss handling are software commands only.
- Isolate the motor supply physically before rewiring or servicing the prototype.
- Secure the motor and keep hands, cables, and loose objects away from rotating parts.
- Do not use this educational prototype as an industrial or safety-rated drive.

The exact motor current, power-supply current limit, and thermal behavior under load are not recorded as measured values.
