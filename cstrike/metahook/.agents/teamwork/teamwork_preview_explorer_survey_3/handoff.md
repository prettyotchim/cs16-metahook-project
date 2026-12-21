# Handoff Report: World Module Synchronization, Motion Blur Separation, Maps Module Overhaul, and Match/CSDM Controls (R4, R6, R7)

## 1. Observation
### Requirement R4 (World Module Synchronization & Motion Blur Separation)
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp`:
  - Lines 108–132:
    `GetCVarFloat(const char* name, float defVal = 0.0f)` calls `gEngfuncs.pfnGetCvarPointer(name)` and returns `defVal` if NULL.
    `SetCVarFloat(const char* name, float val)` calls `gEngfuncs.Cvar_SetValue(name, val)`.
  - Lines 916–974:
    References cvars `wm_grading`, `wm_saturation`, `wm_contrast`, `wm_brightness`, `wm_temperature`, `wm_sharpen`, `wm_night`, `wm_night_darkness`, `wm_sunset`, `wm_sunset_warmth`, `wm_asphalt`.
  - Lines 898–905:
    Executes command `wm_preset %d` with `i + 1` based on array: `{"CS2 Clean", "Глубокая ночь", "Закат / Golden", "Нуар (B&W)", "Асфальт Dark", "Cyberpunk 2077", "Synthwave 80s"}`.
  - Line 979:
    Executes command `wm_reset`.
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod`:
  - `world_mod.cpp`, `world_mod_gui.cpp`, and `world_shader.cpp` do NOT register any `wm_*` cvars. Only `world_menu`, `wm_menu`, and `ch_mb_*` are registered.
  - `world_mod.h` enum `ColorGradingPreset` (lines 7–18):
    `1: PRESET_CS2_CLEAN`, `2: PRESET_CYBERPUNK`, `3: PRESET_NOIR`, `4: PRESET_SUNSET`, `5: PRESET_DEEP_NIGHT`, `6: PRESET_ASPHALT_DARK`, `7: PRESET_SYNTHWAVE80S`.
  - Neither `wm_preset` nor `wm_reset` are registered as engine commands in `world_mod` or `master_menu`.
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_shader.cpp`:
  - Line 1967: `bool anyLightingActive = g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable;` (does not check `g_Settings.master_enable`).
  - Line 2012: `if ((!g_Settings.master_enable && !mbActive) || (!anyLightingActive && !anyGradingActive && !gridActive))` (bypasses passthrough when `mbActive` is true and `night_enable` is true).
  - Lines 2211–2212: `pglUniform1i(u_loc_fast_nightEnable, g_Settings.night_enable ? 1 : 0); pglUniform1f(u_loc_fast_nightDarkness, g_Settings.night_darkness);` (runs night shader regardless of `master_enable`).
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini`:
  - Lines 7–8: `night_enable=1`, `night_darkness=0.790`, while `master_enable=0`.

