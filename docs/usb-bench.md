# Test the board over USB

Run the alert logic on the ESP32-S3 and use a computer to press buttons, generate motion and read outgoing messages. This setup needs no SIM card, battery or external buttons. It uses the USB console for alerts.

## Physical input option

For the [PCF8574 assembly](../hardware/pcf8574.md), build [`s3-pcf8574`](../firmware/README.md#physical-controls-on-the-usb-bench). It keeps the local phone, clock sync, `state`, `snapshot`, `con`, `sms`, `net` and `answer`. Virtual presses, motion injection, time jumps and paid forwarding are blocked. Use the default `s3-bench` for the simulated scenarios below.

USB protocol 1 snapshots add a `pcf8574` object only in the physical build. It reports the 7-bit `address` in decimal, `online`, `pir_ready`, and `port` as the most recent 8-bit read or `null` during a fault. Bits 0 and 1 are active-low buttons, bit 2 is active-high motion, and bits 3–5 are active-low green, red and buzzer outputs. The remaining two bits should stay high. The counters `ok_count`, `sos_count` and `pir_count` track accepted button events and raw PIR rising edges after warmup since boot. The top-level `motion_enabled` flag controls whether confirmed movement counts as activity. It defaults to false.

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

## Timer recovery without a SIM

The board stores a timer checkpoint alongside the alert state in the `alarm-bench` NVS namespace. It saves the checkpoint every ten real minutes, on a button check-in, at the end of a time jump, and when a reminder, alert or pause starts. A restart restores the saved countdown, including a pause or the time already spent in the reminder. The first boot after upgrading from the old firmware can recover contacts and active alerts. The old format did not record the bench countdown.

The Windows app sends the PC's UTC time once per boot using `clock <Unix milliseconds>`. When both checkpoints have a PC time reference, the board adds the time missing since the last save. Time already counted since boot and virtual time jumps are excluded from this correction. A fresh check-in after boot takes precedence. Keep the PC clock accurate. The `clock_synced` field in a snapshot indicates whether the board has received the time.

Without a PC time reference, a restart can lose up to ten minutes of unsaved progress plus time without power. The board has no independent battery-backed clock. Repeated restarts before synchronization can extend that loss.

## Storage errors

If a settings write fails, the device rejects the change and keeps the previous contacts and thresholds. Repeat the command after storage recovers. If an alert or another state change cannot be saved, monitoring continues. The app displays **State not saved. Retrying. Keep power connected.** The `STATUS` reply also includes a warning. The firmware retries the latest state after 1, 2, 4, 8 and 16 seconds, then every 30 seconds. A new alert or acknowledgment triggers an immediate write. A restart before a successful write restores the last saved state, which may omit a new SOS or bring back a cleared alarm.

## Transport and board profile

The `SmsGateway` interface allows a future A7670E driver to replace the USB message transport. A Wi-Fi path would need its own recipient or service. Sending SMS over the internet requires a gateway account. The [desktop app](../desktop/README.md) has optional one-way forwarding through the PC.

The [LILYGO board profile](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/boards/esp32-s3-wroom-1-n16r2.json) specifies 16 MB of flash, 2 MB of QSPI PSRAM and hardware USB Serial/JTAG. Check the actual board with `esptool flash_id` before flashing.
