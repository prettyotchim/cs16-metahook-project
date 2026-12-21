# TEST_INFRA.md: Comprehensive Opaque-Box E2E Testing Infrastructure

**Project:** Unified MetaHook Master Menu (`master_menu.dll`)  
**Target Environment:** GoldSrc Engine (Half-Life / Counter-Strike 1.6), Windows x86 32-bit  
**Framework:** MetaHook API v4 (`IPluginsV4`, `cl_exportfuncs_t`, `cl_enginefunc_t`)  
**UI Core:** Dear ImGui v1.91.8 (`imgui_impl_win32`, `imgui_impl_opengl2`)  
**Author:** teamwork_preview_test_writer (`test_writer_e2e`)  
**Specification Reference:** `ORIGINAL_REQUEST.md` & `PROJECT.md`  
**Document Version:** 1.0.0  

---

## 1. Dual Track Testing Specification

The testing architecture for `master_menu.dll` adheres to a rigorous **Dual Track Verification Model** designed specifically for in-engine C/C++ game modifications where standard unit testing frameworks (like GTest) cannot link directly against internal non-exported GoldSrc engine symbols without full engine emulation.

```
+---------------------------------------------------------------------------------------+
|                                 DUAL TRACK TESTING MODEL                              |
+-------------------------------------------+-------------------------------------------+
| TRACK A: STATIC & BINARY OPAQUE-BOX TRACK | TRACK B: DYNAMIC INTERFACE BEHAVIORAL     |
| - PE32 Headers & COFF Architecture        | - Dual-Theme Palette Invariants           |
| - Export Directory (EAT) & ABI Signatures | - Resolution & Multi-Tier DPI Calculations|
| - Symbol & String Invariant Analysis      | - Debounce State Machine & Timestamp Math |
| - External DLL Imports Verification       | - Cyrillic Unicode Range Invariants       |
| - R1 Non-Destructive File Isolation Audit | - CVar Cross-Tab Synchronization Bus      |
| - Windows Zone Security / MOTW Audit      | - Real-World End-to-End Workload Profiles |
+-------------------------------------------+-------------------------------------------+
```

### 1.1 Track A: Static & Binary Opaque-Box Track
Track A treats the compiled plugin `master_menu.dll` as a black box and inspects its machine structure:
1. **PE/COFF Structure Analysis:** Direct binary parsing of the Portable Executable DOS header (`e_magic` = `0x5A4D`), PE header (`PE\0\0`), Machine Architecture (`IMAGE_FILE_MACHINE_I386` = `0x014C`), Subsystem (`IMAGE_SUBSYSTEM_WINDOWS_GUI` = `2`), and Characteristics (`IMAGE_FILE_DLL` = `0x2000`).
2. **Export Address Table (EAT) Audit:** Traverses the PE Data Directory (Entry 0) to parse the Export Directory Table, Export Address Table, Name Pointer Table, and Ordinal Table, verifying that `CreateInterface` is explicitly exported with valid entrypoint displacement.
3. **Import Address Table (IAT) Audit:** Validates runtime dependencies against standard system libraries (`OPENGL32.dll`, `GDI32.dll`, `DWMAPI.dll`, `KERNEL32.dll`, `USER32.dll`) and ensures zero foreign runtime dependencies (such as MSVC debug runtimes or unbundled MinGW DLLs).
4. **Binary String & Signature Verification:** Verifies compiled embedded strings:
   - Framework signature: `Dear ImGui 1.91.8` (`19180`)
   - Interface contract: `IPluginsV4` and `METAHOOK_PLUGIN_API_VERSION_V4`
   - Hook symbols: `HUD_Init`, `HUD_VidInit`, `HUD_Redraw`, `HUD_Key_Event`, `IN_MouseEvent`, `CL_CreateMove`, `HUD_Reset`
   - Unlatching command: `-attack; -attack2; -forward; -back; -moveright; -moveleft`
   - Config file store: `cstrike/metahook/configs/master_menu.ini`
   - Presets Purge Verification: Verifies absence of obsolete crosshair presets (`s1mple`, `NiKo`, `ZywOo`, `ch_preset`) in the binary.
5. **R1 File Isolation Audit:** Cryptographic SHA-256 and byte-length verification of all 9 existing plugin binaries in `cstrike/metahook/plugins/` to guarantee zero corruption.
6. **Windows Security Zone (Mark-of-the-Web):** Verifies that the deployed plugin does not contain `Zone.Identifier` alternate data streams which trigger Windows Smart App Control errors (0xc0e90002).

### 1.2 Track B: Dynamic Interface Behavioral Track
Track B executes algorithmic validation of the runtime state machines, math formulas, data structures, and cross-tab synchronization logic:
1. **Multi-Tier DPI Scaling Engine:** Mathematical evaluation of scale factor derivation against screen dimensions ($H \ge 2000 \to 2.0\text{x}$, $H \ge 1500 \to 1.65\text{x}$, $H \ge 1300 \to 1.35\text{x}$, $H \ge 1000 \to 1.15\text{x}$, else $1.0\text{x}$).
2. **Theme Palette Color Space Integrity:** Evaluates color vectors across Milky Beige Luxury (warm linen `#F6F3EE`, cards `#FAF8F5`, buttons `#23272F`, sand `#E2DDD5`, gold `#C8943C`) and Modern Onyx (`#0E1117`, `#161B22`, `#00D2FF`) ensuring WCAG AAA luminance contrast ratios for text readability.
3. **Debounce State Machine:** Validates timing boundaries ($dt < 150\text{ms}$ rejected, $dt \ge 150\text{ms}$ accepted).
4. **Cyrillic Character Invariants:** Verifies UTF-8 multi-byte encoding and Unicode range completeness (`0x0400`–`0x052F`, `0x2DE0`–`0x2DFF`, `0xA640`–`0xA69F`).
5. **Cross-Tab CVar Control Bus:** Evaluates synchronization across 7 tabs, engine CVars (`ch_*`, `spec_*`, `vh_*`, `ft_*`, `ch_mb_*`, `wm_*`), and INI serialization.

---

## 2. Testing Methodology

The test suite applies four complementary formal testing methodologies:

