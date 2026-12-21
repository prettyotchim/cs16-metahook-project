#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <GL/gl.h>

#include <metahook.h>
#include <cdll_export.h>
#include <usercmd.h>
#include <Interface/IPlugins.h>

// Global test tracking
static int g_TestsRun = 0;
static int g_TestsPassed = 0;
static int g_TestsFailed = 0;

#define TEST_ASSERT(cond, msg) do { \
    g_TestsRun++; \
    if (cond) { \
        g_TestsPassed++; \
        printf("  [PASS] %s\n", msg); \
    } else { \
        g_TestsFailed++; \
        printf("  [FAIL] %s (Line %d)\n", msg, __LINE__); \
    } \
} while(0)

// -------------------------------------------------------------
// Engine Mock State
// -------------------------------------------------------------
static char s_szLastClientCmd[1024] = { 0 };
static int  s_nClientCmdCount = 0;
static int  s_nMouseEnableCalls = 0;
static int  s_lastMouseEnable = -1;
static float s_mockViewAngles[3] = { 22.5f, -75.0f, 0.0f };
static bool s_cmdRegistered_master_menu = false;
static bool s_cmdRegistered_plus_master_menu = false;
static bool s_cmdRegistered_minus_master_menu = false;
static bool s_cmdRegistered_mm_menu = false;

static int Mock_AddCommand(const char *cmd_name, void (*function)(void))
{
    if (!cmd_name) return 0;
    if (!strcmp(cmd_name, "master_menu")) s_cmdRegistered_master_menu = true;
    if (!strcmp(cmd_name, "+master_menu")) s_cmdRegistered_plus_master_menu = true;
    if (!strcmp(cmd_name, "-master_menu")) s_cmdRegistered_minus_master_menu = true;
    if (!strcmp(cmd_name, "mm_menu")) s_cmdRegistered_mm_menu = true;
    return 1;
}

static int Mock_ClientCmd(const char *szCmdString)
{
    if (szCmdString)
    {
        strncpy(s_szLastClientCmd, szCmdString, sizeof(s_szLastClientCmd) - 1);
        s_szLastClientCmd[sizeof(s_szLastClientCmd) - 1] = '\0';
        s_nClientCmdCount++;
    }
    return 1;
}

static void Mock_SetMouseEnable(int fEnable)
{
    s_lastMouseEnable = fEnable;
    s_nMouseEnableCalls++;
}

static void Mock_GetViewAngles(float *va)
{
    if (va)
    {
        va[0] = s_mockViewAngles[0];
        va[1] = s_mockViewAngles[1];
        va[2] = s_mockViewAngles[2];
    }
}

static int Mock_GetScreenInfo(SCREENINFO *pScrInfo)
{
    if (pScrInfo)
    {
        pScrInfo->iWidth = 1920;
        pScrInfo->iHeight = 1080;
    }
    return 1;
}

static void Mock_Con_Printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

// Original export stubs (to test forwarding when menu is closed)
static bool s_origCL_CreateMove_Called = false;
static bool s_origIN_MouseEvent_Called = false;
static bool s_origIN_Accumulate_Called = false;
static bool s_origHUD_Key_Event_Called = false;

static void Orig_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    s_origCL_CreateMove_Called = true;
}

static void Orig_IN_MouseEvent(int mstate)
{
    s_origIN_MouseEvent_Called = true;
}

static void Orig_IN_Accumulate(void)
{
    s_origIN_Accumulate_Called = true;
}

static int Orig_HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
    s_origHUD_Key_Event_Called = true;
    return 1;
}

// -------------------------------------------------------------
// Test Window & Headless OpenGL Setup
// -------------------------------------------------------------
static HWND CreateTestGameWindow(void)
{
    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "Valve001";
    RegisterClassA(&wc);

    HWND hWnd = CreateWindowA("Valve001", "Counter-Strike", WS_OVERLAPPEDWINDOW, 0, 0, 800, 600, NULL, NULL, wc.hInstance, NULL);
    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);

    HDC hdc = GetDC(hWnd);
    PIXELFORMATDESCRIPTOR pfd = {
        sizeof(PIXELFORMATDESCRIPTOR),
        1,
        PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        PFD_TYPE_RGBA,
        32,
        0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0,
        24, 8, 0,
        PFD_MAIN_PLANE,
        0, 0, 0, 0
    };
    int pf = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pf, &pfd);
    HGLRC hglrc = wglCreateContext(hdc);
    wglMakeCurrent(hdc, hglrc);

    return hWnd;
}

