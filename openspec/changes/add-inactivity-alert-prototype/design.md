# Design

## Context

At the start of this project there was no code, hardware or existing specification. The “Why” section of `proposal.md` explains the motivation. The requirements live in `specs/`. Three constraints guide the design.

- One person is building a prototype for personal use. Readily available components, minimal soldering and the ability to debug without hardware matter.
- The device must work without internet access or Wi-Fi in the resident’s home. Cellular service and SMS provide the primary channel. On 15 November 2026 the team decided to test the core on the board without a SIM first, using a USB message emulator. A later phase should add a Wi-Fi notification channel.
- Work proceeds in stages from software to hardware to trials. It must be possible to test the entire core on a PC before the board is available.

## Goals / Non-Goals

**Goals**
- A hardware-independent core with a target of 100% test coverage on a PC.
- A thin hardware abstraction layer (HAL) so a new board or modem requires changes only to the drivers.
- A compact assembly of a ready-made board and a few modules, avoiding custom PCB development.
- Retention of settings and countdown state across restarts and power and network outages.

**Non-Goals**
- A mobile app, a dedicated cloud server, a web interface or Wi-Fi configuration. A later change may add Wi-Fi notifications. The choice of service remains open.
- A wearable version, GPS, fall detection with an accelerometer or voice messages during calls.
- A custom PCB, certification or volume production.
- PINs or encryption to protect SMS commands against sender spoofing. This prototype relies on checking the sender number.
- Quiet hours for nighttime pre-alerts. Consider these in a separate change after the trials.

## Decisions

### D1. ESP32 with an A7670E LTE Cat-1 modem and 2G fallback
The LilyGO T-A7670E-S3-Standard integrates an ESP32-S3, an A7670E-FASE modem, a SIM slot, an 18650 holder with battery protection (BMS) and a Li-ion charger.

- *Board choice.* LilyGO documents seamless USB-to-battery switching on the Standard series. A LilyGO developer reported in issue 238 of LilyGo-Modem-Series that the ESP32-WROVER T-A7670E resets when USB power is lost. Switching without a restart matters for reporting power failures. Unused camera pins also provide additional I/O.
- *Alternative modem.* LilyGO lists the A7670G-LLSE on the same board as supporting SMS, calls and more frequency bands.

- *Rationale.* Support for SMS and calls on LTE and 2G allows continued operation after a 2G shutdown. The onboard charger and battery holder reduce soldering.
- *ESP32 with SIM800L.* This option has many examples but requires 2G and a supply that can handle current peaks of up to 2 A. The risk of 2G shutdown rules it out.
- *Arduino Uno or Mega with a GSM shield.* Preinstalled connectors save little work because the buttons and sensors need the same wiring. Common shields support only 2G, the battery and charger require a separate assembly, and fitting the C++17 core in 2–8 KB of RAM would require a rewrite. This option was rejected.
- *Wi-Fi and a Telegram bot.* This option works without a SIM. The resident may lack Wi-Fi and a router may shut down before the device during a power outage, ruling it out as the primary channel.
- *STM32 or nRF with a separate modem.* Finer control over energy use would require more development work than the prototype can justify.

### D2. PlatformIO, Arduino-ESP32 and a standard C++17 core
The initial `platformio.ini` defines `esp32` for the device and `native` for Unity tests on a PC.

- *Rationale.* Arduino-ESP32 provides NVS, UART and a watchdog. TinyGSM or a fork supporting A7670 can control the modem. PlatformIO can run the same core sources on a PC.
- *ESP-IDF.* It offers more control but takes longer to set up. Arduino-ESP32 can call individual ESP-IDF APIs when needed.
- *MicroPython.* Fast initial development comes with limitations for long continuous runs, memory use and PC testing. This option was rejected.

### D3. Ports and adapters around a finite-state machine

```
                +------------------ lib/core (C++17, no Arduino) ---------------------+
  Inputs  ----> | ActivityDetector --> Monitor (FSM) --> AlertPolicy --> Outbox       | ----> SmsGateway
  (buttons, PIR)|       ^                  |    ^                           |         |       (modem)
  Clock   ----> |       |              Config   CommandProcessor <----------+-- Incoming SMS
  Power   ----> | HealthMonitor ---------------------------------------> Outbox       | ----> Indicator
  Storage <---> | State and settings persist through the Storage interface            |       (LED, buzzer)
                +---------------------------------------------------------------------+
                  src/hal/*     ESP32 and A7670E implementations
                  test/fakes/*  Fake ports for native tests
```

The state machine uses `UNCONFIGURED → MONITORING ⇄ PRE_ALERT → ALERT(INACTIVITY|SOS)` and `PAUSED`. The nonblocking core accepts button, motion, incoming SMS and power events plus periodic `tick(now)` calls. It queues messages and issues indicator commands. Each specification scenario becomes a deterministic test. For example, advance a fake clock by 24 hours and expect `PRE_ALERT`.