### 2.1 Category-Partition Testing
Inputs, system states, and environments are partitioned into equivalence classes:
- **Build Environments:** Clean workspace, dirty workspace, locked files, missing compiler path.
- **Display Configurations:** 4:3 SD (640x480, 800x600), 16:9 HD (1280x720, 1920x1080), 16:9 QHD (2560x1440), 16:9 4K UHD (3840x2160), Ultra-wide 21:9.
- **Theme States:** Light (Milky Beige), Dark (Modern Onyx), Toggle In-Flight.
- **Input Channels:** Keyboard VK codes (`0x4C` = 'L', `0x1B` = Escape, etc.), Mouse clicks, Mouse wheel delta, Mouse move events.
- **CVar Value Domains:** Normal in-range, Min-bound, Max-bound, Negative out-of-range, Extreme overflow, Type mismatch string/number.

### 2.2 Boundary Value Analysis (BVA)
Tests are executed on exact boundaries of every input parameter:
- Parameter $X \in [Min, Max]$ is evaluated at: $Min - 1$, $Min$, $Min + 1$, Nominal, $Max - 1$, $Max$, $Max + 1$.
- Applied to: Crosshair size `ch_size` (0..30), gap `ch_gap` (-10..30), thickness `ch_thickness` (1..10), alpha `ch_alpha` (10..255), debounce time (149ms, 150ms, 151ms), screen height (999px, 1000px, 1299px, 1300px, 1499px, 1500px, 1999px, 2000px).

### 2.3 Pairwise Combination Testing
Interactions between independent features are sampled using orthogonal arrays ($N$-way interaction coverage, $N=2$):
- Factor 1: Active Tab (Crosshair, Visuals, World, Interface, Maps, Skins, Settings)
- Factor 2: Active Theme (Milky Beige Luxury vs Modern Onyx)
- Factor 3: Screen Resolution (720p, 1080p, 1440p, 4K)
- Factor 4: Menu State (Closed, Opening, Open, Closing)
- Factor 5: Legacy Plugins Presence (Alone vs All 6 Coexisting)

### 2.4 Workload & Operational Profile Testing
Simulates realistic, multi-step player workflows:
- Scenario 1: Clean build -> Game launch -> Plugin load -> Hotkey toggle -> Theme toggle -> Tab navigation -> CVar update -> Save -> Close.
- Scenario 2: Rapid hotkey thrashing under high frame rate (100 FPS).
- Scenario 3: Missing system font asset recovery without engine crash.
- Scenario 4: Cross-plugin CVar synchronization between `master_menu` and legacy console commands.

---

## 3. Tiered Test Architecture

The test suite is organized into 4 hierarchical verification tiers:

```
+---------------------------------------------------------------------------------------+
| TIER 4: REAL-WORLD SCENARIOS & OPERATIONAL WORKLOADS                                  |
| (Clean Build Cycle, Plugin Load Simulation, End-to-End CVar Bus Sync)                 |
+---------------------------------------------------------------------------------------+
| TIER 3: CROSS-FEATURE PAIRWISE COMBINATIONS                                           |
| (R1 Legacy Coexistence, Hotkey + Input Unlatch, Theme Swapping, 5-Col Maps, 3D Skins) |
+---------------------------------------------------------------------------------------+
| TIER 2: BOUNDARY VALUE ANALYSIS & CORNER CASES                                        |
| (Resolution Scaling Bounds, Invalid CVars, Missing Font Fallback, Debounce Timing)    |
+---------------------------------------------------------------------------------------+
| TIER 1: CORE FEATURE COVERAGE & INVARIANT AUDIT (>=5 Tests Per Feature)               |
| (PE32 Header, Exports, Hooks, Input Suppression, 7 Tabs, 34 Features Inventory)       |
+---------------------------------------------------------------------------------------+
```

---

## 4. 34-Feature Inventory & Test Matrix (Tiers 1 & 2: >= 5 Test Cases Per Feature)

Below is the exhaustive mapping of all 34 features from `PROJECT.md` and `ORIGINAL_REQUEST.md`. Each feature defines at least 5 explicit test cases across Tier 1 and Tier 2.

