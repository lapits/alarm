# Запуск PlatformIO в Docker-контейнере (Linux) для проекта прошивки.
# По умолчанию гоняет тесты на ПК: pio test -e native.
# Другие команды pio передаются аргументами, например:
#   .\firmware\tools\docker-test.ps1 test -e native -f test_phone
#   .\firmware\tools\docker-test.ps1 run -e esp32
#
# Сборочные файлы контейнера лежат в томах Docker, а не в firmware/.pio,
# поэтому они не мешают сборке из Windows или VS Code.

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
