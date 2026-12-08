@echo off
setlocal
set "ALARM_PYTHON=%USERPROFILE%\.platformio\penv\Scripts\pythonw.exe"
if not exist "%ALARM_PYTHON%" (
  echo Python PlatformIO not found. See desktop/README.md.
  pause
  exit /b 1
)
start "" "%ALARM_PYTHON%" -X utf8 "%~dp0app.py"
