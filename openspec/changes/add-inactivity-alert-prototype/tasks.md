# Tasks

<!-- Stage 1 (groups 1–5) covers software and runs entirely on a PC without device hardware.
     Stage 2 (groups 6–7) covers the physical device.
     Stage 3 (groups 8–9) covers assembly and testing. -->

## 1. Stage 1 · Firmware structure

- [x] 1.1 Create a PlatformIO project in `firmware/` with `esp32` (Arduino-ESP32 on a board with A7670E) and `native` (Unity) environments. Verify that `pio run -e esp32` builds an empty sketch and `pio test -e native` passes a basic test.
- [x] 1.2 Define ports in `firmware/lib/alarm_core/` for `Clock` (monotonic and wall time), `Storage`, `SmsGateway` (send, receive, call and network status), `Indicator` (LED and buzzer) and `PowerMonitor`. Accept events from buttons, PIR, SMS and power. Verify that the core builds under `native` without Arduino headers.
- [x] 1.3 Add fake ports under `firmware/test/support/` with a controllable clock, memory, an outgoing SMS log and scripted inbound messages and network conditions. Run a sample test that advances the fake clock.
- [x] 1.4 Document the layout, build, flashing and tests in `firmware/README.md`. Verify the commands as written.

## 2. Stage 1 · Settings and SMS commands

- [x] 2.1 Implement settings for threshold, grace period, motion sensing, calls, sound after alert transmission, heartbeat, device name and up to five contacts with names and roles. Use the specified defaults and ranges and serialize with a schema version through `Storage`. Test defaults, range rejection, saving and loading (including Cyrillic names) and fallback to `UNCONFIGURED` on a version mismatch.
- [x] 2.2 Normalize international numbers to E.164, including `8…` → `+7…`. Validate names up to 20 UTF-8 characters and match senders by the last ten digits. Write table-driven tests for number formats, names and matching.
- [x] 2.3 Parse and execute all `remote-configuration` commands. Cover roles, names, repeated `ADD`, the five-contact limit, confirmation replies, error messages suggesting `HELP`, ignoring unknown numbers and preventing removal or demotion of the last `admin`. Cover each specification scenario with a test.
- [x] 2.4 Use the same handler for the USB console without checking the sender number. Reject SMS commands until an `admin` exists. Test the “New device” and “Adding the first administrator” scenarios.
- [x] 2.5 Write the command reference in `docs/sms-commands.md`. Test the `HELP` reply against the command list in the reference.

## 3. Stage 1 · Activity monitoring

- [x] 3.1 Debounce the buttons and measure hold duration. Accept a brief “I’m OK” press and an SOS hold of at least two seconds. Test short and long presses, bounce and a hold under two seconds.
- [x] 3.2 Confirm motion with two triggers within two minutes, always count button presses and implement the `MOTION` command. Test the “Activity sources” and “Motion confirmation” scenarios.
- [x] 3.3 Implement `MONITORING → PRE_ALERT → ALERT` and `PAUSED`, including the threshold, grace period, pre-alert cancellation, pause expiry, `RESUME`, button-based resumption and ignoring PIR while paused. Test every scenario in “Inactivity timer”, “Pre-alert and cancellation” and “Pausing monitoring”.
- [x] 3.4 Persist the last activity time at most once every ten minutes and immediately on state transitions. Restore the countdown on restart with and without wall time. Test “State recovery after restart” and the limit on write frequency.

## 4. Stage 1 · Alerts and outgoing queue

- [x] 4.1 Implement an outgoing queue with alerts ahead of replies and replies ahead of service messages. Allow up to three attempts at least one minute apart, retain messages while offline and evict service messages first on overflow. Test “Retrying failed transmissions”.
- [x] 4.2 Implement message templates for inactivity alerts, SOS, all-clear, acknowledgment, status and service notifications. Include all required fields within three UCS2 segments. Verify content and length with worst-case field values.
- [x] 4.3 Implement alerts to all contacts, immediate SOS even during an inactivity alert, repeats after 1 min, 10 min, 1 h, 3 h, 6 h and every 12 h thereafter, acknowledgment by Latin or Cyrillic `OK` with the contact name sent to others, a reply to `OK` without an alert, an all-clear on activity except for SOS, indicators and optional sound for active alerts and persistence and resumption after a restart. Test all `alert-delivery` scenarios except calling.
- [x] 4.4 After each alert round, call in contact order, allow 30 seconds per answer and stop at the first answer. Disable calls by default and skip them for `TEST`. Test “Calling contacts during an alert” with a fake gateway.

## 5. Stage 1 · Device health logic and end-to-end testing

