@echo off
setlocal

set GCC=C:\w64devkit\w64devkit\bin\g++.exe
set SDK=C:\MetaHookSDK
set OUT=C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\ultrakill.dll
set LOCAL_OUT=ultrakill_local.dll

if exist "%OUT%" (
    powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue" >nul 2>&1
    del /f /q "%OUT%" >nul 2>&1
)

if exist "%LOCAL_OUT%" del /f /q "%LOCAL_OUT%"

echo Building %LOCAL_OUT%...
if exist "interface.o" del /f /q "interface.o"
"%GCC%" -m32 -O2 -c "%SDK%\include\HLSDK\common\interface.cpp" -I "%SDK%\include\HLSDK\common" -I "%SDK%\include\HLSDK\public" -D "WIN32" -D "NDEBUG" -o "interface.o"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] interface.cpp build failed with exit code %ERRORLEVEL%!
    exit /b %ERRORLEVEL%
)

"%GCC%" -shared -m32 -O2 -Wall -Wextra -Wno-unused-parameter -Werror ^
  -I "%SDK%\include" ^
  -I "%SDK%\include\HLSDK\cl_dll" ^
  -I "%SDK%\include\HLSDK\common" ^
  -I "%SDK%\include\HLSDK\engine" ^
  -I "%SDK%\include\HLSDK\pm_shared" ^
  -I "%SDK%\include\HLSDK\public" ^
  -I "%SDK%\include\Interface" ^
  -I "..\..\..\addons\ultrakill\shared" ^
  -D "WIN32" -D "NDEBUG" -D "_WINDOWS" -D "_USRDLL" ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  "plugins.cpp" "hud_ultrakill.cpp" "fx_ultrakill.cpp" "interface.o" ^
  -lopengl32 -lgdi32 -static-libgcc -static-libstdc++ ^
  -o "%LOCAL_OUT%"

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed with exit code %ERRORLEVEL%!
    exit /b %ERRORLEVEL%
)

powershell -NoProfile -Command "Unblock-File -LiteralPath '%LOCAL_OUT%'"
powershell -NoProfile -Command "Remove-Item -LiteralPath '%OUT%' -Force -ErrorAction SilentlyContinue; Copy-Item -LiteralPath '%LOCAL_OUT%' -Destination '%OUT%' -Force; Unblock-File -LiteralPath '%OUT%'"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Deploy failed with exit code %ERRORLEVEL%!
    exit /b %ERRORLEVEL%
)

echo [OK] Built and deployed %OUT%
