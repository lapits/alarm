# Spec Delta

## Purpose

Define how the device alerts contacts to a possible emergency, including alert types, message content, repeat notifications, acknowledgment and cancellation.

## ADDED Requirements

### Requirement: Inactivity alert
If the pre-alert expires without cancellation, the device SHALL send an SMS alert to every contact on the list (one to five numbers).

#### Scenario: Sending the alert
- **WHEN** the pre-alert grace period expires without activity and there are three contacts
- **THEN** each of the three contacts receives an SMS alert

### Requirement: SOS alert
Holding the SOS button for at least two seconds SHALL trigger an immediate SOS alert without a pre-alert. The device SHALL ignore shorter presses and SHALL confirm activation with a distinct sound.

#### Scenario: Holding SOS
- **WHEN** the resident holds the SOS button for two seconds
- **THEN** the device sounds a confirmation and immediately sends an SOS text to all contacts

#### Scenario: Accidental SOS press
- **WHEN** the SOS button is pressed for less than two seconds
- **THEN** no alert starts

#### Scenario: SOS during a pause
- **WHEN** monitoring is paused and the resident holds SOS for two seconds
- **THEN** the device sends the SOS alert as it would during normal monitoring

#### Scenario: SOS during an inactivity alert
- **WHEN** an inactivity alert is active and the resident holds SOS for two seconds
- **THEN** the alert changes to SOS, the device sends an SOS text to all contacts and the repeat schedule starts over

### Requirement: Alert message content
An SMS alert SHALL include the alert type (inactivity or SOS), device name, time of the last recorded activity, elapsed time since that activity, battery level, power source and acknowledgment instructions.

#### Scenario: Inactivity alert text
- **WHEN** the device sends an inactivity alert
- **THEN** the message includes all of these fields and the instruction “Reply OK to acknowledge.”

### Requirement: Retrying failed transmissions
If an SMS transmission fails for a particular contact, the device SHALL retry for that contact up to three times at intervals of at least one minute. If cellular service is unavailable, the device SHALL queue the messages and send them when service returns, giving alerts priority over other messages.

#### Scenario: Temporary transmission failure
- **WHEN** the first transmission attempt for a contact fails and the second succeeds
- **THEN** the contact receives one alert message

#### Scenario: No service when an alert occurs
- **WHEN** an alert occurs without cellular service and coverage returns 20 minutes later
- **THEN** the device sends the alert to all contacts before any other queued messages

### Requirement: Repeating an alert until acknowledgment
While an alert is active and unacknowledged, the device SHALL repeat the alert after progressively longer intervals of 1 minute, 10 minutes, 1 hour, 3 hours and 6 hours, then every 12 hours. Repeats continue indefinitely until acknowledgment or an all-clear. A contact acknowledges by texting `OK` from a listed number. Matching is case-insensitive and accepts Latin or Cyrillic letters.

#### Scenario: No acknowledgment
- **WHEN** the device sends the initial alert at time T and nobody responds
- **THEN** it sends repeats at T+1 min, T+11 min, T+1 h 11 min, T+4 h 11 min and T+10 h 11 min, then every 12 hours

#### Scenario: A contact acknowledges
- **WHEN** a contact replies `OK` to an active alert
- **THEN** repeats stop, the sender receives “Alert acknowledged. Other contacts notified.” and the device tells the others who acknowledged by name or, if unnamed, by number

#### Scenario: Acknowledgment without an alert
- **WHEN** a contact sends `OK` with no active alert
- **THEN** the device replies “No active alert.” and leaves its state unchanged

### Requirement: Active alert indication
During an active alert the LED SHALL flash rapidly so the device is easy to find even in the dark. After acknowledgment of an inactivity alert the LED SHALL keep flashing until the all-clear. Sound after transmission SHALL be optional and disabled by default. When enabled, the device plays a short series of beeps once a minute until acknowledgment.

#### Scenario: Sound disabled
- **WHEN** the alert has been sent and sound is disabled
- **THEN** the LED flashes and the device stays silent

#### Scenario: Sound enabled
- **WHEN** the alert has been sent, sound is enabled and nobody has acknowledged
- **THEN** a short series of beeps plays once a minute until acknowledgment, after which the sound stops and the LED keeps flashing until the all-clear

### Requirement: Clearing an inactivity alert
If the device records activity during an acknowledged or unacknowledged inactivity alert, it SHALL send all contacts an all-clear with the time of activity, stop repeats and alert indications and resume monitoring. Activity SHALL NOT clear an SOS alert. Only acknowledgment by a contact clears SOS and returns the device to monitoring.

#### Scenario: Resident checks in after an alert
- **WHEN** an inactivity alert is active and the resident presses “I’m OK”
- **THEN** all contacts receive “All clear: activity at HH:MM” with the actual activity time and repeats stop

#### Scenario: Button press after SOS
- **WHEN** an SOS alert is active and the resident presses “I’m OK”
- **THEN** the SOS alert remains active until a contact acknowledges

### Requirement: Calling contacts during an alert
When calling is enabled (disabled by default), the device SHALL call contacts in sequence after each round of alert texts, including the first round and all repeats. Each contact has up to 30 seconds to answer. Calling SHALL stop at the first answered call. Calls attract attention without playing a voice message. The `TEST` command never triggers a call.

#### Scenario: First contact does not answer
- **WHEN** calling is enabled, the first contact does not answer within 30 seconds and the second answers
- **THEN** the device calls the first contact, then the second and stops calling when the second answers

#### Scenario: Calling disabled
- **WHEN** calling is disabled and an alert occurs
- **THEN** the device sends only SMS messages
