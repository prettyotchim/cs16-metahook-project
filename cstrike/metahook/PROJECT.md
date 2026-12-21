# Project: Unified MetaHook master_menu.dll

## Architecture
- **Target Platform**: GoldSrc engine (Half-Life / Counter-Strike 1.6), Windows x86 32-bit.
- **Loader / Hooking API**: MetaHook API v4 (`IPluginsV4`, `cl_exportfuncs_t`, `cl_enginefunc_t`).
- **UI Framework**: Dear ImGui v1.91.8 with `imgui_impl_win32.cpp` and `imgui_impl_opengl2.cpp` (isolated `ImGuiContext*`).
- **Toolchain**: GCC 16.2.0 (i686-w64-mingw32) at `C:\w64devkit\w64devkit\bin\g++.exe` with `-shared -m32 -O2 -static-libgcc -static-libstdc++`.
- **Data Bus Architecture**: Direct manipulation of engine CVars (`ch_*`, `spec_*`, `vh_*`, `ft_*`, `ch_mb_*`, `wm_*`) and console commands (`changelevel`, `bot_add`, `bot_kick`, `dmg_test`, `vh_test_*`, `spec_tp_toggle`). Config storage in `cstrike/metahook/configs/master_menu.ini`.
- **R1 Isolation**: Existing plugins (`crosshair.dll`, `spec_xray.dll`, `world_mod.dll`, `valorant_hud.dll`, `frametime.dll`, `map_menu.dll`) and their source codes remain 100% untouched and functional.

