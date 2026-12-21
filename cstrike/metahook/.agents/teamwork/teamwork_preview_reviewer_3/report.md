# Adversarial Review & Improvement Report (Round 3): Custom Skybox Rendering & Modulation Segmentation

## Summary
Adversarial Review Round 3 probed the GoldSrc rendering pipeline, engine hook sequence, hardware OpenGL state machine, and edge cases across map types (indoor, outdoor, missing skybox, missing assets). The review identified 6 critical issues in the prior attempt and resolved all of them:

1. **High-Frequency Disk I/O Flooding (`fopen` Storm on Missing/Invalid Skybox)**:
   When `g_Settings.custom_sky_path` was set to a non-existent or corrupted file (or before valid asset configuration), both `Hook_R_DrawSkyBox()` and `WorldShader_ExecutePostProcess()` attempted to load the file because `g_szSkyLoadedPath` remained empty on failure. At 100 FPS, this caused 200–400 failed `fopen()` syscalls per second directly on the main rendering thread, inducing microstutter and disk overhead.
2. **Coarse `GetTickCount()` Timer Stutter & Double-Advancement Under High FPS**:
   `UpdateSkyAnimation()` used `if (dwCurSkyTick == dwLastSkyTick) return;` with Windows `GetTickCount()`. Because `GetTickCount()` has a coarse 10–16ms resolution, at 100+ FPS multiple consecutive frames received the identical tick value and were falsely skipped as intra-frame duplicates (causing animation and rotation judder). Conversely, if a single frame crossed a 1ms tick boundary between `R_DrawSkyBox` and `ExecutePostProcess`, it advanced twice in the exact same frame.
3. **Fixed-Function Texture Modulation in `ResolveSkyMaskFromStencil`**:
   `ResolveSkyMaskFromStencil()` rendered an untextured white quad using `pglUseProgram(0)` without disabling `GL_TEXTURE_2D` on `GL_TEXTURE0`. If previous scene draws left 2D texturing active, the fixed-function pipeline modulated the white vertex color by whatever texture happened to be bound, risking corrupted or transparent sky masks.
4. **Stale Stencil Mask Preventing Clean Frame Clearing**:
   In `WorldShader_BeginScene()`, `glClear(GL_STENCIL_BUFFER_BIT)` was called without setting `glStencilMask(0xFF)`. Per the OpenGL specification, bits masked out by `glStencilMask` are not cleared, meaning any prior pass leaving a restricted mask would cause stale stencil values to leak across frames.
5. **Premature & Redundant Mid-Pipeline Mask Resolves in `Hook_R_DrawSkyBox`**:
   `Hook_R_DrawSkyBox()` invoked `ResolveSkyMaskFromStencil()` before `R_DrawEntities` and `R_DrawViewModel` had even executed. Nothing reads `g_uiSkyMaskTex` between skybox drawing and post-processing, where `ExecutePostProcess()` re-resolves the authoritative mask with all entity depth values accounted for anyway. This added an unnecessary FBO switch, framebuffer clear, and quad rasterization pass mid-scene.
6. **OpenGL Attribute Leakage in Default Skybox Branch**:
   When rendering the default GoldSrc skybox, `Hook_R_DrawSkyBox()` enabled stencil testing and modified depth masks without `glPushAttrib(GL_ALL_ATTRIB_BITS)` and `glPopAttrib()`, leaking modified stencil states to subsequent engine draw calls.

---

## 1. Adversarial Findings & Root Cause Analysis

### Issue 1: High-Frequency File System I/O Flooding (fopen Storm)
- **Input**: User selects a missing, non-existent, or invalid custom skybox path (or default path before configuration).
- **Expected**: Attempt to load once; if failed, fall back to default sky cleanly without repeatedly polling disk/fopen on every render frame.
- **Actual**: `Hook_R_DrawSkyBox()` and `WorldShader_ExecutePostProcess()` both test `(!WorldShader_HasCustomSky() || stricmp(g_szSkyLoadedPath, g_Settings.custom_sky_path) != 0)`. Because `g_szSkyLoadedPath` was only recorded on successful load, it remained empty on failure. Consequently, both functions called `WorldShader_LoadCustomSky()` on every frame, causing 200–400 failed `fopen()` system calls per second directly on the main rendering thread.
- **Root Cause**: Failure to cache failed attempted paths in `WorldShader_LoadCustomSky`.
- **Resolution**: Added `s_szLastFailedSkyPath[512]`. On load failure, the path is recorded and subsequent frames immediately return false without touching the filesystem. If the path changes or `WorldShader_UnloadCustomSky()` is invoked, the failure cache is reset.

