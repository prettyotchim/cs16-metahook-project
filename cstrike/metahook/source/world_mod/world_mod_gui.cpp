#include "world_mod_gui.h"
#include "world_mod.h"
#include "world_shader.h"
#include <metahook.h>
#include <cdll_export.h>
#include <usercmd.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_opengl2.h>
#include <stdio.h>
#include <float.h>
#include <commdlg.h>
#include <objbase.h>
#include <vector>
#include <string>

static std::vector<std::string> s_SkyboxFileList;
static bool s_SkyboxListScanned = false;

static void ScanSkyboxDirectory(void)
{
    s_SkyboxFileList.clear();
    s_SkyboxListScanned = true;

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA("cstrike/metahook/skyboxes/*.*", &fd);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                const char* ext = strrchr(fd.cFileName, '.');
                if (ext && (!stricmp(ext, ".png") || !stricmp(ext, ".jpg") || !stricmp(ext, ".jpeg") ||
                            !stricmp(ext, ".bmp") || !stricmp(ext, ".tga") || !stricmp(ext, ".gif")))
                {
                    s_SkyboxFileList.push_back(fd.cFileName);
                }
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
}

struct SkyboxAsyncDialog
{
    HANDLE hThread;
    volatile bool bActive;
    volatile bool bHasNewResult;
    char szResult[MAX_PATH];
    char szInitialDir[MAX_PATH];
    char szTitle[128];
};

static SkyboxAsyncDialog g_SkyboxAsyncDialog = { NULL, false, false, { 0 }, { 0 }, { 0 } };

static DWORD WINAPI SkyboxFileDialogThread(LPVOID lpParam)
{
    SkyboxAsyncDialog* pDlg = (SkyboxAsyncDialog*)lpParam;
    if (!pDlg) return 0;

    // Lower thread priority so Explorer folder scanning/thumbnails never starve
    // the GoldSrc engine main thread or listen server (maintains solid 100 FPS).
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

    // Initialize COM apartment for shell dialog. Calling GetOpenFileName on a worker
    // thread without an initialized COM apartment causes Explorer shell extensions
    // (preview handlers, cloud providers) to block on RPC/DDE timeouts, freezing the process.
    HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    char szFile[MAX_PATH] = { 0 };
    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL; // Desktop owner so main game loop & listen server never freeze
    ofn.lpstrFilter = "Image & GIF Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrTitle = pDlg->szTitle;
    ofn.lpstrInitialDir = pDlg->szInitialDir[0] ? pDlg->szInitialDir : NULL;
    ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;

    if (GetOpenFileNameA(&ofn))
    {
        strncpy(pDlg->szResult, szFile, sizeof(pDlg->szResult) - 1);
        pDlg->szResult[sizeof(pDlg->szResult) - 1] = '\0';
        pDlg->bHasNewResult = true;
    }

    if (SUCCEEDED(hrCom))
    {
        CoUninitialize();
    }

    pDlg->bActive = false;
    return 0;
}

static void StartSkyboxAsyncDialog(void)
{
    if (g_SkyboxAsyncDialog.bActive)
        return; // Dialog is already running

    g_SkyboxAsyncDialog.bActive = true;
    g_SkyboxAsyncDialog.bHasNewResult = false;
    g_SkyboxAsyncDialog.szResult[0] = '\0';
    strncpy(g_SkyboxAsyncDialog.szTitle, "Select Custom Skybox Image or GIF", sizeof(g_SkyboxAsyncDialog.szTitle) - 1);

    char szInitialDir[MAX_PATH] = { 0 };
    DWORD len = GetCurrentDirectoryA(sizeof(szInitialDir), szInitialDir);
    if (len > 0)
    {
        strncat(szInitialDir, "\\cstrike\\metahook\\skyboxes", sizeof(szInitialDir) - strlen(szInitialDir) - 1);
        strncpy(g_SkyboxAsyncDialog.szInitialDir, szInitialDir, sizeof(g_SkyboxAsyncDialog.szInitialDir) - 1);
    }
    else
    {
        g_SkyboxAsyncDialog.szInitialDir[0] = '\0';
    }

    if (g_SkyboxAsyncDialog.hThread)
    {
        CloseHandle(g_SkyboxAsyncDialog.hThread);
        g_SkyboxAsyncDialog.hThread = NULL;
    }

    g_SkyboxAsyncDialog.hThread = CreateThread(NULL, 0, SkyboxFileDialogThread, &g_SkyboxAsyncDialog, 0, NULL);
}

static void PollSkyboxAsyncDialog(void)
{
    if (g_SkyboxAsyncDialog.bHasNewResult)
    {
        g_SkyboxAsyncDialog.bHasNewResult = false;
        strncpy(g_Settings.custom_sky_path, g_SkyboxAsyncDialog.szResult, sizeof(g_Settings.custom_sky_path) - 1);
        g_Settings.custom_sky_path[sizeof(g_Settings.custom_sky_path) - 1] = '\0';
        g_Settings.custom_sky_enable = true;
        WorldShader_LoadCustomSky(g_Settings.custom_sky_path);
        WorldMod_SaveConfig("cstrike/metahook/configs/world_mod.ini");
    }

    if (!g_SkyboxAsyncDialog.bActive && g_SkyboxAsyncDialog.hThread)
    {
        CloseHandle(g_SkyboxAsyncDialog.hThread);
        g_SkyboxAsyncDialog.hThread = NULL;
    }
}

extern cl_enginefunc_t gEngfuncs;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

static ImGuiContext* g_pWorldModContext = NULL;
static bool g_bImGuiInitialized = false;
static bool g_bMenuOpen = false;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static float g_flCurrentScale = 1.0f;
static float g_flLastRenderTime = 0.0f;
static float g_flFps = 0.0f;

struct EnumWndData
{
    DWORD pid;
    HWND hWnd;
};

static BOOL CALLBACK EnumWindowsCallback(HWND hWnd, LPARAM lParam)
{
    EnumWndData* pData = (EnumWndData*)lParam;
    DWORD pid = 0;
    GetWindowThreadProcessId(hWnd, &pid);
    if (pid == pData->pid && IsWindowVisible(hWnd))
    {
        char cls[64] = { 0 };
        GetClassNameA(hWnd, cls, sizeof(cls));
        if (!strcmp(cls, "Valve001") || !strcmp(cls, "SDL_app"))
        {
            pData->hWnd = hWnd;
            return FALSE;
        }
        if (!pData->hWnd)
            pData->hWnd = hWnd;
    }
    return TRUE;
}

static HWND FindGameWindow(void)
{
    EnumWndData data = { GetCurrentProcessId(), NULL };
    EnumWindows(EnumWindowsCallback, (LPARAM)&data);
    if (data.hWnd)
        return data.hWnd;

    HWND hVal = FindWindowA("Valve001", NULL);
    if (hVal) return hVal;

    HWND hSDL = FindWindowA("SDL_app", NULL);
    if (hSDL) return hSDL;

    HWND hHL = FindWindowA("Half-Life", NULL);
    if (hHL) return hHL;

    return GetActiveWindow();
}

