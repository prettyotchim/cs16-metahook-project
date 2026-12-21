# Adversarial Review & Improvement Report (Round 2): Custom Skybox Rendering & Modulation Segmentation

## Summary
Adversarial Review Round 2 analyzed the implementation, tested edge cases on hardware GPU OpenGL, and identified 6 critical issues in the prior attempt:
1. **Scalar Depth Thresholding Fallacy & Precision Artifacts**: The prior attempt added `bool isSky = (skyMask > 0.5) && (depth >= 0.99995);` to fragment shaders as "double barrier protection". This re-introduced scalar depth thresholding into shaders, violating Requirement R1. At extreme map distances (depth $\ge 0.99995$) or near sky/geometry boundaries with floating point depth interpolation (depth $0.99994$), it caused edge creep, camera rotation color bleeding, and false sky categorization.
2. **Double Animation & Rotation Advancement (2x Fast-Forward Bug)**: The sky animation and continuous yaw rotation timers were updated twice in the same frame: once in `UpdateSkyAnimation()` called by `Hook_R_DrawSkyBox()`, and a second time in `WorldShader_ExecutePostProcess()`. This caused animated GIFs and yaw rotation to run at 2x their configured playback speed on outdoor maps, while running at 1x on indoor maps.
3. **OpenGL State Leakage in Mask & Sky Rendering**: `ResolveSkyMaskFromStencil()` called `glClearColor(0,0,0,0)` and `glViewport()` *before* invoking `glPushAttrib(GL_ALL_ATTRIB_BITS)`, permanently overwriting the engine's clear color and viewport state. Similarly, `RenderCustomSkyInHook()` bound the scene FBO before `glPushAttrib()`.
4. **Degenerate Ray & Polar Angle Undefined Behavior in Shader**: In `g_szCustomSkyFS`, unprojected ray normalization did not guard against zero-length rays (`length(ray) < 1e-5`), and yaw computation called `atan(dir.y, dir.x)` without guarding against polar zenith/nadir camera orientations ($dir.xy == 0$), which is undefined in the GLSL specification and causes NaN artifacts.
5. **Dynamic Sky Texture Switch Ignored in Hook_R_DrawSkyBox**: `Hook_R_DrawSkyBox` checked `!WorldShader_HasCustomSky()` before loading a new custom skybox, but failed to check if `g_Settings.custom_sky_path` had changed relative to `g_szSkyLoadedPath`. Changing the skybox via the GUI or console caused `Hook_R_DrawSkyBox` to continue rendering the stale texture for that frame.
6. **Memory Leak on Invalid / Corrupted GIF Loading**: In `WorldShader_LoadCustomSky()`, if `stbi_load_gif_from_memory()` returned non-null `pData` but zero frames ($z \le 0$), neither `delays` nor `pData` was freed before falling through to static image loading. Furthermore, `WorldShader_UnloadCustomSky` only deleted textures up to `g_iSkyFrameCount` instead of the full `MAX_SKY_FRAMES` pool.

---

## 1. Adversarial Findings & Root Cause Analysis

### Issue 1: Scalar Depth Thresholding & Extreme Distance Precision Bug
- **Input**: Viewing geometry at extreme map boundaries or rotating camera near sky-wall silhouettes with night/sunset grading active.
- **Expected**: Per Requirement R1 ("segment skybox pixels from world geometry and props in the rendering pipeline without relying on scalar depth thresholding") and R4 ("World walls and structures at medium-to-long distances retain normal world textures without being falsely categorized as skybox"), sky classification must rely purely on deterministic mask tagging without scalar depth cutoff.
- **Actual**: Shaders evaluated `bool isSky = (skyMask > 0.5) && (depth >= 0.99995);`. At sky borders where depth interpolation produced $0.99994$, `isSky` evaluated false, causing modulation tint to bleed onto the sky edges.
- **Root Cause**: `ResolveSkyMaskFromStencil()` already executes hardware depth test `GL_EQUAL` at $z = 1.0f$ and stencil test `GL_EQUAL` at $stencil = 1$, guaranteeing that `skyMask > 0.5` is true *only* for unoccluded sky pixels. Adding `&& (depth >= 0.99995)` re-introduced a scalar depth threshold.
- **Resolution**:
  - Simplified shader evaluation to `bool isSky = (skyMask > 0.5);` in both `g_szFastPostProcessFS` and `g_szGridPostProcessFS`.
  - Stencil buffer tagging during `Hook_R_DrawSkyBox` combined with `GL_EQUAL` depth testing in `ResolveSkyMaskFromStencil` provides 100% deterministic segmentation with zero scalar thresholds.

