#include "master_menu_gui.h"
#include "master_menu.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "gui_common.h"
#include "model_renderer.h"
#include "player_preview.h"
#include "plugins.h"

#include "tab_crosshair.h"
#include "tab_visuals.h"
#include "tab_world.h"
#include "tab_interface.h"
#include "tab_match.h"
#include "tab_weapons_bots.h"
#include "tab_abilities.h"
#include "tab_maps.h"
#include "tab_skins.h"
#include "tab_settings.h"

#include <metahook.h>
#include <cdll_export.h>
#include <cvardef.h>
#include <usercmd.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_opengl2.h>

#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <float.h>

#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif

#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif

#ifndef GL_ARRAY_BUFFER_BINDING
#define GL_ARRAY_BUFFER_BINDING 0x8894
#endif

typedef void (APIENTRY *PFN_glUseProgram)(GLuint program);
typedef void (APIENTRY *PFN_glActiveTexture)(GLenum texture);
typedef void (APIENTRY *PFN_glBindBuffer)(GLenum target, GLuint buffer);

static PFN_glUseProgram pglUseProgram_GUI = NULL;
static PFN_glActiveTexture pglActiveTexture_GUI = NULL;
static PFN_glBindBuffer pglBindBuffer_GUI = NULL;
static bool g_bGUIExtLoaded = false;

