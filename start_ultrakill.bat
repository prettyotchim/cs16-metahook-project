@echo off
chcp 65001 >nul
title CS 1.6 ULTRAKILL (Isolated Mode)

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
cd /d "%ROOT%"

set "SRV_DIR=%ROOT%\rehlds_server"
set "CS_DIR=%ROOT%\cstrike"
set "MH_EXE=%ROOT%\metahook.exe"
set "HLDS_EXE=%SRV_DIR%\hlds.exe"
set "MH_LST=%CS_DIR%\metahook\configs\plugins.lst"
set "MH_LST_UK=%CS_DIR%\metahook\plugins_ultrakill.lst"
set "MH_LST_BAK=%CS_DIR%\metahook\configs\plugins_normal_backup.lst"
set "MH_DLL_UK=%CS_DIR%\metahook\plugins\ultrakill.dll"
set "AMX_INI=%CS_DIR%\addons\amxmodx\configs\plugins.ini"
set "AMX_INI_UK=%CS_DIR%\addons\amxmodx\configs\plugins_ultrakill.ini"
set "AMX_INI_BAK=%CS_DIR%\addons\amxmodx\configs\plugins_normal_backup.ini"
set "USR_CFG=%CS_DIR%\userconfig.cfg"
set "USR_CFG_BAK=%CS_DIR%\userconfig_normal_backup.cfg"
set "CLI_CFG=%CS_DIR%\config.cfg"
set "CLI_CFG_BAK=%CS_DIR%\config_normal_backup.cfg"
set "UK_MAP=%CS_DIR%\maps\uk_arena.bsp"
set "UK_CFG=%CS_DIR%\ultrakill_user.cfg"
set "EXIT_CODE=0"
set "USR_CFG_CREATED=0"

:: Verify required files exist
set "MISSING_FILE="
if not exist "%MH_EXE%" set "MISSING_FILE=%MH_EXE%"
if not exist "%HLDS_EXE%" set "MISSING_FILE=%HLDS_EXE%"
if not exist "%MH_LST_UK%" set "MISSING_FILE=%MH_LST_UK%"
if not exist "%MH_DLL_UK%" set "MISSING_FILE=%MH_DLL_UK%"
if not exist "%AMX_INI_UK%" set "MISSING_FILE=%AMX_INI_UK%"
if not exist "%UK_MAP%" set "MISSING_FILE=%UK_MAP%"
if not exist "%UK_CFG%" set "MISSING_FILE=%UK_CFG%"
if defined MISSING_FILE goto ERR_MISSING

:: Dynamic hybrid-aware CPU affinity (all P-cores to Client, 4 E-cores to Server)
set "CORES=%NUMBER_OF_PROCESSORS%"
if "%CORES%"=="" set "CORES=4"
set "CLI_AFFINITY=3"
set "SRV_AFFINITY=C"
if %CORES% LEQ 2 set "SRV_AFFINITY=3"
if %CORES% GTR 4 (
    set "CLI_AFFINITY=F"
    set "SRV_AFFINITY=F0"
)
if exist "metahook_launcher.exe" for /f "tokens=1,2" %%A in ('metahook_launcher.exe -print-affinity 2^>nul') do (
    set "CLI_AFFINITY=%%A"
    set "SRV_AFFINITY=%%B"
)

:: Ensure rehlds_server junctions exist
if not exist "%SRV_DIR%\cstrike" mklink /J "%SRV_DIR%\cstrike" "%CS_DIR%" >nul 2>&1
if not exist "%SRV_DIR%\valve" mklink /J "%SRV_DIR%\valve" "%ROOT%\valve" >nul 2>&1
if not exist "%SRV_DIR%\steam_appid.txt" echo 10> "%SRV_DIR%\steam_appid.txt"