```
========================================================================================
FEATURE 1: R1 FULL ISOLATION & PRESERVATION
Specification: Standalone source/master_menu, build.bat, zero deletion or corruption of 9 legacy plugins.
Authoritative Source: ORIGINAL_REQUEST §R1, PROJECT §1
----------------------------------------------------------------------------------------
TC-F01-01 (Tier 1): Verify crosshair.dll exists in metahook/plugins with identical byte length.
TC-F01-02 (Tier 1): Verify spec_xray.dll, world_mod.dll, valorant_hud.dll, frametime.dll, map_menu.dll integrity.
TC-F01-03 (Tier 1): Verify borderless.dll, metadrawer.dll.disabled, metadrawer_orig.dll presence.
TC-F01-04 (Tier 1): Verify source directories for all 6 legacy plugins are 100% intact and untouched.
TC-F01-05 (Tier 2): Boundary check: Ensure build.bat does NOT execute wildcard deletions ("del plugins\*.dll").

========================================================================================
FEATURE 2: GCC 32-BIT BUILD SCRIPT
Specification: build.bat using GCC 16.2.0 compiling to master_menu_local.dll and deploying to plugins/master_menu.dll.
Authoritative Source: ORIGINAL_REQUEST §R1, PROJECT §2
----------------------------------------------------------------------------------------
TC-F02-01 (Tier 1): Verify build.bat exists in source/master_menu.
TC-F02-02 (Tier 1): Verify GCC detection checks both C:\w64devkit\w64devkit\bin\g++.exe and C:\w64devkit\bin\g++.exe.
TC-F02-03 (Tier 1): Verify compiler flags include -m32, -shared, -O2, -static-libgcc, -static-libstdc++.
TC-F02-04 (Tier 1): Verify build.bat produces master_menu_local.dll before deploying to plugins/master_menu.dll.
TC-F02-05 (Tier 2): Corner case: Verify build.bat handles file locks via Stop-Process/taskkill on hl.exe and metahook.exe.

========================================================================================
FEATURE 3: METADATA & METATHOOK SDK PLUGIN INIT
Specification: IPluginsV4 interface implementation, GCC MSVC ABI vtable displacement (DummyDestructor), CreateInterface export.
Authoritative Source: ORIGINAL_REQUEST §AC.1, PROJECT §3, IPlugins.h
----------------------------------------------------------------------------------------
TC-F03-01 (Tier 1): Verify PE Export Directory explicitly exports 'CreateInterface'.
TC-F03-02 (Tier 1): Verify CreateInterface returns non-null pointer for "IPluginsV4001" / METAHOOK_PLUGIN_API_VERSION_V4.
TC-F03-03 (Tier 1): Verify DummyDestructor() occupies vtable slot 0 matching MSVC ABI displacement.
TC-F03-04 (Tier 1): Verify binary contains EXPOSE_SINGLE_INTERFACE registration string.
TC-F03-05 (Tier 2): Corner case: Verify CreateInterface returns NULL and error code IFACE_FAILED when invalid interface requested.

========================================================================================
FEATURE 4: ENGINE EXPORT FUNCTION HOOKS
Specification: Hooks for HUD_Init, HUD_VidInit, HUD_Redraw, HUD_Key_Event, IN_MouseEvent, CL_CreateMove, HUD_Reset.
Authoritative Source: ORIGINAL_REQUEST §AC.1, PROJECT §4
----------------------------------------------------------------------------------------
TC-F04-01 (Tier 1): Verify binary imports/references HUD_Init hook entry point.
TC-F04-02 (Tier 1): Verify HUD_VidInit hook entry point handles screen reinitialization and font rebuilding.
TC-F04-03 (Tier 1): Verify HUD_Redraw calls gExportfuncs.HUD_Redraw before rendering master_menu ImGui frames.
TC-F04-04 (Tier 1): Verify HUD_Key_Event intercepts keystrokes and consumes input when menu is active.
TC-F04-05 (Tier 2): Corner case: Verify HUD_Reset automatically closes the menu on map change or round restart.

========================================================================================
FEATURE 5: MENU TOGGLE & INPUT SUPPRESSION
Specification: Hotkey 'L' default with 150ms debounce, mouse cursor release, unlatching movement commands.
Authoritative Source: ORIGINAL_REQUEST §R2.5, PROJECT §5
----------------------------------------------------------------------------------------
TC-F05-01 (Tier 1): Verify default menu toggle virtual key code is 0x4C ('L' / 108).
TC-F05-02 (Tier 1): Verify opening menu executes "-attack; -attack2; -forward; -back; -moveright; -moveleft".
TC-F05-03 (Tier 1): Verify opening menu invokes pfnSetMouseEnable(1) and ClipCursor(NULL).
TC-F05-04 (Tier 1): Verify CL_CreateMove zeroes usercmd movement to freeze character motion when menu is open.
TC-F05-05 (Tier 2): Boundary check: Verify debounce rejects rapid toggle invocations with delta < 150ms.

========================================================================================
FEATURE 6: SEGOE UI TYPOGRAPHY & CYRILLIC
Specification: High-DPI Segoe UI & Segoe UI Semibold font loader supporting Cyrillic glyphs 0x0400–0x052F.
Authoritative Source: ORIGINAL_REQUEST §R2.3, PROJECT §6
----------------------------------------------------------------------------------------
TC-F06-01 (Tier 1): Verify font loader path references "C:\\Windows\\Fonts\\segoeui.ttf".
TC-F06-02 (Tier 1): Verify font loader path references "C:\\Windows\\Fonts\\segoeuib.ttf" or "seguisb.ttf".
TC-F06-03 (Tier 1): Verify font atlas includes GetGlyphRangesCyrillic() (0x0400–0x052F).
TC-F06-04 (Tier 1): Verify font atlas includes Cyrillic Supplemental ranges (0x2DE0–0x2DFF, 0xA640–0xA69F).
TC-F06-05 (Tier 2): Corner case: Verify graceful fallback to tahoma.ttf and AddFontDefault() if segoeui.ttf is missing.

========================================================================================
FEATURE 7: MULTI-TIER DPI SCALING
Specification: Automatic UI & font scaling factor based on screen height (1.0x to 2.0x).
Authoritative Source: ORIGINAL_REQUEST §R2.3, PROJECT §7
----------------------------------------------------------------------------------------
TC-F07-01 (Tier 1): Verify scale factor is 1.0x for standard resolution 1280x720 (Height < 1000).
TC-F07-02 (Tier 1): Verify scale factor is 1.15x for Full HD 1920x1080 (Height >= 1000).
TC-F07-03 (Tier 1): Verify scale factor is 1.35x for 2K / 1440p 2560x1440 (Height >= 1300).
TC-F07-04 (Tier 1): Verify scale factor is 2.00x for 4K UHD 3840x2160 (Height >= 2000).
TC-F07-05 (Tier 2): Boundary check: Verify exact threshold boundaries at Height = 999px (1.0x), 1000px (1.15x), 1299px (1.15x), 1300px (1.35x), 1999px (1.65x), 2000px (2.0x).

========================================================================================
FEATURE 8: LUXURY CS2 MILKY BEIGE THEME
Specification: Default warm linen (#F6F3EE), milky cards (#FAF8F5), anthracite buttons (#23272F), sand borders (#E2DDD5), gold accents (#C8943C).
Authoritative Source: ORIGINAL_REQUEST §R2.1, PROJECT §8
----------------------------------------------------------------------------------------
TC-F08-01 (Tier 1): Verify ImGuiCol_WindowBg is set to Warm Linen (#F6F3EE / R=0.965, G=0.953, B=0.933).
TC-F08-02 (Tier 1): Verify ImGuiCol_ChildBg is set to Milky Card (#FAF8F5 / R=0.980, G=0.973, B=0.961).
TC-F08-03 (Tier 1): Verify ImGuiCol_Button is set to Deep Anthracite (#23272F / R=0.137, G=0.153, B=0.184).
TC-F08-04 (Tier 1): Verify ImGuiCol_Border is set to Warm Sand (#E2DDD5 / R=0.886, G=0.867, B=0.835).
TC-F08-05 (Tier 2): Corner case: Verify text contrast ratio (Anthracite text #1C1E22 against Linen #F6F3EE) exceeds WCAG AAA (>= 7:1).

========================================================================================
FEATURE 9: MODERN ONYX / CYAN DARK MODE
Specification: Header toggle [☀️ / 🌙] switching to deep onyx (#0E1117), dark cards (#161B22), electric cyan (#00D2FF).
Authoritative Source: ORIGINAL_REQUEST §R2.2, PROJECT §9
----------------------------------------------------------------------------------------
TC-F09-01 (Tier 1): Verify header toggle [☀️ Светлая / 🌙 Тёмная] switches active palette dynamically.
TC-F09-02 (Tier 1): Verify Dark WindowBg is set to Deep Onyx (#0E1117 / R=0.055, G=0.067, B=0.090).
TC-F09-03 (Tier 1): Verify Dark ChildBg is set to Acrylic Card (#161B22 / R=0.086, G=0.106, B=0.133).
TC-F09-04 (Tier 1): Verify Dark accents and checkmarks are Electric Cyan (#00D2FF / R=0.000, G=0.824, B=1.000).
TC-F09-05 (Tier 2): Corner case: Verify dark mode text contrast ratio (Off-white #F0F6FC against Onyx #0E1117) exceeds WCAG AAA (>= 12:1).

========================================================================================
FEATURE 10: SHELL LAYOUT & FIXED SIDEBAR
Specification: Fixed ~185px vertical sidebar, top horizontal pill sub-tabs, 2-3 column card grid.
Authoritative Source: ORIGINAL_REQUEST §R2.4, PROJECT §10
----------------------------------------------------------------------------------------
TC-F10-01 (Tier 1): Verify sidebar width is defined as 185.0f * scale.
TC-F10-02 (Tier 1): Verify sidebar contains all 7 primary vertical tabs with icons.
TC-F10-03 (Tier 1): Verify active tab renders with solid pill highlight.
TC-F10-04 (Tier 1): Verify main content pane houses horizontal pill sub-tabs.
TC-F10-05 (Tier 2): Boundary check: Verify card grid wraps into 2 or 3 columns cleanly across window widths (800px to 3840px).

========================================================================================
FEATURE 11: TAB 1 PRIMARY CROSSHAIR CONTROLS
Specification: Sliders and toggles for ch_size, ch_gap, ch_thickness, ch_dot, ch_color, ch_alpha, ch_outline, ch_t.
Authoritative Source: ORIGINAL_REQUEST §R3.1, PROJECT §11
----------------------------------------------------------------------------------------
TC-F11-01 (Tier 1): Verify ch_size slider maps to range 0..30 with default 6.
TC-F11-02 (Tier 1): Verify ch_gap slider maps to range -10..30 with default 4.
TC-F11-03 (Tier 1): Verify ch_thickness slider maps to range 1..10 with default 1.
TC-F11-04 (Tier 1): Verify ch_dot (0/1), ch_outline (0/1), ch_t (0/1) boolean checkboxes.
TC-F11-05 (Tier 2): Boundary check: Verify ch_alpha limits [10, 255] and handles out-of-range clamping (<10 -> 10, >255 -> 255).

========================================================================================
FEATURE 12: TAB 1 FOLLOW RECOIL CROSSHAIR
Specification: Controls for ch_recoil, style, size, gap, color, spring-mass smoothing, hide idle.
Authoritative Source: ORIGINAL_REQUEST §R3.1, PROJECT §12
----------------------------------------------------------------------------------------
TC-F12-01 (Tier 1): Verify ch_recoil master toggle enables secondary recoil punch crosshair.
TC-F12-02 (Tier 1): Verify ch_recoil_style combo selector (0=Dot, 1=Cross, 2=Circle, 3=Clone).
TC-F12-03 (Tier 1): Verify ch_recoil_smooth toggle and ch_recoil_smooth_speed slider (15..60).
TC-F12-04 (Tier 1): Verify ch_recoil_hide_idle toggle hides recoil crosshair when not shooting.
TC-F12-05 (Tier 2): Boundary check: Verify ch_recoil_color string parsing accepts "R G B" format and validates 0..255 per channel.

========================================================================================
FEATURE 13: TAB 1 FLOATING DAMAGE COUNTER
Specification: Controls for ch_dmg_* (font, size, animation, sound, color, headshot tag) and dmg_test command button.
Authoritative Source: ORIGINAL_REQUEST §R3.1, PROJECT §13
----------------------------------------------------------------------------------------
TC-F13-01 (Tier 1): Verify ch_dmg_enable checkbox toggles damage counter numbers.
TC-F13-02 (Tier 1): Verify ch_dmg_font combo supports fonts (Bahnschrift, Trebuchet, Segoe, Impact, Consolas, Arial).
TC-F13-03 (Tier 1): Verify ch_dmg_anim combo supports (0=Float, 1=Pop&Drift, 2=Fade, 3=FastRise).
TC-F13-04 (Tier 1): Verify 'dmg_test' button sends command to engine client console.
TC-F13-05 (Tier 2): Boundary check: Verify ch_dmg_size slider enforces min 6px and max 28px limits.

========================================================================================
FEATURE 14: TAB 1 LIVE HERO PREVIEW CANVAS
Specification: 1:1 right-hand crosshair preview canvas with Dark, Dust2, Sky, Grid backgrounds (No presets tab).
Authoritative Source: ORIGINAL_REQUEST §R3.1 & §AC.3, PROJECT §14
----------------------------------------------------------------------------------------
TC-F14-01 (Tier 1): Verify Hero Preview panel is positioned in right-hand column of Crosshair tab.
TC-F14-02 (Tier 1): Verify background selector offers 4 modes (Dark, Dust2 Wall, Sky, Checkerboard).
TC-F14-03 (Tier 1): Verify preview canvas dynamically redraws whenever crosshair sliders change.
TC-F14-04 (Tier 1): STRICT INTEGRITY: Verify Presets tab is 100% PURGED from Crosshair GUI.
TC-F14-05 (Tier 2): Corner case: Verify zero memory leaks or GDI handle leaks when preview canvas renders at 100 FPS.

========================================================================================
FEATURE 15: TAB 2 VISUALS ESP OVERLAYS
Specification: Overlays for spec_xray (3D boxes, CS2 corners, bone skeleton, head hitbox, HP bar, distance, snaplines).
Authoritative Source: ORIGINAL_REQUEST §R3.2, PROJECT §15
----------------------------------------------------------------------------------------
TC-F15-01 (Tier 1): Verify spec_xray master mode combo (0=Off, 1=Spec Only, 2=Always On).
TC-F15-02 (Tier 1): Verify spec_xray_box_style combo (0=3D Box, 1=CS2 Corners, 2=Full 2D, 3=Glow Corners).
TC-F15-03 (Tier 1): Verify spec_xray_skeleton toggle and spec_xray_skeleton_thick slider (0.2..4.0 px).
TC-F15-04 (Tier 1): Verify spec_xray_head hitbox selector (0=Off, 1=2D Circle, 2=3D Box).
TC-F15-05 (Tier 2): Boundary check: Verify spec_xray_fade_dist boundary: 0 (infinite/no fade) vs max 300 meters.

========================================================================================
FEATURE 16: TAB 2 PVS BYPASS & TRACER RAYS
Specification: CVar spec_xray_unblock_pvs, weapon tracer rays with distinct human pink indicator.
Authoritative Source: ORIGINAL_REQUEST §R3.2, PROJECT §16
----------------------------------------------------------------------------------------
TC-F16-01 (Tier 1): Verify spec_xray_unblock_pvs checkbox binds to PVS occlusion bypass CVar.
TC-F16-02 (Tier 1): Verify spec_xray_rays enemy weapon tracer rays toggle.
TC-F16-03 (Tier 1): Verify spec_xray_team_rays teammate tracer rays toggle.
TC-F16-04 (Tier 1): Verify spec_xray_rays_human_pink toggle renders distinctive vibrant pink rays for human players.
TC-F16-05 (Tier 2): Corner case: Verify PVS bypass toggle state persists across map changes without game crash.

========================================================================================
FEATURE 17: TAB 2 GLOW / CHAMS & THIRD-PERSON
Specification: Player glow styles (Full, Silhouette, Wireframe), 3rd-person camera (spec_tp_*) with shoulder swap & laser.
Authoritative Source: ORIGINAL_REQUEST §R3.2, PROJECT §17
----------------------------------------------------------------------------------------
TC-F17-01 (Tier 1): Verify spec_xray_glow toggle and style selector (Full Glow, Chams Silhouette, Wireframe).
TC-F17-02 (Tier 1): Verify spec_tp third-person camera master toggle.
TC-F17-03 (Tier 1): Verify spec_tp_dist (20..200), spec_tp_right (-40..40), and spec_tp_up (-20..40) sliders.
TC-F17-04 (Tier 1): Verify spec_tp_laser checkbox and laser color picker.
TC-F17-05 (Tier 2): Boundary check: Verify spec_tp_shoulder swap (0=Right, 1=Left) updates camera matrix without view snapping.

========================================================================================
FEATURE 18: TAB 2 INTERACTIVE 3D MANNEQUIN
Specification: Real-time 3D GoldSrc player model turntable with yaw rotation, zoom, and live ESP projection.
Authoritative Source: ORIGINAL_REQUEST §R3.2, PROJECT §18
----------------------------------------------------------------------------------------
TC-F18-01 (Tier 1): Verify 3D mannequin canvas renders GoldSrc player model (terror.mdl / urban.mdl).
TC-F18-02 (Tier 1): Verify mouse drag across canvas updates model yaw angle smoothly 0..360°.
TC-F18-03 (Tier 1): Verify mouse wheel adjusts camera distance/zoom between 70 and 190 units.
TC-F18-04 (Tier 1): Verify live ESP overlays (boxes, skeleton, head hitbox) project onto the rotating model.
TC-F18-05 (Tier 2): Corner case: Verify model parser handles missing model files gracefully without crashing ImGui loop.

========================================================================================
FEATURE 19: TAB 3 1-CLICK ATMOSPHERE SELECTOR
Specification: 8 presets (CS2 Clean, Night, Sunset, Noir, Asphalt, Cyberpunk, Synthwave, Custom).
Authoritative Source: ORIGINAL_REQUEST §R3.3, PROJECT §19
----------------------------------------------------------------------------------------
TC-F19-01 (Tier 1): Verify 1-click atmosphere selector offers all 8 presets.
TC-F19-02 (Tier 1): Verify selecting 'CS2 Clean' sets saturation=1.1, contrast=1.05, brightness=1.0, temperature=0.05.
TC-F19-03 (Tier 1): Verify selecting 'Night' enables wm_night_enable with darkness=0.65.
TC-F19-04 (Tier 1): Verify selecting 'Sunset' enables wm_sunset_enable with warmth=0.75.
TC-F19-05 (Tier 2): Corner case: Verify selecting any preset updates sliders immediately and switches mode from 'Custom'.

========================================================================================
FEATURE 20: TAB 3 LIGHTING & SHADING CONTROLS
Specification: Sliders for saturation, contrast, brightness, temperature, tint, night darkness, sunset warmth.
Authoritative Source: ORIGINAL_REQUEST §R3.3, PROJECT §20
----------------------------------------------------------------------------------------
TC-F20-01 (Tier 1): Verify wm_saturation slider ranges from 0.0 (monochrome) to 3.0 (vibrant).
TC-F20-02 (Tier 1): Verify wm_contrast slider ranges from 0.5 to 2.0.
TC-F20-03 (Tier 1): Verify wm_brightness slider ranges from 0.5 to 2.0.
TC-F20-04 (Tier 1): Verify wm_temperature slider ranges from -1.0 (cool blue) to +1.0 (warm amber).
TC-F20-05 (Tier 2): Boundary check: Verify zero-point boundaries (saturation=0.0, temperature=0.0) produce exact identity matrix.

========================================================================================
FEATURE 21: TAB 3 TRON NEON GRID & CHROME MATERIALS
Specification: Procedural 3D Tron neon grid and metallic chrome shader with 6 material styles.
Authoritative Source: ORIGINAL_REQUEST §R3.3, PROJECT §21
----------------------------------------------------------------------------------------
TC-F21-01 (Tier 1): Verify wm_neon_grid_enable toggle and spacing slider (16..256 units).
TC-F21-02 (Tier 1): Verify wm_neon_grid_color RGBA color picker.
TC-F21-03 (Tier 1): Verify wm_props_chrome_enable toggle and chrome scope checkboxes (props, viewmodel, weapons, players).
TC-F21-04 (Tier 1): Verify chrome style combo supports 6 styles (Silver, Gold, Bronze, Blue, Mercury, Emerald).
TC-F21-05 (Tier 2): Boundary check: Verify wm_chrome_reflectivity clamp [0.0, 1.0] and fresnel exponent [1.0, 5.0].

========================================================================================
FEATURE 22: TAB 3 ZERO-COPY GPU MOTION BLUR
Specification: GLSL camera velocity motion blur ch_mb_* (relocated here exclusively, no duplicate in crosshair).
Authoritative Source: ORIGINAL_REQUEST §R3.3, PROJECT §22
----------------------------------------------------------------------------------------
TC-F22-01 (Tier 1): Verify ch_mb_enable master switch for GLSL camera velocity motion blur.
TC-F22-02 (Tier 1): Verify ch_mb_strength slider (10..250%) and ch_mb_center_focus slider (0..100%).
TC-F22-03 (Tier 1): Verify ch_mb_deadzone slider (0..60 deg/s) for aim micro-adjustments.
TC-F22-04 (Tier 1): Verify ch_mb_samples slider (6..16) and ch_mb_half_res performance toggle.
TC-F22-05 (Tier 2): STRICT INTEGRITY: Verify Motion Blur controls do NOT exist in Crosshair tab (purged per R3.3).

========================================================================================
FEATURE 23: TAB 3 FBO SCALING & GPU DIAGNOSTICS
Specification: FBO render target resolution scaling (100%, 1080p, 50%, 720p) and GPU hardware diagnostics.
Authoritative Source: ORIGINAL_REQUEST §R3.3, PROJECT §23
----------------------------------------------------------------------------------------
TC-F23-01 (Tier 1): Verify wm_render_scale combo offers 4 modes (Native 100%, Balanced 1080p, Perf 50%, Ultra 720p).
TC-F23-02 (Tier 1): Verify wm_fast_sharpen toggle for high DPI upscaling.
TC-F23-03 (Tier 1): Verify GPU Diagnostics displays GLSL version string.
TC-F23-04 (Tier 1): Verify GPU Diagnostics displays active OpenGL renderer name and viewport resolution.
TC-F23-05 (Tier 2): Corner case: Verify switching FBO render scale preserves depth buffer and UI sharpness.

========================================================================================
FEATURE 24: TAB 4 VALORANT RIBBON HUD CONTROLS
Specification: vh_enable, hide CS 1.6 HUD, scale, ammo block X-offset, candy pink/cyan colors, minimap.
Authoritative Source: ORIGINAL_REQUEST §R3.4, PROJECT §24
----------------------------------------------------------------------------------------
TC-F24-01 (Tier 1): Verify vh_enable master toggle for Valorant Ribbon HUD.
TC-F24-02 (Tier 1): Verify vh_hide_default checkbox hides CS 1.6 health, armor, ammo, and money display.
TC-F24-03 (Tier 1): Verify vh_scale slider (0.5..2.0) scales ribbon HUD elements proportionally.
TC-F24-04 (Tier 1): Verify vh_ammo_offset_x slider allows shifting ammo block horizontally (-400..400 px).
TC-F24-05 (Tier 2): Boundary check: Verify vh_ammo_offset_x boundaries at -400px and +400px clamp without screen clipping.

========================================================================================
FEATURE 25: TAB 4 KILLFEED & COMBAT REPORT
Specification: Stylized killfeed with Steam avatars & multikill streaks; post-death Combat Report summary card.
Authoritative Source: ORIGINAL_REQUEST §R3.4, PROJECT §25
----------------------------------------------------------------------------------------
TC-F25-01 (Tier 1): Verify vh_killfeed toggle, vh_killfeed_avatars toggle, and vh_killfeed_streaks toggle.
TC-F25-02 (Tier 1): Verify vh_combatreport toggle displays post-death summary card.
TC-F25-03 (Tier 1): Verify 'vh_test_kill' button generates sample killfeed event in game.
TC-F25-04 (Tier 1): Verify 'vh_test_report' button renders sample Combat Report card.
TC-F25-05 (Tier 2): Boundary check: Verify vh_killfeed_max line clamp (2..8 lines) and linger duration (2..10s).

========================================================================================
FEATURE 26: TAB 4 FRAMETIME / FPS GRAPH
Specification: Real-time FPS/ms graph (ft_*), dimensions, margins, target guide lines, adaptive colors.
Authoritative Source: ORIGINAL_REQUEST §R3.4, PROJECT §26
----------------------------------------------------------------------------------------
TC-F26-01 (Tier 1): Verify ft_enable master toggle for real-time frametime/FPS graph.
TC-F26-02 (Tier 1): Verify ft_mode combo (0=FPS Graph, 1=Frametime in ms).
TC-F26-03 (Tier 1): Verify ft_width (150..600px) and ft_height (40..200px) sliders.
TC-F26-04 (Tier 1): Verify ft_show_target_lines toggle displays horizontal guidelines for 60, 100, 144, 240 FPS.
TC-F26-05 (Tier 2): Boundary check: Verify ft_bg_alpha opacity range [0, 255] and minimum size clamp [150x40].

========================================================================================
FEATURE 27: TAB 5 5-COLUMN 16:9 MAPS GRID
Specification: 5-column map card deck with 16:9 thumbnails and natural vertical mousewheel scrolling (no pagination buttons).
Authoritative Source: ORIGINAL_REQUEST §R3.5 & §AC.4, PROJECT §27
----------------------------------------------------------------------------------------
TC-F27-01 (Tier 1): Verify map cards are arranged in exactly 5 columns across the workspace.
TC-F27-02 (Tier 1): Verify map card thumbnail aspect ratio is calculated as cardWidth * (9.0f / 16.0f).
TC-F27-03 (Tier 1): Verify maps area is enclosed in a scrollable child window with natural vertical wheel scroll.
TC-F27-04 (Tier 1): STRICT INTEGRITY: Verify pagination buttons ('<<', '>>', 'Page X of Y') are 100% ELIMINATED.
TC-F27-05 (Tier 2): Corner case: Verify rendering with 50+ installed maps scrolls smoothly without stutter or FPS drops.

========================================================================================
FEATURE 28: TAB 5 MAP SEARCH & INSTALLED SCANNER
Specification: Search filter, .bsp scanning, rotation toggle, instant map launch via changelevel.
Authoritative Source: ORIGINAL_REQUEST §R3.5, PROJECT §28
----------------------------------------------------------------------------------------
TC-F28-01 (Tier 1): Verify real-time map search text box filters cards dynamically.
TC-F28-02 (Tier 1): Verify scanner detects installed .bsp files in cstrike/maps directory.
TC-F28-03 (Tier 1): Verify card badge displays '[ В ротации ]' or '[ Не в ротации ]'.
TC-F28-04 (Tier 1): Verify clicking map card invokes 'changelevel <mapname>' command.
TC-F28-05 (Tier 2): Corner case: Verify search filter accepts Russian Cyrillic input without encoding corruption.

========================================================================================
FEATURE 29: TAB 5 BOT CONTROLS & CSDM GEAR
Specification: Quick bot buttons (+ Bot, - Bot, Kick all), Gun Game switch, CSDM primary/secondary weapon loadout.
Authoritative Source: ORIGINAL_REQUEST §R3.5, PROJECT §29
----------------------------------------------------------------------------------------
TC-F29-01 (Tier 1): Verify '+ Бот' button dispatches 'bot_add' console command.
TC-F29-02 (Tier 1): Verify '- Бот' button dispatches 'bot_kick' console command.
TC-F29-03 (Tier 1): Verify '✖ Все боты' button dispatches 'bot_kick' / 'bot_kill' console command.
TC-F29-04 (Tier 1): Verify Gun Game mode switch toggles Gun Game CVars.
TC-F29-05 (Tier 2): Corner case: Verify CSDM primary (AK, M4, AWP, etc.) and secondary (Deagle, USP, Glock) gear selection persists.

========================================================================================
FEATURE 30: TAB 6 DEDICATED 3D SKINS MAIN TAB
Specification: First-class vertical sidebar tab with weapon selector categories, skin variants, auto-deploy/kill cycles.
Authoritative Source: ORIGINAL_REQUEST §R3.6 & §AC.5, PROJECT §30
----------------------------------------------------------------------------------------
TC-F30-01 (Tier 1): STRICT INTEGRITY: Verify SKINS / 3D is a dedicated top-level vertical tab on the sidebar.
TC-F30-02 (Tier 1): Verify weapon category selector (Knives, AK-47, M4A1, Deagle, Famas, USP, Glock).
TC-F30-03 (Tier 1): Verify skin items list displays available skin variants.
TC-F30-04 (Tier 1): Verify skin_autodeploy and skin_autokill cycle toggles.
TC-F30-05 (Tier 2): Corner case: Verify applying skin dispatches weapon skin update without reloading game models.

========================================================================================
FEATURE 31: TAB 6 FULL 3D INTERACTIVE VIEWPORT
Specification: Full-size OpenGL 3D weapon inspection viewport with 360° drag rotation, zoom, wireframe mode, and attack inspect.
Authoritative Source: ORIGINAL_REQUEST §R3.6, PROJECT §31
----------------------------------------------------------------------------------------
TC-F31-01 (Tier 1): Verify full-size OpenGL 3D viewport occupies right-hand area of Skins tab.
TC-F31-02 (Tier 1): Verify mouse drag across viewport rotates weapon model 360° (yaw and pitch).
TC-F31-03 (Tier 1): Verify mouse wheel or zoom slider adjusts camera zoom distance.
TC-F31-04 (Tier 1): Verify wireframe checkbox toggles glPolygonMode(GL_FRONT_AND_BACK, GL_LINE).
TC-F31-05 (Tier 2): Corner case: Verify clicking weapon model triggers inspect/attack animation sequence cleanly.

========================================================================================
FEATURE 32: TAB 7 SETTINGS & KEYBIND REBIND
Specification: Interactive click-to-bind for hotkey (default 'L'), Save Settings, Reload, Reset Defaults.
Authoritative Source: ORIGINAL_REQUEST §R3.7, PROJECT §32
----------------------------------------------------------------------------------------
TC-F32-01 (Tier 1): Verify click-to-bind captures next pressed keyboard key or mouse button.
TC-F32-02 (Tier 1): Verify Escape key cancels keybind capture without altering existing bind.
TC-F32-03 (Tier 1): Verify 'Сохранить настройки' writes all parameters to cstrike/metahook/configs/master_menu.ini.
TC-F32-04 (Tier 1): Verify 'Перезагрузить с диска' reloads stored settings from master_menu.ini.
TC-F32-05 (Tier 2): Boundary check: Verify 'Сброс по умолчанию' resets all 7 tabs to initial defaults including hotkey 'L'.

========================================================================================
FEATURE 33: TAB 7 SYSTEM DIAGNOSTICS
Specification: MetaHook API v4, GoldSrc engine build, GPU renderer/GLSL version, loaded plugins checklist.
Authoritative Source: ORIGINAL_REQUEST §R3.7, PROJECT §33
----------------------------------------------------------------------------------------
TC-F33-01 (Tier 1): Verify MetaHook API version is reported as v4.
TC-F33-02 (Tier 1): Verify GoldSrc engine build number and renderer vendor strings are displayed.
TC-F33-03 (Tier 1): Verify screen resolution and current DPI scale factor are reported.
TC-F33-04 (Tier 1): Verify loaded plugins checklist inspects presence of crosshair, spec_xray, world_mod, etc.
TC-F33-05 (Tier 2): Corner case: Verify diagnostics display updates dynamically if window resolution changes.

========================================================================================
FEATURE 34: E2E TESTING & COVERAGE HARDENING
Specification: Full 5-tier verification suite, regression prevention, zero-tolerance forensic integrity audit.
Authoritative Source: ORIGINAL_REQUEST §Acceptance Criteria, PROJECT §34
----------------------------------------------------------------------------------------
TC-F34-01 (Tier 1): Verify automated test runner test_master_menu.ps1 executes end-to-end.
TC-F34-02 (Tier 1): Verify all 34 features map to verifiable opaque-box test assertions.
TC-F34-03 (Tier 1): Verify zero regression against legacy plugin binary checksums.
TC-F34-04 (Tier 1): Verify TEST_READY.md report is generated with comprehensive pass/fail statistics.
TC-F34-05 (Tier 2): Corner case: Verify test harness handles missing build artifacts gracefully with clear diagnostics.
========================================================================================
```

