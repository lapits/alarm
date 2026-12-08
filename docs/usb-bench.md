# Test the board over USB

Run the alert logic on the ESP32-S3 and use a computer to press buttons, generate motion and read outgoing messages. This setup needs no SIM card, battery or external buttons. It uses the USB console for alerts.

## Connect and open the console

1. Locate the connector marked **ESP-USB**. With the ESP32 above the modem and the two USB ports facing right, ESP-USB is the upper port. Connect that port to the computer with a USB data cable. [Photo of the board and antenna](../site/assets/bench-board.webp)
2. A board still running factory firmware needs the `s3-bench` image. Before the first upload, read and verify all 16 MB of factory flash. Build with `.\firmware\tools\docker-test.ps1 run -e s3-bench` from the repository root. See the [firmware guide](../firmware/README.md) for upload instructions. The older `esp32` image targets a different processor.
3. On a board running the bench firmware, open PowerShell in the repository root and start the console:

   ```powershell
   .\firmware\tools\board-console.ps1
   ```

The script defaults to COM8. If Windows assigned COM9, for example, use `.\firmware\tools\board-console.ps1 -Port COM9`. Enter one command per line. Type `help` for commands, `state` for current status and `quit` to close the console.

## Raise SOS and acknowledge it

```text
con ADD +70000000001 ADMIN Test
con TEST
sos
```

Wait four seconds after `sos`. The console reports an SOS alert and marks the outgoing text as simulated. The number in this example is fictional. Now reply as that contact:

```text
sms +70000000001 OK
state
```

The device should return to monitoring. The console command `ok` simulates the resident pressing the check-in button. The SMS text `OK` tells the device that a trusted contact has acknowledged the alert. SOS requires the contact’s acknowledgment.

## Trigger a missed check-in

1. Type `ok` and wait one real second.
2. Enter `wait 24h`. Wait for the console to finish advancing time. With default settings, the board starts its local reminder.
3. To cancel the reminder, press `ok`. To see the escalation instead, enter `wait 15m` and wait for it to finish. The board raises an inactivity alert and prints the simulated text. Press `ok` to record activity and clear that alert.

Bench time also advances between commands. During a time jump you can use `state`, `help` or `stop`. Finish the jump before holding a virtual button. All notifications in this console stay on the bench.

## Other checks

| Command | Expected result |
| --- | --- |
| `net off` followed by `con TEST` | The simulated message waits in the queue. |
| `net on` | Queued messages appear in the console. |
| `sms +70000000002 STATUS` | A sender outside the contact list gets no response. |
| `con CALL ON` and then `answer` during an alert call | The first command enables simulated calls. The second answers the current one. |
| `con MOTION ON` followed by two `motion` pulses three seconds apart | The board records confirmed movement as activity. |
| `con HELP` | Lists device commands. See the [SMS command reference](sms-commands.md). |

## What runs on the board

The processor, USB connection, alarm logic and NVS storage for settings and contacts are real. This firmware simulates the cellular network, SMS, calls, buttons, motion sensor, LED and buzzer. It assumes USB power and does not measure battery charge or signal quality.

The bench has no wall clock. Settings and an active alert survive a restart, but the normal inactivity timer starts again. This test does not cover elapsed time without power or restoring a pause. The `alarm-bench` NVS namespace keeps bench settings separate.

The `SmsGateway` interface allows a future A7670E driver to replace the USB message transport. A Wi-Fi path would need its own recipient or service. Sending SMS over the internet requires a gateway account. The [desktop app](../desktop/README.md) has optional one-way forwarding through the PC.

The [LILYGO board profile](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/boards/esp32-s3-wroom-1-n16r2.json) specifies 16 MB of flash, 2 MB of QSPI PSRAM and hardware USB Serial/JTAG. Check the actual board with `esptool flash_id` before flashing.
