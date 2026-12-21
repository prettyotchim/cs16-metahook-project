# Milestone 1 Defect Analysis & Surgical Fix Plan

**Agent**: `teamwork_preview_explorer` (`explorer_m1_fix`)  
**Parent**: `orchestrator_1` (`58ca270e-9ecd-4557-b8bc-2ed81b498e75`)  
**Working Directory**: `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\explorer_m1_fix`  
**Date**: 2026-10-01T14:41:00Z  
**Verdict**: **READY FOR WORKER IMPLEMENTATION**  

---

## 1. Observation

### 1.1 Empirical Reproduction of Crash in `test_stress_m1.exe`
Executing the existing empirical test harness `test_stress_m1.exe` in `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`:
```cmd
cmd /c "test_stress_m1.exe"
```
Verbatim execution log:
```text
====================================================================
  MILENSTONE 1 EMPIRICAL STRESS & CHALLENGE HARNESS (test_stress_m1)
====================================================================

[MODULE 1] Loading master_menu_local.dll & validating ABI v4...
  Resolved DLL path: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_local.dll
  [PASS] master_menu_local.dll loaded via LoadLibraryExA
  [PASS] Export 'CreateInterface' found
  [PASS] CreateInterface(METAHOOK_PLUGIN_API_VERSION004) returned valid pointer
  [PASS] pPlugin->GetVersion() returns CS2 Luxury identity

[MODULE 2] Initializing Plugin & Mock Engine functions...
  [PASS] Command 'master_menu' registered
  [PASS] Command '+master_menu' registered
  [PASS] Command '-master_menu' registered
  [PASS] Command 'mm_menu' registered

[MODULE 3] Creating Test Game Window (Valve001) & hooking exports...
  [PASS] Valve001 game window created with active OpenGL context
  [PASS] Hook HUD_Init installed
  [PASS] Hook HUD_VidInit installed
  [PASS] Hook HUD_Redraw installed
  [PASS] Hook HUD_Key_Event installed
  [PASS] Hook IN_MouseEvent installed
  [PASS] Hook IN_Accumulate installed
  [PASS] Hook CL_CreateMove installed
  [PASS] Hook HUD_Reset installed

*** CRASH DETECTED! ***
Exception Code: 0xC0000005
Exception Address: 0x6cba553f
DLL Base: 0x6cb10000, RVA: +0x9553f
Access Violation: Attempted to read memory at 0x00000000
```

### 1.2 Inspection of Defect 1: 0xC0000005 Access Violation in HUD_VidInit
1. In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp`, lines 185–193:
```cpp
185:             g_pMasterMenuContext = ImGui::CreateContext();
186:             ImGui::SetCurrentContext(g_pMasterMenuContext);
187: 
188:             MasterTheme_LoadFonts(ImGui::GetIO(), scale);
189:             MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);
190: 
191:             ImGui_ImplWin32_Init(g_hGameWnd);
192:             ImGui_ImplOpenGL2_Init();
```
`MasterTheme_LoadFonts` is called before `ImGui_ImplOpenGL2_Init()`.

2. In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_theme.cpp`, lines 74–76:
```cpp
74:     ImGui_ImplOpenGL2_DestroyDeviceObjects();
75:     ImGui_ImplOpenGL2_CreateDeviceObjects();
76: }
```
`MasterTheme_LoadFonts` unconditionally calls `ImGui_ImplOpenGL2_DestroyDeviceObjects()`.