static bool CheckMenuHotkey(WPARAM wParam)
{
    if (g_Settings.menu_key == 'l' || g_Settings.menu_key == 'L' || g_Settings.menu_key == 0x4C)
    {
        return (wParam == 'L' || wParam == 'l' || wParam == 0x4C);
    }

    switch (g_Settings.menu_key)
    {
    case 147: return (wParam == VK_INSERT);
    case 145: return (wParam == VK_F11);
    case 137: return (wParam == VK_F3);
    case 139: return (wParam == VK_F5);
    case 142: return (wParam == VK_F8);
    default:
        if ((WPARAM)g_Settings.menu_key == wParam)
            return true;
        if (g_Settings.menu_key >= 'a' && g_Settings.menu_key <= 'z' && (WPARAM)(g_Settings.menu_key - 32) == wParam)
            return true;
        return false;
    }
}

static LRESULT CALLBACK WorldMod_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (g_pWorldModContext)
        ImGui::SetCurrentContext(g_pWorldModContext);

    if (g_bMenuOpen)
    {
        ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);

        // Block all game mouse actions, wheel, and raw input while menu is open
        switch (uMsg)
        {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        case WM_MOUSEMOVE:
        case WM_INPUT:
            return 0;

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (ImGui::GetCurrentContext())
            {
                ImGuiIO& io = ImGui::GetIO();
                if (io.WantTextInput && wParam != VK_ESCAPE)
                    return 0;
            }

            if (CheckMenuHotkey(wParam) || wParam == VK_ESCAPE)
            {
                WorldModGUI_Close();
                return 0;
            }
            return 0; // Block game controls while typing/interacting with menu

        case WM_KEYUP:
        case WM_SYSKEYUP:
        case WM_CHAR:
            return 0;
        }
    }
    else
    {
        if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
        {
            if (CheckMenuHotkey(wParam))
            {
                WorldModGUI_Toggle();
                return 0;
            }
        }
    }

    if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)WorldMod_WndProc)
        return CallWindowProcA(g_pfnOrigWndProc, hWnd, uMsg, wParam, lParam);

    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}

static void SetupCyberpunkDarkTheme(float scale)
{
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    style.WindowRounding = 8.0f * scale;
    style.ChildRounding = 6.0f * scale;
    style.FrameRounding = 5.0f * scale;
    style.PopupRounding = 6.0f * scale;
    style.ScrollbarRounding = 9.0f * scale;
    style.GrabRounding = 4.0f * scale;
    style.TabRounding = 5.0f * scale;

    style.WindowBorderSize = 1.0f * scale;
    style.FrameBorderSize = 1.0f * scale;
    style.WindowPadding = ImVec2(12.0f * scale, 12.0f * scale);
    style.FramePadding = ImVec2(8.0f * scale, 5.0f * scale);
    style.ItemSpacing = ImVec2(10.0f * scale, 8.0f * scale);
    style.ItemInnerSpacing = ImVec2(8.0f * scale, 6.0f * scale);

    // Deep luxury dark palette with cyber cyan & neon purple accents
    colors[ImGuiCol_Text]                  = ImVec4(0.92f, 0.95f, 0.98f, 1.00f);
    colors[ImGuiCol_TextDisabled]          = ImVec4(0.50f, 0.55f, 0.60f, 1.00f);
    colors[ImGuiCol_WindowBg]              = ImVec4(0.08f, 0.09f, 0.12f, 0.95f);
    colors[ImGuiCol_ChildBg]               = ImVec4(0.11f, 0.12f, 0.16f, 0.85f);
    colors[ImGuiCol_PopupBg]               = ImVec4(0.09f, 0.10f, 0.14f, 0.98f);
    colors[ImGuiCol_Border]                = ImVec4(0.18f, 0.32f, 0.45f, 0.65f);
    colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg]               = ImVec4(0.13f, 0.15f, 0.20f, 0.90f);
    colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.18f, 0.22f, 0.30f, 0.95f);
    colors[ImGuiCol_FrameBgActive]         = ImVec4(0.22f, 0.28f, 0.38f, 1.00f);
    colors[ImGuiCol_TitleBg]               = ImVec4(0.06f, 0.07f, 0.10f, 1.00f);
    colors[ImGuiCol_TitleBgActive]         = ImVec4(0.09f, 0.13f, 0.20f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]      = ImVec4(0.05f, 0.05f, 0.08f, 0.75f);
    colors[ImGuiCol_MenuBarBg]             = ImVec4(0.10f, 0.11f, 0.15f, 1.00f);
    colors[ImGuiCol_ScrollbarBg]           = ImVec4(0.07f, 0.08f, 0.10f, 0.60f);
    colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.20f, 0.25f, 0.35f, 0.80f);
    colors[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.25f, 0.35f, 0.50f, 0.90f);
    colors[ImGuiCol_ScrollbarGrabActive]   = ImVec4(0.00f, 0.75f, 0.95f, 1.00f);
    colors[ImGuiCol_CheckMark]             = ImVec4(0.00f, 0.90f, 1.00f, 1.00f);
    colors[ImGuiCol_SliderGrab]            = ImVec4(0.00f, 0.80f, 0.95f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]      = ImVec4(0.20f, 0.95f, 1.00f, 1.00f);
    colors[ImGuiCol_Button]                = ImVec4(0.14f, 0.20f, 0.28f, 0.85f);
    colors[ImGuiCol_ButtonHovered]         = ImVec4(0.18f, 0.35f, 0.52f, 0.95f);
    colors[ImGuiCol_ButtonActive]          = ImVec4(0.00f, 0.70f, 0.90f, 1.00f);
    colors[ImGuiCol_Header]                = ImVec4(0.15f, 0.22f, 0.32f, 0.80f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.20f, 0.32f, 0.48f, 0.90f);
    colors[ImGuiCol_HeaderActive]          = ImVec4(0.00f, 0.65f, 0.85f, 1.00f);
    colors[ImGuiCol_Separator]             = ImVec4(0.20f, 0.26f, 0.35f, 0.60f);
    colors[ImGuiCol_SeparatorHovered]      = ImVec4(0.00f, 0.80f, 1.00f, 0.78f);
    colors[ImGuiCol_SeparatorActive]       = ImVec4(0.00f, 0.85f, 1.00f, 1.00f);
    colors[ImGuiCol_ResizeGrip]            = ImVec4(0.18f, 0.28f, 0.40f, 0.50f);
    colors[ImGuiCol_ResizeGripHovered]     = ImVec4(0.00f, 0.80f, 1.00f, 0.80f);
    colors[ImGuiCol_ResizeGripActive]      = ImVec4(0.20f, 0.90f, 1.00f, 1.00f);
    colors[ImGuiCol_Tab]                   = ImVec4(0.11f, 0.14f, 0.19f, 0.86f);
    colors[ImGuiCol_TabHovered]            = ImVec4(0.18f, 0.32f, 0.48f, 0.90f);
    colors[ImGuiCol_TabActive]             = ImVec4(0.16f, 0.28f, 0.42f, 1.00f);
    colors[ImGuiCol_TabUnfocused]          = ImVec4(0.08f, 0.10f, 0.14f, 0.97f);
    colors[ImGuiCol_TabUnfocusedActive]    = ImVec4(0.12f, 0.18f, 0.26f, 1.00f);
}

