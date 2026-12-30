@echo off
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0uninstall_windows.ps1" -FromBat %*
set "EC=%ERRORLEVEL%"
if "%EC%"=="0" (
    if not exist "%~dp0uninstall_windows.ps1" (
        if exist "%~f0" (
            (goto) 2>nul & del /f /q "%~f0"
        )
    )
)
exit /b %EC%
