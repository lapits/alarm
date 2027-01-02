# Spec Delta

## Purpose

Allow relatives to configure the device and check its status remotely by SMS. Use the USB console for initial setup at the resident’s home.

## ADDED Requirements

### Requirement: Trusted numbers and roles
The device SHALL accept SMS commands only from listed numbers. Each contact SHALL have either the `admin` role or the regular contact role. The device SHALL restrict commands that change settings or contacts to administrators. The list SHALL include at least one `admin`.

#### Scenario: Command from an unknown number
- **WHEN** an SMS command arrives from a number outside the contact list
- **THEN** the device ignores the command and sends no reply

#### Scenario: Regular contact tries to change the threshold
- **WHEN** a regular contact sends `TIMEOUT 12`
- **THEN** the threshold stays unchanged and the device replies that only administrators may use this command

#### Scenario: Removing the last administrator
- **WHEN** the only administrator sends `DEL` with their own number
- **THEN** the device refuses and explains that at least one administrator is required

### Requirement: Contact numbers and names
The list SHALL hold at most five contacts. The device SHALL store numbers in international format (`+` and 8 to 15 digits) and support numbers from any country. It SHALL accept a Russian number in the form `8XXXXXXXXXX` and normalize it to `+7XXXXXXXXXX`. It SHALL recognize an incoming SMS from a listed contact even when the sender number uses national format. Each contact SHALL support an optional name of up to 20 characters consisting of Cyrillic or Latin letters, digits and spaces. Messages identify a contact by name when available and by number otherwise.

#### Scenario: International number
- **WHEN** an administrator sends `ADD +4915112345678 Anna`
- **THEN** the device adds the contact with the number `+4915112345678` and the name “Anna”

#### Scenario: Russian number with a leading 8
- **WHEN** an administrator sends `ADD 89001234567`
- **THEN** the device saves `+79001234567` without a name

#### Scenario: Sender in national format
- **WHEN** the list contains `+79001234567` and an SMS arrives from `89001234567`
- **THEN** the device recognizes that contact

#### Scenario: Sixth contact
- **WHEN** there are already five contacts and an administrator sends `ADD` with a new number
- **THEN** the device declines the addition and reports the five-contact limit

#### Scenario: Adding an existing contact
- **WHEN** an administrator sends `ADD` with a number already on the list
- **THEN** the device updates the existing contact’s role and name without creating a duplicate or demoting the last administrator

### Requirement: SMS command set
The device SHALL support the following case-insensitive commands.

| Command | Allowed sender | Action |
|---|---|---|
| `HELP` | Any contact | Show a short command list |
| `STATUS` | Any contact | Report the current state, last activity, time to pre-alert, power source, charge, signal strength, motion sensor setting and pause status |
| `OK` | Any contact | Acknowledge the active alert |
| `TEST` | Any contact | Text all contacts a message marked “TEST” without calling |
| `PAUSE <N>h` / `PAUSE <N>d` | Any contact | Pause monitoring for N hours or days |
| `RESUME` | Any contact | End the pause |
| `LIST` | Any contact | List contact numbers, names and roles |
| `TIMEOUT <hours>` | admin | Set the inactivity threshold |
| `GRACE <minutes>` | admin | Set the pre-alert grace period |
| `MOTION ON\|OFF` | admin | Enable or disable motion as an additional activity source. It defaults to off. Button presses always count |
| `ADD <number> [ADMIN] [name]` | admin | Add or update a contact |
| `DEL <number>` | admin | Remove a contact |
| `CALL ON\|OFF` | admin | Enable or disable alert calls |
| `SOUND ON\|OFF` | admin | Enable or disable sound after sending an alert (off by default) |
| `HEARTBEAT <days>\|OFF` | admin | Set the heartbeat interval to 1–30 days or disable it |
| `NAME <text>` | admin | Set the device name used in messages. Up to 20 characters with the same rules as contact names. The default is “Alarm button” |

#### Scenario: Status request
- **WHEN** a contact sends `status`
- **THEN** the device replies with all status fields

#### Scenario: Pausing monitoring
- **WHEN** a contact sends `PAUSE 3d`
- **THEN** the device pauses monitoring for three days and replies to the sender with the end time without messaging other contacts

### Requirement: Command confirmations and errors
For every successful command the device SHALL send the sender a confirmation with the new value. For an unknown command or invalid argument it SHALL explain the error and suggest `HELP`. Settings SHALL remain unchanged on error.

#### Scenario: Valid threshold change
- **WHEN** an administrator sends `TIMEOUT 36`
- **THEN** the threshold becomes 36 hours and the device replies “Timeout: 36 h”

#### Scenario: Value out of range
- **WHEN** an administrator sends `TIMEOUT 500`
- **THEN** the threshold stays unchanged and the device replies with the allowed range

#### Scenario: Unknown command
- **WHEN** a contact sends `HELLO`
- **THEN** the device reports an unknown command and suggests `HELP`

### Requirement: Persistent settings
The device SHALL store all settings and contacts in nonvolatile memory so they survive a restart or complete loss of power.

#### Scenario: Settings after power loss
- **WHEN** an administrator sets the threshold to 36 hours and the device loses all power before restarting
- **THEN** the threshold is still 36 hours

### Requirement: Initial setup over the USB console
The device SHALL accept the same commands over the USB console without a phone number check because physical access is trusted. If the contact list is empty at startup, the device SHALL indicate this on the console and through the local indicator. It SHALL NOT accept SMS commands until the first `admin` has been added through the console.

#### Scenario: New device
- **WHEN** the device first starts with an empty contact list
- **THEN** it displays the unconfigured pattern and waits for USB console commands

#### Scenario: Adding the first administrator
- **WHEN** the operator enters `ADD +79001234567 ADMIN` on the USB console
- **THEN** the number becomes an administrator and the device accepts SMS commands from it
