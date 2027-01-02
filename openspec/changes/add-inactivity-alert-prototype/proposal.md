# Proposal

## Why

People who live alone, especially older adults, may go undiscovered for days after a medical emergency or death. A smartphone needs charging, and users have to open and update apps. A simple standalone device at home could text relatives or neighbors after an extended period of inactivity so someone can check on the resident promptly. The immediate goal is to build a working prototype for personal use and test the idea in practice. Commercial development is outside the scope of this change.

## What Changes

The project starts from scratch and has three stages.

- **Stage 1 — Software without hardware.** Build a hardware-independent C++ library for the inactivity timer, local reminder, alerts, repeat notifications, all-clear messages, contacts, SMS command parsing and status reports. Run unit tests on a PC using PlatformIO `native` with fake modem, button and clock drivers.
- **Stage 2 — Device.** Assemble an ESP32 board with an LTE Cat-1/2G modem, “I’m OK” and SOS buttons, a buzzer, an LED, an optional PIR motion sensor, mains power and an 18650 backup cell on a breadboard. Implement hardware abstraction layer (HAL) drivers and integrate them with the stage 1 core.
- **Stage 3 — Assembly and testing.** Fit the enclosure, run continuously at home for at least seven days, test scenarios with a live SIM and write a short guide for the resident and their contacts.

The planned device will support the following behavior.

- Track activity through the “I’m OK” button at all times and through the motion sensor when enabled.
- Sound a local reminder and flash the LED after a configurable period of inactivity (24 hours by default). The resident can cancel this pre-alert by pressing the button. If the pre-alert expires, text all contacts.
- Send an immediate alert when the resident holds down SOS.
- Repeat alerts until a contact acknowledges by SMS. Send an all-clear when activity resumes after an inactivity alert.
- Report device health through restart, mains failure, low battery and periodic heartbeat notifications.
- Accept SMS commands from trusted numbers to set the threshold, manage contacts, pause monitoring while away, request status and run a test. Use the USB console for initial setup.

## Capabilities

### New Capabilities
- `activity-monitoring` covers the button and PIR inputs, inactivity timer, pre-alert and cancellation, away mode and state recovery after a restart.
- `alert-delivery` covers alerts by SMS and optional phone calls, SOS, repeats, acknowledgment by a contact, the all-clear when activity resumes and message content.
- `remote-configuration` covers trusted numbers, SMS commands for status, threshold, contacts, pause, tests and help, initial USB setup and persistent settings.
- `device-health` covers status indicators, startup, mains failure and low battery notifications, periodic heartbeats and operation without cellular service.

### Modified Capabilities
<!-- This project has no previous specifications. -->

## Impact

- **New code.** The `firmware/` PlatformIO project has an `esp32` environment for the device and `native` for tests. The proposed layout puts core logic in `lib/core/` and the HAL and entry point in `src/`.
- **New documentation.** The `hardware/` directory contains the parts list, wiring diagram and enclosure notes. The user guide belongs in `docs/`.
- **Dependencies.** PlatformIO, the Arduino framework for ESP32, a modem AT command library such as TinyGSM and the Unity testing framework.
- **External systems.** Cellular coverage and a SIM with SMS service and voice calls if dialing is enabled.
- **Limitations and risks.** This prototype has no medical certification and cannot replace emergency services. An exhausted battery or loss of cellular coverage can prevent transmission. Heartbeat and power notifications provide partial warning.
