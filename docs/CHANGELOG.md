# Changelog

Full release history and asset pack checksums. For installation, see [../README.md](../README.md).

---

## v1.1.0 — Public-Friendly Full Release & Major Gameplay Update (2026-12-29)

### Distribution & UX
- Added single all-in-one release archive **`CS16-MetaHook-Full-v1.1.0.zip`** (runtime + plugins + maps + skins + sounds — no manual merging required).
- Rewrote `README.md` in clean, beginner-friendly **English** with a **Russian** mirror (`README.ru.md`) and moved technical/agent docs into `docs/`.
- Upgraded `install_windows.ps1` to auto-detect your Steam `Half-Life` folder (even if run from Downloads), preserve existing configs/Steam binaries, and offer a Desktop shortcut.
- Localized `start_game.bat` and `cs_menu.sh` launcher menus to English.

### Features Added Since v1.0.0
- **BSP Auto-Baked Tactical Radar** (`valorant_hud.dll`) & phantom damage indicator fix.
- **POV Demo System** (`master_menu.dll` → Settings → Demos): auto-recording, library with map previews, favorites, timeline seek (`F3`), hide demo UI (`J`), server return, and handedness fix.
- **3D Weapon-Attached Diegetic Hologram HUD** (`valorant_hud.dll`).
- **CS2 Headshot Impact FX** (`world_mod.dll` + `cs2_headshot.amxx`), moved into Settings → Audio.
- **Bot AI 1–100 Controller** (`bot_ai_controller.amxx`) & Retake v2.1 tactical director.
- **Zeus x27 Tag Mode** with 3D lightning FX & closed-loop bhop spawns.
- **Live Bilingual In-Game Menu** (`RU` / `EN` via `mm_lang`), fuzzy bilingual search, Combat Report & TAB localization, Classic CS 1.6 VGUI2 DM top bar with opacity slider, and perceptual audio volume slider.
- **`precache_unblocker.amxx`** (avoids GoldSrc 512-model limit on heavy maps like `css_cbble`) & `cs_japansion` hostage crash fix.
- **Viewport double-scaling fix** when world modulation is disabled.

---

## v1.0.0 — Assets Pack (`cs16-assets-v1.zip`, 2026-12-27)

Asset archive: `cs16-assets-v1.zip` (`1,185` files, `302.58 MB`, SHA256 `e2d28d2d81173b24f173f4390c6d126d6cac953530001f6b2ce8da1a27a14467`).

- **+4 CS:GO AWP skins** (`csgo_shore_girl`, `csgo_witchblades` with redirected vanilla `ev5004` sounds, `csgo_grave_house`, `csgo_slaughter_house`), added to the AWP CS:GO tab in `master_menu.dll`.
- **`crosshair.dll`:** fixed 1 px vertical line offset on AWP/Scout scope (`x = w/2`, gap overlap `+6` → `+2`).
- **`spec_xray.dll`:** disabled X-Ray while local player is dead waiting to respawn (remains active for spectators), added FOV/zoom-aware 2D box scaling (`g_flProjScaleY`), and fixed stale PVS phantom boxes in multiplayer.
- **Vanilla defaults & CS:GO/CS2 paint system:** removed 10 overridden `cstrike/models/v_*.mdl` so vanilla Steam HL25 models/sounds remain intact; added 14 base CS:GO/CS2 models + 82 8-bit 512×512 BMP paints, 8 `cstrike/sound/weapons/csgo_fire/*.wav` firing sounds, and 227 foley sounds (`22050 Hz` mono).
- **`asuka_white.mdl` fix:** rebuilt to native CS 1.6 `numblends = 9` (3×3 pitch + yaw ±90°, `3,499,836` bytes, SHA256 `24ffbcba47c01ead2ffb1076a7d36d6bfb08c4100284ae47179c37337e4fb623`).
- **4 custom Flying Scoutsman maps:** `de_lake_csgo` (fixed `BarStool01.mdl` casing for Linux), `de_safehouse_csgo`, `go_dizzy`, `scoutzknivez_oasis` (+ 109 dependency files).
- **29 main rotation maps + 3 Escalation arenas + `de_dust2_2x2_xmas` + Snowball mode assets** (`snowwars`, MIT License).
- **Default starter config:** starter skins preselected (vanilla `default` kept in `L → Skins`), `inspect_key=f`, ability binds `q`/`shift`/`v`/`z`/`c`/`e` (wall moved from `ctrl` to `z` with auto-restore of `ctrl → +duck`).
- **High-ping optimization (120–220 ms):** client bhop prediction (`mm_bhop_predict`), smart weapon switching (`mm_opt_weapon_switch`), staggered sync queue, `CS_PINGBOOST=3`, `sv_unlagsamples 3`, `sv_minupdaterate 60`, `sv_rehlds_local_gametime 1`, and AMXX `data/gamedata/` (803 files for `hamsandwich`).