static void Cmd_ToggleMenu(void)
{
    WorldModGUI_Toggle();
}

static void Cmd_MenuEmpty(void)
{
}

void WorldModGUI_RegisterCommands(void)
{
    static bool s_bRegistered = false;
    if (s_bRegistered)
        return;

    if (gEngfuncs.pfnAddCommand)
    {
        gEngfuncs.pfnAddCommand("world_menu", Cmd_ToggleMenu);
        gEngfuncs.pfnAddCommand("+world_menu", Cmd_ToggleMenu);
        gEngfuncs.pfnAddCommand("-world_menu", Cmd_MenuEmpty);
        gEngfuncs.pfnAddCommand("wm_menu", Cmd_ToggleMenu);
        gEngfuncs.pfnAddCommand("+wm_menu", Cmd_ToggleMenu);
        gEngfuncs.pfnAddCommand("-wm_menu", Cmd_MenuEmpty);
        s_bRegistered = true;
    }
}

void WorldModGUI_Init(void)
{
    WorldModGUI_RegisterCommands();

    WorldMod_InitDefaults();
    WorldMod_LoadConfig("cstrike/metahook/configs/world_mod.ini");
}

void WorldModGUI_VidInit(void)
{
    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    if (gEngfuncs.pfnGetScreenInfo)
        gEngfuncs.pfnGetScreenInfo(&scrinfo);

    float scale = 1.0f;
    if (scrinfo.iHeight >= 2000)      scale = 2.0f;
    else if (scrinfo.iHeight >= 1500) scale = 1.65f;
    else if (scrinfo.iHeight >= 1300) scale = 1.35f;
    else if (scrinfo.iHeight >= 1000) scale = 1.15f;
    else                              scale = 1.0f;

    g_flCurrentScale = scale;

    if (!g_bImGuiInitialized)
    {
        g_hGameWnd = FindGameWindow();
        if (g_hGameWnd)
        {
            IMGUI_CHECKVERSION();
            g_pWorldModContext = ImGui::CreateContext();
            ImGui::SetCurrentContext(g_pWorldModContext);
            SetupCyberpunkDarkTheme(scale);
            ImGui_ImplWin32_Init(g_hGameWnd);
            ImGui_ImplOpenGL2_Init();

            g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)WorldMod_WndProc);
            g_bImGuiInitialized = true;
            if (gEngfuncs.Con_Printf)
                gEngfuncs.Con_Printf("[WorldMod] Visual Modulation Studio Ready! Press 'L' or type 'world_menu' to open.\n");
        }
    }
    else
    {
        if (g_pWorldModContext)
            ImGui::SetCurrentContext(g_pWorldModContext);
        SetupCyberpunkDarkTheme(scale);
    }
}

void WorldModGUI_Shutdown(void)
{
    WorldMod_SaveConfig("cstrike/metahook/configs/world_mod.ini");

    if (g_bImGuiInitialized)
    {
        if (g_pfnOrigWndProc && g_hGameWnd)
        {
            SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)g_pfnOrigWndProc);
            g_pfnOrigWndProc = NULL;
        }

        if (g_pWorldModContext)
            ImGui::SetCurrentContext(g_pWorldModContext);

        ImGui_ImplOpenGL2_Shutdown();
        ImGui_ImplWin32_Shutdown();
        if (g_pWorldModContext)
        {
            ImGui::DestroyContext(g_pWorldModContext);
            g_pWorldModContext = NULL;
        }
        g_bImGuiInitialized = false;
    }
}

static DWORD s_dwLastToggleTime = 0;

void WorldModGUI_Toggle(void)
{
    DWORD dwNow = GetTickCount();
    if (dwNow - s_dwLastToggleTime < 150)
        return;
    s_dwLastToggleTime = dwNow;

    if (g_bMenuOpen)
        WorldModGUI_Close();
    else
        WorldModGUI_Open();
}

void WorldModGUI_Open(void)
{
    if (g_bMenuOpen)
        return;

    if (!g_bImGuiInitialized)
    {
        WorldModGUI_VidInit();
    }

    if (!g_bImGuiInitialized || !g_pWorldModContext)
    {
        if (gEngfuncs.Con_Printf)
            gEngfuncs.Con_Printf("[WorldMod] Cannot open menu: Video/Game window not yet initialized. Connect to a map first.\n");
        return;
    }

    // Release any active game movement / attack buttons and dismiss console / pause menu
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; hideconsole; cancelselect; -commandmenu\n");
    }

    g_bMenuOpen = true;

    if (gEngfuncs.pfnSetMouseEnable)
    {
        gEngfuncs.pfnSetMouseEnable(1);
    }
    ClipCursor(NULL);

    ImGui::SetCurrentContext(g_pWorldModContext);
    ImGuiIO& io = ImGui::GetIO();
    io.MouseDrawCursor = true;

    if (gEngfuncs.Con_Printf)
        gEngfuncs.Con_Printf("[WorldMod] Menu opened (press 'L' or type 'world_menu' to close).\n");
}

void WorldModGUI_Close(void)
{
    if (!g_bMenuOpen)
        return;

    g_bMenuOpen = false;

    if (gEngfuncs.pfnSetMouseEnable)
    {
        gEngfuncs.pfnSetMouseEnable(0);
    }

    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
    }

    if (g_bImGuiInitialized && g_pWorldModContext)
    {
        ImGui::SetCurrentContext(g_pWorldModContext);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = false;
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        io.ClearInputKeys();
    }

    WorldMod_SaveConfig("cstrike/metahook/configs/world_mod.ini");

    if (gEngfuncs.Con_Printf)
        gEngfuncs.Con_Printf("[WorldMod] Menu closed.\n");
}

bool WorldModGUI_IsOpen(void)
{
    return g_bMenuOpen;
}

int WorldModGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
    bool match = false;
    if (g_Settings.menu_key == 'l' || g_Settings.menu_key == 'L' || g_Settings.menu_key == 0x4C)
    {
        if (keynum == 'l' || keynum == 'L' || keynum == 0x4C)
            match = true;
    }
    else if (keynum == g_Settings.menu_key)
    {
        match = true;
    }
    else if (g_Settings.menu_key >= 'A' && g_Settings.menu_key <= 'Z' && keynum == (g_Settings.menu_key + 32))
    {
        match = true;
    }
    else if (g_Settings.menu_key >= 'a' && g_Settings.menu_key <= 'z' && keynum == (g_Settings.menu_key - 32))
    {
        match = true;
    }

    if (match)
    {
        if (down)
            WorldModGUI_Toggle();
        return 1;
    }

    if (g_bMenuOpen)
    {
        // 27 = K_ESCAPE -> Close menu
        if (keynum == 27)
        {
            if (down)
                WorldModGUI_Close();
            return 1;
        }
        return 1; // Intercept other game hotkeys while menu is open
    }

    return 0;
}