echo ================================================================
echo         CS 1.6 x ULTRAKILL - Изолированный запуск
echo ================================================================
echo  Отключены: custom_fog, старые ability_*, valorant_kills,
echo             master_menu, crosshair, spec_xray, valorant_hud,
echo             frametime, map_menu, world_mod.
echo  Включены:  только ULTRAKILL + YaPB + быстрый респавн CSDM.
echo  Карта:     uk_arena (сразу с ботами YaPB, -insecure без кика VAC).
echo  Бинды:     SHIFT=Dash, C=Slide/Slam, F=Parry, V=Whiplash,
echo             Q=Coin, X=Rail, Z=Rocket, F8=Menu, F9=ON/OFF
echo ================================================================
echo.

echo [1/5] Очистка зависших процессов...
taskkill /F /IM hlds.exe /IM metahook.exe /IM hl.exe >nul 2>&1
ping -n 2 127.0.0.1 >nul

echo [2/5] Подготовка изолированных конфигов (оригиналы сохраняются)...
set "BAK_ERR=0"
if exist "%AMX_INI%" if not exist "%AMX_INI_BAK%" copy /Y "%AMX_INI%" "%AMX_INI_BAK%" >nul || set "BAK_ERR=1"
if "%BAK_ERR%"=="1" goto ERR_CONFIG
copy /Y "%AMX_INI_UK%" "%AMX_INI%" >nul
if errorlevel 1 goto ERR_CONFIG

if exist "%MH_LST%" if not exist "%MH_LST_BAK%" copy /Y "%MH_LST%" "%MH_LST_BAK%" >nul || set "BAK_ERR=1"
if "%BAK_ERR%"=="1" goto ERR_CONFIG
copy /Y "%MH_LST_UK%" "%MH_LST%" >nul
if errorlevel 1 goto ERR_CONFIG

if exist "%USR_CFG%" if not exist "%USR_CFG_BAK%" copy /Y "%USR_CFG%" "%USR_CFG_BAK%" >nul || set "BAK_ERR=1"
if "%BAK_ERR%"=="1" goto ERR_CONFIG
if exist "%USR_CFG_BAK%" copy /Y "%USR_CFG_BAK%" "%USR_CFG%" >nul || set "BAK_ERR=1"
if "%BAK_ERR%"=="1" goto ERR_CONFIG
if not exist "%USR_CFG_BAK%" if not exist "%USR_CFG%" set "USR_CFG_CREATED=1"
echo.>> "%USR_CFG%" || set "BAK_ERR=1"
echo exec ultrakill_user.cfg>> "%USR_CFG%" || set "BAK_ERR=1"
if "%BAK_ERR%"=="1" goto ERR_CONFIG

if exist "%CLI_CFG%" if not exist "%CLI_CFG_BAK%" copy /Y "%CLI_CFG%" "%CLI_CFG_BAK%" >nul || set "BAK_ERR=1"
if "%BAK_ERR%"=="1" goto ERR_CONFIG

echo [3/5] Запуск локального ReHLDS на карте uk_arena (порт 27016)...
start "ULTRAKILL ReHLDS Server" /D "%SRV_DIR%" /AFFINITY %SRV_AFFINITY% /ABOVENORMAL "%HLDS_EXE%" -game cstrike -console -noipx -insecure +ip 0.0.0.0 +port 27016 +maxplayers 20 +sv_lan 1 +map uk_arena +localinfo uk_autostart 1 +uk_enable 1 +sys_ticrate 1000 +sv_rehlds_stringcmdrate_max_burst 5000 +sv_rehlds_stringcmdrate_max_avg 2000 +sv_rehlds_stringcmdrate_burst_punish -1 +sv_rehlds_stringcmdrate_avg_punish -1 +sv_rehlds_movecmdrate_max_burst 5000 +sv_rehlds_movecmdrate_max_avg 2000 +sv_rehlds_movecmdrate_burst_punish -1 +sv_rehlds_movecmdrate_avg_punish -1

