# Documentation Control

This repository release is aligned with the supplied final firmware archive and the project owner's clarifications.

## Confirmed implementation facts

- Encoder feedback: GPIO interrupt on Encoder A rising edges only (x1).
- Encoder A: GPIO32.
- Encoder B: GPIO33 is defined in source but is not configured or used by the current acquisition path.
- No PCNT peripheral or x4 quadrature decoding is used by the supplied firmware.
- PWM: LEDC, 20 kHz, 10-bit resolution, 85% software maximum.
- Control task: FreeRTOS, nominal 50 ms interval; elapsed time is measured for RPM calculation.
- Control modes: fixed-PWM Open-Loop and Closed-Loop PI.
- The project owner confirms that Encoder feedback and Closed-Loop PI operate on the supplied firmware.
- The five selected functional tests T1-T5 are team-confirmed PASS.

## Values intentionally not published

- Numeric calibrated x1 CPR: not retained in the supplied project record.
- RPM accuracy, setpoint tracking, settling time, overshoot, steady-state error, and load-disturbance metrics: no verified measurement dataset supplied.

## Hardware safety status

- No dedicated fuse is installed.
- No physical DC motor-power switch / disconnect is installed.
- External 10 kΩ pull-down resistor installation on R_EN and L_EN has not been physically confirmed.
- Software STOP and communication-loss handling are not safety-rated emergency-stop functions.

## Revision policy

Do not reintroduce PCNT/x4, live charts, CSV export, numeric CPR, or quantitative performance claims unless a new firmware revision or verified measurement record supports them.
