# Project Plan: Unified MetaHook master_menu.dll

## Objective
Develop, compile, and deploy a unified MetaHook menu plugin `master_menu.dll` for CS 1.6 that consolidates controls from Crosshair, X-Ray, World Mod, Valorant HUD, Frametime, and Map Menu into a CS2-styled Luxury Milky Beige UI with dark mode toggle, Segoe UI typography, and 7 vertical tabs, while strictly preserving all existing plugins.

## Phases & Milestones

### Phase 0: Survey & Specification
- Dispatch 3 Explorers / Spec Miners:
  1. Explorer 1: Build system, GCC 32-bit (w64devkit), MetaHook SDK API & exports, plugin isolation.
  2. Spec Miner 2: UI framework, Segoe UI + Cyrillic + DPI, Luxury Milky Beige / Dark theme palettes, window layout.
  3. Explorer 3: Feature inventory & CVars/commands across all 7 tabs (Crosshair, X-Ray, World/GPU, HUD, Maps, Skins/3D, Settings).
- Merge findings into `PROJECT.md` (Feature Inventory, Architecture, Interface Contracts, Code Layout).

### Phase 1: Build Infrastructure & Core Plugin Skeleton (Milestone 1)
- Create `source/master_menu` structure.
- Setup `build.bat` using GCC 32-bit (`C:\w64devkit\bin\gcc.exe` / `g++.exe`).
- MetaHook plugin initialization (`HUD_Init`, `HUD_VidInit`, `HUD_Redraw`, `HUD_Key_Event`, `IN_MouseEvent`).
- Hook toggle key 'L' (with input blocking / mouse cursor release).
- Compile `master_menu_local.dll` and deploy copy to `plugins/master_menu.dll`.
- Review, challenge, and audit.

### Phase 2: Theme Engine, Segoe UI Typography & Shell Layout (Milestone 2)
- ImGui integration with OpenGL backend.
- Font loader: Segoe UI / Segoe UI Semibold with full Cyrillic support and DPI scaling.
- Theme engine: Luxury Milky Beige (#F6F3EE, #FAF8F5, #23272F) default + Dark Mode [☀️/🌙] toggle (#0E1117).
- Shell layout: Header with theme toggle & title, fixed ~185px vertical sidebar, main content area with card grid.
- Review, challenge, and audit.

### Phase 3: Tab Consolidation (Milestones 3A & 3B)
- Milestone 3A:
  - Tab 1: Crosshair (controls, Follow Recoil, damage counter, dmg_test, hero preview; no presets).
  - Tab 2: Visuals / X-Ray (ESP, 3D boxes, CS2 corners, bone skeleton, head hitbox, HP/distance, glow/chams, 3rd person).
  - Tab 3: World / GPU (1-click atmosphere selector, lighting sliders, Tron grid, chrome, GPU motion blur, FBO scaling, diagnostics).
- Milestone 3B:
  - Tab 4: Interface / HUD (Valorant HUD toggle/scale/offset, killfeed, combat report, frametime graph).
  - Tab 5: Maps & Match (16:9 card grid, 5 columns, natural vertical scroll, bot control, Gun Game, CSDM gear).
  - Tab 6: Skins / 3D (dedicated tab, weapon/skin list, full 3D interactive OpenGL viewport).
  - Tab 7: Settings (keybind rebind, save/reload/reset, system diagnostics).
- Review, challenge, and audit.

### Phase 4: Parallel E2E Testing Track & Verification
- Parallel E2E Test Suite (Tiers 1-4).
- Implementation passes 100% of E2E tests.
- Tier 5 Adversarial Coverage Hardening.
- Final Forensic Audit and Victory Sign-off.
