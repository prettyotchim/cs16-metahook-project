@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
title Counter-Strike 1.6 MetaHook HD Launcher
cd /d "%~dp0"

:: Dynamic hybrid-aware affinity calculation
set CORES=%NUMBER_OF_PROCESSORS%
if "%CORES%"=="" set CORES=4

if %CORES% LEQ 2 (
    set CLI_AFFINITY=3
    set SRV_AFFINITY=3
) else if %CORES% LEQ 4 (
    set CLI_AFFINITY=3
    set SRV_AFFINITY=C
) else if %CORES% LEQ 7 (
    set CLI_AFFINITY=7
    set SRV_AFFINITY=38
) else (
    set CLI_AFFINITY=F
    set SRV_AFFINITY=F0
)

:: Ensure junctions in rehlds_server if missing
if exist "rehlds_server" (
    if not exist "rehlds_server\cstrike" if exist "cstrike" (
        mklink /J "rehlds_server\cstrike" "cstrike" >nul 2>&1
    )
    if not exist "rehlds_server\valve" if exist "valve" (
        mklink /J "rehlds_server\valve" "valve" >nul 2>&1
    )
    if not exist "rehlds_server\steam_appid.txt" (
        > "rehlds_server\steam_appid.txt" echo 10
    )
)

:MENU
cls
echo ================================================================
echo           Counter-Strike 1.6 MetaHook Launcher
echo ================================================================
echo  CPU threads: %CORES% ^| Client Affinity: 0x%CLI_AFFINITY% ^| Server Affinity: 0x%SRV_AFFINITY%
echo ----------------------------------------------------------------
echo  [1] Play solo with bots (Local ReHLDS 27016 + MetaHook)
echo  [2] Join a friend's server (+connect IP:Port)
echo  [3] Open main menu (client only)
echo  [4] Exit
echo ----------------------------------------------------------------
set "MODE="
set /p MODE="Choose mode [1-4] (default 1): "
if "!MODE!"=="" set "MODE=1"

if "!MODE!"=="1" goto MODE_LOCAL
if "!MODE!"=="2" goto MODE_FRIEND
if "!MODE!"=="3" goto MODE_MENU
if "!MODE!"=="4" goto EXIT
echo Invalid choice, please try again.
timeout /t 2 >nul
goto MENU

:MODE_LOCAL
echo.
echo [Mode 1] Starting solo game (server + client)...
echo [1/4] Cleaning up old processes...
taskkill /F /IM hlds.exe /IM metahook.exe /IM hl.exe >nul 2>&1

echo [2/4] Starting local ReHLDS server on port 27016...
start "ReHLDS Dedicated Server" /D "%~dp0rehlds_server" /AFFINITY %SRV_AFFINITY% /ABOVENORMAL "%~dp0rehlds_server\hlds.exe" -game cstrike -console -noipx -insecure +ip 0.0.0.0 +port 27016 +maxplayers 20 +map de_dust2 +sys_ticrate 1000 +sv_rehlds_stringcmdrate_max_burst 5000 +sv_rehlds_stringcmdrate_max_avg 2000 +sv_rehlds_stringcmdrate_burst_punish -1 +sv_rehlds_stringcmdrate_avg_punish -1 +sv_rehlds_movecmdrate_max_burst 5000 +sv_rehlds_movecmdrate_max_avg 2000 +sv_rehlds_movecmdrate_burst_punish -1 +sv_rehlds_movecmdrate_avg_punish -1

echo [3/4] Waiting for server to start (4 sec)...
timeout /t 4 /nobreak >nul

echo [4/4] Starting MetaHook client...
start "MetaHook CS 1.6" /D "%~dp0" /AFFINITY %CLI_AFFINITY% /HIGH "%~dp0metahook.exe" -insecure -game cstrike +connect 127.0.0.1:27016

echo.
echo ^>^>^> Game launched. Local server is running in the background.
echo ^>^>^> Keep this window open while playing (it stops the server when you exit).
echo.

:WAIT_CLIENT_START
set WAIT_LIMIT=45
set COUNT=0
:LOOP_WAIT_START
tasklist /FI "IMAGENAME eq hl.exe" 2>nul | findstr /I "hl.exe" >nul
if not errorlevel 1 goto GAME_RUNNING
tasklist /FI "IMAGENAME eq metahook.exe" 2>nul | findstr /I "metahook.exe" >nul
if not errorlevel 1 goto GAME_RUNNING
timeout /t 1 /nobreak >nul
set /a COUNT+=1
if %COUNT% LSS %WAIT_LIMIT% goto LOOP_WAIT_START
goto CLEANUP

:GAME_RUNNING
timeout /t 2 /nobreak >nul
tasklist /FI "IMAGENAME eq hl.exe" 2>nul | findstr /I "hl.exe" >nul
if not errorlevel 1 goto GAME_RUNNING
tasklist /FI "IMAGENAME eq metahook.exe" 2>nul | findstr /I "metahook.exe" >nul
if not errorlevel 1 goto GAME_RUNNING

:CLEANUP
echo [Cleanup] Game closed. Stopping background ReHLDS server...
taskkill /F /IM hlds.exe >nul 2>&1
echo [Done] All processes stopped.
timeout /t 2 >nul
exit /b 0

:MODE_FRIEND
set "SAVED_IP=127.0.0.1:27016"
if exist "server_ip.txt" (
    set "TMP_IP="
    set /p TMP_IP=<"server_ip.txt"
    if defined TMP_IP (
        if /I not "!TMP_IP!"=="ECHO is off." (
            set "SAVED_IP=!TMP_IP!"
        )
    )
)
echo.
set "TARGET_IP="
set /p TARGET_IP="Enter friend's server IP:Port [default !SAVED_IP!]: "
if "!TARGET_IP!"=="" set "TARGET_IP=!SAVED_IP!"
if defined TARGET_IP (
    > "server_ip.txt" echo(!TARGET_IP!
)

echo.
echo [Mode 2] Connecting to !TARGET_IP!...
taskkill /F /IM metahook.exe /IM hl.exe >nul 2>&1
start "MetaHook CS 1.6" /D "%~dp0" /AFFINITY %CLI_AFFINITY% /HIGH "%~dp0metahook.exe" -insecure -game cstrike +connect !TARGET_IP!
exit /b 0

:MODE_MENU
echo.
echo [Mode 3] Starting client (Main Menu)...
taskkill /F /IM metahook.exe /IM hl.exe >nul 2>&1
start "MetaHook CS 1.6" /D "%~dp0" /AFFINITY %CLI_AFFINITY% /HIGH "%~dp0metahook.exe" -insecure -game cstrike
exit /b 0

:EXIT
exit /b 0
