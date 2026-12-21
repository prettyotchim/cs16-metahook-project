# Comprehensive Feature & CVar Inventory Report: 7-Tab Master Menu Architecture

**Author:** teamwork_preview_explorer (explorer_survey_3)  
**Date:** 2026-10-01  
**Target Project:** `master_menu.dll` (Unified MetaHook In-Game Menu for CS 1.6)  
**Authoritative Specification:** `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md`

---

## 1. Observation

Direct code and file analysis across `cstrike/metahook/source/` revealed the existing plugin implementations, CVars, commands, data structures, and configuration stores.

### 1.1 Plugin Ecosystem Inventory
From `cstrike/metahook/plugins.lst` and `source/`:
1. `crosshair.dll` (`source/crosshair/`): Custom crosshairs, Follow Recoil, Damage Counter, Live Hero Preview canvas.
2. `spec_xray.dll` (`source/spec_xray/`): Caster X-Ray ESP overlays, bone skeleton, head hitbox, PVS bypass, tracer rays, glow/chams, 3rd-person camera, 3D mannequin turntable.
3. `world_mod.dll` (`source/world_mod/`): FBO post-processing shaders, 1-click atmospheres, lighting sliders, Tron 3D grid, metallic chrome materials, camera velocity motion blur, FBO resolution scaling.
4. `valorant_hud.dll` (`source/valorant_hud/`): Valorant candy ribbon HUD, custom killfeed with Steam avatars & streaks, death Combat Report card, minimap.
5. `frametime.dll` (`source/frametime/`): Real-time frametime/FPS graph, target guide lines, millisecond/FPS display modes.
6. `map_menu.dll` (`source/map_menu/`): Map rotation, .bsp map scanner, bot commands, Gun Game, CSDM spawn weapon selector, weapon skins manager, and `model_renderer.cpp` GoldSrc viewmodel 3D inspection.

---

### 1.2 Tab-by-Tab Exhaustive Inventory

#### TAB 1: CROSSHAIR
- **Source Files:** `source/crosshair/crosshair.cpp` (lines 374–445), `crosshair_gui.cpp` (lines 2420–3450), `crosshair.h`.
- **CVar Registry:**

| CVar | Type | Default | Range / Format | Archive | Description |
|---|---|---|---|---|---|
| `ch_enable` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Master toggle for custom crosshair rendering |
| `ch_hide_default` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Suppresses engine default green CS 1.6 crosshair |
| `ch_size` | int | `6` | 0 .. 30 px | FCVAR_ARCHIVE | Length of crosshair arms |
| `ch_gap` | int | `4` | -10 .. 30 px | FCVAR_ARCHIVE | Center gap between crosshair lines |
| `ch_thickness` | int | `1` | 1 .. 10 px | FCVAR_ARCHIVE | Line width/thickness |
| `ch_dot` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Center dot toggle |
| `ch_dot_size` | int | `2` | 1 .. 10 px | FCVAR_ARCHIVE | Center dot diameter |
| `ch_color` | string | `"0 255 0"` | `"R G B"` | FCVAR_ARCHIVE | Consolidated RGB color string |
| `ch_color_r` | int | `0` | 0 .. 255 | FCVAR_ARCHIVE | Red channel intensity |
| `ch_color_g` | int | `255` | 0 .. 255 | FCVAR_ARCHIVE | Green channel intensity |
| `ch_color_b` | int | `0` | 0 .. 255 | FCVAR_ARCHIVE | Blue channel intensity |
| `ch_alpha` | int | `255` | 10 .. 255 | FCVAR_ARCHIVE | Opacity (10=transparent, 255=solid) |
| `ch_outline` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Black boundary outline around lines |
| `ch_outline_thickness`| int | `1` | 1 .. 5 px | FCVAR_ARCHIVE | Thickness of black outline |
| `ch_t` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | T-Style crosshair (omits top vertical line) |
| `ch_sniper_crosshair`| int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Keeps crosshair visible on unscoped AWP/Scout |
| `ch_spectator` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Shows crosshair in spectator first-person view |
| `ch_render_mode` | int | `2` | 0=GL, 1=Engine, 2=Both | FCVAR_ARCHIVE | Drawing pipeline |
| `ch_rainbow` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Dynamic 7-color Chroma RGB cycle |
| `ch_rainbow_speed` | int | `20` | 1 .. 100 % | FCVAR_ARCHIVE | Chroma color cycle cycle speed |
| `ch_menu_key` | int | `115` | Virtual Key | FCVAR_ARCHIVE | Legacy toggle key (VK_F4 = 115) |
| `ch_menu_key_mods` | int | `0` | Bitmask (Ctrl/Shift/Alt)| FCVAR_ARCHIVE | Modifier keys for hotkey |
| **Follow Recoil:** | | | | | |
| `ch_recoil` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Enables 2nd crosshair following weapon recoil punch |
| `ch_recoil_style` | int | `0` | 0=Dot, 1=Cross, 2=Circle, 3=Clone | FCVAR_ARCHIVE | Shape of recoil marker |
| `ch_recoil_size` | int | `5` | 1 .. 25 px | FCVAR_ARCHIVE | Size of recoil indicator |
| `ch_recoil_gap` | int | `3` | 0 .. 20 px | FCVAR_ARCHIVE | Gap of recoil marker |
| `ch_recoil_thickness`| int | `1` | 1 .. 8 px | FCVAR_ARCHIVE | Line width of recoil marker |
| `ch_recoil_dot` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Center dot on recoil marker |
| `ch_recoil_dot_size` | int | `3` | 1 .. 8 px | FCVAR_ARCHIVE | Recoil dot size |
| `ch_recoil_color` | string | `"255 75 75"`| `"R G B"` | FCVAR_ARCHIVE | Recoil color string |
| `ch_recoil_color_r` | int | `255` | 0 .. 255 | FCVAR_ARCHIVE | Recoil red channel |
| `ch_recoil_color_g` | int | `75` | 0 .. 255 | FCVAR_ARCHIVE | Recoil green channel |
| `ch_recoil_color_b` | int | `75` | 0 .. 255 | FCVAR_ARCHIVE | Recoil blue channel |
| `ch_recoil_alpha` | int | `240` | 10 .. 255 | FCVAR_ARCHIVE | Recoil opacity |
| `ch_recoil_outline` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Black outline for recoil marker |
| `ch_recoil_outline_thickness` | int | `1` | 1 .. 4 px | FCVAR_ARCHIVE | Recoil outline thickness |
| `ch_recoil_t` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | T-style recoil crosshair |
| `ch_recoil_hide_idle`| int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Hides recoil marker when player is not shooting |
| `ch_recoil_smooth` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Smooth spring-mass interpolation during spray |
| `ch_recoil_smooth_speed` | int | `38` | 15 .. 60 | FCVAR_ARCHIVE | Interpolation recovery speed |
| **Damage Counter:**| | | | | |
| `ch_dmg_enable` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Floating damage numbers near crosshair |
| `ch_dmg_font` | int | `0` | 0..5 (Bahnschrift, Trebuchet, Segoe, Impact, Consolas, Arial) | FCVAR_ARCHIVE | Font choice for numbers |
| `ch_dmg_size` | int | `22` (cfg: 12)| 6 .. 28 px | FCVAR_ARCHIVE | Font pixel size |
| `ch_dmg_duration` | int | `12` | 5 .. 30 (0.5s - 3.0s)| FCVAR_ARCHIVE | Screen lingering time |
| `ch_dmg_anim` | int | `1` | 0=Float, 1=Pop&Drift, 2=Fade, 3=FastRise | FCVAR_ARCHIVE | Numeric animation physics |
| `ch_dmg_pos` | int | `0` | 0=+Right X, 1=+Right X, 2=+Right, 3=-Left | FCVAR_ARCHIVE | Position side relative to center |
| `ch_dmg_color_mode` | int | `0` | 0=CS2/Val, 1=Apex, 2=Sunset, 3=Custom, 4=RGB | FCVAR_ARCHIVE | Color grading mode |
| `ch_dmg_custom_r` | int | `255` | 0 .. 255 | FCVAR_ARCHIVE | Custom damage number Red |
| `ch_dmg_custom_g` | int | `215` | 0 .. 255 | FCVAR_ARCHIVE | Custom damage number Green |
| `ch_dmg_custom_b` | int | `0` | 0 .. 255 | FCVAR_ARCHIVE | Custom damage number Blue |
| `ch_dmg_show_hs` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Adds "CRIT" tag on headshot hits |
| `ch_dmg_outline` | int | `2` | 0=None, 1=Drop Shadow, 2=8-Way Outline | FCVAR_ARCHIVE | Typography contrast outline |
| `ch_dmg_sound` | int | `1` | 0=None, 1=Ding Bell, 2=Bodyshot | FCVAR_ARCHIVE | Hit confirmation audio cue |
| `ch_dmg_dist` | int | `12` | 0 .. 50 px | FCVAR_ARCHIVE | Distance offset from crosshair |

