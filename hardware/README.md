# Prototype hardware

The first home unit is being developed around the **LILYGO T-A7670E-S3-Standard** with an ESP32-S3 processor and an A7670E cellular modem. The device concept and a photograph of the actual board with its LTE antenna are on the [project site](https://lapits.github.io/alarm/#hardware-title).

| Part | Purpose and status |
| --- | --- |
| Board, antenna and USB supply | Used on the workbench. The ESP32-S3 runs the alert logic, and the USB connection carries test commands and events. |
| Cellular modem and nano-SIM | The modem registered on a mobile network during a separate diagnostic test. Delivery of a real SMS is still unconfirmed. |
| Check-in and SOS buttons | Planned physical controls. The current bench app simulates both inputs. |
| Optional motion sensor | Confirmed movement restarts the inactivity timer. The bench test supplies simulated sensor pulses. |
| Buzzer, indicator and backup battery | Planned for the home trial. Audible reminders and battery life still need hardware tests. |

[Hardware requirements](bom.md)

## Test records

- [First USB connection and modem identification](https://github.com/lapits/alarm/blob/pc-simulator/hardware/first-start-check.md)
- [USB firmware bench test](https://github.com/lapits/alarm/blob/pc-simulator/hardware/usb-bench-check.md)
- [Desktop app and board integration test](https://github.com/lapits/alarm/blob/pc-simulator/hardware/desktop-ui-check.md)
