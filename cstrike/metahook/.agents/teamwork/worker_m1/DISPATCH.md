## 2026-10-01T14:19:54Z
You are teamwork_preview_worker.
Your Working Directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\worker_m1
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
Project Blueprint: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\PROJECT.md
Explorer Reports:
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\explorer_survey_1\handoff.md
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\spec_miner_survey_2\handoff.md
- C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\explorer_survey_3\handoff.md

Your Assigned Scope (Milestone 1: Core Build Infrastructure & MetaHook Skeleton):
You exclusively own and write files in: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\
Do NOT modify any files in existing plugin directories (source\crosshair, source\world_mod, etc.) or existing binaries in plugins\.

Tasks:
1. Create directory C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu
2. Copy imgui\ folder from C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod\imgui into source\master_menu\imgui
3. Create build.bat based on the verified template in explorer_survey_1\handoff.md (using C:\w64devkit\w64devkit\bin\g++.exe with fallback to C:\w64devkit\bin\g++.exe, -shared -m32 -O2 -static-libgcc -static-libstdc++, compiling plugins.cpp, master_menu.cpp, master_menu_gui.cpp, master_theme.cpp, model_renderer.cpp, imgui sources, interface.cpp).
4. Implement plugins.cpp: IPluginsV4 implementation matching GCC MSVC ABI (DummyDestructor), EXPOSE_SINGLE_INTERFACE, cl_exportfuncs_t hooking (HUD_Init, HUD_VidInit, HUD_Redraw, HUD_Key_Event, IN_MouseEvent, HUD_CL_CreateMove, HUD_Reset).
5. Implement master_menu.h and master_menu.cpp: initialization, toggle key handling (default 'L' / 0x4C with 150ms debounce), unlatching movement commands (-attack; -attack2; -forward; -back; -moveright; -moveleft), mouse capture/release with pfnSetMouseEnable(1) and ClipCursor(NULL).
6. Implement master_menu_gui.h and master_menu_gui.cpp: ImGui initialization/shutdown, WndProc hooking, input message routing, basic frame rendering hook in HUD_Redraw.
7. Implement basic stubs for master_theme.h/.cpp and model_renderer.h/.cpp so the build succeeds cleanly.
8. Run build.bat, verify master_menu_local.dll compiles cleanly with 0 errors and deploys to C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\plugins\master_menu.dll.
9. Verify that all 9 existing plugins in metahook\plugins remain untouched.