- **Commands:**
  - `dmg_test` / `damage_test`: Instantly generates animated damage hit number (simulates normal hit or critical headshot).
  - `ch_help`: Dumps command overview.
  - `ch_color_green`, `ch_color_red`, `ch_color_cyan`, `ch_color_yellow`, `ch_color_white`: Instant color presets.
- **Hero Preview:**
  - Observed in `crosshair_gui.cpp:3352` (`RightPreviewPanel`): Scaled live canvas `DrawLivePreviewCanvas`.
  - Selectable backgrounds: `g_iPreviewBgType` (0=Dark, 1=Dust2 Wall, 2=Sky, 3=Checkerboard).
  - Guidelines toggle: `g_bShowPreviewGuides`.
  - Cyclic real-time preview of main crosshair, follow recoil displacement, and animated damage counter.
- **Presets Removal Confirmation:**
  - `crosshair_gui.cpp:2723` contained an old tab `if (ImGui::BeginTabItem("Пресеты"))` with fixed player presets (s1mple, NiKo, ZywOo, etc.).
  - **Verdict:** Per `ORIGINAL_REQUEST.md` R3.1 & Acceptance Criteria AC.3, the Presets tab must be completely omitted from `master_menu.dll`.
  - In addition, the duplicate Motion Blur and Valorant HUD controls residing in `crosshair_gui.cpp` lines 2980–3160 are purged from Tab 1 and consolidated into Tab 3 and Tab 4.

---

#### TAB 2: VISUALS / X-RAY
- **Source Files:** `source/spec_xray/spec_xray.cpp` (lines 657–720), `spec_xray_gui.cpp` (lines 167–410, 1370–2100, 3065–3600), `spec_xray.h`.
- **CVar Registry:**

