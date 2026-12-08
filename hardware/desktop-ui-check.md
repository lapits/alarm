# Desktop app and ESP32-S3 bench test

**November 15, 2026.** The ESP32-S3 raised an SOS alert, showed its outgoing message in the desktop phone window and accepted a simulated reply from a trusted contact. The same setup detected inactivity and released queued messages when its simulated network returned.

## Test setup

We updated `s3-bench` over COM8, writing only the application at `0x10000`. Esptool verified the write. NVS retained its settings. The full factory flash backup from the [first USB bench run](usb-bench-check.md) was kept.

Firmware image SHA-256: `9BD09808931600B3C11F19EBBBC74A3FC149E4FB0C137C5B2D6DEE0A5F24624A`.

## Results

| Check | Result |
| --- | --- |
| Automated firmware tests | **140 tests passed.** The suites covered JSON events, short and long SOS presses, separate motion pulses, motion stopping and reminder timing. |
| ESP32-S3 build | The build used 19,864 bytes of static RAM and reported a program size of 346,853 bytes. |
| SOS and check-in on the board | The board accepted the OK button. A short SOS press left monitoring active. Holding SOS raised an alert, displayed the message in the phone window and allowed the contact to acknowledge it. |
| Motion and absence | Repeated motion pulses registered as activity. When motion stopped, advancing the clock through both intervals triggered a reminder and then an inactivity alert. A check-in cleared the alert. |
| Network loss and recovery | The board queued messages during a simulated outage and released them when service returned. |
| USB disconnection | The desktop app cleared stale device state and disabled paid forwarding. |

We inspected the device window visually once. Subsequent Python checks, including `desktop/check_board.py` against the physical board, ran with both Tk windows withdrawn. They took no focus and used no mouse or keyboard. The run made no HTTP requests. It ended with COM8 closed, no active alert, the simulated network on and motion generation off.

## What this run establishes

The board made the alert decisions. The computer supplied button presses, sensor pulses and the recipient’s phone window. SMS.ru tests used mock HTTP responses and errors, without an API key, account funding or delivery to a phone. The optional paid transport uses the computer’s internet connection. Advancing the test clock checked the timing rules. A full day of continuous operation still needs a separate trial.