static void LoadGUIExts(void)
{
    if (g_bGUIExtLoaded) return;
    pglUseProgram_GUI = (PFN_glUseProgram)wglGetProcAddress("glUseProgram");
    if (!pglUseProgram_GUI) pglUseProgram_GUI = (PFN_glUseProgram)wglGetProcAddress("glUseProgramObjectARB");
    pglActiveTexture_GUI = (PFN_glActiveTexture)wglGetProcAddress("glActiveTexture");
    if (!pglActiveTexture_GUI) pglActiveTexture_GUI = (PFN_glActiveTexture)wglGetProcAddress("glActiveTextureARB");
    pglBindBuffer_GUI = (PFN_glBindBuffer)wglGetProcAddress("glBindBuffer");
    if (!pglBindBuffer_GUI) pglBindBuffer_GUI = (PFN_glBindBuffer)wglGetProcAddress("glBindBufferARB");
    g_bGUIExtLoaded = true;
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// -----------------------------------------------------------------------------
// GUI State & 6-State Key Capture Flags
// -----------------------------------------------------------------------------
static ImGuiContext* g_pMasterMenuContext = NULL;
static bool g_bImGuiInitialized = false;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static float g_flCurrentScale = 1.0f;
static float g_flLastRenderTime = 0.0f;
static float g_flFps = 0.0f;
static int g_iActiveTab = 0; // 0..9
static int s_iMapLaunchMode = 0; // 0=DM, 1=Retake, 2=Escalation, 3=Scoutsman

static bool g_bWaitingForBind = false;
static bool s_bWaitingForTPKey = false;
static bool s_bWaitingForSwapKey = false;
static bool s_bWaitingForXRayKey = false;
static int  s_iWaitingForAbilityBind = -1;
static bool s_bWaitingForInspectBind = false;

static void ResetAllWaitingStates(void)
{
    g_bWaitingForBind = false;
    s_bWaitingForTPKey = false;
    s_bWaitingForSwapKey = false;
    s_bWaitingForXRayKey = false;
    s_iWaitingForAbilityBind = -1;
    s_bWaitingForInspectBind = false;
}

// -----------------------------------------------------------------------------
// Game Window Lookup
// -----------------------------------------------------------------------------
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
        if (!strcmp(cls, "Valve001") || !strcmp(cls, "SDL_app") || !strcmp(cls, "Half-Life"))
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

// -----------------------------------------------------------------------------
// Hotkey & 6-State Key Capture WndProc
// -----------------------------------------------------------------------------
static bool CheckMenuHotkey(WPARAM wParam)
{
    int key = g_MasterSettings.menu_key;
    if (key == 'l' || key == 'L' || key == 0x4C)
    {
        return (wParam == 'L' || wParam == 'l' || wParam == 0x4C);
    }

    if ((WPARAM)key == wParam)
        return true;
    if (key >= 'a' && key <= 'z' && (WPARAM)(key - 32) == wParam)
        return true;
    if (key >= 'A' && key <= 'Z' && (WPARAM)(key + 32) == wParam)
        return true;

    return false;
}

static LRESULT CALLBACK MasterMenu_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!g_bImGuiInitialized || !g_pMasterMenuContext)
    {
        if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)MasterMenu_WndProc)
            return CallWindowProcA(g_pfnOrigWndProc, hWnd, uMsg, wParam, lParam);
        return DefWindowProcA(hWnd, uMsg, wParam, lParam);
    }

    ImGui::SetCurrentContext(g_pMasterMenuContext);

    if (MasterMenu_IsOpen())
    {
        // ---------------------------------------------------------------------
        // 6-State Key Capture (checked BEFORE ESC-close & CheckMenuHotkey!)
        // ---------------------------------------------------------------------
        if (s_iWaitingForAbilityBind >= 0)
        {
            if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
            {
                if (wParam == VK_ESCAPE)
                {
                    s_iWaitingForAbilityBind = -1;
                    return 0;
                }
                char keyBuf[32];
                const char* kName = VirtualKeyToGoldSrcKey((int)wParam, keyBuf, sizeof(keyBuf));
                MasterMenu_SetAbilityBind(s_iWaitingForAbilityBind, kName);
                s_iWaitingForAbilityBind = -1;
                return 0;
            }
            else if (uMsg == WM_MBUTTONDOWN)
            {
                MasterMenu_SetAbilityBind(s_iWaitingForAbilityBind, "mouse3");
                s_iWaitingForAbilityBind = -1;
                return 0;
            }
            else if (uMsg == WM_XBUTTONDOWN)
            {
                const char* btn = (HIWORD(wParam) == XBUTTON1) ? "mouse4" : "mouse5";
                MasterMenu_SetAbilityBind(s_iWaitingForAbilityBind, btn);
                s_iWaitingForAbilityBind = -1;
                return 0;
            }
            else if (uMsg == WM_MOUSEWHEEL)
            {
                const char* wheel = ((short)HIWORD(wParam) > 0) ? "mwheelup" : "mwheeldown";
                MasterMenu_SetAbilityBind(s_iWaitingForAbilityBind, wheel);
                s_iWaitingForAbilityBind = -1;
                return 0;
            }
            else if (uMsg == WM_RBUTTONDOWN)
            {
                s_iWaitingForAbilityBind = -1;
                return 0;
            }
        }

        if (s_bWaitingForInspectBind)
        {
            if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
            {
                if (wParam == VK_ESCAPE)
                {
                    s_bWaitingForInspectBind = false;
                    return 0;
                }
                char keyBuf[32];
                const char* kName = VirtualKeyToGoldSrcKey((int)wParam, keyBuf, sizeof(keyBuf));
                MasterMenu_SetInspectKey(kName);
                s_bWaitingForInspectBind = false;
                return 0;
            }
            else if (uMsg == WM_MBUTTONDOWN)
            {
                MasterMenu_SetInspectKey("mouse3");
                s_bWaitingForInspectBind = false;
                return 0;
            }
            else if (uMsg == WM_XBUTTONDOWN)
            {
                const char* btn = (HIWORD(wParam) == XBUTTON1) ? "mouse4" : "mouse5";
                MasterMenu_SetInspectKey(btn);
                s_bWaitingForInspectBind = false;
                return 0;
            }
            else if (uMsg == WM_MOUSEWHEEL)
            {
                const char* wheel = ((short)HIWORD(wParam) > 0) ? "mwheelup" : "mwheeldown";
                MasterMenu_SetInspectKey(wheel);
                s_bWaitingForInspectBind = false;
                return 0;
            }
            else if (uMsg == WM_RBUTTONDOWN)
            {
                s_bWaitingForInspectBind = false;
                return 0;
            }
        }

        if (g_bWaitingForBind)
        {
            if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
            {
                if (wParam == VK_ESCAPE)
                {
                    g_bWaitingForBind = false;
                    return 0;
                }
                g_MasterSettings.menu_key = (int)wParam;
                g_bWaitingForBind = false;
                MasterMenu_SaveConfig();
                return 0;
            }
        }

        if (s_bWaitingForTPKey)
        {
            if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
            {
                if (wParam == VK_ESCAPE)
                {
                    s_bWaitingForTPKey = false;
                    return 0;
                }
                MasterMenu_SyncThirdPersonFromVK((int)wParam);
                s_bWaitingForTPKey = false;
                return 0;
            }
            else if (uMsg == WM_MBUTTONDOWN)
            {
                MasterMenu_SyncThirdPersonFromVK(VK_MBUTTON);
                s_bWaitingForTPKey = false;
                return 0;
            }
            else if (uMsg == WM_XBUTTONDOWN)
            {
                MasterMenu_SyncThirdPersonFromVK((HIWORD(wParam) == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2);
                s_bWaitingForTPKey = false;
                return 0;
            }
            else if (uMsg == WM_RBUTTONDOWN)
            {
                s_bWaitingForTPKey = false;
                return 0;
            }
        }

        if (s_bWaitingForSwapKey)
        {
            if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
            {
                if (wParam == VK_ESCAPE)
                {
                    s_bWaitingForSwapKey = false;
                    return 0;
                }
                SetCVarInt("spec_tp_swap_key", (int)wParam);
                SetCVarInt("spec_tp_swap_key_mods", 0);
                s_bWaitingForSwapKey = false;
                return 0;
            }
        }

        if (s_bWaitingForXRayKey)
        {
            if (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)
            {
                if (wParam == VK_ESCAPE)
                {
                    s_bWaitingForXRayKey = false;
                    return 0;
                }
                char keyBuf[32];
                const char* kName = VirtualKeyToGoldSrcKey((int)wParam, keyBuf, sizeof(keyBuf));
                SetCVarString("spec_xray_key", kName);
                s_bWaitingForXRayKey = false;
                return 0;
            }
        }

        if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
            return 1;

        if (uMsg == WM_KILLFOCUS || uMsg == WM_CAPTURECHANGED)
            TabMaps_CancelDrag();

        if (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST)
            return 0;

        switch (uMsg)
        {
        case WM_KEYDOWN:
            if (ImGui::GetCurrentContext())
            {
                ImGuiIO& io = ImGui::GetIO();
                if (io.WantTextInput)
                {
                    if (wParam == VK_ESCAPE)
                        ImGui::ClearActiveID();
                    return 0;
                }
            }

            if (CheckMenuHotkey(wParam))
            {
                ResetAllWaitingStates();
                MasterMenu_Toggle();
                return 0;
            }
            if (wParam == VK_ESCAPE)
            {
                ResetAllWaitingStates();
                MasterMenu_Close();
                return 0;
            }
            return 0; // Block game controls while menu is open

        case WM_SYSKEYDOWN:
            if (wParam == VK_F4 && (GetKeyState(VK_MENU) & 0x8000))
                break; // Allow Alt+F4
            if (CheckMenuHotkey(wParam))
            {
                ResetAllWaitingStates();
                MasterMenu_Toggle();
                return 0;
            }
            return 0;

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
                MasterMenu_Toggle();
                return 0;
            }
        }
    }

    if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)MasterMenu_WndProc)
        return CallWindowProcA(g_pfnOrigWndProc, hWnd, uMsg, wParam, lParam);

    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}

