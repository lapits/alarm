## 1. Application and protocol

- [x] Add state snapshots, complete SMS events, SOS press and release events and periodic motion pulses.
- [x] Build two windows that share one USB session and obtain messages and state from the core on the board.
- [x] Add settings for one-way SMS.ru forwarding, a test request without delivery, in-memory key storage and spending limits.
- [x] Preserve the text console and document startup.

## 2. Verification

- [x] Run native tests and build the ESP32-S3 firmware. All 140 tests passed and the build succeeded.
- [x] Flash the updated application while preserving NVS and the existing full factory flash backup.
- [x] Test the application with hidden windows without interacting with the user’s desktop. Verify the complete exchange with the physical board.
- [x] Test SMS.ru using mock HTTP responses. Check POST, `test=1`, recipient-specific errors and unknown outcomes without retries.

No live API request or text delivery to a phone was attempted. These checks require the user to enter a key and a number in the app and remain outstanding.
