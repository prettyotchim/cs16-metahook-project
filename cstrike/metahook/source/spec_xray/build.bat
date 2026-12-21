@echo off
setlocal

set GCC=C:\w64devkit\w64devkit\bin\g++.exe
set SDK=C:\MetaHookSDK
set OUT=C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\spec_xray.dll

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

set LOCAL_OUT=spec_xray_local.dll

echo Building %LOCAL_OUT% in source directory...
if exist "%LOCAL_OUT%" del /f /q "%LOCAL_OUT%"

"%GCC%" -m32 -O2 -c ^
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
  "plugins.cpp" "spec_xray.cpp" "spec_xray_gui.cpp" ^
  "imgui\imgui.cpp" "imgui\imgui_draw.cpp" "imgui\imgui_tables.cpp" "imgui\imgui_widgets.cpp" ^
  "imgui\imgui_impl_win32.cpp" "imgui\imgui_impl_opengl2.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Compilation failed!
    exit /b %ERRORLEVEL%
)

"%GCC%" -shared -m32 -O2 *.o ^
  -lopengl32 -lgdi32 -ldwmapi -lcomdlg32 -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

del /f /q *.o >nul 2>&1

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Link failed!
    exit /b %ERRORLEVEL%
)

:: Copy cleanly into plugins directory and unblock
powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue; Copy-Item -LiteralPath '%LOCAL_OUT%' -Destination '%OUT%' -Force; Unblock-File -LiteralPath '%OUT%'"

echo [OK] Built and deployed successfully! Unblocked and ready.
