# Adversarial Review & Improvement Report: Custom Skybox Rendering & Modulation Segmentation

## Summary
Adversarial review of `world_mod` identified and fixed three critical issues in the prior attempt:
1. **Foreground Entity & Viewmodel False Skybox Classification**: When models (player characters, first-person weapon viewmodels, dropped weapons) overlapped the sky, the post-processing shader erroneously treated them as skybox pixels and excluded them from night/sunset/asphalt modulation (causing daytime-bright glowing player models against night skies, or split-modulation weapon viewmodels).
2. **Missing Camera Matrix Capture on Default Skybox**: `WorldShader_CaptureCameraMatrices()` was called only inside `RenderCustomSkyInHook()` and `HUD_DrawTransparentTriangles()`. When default map skybox was rendered, camera matrices were not captured at `Hook_R_DrawSkyBox()`.
3. **Ray Reconstruction Denominator Guard & UV Clamping**: In `g_szCustomSkyFS`, perspective unproject division `worldH.xyz / worldH.w` lacked a zero-guard against degenerate clipping boundaries, and `pitch` / `dome UV` lacked strict $[0.0, 1.0]$ bounds clamping.

All defects were resolved in `world_shader.cpp`, automated verification tests were expanded in `test_world_mod.cpp`, and both compilation (`build.bat`) and hardware GPU tests (`test_world_mod.exe`) passed with 100% success.

---

## 1. Adversarial Findings & Root Cause Analysis

### Issue A: Foreground Entity Occlusion False-Positive in Skybox Mask
- **Input**: First-person weapon viewmodel or player character model standing or aiming against the skybox.
- **Expected**: Per Requirement R3 ("world post-processing shaders ... must apply strictly to world geometry and models while leaving skybox pixels completely unaffected"), models and viewmodels in front of the sky must receive world modulation (night tint, sunset warmth, color grading).
- **Actual**: `ResolveSkyMaskFromStencil` was executed strictly inside `Hook_R_DrawSkyBox` with `glDisable(GL_DEPTH_TEST)`. Because GoldSrc renders entities (`R_DrawEntities`) and first-person weapons (`R_DrawViewModel`) *after* `R_DrawSkyBox`, pixels covered by foreground models retained `skyMask = 1.0`. The post-processing shader evaluated `bool isSky = (skyMask > 0.5);`, falsely classifying the foreground weapon/character as skybox and skipping night/sunset shading.
- **Root Cause**:
  1. `ResolveSkyMaskFromStencil` disabled depth testing (`glDisable(GL_DEPTH_TEST)`), meaning any stencil=1 pixel was copied as white regardless of whether foreground geometry occluded it.
  2. Sky mask resolution was not refreshed at `WorldShader_ExecutePostProcess` after all entities and viewmodels had completed rasterization.
  3. Fragment shaders did not check if the fragment had unoccluded clear depth ($depth \ge 0.99995$).
- **Resolution**:
  1. Enabled `GL_DEPTH_TEST` with `glDepthFunc(GL_EQUAL)` at NDC $z = 1.0f$ in `ResolveSkyMaskFromStencil()`. Because `g_uiSkyMaskFBO` shares `g_uiSceneDepthTex` with `g_uiSceneFBO`, any foreground entity with depth $z < 1.0$ fails the test, writing 0.0 (world).
  2. Refreshed `ResolveSkyMaskFromStencil(screenW, screenH)` inside `WorldShader_ExecutePostProcess` right before post-processing executes.
  3. Added double-barrier protection in `g_szFastPostProcessFS` and `g_szGridPostProcessFS`:
     ```glsl
     bool isSky = (skyMask > 0.5) && (depth >= 0.99995);
     ```

### Issue B: Camera Matrix Capture Timing on Default Skybox
- **Input**: Gameplay on any map using default engine skybox (`world_custom_sky 0`) with `world_preset neon_grid` or `world_sky_exclude_grading 1`.
- **Expected**: View-projection inverse matrix `g_matInvViewProj` should capture exact 3D camera transforms immediately upon entering the 3D scene.
- **Actual**: `WorldShader_CaptureCameraMatrices()` was called only in `RenderCustomSkyInHook()` and `HUD_DrawTransparentTriangles()`. On default skies without transparent triangles, matrix capture was delayed or skipped.
- **Root Cause**: Premature return before matrix capture in `Hook_R_DrawSkyBox`.
- **Resolution**: Moved `WorldShader_CaptureCameraMatrices()` to the very beginning of `Hook_R_DrawSkyBox()` so it executes unconditionally for all skybox types.

