# Context

The ESP32-S3 already emulates button presses and SMS over USB. On 15 November 2026 the user chose two windows connected to the physical board. The SMS.ru integration only needs to send messages to a phone. Replies through the service are optional. A search of the Alarm project memory in Cognee returned no relevant notes.

# Decisions

One Python/Tk application opens two independent windows that share a USB session. This avoids contention for the COM port. The board runs the existing core logic. The text console remains available. Lines prefixed with `@ALARM` carry JSON snapshots and complete messages, including embedded line breaks.

The SOS control sends press and release events. A short press does not trigger an alert. A virtual hold is limited to five seconds if USB disconnects. Presence generates one motion pulse every six seconds. Switching to absence stops the pulses and leaves the timer running. The normal 24-hour threshold and 15-minute grace period remain available along with time skipping. Skipping time disables paid forwarding until the user explicitly re-enables it, preventing repeat alerts from spending credit.

The phone window displays outgoing firmware messages and accepts local SMS replies from the selected contact. SMS.ru provides a separate outgoing channel over the PC’s internet connection. It uses neither the board’s modem nor its Wi-Fi. The process keeps the API key only in memory and never writes it to files, logs or Cognee. Requests use HTTPS POST. The app distinguishes service acceptance from delivery to the phone. It never automatically retries a request with an unknown outcome. The bench allows up to ten live send requests per run and one per minute.

# Risks / Trade-offs

The bench requires a connected PC. The app shows USB disconnection and never replays commands after reconnection. SMS.ru requires an API key, credit and an authorized sender under the service terms. Mock HTTP responses can test request and response handling without credentials. Live delivery requires a separate test.
