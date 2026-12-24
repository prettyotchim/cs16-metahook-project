# World Mod & Master Menu — Next-Gen Shader Pipeline Context

**Last Updated:** 2026-12-23
**Engine:** GoldSrc HL25 (`hw.dll` 3,598,176 bytes, SHA256 `9BA9A2DB5E07598FD59AFA35507A98C86162E4E15B3835177B78C11842CD2295`)
**GPU Verified:** Intel(R) Arc(TM) 140T GPU (16GB), OpenGL 4.6.0 - Build 32.0.101.9175 (GLSL 4.60 Compatibility Profile)

---

## 1. Deployed Binaries (Local Build + Atomic Copy + `Unblock-File`, `NotSigned`)
- `cstrike\metahook\plugins\world_mod.dll` (`979,859` bytes, `Status=NotSigned`)
- `cstrike\metahook\plugins\master_menu.dll` (`1,784,622` bytes, `Status=NotSigned`)

---

## 2. Architecture & Modified Modules (`cstrike\metahook\source\world_mod\`)

- **`world_studio.h` / `world_studio.cpp` — Smooth Normals (`R1`), `csldr` GPU Fastpath & `.mdl` Chrome (`R2`):**
  - **Primary Fast Path (`studio_fastpath = 1`):** Keeps `csldr` (`cstrike\cl_dlls\client.dll`) GPU VBO skinning active via multi-string `Hook_glShaderSource` + `s_AugmentedShaders` / `glGetAttachedShaders` tracking in `Hook_glLinkProgram` + `Hook_glUseProgram` + `studio_config_flush` on init. Injects smooth GPU-skinned `normal_anim` (`v_wm_viewNorm = normalize(gl_NormalMatrix * normal_anim)`) into `csldr` shaders, guarded by `#if (LIGHTING_MODE != LIGHTING_MODE_GLOWSHELL) && (LIGHTING_MODE != LIGHTING_MODE_ADDITIVE)` and `GL_TEXTURE_ENV_MODE != GL_COMBINE` (`spec_xray` ghost/silhouette protection).
  - **Fallback Path (`R_GLStudioDrawPoints` RVA `0x1F4B60`, `studio_fastpath == 0` / `<100` polys):** Tracks active `mstudiomodel_t*` via `StudioSetupModel` (validated against `g_psubmodel`), caches position-welded smooth bone-local normals per submodel, and emits true `glNormal3fv` in hooked `glVertex3f` / `glVertex3fv` using `g_pvtransverts` + `StudioGetBoneTransform()` (eliminating `dFdx/dFdy` flat triangle faceting).
  - **Targets & Defaults:** `wm_chrome_weapons` defaults to `1` (dropped/world weapons + `.mdl` props via `wm_chrome_props`). `wm_skin_light` applies Rim-Light + Specular by default only to 1st-person hands/weapon (`isViewModel`), with optional `wm_skin_light_players` (default `0`) for players/world weapons. Early-exits `DispatchStudioDraw` before `glGetTexEnviv` when disabled.

