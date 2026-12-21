@echo off
setlocal

set GCC=C:\w64devkit\w64devkit\bin\g++.exe
set OBJDUMP=C:\w64devkit\w64devkit\bin\objdump.exe
set HLSDK=C:\MetaHookSDK\include\HLSDK
set OUT=C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\ultrakill\dlls\ultrakill_mm.dll
set LOCAL_OUT=ultrakill_mm_local.dll
set TEST_OUT=test_pm_shared.exe

:: Stop any lingering HLDS/HL/MetaHook processes holding locks
taskkill /F /IM hlds.exe >nul 2>&1
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1
powershell -NoProfile -Command "Stop-Process -Name 'hlds','hl','metahook' -Force -ErrorAction SilentlyContinue" >nul 2>&1
powershell -NoProfile -Command "Start-Sleep -Seconds 1"

:: Remove old output DLL completely to clear Smart App Control / Code Integrity cache
if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue" >nul 2>&1
    del /f /q "%OUT%" >nul 2>&1
)
if exist "%LOCAL_OUT%" del /f /q "%LOCAL_OUT%" >nul 2>&1
if exist "%TEST_OUT%" del /f /q "%TEST_OUT%" >nul 2>&1

echo [1/4] Compiling %LOCAL_OUT% (32-bit Metamod 5:13 plugin)...
"%GCC%" -shared -m32 -O2 -Wall -Wextra -Wno-unused-parameter ^
  -I "%HLSDK%\common" ^
  -I "%HLSDK%\engine" ^
  -I "%HLSDK%\pm_shared" ^
  -I "..\metamod_sdk" ^
  -I "..\shared" ^
  -D "WIN32" -D "NDEBUG" -D "_WINDOWS" -D "_USRDLL" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  -Wl,--kill-at -static-libgcc -static-libstdc++ ^
  "ultrakill_mm.cpp" "exports.def" ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] ultrakill_mm.dll compilation failed!
    exit /b %ERRORLEVEL%
)

echo [2/4] Compiling and running %TEST_OUT%...
"%GCC%" -m32 -O2 -Wall -Wextra -Wno-unused-parameter ^
  -I "%HLSDK%\common" ^
  -I "%HLSDK%\engine" ^
  -I "%HLSDK%\pm_shared" ^
  -I "..\shared" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  -static-libgcc -static-libstdc++ ^
  "test_pm_shared.cpp" ^
  -o "%TEST_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] test_pm_shared.cpp compilation failed!
    exit /b %ERRORLEVEL%
)

"%TEST_OUT%"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] test_pm_shared.exe failed!
    exit /b %ERRORLEVEL%
)

echo [3/4] Deploying "%OUT%" and running Unblock-File...
if not exist "..\dlls" mkdir "..\dlls"
powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue; Copy-Item -LiteralPath '%LOCAL_OUT%' -Destination '%OUT%' -Force; Unblock-File -LiteralPath '%OUT%'"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Deployment failed!
    exit /b %ERRORLEVEL%
)

echo [4/4] Verifying PE32 headers and exports via objdump -p...
"%OBJDUMP%" -p "%OUT%" | findstr /R "Magic GiveFnptrsToDll Meta_Query Meta_Attach Meta_Detach GetEntityAPI2"

echo [OK] Build, unit tests, and deployment succeeded!