- *Alternative.* Putting logic directly in `loop()` with `delay()` would make hardware-free testing impractical and changes error-prone. This option was rejected.

### D4. Monotonic time for intervals and network time for timestamps
- A monotonic clock (`millis()` or `esp_timer`) measures the inactivity threshold, grace period, repeat delays and PIR confirmation window independently of wall clock adjustments.
- The modem obtains wall time through NITZ (`AT+CTZU=1`, `AT+CCLK?`). The core uses it for message timestamps, the noon heartbeat and countdown recovery after restarts.
- After a restart without wall time the countdown starts at power-up (see `activity-monitoring`). A dedicated DS3231 real-time clock is outside the prototype scope. Consider it in a separate change if NITZ proves unreliable in trials.

### D5. Versioned NVS storage with limited write frequency
- One versioned structure stores settings and contacts. A version mismatch loads defaults and puts the device into `UNCONFIGURED`.
- The device writes the last activity time at most once every ten minutes during normal monitoring and immediately on state changes such as alerts, pauses and all-clears. This limits flash wear in PIR mode. With a valid time reference, a restart can shorten the countdown by up to ten minutes, bringing an alert forward without delaying it.
- Active alerts persist separately so a restart during an alert can resume it even after the in-memory queue is lost.

### D6. Short UCS2 messages and normalized numbers
- Use English message templates and preserve Unicode names with UCS2 support. A single UCS2 segment carries up to 70 characters. Longer messages use concatenated segments. Keep templates within two to three segments.
- Store international numbers in E.164 form (`+` and 8–15 digits). Normalize Russian `8XXXXXXXXXX` input to `+7XXXXXXXXXX`. Match incoming senders by the last ten digits or all digits if shorter. This handles replies in national format. The design assumes a low risk of shared suffixes across countries in a five-contact list.
- Store contact names of up to 20 Cyrillic or Latin characters in UTF-8. Count characters independently of byte length.
- Parse commands case-insensitively. Accept `OK` in both Latin and Cyrillic characters.

### D7. Priority-based outgoing queue
Alerts and all-clear messages take priority over command replies, which in turn take priority over power, startup and heartbeat notifications. Allow up to three attempts per recipient at least a minute apart. Hold outgoing messages while offline. Evict service notifications first when the bounded queue fills.

### D8. Power and battery runtime
- Use a 5 V USB supply and a 3000–3500 mAh 18650 backup cell with the onboard charging circuit and protection (BMS).
- Monitor mains presence through a divider from the 5 V line to a GPIO and measure battery charge with the onboard voltage divider and ADC.
- Run the ESP32 at 80 MHz with light sleep and button and PIR wake-up. Use DRX while the modem is idle. The design target of about 40 mA would yield over 70 hours from 3000 mAh, above the 48-hour requirement. Measure actual current in stage 2.

### D9. Peripherals
- Use a large, illuminated green 30 mm arcade button for “I’m OK”. Its LED doubles as the status indicator.
- Use a red recessed SOS button or a hinged guard and require a two-second hold to prevent accidental activation.
- Drive an active buzzer through a transistor switch.
- Use an optional low-power 3.3 V AM312 or HC-SR501 PIR sensor. Enable it with `MOTION ON`. Button presses always count regardless of the sensor setting.
- The core handles software debouncing and hold duration.

### D10. Fault recovery
- The main loop feeds the ESP32 task watchdog, which has a 30-second timeout.
- Test the modem with `AT` once a minute. After several consecutive failures, restart the modem via PWRKEY/RESET. If that fails, restart the entire device.
- Include the restart reason from `esp_reset_reason()` in the startup message.

### D11. Stages
The stages correspond to the task groups in `tasks.md`.

1. **Software.** Implement the core, fake ports and tests on a PC.
2. **Device.** Assemble the breadboard, implement the HAL, integrate the core and measure current.
3. **Assembly and testing.** Fit the enclosure, complete a seven-day continuous trial and write instructions.

Stages 1 and 2 can overlap.

## Risks / Trade-offs

- **Carrier incompatibility or failed LTE calls without VoLTE.** Test SMS and calling with the SIM at the start of stage 2. The A7670E supports 2G fallback. Disable optional calls if needed.
- **SIM inactivity or depleted credit.** A weekly heartbeat generates regular traffic and lets contacts check that the device is running. Balance checks via USSD in `STATUS` are outside scope.
- **Spoofed sender number.** The prototype accepts this risk (see Non-Goals). Consider a PIN for future commands.
- **False alert after a missed check-in.** Use the audible pre-alert, a suitable threshold (24–36 hours) and optional motion sensing (`MOTION ON`).
- **Missed alert due to a pet or moving curtain.** Require two triggers within a confirmation window and position the sensor carefully. The user guide should recommend `MOTION OFF` for households with pets.
- **Silent failure due to battery depletion or hardware damage.** Provide power notifications, a final warning at 5%, a heartbeat and a watchdog.
- **Nighttime pre-alerts may startle the resident.** The prototype accepts this risk. Revisit quiet hours after testing.
- **Li-ion safety.** Use protected 18650 cells and the board’s charging circuit. Keep the ventilated enclosure away from heat sources.
- **Flash wear.** Limit write frequency as described in D5.

