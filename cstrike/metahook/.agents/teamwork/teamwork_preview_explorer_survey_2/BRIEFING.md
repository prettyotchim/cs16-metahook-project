# BRIEFING — 2026-10-02T03:33:00Z

## Mission
Investigate 3D viewport, player/model preview, X-ray rendering, UV coordinates, skins loading/equipping, and animations for R3 and R8 in master_menu.

## 🔒 My Identity
- Archetype: explorer
- Roles: 3D Viewport & Visuals Specialist
- Working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\teamwork_preview_explorer_survey_2
- Original parent: e677447f-4abe-4282-b8f9-d8a795f819d9
- Milestone: Explorer Survey

## 🔒 Key Constraints
- Read-only investigation — do NOT implement
- Do NOT modify any source files or run builds
- Report exact file paths, line numbers, function names, and concrete implementation suggestions
- Write comprehensive findings to analysis.md and handoff.md in working directory
- Send message to parent when done

## Current Parent
- Conversation ID: e677447f-4abe-4282-b8f9-d8a795f819d9
- Updated: not yet

## Investigation State
- **Explored paths**:
  - `source/master_menu/master_menu_gui.cpp`: `DrawTab_Visuals` (lines 641–874), `DrawTab_Skins` (lines 1530–1690)
  - `source/master_menu/model_renderer.cpp`: lines 1–964 (FBO setup, viewmodel rendering, animation state machine)
  - `source/spec_xray/spec_xray_gui.cpp`: lines 1370–3000 & 3620–3815 (PreviewStudioModel, bone evaluation, GL callback, X-Ray overlays)
  - `source/map_menu/map_menu.cpp`: lines 430–540 (skin discovery and `amx_set_skin` equip logic)
  - `addons/amxmodx/scripting/custom_fog.sma`: lines 178–215, 262–326, 603–640, 1084–1250 (`amx_set_skin`, `amx_skin_autodeploy`, `amx_skin_autokill`, `pev_viewmodel2` hooks)
  - `cstrike/models/custom_skins/`: verified Karambit, Butterfly, Katana, RGX variants, Reaver variants, custom pistols
- **Key findings**:
  - R3: `DrawTab_Visuals` lacks any preview panel. Porting `PreviewStudioModel`, bone evaluation, and `RenderPreview3DCallback` from `spec_xray` into a 2-column layout (`availW - 340px` / `340px`) gives real-time visual synchronization with cvars.
  - R8: Viewmodel hands are upside-down because `ImGui::Image` defaults to `uv0=(0,0), uv1=(1,1)` instead of `uv0=(0,1), uv1=(1,0)`.
  - R8: Skins menu has hardcoded fake names and executes `say /skin`; changing to authoritative `amx_set_skin <weapon> "<skin>"` and loading from `cstrike/models/custom_skins/` resolves skin equip and preview.
  - R8: Direct canvas click can trigger `ModelRenderer_TriggerAction(mdlPath)` via `ImGui::IsItemClicked(0)`.
  - R8: "Перчатки" checkbox is located at line 1683 and can be removed without side effects.
- **Unexplored areas**: None within the scope of R3 and R8.

## Key Decisions Made
- Fully documented exact file paths, line numbers, root causes, and drop-in code snippets in `analysis.md` and `handoff.md`.

## Artifact Index
- `DISPATCH.md` — Dispatch instruction history
- `BRIEFING.md` — Situational awareness and working memory
- `progress.md` — Liveness heartbeat and task tracker
- `analysis.md` — Detailed technical findings and architectural proposals
- `handoff.md` — Formal 5-component handoff report