### Issue C: Ray Reconstruction Numerical Stability & UV Bounds Clamping
- **Input**: Custom skybox viewed at extreme pitch angles (+/-90 degrees zenith/nadir) or rapid aspect ratio / zoom FOV changes.
- **Expected**: Continuous texture sampling with zero NaN artifacts or division-by-zero glitches.
- **Actual**: `vec3 dir = normalize(worldH.xyz / worldH.w - u_camPos);` did not check if `abs(worldH.w) < 1e-5`, and mode 0 / mode 1 UVs relied solely on hardware sampler clamping.
- **Root Cause**: Missing denominator threshold and missing GLSL `clamp()` calls.
- **Resolution**:
  - Added `float invW = (abs(worldH.w) > 1e-5) ? (1.0 / worldH.w) : 1.0; vec3 dir = normalize(worldH.xyz * invW - u_camPos);`.
  - Added strict `clamp(..., 0.0, 1.0)` to all calculated texture UV coordinates in `g_szCustomSkyFS`.

---

## 2. Changes Made

### Files Modified:
- `world_shader.cpp`:
  - `Hook_R_DrawSkyBox`: Added unconditional `WorldShader_CaptureCameraMatrices()` at entry.
  - `ResolveSkyMaskFromStencil`: Enabled `GL_DEPTH_TEST` with `glDepthFunc(GL_EQUAL)` and quad at $z = 1.0f$.
  - `g_szCustomSkyFS`: Guarded `worldH.w` and clamped UV coordinates to $[0.0, 1.0]$.
  - `g_szFastPostProcessFS`: Updated `isSky` to `(skyMask > 0.5) && (depth >= 0.99995)`.
  - `g_szGridPostProcessFS`: Updated `isSky` to `(skyMask > 0.5) && (depth >= 0.99995)`.
  - `WorldShader_ExecutePostProcess`: Added `ResolveSkyMaskFromStencil(screenW, screenH)` invocation right before shader execution to capture all foreground entity depths.
- `test_world_mod.cpp`:
  - Extended TEST 4i with foreground entity (`depth = 0.85f`) and viewmodel (`depth = 0.15f`) occlusion discrimination tests.
  - Updated TEST 5 GPU shader test strings to match `world_shader.cpp`.

---

## 3. Verification Record

- **Build Execution:**
  - Ran `build.bat`: Exit code 0, cleanly compiled `world_mod_local.dll` and deployed to `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\world_mod.dll`.
  - Deployment timestamp: `02.10.2026 23:11:49`. File size: 1,475,071 bytes.
- **Automated Test Suite (`test_world_mod.exe`):**
  - [TEST 1/5] 4x4 Column-Major Matrix Math passed. Unproject error: 2.353672e-03.
  - [TEST 2/5] Model Classification passed.
  - [TEST 3/5] LoadLibraryA on deployed `world_mod.dll` passed.
  - [TEST 4/5] CreateInterface export & engine commands registered cleanly.
  - [TEST 4c-4h] Gamma ramp, preset isolation, hook chaining, camera transforms, anti-speckle/anti-moire, and spectator fallback passed.
  - [TEST 4i] Custom skybox 360°, celestial dome, depth discrimination, foreground entity occlusion, GIF delay math, and R_DrawSkyBox signature scan passed.
  - [TEST 5/5] Real GPU Headless Context (Intel Arc 140T, OpenGL 4.6):
    - Fast Post-Process Shader (1-Tap, Depth Bypass, Occlusion-Aware Sky Mask) compiled & linked cleanly.
    - Tron Neon Grid Program compiled & linked cleanly.
    - Direct Custom Skybox Program (Harded Ray Reconstruction) compiled & linked cleanly.
    - Metallic Chrome Prop Program compiled & linked cleanly.
    - Hardware FBO Color Blit downscale verified on GPU.
    - Zero-Copy Scene FBO (RGBA8 + Depth24-Stencil8 + Sky Mask FBO) created and verified on GPU.
    - Full OpenGL state preservation (`glPushAttrib`/`glPopAttrib`) verified on GPU.
  - **Result: 100% Pass Rate (All 5 Test Suites Passed).**