static HMODULE g_hPluginBase = NULL;

static LONG WINAPI CrashHandler(PEXCEPTION_POINTERS pExceptionInfo)
{
    if (pExceptionInfo->ExceptionRecord->ExceptionCode == 0xE06D7363)
        return EXCEPTION_CONTINUE_SEARCH;

    printf("\n*** CRASH DETECTED! ***\n");
    printf("Exception Code: 0x%08lX\n", pExceptionInfo->ExceptionRecord->ExceptionCode);
    printf("Exception Address: 0x%p\n", pExceptionInfo->ExceptionRecord->ExceptionAddress);
    if (g_hPluginBase)
    {
        printf("DLL Base: 0x%p, RVA: +0x%lx\n", (void*)g_hPluginBase, (DWORD)pExceptionInfo->ExceptionRecord->ExceptionAddress - (DWORD)g_hPluginBase);
    }
    if (pExceptionInfo->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
    {
        ULONG_PTR isWrite = pExceptionInfo->ExceptionRecord->ExceptionInformation[0];
        ULONG_PTR targetAddr = pExceptionInfo->ExceptionRecord->ExceptionInformation[1];
        printf("Access Violation: Attempted to %s memory at 0x%08lx\n", isWrite ? "write" : "read", (unsigned long)targetAddr);
    }
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char* argv[])
{
    AddVectoredExceptionHandler(1, CrashHandler);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    printf("====================================================================\n");
    printf("  MILENSTONE 1 EMPIRICAL STRESS & CHALLENGE HARNESS (test_stress_m1)\n");
    printf("====================================================================\n\n");

    // -------------------------------------------------------------
    // Module 1: DLL Loading & ABI Check
    // -------------------------------------------------------------
    printf("[MODULE 1] Loading master_menu_local.dll & validating ABI v4...\n");
    char fullDllPath[MAX_PATH] = { 0 };
    GetFullPathNameA("master_menu_local.dll", MAX_PATH, fullDllPath, NULL);
    printf("  Resolved DLL path: %s\n", fullDllPath);

    HMODULE hPlugin = LoadLibraryExA(fullDllPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    g_hPluginBase = hPlugin;
    TEST_ASSERT(hPlugin != NULL, "master_menu_local.dll loaded via LoadLibraryExA");
    if (!hPlugin)
    {
        printf("FATAL: Could not load master_menu_local.dll (Error: %lu)\n", GetLastError());
        return 1;
    }

    typedef IBaseInterface* (*CreateInterfaceFn)(const char *pName, int *pReturnCode);
    CreateInterfaceFn pfnCreateInterface = (CreateInterfaceFn)GetProcAddress(hPlugin, "CreateInterface");
    TEST_ASSERT(pfnCreateInterface != NULL, "Export 'CreateInterface' found");
    if (!pfnCreateInterface) return 1;

    int retCode = -1;
    IPluginsV4* pPlugin = (IPluginsV4*)pfnCreateInterface(METAHOOK_PLUGIN_API_VERSION_V4, &retCode);
    TEST_ASSERT(pPlugin != NULL && retCode == 0, "CreateInterface(METAHOOK_PLUGIN_API_VERSION004) returned valid pointer");
    if (!pPlugin) return 1;

    const char* szVer = pPlugin->GetVersion();
    TEST_ASSERT(szVer != NULL && strstr(szVer, "MasterMenu CS2 Luxury") != NULL, "pPlugin->GetVersion() returns CS2 Luxury identity");

    // -------------------------------------------------------------
    // Module 2: Engine Setup & Command Registration
    // -------------------------------------------------------------
    printf("\n[MODULE 2] Initializing Plugin & Mock Engine functions...\n");
    cl_enginefunc_t engfuncs;
    memset(&engfuncs, 0, sizeof(engfuncs));
    engfuncs.pfnAddCommand = Mock_AddCommand;
    engfuncs.pfnClientCmd = Mock_ClientCmd;
    engfuncs.pfnSetMouseEnable = Mock_SetMouseEnable;
    engfuncs.GetViewAngles = Mock_GetViewAngles;
    engfuncs.pfnGetScreenInfo = Mock_GetScreenInfo;
    engfuncs.Con_Printf = Mock_Con_Printf;

    pPlugin->Init(NULL, NULL, NULL);
    pPlugin->LoadEngine(&engfuncs);

    cl_exportfuncs_t expfuncs_init;
    memset(&expfuncs_init, 0, sizeof(expfuncs_init));
    pPlugin->LoadClient(&expfuncs_init);
    if (expfuncs_init.HUD_Init)
        expfuncs_init.HUD_Init();

    TEST_ASSERT(s_cmdRegistered_master_menu == true, "Command 'master_menu' registered");
    TEST_ASSERT(s_cmdRegistered_plus_master_menu == true, "Command '+master_menu' registered");
    TEST_ASSERT(s_cmdRegistered_minus_master_menu == true, "Command '-master_menu' registered");
    TEST_ASSERT(s_cmdRegistered_mm_menu == true, "Command 'mm_menu' registered");

    // -------------------------------------------------------------
    // Module 3: Window & OpenGL Setup, Client Hooks
    // -------------------------------------------------------------
    printf("\n[MODULE 3] Creating Test Game Window (Valve001) & hooking exports...\n");
    HWND hGameWnd = CreateTestGameWindow();
    TEST_ASSERT(hGameWnd != NULL, "Valve001 game window created with active OpenGL context");

    cl_exportfuncs_t expfuncs;
    memset(&expfuncs, 0, sizeof(expfuncs));
    expfuncs.CL_CreateMove = Orig_CL_CreateMove;
    expfuncs.IN_MouseEvent = Orig_IN_MouseEvent;
    expfuncs.IN_Accumulate = Orig_IN_Accumulate;
    expfuncs.HUD_Key_Event = Orig_HUD_Key_Event;

    pPlugin->LoadClient(&expfuncs);

    TEST_ASSERT(expfuncs.HUD_Init != NULL, "Hook HUD_Init installed");
    TEST_ASSERT(expfuncs.HUD_VidInit != NULL, "Hook HUD_VidInit installed");
    TEST_ASSERT(expfuncs.HUD_Redraw != NULL, "Hook HUD_Redraw installed");
    TEST_ASSERT(expfuncs.HUD_Key_Event != NULL, "Hook HUD_Key_Event installed");
    TEST_ASSERT(expfuncs.IN_MouseEvent != NULL, "Hook IN_MouseEvent installed");
    TEST_ASSERT(expfuncs.IN_Accumulate != NULL, "Hook IN_Accumulate installed");
    TEST_ASSERT(expfuncs.CL_CreateMove != NULL, "Hook CL_CreateMove installed");
    TEST_ASSERT(expfuncs.HUD_Reset != NULL, "Hook HUD_Reset installed");

    expfuncs.HUD_Init();
    expfuncs.HUD_VidInit();

    // -------------------------------------------------------------
    // Module 4: HUD_Key_Event, WndProc & Debounce Stress
    // -------------------------------------------------------------
    printf("\n[MODULE 4] Stress-testing HUD_Key_Event & WndProc Key Consumption...\n");

    // 4.1 Menu Closed: normal keys pass through, 'L' toggles menu open
    s_origHUD_Key_Event_Called = false;
    int r1 = expfuncs.HUD_Key_Event(1, 'w', "+forward");
    TEST_ASSERT(r1 == 1 && s_origHUD_Key_Event_Called == true, "Menu closed: 'W' key passes to engine (+forward)");

    s_origHUD_Key_Event_Called = false;
    s_szLastClientCmd[0] = '\0';
    s_lastMouseEnable = -1;

    // Press 'L' to toggle menu
    int rL = expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    TEST_ASSERT(rL == 0, "Menu closed: 'L' key intercepted (HUD_Key_Event returns 0, blocking game binding)");
    TEST_ASSERT(s_origHUD_Key_Event_Called == false, "Menu closed: 'L' was NOT passed to original HUD_Key_Event");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-attack") != NULL, "Opening menu: unlatched -attack in clientcmd");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-forward") != NULL, "Opening menu: unlatched -forward in clientcmd");
    TEST_ASSERT(s_lastMouseEnable == 1, "Opening menu: mouse capture enabled (pfnSetMouseEnable(1))");

    // 4.2 Menu Open: ALL keys must be swallowed (return 0)
    printf("  Testing input consumption while menu is OPEN:\n");
    int rW = expfuncs.HUD_Key_Event(1, 'w', "+forward");
    TEST_ASSERT(rW == 0, "Menu open: 'W' (+forward) swallowed (returns 0)");

    int rA = expfuncs.HUD_Key_Event(1, 'a', "+moveleft");
    TEST_ASSERT(rA == 0, "Menu open: 'A' (+moveleft) swallowed (returns 0)");

    int rD = expfuncs.HUD_Key_Event(1, 'd', "+moveright");
    TEST_ASSERT(rD == 0, "Menu open: 'D' (+moveright) swallowed (returns 0)");

    int rSpace = expfuncs.HUD_Key_Event(1, 32, "+jump");
    TEST_ASSERT(rSpace == 0, "Menu open: SPACE (+jump) swallowed (returns 0)");

    int rDuck = expfuncs.HUD_Key_Event(1, 134, "+duck");
    TEST_ASSERT(rDuck == 0, "Menu open: CTRL (+duck) swallowed (returns 0)");

    int rSlot1 = expfuncs.HUD_Key_Event(1, '1', "slot1");
    TEST_ASSERT(rSlot1 == 0, "Menu open: '1' (slot1) swallowed (returns 0)");

    // 4.3 Debounce Stress on 'L':
    // If 'L' is pressed again immediately (< 150ms), does debounce prevent premature closing or rapid oscillation?
    printf("  Testing toggle debounce handling:\n");
    // We just opened menu ~5ms ago. Pressing 'L' immediately:
    int rL_rapid = expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    TEST_ASSERT(rL_rapid == 0, "Menu open: rapid 'L' returns 0 (swallowed)");

    // Still open? Test if 'W' is still swallowed!
    int rW_check = expfuncs.HUD_Key_Event(1, 'w', "+forward");
    TEST_ASSERT(rW_check == 0, "Menu open: still open after debounced 'L' press (< 150ms)");

    // Wait > 150ms for debounce window to expire
    Sleep(160);

    // Now press 'L' to close menu
    s_szLastClientCmd[0] = '\0';
    s_lastMouseEnable = -1;
    int rL_close = expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    TEST_ASSERT(rL_close == 0, "Menu open: 'L' after 160ms swallowed and closes menu");
    TEST_ASSERT(s_lastMouseEnable == 0, "Closing menu: mouse restored (pfnSetMouseEnable(0))");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-forward") != NULL, "Closing menu: unlatched -forward again");

    // Verify menu is actually closed now
    int rW_afterClose = expfuncs.HUD_Key_Event(1, 'w', "+forward");
    TEST_ASSERT(rW_afterClose == 1, "Menu closed: 'W' key once again passes to engine");

    // 4.4 ESC key behavior: Open menu, then press ESC
    Sleep(160);
    expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    int rEsc = expfuncs.HUD_Key_Event(1, 27, "cancelselect");
    TEST_ASSERT(rEsc == 0, "Menu open: ESC (27) swallowed and closes menu (cancelselect blocked)");
    int rW_afterEsc = expfuncs.HUD_Key_Event(1, 'w', "+forward");
    TEST_ASSERT(rW_afterEsc == 1, "Menu closed after ESC: normal game input restored");

    // 4.5 Win32 WndProc Debounce & Typematic Oscillation Protection
    printf("  Testing Win32 WndProc debounce and typematic oscillation protection:\n");
    Sleep(160);
    SendMessageA(hGameWnd, WM_KEYDOWN, 'L', 0);
    TEST_ASSERT(s_lastMouseEnable == 1, "WndProc WM_KEYDOWN 'L': opens menu");
    // Immediate typematic repeat (<150ms) must NOT close or flicker menu
    SendMessageA(hGameWnd, WM_KEYDOWN, 'L', 0);
    TEST_ASSERT(s_lastMouseEnable == 1, "WndProc typematic repeat: debounced, menu stays OPEN");
    // Wait >150ms for debounce window
    Sleep(160);
    SendMessageA(hGameWnd, WM_KEYDOWN, 'L', 0);
    TEST_ASSERT(s_lastMouseEnable == 0, "WndProc 'L' after 160ms: closes menu cleanly");
    // Verify VK_ESCAPE in WndProc
    Sleep(160);
    SendMessageA(hGameWnd, WM_KEYDOWN, 'L', 0);
    TEST_ASSERT(s_lastMouseEnable == 1, "WndProc: menu reopened");
    SendMessageA(hGameWnd, WM_KEYDOWN, VK_ESCAPE, 0);
    TEST_ASSERT(s_lastMouseEnable == 0, "WndProc: VK_ESCAPE closes menu immediately");

    // -------------------------------------------------------------
    // Module 5: HUD_CL_CreateMove Zeroing & Viewangle Preservation
    // -------------------------------------------------------------
    printf("\n[MODULE 5] Stress-testing HUD_CL_CreateMove & Camera Centering Prevention...\n");

    // Set mock viewangles in engine
    s_mockViewAngles[0] = 38.75f;  // Pitch looking down
    s_mockViewAngles[1] = -142.5f; // Yaw facing backwards
    s_mockViewAngles[2] = 0.0f;

    // Open menu
    Sleep(160);
    expfuncs.HUD_Key_Event(1, 'l', "impulse 100");

    struct usercmd_s dirtyCmd;
    memset(&dirtyCmd, 0, sizeof(dirtyCmd));
    dirtyCmd.forwardmove = 400.0f;
    dirtyCmd.sidemove = -400.0f;
    dirtyCmd.upmove = 250.0f;
    dirtyCmd.buttons = 0xFFFF; // All buttons held
    dirtyCmd.impulse = 100;
    dirtyCmd.weaponselect = 3;
    dirtyCmd.viewangles[0] = 0.0f; // Dirty zero angles
    dirtyCmd.viewangles[1] = 0.0f;
    dirtyCmd.viewangles[2] = 0.0f;

    s_origCL_CreateMove_Called = false;
    expfuncs.CL_CreateMove(0.016f, &dirtyCmd, 1);

    TEST_ASSERT(dirtyCmd.forwardmove == 0.0f, "CreateMove while menu open: forwardmove is 0.0f (movement blocked)");
    TEST_ASSERT(dirtyCmd.sidemove == 0.0f, "CreateMove while menu open: sidemove is 0.0f (movement blocked)");
    TEST_ASSERT(dirtyCmd.upmove == 0.0f, "CreateMove while menu open: upmove is 0.0f (jump blocked)");
    TEST_ASSERT(dirtyCmd.buttons == 0, "CreateMove while menu open: buttons is 0 (shooting/actions blocked)");
    TEST_ASSERT(dirtyCmd.impulse == 0, "CreateMove while menu open: impulse is 0");
    TEST_ASSERT(dirtyCmd.weaponselect == 0, "CreateMove while menu open: weaponselect is 0");
    TEST_ASSERT(fabsf(dirtyCmd.viewangles[0] - 38.75f) < 0.001f, "CreateMove while menu open: viewangles[0] preserved (pitch lock)");
    TEST_ASSERT(fabsf(dirtyCmd.viewangles[1] - (-142.5f)) < 0.001f, "CreateMove while menu open: viewangles[1] preserved (yaw lock)");
    TEST_ASSERT(dirtyCmd.viewangles[2] == 0.0f, "CreateMove while menu open: viewangles[2] is 0.0f (roll)");
    TEST_ASSERT(s_origCL_CreateMove_Called == false, "CreateMove while menu open: client.dll CL_CreateMove NOT called (camera centering avoided)");

    // Close menu and verify CreateMove passes to client.dll
    Sleep(160);
    expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    s_origCL_CreateMove_Called = false;
    expfuncs.CL_CreateMove(0.016f, &dirtyCmd, 1);
    TEST_ASSERT(s_origCL_CreateMove_Called == true, "CreateMove while menu closed: delegates to client.dll CL_CreateMove");

    // -------------------------------------------------------------
    // Module 6: Input Unlatching (Attack & Movement Keys Held)
    // -------------------------------------------------------------
    printf("\n[MODULE 6] Stress-testing Input Unlatching when opening while firing/moving...\n");

    // Simulate player holding Mouse1, Mouse2, W, D when opening menu
    s_szLastClientCmd[0] = '\0';
    s_nClientCmdCount = 0;

    Sleep(160);
    expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-attack;") != NULL, "Unlatching: -attack dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-attack2;") != NULL, "Unlatching: -attack2 dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-forward;") != NULL, "Unlatching: -forward dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-back;") != NULL, "Unlatching: -back dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-moveright;") != NULL, "Unlatching: -moveright dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-moveleft;") != NULL, "Unlatching: -moveleft dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-speed;") != NULL, "Unlatching: -speed dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-duck;") != NULL, "Unlatching: -duck dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-jump;") != NULL, "Unlatching: -jump dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-use;") != NULL, "Unlatching: -use dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-reload;") != NULL, "Unlatching: -reload dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "cancelselect;") != NULL, "Unlatching: cancelselect dispatched");

    // While menu open, mouse events must NOT reach engine
    s_origIN_MouseEvent_Called = false;
    expfuncs.IN_MouseEvent(1 | 2 | 4);
    TEST_ASSERT(s_origIN_MouseEvent_Called == false, "Mouse click while menu open: engine IN_MouseEvent NOT called");

    s_origIN_Accumulate_Called = false;
    expfuncs.IN_Accumulate();
    TEST_ASSERT(s_origIN_Accumulate_Called == false, "Mouse move while menu open: engine IN_Accumulate NOT called");

    // Close menu
    Sleep(160);
    s_szLastClientCmd[0] = '\0';
    expfuncs.HUD_Key_Event(1, 'l', "impulse 100");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-attack;") != NULL, "Closing menu unlatch: -attack dispatched to prevent stuck fire");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-forward;") != NULL, "Closing menu unlatch: -forward dispatched to prevent stuck walk");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-speed;") != NULL, "Closing menu unlatch: -speed dispatched to prevent stuck walk");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-duck;") != NULL, "Closing menu unlatch: -duck dispatched to prevent stuck crouch");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-jump;") != NULL, "Closing menu unlatch: -jump dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-use;") != NULL, "Closing menu unlatch: -use dispatched");
    TEST_ASSERT(strstr(s_szLastClientCmd, "-reload;") != NULL, "Closing menu unlatch: -reload dispatched");

    // -------------------------------------------------------------
    // Module 7: OpenGL State Handling & Matrix Stack Protection
    // -------------------------------------------------------------
    printf("\n[MODULE 7] Stress-testing OpenGL Matrix & Attribute State Protection in HUD_Redraw...\n");

    // 7.1 Verify HUD_Redraw is NO-OP when menu is closed
    // Set custom matrix and viewport
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(-15.0, 15.0, -25.0, 25.0, -2.0, 2.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glTranslatef(123.0f, 456.0f, 789.0f);

    glViewport(10, 20, 300, 400);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);

    float mvBefore[16], prBefore[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mvBefore);
    glGetFloatv(GL_PROJECTION_MATRIX, prBefore);
    GLint vpBefore[4];
    glGetIntegerv(GL_VIEWPORT, vpBefore);

    // Call HUD_Redraw while closed
    expfuncs.HUD_Redraw(1.0f, 0);

    float mvAfter[16], prAfter[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mvAfter);
    glGetFloatv(GL_PROJECTION_MATRIX, prAfter);
    GLint vpAfter[4];
    glGetIntegerv(GL_VIEWPORT, vpAfter);

    TEST_ASSERT(memcmp(mvBefore, mvAfter, sizeof(mvBefore)) == 0, "Closed HUD_Redraw: MODELVIEW matrix 100% untouched");
    TEST_ASSERT(memcmp(prBefore, prAfter, sizeof(prBefore)) == 0, "Closed HUD_Redraw: PROJECTION matrix 100% untouched");
    TEST_ASSERT(memcmp(vpBefore, vpAfter, sizeof(vpBefore)) == 0, "Closed HUD_Redraw: Viewport 100% untouched");

    // 7.2 Open menu and render ImGui frame
    Sleep(160);
    expfuncs.HUD_Key_Event(1, 'l', "impulse 100");

    // Generate dummy texture to test texture restoration
    GLuint dummyTex = 0;
    glGenTextures(1, &dummyTex);
    glBindTexture(GL_TEXTURE_2D, dummyTex);

    glGetFloatv(GL_MODELVIEW_MATRIX, mvBefore);
    glGetFloatv(GL_PROJECTION_MATRIX, prBefore);
    glGetIntegerv(GL_VIEWPORT, vpBefore);
    GLint texBefore = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texBefore);
    GLboolean depthBefore = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendBefore = glIsEnabled(GL_BLEND);
    GLboolean cullBefore = glIsEnabled(GL_CULL_FACE);

    // Render ImGui menu
    expfuncs.HUD_Redraw(1.0f, 0);

    glGetFloatv(GL_MODELVIEW_MATRIX, mvAfter);
    glGetFloatv(GL_PROJECTION_MATRIX, prAfter);
    glGetIntegerv(GL_VIEWPORT, vpAfter);
    GLint texAfter = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texAfter);
    GLboolean depthAfter = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendAfter = glIsEnabled(GL_BLEND);
    GLboolean cullAfter = glIsEnabled(GL_CULL_FACE);

    bool bMvMatch = true;
    for (int i = 0; i < 16; i++) {
        if (fabsf(mvBefore[i] - mvAfter[i]) > 0.0001f) bMvMatch = false;
    }
    TEST_ASSERT(bMvMatch, "Open HUD_Redraw: MODELVIEW matrix restored cleanly via glPopMatrix");

    bool bPrMatch = true;
    for (int i = 0; i < 16; i++) {
        if (fabsf(prBefore[i] - prAfter[i]) > 0.0001f) bPrMatch = false;
    }
    TEST_ASSERT(bPrMatch, "Open HUD_Redraw: PROJECTION matrix restored cleanly via glPopMatrix");
    TEST_ASSERT(memcmp(vpBefore, vpAfter, sizeof(vpBefore)) == 0, "Open HUD_Redraw: Viewport restored cleanly");
    TEST_ASSERT(texBefore == texAfter, "Open HUD_Redraw: GL_TEXTURE_BINDING_2D restored cleanly");
    TEST_ASSERT(depthBefore == depthAfter, "Open HUD_Redraw: GL_DEPTH_TEST state restored cleanly");
    TEST_ASSERT(blendBefore == blendAfter, "Open HUD_Redraw: GL_BLEND state restored cleanly");
    TEST_ASSERT(cullBefore == cullAfter, "Open HUD_Redraw: GL_CULL_FACE state restored cleanly");

    // Clean up GL
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glDeleteTextures(1, &dummyTex);

    // -------------------------------------------------------------
    // Module 8: Reset Hook & Cleanup
    // -------------------------------------------------------------
    printf("\n[MODULE 8] Testing HUD_Reset & Plugin Shutdown...\n");
    // While open, calling HUD_Reset should close menu cleanly
    expfuncs.HUD_Reset();
    int rW_afterReset = expfuncs.HUD_Key_Event(1, 'w', "+forward");
    TEST_ASSERT(rW_afterReset == 1, "HUD_Reset: Menu closed on map change / respawn, game input restored");

    pPlugin->Shutdown();
    FreeLibrary(hPlugin);

    // Summary
    printf("\n====================================================================\n");
    printf("  SUMMARY OF EMPIRICAL TESTS: %d Ran | %d Passed | %d Failed\n", g_TestsRun, g_TestsPassed, g_TestsFailed);
    printf("====================================================================\n");

    return (g_TestsFailed == 0) ? 0 : 1;
}
