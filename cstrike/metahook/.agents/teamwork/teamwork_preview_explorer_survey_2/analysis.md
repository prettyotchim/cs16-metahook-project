# Comprehensive Investigation Report: 3D Viewport, Visuals Preview & Skins Module

**Date**: 2026-10-02  
**Author**: Explorer 2 (3D Viewport & Visuals Specialist)  
**Corpus/Scope**: `source/master_menu`, `source/spec_xray`, `source/map_menu`, `addons/amxmodx/scripting/custom_fog.sma`, `cstrike/models/custom_skins`

---

## 1. Executive Summary

This investigation covers two core architectural domains for MetaHook's `master_menu.dll`:
1. **Requirement R3 (Visuals Module 3D Player Preview)**: Porting the full interactive 3D studio player model preview, rotation turntable, zoom, persistent model selection, and dynamic X-ray visual layers (skeletons, 3D/2D boxes, head hitboxes/glow pips, sight lines, dynamic snaplines, tracer rays, health bars, and nickname badges) from `source/spec_xray/spec_xray_gui.cpp` into the Visuals tab of `master_menu`.
2. **Requirement R8 (Skins Module, 3D Viewport & In-Game Equip Fix)**:
   - Diagnosing and fixing the vertically inverted (upside-down) viewmodel and hands rendering in the 3D OpenGL FBO viewport by correctly mapping UV coordinates (`uv0=(0, 1)`, `uv1=(1, 0)`).
   - Scanning and previewing real custom models from `cstrike/models/custom_skins/` (Valorant Champions Karambit, Butterfly knife, Katana, AK-47 Gaia Vandal, AK-47 RGX 11z Pro variants, M4A1 Reaver variants, Custom Deagle, Custom FAMAS, Custom USP, Custom Glock-18).
   - Replacing the non-functional `ExecCmd("say /skin")` with the authoritative AMX command `amx_set_skin <weapon> "<skin>"` and supporting `amx_skin_autodeploy`, `amx_skin_autokill`, and instant respawn.
   - Enabling weapon inspect/attack animation trigger when clicking directly on the 3D viewport canvas.
   - Locating and removing the unwanted "Перчатки" (Gloves) checkbox and its associated variable.

---

## 2. Requirement R3: Visuals Module 3D Player Preview Deep Dive

### 2.1 Current State in `master_menu`
- **Location**: `source/master_menu/master_menu_gui.cpp`, lines 641–874 (`DrawTab_Visuals`).
- **Current Behavior**:
  - `DrawTab_Visuals` defines 3 subtabs: `"ESP Игроков"`, `"Свечение (Chams / Glow)"`, and `"Третье лицо (3rd Person)"`.
  - In subtab 0 (`"ESP Игроков"`), the tab splits into two 50% width columns (`ESPCol1` and `ESPCol2`) containing four cards (`"Боксы и геометрия"`, `"Анатомия, кости и хитбоксы"`, `"Индикаторы и трассеры"`, `"Цвета и видимость"`).
  - In subtab 1 (`"Свечение"`), only a single card is displayed.
  - In subtab 2 (`"Третье лицо"`), two 50% columns (`TPCol1` and `TPCol2`) are displayed.
  - **Critical Gap**: There is **no live preview panel or 3D viewport** in `DrawTab_Visuals`. Users configure settings blindly without real-time visual feedback, unlike `DrawTab_Crosshair` (which has `CrosshairHeroCol` live preview) and `spec_xray` (which has `RightPreviewPanel`).

### 2.2 Reference Implementation in `source/spec_xray`
The reference plugin `spec_xray` (`spec_xray_gui.cpp`, lines 1370–3000 and 3620–3815) implements an interactive 3D studio player preview renderer.

#### A. GoldSrc Studio Model Loader (`struct PreviewStudioModel`)
- **Location**: `spec_xray_gui.cpp`, lines 1374–1620.
- **Capabilities**:
  - Reads raw GoldSrc `.mdl` files into memory, validates `id == 'IDST'` and `version == 10`.
  - Extracts 8-bit paletted textures, converts palette indices to RGBA8888, handles transparent textures (`flags & 1` with index 255 alpha keying).
  - Handles external texture files: when `pHdr->numtextures == 0`, it locates and parses the companion `<model>T.mdl` file (e.g. `sas.mdl` loads textures from `sasT.mdl`).
  - Generates OpenGL 2D textures (`glTexIds`).
  - Calls `SpecXRay_ResolveModelBones(pHdr, boneMap)` to resolve canonical player bone indices (pelvis, spine, spine3, neck, head, shoulders, arms, forearms, hands, thighs, calves, feet).

