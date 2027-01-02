# Spec Delta

## Purpose

Make power loss, cellular outages and firmware failures visible to the resident through local indicators and to contacts through SMS status reports.

## ADDED Requirements

### Requirement: Local status indicator
The LED SHALL use distinct patterns for normal operation, no cellular service, an unconfigured device, a pre-alert, an active alert and low battery.

#### Scenario: Loss of service
- **WHEN** the modem loses network registration
- **THEN** the LED switches to the no-service pattern and returns to normal when registration resumes

### Requirement: Startup notification
After every power-up or restart the device SHALL text administrators the reason for startup (power-on, watchdog or software reset) and the current status.

#### Scenario: Watchdog reset
- **WHEN** the firmware hangs and the watchdog resets the device
- **THEN** administrators receive an SMS with “device restarted (watchdog)” and the current status

### Requirement: Watchdog
If the main firmware loop stalls, the device SHALL restart automatically within 60 seconds.

#### Scenario: Firmware hang
- **WHEN** the main loop stops running
- **THEN** the device restarts within 60 seconds and resumes monitoring

### Requirement: Power monitoring
The device SHALL distinguish mains power from battery power. If mains power is absent for more than two minutes, the device SHALL notify administrators. It SHALL send a separate message when power returns. On battery power the device SHALL issue one warning at or below 20% charge and send a final message at or below 5% before shutting down.

#### Scenario: Power outage
- **WHEN** mains power fails for ten minutes
- **THEN** after two minutes administrators receive a message reporting mains failure and the remaining battery percentage, followed by a power restoration notice when mains power returns

#### Scenario: Brief power interruption
- **WHEN** mains power fails for 30 seconds
- **THEN** the device sends no messages

#### Scenario: Battery running low
- **WHEN** the device is on battery power and the charge drops to 20%
- **THEN** administrators receive one low battery warning

### Requirement: Battery runtime
With a fully charged battery and normal cellular service, the device SHALL continue monitoring without mains power for at least 48 hours.

#### Scenario: Two days without mains power
- **WHEN** a device with a full battery loses mains power for 48 hours
- **THEN** it continues monitoring and remains able to send an alert throughout that period

### Requirement: Periodic heartbeat
The device SHALL periodically send administrators a short message confirming operation and reporting status. The default interval is seven days, with delivery at noon local time. This lets contacts notice when the device falls silent. The `HEARTBEAT OFF` command SHALL disable these messages.

#### Scenario: Scheduled heartbeat
- **WHEN** seven days have passed since the last heartbeat and the local time reaches noon
- **THEN** administrators receive a “device running” message with the current status

#### Scenario: Heartbeat disabled
- **WHEN** an administrator sends `HEARTBEAT OFF`
- **THEN** periodic messages stop and all other notifications remain active

### Requirement: Operation without cellular service
During a cellular outage the device SHALL continue to track activity, run the inactivity timer, issue local pre-alerts and queue outgoing messages (see `alert-delivery`).

#### Scenario: Pre-alert without service
- **WHEN** the inactivity threshold is reached during a cellular outage
- **THEN** the device still beeps and flashes for the pre-alert and sends any resulting alert once service returns
