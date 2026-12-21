# Handoff Report: 3D Viewport & Visuals Specialist (Explorer 2)

**Task**: Investigation of Requirement R3 (Visuals Module 3D Player Preview) and Requirement R8 (Skins Module, 3D Viewport & In-Game Equip Fix)  
**Agent**: Explorer 2 (3D Viewport & Visuals Specialist)  
**Target Codebase**: `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`  
**Reference Codebases**: `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\spec_xray`, `source/map_menu`, `addons/amxmodx/scripting/custom_fog.sma`  
**Date**: 2026-10-02  

---

## 1. Observation

### 1.1 Visuals Tab Status in `master_menu`
- **File**: `source/master_menu/master_menu_gui.cpp`, lines 641–874 (`DrawTab_Visuals`).
- **Observation**:
  - `DrawTab_Visuals` spans the entire workspace width with two 50% columns (`ESPCol1`, `ESPCol2`) for ESP settings, one card for Glow, and two columns for Third Person settings.
  - There is **no live preview panel or 3D viewport canvas** anywhere in `DrawTab_Visuals`.
  - In contrast, `DrawTab_Crosshair` (lines 510–636) features `CrosshairHeroCol` occupying `rightColW = 340.0f * scale`.

### 1.2 Reference 3D Studio Player Preview in `spec_xray`
- **File**: `source/spec_xray/spec_xray_gui.cpp`, lines 1374–3000 & 3620–3815.
- **Observation**:
  - `PreviewStudioModel` (lines 1374–1612) loads GoldSrc `.mdl` studio models, parses textures, generates OpenGL textures (`glTexIds`), and supports external `<model>T.mdl` texture containers.
  - `FindPreviewSequence` (lines 1709–1766) identifies `idle1`, `walk`, and `run` animation sequences.
  - `EvaluatePreviewBones` (lines 1769–1873) performs spherical quaternion interpolation (`QuaternionSlerp`) between frame samples and applies turntable yaw rotation to root bones.
  - `MergeWeaponBones` (lines 1876–1946) matches weapon model bones (`p_ak47.mdl` / `p_m4a1.mdl`) to player bones (`Bip01 R Hand`, etc.).
  - `PreviewCamera` and `PreviewWorldToScreen` (lines 1949–1978) project 3D coordinates into screen-space pixel coordinates $(s_x, s_y, c_z)$.
  - `RenderPreview3DCallback` (lines 2106–2245) executes via `draw_list->AddCallback()`, enabling `GL_SCISSOR_TEST`, `GL_DEPTH_TEST`, and rendering textured model triangles with lighting and glow shell effects (`GL_COMBINE`).
  - `RenderXRayLivePreview` (lines 2525–3000) renders dynamic overlays using `ImDrawList`:
    - Studio bone skeleton (`draw_list->AddLine` between mapped joints).
    - 3D head hitbox (`mstudiobbox_t` from `pHdr->hitboxindex`, group 1) with shaded faces or glow aura / CS2 precision dot.
    - 3D oriented bounding box with volumetric 3D HP fill, or 2D CS2 corner brackets with configurable length, or 2D rectangle.
    - 3D sight line extending forward from the head.
    - Dynamic snaplines and tracer rays anchored to feet coordinates.
    - Esports nickname badge, HP number badge, and distance label ("14m").
  - Interactivity (lines 2310–2335):
    - Turntable yaw: LMB dragging rotates model yaw (`g_flPreviewYaw += io.MouseDelta.x * 0.90f`).
    - Zoom: mouse wheel adjusts camera distance (`g_flPreviewCamDist -= wheel * 6.0f`, clamped 70–190).
    - Reset: double-click LMB or click RMB resets yaw to 145° and zoom to 125°.
  - Model selection (lines 3651–3741):
    - 12 options: Auto by team, 4 T models, 4 CT models, VIP, Asuka, and Custom `.mdl` via Windows file dialog `GetOpenFileNameA`.

### 1.3 Viewmodel Upside-Down Bug in `master_menu`
- **File**: `source/master_menu/master_menu_gui.cpp`, line 1637:
  ```cpp
  if (tex != 0)
  {
      ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize);
  }
  ```
- **Observation**:
  - `ModelRenderer_RenderModel` (`model_renderer.cpp`, lines 774–779) renders into OpenGL FBO texture `g_uiFBOTexture`.
  - Default `ImGui::Image` call specifies `uv0 = ImVec2(0, 0)` and `uv1 = ImVec2(1, 1)`.
  - In OpenGL, texture coordinate $(0, 0)$ is at the lower-left. In ImGui, $(0, 0)$ maps to the upper-left of the widget.
  - Consequently, the rendered texture is flipped upside-down vertically.

