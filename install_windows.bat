@echo off
cd /d "%~dp0"
if /I "%~1"=="--no-pause" (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install_windows.ps1" -NoPause
) else (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install_windows.ps1" %*
)
exit /b %ERRORLEVEL%
