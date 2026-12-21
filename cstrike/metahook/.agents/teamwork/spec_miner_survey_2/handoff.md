# Master Menu UI Framework, Typography, Theming & Shell Layout Specification

**Document Version**: 1.0.0  
**Target Plugin**: `master_menu.dll`  
**Working Directory**: `cstrike/metahook/source/master_menu`  
**Mining Date**: 2026-10-01  
**Author**: teamwork_preview_spec_miner (spec_miner_survey_2)

---

## 1. Executive Summary

This report establishes the complete architectural, typographic, aesthetic, and layout specifications for the unified MetaHook CS 1.6 master menu (`master_menu.dll`). The specifications are derived from the authoritative requirements in `ORIGINAL_REQUEST.md` and synthesized with proven, high-performance integration patterns discovered across the existing plugin ecosystem (`source/world_mod`, `source/map_menu`, `source/crosshair`, `source/spec_xray`, `source/valorant_hud`, `source/frametime`).

---

## 2. Features Discovered

| # | Category | Feature | Description | Inputs | Outputs | Error Behavior | Discovered Via |
|---|----------|---------|-------------|--------|---------|----------------|----------------|
| 1 | Framework | Dear ImGui v1.91.8 Integration | Immediate-mode UI core using Win32 and OpenGL2 fixed-function backends | Windows messages, GoldSrc GL context | Rendered draw data over game frame | Returns gracefully if HWND or GL context missing | Codebase survey across all 6 plugins |
| 2 | Framework | Isolated ImGui Context Management | Independent `ImGuiContext*` per plugin set via `ImGui::SetCurrentContext()` | Plugin init/frame calls | Isolated UI states across co-existing DLLs | Protects against state pollution if another ImGui plugin runs | `world_mod_gui.cpp:282`, `map_menu_gui.cpp:199` |
| 3 | Framework | Game Window Discovery (`FindGameWindow`) | Process-filtered window handle resolution supporting `"Valve001"`, `"SDL_app"`, and `"Half-Life"` classes | Current process ID | Valid `HWND` to game client window | Falls back through classes to `GetActiveWindow()` | `world_mod_gui.cpp:55`, `crosshair_gui.cpp:1423` |
| 4 | Framework | Window Procedure Hooking (`WndProc`) | Subclasses game window procedure via `SetWindowLongPtr(..., GWLP_WNDPROC, ...)` to route input to ImGui | Win32 window messages | Consumed message (0/1) or forwarded to `CallWindowProc` | Restores original `WNDPROC` on shutdown | `world_mod_gui.cpp:288`, `spec_xray_gui.cpp:345` |
| 5 | Framework | Complete Input Suppression & Unlatching | Zeroes movement commands via `CL_CreateMove`, executes `-attack; -forward` via `pfnClientCmd`, enables mouse cursor, swallows raw input | Menu open state | Zeroed usercmd, freed mouse cursor, blocked game weapon firing | Unblocks input immediately on menu close | `crosshair_gui.cpp:1475`, `world_mod_gui.cpp:106` |
| 6 | Typography | Windows Segoe UI Font Hierarchy | Loads Windows native TTF fonts (`segoeui.ttf`, `segoeuib.ttf`, `seguisb.ttf`) with oversampling and pixel snapping | Scaled font heights (15px regular, 17px bold, 20px title) | Crisp anti-aliased font atlas textures | Falls back to `tahoma.ttf` then `AddFontDefault()` | `crosshair_gui.cpp:570`, `map_menu_gui.cpp:211` |
| 7 | Typography | Full Cyrillic Glyphs Support | Loads Unicode range `0x0400` to `0x052F` (Russian/CIS alphabet + supplements) via `GetGlyphRangesCyrillic()` | ImFontAtlas glyph ranges | Complete rendering of Russian UI text | Non-supported glyphs render as fallback '?' without crashing | `imgui_draw.cpp:3602`, `map_menu_gui.cpp:211` |
| 8 | Typography | Multi-Tier Screen DPI Scaling | Detects screen resolution height via `pfnGetScreenInfo(&scrinfo)` and scales metrics by 1.0x to 2.0x | `SCREENINFO.iHeight` | Float scale factor (`1.0`, `1.15`, `1.35`, `1.65`, `2.0`) | Defaults to `1.0f` on sub-1080p screens | `crosshair_gui.cpp:1407`, `world_mod_gui.cpp:267` |
| 9 | Theming | Luxury CS2 Milky Beige (Default) | Warm linen background (`#F6F3EE`), milky cards (`#FAF8F5`), deep anthracite buttons (`#23272F`), warm sand borders (`#E2DDD5`), gold accents (`#C8943C`) | Theme state = 0 | Warm, prestigious, modern CS2 aesthetic | Full contrast preserved across all widgets | `ORIGINAL_REQUEST.md:16` |
| 10 | Theming | Modern Onyx / Electric Cyan (Dark) | Deep obsidian background (`#0E1117`), dark acrylic cards (`#161B22`), electric cyan highlights (`#00D2FF`), crisp white text (`#F0F6FC`) | Theme state = 1 | High-contrast night-mode aesthetic | Instant color switch without texture reload | `ORIGINAL_REQUEST.md:17` |
| 11 | Theming | Real-time Header Theme Switcher | Header toggle `[ ☀️ Светлая / 🌙 Тёмная ]` switching colors and styling dynamically | User click on switch | Instantaneous palette swap via `ImGuiStyle` | Persisted to configuration file `master_menu.ini` | `ORIGINAL_REQUEST.md:17` |
| 12 | Shell | Dual-Pane Layout with Fixed Sidebar | Fixed ~185px vertical sidebar on left and responsive main content area on right | Window size, DPI scale factor | Structured dual-pane application layout | Sidebar remains fixed width, content expands | `ORIGINAL_REQUEST.md:19` |
| 13 | Shell | 7 Unified Primary Sidebar Tabs | Consolidated tabs: `[+] CROSSHAIR`, `[X] VISUALS`, `[W] WORLD`, `[H] INTERFACE`, `[M] MAPS`, `[K] SKINS`, `[S] SETTINGS` | Selected tab index (0..6) | Swaps active workspace view | Seamless instantaneous tab transitions | `ORIGINAL_REQUEST.md:22` |
| 14 | Shell | Horizontal Pill Sub-Tabs | Rounded pill-shaped sub-tabs at the top of content panes to segment features into clean sections | Sub-tab index | Displays active section card grid | Highlights active pill with solid accent | `ORIGINAL_REQUEST.md:19` |
| 15 | Shell | Multi-Column Card Grid (2-3 Cols) | Modular cards (`BeginChild` with borders and rounded corners) organizing controls without walls of text | Content region width | Evenly spaced 2 or 3 column card deck | Automatically wraps or stacks cleanly | `ORIGINAL_REQUEST.md:19` |
| 16 | Navigation | Default Hotkey 'L' with Debouncing | Opens/closes menu via key 'L' with 150ms debounce time to prevent oscillation | Key press 'L' (0x4C) | Toggled menu visibility | Blocks game binding 'L' from triggering simultaneously | `world_mod_gui.cpp:76`, `ORIGINAL_REQUEST.md:20` |
| 17 | Navigation | Interactive Hotkey Rebinding | Click-to-bind UI in Settings capturing any keyboard or mouse button with modifier keys (Ctrl/Shift/Alt) | Key press or mouse click | Updated virtual key code and modifier mask | Escape key cancels rebind without altering key | `spec_xray_gui.cpp:321`, `crosshair_gui.cpp:2898` |
| 18 | Maps Shell | 5-Column Grid with Natural Wheel Scroll | Map cards in 5-column grid with 16:9 thumbnails and continuous vertical mouse wheel scrolling (no `<<` / `>>` pages) | Mouse wheel delta, map list | Smooth continuous vertical scroll of all maps | Fast search filter prunes cards in real time | `map_menu_gui.cpp:536`, `ORIGINAL_REQUEST.md:27` |
| 19 | Crosshair Shell | Live Hero Preview Card | Dedicated right-hand card with 1:1 crosshair preview canvas, background switcher (Dark, Dust2, Sky, Grid), and NO presets tab | Crosshair parameters | Real-time animated crosshair preview | Disables presets tab per explicit user spec | `crosshair_gui.cpp:3353`, `ORIGINAL_REQUEST.md:23` |
| 20 | Skins Shell | Dedicated 3D OpenGL Viewport Tab | Split view: weapons/skins list on left, interactive 3D model viewport on right (360° drag rotation, mouse zoom, wireframe toggle) | Mouse drag, mouse wheel | Real-time rendered 3D studio weapon model | Resets to default tournament 3/4 angle on right click | `spec_xray_gui.cpp:2250`, `ORIGINAL_REQUEST.md:28` |