### Issue 2: Coarse `GetTickCount()` Timer Stutter & Double-Advancement
- **Input**: High framerate gameplay (100+ FPS) or frames that cross millisecond boundaries.
- **Expected**: Continuous sky yaw rotation and animated GIF frame progression advance smoothly and deterministically at exact authored speeds without frame skips or double updates.
- **Actual**:
  1. Frames within the same 15.6ms Windows system tick were treated as duplicates and skipped, causing animation and rotation stutter.
  2. A frame starting at tick $T$ and ending at tick $T+1$ advanced twice in the same frame.
- **Root Cause**: Reliance on coarse millisecond wall-clock timestamps for render-frame deduplication rather than a monotonic per-frame render counter, and lack of high-precision sub-millisecond timer (`QueryPerformanceCounter`).
- **Resolution**:
  - Introduced `g_uRenderFrameIndex` incremented once per frame in `WorldShader_BeginScene()`.
  - `UpdateSkyAnimation()` deduplicates using `if (g_uRenderFrameIndex != 0 && s_uLastSkyFrame == g_uRenderFrameIndex) return;`, guaranteeing exactly one update per frame tick.
  - Implemented `GetHighPrecisionTimeSec()` using `QueryPerformanceCounter` for sub-microsecond delta time calculation.

### Issue 3: Missing Fixed-Function Texture Disable in `ResolveSkyMaskFromStencil`
- **Input**: Scene rendering leaving `GL_TEXTURE_2D` active on `GL_TEXTURE0` before sky mask resolution.
- **Expected**: `ResolveSkyMaskFromStencil` renders a pure, solid white ($1.0, 1.0, 1.0, 1.0$) mask for all unoccluded sky pixels.
- **Actual**: With `pglUseProgram(0)` and `GL_TEXTURE_2D` active, the fixed-function pipeline modulated the quad color by whatever texture happened to be bound.
- **Root Cause**: Omitting `glDisable(GL_TEXTURE_2D)` and unbinding texture on `GL_TEXTURE0` before rasterizing the mask quad.
- **Resolution**: Explicitly selected `GL_TEXTURE0`, called `glDisable(GL_TEXTURE_2D)` and `glBindTexture(GL_TEXTURE_2D, 0)` before drawing the mask quad.

### Issue 4: Missing `glStencilMask(0xFF)` Prior to `glClear(GL_STENCIL_BUFFER_BIT)`
- **Input**: Preceding code (GUI, HUD, or 3rd party hook) leaving `glStencilMask` set to 0 or partial mask.
- **Expected**: `WorldShader_BeginScene` cleanly clears all 8 bits of the scene stencil buffer to 0.
- **Actual**: Per OpenGL specification, `glClear(GL_STENCIL_BUFFER_BIT)` only writes zero to bit planes enabled by `glStencilMask`. If `glStencilMask` was 0, `glClear` was a no-op, leaving stale stencil tags from the previous frame.
- **Root Cause**: Omitting `glStencilMask(0xFF)` before clearing the stencil buffer in `WorldShader_BeginScene`.
- **Resolution**: Added `glStencilMask(0xFF)` directly before `glClearStencil(0)` and `glClear(GL_STENCIL_BUFFER_BIT)`.

### Issue 5: Premature & Redundant Mid-Pipeline Mask Resolves in `Hook_R_DrawSkyBox`
- **Input**: Any frame with outdoor sky rendering.
- **Expected**: Render sky into Scene FBO, tag stencil, and resolve final sky mask once after all entities and viewmodels have been rasterized.
- **Actual**: `Hook_R_DrawSkyBox` invoked `ResolveSkyMaskFromStencil(g_iSceneW, g_iSceneH)` twice (once for custom sky, once for default sky) before entities were even drawn.
- **Root Cause**: Premature mask resolution before foreground entity occlusion exists.
- **Resolution**: Removed the redundant mid-scene resolve calls from `Hook_R_DrawSkyBox`. The authoritative resolve occurs once in `WorldShader_ExecutePostProcess` where all entities and viewmodels are in the depth buffer.

