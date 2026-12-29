@echo off
setlocal

if "%GCC%"=="" set GCC=C:\w64devkit\w64devkit\bin\g++.exe
if "%SDK%"=="" set SDK=C:\MetaHookSDK
if "%OUT%"=="" set OUT=%~dp0..\..\plugins\valorant_hud.dll

:: Close game if running so file is not locked
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1
powershell -NoProfile -Command "Stop-Process -Name 'metahook', 'hl' -Force -ErrorAction SilentlyContinue" >nul 2>&1

:: Wait for Windows to fully release file handles
powershell -NoProfile -Command "Start-Sleep -Seconds 2"

:: Remove old file completely to clear Code Integrity / Smart App Control cache
if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue" >nul 2>&1
    del /f /q "%OUT%" >nul 2>&1
)

set LOCAL_OUT=valorant_hud_local.dll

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
  -I "imgui" ^
  -D "WIN32" -D "NDEBUG" -D "_WINDOWS" -D "_USRDLL" ^
  -D "IMGUI_IMPL_WIN32_DISABLE_GAMEPAD" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  "plugins.cpp" ^
  "valorant_hud.cpp" ^
  "valorant_radar.cpp" ^
  "valorant_render.cpp" ^
  "valorant_gui.cpp" ^
  "valorant_stats.cpp" ^
  "valorant_endscreen.cpp" ^
  "valorant_holo.cpp" ^
  "imgui\imgui.cpp" ^
  "imgui\imgui_draw.cpp" ^
  "imgui\imgui_tables.cpp" ^
  "imgui\imgui_widgets.cpp" ^
  "imgui\imgui_impl_win32.cpp" ^
  "imgui\imgui_impl_opengl2.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp" ^
  -lopengl32 -lgdi32 -ldwmapi -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    exit /b %ERRORLEVEL%
)

:: Copy cleanly into plugins directory and unblock
copy /y "%LOCAL_OUT%" "%OUT%"
powershell -NoProfile -Command "Unblock-File -LiteralPath '%OUT%'" >nul 2>&1

echo [OK] Built and deployed "%OUT%" successfully! Cleanly unblocked and ready to run.