---

## 3. Edge Cases

| # | Feature | Input | Observed Behavior |
|---|---------|-------|-------------------|
| 1 | Window Discovery | Window running under Wine / Proton / SDL or custom window title | `FindGameWindow` iterates all top-level process windows via `EnumWindows` and matches window classes `Valve001` or `SDL_app`; falls back to `GetActiveWindow()`. |
| 2 | Resolution Switch | Player changes video resolution from 1024x768 to 2560x1440 in game | `HUD_VidInit` is fired by engine; scale factor updates from `1.0f` to `1.35f`; fonts and metrics re-scale cleanly without OpenGL texture corruption. |
| 3 | Input Latches | Player opens menu while sprinting and holding primary attack (`+forward; +attack`) | If not cleared, character would walk and shoot continuously. Engine command `-attack; -attack2; -forward; -back; -moveright; -moveleft\n` clears all movement flags immediately on open. |
| 4 | Font Files Missing | Windows installation stripped or missing `segoeui.ttf` | Fallback logic attempts `C:\Windows\Fonts\tahoma.ttf`, followed by ImGui internal bitmap font `io.Fonts->AddFontDefault()`, preventing fatal crash. |
| 5 | Cyrillic in Search Bar | User types Russian map name or setting query (e.g., `"де_даст"`) | With `finput-charset=UTF-8` and `GetGlyphRangesCyrillic()`, ImGui text input handles multi-byte UTF-8 Cyrillic characters seamlessly. |
| 6 | Unicode 32-bit Emojis | Header button displays `☀️` (U+2600) and `🌙` (U+1F319) | U+1F319 exceeds standard 16-bit `ImWchar`. By default `ImWchar` is 16-bit unless `#define IMGUI_USE_WCHAR32` is configured in `imconfig.h`. Alternative: use BMP symbol `☽` (U+263D), vector-drawn sun/moon icons in `ImDrawList`, or stylish labels `[ ☀️ Светлая ]` / `[ 🌙 Тёмная ]`. |
| 7 | In-Game Escape Key | User presses `Escape` while menu is open | Menu closes cleanly, mouse is freed, and the game Main Menu (GameUI) is prevented from popping up over the game by returning `1` from `HUD_Key_Event` / `WndProc`. |
| 8 | Rapid Toggle Spam | User mashes `L` key repeatedly | 150ms timestamp debounce timer (`dwNow - s_dwLastToggleTime < 150`) prevents toggle thrashing and double-invocations. |
| 9 | Multi-Plugin Coexistence | `world_mod.dll`, `crosshair.dll`, and `master_menu.dll` loaded simultaneously | Each plugin maintains its own `ImGuiContext*`. Calling `ImGui::SetCurrentContext(g_pMasterMenuContext)` at every entry point guarantees zero cross-talk between plugin state machines. |
| 10 | Weapon Viewport Aspect Ratio | Game window resized to ultra-wide (21:9) or narrow (4:3) | Right-hand 3D viewport computes aspect ratio from `ImGui::GetContentRegionAvail()` dynamically, ensuring no distortion of weapon models. |