- **`world_shader.h` / `world_shader.cpp` — Scene FBO, BSP/Map Chrome (`R2`), Bypass, `GL_RGBA8`/HDR, Indoor-Safe Puddles SSR & Sky-Guarded Motion Blur (`R4`):**
  - **Indoor-Safe Puddles SSR & Motion Blur Sky Fringe Fix (`de_aztec`):** Passes `u_hasSky` (`g_bSkyDrawnThisFrame`) to `g_szFastPostProcessFS` / `g_szGridPostProcessFS`; Wet Floor / Puddles SSR tracks `hitGeom` and `hitSky` separately so indoor tunnels and screen edges fade smoothly into local wet ambient instead of leaking bright outdoor blue sky. Motion Blur (`g_szMotionBlurFS`) binds `g_uiSceneDepthTex` on `GL_TEXTURE1`, skips sky samples when blurring foreground walls, uses premultiplied alpha (`GL_ONE, GL_ONE_MINUS_SRC_ALPHA`) for half-res compositing, and `u_sharpen` skips sky/wall silhouettes — eliminating raw BSP skybox (e.g. `doom1`) cyan/blue halos on stone wall edges.
  - **BSP Brush & Map Chrome (`R2`):** Hooks `hw.dll` `R_DrawBrushModel` (RVA `0x249960`) to stencil-tag opaque brush entities (`0x04`). Multi-channel `ResolveSkyMaskFromStencil` resolves `0x01 -> R` (sky with depth `0.9976f` + `GL_LEQUAL`), then disables `GL_DEPTH_TEST` to resolve `0x04 -> G` (brushes), `0x08 -> B` (viewmodel), and `0x02 -> A` (water). In `g_szFastPostProcessFS` & `g_szGridPostProcessFS`, `wm_chrome_brushes` applies full crisp metallic Chrome on `isBrush`, while `wm_chrome_world` applies a balanced metallic/glossy Fresnel sheen on static map geometry (`skyMask.a < 0.5 && skyMask.b < 0.5`).
  - **Zero-Overhead Bypass & `ch_mb_enable` Fix (`R4`):** Properly syncs `ch_mb_enable`, `ch_mb_strength`, `ch_mb_center_focus`, `ch_mb_deadzone`, `ch_mb_samples`, `ch_mb_half_res`, `ch_mb_keep_weapon`, and `ch_mb_movement` independently of `wm_enable`, and omits studio-only `skin_light`/`props_chrome` from triggering Scene FBO — delivering 100% zero-overhead Scene FBO bypass (`CaptureEngineFramebuffers` skipped) when FBO effects are OFF.
  - **Dynamic `GL_RGBA8` vs `GL_RGBA16F` & Motion Blur Ping-Pong (`R4`):** Allocates Scene, Motion Blur Ping-Pong, and Downscale FBOs as lightweight `GL_RGBA8` when `wm_bloom == 0` (or `wm_enable == 0`), switching to `GL_RGBA16F` only when `wm_bloom == 1`. Full-res Motion Blur pre-attaches `g_uiSceneDepthTex` to both ping-pong FBOs (zero per-frame `glFramebufferTexture2D`); `ch_mb_half_res` / 3K+ renders to dedicated `g_uiMBHalfFBO` (`mbW x mbH`) with `g_pfnOrig_glViewport` + alpha composite.
  - **3-Mode 3K+ Auto-Downscale (`wm_3k_autoscale`, default `2`) & FOV Matrix Fix (`R3`/`R4`):**
    * `0 = Off (Native 3K)`, `1 = Heavy Buffers Only (PostFX + Water + MB)`, `2 = Full 3D Scene + Buffers (Max FPS)` using `InlineHook` on `opengl32.dll!glViewport` (`Hook_glViewport` scaling only when `g_bSceneFBOActive && GL_DRAW_FRAMEBUFFER_BINDING == g_uiSceneFBO`), internal `g_pfnOrig_glViewport` calls, and explicit `g_pfnOrig_glViewport(0, 0, nativeW, nativeH)` **after `glPopAttrib()`** on presentation so HUD, Crosshair, and `[F4]` stay crisp native 3K.
    * `BuildAnalyticalInvViewProj` now reads `default_fov` + `gl_widescreen_yfov` when `R_DrawSkyChain` (RVA `0x2513C0`) is skipped.

- **`world_postfx.h` / `world_postfx.cpp` — GTAO Artifact Fix (`R3`) & 3K PostFX Scaling (`R4`):**
  - Keeps `WorldPostFX_Execute` header signature unchanged (querying `WorldShader_GetSceneWidth/Height` & `WorldShader_GetViewMatrix` directly).
  - Fixes `g_szGTAOFS` & `g_szGTAOBlurFS` static screen artifact: `SnapTexelUV` snaps all `GL_NEAREST` depth/skyMask taps in both shaders to exact full-res texel centers, normalizes occlusion by `validDirs` + smooth `borderFade`, guards `offClip.w > 0.1`, uses `u_camRight` tangent basis, and rejects compressed viewmodel depth (`<= 0.35` / `skyMask.b > 0.5`) across center, neighbor (`dL/dR/dD/dU`), and all horizon ray samples.
  - Caps PostFX internal base resolution (`fxW x fxH` -> half-res GTAO/GodRays/Bloom[0]) on 3K+ displays when `wm_3k_autoscale >= 1`.

- **`world_water.h` / `world_water.cpp` — Water Step Ripples, `func_water` Filtering & Indoor-Safe Water SSR (`R4`):**
  - **`func_water` Double-Sided Z-Fighting & Indoor Water Fix (`de_aztec`):** `Hook_EmitWaterPolys` reads `msurface_t::plane` (`SURF_PLANEBACK`-aware `nz`), skips vertical box side/internal seam faces (`|nz| < 0.5`), and skips opposite-side coplanar faces relative to camera height (`camAbove` vs `direction`/`nz`), reinforced by a `discard` guard in `g_szWaterFS` and gradient norm clamping (`<= 0.62`) — eliminating the solid-blue Z-fighting triangles on `de_aztec`'s `func_water`. Water SSR tracks `ssrSawSky` + `u_hasSky` + `bedLum` so dark tunnels and screen edges fall back to dark water ambient instead of bright blue sky, and shoreline foam/sun glints attenuate smoothly by local lighting.
  - Early-outs `WorldWater_UpdateRipples` when water/foam/master disabled; throttles/caches `PM_PointContents` & `EstimateWaterSurfaceZ`.
  - Passes compacted active ripples + `u_rippleCount` (`0..16`) with early-break loop + Voronoi gating in `g_szWaterFS`, uploads ripple uniforms once per frame, removes ~20/surface `glGet*`/`glIsEnabled` stalls in `Hook_EmitWaterPolys` (RVA `0x2505F0`), uses dynamic `GL_RGBA8` vs `GL_RGBA16F` refraction texture, and downscales `g_uiWaterSnapshotFBO` on 3K+ when `wm_3k_autoscale >= 1`.

