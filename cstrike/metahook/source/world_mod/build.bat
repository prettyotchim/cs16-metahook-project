@echo off
setlocal

if "%GCC%"=="" set GCC=C:\w64devkit\w64devkit\bin\g++.exe
if "%SDK%"=="" set SDK=C:\MetaHookSDK
if "%OUT%"=="" set OUT=%~dp0..\..\plugins\world_mod.dll

:: Close game if running so file is not locked
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1
powershell -NoProfile -Command "Stop-Process -Name 'metahook', 'hl' -Force -ErrorAction SilentlyContinue" >nul 2>&1

:: Pause briefly for Windows CodeIntegrity handles to release
timeout /t 2 /nobreak >nul 2>&1

:: Remove old file completely to clear Code Integrity / Smart App Control cache
if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue" >nul 2>&1
    del /f /q "%OUT%" >nul 2>&1
)

set LOCAL_OUT=world_mod_local.dll

echo Building %LOCAL_OUT% in source directory...
if exist "%LOCAL_OUT%" del /f /q "%LOCAL_OUT%"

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
  "plugins.cpp" "world_mod.cpp" "world_shader.cpp" "world_studio.cpp" "world_water.cpp" "world_postfx.cpp" "world_dust.cpp" "world_weather.cpp" "world_weather_audio.cpp" "world_headshot.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp" ^
  -lopengl32 -lgdi32 -ldwmapi -lwinmm -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    exit /b %ERRORLEVEL%
)

powershell -NoProfile -Command "Unblock-File -LiteralPath '%LOCAL_OUT%'"

:: Copy cleanly into plugins directory and unblock
python -c "import shutil, os; src=r'%LOCAL_OUT%'; dst=r'%OUT%'; (os.remove(dst) if os.path.exists(dst) else None); shutil.copy2(src, dst)"
if %ERRORLEVEL% NEQ 0 (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue; Copy-Item -LiteralPath '%LOCAL_OUT%' -Destination '%OUT%' -Force"
)
powershell -NoProfile -Command "Unblock-File -LiteralPath '%OUT%'"

echo [OK] Built and deployed successfully! Unblocked and ready.