---

## 5. Tier 3: Pairwise Combination Matrix

Combinations of critical orthogonal factors are tested to prevent unexpected cross-feature interference:

| Run # | Theme | Screen Resolution | Active Tab | Input State | Legacy Plugins Loaded | Expected Invariant |
|---|---|---|---|---|---|---|
| **P-01** | Milky Beige | 1280x720 (1.00x) | [+] CROSSHAIR | Menu Open (Mouse Released) | All 6 Legacy Active | Linen #F6F3EE, no presets tab, mouse freed, character frozen |
| **P-02** | Milky Beige | 1920x1080 (1.15x)| [X] VISUALS | Menu Open (Mouse Released) | All 6 Legacy Active | 1.15x scale, 3D mannequin turntable responsive, X-Ray CVars sync |
| **P-03** | Milky Beige | 2560x1440 (1.35x)| [W] WORLD / GPU | Menu Closed (Game Controls) | All 6 Legacy Active | Motion blur in Tab 3 only, camera unblocked, weapon fires |
| **P-04** | Milky Beige | 3840x2160 (2.00x)| [H] INTERFACE | Menu Open (Mouse Released) | All 6 Legacy Active | 2.0x scale, Valorant HUD ammo offset clamps, killfeed test works |
| **P-05** | Modern Onyx | 1280x720 (1.00x) | [M] MAPS & MATCH | Menu Open (Mouse Released) | All 6 Legacy Active | Onyx #0E1117, 5 columns 16:9 cards, wheel scroll, NO page buttons |
| **P-06** | Modern Onyx | 1920x1080 (1.15x)| [K] SKINS / 3D | Menu Open (Mouse Released) | All 6 Legacy Active | Dedicated vertical sidebar tab, 3D OpenGL viewport renders |
| **P-07** | Modern Onyx | 2560x1440 (1.35x)| [S] SETTINGS | Keybind Waiting State | All 6 Legacy Active | Waiting for key, Escape cancels, Save writes master_menu.ini |
| **P-08** | Modern Onyx | 3840x2160 (2.00x)| [+] CROSSHAIR | Rapid Hotkey Spam | All 6 Legacy Active | 150ms debounce prevents oscillation, Live Hero Preview updates |
| **P-09** | Milky Beige | 1920x1080 (1.15x)| [M] MAPS & MATCH | Search Filter Active | Standalone master_menu | Russian Cyrillic map search filters cards, no pagination buttons |
| **P-10** | Modern Onyx | 2560x1440 (1.35x)| [K] SKINS / 3D | Wireframe Mode Enabled | Standalone master_menu | GL_LINE wireframe toggles, 360° mouse drag turntable operates |