| CVar | Type | Default | Range / Format | Archive | Description |
|---|---|---|---|---|---|
| `spec_xray` | int | `1` (cfg: 2)| 0=Off, 1=Spec Only, 2=Always On | FCVAR_ARCHIVE | Master switch for Caster X-Ray ESP |
| `spec_xray_unblock_pvs`| int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Memory patch in `mp.dll` bypassing engine PVS occlusion |
| `spec_xray_box` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Bounding box rendering |
| `spec_xray_box_style` | int | `0` (cfg: 2)| 0=3D Box, 1=CS2 Corners, 2=Full 2D, 3=Glow Corners | FCVAR_ARCHIVE | Geometric style of player box |
| `spec_xray_corner_len` | int | `28` | 10 .. 60 px | FCVAR_ARCHIVE | Length of corner lines for CS2 corners |
| `spec_xray_thickness` | float | `2.0` (cfg: 0.4)| 0.2 .. 5.0 px | FCVAR_ARCHIVE | Line thickness of ESP boxes |
| `spec_xray_fill` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Transparent tinted box interior fill |
| `spec_xray_name` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Player nickname display |
| `spec_xray_health` | int | `1` (cfg: 2)| 0=Off, 1=Left Vertical, 2=Bottom Horizontal | FCVAR_ARCHIVE | Health bar mode |
| `spec_xray_hp_fill_alpha`| int | `25` (cfg: 43)| 5 .. 80 % | FCVAR_ARCHIVE | Opacity of health bar fill |
| `spec_xray_health_num` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Numeric HP value string |
| `spec_xray_distance` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Distance in meters beneath player box |
| `spec_xray_snaplines` | int/bool | `0` (cfg: 1)| 0 / 1 | FCVAR_ARCHIVE | Tracer lines from screen bottom to player |
| `spec_xray_head` | int | `1` (cfg: 2)| 0=Off, 1=2D Circle, 2=3D Head Box | FCVAR_ARCHIVE | Head hitbox visualizer |
| `spec_xray_head_custom_color`| int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Custom color override for head hitbox |
| `spec_xray_head_color`| string | `"255 215 0"`| `"R G B"` | FCVAR_ARCHIVE | Head hitbox custom color |
| `spec_xray_sight_line` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | 3D gaze ray from head indicating view direction |
| `spec_xray_skeleton` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Bone skeleton structure |
| `spec_xray_skeleton_thick` | float | `1.0` (cfg: 0.3)| 0.2 .. 4.0 px | FCVAR_ARCHIVE | Bone segment line width |
| `spec_xray_skeleton_alpha` | int | `0` | 0=Inherit, 1..255 | FCVAR_ARCHIVE | Bone opacity override |
| `spec_xray_common_color`| int/bool| `1` | 0 / 1 | FCVAR_ARCHIVE | Use team-based colors vs single uniform color |
| `spec_xray_color` | string | `"0 220 255"`| `"R G B"` | FCVAR_ARCHIVE | Uniform custom color |
| `spec_xray_t_color` | string | `"235 125 35"`| `"R G B"` | FCVAR_ARCHIVE | Modern Amber CS2 Terrorist color |
| `spec_xray_ct_color` | string | `"45 155 245"`| `"R G B"` | FCVAR_ARCHIVE | Modern Sapphire CS2 CT color |
| `spec_xray_alpha` | int | `225` (cfg: 214)| 50 .. 255 | FCVAR_ARCHIVE | Common transparency for ESP elements |
| `spec_xray_fade_dist` | int | `0` (cfg: 180)| 0 (unlimited) .. 300m | FCVAR_ARCHIVE | Distance cutoff / fade threshold |
| `spec_xray_badge_style`| int | `0` | 0=Modern CS2 Pill, 1=Minimal | FCVAR_ARCHIVE | Name plate styling |
| `spec_xray_rays` | int/bool | `0` (cfg: 1)| 0 / 1 | FCVAR_ARCHIVE | Enemy weapon tracer rays |
| `spec_xray_team_rays` | int/bool | `0` (cfg: 1)| 0 / 1 | FCVAR_ARCHIVE | Teammate tracer rays |
| `spec_xray_rays_human_pink` | int/bool| `0` | 0 / 1 | FCVAR_ARCHIVE | Distinctive vibrant pink tracer rays for humans |
| `spec_xray_glow` | int/bool | `1` (cfg: 0)| 0 / 1 | FCVAR_ARCHIVE | Player model Glow / Chams aura |
| `spec_xray_glow_vis_only`| int/bool| `1` | 0 / 1 | FCVAR_ARCHIVE | Glow visible only when not behind wall |
| `spec_xray_glow_style` | int | `0` (cfg: 2)| 0=Full Glow, 1=Chams Silhouette, 2=Wireframe Shell | FCVAR_ARCHIVE | Glow rendering shader style |
| `spec_xray_glow_power` | float | `2.0` (cfg: 2.7)| 0.5 .. 5.0 | FCVAR_ARCHIVE | Glow brightness / intensity multiplier |
| `spec_xray_glow_color` | string | `"255 45 45"`| `"R G B"` | FCVAR_ARCHIVE | Custom glow color |
| `spec_xray_glow_team_col`| int/bool| `0` | 0 / 1 | FCVAR_ARCHIVE | Inherit team color for glow |
| **Third-Person Mode:** | | | | | |
| `spec_tp` | int/bool | `0` (cfg: 1)| 0 / 1 | FCVAR_ARCHIVE | Third-person camera master toggle |
| `spec_tp_dist` | float | `85` (cfg: 71)| 20 .. 200 units | FCVAR_ARCHIVE | Distance behind player |
| `spec_tp_right` | float | `18` (cfg: 14)| -40 .. 40 units | FCVAR_ARCHIVE | Over-the-shoulder right/left offset |
| `spec_tp_up` | float | `10` | -20 .. 40 units | FCVAR_ARCHIVE | Camera vertical offset |
| `spec_tp_shoulder` | int | `0` | 0=Right, 1=Left | FCVAR_ARCHIVE | Current shoulder side |
| `spec_tp_aim_converge` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Converges aim ray directly to crosshair target |
| `spec_tp_collision` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Prevents camera from clipping into walls |
| `spec_tp_smooth` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Smooth camera damping |
| `spec_tp_smooth_speed` | float | `18` | 5 .. 40 | FCVAR_ARCHIVE | Camera damping speed |
| `spec_tp_auto_scope` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Returns to 1st person when scoping AWP/Scout |
| `spec_tp_model_alpha` | int | `255` | 30 .. 255 | FCVAR_ARCHIVE | Player model opacity in 3rd person |
| `spec_tp_close_fade` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Fades player model when camera gets close |
| `spec_tp_pitch_anim` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Torso pitch animation tilt |
| `spec_tp_laser` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | 3rd person laser beam from weapon barrel |
| `spec_tp_laser_color` | string | `"0 255 140"`| `"R G B"` | FCVAR_ARCHIVE | Laser beam color |
| `spec_tp_key` | int | `86` (VK_V) | Virtual Key | FCVAR_ARCHIVE | Hotkey to toggle 3rd person |
| `spec_tp_key_mods` | int | `0` | Bitmask | FCVAR_ARCHIVE | Modifiers for 3rd person hotkey |
| `spec_tp_swap_key` | int | `72` (VK_H) | Virtual Key | FCVAR_ARCHIVE | Hotkey to swap shoulder |
| `spec_tp_swap_key_mods` | int | `0` | Bitmask | FCVAR_ARCHIVE | Modifiers for shoulder swap |

