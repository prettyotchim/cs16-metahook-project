## 2026-10-02T03:23:24Z

You are Explorer 2 (3D Viewport & Visuals Specialist).
Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_2
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md (specifically Follow-up — 2026-10-02T03:21:05Z).
Target Codebase: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu
Reference Codebase: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\spec_xray

Your Focus:
1. Requirement R3 (Visuals Module 3D Player Preview):
   - Investigate `source/spec_xray` (`spec_xray_gui.cpp`, FBO model renderer, studio model rendering, bones, chams, glow).
   - Investigate how `master_menu` currently implements or stubs the Visuals/X-Ray preview.
   - Plan how to port the full interactive 3D studio player model preview from `spec_xray` into the Visuals tab of `master_menu`.
   - Determine how X-ray effects (boxes, skeletons, glow/chams, snaplines) are rendered on the preview player model.
   - Determine model rotation/turntable, zoom, and persistent custom model selection.
2. Requirement R8 (Skins Module, 3D Viewport & In-Game Equip Fix):
   - Investigate the 3D OpenGL FBO viewport in `master_menu` (why hands/viewmodels appear upside-down / vertically inverted; locate the UV coordinate mapping and verify the fix to `uv0=(0, 1)`, `uv1=(1, 0)`).
   - Investigate skin selection: how custom models are loaded and previewed from `cstrike/models/custom_skins/` (Karambit, Butterfly, Katana, AK-47 RGX, M4A1 Reaver, Deagle, etc.).
   - Investigate in-game equip command: verify command syntax (`amx_set_skin <weapon> "<skin>"`), auto-deploy/kill if enabled, model replacement hooks.
   - Investigate triggering weapon inspect/attack animation when clicking directly on the 3D viewport canvas.
   - Locate and remove the "Перчатки" (Gloves) checkbox.

Scope Boundaries:
- READ-ONLY investigation. Do NOT modify any source files or run builds.
- Report exact file paths, line numbers, function names, and concrete implementation suggestions.
- Write your comprehensive findings to `analysis.md` and `handoff.md` in your working directory.
- Send a message to parent when done.