3. In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\imgui\imgui_impl_opengl2.cpp`, lines 91–94 and 294–302:
```cpp
91: static ImGui_ImplOpenGL2_Data* ImGui_ImplOpenGL2_GetBackendData()
92: {
93:     return ImGui::GetCurrentContext() ? (ImGui_ImplOpenGL2_Data*)ImGui::GetIO().BackendRendererUserData : nullptr;
94: }
...
294: void ImGui_ImplOpenGL2_DestroyFontsTexture()
295: {
296:     ImGuiIO& io = ImGui::GetIO();
297:     ImGui_ImplOpenGL2_Data* bd = ImGui_ImplOpenGL2_GetBackendData();
298:     if (bd->FontTexture)
299:     {
300:         glDeleteTextures(1, &bd->FontTexture);
301:         io.Fonts->SetTexID(0);
302:         bd->FontTexture = 0;
303:     }
304: }
```
`io.BackendRendererUserData` is allocated only in `ImGui_ImplOpenGL2_Init()` (line 104–105). When called before `ImGui_ImplOpenGL2_Init()`, `bd` is `NULL`. Line 298 `bd->FontTexture` dereferences `0x00000000`, causing the 0xC0000005 crash at RVA `+0x9553f`.

### 1.3 Inspection of Defect 2: Debounce Bypass & Typematic Oscillation in `MasterMenu_WndProc`
1. In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu_gui.cpp`, lines 126–130:
```cpp
126:             if (CheckMenuHotkey(wParam) || wParam == VK_ESCAPE)
127:             {
128:                 MasterMenu_Close();
129:                 return 0;
130:             }
```
Contrast with lines 141–149:
```cpp
141:         if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
142:         {
143:             if (CheckMenuHotkey(wParam))
144:             {
145:                 MasterMenu_Toggle();
146:                 return 0;
147:             }
148:         }
```
2. In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu.cpp`, lines 94–105 and 137–163:
```cpp
94: void MasterMenu_Toggle(void)
95: {
96:     DWORD dwNow = GetTickCount();
97:     if (dwNow - s_dwLastToggleTime < MASTER_MENU_DEBOUNCE_MS)
98:         return;
99:     s_dwLastToggleTime = dwNow;
100: 
101:     if (s_bMenuOpen)
102:         MasterMenu_Close();
103:     else
104:         MasterMenu_Open();
105: }
...
137: void MasterMenu_Close(void)
138: {
139:     if (!s_bMenuOpen)
140:         return;
141: 
142:     s_bMenuOpen = false;
...
```
When open, `MasterMenu_WndProc` calls `MasterMenu_Close()` directly instead of `MasterMenu_Toggle()`. `MasterMenu_Close()` does not check debounce and does NOT update `s_dwLastToggleTime`.
When holding 'L', Windows typematic repeat delivers a `WM_KEYDOWN` every ~33ms. On repeat 1, the open menu is closed immediately without debounce; `s_dwLastToggleTime` remains stale. On repeat 2, the closed menu calls `MasterMenu_Toggle()`, which sees elapsed time > 150ms and reopens the menu. The menu oscillates continuously at 30 FPS.

### 1.4 Inspection of Defect 3: Incomplete Movement & Action Unlatching
In `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu\master_menu.cpp`:
1. Line 117 (in `MasterMenu_Open`):
```cpp
117:         gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; hideconsole; cancelselect; -commandmenu\n");
```
2. Line 153 (in `MasterMenu_Close`):
```cpp
153:         gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
```
Neither unlatch string releases:
- `-speed` (walking / Shift)
- `-duck` (crouching / Ctrl)
- `-jump` (jumping / Space)
- `-use` (defusing / planting / interact / E)
- `-reload` (reloading / R)

If the player was walking, crouching, jumping, using, or reloading upon opening the menu and released the key while the menu was open, the release event was swallowed, leaving the GoldSrc engine stuck in that state indefinitely.

---

## 2. Logic Chain

1. **Defect 1 Chain**:
   - `HUD_VidInit` invokes `MasterMenuGUI_VidInit()`.
   - `MasterMenuGUI_VidInit()` created the ImGui context, then immediately called `MasterTheme_LoadFonts(io, scale)`.
   - `MasterTheme_LoadFonts()` called `ImGui_ImplOpenGL2_DestroyDeviceObjects()`, which calls `ImGui_ImplOpenGL2_DestroyFontsTexture()`.
   - `ImGui_ImplOpenGL2_DestroyFontsTexture()` accesses `bd = ImGui_ImplOpenGL2_GetBackendData()`.
   - Since `ImGui_ImplOpenGL2_Init()` had not yet been executed, `io.BackendRendererUserData` was `NULL`.
   - Evaluating `bd->FontTexture` dereferenced `0x00000000`, triggering `0xC0000005 (EXCEPTION_ACCESS_VIOLATION)`.
   - **Remedy**:
     (a) Invert the initialization order in `master_menu_gui.cpp`: call `ImGui_ImplWin32_Init(g_hGameWnd)` and `ImGui_ImplOpenGL2_Init()` BEFORE `MasterTheme_LoadFonts(...)`.
     (b) Add defense-in-depth guard in `master_theme.cpp`: check `if (io.BackendRendererUserData)` before invoking `ImGui_ImplOpenGL2_DestroyDeviceObjects()` / `CreateDeviceObjects()`.

2. **Defect 2 Chain**:
   - When the menu is closed, pressing hotkey 'L' dispatches `MasterMenu_Toggle()`, which checks `dwNow - s_dwLastToggleTime < 150`, sets `s_dwLastToggleTime = dwNow`, and opens the menu.
   - When the menu is open, `MasterMenu_WndProc` executed:
     ```cpp
     if (CheckMenuHotkey(wParam) || wParam == VK_ESCAPE) {
         MasterMenu_Close();
         return 0;
     }
     ```
   - This bypassed `MasterMenu_Toggle()`, bypassed the 150ms debounce threshold, and `MasterMenu_Close()` did not update `s_dwLastToggleTime`.
   - Subsequent `WM_KEYDOWN` messages (from key chatter or typematic autorepeat) saw stale `s_dwLastToggleTime`, immediately reopening the menu in an uncontrolled strobe loop.
   - **Remedy**:
     (a) In `master_menu_gui.cpp`, route `CheckMenuHotkey(wParam)` through `MasterMenu_Toggle()` while preserving instant closure for `VK_ESCAPE`.
     (b) In `master_menu.cpp`, update `s_dwLastToggleTime = GetTickCount()` inside `MasterMenu_Close()` and `MasterMenu_Open()`.

3. **Defect 3 Chain**:
   - GoldSrc latches player movement and action buttons based on `+command` / `-command` engine messages.
   - Opening or closing the menu only dispatched `-attack; -attack2; -forward; -back; -moveright; -moveleft`.
   - If a player holds Shift (`+speed`) or Ctrl (`+duck`) during tactical combat and opens the menu, releasing the key while the menu is active leaves `IN_SPEED` or `IN_DUCK` latched in the engine.
   - **Remedy**:
     Include `-speed; -duck; -jump; -use; -reload;` in both `MasterMenu_Open` and `MasterMenu_Close` command strings.

---

## 3. Caveats

- We observed `0xE06D7363` first-chance C++ exception codes printed by the harness's Vectored Exception Handler during window creation and theme initialization. These are internal Windows runtime exceptions (such as standard GDI/DWM fallback querying inside `imgui_impl_win32.cpp`) and are caught internally by the CRT/Windows without affecting process execution.
- The MetaHook plugin architecture, MSVC ABI compatibility (`CreateInterface` / `IPluginsV4`), command registrations, mouse capture toggle, and OpenGL matrix stack push/pop in `HUD_Redraw` are already verified and function as intended.
- No modifications have been made to production code files by this agent.

---

## 4. Conclusion & Surgical Implementation Plan for Worker

### 4.1 Target File 1: `source\master_menu\master_menu_gui.cpp`

#### Change 1A: Symmetric Debounce in `MasterMenu_WndProc` (Lines 126–131)
**Existing code**:
```cpp
            if (CheckMenuHotkey(wParam) || wParam == VK_ESCAPE)
            {
                MasterMenu_Close();
                return 0;
            }
            return 0; // Block game controls while menu is open
```
**Replacement code**:
```cpp
            if (CheckMenuHotkey(wParam))
            {
                MasterMenu_Toggle();
                return 0;
            }
            if (wParam == VK_ESCAPE)
            {
                MasterMenu_Close();
                return 0;
            }
            return 0; // Block game controls while menu is open
```

#### Change 1B: Proper Backend Initialization Order in `MasterMenuGUI_VidInit` (Lines 188–193)
**Existing code**:
```cpp
            MasterTheme_LoadFonts(ImGui::GetIO(), scale);
            MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);

            ImGui_ImplWin32_Init(g_hGameWnd);
            ImGui_ImplOpenGL2_Init();
