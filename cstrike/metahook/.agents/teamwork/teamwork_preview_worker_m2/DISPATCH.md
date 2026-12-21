## 2026-10-02T03:44:11Z

You are Worker 2 assigned to Milestone M2 (Visuals 3D Player Preview & Skins 3D Viewport UV / Custom Skins / Equip / Inspect).

MANDATORY INTEGRITY WARNING:
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_worker_m2
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md (specifically Follow-up — 2026-10-02T03:21:05Z).
Project Scope: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2\PROJECT.md
Survey Analysis & Handoff:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_2\analysis.md
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_2\handoff.md
Reference Implementation:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\spec_xray\spec_xray_gui.cpp (lines 1374–2245 for studio model preview, bones, OpenGL render callback, and lines 2525–3000 for X-ray overlays)

You have exclusive write ownership of:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp (for DrawTab_Visuals and DrawTab_Skins)
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\model_renderer.cpp / .h (if needed)
- Any new header/source files needed for studio player preview in `source/master_menu` (e.g. `player_preview.h` / `player_preview.cpp`)
- Update `build.bat` in `source/master_menu` if you add any new source files!

Key Tasks:
1. Requirement R3 (Visuals 3D Studio Player Preview):
   - Re-architect `DrawTab_Visuals` into a 2-column layout: Left Settings Panel (`availW - 340.0f * scale`) and Right Hero Preview Panel (`340.0f * scale`), matching Crosshair and Skins tabs.
   - Port the 3D studio player model preview from `spec_xray_gui.cpp`:
     - Studio model loading (`PreviewStudioModel`), sequence identification (`FindPreviewSequence`), quaternion bone interpolation (`EvaluatePreviewBones`), weapon attachment (`MergeWeaponBones`), camera projection (`PreviewWorldToScreen`), and raw OpenGL triangle rendering (`DrawPreviewStudioModelGL` / `RenderPreview3DCallback`).
     - Render active X-ray overlays via `ImDrawList`: bone skeleton, 3D/2D bounding boxes (corner brackets, 3D box with HP fill), 3D head hitbox, sightline, dynamic snaplines and tracer rays, and nickname/HP badges, all reflecting real-time user cvars (`spec_xray_*`).
     - Interactive controls: LMB turntable yaw dragging, mouse wheel zoom (70-190), RMB/double-click reset, team switcher (T / CT), 12-model selection combo (including Windows file dialog `GetOpenFileNameA`), pose buttons (idle, walk, run), and background switcher.
2. Requirement R8 (Skins Module, 3D Viewport UV & In-Game Equip):
   - In `master_menu_gui.cpp`, locate `ImGui::Image` for the weapon viewport texture: change to pass `uv0 = ImVec2(0.0f, 1.0f)` and `uv1 = ImVec2(1.0f, 0.0f)` to flip the Y axis for OpenGL FBO textures, restoring right-side up viewmodels and hands.
   - Replace dummy skin categories with real models from `cstrike/models/custom_skins/`:
     - Knives: Karambit Champions (`knife/champions/v_knife.mdl`), Butterfly (`knife/butterfly2/v_knife.mdl`), Katana (`knife/katana/v_knife.mdl`)
     - Rifles: AK-47 RGX variants (Blue, Green, Red, Yellow) & Gaia Vandal; M4A1 Reaver variants (Black, Default, Red, White)
     - Pistols: Custom Deagle (`deagle/custom/v_deagle.mdl`), Custom USP, Custom Glock-18, Custom FAMAS
   - Fix equip action: replace `say /skin` with authoritative command `amx_set_skin <weapon> "<skin>"` (per `custom_fog.sma`), and synchronize `amx_skin_autodeploy` and `amx_skin_autokill`.
   - Add canvas click inspect: when clicking directly on the 3D viewport canvas, call `ModelRenderer_TriggerAction(mdlPath)` to trigger the inspect/attack animation.
   - Remove the "Перчатки" (Gloves) checkbox and unused `s_bModelShowHands` variable.
3. Verification:
   - Run `build.bat` in `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`: verify 0 compiler errors and output of `master_menu.dll`.
   - Write your implementation report to `handoff.md` in your working directory.
   - Send a message to parent when complete.