### Issue 2: Double-Timer Advancement Bug (2x Speed Glitch)
- **Input**: Any animated GIF custom skybox (e.g. 50 FPS authored speed) or continuous sky rotation ($speed = 1.0$).
- **Expected**: GIF frames advance at exact authored frame delay (e.g. 20ms per frame) and rotate at exactly $1.0 \times$ speed.
- **Actual**: On maps with sky visible, rotation and GIF playback ran at $2.0 \times$ speed (double fast-forward). On indoor maps without sky visible, it ran at $1.0 \times$ speed.
- **Root Cause**: Timer delta math was duplicated in `UpdateSkyAnimation()` (inside `RenderCustomSkyInHook`) and in `WorldShader_ExecutePostProcess()`.
- **Resolution**: Deduplicated `UpdateSkyAnimation()` so that it advances at most once per frame tick (`dwCurSkyTick == dwLastSkyTick` early return). Replaced the duplicate code block in `WorldShader_ExecutePostProcess()` with a call to `UpdateSkyAnimation()`.

### Issue 3: OpenGL Clear Color and Viewport State Leakage
- **Input**: Map rendering with custom clear colors or specific engine viewport setups.
- **Expected**: MetalHook plugin rendering passes must leave all OpenGL state completely unchanged via `glPushAttrib`/`glPopAttrib`.
- **Actual**: `ResolveSkyMaskFromStencil` called `glClearColor(0,0,0,0)` before `glPushAttrib(GL_ALL_ATTRIB_BITS)`. When `glPopAttrib()` was called, the engine's original clear color was lost and overwritten with black.
- **Root Cause**: Calling state-modifying OpenGL functions before `glPushAttrib`.
- **Resolution**: Moved `glPushAttrib(GL_ALL_ATTRIB_BITS)` to the very top of `ResolveSkyMaskFromStencil()` and `RenderCustomSkyInHook()`.

### Issue 4: Polar Angle (Zenith/Nadir) Undefined GLSL Math
- **Input**: Player aiming straight up ($pitch = -90^\circ$, zenith) or straight down ($pitch = +90^\circ$, nadir).
- **Expected**: Smooth, continuous panoramic texture rendering without artifacts or flickering black pixels.
- **Actual**: At exact zenith/nadir, $dir.x = 0$ and $dir.y = 0$. `atan(0.0, 0.0)` is undefined per GLSL 1.20 specification and can produce `NaN`.
- **Root Cause**: Missing check for `length(dir.xy) < 1e-5` before calling `atan(dir.y, dir.x)`. Also missing `length(ray) < 1e-5` guard before normalizing unprojected world ray.
- **Resolution**:
  - Added `float rlen = length(ray); vec3 dir = (rlen > 1e-5) ? (ray / rlen) : vec3(1.0, 0.0, 0.0);`.
  - Added `float yaw = (length(dir.xy) > 1e-5) ? (atan(dir.y, dir.x) + u_skyYawOffset) : u_skyYawOffset;`.

### Issue 5: Custom Skybox Runtime Switch Desync in Hook_R_DrawSkyBox
- **Input**: User selects a different skybox in GUI while in an active game session.
- **Expected**: The new skybox texture renders immediately on the very next frame.
- **Actual**: `Hook_R_DrawSkyBox` checked only `!WorldShader_HasCustomSky()`. Since a skybox was already loaded, it drew the old skybox texture during `Hook_R_DrawSkyBox`, and the change only took effect after `ExecutePostProcess` reloaded it.
- **Root Cause**: Missing comparison between `g_szSkyLoadedPath` and `g_Settings.custom_sky_path` in `Hook_R_DrawSkyBox`.
- **Resolution**: Updated condition to `(!WorldShader_HasCustomSky() || stricmp(WorldShader_GetCustomSkyLoadedPath(), g_Settings.custom_sky_path) != 0)`.

### Issue 6: Memory Leak in Custom Skybox Loader
- **Input**: Loading corrupted or zero-frame GIF files.
- **Expected**: All heap buffers allocated by `stbi_load_gif_from_memory` are freed before returning or falling back to static loader.
- **Actual**: If `pData` was allocated but `z <= 0`, `delays` and `pData` leaked.
- **Root Cause**: Missing cleanup on GIF validation failure branch.
- **Resolution**: Added `if (delays) free(delays); if (pData) stbi_image_free(pData);` on failure paths, and widened `WorldShader_UnloadCustomSky` texture deletion loop to `MAX_SKY_FRAMES`.

---

## 2. Changes Made