set "WAIT_SRV=0"
:WAIT_HLDS_READY
ping -n 2 127.0.0.1 >nul
tasklist /FI "IMAGENAME eq hlds.exe" 2>nul | findstr /I "hlds.exe" >nul
if errorlevel 1 goto ERR_HLDS
powershell -NoProfile -Command "$u=New-Object Net.Sockets.UdpClient; $u.Client.ReceiveTimeout=400; try{$u.Connect('127.0.0.1',27016); $b=[byte[]](255,255,255,255,84)+[Text.Encoding]::ASCII.GetBytes('Source Engine Query')+[byte[]]0; [void]$u.Send($b,$b.Length); $ep=New-Object Net.IPEndPoint([Net.IPAddress]::Any,0); $r=$u.Receive([ref]$ep); if($r.Length -gt 0){exit 0}else{exit 1}}catch{exit 1}finally{$u.Close()}" >nul 2>&1
if not errorlevel 1 goto HLDS_READY
set /a WAIT_SRV+=1
if %WAIT_SRV% LSS 25 goto WAIT_HLDS_READY
goto ERR_HLDS

:HLDS_READY
echo       Сервер готов на 127.0.0.1:27016.

echo [4/5] Запуск клиента MetaHook (только ultrakill.dll)...
start "ULTRAKILL CS 1.6" /D "%ROOT%" /AFFINITY %CLI_AFFINITY% /HIGH "%MH_EXE%" -insecure -game cstrike +connect 127.0.0.1:27016

:: Wait for client process (metahook.exe hosts GoldSrc directly, or hl.exe)
set "WAIT_START=0"
:WAIT_CLIENT_START
tasklist /FI "IMAGENAME eq hl.exe" 2>nul | findstr /I "hl.exe" >nul
if not errorlevel 1 goto CLIENT_PROC_FOUND
tasklist /FI "IMAGENAME eq metahook.exe" 2>nul | findstr /I "metahook.exe" >nul
if not errorlevel 1 goto CLIENT_PROC_FOUND
ping -n 2 127.0.0.1 >nul
set /a WAIT_START+=1
if %WAIT_START% LSS 45 goto WAIT_CLIENT_START
goto ERR_CLIENT

:CLIENT_PROC_FOUND
:: Wait until the client creates its game window so cold boots never restore configs too early
set "WAIT_WIN=0"
:WAIT_CLIENT_WINDOW
powershell -NoProfile -Command "$p=Get-Process metahook,hl -ErrorAction SilentlyContinue; if(-not $p){exit 2}; if($p | Where-Object {$_.MainWindowTitle -match 'Counter-Strike|Half-Life'}){exit 0}; exit 1" >nul 2>&1
if errorlevel 2 goto ERR_CLIENT_CRASHED
if not errorlevel 1 goto CLIENT_BOOTED
ping -n 2 127.0.0.1 >nul
set /a WAIT_WIN+=1
if %WAIT_WIN% LSS 45 goto WAIT_CLIENT_WINDOW
goto ERR_CLIENT

:CLIENT_BOOTED
:: Give client 4s after window creation to finish running configs\plugins.lst and userconfig.cfg
ping -n 5 127.0.0.1 >nul
if exist "%MH_LST_BAK%" move /Y "%MH_LST_BAK%" "%MH_LST%" >nul 2>&1
if exist "%USR_CFG_BAK%" move /Y "%USR_CFG_BAK%" "%USR_CFG%" >nul 2>&1
if "%USR_CFG_CREATED%"=="1" if not exist "%USR_CFG_BAK%" if exist "%USR_CFG%" del /F /Q "%USR_CFG%" >nul 2>&1

set "EARLY_LEFT=0"
if exist "%MH_LST_BAK%" set "EARLY_LEFT=1"
if exist "%USR_CFG_BAK%" set "EARLY_LEFT=1"
if "%EARLY_LEFT%"=="0" echo [5/5] Игра запущена! Клиентские конфиги и plugins.lst уже возвращены на диск.
if "%EARLY_LEFT%"=="1" echo [5/5] Игра запущена! Все конфиги будут возвращены на диск при выходе.
echo       Не закрывайте это окно до выхода из игры (при закрытии игры
echo       автоматически остановится сервер и восстановятся plugins.ini и config.cfg).
echo.

