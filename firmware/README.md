# Alert firmware and simulator

The same C++17 alert logic runs on the ESP32-S3 board, in the desktop simulator and in native tests. Use the simulator to try a missed check-in without hardware. Use the USB bench to run that scenario on the actual processor.

| PlatformIO environment | Purpose |
| --- | --- |
| `s3-bench` (default) | USB bench on the LILYGO T-A7670E-S3-Standard. The board runs the alarm and stores settings. USB stands in for communications and peripherals. No SIM required. |
| `sim` | Interactive simulator on a computer. Time advances on command. |
| `native` | Automated tests with fake hardware interfaces. |
| `esp32` | Earlier stub for ESP32-WROVER boards. It is incompatible with the ESP32-S3 board used here. |

For a board already running the bench firmware, launch `desktop/start.cmd` and follow the [desktop guide](../desktop/README.md), or open the [USB text console](../docs/usb-bench.md). Both use the same serial port. Close one before opening the other.

## Run a scenario without a board

From the repository root, start an interactive session or run the supplied example:

```powershell
.\firmware\tools\sim.ps1
.\firmware\tools\sim.ps1 firmware\sim\scenarios\demo.txt
```

This example adds a fictional administrator, waits through the default inactivity threshold and reminder, acknowledges the alert from the simulated phone and checks in on the device:

```text
con ADD +12025550123 ADMIN Alex
wait 24h
wait 15m
sms +12025550123 OK
ok
```

| Simulator command | Action |
| --- | --- |
| `ok` | Press the check-in button briefly. |
| `sos [seconds]` | Hold SOS for the given duration. Default 3 seconds. |
| `motion` | Generate one motion sensor pulse. |
| `wait <duration>` | Advance the clock, for example `30s`, `10m`, `24h` or `7d`. |
| `sms <number> <text>` | Deliver a simulated incoming SMS to the device. |
| `con <command>` | Send a device console command. See the [command reference](../docs/sms-commands.md). |
| `net on`, `net off`, `signal <0-100>` | Set network availability or signal strength. |
| `power on`, `power off`, `battery <0-100>` | Set external power or battery level. |
| `answer <number> on` or `off` | Set whether a contact answers a call. |
| `reboot [duration]` | Restart the simulated device after an optional interval without power. |
| `state`, `help`, `quit` | Show device state, list commands or exit. |

A scenario file contains one command per line. Lines starting with `#` are comments. The simulator delivers messages immediately when its network is on. Use `net off` to exercise an outage. Cellular modem behavior requires a separate hardware test.

## Run the native tests

With Docker running, use PowerShell in the repository root:

```powershell
.\firmware\tools\docker-test.ps1
.\firmware\tools\docker-test.ps1 test -e native -f test_fakes
.\firmware\tools\docker-test.ps1 run -e s3-bench
```

These commands run all suites, run a single suite and build the bench firmware, respectively. The first run builds the `alarm-pio` image with Python, PlatformIO and GCC. Docker volumes `alarm-pio-home` and `alarm-pio-ws` store the PlatformIO cache and build files. The container also works on Windows systems where Smart App Control blocks unsigned MinGW libraries.

With PlatformIO and a C++ compiler such as MinGW-w64 available on `PATH`, run `pio test -e native` from `firmware/`. PlatformIO is available through `pip install platformio` or the PlatformIO IDE extension for VS Code.

## Build and flash the ESP32-S3 bench

Before the first upload, back up the entire 16 MB factory flash and verify it against the board. See the [record of the first flash](../hardware/usb-bench-check.md). From `firmware/`:

```powershell
pio run -e s3-bench
pio run -e s3-bench -t upload --upload-port COM8
pio device monitor -e s3-bench --port COM8
```

Use the COM port Windows assigned to your board. The console runs at 115200 baud. The bench build can run in Docker on Windows, with the Windows host handling the serial port. On an already flashed board, run `.\firmware\tools\board-console.ps1` from the repository root for the interactive console. This firmware exercises USB, NVS and the alarm on the chip. Its modem, buttons, motion input, LED, buzzer and power readings are simulated. Wi-Fi notifications are planned.

## Source layout

| Location under `firmware/` | Contents |
| --- | --- |
| `lib/alarm_core/src/alarm/` | Hardware-independent C++17. `ports.h` defines interfaces for time, storage, modem, inputs, indicators, power and console. |
| `lib/alarm_bench/` | USB simulation of messages, controls and indicators around the alert core. |
| `src/main.cpp` | USB, NVS and the main loop on the ESP32-S3. |
| `test/support/` and `test/test_*/` | Fake devices and Unity test suites. |
| `sim/` | Interactive simulator and example scenarios. |
| `tools/` | Docker build, test, simulator and serial console scripts. |

Within the core, `device` connects the modules through `begin()` and `tick()`. `monitor` tracks inactivity, reminders and pauses. `inputs` handles button debounce, SOS holds and motion confirmation. `alerts` and `calls` manage escalation, retries, acknowledgment and all-clear messages. `health` and `indication` handle power, battery, heartbeat, LED and buzzer patterns.

`commands` parses SMS and console input. `settings` and `state` manage persistent data. `outbox` queues outgoing messages by priority. `messages` contains device message text. `phone`, `text` and `format` handle numbers, UTF-8 and time formatting.