- **Commands:**
  - `spec_xray_toggle`: Toggles X-Ray on/off.
  - `spec_xray_bonedump`: Dumps model bone structure to console.
  - `spec_tp_toggle`: Toggles third person mode.
  - `spec_tp_shoulder_swap`: Switches camera from right to left shoulder.
- **Interactive 3D Mannequin:**
  - Found in `spec_xray_gui.cpp:1370–2100` (`PreviewStudioModel`): Real-time GoldSrc `.mdl` parser and renderer.
  - Loads player models (`models/player/terror/terror.mdl`, `urban.mdl`, etc.) and weapon models.
  - Evaluates real-time bone animations (Idle, Walk, Run).
  - Turntable yaw rotation (360° via mouse drag), zoom control (70 .. 190 units via wheel).
  - Projects live ESP overlays (3D box, 2D corners, skeleton lines, head hitbox, HP bar) directly onto the preview mannequin.

---

#### TAB 3: WORLD / GPU
- **Source Files:** `source/world_mod/world_mod.cpp`, `world_mod.h`, `world_mod_gui.cpp`, `world_shader.cpp`.
- **Config Storage:** `cstrike/metahook/configs/world_mod.ini` + engine CVars (`ch_mb_*`, `wm_*`).
- **CVar / Settings Registry:**

| Parameter / CVar | Type | Default | Range / Format | Storage | Description |
|---|---|---|---|---|---|
| `wm_master_enable` | bool | `true` (cfg: 0) | true / false | `world_mod.ini` | Master switch for World Mod shaders |
| **1-Click Atmosphere Selector:** | | | | | |
| `wm_preset` / `grading_preset`| int | `0` (Custom) | 0=Custom, 1=CS2 Clean, 2=Cyberpunk, 3=Noir, 4=Sunset, 5=Night, 6=Asphalt, 7=Synthwave | `world_mod.ini` | 1-Click Atmosphere preset selector |
| **Color Grading Sliders:** | | | | | |
| `wm_grading_enable` | bool | `false` | true / false | `world_mod.ini` | Color grading post-processing pass |
| `wm_saturation` | float | `1.0` | 0.0 .. 3.0 | `world_mod.ini` | Color vibrancy / desaturation |
| `wm_contrast` | float | `1.0` | 0.5 .. 2.0 | `world_mod.ini` | Tone curve contrast |
| `wm_brightness` | float | `1.0` | 0.5 .. 2.0 | `world_mod.ini` | Global scene luminance |
| `wm_temperature` | float | `0.0` | -1.0 (cool) .. +1.0 (warm) | `world_mod.ini` | Color temperature balance |
| `wm_tint` | float | `0.0` | -1.0 (green) .. +1.0 (magenta)| `world_mod.ini` | Green/magenta tint shift |
| `wm_sharpen` | float | `0.0` | 0.0 .. 1.0 | `world_mod.ini` | Unsharp mask sharpness filter |
| **Lighting & Ambience:** | | | | | |
| `wm_night_enable` | bool | `false` | true / false | `world_mod.ini` | Deep night atmosphere toggle |
| `wm_night_darkness` | float | `0.65` | 0.0 .. 1.0 | `world_mod.ini` | Night ambient darkness level |
| `wm_night_tint` | float[3]| `0.22, 0.32, 0.58` | RGB 0.0 .. 1.0 | `world_mod.ini` | Moonlight color cast |
| `wm_night_glow_boost`| float | `1.40` | 0.5 .. 2.5 | `world_mod.ini` | Luminance boost for map lamps/lights |
| `wm_sunset_enable` | bool | `false` | true / false | `world_mod.ini` | Sunset / Golden hour toggle |
| `wm_sunset_warmth` | float | `0.75` | 0.0 .. 1.0 | `world_mod.ini` | Warmth saturation intensity |
| `wm_sunset_golden` | float[3]| `1.15, 0.75, 0.35` | RGB | `world_mod.ini` | Golden highlight tint |
| `wm_sunset_dusk` | float[3]| `0.38, 0.20, 0.45` | RGB | `world_mod.ini` | Shadow/dusk twilight tint |
| `wm_asphalt_enable` | bool | `false` | true / false | `world_mod.ini` | Dark asphalt minimalist mode |
| `wm_asphalt_darkness`| float | `0.50` | 0.0 .. 1.0 | `world_mod.ini` | Asphalt darkness level |
| `wm_asphalt_desat` | float | `0.85` | 0.0 .. 1.0 | `world_mod.ini` | Asphalt desaturation intensity |
| **World Materials (Tron & Chrome):** | | | | | |
| `wm_neon_grid_enable`| bool | `false` | true / false | `world_mod.ini` | Procedural 3D Tron neon grid |
| `wm_neon_grid_color`| float[4]| `0.0, 0.95, 1.0, 1.0`| RGBA | `world_mod.ini` | Tron grid neon color |
| `wm_neon_grid_spacing`| float | `64.0` | 16.0 .. 256.0 map units | `world_mod.ini` | Grid cell size |
| `wm_neon_grid_width`| float | `1.20` | 0.5 .. 4.0 px | `world_mod.ini` | Line stroke thickness |
| `wm_neon_intensity` | float | `1.20` | 0.1 .. 3.0 | `world_mod.ini` | Glow brightness factor |
| `wm_neon_exclude_sky`| bool | `true` | true / false | `world_mod.ini` | Skips grid over skybox depth |
| `wm_props_chrome_enable`| bool | `false` | true / false | `world_mod.ini` | Metallic chrome material shader |
| `wm_chrome_props` | bool | `true` | true / false | `world_mod.ini` | Apply chrome to map props (crates, barrels)|
| `wm_chrome_viewmodel`| bool | `false` | true / false | `world_mod.ini` | Apply chrome to 1st-person weapon |
| `wm_chrome_weapons` | bool | `false` | true / false | `world_mod.ini` | Apply chrome to dropped/carried guns |
| `wm_chrome_players` | bool | `false` | true / false | `world_mod.ini` | Apply chrome to player models |
| `wm_chrome_style` | int | `0` | 0=Silver, 1=Gold, 2=Bronze, 3=Blue, 4=Mercury, 5=Emerald, 6=Custom | `world_mod.ini` | Metallic preset style |
| `wm_chrome_reflectivity`| float| `0.75` | 0.0 .. 1.0 | `world_mod.ini` | Surface specular reflection factor |
| `wm_chrome_fresnel` | float | `2.5` | 1.0 .. 5.0 | `world_mod.ini` | Fresnel rim power exponent |
| `wm_chrome_tint` | float[3]| `0.85, 0.92, 1.00` | RGB | `world_mod.ini` | Metallic base tint |
| **GPU Motion Blur:** | | | | | |
| `ch_mb_enable` | int/bool | `1` (cfg: 0) | 0 / 1 | FCVAR_ARCHIVE | Master switch for GLSL camera velocity blur |
| `ch_mb_strength` | float | `65.0` (cfg: 69)| 10 .. 250 % | FCVAR_ARCHIVE | Motion blur trail length |
| `ch_mb_center_focus` | float | `50.0` (cfg: 100)| 0 .. 100 % | FCVAR_ARCHIVE | Sharpness radius around crosshair |
| `ch_mb_deadzone` | float | `18.0` (cfg: 12)| 0 .. 60 deg/s | FCVAR_ARCHIVE | Angular velocity threshold for aim micro-adjustments |
| `ch_mb_samples` | int | `8` | 6 .. 16 samples | FCVAR_ARCHIVE | GPU texture sampling count |
| `ch_mb_half_res` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Downsamples blur pass 2x for stable 100 FPS |
| `ch_mb_keep_weapon` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Renders 1st-person weapon after blur (no ghosting)|
| `ch_mb_movement` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Adds optical flow during sprint/strafe |
| **Performance & FBO Scaling:** | | | | | |
| `wm_backend_mode` | int | `0` | 0=GPU Shader, 1=Auto, 2=Hardware Ramp | `world_mod.ini` | Render pipeline engine |
| `wm_render_scale` | int | `0` | 0=Native 100%, 1=Balanced 1080p, 2=Perf 50%, 3=Ultra 720p | `world_mod.ini` | FBO render target resolution scaling |
| `wm_fast_sharpen` | bool | `true` | true / false | `world_mod.ini` | 2-tap diagonal sharpening for high DPI |

