@echo off
setlocal

set GCC=C:\w64devkit\w64devkit\bin\g++.exe
set SDK=C:\MetaHookSDK
set OUT=C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\frametime.dll

:: Close game if running so file is not locked
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1

:: Wait a moment for Windows to release file handles
timeout /t 1 /nobreak >nul 2>&1

:: Remove old file completely to clear Code Integrity / Smart App Control cache
if exist "%OUT%" del /f /q "%OUT%"
if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force" >nul 2>&1
)

echo Building frametime.dll with Smooth Frametime Graph for MetaHookSv...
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
  "frametime.cpp" ^
  "imgui\imgui.cpp" ^
  "imgui\imgui_draw.cpp" ^
  "imgui\imgui_tables.cpp" ^
  "imgui\imgui_widgets.cpp" ^
  "imgui\imgui_impl_win32.cpp" ^
  "imgui\imgui_impl_opengl2.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp" ^
  -lopengl32 -lgdi32 -ldwmapi -static-libgcc -static-libstdc++ ^
  -o "%OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    exit /b %ERRORLEVEL%
)

:: Automatically unblock file in Windows to prevent Smart App Control / 0xc0e90002 / 4551
powershell -NoProfile -Command "Unblock-File -LiteralPath '%OUT%'"

echo [OK] Built "%OUT%" successfully! No invalid signature, unblocked and ready to run.