#### B. Animation State & Bone Transform Evaluation
- **Sequence Selection**: `FindPreviewSequence(pHdr, fileData, animMode)` (lines 1709–1766) searches sequence labels for `idle1`, `walk`, or `run` while rejecting ducking, crouching, or death sequences.
- **Bone Evaluation**: `EvaluatePreviewBones(mdl, seqIdx, frameFraction, yawDeg)` (lines 1769–1873) evaluates bone channels from `mstudioseqdesc_t`, performs spherical quaternion interpolation (`QuaternionSlerp` / `AngleQuaternion`), and concatenates transforms down the bone hierarchy. Turntable yaw rotation is directly applied to root bone matrices.
- **Weapon Merging**: `MergeWeaponBones(wpn, player, yawDeg)` (lines 1876–1946) matches weapon bone names (e.g., `p_ak47.mdl` / `p_m4a1.mdl`) to player hand/arm bones, performing GoldSrc studio bone merging so weapons are held correctly in 3D preview.

#### C. Projection & OpenGL Rendering
- **Camera Setup**: `PreviewCamera` and `PreviewWorldToScreen` (lines 1949–1978) calculate focal length:
  $$\text{focal} = \frac{\text{canvasH} \times 0.5}{\tan(42^\circ \times 0.5 \times \frac{\pi}{180^\circ})}$$
  Projecting 3D world coordinates $(x, y, z)$ to ImGui screen-space pixel coordinates $(s_x, s_y, c_z)$.
- **OpenGL Hardware Callback**:
  - `RenderPreview3DCallback` (lines 2106–2245) executes during `ImGui::Render()` via `draw_list->AddCallback()`.
  - Uses `glScissor` set to the canvas screen clip bounds, clears depth buffer `glClear(GL_DEPTH_BUFFER_BIT)`, enables `GL_DEPTH_TEST`, and renders deformed studio model vertices.
  - Implements dynamic lighting with directional key light.
  - Implements Chams/Glow layers using `GL_COMBINE` texture environment:
    - Outline / Shell glow (`GL_LINE` polygon mode with `glLineWidth`).
    - Full body fill glow (`GL_FILL` with additive alpha blending `glBlendFunc(GL_SRC_ALPHA, GL_ONE)`).

#### D. Real-Time X-Ray Overlays on Preview Canvas
In `spec_xray_gui.cpp` (lines 2525–3000), after the 3D model callback, ImGui draw list overlays are projected in real time using the evaluated bone matrices:
1. **Studio Bone Skeleton**: Draws lines between connected bones (head $\rightarrow$ neck $\rightarrow$ spine3 $\rightarrow$ spine $\rightarrow$ pelvis, shoulders $\rightarrow$ arms $\rightarrow$ forearms $\rightarrow$ hands, pelvis $\rightarrow$ thighs $\rightarrow$ calves $\rightarrow$ feet) with drop-shadow lines and active colors.
2. **Head Hitbox**: Reads head bounding box `mstudiobbox_t` from `pHdr->hitboxindex` (hitgroup 1), projects 8 corners into screen space, and renders 3D oriented bounding box with semi-transparent faces and edges, or glow aura / CS2 precision dot.
3. **Bounding Boxes**:
   - Style 0: 3D rotated parallelepiped with volumetric 3D HP fill.
   - Style 1 & 3: 2D CS2 corner brackets with configurable length (`spec_xray_corner_len`) and glow.
   - Style 2: 2D full rectangle.
4. **Sight Line**: 3D ray extending forward from player head indicating look direction.
5. **Snaplines & Tracer Rays**: Dynamic lines drawn from canvas bottom-center to feet anchor.
6. **Nickname & HP/Distance Badges**: Esports badge capsule above player head ("s1mple" for T, "b1t" for CT), HP bar on left edge, distance tag ("14m") at bottom-right.

