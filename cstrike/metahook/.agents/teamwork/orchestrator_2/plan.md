# Implementation Plan: MetaHook CS2 Luxury Master Menu Fixes

## Objectives
Fix all reported UI bugs, contrast issues, 3D viewport rendering errors, scrollbars cleanup, and gameplay/cvar synchronization problems across all tabs of MetaHook CS2 Luxury Master Menu in `cstrike/metahook/source/master_menu`.

## Requirements Breakdown
- **R1: Global Theme Contrast, Scrollbar Elimination & Adaptive Cards**
  - High contrast for dark theme text, widget labels, headers, checkboxes against dark cards
  - Child cards set adaptive height (`height = 0.0f` or auto-fit) without internal scrollbars
  - Hide main workspace vertical scrollbars (`ImGuiWindowFlags_NoScrollbar`), keep smooth mouse wheel scroll
  - Remove extraneous wordy text, "[VIP]" badges, and redundant descriptions
- **R2: Crosshair Module Refinement**
  - Rename Chroma to RGB ("RGB", "Скорость RGB")
  - Live preview dynamically cycles rainbow RGB when RGB mode active
- **R3: Visuals Module 3D Player Preview**
  - Port interactive 3D studio player model preview from `spec_xray` (`spec_xray_gui.cpp` / FBO model renderer)
  - Render X-ray effects (boxes, skeletons, glow/chams, snaplines) on preview model
  - Rotation/turntable, zoom, persist custom model
- **R4: World Module Synchronization & Motion Blur Separation**
  - Register and sync actual cvars/config with `world_mod` for presets (Day, Sunset, Night, etc.)
  - Fix screen color grading sliders (contrast, sat, bright, temp, sharpen) so values don't bounce back
  - Decouple motion blur from world darkening / night mode
- **R5: Interface Module Streamlining**
  - Consolidate right block position into single clean slider
  - Remove detached card and presets ("По умолчанию", "Левее фреймтайма", "Широкий отступ")
- **R6: Maps Module Overhaul**
  - Map screenshot previews from `cstrike/metahook/maps/*.png`
  - Remove "Сменить" and "Ротация" buttons
  - 1-click map change via `amx_csdm_change_map <mapname>`
- **R7: Match & CSDM Management Fixes**
  - Fix "+ Бот" command to `csdm_bot_add`
  - Fix weapon selection to `csdm_set_primary` / `csdm_set_secondary`
  - Fix GunGame toggle to `csdm_set_gungame 1/0` with persistent state
  - Remove VIP/wordy text
- **R8: Skins Module, 3D Viewport & In-Game Equip Fix**
  - Fix UV inversion `uv0=(0, 1)`, `uv1=(1, 0)` in OpenGL FBO viewport
  - Load custom models from `cstrike/models/custom_skins/` (Karambit, Butterfly, Katana, AK-47 RGX, M4A1 Reaver, Deagle, etc.)
  - Apply skins in-game via `amx_set_skin <weapon> "<skin>"`
  - Trigger inspect/attack animation on clicking 3D viewport canvas
  - Remove "Перчатки" checkbox

## Phase Roadmap
1. **Phase 0: Survey & Codebase Exploration** (3 parallel Explorers)
2. **Phase 1: Architecture & PROJECT.md Formulation**
3. **Phase 2: Targeted Implementation Iterations** (Worker, Reviewers, Challengers, Auditor)
4. **Phase 3: Clean Compilation & E2E Validation** (`build.bat`)
5. **Phase 4: Synthesis & Sentinel Handoff**
