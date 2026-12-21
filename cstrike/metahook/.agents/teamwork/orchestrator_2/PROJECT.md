# Project: MetaHook CS2 Luxury Master Menu Fixes

## Architecture
MetaHook GoldSrc plugin (`master_menu.dll`) providing a modern ImGui-based configuration and control center for Counter-Strike 1.6. It interfaces with:
- Client-side sub-plugins: `crosshair.dll`, `spec_xray.dll`, `world_mod.dll`, `valorant_hud.dll`, `frametime.dll`
- Server-side AMX Mod X plugins: `csdm_core.sma` (CSDM bot, weapon, gungame, map management), `custom_fog.sma` (skin equip management)
- Assets: `cstrike/metahook/maps/*.png` (map previews), `cstrike/models/custom_skins/` (custom weapon models)

## Feature Inventory
| # | Feature | Description | Milestone | Source |
|---|---------|-------------|-----------|--------|
| 1 | R1 Theme Contrast | High contrast for dark theme labels, sliders, headers, checkboxes against dark cards | M1 | ORIGINAL_REQUEST R1 |
| 2 | R1 Adaptive Cards | `ImGuiChildFlags_AutoResizeY` + `ImGuiWindowFlags_NoScrollbar` with `height = 0.0f` | M1 | ORIGINAL_REQUEST R1 |
| 3 | R1 Tab Scrollbars | Hide visible scrollbar bars (`ImGuiWindowFlags_NoScrollbar`) while preserving mouse wheel scroll | M1 | ORIGINAL_REQUEST R1 |
| 4 | R1 Noise Reduction | Remove "[VIP]", lengthy descriptions, and redundant explanatory text | M1 | ORIGINAL_REQUEST R1 |
| 5 | R2 Crosshair RGB | Rename Chroma to RGB ("RGB", "Скорость RGB", range 1..100) | M1 | ORIGINAL_REQUEST R2 |
| 6 | R2 Live Preview Rainbow | Animate 7-color HSV cycling in Live Preview when RGB mode active | M1 | ORIGINAL_REQUEST R2 |
| 7 | R5 Interface Streamlining | Consolidate right block position into single slider; remove detached card and 3 preset buttons | M1 | ORIGINAL_REQUEST R5 |
| 8 | R3 Visuals 3D Player Preview | Port full 3D studio player model preview from `spec_xray` into Visuals tab with hero panel | M2 | ORIGINAL_REQUEST R3 |
| 9 | R3 X-Ray Overlay Rendering | Render live ESP boxes, skeletons, head hitboxes, sightlines, snaplines, glow/chams on preview model | M2 | ORIGINAL_REQUEST R3 |
| 10 | R3 Player Model Controls | Support turntable yaw dragging, zoom wheel, team switcher, 12-model selection (incl file picker), pose buttons | M2 | ORIGINAL_REQUEST R3 |
| 11 | R8 Viewport UV Inversion Fix | Fix upside-down hands/viewmodels by mapping `uv0=(0, 1)`, `uv1=(1, 0)` in `ImGui::Image` | M2 | ORIGINAL_REQUEST R8 |
| 12 | R8 Custom Skins Catalog | Load real custom models from `cstrike/models/custom_skins/` (Karambit, Butterfly, Katana, RGX, Reaver, etc.) | M2 | ORIGINAL_REQUEST R8 |
| 13 | R8 Authoritative Equip | Issue `amx_set_skin <weapon> "<skin>"` and synchronize autodeploy/autokill cvars | M2 | ORIGINAL_REQUEST R8 |
| 14 | R8 Canvas Click Inspect | Trigger attack/inspect animation when clicking directly on the 3D viewport canvas | M2 | ORIGINAL_REQUEST R8 |
| 15 | R8 Remove Gloves Checkbox | Remove "Перчатки" checkbox and unused variable | M2 | ORIGINAL_REQUEST R8 |
| 16 | R4 World CVar Sync | Register all `wm_*` cvars with `FCVAR_ARCHIVE` so sliders/checkboxes retain values without bouncing back | M3 | ORIGINAL_REQUEST R4 |
| 17 | R4 World Presets Mapping | Correctly map UI preset button indices to `world_mod.h` enum: `{ 1, 5, 4, 3, 6, 2, 7 }` | M3 | ORIGINAL_REQUEST R4 |
| 18 | R4 Motion Blur Decoupling | Decouple motion blur from world darkening; guard shader passes with `master_enable`; set `night_enable=0` | M3 | ORIGINAL_REQUEST R4 |
| 19 | R6 Maps PNG Previews | Render map thumbnails loaded from `cstrike/metahook/maps/*.png` via `stb_image` | M3 | ORIGINAL_REQUEST R6 |
| 20 | R6 1-Click Map Change | Remove "Сменить" & "Ротация" buttons; clicking map card runs `amx_csdm_change_map "%s"` | M3 | ORIGINAL_REQUEST R6 |
| 21 | R7 CSDM Bot Commands | Wire bot actions to `csdm_bot_add`, `csdm_bot_kick`, `csdm_bot_kickall` | M3 | ORIGINAL_REQUEST R7 |
| 22 | R7 CSDM Weapon Selection | Wire loadout buttons to `csdm_set_primary <0..6>` and `csdm_set_secondary <0..2>` with active highlight | M3 | ORIGINAL_REQUEST R7 |
| 23 | R7 CSDM GunGame Toggle | Wire toggle to `csdm_set_gungame 1/0` with persistent state; remove VIP text | M3 | ORIGINAL_REQUEST R7 |
| 24 | Build & Integration Gate | Compile cleanly with 0 errors via GCC 32-bit `build.bat` generating `master_menu.dll` | M4 | ORIGINAL_REQUEST Verification |
| 25 | Forensic Integrity & Review | Independent Reviewers, Challengers, and Forensic Auditor verification | M4 | Acceptance Criteria |

