## 2026-10-02T03:54:37Z
You are Worker 3 assigned to Milestone M3 (World Mod Sync & Blur Decouple, Maps Overhaul & CSDM Management).

MANDATORY INTEGRITY WARNING:
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_worker_m3
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md (specifically Follow-up — 2026-10-02T03:21:05Z).
Project Scope: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2\PROJECT.md
Survey Analysis & Handoff:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_3\analysis.md
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_3\handoff.md
Reference AMX Mod X Script:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\csdm_core.sma

You have exclusive write ownership of:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp (for DrawTab_World, DrawTab_Maps, DrawTab_Match)
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_shader.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_mod.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini

Key Tasks:
1. Requirement R4 (World Module Synchronization & Motion Blur Separation):
   - In `master_menu.cpp` (and `world_mod.cpp`), register all `wm_*` cvars with `FCVAR_ARCHIVE`:
     `wm_grading`, `wm_saturation`, `wm_contrast`, `wm_brightness`, `wm_temperature`, `wm_sharpen`, `wm_night`, `wm_night_darkness`, `wm_sunset`, `wm_sunset_warmth`, `wm_asphalt`.
     This fixes the root-cause bug where sliders and checkboxes bounced back to fallback values.
   - Register engine commands `wm_preset` and `wm_reset`.
   - In `master_menu_gui.cpp` (`DrawTab_World`), correctly map UI preset buttons to `world_mod.h`'s `ColorGradingPreset` enum: `{ 1, 5, 4, 3, 6, 2, 7 }` (1: CS2 Clean, 5: Night, 4: Sunset, 3: Noir, 6: Asphalt, 2: Cyberpunk, 7: Synthwave).
   - In `world_shader.cpp`, guard lighting uniforms and post-processing with `g_Settings.master_enable`. Ensure enabling Motion Blur (`ch_mb_enable 1` / `mbActive`) operates purely on blur without activating night mode or world darkening. In `configs/world_mod.ini`, set `night_enable=0`.
2. Requirement R6 (Maps Module Overhaul):
   - In `DrawTab_Maps`, load and cache map thumbnails from `cstrike/metahook/maps/%s.png` using `stb_image.h` into OpenGL textures.
   - Remove redundant `[+] Сменить` and `Ротация` buttons.
   - Turn each map card tile into an interactive 16:9 thumbnail button that directly issues `amx_csdm_change_map "%s"` and closes the menu (`MasterMenu_Close()`).
3. Requirement R7 (Match & CSDM Management Fixes):
   - Fix bot buttons: execute `csdm_bot_add`, `csdm_bot_kick`, `csdm_bot_kickall`.
   - Fix weapon loadouts: wire to `csdm_set_primary <0..6>` and `csdm_set_secondary <0..2>` using the 7 CSDM primary weapons and 3 secondary pistols, highlighting active loadout.
   - Fix GunGame toggle: cleanly execute `csdm_set_gungame 1/0` with persistent state. Remove `[VIP]` badge and verbose descriptions.
4. Verification:
   - Run `build.bat` in `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu` to ensure 0 compiler errors and output of `master_menu.dll`.
   - Also run `build.bat` in `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod` to ensure clean build of `world_mod.dll`.
   - Write your report to `handoff.md` in your working directory.
   - Send a message to parent when complete.