## Migration Plan

This is a new project with no existing installation to migrate. Commission the device as follows.

1. Flash the firmware over USB (`pio run -e esp32 -t upload`).
2. Add the administrator and contacts and set the name and threshold through the USB console.
3. Send `TEST` and check that every contact receives a test message.
4. Install the device at the resident’s home and check local service with `STATUS`.

To roll back, flash the previous build. NVS retains settings if the schema version is unchanged (D5).

## Stage 1 implementation notes

The following decisions arose during core development.

- **Docker builds and tests.** Smart App Control on the development PC blocked unsigned MinGW libraries, preventing local native test builds. Tests and firmware builds run in a Linux container (`firmware/tools/Dockerfile`, `docker-test.ps1`). The core uses the namespace `alarmcore` because `alarm` conflicts with the POSIX `alarm()` function in the ESP32 toolchain.
- **Wall time.** Store the offset between UTC and monotonic time with millisecond precision. Update it only when the discrepancy exceeds two seconds. Second-resolution network time otherwise caused jitter after a restart, such as 11:59 in place of 12:00.
- **Last activity in messages.** Report the actual last recorded activity. The threshold may start later at the end of a pause or on initial setup. After a pause, alerts still report the full period since the resident last checked in.
- **Acknowledging SOS** restores monitoring with the full threshold even if the grace period had already expired. Otherwise the device could fail to raise a later inactivity alert.
- **Repeating `ADD` without a name** preserves the existing contact name. Each command specifies the role anew.
- **Pauses and alerts are independent.** Issuing `PAUSE` during an alert leaves it active. Repeats continue until acknowledgment or an all-clear.
- **Unconfigured devices** wait for the first administrator before starting a full monitoring period.
- **Battery warnings** require a confirmed mains outage lasting longer than two minutes.
- **A fresh alert round** supersedes the previous unsent round in the queue. Contacts receive one current message after a long outage.

## Notes before stage 2

- **PC simulator.** The simulator in `firmware/sim` uses the `sim` environment and starts via `firmware/tools/sim.ps1`. The same core runs with fake test ports, keyboard commands and virtual time. It allows testing behavior without a board and is outside the original task list.
- **Board change to T-A7670E-S3-Standard** (D1). At this stage the `esp32` environment in `platformio.ini` still targeted ESP32-WROVER. Group 7 begins by targeting the ESP32-S3 with 16 MB flash and 2 MB PSRAM. Use the LilyGO S3-Standard documentation for the pin map in `hardware/wiring.md` (task 6.3). The modem uses GPIO4–7 and GPIO46 and the SD card uses GPIO10–13.
- **Battery switchover.** Test LilyGO’s claim of seamless switching after debugging the USB-powered assembly and before fitting the enclosure. Unplugging the charger should trigger a power loss notice without restarting the board. If a reset occurs the core can recover (D5).
- **Onboard battery protection.** The BMS requires a USB-C connection to ESP-USB to activate power from a newly inserted battery. After full discharge the device will restart only when mains power returns. Document this limitation in task 9.4.
- **Power supply.** LilyGO documentation calls for 2 A peaks without the voltage falling below 5 V. A voltage drop can shut down the board.
- **Solderless prototype.** The proposed assembly uses preinstalled pin headers and flat terminal leads for the arcade buttons. Soldering can wait until stage 3 (task 8.1).
- **Battery voltage.** The onboard circuit measures voltage on GPIO8. Detect 5 V with an external divider on the header’s `VBUS` pin. LilyGO documents the same voltage there as at USB-C.

## Interim USB bench decision of 15 November 2026

The first ESP32-S3 run uses the core without a SIM, battery or external buttons. The `s3-bench` profile connects it to simulated SMS and calls over USB, virtual inputs, an indicator log and NVS. The `wait` command advances time in small steps to keep USB responsive. All messages and calls are marked as simulated and remain local. Command length and the incoming queue are bounded.

Test settings use the separate `alarm-bench` namespace. The initial bench had no wall time and could not test countdown or pause recovery after power loss. Settings and active alerts persist. Battery level and signal strength are unknown. The bench assumes USB power without measuring it.

The future cellular SMS adapter will implement the existing `SmsGateway` interface. Wi-Fi notifications require a separate decision on the service and notification type. Internet SMS needs an SMS gateway, while app notifications require a different adapter. The USB bench can proceed independently and leaves the full HAL tasks 7.1–7.7 open.

## Open Questions

- Which carrier provides reliable service at the installation site? Check coverage at the resident’s home.
- Should the enclosure be 3D-printed or made from a junction box? This choice does not affect the logic or specifications.
- Refine the default threshold, grace period and heartbeat frequency within the specified ranges after the seven-day trial.
