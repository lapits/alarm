param([string]$Port = 'COM8')
$pythonPath = Join-Path $env:USERPROFILE '.platformio\penv\Scripts\python.exe'
if (-not (Test-Path -LiteralPath $pythonPath)) {
    throw 'PlatformIO Python is missing. Run board-console.py using another Python installation with pyserial.'
}
& $pythonPath -X utf8 (Join-Path $PSScriptRoot 'board-console.py') --port $Port
exit $LASTEXITCODE
