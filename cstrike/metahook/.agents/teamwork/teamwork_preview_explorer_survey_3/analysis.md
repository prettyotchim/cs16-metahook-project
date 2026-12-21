# Technical Analysis: World Module Synchronization, Motion Blur Separation, Maps Overhaul, Match & CSDM Management (R4, R6, R7)

## Overview & Scope
This investigation analyzes three critical functional areas of the MetaHook CS2 Luxury Master Menu (`master_menu.dll`) and its interplay with the reference engine plugin `world_mod.dll` and the CSDM server module `csdm_core.sma`:
1. **Requirement R4**: World presets, cvar registration, color grading slider bounce-back mechanism, and complete motion blur decoupling from world darkening/night mode.
2. **Requirement R6**: Maps tab overhaul, texture preview loading from `cstrike/metahook/maps/*.png`, removal of redundant buttons, and direct 1-click map changing via `amx_csdm_change_map`.
3. **Requirement R7**: Match and CSDM management controls (`csdm_bot_add`, `csdm_bot_kick`, `csdm_bot_kickall`), authoritative weapon loadout selection (`csdm_set_primary`, `csdm_set_secondary`), GunGame mode toggle (`csdm_set_gungame 1/0`), and removal of extraneous wordy text (`[VIP]`, long paragraphs).

---

## 1. Requirement R4: World Module Synchronization & Motion Blur Separation

### 1.1 The Slider & Checkbox "Bounce-Back" Phenomenon
#### Direct Observations
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp`:
  - Lines 108–116:
    ```cpp
    static float GetCVarFloat(const char* name, float defVal = 0.0f)
    {
        if (gEngfuncs.pfnGetCvarPointer)
        {
            cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
            if (cv) return cv->value;
        }
        return defVal;
    }
    ```
  - Lines 128–132:
    ```cpp
    static void SetCVarFloat(const char* name, float val)
    {
        if (gEngfuncs.Cvar_SetValue)
            gEngfuncs.Cvar_SetValue(name, val);
    }
    ```
  - Lines 920–938:
    ```cpp
    float sat = GetCVarFloat("wm_saturation", 1.25f);
    if (ImGui::SliderFloat("Насыщенность (Vibrance)", &sat, 0.0f, 3.0f, "%.2fx"))
        SetCVarFloat("wm_saturation", sat);

    float cont = GetCVarFloat("wm_contrast", 1.15f);
    if (ImGui::SliderFloat("Контраст", &cont, 0.5f, 2.0f, "%.2fx"))
        SetCVarFloat("wm_contrast", cont);
    ```
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod`:
  - `world_mod.cpp`, `world_mod_gui.cpp`, and `world_shader.cpp` were searched for `wm_saturation`, `wm_contrast`, `wm_brightness`, `wm_grading`, etc.
  - **Result**: Zero occurrences found in `world_mod`. `world_mod` NEVER registers any `wm_*` cvars!
  - `world_mod` relies solely on an internal global struct `WorldModSettings g_Settings` (defined in `world_mod.h` lines 52–114) and loads from `cstrike/metahook/configs/world_mod.ini`.

#### Mechanism of the Failure
1. When `master_menu` calls `GetCVarFloat("wm_saturation", 1.25f)`, `gEngfuncs.pfnGetCvarPointer("wm_saturation")` returns `NULL` because no plugin ever registered `wm_saturation` with the GoldSrc engine.
2. Therefore, `GetCVarFloat` returns the fallback value `1.25f` every frame.
3. When the user interacts with the slider, `ImGui::SliderFloat` updates `sat` and triggers `SetCVarFloat("wm_saturation", sat)`.
4. Inside the GoldSrc engine, `Cvar_SetValue` looks up the cvar by name. Because the cvar does not exist, it does nothing.
5. On the very next render frame (~10 ms later), `GetCVarFloat("wm_saturation", 1.25f)` is called again. Since the cvar still does not exist, it returns `1.25f`.
6. The slider immediately reverts to `1.25f`, producing the user-visible "bounce-back" or reset.
7. The exact same failure occurs for all `wm_*` checkboxes (`wm_grading`, `wm_night`, `wm_sunset`, `wm_asphalt`, `wm_neon_grid`, `wm_chrome`, `wm_fast_sharpen`).

---

