# Симулятор прибора на ПК (окружение sim): сборка и запуск в Docker-контейнере.
#   .\firmware\tools\sim.ps1                                   # диалог: команды с клавиатуры
#   .\firmware\tools\sim.ps1 firmware\sim\scenarios\demo.txt   # команды из файла сценария
#
# Список команд симулятора: help.

param([string]$Scenario)

$repo = (Resolve-Path "$PSScriptRoot\..\..").Path

if (-not (docker images -q alarm-pio)) {
    docker build -t alarm-pio "$repo\firmware\tools"
}

$dockerArgs = @(
    "run", "--rm",
    "-v", "${repo}:/work",
    "-v", "alarm-pio-home:/root/.platformio",
    "-v", "alarm-pio-ws:/root/pio-ws",
    "-e", "PLATFORMIO_WORKSPACE_DIR=/root/pio-ws",
    "-w", "/work/firmware"
)
$program = "/root/pio-ws/build/sim/program"

if ($Scenario) {
    $file = (Resolve-Path $Scenario).Path
    $dockerArgs += @("-v", "${file}:/scenario.txt:ro")
    $program += " /scenario.txt"
} else {
    $dockerArgs += "-it"
}

docker @dockerArgs alarm-pio sh -c "pio run -e sim -s && $program"
exit $LASTEXITCODE