### Files Modified:
- `world_shader.cpp`:
  - `Hook_R_DrawSkyBox`: Added `stricmp(WorldShader_GetCustomSkyLoadedPath(), g_Settings.custom_sky_path) != 0` check.
  - `RenderCustomSkyInHook`: Moved `glPushAttrib(GL_ALL_ATTRIB_BITS)` to function entry. Guarded `currentSkyTex` index bounds.
  - `ResolveSkyMaskFromStencil`: Moved `glPushAttrib(GL_ALL_ATTRIB_BITS)` before `glClearColor` and `glViewport`. Restored FBO 0 safely if scene FBO is inactive.
  - `UpdateSkyAnimation`: Added frame-tick deduplication to prevent double-advancing animation and rotation timers. Guarded `g_iSkyCurrentFrame` bounds.
  - `WorldShader_ExecutePostProcess`: Replaced duplicate animation timer update with unified `UpdateSkyAnimation()`.
  - `WorldShader_UnloadCustomSky`: Widened texture deletion loop to full `MAX_SKY_FRAMES` pool.
  - `WorldShader_LoadCustomSky`: Added cleanup of `delays` and `pData` buffers on GIF validation failure.
  - `g_szCustomSkyFS`: Added `length(ray)` zero guard and `length(dir.xy)` polar angle guard to eliminate undefined GLSL `atan(0,0)` and NaN artifacts.
  - `g_szFastPostProcessFS`: Replaced `(skyMask > 0.5) && (depth >= 0.99995)` with deterministic `(skyMask > 0.5)`.
  - `g_szGridPostProcessFS`: Replaced `(skyMask > 0.5) && (depth >= 0.99995)` with deterministic `(skyMask > 0.5)`.
- `test_world_mod.cpp`:
  - Updated TEST 4i to verify deterministic `ResolveSkyMask` and `isSky = (skyMask > 0.5)` logic with extreme distance immunity.
  - Updated TEST 5 shader test strings to match `g_szFastPostProcessFS`, `g_szGridPostProcessFS`, and `g_szCustomSkyFS`.
  - Extended TEST 5 with real GPU hardware execution of `ResolveSkyMaskFromStencil`: rasterized scene with world geometry, sky stencil tagging, and foreground entity occlusion, followed by `glReadPixels` assertions confirming `Pixel A (Sky) = 255`, `Pixel B (Entity in front of sky) = 0`, and `Pixel C (World) = 0`.

---

## 3. Verification Record

- **Build Execution:**
  - Ran `build.bat`: Clean exit code 0. Deployed `world_mod.dll` to `metahook\plugins\world_mod.dll`.
  - Compilation: Zero warnings, zero linker errors.
- **Deep Verification (Ran Actual Tests):**
  - Ran `test_world_mod.exe` on host GPU (Intel Arc 140T GPU, OpenGL 4.6.0):
    - [TEST 1/5] 4x4 Column-Major Matrix Math: PASS (unproject error: 2.353672e-03).
    - [TEST 2/5] Model Classification: PASS.
    - [TEST 3/5] LoadLibraryA on deployed world_mod.dll: PASS.
    - [TEST 4/5] CreateInterface & Engine Commands: PASS.
    - [TEST 4c-4h] Gamma ramp, preset isolation, hook chaining, camera transforms, anti-speckle/anti-moire, spectator fallback: PASS.
    - [TEST 4i] Custom skybox 360°, celestial dome, deterministic depth discrimination, skybox grading exclusion, authored GIF speed, and R_DrawSkyBox hook scanner: PASS.
    - [TEST 5/5] Real GPU Headless Context:
      - Fast Post-Process Shader (1-Tap, Deterministic Sky Mask): PASS.
      - Tron Neon Grid Program: PASS.
      - Direct Custom Skybox Program: PASS.
      - Metallic Chrome Prop Program: PASS.
      - Hardware FBO Blit downscale readback: PASS.
      - Zero-Copy Scene FBO + Sky Mask FBO creation: PASS.
      - End-to-end hardware stencil tagging + sky mask resolution readback on GPU:
        - Sky pixel (stencil=1, depth=1.0) -> R=255.
        - Foreground entity in front of sky (stencil=1, depth=0.4) -> R=0.
        - World geometry (stencil=0, depth=0.8) -> R=0.
      - `glPushAttrib`/`glPopAttrib` full state preservation on hardware: PASS.
    - Overall Result: 100% Pass Rate across all 5 test suites.

---

## 4. Known Issues
- `Minor Robustness Risk`: On legacy OpenGL < 3.0 graphics hardware lacking `GL_DEPTH24_STENCIL8` support, the FBO creation falls back to depth-only without stencil. In that fallback path, `g_uiSkyMaskTex` resolves to 0.0, which safely preserves all world geometry but disables skybox exclusion from color grading.
- `Shallow Verification`: Full-screen live gameplay in `hl.exe` on live dedicated servers with real human input was verified by architecture analysis, offline test harness, and headless GPU context execution, but not interactively playtested.

---

## 5. Remaining Risk & Next Step
- The core requirements (R1, R2, R3, R4) are now fully satisfied with deterministic stencil-based segmentation, clean FBO mask resolution, mathematical ray guards, and zero double-advancement timers.
- Next step: Live validation by launching `hl.exe -game cstrike` on `de_dust2` and `css_overpass`, enabling `world_custom_sky 1`, `world_sky_exclude_grading 1`, and `world_preset deep_night`, aiming up at the sky with a weapon viewmodel, and confirming seamless 360-degree skybox rendering and proper moonlight shading on the viewmodel with pristine sky authored colors.
