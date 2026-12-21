@echo off
chcp 65001 >nul
title Counter-Strike 1.6 MetaHook HD Launcher
cd /d "%~dp0"

:: Dynamic hybrid-aware affinity calculation (gives Client all P-cores for GoldSrc + OpenGL driver, Server separate E-cores)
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

if exist "metahook_launcher.exe" for /f "tokens=1,2" %%A in ('metahook_launcher.exe -print-affinity 2^>nul') do (
    set "CLI_AFFINITY=%%A"
    set "SRV_AFFINITY=%%B"
)

:: Ensure junctions in rehlds_server if missing
if exist "rehlds_server" (
    if not exist "rehlds_server\cstrike" (
        mklink /J "rehlds_server\cstrike" "cstrike" >nul 2>&1
    )
    if not exist "rehlds_server\valve" (
        mklink /J "rehlds_server\valve" "valve" >nul 2>&1
    )
    if not exist "rehlds_server\steam_appid.txt" (
        echo 10> "rehlds_server\steam_appid.txt"
    )
)

:MENU
cls
echo ================================================================
echo           Counter-Strike 1.6 MetaHook HD Launcher
echo ================================================================
echo  Логических ядер CPU: %CORES% ^| Клиент Affinity: 0x%CLI_AFFINITY% ^| Сервер Affinity: 0x%SRV_AFFINITY%
echo ----------------------------------------------------------------
echo  [1] Одиночная игра с ботами (Локальный ReHLDS 27016 + MetaHookSv)
echo  [2] Подключение к серверу друга (+connect IP:Port)
echo  [3] Главное меню (только клиент)
echo  [4] Запуск скомпилированного лаунчера (cs16_launcher.exe)
echo  [5] Выход
echo ----------------------------------------------------------------
set /p MODE="Выберите режим [1-5] (по умолчанию 1): "
if "%MODE%"=="" set MODE=1

if "%MODE%"=="1" goto MODE_LOCAL
if "%MODE%"=="2" goto MODE_FRIEND
if "%MODE%"=="3" goto MODE_MENU
if "%MODE%"=="4" goto MODE_COMPILED
if "%MODE%"=="5" goto EXIT
echo Неверный выбор, попробуйте снова.
timeout /t 2 >nul
goto MENU

:MODE_COMPILED
if exist "cs16_launcher.exe" (
    start "" "cs16_launcher.exe"
    exit /b 0
) else if exist "metahook_launcher.exe" (
    start "" "metahook_launcher.exe"
    exit /b 0
) else (
    echo [ОШИБКА] cs16_launcher.exe не найден!
    pause
    goto MENU
)

:MODE_LOCAL
echo.
echo [Режим 1] Запуск одиночной игры в 2 процесса...
echo [1/4] Очистка зависших процессов...
taskkill /F /IM hlds.exe /IM metahook.exe /IM hl.exe >nul 2>&1

echo [2/4] Запуск локального сервера ReHLDS на порту 27016...
start "ReHLDS Dedicated Server" /D "%~dp0rehlds_server" /AFFINITY %SRV_AFFINITY% /ABOVENORMAL "%~dp0rehlds_server\hlds.exe" -game cstrike -console -noipx -insecure +ip 0.0.0.0 +port 27016 +maxplayers 20 +map de_dust2 +sys_ticrate 1000 +sv_rehlds_stringcmdrate_max_burst 5000 +sv_rehlds_stringcmdrate_max_avg 2000 +sv_rehlds_stringcmdrate_burst_punish -1 +sv_rehlds_stringcmdrate_avg_punish -1 +sv_rehlds_movecmdrate_max_burst 5000 +sv_rehlds_movecmdrate_max_avg 2000 +sv_rehlds_movecmdrate_burst_punish -1 +sv_rehlds_movecmdrate_avg_punish -1

echo [3/4] Ожидание инициализации сокета сервера (3.5 сек)...
timeout /t 4 /nobreak >nul

echo [4/4] Запуск клиента MetaHookSv...
start "MetaHook CS 1.6" /D "%~dp0" /AFFINITY %CLI_AFFINITY% /HIGH "%~dp0metahook.exe" -insecure -game cstrike +connect 127.0.0.1:27016

echo.
echo >>> Игра запущена. Сервер работает в фоновом режиме.
echo >>> Не закрывайте это окно до завершения игры.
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
echo [Очистка] Игра закрыта. Остановка фонового сервера ReHLDS...
taskkill /F /IM hlds.exe >nul 2>&1
echo [Завершено] Все процессы остановлены.
timeout /t 2 >nul
exit /b 0

:MODE_FRIEND
set SAVED_IP=127.0.0.1:27015
if exist "server_ip.txt" (
    set /p SAVED_IP=<"server_ip.txt"
)
echo.
set /p TARGET_IP="Введите IP:Port сервера друга [по умолчанию %SAVED_IP%]: "
if "%TARGET_IP%"=="" set TARGET_IP=%SAVED_IP%
echo %TARGET_IP%> "server_ip.txt"

echo.
echo [Режим 2] Подключение к %TARGET_IP%...
taskkill /F /IM metahook.exe /IM hl.exe >nul 2>&1
start "MetaHook CS 1.6" /D "%~dp0" /AFFINITY %CLI_AFFINITY% /HIGH "%~dp0metahook.exe" -insecure -game cstrike +connect %TARGET_IP%
exit /b 0

:MODE_MENU
echo.
echo [Режим 3] Запуск клиента (Главное меню)...
taskkill /F /IM metahook.exe /IM hl.exe >nul 2>&1
start "MetaHook CS 1.6" /D "%~dp0" /AFFINITY %CLI_AFFINITY% /HIGH "%~dp0metahook.exe" -insecure -game cstrike
exit /b 0

:EXIT
exit /b 0