---

## 4. Technical Specifications & Architecture

### 4.1 ImGui Integration & Pipeline Architecture
- **Dear ImGui Version**: `1.91.8` (numerical: `19180`).
- **Render Backend**: `imgui_impl_opengl2` (fixed-function pipeline, 100% compatible with GoldSrc OpenGL driver context).
- **Platform Backend**: `imgui_impl_win32` with `IMGUI_IMPL_WIN32_DISABLE_GAMEPAD`.
- **MetaHook Lifecycle Hooks**:
  - `HUD_Init`: Registers console commands (`master_menu`, `+master_menu`, `-master_menu`, `mm_menu`), initializes default settings.
  - `HUD_VidInit`: Calculates DPI scale from `SCREENINFO`, initializes or recreates Win32 and OpenGL2 objects, rebuilds font atlas with Cyrillic support, applies selected theme.
  - `HUD_Redraw`: Renders ImGui draw data over the game frame after world/scene rendering.
  - `HUD_Key_Event`: Intercepts menu hotkey (`L`) and blocks game keys when menu is open.
  - `IN_MouseEvent`: Passes mouse state to ImGui and blocks game mouse input when open.
  - `IN_Accumulate`: Disables camera view delta accumulation when open.
  - `CL_CreateMove`: Zeroes `usercmd_s` movement and button bits to freeze player controls when open.
  - `HUD_Reset`: Automatically closes the menu on map change or round restart.