## Milestones
| # | Name | Scope | Dependencies | Status |
|---|------|-------|-------------|--------|
| M1 | Theme, Scrollbars, Crosshair RGB & Interface | R1, R2, R5 | none | DONE |
| M2 | Visuals 3D Player Preview & Skins Viewport | R3, R8 | M1 | DONE |
| M3 | World Mod Sync & Blur Decouple, Maps & CSDM | R4, R6, R7 | M2 | DONE |
| M4 | Verification, Compilation, Challenger & Audit | Build, Gate Checks | M1, M2, M3 | DONE |

## Interface Contracts
### MasterMenu ↔ Engine & Plugins
- `GetCVarFloat` / `SetCVarFloat` / `GetCVarInt` / `SetCVarInt`: Read and write registered cvars via `gEngfuncs`.
- `amx_set_skin <weapon> "<skin>"`: Issued via `gEngfuncs.pfnClientCmd` to AMX Mod X `custom_fog.sma`.
- `amx_csdm_change_map "<map>"`: Issued to AMX Mod X `csdm_core.sma`.
- `csdm_bot_add`, `csdm_bot_kick`, `csdm_bot_kickall`: Issued to AMX Mod X `csdm_core.sma`.
- `csdm_set_primary <0..6>`, `csdm_set_secondary <0..2>`: Issued to AMX Mod X `csdm_core.sma`.
- `csdm_set_gungame <0|1>`: Issued to AMX Mod X `csdm_core.sma`.

## Code Layout
- `source/master_menu/master_theme.cpp`: Theme palette and styles (Light & Dark mode colors).
- `source/master_menu/master_menu_gui.cpp`: Main ImGui window layout, tabs rendering, cards, UI controls.
- `source/master_menu/master_menu.cpp`: Plugin entry points, CVar registration, initialization.
- `source/world_mod/world_shader.cpp`: Shader passes, motion blur decoupling, lighting uniforms.
- `source/world_mod/world_mod.cpp`: CVar registrations and preset commands for world_mod.
- `configs/world_mod.ini`: Initial world configuration values.