- [x] 5.1 Detect mains outages longer than two minutes and power restoration, issue one warning at 20% charge and send a final message at 5%. Test “Power monitoring”, including a brief interruption.
- [x] 5.2 Report restart reasons and implement a heartbeat every seven days at noon with `HEARTBEAT OFF` support. Test “Startup notification” and “Periodic heartbeat”.
- [x] 5.3 Select indicator patterns for normal operation, no service, unconfigured, pre-alert, alert and low battery. Test the state-to-pattern mapping with a table.
- [x] 5.4 Write an end-to-end test with fakes covering 24 hours of inactivity → pre-alert → alert → 20 minutes offline → delivery → repeat → `OK` → button press. Check that the test passes and the fake gateway log matches expectations.

## 6. Stage 2 · Hardware and breadboard

- [ ] 6.1 Document the ESP32 and A7670E board (LilyGO T-A7670E-S3-Standard or equivalent), 18650 cell, illuminated green button, guarded red button, active buzzer, transistor, AM312 PIR, divider resistors and USB power supply in `hardware/bom.md`. Check each part against D1, D8 and D9 in `design.md`.
- [ ] 6.2 Test the SIM in a regular phone at the installation site. Verify incoming and outgoing texts and calls.
- [ ] 6.3 Document pin assignments in `hardware/wiring.md` for the buttons, buzzer, LED, PIR, 5 V detection divider and onboard battery voltage input. Check the manufacturer’s pinout for conflicts with modem, PSRAM and strapping pins.
- [ ] 6.4 Assemble the solderless breadboard and run a separate diagnostic sketch for each peripheral. Verify button readings, buzzer and LED operation, PIR triggers and plausible ADC voltages.

## 7. Stage 2 · Drivers (HAL) and integration

### Interim test without a SIM (added 15 November 2026)

- [x] Build a USB bench around the core with simulated messages, buttons and indicators, NVS and time skip commands. Run native tests.
- [x] Build the ESP32-S3 profile, back up factory flash, install the bench and verify scenarios on the board over USB. See `hardware/usb-bench-check.md`.
- [x] Document startup and limitations in `docs/usb-bench.md`. Live SMS, phone calls, Wi-Fi and external peripherals remain for later stages.

### Full hardware abstraction layer

- [ ] 7.1 Implement modem startup, registration, NITZ time, UCS2 SMS including long messages, notification-driven reception with deletion after reading and signal strength. Send and receive a live SMS with a console debug command and verify Cyrillic rendering.
- [ ] 7.2 Implement dialing, answer and timeout detection and hang-up. Call a test phone and verify classification of answered and unanswered calls.
- [ ] 7.3 Implement input handling (button interrupts and PIR), indication (LED patterns and buzzer) and power monitoring (5 V presence and battery curve calibration). Check events and readings with `DIAG` and verify battery readings against a multimeter within ±5%.
- [ ] 7.4 Implement NVS storage. Verify that settings changed through the console survive complete power removal, including battery removal.
- [ ] 7.5 Integrate the core, HAL, USB console, a 30-second watchdog and a once-per-minute `AT` check with modem or device restart in `main.cpp`. Verify a startup SMS with the restart reason. Use a debug command to stall the loop and confirm a restart within 60 seconds and a watchdog notification.
- [ ] 7.6 Enable power saving with an 80 MHz clock, light sleep, button and PIR wake-up and modem DRX. Measure battery current and record readings and estimated runtime in `hardware/power.md`. Verify an estimate of at least 48 hours and response to the first button press.
- [ ] 7.7 Write `docs/test-checklist.md` covering all specification scenarios and run it on the prototype with a live SIM. Use `TIMEOUT 1` and `GRACE 1` to shorten waits. Confirm all checks pass and track discrepancies as tasks.

## 8. Stage 3 · Enclosure and assembly

- [ ] 8.1 Transfer the breadboard circuit to a soldered board or secure connectors. Run `DIAG` and repeat the key checks in `docs/test-checklist.md`.
- [ ] 8.2 Build a 3D-printed enclosure or use a junction box. Put the buttons on top, protect SOS from accidental presses, keep the LED visible and provide openings for the buzzer, PIR, battery ventilation and USB. Verify easy button access and an audible pre-alert in the next room with the door closed.

## 9. Stage 3 · Trials and instructions

- [ ] 9.1 Log events during seven days of continuous home operation with real thresholds and contacts. Verify heartbeat receipt, investigate unexplained restarts and analyze and address false alerts.
- [ ] 9.2 Disconnect mains power for 48 hours. Check for power loss and restoration messages and verify continued responses to `STATUS`.
- [ ] 9.3 Simulate loss of cellular service during an alert using a metal box. Verify that the pre-alert sounds and the alert goes out when service returns.
- [ ] 9.4 Write `docs/user-guide.md` with a large-print page explaining buttons, beeps and flashes to the resident and a reference for contacts covering alert response and basic commands. Verify that someone unfamiliar with the project can cancel a pre-alert and acknowledge an alert using the guide.
- [ ] 9.5 Record trial results, revised defaults and possible follow-up changes (quiet hours, RTC, command PIN and Cyrillic command aliases). Add a “Trial results” section to `design.md` before archiving this change.
