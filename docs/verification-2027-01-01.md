# Bench software verification · 1 January 2027

The desktop test suite ran on Windows with the PlatformIO Python environment. The firmware checks used PlatformIO in a local Docker container with networking disabled. The test environment included the repository's `docs/` folder, which the command help test reads.

| Check | Result |
| --- | --- |
| Native firmware, including the simulated PCF8574 bus | 169 tests passed across 18 suites |
| Windows desktop | 29 tests passed |
| ESP32-S3 virtual USB profile | Built successfully |
| ESP32-S3 physical controls profile | Built successfully |
| PC simulator | The demo scenario completed with exit code 0 |

## Reproduce

From the repository root, use a Python environment with Tk and pyserial. The first command uses the Windows PlatformIO environment. The [firmware guide](../firmware/README.md) describes the Docker setup. The standard scripts below allow network access for dependency installation. In PowerShell, run each command separately.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -B -m unittest discover -s desktop -p 'test_*.py' -v
.\firmware\tools\docker-test.ps1 test -e native
.\firmware\tools\docker-test.ps1 run -e s3-bench -e s3-pcf8574
.\firmware\tools\sim.ps1 firmware\sim\scenarios\demo.txt
```

These checks did not open a serial port, install firmware, send messages or exercise real switches through the expander. See the separate [USB run](../hardware/usb-stability-2026-12-19.md), [boot check](../hardware/pcf8574-board-check.md) and [unpowered breadboard measurements](../hardware/breadboard-check-2026-12-31.md).