### 1.4 Skin Loading & Equip Bug in `master_menu`
- **File**: `source/master_menu/master_menu_gui.cpp`, lines 1545–1602 & 1622–1627:
  ```cpp
  const char* categories[] = { "Нож: Дефолтный CS 1.6", "Винтовка: AK-47", ... };
  const char* variants[] = { "Оригинал (Vanilla)", "Кровавый (Crimson)", ... };
  ...
  std::string mdlPath = "models/v_knife.mdl";
  ...
  if (ImGui::Button("[>] Экипировать выбранный скин", ImVec2(-1, 34.0f * scale)))
  {
      ExecCmd("say /skin");
  }
  ```
- **Observation**:
  - The menu does not inspect or reference `cstrike/models/custom_skins/`.
  - The equip button executes `say /skin`, which is an unhandled chat command that does not set or apply skins.

### 1.5 Authoritative AMX Skin Command in `custom_fog.sma`
- **File**: `cstrike/addons/amxmodx/scripting/custom_fog.sma`, lines 178–180 & 1084–1190.
- **Observation**:
  - Registered commands:
    - `amx_set_skin <weapon> "<skin>"` (`cmd_set_skin_ext`)
    - `amx_skin_autodeploy 1/0` (`cmd_set_autodeploy_ext`)
    - `amx_skin_autokill 1/0` (`cmd_set_autokill_ext`)
  - When `amx_set_skin <weapon> "<skin>"` is issued:
    - If the player is currently wielding that weapon, lines 1130–1158 invoke `set_pev(id, pev_viewmodel2, szPath)` immediately.
    - If `<skin>` is `"default"` or `"none"`, it restores the default model.
    - Saved in nVault per SteamID (`%s_skin_<weapon>`).

### 1.6 Actual Files on Disk in `cstrike/models/custom_skins/`
- **Observation**:
  - `knife/champions/v_knife.mdl` (Valorant Champions Karambit)
  - `knife/butterfly2/v_knife.mdl` (Butterfly Knife)
  - `knife/katana/v_knife.mdl` (Katana)
  - `ak47/gaia/v_ak47.mdl` (Gaia Vandal)
  - `ak47/rgx/variant/{blue,green,red,yellow}/v_ak47.mdl` (RGX 11z Pro variants)
  - `m4a1/reaver/variant/{black,default,red,white}/v_m4a1.mdl` (Reaver variants)
  - `deagle/custom/v_deagle.mdl` (Custom Deagle)
  - `famas/custom/v_famas.mdl` (Custom FAMAS)
  - `usp/custom/v_usp.mdl` (Custom USP)
  - `glock18/custom/v_glock18.mdl` (Custom Glock-18)

### 1.7 Viewport Canvas Interaction & "Перчатки" Checkbox
- **File**: `source/master_menu/master_menu_gui.cpp`, lines 1652–1666 & 1683:
  ```cpp
  if (ImGui::IsItemHovered())
  {
      if (ImGui::IsMouseDragging(0)) { ... }
      if (io.MouseWheel != 0.0f) { ... }
  }
  ...
  ImGui::Checkbox("Перчатки", &s_bModelShowHands);
  ```
- **Observation**:
  - Clicking on the canvas does not trigger inspect/attack animations.
  - `s_bModelShowHands` is passed to `ModelRenderer_RenderModel`, which ignores it (`(void)showHands;` at line 554 of `model_renderer.cpp`).

---

## 2. Logic Chain

1. **R3 Visuals Preview**:
   - Because `master_menu_gui.cpp:641–874` has no preview panel, users lack visual feedback for X-Ray adjustments.
   - Because `spec_xray_gui.cpp:1374–3000` already contains a complete, battle-tested implementation of `PreviewStudioModel`, bone hierarchy interpolation, weapon merging, OpenGL hardware callbacks, and projected ImDrawList overlays (skeletons, 3D/2D boxes, head hitboxes, snaplines, tracer rays, badges), this implementation can be ported directly into `DrawTab_Visuals`.
   - By structuring `DrawTab_Visuals` with a Left Settings Column (`availW - 340px`) and Right Hero Column (`340px`), the layout matches `DrawTab_Crosshair` and `DrawTab_Skins`.
   - Because `master_menu_gui.cpp` already queries the exact cvars used by `spec_xray` (`spec_xray_box`, `spec_xray_skeleton`, etc.), the 3D preview will automatically reflect user setting changes in real time.

2. **R8 UV Inversion Fix**:
   - In OpenGL FBO textures, row 0 is at the bottom ($V=0$).
   - ImGui draws from top-to-bottom ($Y$ downwards), mapping $uv0$ to the top edge and $uv1$ to the bottom edge.
   - When default $uv0=(0,0)$ and $uv1=(1,1)$ are passed, OpenGL's bottom row is mapped to ImGui's top edge, vertically inverting the image.
   - Passing `uv0 = ImVec2(0.0f, 1.0f)` and `uv1 = ImVec2(1.0f, 0.0f)` maps OpenGL's top row ($V=1$) to ImGui's top edge and OpenGL's bottom row ($V=0$) to ImGui's bottom edge, restoring upright viewmodel and hand rendering.

