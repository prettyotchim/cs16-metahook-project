@echo off
setlocal

:: Detect GCC location
if not "%GCC%"=="" goto GCC_OK
if exist "C:\w64devkit\w64devkit\bin\g++.exe" (
    if "%GCC%"=="" set GCC=C:\w64devkit\w64devkit\bin\g++.exe
) else if exist "C:\w64devkit\bin\g++.exe" (
    set GCC=C:\w64devkit\bin\g++.exe
) else (
    echo [ERROR] GCC compiler not found in C:\w64devkit
    exit /b 1
)
:GCC_OK

if "%SDK%"=="" set SDK=C:\MetaHookSDK
if "%OUT%"=="" set OUT=%~dp0..\..\plugins\master_menu.dll
set LOCAL_OUT=master_menu_local.dll

:: Release game locks
taskkill /F /IM hl.exe >nul 2>&1
taskkill /F /IM metahook.exe >nul 2>&1
powershell -NoProfile -Command "Stop-Process -Name 'metahook', 'hl' -Force -ErrorAction SilentlyContinue" >nul 2>&1
powershell -NoProfile -Command "Start-Sleep -Seconds 2"

if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue" >nul 2>&1
    del /f /q "%OUT%" >nul 2>&1
)

if exist "%LOCAL_OUT%" del /f /q "%LOCAL_OUT%"

echo Building %LOCAL_OUT%...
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
  -D "_WIN32_WINNT=0x0600" -D "NTDDI_VERSION=0x06000000" ^
  -D "IMGUI_IMPL_WIN32_DISABLE_GAMEPAD" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  "plugins.cpp" ^
  "master_menu.cpp" ^
  "master_demos.cpp" ^
  "master_menu_gui.cpp" ^
  "master_search.cpp" ^
  "master_theme.cpp" ^
  "master_widgets.cpp" ^
  "gui_common.cpp" ^
  "tab_crosshair.cpp" ^
  "tab_visuals.cpp" ^
  "tab_world.cpp" ^
  "tab_interface.cpp" ^
  "tab_match.cpp" ^
  "tab_weapons_bots.cpp" ^
  "tab_abilities.cpp" ^
  "tab_maps.cpp" ^
  "tab_skins.cpp" ^
  "tab_settings.cpp" ^
  "tab_settings_demos.cpp" ^
  "model_renderer.cpp" ^
  "player_preview.cpp" ^
  "imgui\imgui.cpp" ^
  "imgui\imgui_draw.cpp" ^
  "imgui\imgui_tables.cpp" ^
  "imgui\imgui_widgets.cpp" ^
  "imgui\imgui_impl_win32.cpp" ^
  "imgui\imgui_impl_opengl2.cpp" ^
  "%SDK%\include\HLSDK\common\interface.cpp" ^
  -lopengl32 -lgdi32 -ldwmapi -lcomdlg32 -lole32 -lshell32 -luuid -lws2_32 -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    exit /b %ERRORLEVEL%
)

powershell -NoProfile -Command "Unblock-File -LiteralPath '%LOCAL_OUT%'"
powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue; Copy-Item -LiteralPath '%LOCAL_OUT%' -Destination '%OUT%' -Force; Unblock-File -LiteralPath '%OUT%'"

echo [OK] Built and deployed "%OUT%" successfully! Cleanly unblocked and ready to run.