- **`world_weather.h` / `world_weather.cpp` & `world_weather_audio.h` / `world_weather_audio.cpp` — GPU Atmospheric Weather v2 & WinMM Ambient Audio (Phase 8B):**
  - **Post-Sky 4-Layer Volumetric 3D Shells (`WorldWeather_RenderOverlay`):** Renders 4 concentric wind-tilted tapered 3D cylinder shells (`RainShell` at 580/275/125/52u, `SnowShell` at 520/245/112/44u, 2 parallax sub-layers per shell = 8 depth planes) AFTER `EvalProceduralSky` and fog inside `WorldShader_ExecutePostProcess`, manually depth-tested against `g_uiSceneDepthTex` (`fragDepth <= sceneDepth`) and viewmodel-masked via `skyMask.b` — visible cleanly across the entire skybox while clipping behind walls/crates/hands.
  - **Top-Down `96x96 GL_RG32F` (`GL_NEAREST`) Roof Height Map (`24u` step, `PM_STUDIO_IGNORE`):** BSP leaf scan top-down + upward sky verification + downward `PM_STUDIO_IGNORE` surface ray stores true physical `surfaceZ` (zero `-8192` linear bleed, catches `func_wall`/`func_door` roofs & narrow rooms like `de_dust2` Long Doors).
  - **Storm & Winter Atmosphere + Clean Snow Cover (`world_shader.cpp`):** Brooding dark storm sky with forked jagged lightning bolts, `-36%` overcast storm darkening + outdoor wet surface darkening/Fresnel sheen, built-in storm mist & blizzard whiteout haze, automatic harmonization with user's World Fog color & God Rays attenuation, powdery FBM snow cover with zero square artifacts and puddle glare suppression (`puddleMask *= 1 - snowMask * 0.92`), controlled by `wm_weather_atmosphere`.
  - **Post-Sky Crisp Edge Lens Droplets (`WorldWeather_RenderLensDrops`):** Samples the FINAL sky-replaced/graded `g_uiDownscaleColorTex` (zero raw-skybox blue ovals; clear crosshair center `r < 0.46`).
  - **WinMM `waveOut` Ambient Stereo Mixer (`-lwinmm`):** RMS-normalized `rain.wav`, `wind.wav`, `thunder_clap.wav` + `tanh` soft limiter + `sqrt(volume)` curve (~3x louder ceiling), 1-pole IIR low-pass indoor muffling, synchronized stereo thunder, auto-mute on focus loss / disconnect / weather off.

- **`world_mod.h` / `world_mod.cpp` & `plugins.cpp` & `gl_framework.h` & `build.bat`:**
  - Updated `WorldModSettings` defaults (`chrome_apply_weapons=true`, `chrome_apply_brushes=true`, `chrome_apply_world=true`, `skin_light_players=false`, `auto_3k_scale=2`), INI load/save, symmetric `Cmd_WMReset_WorldMod`, and hook wiring.

---

## 3. Unified Menu Integration (`cstrike\metahook\source\master_menu\`)
- **`master_menu.cpp`:** Registered, persisted (`SyncWorldModIni`), and wired (`Cmd_WMReset`) new/updated SSOT CVars: `wm_chrome_weapons` (`1`), `wm_chrome_brushes` (`1`), `wm_chrome_world` (`1`), `wm_skin_light_players` (`0`), `wm_3k_autoscale` (`2`), `wm_render_scale`, `ch_mb_*`, and all 15 `wm_weather_*` CVars.
- **`master_menu_gui.cpp`:** Tab **«Мир» (`[F4]`)** (9 subtabs):
  - *Атмосфера & Пресеты:* `wm_3k_autoscale` 3-mode selector and `wm_render_scale` selector.
  - *Материалы & Шейдеры:* `wm_chrome_brushes`, `wm_chrome_world`, `wm_skin_light_players`.
  - *Погода (Дождь/Снег) (SubTab 8):* 1-click presets (`Выкл`, `Лёгкий дождь`, `Ливень + Гроза`, `Снегопад`, `Метель`), precipitation/wind/roof-clip controls, lens drops, lightning, dynamic snow cover, and ambient weather audio controls.

---

## 4. Verification Status
- **Gate 1 PASS (`exit 0`):** **36/36** GLSL shaders compiled & **21/21** programs linked on Intel Arc 140T OpenGL 4.6 Compatibility context (including 24 `world_mod` shaders + 6 `csldr` `#version 120`/`150` augmented variants); **24/24** FBO probes `GL_FRAMEBUFFER_COMPLETE` (`GL_RGBA8`, `GL_RGBA16F`, `GL_R8`, `GL_DEPTH24_STENCIL8` at `2880x1800`, `1920x1200`, `1280x800`, `640x400`); 100% CVar/UI/INI/Reset parity; all 5 `hw.dll` RVAs uniquely matched; `InlineHook(opengl32!glViewport)` verified; both DLLs `NotSigned`; zero new `.exe`; `steam_api.dll` & `hw.dll` untouched.
- **Gate 2 PASS:** All reviewers & challengers passed.
- **Verification & Spec Archive:** `C:\Users\Pavel\.gemini\antigravity\scratch\teamwork\e56d595e-08d8-4244-ab50-0f1610c41621\.agents\teamwork\orchestrator\` (`SPEC.md`, `GATE_RESULT.md`).
