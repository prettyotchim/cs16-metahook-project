## 2026-10-01T14:50:22Z

You are teamwork_preview_worker.
Your Working Directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\worker_m1_fix
Authoritative User Request: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\ORIGINAL_REQUEST.md
Project Blueprint: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\PROJECT.md
Fix Plan: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\explorer_m1_fix\handoff.md
Challenger Report: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\challenger_m1_2\handoff.md

Your Assigned Scope (Milestone 1 Remediation):
You exclusively own and write files in: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\
Do NOT modify any files in existing plugin directories or existing binaries in plugins\.

Tasks:
1. Apply the 3 surgical fixes detailed in explorer_m1_fix/handoff.md §4:
   a. In source\master_menu\master_menu_gui.cpp:
      - Symmetric Debounce in MasterMenu_WndProc: Call MasterMenu_Toggle() when CheckMenuHotkey(wParam) matches, and MasterMenu_Close() on VK_ESCAPE.
      - Backend init order in MasterMenuGUI_VidInit: Call ImGui_ImplWin32_Init(g_hGameWnd) and ImGui_ImplOpenGL2_Init() BEFORE MasterTheme_LoadFonts(io, scale) and MasterTheme_Apply.
   b. In source\master_menu\master_theme.cpp:
      - Null guard in MasterTheme_LoadFonts: Wrap ImGui_ImplOpenGL2_DestroyDeviceObjects() and CreateDeviceObjects() in if (io.BackendRendererUserData).
   c. In source\master_menu\master_menu.cpp:
      - Complete unlatching in MasterMenu_Open and MasterMenu_Close: Include -speed; -duck; -jump; -use; -reload in both client command strings.
      - Debounce timestamp update: Set s_dwLastToggleTime = GetTickCount() inside MasterMenu_Open and MasterMenu_Close.
2. Run build.bat in source\master_menu to compile master_menu_local.dll and deploy to plugins\master_menu.dll.
3. Compile and execute test_stress_m1.exe:
   cmd /c "C:\w64devkit\w64devkit\bin\g++.exe -m32 -I C:\MetaHookSDK\include -I C:\MetaHookSDK\include\HLSDK\cl_dll -I C:\MetaHookSDK\include\HLSDK\common -I C:\MetaHookSDK\include\HLSDK\engine -I C:\MetaHookSDK\include\HLSDK\pm_shared -I C:\MetaHookSDK\include\HLSDK\public -I C:\MetaHookSDK\include\Interface test_stress_m1.cpp -lopengl32 -lgdi32 -static-libgcc -static-libstdc++ -o test_stress_m1.exe"
   Execute test_stress_m1.exe and verify that all test modules pass with 0 errors and NO crashes.
4. Run powershell -ExecutionPolicy Bypass -File test_master_menu.ps1 from project root and verify 100% pass rate.
5. Verify that all 9 pre-existing plugins in plugins\ remain untouched.

MANDATORY INTEGRITY WARNING:
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

Deliverable:
Write report to C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\worker_m1_fix\handoff.md detailing code changes made, compilation output, test execution output, and verification results, then send a completion message with send_message to orchestrator_1.
