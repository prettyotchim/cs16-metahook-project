# Dispatch for Reviewer 2

Target: Reviewer 2 (3D Viewport, Studio Player Preview, World Mod Sync, Maps Overhaul, CSDM Controls, Skins UV/Equip)
Scope: R3, R4, R6, R7, R8
Target Files:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\player_preview.h / .cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp (Visuals, World, Maps, Match, Skins tabs)
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_shader.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_mod.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini
Reference Files:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2\PROJECT.md
Working Directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_reviewer_2

Verification Duties:
1. Verify Visuals 3D studio player model preview, bone evaluation, weapon attachment, live X-Ray ESP overlays, turntable yaw, zoom, and team/model selection.
2. Verify Skins 3D viewport UV inversion fix `uv0=(0,1), uv1=(1,0)`, real model catalog from `cstrike/models/custom_skins/`, authoritative equip `amx_set_skin`, canvas click inspect, and removal of "Перчатки" checkbox.
3. Verify World module CVar synchronization with `FCVAR_ARCHIVE`, preset mapping `{ 1, 5, 4, 3, 6, 2, 7 }`, and complete decoupling of Motion Blur from night darkening.
4. Verify Maps tab PNG thumbnail previews from `cstrike/metahook/maps/*.png`, removal of redundant buttons, and 1-click map change `amx_csdm_change_map`.
5. Verify CSDM match controls: bot commands `csdm_bot_*`, weapon loadouts `csdm_set_primary / secondary`, and GunGame toggle `csdm_set_gungame 1/0`.
6. Run `build.bat` in both `master_menu` and `world_mod`.
7. Deliver verdict (APPROVE or REQUEST_CHANGES) in `handoff.md` and report to parent.

## 2026-10-02T04:09:11Z
You are Reviewer 2 (3D Viewport, Studio Player Preview, World Mod Sync, Maps Overhaul, CSDM Controls, Skins Specialist).
Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_reviewer_2
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
Project Scope: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2\PROJECT.md
Target Files:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\player_preview.h / .cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_shader.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_mod.cpp
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini

Tasks:
1. Examine code changes against Requirements R3, R4, R6, R7, R8:
   - Visuals tab: verify full 3D studio player model preview port, bone evaluation, weapon attachment, live X-Ray ESP overlays (boxes, skeletons, head hitboxes, snaplines, badges), turntable yaw, zoom, and team/model selection.
   - Skins tab: verify UV inversion `uv0=(0,1), uv1=(1,0)`, real model catalog from `cstrike/models/custom_skins/`, authoritative equip `amx_set_skin`, canvas click inspect, and removal of "Перчатки" checkbox.
   - World tab: verify `wm_*` cvars registered with `FCVAR_ARCHIVE`, preset mapping `{ 1, 5, 4, 3, 6, 2, 7 }`, and complete decoupling of Motion Blur from night darkening.
   - Maps tab: verify PNG thumbnail previews from `cstrike/metahook/maps/*.png`, removal of redundant buttons, and 1-click map change `amx_csdm_change_map`.
   - Match/CSDM tab: verify bot commands `csdm_bot_*`, weapon loadouts `csdm_set_primary / secondary`, and GunGame toggle `csdm_set_gungame 1/0`.
2. Run `build.bat` in `source/master_menu` and `source/world_mod` to confirm clean builds.
3. Write your review report to `handoff.md` with explicit verdict: `APPROVE` or `REQUEST_CHANGES`.
4. Send a message to parent when done.