### 2.3 Proposed Integration Plan for `master_menu`
To integrate the 3D Player Preview into `master_menu_gui.cpp`:
1. **Layout Re-architecture of `DrawTab_Visuals`**:
   - Model after `DrawTab_Crosshair` (lines 280–510):
     - `rightColW = 340.0f * scale;`
     - `leftColW = availW - rightColW - 14.0f * scale;`
     - Left Column: Child window `"VisualsLeftPanel"` displaying the sub-tab cards (ESP, Chams, 3rd Person).
     - Right Column: Child window `"VisualsHeroCol"` displaying `"ИНТЕРАКТИВНЫЙ 3D PREVIEW"`.
2. **Preview Module Placement**:
   - Implement the `PreviewStudioModel`, bone evaluation, and `RenderVisualsLivePreview` functions directly in `master_menu_gui.cpp` or via `model_renderer.cpp`.
   - `build.bat` already compiles `master_menu_gui.cpp` and `model_renderer.cpp` with `-lopengl32 -lgdi32`.
3. **CVar Synchronization**:
   - `master_menu_gui.cpp` already has `GetCVarInt`, `GetCVarFloat`, `GetCVarBool`.
   - The preview function queries these cvars (`spec_xray_box`, `spec_xray_box_style`, `spec_xray_thickness`, `spec_xray_skeleton`, `spec_xray_skeleton_thick`, `spec_xray_glow`, etc.) directly, so any change in the left column takes effect on the 3D canvas instantaneously.
4. **Interactivity & Turntable**:
   - Turntable yaw: drag LMB on canvas (`g_flPreviewYaw += io.MouseDelta.x * 0.90f`).
   - Zoom: mouse wheel over canvas (`g_flPreviewCamDist -= wheel * 6.0f`, clamped 70–190).
   - Reset: double-click LMB or click RMB to reset yaw to 145° and zoom to 125°.
   - Team switcher: [Террорист (T)] vs [Спецназ (CT)].
   - Model dropdown: 12 choices (Auto by team, Leet, Terror, Guerilla, Arctic, Urban, GSG-9, GIGN, SAS, VIP, Asuka, and Custom `.mdl` via `GetOpenFileNameA`).
   - Pose buttons: [Покой (Idle)], [Ходьба (Walk)], [Бег (Run)].
   - Background buttons: [Тёмный], [Dust II], [Mirage], [Сетка].
5. **Persistence**:
   - Save `preview_model`, `preview_zoom`, `preview_anim`, `preview_bg`, and `preview_custom_path` to `cstrike/metahook/configs/master_menu.ini` via `MasterMenu_SaveConfig()` and restore in `MasterMenu_LoadConfig()`.

---

## 3. Requirement R8: Skins Module, 3D Viewport & In-Game Equip Fix

### 3.1 3D OpenGL FBO Viewport: Vertically Inverted / Upside-Down Bug
#### Root Cause Analysis
- **Code Location**: `source/master_menu/master_menu_gui.cpp`, line 1637:
  ```cpp
  // Render model to OpenGL FBO texture
  GLuint tex = ModelRenderer_RenderModel(mdlPath, s_flModelYaw, s_flModelPitch, s_flModelZoom, s_bModelShowHands, (int)viewportSize.x, (int)viewportSize.y);
  ...
  if (tex != 0)
  {
      ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize);
  }
  ```
- **Mechanism**:
  - `ModelRenderer_RenderModel` (`model_renderer.cpp`, lines 774–779) binds `g_uiFBO` and renders into `g_uiFBOTexture`.
  - In standard OpenGL coordinate conventions, texture coordinate $(U=0, V=0)$ corresponds to the **lower-left** corner of the texture image, and $(U=1, V=1)$ corresponds to the **upper-right** corner.
  - In ImGui's coordinate convention, screen-space $Y$ increases downwards. Default `ImGui::Image` arguments are `uv0 = ImVec2(0, 0)` (mapped to widget top-left) and `uv1 = ImVec2(1, 1)` (mapped to widget bottom-right).
  - Passing `uv0=(0,0)` and `uv1=(1,1)` tells ImGui to draw OpenGL's bottom row at the top of the ImGui widget and OpenGL's top row at the bottom of the widget.
  - As a result, the rendered weapon viewmodel, hands, and scene are **completely vertically inverted (upside down)**.

