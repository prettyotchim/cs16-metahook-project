@echo off
setlocal

set GCC=C:\w64devkit\w64devkit\bin\g++.exe
set SDK=C:\MetaHookSDK
set OUT=C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\borderless.dll

:: Close game if running so file is not locked
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1
powershell -NoProfile -Command "Stop-Process -Name 'metahook', 'hl' -Force -ErrorAction SilentlyContinue" >nul 2>&1

timeout /t 1 /nobreak >nul 2>&1

if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue" >nul 2>&1
    del /f /q "%OUT%" >nul 2>&1
)

set LOCAL_OUT=borderless_local.dll
if exist "%LOCAL_OUT%" del /f /q "%LOCAL_OUT%"

echo Building %LOCAL_OUT% in source directory...

"%GCC%" -shared -m32 -O2 ^
  -I "%SDK%\include" ^
  -I "%SDK%\include\HLSDK\cl_dll" ^
  -I "%SDK%\include\HLSDK\common" ^
  -I "%SDK%\include\HLSDK\engine" ^
  -I "%SDK%\include\HLSDK\pm_shared" ^
  -I "%SDK%\include\HLSDK\public" ^
  -I "%SDK%\include\Interface" ^
  -D "WIN32" -D "NDEBUG" -D "_WINDOWS" -D "_USRDLL" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  "plugins.cpp" ^
  "borderless.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp" ^
  -luser32 -lgdi32 -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    exit /b %ERRORLEVEL%
)

python -c "import shutil, os; src=r'%LOCAL_OUT%'; dst=r'%OUT%'; (os.remove(dst) if os.path.exists(dst) else None); shutil.copy2(src, dst); print('[OK] Copied cleanly into plugins folder')"

powershell -NoProfile -Command "Unblock-File -LiteralPath '%OUT%'"

echo [OK] Built "%OUT%" successfully! Cleanly unblocked and ready to run.
