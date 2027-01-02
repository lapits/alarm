# English build verification · January 2, 2027

The firmware and desktop interface now use English. The existing contact list and device name on a previously flashed board remain in its storage. A firmware update is separate from this repository change.

| Check | Result |
| --- | --- |
| Firmware core on `main` | 130 native tests passed across 16 suites. |
| Firmware and controls on `pc-simulator` | 169 native tests passed across 18 suites. |
| Desktop app on Windows | 30 tests passed, including compatibility with status markers from earlier firmware. |
| ESP32-S3 | Both `s3-bench` and `s3-pcf8574` built successfully. |
| PC simulator | The `sim` build and the scripted demo completed successfully. |

The firmware tests ran in offline Docker containers. The desktop tests used hidden windows with isolated settings and no access to serial ports or the network. See the [previous run](verification-2027-01-01.md) for the simulator and bench commands.

This run did not flash a board, exercise the real PCF8574 circuit or send any messages. See the [power-off measurements](../hardware/breadboard-check-2026-12-31.md) for the physical assembly and the [first powered checks](../hardware/pcf8574.md) for the next bench session.
