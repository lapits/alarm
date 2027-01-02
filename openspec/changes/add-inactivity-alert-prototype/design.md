# Design

## Context

At the start of this project there was no code, hardware or existing specification. The “Why” section of `proposal.md` explains the motivation. The requirements live in `specs/`. Three constraints guide the design.

- One person is building a prototype for personal use. Readily available components, minimal soldering and the ability to debug without hardware matter.
- The device must work without internet access or Wi-Fi in the resident’s home. The cellular network and SMS provide the only external channel.
- Work proceeds in stages from software to hardware to trials. It must be possible to test the entire core on a PC before the board is available.

## Goals / Non-Goals

**Goals**
- A hardware-independent core with a target of 100% test coverage on a PC.
- A thin hardware abstraction layer (HAL) so a new board or modem requires changes only to the drivers.
- A compact assembly of a ready-made board and a few modules, avoiding custom PCB development.
- Retention of settings and countdown state across restarts and power and network outages.

**Non-Goals**
- A mobile app, a cloud server, a web interface or Wi-Fi configuration.
- A wearable version, GPS, fall detection with an accelerometer or voice messages during calls.
- A custom PCB, certification or volume production.
- PINs or encryption to protect SMS commands against sender spoofing. This prototype relies on checking the sender number.
- Quiet hours for nighttime pre-alerts. Consider these in a separate change after the trials.

## Decisions

### D1. ESP32 with an A7670E LTE Cat-1 modem and 2G fallback
Use a ready-made board such as the LilyGO T-A7670E with an ESP32, an A7670E modem, a SIM slot, an 18650 holder and a Li-ion charger.

- *Rationale.* Support for SMS and calls on LTE and 2G allows continued operation after a 2G shutdown. The onboard charger and battery holder reduce soldering.
- *ESP32 with SIM800L.* This option has many examples but requires 2G and a supply that can handle current peaks of up to 2 A. The risk of 2G shutdown rules it out.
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
- Use a 5 V USB supply and a protected 3000–3500 mAh 18650 backup cell with the onboard charging circuit.
- Monitor mains presence through a divider from the 5 V line to a GPIO or use a dedicated board pin. Measure charge with a battery voltage divider and ADC.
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

## Open Questions

- Which carrier provides reliable service at the installation site? Check coverage at the resident’s home.
- Should the enclosure be 3D-printed or made from a junction box? This choice does not affect the logic or specifications.
- Refine the default threshold, grace period and heartbeat frequency within the specified ranges after the seven-day trial.
