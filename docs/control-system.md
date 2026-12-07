# Control System and Firmware Behavior

## Operating modes

### Open-Loop

The controller applies the configured fixed PWM percentage. The motor speed is not corrected using measured RPM in this mode. The firmware clamps the requested PWM command to 0–85%.

### Closed-Loop PI

The controller estimates output-shaft speed from Encoder A rising-edge counts and adjusts PWM according to the difference between target and measured speed.

## Encoder acquisition: x1, Channel A only

The final source configures GPIO32 as an input and installs a rising-edge interrupt. The ISR increments a protected counter. The control task snapshots and clears that counter each iteration.

- Counting edge: rising edge only.
- Input channel: A only.
- Counting mode: x1.
- Channel B: not used.
- PCNT peripheral: not used by this implementation.
- Direction detection: not implemented; the prototype is forward-only.

The CPR parameter means **Encoder A rising-edge counts per one complete revolution of the gearbox output shaft**. It must be calibrated for the exact motor/encoder and mechanical arrangement.

## RPM calculation

For a count delta measured over the actual elapsed time:

\[
RPM_{raw} = \frac{\Delta N}{CPR_{x1}}\frac{60}{\Delta t}
\]

where:

- `ΔN` is the number of rising-edge counts observed in the sample.
- `CPR_x1` is the calibrated rising-edge count per output-shaft revolution.
- `Δt` is the actual sample interval in seconds.

The source applies a first-order low-pass filter:

\[
RPM_f[k] = 0.70\,RPM_f[k-1] + 0.30\,|RPM_{raw}[k]|
\]

The absolute value is used in the speed feedback calculation. Because direction is not decoded, the implementation is not a bidirectional speed controller.

## Control-loop timing

- Nominal task delay: 50 ms.
- Nominal update rate: approximately 20 Hz.
- Actual elapsed time is measured each iteration using `esp_timer_get_time()` and used in RPM and integral calculations.
- Do not describe the control loop as 50 microseconds.

## PI controller

The speed error is:

\[
e[k] = RPM_{target} - RPM_f[k]
\]

The proportional and integral contributions are combined in PWM-count units. The integral candidate is updated using `Ki × error × dt`, bounded to the available PWM range, and accepted conditionally to avoid integrating further into output saturation.

The final PWM percentage is limited to 0–85%, then converted to a 10-bit LEDC duty count (0–1023).

| Parameter | Source default / setting |
|---|---:|
| PWM frequency | 20 kHz |
| PWM resolution | 10-bit |
| PWM software limit | 85% |
| Initial target RPM | 100 RPM |
| Initial Open-Loop PWM | 35% |
| Initial Kp | 2.5 PWM counts/RPM |
| Initial Ki | 1.0 PWM counts/(RPM·s) |
| Initial CPR | 0 |

The Kp and Ki values are firmware starting defaults, not validated optimal gains. The source initializes CPR to zero; a positive calibrated value must be entered at runtime before Closed-Loop START is accepted. Runtime configuration is not persisted across power cycles.

## Fault and stop logic

| Condition | Firmware behavior |
|---|---|
| Software STOP command | Clears running state; next control iteration writes zero output and disables R_EN / L_EN |
| AP client disconnect | Wi-Fi event handler clears running state |
| Missing dashboard heartbeat | Records `dashboard_heartbeat_lost` after 1.5 s while running |
| No encoder pulses / possible stall | In Closed-Loop, when CPR is positive and target RPM is at least 30, records `no_encoder_pulses_or_stall` after 2.5 s without a pulse |
| Fault clear | Accepted only while stopped |
| Configuration change | Rejected while running |

These functions are software fault-handling mechanisms. They are not a substitute for a fuse, physical power disconnect, or safety-rated emergency-stop circuit.