#### The Verified Fix
Change line 1637 in `master_menu_gui.cpp`:
```cpp
// BEFORE:
ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize);

// AFTER:
ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
```
By explicitly providing `uv0 = ImVec2(0.0f, 1.0f)` and `uv1 = ImVec2(1.0f, 0.0f)`:
- Top-left of the ImGui widget samples $(U=0, V=1)$ (OpenGL top-left).
- Bottom-right of the ImGui widget samples $(U=1, V=0)$ (OpenGL bottom-right).
- Hand and weapon orientation becomes upright and geometrically accurate.

---

### 3.2 Weapon Skin Selection & Loading from `cstrike/models/custom_skins/`

#### Defect in Current Implementation
In `master_menu_gui.cpp`, lines 1545–1628:
```cpp
// Hardcoded dummy categories:
const char* categories[] = {
    "Нож: Дефолтный CS 1.6", "Винтовка: AK-47", "Винтовка: M4A1", ...
};
// Hardcoded fictional variants:
const char* variants[] = {
    "Оригинал (Vanilla)", "Кровавый (Crimson)", "Blue Gem (Закалка)", ...
};
// Models passed to renderer:
std::string mdlPath = "models/v_knife.mdl";
if (s_iSelectedSkinCategory == 0) mdlPath = "models/v_knife.mdl";
else if (s_iSelectedSkinCategory == 5) mdlPath = "models/v_ak47.mdl";
...
```
The menu is hardcoded to load default GoldSrc models (`models/v_knife.mdl`, `models/v_ak47.mdl`, etc.) and completely ignores the actual custom skin directories and files present on the filesystem!

#### Verified Filesystem Assets in `cstrike/models/custom_skins/`
Through filesystem inspection of `cstrike/models/custom_skins/`:
1. **Knives (`knife`)**:
   - `knife/champions/v_knife.mdl`: Valorant Champions Karambit.
   - `knife/butterfly2/v_knife.mdl`: Butterfly Knife (Бабочка).
   - `knife/katana/v_knife.mdl`: Japanese Katana (Катана).
   - Default: `models/v_knife.mdl`.
2. **AK-47 (`ak47`)**:
   - `ak47/gaia/v_ak47.mdl`: Gaia Vandal (Вандал «Древо жизни»).
   - `ak47/rgx/variant/blue/v_ak47.mdl`: RGX 11z Pro Blue.
   - `ak47/rgx/variant/green/v_ak47.mdl`: RGX 11z Pro Green.
   - `ak47/rgx/variant/red/v_ak47.mdl`: RGX 11z Pro Red.
   - `ak47/rgx/variant/yellow/v_ak47.mdl`: RGX 11z Pro Yellow.
   - Default: `models/v_ak47.mdl`.
3. **M4A1 (`m4a1`)**:
   - `m4a1/reaver/variant/black/v_m4a1.mdl`: Reaver Black (Жнец Тёмный).
   - `m4a1/reaver/variant/default/v_m4a1.mdl`: Reaver Default (Жнец Стандарт).
   - `m4a1/reaver/variant/red/v_m4a1.mdl`: Reaver Red (Жнец Красный).
   - `m4a1/reaver/variant/white/v_m4a1.mdl`: Reaver White (Жнец Белый).
   - Default: `models/v_m4a1.mdl`.
4. **Secondary Weapons & Pistols**:
   - `deagle/custom/v_deagle.mdl`: Custom Desert Eagle.
   - `famas/custom/v_famas.mdl`: Custom FAMAS.
   - `usp/custom/v_usp.mdl`: Custom USP.
   - `glock18/custom/v_glock18.mdl`: Custom Glock-18.

#### Model Loader File Path Resolution
In `model_renderer.cpp` (lines 384–390):
```cpp
FILE* f = fopen(path.c_str(), "rb");
if (!f && path.find("cstrike/") != 0)
{
    std::string csPath = "cstrike/" + path;
    f = fopen(csPath.c_str(), "rb");
}
```
`model_renderer.cpp` already transparently prefixes `"cstrike/"` if needed. Therefore, passing paths like `"models/custom_skins/knife/butterfly2/v_knife.mdl"` or `"cstrike/models/custom_skins/..."` succeeds and loads textures and animations properly.

