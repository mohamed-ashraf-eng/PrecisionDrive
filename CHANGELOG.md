# Changelog

## Documentation correction release

- Aligned the report and presentation with the supplied GPIO ISR-based Encoder A rising-edge x1 implementation.
- Removed PCNT / x4 quadrature claims from the corrected documentation.
- Clarified that Encoder B (GPIO33) is defined but unused by the current firmware.
- Distinguished JSON API telemetry from the final dashboard UI; no live charts or CSV export are claimed.
- Recorded the five team-confirmed functional tests and separate team confirmation of Closed-Loop PI operation.
- Documented the absence of a dedicated fuse and physical DC disconnect; external enable-pin pull-down installation remains unverified.
- Left the numeric calibrated CPR value unspecified because it is not recorded in the supplied project materials.


## v1.0 — Repository documentation baseline

- Added an English technical README and focused architecture, hardware, control-system, and testing documentation.
- Corrected the dashboard subtitle to describe encoder feedback without implying quadrature decoding.
- Replaced the demonstration Wi-Fi password with a public placeholder that must be changed before flashing.
- Removed the unused PCNT component dependency from the application component requirements; the firmware uses GPIO interrupts for x1 Encoder A counting.
- Excluded generated build output and local IDE state from the repository package.
- No motor-control algorithm or control-loop behavior was intentionally changed.

The software version label `v1.0` is taken from the supplied firmware source comment. This changelog records the repository-preparation changes; it does not create or imply historical Git commits.