---

## 6. Tier 4: Real-World Scenarios & Workload Profiles

Operational test scenarios validating full system workflows:

### Scenario 4.1: Clean Build and Deployment Cycle
1. Kill any active `hl.exe` or `metahook.exe` processes.
2. Cleanly delete temporary build objects (`master_menu_local.dll`).
3. Run `build.bat` using GCC 16.2.0.
4. Verify compiler returns exit code 0 with 0 compilation errors.
5. Verify `master_menu_local.dll` is produced with valid PE32 headers.
6. Verify PowerShell `Unblock-File` strips Zone.Identifier alternate streams.
7. Verify copy to `plugins/master_menu.dll` completes successfully.

### Scenario 4.2: Full Plugin Load & ABI Simulation
1. Parse `plugins.lst` and verify `master_menu.dll` can coexist alongside `crosshair.dll`, `spec_xray.dll`, `frametime.dll`, `valorant_hud.dll`, `map_menu.dll`, `world_mod.dll`.
2. Inspect PE export table of `master_menu.dll` to confirm `CreateInterface` export.
3. Validate GCC Itanium / MSVC ABI compatibility: verify vtable entry 0 is a non-destructor dummy slot matching MSVC 1-slot displacement.
4. Validate that all required OpenGL and Win32 functions are resolved via standard system DLLs.

