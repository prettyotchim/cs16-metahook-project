# Progress — Worker 2 (M2)

- Last visited: 2026-10-02T03:52:50Z
- Status: Build in progress
- Completed Steps:
  1. Ported full 3D studio player model preview pipeline (`player_preview.h` / `player_preview.cpp`) from `spec_xray_gui.cpp`:
     - Studio model loader (`PreviewStudioModel`) with `T.mdl` support and OpenGL RGBA texture upload.
     - Bone resolution (`SpecXRay_ResolveModelBones`), RLE animation decoding (`GetAnimVal`), and quaternion interpolation (`EvaluatePreviewBones`).
     - Weapon bone attachment (`MergeWeaponBones`) for `p_ak47.mdl` and `p_m4a1.mdl`.
     - 3D perspective camera projection (`PreviewWorldToScreen`).
     - OpenGL hardware render callback (`RenderPreview3DCallback`) with directional lighting and `GL_COMBINE` glow shell / chams.
     - Full active X-Ray ImDrawList overlays: studio bone skeleton, 3D head hitbox with glow/CS2 precision dot, 3D oriented bounding box with volumetric 3D HP fill / 2D corner brackets / 2D full rect, 3D sight line, dynamic snaplines and tracer rays to feet anchor, HP bar, nickname badge, and distance label.
     - Interactive controls: LMB turntable yaw dragging, mouse wheel zoom (70-190), RMB / double-click reset, team switcher (T / CT), 12-model combo (including `GetOpenFileNameA` file browser), pose buttons (idle, walk, run), zoom slider, background switcher (Dark Slate, Dust II, Mirage, Checkerboard).
  2. Re-architected `DrawTab_Visuals` into a 2-column layout matching Crosshair and Skins tabs: Left Settings Panel (`availW - 340.0f * scale`) and Right Hero Preview Panel (`340.0f * scale`).
  3. Fixed Skins tab 3D viewport UV inversion: mapped `uv0 = ImVec2(0.0f, 1.0f)` and `uv1 = ImVec2(1.0f, 0.0f)` in `ImGui::Image` to restore upright viewmodels and hands.
  4. Populated verified custom skin database from `cstrike/models/custom_skins/` (Karambit Champions, Butterfly, Katana, AK-47 Gaia Vandal & RGX variants, M4A1 Reaver variants, Custom FAMAS, Custom Deagle, Custom USP, Custom Glock-18).
  5. Implemented authoritative equip commands (`amx_set_skin <weapon> "<skin>"`), synced `amx_skin_autodeploy` and `amx_skin_autokill`.
  6. Implemented viewport canvas click inspect: calls `ModelRenderer_TriggerAction(mdlPath)` on canvas click.
  7. Removed "Перчатки" (Gloves) checkbox and `s_bModelShowHands` variable.
  8. Updated `build.bat` with `player_preview.cpp` and `-lcomdlg32`.