:GAME_LOOP
ping -n 3 127.0.0.1 >nul
tasklist /FI "IMAGENAME eq hl.exe" 2>nul | findstr /I "hl.exe" >nul
if not errorlevel 1 goto GAME_LOOP
tasklist /FI "IMAGENAME eq metahook.exe" 2>nul | findstr /I "metahook.exe" >nul
if not errorlevel 1 goto GAME_LOOP
goto RESTORE_ALL

:ERR_MISSING
echo [ОШИБКА] Не найден обязательный файл:
echo   %MISSING_FILE%
pause
exit /b 1

:ERR_CONFIG
echo [ОШИБКА] Не удалось подготовить изолированные конфиги (возможно, файл занят или только для чтения).
set "EXIT_CODE=1"
goto RESTORE_ALL

:ERR_HLDS
echo [ОШИБКА] Локальный сервер ReHLDS не запустился на порту 27016.
set "EXIT_CODE=1"
goto RESTORE_ALL

:ERR_CLIENT
echo [ОШИБКА] Клиент metahook.exe не открыл окно игры за 45 секунд.
set "EXIT_CODE=1"
goto RESTORE_ALL

:ERR_CLIENT_CRASHED
echo [ОШИБКА] Клиент metahook.exe неожиданно закрылся до открытия окна игры.
set "EXIT_CODE=1"
goto RESTORE_ALL

:RESTORE_ALL
echo.
echo [Очистка] Остановка сервера и возврат оригинальных конфигов...
taskkill /F /IM hlds.exe >nul 2>&1
set "RESTORE_TRY=0"
:RESTORE_LOOP
ping -n 2 127.0.0.1 >nul
if exist "%AMX_INI_BAK%" move /Y "%AMX_INI_BAK%" "%AMX_INI%" >nul 2>&1
if exist "%MH_LST_BAK%" move /Y "%MH_LST_BAK%" "%MH_LST%" >nul 2>&1
if exist "%USR_CFG_BAK%" move /Y "%USR_CFG_BAK%" "%USR_CFG%" >nul 2>&1
if "%USR_CFG_CREATED%"=="1" if not exist "%USR_CFG_BAK%" if exist "%USR_CFG%" del /F /Q "%USR_CFG%" >nul 2>&1
if exist "%CLI_CFG_BAK%" move /Y "%CLI_CFG_BAK%" "%CLI_CFG%" >nul 2>&1
set "RESTORE_LEFT=0"
if exist "%AMX_INI_BAK%" set "RESTORE_LEFT=1"
if exist "%MH_LST_BAK%" set "RESTORE_LEFT=1"
if exist "%USR_CFG_BAK%" set "RESTORE_LEFT=1"
if exist "%CLI_CFG_BAK%" set "RESTORE_LEFT=1"
if "%RESTORE_LEFT%"=="0" goto RESTORE_CHECK_DONE
set /a RESTORE_TRY+=1
if %RESTORE_TRY% LSS 5 goto RESTORE_LOOP

echo [ОШИБКА] Не удалось полностью восстановить оригинальные конфиги!
echo          Проверьте права доступа и вручную верните оставшиеся файлы:
if exist "%AMX_INI_BAK%" echo   %AMX_INI_BAK% -^> %AMX_INI%
if exist "%MH_LST_BAK%" echo   %MH_LST_BAK% -^> %MH_LST%
if exist "%USR_CFG_BAK%" echo   %USR_CFG_BAK% -^> %USR_CFG%
if exist "%CLI_CFG_BAK%" echo   %CLI_CFG_BAK% -^> %CLI_CFG%
pause
exit /b 1

:RESTORE_CHECK_DONE
if "%EXIT_CODE%"=="0" goto DONE_OK
echo [Готово] Оригинальные конфиги восстановлены.
pause
exit /b %EXIT_CODE%

:DONE_OK
echo [Готово] Обычный CS 1.6 не изменён.
ping -n 3 127.0.0.1 >nul
exit /b 0
