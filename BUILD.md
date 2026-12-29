# Build Plugins from Source

Players do **not** need to build anything — all compiled `.dll`, `.amxx`, and `.so` binaries are already included in the repository and in the full release archive.

## 1. Client Plugins (MetaHookSv, Windows 32-bit)

### Requirements
- **w64devkit** (GCC `i686-w64-mingw32`, 32-bit), default path `C:\w64devkit\w64devkit\bin\g++.exe` (override with `%GCC%`).
- **MetaHookSDK** (with MSVC↔GCC ABI-patched `IPlugins.h`), default path `C:\MetaHookSDK` (override with `%SDK%`).
- **Python 3** (used by some `build.bat` scripts for atomic copy).

### Build a plugin
```bat
cd cstrike\metahook\source\master_menu
build.bat
```
Each `build.bat` builds locally into `*_local.dll`, atomically copies the result to `cstrike\metahook\plugins\<name>.dll`, and runs `Unblock-File`. Never sign DLLs with self-signed certificates — they must remain `NotSigned` for Windows 11 Smart App Control.

### Custom toolchain paths
```bat
set GCC=D:\tools\w64devkit\bin\g++.exe
set SDK=D:\tools\MetaHookSDK
build.bat
```

## 2. Server Plugins (AMX Mod X, `.sma` → `.amxx`)

```bat
cd cstrike\addons\amxmodx\scripting
amxxpc.exe custom_fog.sma -o..\plugins\custom_fog.amxx
amxxpc.exe csdm_core.sma -o..\plugins\csdm_core.amxx
amxxpc.exe mode_escalation.sma -o..\plugins\mode_escalation.amxx
```

## 3. Map Dependency Check

```powershell
python tools\bsp_deps.py full --hl "." --mapcycle cstrike\mapcycle.txt
```