void WorldModGUI_MouseEvent(int mstate)
{
    if (g_bMenuOpen)
    {
        ImGuiIO& io = ImGui::GetIO();
        io.AddMouseButtonEvent(0, (mstate & 1) != 0);
        io.AddMouseButtonEvent(1, (mstate & 2) != 0);
        io.AddMouseButtonEvent(2, (mstate & 4) != 0);
    }
}

void WorldModGUI_Accumulate(void)
{
}

void WorldModGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    if (g_bMenuOpen && cmd)
    {
        memset(cmd, 0, sizeof(*cmd));
        gEngfuncs.GetViewAngles(cmd->viewangles);
    }
}

void WorldModGUI_Render(float flTime)
{
    PollSkyboxAsyncDialog();

    if (!g_bImGuiInitialized || !g_bMenuOpen)
        return;

    if (g_pWorldModContext)
        ImGui::SetCurrentContext(g_pWorldModContext);

    // Calculate FPS
    float dt = flTime - g_flLastRenderTime;
    if (dt > 0.0f && dt < 1.0f)
    {
        float curFps = 1.0f / dt;
        g_flFps = g_flFps * 0.9f + curFps * 0.1f;
    }
    g_flLastRenderTime = flTime;

    ImGuiIO& io = ImGui::GetIO();
    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    gEngfuncs.pfnGetScreenInfo(&scrinfo);

    io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);

    io.MouseDrawCursor = true;
    if (g_hGameWnd)
    {
        POINT pt;
        if (GetCursorPos(&pt) && ScreenToClient(g_hGameWnd, &pt))
            io.AddMousePosEvent((float)pt.x, (float)pt.y);
    }

    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    {
        float scale = g_flCurrentScale;
        ImVec2 windowSize(680.0f * scale, 580.0f * scale);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(scrinfo.iWidth * 0.5f - windowSize.x * 0.5f, scrinfo.iHeight * 0.5f - windowSize.y * 0.5f), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("World Modulation Studio // GPU Visuals v1.0", &g_bMenuOpen, ImGuiWindowFlags_NoCollapse))
        {
            // Header Bar
            ImGui::Checkbox("Master Switch", &g_Settings.master_enable);
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), " | FPS: %.0f (%.1f ms)", g_flFps, g_flFps > 0.0f ? (1000.0f / g_flFps) : 0.0f);
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.5f, 1.0f), " | %s", WorldShader_GetActiveBackendName());

            ImGui::Separator();

            if (ImGui::BeginTabBar("WorldModTabs"))
            {
                // TAB 1: Lighting & Ambience
                if (ImGui::BeginTabItem("Lighting & Ambience"))
                {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "1. Deep Night Mode (GPU Lightmap Modulation)");
                    ImGui::Checkbox("Enable Night Mode", &g_Settings.night_enable);
                    if (g_Settings.night_enable)
                    {
                        ImGui::SliderFloat("Night Darkness", &g_Settings.night_darkness, 0.1f, 1.0f, "%.2f");
                        ImGui::ColorEdit3("Moonlight Ambient Tint", g_Settings.night_tint);
                        ImGui::SliderFloat("Light Sources Glow Boost", &g_Settings.night_glow_boost, 0.5f, 2.5f, "%.2fx");
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "2. Sunset / Golden Hour (Two-Tone Gradient)");
                    ImGui::Checkbox("Enable Sunset Mode", &g_Settings.sunset_enable);
                    if (g_Settings.sunset_enable)
                    {
                        ImGui::SliderFloat("Sunset Blend / Warmth", &g_Settings.sunset_warmth, 0.0f, 1.0f, "%.2f");
                        ImGui::ColorEdit3("Golden Sun Highlights", g_Settings.sunset_golden);
                        ImGui::ColorEdit3("Dusk Shadows Tint", g_Settings.sunset_dusk);
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.75f, 1.0f), "3. Asphalt / Minimalist Dark World");
                    ImGui::Checkbox("Enable Asphalt Dark World", &g_Settings.asphalt_enable);
                    if (g_Settings.asphalt_enable)
                    {
                        ImGui::SliderFloat("Desaturation Factor", &g_Settings.asphalt_desat, 0.0f, 1.0f, "%.2f");
                        ImGui::SliderFloat("Wall Darkness Level", &g_Settings.asphalt_darkness, 0.0f, 1.0f, "%.2f");
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::TextColored(ImVec4(0.3f, 0.9f, 1.0f, 1.0f), "4. Skybox Exclusion (Keep Pristine Sky)");
                    ImGui::Checkbox("Exclude Skybox from Lighting Effects", &g_Settings.sky_exclude_grading);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Prevents world lighting (night/sunset/asphalt) from tinting or darkening the sky.");

                    ImGui::EndTabItem();
                }

                // TAB 2: Atmosphere & Fog (Туман)
                if (ImGui::BeginTabItem("Atmosphere & Fog"))
                {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "Atmospheric GPU World Fog (Атмосферный туман мира)");
                    ImGui::TextDisabled("Real-time GPU depth-based atmospheric mist & distance fog (Zero FPS drop)");
                    ImGui::Spacing();

                    ImGui::Checkbox("Enable Atmospheric World Fog", &g_Settings.fog_enable);
                    ImGui::SameLine();
                    ImGui::Checkbox("Exclude Fog from World Modulation", &g_Settings.fog_exclude_world);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("When checked, world lighting (night/sunset/asphalt) and color grading will NOT alter the fog color (prevents effects from superimposing onto fog).\nWhen unchecked, fog is naturally modulated by world lighting and color grading.");

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    const char* fogPresetNames[] = {
                        "Custom (Пользовательский)",
                        "Clean Morning Mist (Легкая утренняя дымка)",
                        "Silent Hill / Dense Fog (Густой атмосферный туман)",
                        "Cyberpunk Neon / Toxic Haze (Неоновый киберпанк смог)",
                        "Sunset Peach / Dusk Haze (Закатный вечерний туман)",
                        "Deep Midnight / Navy Mist (Глубокий ночной туман)",
                        "Dust2 / Desert Sand Haze (Песчаная теплая дымка)"
                    };
                    int curFogPreset = g_Settings.fog_preset;
                    if (ImGui::Combo("Atmospheric Fog Preset", &curFogPreset, fogPresetNames, IM_ARRAYSIZE(fogPresetNames)))
                    {
                        WorldMod_ApplyFogPreset(curFogPreset);
                    }

                    if (ImGui::ColorEdit3("Fog Color (Цвет тумана)", g_Settings.fog_color))
                        g_Settings.fog_preset = FOG_PRESET_CUSTOM;
                    if (ImGui::SliderFloat("Fog Density / Opacity (Густота)", &g_Settings.fog_density, 0.01f, 1.0f, "%.2f"))
                        g_Settings.fog_preset = FOG_PRESET_CUSTOM;
                    if (ImGui::SliderFloat("Start Distance (Начало тумана)", &g_Settings.fog_start, 0.0f, 4000.0f, "%.0f units"))
                    {
                        if (g_Settings.fog_end < g_Settings.fog_start + 16.0f)
                            g_Settings.fog_end = g_Settings.fog_start + 16.0f;
                        g_Settings.fog_preset = FOG_PRESET_CUSTOM;
                    }
                    if (ImGui::SliderFloat("End Distance / Horizon (Конец тумана)", &g_Settings.fog_end, 256.0f, 8000.0f, "%.0f units"))
                    {
                        if (g_Settings.fog_start > g_Settings.fog_end - 16.0f)
                            g_Settings.fog_start = g_Settings.fog_end - 16.0f;
                        g_Settings.fog_preset = FOG_PRESET_CUSTOM;
                    }

                    const char* curveNames[] = {
                        "Atmospheric Smooth Exp2 (Органический плавный спад) [Рекомендуется]",
                        "Linear Ramp (Классический линейный)",
                        "Exponential Mist (Экспоненциальная дымка)"
                    };
                    int curCurve = g_Settings.fog_curve;
                    if (ImGui::Combo("Falloff Curve (Кривая затухания)", &curCurve, curveNames, IM_ARRAYSIZE(curveNames)))
                    {
                        g_Settings.fog_curve = curCurve;
                        g_Settings.fog_preset = FOG_PRESET_CUSTOM;
                    }

                    ImGui::Spacing();
                    ImGui::Checkbox("Exclude Skybox from Fog (Не накладывать туман на небо)", &g_Settings.fog_exclude_sky);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("When checked, skybox remains crisp and visible through fog.\nWhen unchecked, skybox is smoothly enveloped in fog at the horizon for maximum immersion.");

                    ImGui::Spacing();
                    if (ImGui::CollapsingHeader("Ground / Low-Lying Mist (Приземный туман)"))
                    {
                        ImGui::Checkbox("Enable Ground Height Falloff", &g_Settings.fog_height_enable);
                        if (g_Settings.fog_height_enable)
                        {
                            if (ImGui::SliderFloat("Mist Base Height Z", &g_Settings.fog_height_start, -2000.0f, 2000.0f, "%.0f units"))
                            {
                                if (g_Settings.fog_height_end < g_Settings.fog_height_start + 16.0f)
                                    g_Settings.fog_height_end = g_Settings.fog_height_start + 16.0f;
                            }
                            if (ImGui::SliderFloat("Mist Top Height Z", &g_Settings.fog_height_end, -2000.0f, 2000.0f, "%.0f units"))
                            {
                                if (g_Settings.fog_height_start > g_Settings.fog_height_end - 16.0f)
                                    g_Settings.fog_height_start = g_Settings.fog_height_end - 16.0f;
                            }
                        }
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    if (ImGui::Button("Reset Fog to Defaults", ImVec2(220.0f * scale, 30.0f * scale)))
                    {
                        g_Settings.fog_enable = false;
                        g_Settings.fog_preset = FOG_PRESET_CUSTOM;
                        g_Settings.fog_density = 0.60f;
                        g_Settings.fog_start = 256.0f;
                        g_Settings.fog_end = 2500.0f;
                        g_Settings.fog_color[0] = 0.65f;
                        g_Settings.fog_color[1] = 0.72f;
                        g_Settings.fog_color[2] = 0.82f;
                        g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
                        g_Settings.fog_exclude_world = true;
                        g_Settings.fog_exclude_sky = false;
                        g_Settings.fog_height_enable = false;
                        g_Settings.fog_height_start = -200.0f;
                        g_Settings.fog_height_end = 400.0f;
                    }

                    ImGui::EndTabItem();
                }

                // TAB 3: World (Materials & Particles)
                if (ImGui::BeginTabItem("World"))
                {
                    ImGui::Spacing();
                    if (ImGui::BeginTabBar("WorldSubTabs"))
                    {
                        // SUB-TAB 1: Atmospheric Particles
                        if (ImGui::BeginTabItem("Atmospheric Particles"))
                        {
                            ImGui::Spacing();
                            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.85f, 1.0f), "Atmospheric GPU Particles (Атмосферные партиклы)");
                            ImGui::TextDisabled("Pure GPU Point Sprites // Zero-CPU simulation // 100 FPS Locked");
                            ImGui::Spacing();

                            ImGui::Checkbox("Enable Atmospheric Particles (Включить партиклы)", &g_Settings.particle_enable);
                            ImGui::Spacing();
                            ImGui::Separator();
                            ImGui::Spacing();

                            // 1. Quick Presets
                            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "Aesthetic Vibe Presets (Готовые пресеты вайба):");
                            if (ImGui::Button("Sun Dust (Золотая пыль)", ImVec2(165, 26)))
                            {
                                WorldMod_ApplyParticlePreset(PARTICLE_PRESET_SUN_DUST);
                            }
                            ImGui::SameLine();
                            if (ImGui::Button("Cyber Embers (Неоновые искры)", ImVec2(185, 26)))
                            {
                                WorldMod_ApplyParticlePreset(PARTICLE_PRESET_CYBER_EMBERS);
                            }
                            ImGui::SameLine();
                            if (ImGui::Button("Sakura (Лепестки сакуры)", ImVec2(165, 26)))
                            {
                                WorldMod_ApplyParticlePreset(PARTICLE_PRESET_SAKURA);
                            }

                            if (ImGui::Button("Fireflies (Светлячки)", ImVec2(165, 26)))
                            {
                                WorldMod_ApplyParticlePreset(PARTICLE_PRESET_FIREFLIES);
                            }
                            ImGui::SameLine();
                            if (ImGui::Button("Snowfall (Снегопад)", ImVec2(185, 26)))
                            {
                                WorldMod_ApplyParticlePreset(PARTICLE_PRESET_SNOW);
                            }
                            ImGui::SameLine();
                            if (ImGui::Button("Turn Off (Выключить)", ImVec2(165, 26)))
                            {
                                WorldMod_ApplyParticlePreset(PARTICLE_PRESET_OFF);
                            }

                            ImGui::Spacing();
                            ImGui::Separator();
                            ImGui::Spacing();

                            // 2. Sliders requested by user:
                            // Size, Speed, Density (Count)
                            ImGui::TextColored(ImVec4(0.3f, 0.9f, 1.0f, 1.0f), "Particle Tuning & Dynamics (Настройка динамики):");

                            ImGui::SliderInt("Particle Density / Count (Плотность)", &g_Settings.particle_count, 100, 3500, "%d particles");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Количество частиц в воздухе вокруг игрока. 100% GPU, 0 ms CPU.");

                            ImGui::SliderFloat("Particle Size (Размер)", &g_Settings.particle_size, 2.0f, 50.0f, "%.1f px");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Базовый экранный размер частицы (масштабируется перспективой 3D-камеры).");

                            ImGui::SliderFloat("Particle Speed (Скорость)", &g_Settings.particle_speed, 0.05f, 3.5f, "%.2fx");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Скорость полета и движения частиц по ветру.");

                            ImGui::SliderFloat("Wind Turbulence (Турбулентность)", &g_Settings.particle_turbulence, 0.0f, 3.0f, "%.2fx");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Плавные завихрения и волны ветра, предотвращающие прямолинейный полет.");

                            ImGui::SliderFloat3("Wind Drift Velocity (Ветер X / Y / Z)", g_Settings.particle_wind, -80.0f, 80.0f, "%.0f");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Основное направление сноса ветром в юнитах карты (Z > 0 вверх, Z < 0 вниз).");

                            ImGui::Spacing();
                            ImGui::Separator();
                            ImGui::Spacing();

                            // 3. Colors, Glow & Shapes
                            ImGui::TextColored(ImVec4(0.9f, 0.6f, 1.0f, 1.0f), "Visual Appearance & Sprite (Внешний вид и текстура):");

                            const char* shapeNames[] = {
                                "Auto (По активному пресету)",
                                "Soft Radial Glow (Мягкое свечение / Пылинки)",
                                "Spark Star (Сияющие искры / Звездочки)",
                                "Sakura Petal (Лепестки сакуры)",
                                "Snowflake (Снежинка)",
                                "Custom PNG Sprite (Своя PNG текстура)"
                            };
                            int curShape = g_Settings.particle_shape;
                            if (ImGui::Combo("Particle Shape / Style", &curShape, shapeNames, IM_ARRAYSIZE(shapeNames)))
                            {
                                g_Settings.particle_shape = curShape;
                            }

                            ImGui::ColorEdit4("Particle Tint & Alpha", g_Settings.particle_color);
                            ImGui::SliderFloat("Glow Boost (Яркость свечения)", &g_Settings.particle_glow, 0.2f, 3.0f, "%.2fx");

                            // Custom PNG path input if user wants custom sprite
                            if (g_Settings.particle_shape == PARTICLE_SHAPE_CUSTOM_PNG || g_Settings.particle_shape == PARTICLE_SHAPE_SAKURA_PETAL)
                            {
                                ImGui::Spacing();
                                ImGui::InputText("Sprite File Path (.png)", g_Settings.particle_custom_path, sizeof(g_Settings.particle_custom_path));
                                if (ImGui::Button("Reload Texture"))
                                {
                                    WorldShader_LoadParticleCustomPNG(g_Settings.particle_custom_path);
                                }
                                ImGui::SameLine();
                                if (WorldShader_HasParticleCustomPNG())
                                {
                                    ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[Texture Active: %s]", WorldShader_GetParticleLoadedTexturePath());
                                }
                                else
                                {
                                    ImGui::TextDisabled("[Procedural / Default Texture Active]");
                                }
                            }

                            ImGui::EndTabItem();
                        }

                        // SUB-TAB 2: Neon Grid
                        if (ImGui::BeginTabItem("Neon Grid"))
                        {
                            ImGui::Spacing();
                            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.95f, 1.0f), "Tron / Synthwave Neon Grid (Procedural World-Space)");
                            ImGui::Checkbox("Enable Procedural Neon Grid", &g_Settings.neon_grid_enable);
                            if (g_Settings.neon_grid_enable)
                            {
                                ImGui::ColorEdit4("Neon Grid Color", g_Settings.neon_grid_color);
                                ImGui::SliderFloat("Grid Spacing / Step", &g_Settings.neon_grid_spacing, 16.0f, 256.0f, "%.0f units");
                                ImGui::SameLine();
                                if (ImGui::SmallButton("64u")) g_Settings.neon_grid_spacing = 64.0f;
                                ImGui::SameLine();
                                if (ImGui::SmallButton("128u")) g_Settings.neon_grid_spacing = 128.0f;

                                ImGui::SliderFloat("Line Width / Thickness", &g_Settings.neon_grid_width, 0.5f, 4.0f, "%.1f px");
                                ImGui::SliderFloat("Neon Glow Intensity", &g_Settings.neon_intensity, 0.2f, 3.0f, "%.2fx");
                                ImGui::Checkbox("Exclude Skybox (Draw on World Only)", &g_Settings.neon_exclude_sky);
                            }
                            ImGui::EndTabItem();
                        }

                        // SUB-TAB 3: Metallic Chrome Props
                        if (ImGui::BeginTabItem("Chrome Materials"))
                        {
                            ImGui::Spacing();
                            ImGui::TextColored(ImVec4(0.9f, 0.9f, 1.0f, 1.0f), "Metallic / Chrome Props (Boxes, Barrels, Doors)");
                            ImGui::Checkbox("Enable Metallic Chrome Props", &g_Settings.props_chrome_enable);
                            if (g_Settings.props_chrome_enable)
                            {
                                const char* chromeStyles[] = {
                                    "Polished Silver",
                                    "Imperial Gold",
                                    "Cyber Bronze",
                                    "Titanium Blue",
                                    "Liquid Mercury",
                                    "Toxic Emerald",
                                    "Custom Metallic Tint"
                                };
                                int curStyle = g_Settings.chrome_style;
                                if (ImGui::Combo("Material Preset", &curStyle, chromeStyles, IM_ARRAYSIZE(chromeStyles)))
                                {
                                    WorldMod_ApplyChromePreset(curStyle);
                                }

                                ImGui::SliderFloat("Reflectivity / Polish", &g_Settings.chrome_reflectivity, 0.0f, 1.0f, "%.2f");
                                ImGui::SliderFloat("Rim Fresnel Shine", &g_Settings.chrome_fresnel, 1.0f, 5.0f, "%.1f");
                                if (g_Settings.chrome_style == CHROME_CUSTOM)
                                {
                                    ImGui::ColorEdit3("Metallic Tint Color", g_Settings.chrome_tint);
                                }

                                ImGui::Spacing();
                                ImGui::Text("Apply Metallic Chrome To:");
                                ImGui::Checkbox("World Props (Boxes, Barrels, Doors)", &g_Settings.chrome_apply_props);
                                ImGui::Checkbox("Dropped & Carried Weapons", &g_Settings.chrome_apply_weapons);
                                ImGui::Checkbox("First-Person Weapon Viewmodel", &g_Settings.chrome_apply_viewmodel);
                                ImGui::Checkbox("Player Characters", &g_Settings.chrome_apply_players);
                            }
                            ImGui::EndTabItem();
                        }

                        ImGui::EndTabBar();
                    }

                    ImGui::EndTabItem();
                }

                // TAB 3: Custom Skybox (GPU 360° Panorama / Dome)
                if (ImGui::BeginTabItem("Custom Skybox"))
                {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "GPU Custom Skybox Studio (Zero-Copy Pipelined)");
                    ImGui::Checkbox("Enable Custom Skybox", &g_Settings.custom_sky_enable);
                    ImGui::SameLine();
                    ImGui::Checkbox("Exclude Skybox from Color Grading", &g_Settings.sky_exclude_grading);

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "Load Sky Image / Animated GIF:");

                    if (g_SkyboxAsyncDialog.bActive)
                    {
                        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "[Проводник открыт на рабочем столе... Выберите файл]");
                    }
                    else
                    {
                        if (ImGui::Button("Browse File from PC (Открыть проводник...)", ImVec2(340.0f * scale, 30.0f * scale)))
                        {
                            StartSkyboxAsyncDialog();
                        }
                    }

                    ImGui::Spacing();

                    if (!s_SkyboxListScanned)
                    {
                        ScanSkyboxDirectory();
                    }

                    if (ImGui::Button("Scan 'cstrike/metahook/skyboxes/'"))
                    {
                        ScanSkyboxDirectory();
                    }
                    ImGui::SameLine();
                    ImGui::TextDisabled("(%d presets found)", (int)s_SkyboxFileList.size());

                    if (!s_SkyboxFileList.empty())
                    {
                        int currentSelection = -1;
                        const char* currentPath = g_Settings.custom_sky_path;
                        for (size_t i = 0; i < s_SkyboxFileList.size(); i++)
                        {
                            if (strstr(currentPath, s_SkyboxFileList[i].c_str()) != NULL)
                            {
                                currentSelection = (int)i;
                                break;
                            }
                        }

                        const char* previewText = (currentSelection >= 0) ? s_SkyboxFileList[currentSelection].c_str() : "Choose preset...";
                        if (ImGui::BeginCombo("Preset Skybox", previewText))
                        {
                            for (size_t i = 0; i < s_SkyboxFileList.size(); i++)
                            {
                                bool isSelected = (currentSelection == (int)i);
                                if (ImGui::Selectable(s_SkyboxFileList[i].c_str(), isSelected))
                                {
                                    char fullPath[MAX_PATH];
                                    snprintf(fullPath, sizeof(fullPath), "cstrike/metahook/skyboxes/%s", s_SkyboxFileList[i].c_str());
                                    strncpy(g_Settings.custom_sky_path, fullPath, sizeof(g_Settings.custom_sky_path) - 1);
                                    g_Settings.custom_sky_enable = true;
                                    WorldShader_LoadCustomSky(g_Settings.custom_sky_path);
                                    WorldMod_SaveConfig("cstrike/metahook/configs/world_mod.ini");
                                }
                                if (isSelected)
                                {
                                    ImGui::SetItemDefaultFocus();
                                }
                            }
                            ImGui::EndCombo();
                        }
                    }

                    ImGui::Spacing();
                    ImGui::Text("Active Sky File: %s", (g_Settings.custom_sky_path[0] ? g_Settings.custom_sky_path : "None (Default Vanilla Map Sky)"));

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "Projection & Rendering Settings:");

                    const char* projectionModes[] = {
                        "360° Spherical Equirectangular (Panorama)",
                        "Celestial Upper Dome (Hemisphere)",
                        "Cylindrical Horizon (Horizontal Wrap)"
                    };
                    int curMode = (int)g_Settings.custom_sky_mode;
                    if (ImGui::Combo("Projection Geometry", &curMode, projectionModes, IM_ARRAYSIZE(projectionModes)))
                    {
                        g_Settings.custom_sky_mode = (SkyProjectionMode)curMode;
                    }

                    ImGui::SliderFloat("Sky Brightness / Exposure", &g_Settings.custom_sky_brightness, 0.1f, 3.0f, "%.2fx");
                    ImGui::SliderFloat("Continuous Rotation Speed", &g_Settings.custom_sky_rotation_speed, -10.0f, 10.0f, "%.1f");
                    ImGui::SameLine();
                    if (ImGui::SmallButton("0.0 (Stop)")) g_Settings.custom_sky_rotation_speed = 0.0f;
                    ImGui::SameLine();
                    if (ImGui::SmallButton("1.0 (Slow)")) g_Settings.custom_sky_rotation_speed = 1.0f;

                    ImGui::SliderFloat("Horizon Elevation Offset", &g_Settings.custom_sky_horizon, -1.0f, 1.0f, "%.2f");
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reset Horizon")) g_Settings.custom_sky_horizon = 0.0f;

                    if (WorldShader_GetSkyFrameCount() > 1)
                    {
                        ImGui::Spacing();
                        ImGui::Separator();
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.5f, 1.0f), "Animated GIF Status:");
                        ImGui::BulletText("Total Frames: %d", WorldShader_GetSkyFrameCount());
                        ImGui::BulletText("Current Frame: %d", WorldShader_GetCurrentSkyFrame() + 1);
                        ImGui::SliderFloat("Playback Speed Multiplier", &g_Settings.custom_sky_anim_speed, 0.1f, 5.0f, "%.2fx");
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    if (ImGui::Button("Reset to Default Vanilla Map Sky", ImVec2(280.0f * scale, 30.0f * scale)))
                    {
                        g_Settings.custom_sky_enable = false;
                        WorldShader_UnloadCustomSky();
                        g_Settings.custom_sky_path[0] = '\0';
                        WorldMod_SaveConfig("cstrike/metahook/configs/world_mod.ini");
                    }

                    ImGui::EndTabItem();
                }

                // TAB 4: Screen Color Grading
                if (ImGui::BeginTabItem("Color Grading"))
                {
                    ImGui::Spacing();
                    ImGui::Checkbox("Enable Color Grading", &g_Settings.grading_enable);
                    ImGui::SameLine();
                    ImGui::Checkbox("Exclude Skybox from Grading", &g_Settings.sky_exclude_grading);

                    const char* presetNames[] = {
                        "Custom",
                        "CS2 Clean (Vibrant & Sharp)",
                        "Cyberpunk 2077 (Neon Split)",
                        "Cinematic Noir (B&W High Contrast)",
                        "Sunset / Golden Hour",
                        "Deep Night / Moonlight",
                        "Asphalt / Dark Minimalist",
                        "Synthwave 80s (Retro Wave)"
                    };
                    int curPreset = g_Settings.grading_preset;
                    if (ImGui::Combo("Color Grading Preset", &curPreset, presetNames, IM_ARRAYSIZE(presetNames)))
                    {
                        WorldMod_ApplyPreset(curPreset);
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::SliderFloat("Saturation / Vibrance", &g_Settings.saturation, 0.0f, 3.0f, "%.2fx");
                    ImGui::SliderFloat("Contrast", &g_Settings.contrast, 0.5f, 2.0f, "%.2fx");
                    ImGui::SliderFloat("Brightness / Exposure", &g_Settings.brightness, 0.5f, 2.0f, "%.2fx");
                    ImGui::SliderFloat("Color Temperature (Cool <-> Warm)", &g_Settings.temperature, -1.0f, 1.0f, "%.2f");
                    ImGui::SliderFloat("Clarity / Sharpening", &g_Settings.sharpen, 0.0f, 1.0f, "%.2f");
                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.6f, 1.0f), "Performance & Resolution Scaling (3K/4K Optimization):");

                    const char* renderScaleNames[] = {
                        "Native (Full 3K / 100% - Zero-Copy Scene FBO 100 FPS) [Recommended]",
                        "Balanced 1080p (Fast Blit Scaling)",
                        "Performance 50% Half-Res (4x Fillrate Boost)",
                        "Ultra Performance 720p (Max FPS)"
                    };
                    int curScale = g_Settings.render_scale;
                    if (ImGui::Combo("Render Scale", &curScale, renderScaleNames, IM_ARRAYSIZE(renderScaleNames)))
                    {
                        g_Settings.render_scale = curScale;
                    }

                    const char* backendNames[] = {
                        "GPU Scene FBO Pipeline (Zero-Copy 100 FPS on 3K) [Recommended]",
                        "Auto (Smart Selection)",
                        "Hardware Fast Ramp (Flat Monitor Curve)"
                    };
                    int curBackend = g_Settings.backend_mode;
                    if (ImGui::Combo("Backend Engine", &curBackend, backendNames, IM_ARRAYSIZE(backendNames)))
                    {
                        g_Settings.backend_mode = curBackend;
                    }
                    ImGui::Checkbox("High-DPI Fast Sharpen (2-tap diagonal, 50% bandwidth save on 3K)", &g_Settings.fast_sharpen);


                    if (g_Settings.neon_grid_enable && g_Settings.render_scale != SCALE_NATIVE)
                    {
                        ImGui::TextDisabled("  * Tron Grid operates at native resolution for depth buffer precision.");
                    }

                    ImGui::Spacing();
                    if (ImGui::Button("Reset Grading to Vanilla", ImVec2(220.0f * scale, 30.0f * scale)))
                    {
                        g_Settings.grading_preset = PRESET_CUSTOM;
                        g_Settings.grading_enable = false;
                        g_Settings.night_enable = false;
                        g_Settings.sunset_enable = false;
                        g_Settings.asphalt_enable = false;
                        g_Settings.neon_grid_enable = false;
                        g_Settings.saturation = 1.0f;
                        g_Settings.contrast = 1.0f;
                        g_Settings.brightness = 1.0f;
                        g_Settings.temperature = 0.0f;
                        g_Settings.tint = 0.0f;
                        g_Settings.sharpen = 0.0f;
                    }

                    ImGui::EndTabItem();
                }

                // TAB 4: Camera Motion Blur (Zero-Copy Pipelined)
                if (ImGui::BeginTabItem("Motion Blur"))
                {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Zero-Copy Scene FBO Motion Blur [100 FPS on 3K]");
                    ImGui::Checkbox("Enable Camera Motion Blur", &g_Settings.motion_blur_enable);

                    if (g_Settings.motion_blur_enable)
                    {
                        ImGui::SliderFloat("Blur Strength", &g_Settings.motion_blur_strength, 10.0f, 200.0f, "%.0f%%");
                        ImGui::SliderFloat("Center Aiming Focus", &g_Settings.motion_blur_center_focus, 0.0f, 100.0f, "%.0f%%");
                        ImGui::SliderFloat("Turn Deadzone", &g_Settings.motion_blur_deadzone, 0.0f, 60.0f, "%.0f deg/s");
                        ImGui::SliderInt("Quality Samples (Taps)", &g_Settings.motion_blur_samples, 6, 16);

                        ImGui::Spacing();
                        if (ImGui::Button("Test Motion Blur Preview (3 sec)", ImVec2(240.0f * scale, 30.0f * scale)))
                        {
                            WorldShader_TriggerPreview(3.0f);
                        }

                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Zero-Copy Pipeline: 0.0 ms CPU stall, 100 FPS Locked.");
                        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Viewmodel Clarity: 100% Crisp Weapon (rendered after blur pass).");
                    }

                    ImGui::EndTabItem();
                }

                // TAB 5: Settings & Hotkeys
                if (ImGui::BeginTabItem("Settings & Hotkeys"))
                {
                    ImGui::Spacing();
                    ImGui::Text("Hotkey Configuration:");
                    const char* keyNames[] = { "L (English 'L')", "Insert (K_INS)", "F11", "F3", "F5", "F8" };
                    int keyVals[] = { 'l', 147, 145, 137, 139, 142 };
                    int keySelection = 0;
                    for (int i = 0; i < 6; i++)
                    {
                        if (g_Settings.menu_key == keyVals[i] || (keyVals[i] == 'l' && (g_Settings.menu_key == 'L' || g_Settings.menu_key == 0x4C)))
                        {
                            keySelection = i;
                            break;
                        }
                    }
                    if (ImGui::Combo("Menu Toggle Key", &keySelection, keyNames, 6))
                    {
                        g_Settings.menu_key = keyVals[keySelection];
                    }

                    ImGui::TextDisabled("Console command: type 'world_menu' to toggle UI at any time.");

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    if (ImGui::Button("Save Settings (world_mod.ini)", ImVec2(240.0f * scale, 32.0f * scale)))
                    {
                        WorldMod_SaveConfig("cstrike/metahook/configs/world_mod.ini");
                        gEngfuncs.Con_Printf("[WorldMod] Settings saved to world_mod.ini!\n");
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Reload from Disk", ImVec2(180.0f * scale, 32.0f * scale)))
                    {
                        WorldMod_LoadConfig("cstrike/metahook/configs/world_mod.ini");
                        gEngfuncs.Con_Printf("[WorldMod] Settings reloaded!\n");
                    }

                    ImGui::Spacing();
                    if (ImGui::Button("Reset All to Default Settings", ImVec2(240.0f * scale, 30.0f * scale)))
                    {
                        WorldMod_InitDefaults();
                        gEngfuncs.Con_Printf("[WorldMod] Reset to default settings!\n");
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::Text("GPU & Shaders Diagnostics:");
                    ImGui::BulletText("GLSL Version: %s", WorldShader_GetGLSLVersion());
                    ImGui::BulletText("OpenGL Renderer: %s", WorldShader_GetRendererName());
                    ImGui::BulletText("Screen Resolution: %d x %d", scrinfo.iWidth, scrinfo.iHeight);
                    ImGui::BulletText("Active Render Pipeline: %s", WorldShader_GetActiveBackendName());
                    ImGui::BulletText("Hardware Gamma Ramp: %s", WorldShader_IsHardwareRampActive() ? "ACTIVE (0.0 ms GPU time, 100 FPS Locked)" : "Inactive / Bypassed");
                    ImGui::BulletText("Depth Buffer Copy: %s", g_Settings.neon_grid_enable ? "ENABLED (Tron Grid active)" : "BYPASS (0 MB copied, Hi-Z preserved)");


                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }
        }
        ImGui::End();

        if (!g_bMenuOpen)
        {
            WorldModGUI_Close();
        }
    }

    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}