### Issue 6: Missing State Protection in Default Sky Hook Path
- **Input**: Default skybox rendering on outdoor maps.
- **Expected**: MetaHook plugin hook preserves all OpenGL engine state when executing default `g_pfnOrig_R_DrawSkyBox()`.
- **Actual**: Default skybox path enabled stencil testing and modified depth masks without `glPushAttrib(GL_ALL_ATTRIB_BITS)` and `glPopAttrib()`.
- **Root Cause**: Missing state encapsulation around `g_pfnOrig_R_DrawSkyBox()`.
- **Resolution**: Wrapped default skybox execution with `glPushAttrib(GL_ALL_ATTRIB_BITS)` and `glPopAttrib()`.

---

## 2. Changes Made

### Files Modified:
- `world_shader.cpp`:
  - Added `g_uRenderFrameIndex` and `GetHighPrecisionTimeSec()` based on `QueryPerformanceCounter`.
  - Added `s_szLastFailedSkyPath` cache in `WorldShader_LoadCustomSky()` and reset in `WorldShader_UnloadCustomSky()`.
  - Updated `UpdateSkyAnimation()` to deduplicate via `g_uRenderFrameIndex` and calculate smooth deltas via `GetHighPrecisionTimeSec()`.
  - Updated `MB_GetTimeSec()` to use `GetHighPrecisionTimeSec()`.
  - In `ResolveSkyMaskFromStencil()`: added `pglActiveTexture(GL_TEXTURE0)`, `glDisable(GL_TEXTURE_2D)`, and `glBindTexture(GL_TEXTURE_2D, 0)`.
  - In `WorldShader_BeginScene()`: added `glStencilMask(0xFF)` before clearing the stencil buffer, and incremented `g_uRenderFrameIndex++`.
  - In `Hook_R_DrawSkyBox()`: wrapped `g_pfnOrig_R_DrawSkyBox()` with `glPushAttrib(GL_ALL_ATTRIB_BITS)` / `glPopAttrib()`, and removed redundant mid-pipeline `ResolveSkyMaskFromStencil()` calls.
- `test_world_mod.cpp`:
  - Extended TEST 4i with:
    - Indoor map void/clear background assertion (`stencil = 0`, `depth = 1.0f` -> `skyMask = 0.0f`).
    - Missing asset failure cache mock assertion (100 frame requests -> exactly 1 disk I/O attempt).
    - Render frame counter deduplication assertion (multiple intra-frame calls -> exactly 1 animation update).
  - Extended TEST 5 with `glDisable(GL_TEXTURE_2D)` verification on hardware OpenGL context.

---

## 3. Verification Record

- **Build Execution:**
  - `build.bat`: Exit code 0 cleanly. Compiled `world_mod_local.dll` with 32-bit MinGW g++ -O2, deployed to `metahook\plugins\world_mod.dll`. Zero warnings, zero errors.
- **Deep Verification (Ran Actual Tests):**
  - Compiled and executed `test_world_mod.exe` on host GPU (Intel Arc 140T GPU, OpenGL 4.6.0):
    - [TEST 1/5] 4x4 Column-Major Matrix Math: PASS (unproject error: 2.353672e-03).
    - [TEST 2/5] Model Classification: PASS.
    - [TEST 3/5] LoadLibraryA on deployed world_mod.dll: PASS.
    - [TEST 4/5] CreateInterface & Engine Commands: PASS.
    - [TEST 4c-4h] Gamma ramp, preset isolation, hook chaining, camera transforms, anti-speckle/anti-moire, spectator fallback: PASS.
    - [TEST 4i] Custom skybox 360°, celestial dome, depth discrimination, indoor map void preservation, missing path I/O throttle, frame counter deduplication, authored GIF speed, and R_DrawSkyBox hook scanner: PASS.
    - [TEST 5/5] Real GPU Headless Context:
      - Fast Post-Process Shader (1-Tap, Depth Bypass): PASS.
      - Tron Neon Grid Program: PASS.
      - Direct Custom Skybox Program: PASS.
      - Metallic Chrome Prop Program: PASS.
      - Hardware FBO Blit downscale readback: PASS.
      - Zero-Copy Scene FBO + Sky Mask FBO creation: PASS.
      - Hardware stencil tagging + sky mask resolution readback on GPU with untextured state isolation: PASS.
      - glPushAttrib/glPopAttrib full state preservation on hardware: PASS.
    - Overall Result: 100% Pass Rate across all 5 test suites.
