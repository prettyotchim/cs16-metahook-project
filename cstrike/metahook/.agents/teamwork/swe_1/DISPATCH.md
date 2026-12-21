## 2026-10-02T13:46:25Z

You are the SWE Light Orchestrator for this task.
Your working directory is:
C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\swe_1

The project target working directory is:
C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod

Your authoritative user request is in:
C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md (specifically the latest request under `## Follow-up — 2026-10-02T13:44:53Z`).

Task Summary:
Fix custom skybox rendering (GIF/image) and skybox exclusion from world color modulation in the `world_mod` GoldSrc MetaHook plugin, eliminating depth threshold clipping and false wall-detection artifacts.

Requirements:
- R1. Deterministic Skybox Segmentation: Implement a robust mechanism to segment skybox pixels from world geometry and props in the rendering pipeline without relying on scalar depth thresholding (depth >= u_skyThreshold). Evaluate candidate architectures (such as FBO Stencil Buffer tagging in Hook_R_DrawSkyBox, direct sky geometry rendering inside Hook_R_DrawSkyBox, or MRT mask textures) and implement the cleanest, most performant solution for GoldSrc MetaHook.
- R2. Seamless Custom Skybox Rendering: When a custom skybox (static image or animated GIF) is enabled, it must cover the entire sky field seamlessly across all camera viewing angles and orientations. The rendering must not clip into triangular/quadrant artifacts at cube seams, nor leave floating rectangles or leak default map sky textures on various maps (including de_dust2 and css_overpass).
- R3. Accurate Skybox Modulation Exclusion: When "Exclude skybox from modulation" is enabled (with either default or custom sky), world post-processing shaders (lighting tints, night, sunset, asphalt, and neon grid) must apply strictly to world geometry and models while leaving skybox pixels completely unaffected at all distances and viewing angles.
- R4. Distant World Geometry Preservation: World walls and structures at medium-to-long distances (depth >= 2000 units) must retain normal world textures, lighting, and modulation without being falsely categorized as skybox.

Verification:
- Build script: build.bat in the working directory compiles world_mod_local.dll with 32-bit MinGW g++ and deploys to metahook\plugins\world_mod.dll.
- Standalone test harness: test_world_mod.cpp in the working directory provides offline verification helpers.

Acceptance Criteria:
- build.bat completes cleanly with exit code 0 and deploys world_mod.dll without compiler warnings or linker errors.
- Skybox pixels are identified with 100% precision without scalar depth threshold comparison against distant geometry.
- Geometry at distances >= 2000 units never gets painted or replaced with skybox graphics.
- Custom skybox covers the 360-degree field of view with zero seam cutoffs or corner triangles on any camera orientation.
- When skybox modulation exclusion is enabled, rotating the camera does not cause modulation color bleed or creeping onto the sky edges.

Follow the SWE Light protocol: run one implementer on the whole task, then repeated reviewer rounds carrying an open issues ledger, establishing correctness through test execution and build verification. Maintain progress.md in your working directory. Report completion back when all acceptance criteria are met and tests pass.