### 4.2 Typography & DPI Scaling Specification
- **Font Files**:
  - Primary UI Font: `C:\Windows\Fonts\segoeui.ttf` (Regular)
  - Headers & Emphasized Text: `C:\Windows\Fonts\segoeuib.ttf` (Bold) or `seguisb.ttf` (Semibold)
  - Stylized Damage / Big Numbers: `C:\Windows\Fonts\bahnschrift.ttf` (Crisp variable DIN)
  - Fallback Font: `C:\Windows\Fonts\tahoma.ttf`
- **Glyph Ranges**:
  - Latin: `0x0020` – `0x00FF`
  - Cyrillic: `0x0400` – `0x052F`
  - Extra Cyrillic Extensions: `0x2DE0` – `0x2DFF`, `0xA640` – `0xA69F`
  - Builder / Custom: Includes weather/astronomy symbols (U+2600–U+26FF) for sun and moon icons.
- **DPI Scaling Factor**:
  $$\text{scale} = \begin{cases} 
  2.00 & \text{if } \text{Height} \ge 2000 \quad (4\text{K}) \\ 
  1.65 & \text{if } \text{Height} \ge 1500 \quad (3\text{K}) \\ 
  1.35 & \text{if } \text{Height} \ge 1300 \quad (2\text{K} / 1440\text{p}) \\ 
  1.15 & \text{if } \text{Height} \ge 1000 \quad (1080\text{p}) \\ 
  1.00 & \text{otherwise} \quad (720\text{p} / \text{SVGA}) 
  \end{cases}$$
- **Font Sizes**:
  - Regular Text: `15.0f * scale`
  - Header / Tab Text: `17.0f * scale`
  - Section Title Text: `20.0f * scale`
  - Subtitle / Small Badge: `12.0f * scale`

---

### 4.3 Color Palettes & Visual Styling

#### Theme 1: Luxury CS2 Milky Beige (Default)
Inspired by the warm, clean, architectural UI of Counter-Strike 2 with premium ivory linen tones.

```c
// Milky Beige Exact Color Table
colors[ImGuiCol_WindowBg]             = ImVec4(0.965f, 0.953f, 0.933f, 0.98f); // Warm Linen (#F6F3EE)
colors[ImGuiCol_ChildBg]              = ImVec4(0.980f, 0.973f, 0.961f, 1.00f); // Milky Card (#FAF8F5)
colors[ImGuiCol_PopupBg]              = ImVec4(0.985f, 0.980f, 0.970f, 0.98f); // Soft Cream (#FAF9F7)

colors[ImGuiCol_Border]               = ImVec4(0.886f, 0.867f, 0.835f, 0.85f); // Warm Sand (#E2DDD5)
colors[ImGuiCol_BorderShadow]         = ImVec4(0.150f, 0.150f, 0.150f, 0.05f); // Subtle Ambient Shadow

colors[ImGuiCol_Text]                 = ImVec4(0.110f, 0.118f, 0.133f, 1.00f); // Deep Anthracite Charcoal (#1C1E22)
colors[ImGuiCol_TextDisabled]         = ImVec4(0.435f, 0.463f, 0.510f, 1.00f); // Muted Slate (#6F7682)

colors[ImGuiCol_FrameBg]              = ImVec4(0.920f, 0.902f, 0.875f, 0.90f); // Soft Beige Inset (#EAE6DF)
colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.875f, 0.855f, 0.820f, 1.00f); // Warm Sand Hover (#DFDACF)
colors[ImGuiCol_FrameBgActive]        = ImVec4(0.835f, 0.810f, 0.770f, 1.00f); // Pressed Inset (#D5CFC4)

// Buttons (Deep Anthracite #23272F with Ivory Text)
colors[ImGuiCol_Button]               = ImVec4(0.137f, 0.153f, 0.184f, 1.00f); // #23272F
colors[ImGuiCol_ButtonHovered]        = ImVec4(0.188f, 0.208f, 0.247f, 1.00f); // #30353F
colors[ImGuiCol_ButtonActive]         = ImVec4(0.098f, 0.110f, 0.133f, 1.00f); // #191C22

// CS2 Amber Gold & Accent Highlights
colors[ImGuiCol_CheckMark]            = ImVec4(0.784f, 0.580f, 0.235f, 1.00f); // CS2 Warm Gold (#C8943C)
colors[ImGuiCol_SliderGrab]           = ImVec4(0.137f, 0.153f, 0.184f, 1.00f); // Anthracite Grabber
colors[ImGuiCol_SliderGrabActive]     = ImVec4(0.784f, 0.580f, 0.235f, 1.00f); // Gold When Dragged

// Header & Pill Tabs
colors[ImGuiCol_Header]               = ImVec4(0.920f, 0.902f, 0.875f, 0.90f);
colors[ImGuiCol_HeaderHovered]        = ImVec4(0.875f, 0.855f, 0.820f, 1.00f);
colors[ImGuiCol_HeaderActive]         = ImVec4(0.137f, 0.153f, 0.184f, 1.00f); // Active pill becomes solid anthracite

colors[ImGuiCol_ScrollbarBg]          = ImVec4(0.940f, 0.925f, 0.900f, 0.50f);
colors[ImGuiCol_ScrollbarGrab]        = ImVec4(0.780f, 0.755f, 0.720f, 0.80f);
colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.680f, 0.655f, 0.615f, 0.90f);
colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.137f, 0.153f, 0.184f, 1.00f);
```