### Requirement R6 (Maps Module Overhaul)
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\maps`:
  - 31 PNG screenshots exist (`de_dust2.png`, `de_inferno.png`, `css_mirage_go.png`, etc.).
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`:
  - `stb_image.h` is present.
  - Lines 1408–1430 in `master_menu_gui.cpp`:
    Does not render any screenshot image. Contains redundant buttons `[+] Сменить` and `Ротация`.
    Clicking `[+] Сменить` runs `changelevel %s`.
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\csdm_core.sma`:
  - Line 202: `register_clcmd("amx_csdm_change_map", "cmd_change_map");`.
  - Line 2606: `public cmd_change_map(id)` executes authoritative `SafeChangeLevel(arg)`.

### Requirement R7 (Match & CSDM Management Fixes)
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\csdm_core.sma`:
  - Line 242: `register_clcmd("csdm_bot_add", "Cmd_BotAdd_Ext");` (`server_cmd("yb add^n"); server_cmd("bot_add^n");`).
  - Line 243: `register_clcmd("csdm_bot_kick", "Cmd_BotKick_Ext");` (`server_cmd("yb kick^n"); server_cmd("bot_kick^n");`).
  - Line 244: `register_clcmd("csdm_bot_kickall", "Cmd_BotKickAll_Ext");` (`server_cmd("yb kickall^n"); server_cmd("bot_kickall^n");`).
  - Line 236: `register_clcmd("csdm_set_gungame", "Cmd_SetGunGame_Ext");` (`SetArmsRaceMode(bAR);`).
  - Line 133: `g_szPrimaryNames[][] = { "M4A1", "AK-47", "AWP", "Scout", "FAMAS", "MP5", "M3 Super90" };` (indices 0..6).
  - Line 136: `g_szSecondaryNames[][] = { "Desert Eagle", "USP", "Glock 18" };` (indices 0..2).
  - Line 232: `register_clcmd("csdm_set_primary", "Cmd_SetPrimary_Ext");`.
  - Line 233: `register_clcmd("csdm_set_secondary", "Cmd_SetSecondary_Ext");`.
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp`:
  - Line 1456: Runs `bot_add` instead of `csdm_bot_add`.
  - Line 1464: Runs `bot_kick` instead of `csdm_bot_kickall`.
  - Line 1468: Displays `"[VIP] Режим Gun Game: автоматическая выдача оружия за фраги"`, reads/writes non-existent `mm_gungame`, never executes `csdm_set_gungame`.
  - Lines 1481–1512: Runs `give weapon_*` with arbitrary weapons ("Galil", "SG-552", "AUG"), failing to use `csdm_set_primary` / `csdm_set_secondary`.

---

## 2. Logic Chain
1. **Bounce-Back Reason**: `GetCVarFloat` queries `pfnGetCvarPointer("wm_saturation")`. Because `wm_saturation` was never registered with the GoldSrc engine by either `master_menu` or `world_mod`, `pfnGetCvarPointer` returns `NULL`. `GetCVarFloat` falls back to its default argument (`1.25f`) every frame. Calling `Cvar_SetValue` has no effect on an unregistered cvar. Hence, any slider drag snaps back to the fallback value on the very next frame.
2. **Preset Scrambling Reason**: In `master_menu_gui.cpp`, the preset buttons are indexed 1 to 7 sequentially based on their UI layout order (`CS2 Clean`, `Глубокая ночь`, `Закат`, `Нуар`, `Асфальт`, `Cyberpunk`, `Synthwave`). However, in `world_mod.h`, `PRESET_CYBERPUNK` is 2, `PRESET_NOIR` is 3, `PRESET_SUNSET` is 4, and `PRESET_DEEP_NIGHT` is 5. Because the button indices were not mapped to the enum values, clicking "Глубокая ночь" requested Cyberpunk, and clicking "Закат" requested Noir.
3. **Motion Blur Darkening Reason**: In `world_shader.cpp`, line 2012 only takes the clean passthrough branch if `!anyLightingActive && !anyGradingActive && !gridActive`. But `anyLightingActive` checked `g_Settings.night_enable` without requiring `g_Settings.master_enable`. Since `world_mod.ini` had `night_enable=1`, `anyLightingActive` evaluated to `true`. Thus, enabling Motion Blur caused `WorldShader_ExecutePostProcess` to execute the full night shader (`u_loc_fast_nightEnable = 1`), darkening the entire map even though the user only enabled motion blur.
4. **Maps Overhaul Reason**: Redundant buttons `[+] Сменить` and `Ротация` waste card space and require double navigation. Rendering `cstrike/metahook/maps/<mapName>.png` directly in the card using `stb_image.h` and triggering `amx_csdm_change_map "<mapName>"` upon clicking the card achieves genuine 1-click map changing.
5. **CSDM Integration Reason**: GoldSrc servers running CSDM AMX Mod X handle bot management through `csdm_bot_add`, `csdm_bot_kick`, and `csdm_bot_kickall`, weapon equipping through `csdm_set_primary <0..6>` and `csdm_set_secondary <0..2>`, and Arms Race through `csdm_set_gungame <0|1>`. Replacing `bot_add` and `give weapon_*` with these authoritative commands guarantees immediate server-side execution.

---

## 3. Caveats
- No caveats regarding CSDM server commands: verified directly against authoritative AMX Mod X script `csdm_core.sma`.
- No caveats regarding `world_mod` shader pipeline: verified directly against `world_shader.cpp` and `world_mod.cpp`.
- Read-only constraint strictly observed: no source files modified, no builds executed during investigation.

---

## 4. Conclusion
1. **World Synchronization (R4)**:
   - Register all `wm_*` cvars in `master_menu` (and synchronize in `world_mod`) using `gEngfuncs.pfnRegisterVariable(..., FCVAR_ARCHIVE)`.
   - Register `wm_preset` and `wm_reset` engine commands, correctly mapping UI button indices to `world_mod.h`'s `ColorGradingPreset` enum: `{ 1, 5, 4, 3, 6, 2, 7 }`.
   - In `world_shader.cpp`, guard all lighting/grading shader uniforms with `g_Settings.master_enable`. When only Motion Blur is active, execute the neutral passthrough blit. Set `night_enable=0` in `world_mod.ini`.
2. **Maps Overhaul (R6)**:
   - Load map thumbnails from `cstrike/metahook/maps/%s.png` via `stbi_load` into OpenGL textures.
   - Remove `[+] Сменить` and `Ротация` buttons.
   - Make each card an interactive 16:9 tile that immediately executes `amx_csdm_change_map "%s"` and closes the menu on click.
3. **Match & CSDM Controls (R7)**:
   - Wire bot buttons to `csdm_bot_add`, `csdm_bot_kick`, and `csdm_bot_kickall`.
   - Wire weapon loadouts to `csdm_set_primary <0..6>` and `csdm_set_secondary <0..2>` using the 7 CSDM primary weapons and 3 secondary pistols, highlighting the active selection.
   - Wire GunGame toggle to `csdm_set_gungame <1|0>` with persistent state. Remove `[VIP]` and long paragraphs.

---

## 5. Verification Method
1. **Inspect Target Files**:
   - `source/master_menu/master_menu_gui.cpp`
   - `source/world_mod/world_shader.cpp`
   - `source/world_mod/world_mod.cpp`
   - `cstrike/metahook/configs/world_mod.ini`
2. **Build Verification**:
   - In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`:
     Run `build.bat` using GCC 32-bit (`C:\w64devkit\bin\g++.exe`) to confirm clean compilation and deployment to `cstrike/metahook/plugins/master_menu.dll`.
   - In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod`:
     Run `build.bat` to confirm clean compilation and deployment to `cstrike/metahook/plugins/world_mod.dll`.
3. **Runtime Invalidation Conditions**:
   - Sliders bouncing back when dragged in Master Menu World tab.
   - Screen darkening or applying moonlight tint when toggling `ch_mb_enable 1` without night mode enabled.
   - Map cards failing to show PNG thumbnails or requiring secondary button clicks.
   - Bot buttons executing `bot_add` instead of `csdm_bot_add`.
