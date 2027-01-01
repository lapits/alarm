# PCF8574 firmware on the ESP32-S3

**25 December 2026.** Installed `s3-pcf8574` on the LILYGO T-A7670E-S3-Standard over ESP-USB on COM8. The PCF8574 was absent. This test covers startup, USB and operation while the expander is unavailable. The [physical wiring and input tests](pcf8574.md) are pending.

## Installation and recovery

The prior USB firmware initially gave no reply. After an ESP32-S3 reset it reported monitoring, one contact and no active forwarding. The board ID matched the earlier backup record. The 16 MiB flash copy matched the device digest in the same bootloader session. Its application matched the [previous USB bench image](usb-stability-2026-12-19.md).

| Local file, excluded from Git | SHA-256 |
| --- | --- |
| `hardware/backups/before-pcf8574-20261225.bin` | `5fa966ce6ac04e4686bf1c08521d64f00af7163ee5e8f3aa6270d5948391dd3b` |
| `firmware/.pio/pcf8574-20261225/firmware.bin` | `96c6a42941d504ecf6b8204d44920856366bdd8fb9fb1e75abd7b522ce447b50` |

The installed bootloader and partition table already matched the build. Esptool 4.11.0 wrote 377,728 bytes at `0x10000` in `app0`. Both write verification and a separate `verify_flash` passed. The previous application for returning to the virtual bench is `firmware/.pio/timer-build/firmware.bin`. Its NVS namespace is `alarm-bench`. The physical build uses `alarm-pcf`.

## Observations

- The first snapshot showed no contacts in the new namespace. The hidden desktop app added the standard fictional administrator. The board entered monitoring with a 24-hour timeout and a 15-minute reminder interval.
- The app received seven successive monitoring snapshots. A second reset preserved the contact and settings. Reconnecting yielded 12 more snapshots over 8,202 ms of board time. The countdown decreased throughout both checks.
- The app showed address `0x20` offline and hid the virtual controls. The port sample was null. All three input counters stayed at zero. Motion monitoring and paid forwarding were off. There were no HTTP send attempts. COM8 was released.
