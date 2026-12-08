# First power-on and modem identification

**November 15, 2026.** The LILYGO board ran its factory firmware with the white LTE antenna connected and power from the computer over USB. The SIM slot and battery connector were empty. We left the modem settings as supplied.

| Check | Observation |
| --- | --- |
| USB connection | Windows assigned COM8 to Espressif USB Serial/JTAG (`VID_303A&PID_1001`). The port number can change on reconnect. |
| Controller boot log | `ESP-ROM:esp32s3-20210327`, `Start Sketch` and `Modem responded at rate:115200` appeared in the log. |
| Factory program | The serial terminal accepted AT commands at 115200 baud with CR+LF line endings. |
| `AT` | `OK` confirmed communication with the modem. |
| `AT+CGMM` | `A7670E-FASE` followed by `OK` confirmed the modem variant. |
| `AT+CPIN?` | `+CME ERROR: SIM not inserted` matched the empty SIM slot. |

The initial log included a `USB_UART_CHIP_RESET` event and a second boot. All three diagnostics then returned the expected responses. The run did not measure long-term power stability. We closed COM8 after the test.

## What followed

The SIM had worked in a phone. We left it out for the first USB bench run so we could exercise the alert logic and simulate buttons, indicators and messages on the computer. Cellular registration, SMS delivery and calls needed separate tests. A Wi-Fi notification channel was also under consideration.

The project firmware was a stub at first power-on. The older `esp32` profile targets the ESP32-WROVER. For this ESP32-S3 board, we used `s3-bench`. Later that day we backed up and verified the entire factory flash, then installed the USB bench firmware. The [USB bench report](usb-bench-check.md) records the backup and the first test run.
