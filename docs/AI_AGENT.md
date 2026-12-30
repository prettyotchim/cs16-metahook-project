# AI Agent Install & Update Guide

Technical checklist for AI coding agents installing or updating this repository on a user's machine. For human players, link to [../README.md](../README.md) (or [../README.ru.md](../README.ru.md)).

---

## Critical Invariants (Do Not Break)

1. **Steam CS 1.6 HL25 ONLY (25th Anniversary, build ≥ 9884).** Never switch to `steam_legacy`. Reference `hw.dll` is `3,598,176` bytes (`2024-10-07`, SHA256 `9BA9A2DB5E07598FD59AFA35507A98C86162E4E15B3835177B78C11842CD2295`).
2. **Never self-sign `.dll` files.** Windows 11 Smart App Control / CodeIntegrity blocks them (`0xc0e90002` / `Win32Error 4551`). All plugin binaries must remain `NotSigned`.
3. **Never compile directly into `Program Files (x86)\...`.** Build to `<plugin>_local.dll`, delete old target, atomically copy, and run `Unblock-File`.
4. **Never recommend/compile custom `.exe` launchers on Windows** (blocked by Win11 SAC). Use `run_game.vbs` (`wscript.exe`) or `start_game.bat` (`cmd.exe`). `cs16_launcher.exe` is only a fallback for Linux Proton.
5. **Never replace `steam_api.dll` in the `Half-Life\` root.** The ReHLDS `steam_api.dll` is isolated in `rehlds_server\`.
6. **CSLDR lives in `extras/csldr/client.dll`** (not `cstrike/cl_dlls/client.dll`). Always back up Valve's original `client.dll` → `client_orig.dll` before installing CSLDR (`install_windows.ps1` and `setup_proton.sh` do this automatically).
7. **Never commit files inside junction targets** (`rehlds_server/cstrike/*` or `rehlds_server/valve/*`). Keep `/steam_appid.txt` anchored with a leading `/` in `.gitignore`.
8. **Never touch `SDL_SetRelativeMouseMode` or `SDL_ShowCursor`** — block input while ImGui is open by skipping `gExportfuncs.CL_CreateMove` and zeroing `usercmd_s`.
9. **Master Menu architecture:** All UI controls live in `cstrike/metahook/source/master_menu/` and sync to backend plugins via CVars.

---

## Fresh Install Checklist

### Option A — Single All-in-One Archive (`v1.1.0`, recommended for players)
1. Verify Steam CS 1.6 (HL25, not `steam_legacy`) is installed and launched once.
2. Download `CS16-MetaHook-Full-v1.1.0.zip` from `https://github.com/prettyotchim/cs16-metahook-project/releases/latest`.
3. Extract to the `Half-Life/` root (do not overwrite root `hl.exe`, `hw.dll`, `steam_api.dll`, or `valve/`).
4. **Windows:** Run `install_windows.bat --no-pause` inside `Half-Life\` (verifies HL25, backs up `client.dll` → `client_orig.dll`, installs CSLDR, creates `rehlds_server\{cstrike,valve}` NTFS junctions, creates `server_ip.txt`, runs `Unblock-File`). Note: running `install_windows.bat` interactively from an extracted folder outside `Half-Life\` auto-detects Steam's `Half-Life` folder and copies safely.
5. **Linux Proton:** Run `chmod +x setup_proton.sh launch_proton.sh cs_menu.sh && ./setup_proton.sh`, force **Proton Experimental** / **9.x**, and set Steam Launch Options to `"<HL>/launch_proton.sh" %command%`.

### Option B — Git Clone + Separate Assets Pack (`v1.0.0`, for devs / Docker servers)
1. Clone `https://github.com/prettyotchim/cs16-metahook-project` (`main`, public, no auth needed).
2. Download `cs16-assets-v1.zip` from Release `v1.0.0` (`1,159` files, `291.08 MB`, SHA256 `763f646d8bbf7757493e17436b3f1c6ce1a562296487bff6056ba9bcd28a1ab8`) and extract into the `Half-Life/` root.
   - Or on Windows, run `install_windows.bat --no-pause` inside `Half-Life\` (auto-downloads `cs16-assets-v1.zip` via `gh`, `curl.exe`, or `Invoke-WebRequest`).
3. **Linux Docker server:** `cd server_docker && chmod +x *.sh && ./start.sh --build`. Remind the user to change `CS_RCON_PASSWORD` in `server_docker/docker-compose.yml`.
4. Optional integrity check: `python tools/bsp_deps.py full --hl . --mapcycle cstrike/mapcycle.txt`.

---

## Updating an Existing Install

### Files NOT to Overwrite
- Client personal configs: `cstrike/config.cfg`, `cstrike/userconfig.cfg`, `cstrike/csdm_user.cfg`, `cstrike/metahook/configs/{master_menu.ini,world_mod.ini,map_menu.ini}`, `cstrike/crosshair.cfg`, `cstrike/spec_xray.cfg`.
- Server secrets & persistence: `CS_RCON_PASSWORD`, `CS_PORT`, `CS_MAP` in `server_docker/docker-compose.yml`, and `server_docker/data/vault/`.
- Root `steam_api.dll` and original `cstrike/cl_dlls/client_orig.dll`.

### Windows Client Update
1. `git pull` (or extract updated files from the latest release while preserving personal configs above).
2. Run `Unblock-File` on updated `.dll` files (`Get-AuthenticodeSignature` must remain `NotSigned`).
3. If updating from pre-2026-12-27 assets (which overwrote 10 vanilla `cstrike/models/v_*.mdl`), verify game files in Steam to restore vanilla models, then re-run `install_windows.bat` to reinstall CSLDR.

### Linux Docker Server Update
See [../server_docker/README_SERVER.md](../server_docker/README_SERVER.md) for step-by-step commands, `sv_lan 0`, `CS_PINGBOOST=3` (or `2` on shared CPUs), `caster_pvs_unblock` (`1` honest default vs `2` full WH for alive players), and `hamsandwich` / `gamedata` verification.

---

## Repository Structure

- `metahook.exe`, `SDL2.dll`, `SDL3.dll`, `steam_appid.txt` — MetaHookSv injector (`NotSigned`).
- `install_windows.bat`, `install_windows.ps1`, `uninstall_windows.bat`, `uninstall_windows.ps1`, `run_game.vbs`, `start_game.bat` — Windows installer (with backups in `metahook_uninstall/`, Start Menu folder & `HKCU` Installed Apps entry), uninstaller, and SAC-safe launchers.
- `setup_proton.sh`, `launch_proton.sh`, `cs_menu.sh`, `cs16_launcher.exe` — Linux Steam Proton wrapper (`cs16_launcher.exe` is Proton fallback only).
- `extras/csldr/client.dll` — Staged CSLDR (`studio_fastpath`, `viewmodel_fov`, `cl_bob*`).
- `rehlds_server/` — Local Windows ReHLDS core (junctions created automatically).
- `server_docker/` — Linux x86_64 Docker server (`sync_overlay.sh` reads `../cstrike/`).
- `cstrike/` — MetaHook plugins & source, AMX Mod X, Metamod, YaPB, Segoe UI fonts, configs, `mapcycle.txt` (28 maps), `PROJECT_CONTEXT.md`.
- `tools/bsp_deps.py` — Read-only BSP v30 dependency checker.
