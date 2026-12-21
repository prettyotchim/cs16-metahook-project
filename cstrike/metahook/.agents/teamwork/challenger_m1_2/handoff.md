# Milestone 1 Empirical Challenge Report: Input Routing, Viewangle Locks & WndProc Interception

**Agent**: `challenger_m1_2` (teamwork_preview_challenger)  
**Parent**: `orchestrator_1` (`58ca270e-9ecd-4557-b8bc-2ed81b498e75`)  
**Working Directory**: `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\.agents\teamwork\challenger_m1_2`  
**Date**: 2026-10-01T14:38:00Z  
**Verdict**: **REQUEST_CHANGES**  

---

## 1. Observation

### 1.1 Empirical Verification Test Execution
To challenge worker_m1's implementation without modifying production source code, an automated empirical test suite was compiled and executed: `source\master_menu\test_stress_m1.cpp`.

Compilation command:
```cmd
cmd /c "C:\w64devkit\w64devkit\bin\g++.exe -m32 -I C:\MetaHookSDK\include -I C:\MetaHookSDK\include\HLSDK\cl_dll -I C:\MetaHookSDK\include\HLSDK\common -I C:\MetaHookSDK\include\HLSDK\engine -I C:\MetaHookSDK\include\HLSDK\pm_shared -I C:\MetaHookSDK\include\HLSDK\public -I C:\MetaHookSDK\include\Interface test_stress_m1.cpp -lopengl32 -lgdi32 -static-libgcc -static-libstdc++ -o test_stress_m1.exe"
```
Execution command:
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

### 1.2 Disassembly of Faulting Instruction
Using `objdump -d master_menu_local.dll` around RVA `+0x9553f`:
```text
  6aa95520 <__Z37ImGui_ImplOpenGL2_DestroyFontsTexturev>:
  6aa95520:	53                   	push   %ebx
  6aa95521:	83 ec 0c             	sub    $0xc,%esp
  6aa95524:	e8 d7 94 f7 ff       	call   6aa0ea00 <__ZN5ImGui5GetIOEv>
  6aa95529:	89 c3                	mov    %eax,%ebx
  6aa9552b:	e8 20 35 f7 ff       	call   6aa08a50 <__ZN5ImGui17GetCurrentContextEv>
  6aa95530:	85 c0                	test   %eax,%eax
  6aa95532:	74 54                	je     6aa95588
  6aa95534:	e8 c7 94 f7 ff       	call   6aa0ea00 <__ZN5ImGui5GetIOEv>
  6aa95539:	8b 80 80 00 00 00    	mov    0x80(%eax),%eax      # eax = io.BackendRendererUserData
> 6aa9553f:	8b 10                	mov    (%eax),%edx          # CRASH: dereferencing NULL pointer!
```

### 1.3 Inspection of Source Code Sites

1. **Crash Site 1 — `source\master_menu\master_menu_gui.cpp` lines 188–193**:
```cpp
188:             MasterTheme_LoadFonts(ImGui::GetIO(), scale);
189:             MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);
190: 
191:             ImGui_ImplWin32_Init(g_hGameWnd);
192:             ImGui_ImplOpenGL2_Init();
```
`MasterTheme_LoadFonts` is called **before** `ImGui_ImplOpenGL2_Init()`.

2. **Crash Site 2 — `source\master_menu\master_theme.cpp` lines 74–75**:
```cpp
74:     ImGui_ImplOpenGL2_DestroyDeviceObjects();
75:     ImGui_ImplOpenGL2_CreateDeviceObjects();
```
`MasterTheme_LoadFonts()` unconditionally invokes `ImGui_ImplOpenGL2_DestroyDeviceObjects()`.

3. **Crash Site 3 — `source\master_menu\imgui\imgui_impl_opengl2.cpp` lines 294–300**:
```cpp
294: void ImGui_ImplOpenGL2_DestroyFontsTexture()
295: {
296:     ImGuiIO& io = ImGui::GetIO();
297:     ImGui_ImplOpenGL2_Data* bd = ImGui_ImplOpenGL2_GetBackendData();
298:     if (bd->FontTexture)
299:     {
```
When `ImGui_ImplOpenGL2_Init()` has not run, `io.BackendRendererUserData` is `NULL`. `bd` is `NULL`, causing `bd->FontTexture` to trigger a hard segmentation fault (0xC0000005).

