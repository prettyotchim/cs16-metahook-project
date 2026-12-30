<div align="center">

# Counter-Strike 1.6 — MetaHook Mod

**Modern visuals, skins, bots, game modes, and 36 maps for Steam Counter-Strike 1.6.**

**English** · [Русский](README.ru.md)

[![Download Latest Release](https://img.shields.io/badge/DOWNLOAD-Full_Mod_(v1.1.0)-2ea44f?style=for-the-badge&logo=github)](https://github.com/prettyotchim/cs16-metahook-project/releases/latest)

**Windows 10/11 & Linux (Steam Proton)** · Free & Open Source · Requires Steam CS 1.6

</div>

---

## Download & Install (Windows — 3 Steps)

> **Before you start:** You need **Counter-Strike 1.6 installed on Steam** (the default version — do **not** switch to `steam_legacy`). Launch it once from Steam so it finishes setting up.

1. **[Open the Latest Release](https://github.com/prettyotchim/cs16-metahook-project/releases/latest)** and download **`CS16-MetaHook-Full-v1.1.0.zip`** *(ignore GitHub's "Source code" files at the bottom)*.
2. **Unzip** the downloaded archive anywhere (for example, right on your Desktop or Downloads).
3. Double-click **`install_windows.bat`**.
   - It automatically finds your Steam `Half-Life` folder, safely copies everything *(backing up replaced Valve files and preserving your personal configs)*, and sets up:
     - **Desktop shortcut:** **`CS 1.6 MetaHook`** *(solo with bots)*
     - **Start Menu folder (`CS 1.6 MetaHook`):** *Play*, *Join Friend / Launcher*, and *Uninstall*
     - **Windows Settings → Apps → Installed apps:** **`CS 1.6 MetaHook Mod`** *(one-click uninstall anytime)*
   - After installing, you can safely delete the downloaded archive folder!

Press **`L`** in-game to open the mod menu. You can switch the **in-game menu language** between **English and Russian** right in the top bar.

### How to Uninstall (Windows)

Remove the mod cleanly anytime using **any** of these methods:
- **Windows Settings → Apps → Installed apps** → **`CS 1.6 MetaHook Mod`** → **Uninstall**
- **Start Menu → `CS 1.6 MetaHook` → `Uninstall CS 1.6 MetaHook`**
- Or run `uninstall_windows.bat` inside your `Half-Life` folder

The uninstaller removes all mod files, shortcuts, and server links, restores original Steam files from backup *(never touching `hl.exe`, `hw.dll`, `valve\`, or `config.cfg`)*, and asks whether to keep or delete your personal mod settings.

---

## Screenshots (Included Maps)

<table>
  <tr>
    <td align="center"><img src="cstrike/metahook/maps/de_lake_csgo.png" width="280" alt="de_lake_csgo"><br><sub>de_lake_csgo</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/de_bank_csgo.png" width="280" alt="de_bank_csgo"><br><sub>de_bank_csgo</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/css_dust2night_go.png" width="280" alt="css_dust2night_go"><br><sub>css_dust2night_go</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="cstrike/metahook/maps/valorant_pearl.png" width="280" alt="valorant_pearl"><br><sub>valorant_pearl</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/valorant_sunset.png" width="280" alt="valorant_sunset"><br><sub>valorant_sunset</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/cs_japansion.png" width="280" alt="cs_japansion"><br><sub>cs_japansion</sub></td>
  </tr>
</table>

---

## What's Inside

- **Unified In-Game Menu (`L`)** — Configure everything in one place with built-in search, light/dark themes, and live **EN / RU** toggle.
- **Modern Graphics & Weather** — Night, sunset, and winter moods, rain/snow, reflections, puddles, god rays, neon grid, and motion blur. Toggle any effect off for extra FPS.
- **Weapon Skins & Knives** — CS:GO / CS2 skins and knives with 3D preview, inspect animation (`F`), and skin rotation. Classic vanilla models stay available (`default`).
- **Custom HUD, Radar & Crosshair** — Clean scoreboard, auto-baked tactical radar, 3D weapon hologram HUD, custom crosshair with follow-recoil & RGB, and CS2-style headshot FX.
- **Extra Game Modes** — Deathmatch (CSDM), Retake, Escalation, Flying Scoutsman, Snowballs, GunGame, and Zeus x27 tag — plus fun hero abilities (Phase, Push, Teleport, Wall, Recall).
- **Smarter Bots (1–100 AI)** — Built-in YaPB bots with smooth difficulty control (1–100), anti-camp behavior, and a local dedicated server so bots don't lag your FPS.
- **36 Maps Included** — 28 main rotation maps (CS:GO, Valorant, winter, and classic maps) + 3 Escalation arenas + 4 Flying Scoutsman maps + `de_dust2_2x2_xmas`.
- **Spectator X-Ray & Demo Recorder** — 3D boxes/skeletons for spectators and automatic POV demo recording with timeline seeking and bookmarks.

---

## Controls

| Key | Action |
|---|---|
| `L` | Open / close the main mod menu |
| `P` | Quick map & mode switcher |
| `F` | Inspect weapon skin |
| `X` | Toggle Spectator X-Ray |
| `Q` / `Shift` / `V` / `Z` / `C` | Abilities (Phase / Push / Teleport / Wall / Recall) |
| `E` / `H` | Toggle third-person view / swap shoulder |
| `F3` / `J` | Demo playback controls / hide demo UI |

*Every key can be changed inside the `L` menu.*

---

## Quick Troubleshooting

<details>
<summary><b>Windows Defender / SmartScreen shows a warning</b></summary>

This is a community mod with unsigned `.dll` plugins (signing isn't used because Windows 11 Smart App Control rejects self-signed DLLs). Click **More info → Run anyway** on `install_windows.bat` or `run_game.vbs`. The installer also automatically unblocks all downloaded files. Always launch the game via **`run_game.vbs`** (or the Desktop shortcut) or **`start_game.bat`**, not `cs16_launcher.exe`.
</details>

<details>
<summary><b>Low FPS or unwanted visual effects</b></summary>

Press **`L`**, go to the **World** tab, and turn off heavy shaders (like *Motion Blur*, *GTAO*, *Bloom*, *God Rays*, or *Weather*) — or turn off the **Master Switch** for classic CS 1.6 speed.
</details>

<details>
<summary><b>The game won't start or crashes immediately</b></summary>

Make sure Steam Counter-Strike 1.6 is on the **default branch** (NOT `steam_legacy`). In Steam: Right-click Counter-Strike → *Properties → Betas → None*. Then run **Verify integrity of game files**, and re-run `install_windows.bat`.
</details>

<details>
<summary><b>Linux / Steam Proton setup</b></summary>

1. Download **`CS16-MetaHook-Full-v1.1.0.zip`** from [Releases](https://github.com/prettyotchim/cs16-metahook-project/releases/latest) and extract it directly into your `Half-Life/` folder (`~/.local/share/Steam/steamapps/common/Half-Life/`).
2. Run:
   ```bash
   chmod +x setup_proton.sh launch_proton.sh cs_menu.sh
   ./setup_proton.sh
   ```
3. In Steam → Counter-Strike → *Properties*:
   - **Compatibility:** Force **Proton Experimental** (or Proton 9.x).
   - **Launch Options:** `"/full/path/to/Half-Life/launch_proton.sh" %command%`
4. Launch the game normally from Steam.
</details>

---

## More Documentation

- **Host a dedicated server (Linux Docker):** [server_docker/README_SERVER.md](server_docker/README_SERVER.md)
- **Automated / AI agent install & update guide:** [docs/AI_AGENT.md](docs/AI_AGENT.md)
- **Build plugins from source:** [BUILD.md](BUILD.md)
- **Changelog & older releases:** [docs/CHANGELOG.md](docs/CHANGELOG.md)

<div align="center">
<sub>Includes community components such as MetaHookSv, <a href="https://github.com/mikkokko/csldr">CSLDR</a>, ReHLDS, ReGameDLL, Metamod-R, AMX Mod X, YaPB, and community maps/assets. Not affiliated with Valve.</sub>
</div>
