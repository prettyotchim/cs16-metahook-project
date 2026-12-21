# Dispatch for Explorer Survey 3

Target: World Module Sync, Motion Blur Separation, Maps Overhaul, Match & CSDM Controls (R4, R6, R7)
Target Directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu
Reference Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
Reference Code: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod
Working Directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_3

## 2026-10-02T03:23:24Z
You are Explorer 3 (World & CSDM Engine Specialist).
Your dedicated working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_3
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md (specifically Follow-up — 2026-10-02T03:21:05Z).
Target Codebase: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu
Reference Codebase: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod

Your Focus:
1. Requirement R4 (World Module Synchronization & Motion Blur Separation):
   - Investigate how world presets (CS2 Clean, Night, Sunset, Noir, etc.) and cvar controls are implemented in `master_menu`.
   - Check against `source/world_mod`: what are the actual cvars and config parameters? Why do checkboxes and sliders bounce back or reset?
   - Investigate screen color grading (contrast, saturation, brightness, temperature, sharpen) in `master_menu` and `world_mod`. How to ensure adjustments stay in place without resetting.
   - Investigate Motion Blur: how is motion blur currently hooked/enabled, and why does it trigger world darkening or night mode? How to decouple them completely so motion blur operates purely on blur.
2. Requirement R6 (Maps Module Overhaul):
   - Investigate the Maps tab in `master_menu`.
   - How are map screenshot previews loaded? Check `cstrike/metahook/maps/*.png` format, texture loading in OpenGL/ImGui.
   - Locate and remove the redundant "Сменить" and "Ротация" buttons.
   - Implement direct 1-click map changing upon clicking any map card, issuing `amx_csdm_change_map <mapname>`.
3. Requirement R7 (Match & CSDM Management Fixes):
   - Locate "+ Бот" action and ensure it issues the correct command `csdm_bot_add`.
   - Locate weapon selection buttons and ensure they execute `csdm_set_primary` / `csdm_set_secondary`.
   - Locate GunGame toggle and verify it cleanly executes `csdm_set_gungame 1/0` with persistent checkbox state.
   - Find and remove extraneous wordy text ("[VIP]", long explanatory paragraphs).

Scope Boundaries:
- READ-ONLY investigation. Do NOT modify any source files or run builds.
- Report exact file paths, line numbers, function names, and concrete implementation suggestions.
- Write your comprehensive findings to `analysis.md` and `handoff.md` in your working directory.
- Send a message to parent when done.
