# Prototype hardware

The first home unit is being developed around the **LILYGO T-A7670E-S3-Standard** with an ESP32-S3 processor and an A7670E cellular modem. The device concept and a photograph of the actual board with its LTE antenna are on the [project site](https://lapits.github.io/alarm/#hardware-title).

| Part | Purpose and status |
| --- | --- |
| Board, antenna and USB supply | Used on the workbench. The ESP32-S3 runs the alert logic, and the USB connection carries test commands and events. |
| Cellular modem and nano-SIM | The modem registered on a mobile network during a separate diagnostic test. Delivery of a real SMS is still unconfirmed. |
| Check-in and SOS buttons | Physical inputs P0 and P1 in `s3-pcf8574`. The default `s3-bench` uses the desktop buttons. |
| Optional motion sensor | PIR-SB312 on P2. Check the voltage levels before enabling motion monitoring. |
| Indicator, buzzer and backup battery | Green and red LEDs on P3 and P4, optional active-low buzzer on P5. Battery operation still needs separate work. |

Use the [PCF8574 wiring guide](pcf8574.md) and [printable breadboard map](../output/pdf/alarm-pcf8574.pdf) for the 400-point board. Automated tests use a model of the expander. The wiring still needs a bench test. The [archived MCP23008 and MCP23017 layouts](wiring.md) use different circuitry.

[Hardware requirements](bom.md) · [Antenna and USB connection steps](first-connection.png) · [Board connector map](first-connection-annotated.png)

## Test records

The [31 December breadboard measurements](breadboard-check-2026-12-31.md) cover two switches and two LEDs with the controller disconnected. The first powered test with the expander is pending.

The [PCF8574 installation report](pcf8574-board-check.md) records startup and USB checks without the expander attached.

The [USB stability report](usb-stability-2026-12-19.md) records the 30-minute run and timer recovery without a SIM.

- [First USB connection and modem identification](https://github.com/lapits/alarm/blob/pc-simulator/hardware/first-start-check.md)
- [USB firmware bench test](https://github.com/lapits/alarm/blob/pc-simulator/hardware/usb-bench-check.md)
- [Desktop app and board integration test](https://github.com/lapits/alarm/blob/pc-simulator/hardware/desktop-ui-check.md)
