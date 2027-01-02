# Try the device and phone on a Windows PC

Double-click `start.cmd` in this folder. Two windows share one USB connection. The **device** window supplies buttons and motion. The **phone** window shows what a trusted contact would receive and lets you reply. The alert decisions run on the connected ESP32-S3. The app uses English controls. It displays incoming messages in the language used by the board.

## Physical controls with PCF8574

The app detects [`s3-pcf8574`](../hardware/pcf8574.md) when USB connects. The device window then shows the I²C address, link status, pin levels and counters instead of the virtual inputs and time jumps. The phone stays local. Hardware and virtual builds keep separate settings. The app adds a test administrator if the contact list is empty.

Release both physical buttons after power-up or bus recovery. Verify P2 with a meter before selecting **Monitor motion**. The switch becomes available once the sensor has had 30 seconds to warm up and P2 has gone low. The application preserves that setting across reconnects. A PIR pulse is visible even when motion monitoring is off. Two separate pulses within two minutes count as activity when enabled. Use the phone window to acknowledge SOS with `OK`.

## Connect the virtual bench

1. Plug the board into the computer through **ESP-USB**. The USB bench firmware needs no SIM or battery. See the [USB setup](../docs/usb-bench.md) for the port and firmware.
2. Close any serial console using that port. Launch `start.cmd`, select the board’s COM port and select **Connect**. Windows assigned COM8 on our bench.
3. If the board has no saved contacts, the app adds a fictional administrator, `+70000000001`. Motion monitoring starts enabled, with nobody present in the simulated room.

Closing the device window closes both windows, releases the virtual SOS button and stops motion pulses. If you close only the phone window, press **F2** in the device window or select **Phone** to bring it back.

## Try a missed check-in or an SOS

| Action | What to look for |
| --- | --- |
| Press **I’M OK** | The board records activity and restarts the normal timer. |
| Tap SOS, then try holding it for two seconds | A tap leaves monitoring active. A hold raises SOS and puts a message in the phone window. |
| Select **Acknowledge (OK)** in the phone window | The simulated reply reaches the board and acknowledges the alert. |
| Select **Someone is moving** | The board receives a motion pulse every six seconds. The second pulse confirms activity. |
| Select **Empty room** | Pulses stop. The inactivity timer keeps counting. |
| With **Empty room** selected, press **+ 24 hours**, then **+ 15 min** | With the default settings, the first step starts the local reminder. The second raises the inactivity alert and shows a text in the phone window. |
| Clear **Network on** and select **Test** in the phone window | The response waits in the queue and appears when the network returns. |

The board keeps its configured intervals between runs. If someone changed them with an SMS command, use those intervals for the test. Wait for a time jump to finish before changing device state. Messages in the phone window come from the firmware and travel locally over USB at no charge. The app supplies PC time over USB so the board can [restore the countdown after a restart](../docs/usb-bench.md#timer-recovery-without-a-sim).

## Optional forwarding to a real phone

Open **SMS.ru** in the phone window. Enter your own mobile number and an `api_id` from your provider account. Start with the API test. It uses `test=1` to check the API response without sending a message or spending credit. Live sending requires a working sender configuration and sufficient balance. [SMS.ru send API](https://sms.ru/api/send)

Enable paid forwarding in that dialog when ready. Each new outgoing device message can then be forwarded to the configured number over the computer’s internet connection. Texts received on your real phone cannot be used to reply to this bench. To acknowledge an alert, use `OK` or the input field in the simulated phone window.

- The key stays in memory until the app exits. Only the phone number and COM port are saved locally, in a file excluded from Git. On restart, the key must be entered again and paid forwarding starts off.
- The limit is one real send per minute and ten attempts per session. Older messages and messages blocked by the limit stay visible locally and are never forwarded automatically. A long message may be billed as several segments.
- A time jump, simulated network loss or USB disconnection turns forwarding off. After a jump, press the device check-in button. Restore the simulated network, wait for the queue to drain and return to normal monitoring before enabling forwarding again. A contact's SMS acknowledgment alone will not unlock it.
- The board confirms each new forwarding session. Only messages carrying the current session ID and an explicit `accelerated: false` flag can reach SMS.ru. Older firmware without these checks supports local testing only.
- Acceptance means the service took the request. Handset delivery needs separate confirmation. An uncertain network result is never retried automatically because the service may already have accepted the text.

## Run the app and its checks

Install Python with Tkinter and pyserial. On the bench PC, the launcher uses `%USERPROFILE%\.platformio\penv\Scripts\pythonw.exe`. On another machine with Python and Tk installed, run `pip install pyserial` and then `python desktop/app.py` from the repository root.

The GUI uses the `@ALARM` serial protocol on both USB firmware profiles. Each line contains a JSON event of type `snapshot`, `sms`, `call` or `reply`. JSON escaping preserves message text, including Cyrillic, quotes and line breaks. The app also handles `[ERROR]`, `[BUSY]`, `[I2C ERROR]` and `[NVS ERROR]` console messages, including the equivalent tags from earlier firmware.

Run the desktop tests with the windows hidden:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -m unittest discover -s desktop -p 'test_*.py' -v
```

### Hardware checks

The [19 December test report](../hardware/usb-stability-2026-12-19.md) covers the 30-minute continuous run, two real resets and five USB reconnects.

Run one check at a time from the repository root with the desktop app and serial console closed. Substitute your port for COM8. These checks use the USB bench firmware, simulated communications and no provider API. Use a configured test board with the default 24-hour and 15-minute intervals.

| Command | What it checks |
| --- | --- |
| `python desktop/check_board.py --port COM8` | Hidden windows exercise SOS, motion, time jumps, offline queues, the forwarding guard and five reconnects. This changes the test state and enables motion sensing. |
| `python desktop/check_restart.py --port COM8` | Starts a new countdown, advances it by ten virtual hours, resets the ESP32-S3 over RTS and checks recovery before and after the PC supplies time. Ends with a new check-in. |
| `python desktop/soak_board.py --port COM8 --seconds 1800` | Observes normal monitoring for 30 real minutes without time jumps or input events. It checks every snapshot against the board uptime and PC monotonic clock. |

For the continuous test, start with an empty simulated room, an online simulated network and enough time left before the reminder. Keep the PC awake. The script stops on a disconnect, a snapshot gap over six seconds, a clock discrepancy over two seconds, an unexpected alert or an inconsistent timer. Local logs in `desktop/.local/soak-*.jsonl` contain timings and counters only.