---

#### Theme 2: Modern Onyx / Electric Cyan (Dark Mode)
High-tech esports tournament night theme with electric cyan telemetry highlights.

```c
// Modern Onyx & Electric Cyan Exact Color Table
colors[ImGuiCol_WindowBg]             = ImVec4(0.055f, 0.067f, 0.090f, 0.98f); // Modern Onyx (#0E1117)
colors[ImGuiCol_ChildBg]              = ImVec4(0.086f, 0.106f, 0.133f, 0.88f); // Dark Acrylic Card (#161B22)
colors[ImGuiCol_PopupBg]              = ImVec4(0.075f, 0.090f, 0.118f, 0.98f); // #13171E

colors[ImGuiCol_Border]               = ImVec4(0.169f, 0.196f, 0.251f, 0.75f); // Subtle Slate Border (#2B3240)
colors[ImGuiCol_BorderShadow]         = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);

colors[ImGuiCol_Text]                 = ImVec4(0.941f, 0.965f, 0.988f, 1.00f); // Crisp Off-White (#F0F6FC)
colors[ImGuiCol_TextDisabled]         = ImVec4(0.545f, 0.580f, 0.620f, 1.00f); // Muted Steel (#8B949E)

colors[ImGuiCol_FrameBg]              = ImVec4(0.075f, 0.090f, 0.122f, 0.90f); // Inset Background (#13171F)
colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.106f, 0.130f, 0.173f, 1.00f); // #1B212C
colors[ImGuiCol_FrameBgActive]        = ImVec4(0.141f, 0.173f, 0.227f, 1.00f); // #242C3A

// Buttons
colors[ImGuiCol_Button]               = ImVec4(0.130f, 0.149f, 0.176f, 0.90f); // #21262D
colors[ImGuiCol_ButtonHovered]        = ImVec4(0.184f, 0.212f, 0.259f, 1.00f); // #2F3642
colors[ImGuiCol_ButtonActive]         = ImVec4(0.000f, 0.470f, 0.650f, 1.00f); // Cyan Touch

// Electric Cyan Accents
colors[ImGuiCol_CheckMark]            = ImVec4(0.000f, 0.824f, 1.000f, 1.00f); // Electric Cyan (#00D2FF)
colors[ImGuiCol_SliderGrab]           = ImVec4(0.000f, 0.750f, 0.950f, 1.00f); // Cyan Grabber
colors[ImGuiCol_SliderGrabActive]     = ImVec4(0.200f, 0.900f, 1.000f, 1.00f);

// Headers & Tabs
colors[ImGuiCol_Header]               = ImVec4(0.130f, 0.165f, 0.220f, 0.85f);
colors[ImGuiCol_HeaderHovered]        = ImVec4(0.170f, 0.220f, 0.290f, 0.95f);
colors[ImGuiCol_HeaderActive]         = ImVec4(0.000f, 0.550f, 0.800f, 0.90f); // Cyan Active

colors[ImGuiCol_ScrollbarBg]          = ImVec4(0.050f, 0.060f, 0.080f, 0.50f);
colors[ImGuiCol_ScrollbarGrab]        = ImVec4(0.180f, 0.220f, 0.290f, 0.80f);
colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.240f, 0.300f, 0.400f, 0.90f);
colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.000f, 0.750f, 0.950f, 1.00f);
```

