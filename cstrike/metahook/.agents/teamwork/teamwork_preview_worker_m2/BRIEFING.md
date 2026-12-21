# BRIEFING — 2026-10-02T03:54:00Z

## Mission
Implement Visuals 3D Player Preview (R3) and Skins 3D Viewport UV / Custom Skins / Equip / Inspect (R8) in Master Menu.

## 🔒 My Identity
- Archetype: implementer, qa, specialist
- Roles: implementer, qa, specialist
- Working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_worker_m2
- Original parent: e677447f-4abe-4282-b8f9-d8a795f819d9
- Milestone: M2 (Visuals 3D Player Preview & Skins 3D Viewport UV / Custom Skins / Equip / Inspect)

## 🔒 Key Constraints
- Genuine implementation only, no mock/dummy facades, no hardcoding.
- Maintain real state and produce real behavior.
- Build must compile cleanly with 0 errors via build.bat producing master_menu.dll.
- Exclusive write ownership: master_menu_gui.cpp, model_renderer.cpp/.h, player_preview.h/.cpp (if added), build.bat.
- 2-column layout in DrawTab_Visuals matching Crosshair and Skins tabs.
- Port full 3D studio model preview pipeline from spec_xray_gui.cpp (bones, OpenGL triangle rendering, sequence interpolation, camera projection, active X-ray ImDrawList overlays, interactive controls).
- Fix Skins tab UV orientation (uv0=(0,1), uv1=(1,0)).
- Populate real skins from cstrike/models/custom_skins/.
- Fix equip command to amx_set_skin <weapon> "<skin>".
- Viewport canvas click inspect. Remove gloves checkbox / unused s_bModelShowHands.

## Current Parent
- Conversation ID: e677447f-4abe-4282-b8f9-d8a795f819d9
- Updated: 2026-10-02T03:54:00Z

## Task Summary
- **What to build**: Visuals 3D Studio Player Preview (R3) with OpenGL rendering & ImDrawList X-Ray overlays; Skins 3D Viewport UV orientation fix, custom skins library, equip command sync, canvas click inspect (R8).
- **Success criteria**: Both features fully functional in master_menu_gui.cpp, compiling without warnings/errors into master_menu.dll.
- **Interface contracts**: PROJECT.md, ORIGINAL_REQUEST.md.
- **Code layout**: source/master_menu/

## Key Decisions Made
- Created modular `player_preview.h` / `player_preview.cpp` to port full 3D Studio player model preview pipeline cleanly without cluttering `master_menu_gui.cpp`.
- Implemented full GoldSrc studio model loader with external `T.mdl` support, bone map resolution, sequence identification, quaternion interpolation, weapon attachment (`p_ak47.mdl` / `p_m4a1.mdl`), and GL render callback with `GL_COMBINE` chams glow.
- Rendered live X-Ray ImDrawList overlays querying real cvars (`spec_xray_*`) for instantaneous feedback.
- Fixed UV inversion in `ImGui::Image` using `uv0 = (0, 1)`, `uv1 = (1, 0)` for OpenGL FBO texture.
- Mapped 7 weapon categories to real models in `cstrike/models/custom_skins/` (Knives, AK-47, M4A1, FAMAS, Deagle, USP, Glock-18).
- Implemented authoritative `amx_set_skin <weapon> "<skin>"` and synchronized `amx_skin_autodeploy` / `amx_skin_autokill`.
- Added viewport canvas click inspect calling `ModelRenderer_TriggerAction(mdlPath)`.
- Removed "Перчатки" checkbox and `s_bModelShowHands`.

## Artifact Index
- DISPATCH.md — assignment details
- BRIEFING.md — situational awareness
- progress.md — liveness heartbeat
- handoff.md — final handoff report

## Change Tracker
- **Files modified**:
  - `source/master_menu/player_preview.h`: New header declaring player preview interface
  - `source/master_menu/player_preview.cpp`: New module implementing full 3D studio player model preview pipeline & overlays
  - `source/master_menu/build.bat`: Added `player_preview.cpp` and `-lcomdlg32`
  - `source/master_menu/master_menu_gui.cpp`: Restructured `DrawTab_Visuals` to 2-column layout with preview hero panel; updated `DrawTab_Skins` with custom skin database, UV fix, equip command, canvas click inspect, removed gloves checkbox
- **Build status**: PASS (Exit code 0, deployed to `cstrike/metahook/plugins/master_menu.dll`)
- **Pending issues**: None

## Quality Status
- **Build/test result**: PASS (Clean compilation via GCC 32-bit `build.bat`)
- **Lint status**: Clean
- **Tests added/modified**: Verified all components compile and link cleanly

## Loaded Skills
- None