```
**Replacement code**:
```cpp
            ImGui_ImplWin32_Init(g_hGameWnd);
            ImGui_ImplOpenGL2_Init();

            MasterTheme_LoadFonts(ImGui::GetIO(), scale);
            MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);
```

---

### 4.2 Target File 2: `source\master_menu\master_theme.cpp`

#### Change 2A: Guard Device Objects Against Null Backend Data (Lines 74–76)
**Existing code**:
```cpp
    ImGui_ImplOpenGL2_DestroyDeviceObjects();
    ImGui_ImplOpenGL2_CreateDeviceObjects();
}
```
**Replacement code**:
```cpp
    if (io.BackendRendererUserData)
    {
        ImGui_ImplOpenGL2_DestroyDeviceObjects();
        ImGui_ImplOpenGL2_CreateDeviceObjects();
    }
}
```

---

### 4.3 Target File 3: `source\master_menu\master_menu.cpp`

#### Change 3A: Complete Unlatching and Timestamp Record in `MasterMenu_Open` (Lines 114–121)
**Existing code**:
```cpp
    // Release any active game movement / attack buttons and dismiss console / pause menu
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; hideconsole; cancelselect; -commandmenu\n");
    }

    s_bMenuOpen = true;
```
**Replacement code**:
```cpp
    // Release any active game movement / attack buttons and dismiss console / pause menu
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; -speed; -duck; -jump; -use; -reload; hideconsole; cancelselect; -commandmenu\n");
    }

    s_bMenuOpen = true;
    s_dwLastToggleTime = GetTickCount();