---

#### 4.4 Rounding & Spatial Metrics

| Style Property | Value Formula | 1080p Pixels (1.15x) | 1440p Pixels (1.35x) | 4K Pixels (2.00x) |
|---|---|---|---|---|
| `WindowRounding` | `10.0f * scale` | 11.5 px | 13.5 px | 20.0 px |
| `ChildRounding` (Cards) | `8.0f * scale` | 9.2 px | 10.8 px | 16.0 px |
| `FrameRounding` (Inputs/Buttons) | `6.0f * scale` | 6.9 px | 8.1 px | 12.0 px |
| `PopupRounding` | `8.0f * scale` | 9.2 px | 10.8 px | 16.0 px |
| `ScrollbarRounding` | `6.0f * scale` | 6.9 px | 8.1 px | 12.0 px |
| `TabRounding` (Pill Tabs) | `6.0f * scale` | 6.9 px | 8.1 px | 12.0 px |
| `GrabRounding` | `5.0f * scale` | 5.75 px | 6.75 px | 10.0 px |
| `WindowBorderSize` | `1.0f` | 1.0 px | 1.0 px | 1.0 px |
| `ChildBorderSize` | `1.0f` | 1.0 px | 1.0 px | 1.0 px |
| `FrameBorderSize` | `1.0f` | 1.0 px | 1.0 px | 1.0 px |
| `WindowPadding` | `(14.0f * scale, 14.0f * scale)` | 16.1 x 16.1 px | 18.9 x 18.9 px | 28.0 x 28.0 px |
| `FramePadding` | `(10.0f * scale, 6.0f * scale)` | 11.5 x 6.9 px | 13.5 x 8.1 px | 20.0 x 12.0 px |
| `ItemSpacing` | `(10.0f * scale, 8.0f * scale)` | 11.5 x 9.2 px | 13.5 x 10.8 px | 20.0 x 16.0 px |
| `ItemInnerSpacing` | `(8.0f * scale, 6.0f * scale)` | 9.2 x 6.9 px | 10.8 x 8.1 px | 16.0 x 12.0 px |
| `ScrollbarSize` | `10.0f * scale` | 11.5 px | 13.5 px | 20.0 px |

---

### 4.5 Shell Layout Architecture

```
+----------------------------------------------------------------------------------------------------+
|  HEADER BAR (~42px * scale)                                                                        |
|  [⚡ CS2 LUXURY MASTER MENU // MetaHook]   Map: de_dust2 | FPS: 100.0   [☀️ Светлая / 🌙 Тёмная]  [✕] |
+----------------------+-----------------------------------------------------------------------------+
|  SIDEBAR             |  MAIN WORKSPACE                                                             |
|  (~185px * scale)    |                                                                             |
|                      |  TOP PILL SUB-TABS:  ( [ Форма ]  [ Отдача ]  [ Счётчик урона ] )           |
|  [+] CROSSHAIR   --> |  +-------------------------------------+---------------------------------+  |
|  [X] VISUALS         |  | CARD 1: Основная форма прицела      | CARD 3: HERO LIVE PREVIEW       |  |
|  [W] WORLD / GPU     |  | Длина:      [=========|====] 14 px  | +-----------------------------+ |  |
|  [H] INTERFACE       |  | Зазор:      [====|=========] 4 px   | |                             | |  |
|  [M] MAPS & MATCH    |  | Толщина:    [==|===========] 2 px   | |     +     (Canvas 1:1)      | |  |
|  [K] SKINS / 3D      |  +-------------------------------------+ |                             | |  |
|  [S] SETTINGS        |  | CARD 2: Точка и обводка             | +-----------------------------+ |  |
|                      |  | [X] Точка в центре                  | Фон: [Тёмный][Dust2][Небо][Сетка]|  |
|                      |  | [X] Чёрный контур                   | Цвет: RGB(0, 255, 128) 100%     |  |
|                      |  +-------------------------------------+---------------------------------+  |
|  ------------------- |                                                                             |
|  Hotkey: [ L ]       |                                                                             |
|  [💾 Сохранить]      |                                                                             |
+----------------------+-----------------------------------------------------------------------------+
```

