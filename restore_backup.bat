@echo off
echo ========================================================
echo Restoring original Valve CS 1.6 files from backup...
echo ========================================================
set "HL_DIR=%~dp0"
set "BACKUP_DIR=%HL_DIR%_backup_valve_original"

if not exist "%BACKUP_DIR%" (
    echo Error: Backup folder not found!
    pause
    exit /b 1
)

copy /y "%BACKUP_DIR%\swds.dll" "%HL_DIR%\swds.dll"
copy /y "%BACKUP_DIR%\cstrike\dlls\mp.dll" "%HL_DIR%\cstrike\dlls\mp.dll"
copy /y "%BACKUP_DIR%\cstrike\addons\metamod\dlls\metamod.dll" "%HL_DIR%\cstrike\addons\metamod\dlls\metamod.dll"
if exist "%BACKUP_DIR%\cstrike\delta.lst" copy /y "%BACKUP_DIR%\cstrike\delta.lst" "%HL_DIR%\cstrike\delta.lst"
if exist "%BACKUP_DIR%\cstrike\liblist.gam" copy /y "%BACKUP_DIR%\cstrike\liblist.gam" "%HL_DIR%\cstrike\liblist.gam"
if exist "%HL_DIR%\cstrike\game.cfg" del "%HL_DIR%\cstrike\game.cfg"
if exist "%HL_DIR%\cstrike\addons\metamod\metamod.dll" del "%HL_DIR%\cstrike\addons\metamod\metamod.dll"
if exist "%HL_DIR%\cstrike\addons\metamod\config.ini" del "%HL_DIR%\cstrike\addons\metamod\config.ini"

echo.
echo Original Valve files restored successfully!
pause
