@echo off
setlocal

set GCC=C:\w64devkit\w64devkit\bin\g++.exe
set SDK=C:\MetaHookSDK
set OUT=C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\world_mod.dll

:: Close game if running so file is not locked
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1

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
  -I "imgui" ^
  -D "WIN32" -D "NDEBUG" -D "_WINDOWS" -D "_USRDLL" ^
  -D "IMGUI_IMPL_WIN32_DISABLE_GAMEPAD" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  "plugins.cpp" "world_mod.cpp" "world_shader.cpp" "world_mod_gui.cpp" "world_dust.cpp" ^
  "imgui\imgui.cpp" "imgui\imgui_draw.cpp" "imgui\imgui_tables.cpp" "imgui\imgui_widgets.cpp" ^
  "imgui\imgui_impl_win32.cpp" "imgui\imgui_impl_opengl2.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp" ^
  -lopengl32 -lgdi32 -ldwmapi -lcomdlg32 -lole32 -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    exit /b %ERRORLEVEL%
)

powershell -NoProfile -Command "Unblock-File -LiteralPath '%LOCAL_OUT%'"

:: Copy cleanly into plugins directory and unblock
powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue; Copy-Item -LiteralPath '%LOCAL_OUT%' -Destination '%OUT%' -Force; Unblock-File -LiteralPath '%OUT%'"

echo [OK] Built and deployed successfully! Unblocked and ready.