### Scenario 4.3: End-to-End CVar Data Bus Synchronization
1. Simulate changing crosshair size `ch_size` from 6 to 14 in UI.
2. Verify CVar bus updates `ch_size` in engine memory.
3. Trigger "Save Settings" and verify `cstrike/metahook/configs/master_menu.ini` updates.
4. Verify underlying plugin configs receive the updated value, ensuring full bidirectional synchronization.

### Scenario 4.4: Debounce & Rapid Input Recovery Stress Test
1. Simulate 10 consecutive hotkey presses with 50ms intervals.
2. Verify that presses occurring within < 150ms of previous toggle are debounced and dropped.
3. Verify menu state does not oscillate or desynchronize mouse capture.

### Scenario 4.5: Missing Font Graceful Recovery
1. Simulate environment where `C:\Windows\Fonts\segoeui.ttf` is unavailable.
2. Verify font loader detects null return and tries `C:\Windows\Fonts\tahoma.ttf`.
3. Verify if tahoma is missing, font loader falls back to `io.Fonts->AddFontDefault()` without crash.

---

## 7. Execution Harness Architecture (`test_master_menu.ps1`)

The automated test harness `test_master_menu.ps1` implements:
- Standalone execution via Windows PowerShell 5.1 / PowerShell 7.
- Colorized ANSI / console output with structured section headers.
- Accurate PE32 binary parser inspecting bytes via `[System.IO.File]::ReadAllBytes()`.
- Export Address Table traversal extracting named exports.
- Cryptographic SHA-256 computation via `[System.Security.Cryptography.SHA256]`.
- Exit code: 0 for 100% pass, 1 for any test failure.
- Output artifacts: Real-time console log and markdown results written to `TEST_READY.md`.