// -----------------------------------------------------------------------------
// Lifecycle Hooks
// -----------------------------------------------------------------------------
void MasterMenuGUI_Init(void)
{
    MasterTheme_Init();
    PlayerPreview_Init();
}

void MasterMenuGUI_VidInit(void)
{
    ClearMapTextureCache();
    ClearAbilityTextureCache();
    ClearKnifeIconTextureCache();
    ClearWeaponSpriteCache();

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
    Tac_SetScale(scale);

    if (!g_bImGuiInitialized)
    {
        g_hGameWnd = FindGameWindow();
        if (g_hGameWnd)
        {
            IMGUI_CHECKVERSION();
            g_pMasterMenuContext = ImGui::CreateContext();
            ImGui::SetCurrentContext(g_pMasterMenuContext);

            ImGui_ImplWin32_Init(g_hGameWnd);
            ImGui_ImplOpenGL2_Init();

            MasterTheme_SetDark(g_MasterSettings.dark_theme);
            MasterTheme_LoadFonts(ImGui::GetIO(), scale);
            MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);

            g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)MasterMenu_WndProc);
            g_bImGuiInitialized = true;

            if (gEngfuncs.Con_Printf)
                gEngfuncs.Con_Printf("[MasterMenu] Master Menu GUI Initialized cleanly! Press 'L' to toggle.\n");
        }
    }
    else
    {
        if (g_pMasterMenuContext)
            ImGui::SetCurrentContext(g_pMasterMenuContext);
        MasterTheme_SetDark(g_MasterSettings.dark_theme);
        MasterTheme_LoadFonts(ImGui::GetIO(), scale);
        MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);
    }
}

void MasterMenuGUI_Shutdown(void)
{
    ClearMapTextureCache();
    ClearAbilityTextureCache();
    ClearKnifeIconTextureCache();
    ClearWeaponSpriteCache();
    ModelRenderer_Shutdown();
    PlayerPreview_Shutdown();
    MasterTheme_Shutdown();

    if (g_bImGuiInitialized)
    {
        if (g_pfnOrigWndProc && g_hGameWnd)
        {
            SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)g_pfnOrigWndProc);
            g_pfnOrigWndProc = NULL;
        }

        if (g_pMasterMenuContext)
            ImGui::SetCurrentContext(g_pMasterMenuContext);

        ImGui_ImplOpenGL2_Shutdown();
        ImGui_ImplWin32_Shutdown();

        if (g_pMasterMenuContext)
        {
            ImGui::DestroyContext(g_pMasterMenuContext);
            g_pMasterMenuContext = NULL;
        }

        g_bImGuiInitialized = false;
    }
}

static void ResetImGuiInputAndDragState(void)
{
    TabMaps_CancelDrag();
    if (!g_bImGuiInitialized || !g_pMasterMenuContext)
        return;

    ImGui::SetCurrentContext(g_pMasterMenuContext);
    if (g_hGameWnd)
    {
        if (::GetCapture() == g_hGameWnd)
            ::ReleaseCapture();
        // Ensure imgui_impl_win32 clears bd->MouseButtonsDown even if s_bMenuOpen is already false
        ImGui_ImplWin32_WndProcHandler(g_hGameWnd, WM_CAPTURECHANGED, 0, 0);
    }

    ImGuiIO& io = ImGui::GetIO();
    io.ClearEventsQueue();
    io.ClearInputMouse();
    io.ClearInputKeys();
    ImGui::ClearActiveID();
    ImGui::ClosePopupsOverWindow(NULL, false);
    g_pMasterMenuContext->MovingWindow = NULL;
}

void MasterMenuGUI_OnOpen(void)
{
    if (!g_bImGuiInitialized)
        MasterMenuGUI_VidInit();

    g_iActiveTab = g_MasterSettings.active_tab;
    if (g_iActiveTab < 0 || g_iActiveTab > 9)
        g_iActiveTab = 0;

    if (g_pMasterMenuContext)
    {
        ResetImGuiInputAndDragState();
        ImGui::SetCurrentContext(g_pMasterMenuContext);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = true;
    }
}

void MasterMenuGUI_OnClose(void)
{
    ResetAllWaitingStates();
    if (g_bImGuiInitialized && g_pMasterMenuContext)
    {
        ResetImGuiInputAndDragState();
        ImGui::SetCurrentContext(g_pMasterMenuContext);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = false;
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }
    else
    {
        TabMaps_CancelDrag();
    }
}

void MasterMenuGUI_MouseEvent(int mstate)
{
    (void)mstate;
}

void MasterMenuGUI_Accumulate(void)
{
}

void MasterMenuGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    (void)frametime;
    (void)active;
    if (MasterMenu_IsOpen() && cmd)
    {
        memset(cmd, 0, sizeof(*cmd));
        if (gEngfuncs.GetViewAngles)
            gEngfuncs.GetViewAngles(cmd->viewangles);
    }
}

HWND MasterMenuGUI_GetGameWindow(void)
{
    return g_hGameWnd;
}

float MasterMenuGUI_GetScale(void)
{
    return g_flCurrentScale;
}

