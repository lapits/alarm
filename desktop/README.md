# Try the device and phone on a Windows PC

Double-click `start.cmd` in this folder. Two windows share one USB connection. The **device** window supplies buttons and motion. The **phone** window shows what a trusted contact would receive and lets you reply. The alert decisions run on the connected ESP32-S3. The prototype’s on-screen controls are in Russian. The actions below give their English meanings.

## Connect the board

1. Plug the board into the computer through **ESP-USB**. The USB bench firmware needs no SIM or battery. See the [USB setup](../docs/usb-bench.md) for the port and firmware.
2. Close any serial console using that port. Launch `start.cmd`, select the board’s COM port and use the connect control beside it. Windows assigned COM8 on our bench.
3. If the board has no saved contacts, the app adds a fictional administrator, `+70000000001`. Motion monitoring starts enabled, with nobody present in the simulated room.

Closing the device window closes both windows, releases the virtual SOS button and stops motion pulses. If you close only the phone window, press **F2** in the device window or use its phone button to bring it back.

## Try a missed check-in or an SOS

| Action | What to look for |
| --- | --- |
| Press the check-in button | The board records activity and restarts the normal timer. |
| Tap SOS, then try holding it for two seconds | A tap leaves monitoring active. A hold raises SOS and puts a message in the phone window. |
| Acknowledge with `OK` in the phone window | The simulated reply reaches the board and acknowledges the alert. |
| Select the option for a person moving | The board receives a motion pulse every six seconds. The second pulse confirms activity. |
| Select the option for an empty room | Pulses stop. The inactivity timer keeps counting. |
| With nobody present, advance by 24 hours, then 15 minutes | With the default settings, the first step starts the local reminder. The second raises the inactivity alert and shows a text in the phone window. |
| Turn off the simulated network and send `TEST` from the phone window | The response waits in the queue and appears when the network returns. |

The board keeps its configured intervals between runs. If someone changed them with an SMS command, use those intervals for the test. Wait for a time jump to finish before changing device state. Messages in the phone window come from the firmware and travel locally over USB at no charge.

## Optional forwarding to a real phone

Open **SMS.ru** in the phone window. Enter your own mobile number and an `api_id` from your provider account. Start with the API test. It uses `test=1` to check the API response without sending a message or spending credit. Live sending requires a working sender configuration and sufficient balance. [SMS.ru send API](https://sms.ru/api/send)

Enable paid forwarding in that dialog when ready. Each new outgoing device message can then be forwarded to the configured number over the computer’s internet connection. Texts received on your real phone cannot be used to reply to this bench. To acknowledge an alert, use `OK` or the input field in the simulated phone window.

- The key stays in memory until the app exits. Only the phone number and COM port are saved locally, in a file excluded from Git. On restart, the key must be entered again and paid forwarding starts off.
- The limit is one real send per minute and ten attempts per session. Older messages and messages blocked by the limit stay visible locally and are never forwarded automatically. A long message may be billed as several segments.
- A time jump or USB disconnection disables paid forwarding. Re-enable it manually when ready.
- Acceptance means the service took the request. Handset delivery needs separate confirmation. An uncertain network result is never retried automatically because the service may already have accepted the text.

## Run the app and its checks

Install Python with Tkinter and pyserial. On the bench PC, the launcher uses `%USERPROFILE%\.platformio\penv\Scripts\pythonw.exe`. On another machine with Python and Tk installed, run `pip install pyserial` and then `python desktop/app.py` from the repository root.

The GUI uses the `s3-bench` firmware’s `@ALARM` serial protocol. Each line contains a JSON event of type `snapshot`, `sms`, `call` or `reply`. JSON escaping preserves message text, including Cyrillic, quotes and line breaks. The text console remains available.

Run the desktop tests with the windows hidden:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -m unittest discover -s desktop -p 'test_*.py' -v
```

The board integration test, `python desktop/check_board.py`, needs exclusive access to COM8 and changes the board’s test state. It disables HTTP, keeps the windows hidden and exercises SOS, replies, motion, inactivity reminders and message queuing without desktop input. [Recorded bench results](../hardware/desktop-ui-check.md)