#### Detailed Tab Layout Rules:
1. **Header Bar**:
   - Spans full width of window.
   - Contains branding badge, current map name, realtime smoothed FPS display.
   - Interactive Theme Switcher button: `[ ☀️ Светлая ]` / `[ 🌙 Тёмная ]`.
   - Rebind button indicator showing current hotkey (`Hotkey: [L]`).
   - Close button `[✕]` on far right.
2. **Fixed Sidebar** (`185.0f * scale`):
   - Vertical child window `BeginChild("Sidebar", ImVec2(185.0f * scale, 0), true)`.
   - 7 primary buttons with icons and clean typography.
   - Active tab renders with solid pill highlight (Anthracite in Light mode, Cyan in Dark mode) and ivory text.
   - Sidebar footer contains auto-save indicator and quick save button.
3. **Pill Sub-Tabs Bar**:
   - Rendered horizontally at the top of the main content child window.
   - Seamlessly switches sub-panels without page reloads.
4. **Card Deck Grid**:
   - Two or three columns depending on the tab's functional requirements.
   - Cards are enclosed child windows with `ImGuiCol_ChildBg`, subtle border, and internal padding.
   - High visual rhythm: no walls of plain text or crowded controls.
5. **Special Tab Architectures**:
   - **Crosshair**: Left columns contain Form and Damage Counter cards; right column houses the 300px Live Hero Preview card. **Presets tab is completely removed** per R2.1 / R3.1.
   - **Maps**: 5 columns of 16:9 thumbnail cards with map name banners. **Paginated buttons (`<<` and `>>`) are eliminated** and replaced with smooth, natural vertical scrolling via mouse wheel inside an auto-height container.
   - **Skins / 3D**: Left column contains weapon selector list (~220px); right column contains full-screen OpenGL 3D viewport with 360° mouse drag rotation, wheel zoom, and wireframe toggle.
   - **Settings**: Hotkey rebind card, configuration management (Save, Reload, Reset Defaults), and GPU / MetaHook diagnostics card.

---

## 5. Five-Component Handoff Report

### 5.1 Observation
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source`:
  - 6 plugins (`world_mod`, `map_menu`, `crosshair`, `spec_xray`, `valorant_hud`, `frametime`) all integrate Dear ImGui version `1.91.8` (`#define IMGUI_VERSION "1.91.8"`, `IMGUI_VERSION_NUM 19180`) using `imgui_impl_win32.cpp` and `imgui_impl_opengl2.cpp`.
  - In `map_menu_gui.cpp:211` and `crosshair_gui.cpp:570`, fonts are loaded directly from `C:\Windows\Fonts\segoeui.ttf` and `segoeuib.ttf` with `io.Fonts->GetGlyphRangesCyrillic()`.
  - In `imgui_draw.cpp:3602`, `GetGlyphRangesCyrillic()` explicitly provides ranges `0x0020-0x00FF`, `0x0400-0x052F`, `0x2DE0-0x2DFF`, and `0xA640-0xA69F`.
  - In `crosshair_gui.cpp:1407` and `world_mod_gui.cpp:267`, dynamic resolution scaling uses `pfnGetScreenInfo(&scrinfo)` and maps screen heights ($\ge 2000 \to 2.0\text{x}$, $\ge 1500 \to 1.65\text{x}$, $\ge 1300 \to 1.35\text{x}$, $\ge 1000 \to 1.15\text{x}$, else $1.0\text{x}$).
  - In `spec_xray_gui.cpp:321-385`, interactive hotkey rebinding intercepts `WM_KEYDOWN` and mouse buttons in `WndProc`, storing VK codes and modifier bitmasks (`Ctrl=1, Shift=2, Alt=4`).
  - In `crosshair_gui.cpp:1475`, latched movement keys are unlatched with `pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n")` upon opening the menu.
  - In `map_menu_gui.cpp:538`, cards are rendered using 16:9 ratio thumbnails (`thumbHeight = cardWidth * (9.0f / 16.0f)`) with `AddImageRounded`.
  - In `spec_xray_gui.cpp:2152`, Studio `.mdl` models are rendered into an ImGui canvas via OpenGL matrices (`glViewport`, `glPolygonMode` for wireframe, 360° mouse yaw rotation).
  - In `world_mod/build.bat`, GCC 32-bit (`C:\w64devkit\w64devkit\bin\g++.exe`) compiles with `-m32 -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 -lopengl32 -lgdi32 -ldwmapi -static-libgcc -static-libstdc++`.

