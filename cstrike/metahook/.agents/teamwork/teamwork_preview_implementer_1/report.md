# Implementation Report: Deterministic Skybox Rendering & Modulation Segmentation

## Summary
Fixed custom skybox rendering (GIF/image) and skybox exclusion from world color modulation in the `world_mod` GoldSrc MetaHook plugin.
Completely eliminated scalar depth threshold clipping (`depth >= u_skyThreshold`) and false wall-detection artifacts on distant geometry.

---

## 1. Root Cause Analysis

### Artifacts Identified:
1. **Distant Geometry False Classification**:
   Previous shader code relied on scalar depth comparison:
   ```glsl
   bool isSky = (depth >= u_skyThreshold); // u_skyThreshold = 0.99920f
   ```
   In GoldSrc perspective projection, world geometry at distance $\ge 2000$ units yields non-linear perspective window depth exceeding `0.99920f`. This caused distant walls, cliffs, and buildings to be falsely categorized as skybox. As a result:
   - When custom sky was enabled, the custom sky texture was stamped onto distant world walls.
   - When color grading exclusion was enabled, distant walls were excluded from night/sunset modulation.
   - Neon grid was artificially cut off via distance fade (`smoothstep(1400.0, 1900.0, camDist)`) to conceal depth threshold artifacts.

2. **Seam Cutoffs & Corner Triangles on Angled Skies**:
   Because GoldSrc skybox cubes have angled planar faces, depth across a sky face varies from cube center to corners. A scalar depth threshold cut triangular holes along cube edges.

3. **Custom Sky Rendering Timing & Leaking Default Sky**:
   Previously, custom sky rendering attempted to overwrite fragments post-hoc during post-processing or skipped `R_DrawSkyBox` entirely without initializing the color buffer.

---

## 2. Implemented Architecture

### A. Hardware Depth24-Stencil8 & Shared Mask FBO
- Configured Scene FBO to allocate `GL_DEPTH24_STENCIL8` with format `GL_DEPTH_STENCIL` and type `GL_UNSIGNED_INT_24_8`, bound to `GL_DEPTH_STENCIL_ATTACHMENT`.
- Created a lightweight dedicated binary sky mask FBO (`g_uiSkyMaskFBO`) and texture (`g_uiSkyMaskTex`, RGBA8) sharing the depth-stencil texture with Scene FBO.
- At `WorldShader_BeginScene`:
  - `glClearStencil(0); glClear(GL_STENCIL_BUFFER_BIT);`
  - Pre-cleared `g_uiSkyMaskFBO` to black (`0.0f`).

### B. Direct Custom Skybox GPU Program in `Hook_R_DrawSkyBox`
- When custom sky is active:
  - Inside `Hook_R_DrawSkyBox`, `RenderCustomSkyInHook()` executes directly into Scene FBO.
  - Draws a fullscreen quad at NDC $z = 1.0$ with `glDepthFunc(GL_EQUAL)` and `glDepthMask(GL_FALSE)`.
  - Tags stencil buffer with 1 (`glStencilFunc(GL_ALWAYS, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE)`).
  - Unrendered sky pixels (where depth equals 1.0) receive the panoramic/dome custom sky and stencil is tagged 1.
  - Distant world geometry (depth $< 1.0$, even at $z \ge 2000$ units) fails `GL_EQUAL` and is 100% protected.
  - Directly follows with `ResolveSkyMaskFromStencil()` to populate `g_uiSkyMaskTex` (1.0 for sky, 0.0 for world).
- When default map sky is active:
  - GoldSrc's engine sky renderer `g_pfnOrig_R_DrawSkyBox()` runs with stencil tagging enabled (`glStencilFunc(GL_ALWAYS, 1, 0xFF)`).
  - Stencil = 1 is resolved to `g_uiSkyMaskTex`.

### C. Zero Scalar Thresholding in Post-Processing Shaders
- `g_szFastPostProcessFS` and `g_szGridPostProcessFS` sample `u_skyMaskTex`:
  ```glsl
  float skyMask = texture2D(u_skyMaskTex, v_uv).r;
  bool isSky = (skyMask > 0.5);
  ```
- Replaced all `depth >= u_skyThreshold` checks with `isSky`.
- Distant world geometry has `skyMask == 0.0`, ensuring `isSky == false` at any distance.
- Removed the artificial distance cutoff `smoothstep(1400.0, 1900.0, camDist)` in Tron Neon Grid.
- Retained full color grading and night/sunset modulation on world geometry while cleanly excluding skybox pixels when `u_skyExcludeGrading != 0`.

---

## 3. Verification Record

- **Clean Compilation & Deployment:**
  - Ran `build.bat`: Exit code 0, 0 warnings/errors.
  - Deployed `world_mod.dll` to `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\world_mod.dll`.
- **Automated Test Suite Execution:**
  - Ran `test_world_mod.exe`:
    - [TEST 1/5] 4x4 Column-Major Matrix Math passed.
    - [TEST 2/5] Model Classification passed.
    - [TEST 3/5] LoadLibraryA on deployed `world_mod.dll` passed.
    - [TEST 4/5] CreateInterface export & commands passed.
    - [TEST 4c-4h] Gamma ramp, preset isolation, hook ordering, and CSDM spectator fallback passed.
    - [TEST 4g] Tron Grid triplanar normal weights, Nyquist anti-moire, and deterministic skybox mask exclusion passed.
    - [TEST 4i] Custom Skybox 360° Spherical, Dome, and Exclusion logic passed.
    - [TEST 5/5] Real GPU Headless Context (Intel Arc 140T, OpenGL 4.6):
      - Fast Post-Process Shader (1-Tap, Depth Bypass, Sky Mask) compiled & linked cleanly.
      - Tron Neon Grid Program compiled & linked cleanly.
      - Direct Custom Skybox Program compiled & linked cleanly.
      - Metallic Chrome Prop Program compiled & linked cleanly.
      - Hardware FBO Color Blit downscale verified on GPU.
      - Zero-Copy Scene FBO (RGBA8 + Depth24-Stencil8 + Mask FBO) successfully created and verified on GPU.
      - Full OpenGL state preservation (`glPushAttrib`/`glPopAttrib`) verified.
    - **RESULT: 100% PASS RATE (ALL 5 TESTS PASSED)**
