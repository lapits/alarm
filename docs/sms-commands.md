# SMS command reference

These are the commands understood by the alert firmware. On the USB bench, send them through the console or the simulated phone. On a device with working cellular delivery, the same commands are intended for the device’s SIM number. Commands are case-insensitive. A successful command returns a confirmation. An invalid command returns an explanation and a hint to use `HELP`.

The device accepts SMS commands from up to five saved contacts. It silently ignores unknown senders. Only contacts with the **administrator** role can change settings.

## Commands for all contacts

| Command | What it does | Example |
| --- | --- | --- |
| `HELP` | Lists available commands. | `HELP` |
| `STATUS` | Reports last activity, time until the reminder, power, battery, network signal, motion setting and pause state. | `STATUS` |
| `OK` | Acknowledges an active alert. The equivalent Cyrillic spelling is also accepted. | `OK` |
| `TEST` | Sends a test message to all contacts without placing a call. | `TEST` |
| `PAUSE` | Pauses activity monitoring for one hour to 30 days. Use `h` for hours or `d` for days. SOS remains available. | `PAUSE 3d`, `PAUSE 12h` |
| `RESUME` | Ends a pause early. Pressing the “I’m OK” button also ends it. | `RESUME` |
| `LIST` | Lists the number, name and role of each contact. | `LIST` |

## Administrator commands

| Command | What it does | Example |
| --- | --- | --- |
| `TIMEOUT` | Sets the inactivity threshold in hours, from 1 to 168. Default 24. | `TIMEOUT 36` |
| `GRACE` | Sets the reminder period in minutes, from 1 to 120. Default 15. | `GRACE 20` |
| `MOTION` | Enables or disables the optional motion input. It starts disabled. A check-in button press always counts. | `MOTION ON` |
| `ADD` | Adds or updates a contact. Syntax is `ADD number [ADMIN] [name]`. | `ADD +12025550123 ADMIN Alex` |
| `DEL` | Removes a contact. The last administrator must be retained. | `DEL +12025550124` |
| `CALL` | Enables or disables voice calls during an alert. Default off. | `CALL ON` |
| `SOUND` | Enables or disables the sound after an alert is sent. Default off. | `SOUND ON` |
| `HEARTBEAT` | Sends a device health message every 1 to 30 days, or disables it with `OFF`. | `HEARTBEAT 7` |
| `NAME` | Sets the device name used in messages, up to 20 characters. The factory default means “Alarm button.” | `NAME Home` |

## Contact numbers and names

Use an international phone number without spaces, such as `+12025550123`. The firmware also normalizes an 11-digit number beginning with `8` to the `+7` format. A contact name is optional and may contain up to 20 Latin or Cyrillic letters, digits and spaces. When a name is available, the acknowledgment identifies the contact by name.

Running `ADD` again for an existing number updates its role and, if supplied, its name. Omitting the name preserves the existing name. The last administrator cannot be demoted.

## First-time setup

Use the USB console at 115200 baud to add the first administrator. A new device accepts commands from the console before it has any trusted SMS senders.

```text
ADD +12025550123 ADMIN Alex
ADD +12025550124 Sam
NAME Home
TEST
```
