# Alert firmware

This branch contains the first-stage PlatformIO project. The device logic lives in a hardware-independent C++17 library and runs on a PC with simulated inputs. For the ESP32-S3 USB bench and the interactive PC simulator, use the [prototype firmware guide](https://github.com/lapits/alarm/blob/pc-simulator/firmware/README.md).

## Project map

| Path | Purpose |
| --- | --- |
| `platformio.ini` | `esp32` firmware build and `native` PC tests. |
| `lib/alarm_core/` | C++17 device logic without an Arduino dependency. |
| `lib/alarm_core/src/alarm/ports.h` | Interfaces for clocks, storage, modem, inputs, indicators, power and console. |
| `src/main.cpp` | ESP32 entry point. The hardware drivers are a later stage. |
| `test/support/`, `test/test_*/` | Test doubles and Unity test suites. |
| `tools/` | Docker image and PowerShell runner for PlatformIO in Linux. |

The core modules cover device startup (`device`), timers (`monitor`), button and motion input (`inputs`), alerts and calls (`alerts`, `calls`), power and indications (`health`, `indication`), command parsing (`commands`), persistent configuration (`settings`, `state`), the prioritized SMS queue (`outbox`), outgoing text (`messages`), and phone numbers, UTF-8 and time formatting (`phone`, `text`, `format`).

[SMS command reference](../docs/sms-commands.md)

## Run tests

From the repository root, Docker can run the compiler on machines where Windows Smart App Control blocks unsigned MinGW libraries.

```powershell
.\firmware\tools\docker-test.ps1
.\firmware\tools\docker-test.ps1 test -e native -f test_fakes
.\firmware\tools\docker-test.ps1 run -e esp32
```

On first use the script builds the `alarm-pio` image with Python, PlatformIO and GCC. The `alarm-pio-home` and `alarm-pio-ws` volumes hold the cache and build files.

For native testing, install PlatformIO and a C++ compiler (MinGW-w64 on Windows), add the compiler to `PATH`, and run `pio test -e native` from `firmware/`.

## Build the initial ESP32 target

Run these commands from `firmware/`. This legacy target is a firmware stub for the original ESP32 board. The prototype uses an ESP32-S3 and has a different build profile.

```powershell
pio run -e esp32
pio run -e esp32 -t upload
pio device monitor
```

The upload and serial monitor require a matching board. The console speed is 115200 baud.