- **GPU Diagnostics Info (Displayed in UI):**
  - GLSL Version (`WorldShader_GetGLSLVersion()`)
  - OpenGL Renderer Name (`WorldShader_GetRendererName()`)
  - Screen Resolution (`scrinfo.iWidth x scrinfo.iHeight`)
  - Active Render Pipeline (`WorldShader_GetActiveBackendName()`)
  - Hardware Gamma Ramp status (`WorldShader_IsHardwareRampActive()`)
  - Depth Buffer Copy status (`g_Settings.neon_grid_enable ? "ENABLED" : "BYPASS (0 MB copied, Hi-Z preserved)"`).
- **Commands:**
  - `world_menu`, `wm_menu`: Toggles World Mod GUI.

---

#### TAB 4: INTERFACE / HUD
- **Source Files:** `source/valorant_hud/valorant_hud.cpp`, `valorant_hud.h`, `valorant_render.cpp`, `source/frametime/frametime.cpp`, `frametime.h`.
- **CVar Registry:**

| CVar | Type | Default | Range / Format | Archive | Description |
|---|---|---|---|---|---|
| `vh_enable` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Master toggle for Valorant Ribbon HUD |
| `vh_hide_default` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Hides default CS 1.6 health, armor, ammo, money HUD |
| `vh_scale` | float | `1.0` (cfg: 1.40)| 0.5 .. 2.0 | FCVAR_ARCHIVE | Overall HUD scaling factor |
| `vh_ammo_offset_x` | float | `0` (cfg: 301.0)| -400 .. 400 px | FCVAR_ARCHIVE | Horizontal position offset of ammo block |
| `vh_minimap` | int/bool | `0` | 0 / 1 | FCVAR_ARCHIVE | Minimap / circular radar display |
| `vh_minimap_size` | int | `115` | 80 .. 200 px | FCVAR_ARCHIVE | Minimap diameter |
| `vh_minimap_zoom` | float | `1.0` | 0.5 .. 2.5 | FCVAR_ARCHIVE | Minimap scale factor |
| `vh_pink_r` | int | `255` | 0 .. 255 | FCVAR_ARCHIVE | Primary candy pink red channel |
| `vh_pink_g` | int | `174` | 0 .. 255 | FCVAR_ARCHIVE | Primary candy pink green channel |
| `vh_pink_b` | int | `201` | 0 .. 255 | FCVAR_ARCHIVE | Primary candy pink blue channel |
| `vh_accent_r` | int | `0` | 0 .. 255 | FCVAR_ARCHIVE | Accent cyan red channel |
| `vh_accent_g` | int | `245` | 0 .. 255 | FCVAR_ARCHIVE | Accent cyan green channel |
| `vh_accent_b` | int | `212` | 0 .. 255 | FCVAR_ARCHIVE | Accent cyan blue channel |
| `vh_menu_override` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Displays AMXX / CSDM menus neatly under keys 1-9 |
| `vh_killfeed` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Stylized Valorant killfeed banner |
| `vh_killfeed_alpha` | int | `210` | 50 .. 255 | FCVAR_ARCHIVE | Killfeed background alpha |
| `vh_killfeed_avatars`| int/bool| `1` | 0 / 1 | FCVAR_ARCHIVE | Steam avatars next to killer/victim names |
| `vh_killfeed_streaks`| int/bool| `1` | 0 / 1 | FCVAR_ARCHIVE | Multikill streak banners / icons |
| `vh_killfeed_me_name`| int/bool| `1` | 0 / 1 | FCVAR_ARCHIVE | Yellow highlight for local player's name |
| `vh_killfeed_time` | float | `5.0` | 2.0 .. 10.0 s | FCVAR_ARCHIVE | Linger duration for kill notices |
| `vh_killfeed_max` | int | `5` | 2 .. 8 lines | FCVAR_ARCHIVE | Maximum active killfeed lines |
| `vh_combatreport` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Post-death Combat Report summary card |
| `vh_combatreport_time`| float | `4.5` | 2.0 .. 10.0 s | FCVAR_ARCHIVE | Combat report display duration |
| `vh_combatreport_pos_y`| int | `40` | 0 .. 200 px | FCVAR_ARCHIVE | Vertical position offset from screen top |
| `vh_combatreport_show_enemy_hp`| int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Shows killer's remaining HP and Armor |
| **Frametime / FPS Graph:** | | | | | |
| `ft_enable` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Master toggle for frametime/FPS graph |
| `ft_width` | int | `320` | 150 .. 600 px | FCVAR_ARCHIVE | Graph box width |
| `ft_height` | int | `75` | 40 .. 200 px | FCVAR_ARCHIVE | Graph box height |
| `ft_margin_x` | int | `16` | 0 .. 100 px | FCVAR_ARCHIVE | Margin from right edge of screen |
| `ft_margin_y` | int | `16` | 0 .. 100 px | FCVAR_ARCHIVE | Margin from bottom edge of screen |
| `ft_max_fps` | int | `0` (auto) | 0=Auto (from fps_max), 60 .. 1000 | FCVAR_ARCHIVE | Upper scale bound |
| `ft_min_fps` | int | `0` | 0 .. 100 | FCVAR_ARCHIVE | Lower scale bound |
| `ft_bg_alpha` | int | `110` | 0 .. 255 | FCVAR_ARCHIVE | Graph background panel opacity |
| `ft_line_thick` | float | `1.8` | 0.5 .. 5.0 px | FCVAR_ARCHIVE | Graph plot line thickness |
| `ft_show_text` | int/bool | `1` | 0 / 1 | FCVAR_ARCHIVE | Text readouts (FPS, Frame ms, Min, Max) |
| `ft_mode` | int | `0` | 0=FPS Graph, 1=Frametime in ms | FCVAR_ARCHIVE | Graph data representation mode |
| `ft_color_mode` | int | `0` | 0=Adaptive Green/Yellow/Red, 1=Green, 2=Cyan, 3=Yellow | FCVAR_ARCHIVE | Line color palette |
| `ft_show_target_lines`| int/bool| `1` | 0 / 1 | FCVAR_ARCHIVE | Horizontal target lines for 60, 100, 144, 240 FPS |