---

### 3.3 Authoritative In-Game Equip Command (`amx_set_skin`)

#### The Defect
In `master_menu_gui.cpp`, line 1600:
```cpp
if (ImGui::Button("[>] Экипировать выбранный скин", ImVec2(-1, 34.0f * scale)))
{
    ExecCmd("say /skin");
}
```
`ExecCmd("say /skin")` executes a non-existent chat command, failing to equip the skin.

#### Server Handler Verification (`custom_fog.sma`)
In `cstrike/addons/amxmodx/scripting/custom_fog.sma`:
- **Registration** (line 178):
  ```pawn
  register_clcmd("amx_set_skin", "cmd_set_skin_ext", 0, "- sets skin for weapon");
  register_clcmd("amx_skin_autodeploy", "cmd_set_autodeploy_ext", 0, "- toggles skin on deploy");
  register_clcmd("amx_skin_autokill", "cmd_set_autokill_ext", 0, "- toggles skin on kill");
  ```
- **Syntax** (lines 1084–1163):
  ```pawn
  public cmd_set_skin_ext(id) {
      new szWpn[16], szSkin[64];
      read_argv(1, szWpn, charsmax(szWpn));
      read_argv(2, szSkin, charsmax(szSkin));
      remove_quotes(szSkin);
      trim(szSkin);
      ...
  ```
  - `szWpn`: `"knife"`, `"m4a1"`, `"ak47"`, `"deagle"`, `"famas"`, `"usp"`, `"glock18"` (or `"glock"`).
  - `szSkin`: Folder relative to `models/custom_skins/<weapon>/`.
    - For base models: `"champions"`, `"butterfly2"`, `"katana"`, `"gaia"`, `"custom"`.
    - For variants: `"rgx/variant/blue"`, `"rgx/variant/green"`, `"reaver/variant/red"`, etc.
    - For default: `"default"` (or `"none"`).
- **Instant Replacement Hook**:
  Lines 1130–1158 of `custom_fog.sma` verify that if the player is alive and currently wielding the specified weapon, the plugin executes:
  ```pawn
  if (strlen(szPath) > 0) {
      set_pev(id, pev_viewmodel2, szPath);
  }
  ```
  This immediately updates the viewmodel on the player's screen without waiting for weapon switch or death!
- **Auto-Deploy & Auto-Kill**:
  - `amx_skin_autodeploy 1` / `0` enables automatic cycling through available skins on every weapon deploy (`fw_ItemDeploy_Post`).
  - `amx_skin_autokill 1` / `0` enables automatic skin cycling on every kill (`OnPlayerKilled_Post`).
  - If "Мгновенный респавн для выдачи" (`s_bAutoKill`) is checked in the UI:
    Executing `"kill\n"` causes immediate CSDM respawn with the new loadout deployed.

#### Reference Implementation in `map_menu.cpp`
In `source/map_menu/map_menu.cpp` (lines 502–532), this command is executed via:
```cpp
void MapMenu_ApplySkin(const std::string& weaponId, const std::string& skinId)
{
    char cmd[260];
    if (skinId.empty() || skinId == "default")
        snprintf(cmd, sizeof(cmd), "amx_set_skin %s default\n", weaponId.c_str());
    else
        snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"\n", weaponId.c_str(), skinId.c_str());
    gEngfuncs.pfnClientCmd(cmd);
}
```
`master_menu_gui.cpp` must adopt this command syntax directly.

---

### 3.4 Viewport Interaction: Canvas Click Inspection/Attack Animation
- **Current Behavior**: Lines 1652–1666 only handle `ImGui::IsMouseDragging(0)` and `MouseWheel`. Clicking the viewport canvas does nothing.
- **Implementation**:
  In `master_menu_gui.cpp`, right after rendering `ImGui::Image`:
  ```cpp
  if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
  {
      ModelRenderer_TriggerAction(mdlPath);
  }
  ```
  `ModelRenderer_TriggerAction` (`model_renderer.cpp`, lines 353–367) selects a non-idle sequence (`slash`, `stab`, `shoot`, `attack`, `fire`, `hit`, `punch`, `midslash`) and plays the attack/inspect animation.
  Because `ImGui::IsItemClicked(0)` triggers on mouse press and is distinguished from `ImGui::IsMouseDragging(0)`, clicking triggers the animation while dragging smoothly rotates the weapon.

