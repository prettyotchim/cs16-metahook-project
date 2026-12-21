# Dispatch for Forensic Auditor

Target: Forensic Auditor (Integrity Forensics & Anti-Cheat Audit)
Scope: Systematic verification that all implementations are genuine, authentic, and free from dummy/facade implementations, hardcoded shortcuts, or circumventions.
Reference Files:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2\PROJECT.md
Modified Codebases:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod
Working Directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_auditor_1

Tasks:
1. Integrity Forensics:
   - Check if any test results, cvar values, or textures are hardcoded dummy fakes.
   - Check if `player_preview.cpp` genuinely parses `.mdl` studio models and renders bones/triangles or if it's a facade.
   - Check if `amx_set_skin` and `csdm_*` commands are real and genuinely execute via engine command dispatch.
   - Check if texture loading from `cstrike/metahook/maps/*.png` uses real image decoding (`stbi_load`) and OpenGL texture creation.
   - Check if UV inversion genuinely maps OpenGL coordinates to ImGui.
   - Check if `world_shader.cpp` genuinely guards uniforms and shader passes with `master_enable`.
2. Deliver a binary verdict (CLEAN or INTEGRITY VIOLATION) in `handoff.md` and report to parent.

## 2026-10-02T04:09:12Z
You are the Forensic Integrity Auditor.
Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_auditor_1
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
Project Scope: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\orchestrator_2\PROJECT.md

Scope: Systematic integrity verification of all modified files:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu (master_theme.cpp, master_menu_gui.cpp, master_menu.cpp, player_preview.cpp, player_preview.h, build.bat)
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod (world_shader.cpp, world_mod.cpp)
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini

Integrity Checks:
1. Anti-Cheat / Anti-Facade Verification:
   - Check if any test results, cvars, models, or textures are hardcoded dummy fakes or static stubs.
   - Verify that `player_preview.cpp` genuinely parses `.mdl` studio models and renders bones/triangles via real OpenGL calls.
   - Verify that `amx_set_skin` and `csdm_*` commands are real and genuinely execute via engine command dispatch.
   - Verify that texture loading from `cstrike/metahook/maps/*.png` uses real image decoding (`stbi_load`) and OpenGL texture creation.
   - Verify that UV inversion genuinely maps OpenGL coordinates to ImGui.
   - Verify that `world_shader.cpp` genuinely guards uniforms and shader passes with `master_enable`.
2. Deliver a binary verdict (CLEAN or INTEGRITY VIOLATION) in `handoff.md`.
3. If INTEGRITY VIOLATION is detected, provide full forensic evidence.
4. Send a message to parent when done.
