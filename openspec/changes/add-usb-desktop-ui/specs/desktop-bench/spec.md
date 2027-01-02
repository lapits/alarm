## ADDED Requirements

### Requirement: Two windows backed by the physical board
The application SHALL open device and phone windows sharing one USB session with the ESP32-S3. The firmware SHALL supply state and outgoing messages. The UI MUST NOT duplicate alert rules.

#### Scenario: SOS and acknowledgment
- **WHEN** the user holds the on-screen SOS button for at least two seconds
- **THEN** the board raises an alert and its SMS appears in the phone window
- **WHEN** the user sends `OK` from the phone window as a registered contact
- **THEN** the core running on the board processes the reply

### Requirement: Motion and absence
Simulated presence SHALL generate individual sensor pulses and absence SHALL stop them. Time skipping SHALL run on the board and disable paid forwarding in the app.

#### Scenario: Resident leaves
- **WHEN** the user switches from present to absent
- **THEN** the timer continues from the last confirmed activity without triggering an immediate alert

### Requirement: One-way SMS.ru forwarding
The app SHALL allow users to explicitly enable HTTPS forwarding of new outgoing messages to a single configured number. It MUST NOT write the API key to disk or logs. It MUST NOT display server acceptance as confirmed delivery.

#### Scenario: Network errors and debugging costs
- **WHEN** the server response is lost
- **THEN** the app reports an unknown outcome and does not retry automatically
- **WHEN** the board begins skipping time or the USB session closes
- **THEN** paid forwarding stays disabled until manually enabled