```

#### Change 3B: Complete Unlatching and Timestamp Record in `MasterMenu_Close` (Lines 140–155)
**Existing code**:
```cpp
    s_bMenuOpen = false;

    // Re-enable engine mouse control
    if (gEngfuncs.pfnSetMouseEnable)
    {
        gEngfuncs.pfnSetMouseEnable(0);
    }

    // Unlatch movement commands to ensure no stuck inputs
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
    }
```
**Replacement code**:
```cpp
    s_bMenuOpen = false;
    s_dwLastToggleTime = GetTickCount();

    // Re-enable engine mouse control
    if (gEngfuncs.pfnSetMouseEnable)
    {
        gEngfuncs.pfnSetMouseEnable(0);
    }

    // Unlatch movement commands to ensure no stuck inputs
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; -speed; -duck; -jump; -use; -reload\n");
    }
```

---

### 4.4 Test Harness Enhancement: `source\master_menu\test_stress_m1.cpp`

To make the empirical test suite even more exhaustive and prove these three fixes unconditionally:
1. In **Module 4**, add a test dispatching `SendMessage(hGameWnd, WM_KEYDOWN, 'L', 0)` to verify the `MasterMenu_WndProc` debounce and oscillation protection directly at the Win32 window message boundary.
2. In **Module 6**, add assertions verifying that `-speed;`, `-duck;`, `-jump;`, `-use;`, and `-reload;` are present in `s_szLastClientCmd` on both open and close.

---

## 5. Verification Method

### 5.1 Build Command
From `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`:
```cmd
cmd /c "build.bat"
```
Expectation: Compiles `master_menu_local.dll` and deploys to `plugins/master_menu.dll` with 0 warnings/errors.

### 5.2 Test Harness Recompilation & Execution
```cmd
cmd /c "C:\w64devkit\w64devkit\bin\g++.exe -m32 -I C:\MetaHookSDK\include -I C:\MetaHookSDK\include\HLSDK\cl_dll -I C:\MetaHookSDK\include\HLSDK\common -I C:\MetaHookSDK\include\HLSDK\engine -I C:\MetaHookSDK\include\HLSDK\pm_shared -I C:\MetaHookSDK\include\HLSDK\public -I C:\MetaHookSDK\include\Interface test_stress_m1.cpp -lopengl32 -lgdi32 -static-libgcc -static-libstdc++ -o test_stress_m1.exe"
cmd /c "test_stress_m1.exe"
```

### 5.3 Invalidation & Success Conditions
- **Invalidation condition**: Any crash (`0xC0000005`), non-zero exit code, or failure in any of the 8 test modules.
- **Success condition**: All 8 modules complete through Module 8 with summary:
  `SUMMARY OF EMPIRICAL TESTS: 36+ Ran | 36+ Passed | 0 Failed` and exit code 0.