### 1.2 World Presets Corruption & Missing Commands
#### Direct Observations
- In `master_menu_gui.cpp` lines 891–905:
  ```cpp
  const char* presets[] = {
      "CS2 Clean", "Глубокая ночь", "Закат / Golden", "Нуар (B&W)",
      "Асфальт Dark", "Cyberpunk 2077", "Synthwave 80s"
  };

  for (int i = 0; i < 7; i++)
  {
      if (ImGui::Button(presets[i], ImVec2((availW - 60.0f * scale) / 7.0f, 32.0f * scale)))
      {
          char cmd[64];
          snprintf(cmd, sizeof(cmd), "wm_preset %d", i + 1);
          ExecCmd(cmd);
      }
      if (i < 6) ImGui::SameLine();
  }
  ```
- In `world_mod.h` lines 7–18:
  ```cpp
  enum ColorGradingPreset
  {
      PRESET_CUSTOM = 0,
      PRESET_CS2_CLEAN,      // 1
      PRESET_CYBERPUNK,      // 2
      PRESET_NOIR,           // 3
      PRESET_SUNSET,         // 4
      PRESET_DEEP_NIGHT,     // 5
      PRESET_ASPHALT_DARK,   // 6
      PRESET_SYNTHWAVE80S,   // 7
      PRESET_COUNT
  };
  ```
- Two severe bugs were discovered:
  1. **Missing Command**: Neither `master_menu` nor `world_mod` registered the console command `wm_preset` or `wm_reset`. Executing `wm_preset <n>` yielded "Unknown command: wm_preset" in the game console.
  2. **Index Mismatch**: The button array indices `(i + 1)` in `master_menu_gui.cpp` were completely desynchronized from the actual enum in `world_mod.h`:
     - Button 1: "Глубокая ночь" sent `wm_preset 2` (`PRESET_CYBERPUNK`)!
     - Button 2: "Закат / Golden" sent `wm_preset 3` (`PRESET_NOIR`)!
     - Button 3: "Нуар (B&W)" sent `wm_preset 4` (`PRESET_SUNSET`)!
     - Button 4: "Асфальт Dark" sent `wm_preset 5` (`PRESET_DEEP_NIGHT`)!
     - Button 5: "Cyberpunk 2077" sent `wm_preset 6` (`PRESET_ASPHALT_DARK`)!

---