## Feature Inventory
| # | Feature | Description | Milestone | Source |
|---|---------|-------------|-----------|--------|
| 1 | R1 Full Isolation & Preservation | Standalone `source/master_menu` and `build.bat`, existing plugins untouched | M1 | ORIGINAL_REQUEST §R1 |
| 2 | GCC 32-bit Build Script | Automated `build.bat` using GCC 16.2.0 compiling to `master_menu_local.dll` and deploying to `plugins/master_menu.dll` | M1 | ORIGINAL_REQUEST §R1 |
| 3 | MetaHook SDK Plugin Init | `IPluginsV4` interface implementation, ABI wrapper, `CreateInterface` export | M1 | ORIGINAL_REQUEST §AC.1 |
| 4 | Engine Export Function Hooks | Hooks for `HUD_Init`, `HUD_VidInit`, `HUD_Redraw`, `HUD_Key_Event`, `IN_MouseEvent`, `CL_CreateMove` | M1 | ORIGINAL_REQUEST §AC.1 |
| 5 | Menu Toggle & Input Suppression | Hotkey 'L' default with 150ms debounce, mouse cursor release, unlatching movement commands | M1 | ORIGINAL_REQUEST §R2.5 |
| 6 | Segoe UI Typography & Cyrillic | High-DPI Segoe UI & Segoe UI Semibold font loader supporting Cyrillic glyphs `0x0400`–`0x052F` | M2 | ORIGINAL_REQUEST §R2.3 |
| 7 | Multi-Tier DPI Scaling | Automatic UI & font scaling factor based on screen height (1.0x to 2.0x) | M2 | ORIGINAL_REQUEST §R2.3 |
| 8 | Luxury CS2 Milky Beige Theme | Default warm linen (#F6F3EE), milky cards (#FAF8F5), anthracite buttons (#23272F), warm sand borders (#E2DDD5), gold accents (#C8943C) | M2 | ORIGINAL_REQUEST §R2.1 |
| 9 | Modern Onyx / Cyan Dark Mode | Header toggle [☀️ / 🌙] switching to deep onyx (#0E1117), dark cards (#161B22), electric cyan (#00D2FF) | M2 | ORIGINAL_REQUEST §R2.2 |
| 10 | Shell Layout & Fixed Sidebar | Fixed ~185px vertical sidebar, top horizontal pill sub-tabs, 2-3 column card grid | M2 | ORIGINAL_REQUEST §R2.4 |
| 11 | Tab 1: Primary Crosshair Controls | Sliders and toggles for `ch_size`, `ch_gap`, `ch_thickness`, `ch_dot`, `ch_color`, `ch_alpha`, `ch_outline`, `ch_t` | M3A | ORIGINAL_REQUEST §R3.1 |
| 12 | Tab 1: Follow Recoil Crosshair | Controls for `ch_recoil`, style, size, gap, color, spring-mass smoothing, hide idle | M3A | ORIGINAL_REQUEST §R3.1 |
| 13 | Tab 1: Floating Damage Counter | Controls for `ch_dmg_*` (font, size, animation, sound, color, headshot tag) and `dmg_test` command button | M3A | ORIGINAL_REQUEST §R3.1 |
| 14 | Tab 1: Live Hero Preview Canvas | 1:1 right-hand crosshair preview canvas with Dark, Dust2, Sky, Grid backgrounds (No presets tab) | M3A | ORIGINAL_REQUEST §R3.1 |
| 15 | Tab 2: Visuals ESP Overlays | Overlays for `spec_xray` (3D boxes, CS2 corners, bone skeleton, head hitbox, HP bar, distance, snaplines) | M3A | ORIGINAL_REQUEST §R3.2 |
| 16 | Tab 2: PVS Bypass & Tracer Rays | CVar `spec_xray_unblock_pvs`, weapon tracer rays with distinct human pink indicator | M3A | ORIGINAL_REQUEST §R3.2 |
| 17 | Tab 2: Glow / Chams & Third-Person | Player glow styles (Full, Silhouette, Wireframe), 3rd-person camera (`spec_tp_*`) with shoulder swap & laser | M3A | ORIGINAL_REQUEST §R3.2 |
| 18 | Tab 2: Interactive 3D Mannequin | Real-time 3D GoldSrc player model turntable with yaw rotation, zoom, and live ESP projection | M3A | ORIGINAL_REQUEST §R3.2 |
| 19 | Tab 3: 1-Click Atmosphere Selector | 8 presets (CS2 Clean, Night, Sunset, Noir, Asphalt, Cyberpunk, Synthwave, Custom) | M3A | ORIGINAL_REQUEST §R3.3 |
| 20 | Tab 3: Lighting & Shading Controls | Sliders for saturation, contrast, brightness, temperature, tint, night darkness, sunset warmth | M3A | ORIGINAL_REQUEST §R3.3 |
| 21 | Tab 3: Tron Neon Grid & Chrome Materials| Procedural 3D Tron neon grid and metallic chrome shader with 6 material styles | M3A | ORIGINAL_REQUEST §R3.3 |
| 22 | Tab 3: Zero-Copy GPU Motion Blur | GLSL camera velocity motion blur `ch_mb_*` (relocated here exclusively, no duplicate in crosshair) | M3A | ORIGINAL_REQUEST §R3.3 |
| 23 | Tab 3: FBO Scaling & GPU Diagnostics | FBO render target resolution scaling (100%, 1080p, 50%, 720p) and GPU hardware diagnostics | M3A | ORIGINAL_REQUEST §R3.3 |
| 24 | Tab 4: Valorant Ribbon HUD Controls | `vh_enable`, hide CS 1.6 HUD, scale, ammo block X-offset, candy pink/cyan colors, minimap | M3B | ORIGINAL_REQUEST §R3.4 |
| 25 | Tab 4: Killfeed & Combat Report | Stylized killfeed with Steam avatars & multikill streaks; post-death Combat Report summary card | M3B | ORIGINAL_REQUEST §R3.4 |
| 26 | Tab 4: Frametime / FPS Graph | Real-time FPS/ms graph (`ft_*`), dimensions, margins, target guide lines, adaptive colors | M3B | ORIGINAL_REQUEST §R3.4 |
| 27 | Tab 5: 5-Column 16:9 Maps Grid | 5-column map card deck with 16:9 thumbnails and natural vertical mousewheel scrolling (no pagination buttons) | M3B | ORIGINAL_REQUEST §R3.5 |
| 28 | Tab 5: Map Search & Installed Scanner | Search filter, .bsp scanning, rotation toggle, instant map launch via `changelevel` | M3B | ORIGINAL_REQUEST §R3.5 |
| 29 | Tab 5: Bot Controls & CSDM Gear | Quick bot buttons (+ Bot, - Bot, Kick all), Gun Game switch, CSDM primary/secondary weapon loadout | M3B | ORIGINAL_REQUEST §R3.5 |
| 30 | Tab 6: Dedicated 3D Skins Main Tab | First-class vertical sidebar tab with weapon selector categories, skin variants, auto-deploy/kill cycles | M3B | ORIGINAL_REQUEST §R3.6 |
| 31 | Tab 6: Full 3D Interactive Viewport | Full-size OpenGL 3D weapon inspection viewport with 360° drag rotation, zoom, wireframe mode, and attack inspect | M3B | ORIGINAL_REQUEST §R3.6 |
| 32 | Tab 7: Settings & Keybind Rebind | Interactive click-to-bind for hotkey (default 'L'), Save Settings, Reload, Reset Defaults | M3B | ORIGINAL_REQUEST §R3.7 |
| 33 | Tab 7: System Diagnostics | MetaHook API v4, GoldSrc engine build, GPU renderer/GLSL version, loaded plugins checklist | M3B | ORIGINAL_REQUEST §R3.7 |
| 34 | E2E Testing & Coverage Hardening | Full 5-tier verification suite, regression prevention, zero-tolerance forensic integrity audit | M4 | ORIGINAL_REQUEST §Acceptance Criteria |

## Milestones
| # | Name | Scope | Dependencies | Status |
|---|------|-------|-------------|--------|
| 1 | Core Build Infrastructure & MetaHook Skeleton | `source/master_menu` setup, `build.bat`, `IPluginsV4`, engine export hooks, toggle key 'L', input suppression, DLL compile & deploy | none | IN_PROGRESS |
| 2 | CS2 Luxury Theme, Typography & Shell Layout | Segoe UI + Cyrillic + DPI scaling, Milky Beige default & Dark Onyx themes, header toggle, 185px sidebar, pill tabs, card grid | M1 | PLANNED |
| 3A | Tab Consolidation: Crosshair, Visuals, World | Tabs 1, 2, 3 implementation with Live Hero Preview, 3D mannequin, 1-click atmospheres, Tron, Chrome, GPU Motion Blur | M2 | PLANNED |
| 3B | Tab Consolidation: Interface, Maps, Skins, Settings| Tabs 4, 5, 6, 7 implementation with Valorant HUD, 5-col vertical scroll maps, dedicated 3D skins viewport, settings & hotkey rebind | M3A | PLANNED |
| 4 | E2E Testing Track & Final Verification | Full opaque-box E2E test suite (Tiers 1-4), Tier 5 adversarial hardening, forensic integrity audit, final sign-off | M3B | PLANNED |

## Interface Contracts
### MetaHook Loader ↔ master_menu.dll
- **Export**: `IBaseInterface *CreateInterface(const char *pName, int *pReturnCode)`
- **Interface**: `IPluginsV4` with GCC MSVC-compatible vtable displacement (`DummyDestructor()`)
- **Engine Exports Hook**: `void LoadClient(cl_exportfuncs_t *pExportFuncs)`
- **Callbacks**: `HUD_Init`, `HUD_VidInit`, `HUD_Redraw`, `HUD_Key_Event`, `IN_MouseEvent`, `HUD_CL_CreateMove`, `HUD_Reset`

### master_menu.dll ↔ Engine CVars & Commands Data Bus
- **CVar Resolution**: `cvar_t *pCvar = gEngfuncs.pfnGetCvarPointer("ch_size");`
- **CVar Value Update**: `gEngfuncs.Cvar_SetValue(name, value);` or `gEngfuncs.Cvar_Set(name, string_val);`
- **Command Dispatch**: `gEngfuncs.pfnClientCmd(cmd_string);`

### UI Shell ↔ Theme Engine
- **Header Toggle**: `MasterTheme_SetDark(bool bDark);`
- **Theme Palette Application**: `MasterTheme_Apply(ImGuiStyle *style, bool bDark, float scale);`

### Maps & Skins ↔ 3D Model Renderer
- **Model Renderer Entry**: `ModelRenderer_RenderModel(const char *szModelPath, float yaw, float pitch, float zoom, bool wireframe, int width, int height);`
- **Animation Trigger**: `ModelRenderer_TriggerAction(const char *szModelPath);`

## Code Layout
- `source/master_menu/build.bat`: GCC 32-bit compilation and deployment script.
- `source/master_menu/plugins.cpp`: MetaHook SDK entry points, `IPluginsV4`, `cl_exportfuncs_t` hook chain.
- `source/master_menu/master_menu.h`: Global state definitions, CVar handles, constants.
- `source/master_menu/master_menu.cpp`: CVar data bus synchronization, config load/save, command execution.
- `source/master_menu/master_menu_gui.h`: GUI function prototypes and tab renderers.
- `source/master_menu/master_menu_gui.cpp`: Shell layout, header bar, sidebar, 7 tab implementations.
- `source/master_menu/master_theme.h`: Theme palette structures and color constants.
- `source/master_menu/master_theme.cpp`: Milky Beige Luxury & Modern Onyx color schemes, Segoe UI font loader, DPI metrics.
- `source/master_menu/model_renderer.h` & `model_renderer.cpp`: GoldSrc `.mdl` studio model parser & OpenGL 3D viewport renderer.
- `source/master_menu/imgui/*`: Dear ImGui v1.91.8 core and Win32/OpenGL2 backends.