3. **R8 Skin Selection & Equip Command**:
   - The current categories and variants are hardcoded fakes.
   - The filesystem contains real models under `cstrike/models/custom_skins/` (Karambit, Butterfly, Katana, RGX variants, Reaver variants, Custom Deagle, etc.).
   - `custom_fog.sma:1084` explicitly handles `amx_set_skin <weapon> "<skin>"` and updates `pev_viewmodel2` on the fly.
   - Replacing `say /skin` with `amx_set_skin` immediately equips the skin in-game, while `ModelRenderer_RenderModel` displays the real `.mdl` file in the 3D viewport.

4. **R8 Canvas Click & Checkbox Cleanup**:
   - Checking `if (ImGui::IsItemClicked(ImGuiMouseButton_Left))` immediately invokes `ModelRenderer_TriggerAction(mdlPath)`, triggering the inspect/attack animation upon clicking the canvas.
   - Deleting the "Перчатки" checkbox (line 1683) and variable `s_bModelShowHands` removes visual clutter without affecting functionality since `model_renderer.cpp` already disregards `showHands`.

---

## 3. Caveats

1. **OpenGL Context Requirements**: The 3D player model preview utilizes raw OpenGL calls (`glScissor`, `glDepthFunc`, `glTexCoord2f`, `glVertex3f`, `glTexEnvi(GL_COMBINE)`) via `ImDrawList::AddCallback`. This assumes the active renderer is OpenGL (the standard GoldSrc engine renderer for MetaHook).
2. **Build Configuration**: Adding helper functions or classes must adhere to `master_menu`'s `build.bat` GCC 32-bit compiler flags (`-std=gnu++17` or `-m32 -O2` with `-finput-charset=UTF-8 -fexec-charset=UTF-8`).
3. **No Code Modified**: In accordance with the Explorer role constraints, no source files have been edited during this turn.

---

## 4. Conclusion

1. **Requirement R3**:
   - Re-architect `DrawTab_Visuals` into a 2-column layout: Left Settings Panel (`availW - 340px`) and Right Hero Preview Panel (`340px`).
   - Port `PreviewStudioModel`, `EvaluatePreviewBones`, `MergeWeaponBones`, `DrawPreviewStudioModelGL`, and `RenderPreview3DCallback` from `spec_xray_gui.cpp:1374–2245`.
   - Implement `RenderVisualsLivePreview` with active ESP skeletons, boxes, head hitboxes, sight lines, snaplines, tracer rays, health bars, and nickname badges.
   - Add mouse turntable yaw dragging, zoom wheel, right-click reset, team switcher, 12-model selection combo (with `GetOpenFileNameA` custom model picker), pose buttons, and background switcher.
   - Persist preview settings in `cstrike/metahook/configs/master_menu.ini`.

2. **Requirement R8**:
   - Fix line 1637 of `master_menu_gui.cpp` to `ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));`.
   - Replace dummy skin categories with real models from `cstrike/models/custom_skins/` (Karambit, Butterfly, Katana, RGX 11z Pro Blue/Green/Red/Yellow, Gaia Vandal, Reaver Black/Default/Red/White, Custom Deagle, Custom FAMAS, Custom USP, Custom Glock-18).
   - Change line 1600 from `ExecCmd("say /skin")` to authoritative `amx_set_skin <weapon> "<skin>"` and support `amx_skin_autodeploy` and `amx_skin_autokill`.
   - Add canvas click handler `if (ImGui::IsItemClicked(0)) ModelRenderer_TriggerAction(mdlPath);`.
   - Remove line 1683 ("Перчатки" checkbox) and remove `s_bModelShowHands`.

---

## 5. Verification Method

1. **Build Verification**:
   Execute `cmd /c build.bat` from `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`.
   - Expected outcome: Exit code 0, generation of `master_menu_local.dll`, and successful deployment to `cstrike/metahook/plugins/master_menu.dll`.
2. **Visuals Preview Inspection**:
   - Open master menu (key `L` or command `master_menu`), navigate to tab 2 ("VISUALS & X-RAY ESP").
   - Confirm right-side 3D hero panel renders the player model with weapon.
   - Drag LMB to verify 360° turntable yaw rotation.
   - Scroll mouse wheel to verify zoom in/out (70 to 190 units).
   - Toggle boxes, skeletons, head hitboxes, and glow to verify that overlays on the 3D model update instantly.
   - Switch models (Leet, Urban, Asuka, etc.) and teams to confirm model loading.
3. **Skins Viewport & Equip Inspection**:
   - Navigate to tab 6 ("SKINS & 3D WEAPON VIEWPORT").
   - Inspect weapon viewmodel: hands and knife/gun must appear upright (not upside down).
   - Select Karambit, Butterfly, Katana, AK-47 RGX, M4A1 Reaver: verify 3D preview updates to the corresponding model.
   - Click directly on the 3D canvas: verify inspect/attack animation plays.
   - Verify "Перчатки" checkbox is absent from the bottom control bar.
   - Click "[>] Экипировать выбранный скин" and verify console receives `amx_set_skin <weapon> "<skin>"` and viewmodel updates in-game immediately.
