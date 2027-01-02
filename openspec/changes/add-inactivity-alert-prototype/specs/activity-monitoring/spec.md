# Spec Delta

## Purpose

Define which events count as a check-in, how the device measures inactivity and how the resident can cancel a pending alert before contacts receive it.

## ADDED Requirements

### Requirement: Activity sources
The device SHALL always count a press of the “I’m OK” button as activity because the resident checks in directly. It SHALL offer a configurable motion sensor as an additional source of activity. The sensor is disabled by default.

#### Scenario: Button press
- **WHEN** the resident briefly presses “I’m OK”
- **THEN** the device records activity, resets the inactivity timer and confirms the press with a short beep and an LED flash

#### Scenario: Button press with motion sensing enabled
- **WHEN** the motion sensor is enabled, a pre-alert is in progress and the resident presses “I’m OK”
- **THEN** the device cancels the pre-alert just as it would with the sensor disabled

#### Scenario: Motion sensing disabled
- **WHEN** the motion sensor triggers while disabled
- **THEN** the device records no activity and the timer continues without resetting

#### Scenario: Motion sensing enabled
- **WHEN** the motion sensor is enabled and motion is confirmed
- **THEN** the device records activity and resets the timer

### Requirement: Motion confirmation
When motion sensing is enabled, the device SHALL count motion as activity only after at least two sensor triggers within the confirmation window (two minutes by default). A single spurious trigger cannot reset the timer.

#### Scenario: Single trigger
- **WHEN** the motion sensor triggers once and does not trigger again during the confirmation window
- **THEN** the device records no activity

#### Scenario: Confirmed motion
- **WHEN** the motion sensor triggers twice within the confirmation window
- **THEN** the device records activity at the time of the second trigger

### Requirement: Inactivity timer
The device SHALL track elapsed time since the last recorded activity. When that time reaches the inactivity threshold, the device SHALL enter the pre-alert state. The threshold defaults to 24 hours and can range from one hour to seven days.

#### Scenario: Below the threshold
- **WHEN** less than the threshold interval has passed since the last activity
- **THEN** the device continues monitoring without sending messages

#### Scenario: Threshold reached
- **WHEN** the time since the last activity equals the threshold
- **THEN** the device enters the pre-alert state

### Requirement: Pre-alert and cancellation
During the pre-alert the device SHALL beep intermittently and flash the LED rapidly throughout the grace period (15 minutes by default, configurable from 1 to 120 minutes). Any activity recorded during this period SHALL cancel the pre-alert and reset the timer. If the grace period expires without activity, the device SHALL raise an alert (see `alert-delivery`).

#### Scenario: Resident cancels the pre-alert
- **WHEN** the resident presses “I’m OK” during a pre-alert
- **THEN** the beeping and flashing stop, the timer resets and the device sends no alert

#### Scenario: Pre-alert expires
- **WHEN** the grace period expires without recorded activity
- **THEN** the device raises an inactivity alert

### Requirement: Pausing monitoring
The device SHALL support a timed pause of up to 30 days, for example when the resident is away. While paused, the inactivity timer stops and the device ignores motion triggers. The pause SHALL end when the specified time expires, a resume command arrives or the resident presses “I’m OK”. At the end of a pause the timer SHALL restart with the full threshold interval.

#### Scenario: Pause expires
- **WHEN** the specified pause ends
- **THEN** the device resumes monitoring and starts a full threshold interval from the end of the pause

#### Scenario: Resident returns early
- **WHEN** the resident presses “I’m OK” while monitoring is paused
- **THEN** the device ends the pause and resumes monitoring with the full threshold interval

#### Scenario: Motion during a pause
- **WHEN** the motion sensor triggers while monitoring is paused
- **THEN** the pause remains in effect and the device records no activity

### Requirement: State recovery after restart
The device SHALL store the last activity time and pause state in nonvolatile memory. After a restart, the device SHALL use the saved time to restore the countdown if the current time is known. If the current time is unknown, the device SHALL start a full threshold interval at power-up.

#### Scenario: Restart with known time
- **WHEN** the device restarts, the last activity occurred 10 hours ago, the threshold is 24 hours and the device obtains the current time
- **THEN** 14 hours remain until the pre-alert

#### Scenario: Restart without a time source
- **WHEN** the device restarts and cannot obtain the current time
- **THEN** it counts a full threshold interval from power-up