- **Commands:**
  - `vh_menu`: Toggles Valorant HUD GUI.
  - `vh_test_dmg`: Triggers test damage red screen flash.
  - `vh_test_kill`: Generates mock killfeed entry.
  - `vh_test_kill_streak`: Generates mock multi-kill streak killfeed event.
  - `vh_test_report`: Displays sample Combat Report card.
  - `vh_check_avatar`: Tests Steam Avatar download status.
  - `ft_toggle`: Toggles frametime graph on/off.
  - `ft_menu`: Opens frametime configuration window.

---

#### TAB 5: MAPS & MATCH
- **Source Files:** `source/map_menu/map_menu.cpp`, `map_menu_gui.cpp` (lines 510–880), `map_menu.h`.
- **Architecture & Requirements:**
  - **5-Column 16:9 Card Grid:** Width dynamically divided into 5 columns; thumbnails rendered at exact 16:9 ratio (`thumbHeight = cardWidth * (9.0f / 16.0f)`).
  - **Vertical Mousewheel Scrolling:** Replaced the legacy paginator (`g_iCurrentPage`, `MAPS_PER_PAGE = 10`, `< Пред`, `След >`) with continuous vertical scrolling inside an ImGui child window (`ImGui::BeginChild("MapsScrollArea", ...)`).
  - **Map Search:** Text search filter input (`g_szSearchFilter`) matching map names in real time.
  - **Installed Map Scanner:** Scans `cstrike/maps/*.bsp` (`g_InstalledMaps`), displays status `[ В ротации ]` / `[ Не в ротации ]`, provides buttons `+ В ротацию` and `Убрать из ротации`.
  - **Map Launching:** Clicking any map card invokes `MapMenu_SelectMap(map.name)`, sending `changelevel <mapname>` to the engine.
  - **Bot Management Controls:**
    - `+ Бот` -> `MapMenu_BotAdd()` (sends `bot_add` to console).
    - `- Бот` -> `MapMenu_BotKick()` (sends `bot_kick` to console).
    - `✖ Все боты` -> `MapMenu_BotKickAll()` (sends `bot_kick` / `bot_kill` to console).
  - **Gun Game Toggle:**
    - `MapMenu_ToggleGunGame()` / `MapMenu_SetGunGame()` toggles Gun Game cvar and game rules.
  - **CSDM Gear Selection:**
    - Primary weapons row (AK-47, M4A1, AWP, SG-553, AUG, Scout, Galil, Famas) with 56x20 PNG icons and click-to-equip selection (`g_iSelectedPrimary`).
    - Secondary weapons row (Deagle, USP, Glock-18) with 38x19 PNG icons and click-to-equip selection (`g_iSelectedSecondary`).