// -----------------------------------------------------------------------------
// Topbar & Sidebar Shell Helpers
// -----------------------------------------------------------------------------
static void DrawCarbonTopbarSegmented(ImDrawList* dl, const TacPalette& p, float scale,
                                      const char* id, const ImVec2& pos, float w, float h,
                                      const char* opt0, const char* opt1, int activeIdx,
                                      int* outClickedIdx)
{
    *outClickedIdx = -1;
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;

    ImVec4 wellBg = ImVec4(0.13f, 0.15f, 0.18f, 1.0f);
    ImVec4 hoverBg = ImVec4(0.20f, 0.23f, 0.28f, 1.0f);
    ImVec4 borderCol = ImVec4(0.26f, 0.30f, 0.36f, 1.0f);
    ImVec4 mutedHeader = ImVec4(p.HeaderText.x, p.HeaderText.y, p.HeaderText.z, 0.65f);

    float halfW = floorf(w * 0.5f);
    const char* opts[2] = { opt0, opt1 };

    ImGui::PushID(id);
    for (int i = 0; i < 2; ++i)
    {
        float x0 = (i == 0) ? pos.x : (pos.x + halfW);
        float cellW = (i == 0) ? halfW : (w - halfW);

        ImGui::SetCursorScreenPos(ImVec2(x0, pos.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##seg", ImVec2(cellW, h)))
        {
            MasterMenu_PlayClickSFX();
            *outClickedIdx = i;
        }
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();

        bool isAct = (activeIdx == i);
        ImVec4 bg = isAct ? (hov ? p.AccentHover : p.Accent) : (hov ? hoverBg : wellBg);
        ImVec4 fg = isAct ? p.AccentText : (hov ? p.HeaderText : mutedHeader);

        dl->AddRectFilled(ImVec2(x0, pos.y), ImVec2(x0 + cellW, pos.y + h), ImGui::GetColorU32(bg));

        ImFont* f = isAct ? boldFont : regFont;
        float fSize = ImMin(f->FontSize, 13.0f * scale);
        const char* txt = opts[i] ? opts[i] : "";
        const char* txtEnd = ImGui::FindRenderedTextEnd(txt);
        ImVec2 txtSz = (txtEnd > txt) ? f->CalcTextSizeA(fSize, FLT_MAX, 0.0f, txt, txtEnd) : ImVec2(0.0f, fSize);
        float padX = 4.0f * scale;
        float maxW = ImMax(0.0f, cellW - padX * 2.0f);
        float tx = (txtSz.x <= maxW) ? (x0 + (cellW - txtSz.x) * 0.5f) : (x0 + padX);
        float ty = pos.y + (h - fSize) * 0.5f;
        Tac_DrawTruncatedText(dl, f, fSize, ImVec2(tx, ty), maxW, ImGui::GetColorU32(fg), txt);
    }
    ImGui::PopID();

    dl->AddLine(ImVec2(pos.x + halfW, pos.y), ImVec2(pos.x + halfW, pos.y + h), ImGui::GetColorU32(borderCol), 1.0f);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), ImGui::GetColorU32(borderCol), 0.0f, 0, 1.0f);
}

