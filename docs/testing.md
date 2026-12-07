# Testing and Validation Record

## Evidence basis

The pass statuses below are based on the project team's explicit confirmation. The source archive includes the firmware and test-plan template, but it does not include a complete timestamped test log or quantitative measurement dataset. The repository therefore distinguishes team-confirmed functional observations from independently reproducible numerical performance results.

## Five confirmed functional tests

| Final test ID | Original test-plan ID | Test | Result | Evidence qualification |
|---|---|---|---|---|
| T1 | T01 | Firmware build and flash | PASS | Confirmed by the team; archived build metadata identifies ESP-IDF v6.1.0 |
| T2 | T02 | Wi-Fi SoftAP connection and dashboard access | PASS | Confirmed by the team |
| T3 | T03 | Safe power-up state | PASS | Confirmed by the team; motor remains stopped until an explicit start command |
| T4 | T06 | Open-Loop motor motion | PASS | Confirmed by the team |
| T5 | T10 | Wi-Fi-loss / dashboard heartbeat stop behavior | PASS | Confirmed by the team |

## Additional team-confirmed operation

The project owner confirms that encoder feedback works and that the Closed-Loop PI mode operates on the supplied firmware. This is recorded as a functional confirmation only. The exact numeric CPR value, raw measurement logs, target-versus-measured RPM series, and quantitative controller metrics were not supplied in the archive.

## Remaining validation items

| Item | Current status | What is needed to close it |
|---|---|---|
| Numeric x1 CPR record | Not documented | Record the final configured CPR and the calibration method / output-shaft revolution count |
| PI setpoint tracking metrics | Not documented | Time-series log of target RPM and measured RPM under stated conditions |
| Overshoot and settling time | Not documented | Defined target step and sampled response data |
| Load-disturbance comparison | Not verified | Repeatable safe load test with logged data in both modes |
| CSV export / live charts | Not implemented in current dashboard | Implement, test, and document before claiming these features |
| Physical fuse / dedicated motor-power switch | Not present per owner | Add correctly rated physical protection / isolation and verify hardware |
| Encoder-loss fault test | Firmware logic present; test not confirmed | Controlled test and recorded observed response |
| External 10 kΩ enable pull-down resistors | Physical installation unconfirmed | Inspect the actual board and record the result |

## Reporting rule

Do not add RPM accuracy percentages, tracking error, overshoot, settling time, load-rejection improvement, current, temperature, or other numerical performance claims unless the corresponding measurement data are collected and retained.