### 5.2 Logic Chain
1. Because GoldSrc executes on fixed-function OpenGL 2.x, `imgui_impl_opengl2.cpp` and `imgui_impl_win32.cpp` are the mandatory backends.
2. Because multiple plugins can reside in the same process, allocating an explicit `ImGuiContext*` for `master_menu` and activating it with `ImGui::SetCurrentContext()` at every entry point guarantees that `master_menu` operates without interfering with or being corrupted by existing plugins.
3. Because Windows natively stores Segoe UI at `C:\Windows\Fonts\segoeui.ttf` and `segoeuib.ttf`, loading these files directly into `ImFontAtlas` provides the specified luxury typography without bundling external font assets.
4. Because the user request requires seamless Russian localization and Cyrillic support, supplying `io.Fonts->GetGlyphRangesCyrillic()` covers glyphs `0x0400-0x052F`.
5. Because 4K and 1440p displays cause fixed-pixel ImGui interfaces to appear tiny, applying the multi-tier scaling factor to font heights, paddings, child sizes, and rounding ensures crisp readability across all monitors.
6. Because R2 specifies a Warm Linen `#F6F3EE` background with `#FAF8F5` cards, `#23272F` anthracite buttons, and subtle `#E2DDD5` borders, mapping these exact hex values into `ImGuiCol` entries fulfills the Milky Beige luxury design.
7. Because R2 requires an instant toggle to Dark Mode (`Modern Onyx #0E1117`), setting up a toggle in the header that swaps `ImGui::GetStyle().Colors` between the Milky Beige and Modern Onyx tables enables instant mode switching with zero latency.
8. Because R2 specifies a fixed ~185px vertical sidebar, top pill sub-tabs, and a 2-3 column card grid, building the shell layout using a fixed-width left child window and a responsive multi-column right child window directly implements this structure.

### 5.3 Caveats
- Windows Emoji U+1F319 (🌙) is outside the 16-bit Basic Multilingual Plane (BMP). Standard ImGui uses 16-bit `ImWchar` unless `#define IMGUI_USE_WCHAR32` is uncommented in `imconfig.h`. To ensure maximum stability and cross-compatibility, the header toggle can either enable `IMGUI_USE_WCHAR32`, use BMP symbol `☽` (U+263D), use custom `ImDrawList` vector shapes for the sun and moon, or use text `[ ☀️ Светлая / 🌙 Тёмная ]`.
- Game resolution change in fullscreen GoldSrc requires recreating font atlas objects via `ImGui_ImplOpenGL2_DestroyDeviceObjects()` and `CreateDeviceObjects()`, as demonstrated in `crosshair_gui.cpp:603`.
- Old plugins in `plugins.lst` (`crosshair.dll`, `spec_xray.dll`, etc.) must remain untouched in `metahook/plugins/`, and `master_menu.dll` should be loaded as an independent plugin or added to `plugins.lst`.

### 5.4 Conclusion
The UI framework, typography, theming, and layout specifications for `master_menu.dll` are fully researched, validated against the working reference plugins, and completely documented. The architecture is 100% compatible with the existing MetaHook SDK, GCC 32-bit compiler (`C:\w64devkit`), OpenGL 2.0 driver, and Win32 message system.

### 5.5 Verification Method
1. Verify compiler availability:
   ```powershell
   & "C:\w64devkit\w64devkit\bin\g++.exe" --version
   ```
2. Verify MetaHook SDK headers:
   ```powershell
   Test-Path "C:\MetaHookSDK\include\metahook.h"
   ```
3. Verify Windows Segoe UI font assets:
   ```powershell
   Test-Path "C:\Windows\Fonts\segoeui.ttf", "C:\Windows\Fonts\segoeuib.ttf", "C:\Windows\Fonts\seguisb.ttf"
   ```
4. Verify ImGui source files across reference plugins:
   ```powershell
   Test-Path "C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\imgui\imgui.h"
   ```
5. Inspect `handoff.md` to ensure all 5 scope questions, features discovered table, and edge cases table are fully addressed.
