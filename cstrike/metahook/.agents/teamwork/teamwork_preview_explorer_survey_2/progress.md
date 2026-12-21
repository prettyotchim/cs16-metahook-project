# Progress — 3D Viewport & Visuals Specialist

Last visited: 2026-10-02T03:34:00Z
Status: Completed

## Tasks
- [x] Investigate `source/spec_xray` (`spec_xray_gui.cpp`, FBO model renderer, studio model rendering, bones, chams, glow)
- [x] Investigate how `master_menu` currently implements or stubs Visuals/X-Ray preview
- [x] Plan porting interactive 3D studio player model preview into Visuals tab of `master_menu`
- [x] Determine how X-ray effects (boxes, skeletons, glow/chams, snaplines) are rendered on the preview player model
- [x] Determine model rotation/turntable, zoom, and persistent custom model selection
- [x] Investigate 3D OpenGL FBO viewport in `master_menu` (UV coordinate mapping `uv0=(0,1)`, `uv1=(1,0)`)
- [x] Investigate skin selection: loading and previewing custom models from `cstrike/models/custom_skins/`
- [x] Investigate in-game equip command: command syntax (`amx_set_skin <weapon> "<skin>"`), auto-deploy/kill, model replacement hooks
- [x] Investigate triggering weapon inspect/attack animation when clicking viewport canvas
- [x] Locate and remove "Перчатки" (Gloves) checkbox
- [x] Synthesize findings into `analysis.md` and `handoff.md`
- [x] Update `BRIEFING.md`
- [x] Send handoff message to parent