// -----------------------------------------------------------------------------
// Main Render Loop
// -----------------------------------------------------------------------------
void MasterMenuGUI_Render(float flTime)
{
    PollSkyboxAsyncDialog();
    PollParticleAsyncDialog();

    bool bMenuOpen = MasterMenu_IsOpen();
    bool bVacAlert = MasterMenu_IsVACBlockedRecently();

    if (!g_bImGuiInitialized || (!bMenuOpen && !bVacAlert))
        return;

    if (g_pMasterMenuContext)
        ImGui::SetCurrentContext(g_pMasterMenuContext);

    // Calculate smoothed FPS
    float dt = flTime - g_flLastRenderTime;
    if (dt > 0.0f && dt < 1.0f)
    {
        float curFps = 1.0f / dt;
        g_flFps = g_flFps * 0.9f + curFps * 0.1f;
    }
    g_flLastRenderTime = flTime;

    MasterMenu_CheckAutoSave();

    bool bWaitingAny = g_bWaitingForBind || s_bWaitingForTPKey || s_bWaitingForSwapKey ||
                       s_bWaitingForXRayKey || (s_iWaitingForAbilityBind >= 0) || s_bWaitingForInspectBind;
    MasterMenu_UpdateMenuOpenCVar(bWaitingAny);

    if (bMenuOpen && !ImGui::IsAnyMouseDown())
    {
        if (gEngfuncs.pfnSetMouseEnable)
            gEngfuncs.pfnSetMouseEnable(1);
        ClipCursor(NULL);
    }

    ImGuiIO& io = ImGui::GetIO();
    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    if (gEngfuncs.pfnGetScreenInfo)
        gEngfuncs.pfnGetScreenInfo(&scrinfo);

    io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);
    io.MouseDrawCursor = bMenuOpen;

    if (bMenuOpen && g_hGameWnd)
    {
        POINT pt;
        if (GetCursorPos(&pt) && ScreenToClient(g_hGameWnd, &pt))
            io.AddMousePosEvent((float)pt.x, (float)pt.y);
    }

    float scale = g_flCurrentScale;
    MasterTheme_SetDark(g_MasterSettings.dark_theme);
    MasterTheme_Apply(&ImGui::GetStyle(), g_MasterSettings.dark_theme, scale);
    Tac_SetScale(scale);

    const TacPalette& p = MasterTheme_GetPalette();

    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // -------------------------------------------------------------
    // VAC Shield Toast Notification (Top of screen, TacPalette styled)
    // -------------------------------------------------------------
    if (bVacAlert)
    {
        float alertW = ImMin(560.0f * scale, scrinfo.iWidth * 0.90f);
        float alertH = 92.0f * scale;
        ImVec2 alertPos = ImVec2((scrinfo.iWidth - alertW) * 0.5f, 28.0f * scale);

        ImGui::SetNextWindowPos(alertPos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(alertW, alertH), ImGuiCond_Always);

        ImGui::PushStyleColor(ImGuiCol_WindowBg, p.HeaderBg);
        ImGui::PushStyleColor(ImGuiCol_Border, p.Danger);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 2.0f * scale);

        ImGuiWindowFlags alertFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                      ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;

        bool toastOpen = ImGui::Begin("##VACBlockedToast", NULL, alertFlags);
        if (toastOpen)
        {
            ImDrawList* tdl = ImGui::GetWindowDrawList();
            ImVec2 tPos = ImGui::GetWindowPos();
            tdl->AddRectFilled(tPos, ImVec2(tPos.x + 4.0f * scale, tPos.y + alertH), ImGui::GetColorU32(p.Danger));

            ImFont* pTitleFont = MasterTheme_GetFontTitle();
            if (pTitleFont) ImGui::PushFont(pTitleFont);
            ImGui::TextColored(p.Danger, "%s", Loc("ПОДКЛЮЧЕНИЕ ЗАБЛОКИРОВАНО: ОБНАРУЖЕН VAC", "CONNECTION BLOCKED: VAC DETECTED"));
            if (pTitleFont) ImGui::PopFont();

            ImGui::PushStyleColor(ImGuiCol_Separator, p.Danger);
            ImGui::Separator();
            ImGui::PopStyleColor();

            ImGui::TextColored(p.HeaderText, Loc("Сервер: %s", "Server: %s"), MasterMenu_GetLastBlockedName());
            ImVec4 subCol = ImVec4(p.HeaderText.x, p.HeaderText.y, p.HeaderText.z, 0.72f);
            ImGui::TextColored(subCol, Loc("Адрес: %s | Вход отклонён для защиты аккаунта Steam", "Address: %s | Connection aborted to protect Steam account"),
                               MasterMenu_GetLastBlockedServer());
        }
        ImGui::End();

        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

    // -------------------------------------------------------------
    // Main Master Menu Shell
    // -------------------------------------------------------------
    if (bMenuOpen)
    {
        float menuWidth = 1060.0f * scale;
        float menuHeight = 680.0f * scale;

        if (menuWidth > scrinfo.iWidth * 0.96f)
            menuWidth = scrinfo.iWidth * 0.96f;
        if (menuHeight > scrinfo.iHeight * 0.94f)
            menuHeight = scrinfo.iHeight * 0.94f;

        ImVec2 menuPos = ImVec2((scrinfo.iWidth - menuWidth) * 0.5f, (scrinfo.iHeight - menuHeight) * 0.5f);

        float minW = ImMin(820.0f * scale, (float)scrinfo.iWidth * 0.90f);
        float minH = ImMin(540.0f * scale, (float)scrinfo.iHeight * 0.90f);
        float maxW = ImMax(minW, (float)scrinfo.iWidth * 0.98f);
        float maxH = ImMax(minH, (float)scrinfo.iHeight * 0.96f);

        ImGui::SetNextWindowPos(menuPos, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(menuWidth, menuHeight), ImGuiCond_Appearing);
        ImGui::SetNextWindowSizeConstraints(ImVec2(minW, minH), ImVec2(maxW, maxH));

        ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                                       ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        bool bOpen = ImGui::Begin("##MasterMenuMain", NULL, windowFlags);
        ImGui::PopStyleVar();

        if (bOpen)
        {
            ImVec2 winPos = ImGui::GetWindowPos();
            float winW = ImGui::GetWindowWidth();
            float winH = ImGui::GetWindowHeight();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            // ---------------------------------------------------------
            // 1. Carbon Top Header Bar (44.0f * scale)
            // ---------------------------------------------------------
            float topH = 44.0f * scale;
            dl->AddRectFilled(winPos, ImVec2(winPos.x + winW, winPos.y + topH), ImGui::GetColorU32(p.HeaderBg));
            dl->AddRectFilled(ImVec2(winPos.x, winPos.y + topH - 2.0f), ImVec2(winPos.x + winW, winPos.y + topH), ImGui::GetColorU32(p.Accent));

            // Left: MH badge + MASTER MENU
            float badgeW = 28.0f * scale;
            float badgeH = 22.0f * scale;
            float badgeX = winPos.x + 14.0f * scale;
            float badgeY = winPos.y + (topH - 2.0f - badgeH) * 0.5f;
            dl->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), ImGui::GetColorU32(p.Accent));

            ImFont* monoBold = MasterTheme_GetFontMonoBold();
            if (!monoBold) monoBold = ImGui::GetFont();
            ImVec2 mhSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, "MH", "MH" + 2);
            dl->AddText(monoBold, monoBold->FontSize,
                        ImVec2(badgeX + (badgeW - mhSz.x) * 0.5f, badgeY + (badgeH - monoBold->FontSize) * 0.5f),
                        ImGui::GetColorU32(p.AccentText), "MH", "MH" + 2);

            ImFont* titleFont = MasterTheme_GetFontTitle();
            if (!titleFont) titleFont = ImGui::GetFont();
            float titleX = badgeX + badgeW + 8.0f * scale;
            float titleY = winPos.y + (topH - 2.0f - titleFont->FontSize) * 0.5f;
            dl->AddText(titleFont, titleFont->FontSize, ImVec2(titleX, titleY), ImGui::GetColorU32(p.HeaderText), "MASTER MENU");

            // Right: RU | EN, LIGHT | DARK, vector X close
            float ctrlH = 26.0f * scale;
            float ctrlY = winPos.y + (topH - 2.0f - ctrlH) * 0.5f;
            float rightPad = 12.0f * scale;
            float gap = 8.0f * scale;
            float closeW = 36.0f * scale;
            float themeW = 104.0f * scale;
            float langW = 68.0f * scale;

            float closeX = winPos.x + winW - rightPad - closeW;
            float themeX = closeX - gap - themeW;
            float langX = themeX - gap - langW;

            int clickedLang = -1;
            DrawCarbonTopbarSegmented(dl, p, scale, "TopLang", ImVec2(langX, ctrlY), langW, ctrlH,
                                      "RU", "EN", (g_MasterSettings.language == 1) ? 1 : 0, &clickedLang);
            if (clickedLang >= 0 && g_MasterSettings.language != clickedLang)
            {
                g_MasterSettings.language = clickedLang;
                MasterMenu_MarkDirty(true);
            }

            int clickedTheme = -1;
            DrawCarbonTopbarSegmented(dl, p, scale, "TopTheme", ImVec2(themeX, ctrlY), themeW, ctrlH,
                                      Loc("СВЕТ", "LIGHT"), Loc("ТЁМН", "DARK"),
                                      g_MasterSettings.dark_theme ? 1 : 0, &clickedTheme);
            if (clickedTheme >= 0)
            {
                bool nextDark = (clickedTheme == 1);
                if (nextDark != g_MasterSettings.dark_theme)
                {
                    MasterTheme_SetDark(nextDark);
                    MasterTheme_Apply(&ImGui::GetStyle(), nextDark, scale);
                    g_MasterSettings.dark_theme = nextDark;
                    MasterMenu_MarkDirty(true);
                }
            }

            ImGui::SetCursorScreenPos(ImVec2(closeX, ctrlY));
            bool closePressed = ImGui::InvisibleButton("##TopClose", ImVec2(closeW, ctrlH));
            bool closeHov = ImGui::IsItemHovered();
            bool closeHeld = ImGui::IsItemActive();

            ImVec4 closeBg = closeHeld ? ImVec4(p.Danger.x * 0.78f, p.Danger.y * 0.78f, p.Danger.z * 0.78f, 1.0f)
                                       : (closeHov ? p.Danger : ImVec4(0.13f, 0.15f, 0.18f, 1.0f));
            ImVec4 closeBorder = closeHov ? p.Danger : ImVec4(0.26f, 0.30f, 0.36f, 1.0f);
            ImVec4 closeFg = closeHov ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : p.HeaderText;

            dl->AddRectFilled(ImVec2(closeX, ctrlY), ImVec2(closeX + closeW, ctrlY + ctrlH), ImGui::GetColorU32(closeBg));
            dl->AddRect(ImVec2(closeX, ctrlY), ImVec2(closeX + closeW, ctrlY + ctrlH), ImGui::GetColorU32(closeBorder), 0.0f, 0, 1.0f);

            float cx = closeX + closeW * 0.5f;
            float cy = ctrlY + ctrlH * 0.5f;
            float xr = 5.0f * scale;
            float xThick = ImMax(1.5f, 1.8f * scale);
            dl->AddLine(ImVec2(cx - xr, cy - xr), ImVec2(cx + xr, cy + xr), ImGui::GetColorU32(closeFg), xThick);
            dl->AddLine(ImVec2(cx + xr, cy - xr), ImVec2(cx - xr, cy + xr), ImGui::GetColorU32(closeFg), xThick);

            if (closePressed)
            {
                MasterMenu_PlayClickSFX();
                ResetAllWaitingStates();
                MasterMenu_Close();
            }

            // ---------------------------------------------------------
            // 2. Left Navigation Sidebar (190.0f * scale)
            // ---------------------------------------------------------
            float sidebarW = 190.0f * scale;
            float bodyH = ImMax(1.0f, winH - topH);

            // 2px BorderInk right divider for sidebar
            dl->AddRectFilled(ImVec2(winPos.x + sidebarW - 2.0f, winPos.y + topH),
                              ImVec2(winPos.x + sidebarW, winPos.y + winH),
                              ImGui::GetColorU32(p.BorderInk));

            ImGui::SetCursorScreenPos(ImVec2(winPos.x, winPos.y + topH));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, p.Sidebar);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * scale, 12.0f * scale));
            ImGui::BeginChild("MasterSidebar", ImVec2(sidebarW - 2.0f, bodyH), false,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            {
                struct SidebarTabInfo { const char* num; const char* ru; const char* en; };
                static const SidebarTabInfo s_Tabs[10] = {
                    { "01", "ПРИЦЕЛ",        "CROSSHAIR"      },
                    { "02", "ЧИТЫ",          "CHEATS"         },
                    { "03", "МИР И ПОГОДА",  "WORLD"          },
                    { "04", "ИНТЕРФЕЙС",     "INTERFACE"      },
                    { "05", "МАТЧ",          "MATCH & MODES"  },
                    { "06", "ОРУЖИЕ И БОТЫ", "WEAPONS & BOTS" },
                    { "07", "СПОСОБНОСТИ",   "ABILITIES"      },
                    { "08", "КАРТЫ",         "MAPS"           },
                    { "09", "СКИНЫ",         "SKINS"          },
                    { "10", "НАСТРОЙКИ",     "SETTINGS"       }
                };

                if (g_iActiveTab < 0 || g_iActiveTab > 9)
                    g_iActiveTab = 0;

                ImDrawList* sdl = ImGui::GetWindowDrawList();
                ImFont* regFont = MasterTheme_GetFontRegular();
                if (!regFont) regFont = ImGui::GetFont();
                ImFont* boldFont = MasterTheme_GetFontBold();
                if (!boldFont) boldFont = regFont;

                // Compute Pinned Footer geometry FIRST so tabs always fit cleanly above it
                float sideH = ImGui::GetWindowHeight();
                float sideW = ImGui::GetWindowWidth();
                ImVec2 sidePos = ImGui::GetWindowPos();
                float pad = 12.0f * scale;
                float saveH = 34.0f * scale;
                float wellH = 26.0f * scale;
                float footerGap = 8.0f * scale;
                float divTopPad = 10.0f * scale;

                float saveY = sidePos.y + sideH - pad - saveH;
                float wellY = saveY - footerGap - wellH;
                float divY  = wellY - divTopPad;

                float tabListW = ImMax(1.0f, sideW - pad * 2.0f);
                float tabListStartY = ImGui::GetCursorScreenPos().y;
                float tabListH = ImMax(40.0f * scale, divY - tabListStartY - 6.0f * scale);

                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
                ImGui::BeginChild("MasterSidebarTabs", ImVec2(tabListW, tabListH), false, ImGuiWindowFlags_NoScrollbar);
                {
                    ImDrawList* tdl = ImGui::GetWindowDrawList();
                    float tabW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                    float tabH = 31.0f * scale;
                    float tabGap = 4.0f * scale;

                    for (int i = 0; i < 10; ++i)
                    {
                        if (i > 0)
                            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + tabGap - ImGui::GetStyle().ItemSpacing.y);

                        ImVec2 tPos = ImGui::GetCursorScreenPos();
                        char tabId[32];
                        snprintf(tabId, sizeof(tabId), "##SideTab_%d", i);

                        if (ImGui::InvisibleButton(tabId, ImVec2(tabW, tabH)))
                        {
                            MasterMenu_PlayClickSFX();
                            if (g_iActiveTab != i)
                                TabMaps_CancelDrag();
                            g_iActiveTab = i;
                            g_MasterSettings.active_tab = i;
                            MasterMenu_MarkDirty(true);
                        }
                        bool hov = ImGui::IsItemHovered();
                        bool act = (g_iActiveTab == i);

                        if (act)
                        {
                            tdl->AddRectFilled(tPos, ImVec2(tPos.x + tabW, tPos.y + tabH), ImGui::GetColorU32(p.HeaderBg));
                            tdl->AddRectFilled(tPos, ImVec2(tPos.x + 4.0f * scale, tPos.y + tabH), ImGui::GetColorU32(p.Accent));
                            tdl->AddRect(tPos, ImVec2(tPos.x + tabW, tPos.y + tabH), ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);
                        }
                        else if (hov)
                        {
                            tdl->AddRectFilled(tPos, ImVec2(tPos.x + tabW, tPos.y + tabH), ImGui::GetColorU32(p.PanelHi));
                            tdl->AddRect(tPos, ImVec2(tPos.x + tabW, tPos.y + tabH), ImGui::GetColorU32(p.LineSoft), 0.0f, 0, 1.0f);
                        }
                        else
                        {
                            tdl->AddRectFilled(tPos, ImVec2(tPos.x + tabW, tPos.y + tabH), ImGui::GetColorU32(p.Panel));
                            tdl->AddRect(tPos, ImVec2(tPos.x + tabW, tPos.y + tabH), ImGui::GetColorU32(p.LineSoft), 0.0f, 0, 1.0f);
                        }

                        // Number 01..10
                        float numX = tPos.x + 11.0f * scale;
                        float numY = tPos.y + (tabH - monoBold->FontSize) * 0.5f;
                        ImVec4 numCol = act ? p.Accent : (hov ? p.InkSoft : p.Muted);
                        tdl->AddText(monoBold, monoBold->FontSize, ImVec2(numX, numY), ImGui::GetColorU32(numCol), s_Tabs[i].num);

                        // Label
                        ImFont* lblFont = act ? boldFont : regFont;
                        float lblX = numX + 23.0f * scale;
                        float lblY = tPos.y + (tabH - lblFont->FontSize) * 0.5f;
                        float maxLblW = ImMax(0.0f, (tPos.x + tabW - 7.0f * scale) - lblX);
                        ImVec4 lblCol = act ? p.HeaderText : (hov ? p.Ink : p.InkSoft);
                        const char* lblTxt = Loc(s_Tabs[i].ru, s_Tabs[i].en);
                        Tac_DrawTruncatedText(tdl, lblFont, lblFont->FontSize, ImVec2(lblX, lblY), maxLblW, ImGui::GetColorU32(lblCol), lblTxt);
                    }
                }
                ImGui::EndChild();
                ImGui::PopStyleVar();

                // Pinned Footer: 2px BorderInk divider + Hotkey well + centered SAVE button
                {
                    sdl->AddRectFilled(ImVec2(sidePos.x + pad, divY),
                                       ImVec2(sidePos.x + sideW - pad, divY + 2.0f),
                                       ImGui::GetColorU32(p.BorderInk));

                    // Hotkey well
                    float wellW = ImMax(1.0f, sideW - pad * 2.0f);
                    sdl->AddRectFilled(ImVec2(sidePos.x + pad, wellY),
                                       ImVec2(sidePos.x + pad + wellW, wellY + wellH),
                                       ImGui::GetColorU32(p.Well));
                    sdl->AddRect(ImVec2(sidePos.x + pad, wellY),
                                 ImVec2(sidePos.x + pad + wellW, wellY + wellH),
                                 ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);

                    char vkKeyBuf[32] = { 0 };
                    char keyDisplay[32] = { 0 };
                    const char* gsKey = VirtualKeyToGoldSrcKey(g_MasterSettings.menu_key, vkKeyBuf, sizeof(vkKeyBuf));
                    FormatKeyDisplay(gsKey, keyDisplay, sizeof(keyDisplay));

                    ImVec2 kSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, keyDisplay);
                    float kBadgeW = ImClamp(kSz.x + 12.0f * scale, 26.0f * scale, wellW * 0.48f);
                    float kBadgeH = wellH - 6.0f * scale;
                    float kBadgeX = sidePos.x + pad + wellW - kBadgeW - 3.0f * scale;
                    float kBadgeY = wellY + 3.0f * scale;

                    sdl->AddRectFilled(ImVec2(kBadgeX, kBadgeY),
                                       ImVec2(kBadgeX + kBadgeW, kBadgeY + kBadgeH),
                                       ImGui::GetColorU32(p.HeaderBg));
                    Tac_DrawTruncatedText(sdl, monoBold, monoBold->FontSize,
                                          ImVec2(kBadgeX + 6.0f * scale, kBadgeY + (kBadgeH - monoBold->FontSize) * 0.5f),
                                          ImMax(0.0f, kBadgeW - 12.0f * scale),
                                          ImGui::GetColorU32(p.Accent), keyDisplay);

                    const char* hkLabel = Loc("КЛАВИША", "HOTKEY");
                    float hkMaxW = ImMax(0.0f, kBadgeX - (sidePos.x + pad + 8.0f * scale) - 6.0f * scale);
                    Tac_DrawTruncatedText(sdl, regFont, regFont->FontSize,
                                          ImVec2(sidePos.x + pad + 8.0f * scale, wellY + (wellH - regFont->FontSize) * 0.5f),
                                          hkMaxW, ImGui::GetColorU32(p.InkSoft), hkLabel);

                    float saveW = ImMax(1.0f, sideW - pad * 2.0f);
                    ImGui::SetCursorScreenPos(ImVec2(sidePos.x + pad, saveY));
                    if (Tac_Button(Loc("СОХРАНИТЬ", "SAVE"), ImVec2(saveW, saveH), TAC_BTN_PRIMARY))
                    {
                        MasterMenu_SaveConfig();
                    }
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();

            // ---------------------------------------------------------
            // 3. Main Workspace Area (10 Tabs)
            // ---------------------------------------------------------
            ImGui::SetCursorScreenPos(ImVec2(winPos.x + sidebarW, winPos.y + topH));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, p.Chassis);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * scale, 12.0f * scale));
            ImGui::BeginChild("MasterWorkspace", ImVec2(ImMax(1.0f, winW - sidebarW), bodyH), false, ImGuiWindowFlags_NoScrollbar);
            {
                static const char* s_WorkspaceTitlesRU[10] = {
                    "СТУДИЯ ПРИЦЕЛА",
                    "ЧИТЫ И КАМЕРА 3-ГО ЛИЦА",
                    "МИР, ШЕЙДЕРЫ И ПОГОДА",
                    "ИНТЕРФЕЙС И HUD",
                    "МАТЧ И РЕЖИМЫ ИГРЫ",
                    "ОРУЖИЕ И БОТЫ",
                    "СЕРВЕРНЫЕ СПОСОБНОСТИ",
                    "БРАУЗЕР КАРТ",
                    "СКИНЫ И 3D ВЬЮПОРТ ОРУЖИЯ",
                    "НАСТРОЙКИ И БЕЗОПАСНОСТЬ"
                };
                static const char* s_WorkspaceTitlesEN[10] = {
                    "CROSSHAIR STUDIO",
                    "CHEATS & THIRD-PERSON CAMERA",
                    "WORLD SHADERS & ATMOSPHERE",
                    "INTERFACE & RIBBON HUD",
                    "MATCH & GAME MODES",
                    "WEAPONS & BOTS",
                    "SERVER ABILITIES",
                    "MAP BROWSER",
                    "SKINS & 3D WEAPON VIEWPORT",
                    "SETTINGS & DIAGNOSTICS"
                };

                if (g_iActiveTab < 0 || g_iActiveTab > 9)
                    g_iActiveTab = 0;

                if (titleFont) ImGui::PushFont(titleFont);
                ImGui::TextColored(p.Ink, "%s", Loc(s_WorkspaceTitlesRU[g_iActiveTab], s_WorkspaceTitlesEN[g_iActiveTab]));
                if (titleFont) ImGui::PopFont();

                ImDrawList* wdl = ImGui::GetWindowDrawList();
                ImVec2 wsCursor = ImGui::GetCursorScreenPos();
                float wsAvailW = ImGui::GetContentRegionAvail().x;
                wdl->AddRectFilled(wsCursor, ImVec2(wsCursor.x + wsAvailW, wsCursor.y + 1.5f), ImGui::GetColorU32(p.BorderInk));
                ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

                switch (g_iActiveTab)
                {
                case 0: DrawTab_Crosshair(scale); break;
                case 1: DrawTab_Visuals(scale, g_hGameWnd, &s_bWaitingForTPKey, &s_bWaitingForSwapKey); break;
                case 2: DrawTab_World(scale); break;
                case 3: DrawTab_Interface(scale); break;
                case 4: DrawTab_Match(scale, &s_iMapLaunchMode); break;
                case 5: DrawTab_WeaponsBots(scale); break;
                case 6: DrawTab_Abilities(scale, &s_iWaitingForAbilityBind); break;
                case 7: DrawTab_Maps(scale, &s_iMapLaunchMode); break;
                case 8: DrawTab_Skins(scale, &s_bWaitingForInspectBind); break;
                case 9: DrawTab_Settings(scale, g_flFps, &g_bWaitingForBind, &s_bWaitingForTPKey, &s_bWaitingForXRayKey, &s_bWaitingForSwapKey, &s_bWaitingForInspectBind); break;
                default: break;
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
        }
        ImGui::End();
    }

    ImGui::Render();

    LoadGUIExts();

    GLint lastProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &lastProg);
    if (pglUseProgram_GUI && lastProg != 0)
        pglUseProgram_GUI(0);

    GLint lastActiveTex = GL_TEXTURE0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &lastActiveTex);
    if (pglActiveTexture_GUI && lastActiveTex != GL_TEXTURE0)
        pglActiveTexture_GUI(GL_TEXTURE0);

    GLint lastArrayBuf = 0;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &lastArrayBuf);
    if (pglBindBuffer_GUI && lastArrayBuf != 0)
        pglBindBuffer_GUI(GL_ARRAY_BUFFER, 0);

    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

    if (pglBindBuffer_GUI && lastArrayBuf != 0)
        pglBindBuffer_GUI(GL_ARRAY_BUFFER, (GLuint)lastArrayBuf);

    if (pglActiveTexture_GUI && lastActiveTex != GL_TEXTURE0)
        pglActiveTexture_GUI((GLenum)lastActiveTex);

    if (pglUseProgram_GUI && lastProg != 0)
        pglUseProgram_GUI((GLuint)lastProg);
}
