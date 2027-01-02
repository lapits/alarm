# Run PlatformIO in a Linux Docker container for the firmware project.
# The default command runs the native PC tests with pio test -e native.
# Pass other pio commands as arguments. Examples follow.
#   .\firmware\tools\docker-test.ps1 test -e native -f test_phone
#   .\firmware\tools\docker-test.ps1 run -e esp32
#
# Container builds use Docker volumes instead of firmware/.pio
# so they stay separate from builds in Windows or VS Code.

$repo = (Resolve-Path "$PSScriptRoot\..\..").Path

if (-not (docker images -q alarm-pio)) {
    docker build -t alarm-pio "$repo\firmware\tools"
}

$pioArgs = if ($args.Count -gt 0) { $args } else { @("test", "-e", "native") }

docker run --rm `
    -v "${repo}:/work" `
    -v alarm-pio-home:/root/.platformio `
    -v alarm-pio-ws:/root/pio-ws `
    -e PLATFORMIO_WORKSPACE_DIR=/root/pio-ws `
    -w /work/firmware `
    alarm-pio pio @pioArgs
exit $LASTEXITCODE
