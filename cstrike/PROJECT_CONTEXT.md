# MetaHookSv CS 1.6 — Project Context & Handoff Document

> **Purpose:** Complete, self-contained technical handoff document so any future session can immediately resume development, debugging, building, or verification with full architectural context.
> **Last Updated:** 2026-12-22 (Hot Sector removed; Escalation perimeter cover spawns + first-bot facing + wave vitals restore; Retake/Last Stand Phase 2 fixes)

---

## 1. Git Baseline & Rollback Point

- **Repository Root:** `c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike`
- **Baseline Commit:** `fade20d` (`Backup: snapshot current config and stats before DM upgrades & 3 modes`)
- **Rollback Tag:** `backup-pre-modes-2026-12-22`
- **Prior Recent Commits:**
  - `46e377e` — `frametime v1.1.1: fix ImGui font atlas texture corruption on map change`
  - `a0a0849` — `Perf: 1ms Win timer + smooth frametime v1.1, sync-free world_mod v2.2.1, Full3D peak diag v2.7.1`
- **Emergency Rollback Commands:**
  ```powershell
  cd "c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike"
  git status
  git reset --hard backup-pre-modes-2026-12-22
  ```

---

## 2. Architecture Overview

### 2.1 Dual-Process Local Dedicated Server (ReHLDS + YaPB)
To eliminate single-threaded GoldSrc Listen Server bottlenecks (rendering + 16 YaPB bots + AMX Mod X on one CPU core), gameplay runs in a dual-process local setup:
- **Client (`metahook.exe` -> `hl.exe`, GoldSrc HL25 25th Anniversary build >= 9884, `hw.dll` 3,598,176 bytes):**
  - Pinned to P-cores 0–1 (`/AFFINITY 3`, `/HIGH`).
  - Connects to `127.0.0.1:27015` (0 ms ping).
