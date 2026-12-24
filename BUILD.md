# Сборка плагинов из исходников (BUILD.md)

Для обычной игры пересборка **не требуется** — все готовые `.dll`, `.amxx` и `.so` уже включены в репозиторий.

## 1. Клиентские плагины MetaHookSv (Windows, 32-bit)

### Требования
- **w64devkit** (GCC `i686-w64-mingw32`, 32-bit), по умолчанию `C:\w64devkit\w64devkit\bin\g++.exe` (можно переопределить переменной окружения `GCC`).
- **MetaHookSDK** (с поправленным ABI `IPlugins.h`), по умолчанию `C:\MetaHookSDK` (можно переопределить переменной окружения `SDK`).
- **Python 3** (для некоторых `build.bat` при атомарном копировании).

### Как собрать любой плагин
```bat
cd cstrike\metahook\source\master_menu
build.bat
```
Каждый `build.bat` собирает локально `*_local.dll`, атомарно копирует результат в `cstrike\metahook\plugins\<name>.dll` и вызывает `Unblock-File` (без самоподписанных сертификатов — файлы остаются `NotSigned`).

### Переопределение путей
```bat
set GCC=D:\tools\w64devkit\bin\g++.exe
set SDK=D:\tools\MetaHookSDK
build.bat
```

## 2. Серверные плагины AMX Mod X (`.sma` → `.amxx`)

```bat
cd cstrike\addons\amxmodx\scripting
amxxpc.exe custom_fog.sma -o..\plugins\custom_fog.amxx
amxxpc.exe csdm_core.sma -o..\plugins\csdm_core.amxx
amxxpc.exe mode_escalation.sma -o..\plugins\mode_escalation.amxx
```

## 3. Проверка зависимостей карт

```powershell
python tools\bsp_deps.py full --hl "." --mapcycle cstrike\mapcycle.txt
```