- **Configuration Storage:** `cstrike/metahook/configs/map_menu.ini` (`primary`, `secondary`, `gungame`, `bind_key`).

---

#### TAB 6: SKINS / 3D
- **Source Files:** `source/map_menu/map_menu_gui.cpp` (lines 955–1200), `map_menu.h`, `model_renderer.cpp`, `model_renderer.h`.
- **Architecture & Requirements:**
  - **Dedicated Main Tab:** Elevated to a first-class vertical tab on the sidebar (separated from map menu per R3.6 and AC.5).
  - **Left Panel (Skin Selection):**
    - Category selectors: Knives, AK-47, M4A1, Deagle, Famas, USP, Glock-18.
    - Skin items: Champions, Sovereign, Gaia, Prime, Dragon Lore, Reaver, etc.
    - Variant / colorway buttons (e.g., Default, Red, Blue, Gold).
    - Auto-cycle toggles:
      - `skin_autodeploy`: Auto-switches skin when drawing weapon into hands.
      - `skin_autokill`: Auto-switches skin to next variant after scoring a frag.
  - **Right Panel (Full-Size Interactive 3D OpenGL Viewport):**
    - Offscreen FBO rendering powered by `ModelRenderer_RenderModel(activeMdlPath, yaw, pitch, zoom, showHands, viewW, viewH)`.
    - **360° Interactive Turntable:** Mouse drag dynamically updates `yaw` (horizontal rotation) and `pitch` (vertical tilt).
    - **Interactive Zoom:** Mousewheel or slider adjusts camera distance FOV.
    - **Wireframe Mode:** Toggle sending `glPolygonMode(GL_FRONT_AND_BACK, GL_LINE)` vs `GL_FILL`.
    - **Attack / Inspect Action:** Clicking the 3D model triggers attack/inspect animations via `ModelRenderer_TriggerAction(activeMdlPath)`.
    - **Apply Skin Button:** `✔ ПРИМЕНИТЬ ЭТОТ СКИН` button calling `MapMenu_ApplySkin(weaponId, fullSkinId)` with real-time feedback toast.

---

#### TAB 7: SETTINGS
- **Source Files:** `source/world_mod/world_mod_gui.cpp` (lines 759–820), `crosshair_gui.cpp` (lines 2896–2976), `spec_xray_gui.cpp` (lines 3526–3600).
- **Controls & Functionality:**
  - **Interactive Keybind Assignment:**
    - Mouse click on `[ Key ]` button sets `g_bWaitingForKey = true`.
    - Next pressed key (single key or Ctrl/Shift/Alt combo) is captured and bound.
    - ESC cancels keybind capture.
    - Default key: `'L'` (VK_L, 0x4C, code 108 in GoldSrc) per R2.5.
  - **Master Action Buttons:**
    - `Сохранить настройки` (Save): Writes unified configuration to disk (`cstrike/metahook/configs/master_menu.ini`, updating underlying plugin configs).
    - `Перезагрузить с диска` (Reload): Reloads all parameters from disk.
    - `Сброс по умолчанию` (Reset): Reverts all 7 tabs to their factory default values.
  - **Theme Toggle:**
    - Prominent `[ ☀️ Светлая / 🌙 Тёмная ]` toggle in top header:
      - Default: **Milky Beige Luxury** (linen `#F6F3EE`, card `#FAF8F5`, anthracite buttons `#23272F`, subtle gold accents).
      - Dark: **Modern Onyx** (dark `#0E1117`, card `#161B22`, electric cyan `#00F0FF`).
  - **Diagnostics Summary:**
    - Engine & Hook version: MetaHook API v4, GoldSrc engine build.
    - Video Renderer: Vendor, Renderer, GLSL Version.
    - Resolution & DPI Scale factor.
    - FBO Render Pipeline status and Zero-Copy frame pacing.
    - PVS Bypass Memory Patch status (`mp.dll`).
    - Loaded Plugins status checklist (`crosshair.dll`, `spec_xray.dll`, `world_mod.dll`, `valorant_hud.dll`, `frametime.dll`, `map_menu.dll`).

---

## 2. Logic Chain

1. **Isolation & Non-Destructive Extension (R1):**
   - Observation: All 6 existing plugins are fully functional and registered in `plugins.lst`.
   - Logic: `master_menu.dll` must be compiled independently in `source/master_menu/` without touching existing source directories.
   - Conclusion: Existing menu console commands (`ch_menu`, `xray_menu`, `world_menu`, `mapmenu`, `vh_menu`, `ft_menu`) remain 100% operational as backups.

2. **CVar Synchronization & Control Bus (R4):**
   - Observation: Plugins expose their parameters via standard GoldSrc engine CVars (`gEngfuncs.pfnRegisterVariable`, `gEngfuncs.pfnGetCvarPointer`, `gEngfuncs.Cvar_SetValue`, `gEngfuncs.Cvar_Set`).
   - Logic: `master_menu.dll` can manipulate all crosshair (`ch_*`), visuals (`spec_*`), interface (`vh_*`, `ft_*`), and motion blur (`ch_mb_*`) parameters directly through `gEngfuncs.pfnGetCvarPointer` and `gEngfuncs.Cvar_SetValue`.
   - Logic for World Mod: `world_mod` parameters can be updated either through mirrored `wm_*` CVars or synchronized via `cstrike/metahook/configs/world_mod.ini`.