---

### 3.5 Removal of "Перчатки" (Gloves) Checkbox
- **Location 1**: `source/master_menu/master_menu_gui.cpp`, line 55:
  ```cpp
  static bool s_bModelShowHands = true;
  ```
- **Location 2**: `source/master_menu/master_menu_gui.cpp`, lines 1682–1684:
  ```cpp
  ImGui::SameLine();
  ImGui::Checkbox("Перчатки", &s_bModelShowHands);
  ```
- **Location 3**: In `model_renderer.cpp`, line 554:
  ```cpp
  GLuint ModelRenderer_RenderModel(..., bool showHands, ...)
  {
      (void)showHands; // Unused parameter
  ```
- **Action**: Delete line 1682–1684 from `master_menu_gui.cpp`, eliminate `s_bModelShowHands`, and pass `false` (or remove parameter) to `ModelRenderer_RenderModel`.

---

## 4. Synthesis of Proposed Changes

### Summary Table of Findings

| ID | Issue / Feature | Location | Root Cause / Observation | Proposed Solution |
|---|---|---|---|---|
| **R3.1** | Missing 3D Player Preview in Visuals Tab | `master_menu_gui.cpp:641–874` | `DrawTab_Visuals` spans 100% width with no preview canvas. | Restructure tab into Left Settings Column (`availW - 340px`) and Right Hero Column (`340px`) containing interactive 3D model canvas. |
| **R3.2** | 3D Studio Model & Bone Engine | `spec_xray_gui.cpp:1374–2245` | `PreviewStudioModel`, `EvaluatePreviewBones`, `MergeWeaponBones`, and `RenderPreview3DCallback` are fully implemented in `spec_xray`. | Port `PreviewStudioModel` and GL rendering callback into `master_menu`. Query existing cvars (`spec_xray_*`) for real-time synchronization. |
| **R3.3** | X-Ray Layers on 3D Model | `spec_xray_gui.cpp:2525–3000` | Skeletons, 3D/2D boxes, head hitboxes/glow pips, sight lines, snaplines, HP bars, and nicknames are projected via `PreviewWorldToScreen`. | Port overlay drawing into `RenderVisualsLivePreview`. Supports all styles (3D cube, CS2 brackets, full rect, neon glow). |
| **R3.4** | Turntable, Zoom & Persistent Selection | `spec_xray_gui.cpp:2310–2335, 3651–3775` | Mouse drag rotates yaw (0–360°), wheel zooms (70–190), reset button restores 145°/125. Persistent models via config. | Implement turntable mouse handlers, 12-model combo (with `GetOpenFileNameA` file browser), and persist in `master_menu.ini`. |
| **R8.1** | Viewmodel & Hands Upside-Down | `master_menu_gui.cpp:1637` | Default `ImGui::Image` UVs `(0,0)` to `(1,1)` invert OpenGL FBO textures vertically. | Change UV parameters to `ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f)`. |
| **R8.2** | Fake Skins / Custom Models Not Loaded | `master_menu_gui.cpp:1545–1628` | Hardcoded dummy categories and default models (`models/v_knife.mdl`, etc.). | Implement structured weapon/skin database referencing actual files in `cstrike/models/custom_skins/`. |
| **R8.3** | Equip Button Executes `say /skin` | `master_menu_gui.cpp:1600` | Chat string `say /skin` does not equip weapons. | Issue authoritative AMX command `amx_set_skin <weapon> "<skin>"` and synchronize auto-deploy/kill. |
| **R8.4** | Viewport Canvas Click Animation | `master_menu_gui.cpp:1652–1666` | Only `IsMouseDragging` is handled; clicking canvas does not trigger actions. | Add `if (ImGui::IsItemClicked(0)) ModelRenderer_TriggerAction(mdlPath);`. |
| **R8.5** | Unwanted "Перчатки" (Gloves) Checkbox | `master_menu_gui.cpp:1683` | Checkbox exists in UI despite having no engine implementation (`(void)showHands`). | Delete checkbox and remove `s_bModelShowHands`. |

---