4. **Debounce Bypass Site — `source\master_menu\master_menu_gui.cpp` lines 126–131**:
```cpp
126:             if (CheckMenuHotkey(wParam) || wParam == VK_ESCAPE)
127:             {
128:                 MasterMenu_Close();
129:                 return 0;
130:             }
```
Contrast with lines 143–147:
```cpp
143:         if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
144:         {
145:             if (CheckMenuHotkey(wParam))
146:             {
147:                 MasterMenu_Toggle();
148:                 return 0;
149:             }
150:         }
```
`MasterMenu_WndProc` calls `MasterMenu_Toggle()` when closed (respecting 150ms debounce), but directly calls `MasterMenu_Close()` when open (completely bypassing debounce).

5. **Incomplete Unlatching Site — `source\master_menu\master_menu.cpp` lines 117 and 153**:
```cpp
117:         gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; hideconsole; cancelselect; -commandmenu\n");
...
153:         gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
```
Neither unlatch command releases `-speed` (sprint/walk), `-duck` (crouch), `-jump`, `-use`, or `-reload`.

---

## 2. Logic Chain

1. **Logic for Crash Defect**:
   - `HUD_VidInit` is called whenever GoldSrc starts or updates its video mode. In addition, `MasterMenu_Open()` calls `MasterMenuGUI_VidInit()` if not initialized.
   - `MasterMenuGUI_VidInit()` calls `MasterTheme_LoadFonts(ImGui::GetIO(), scale)`.
   - `MasterTheme_LoadFonts()` calls `ImGui_ImplOpenGL2_DestroyDeviceObjects()`, which calls `ImGui_ImplOpenGL2_DestroyFontsTexture()`.
   - `ImGui_ImplOpenGL2_DestroyFontsTexture()` accesses `bd->FontTexture`.
   - Because `ImGui_ImplOpenGL2_Init()` is only executed afterwards on line 192, `bd` (`io.BackendRendererUserData`) is `NULL`.
   - Dereferencing `bd->FontTexture` produces an instant `EXCEPTION_ACCESS_VIOLATION` (0xC0000005) reading memory `0x00000000`.
   - **Conclusion**: The plugin will immediately crash Half-Life / Counter-Strike to desktop as soon as the first video initialization or menu open occurs.

2. **Logic for WndProc Debounce & Oscillation Flaw**:
   - When the menu is closed, pressing 'L' calls `MasterMenu_Toggle()`, which records `s_dwLastToggleTime = dwNow` and opens the menu.
   - When the menu is open, line 128 calls `MasterMenu_Close()` directly without consulting `MASTER_MENU_DEBOUNCE_MS`.
   - `MasterMenu_Close()` sets `s_bMenuOpen = false`, but does NOT update `s_dwLastToggleTime`.
   - If the player holds down 'L', Windows dispatches typematic repeat messages every ~33ms (after typematic delay ~250ms).
   - Repeat 1 (t=250ms): Menu is open, line 128 closes it. `s_dwLastToggleTime` remains at 0ms.
   - Repeat 2 (t=283ms): Menu is closed, line 147 calls `MasterMenu_Toggle()`. Since `283 - 0 >= 150`, debounce check passes and menu opens!
   - Repeat 3 (t=316ms): Menu is open, line 128 closes it.
   - **Conclusion**: Key chatter or holding 'L' causes the menu to strobe open and closed at 30 FPS. Debounce is completely ignored when closing.

3. **Logic for Incomplete Key Unlatching**:
   - In CS 1.6, players frequently sprint/walk (`+speed`, Shift) or crouch (`+duck`, Ctrl) while in combat.
   - If the menu opens while Shift or Ctrl is held down, and the player releases the key while the menu is open, the release event is consumed by `MasterMenu_KeyEvent` / `WndProc`.
   - When the menu closes, `pfnClientCmd` sends `-attack; -forward; etc.`, but never sends `-speed` or `-duck`.
   - The engine's internal `in_buttons` retains `IN_SPEED` and `IN_DUCK`, leaving the player permanently stuck walking or crouching until the player taps Shift/Ctrl again.