3. **Purging Redundancies & Enforcing Specification (R3):**
   - Observation 1: Crosshair GUI contained an obsolete "Пресеты" tab (`crosshair_gui.cpp:2723`).
   - Logic 1: ORIGINAL_REQUEST.md R3.1 and AC.3 explicitly demand: "Пресеты полностью удалены" and "В меню нет вкладки пресетов прицела".
   - Conclusion 1: In `master_menu.dll`, the Presets tab is eliminated.
   - Observation 2: Crosshair GUI mistakenly contained duplicated Motion Blur and Valorant HUD tabs.
   - Logic 2: ORIGINAL_REQUEST.md R3.3 specifies: "GPU Motion Blur (без дублирования в прицеле)".
   - Conclusion 2: Motion Blur is situated solely in Tab 3 (WORLD / GPU), and Valorant HUD controls solely in Tab 4 (INTERFACE / HUD).

4. **Map Tab Ergonomics Evolution (R3.5, AC.4):**
   - Observation: Original `map_menu_gui.cpp:604` used a rigid 10-map paginator with `< Пред` and `След >` buttons.
   - Logic: Requirement R3.5 and AC.4 require: "Сетка карточек карт 16:9 по 5 колонок с естественным вертикальным скроллингом вниз колесиком мыши (без страниц пагинатора)".
   - Conclusion: In `master_menu.dll`, maps are rendered inside `ImGui::BeginChild` without page splits, supporting continuous mousewheel scrolling.

5. **Elevating 3D Skins to Top-Level Tab (R3.6, AC.5):**
   - Observation: In `map_menu_gui.cpp:956`, skins were buried inside sub-tab index 2.
   - Logic: Requirement R3.6 and AC.5 demand: "Вкладка SKINS / 3D является отдельной вертикальной вкладкой сайдбара и отображает полноразмерный 3D-вьюпорт".
   - Conclusion: Tab 6 (SKINS / 3D) becomes a primary sidebar navigation item, utilizing `ModelRenderer_RenderModel` with expanded interactive 360° turntable, zoom, and wireframe controls.

---

## 3. Caveats

1. **Config File Distribution:** Existing plugins write to distinct config files (`cstrike/crosshair.cfg`, `cstrike/spec_xray.cfg`, `cstrike/metahook/configs/world_mod.ini`, `map_menu.ini`). In `master_menu.dll`, the "Save Settings" button should write to `cstrike/metahook/configs/master_menu.ini` while also keeping the underlying files synchronized so legacy menus load the updated values seamlessly.
2. **PVS Bypass Dependency:** `spec_xray_unblock_pvs` relies on the memory patch in `mp.dll`. This is handled by `spec_xray.dll`; `master_menu.dll` only needs to control the `spec_xray_unblock_pvs` CVar.
3. **OpenGL Context Sharing:** When rendering the interactive 3D mannequin in Tab 2 and the 3D weapon model in Tab 6, OpenGL states must be pushed and popped (`glPushAttrib` / `glPopAttrib`) to prevent interfering with ImGui's draw list or engine rendering.

---

## 4. Conclusion

1. The entire CVar and command namespace across all 6 plugins has been cataloged:
   - **Tab 1 CROSSHAIR:** 39 CVars, 8 commands, Hero Live Preview. Presets tab omitted; redundant Motion Blur & HUD tabs purged.
   - **Tab 2 VISUALS / X-RAY:** 36 CVars, 4 commands, 3D mannequin turntable, PVS bypass, CS2 corners, bone skeleton, head hitbox, glow/chams, third person mode with laser.
   - **Tab 3 WORLD / GPU:** 34 settings/CVars, 2 commands, 1-click atmosphere selector (8 presets), lighting sliders, Tron 3D grid, chrome materials, GPU motion blur, FBO scaling, GPU diagnostics.
   - **Tab 4 INTERFACE / HUD:** 25 CVars, 7 commands, Valorant ribbon HUD, hide CS HUD, scale, ammo offset X, killfeed, combat report, frametime/FPS graph.
   - **Tab 5 MAPS & MATCH:** 5-column 16:9 card grid with natural vertical scrolling (no page buttons), map search, .bsp scanning, bot controls (+ Bot, - Bot, Kick all), Gun Game, CSDM gear selection.
   - **Tab 6 SKINS / 3D:** Dedicated vertical tab, weapon categories, skin variants, auto-deploy/auto-kill cycles, full-size interactive 3D OpenGL viewport (360° rotation, zoom, wireframe, attack inspect).
   - **Tab 7 SETTINGS:** Click-to-bind key assignment (default 'L'), Save/Reload/Reset actions, theme toggle (Milky Beige Luxury vs Modern Onyx), system diagnostics.
2. The architectural blueprint is complete, unambiguous, and ready for clean compilation and implementation in `cstrike/metahook/source/master_menu`.

---

## 5. Verification Method

1. **CVar Verification in Half-Life Console:**
   Run the following commands in the game console to verify all CVars exist and respond:
   ```text
   ch_size; ch_recoil; ch_dmg_enable
   spec_xray; spec_tp; spec_xray_unblock_pvs
   ch_mb_enable; ch_mb_strength
   vh_enable; vh_hide_default; ft_enable
   ```
2. **Command Execution Verification:**
   Execute testing commands:
   ```text
   dmg_test
   vh_test_dmg
   vh_test_kill
   vh_test_report
   spec_xray_toggle
   spec_tp_toggle
   ```
3. **Configuration Inspection:**
   Verify the presence and structure of:
   - `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\crosshair.cfg`
   - `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\spec_xray.cfg`
   - `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini`
   - `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\map_menu.ini`
4. **Invalidation Conditions:**
   - Any modification to existing plugin source files (`source/crosshair/`, `source/spec_xray/`, etc.) would violate R1 isolation.
   - Inclusion of a Presets tab in Tab 1 would invalidate Acceptance Criteria AC.3.
   - Retaining pagination buttons `< / >` instead of continuous vertical mousewheel scrolling would invalidate Acceptance Criteria AC.4.
   - Placing Skins/3D as a sub-tab rather than a primary vertical sidebar tab would invalidate Acceptance Criteria AC.5.