- **Dedicated Server (`Half-Life\rehlds_server\hlds.exe`, ReHLDS 3.14.0.835):**
  - Pinned to P-cores 2–5 (`/AFFINITY 3C`, `/ABOVENORMAL`).
  - Shares `cstrike` and `valve` via NTFS Junctions (`rehlds_server\cstrike -> ..\cstrike`, `rehlds_server\valve -> ..\valve`).
  - **Note:** `reapi_amxx.dll` is **NOT** installed in `addons\amxmodx\modules\`. All `.sma` plugins MUST use standard AMXX modules (`amxmodx`, `amxmisc`, `fakemeta`, `hamsandwich`, `engine`, `fun`, `cstrike`, `nvault`, `xs`).
  - **Bot Navigation:** YaPB v4.4 natively reads/writes `.graph` files in `cstrike\addons\yapb\data\graph\*.graph` (modern equivalent of legacy `.pwf`).
- **Launcher:** `Half-Life\run_game.vbs` executed by trusted `wscript.exe` (Desktop shortcut `MetaHook CS 1.6.lnk`).

### 2.2 MetaHookSv Client Plugins (`cstrike\metahook\plugins\`)
Loaded via `cstrike\metahook\configs\plugins.lst`:
1. `master_menu.dll` — **Single-Source-of-Truth Unified ImGui Menu (`[F4]`, `master_menu`, `mm_menu`, `+master_menu`)**. Registers all shared client CVars in `HUD_Init` (`MasterMenu_RegisterAllCVars`), persists settings in `master_menu.ini`, and syncs preferences to the server.
2. `crosshair.dll` — Custom crosshair, Follow Recoil, hit/damage indicators (`Crosshair_DirectorMessage`).
3. `spec_xray.dll` — Low-level X-Ray backend (3D OBB, skeleton bones, head hitboxes, traces, Kill-Pulse WH, VIP Bounty gold highlight, dynamic 3D Retake C4 marker).
4. `frametime.dll` — Frame pacing / timing overlay.
5. `valorant_hud.dll` — Esports HUD, Steam avatars, killfeed, Retake C4 top timer capsule, Bounty / Retake / Escalation status pills.
6. `map_menu.dll` — Map selection integration.
7. `ultrakill.dll` — Legacy/optional module.
8. `world_mod.dll` — Scene FBO post-processing backend (Night/Sunset/Asphalt presets, color grading, Tron Neon Grid, Motion Blur, Last Stand `<30 HP` vignette/desaturation).

### 2.3 Single-Source-of-Truth Menu Rule (`master_menu.dll`)
- **ALL** UI toggles, sliders, combos, mode switches, and quick map-launch buttons live **exclusively** in `cstrike\metahook\source\master_menu\` (`master_menu.cpp` + `master_menu_gui.cpp`).
- **Tab 4 (`MAPS`) -> SubTab 0 (`Ротация карт`):** Compact Launch Mode selector (`DM`, `Retake`, `Escalation`) beside search bar + mode-filtered map count & card grid (including `gauntlet_arena`).
- **Tab 4 (`MAPS`) -> SubTab 1 (`Управление матчем & CSDM`):**
  - `MatchCol1` (`ImGuiWindowFlags_NoScrollbar`, `BeginCard(..., 0, 0.0f)`): Game Mode Switcher (`Deathmatch`, `Solo Fast Retake`, `Эскалация`) + contextual mode settings (`retake_abilities`, `retake_bots`, `retake_c4_time`, `amx_abilities_round_reset`, Escalation launch button), 5 independent DM upgrade controls, and CSDM Bot/Player controls.
  - `MatchCol2` (`ImGuiWindowFlags_NoScrollbar`): CSDM Equipment Loadout + Quick Mode Launch card (`Retake: Dust2 / Mirage / Inferno`, `Escalation: gauntlet_arena`).

### 2.4 PVS Unblocking Contract (`caster_xray_unblocker.sma` + `spec_xray.dll`)
- `caster_xray_unblocker.sma` exposes Pawn natives:
  - `caster_pvs_set_pulse(id, Float:untilGameTime)`
  - `caster_pvs_set_bounty(host, targetEnt)`
- In `fw_AddToFullPack_Post`: when `mode == 1 && is_user_alive(host)`, still unblocks `ent` if `get_gametime() < g_flHostPulseUntil[host]` OR `ent == g_iHostBountyTarget[host]`. Otherwise normal PVS remains intact when `spec_xray == 0` so Retake and Escalation do not leak enemies through walls.
- In `spec_xray.dll` (`spec_xray.cpp` & `plugins.cpp`), all 5 bypass gates (`HUD_AddEntity`, `SpecXRay_IsPlayerEnemy` with `csdm_ffa` + Bounty override, `SpecXRay_ShouldCaptureBonesForPlayer`, `SpecXRay_ShouldGlowPlayer` / `SpecXRay_ShouldGlowPlayerModel` / `SpecXRay_GetPlayerGlowColor`, and `SpecXRay_RenderInGameHUD`) honor Kill-Pulse fade (`100% -> 0%`) and Bounty Gold (`255, 215, 0`) even when `spec_xray <= 0` and `spec_xray_unblock_pvs <= 0`.

---

## 3. Authoritative CVar Registry, Sync Commands & `SVC_DIRECTOR` Protocol

### 3.1 Authoritative CVar Registry
Registered in `master_menu.cpp` via `MasterMenu_RegisterCVar` inside `HUD_Init`, persisted in `master_menu.ini`:

| CVar Name | Default | Range / Values | Owner (Client / Server) | Purpose |
|---|---|---|---|---|
| `amx_gamemode` | `"0"` | `0=DM, 1=Retake, 2=Escalation` | `master_menu`, `mode_coordinator.sma` | Authoritative active mode |
| `dm_killpulse` | `"0"` | `0/1` | `master_menu`, `spec_xray`, `dm_upgrades.sma` | Toggle Kill-Pulse WH (2–3s scan on kill) |
| `dm_killpulse_dur` | `"2.5"` | `2.0 .. 3.0` | `master_menu`, `spec_xray`, `dm_upgrades.sma` | Kill-Pulse scan duration (sec) |
| `wm_last_stand` | `"0"` | `0/1` | `master_menu`, `world_mod` | Toggle Last Stand (`<30 HP`) visual cue |
| `wm_last_stand_hp` | `"30"` | `15 .. 35` | `master_menu`, `world_mod` | HP threshold for Last Stand |
| `wm_last_stand_strength` | `"0.62"` | `0.2 .. 0.9` | `master_menu`, `world_mod` | Edge vignette / desaturation intensity |
| `dm_bounty` | `"0"` | `0/1` | `master_menu`, `spec_xray`, `valorant_hud`, `dm_upgrades.sma` | Toggle VIP Bounty target in DM |
| `dm_bounty_weapon_mode` | `"1"` | `0=Keep, 1=Random, 2=Cycle` | `master_menu`, `dm_upgrades.sma` | Weapon switch behavior on VIP Bounty kill |
| `csdm_smart_spawn` | `"1"` | `0/1` | `master_menu`, `csdm_core.sma` | Smart bot spawn density (500–1400u, out of FOV/LOS) |
| `dm_hs_refill` | `"0"` | `0/1` | `master_menu`, `csdm_core.sma` | Headshot instant clip refill + `+25 HP` |
| `retake_abilities` | `"0"` | `0/1` | `master_menu`, `mode_retake.sma` | Enable/disable abilities in Solo Fast Retake |
| `retake_bots` | `"4"` | `3 .. 5` | `master_menu`, `mode_retake.sma` | Defender bot count in Retake |
| `retake_c4_time` | `"25"` | `15 .. 40` | `master_menu`, `mode_retake.sma` | Retake C4 fuse duration (sec) |
| `amx_abilities_round_reset` | `"1"` | `0/1` | `master_menu`, `mode_coordinator.sma`, `mode_retake.sma` | Reset all ability cooldowns & active states every new round |
| `amx_abilities_enable` | `"1"` | `0/1` (server) | `mode_coordinator.sma`, `ability_*.sma` | Server-wide ability gate synced by active mode |

> **Default Independence Rule:** Cold boot defaults to classic DM (`amx_gamemode "0"`) with at most `csdm_smart_spawn "1"`; `dm_killpulse`, `wm_last_stand`, `dm_bounty`, `dm_hs_refill`, and `retake_abilities` all default to `"0"` and toggle independently.

### 3.2 Client -> Server Sync Commands (`master_menu.cpp` / `master_menu_gui.cpp`)
- **NEVER auto-push `amx_gamemode`** during `HUD_Init`, `HUD_VidInit`, or map connect (preserves default DM on cold boot and prevents clobbering RCON mode overrides on map change). Send `amx_set_gamemode <0..2>` **only** on explicit UI clicks in `master_menu_gui.cpp`.
- **Deferred Preference Sync:** Set `s_bPendingServerSync = true` on `HUD_VidInit` / `HUD_Reset`, and execute `MasterMenu_SyncServerSettings()` **once** on the first `HUD_Redraw` where `GetLocalPlayer()` is valid (never in `HUD_Init`), pushing only saved preferences (not `amx_gamemode`).
- **Command Contracts:**
  - `amx_set_gamemode <0..2>`
  - `dm_set_killpulse <0|1> [dur]`
  - `dm_set_bounty <0|1> [wpn_mode]`
  - `csdm_set_smart_spawn <0|1>`
  - `dm_set_hs_refill <0|1>`
  - `retake_set_config <abilities 0|1> <bots 3..5> [c4_time 15..40]`
  - `amx_set_abilities_round_reset <0|1>`

### 3.3 Server -> Client `SVC_DIRECTOR` Wire Protocol (`msg 51`, `DRC_CMD_MESSAGE = 6`)
Wire envelope (same pattern as `VREP:`):
`message_begin(MSG_ONE_UNRELIABLE, 51, _, id)` (or `MSG_ONE` for critical transitions), `write_byte(strlen(packet) + 31)`, `write_byte(6)`, `write_byte(0)`, `write_long(0)`, `write_long(_:-2.0)`, `write_long(_:-2.0)`, 4 zero `long`s, `write_string(packet)`.

- **CRITICAL `crosshair.dll` Guard:** `Crosshair_DirectorMessage` (`crosshair.cpp`) MUST ignore `DMKP:`, `VIPB:`, `RETK:`, and `ESCA:` (like `VREP`) before chaining `gExportfuncs.HUD_DirectorMessage`, otherwise any ASCII digit triggers a fake `DamageIndicator_Add()` hit.
- **Map Change / Reset Clear:** `spec_xray`, `world_mod`, and `valorant_hud` MUST clear all transient pulse/bounty/mode/Last-Stand state inside `HUD_VidInit` and `HUD_Reset`, and every `HUD_DirectorMessage` hook MUST chain `gExportfuncs.HUD_DirectorMessage(iSize, pbuf)`.

| Prefix | Format | Consumers | Semantics |
|---|---|---|---|
| `DMKP:` | `DMKP:<duration_sec>` | `spec_xray.dll` | Kill-Pulse WH (`2.0..3.0s` normal kill, `4.50s` VIP Bounty kill, `0.00` clears immediately on death/spawn). Alpha fades `100% -> 0%`. |
| `VIPB:` | `VIPB:<active>:<targetEnt>:<timeLeft>:<streak>:<mapRecord>:<maxTime>` | `spec_xray.dll`, `valorant_hud.dll` | `active` (`0/1`), `targetEnt` (`1..32`, `0` pending), `timeLeft`, `streak`, `mapRecord`, `maxTime` (`14/12/10/9s`). `spec_xray` highlights only `targetEnt` in Gold `(255,215,0)` + `BOUNTY` tag even with `spec_xray == 0`; `valorant_hud` renders `BOUNTY x<streak>`, thin bar, `REC: <mapRecord>`. |
| `RETK:` | `RETK:<active>:<site>:<aliveBots>:<bombLeft>:<wins>:<streak>:<state>:<bx>:<by>:<bz>` | `valorant_hud.dll`, `spec_xray.dll` | `site` (`A`/`B`), `state` (`0=idle, 1=live, 2=round_end`), grounded C4 world pos `(bx,by,bz)`. Renders C4 timer in top timer capsule, Retake HUD pill, and dynamic 3D C4 marker in `spec_xray`. |
| `ESCA:` | `ESCA:<active>:<wave>:<aliveBots>:<streak>:<bestStreak>:<state>` | `valorant_hud.dll` | `wave` (`1..5`), `state` (`0=idle, 1=fighting, 2=intermission`). Renders Escalation HUD pill. |

---

## 4. Feature Summary: 5 DM Upgrades (R2) & 3 Pure-Gunplay Modes (R3–R5)

### 4.1 Default Deathmatch Upgrades (R2 — `amx_gamemode == 0`)
1. **Kill-Pulse WH (`dm_killpulse`, `dm_killpulse_dur`):** On human kill in DM, `dm_upgrades.sma` triggers `caster_pvs_set_pulse` and sends `DMKP:<dur>` (`2.0..3.0s`); `DMKP:0.00` clears on death/spawn. Regular WH stays off.
2. **Last Stand (`wm_last_stand`, `wm_last_stand_hp`, `wm_last_stand_strength`):** Client-only `world_mod.dll` effect when alive HP `< wm_last_stand_hp` (`25`). Uses transient `s_flLastStandIntensity` (`u_lastStand`) across **both** early-exit Scene FBO guards (`WorldShader_BeginScene` & `WorldShader_ExecutePostProcess`), **all 3** shader upload branches (`isDownscaling`, `gridActive`, native `g_uiFastPostProcessProgram`), and **both** `gl_FragColor` outputs (sky-exclude early return + final output) in `g_szFastPostProcessFS` / `g_szGridPostProcessFS`. Restores **exact** user `world_mod` settings on heal/death/disable with zero mutation of `g_Settings` / `wm_*`, zero FOV change, and zero screen shake.
3. **VIP Bounty (`dm_bounty`, `dm_bounty_weapon_mode`):** `dm_upgrades.sma` picks an alive, **non-spawn-protected** (`!csdm_is_protected(bot)` and `DAMAGE_NO` check) enemy bot within `600..1500u` `1.5s` after spawn/resolution with shrinking timer `14 -> 12 -> 10 -> 9s` by `min(streak, 3)`. Killing the target grants Full Reset (`100 HP`, `100 Armor`, full clips without reload, `amx_reset_abilities_cd`), extended `4.50s` Kill-Pulse, subtle `buttons/blip2.wav` confirmation, weapon switch per `dm_bounty_weapon_mode`, `BOUNTY xN` streak + per-map record in `nvault("bounty_records")`.
4. **Smart Spawn Density (`csdm_smart_spawn`):** In `csdm_core.sma` (`DoCustomSpawn`), YaPB bots prefer Tier 1 (`500..1400u` from human, outside FOV `dot < 0.45`, blocked LOS `fraction < 0.98`), Tier 2 (`500..1400u`, blocked LOS), Tier 3 classic fallback (`>600u`).
5. **Headshot Refill (`dm_hs_refill`):** In `csdm_core.sma` (`Event_DeathMsg`), headshot kill with `dm_hs_refill == 1` refills primary + secondary magazines to 100% (`g_iMaxClip[wpn_id]`) and grants `+25 HP` (capped at `100`), cleanly replacing partial `+30 HP` / `+10` clip without bonus damage. Stacks cleanly with VIP Bounty Full Reset.

### 4.2 `csdm_core.sma` Yield Contract & Ability Gates
- When `amx_gamemode != 0`, `csdm_core.sma` yields:
  - `Task_CleanMap`: preserves `func_bomb_target`/`info_bomb_target` when `amx_gamemode == 1`; does not override `yb_quota`, `mp_timelimit`, or `RoundTime`.
  - `Task_CheckTimeleft`, `OnPlayerKilled_Post`, `Message_TeamInfo`, `OnPlayerSpawn_Post`, `OnPlayerTakeDamage_Pre`, `OnPlayerTraceAttack_Pre`, `Event_DeathMsg`: skips CSDM respawn loops, spawn protection, FFA team-swapping, weapon menus, Arms Race, and kill heal/ammo (keeping `VREP:` combat report and exposing `csdm_is_protected(id)`).
- `ability_phase.sma`, `ability_push.sma`, `ability_recall.sma`, `ability_teleport.sma`: gate activation on `amx_abilities_enable > 0`, expose `amx_reset_abilities_cd`, and force-clear active states/cooldowns when `amx_abilities_enable == 0`.

### 4.3 Independent Pure-Gunplay Modes (Retake & Escalation)
- **Solo Fast Retake (`amx_gamemode == 1`, `mode_retake.sma`):**
  - Configs in `cstrike\addons\amxmodx\configs\retake\<map>.cfg` for `de_dust2`, `css_dust2night_go`, `de_mirage` (alias `de_mirage_custom`), `css_mirage_go` (alias `css_miragewinter_go`), `de_inferno`, `css_inferno`.
  - 1 CT human vs `retake_bots` (`3..5`) T bots; `retake_abilities` controls `amx_abilities_enable`.
  - Spawns grounded planted C4 (`models/w_c4.mdl`, `retake_c4_time` 25s default, `TE_GLOWSPRITE`, real blast damage 1750u/500 max dmg, defusable via `IN_USE` within 64u for 5.0s with `BarTime`), alternates sites `A <-> B`, enforces Anchor/Roamer site leash (`460u`/`680u`), and restarts next round in `1.5s`.
- **Escalation / Gauntlet (`amx_gamemode == 2`, `mode_escalation.sma` + `gauntlet_arena.bsp`):**
  - Dedicated balanced `1664 x 1664` arena `gauntlet_arena.bsp` generated by `cstrike\tools\vhlt\gen_gauntlet_arena.py`, compiled with VHLT x64, with `addons\amxmodx\configs\csdm\spawns\gauntlet_arena.spawns.cfg`, YaPB `addons\yapb\data\graph\gauntlet_arena.graph`, thumbnail `cstrike\metahook\maps\gauntlet_arena.png`, and entry in `addons\amxmodx\configs\csdm\maps.ini`.
  - Human spawns behind perimeter cover (outer `info_player_deathmatch` pool, never center) facing directly toward the first bot at the opposite end of the arena (`>= 85%` of max distance).
  - Waves `1 -> 2 -> 3 -> 4 -> 5 -> 5...` (`100 HP`, `100 Armor`) spawn on the opposite half of the arena from the player. Wave clear (and wave start) restores `100 HP`, `100 Armor`, cancels active reloads, and refills full clip + reserve ammo, increments streak (`nvault("escalation_records")`), and starts next wave after `1.0s`; player death resets to wave `1` after `1.5s`.

---

## 5. Critical Safety Rules & Canonical Build / Verification Commands

### 5.1 Non-Negotiable Safety Rules (`AGENTS.md` + User Request)
1. **No Section 3 / No Arcade Gimmicks:** NEVER implement Zip-Hook (`+uk_whiplash`) or Wall-Kick; NEVER add screen shake (`ScreenShake`), fixed FOV changes, bonus weapon damage, or mass oneshots.
2. **Single Menu Rule:** ALL UI controls MUST reside in `master_menu.dll` (`master_menu.cpp`, `master_menu_gui.cpp`). NEVER add separate ImGui menus in other plugins.
3. **Windows 11 Smart App Control (SAC) & Build Safety:**
   - NEVER sign `.dll` files with self-signed certificates (`Status: NotSigned` required).
   - NEVER link directly into `cstrike\metahook\plugins\`; always compile locally to `*_local.dll`, stop `hl.exe`/`metahook.exe`, delete old DLL, atomically copy, and run `Unblock-File`.
   - NEVER create custom `.exe` launchers (use `wscript.exe` + `.vbs` or standard cmd/PowerShell).
   - NEVER replace root `Half-Life\steam_api.dll`, NEVER switch Steam branch to `steam_legacy`, and NEVER call `SDL_SetRelativeMouseMode` / `SDL_ShowCursor` directly.

### 5.2 Canonical Build Commands
- **MetaHook C++ Plugins (`C:\w64devkit\w64devkit\bin\g++.exe`, 32-bit `-m32 -shared -O2 ... -static-libgcc -static-libstdc++ -finput-charset=UTF-8 -fexec-charset=UTF-8`):**
  ```cmd
  cmd /c "cd /d \"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\" && build.bat"
  cmd /c "cd /d \"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\crosshair\" && build.bat"
  cmd /c "cd /d \"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\spec_xray\" && build.bat"
  cmd /c "cd /d \"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\" && build.bat"
  cmd /c "cd /d \"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\valorant_hud\" && build.bat"
  ```
  Verify `NotSigned` on all deployed DLLs:
  ```powershell
  Get-AuthenticodeSignature "c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\*.dll" | Select-Object Path, Status
  ```
- **AMX Mod X Plugins (`amxxpc.exe`):**
  ```powershell
  & "c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\amxxpc.exe" `
    "c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\<name>.sma" `
    "-i c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\include" `
    "-oc:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\plugins\<name>.amxx"
  ```