### 1.3 Motion Blur Coupling with World Darkening / Night Mode
#### Direct Observations
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\world_shader.cpp`:
  - Lines 1967–1976 (`WorldShader_BeginScene`):
    ```cpp
    bool anyLightingActive = g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable;
    bool anyGradingActive = g_Settings.grading_enable;
    bool gridActive = g_Settings.neon_grid_enable;
    bool mbActive = WorldShader_IsMotionBlurEnabled();

    if (!g_Settings.master_enable && !mbActive)
        return;

    if (!anyLightingActive && !anyGradingActive && !gridActive && !mbActive)
        return;
    ```
  - Lines 2007–2012 (`WorldShader_ExecutePostProcess`):
    ```cpp
    bool anyLightingActive = g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable;
    bool anyGradingActive = g_Settings.grading_enable;
    bool gridActive = g_Settings.neon_grid_enable;
    bool mbActive = WorldShader_IsMotionBlurEnabled();

    if ((!g_Settings.master_enable && !mbActive) || (!anyLightingActive && !anyGradingActive && !gridActive))
    {
        // Passthrough blit branch
        ...
        return;
    }
    ```
  - Lines 2211–2214:
    ```cpp
    pglUniform1i(u_loc_fast_nightEnable, g_Settings.night_enable ? 1 : 0);
    pglUniform1f(u_loc_fast_nightDarkness, g_Settings.night_darkness);
    pglUniform3f(u_loc_fast_nightTint, g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
    pglUniform1f(u_loc_fast_nightGlowBoost, g_Settings.night_glow_boost);
    ```
- In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\configs\world_mod.ini`:
  - Lines 6–10:
    ```ini
    [Lighting]
    night_enable=1
    night_darkness=0.790
    night_tint=0.220,0.320,0.580
    night_glow_boost=1.500
    ```
    and `master_enable=0`.

#### Mechanism of the Darkening Bug
1. `cstrike/metahook/configs/world_mod.ini` stored `night_enable=1` and `night_darkness=0.790`.
2. When the user was playing without motion blur, `master_enable=0` and `mbActive=false`. Thus, line 1972 returned immediately, keeping the vanilla 3D renderer active.
3. As soon as the user enabled Motion Blur in `master_menu` (`ch_mb_enable 1`):
   - `mbActive` became `true`.
   - `WorldShader_BeginScene` passed the check and bound `g_uiSceneFBO`.
   - `WorldShader_ExecuteMotionBlur` ran in `HUD_DrawTransparentTriangles`.
   - In `WorldShader_ExecutePostProcess`, `(!g_Settings.master_enable && !mbActive)` was `FALSE` (since `mbActive` is true).
   - In addition, because `g_Settings.night_enable` was `1`, `anyLightingActive` was `TRUE`, making `(!anyLightingActive && !anyGradingActive && !gridActive)` `FALSE`.
   - Because neither condition was met, the code bypassed the clean passthrough blit!
   - It executed `g_uiFastPostProcessProgram` with `nightEnable = 1` and `nightDarkness = 0.790`!
   - Result: Enabling motion blur unexpectedly plunged the entire game world into dark night mode.

#### Concrete Decoupling Fix
1. In `world_shader.cpp`, guard all lighting and grading flags with `g_Settings.master_enable`:
   ```cpp
   bool anyLightingActive = g_Settings.master_enable && (g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable);
   bool anyGradingActive = g_Settings.master_enable && g_Settings.grading_enable;
   bool gridActive = g_Settings.master_enable && g_Settings.neon_grid_enable;
   bool mbActive = WorldShader_IsMotionBlurEnabled();
   ```
2. When only Motion Blur is active (`mbActive && !anyLightingActive && !anyGradingActive && !gridActive`):
   Execute the clean passthrough blit to screen without any post-process lighting shader.
3. In `world_shader.cpp` shader uniform assignments, pass `0` whenever `!g_Settings.master_enable`:
   ```cpp
   pglUniform1i(u_loc_fast_nightEnable, (g_Settings.master_enable && g_Settings.night_enable) ? 1 : 0);
   pglUniform1i(u_loc_fast_sunsetEnable, (g_Settings.master_enable && g_Settings.sunset_enable) ? 1 : 0);
   pglUniform1i(u_loc_fast_asphaltEnable, (g_Settings.master_enable && g_Settings.asphalt_enable) ? 1 : 0);
   pglUniform1i(u_loc_fast_gradingEnable, (g_Settings.master_enable && g_Settings.grading_enable) ? 1 : 0);
   ```
4. In `cstrike/metahook/configs/world_mod.ini`, fix `night_enable=0`.

---

## 2. Requirement R6: Maps Module Overhaul

### 2.1 Texture Preview Loading
- Map screenshots reside in `cstrike/metahook/maps/*.png` (31 high-quality 16:9 thumbnails).
- `stb_image.h` is already located at `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\stb_image.h`.
- In `master_menu_gui.cpp`, map texture loading is implemented via an on-demand texture cache:
  ```cpp
  #define STB_IMAGE_IMPLEMENTATION
  #include "stb_image.h"

  static std::map<std::string, GLuint> s_MapTextureCache;

  static GLuint GetMapThumbnail(const char* mapName)
  {
      auto it = s_MapTextureCache.find(mapName);
      if (it != s_MapTextureCache.end())
          return it->second;

      char path[260];
      snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.png", mapName);

      int w = 0, h = 0, comp = 0;
      stbi_set_flip_vertically_on_load(false);
      unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
      if (!data)
      {
          snprintf(path, sizeof(path), "cstrike/overviews/%s.bmp", mapName);
          data = stbi_load(path, &w, &h, &comp, 4);
      }

      if (!data)
      {
          s_MapTextureCache[mapName] = 0;
          return 0;
      }

      GLuint texId = 0;
      glGenTextures(1, &texId);
      glBindTexture(GL_TEXTURE_2D, texId);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
      stbi_image_free(data);

      s_MapTextureCache[mapName] = texId;
      return texId;
  }
  ```

### 2.2 Removal of Redundant Buttons & 1-Click Map Change
- In `master_menu_gui.cpp` lines 1418–1428:
  - Button `[+] Сменить` and button `Ротация` are eliminated.
  - The entire card area is converted into a single interactive button via `ImGui::InvisibleButton("MapCardHit", ImVec2(cardW, cardH))`.
  - The card top displays the 16:9 thumbnail via `dl->AddImageRounded`.
  - The card bottom displays a sleek title banner with the map name.
  - When hovered, the card highlights with a luxury cyan/gold CS2 border.
  - When clicked:
    ```cpp
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "amx_csdm_change_map \"%s\"", mapName);
    ExecCmd(cmd);
    MasterMenu_Close();
    ```
  - This directly triggers the server's authoritative `cmd_change_map` handler in `csdm_core.sma` line 202 and line 2606.

---

## 3. Requirement R7: Match & CSDM Management Fixes

### 3.1 CSDM Server Commands in `csdm_core.sma`
An analysis of `c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\addons\amxmodx\scripting\csdm_core.sma` revealed:
1. **Bot Spawn**:
   - `register_clcmd("csdm_bot_add", "Cmd_BotAdd_Ext");` (line 242)
   - Function (line 1209): `server_cmd("yb add^n"); server_cmd("bot_add^n");`
   - In `master_menu_gui.cpp` line 1456, `bot_add` was issued instead of `csdm_bot_add`.
2. **Bot Kick**:
   - `csdm_bot_kick` (line 243) -> `yb kick` + `bot_kick`
   - `csdm_bot_kickall` (line 244) -> `yb kickall` + `bot_kickall`
   - In `master_menu_gui.cpp`, `bot_kick` was issued twice for both single kick and kick all.
3. **GunGame Toggle**:
   - `register_clcmd("csdm_set_gungame", "Cmd_SetGunGame_Ext");` (line 236)
   - Takes integer argument `0` or `1`: `SetArmsRaceMode(bAR);` (line 1201)
   - In `master_menu_gui.cpp` line 1468:
     - Checkbox label contained `"[VIP] Режим Gun Game: автоматическая выдача оружия за фраги"`.
     - Read/wrote dummy cvar `"mm_gungame"`.
     - Never executed `csdm_set_gungame 1/0`.
     - Checkbox constantly un-checked itself every frame.
4. **Weapon Loadouts**:
   - `register_clcmd("csdm_set_primary", "Cmd_SetPrimary_Ext");` (line 232)
   - `register_clcmd("csdm_set_secondary", "Cmd_SetSecondary_Ext");` (line 233)
   - Valid Primary Weapon Indices (line 133):
     - `0`: M4A1 (`weapon_m4a1`)
     - `1`: AK-47 (`weapon_ak47`)
     - `2`: AWP (`weapon_awp`)
     - `3`: Scout (`weapon_scout`)
     - `4`: FAMAS (`weapon_famas`)
     - `5`: MP5 (`weapon_mp5navy`)
     - `6`: M3 Super90 (`weapon_m3`)
   - Valid Secondary Weapon Indices (line 136):
     - `0`: Desert Eagle (`weapon_deagle`)
     - `1`: USP (`weapon_usp`)
     - `2`: Glock 18 (`weapon_glock18`)
   - In `master_menu_gui.cpp` lines 1481–1512:
     - Arbitrary non-matching weapons were listed ("Galil", "SG-552", "AUG").
     - Buttons executed `give weapon_*`, which fails on dedicated CSDM servers without cheats enabled.
     - Did not indicate the active selection.

---

## 4. Synthesis of Proposed Changes

### Target 1: `master_menu`
- **File**: `source/master_menu/master_menu_gui.cpp`
  - Register all `wm_*` cvars via `RegisterCVar` so `GetCVarFloat`/`SetCVarFloat` reference valid engine variables.
  - Implement `LoadMapTexture` using `stb_image.h` to render PNG thumbnails in map cards.
  - Replace button-based map change with 1-click card click: `amx_csdm_change_map "%s"` and `MasterMenu_Close()`.
  - Fix bot command buttons: `csdm_bot_add`, `csdm_bot_kick`, `csdm_bot_kickall`.
  - Fix GunGame checkbox: label `"Режим Gun Game (Гонка вооружений)"`, remove `"[VIP]"`, execute `csdm_set_gungame %d`.
  - Fix weapon buttons: map 7 primary weapons and 3 secondary weapons to `csdm_set_primary %d` and `csdm_set_secondary %d`, highlighting active loadout.
  - Set card heights to auto-fit (`0.0f`) and replace `ImGuiWindowFlags_AlwaysVerticalScrollbar` with `ImGuiWindowFlags_NoScrollbar`.

### Target 2: `world_mod`
- **File**: `source/world_mod/world_shader.cpp`
  - Guard all lighting and grading flags with `g_Settings.master_enable`.
  - In `WorldShader_ExecutePostProcess`, if no world lighting/grading is active, execute passthrough blit so Motion Blur does not trigger darkening.
- **File**: `source/world_mod/world_mod.cpp` & `world_mod_gui.cpp`
  - Register `wm_*` cvars and sync them with `g_Settings` every frame.
  - Register `wm_preset` and `wm_reset` engine commands.
- **File**: `cstrike/metahook/configs/world_mod.ini`
  - Fix `night_enable=0`.