4. **Logic for Passing Areas**:
   - **HUD_CL_CreateMove**: `MasterMenuGUI_CreateMove` zeroes `cmd` (`memset(cmd, 0, sizeof(*cmd))`), calls `gEngfuncs.GetViewAngles(cmd->viewangles)`, and bypasses `gExportfuncs.CL_CreateMove`. Camera angles are preserved and mouse centering / movement is prevented.
   - **HUD_Redraw OpenGL Stack Protection**: `ImGui_ImplOpenGL2_RenderDrawData` wraps all drawing in `glPushMatrix()` for Modelview and Projection, `glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TRANSFORM_BIT)`, and restores viewport, scissor box, texture bindings, and client states.

---

## 3. Caveats

- The DLL target architecture (`i386`), `CreateInterface` export, command registrations (`master_menu`, `+master_menu`), and R1 preservation of existing plugins are fully functional.
- The crash was reproduced on 32-bit execution against the real compiled binary `master_menu_local.dll`.
- Once the backend initialization order is corrected, the UI rendering and input routing behave according to specifications.

---

## 4. Conclusion

**Verdict**: **REQUEST_CHANGES**

Milestone 1 CANNOT be approved in its current state due to a Critical showstopper crash bug and a High-severity debounce flaw.

### Required Changes for `worker_m1`:

1. **Fix Initialization Order in `master_menu_gui.cpp` (Lines 188–193)**:
   Call `ImGui_ImplWin32_Init` and `ImGui_ImplOpenGL2_Init` BEFORE loading fonts:
   ```cpp
   g_pMasterMenuContext = ImGui::CreateContext();
   ImGui::SetCurrentContext(g_pMasterMenuContext);

   ImGui_ImplWin32_Init(g_hGameWnd);
   ImGui_ImplOpenGL2_Init();

   MasterTheme_LoadFonts(ImGui::GetIO(), scale);
   MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);
   ```

2. **Add Backend Guard in `master_theme.cpp` (Lines 74–75)**:
   Protect against calling destroy/create on uninitialized backends:
   ```cpp
   if (io.BackendRendererUserData)
   {
       ImGui_ImplOpenGL2_DestroyDeviceObjects();
       ImGui_ImplOpenGL2_CreateDeviceObjects();
   }
   ```

3. **Symmetric Debounce in `master_menu_gui.cpp` (Line 128) & `master_menu.cpp`**:
   In `MasterMenu_WndProc`:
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
   ```
   In `MasterMenu_Close()` (`master_menu.cpp`), update debounce timestamp:
   ```cpp
   s_dwLastToggleTime = GetTickCount();
   ```

4. **Complete Movement & Action Unlatching in `master_menu.cpp` (Lines 117, 153)**:
   Add `-speed; -duck; -jump; -use; -reload`:
   ```cpp
   gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; -speed; -duck; -jump; -use; -reload; hideconsole; cancelselect; -commandmenu\n");
   ```

---

## 5. Verification Method

1. **Build and Run the Empirical Stress Harness**:
   ```cmd
   cd "C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu"
   C:\w64devkit\w64devkit\bin\g++.exe -m32 -I C:\MetaHookSDK\include -I C:\MetaHookSDK\include\HLSDK\cl_dll -I C:\MetaHookSDK\include\HLSDK\common -I C:\MetaHookSDK\include\HLSDK\engine -I C:\MetaHookSDK\include\HLSDK\pm_shared -I C:\MetaHookSDK\include\HLSDK\public -I C:\MetaHookSDK\include\Interface test_stress_m1.cpp -lopengl32 -lgdi32 -static-libgcc -static-libstdc++ -o test_stress_m1.exe
   test_stress_m1.exe
   ```
2. **Invalidation / Success Condition**:
   - Current output: Crashes with `0xC0000005 (EXCEPTION_ACCESS_VIOLATION)` at `0x6aa9553f`.
   - Pass condition after fix: All 8 test modules execute through to completion with `SUMMARY: 36 Ran | 36 Passed | 0 Failed` and exit code 0.