- **Escalation Arena Map (`cstrike\tools\vhlt\`):**
  ```cmd
  hlcsg_x64.exe -nowadtextures -wadautodetect "gauntlet_arena"
  hlbsp_x64.exe "gauntlet_arena"
  hlvis_x64.exe "gauntlet_arena"
  hlrad_x64.exe -extra "gauntlet_arena"
  ```
- **Headless ReHLDS Verification Harness (no client launch required):**
  ```cmd
  "c:\Program Files (x86)\Steam\steamapps\common\Half-Life\rehlds_server\hlds.exe" -game cstrike -console -condebug -noipx -insecure +ip 127.0.0.1 +port 27018 +maxplayers 20 +map de_dust2 +sys_ticrate 1000
  ```
  Send UDP RCON (`rcon_password "123"`) across `de_dust2`, `de_mirage`, `css_mirage_go`, `de_inferno`, `gauntlet_arena`:
  - `amxx plugins` (0 `bad load` / `error`)
  - `amx_set_gamemode 0..3` + CVar readbacks
  - YaPB `.graph` loading (no `There is no graph found`)
  - Inspect `rehlds_server\qconsole.log` and `cstrike\addons\amxmodx\logs\L*.log`, then send `quit` via RCON.

---

## 6. Milestone Status Table

| Milestone | Scope | Status | Notes |
|---|---|---|---|
| **M1: Git & Context** | Verify clean Git baseline `fade20d` (`backup-pre-modes-2026-12-22`) & create `PROJECT_CONTEXT.md` | **Complete** | Self-contained baseline & final handoff doc |
| **M2a: `spec_xray.dll`** | Kill-Pulse WH (`DMKP:`), VIP Bounty gold highlight (`VIPB:`), 5 bypass gates + FFA enemy fix | **Complete** | Compiled local -> deployed `NotSigned` |
| **M2b: `world_mod.dll`** | Last Stand (`<25 HP`) exact-restore shader + Hot Sector OpenGL floor ring (`HSEC:`) | **Complete** | Exact restoration verified; `NotSigned` |
| **M2c: `valorant_hud.dll`** | `BOUNTY xN` + map record, Hot Sector, Retake & Escalation HUD pills + resets | **Complete** | Compiled local -> deployed `NotSigned` |
| **M2d: `master_menu.dll`** | All new CVars, deferred preference sync, Maps & Match/CSDM UI | **Complete** | Single-menu UI & sync complete; `NotSigned` |
| **M2e: `crosshair.dll`** | Ignore `DMKP:`, `VIPB:`, `HSEC:`, `RETK:`, `ESCA:` in `Crosshair_DirectorMessage` | **Complete** | Guard added before chaining; `NotSigned` |
| **M3a: Server DM & Unblocker** | `caster_xray_unblocker` natives, `csdm_core` yield + Smart Spawn + HS Refill, `dm_upgrades`, ability gates | **Complete** | Compiled cleanly with `amxxpc.exe` |
| **M3b: Escalation Arena Map** | Procedural `gauntlet_arena.bsp` (VHLT), `addons\amxmodx\configs\csdm\spawns\gauntlet_arena.spawns.cfg`, YaPB `.graph`, thumbnail, `maps.ini` | **Complete** | Balanced 1664x1664 arena + nav graph verified |
| **M3c: 3 Game Modes (AMXX)** | `mode_coordinator`, `mode_retake`, `mode_hotsector`, `mode_escalation`, configs, `plugins.ini` | **Complete** | All 3 modes + configs compiled & loaded |
| **M4: Build & Verification** | Compile all 5 DLLs & `.amxx`, verify `NotSigned`, headless ReHLDS & BSP/Hull checks, finalize `PROJECT_CONTEXT.md` | **Complete (PASS)** | Gate 1 & Gate 2 PASSED: 10/10 `NotSigned` DLLs, 28/28 running AMXX plugins across `de_dust2`/`de_mirage`/`css_mirage_go`/`de_inferno`/`gauntlet_arena`, 0 runtime errors, 0 BSP/Hull errors |
