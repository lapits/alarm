# USB bench test without a SIM

**November 15, 2026.** We installed the `s3-bench` firmware on a LILYGO T-A7670E-S3-Standard connected to COM8. The LTE antenna was attached. The test used USB power and no SIM, battery or external peripherals. The cellular modem was idle.

## Factory backup

Before flashing the board, we read all **16,777,216 bytes** into `hardware/backups/factory-s3-2026-11-15.bin`. The result from `esptool verify_flash` was `verify OK (digest matched)`. The backup and its checksum are stored locally for restoring the factory AT bridge and are excluded from Git.

Factory flash SHA-256:

```text
C616FD7B0ABACDB78245005DB90F91CB6E56DE39D03D33A7009C598C375EC085
```

The board reported an ESP32-S3 rev. 0.2 with 16 MB of flash and 2 MB of integrated PSRAM. Secure Boot and Flash Encryption were disabled.

## Build and installation

- `docker-test.ps1 test -e native` passed **137 of 137 tests** across 17 suites, including seven new USB bench checks.
- `docker-test.ps1 run -e s3-bench` succeeded with PlatformIO Espressif32 7.1.3 and Arduino ESP32 2.0.17. The build used 19,848 bytes of static RAM and reported a program size of 340,869 bytes.
- The installed `firmware.bin` had SHA-256 `6508CE3EAB5F4BB9D58FF5E80637F93A4867CBEA66D53F92555660EF60D79244`.
- We exported the images from Docker to `firmware/.pio/s3-bench-export/`. Using esptool 4.11.0, we wrote the bootloader at `0x0`, partition table at `0x8000`, boot_app0 at `0xe000` and application at `0x10000`. Write verification passed.

## Results on the board

| Scenario | Observed result |
| --- | --- |
| Read `state`, add a test administrator and run `con TEST` | The board responded and printed a clearly marked simulated text message. |
| Trigger `sos` and send `sms +70000000001 OK` | SOS raised an alert. The contact’s acknowledgment returned the device to monitoring. |
| Send a reply from an unknown number | The board ignored the reply. SOS stayed active. |
| Run `net off`, `con TEST` and `net on` | The message stayed queued while offline and appeared when the simulated network returned. |
| Advance by `wait 24h`, then press `ok` | The reminder started. Checking in canceled it. |
| Advance by `wait 24h` and `wait 15m`, then press `ok` | The inactivity alert started. Checking in cleared it. |
| Run `con CALL ON`, trigger SOS, use `answer` and send SMS `OK` | The simulated call, answer and acknowledgment worked. |
| Restart the board via RTS and run `con LIST` and `state` | The test contact survived the restart in NVS. Monitoring resumed. |

At the end of the run, calls and motion sensing were disabled and the alert was clear. One fictional administrator, `+70000000001`, remained in NVS for repeating the examples. COM8 was closed and available for the [USB console](../docs/usb-bench.md).

## Scope

The processor ran the actual alert logic. The test simulated communications and peripherals. It did not exercise cellular SMS or calls, Wi-Fi, physical buttons, the motion sensor, LEDs, the buzzer, battery charging or battery life. The run did not include a full power cut or a long-duration soak. Without a wall clock, the normal inactivity timer starts again after a reboot. The verified backup preserves the factory program.
