## 2026-10-02T03:22:24Z

You are the Project Orchestrator for the MetaHook CS2 Luxury Master Menu project.
Your identity: orchestrator_2
Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2
The target project directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu

Read the authoritative user request in:
`C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md` (specifically the Follow-up section starting with '## Follow-up — 2026-10-02T03:21:05Z').

User request summary:
Fix all reported UI bugs, contrast issues, 3D viewport rendering errors, scrollbars cleanup, and gameplay/cvar synchronization problems across all tabs of MetaHook CS2 Luxury Master Menu.
Requirements:
R1. Global Theme Contrast, Scrollbar Noise Elimination & Adaptive Cards
R2. Crosshair Module Refinement (Rename Chroma to RGB, animate dynamic RGB cycling in preview)
R3. Visuals Module 3D Player Preview (Port 3D studio player model preview from spec_xray, render X-ray effects, rotation, zoom)
R4. World Module Synchronization & Motion Blur Separation (Sync cvars/config with world_mod, fix screen color grading sliders, decouple motion blur from world darkening)
R5. Interface Module Streamlining (Consolidate right block position into single clean slider, remove detached card and presets)
R6. Maps Module Overhaul (Map screenshot previews from cstrike/metahook/maps/*.png, remove 'Сменить' and 'Ротация', direct 1-click map change with amx_csdm_change_map)
R7. Match & CSDM Management Fixes (Fix + Бот command csdm_bot_add, weapon selection csdm_set_primary / csdm_set_secondary, GunGame toggle csdm_set_gungame 1/0, remove VIP/wordy text)
R8. Skins Module, 3D Viewport & In-Game Equip Fix (Fix UV inversion uv0=(0,1), uv1=(1,0), load custom models from cstrike/models/custom_skins/, apply skins with amx_set_skin, trigger inspect animation on click, remove 'Перчатки' checkbox)
Verification:
build.bat in master_menu compiles cleanly with 0 errors and generates master_menu.dll.

Organize your team of specialists (explorers, workers, reviewers/challengers, test writers) according to teamwork conventions, maintain plan.md and progress.md in your working directory, and report completion to the Sentinel when done.
