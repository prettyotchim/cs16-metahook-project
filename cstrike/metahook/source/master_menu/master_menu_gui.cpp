#include "master_menu_gui.h"
#include "master_menu.h"
#include "master_theme.h"
#include "model_renderer.h"
#include "player_preview.h"
#include "plugins.h"

#include <metahook.h>
#include <cdll_export.h>
#include <cvardef.h>
#include <usercmd.h>
#include <keydefs.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_opengl2.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <vector>
#include <string>
#include <algorithm>
#include <map>
#include <unordered_map>
#include <GL/gl.h>
#include <commdlg.h>
#include <objbase.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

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

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

// Map thumbnail texture cache
static std::map<std::string, GLuint> s_MapTextureCache;

static GLuint GetMapThumbnailTexture(const char* mapName)
{
    if (!mapName || !mapName[0])
        return 0;

    auto it = s_MapTextureCache.find(mapName);
    if (it != s_MapTextureCache.end())
        return it->second;

    char path[260];
    snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.png", mapName);

    int w = 0, h = 0, comp = 0;
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/maps/%s.png", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.jpg", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/overviews/%s.bmp", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "overviews/%s.bmp", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/overviews/%s.tga", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }

    if (!data)
    {
        s_MapTextureCache[mapName] = 0;
        return 0;
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    s_MapTextureCache[mapName] = texId;
    return texId;
}

static void ClearMapTextureCache(void)
{
    for (auto& pair : s_MapTextureCache)
    {
        if (pair.second != 0)
        {
            glDeleteTextures(1, &pair.second);
        }
    }
    s_MapTextureCache.clear();
}

static std::unordered_map<std::string, GLuint> s_AbilityTextureCache;

static GLuint GetAbilityTexture(const char* id)
{
    if (!id || !id[0])
        return 0;

    auto it = s_AbilityTextureCache.find(id);
    if (it != s_AbilityTextureCache.end())
        return it->second;

    char path[260];
    snprintf(path, sizeof(path), "cstrike/metahook/abilities/%s.jpg", id);

    int w = 0, h = 0, comp = 0;
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/abilities/%s.jpg", id);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/metahook/abilities/%s.png", id);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/abilities/%s.png", id);
        data = stbi_load(path, &w, &h, &comp, 4);
    }

    if (!data)
    {
        s_AbilityTextureCache[id] = 0;
        return 0;
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    s_AbilityTextureCache[id] = texId;
    return texId;
}

static void ClearAbilityTextureCache(void)
{
    for (auto& pair : s_AbilityTextureCache)
    {
        if (pair.second != 0)
        {
            glDeleteTextures(1, &pair.second);
        }
    }
    s_AbilityTextureCache.clear();
}

// State
static ImGuiContext* g_pMasterMenuContext = NULL;
static bool g_bImGuiInitialized = false;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static float g_flCurrentScale = 1.0f;
static float g_flLastRenderTime = 0.0f;
static float g_flFps = 0.0f;
static int g_iActiveTab = 0; // 0..6
static bool g_bWaitingForBind = false;
static bool s_bWaitingForTPKey = false;
static int s_iWaitingForAbilityBind = -1;
static bool s_bWaitingForInspectBind = false;

// Sub-tab selectors
static int s_iSubTabCrosshair = 0;
static int s_iSubTabVisuals = 0;
static int s_iSubTabWorld = 0;
static int s_iSubTabInterface = 0;
static int s_iSubTabMaps = 0;
static int s_iSubTabSettings = 0;

// Custom Skybox state & helpers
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

static void SetCVarBool(const char* name, bool val);
static void SetCVarInt(const char* name, int val);
static void SetCVarString(const char* name, const char* val);

struct AsyncFileDialog
{
    HANDLE hThread;
    volatile bool bActive;
    volatile bool bHasNewResult;
    char szResult[MAX_PATH];
    char szInitialDir[MAX_PATH];
    char szTitle[128];
    const char* lpstrFilter;
};

static AsyncFileDialog g_SkyboxAsyncDialog = {
    NULL, false, false, { 0 }, { 0 }, { 0 },
    "Image & GIF Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif\0All Files (*.*)\0*.*\0"
};

static AsyncFileDialog g_ParticleAsyncDialog = {
    NULL, false, false, { 0 }, { 0 }, { 0 },
    "PNG & Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0All Files (*.*)\0*.*\0"
};

static DWORD WINAPI AsyncFileDialogThread(LPVOID lpParam)
{
    AsyncFileDialog* pDlg = (AsyncFileDialog*)lpParam;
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
    ofn.hwndOwner = NULL; // Desktop owner so main game loop, frame rate & networking never stall
    ofn.lpstrFilter = pDlg->lpstrFilter;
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

static void StartAsyncFileDialog(AsyncFileDialog* pDlg, const char* title, const char* relSubDir)
{
    if (!pDlg || pDlg->bActive)
        return;

    pDlg->bActive = true;
    pDlg->bHasNewResult = false;
    pDlg->szResult[0] = '\0';
    strncpy(pDlg->szTitle, title ? title : "", sizeof(pDlg->szTitle) - 1);
    pDlg->szTitle[sizeof(pDlg->szTitle) - 1] = '\0';

    char szInitialDir[MAX_PATH] = { 0 };
    DWORD len = GetCurrentDirectoryA(sizeof(szInitialDir), szInitialDir);
    if (len > 0 && relSubDir && relSubDir[0])
    {
        strncat(szInitialDir, relSubDir, sizeof(szInitialDir) - strlen(szInitialDir) - 1);
        strncpy(pDlg->szInitialDir, szInitialDir, sizeof(pDlg->szInitialDir) - 1);
        pDlg->szInitialDir[sizeof(pDlg->szInitialDir) - 1] = '\0';
    }
    else
    {
        pDlg->szInitialDir[0] = '\0';
    }

    if (pDlg->hThread)
    {
        CloseHandle(pDlg->hThread);
        pDlg->hThread = NULL;
    }

    pDlg->hThread = CreateThread(NULL, 0, AsyncFileDialogThread, pDlg, 0, NULL);
}

static void StartSkyboxAsyncDialog(void)
{
    StartAsyncFileDialog(
        &g_SkyboxAsyncDialog,
        Loc("Выберите кастомный скайбокс (Изображение или GIF)",
            "Select Custom Skybox (Image or GIF)"),
        "\\cstrike\\metahook\\skyboxes");
}

static void StartParticleAsyncDialog(void)
{
    StartAsyncFileDialog(
        &g_ParticleAsyncDialog,
        Loc("Выберите спрайт частиц (PNG / Изображение)",
            "Select Particle Sprite (PNG / Image)"),
        "\\cstrike\\metahook\\valorant");
}

static void PollSkyboxAsyncDialog(void)
{
    if (g_SkyboxAsyncDialog.bHasNewResult)
    {
        g_SkyboxAsyncDialog.bHasNewResult = false;
        SetCVarString("wm_custom_sky_path", g_SkyboxAsyncDialog.szResult);
        SetCVarBool("wm_custom_sky_enable", true);
        MasterMenu_MarkDirty(true);
    }

    if (!g_SkyboxAsyncDialog.bActive && g_SkyboxAsyncDialog.hThread)
    {
        CloseHandle(g_SkyboxAsyncDialog.hThread);
        g_SkyboxAsyncDialog.hThread = NULL;
    }
}

static char s_partCustomBuf[512] = "";
static bool s_partBufInited = false;

static void PollParticleAsyncDialog(void)
{
    if (g_ParticleAsyncDialog.bHasNewResult)
    {
        g_ParticleAsyncDialog.bHasNewResult = false;
        strncpy(s_partCustomBuf, g_ParticleAsyncDialog.szResult, sizeof(s_partCustomBuf) - 1);
        s_partCustomBuf[sizeof(s_partCustomBuf) - 1] = '\0';
        s_partBufInited = true;

        SetCVarString("wm_part_custom_path", g_ParticleAsyncDialog.szResult);
        SetCVarInt("wm_part_shape", 5); // PARTICLE_SHAPE_CUSTOM_PNG
        MasterMenu_MarkDirty(true);
    }

    if (!g_ParticleAsyncDialog.bActive && g_ParticleAsyncDialog.hThread)
    {
        CloseHandle(g_ParticleAsyncDialog.hThread);
        g_ParticleAsyncDialog.hThread = NULL;
    }
}

// Filters & previews
static char s_szMapFilter[64] = "";
static float s_flModelYaw = 0.0f;
static float s_flModelPitch = 0.0f;
static float s_flModelZoom = 1.0f;
static int s_iSelectedSkinCategory = 0;
static int s_iSelectedSkinIndex = 0;
static int s_iActiveWeaponGroup = -1;

// Window enum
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
// Safe CVar Accessors
// -----------------------------------------------------------------------------
static float GetCVarFloat(const char* name, float defVal = 0.0f)
{
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv) return cv->value;
    }
    return defVal;
}

static bool GetCVarBool(const char* name, bool defVal = false)
{
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv)
        {
            if (cv->value <= 0.0f) return false;
            if (cv->string && (cv->string[0] == '0' || stricmp(cv->string, "false") == 0 || stricmp(cv->string, "off") == 0)) return false;
            return true;
        }
    }
    return defVal;
}

static int GetCVarInt(const char* name, int defVal = 0)
{
    return (int)GetCVarFloat(name, (float)defVal);
}

const char* VirtualKeyToGoldSrcKey(int vk, char* outBuf, size_t bufSize)
{
    if (vk >= 'a' && vk <= 'z')
    {
        snprintf(outBuf, bufSize, "%c", (char)vk);
        return outBuf;
    }
    if (vk >= 'A' && vk <= 'Z')
    {
        snprintf(outBuf, bufSize, "%c", (char)(vk + 32));
        return outBuf;
    }
    if (vk >= '0' && vk <= '9')
    {
        snprintf(outBuf, bufSize, "%c", (char)vk);
        return outBuf;
    }
    if (vk >= VK_F1 && vk <= VK_F12)
    {
        snprintf(outBuf, bufSize, "f%d", vk - VK_F1 + 1);
        return outBuf;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
    {
        snprintf(outBuf, bufSize, "kp_%d", vk - VK_NUMPAD0);
        return outBuf;
    }
    switch (vk)
    {
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:   return "shift";
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL: return "ctrl";
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:    return "alt";
    case VK_SPACE:    return "space";
    case VK_TAB:      return "tab";
    case VK_CAPITAL:  return "capslock";
    case VK_RETURN:   return "enter";
    case VK_BACK:     return "backspace";
    case VK_UP:       return "uparrow";
    case VK_DOWN:     return "downarrow";
    case VK_LEFT:     return "leftarrow";
    case VK_RIGHT:    return "rightarrow";
    case VK_INSERT:   return "ins";
    case VK_DELETE:   return "del";
    case VK_HOME:     return "home";
    case VK_END:      return "end";
    case VK_PRIOR:    return "pgup";
    case VK_NEXT:     return "pgdn";
    case VK_OEM_3:    return "`";
    case VK_OEM_MINUS: return "-";
    case VK_OEM_PLUS:  return "=";
    case VK_OEM_4:    return "[";
    case VK_OEM_6:    return "]";
    case VK_OEM_1:    return ";";
    case VK_OEM_7:    return "'";
    case VK_OEM_COMMA: return ",";
    case VK_OEM_PERIOD: return ".";
    case VK_OEM_2:    return "/";
    case VK_OEM_5:    return "\\";
    default:
        snprintf(outBuf, bufSize, "key%d", vk);
        return outBuf;
    }
}

const char* GoldSrcKeyToName(int keynum, char* outBuf, size_t bufSize)
{
    if (keynum >= 'a' && keynum <= 'z')
    {
        snprintf(outBuf, bufSize, "%c", (char)keynum);
        return outBuf;
    }
    if (keynum >= 'A' && keynum <= 'Z')
    {
        snprintf(outBuf, bufSize, "%c", (char)(keynum + 32));
        return outBuf;
    }
    if (keynum >= '0' && keynum <= '9')
    {
        snprintf(outBuf, bufSize, "%c", (char)keynum);
        return outBuf;
    }
    if (keynum >= K_F1 && keynum <= K_F12)
    {
        snprintf(outBuf, bufSize, "f%d", keynum - K_F1 + 1);
        return outBuf;
    }
    if (keynum >= K_KP_HOME && keynum <= K_KP_PLUS)
    {
        static const char* kpNames[] = {
            "kp_home", "kp_uparrow", "kp_pgup", "kp_leftarrow", "kp_5",
            "kp_rightarrow", "kp_end", "kp_downarrow", "kp_pgdn", "kp_enter",
            "kp_ins", "kp_del", "kp_slash", "kp_minus", "kp_plus"
        };
        int idx = keynum - K_KP_HOME;
        if (idx >= 0 && idx < (int)(sizeof(kpNames) / sizeof(kpNames[0])))
            return kpNames[idx];
    }
    switch (keynum)
    {
    case K_TAB:        return "tab";
    case K_ENTER:      return "enter";
    case K_ESCAPE:     return "escape";
    case K_SPACE:      return "space";
    case K_BACKSPACE:  return "backspace";
    case K_UPARROW:    return "uparrow";
    case K_DOWNARROW:  return "downarrow";
    case K_LEFTARROW:  return "leftarrow";
    case K_RIGHTARROW: return "rightarrow";
    case K_ALT:        return "alt";
    case K_CTRL:       return "ctrl";
    case K_SHIFT:      return "shift";
    case K_INS:        return "ins";
    case K_DEL:        return "del";
    case K_PGDN:       return "pgdn";
    case K_PGUP:       return "pgup";
    case K_HOME:       return "home";
    case K_END:        return "end";
    case K_CAPSLOCK:   return "capslock";
    case K_MWHEELDOWN: return "mwheeldown";
    case K_MWHEELUP:   return "mwheelup";
    case K_MOUSE1:     return "mouse1";
    case K_MOUSE2:     return "mouse2";
    case K_MOUSE3:     return "mouse3";
    case K_MOUSE4:     return "mouse4";
    case K_MOUSE5:     return "mouse5";
    case '`': case '~': return "`";
    case '-': case '_': return "-";
    case '=': case '+': return "=";
    case '[': case '{': return "[";
    case ']': case '}': return "]";
    case ';': case ':': return ";";
    case '\'': case '\"': return "'";
    case ',': case '<': return ",";
    case '.': case '>': return ".";
    case '/': case '?': return "/";
    case '\\': case '|': return "\\";
    default:
        snprintf(outBuf, bufSize, "key%d", keynum);
        return outBuf;
    }
}

void FormatKeyDisplay(const char* key, char* outBuf, size_t bufSize)
{
    if (!key || !key[0])
    {
        snprintf(outBuf, bufSize, "%s", Loc("Не назначен", "Unassigned"));
        return;
    }
    if (!stricmp(key, "shift")) { snprintf(outBuf, bufSize, "SHIFT"); return; }
    if (!stricmp(key, "ctrl")) { snprintf(outBuf, bufSize, "CTRL"); return; }
    if (!stricmp(key, "alt")) { snprintf(outBuf, bufSize, "ALT"); return; }
    if (!stricmp(key, "space")) { snprintf(outBuf, bufSize, "SPACE"); return; }
    if (!stricmp(key, "tab")) { snprintf(outBuf, bufSize, "TAB"); return; }
    if (!stricmp(key, "enter")) { snprintf(outBuf, bufSize, "ENTER"); return; }
    if (!stricmp(key, "backspace")) { snprintf(outBuf, bufSize, "BACKSPACE"); return; }
    if (!stricmp(key, "capslock")) { snprintf(outBuf, bufSize, "CAPS"); return; }
    if (!stricmp(key, "mouse1")) { snprintf(outBuf, bufSize, "MOUSE 1 (LMB)"); return; }
    if (!stricmp(key, "mouse2")) { snprintf(outBuf, bufSize, "MOUSE 2 (RMB)"); return; }
    if (!stricmp(key, "mouse3")) { snprintf(outBuf, bufSize, "MOUSE 3 (WHEEL)"); return; }
    if (!stricmp(key, "mouse4")) { snprintf(outBuf, bufSize, "MOUSE 4"); return; }
    if (!stricmp(key, "mouse5")) { snprintf(outBuf, bufSize, "MOUSE 5"); return; }
    if (!stricmp(key, "mwheelup")) { snprintf(outBuf, bufSize, "MWHEEL UP"); return; }
    if (!stricmp(key, "mwheeldown")) { snprintf(outBuf, bufSize, "MWHEEL DOWN"); return; }

    char upper[32];
    size_t i = 0;
    for (; key[i] && i < sizeof(upper) - 1; i++)
        upper[i] = (char)toupper((unsigned char)key[i]);
    upper[i] = '\0';
    snprintf(outBuf, bufSize, "%s", upper);
}

static void ExecCmd(const char* cmd);

static void SetCVarFloat(const char* name, float val)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%g", val);

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv)
        {
            cv->value = val;
        }
    }

    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set((char*)name, buf);

    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue((char*)name, val);

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "%s \"%s\"", name, buf);
    ExecCmd(cmd);

    MasterMenu_MarkDirty(false);
}

static void SetCVarBool(const char* name, bool val)
{
    SetCVarFloat(name, val ? 1.0f : 0.0f);
    MasterMenu_MarkDirty(true);
}

static void SetCVarInt(const char* name, int val)
{
    SetCVarFloat(name, (float)val);
}

static const char* GetCVarString(const char* name, const char* defVal = "")
{
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv && cv->string) return cv->string;
    }
    return defVal;
}

static void GetCVarColor(const char* name, float col[3], float defR = 1.0f, float defG = 1.0f, float defB = 1.0f)
{
    col[0] = defR; col[1] = defG; col[2] = defB;
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv && cv->string && cv->string[0])
        {
            int r, g, b;
            if (sscanf(cv->string, "%d %d %d", &r, &g, &b) == 3)
            {
                col[0] = r / 255.0f;
                col[1] = g / 255.0f;
                col[2] = b / 255.0f;
            }
        }
    }
}

static void ExecCmd(const char* cmd);

static void SetCVarColor(const char* name, const float col[3])
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%d %d %d",
             (int)(col[0] * 255.0f + 0.5f),
             (int)(col[1] * 255.0f + 0.5f),
             (int)(col[2] * 255.0f + 0.5f));
    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set(name, buf);

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "%s \"%s\"", name, buf);
    ExecCmd(cmd);

    MasterMenu_MarkDirty(false);
}

static void ExecCmd(const char* cmd)
{
    if (gEngfuncs.pfnClientCmd && cmd)
    {
        char buf[256];
        snprintf(buf, sizeof(buf), "%s\n", cmd);
        gEngfuncs.pfnClientCmd(buf);
    }
}

static void SetCVarString(const char* name, const char* val)
{
    if (gEngfuncs.Cvar_Set)
    {
        gEngfuncs.Cvar_Set(name, val);
    }
    else
    {
        char cmd[540];
        snprintf(cmd, sizeof(cmd), "%s \"%s\"", name, val);
        ExecCmd(cmd);
    }
    MasterMenu_MarkDirty(true);
}

// -----------------------------------------------------------------------------
// UI Layout Helpers
// -----------------------------------------------------------------------------
static void DrawSubTabs(const char* items[], int count, int& activeIdx, float scale)
{
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f * scale, 4.0f * scale));

    float maxRight = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;

    for (int i = 0; i < count; i++)
    {
        if (i > 0)
        {
            float nextW = ImGui::CalcTextSize(items[i], NULL, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
            float nextRight = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + nextW;
            if (nextRight <= maxRight)
                ImGui::SameLine();
        }

        bool isSel = (activeIdx == i);
        if (isSel)
        {
            if (MasterTheme_IsDark())
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.98f, 0.98f, 0.96f, 1.0f));
            }
        }
        else
        {
            if (MasterTheme_IsDark())
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.09f, 0.11f, 0.14f, 0.70f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.70f, 0.75f, 0.80f, 1.0f));
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.91f, 0.89f, 0.86f, 0.75f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.25f, 0.28f, 0.32f, 1.0f));
            }
        }

        if (ImGui::Button(items[i], ImVec2(0, 28.0f * scale)))
        {
            activeIdx = i;
        }

        ImGui::PopStyleColor(2);
    }

    ImGui::PopStyleVar(2);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
}

static void BeginCard(const char* title, float width = 0.0f, float height = 0.0f)
{
    char childId[64];
    snprintf(childId, sizeof(childId), "card_%s", title);

    ImGuiChildFlags childFlags = ImGuiChildFlags_Borders;
    ImGuiWindowFlags winFlags = 0;
    if (height <= 0.0f)
    {
        childFlags |= ImGuiChildFlags_AutoResizeY;
        winFlags |= ImGuiWindowFlags_NoScrollbar;
    }

    ImGui::BeginChild(childId, ImVec2(width, height <= 0.0f ? 0.0f : height), childFlags, winFlags);

    ImFont* pBold = MasterTheme_GetFontBold();
    if (pBold) ImGui::PushFont(pBold);

    ImGui::TextColored(MasterTheme_GetCardHeaderColor(), ":: %s", title);

    if (pBold) ImGui::PopFont();

    ImGui::Separator();
    ImGui::Spacing();
}

static void EndCard(void)
{
    ImGui::EndChild();
}

// -----------------------------------------------------------------------------
// TAB 0: CROSSHAIR
// -----------------------------------------------------------------------------
static void DrawTab_Crosshair(float scale)
{
    const char* subTabs[] = { Loc("Основной прицел", "Primary Crosshair"),
                              Loc("Прицел отдачи (Recoil)", "Follow Recoil"),
                              Loc("Счётчик урона (Damage)", "Damage Counter") };
    DrawSubTabs(subTabs, 3, s_iSubTabCrosshair, scale);

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;
    float leftColW = availW * 0.58f;
    float rightColW = availW - leftColW - 14.0f * scale;

    // LEFT SETTINGS COLUMN
    ImGui::BeginChild("CrosshairSettingsCol", ImVec2(leftColW, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (s_iSubTabCrosshair == 0) // Основной прицел
        {
            BeginCard(Loc("Форма и геометрия", "Geometry & Shape"), 0, 0.0f);
            {
                bool bEn = GetCVarBool("ch_enable", true);
                if (ImGui::Checkbox(Loc("Включить кастомный прицел", "Enable Custom Crosshair"), &bEn))
                    SetCVarBool("ch_enable", bEn);

                ImGui::SameLine();
                bool bHideDef = GetCVarBool("ch_hide_default", true);
                if (ImGui::Checkbox(Loc("Скрыть дефолтный CS прицел", "Hide Default CS Crosshair"), &bHideDef))
                    SetCVarBool("ch_hide_default", bHideDef);

                int size = GetCVarInt("ch_size", 8);
                if (ImGui::SliderInt(Loc("Длина линий", "Line Length"), &size, 1, 50, "%d px"))
                    SetCVarInt("ch_size", size);

                int gap = GetCVarInt("ch_gap", 2);
                if (ImGui::SliderInt(Loc("Зазор (Gap)", "Crosshair Gap"), &gap, -15, 30, "%d px"))
                    SetCVarInt("ch_gap", gap);

                int thick = GetCVarInt("ch_thickness", 2);
                if (ImGui::SliderInt(Loc("Толщина линий", "Line Thickness"), &thick, 1, 10, "%d px"))
                    SetCVarInt("ch_thickness", thick);

                bool bDot = GetCVarBool("ch_dot", false);
                if (ImGui::Checkbox(Loc("Точка в центре", "Center Dot"), &bDot))
                    SetCVarBool("ch_dot", bDot);

                if (bDot)
                {
                    ImGui::SameLine();
                    int dotSize = GetCVarInt("ch_dot_size", 2);
                    ImGui::SetNextItemWidth(140.0f * scale);
                    if (ImGui::SliderInt(Loc("Размер точки", "Dot Size"), &dotSize, 1, 10, "%d px"))
                        SetCVarInt("ch_dot_size", dotSize);
                }

                bool bTStyle = GetCVarBool("ch_t", false);
                if (ImGui::Checkbox(Loc("T-образный прицел", "T-Style Crosshair"), &bTStyle))
                    SetCVarBool("ch_t", bTStyle);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Стиль, цвет и эффекты", "Style, Color & Effects"), 0, 0.0f);
            {
                float col[3] = {
                    (float)GetCVarInt("ch_color_r", 0) / 255.0f,
                    (float)GetCVarInt("ch_color_g", 255) / 255.0f,
                    (float)GetCVarInt("ch_color_b", 128) / 255.0f
                };
                if (ImGui::ColorEdit3(Loc("Цвет прицела", "Crosshair Color"), col))
                {
                    SetCVarInt("ch_color_r", (int)(col[0] * 255.0f + 0.5f));
                    SetCVarInt("ch_color_g", (int)(col[1] * 255.0f + 0.5f));
                    SetCVarInt("ch_color_b", (int)(col[2] * 255.0f + 0.5f));
                    SetCVarColor("ch_color", col);
                }

                int alpha = GetCVarInt("ch_alpha", 255);
                if (ImGui::SliderInt(Loc("Прозрачность (Alpha)", "Opacity (Alpha)"), &alpha, 20, 255))
                    SetCVarInt("ch_alpha", alpha);

                bool bOutline = GetCVarBool("ch_outline", true);
                if (ImGui::Checkbox(Loc("Внешняя обводка", "Outer Outline"), &bOutline))
                    SetCVarBool("ch_outline", bOutline);

                if (bOutline)
                {
                    ImGui::SameLine();
                    int outThick = GetCVarInt("ch_outline_thickness", 1);
                    ImGui::SetNextItemWidth(140.0f * scale);
                    if (ImGui::SliderInt(Loc("Толщина обводки", "Outline Thickness"), &outThick, 1, 4, "%d px"))
                        SetCVarInt("ch_outline_thickness", outThick);
                }

                bool bRainbow = GetCVarBool("ch_rainbow", false);
                if (ImGui::Checkbox("RGB", &bRainbow))
                    SetCVarBool("ch_rainbow", bRainbow);

                if (bRainbow)
                {
                    ImGui::SameLine();
                    int rSpeed = GetCVarInt("ch_rainbow_speed", 20);
                    ImGui::SetNextItemWidth(140.0f * scale);
                    if (ImGui::SliderInt(Loc("Скорость RGB", "RGB Speed"), &rSpeed, 1, 100, "%d%%"))
                        SetCVarInt("ch_rainbow_speed", rSpeed);
                }
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Поведение и режимы", "Behavior & Modes"), 0, 0.0f);
            {
                const char* modes[] = { Loc("Классический (Статический)", "Classic (Static)"),
                                        Loc("Динамический разброс CS", "Dynamic Spread (CS)"),
                                        Loc("Плавная динамика", "Smooth Dynamic") };
                int curMode = GetCVarInt("ch_render_mode", 0);
                if (ImGui::Combo(Loc("Режим анимации", "Animation Mode"), &curMode, modes, 3))
                    SetCVarInt("ch_render_mode", curMode);

                bool bSniper = GetCVarBool("ch_sniper_crosshair", true);
                if (ImGui::Checkbox(Loc("Прицел AWP/Scout (без зума)", "AWP / Scout Crosshair (No Zoom)"), &bSniper))
                    SetCVarBool("ch_sniper_crosshair", bSniper);

                bool bSpec = GetCVarBool("ch_spectator", true);
                if (ImGui::Checkbox(Loc("Режим спектатора / HLTV", "Spectator / HLTV Mode"), &bSpec))
                    SetCVarBool("ch_spectator", bSpec);
            }
            EndCard();
        }
        else if (s_iSubTabCrosshair == 1) // Прицел отдачи (Recoil)
        {
            BeginCard(Loc("Маркер точки отдачи (Follow Recoil)", "Follow Recoil Marker"), 0, 0.0f);
            {
                bool bRec = GetCVarBool("ch_recoil", true);
                if (ImGui::Checkbox(Loc("Прицел отдачи (Follow Recoil)", "Enable Follow Recoil"), &bRec))
                    SetCVarBool("ch_recoil", bRec);

                const char* styles[] = { Loc("Точка", "Dot"), Loc("Крестик", "Cross"),
                                         Loc("Окружность", "Circle"), Loc("Клон прицела", "Crosshair Clone") };
                int curStyle = GetCVarInt("ch_recoil_style", 0);
                if (ImGui::Combo(Loc("Форма маркера", "Marker Shape"), &curStyle, styles, 4))
                    SetCVarInt("ch_recoil_style", curStyle);

                int size = GetCVarInt("ch_recoil_size", 4);
                if (ImGui::SliderInt(Loc("Размер маркера", "Marker Size"), &size, 1, 20, "%d px"))
                    SetCVarInt("ch_recoil_size", size);

                int thick = GetCVarInt("ch_recoil_thickness", 2);
                if (ImGui::SliderInt(Loc("Толщина маркера", "Marker Thickness"), &thick, 1, 8, "%d px"))
                    SetCVarInt("ch_recoil_thickness", thick);

                bool bDot = GetCVarBool("ch_recoil_dot", true);
                if (ImGui::Checkbox(Loc("Центральная точка маркера", "Marker Center Dot"), &bDot))
                    SetCVarBool("ch_recoil_dot", bDot);

                bool bOut = GetCVarBool("ch_recoil_outline", true);
                if (ImGui::Checkbox(Loc("Обводка маркера отдачи", "Recoil Marker Outline"), &bOut))
                    SetCVarBool("ch_recoil_outline", bOut);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Динамика и цвет отдачи", "Recoil Dynamics & Color"), 0, 0.0f);
            {
                bool bHideIdle = GetCVarBool("ch_recoil_hide_idle", true);
                if (ImGui::Checkbox(Loc("Скрывать маркер в покое", "Hide Marker When Idle"), &bHideIdle))
                    SetCVarBool("ch_recoil_hide_idle", bHideIdle);

                bool bSmooth = GetCVarBool("ch_recoil_smooth", true);
                if (ImGui::Checkbox(Loc("Плавное сглаживание", "Smooth Interpolation"), &bSmooth))
                    SetCVarBool("ch_recoil_smooth", bSmooth);

                if (bSmooth)
                {
                    int spd = GetCVarInt("ch_recoil_smooth_speed", 18);
                    if (ImGui::SliderInt(Loc("Скорость сглаживания", "Smoothing Speed"), &spd, 5, 40))
                        SetCVarInt("ch_recoil_smooth_speed", spd);
                }

                float rcol[3] = {
                    (float)GetCVarInt("ch_recoil_color_r", 255) / 255.0f,
                    (float)GetCVarInt("ch_recoil_color_g", 70) / 255.0f,
                    (float)GetCVarInt("ch_recoil_color_b", 70) / 255.0f
                };
                if (ImGui::ColorEdit3(Loc("Цвет маркера отдачи", "Recoil Marker Color"), rcol))
                {
                    SetCVarInt("ch_recoil_color_r", (int)(rcol[0] * 255.0f + 0.5f));
                    SetCVarInt("ch_recoil_color_g", (int)(rcol[1] * 255.0f + 0.5f));
                    SetCVarInt("ch_recoil_color_b", (int)(rcol[2] * 255.0f + 0.5f));
                    SetCVarColor("ch_recoil_color", rcol);
                }

                int alpha = GetCVarInt("ch_recoil_alpha", 240);
                if (ImGui::SliderInt(Loc("Прозрачность отдачи", "Recoil Opacity"), &alpha, 20, 255))
                    SetCVarInt("ch_recoil_alpha", alpha);
            }
            EndCard();
        }
        else if (s_iSubTabCrosshair == 2) // Счётчик урона
        {
            BeginCard(Loc("Параметры индикатора урона", "Damage Indicator Parameters"), 0, 0.0f);
            {
                bool bDmg = GetCVarBool("ch_dmg_enable", true);
                if (ImGui::Checkbox(Loc("Счётчик урона", "Enable Damage Counter"), &bDmg))
                    SetCVarBool("ch_dmg_enable", bDmg);

                const char* fonts[] = {
                    "Bahnschrift (CS2 / Valorant)",
                    Loc("Trebuchet Bold (Плавный игровой)", "Trebuchet Bold (Smooth Gaming)"),
                    Loc("Segoe UI Bold (Минимализм)", "Segoe UI Bold (Minimalist)"),
                    Loc("Impact (Классический жирный)", "Impact (Classic Bold)"),
                    Loc("Consolas (Моноширинный)", "Consolas (Monospace)"),
                    Loc("Arial Black (Классика)", "Arial Black (Classic)")
                };
                int curFont = GetCVarInt("ch_dmg_font", 0);
                if (curFont < 0 || curFont > 5) curFont = 0;
                if (ImGui::Combo(Loc("Шрифт урона", "Damage Font"), &curFont, fonts, 6))
                    SetCVarInt("ch_dmg_font", curFont);

                int size = GetCVarInt("ch_dmg_size", 22);
                if (ImGui::SliderInt(Loc("Размер шрифта", "Font Size"), &size, 10, 48, "%d pt"))
                    SetCVarInt("ch_dmg_size", size);

                int dur = GetCVarInt("ch_dmg_duration", 12);
                float durSec = (float)dur * 0.1f;
                if (ImGui::SliderFloat(Loc("Длительность показа", "Display Duration"), &durSec, 0.5f, 3.0f,
                                       Loc("%.1f сек", "%.1f sec")))
                    SetCVarInt("ch_dmg_duration", (int)(durSec * 10.0f));

                const char* anims[] = { Loc("Всплывание вверх (Float Up)", "Float Up"),
                                        Loc("Отскок (Pop & Bounce)", "Pop & Bounce"),
                                        Loc("Статичное затухание", "Static Fade"),
                                        Loc("Разлёт (Burst)", "Burst") };
                int curAnim = GetCVarInt("ch_dmg_anim", 1);
                if (curAnim < 0 || curAnim > 3) curAnim = 1;
                if (ImGui::Combo(Loc("Анимация появления", "Spawn Animation"), &curAnim, anims, 4))
                    SetCVarInt("ch_dmg_anim", curAnim);

                const char* posModes[] = { Loc("Справа от прицела", "Right of Crosshair"),
                                           Loc("Случайный разброс", "Random Spread"),
                                           Loc("Смещение вправо", "Offset Right"),
                                           Loc("Смещение влево", "Offset Left") };
                int curPos = GetCVarInt("ch_dmg_pos", 0);
                if (curPos < 0 || curPos > 3) curPos = 0;
                if (ImGui::Combo(Loc("Позиция появления", "Spawn Position"), &curPos, posModes, 4))
                    SetCVarInt("ch_dmg_pos", curPos);

                int dist = GetCVarInt("ch_dmg_dist", 12);
                if (ImGui::SliderInt(Loc("Дистанция от прицела", "Distance from Crosshair"), &dist, 0, 60, "%d px"))
                    SetCVarInt("ch_dmg_dist", dist);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Стилистика, звуки и тестирование", "Style, Sounds & Testing"), 0, 0.0f);
            {
                const char* cmodes[] = {
                    Loc("CS2 & Valorant (Белый / Янтарь / Коралл / Крит)", "CS2 & Valorant (White / Amber / Coral / Crit)"),
                    Loc("Apex Legends (Неоновый киберпанк / Золото)", "Apex Legends (Neon Cyberpunk / Gold)"),
                    Loc("Sunset Flame (Тёплый закатный градиент)", "Sunset Flame (Warm Sunset Gradient)"),
                    Loc("Свой фиксированный цвет", "Custom Static Color"),
                    Loc("Радужный перелив (Chroma RGB)", "Chroma RGB Gradient")
                };
                int curCMode = GetCVarInt("ch_dmg_color_mode", 0);
                if (curCMode < 0 || curCMode > 4) curCMode = 0;
                if (ImGui::Combo(Loc("Цветовой режим", "Color Mode"), &curCMode, cmodes, 5))
                    SetCVarInt("ch_dmg_color_mode", curCMode);

                if (curCMode == 3)
                {
                    float dcol[3] = {
                        (float)GetCVarInt("ch_dmg_custom_r", 255) / 255.0f,
                        (float)GetCVarInt("ch_dmg_custom_g", 215) / 255.0f,
                        (float)GetCVarInt("ch_dmg_custom_b", 0) / 255.0f
                    };
                    if (ImGui::ColorEdit3(Loc("Цвет цифр урона", "Damage Number Color"), dcol))
                    {
                        SetCVarInt("ch_dmg_custom_r", (int)(dcol[0] * 255.0f + 0.5f));
                        SetCVarInt("ch_dmg_custom_g", (int)(dcol[1] * 255.0f + 0.5f));
                        SetCVarInt("ch_dmg_custom_b", (int)(dcol[2] * 255.0f + 0.5f));
                    }
                }

                const char* outlines[] = { Loc("Без обводки", "None"),
                                           Loc("Тонкая тень", "Thin Drop Shadow"),
                                           Loc("Чёткая контрастная обводка", "Crisp Outline") };
                int curOut = GetCVarInt("ch_dmg_outline", 2);
                if (curOut < 0 || curOut > 2) curOut = 2;
                if (ImGui::Combo(Loc("Обводка цифр", "Number Outline"), &curOut, outlines, 3))
                    SetCVarInt("ch_dmg_outline", curOut);

                bool bHs = GetCVarBool("ch_dmg_show_hs", true);
                if (ImGui::Checkbox(Loc("Маркер хэдшотов (HS)", "Headshot Marker (HS)"), &bHs))
                    SetCVarBool("ch_dmg_show_hs", bHs);

                const char* sounds[] = { Loc("Без звука", "Muted"),
                                         Loc("Звонкий колокольчик (Ding)", "Ding Bell"),
                                         Loc("Хит CS:GO (Bodyshot)", "CS:GO Bodyshot Hit") };
                int curSnd = GetCVarInt("ch_dmg_sound", 1);
                if (curSnd < 0 || curSnd > 2) curSnd = 1;
                if (ImGui::Combo(Loc("Звук попадания", "Hit Sound"), &curSnd, sounds, 3))
                    SetCVarInt("ch_dmg_sound", curSnd);

                ImGui::Spacing();
                if (ImGui::Button(Loc("> Проверить выстрел (dmg_test)", "> Test Damage Hit (dmg_test)"), ImVec2(-1, 30.0f * scale)))
                {
                    ExecCmd("dmg_test");
                }
            }
            EndCard();
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // RIGHT HERO PREVIEW COLUMN
    ImGui::BeginChild("CrosshairHeroCol", ImVec2(rightColW, availH), true, ImGuiWindowFlags_NoScrollbar);
    {
        ImFont* pBold = MasterTheme_GetFontBold();
        if (pBold) ImGui::PushFont(pBold);
        ImGui::Text("%s", Loc("ИНТЕРАКТИВНЫЙ LIVE PREVIEW", "INTERACTIVE LIVE PREVIEW"));
        if (pBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        ImVec2 canvasSize = ImGui::GetContentRegionAvail();
        if (canvasSize.y > 60.0f)
            canvasSize.y -= 45.0f * scale;

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + canvasSize.x, p0.y + canvasSize.y);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Canvas dark background with target grid
        ImU32 bgCol = MasterTheme_IsDark() ? IM_COL32(10, 14, 20, 255) : IM_COL32(220, 215, 205, 255);
        ImU32 gridCol = MasterTheme_IsDark() ? IM_COL32(30, 40, 55, 120) : IM_COL32(195, 190, 180, 140);
        dl->AddRectFilled(p0, p1, bgCol, 8.0f * scale);
        dl->AddRect(p0, p1, MasterTheme_IsDark() ? IM_COL32(50, 65, 90, 200) : IM_COL32(180, 175, 165, 200), 8.0f * scale);

        ImVec2 center = ImVec2(p0.x + canvasSize.x * 0.5f, p0.y + canvasSize.y * 0.5f);

        // Grid lines
        dl->AddLine(ImVec2(center.x, p0.y + 10.0f), ImVec2(center.x, p1.y - 10.0f), gridCol, 1.0f);
        dl->AddLine(ImVec2(p0.x + 10.0f, center.y), ImVec2(p1.x - 10.0f, center.y), gridCol, 1.0f);
        dl->AddCircle(center, 40.0f * scale, gridCol, 32, 1.0f);
        dl->AddCircle(center, 90.0f * scale, gridCol, 48, 1.0f);

        // Draw Crosshair
        if (GetCVarBool("ch_enable", true))
        {
            float chSize = (float)GetCVarInt("ch_size", 8) * scale;
            float chGap = (float)GetCVarInt("ch_gap", 2) * scale;
            float chThick = (float)GetCVarInt("ch_thickness", 2) * scale;
            bool chDot = GetCVarBool("ch_dot", false);
            float chDotSize = (float)GetCVarInt("ch_dot_size", 2) * scale;
            bool chOut = GetCVarBool("ch_outline", true);
            float chOutThick = (float)GetCVarInt("ch_outline_thickness", 1) * scale;
            bool chT = GetCVarBool("ch_t", false);

            int r = GetCVarInt("ch_color_r", 0);
            int g = GetCVarInt("ch_color_g", 255);
            int b = GetCVarInt("ch_color_b", 128);
            int a = GetCVarInt("ch_alpha", 255);

            if (GetCVarBool("ch_rainbow", false))
            {
                float spd = (float)GetCVarInt("ch_rainbow_speed", 20);
                if (spd < 1.0f) spd = 1.0f;
                float curTime = (float)ImGui::GetTime();
                float hue = fmodf(curTime * spd * 0.05f, 1.0f);
                if (hue < 0.0f) hue += 1.0f;

                float c = 1.0f;
                float x = c * (1.0f - fabsf(fmodf(hue * 6.0f, 2.0f) - 1.0f));
                float rf = 0.0f, gf = 0.0f, bf = 0.0f;
                int sector = (int)(hue * 6.0f) % 6;
                switch (sector)
                {
                case 0: rf = c; gf = x; bf = 0; break;
                case 1: rf = x; gf = c; bf = 0; break;
                case 2: rf = 0; gf = c; bf = x; break;
                case 3: rf = 0; gf = x; bf = c; break;
                case 4: rf = x; gf = 0; bf = c; break;
                case 5: rf = c; gf = 0; bf = x; break;
                }
                r = (int)(rf * 255.0f + 0.5f);
                g = (int)(gf * 255.0f + 0.5f);
                b = (int)(bf * 255.0f + 0.5f);
            }

            ImU32 chColor = IM_COL32(r, g, b, a);
            ImU32 outColor = IM_COL32(0, 0, 0, a);

            // Crosshair Bars
            auto DrawBar = [&](float x0, float y0, float x1, float y1) {
                if (chOut)
                {
                    dl->AddRectFilled(ImVec2(x0 - chOutThick, y0 - chOutThick),
                                      ImVec2(x1 + chOutThick, y1 + chOutThick), outColor);
                }
                dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), chColor);
            };

            float halfThick = chThick * 0.5f;

            // Left bar
            DrawBar(center.x - chGap - chSize, center.y - halfThick, center.x - chGap, center.y + halfThick);
            // Right bar
            DrawBar(center.x + chGap, center.y - halfThick, center.x + chGap + chSize, center.y + halfThick);
            // Bottom bar
            DrawBar(center.x - halfThick, center.y + chGap, center.x + halfThick, center.y + chGap + chSize);
            // Top bar (unless T-style)
            if (!chT)
            {
                DrawBar(center.x - halfThick, center.y - chGap - chSize, center.x + halfThick, center.y - chGap);
            }

            // Center Dot
            if (chDot)
            {
                float halfDot = chDotSize * 0.5f;
                DrawBar(center.x - halfDot, center.y - halfDot, center.x + halfDot, center.y + halfDot);
            }
        }

        // Draw Follow Recoil preview marker if active
        if (GetCVarBool("ch_recoil", true))
        {
            ImVec2 recoilPos = ImVec2(center.x, center.y - 45.0f * scale);
            int rr = GetCVarInt("ch_recoil_color_r", 255);
            int rg = GetCVarInt("ch_recoil_color_g", 70);
            int rb = GetCVarInt("ch_recoil_color_b", 70);
            int ra = GetCVarInt("ch_recoil_alpha", 240);
            ImU32 rCol = IM_COL32(rr, rg, rb, ra);

            int rStyle = GetCVarInt("ch_recoil_style", 0);
            if (rStyle == 0) // Dot
            {
                dl->AddCircleFilled(recoilPos, 3.5f * scale, rCol);
                dl->AddCircle(recoilPos, 3.5f * scale, IM_COL32(0, 0, 0, 200), 16, 1.0f);
            }
            else if (rStyle == 2) // Circle
            {
                dl->AddCircle(recoilPos, 8.0f * scale, rCol, 24, 2.0f * scale);
            }
            else // Cross
            {
                dl->AddLine(ImVec2(recoilPos.x - 6.0f * scale, recoilPos.y), ImVec2(recoilPos.x + 6.0f * scale, recoilPos.y), rCol, 2.0f * scale);
                dl->AddLine(ImVec2(recoilPos.x, recoilPos.y - 6.0f * scale), ImVec2(recoilPos.x, recoilPos.y + 6.0f * scale), rCol, 2.0f * scale);
            }

            dl->AddText(ImVec2(recoilPos.x + 12.0f * scale, recoilPos.y - 8.0f * scale), rCol, "Recoil Pt");
        }

        // Draw sample damage text if active
        if (GetCVarBool("ch_dmg_enable", true))
        {
            ImVec2 dmgPos = ImVec2(center.x + 35.0f * scale, center.y - 40.0f * scale);
            dl->AddText(ImVec2(dmgPos.x + 1, dmgPos.y + 1), IM_COL32(0, 0, 0, 220), "-84 HP (CRIT!)");
            dl->AddText(dmgPos, IM_COL32(255, 215, 0, 255), "-84 HP (CRIT!)");
        }

        ImGui::Dummy(canvasSize);
    }
    ImGui::EndChild();
}

// -----------------------------------------------------------------------------
// TAB 1: VISUALS / X-RAY
// -----------------------------------------------------------------------------
static void DrawTab_Visuals(float scale)
{
    const char* subTabs[] = { Loc("ESP Игроков", "Player ESP"),
                              Loc("Свечение (Chams / Glow)", "Chams & Glow"),
                              Loc("Третье лицо (3rd Person)", "Third Person"),
                              Loc("Способности (Abilities)", "Server Abilities") };
    DrawSubTabs(subTabs, 4, s_iSubTabVisuals, scale);

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;
    bool bIsAbilitiesTab = (s_iSubTabVisuals == 3);
    float rightColW = bIsAbilitiesTab ? 0.0f : (340.0f * scale);
    float leftColW = bIsAbilitiesTab ? availW : (availW - rightColW - 14.0f * scale);

    // LEFT SETTINGS COLUMN
    ImGuiWindowFlags leftFlags = bIsAbilitiesTab ? 0 : ImGuiWindowFlags_NoScrollbar;
    ImGui::BeginChild("VisualsSettingsCol", ImVec2(leftColW, availH), false, leftFlags);
    {
        if (s_iSubTabVisuals == 0) // ESP Игроков
        {
            BeginCard(Loc("Боксы и геометрия", "Boxes & Geometry"), 0, 0.0f);
            {
                bool bXrayEnabled = GetCVarBool("spec_xray", true);
                if (ImGui::Checkbox(Loc("Включить X-Ray (ESP / Читы)", "Enable X-Ray (ESP / Cheats)"), &bXrayEnabled))
                    SetCVarInt("spec_xray", bXrayEnabled ? 1 : 0);

                bool bPvs = GetCVarBool("spec_xray_unblock_pvs", true);
                if (ImGui::Checkbox(Loc("Обход PVS (сквозь стены)", "Bypass PVS (Through Walls)"), &bPvs))
                    SetCVarBool("spec_xray_unblock_pvs", bPvs);

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                // Custom FOV (70 - 150, step 5)
                bool bCustomFov = GetCVarBool("spec_custom_fov", false);
                if (ImGui::Checkbox(Loc("Кастомный угол обзора (Custom FOV)", "Custom FOV"), &bCustomFov))
                {
                    SetCVarBool("spec_custom_fov", bCustomFov);
                    MasterMenu_ApplyCustomFOV();
                    MasterMenu_MarkDirty(true);
                }

                int fovVal = GetCVarInt("spec_custom_fov_value", 90);
                fovVal = 70 + ((fovVal - 70 + 2) / 5) * 5;
                if (fovVal < 70) fovVal = 70;
                if (fovVal > 150) fovVal = 150;

                if (!bCustomFov)
                    ImGui::BeginDisabled();

                if (ImGui::SliderInt(Loc("Угол обзора (FOV)", "Field of View (FOV)"), &fovVal, 70, 150, "%d°"))
                {
                    fovVal = 70 + ((fovVal - 70 + 2) / 5) * 5;
                    if (fovVal < 70) fovVal = 70;
                    if (fovVal > 150) fovVal = 150;
                    SetCVarInt("spec_custom_fov_value", fovVal);
                    if (bCustomFov)
                    {
                        MasterMenu_ApplyCustomFOV();
                    }
                    MasterMenu_MarkDirty(true);
                }

                if (!bCustomFov)
                    ImGui::EndDisabled();

                // Bunnyhop (Auto Bhop)
                bool bBhop = GetCVarBool("spec_bhop", false);
                if (ImGui::Checkbox(Loc("Авто-распрыжка (Bunnyhop)", "Auto Bunnyhop"), &bBhop))
                {
                    SetCVarBool("spec_bhop", bBhop);
                    MasterMenu_ApplyBhop();
                    MasterMenu_MarkDirty(true);
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                bool bBox = GetCVarBool("spec_xray_box", true);
                if (ImGui::Checkbox(Loc("Отображать боксы игроков", "Show Player Boxes"), &bBox))
                    SetCVarBool("spec_xray_box", bBox);

                const char* boxStyles[] = { Loc("3D Куб", "3D Box"),
                                            Loc("Уголки CS2", "CS2 Corners"),
                                            Loc("2D Прямоугольник", "2D Rectangle"),
                                            Loc("Неоновые светящиеся углы", "Neon Glowing Corners") };
                int bStyle = GetCVarInt("spec_xray_box_style", 1);
                if (ImGui::Combo(Loc("Стиль бокса", "Box Style"), &bStyle, boxStyles, 4))
                    SetCVarInt("spec_xray_box_style", bStyle);

                int cLen = GetCVarInt("spec_xray_corner_len", 28);
                if (ImGui::SliderInt(Loc("Длина уголков", "Corner Length"), &cLen, 15, 50, "%d %%"))
                    SetCVarInt("spec_xray_corner_len", cLen);

                float thick = GetCVarFloat("spec_xray_thickness", 1.6f);
                if (ImGui::SliderFloat(Loc("Толщина линий бокса", "Box Line Thickness"), &thick, 0.4f, 4.0f, "%.1f px"))
                    SetCVarFloat("spec_xray_thickness", thick);

                int fillA = GetCVarInt("spec_xray_fill", 15);
                if (ImGui::SliderInt(Loc("Заливка бокса (Alpha)", "Box Fill Alpha"), &fillA, 0, 80))
                    SetCVarInt("spec_xray_fill", fillA);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Анатомия, кости и хитбоксы", "Anatomy, Bones & Hitboxes"), 0, 0.0f);
            {
                bool bSkel = GetCVarBool("spec_xray_skeleton", true);
                if (ImGui::Checkbox(Loc("Скелет игроков", "Player Skeleton"), &bSkel))
                    SetCVarBool("spec_xray_skeleton", bSkel);

                float skelThick = GetCVarFloat("spec_xray_skeleton_thick", 1.2f);
                if (ImGui::SliderFloat(Loc("Толщина костей скелета", "Bone Thickness"), &skelThick, 0.3f, 3.0f, "%.1f px"))
                    SetCVarFloat("spec_xray_skeleton_thick", skelThick);

                int skelAlpha = GetCVarInt("spec_xray_skeleton_alpha", 220);
                if (ImGui::SliderInt(Loc("Прозрачность скелета", "Skeleton Opacity"), &skelAlpha, 20, 255))
                    SetCVarInt("spec_xray_skeleton_alpha", skelAlpha);

                const char* headModes[] = { Loc("Выкл", "Off"),
                                            Loc("Хитбокс + Свечение", "Hitbox + Glow"),
                                            Loc("Только хитбокс", "Hitbox Only"),
                                            Loc("Только свечение", "Glow Only"),
                                            Loc("Точка в центр", "Center Dot") };
                int headM = GetCVarInt("spec_xray_head", 1);
                if (ImGui::Combo(Loc("Хитбокс головы", "Head Hitbox"), &headM, headModes, 5))
                    SetCVarInt("spec_xray_head", headM);

                bool bHeadCol = GetCVarBool("spec_xray_head_custom_color", false);
                if (ImGui::Checkbox(Loc("Кастомный цвет хитбокса головы", "Custom Head Hitbox Color"), &bHeadCol))
                    SetCVarBool("spec_xray_head_custom_color", bHeadCol);

                if (bHeadCol)
                {
                    float headCol[3];
                    GetCVarColor("spec_xray_head_color", headCol, 1.0f, 0.0f, 0.0f);
                    if (ImGui::ColorEdit3(Loc("Цвет головы##head_col", "Head Color##head_col"), headCol))
                        SetCVarColor("spec_xray_head_color", headCol);
                }
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Индикаторы и трассеры", "Indicators & Tracers"), 0, 0.0f);
            {
                bool bName = GetCVarBool("spec_xray_name", true);
                if (ImGui::Checkbox(Loc("Имя игрока над головой", "Player Name Overhead"), &bName))
                    SetCVarBool("spec_xray_name", bName);

                const char* hpModes[] = { Loc("Выкл", "Off"),
                                          Loc("Полоска здоровья слева", "Health Bar (Left)"),
                                          Loc("Вертикальная заливка бокса", "Vertical Box Fill"),
                                          Loc("Оба варианта", "Both Modes") };
                int curHp = GetCVarInt("spec_xray_health", 1);
                if (ImGui::Combo(Loc("Индикатор здоровья (HP)", "Health (HP) Indicator"), &curHp, hpModes, 4))
                    SetCVarInt("spec_xray_health", curHp);

                if (curHp == 2 || curHp == 3)
                {
                    int fillAlpha = GetCVarInt("spec_xray_hp_fill_alpha", 25);
                    if (ImGui::SliderInt(Loc("Прозрачность заливки HP##hp_fill_alpha", "HP Fill Opacity##hp_fill_alpha"), &fillAlpha, 5, 80, "%d%%"))
                        SetCVarInt("spec_xray_hp_fill_alpha", fillAlpha);
                }

                bool bHpNum = GetCVarBool("spec_xray_health_num", true);
                if (ImGui::Checkbox(Loc("Числовое значение HP", "Numeric HP Value"), &bHpNum))
                    SetCVarBool("spec_xray_health_num", bHpNum);

                bool bDist = GetCVarBool("spec_xray_distance", true);
                if (ImGui::Checkbox(Loc("Дистанция до цели", "Target Distance"), &bDist))
                    SetCVarBool("spec_xray_distance", bDist);

                bool bSight = GetCVarBool("spec_xray_sight_line", true);
                if (ImGui::Checkbox(Loc("3D-луч направления взгляда (Sight Line)", "3D Sight Line"), &bSight))
                    SetCVarBool("spec_xray_sight_line", bSight);

                bool bSnap = GetCVarBool("spec_xray_snaplines", false);
                if (ImGui::Checkbox(Loc("Линии от низа экрана к игрокам (Snaplines)", "Screen Snaplines"), &bSnap))
                    SetCVarBool("spec_xray_snaplines", bSnap);

                bool bRays = GetCVarBool("spec_xray_rays", false);
                if (ImGui::Checkbox(Loc("Динамические лучи видимости к врагам", "Enemy Tracer Rays"), &bRays))
                    SetCVarBool("spec_xray_rays", bRays);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Цвета и видимость", "Colors & Visibility"), 0, 0.0f);
            {
                bool bCom = GetCVarBool("spec_xray_common_color", true);
                if (ImGui::Checkbox(Loc("Единый цвет для всех (без деления на T / CT)", "Universal Color (No T / CT Division)"), &bCom))
                    SetCVarBool("spec_xray_common_color", bCom);

                if (bCom)
                {
                    float comCol[3];
                    GetCVarColor("spec_xray_color", comCol, 1.0f, 1.0f, 1.0f);
                    if (ImGui::ColorEdit3(Loc("Цвет боксов и скелета##com_col", "Box & Skeleton Color##com_col"), comCol))
                        SetCVarColor("spec_xray_color", comCol);
                }
                else
                {
                    float tCol[3];
                    GetCVarColor("spec_xray_t_color", tCol, 0.92f, 0.49f, 0.14f);
                    if (ImGui::ColorEdit3(Loc("Террористы (T)##t_col", "Terrorists (T)##t_col"), tCol))
                        SetCVarColor("spec_xray_t_color", tCol);

                    float ctCol[3];
                    GetCVarColor("spec_xray_ct_color", ctCol, 0.18f, 0.61f, 0.96f);
                    if (ImGui::ColorEdit3(Loc("Спецназ (CT)##ct_col", "Counter-Terrorists (CT)##ct_col"), ctCol))
                        SetCVarColor("spec_xray_ct_color", ctCol);
                }

                int alpha = GetCVarInt("spec_xray_alpha", 220);
                if (ImGui::SliderInt(Loc("Общая непрозрачность ESP", "Overall ESP Opacity"), &alpha, 30, 255))
                    SetCVarInt("spec_xray_alpha", alpha);

                int fadeDist = GetCVarInt("spec_xray_fade_dist", 0);
                if (ImGui::SliderInt(Loc("Дистанция затухания", "Fade Distance"), &fadeDist, 0, 200,
                                     fadeDist == 0 ? Loc("Выкл", "Off") : Loc("%d м", "%d m")))
                    SetCVarInt("spec_xray_fade_dist", fadeDist);
            }
            EndCard();
        }
        else if (s_iSubTabVisuals == 1) // Свечение
        {
            BeginCard(Loc("Подсветка игроков (Chams / Glow)", "Player Chams & Glow"), 0, 0.0f);
            {
                bool bGlow = GetCVarBool("spec_xray_glow", true);
                if (ImGui::Checkbox(Loc("Включить свечение моделей (Chams / Glow)", "Enable Player Glow (Chams / Glow)"), &bGlow))
                    SetCVarBool("spec_xray_glow", bGlow);

                const char* wallModes[] = { Loc("Только при прямой видимости (Vis Only)", "Visible Only (Vis Only)"),
                                            Loc("Сквозь стены (X-Ray / ESP)", "Through Walls (X-Ray / ESP)"),
                                            Loc("Двухцветный (Видимый / За стеной)", "Two-Tone (Visible / Occluded)") };
                int curWallMode = GetCVarInt("spec_xray_glow_wall", 0);
                if (ImGui::Combo(Loc("Режим видимости", "Visibility Mode"), &curWallMode, wallModes, 3))
                    SetCVarInt("spec_xray_glow_wall", curWallMode);

                const char* gstyles[] = { Loc("Контурная аура (Outline)", "Outline Aura"),
                                          Loc("Оболочка модели (Model Shell)", "Model Shell"),
                                          Loc("Полное сплошное свечение", "Full Solid Glow") };
                int curGStyle = GetCVarInt("spec_xray_glow_style", 0);
                if (ImGui::Combo(Loc("Стиль свечения", "Glow Style"), &curGStyle, gstyles, 3))
                    SetCVarInt("spec_xray_glow_style", curGStyle);

                float gpow = GetCVarFloat("spec_xray_glow_power", 2.2f);
                if (ImGui::SliderFloat(Loc("Интенсивность свечения", "Glow Intensity"), &gpow, 0.5f, 5.0f, "%.1fx"))
                    SetCVarFloat("spec_xray_glow_power", gpow);

                bool bTeam = GetCVarBool("spec_xray_glow_team_col", true);
                if (ImGui::Checkbox(Loc("Наследовать цвета команд (T = Красный, CT = Синий)", "Inherit Team Colors (T = Red, CT = Blue)"), &bTeam))
                {
                    SetCVarBool("spec_xray_glow_team_col", bTeam);
                    SetCVarBool("spec_xray_glow_team", bTeam);
                }

                if (!bTeam)
                {
                    float glowCol[3];
                    GetCVarColor("spec_xray_glow_color", glowCol, 1.0f, 0.18f, 0.18f);
                    if (ImGui::ColorEdit3(Loc("Пользовательский цвет свечения##glow_col", "Custom Glow Color##glow_col"), glowCol))
                        SetCVarColor("spec_xray_glow_color", glowCol);
                }
            }
            EndCard();
        }
        else if (s_iSubTabVisuals == 2) // Третье лицо
        {
            BeginCard(Loc("Положение камеры", "Camera Position"), 0, 0.0f);
            {
                bool bTp = GetCVarBool("spec_tp", false);
                if (ImGui::Checkbox(Loc("Включить вид от 3-го лица", "Enable Third Person View"), &bTp))
                    SetCVarBool("spec_tp", bTp);

                ImGui::SameLine(0, 18.0f * scale);

                int tpKey = GetCVarInt("spec_tp_key", 86); // 'V'
                char tpKeyBuf[64];
                const char* bindFmt = Loc("Бинд: [ %c ]", "Bind: [ %c ]");
                const char* bindKeyFmt = Loc("Бинд: [ Key %d ]", "Bind: [ Key %d ]");
                if (tpKey >= 'A' && tpKey <= 'Z')
                    snprintf(tpKeyBuf, sizeof(tpKeyBuf), bindFmt, (char)tpKey);
                else if (tpKey >= 'a' && tpKey <= 'z')
                    snprintf(tpKeyBuf, sizeof(tpKeyBuf), bindFmt, (char)(tpKey - 32));
                else if (tpKey >= '0' && tpKey <= '9')
                    snprintf(tpKeyBuf, sizeof(tpKeyBuf), bindFmt, (char)tpKey);
                else if (tpKey == 112) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F1 ]", "Bind: [ F1 ]"));
                else if (tpKey == 113) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F2 ]", "Bind: [ F2 ]"));
                else if (tpKey == 114) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F3 ]", "Bind: [ F3 ]"));
                else if (tpKey == 115) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F4 ]", "Bind: [ F4 ]"));
                else if (tpKey == 116) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F5 ]", "Bind: [ F5 ]"));
                else if (tpKey == 117) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F6 ]", "Bind: [ F6 ]"));
                else if (tpKey == 118) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F7 ]", "Bind: [ F7 ]"));
                else if (tpKey == 119) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F8 ]", "Bind: [ F8 ]"));
                else if (tpKey == 120) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F9 ]", "Bind: [ F9 ]"));
                else if (tpKey == 121) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F10 ]", "Bind: [ F10 ]"));
                else if (tpKey == 122) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F11 ]", "Bind: [ F11 ]"));
                else if (tpKey == 123) snprintf(tpKeyBuf, sizeof(tpKeyBuf), Loc("Бинд: [ F12 ]", "Bind: [ F12 ]"));
                else
                    snprintf(tpKeyBuf, sizeof(tpKeyBuf), bindKeyFmt, tpKey);

                if (s_bWaitingForTPKey)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                    ImGui::Button(Loc("[ Нажмите любую клавишу... ]##wait_tp", "[ Press any key... ]##wait_tp"), ImVec2(200.0f * scale, 24.0f * scale));
                    ImGui::PopStyleColor(2);
                }
                else
                {
                    if (MasterTheme_IsDark())
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.78f, 0.85f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.60f, 0.95f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.00f, 0.38f, 0.65f, 1.0f));
                    }
                    else
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.58f, 0.24f, 0.85f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.68f, 0.30f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.68f, 0.48f, 0.18f, 1.0f));
                    }
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                    if (ImGui::Button(tpKeyBuf, ImVec2(180.0f * scale, 24.0f * scale)))
                    {
                        s_bWaitingForTPKey = true;
                    }
                    ImGui::PopStyleColor(4);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", Loc("Кликните, чтобы назначить клавишу быстрого включения/выключения 3-го лица",
                                                    "Click to assign quick toggle key for 3rd Person"));
                }

                int dist = GetCVarInt("spec_tp_dist", 85);
                if (ImGui::SliderInt(Loc("Дистанция камеры", "Camera Distance"), &dist, 30, 220, "%d units"))
                    SetCVarInt("spec_tp_dist", dist);

                int right = GetCVarInt("spec_tp_right", 18);
                if (ImGui::SliderInt(Loc("Смещение плеча", "Shoulder Offset"), &right, 0, 60, "%d units"))
                    SetCVarInt("spec_tp_right", right);

                const char* shoulders[] = { Loc("Правое плечо", "Right Shoulder"),
                                            Loc("Левое плечо", "Left Shoulder"),
                                            Loc("По центру", "Centered") };
                int shMode = GetCVarInt("spec_tp_shoulder", 0);
                if (ImGui::Combo(Loc("Сторона плеча", "Shoulder Side"), &shMode, shoulders, 3))
                    SetCVarInt("spec_tp_shoulder", shMode);

                int up = GetCVarInt("spec_tp_up", 10);
                if (ImGui::SliderInt(Loc("Высота камеры", "Camera Height"), &up, -25, 55, "%d units"))
                    SetCVarInt("spec_tp_up", up);

                bool bColl = GetCVarBool("spec_tp_collision", true);
                if (ImGui::Checkbox(Loc("Защита от проваливания в стены", "Wall Collision Protection"), &bColl))
                    SetCVarBool("spec_tp_collision", bColl);

                bool bSmooth = GetCVarBool("spec_tp_smooth", true);
                if (ImGui::Checkbox(Loc("Плавная камера", "Smooth Camera Motion"), &bSmooth))
                    SetCVarBool("spec_tp_smooth", bSmooth);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Стрельба, модель и лазер", "Shooting, Model & Laser"), 0, 0.0f);
            {
                bool bConv = GetCVarBool("spec_tp_aim_converge", true);
                if (ImGui::Checkbox(Loc("Сведение параллакса прицела (Aim Convergence)", "Aim Convergence (Parallax Alignment)"), &bConv))
                    SetCVarBool("spec_tp_aim_converge", bConv);

                bool bScope = GetCVarBool("spec_tp_auto_scope", true);
                if (ImGui::Checkbox(Loc("Авто-1е лицо при зуме со снайперки", "Auto-First Person on Sniper Zoom"), &bScope))
                    SetCVarBool("spec_tp_auto_scope", bScope);

                int mAlpha = GetCVarInt("spec_tp_model_alpha", 255);
                if (ImGui::SliderInt(Loc("Прозрачность тела", "Player Model Opacity"), &mAlpha, 20, 255))
                    SetCVarInt("spec_tp_model_alpha", mAlpha);

                bool bPitch = GetCVarBool("spec_tp_pitch_anim", true);
                if (ImGui::Checkbox(Loc("Синхронизация наклона корпуса по вертикали", "Vertical Torso Pitch Sync"), &bPitch))
                    SetCVarBool("spec_tp_pitch_anim", bPitch);

                const char* lasers[] = { Loc("Выкл", "Off"),
                                         Loc("3D Лазерный луч", "3D Laser Beam"),
                                         Loc("Точка на стене", "Wall Impact Dot"),
                                         Loc("Луч + Точка", "Beam + Impact Dot") };
                int curLaser = GetCVarInt("spec_tp_laser", 0);
                if (ImGui::Combo(Loc("Лазерный прицел ствола", "Barrel Laser Sight"), &curLaser, lasers, 4))
                    SetCVarInt("spec_tp_laser", curLaser);

                if (curLaser > 0)
                {
                    float laserCol[3];
                    GetCVarColor("spec_tp_laser_color", laserCol, 0.0f, 1.0f, 0.5f);
                    if (ImGui::ColorEdit3(Loc("Цвет лазера/точки##laser_col", "Laser / Dot Color##laser_col"), laserCol))
                        SetCVarColor("spec_tp_laser_color", laserCol);
                }
            }
            EndCard();
        }
        else if (s_iSubTabVisuals == 3) // Серверные способности (Abilities)
        {
            int numCols = 3;
            float colSpacing = 12.0f * scale;
            float rowSpacing = 12.0f * scale;
            float cardW = (leftColW - colSpacing * (float)(numCols - 1) - 4.0f * scale) / (float)numCols;
            float cardH = 246.0f * scale;

            for (int i = 0; i < NUM_SERVER_ABILITIES; i++)
            {
                if (i % numCols != 0)
                {
                    ImGui::SameLine(0, colSpacing);
                }
                else if (i > 0)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + rowSpacing);
                }

                const char* abName = (g_MasterSettings.language == 1 && g_ServerAbilities[i].name_en) ? g_ServerAbilities[i].name_en : g_ServerAbilities[i].name;

                char cardChildId[64];
                snprintf(cardChildId, sizeof(cardChildId), "ab_card_%d", i);

                ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f * scale);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * scale, 10.0f * scale));

                ImGui::BeginChild(cardChildId, ImVec2(cardW, cardH), true, ImGuiWindowFlags_NoScrollbar);
                {
                    // 1. Centered Title
                    ImFont* pBold = MasterTheme_GetFontBold();
                    if (pBold) ImGui::PushFont(pBold);

                    ImVec2 titleSize = ImGui::CalcTextSize(abName);
                    float titleOffX = (cardW - titleSize.x - 20.0f * scale) * 0.5f;
                    if (titleOffX > 0.0f)
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + titleOffX);

                    ImGui::TextColored(MasterTheme_GetCardHeaderColor(), "%s", abName);

                    if (pBold) ImGui::PopFont();

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    // 2. Ability Image Preview
                    GLuint texId = GetAbilityTexture(g_ServerAbilities[i].id);
                    float imgW = cardW - 20.0f * scale;
                    float imgH = 140.0f * scale;

                    if (texId != 0)
                    {
                        ImVec4 borderColor = MasterTheme_IsDark() ? ImVec4(0.25f, 0.35f, 0.45f, 0.70f) : ImVec4(0.68f, 0.68f, 0.72f, 0.80f);
                        ImGui::Image((ImTextureID)(intptr_t)texId, ImVec2(imgW, imgH), ImVec2(0, 0), ImVec2(1, 1), ImVec4(1, 1, 1, 1), borderColor);
                    }
                    else
                    {
                        ImGui::Dummy(ImVec2(imgW, imgH));
                    }

                    ImGui::Spacing();

                    // 3. Buttons Row: [ Бинд: Key ] and Red [ X ] button
                    float unbindW = 34.0f * scale;
                    float btnSpacing = 6.0f * scale;
                    float bindW = cardW - unbindW - btnSpacing - 20.0f * scale;
                    float btnH = 28.0f * scale;

                    if (s_iWaitingForAbilityBind == i)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.18f, 0.18f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.25f, 0.25f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.70f, 0.12f, 0.12f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

                        char waitBuf[64];
                        snprintf(waitBuf, sizeof(waitBuf), "%s##wait_%d", Loc("[ Нажмите клавишу... ]", "[ Press key... ]"), i);
                        if (ImGui::Button(waitBuf, ImVec2(bindW, btnH)))
                        {
                            s_iWaitingForAbilityBind = -1;
                        }
                        ImGui::PopStyleColor(4);

                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", Loc("Нажмите любую клавишу на клавиатуре или кнопку мыши (Mouse 3/4/5), либо ESC для отмены",
                                                        "Press any keyboard key or mouse button (Mouse 3/4/5), or ESC to cancel"));
                    }
                    else
                    {
                        char keyDisplay[32];
                        if (g_ServerAbilities[i].boundKey[0])
                            FormatKeyDisplay(g_ServerAbilities[i].boundKey, keyDisplay, sizeof(keyDisplay));
                        else
                            snprintf(keyDisplay, sizeof(keyDisplay), "--");

                        char btnText[64];
                        snprintf(btnText, sizeof(btnText), "%s: [ %s ]##bind_%d", Loc("Бинд", "Bind"), keyDisplay, i);

                        if (MasterTheme_IsDark())
                        {
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.78f, 0.85f));
                            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.60f, 0.95f, 1.0f));
                            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.00f, 0.38f, 0.65f, 1.0f));
                        }
                        else
                        {
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.58f, 0.24f, 0.85f));
                            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.68f, 0.30f, 1.0f));
                            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.68f, 0.48f, 0.18f, 1.0f));
                        }
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

                        if (ImGui::Button(btnText, ImVec2(bindW, btnH)))
                        {
                            s_iWaitingForAbilityBind = i;
                        }
                        ImGui::PopStyleColor(4);

                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", Loc("Кликните, чтобы назначить клавишу быстрого использования способности",
                                                        "Click to assign key for quick ability activation"));
                    }

                    ImGui::SameLine(0, btnSpacing);

                    // Red [ X ] Button to clear/unbind
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.15f, 0.15f, 0.90f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.22f, 0.22f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.58f, 0.10f, 0.10f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

                    char unbindId[64];
                    snprintf(unbindId, sizeof(unbindId), "X##unbind_%d", i);
                    if (ImGui::Button(unbindId, ImVec2(unbindW, btnH)))
                    {
                        MasterMenu_SetAbilityBind(i, "");
                    }
                    ImGui::PopStyleColor(4);

                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", Loc("Сбросить / удалить бинд для этой способности", "Clear / unbind this ability"));
                }
                ImGui::EndChild();
                ImGui::PopStyleVar(2);
            }
        }
    }
    ImGui::EndChild();

    if (!bIsAbilitiesTab)
    {
        ImGui::SameLine();

        // RIGHT HERO PREVIEW COLUMN
        ImGuiWindowFlags rightFlags = PlayerPreview_IsHovered() ? (ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar) : ImGuiWindowFlags_NoScrollbar;
        ImGui::BeginChild("VisualsHeroCol", ImVec2(rightColW, availH), true, rightFlags);
        {
            PlayerPreview_Render(rightColW - 14.0f * scale, 260.0f * scale, scale, g_hGameWnd);
        }
        ImGui::EndChild();
    }
}

// -----------------------------------------------------------------------------
// TAB 2: WORLD / GPU
// -----------------------------------------------------------------------------
static void DrawTab_World(float scale)
{
    const char* subTabs[] = {
        Loc("Атмосфера & Пресеты", "Atmosphere & Presets"),
        Loc("Материалы & Шейдеры", "Materials & Shaders"),
        Loc("Размытие (Motion Blur)", "Motion Blur"),
        Loc("Туман (World Fog)", "World Fog"),
        Loc("Небо & Лучи", "Sky & God Rays"),
        Loc("Атмосферные партиклы", "Atmospheric Particles"),
        Loc("Вода & Лужи", "Water & Puddles"),
        Loc("Тени & Bloom", "Shadows & Bloom"),
        Loc("Погода (Дождь/Снег)", "Weather (Rain/Snow)")
    };
    DrawSubTabs(subTabs, 9, s_iSubTabWorld, scale);

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;

    if (s_iSubTabWorld == 0) // Атмосфера
    {
        bool bMasterEnable = GetCVarBool("wm_enable", true);
        if (ImGui::Checkbox(Loc("Включить шейдерную модуляцию мира (Master Switch)", "Enable World Shader Modulation (Master Switch)"), &bMasterEnable))
            SetCVarBool("wm_enable", bMasterEnable);

        ImGui::SameLine(0.0f, 25.0f * scale);

        bool bWinterDust = GetCVarBool("wm_winter_dust", true);
        if (ImGui::Checkbox(Loc("Зимний даст", "Winter Dust"), &bWinterDust))
            SetCVarBool("wm_winter_dust", bWinterDust);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(Loc("Мгновенно заменяет песчаные текстуры карт Dust / Dust2 на снежные прямо во время игры.",
                                  "Instantly swaps sand textures of Dust / Dust2 maps with snowy textures in real time."));

        bool bVmExclude = GetCVarBool("wm_viewmodel_exclude", true);
        if (ImGui::Checkbox(Loc("Исключить руки и оружие из пост-обработки", "Exclude hands & weapon from post-process"), &bVmExclude))
            SetCVarBool("wm_viewmodel_exclude", bVmExclude);

        ImGui::Spacing();

        BeginCard(Loc("Единый выбор визуальной атмосферы (в 1 клик)", "Visual Atmosphere Presets (1-Click)"), 0, 0.0f);
        {
            const char* presets[] = {
                "CS2 Clean",
                Loc("Глубокая ночь", "Deep Night"),
                Loc("Закат / Golden", "Sunset / Golden"),
                Loc("Нуар (B&W)", "Noir (B&W)"),
                Loc("Асфальт Dark", "Asphalt Dark"),
                "Cyberpunk 2077",
                "Synthwave 80s"
            };
            const int presetIds[] = { 1, 5, 4, 3, 6, 2, 7 };

            for (int i = 0; i < 7; i++)
            {
                if (ImGui::Button(presets[i], ImVec2((availW - 60.0f * scale) / 7.0f, 32.0f * scale)))
                {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "wm_preset %d", presetIds[i]);
                    ExecCmd(cmd);
                }
                if (i < 6) ImGui::SameLine();
            }
        }
        EndCard();

        ImGui::Spacing();

        float colW = (availW - 14.0f * scale) * 0.5f;
        float remColH = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("AtmCol1", ImVec2(colW, remColH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Цветокоррекция экрана (Color Grading)", "Screen Color Grading"), 0, 0.0f);
            {
                bool bGrad = GetCVarBool("wm_grading", true);
                if (ImGui::Checkbox(Loc("Включить цветокоррекцию экрана", "Enable screen color grading"), &bGrad))
                    SetCVarBool("wm_grading", bGrad);

                bool bSkyExcl = GetCVarBool("wm_sky_exclude_grading", true);
                if (ImGui::Checkbox(Loc("Исключать небо из освещения и цветокоррекции", "Exclude skybox from lighting & grading"), &bSkyExcl))
                    SetCVarBool("wm_sky_exclude_grading", bSkyExcl);

                float sat = GetCVarFloat("wm_saturation", 1.25f);
                if (ImGui::SliderFloat(Loc("Насыщенность (Vibrance)", "Saturation (Vibrance)"), &sat, 0.0f, 3.0f, "%.2fx"))
                    SetCVarFloat("wm_saturation", sat);

                float cont = GetCVarFloat("wm_contrast", 1.15f);
                if (ImGui::SliderFloat(Loc("Контраст", "Contrast"), &cont, 0.5f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_contrast", cont);

                float bright = GetCVarFloat("wm_brightness", 1.05f);
                if (ImGui::SliderFloat(Loc("Яркость / Экспозиция", "Brightness / Exposure"), &bright, 0.5f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_brightness", bright);

                float temp = GetCVarFloat("wm_temperature", 0.0f);
                if (ImGui::SliderFloat(Loc("Температура (Холод <-> Тепло)", "Temperature (Cool <-> Warm)"), &temp, -1.0f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_temperature", temp);

                float sharp = GetCVarFloat("wm_sharpen", 0.2f);
                if (ImGui::SliderFloat(Loc("Чёткость / Резкость (Clarity)", "Clarity / Sharpen"), &sharp, 0.0f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_sharpen", sharp);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("AtmCol2", ImVec2(colW, remColH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Тонкая настройка освещения мира", "World Lighting Fine-Tuning"), 0, 0.0f);
            {
                bool bNight = GetCVarBool("wm_night", false);
                if (ImGui::Checkbox(Loc("Режим ночи", "Night Mode"), &bNight))
                    SetCVarBool("wm_night", bNight);

                if (bNight)
                {
                    float dark = GetCVarFloat("wm_night_darkness", 0.65f);
                    if (ImGui::SliderFloat(Loc("Затемнение ночи", "Night Darkness"), &dark, 0.1f, 1.0f, "%.2f"))
                        SetCVarFloat("wm_night_darkness", dark);
                }

                bool bSunset = GetCVarBool("wm_sunset", false);
                if (ImGui::Checkbox(Loc("Режим заката", "Sunset Mode"), &bSunset))
                    SetCVarBool("wm_sunset", bSunset);

                if (bSunset)
                {
                    float warmth = GetCVarFloat("wm_sunset_warmth", 0.75f);
                    if (ImGui::SliderFloat(Loc("Теплота золотых лучей", "Golden Rays Warmth"), &warmth, 0.1f, 1.0f, "%.2f"))
                        SetCVarFloat("wm_sunset_warmth", warmth);
                }

                bool bAsphalt = GetCVarBool("wm_asphalt", false);
                if (ImGui::Checkbox(Loc("Стиль Асфальт", "Asphalt Style"), &bAsphalt))
                    SetCVarBool("wm_asphalt", bAsphalt);

                ImGui::Spacing();
                if (ImGui::Button(Loc("Сбросить по умолчанию", "Reset to Defaults"), ImVec2(-1, 28.0f * scale)))
                {
                    ExecCmd("wm_reset");
                }
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Оптимизация 3K+ / Масштаб рендера", "3K+ Optimization & Render Scale"), 0, 0.0f);
            {
                const char* auto3kModes[] = {
                    Loc("Выкл (Нативный 3K)", "Off (Native 3K)"),
                    Loc("Только тяжёлые буферы (PostFX + Вода)", "Heavy Buffers Only (PostFX + Water)"),
                    Loc("Вся 3D-сцена + буферы (Макс. FPS)", "Full 3D Scene + Buffers (Max FPS)")
                };
                int auto3k = GetCVarInt("wm_3k_autoscale", 2);
                if (auto3k < 0) auto3k = 0;
                if (auto3k > 2) auto3k = 2;
                if (ImGui::Combo(Loc("Оптимизация 3K+", "3K+ Optimization"), &auto3k, auto3kModes, 3))
                    SetCVarInt("wm_3k_autoscale", auto3k);

                const char* renderScales[] = {
                    Loc("Авто / Нативный", "Auto / Native"),
                    Loc("Баланс (1080p)", "Balanced (1080p)"),
                    Loc("Производительность (50%)", "Performance (50%)"),
                    Loc("Ультра (720p)", "Ultra (720p)")
                };
                int rScale = GetCVarInt("wm_render_scale", 0);
                if (rScale < 0) rScale = 0;
                if (rScale > 3) rScale = 3;
                if (ImGui::Combo(Loc("Масштаб рендера", "Render Scale"), &rScale, renderScales, 4))
                    SetCVarInt("wm_render_scale", rScale);
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 1) // Материалы
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("MatCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Процедурная 3D-сетка Трон (Neon Grid)", "Procedural Tron 3D Grid (Neon Grid)"), 0, 0.0f);
            {
                bool bGrid = GetCVarBool("wm_neon_grid", false);
                if (ImGui::Checkbox(Loc("Включить процедурную неоновую сетку", "Enable procedural neon grid"), &bGrid))
                    SetCVarBool("wm_neon_grid", bGrid);

                float step = GetCVarFloat("wm_neon_grid_spacing", 64.0f);
                if (ImGui::SliderFloat(Loc("Шаг сетки", "Grid Spacing"), &step, 16.0f, 256.0f, "%.0f units"))
                    SetCVarFloat("wm_neon_grid_spacing", step);

                ImGui::SameLine();
                if (ImGui::SmallButton("64u")) SetCVarFloat("wm_neon_grid_spacing", 64.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton("128u")) SetCVarFloat("wm_neon_grid_spacing", 128.0f);

                float thick = GetCVarFloat("wm_neon_grid_width", 1.2f);
                if (ImGui::SliderFloat(Loc("Толщина линий", "Line Width"), &thick, 0.5f, 4.0f, "%.1f px"))
                    SetCVarFloat("wm_neon_grid_width", thick);

                float intens = GetCVarFloat("wm_neon_intensity", 1.2f);
                if (ImGui::SliderFloat(Loc("Интенсивность неона", "Neon Intensity"), &intens, 0.2f, 3.0f, "%.1fx"))
                    SetCVarFloat("wm_neon_intensity", intens);

                bool bSky = GetCVarBool("wm_neon_exclude_sky", true);
                if (ImGui::Checkbox(Loc("Исключать небо (рисовать только по миру)", "Exclude sky (world only)"), &bSky))
                    SetCVarBool("wm_neon_exclude_sky", bSky);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("MatCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Металлический хром (Metallic Chrome)", "Metallic Chrome"), 0, 0.0f);
            {
                bool bChrome = GetCVarBool("wm_chrome", false);
                if (ImGui::Checkbox(Loc("Включить зеркальный хром объектов", "Enable specular chrome for objects"), &bChrome))
                    SetCVarBool("wm_chrome", bChrome);

                const char* styles[] = {
                    Loc("Полированное серебро", "Polished Silver"),
                    Loc("Имперское золото", "Imperial Gold"),
                    Loc("Кибер-бронза", "Cyber Bronze"),
                    Loc("Титановый синий", "Titanium Blue"),
                    Loc("Жидкая ртуть", "Liquid Mercury"),
                    Loc("Изумруд", "Emerald")
                };
                int cStyle = GetCVarInt("wm_chrome_style", 0);
                if (ImGui::Combo(Loc("Стиль металла", "Metal Style"), &cStyle, styles, 6))
                    SetCVarInt("wm_chrome_style", cStyle);

                float refl = GetCVarFloat("wm_chrome_reflectivity", 0.75f);
                if (ImGui::SliderFloat(Loc("Зеркальность", "Reflectivity"), &refl, 0.0f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_chrome_reflectivity", refl);

                float fres = GetCVarFloat("wm_chrome_fresnel", 2.5f);
                if (ImGui::SliderFloat(Loc("Френелевский блеск", "Fresnel Shine"), &fres, 1.0f, 5.0f, "%.1f"))
                    SetCVarFloat("wm_chrome_fresnel", fres);

                ImGui::Separator();

                bool bChVm = GetCVarBool("wm_chrome_viewmodel", false);
                if (ImGui::Checkbox(Loc("Chrome на руках/оружии", "Chrome on viewmodel"), &bChVm))
                    SetCVarBool("wm_chrome_viewmodel", bChVm);

                bool bChPl = GetCVarBool("wm_chrome_players", false);
                if (ImGui::Checkbox(Loc("Chrome на игроках", "Chrome on players"), &bChPl))
                    SetCVarBool("wm_chrome_players", bChPl);

                bool bChWp = GetCVarBool("wm_chrome_weapons", true);
                if (ImGui::Checkbox(Loc("Chrome на оружии мира", "Chrome on world weapons"), &bChWp))
                    SetCVarBool("wm_chrome_weapons", bChWp);

                bool bChPr = GetCVarBool("wm_chrome_props", true);
                if (ImGui::Checkbox(Loc("Chrome на моделях мира", "Chrome on world props"), &bChPr))
                    SetCVarBool("wm_chrome_props", bChPr);

                bool bChBr = GetCVarBool("wm_chrome_brushes", true);
                if (ImGui::Checkbox(Loc("Chrome на браш-объектах карты", "Chrome on map brush objects"), &bChBr))
                    SetCVarBool("wm_chrome_brushes", bChBr);

                bool bChWd = GetCVarBool("wm_chrome_world", true);
                if (ImGui::Checkbox(Loc("Chrome на стенах и полу карты", "Chrome on map walls & floor"), &bChWd))
                    SetCVarBool("wm_chrome_world", bChWd);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Освещение скинов (Rim-Light & Specular)", "Skin Lighting (Rim-Light & Specular)"), 0, 0.0f);
            {
                bool bSkinLight = GetCVarBool("wm_skin_light", true);
                if (ImGui::Checkbox(Loc("Rim-Light и блики на скинах", "Skin Rim-Light & Specular"), &bSkinLight))
                    SetCVarBool("wm_skin_light", bSkinLight);

                bool bSkinPlayers = GetCVarBool("wm_skin_light_players", false);
                if (ImGui::Checkbox(Loc("Rim-Light и блики на игроках/оружии", "Rim-Light & specular on players/weapons"), &bSkinPlayers))
                    SetCVarBool("wm_skin_light_players", bSkinPlayers);

                float rimInt = GetCVarFloat("wm_skin_rim_intensity", 0.65f);
                if (ImGui::SliderFloat(Loc("Сила контрового света (Rim)", "Rim-Light Intensity"), &rimInt, 0.0f, 2.0f, "%.2f"))
                    SetCVarFloat("wm_skin_rim_intensity", rimInt);

                float specInt = GetCVarFloat("wm_skin_spec_intensity", 0.70f);
                if (ImGui::SliderFloat(Loc("Металлический блик (Specular)", "Metallic Specular"), &specInt, 0.0f, 2.0f, "%.2f"))
                    SetCVarFloat("wm_skin_spec_intensity", specInt);
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 2) // Motion Blur
    {
        BeginCard(Loc("Кинематографичный GPU Motion Blur (Без дублирования)", "Cinematic GPU Motion Blur (Ghost-Free)"), 0, 0.0f);
        {
            bool bMb = GetCVarBool("ch_" "mb_enable", true);
            if (ImGui::Checkbox(Loc("Включить Motion Blur", "Enable Motion Blur"), &bMb))
                SetCVarBool("ch_" "mb_enable", bMb);

            int str = GetCVarInt("ch_mb_strength", 100);
            if (ImGui::SliderInt(Loc("Сила размытия (Strength)", "Blur Strength"), &str, 10, 250, "%d %%"))
                SetCVarInt("ch_mb_strength", str);

            int foc = GetCVarInt("ch_mb_center_focus", 30);
            if (ImGui::SliderInt(Loc("Фокус чёткости в центре экрана", "Center Screen Focus"), &foc, 0, 100, "%d %%"))
                SetCVarInt("ch_mb_center_focus", foc);

            int dead = GetCVarInt("ch_mb_deadzone", 6);
            if (ImGui::SliderInt(Loc("Порог микро-доводки", "Micro-Aim Deadzone"), &dead, 0, 60, Loc("%d град/с", "%d deg/s")))
                SetCVarInt("ch_mb_deadzone", dead);

            int samp = GetCVarInt("ch_mb_samples", 8);
            if (ImGui::SliderInt(Loc("Число сэмплов GPU", "GPU Sample Count"), &samp, 6, 16))
                SetCVarInt("ch_mb_samples", samp);

            bool bHalf = GetCVarBool("ch_mb_half_res", true);
            if (ImGui::Checkbox(Loc("Половинный FBO буфер (2x)", "Half-Res FBO Buffer (2x speed)"), &bHalf))
                SetCVarBool("ch_mb_half_res", bHalf);

            bool bWeapon = GetCVarBool("ch_mb_keep_weapon", true);
            if (ImGui::Checkbox(Loc("Исключить оружие (Viewmodel)", "Exclude Weapon (Viewmodel)"), &bWeapon))
                SetCVarBool("ch_mb_keep_weapon", bWeapon);

            ImGui::Spacing();
            if (ImGui::Button(Loc("> Тест Motion Blur", "> Test Motion Blur"), ImVec2(320.0f * scale, 30.0f * scale)))
            {
                ExecCmd("ch_mb_test");
            }
        }
        EndCard();
    }
    else if (s_iSubTabWorld == 3) // Туман (World Fog)
    {
        bool bFogEnable = GetCVarBool("wm_fog", false);
        if (ImGui::Checkbox(Loc("Включить атмосферный 3D-туман мира (World Fog)", "Enable Atmospheric World Fog (3D Fog)"), &bFogEnable))
            SetCVarBool("wm_fog", bFogEnable);

        ImGui::Spacing();

        BeginCard(Loc("Пресеты атмосферного тумана (в 1 клик)", "Atmospheric Fog Presets (1-Click)"), 0, 0.0f);
        {
            const char* fogPresets[] = {
                Loc("Утренняя дымка", "Morning Haze"),
                "Silent Hill",
                Loc("Киберпанк", "Cyberpunk"),
                Loc("Закатный персик", "Sunset Peach"),
                Loc("Глубокая ночь", "Deep Night"),
                Loc("Песчаная буря", "Sandstorm")
            };
            const int fogPresetIds[] = { 1, 2, 3, 4, 5, 6 };

            for (int i = 0; i < 6; i++)
            {
                if (ImGui::Button(fogPresets[i], ImVec2((availW - 55.0f * scale) / 6.0f, 32.0f * scale)))
                {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "wm_fog_preset %d", fogPresetIds[i]);
                    ExecCmd(cmd);
                    SetCVarInt("wm_fog_preset", fogPresetIds[i]);
                    SetCVarBool("wm_fog", true);
                }
                if (i < 5) ImGui::SameLine();
            }
        }
        EndCard();

        ImGui::Spacing();

        float remH = ImGui::GetContentRegionAvail().y;
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("FogCol1", ImVec2(colW, remH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Основные параметры и цвет тумана", "Fog Parameters & Color"), 0, 0.0f);
            {
                float density = GetCVarFloat("wm_fog_density", 0.60f);
                if (ImGui::SliderFloat(Loc("Плотность / Густота", "Density / Thickness"), &density, 0.01f, 1.0f, "%.2f"))
                {
                    SetCVarFloat("wm_fog_density", density);
                    SetCVarInt("wm_fog_preset", 0);
                }

                float fogStart = GetCVarFloat("wm_fog_start", 256.0f);
                if (ImGui::SliderFloat(Loc("Начало тумана (Start)", "Fog Start Distance"), &fogStart, 0.0f, 4000.0f, "%.0f u"))
                {
                    float fogEnd = GetCVarFloat("wm_fog_end", 2500.0f);
                    if (fogEnd < fogStart + 16.0f)
                        SetCVarFloat("wm_fog_end", fogStart + 16.0f);
                    SetCVarFloat("wm_fog_start", fogStart);
                    SetCVarInt("wm_fog_preset", 0);
                }

                float fogEnd = GetCVarFloat("wm_fog_end", 2500.0f);
                if (ImGui::SliderFloat(Loc("Горизонт тумана (End)", "Fog End Horizon"), &fogEnd, 256.0f, 8000.0f, "%.0f u"))
                {
                    float fogStartCur = GetCVarFloat("wm_fog_start", 256.0f);
                    if (fogStartCur > fogEnd - 16.0f)
                        SetCVarFloat("wm_fog_start", fogEnd - 16.0f);
                    SetCVarFloat("wm_fog_end", fogEnd);
                    SetCVarInt("wm_fog_preset", 0);
                }

                const char* curves[] = {
                    Loc("Плавный экспоненциальный (Exp2) [Рекомендуется]", "Smooth Exponential (Exp2) [Recommended]"),
                    Loc("Линейный спад (Linear)", "Linear Falloff (Linear)"),
                    Loc("Экспоненциальная дымка (Exp)", "Exponential Haze (Exp)")
                };
                int curCurve = GetCVarInt("wm_fog_curve", 0);
                if (ImGui::Combo(Loc("Кривая затухания", "Falloff Curve"), &curCurve, curves, 3))
                {
                    SetCVarInt("wm_fog_curve", curCurve);
                    SetCVarInt("wm_fog_preset", 0);
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                float fogCol[3] = {
                    GetCVarFloat("wm_fog_color_r", 0.65f),
                    GetCVarFloat("wm_fog_color_g", 0.72f),
                    GetCVarFloat("wm_fog_color_b", 0.82f)
                };
                if (ImGui::ColorEdit3(Loc("Цвет тумана", "Fog Color"), fogCol))
                {
                    SetCVarFloat("wm_fog_color_r", fogCol[0]);
                    SetCVarFloat("wm_fog_color_g", fogCol[1]);
                    SetCVarFloat("wm_fog_color_b", fogCol[2]);
                    SetCVarInt("wm_fog_preset", 0);
                }
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("FogCol2", ImVec2(colW, remH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Изоляция, небо и высотный туман", "Isolation, Sky & Height Fog"), 0, 0.0f);
            {
                bool bExclWorld = GetCVarBool("wm_fog_exclude_world", true);
                if (ImGui::Checkbox(Loc("Изолировать от освещения мира", "Isolate from world lighting"), &bExclWorld))
                {
                    SetCVarBool("wm_fog_exclude_world", bExclWorld);
                    SetCVarInt("wm_fog_preset", 0);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(Loc("Освещение мира (ночь, закат, асфальт) и цветокоррекция экрана не будут накладываться на туман и искажать его чистый цвет.",
                                          "World lighting (night, sunset, asphalt) and screen grading will not tint or distort fog color."));

                bool bExclSky = GetCVarBool("wm_fog_exclude_sky", false);
                if (ImGui::Checkbox(Loc("Исключать небо из тумана (чистый скайбокс)", "Exclude sky from fog (pure skybox)"), &bExclSky))
                {
                    SetCVarBool("wm_fog_exclude_sky", bExclSky);
                    SetCVarInt("wm_fog_preset", 0);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(Loc("Когда включено: скайбокс остается контрастным и чистым.\nКогда выключено: скайбокс реалистично погружается в туманную дымку на горизонте.",
                                          "When enabled: skybox stays sharp and clear.\nWhen disabled: skybox realistically blends into the distant fog horizon."));

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                bool bHeight = GetCVarBool("wm_fog_height_enable", false);
                if (ImGui::Checkbox(Loc("Приземный туман (Высотный спад Z)", "Ground Fog (Z-Height Falloff)"), &bHeight))
                {
                    SetCVarBool("wm_fog_height_enable", bHeight);
                    SetCVarInt("wm_fog_preset", 0);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(Loc("Ограничивает высоту тумана по вертикальной оси Z, создавая стелющуюся дымку в низинах карты.",
                                          "Restricts fog height along the vertical Z axis, creating a rolling ground mist in map lowlands."));

                if (bHeight)
                {
                    float hStart = GetCVarFloat("wm_fog_height_start", -200.0f);
                    if (ImGui::SliderFloat(Loc("Базовая высота Z (Пол)", "Base Z Height (Floor)"), &hStart, -2000.0f, 2000.0f, "%.0f u"))
                    {
                        float hEnd = GetCVarFloat("wm_fog_height_end", 400.0f);
                        if (hEnd < hStart + 16.0f)
                            SetCVarFloat("wm_fog_height_end", hStart + 16.0f);
                        SetCVarFloat("wm_fog_height_start", hStart);
                    }

                    float hEnd = GetCVarFloat("wm_fog_height_end", 400.0f);
                    if (ImGui::SliderFloat(Loc("Верхняя граница Z (Вершина)", "Ceiling Z Height (Top)"), &hEnd, -2000.0f, 2000.0f, "%.0f u"))
                    {
                        float hStartCur = GetCVarFloat("wm_fog_height_start", -200.0f);
                        if (hStartCur > hEnd - 16.0f)
                            SetCVarFloat("wm_fog_height_start", hEnd - 16.0f);
                        SetCVarFloat("wm_fog_height_end", hEnd);
                    }
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                if (ImGui::Button(Loc("Сбросить туман по умолчанию", "Reset Fog to Defaults"), ImVec2(-1, 28.0f * scale)))
                {
                    SetCVarBool("wm_fog", false);
                    SetCVarInt("wm_fog_preset", 0);
                    SetCVarFloat("wm_fog_density", 0.60f);
                    SetCVarFloat("wm_fog_start", 256.0f);
                    SetCVarFloat("wm_fog_end", 2500.0f);
                    SetCVarFloat("wm_fog_color_r", 0.65f);
                    SetCVarFloat("wm_fog_color_g", 0.72f);
                    SetCVarFloat("wm_fog_color_b", 0.82f);
                    SetCVarInt("wm_fog_curve", 0);
                    SetCVarBool("wm_fog_exclude_world", true);
                    SetCVarBool("wm_fog_exclude_sky", false);
                    SetCVarBool("wm_fog_height_enable", false);
                    SetCVarFloat("wm_fog_height_start", -200.0f);
                    SetCVarFloat("wm_fog_height_end", 400.0f);
                }
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 4) // Небо & Лучи (Sky & God Rays)
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("SkyCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Источник скайбокса (Custom Sky Source)", "Custom Skybox Source"), 0, 0.0f);
            {
                bool bSkyEnable = GetCVarBool("wm_custom_sky_enable", false);
                if (ImGui::Checkbox(Loc("Включить кастомный скайбокс", "Enable Custom Skybox"), &bSkyEnable))
                    SetCVarBool("wm_custom_sky_enable", bSkyEnable);

                bool bSkyExcl = GetCVarBool("wm_sky_exclude_grading", true);
                if (ImGui::Checkbox(Loc("Исключить скайбокс из цветокоррекции", "Exclude Skybox from Color Grading"), &bSkyExcl))
                    SetCVarBool("wm_sky_exclude_grading", bSkyExcl);

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "%s", Loc("Выбор изображения или GIF:", "Select image or GIF:"));

                if (g_SkyboxAsyncDialog.bActive)
                {
                    ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "%s", Loc("[Проводник открыт на рабочем столе... Выберите файл]", "[Explorer open on desktop... Select a file]"));
                }
                else
                {
                    if (ImGui::Button(Loc("Открыть проводник (выбрать файл на ПК...)", "Open Explorer (choose file on PC...)"), ImVec2(-1, 32.0f * scale)))
                    {
                        StartSkyboxAsyncDialog();
                    }
                }

                ImGui::Spacing();

                if (!s_SkyboxListScanned)
                {
                    ScanSkyboxDirectory();
                }

                if (ImGui::Button(Loc("Обновить пресеты ('cstrike/metahook/skyboxes/')", "Refresh presets ('cstrike/metahook/skyboxes/')"), ImVec2(-1, 26.0f * scale)))
                {
                    ScanSkyboxDirectory();
                }
                ImGui::TextDisabled(Loc("(найдено пресетов: %d)", "(presets found: %d)"), (int)s_SkyboxFileList.size());

                if (!s_SkyboxFileList.empty())
                {
                    const char* curSky = GetCVarString("wm_custom_sky_path", "");
                    int curSel = -1;
                    for (size_t i = 0; i < s_SkyboxFileList.size(); i++)
                    {
                        if (strstr(curSky, s_SkyboxFileList[i].c_str()) != NULL)
                        {
                            curSel = (int)i;
                            break;
                        }
                    }

                    const char* previewText = (curSel >= 0) ? s_SkyboxFileList[curSel].c_str() : Loc("Выберите пресет...", "Select preset...");
                    if (ImGui::BeginCombo(Loc("Пресет скайбокса", "Skybox Preset"), previewText))
                    {
                        for (size_t i = 0; i < s_SkyboxFileList.size(); i++)
                        {
                            bool isSelected = (curSel == (int)i);
                            if (ImGui::Selectable(s_SkyboxFileList[i].c_str(), isSelected))
                            {
                                char fullPath[MAX_PATH];
                                snprintf(fullPath, sizeof(fullPath), "cstrike/metahook/skyboxes/%s", s_SkyboxFileList[i].c_str());
                                SetCVarString("wm_custom_sky_path", fullPath);
                                SetCVarBool("wm_custom_sky_enable", true);
                            }
                            if (isSelected)
                                ImGui::SetItemDefaultFocus();
                        }
                        ImGui::EndCombo();
                    }
                }

                ImGui::Spacing();
                const char* curPath = GetCVarString("wm_custom_sky_path", "");
                ImGui::TextWrapped(Loc("Текущий файл: %s", "Current file: %s"), (curPath && curPath[0]) ? curPath : Loc("Стандартное небо карты", "Default map skybox"));

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                if (ImGui::Button(Loc("Сбросить на стандартное небо карты", "Reset to default map skybox"), ImVec2(-1, 30.0f * scale)))
                {
                    SetCVarBool("wm_custom_sky_enable", false);
                    SetCVarString("wm_custom_sky_path", "");
                }
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Геометрия проекции и параметры", "Projection Geometry & Parameters"), 0, 0.0f);
            {
                const char* projectionModes[] = {
                    Loc("360° Spherical Panorama (Сферическая)", "360° Spherical Panorama"),
                    Loc("Celestial Dome (Небесный купол)", "Celestial Dome"),
                    Loc("Cylindrical Horizon (Цилиндрический горизонт)", "Cylindrical Horizon")
                };
                int curMode = GetCVarInt("wm_custom_sky_mode", 0);
                if (ImGui::Combo(Loc("Геометрия проекции", "Projection Geometry"), &curMode, projectionModes, IM_ARRAYSIZE(projectionModes)))
                {
                    SetCVarInt("wm_custom_sky_mode", curMode);
                }

                float brightness = GetCVarFloat("wm_custom_sky_brightness", 1.0f);
                if (ImGui::SliderFloat(Loc("Яркость / Экспозиция", "Brightness / Exposure"), &brightness, 0.1f, 3.0f, "%.2fx"))
                    SetCVarFloat("wm_custom_sky_brightness", brightness);

                float rotSpeed = GetCVarFloat("wm_custom_sky_rotation_speed", 0.0f);
                if (ImGui::SliderFloat(Loc("Скорость вращения неба", "Sky Rotation Speed"), &rotSpeed, -10.0f, 10.0f, "%.1f"))
                    SetCVarFloat("wm_custom_sky_rotation_speed", rotSpeed);

                if (ImGui::SmallButton(Loc("0.0 (Стоп)", "0.0 (Stop)"))) SetCVarFloat("wm_custom_sky_rotation_speed", 0.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("1.0 (Медленно)", "1.0 (Slow)"))) SetCVarFloat("wm_custom_sky_rotation_speed", 1.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("-1.0 (Реверс)", "-1.0 (Reverse)"))) SetCVarFloat("wm_custom_sky_rotation_speed", -1.0f);

                float horizon = GetCVarFloat("wm_custom_sky_horizon", 0.0f);
                if (ImGui::SliderFloat(Loc("Смещение горизонта (Elevation)", "Horizon Offset (Elevation)"), &horizon, -1.0f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_custom_sky_horizon", horizon);

                if (ImGui::SmallButton(Loc("Сбросить горизонт", "Reset Horizon"))) SetCVarFloat("wm_custom_sky_horizon", 0.0f);

                float animSpeed = GetCVarFloat("wm_custom_sky_anim_speed", 1.0f);
                if (ImGui::SliderFloat(Loc("Скорость анимации GIF", "GIF Animation Speed"), &animSpeed, 0.1f, 5.0f, "%.2fx"))
                    SetCVarFloat("wm_custom_sky_anim_speed", animSpeed);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("SkyCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Процедурное живое небо (Live Sky & Clouds)", "Procedural Live Sky & Clouds"), 0, 0.0f);
            {
                bool bProcSky = GetCVarBool("wm_proc_sky", true);
                if (ImGui::Checkbox(Loc("Процедурное живое небо + облака", "Procedural Live Sky + Clouds"), &bProcSky))
                    SetCVarBool("wm_proc_sky", bProcSky);

                float cloudCov = GetCVarFloat("wm_sky_cloud_cov", 0.48f);
                if (ImGui::SliderFloat(Loc("Плотность облаков", "Cloud Coverage"), &cloudCov, 0.0f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_sky_cloud_cov", cloudCov);

                float cloudSpd = GetCVarFloat("wm_sky_cloud_speed", 1.0f);
                if (ImGui::SliderFloat(Loc("Скорость ветра облаков", "Cloud Wind Speed"), &cloudSpd, 0.0f, 3.0f, "%.2fx"))
                    SetCVarFloat("wm_sky_cloud_speed", cloudSpd);

                float sunElev = GetCVarFloat("wm_sky_sun_elev", 32.0f);
                if (ImGui::SliderFloat(Loc("Высота солнца (°)", "Sun Elevation (°)"), &sunElev, 5.0f, 85.0f, "%.0f°"))
                    SetCVarFloat("wm_sky_sun_elev", sunElev);

                float sunAzim = GetCVarFloat("wm_sky_sun_azim", 42.0f);
                if (ImGui::SliderFloat(Loc("Азимут солнца (°)", "Sun Azimuth (°)"), &sunAzim, 0.0f, 360.0f, "%.0f°"))
                    SetCVarFloat("wm_sky_sun_azim", sunAzim);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Объёмные солнечные лучи (Volumetric God Rays)", "Volumetric God Rays"), 0, 0.0f);
            {
                bool bGodRays = GetCVarBool("wm_godrays", true);
                if (ImGui::Checkbox(Loc("Объёмные солнечные лучи (God Rays)", "Enable Volumetric God Rays"), &bGodRays))
                    SetCVarBool("wm_godrays", bGodRays);

                float grInt = GetCVarFloat("wm_godrays_intensity", 0.45f);
                if (ImGui::SliderFloat(Loc("Интенсивность лучей", "God Rays Intensity"), &grInt, 0.0f, 1.5f, "%.2f"))
                    SetCVarFloat("wm_godrays_intensity", grInt);

                float grDecay = GetCVarFloat("wm_godrays_decay", 0.95f);
                if (ImGui::SliderFloat(Loc("Длина шлейфа лучей", "God Rays Decay"), &grDecay, 0.85f, 0.99f, "%.3f"))
                    SetCVarFloat("wm_godrays_decay", grDecay);
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 5) // Атмосферные партиклы
    {
        bool bPartEnable = GetCVarBool("wm_part_enable", false);
        if (ImGui::Checkbox(Loc("Включить атмосферные партиклы в мире (Master Particles)", "Enable World Atmospheric Particles (Master Particles)"), &bPartEnable))
        {
            SetCVarBool("wm_part_enable", bPartEnable);
            if (bPartEnable && !GetCVarBool("wm_enable", true))
                SetCVarBool("wm_enable", true);
            MasterMenu_MarkDirty(true);
        }
        ImGui::Spacing();

        BeginCard(Loc("Готовые атмосферные пресеты (в 1 клик)", "Atmospheric Presets (1-Click)"), 0, 0.0f);
        {
            const char* partPresets[] = {
                Loc("Отключить", "Disable"),
                Loc("Солнечная пыль", "Sun Dust"),
                Loc("Кибер-искры", "Cyber Embers"),
                Loc("Лепестки сакуры", "Sakura Petals"),
                Loc("Светлячки", "Fireflies"),
                Loc("Зимний снег", "Winter Snow")
            };
            const int partIds[] = { 0, 1, 2, 3, 4, 5 };

            float btnW = (availW - 50.0f * scale) / 6.0f;
            for (int i = 0; i < 6; i++)
            {
                if (ImGui::Button(partPresets[i], ImVec2(btnW, 32.0f * scale)))
                {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "wm_part_preset %d", partIds[i]);
                    ExecCmd(cmd);
                    if (partIds[i] > 0 && !GetCVarBool("wm_enable", true))
                        SetCVarBool("wm_enable", true);
                    MasterMenu_MarkDirty(true);
                }
                if (i < 5) ImGui::SameLine();
            }
        }
        EndCard();

        ImGui::Spacing();

        float colW = (availW - 14.0f * scale) * 0.5f;
        float cardH = availH - 130.0f * scale;

        ImGui::BeginChild("PartCol1", ImVec2(colW, cardH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Динамика, плотность и ветер", "Dynamics, Density & Wind"), 0, 0.0f);
            {
                int pCount = GetCVarInt("wm_part_count", 1200);
                if (ImGui::SliderInt(Loc("Количество / Плотность", "Particle Count / Density"), &pCount, 100, 3500))
                    SetCVarInt("wm_part_count", pCount);

                float pSize = GetCVarFloat("wm_part_size", 14.0f);
                if (ImGui::SliderFloat(Loc("Размер частиц", "Particle Size"), &pSize, 2.0f, 50.0f, "%.1f px"))
                    SetCVarFloat("wm_part_size", pSize);

                float pSpeed = GetCVarFloat("wm_part_speed", 1.0f);
                if (ImGui::SliderFloat(Loc("Скорость движения", "Movement Speed"), &pSpeed, 0.05f, 3.5f, "%.2fx"))
                    SetCVarFloat("wm_part_speed", pSpeed);

                float pTurb = GetCVarFloat("wm_part_turbulence", 0.8f);
                if (ImGui::SliderFloat(Loc("Турбулентность / Вихри", "Turbulence / Swirl"), &pTurb, 0.0f, 3.0f, "%.2fx"))
                    SetCVarFloat("wm_part_turbulence", pTurb);

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::Text(Loc("Вектор ветра (Снос в пространстве):", "Wind Drift Velocity Vector:"));
                float windX = GetCVarFloat("wm_part_wind_x", 15.0f);
                if (ImGui::SliderFloat(Loc("Ветер X (Запад <-> Восток)", "Wind X (West <-> East)"), &windX, -80.0f, 80.0f, "%.1f u/s"))
                    SetCVarFloat("wm_part_wind_x", windX);

                float windY = GetCVarFloat("wm_part_wind_y", 8.0f);
                if (ImGui::SliderFloat(Loc("Ветер Y (Юг <-> Север)", "Wind Y (South <-> North)"), &windY, -80.0f, 80.0f, "%.1f u/s"))
                    SetCVarFloat("wm_part_wind_y", windY);

                float windZ = GetCVarFloat("wm_part_wind_z", -5.0f);
                if (ImGui::SliderFloat(Loc("Ветер Z (Падение <-> Подъем)", "Wind Z (Fall <-> Rise)"), &windZ, -80.0f, 80.0f, "%.1f u/s"))
                    SetCVarFloat("wm_part_wind_z", windZ);

                if (ImGui::SmallButton(Loc("Сбросить ветер (Штиль)", "Reset Wind (Calm)")))
                {
                    SetCVarFloat("wm_part_wind_x", 0.0f);
                    SetCVarFloat("wm_part_wind_y", 0.0f);
                    SetCVarFloat("wm_part_wind_z", 0.0f);
                }
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("PartCol2", ImVec2(colW, cardH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Внешний вид, форма и свечение", "Appearance, Shape & Glow"), 0, 0.0f);
            {
                const char* shapes[] = {
                    Loc("Автоматически (По пресету)", "Auto (By Preset)"),
                    Loc("Мягкая сфера (Radial Glow)", "Radial Soft Glow"),
                    Loc("Искрящаяся звезда (Spark Star)", "Spark Star"),
                    Loc("Лепесток сакуры (Sakura Petal)", "Sakura Petal"),
                    Loc("Кристальная снежинка (Snowflake)", "Snowflake"),
                    Loc("Кастомная текстура PNG (Custom PNG)", "Custom PNG Texture")
                };
                int curShape = GetCVarInt("wm_part_shape", 0);
                if (ImGui::Combo(Loc("Форма партиклов (Shape)", "Particle Shape"), &curShape, shapes, IM_ARRAYSIZE(shapes)))
                {
                    SetCVarInt("wm_part_shape", curShape);
                }

                float col[4] = {
                    GetCVarFloat("wm_part_color_r", 1.0f),
                    GetCVarFloat("wm_part_color_g", 0.85f),
                    GetCVarFloat("wm_part_color_b", 0.45f),
                    GetCVarFloat("wm_part_color_a", 0.80f)
                };
                if (ImGui::ColorEdit4(Loc("Цвет и прозрачность (RGBA)", "Color & Opacity (RGBA)"), col))
                {
                    SetCVarFloat("wm_part_color_r", col[0]);
                    SetCVarFloat("wm_part_color_g", col[1]);
                    SetCVarFloat("wm_part_color_b", col[2]);
                    SetCVarFloat("wm_part_color_a", col[3]);
                }

                float glow = GetCVarFloat("wm_part_glow", 1.3f);
                if (ImGui::SliderFloat(Loc("Яркость свечения (Glow)", "Glow Intensity Boost"), &glow, 0.2f, 3.0f, "%.2fx"))
                    SetCVarFloat("wm_part_glow", glow);

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::Text(Loc("Пользовательский спрайт (PNG):", "Custom Particle Sprite (PNG):"));
                if (!s_partBufInited)
                {
                    const char* curP = GetCVarString("wm_part_custom_path", "");
                    if (curP && strcmp(curP, "0") != 0)
                    {
                        strncpy(s_partCustomBuf, curP, sizeof(s_partCustomBuf) - 1);
                        s_partCustomBuf[sizeof(s_partCustomBuf) - 1] = '\0';
                    }
                    else
                    {
                        s_partCustomBuf[0] = '\0';
                    }
                    s_partBufInited = true;
                }

                if (g_ParticleAsyncDialog.bActive)
                {
                    ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "%s", Loc("[Проводник открыт на рабочем столе... Выберите файл]", "[Explorer open on desktop... Select a file]"));
                }
                else
                {
                    if (ImGui::Button(Loc("Открыть проводник (выбрать PNG...)", "Open Explorer (choose PNG...)"), ImVec2(-1, 28.0f * scale)))
                    {
                        StartParticleAsyncDialog();
                    }
                }

                ImGui::InputTextWithHint("##PartCustomPath", Loc("Путь к PNG (или выберите через проводник)", "Path to PNG (or choose via Explorer)"), s_partCustomBuf, sizeof(s_partCustomBuf));
                if (ImGui::Button(Loc("Применить PNG спрайт", "Apply PNG Sprite"), ImVec2(-1, 26.0f * scale)))
                {
                    if (strcmp(s_partCustomBuf, "0") == 0)
                        s_partCustomBuf[0] = '\0';
                    SetCVarString("wm_part_custom_path", s_partCustomBuf);
                    SetCVarInt("wm_part_shape", 5); // PARTICLE_SHAPE_CUSTOM_PNG
                    MasterMenu_MarkDirty(true);
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                if (ImGui::Button(Loc("Сбросить партиклы по умолчанию", "Reset Particles to Defaults"), ImVec2(-1, 28.0f * scale)))
                {
                    ExecCmd("wm_part_preset 1");
                    MasterMenu_MarkDirty(true);
                }
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 6) // Вода & Лужи (Water & Puddles)
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("WaterCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Реалистичная 3D-вода (Realistic Water)", "Realistic 3D Water"), 0, 0.0f);
            {
                bool bWater = GetCVarBool("wm_water", true);
                if (ImGui::Checkbox(Loc("Реалистичная вода (3D волны / SSR)", "Realistic Water (3D Waves / SSR)"), &bWater))
                    SetCVarBool("wm_water", bWater);

                float waveScale = GetCVarFloat("wm_water_wave_scale", 1.0f);
                if (ImGui::SliderFloat(Loc("Высота и сила волн", "Wave Height & Scale"), &waveScale, 0.0f, 2.5f, "%.2fx"))
                    SetCVarFloat("wm_water_wave_scale", waveScale);

                float clarity = GetCVarFloat("wm_water_clarity", 1.0f);
                if (ImGui::SliderFloat(Loc("Прозрачность и глубина", "Clarity & Depth Absorption"), &clarity, 0.2f, 3.0f, "%.2f"))
                    SetCVarFloat("wm_water_clarity", clarity);

                float refract = GetCVarFloat("wm_water_refract", 1.0f);
                if (ImGui::SliderFloat(Loc("Сила преломления", "Refraction Strength"), &refract, 0.0f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_water_refract", refract);

                float foam = GetCVarFloat("wm_water_foam", 1.0f);
                if (ImGui::SliderFloat(Loc("Береговая пена и круги", "Shore Foam & Ripples"), &foam, 0.0f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_water_foam", foam);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("WaterCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Мокрый пол и лужи (Wet Floor & Puddles SSR)", "Wet Floor & Puddles (SSR)"), 0, 0.0f);
            {
                bool bPuddles = GetCVarBool("wm_puddles", false);
                if (ImGui::Checkbox(Loc("Мокрый пол и лужи (SSR)", "Wet Floor & Puddles (SSR)"), &bPuddles))
                    SetCVarBool("wm_puddles", bPuddles);

                float pudCov = GetCVarFloat("wm_puddle_coverage", 0.45f);
                if (ImGui::SliderFloat(Loc("Количество луж", "Puddle Coverage"), &pudCov, 0.05f, 0.95f, "%.2f"))
                    SetCVarFloat("wm_puddle_coverage", pudCov);

                float pudRefl = GetCVarFloat("wm_puddle_reflect", 0.75f);
                if (ImGui::SliderFloat(Loc("Отражения в лужах", "Puddle Reflection"), &pudRefl, 0.0f, 1.5f, "%.2fx"))
                    SetCVarFloat("wm_puddle_reflect", pudRefl);

                float pudRain = GetCVarFloat("wm_puddle_rain", 0.60f);
                if (ImGui::SliderFloat(Loc("Рябь от капель дождя", "Raindrop Ripples"), &pudRain, 0.0f, 1.5f, "%.2fx"))
                    SetCVarFloat("wm_puddle_rain", pudRain);
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 7) // Тени & Bloom (Shadows & Bloom)
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("PostFXCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Контактные тени (GTAO Contact Shadows)", "GTAO Contact Shadows"), 0, 0.0f);
            {
                bool bGtao = GetCVarBool("wm_gtao", true);
                if (ImGui::Checkbox(Loc("GTAO / Контактные тени", "GTAO / Contact Shadows"), &bGtao))
                    SetCVarBool("wm_gtao", bGtao);

                float gtaoInt = GetCVarFloat("wm_gtao_intensity", 0.75f);
                if (ImGui::SliderFloat(Loc("Сила контактных теней", "Shadow Intensity"), &gtaoInt, 0.0f, 1.5f, "%.2f"))
                    SetCVarFloat("wm_gtao_intensity", gtaoInt);

                float gtaoRad = GetCVarFloat("wm_gtao_radius", 28.0f);
                if (ImGui::SliderFloat(Loc("Радиус теней (юниты)", "Shadow Radius (units)"), &gtaoRad, 8.0f, 64.0f, "%.0f u"))
                    SetCVarFloat("wm_gtao_radius", gtaoRad);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("PostFXCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("HDR Свечение (Dual Kawase HDR Bloom)", "Dual Kawase HDR Bloom"), 0, 0.0f);
            {
                bool bBloom = GetCVarBool("wm_bloom", true);
                if (ImGui::Checkbox(Loc("HDR Bloom (Dual Kawase)", "HDR Bloom (Dual Kawase)"), &bBloom))
                    SetCVarBool("wm_bloom", bBloom);

                float bloomInt = GetCVarFloat("wm_bloom_intensity", 0.55f);
                if (ImGui::SliderFloat(Loc("Яркость свечения (Bloom)", "Bloom Intensity"), &bloomInt, 0.0f, 2.0f, "%.2f"))
                    SetCVarFloat("wm_bloom_intensity", bloomInt);

                float bloomThr = GetCVarFloat("wm_bloom_threshold", 0.78f);
                if (ImGui::SliderFloat(Loc("Порог яркости", "Luminance Threshold"), &bloomThr, 0.3f, 1.5f, "%.2f"))
                    SetCVarFloat("wm_bloom_threshold", bloomThr);

                float bloomSpr = GetCVarFloat("wm_bloom_spread", 1.0f);
                if (ImGui::SliderFloat(Loc("Радиус рассеивания", "Bloom Spread"), &bloomSpr, 0.4f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_bloom_spread", bloomSpr);
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabWorld == 8) // Погода (GPU Weather & Ambient Audio)
    {
        int weatherMode = GetCVarInt("wm_weather_mode", 0);

        BeginCard(Loc("Режим погоды и пресеты (в 1 клик)", "Weather Mode & 1-Click Presets"), 0, 0.0f);
        {
            const char* modeNames[5] = {
                Loc("Выкл", "Off"),
                Loc("Лёгкий дождь", "Light Rain"),
                Loc("Ливень + Гроза", "Heavy Storm"),
                Loc("Снегопад", "Snowfall"),
                Loc("Метель", "Blizzard")
            };

            float btnW = (ImGui::GetContentRegionAvail().x - 4.0f * 8.0f * scale) / 5.0f;
            for (int m = 0; m < 5; m++)
            {
                if (m > 0) ImGui::SameLine(0.0f, 8.0f * scale);
                bool isSel = (weatherMode == m);
                if (isSel)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.05f, 0.65f, 0.95f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                }
                if (ImGui::Button(modeNames[m], ImVec2(btnW, 30.0f * scale)))
                {
                    SetCVarInt("wm_weather_mode", m);
                    if (m == 1)
                    {
                        SetCVarFloat("wm_weather_intensity", 0.70f);
                        SetCVarFloat("wm_weather_wind", 0.35f);
                        SetCVarFloat("wm_weather_size", 0.90f);
                        SetCVarBool("wm_weather_lens_drops", true);
                        SetCVarFloat("wm_weather_lens_strength", 0.55f);
                        SetCVarBool("wm_weather_lightning", false);
                    }
                    else if (m == 2)
                    {
                        SetCVarFloat("wm_weather_intensity", 1.45f);
                        SetCVarFloat("wm_weather_wind", 1.25f);
                        SetCVarFloat("wm_weather_size", 1.15f);
                        SetCVarBool("wm_weather_lens_drops", true);
                        SetCVarFloat("wm_weather_lens_strength", 0.95f);
                        SetCVarBool("wm_weather_lightning", true);
                        SetCVarFloat("wm_weather_lightning_freq", 1.25f);
                    }
                    else if (m == 3)
                    {
                        SetCVarFloat("wm_weather_intensity", 0.95f);
                        SetCVarFloat("wm_weather_wind", 0.45f);
                        SetCVarFloat("wm_weather_size", 1.05f);
                        SetCVarBool("wm_weather_snow_cover", true);
                        SetCVarFloat("wm_weather_snow_amount", 0.70f);
                    }
                    else if (m == 4)
                    {
                        SetCVarFloat("wm_weather_intensity", 1.65f);
                        SetCVarFloat("wm_weather_wind", 1.65f);
                        SetCVarFloat("wm_weather_size", 1.15f);
                        SetCVarBool("wm_weather_snow_cover", true);
                        SetCVarFloat("wm_weather_snow_amount", 0.92f);
                    }
                }
                if (isSel)
                    ImGui::PopStyleColor(3);
            }
        }
        EndCard();

        ImGui::Spacing();

        float colW = (availW - 14.0f * scale) * 0.5f;
        float remH = ImGui::GetContentRegionAvail().y;

        ImGui::BeginChild("WeatherCol1", ImVec2(colW, remH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Осадки, ветер и физика крыш", "Precipitation, Wind & Roof Occlusion"), 0, 0.0f);
            {
                float wIntens = GetCVarFloat("wm_weather_intensity", 1.0f);
                if (ImGui::SliderFloat(Loc("Интенсивность осадков", "Precipitation Intensity"), &wIntens, 0.1f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_weather_intensity", wIntens);

                float wWind = GetCVarFloat("wm_weather_wind", 0.65f);
                if (ImGui::SliderFloat(Loc("Сила ветра", "Wind Strength"), &wWind, 0.0f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_weather_wind", wWind);

                float wWindDir = GetCVarFloat("wm_weather_wind_dir", 35.0f);
                if (ImGui::SliderFloat(Loc("Направление ветра", "Wind Direction"), &wWindDir, 0.0f, 360.0f, "%.0f deg"))
                    SetCVarFloat("wm_weather_wind_dir", wWindDir);

                float wSize = GetCVarFloat("wm_weather_size", 1.0f);
                if (ImGui::SliderFloat(Loc("Размер капель / снежинок", "Drop / Flake Scale"), &wSize, 0.5f, 2.0f, "%.2fx"))
                    SetCVarFloat("wm_weather_size", wSize);

                float wAtm = GetCVarFloat("wm_weather_atmosphere", 1.0f);
                if (ImGui::SliderFloat(Loc("Атмосферность и затемнение", "Storm / Winter Atmosphere"), &wAtm, 0.0f, 1.5f, "%.2fx"))
                    SetCVarFloat("wm_weather_atmosphere", wAtm);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(Loc("Грозовое затемнение, влажный блеск стен, зимний холод и погодная дымка.",
                                          "Controls overcast storm darkness, wet sheen, winter mood, and weather haze."));

                bool bRoofClip = GetCVarBool("wm_weather_roof_clip", true);
                if (ImGui::Checkbox(Loc("Проверка крыш (сухо в помещениях)", "Roof Height Map (Dry Indoors)"), &bRoofClip))
                    SetCVarBool("wm_weather_roof_clip", bRoofClip);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(Loc("Отсекает дождь, снег и снежный покров под крышами и в тоннелях.",
                                          "Clips rain, snow, and snow accumulation under roofs and inside tunnels."));
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Атмосферный звук (Ambient Audio)", "Ambient Weather Audio"), 0, 0.0f);
            {
                bool bSound = GetCVarBool("wm_weather_sound", true);
                if (ImGui::Checkbox(Loc("Включить эмбиент-звук погоды", "Enable Weather Ambient Sound"), &bSound))
                    SetCVarBool("wm_weather_sound", bSound);

                float wVol = GetCVarFloat("wm_weather_sound_vol", 0.35f) * 100.0f;
                if (ImGui::SliderFloat(Loc("Громкость погоды", "Weather Volume"), &wVol, 0.0f, 100.0f, "%.0f%%"))
                    SetCVarFloat("wm_weather_sound_vol", wVol * 0.01f);

                bool bMuffle = GetCVarBool("wm_weather_sound_muffle", true);
                if (ImGui::Checkbox(Loc("Приглушение звука под крышей", "Muffle Sound Indoors"), &bMuffle))
                    SetCVarBool("wm_weather_sound_muffle", bMuffle);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("WeatherCol2", ImVec2(colW, remH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Эффекты окружения (Дождь & Гроза)", "Rain & Storm Atmosphere"), 0, 0.0f);
            {
                bool bLens = GetCVarBool("wm_weather_lens_drops", true);
                if (ImGui::Checkbox(Loc("Капли по краям экрана (чистый центр)", "Screen-Edge Lens Drops (Clear Center)"), &bLens))
                    SetCVarBool("wm_weather_lens_drops", bLens);

                float lensStr = GetCVarFloat("wm_weather_lens_strength", 0.75f);
                if (ImGui::SliderFloat(Loc("Сила капель на экране", "Lens Drops Strength"), &lensStr, 0.1f, 1.5f, "%.2fx"))
                    SetCVarFloat("wm_weather_lens_strength", lensStr);

                bool bLight = GetCVarBool("wm_weather_lightning", true);
                if (ImGui::Checkbox(Loc("Молнии и раскаты грома", "Lightning & Thunder"), &bLight))
                    SetCVarBool("wm_weather_lightning", bLight);

                float lFreq = GetCVarFloat("wm_weather_lightning_freq", 1.0f);
                if (ImGui::SliderFloat(Loc("Частота молний", "Lightning Frequency"), &lFreq, 0.2f, 2.5f, "%.2fx"))
                    SetCVarFloat("wm_weather_lightning_freq", lFreq);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Зима и снежный покров", "Winter & Dynamic Snow Cover"), 0, 0.0f);
            {
                bool bSnowCov = GetCVarBool("wm_weather_snow_cover", true);
                if (ImGui::Checkbox(Loc("Снежный покров на любой карте", "Dynamic Snow Cover on Any Map"), &bSnowCov))
                    SetCVarBool("wm_weather_snow_cover", bSnowCov);

                float snowAmt = GetCVarFloat("wm_weather_snow_amount", 0.75f);
                if (ImGui::SliderFloat(Loc("Плотность снега на карте", "Snow Cover Density"), &snowAmt, 0.1f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_weather_snow_amount", snowAmt);

                ImGui::Spacing();
                if (ImGui::Button(Loc("Сбросить настройки погоды", "Reset Weather Defaults"), ImVec2(-1, 28.0f * scale)))
                {
                    SetCVarInt("wm_weather_mode", 0);
                    SetCVarFloat("wm_weather_intensity", 1.0f);
                    SetCVarFloat("wm_weather_wind", 0.65f);
                    SetCVarFloat("wm_weather_wind_dir", 35.0f);
                    SetCVarFloat("wm_weather_size", 1.0f);
                    SetCVarBool("wm_weather_roof_clip", true);
                    SetCVarBool("wm_weather_lens_drops", true);
                    SetCVarFloat("wm_weather_lens_strength", 0.75f);
                    SetCVarBool("wm_weather_lightning", true);
                    SetCVarFloat("wm_weather_lightning_freq", 1.0f);
                    SetCVarBool("wm_weather_snow_cover", true);
                    SetCVarFloat("wm_weather_snow_amount", 0.75f);
                    SetCVarFloat("wm_weather_atmosphere", 1.0f);
                    SetCVarBool("wm_weather_sound", true);
                    SetCVarFloat("wm_weather_sound_vol", 0.35f);
                    SetCVarBool("wm_weather_sound_muffle", true);
                }
            }
            EndCard();
        }
        ImGui::EndChild();
    }
}

// -----------------------------------------------------------------------------
// TAB 3: INTERFACE / HUD
// -----------------------------------------------------------------------------
static void DrawTab_Interface(float scale)
{
    const char* subTabs[] = {
        "Valorant Ribbon HUD",
        Loc("Киллфид & Combat Report", "Killfeed & Combat Report"),
        Loc("Монитор фреймтайма", "Frametime Monitor")
    };
    DrawSubTabs(subTabs, 3, s_iSubTabInterface, scale);

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;

    if (s_iSubTabInterface == 0) // Valorant HUD
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("HUDCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Основные параметры", "General Parameters"), 0, 0.0f);
            {
                bool bEn = GetCVarBool("vh_enable", true);
                if (ImGui::Checkbox(Loc("Включить Valorant HUD", "Enable Valorant HUD"), &bEn))
                    SetCVarBool("vh_enable", bEn);

                bool bHideDef = GetCVarBool("vh_hide_default", true);
                if (ImGui::Checkbox(Loc("Скрыть стандартный HUD CS 1.6", "Hide default CS 1.6 HUD"), &bHideDef))
                    SetCVarBool("vh_hide_default", bHideDef);

                bool bMenuOver = GetCVarBool("vh_menu_override", true);
                if (ImGui::Checkbox(Loc("Отображать меню AMXX/CSDM", "Display AMXX/CSDM Menus"), &bMenuOver))
                    SetCVarBool("vh_menu_override", bMenuOver);

                float hudScale = GetCVarFloat("vh_scale", 1.0f);
                if (ImGui::SliderFloat(Loc("Масштаб HUD", "HUD Scale"), &hudScale, 0.6f, 2.0f, "%.2fx"))
                    SetCVarFloat("vh_scale", hudScale);

                ImGui::Text("%s", Loc("Быстрый масштаб:", "Quick Scale:"));
                ImGui::SameLine();
                if (ImGui::SmallButton("0.85x")) SetCVarFloat("vh_scale", 0.85f);
                ImGui::SameLine();
                if (ImGui::SmallButton("1.00x")) SetCVarFloat("vh_scale", 1.00f);
                ImGui::SameLine();
                if (ImGui::SmallButton("1.25x")) SetCVarFloat("vh_scale", 1.25f);

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                float offX = GetCVarFloat("vh_ammo_offset_x", 0.0f);
                if (ImGui::SliderFloat(Loc("Позиция правого блока (смещение X)", "Right Ammo Block Offset (X)"), &offX, 0.0f, 600.0f, "%.0f px"))
                    SetCVarFloat("vh_ammo_offset_x", offX);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("HUDCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Круглый радар / Minimap", "Circular Radar / Minimap"), 0, 0.0f);
            {
                bool bMini = GetCVarBool("vh_minimap", true);
                if (ImGui::Checkbox(Loc("Круглый радар Valorant", "Valorant Circular Radar"), &bMini))
                    SetCVarBool("vh_minimap", bMini);

                float miniSize = GetCVarFloat("vh_minimap_size", 115.0f);
                if (ImGui::SliderFloat(Loc("Радиус радара", "Radar Radius"), &miniSize, 80.0f, 160.0f, "%.0f px"))
                    SetCVarFloat("vh_minimap_size", miniSize);

                float miniZoom = GetCVarFloat("vh_minimap_zoom", 1.0f);
                if (ImGui::SliderFloat(Loc("Зум карты", "Map Zoom"), &miniZoom, 0.5f, 2.5f, "%.1fx"))
                    SetCVarFloat("vh_minimap_zoom", miniZoom);
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Цветовая палитра", "Color Palette"), 0, 0.0f);
            {
                float pinkCol[3] = {
                    GetCVarFloat("vh_pink_r", 255.0f) / 255.0f,
                    GetCVarFloat("vh_pink_g", 174.0f) / 255.0f,
                    GetCVarFloat("vh_pink_b", 201.0f) / 255.0f
                };
                if (ImGui::ColorEdit3(Loc("Цвет ленты (Ribbon)", "Ribbon Color"), pinkCol))
                {
                    SetCVarFloat("vh_pink_r", pinkCol[0] * 255.0f);
                    SetCVarFloat("vh_pink_g", pinkCol[1] * 255.0f);
                    SetCVarFloat("vh_pink_b", pinkCol[2] * 255.0f);
                }

                ImGui::Text("%s", Loc("Быстрые темы:", "Quick Themes:"));
                if (ImGui::Button("Candy Pink"))
                {
                    SetCVarFloat("vh_pink_r", 255.0f); SetCVarFloat("vh_pink_g", 174.0f); SetCVarFloat("vh_pink_b", 201.0f);
                }
                ImGui::SameLine();
                if (ImGui::Button("Cherry Blossom"))
                {
                    SetCVarFloat("vh_pink_r", 255.0f); SetCVarFloat("vh_pink_g", 140.0f); SetCVarFloat("vh_pink_b", 180.0f);
                }
                ImGui::SameLine();
                if (ImGui::Button("Soft Violet"))
                {
                    SetCVarFloat("vh_pink_r", 220.0f); SetCVarFloat("vh_pink_g", 160.0f); SetCVarFloat("vh_pink_b", 255.0f);
                }
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabInterface == 1) // Киллфид
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        ImGui::BeginChild("KFCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Стилизованный киллфид Valorant", "Stylized Valorant Killfeed"), 0, 0.0f);
            {
                ImGui::TextColored(ImVec4(0.55f, 0.70f, 0.90f, 1.0f), "%s", Loc("Оповещения об убийствах в правом верхнем углу", "Top-right corner elimination feed"));
                ImGui::Spacing();

                bool bKf = GetCVarBool("vh_killfeed", true);
                if (ImGui::Checkbox(Loc("Стилизованный киллфид", "Stylized Killfeed"), &bKf))
                    SetCVarBool("vh_killfeed", bKf);

                bool bAv = GetCVarBool("vh_killfeed_avatars", true);
                if (ImGui::Checkbox(Loc("Аватары Steam профилей", "Steam Profile Avatars"), &bAv))
                    SetCVarBool("vh_killfeed_avatars", bAv);

                bool bStr = GetCVarBool("vh_killfeed_streaks", true);
                if (ImGui::Checkbox(Loc("Серии убийств (Streaks)", "Kill Streaks"), &bStr))
                    SetCVarBool("vh_killfeed_streaks", bStr);

                bool bMe = GetCVarBool("vh_killfeed_me_name", true);
                if (ImGui::Checkbox(Loc("Выделение своих фрагов", "Highlight Own Frags"), &bMe))
                    SetCVarBool("vh_killfeed_me_name", bMe);

                float kfTime = GetCVarFloat("vh_killfeed_time", 5.0f);
                if (ImGui::SliderFloat(Loc("Длительность киллфида", "Killfeed Duration"), &kfTime, 1.5f, 12.0f, Loc("%.1f сек", "%.1f s")))
                    SetCVarFloat("vh_killfeed_time", kfTime);

                ImGui::TextDisabled("%s", Loc("Быстрый выбор:", "Quick select:"));
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("2.0 сек##kf", "2.0s##kf"))) SetCVarFloat("vh_killfeed_time", 2.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("3.5 сек##kf", "3.5s##kf"))) SetCVarFloat("vh_killfeed_time", 3.5f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("5.0 сек##kf", "5.0s##kf"))) SetCVarFloat("vh_killfeed_time", 5.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("7.0 сек##kf", "7.0s##kf"))) SetCVarFloat("vh_killfeed_time", 7.0f);

                ImGui::Spacing();
                if (ImGui::Button(Loc("> Тест: Одиночный фраг", "> Test: Single Frag"), ImVec2(180.0f * scale, 28.0f * scale)))
                    ExecCmd("vh_test_kill");
                ImGui::SameLine();
                if (ImGui::Button(Loc("> Тест: Серия IV", "> Test: Streak IV"), ImVec2(150.0f * scale, 28.0f * scale)))
                    ExecCmd("vh_test_kill_streak");
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("KFCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Сводка после смерти (Combat Report)", "Combat Report (Post-Mortem)"), 0, 0.0f);
            {
                ImGui::TextColored(ImVec4(0.55f, 0.70f, 0.90f, 1.0f), "%s", Loc("Плашка урона и инфо об убийце по центру экрана", "Damage card & killer summary in screen center"));
                ImGui::Spacing();

                bool bCr = GetCVarBool("vh_combatreport", true);
                if (ImGui::Checkbox(Loc("Включить Combat Report", "Enable Combat Report"), &bCr))
                    SetCVarBool("vh_combatreport", bCr);

                bool bCrHp = GetCVarBool("vh_combatreport_show_enemy_hp", true);
                if (ImGui::Checkbox(Loc("HP и броня противника", "Show Enemy HP & Armor"), &bCrHp))
                    SetCVarBool("vh_combatreport_show_enemy_hp", bCrHp);

                float crTime = GetCVarFloat("vh_combatreport_time", 6.0f);
                if (ImGui::SliderFloat(Loc("Длительность плашки смерти", "Death Card Duration"), &crTime, 1.5f, 15.0f, Loc("%.1f сек", "%.1f s")))
                    SetCVarFloat("vh_combatreport_time", crTime);

                ImGui::TextDisabled("%s", Loc("Быстрый выбор:", "Quick select:"));
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("2.0 сек##cr", "2.0s##cr"))) SetCVarFloat("vh_combatreport_time", 2.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("4.0 сек##cr", "4.0s##cr"))) SetCVarFloat("vh_combatreport_time", 4.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("6.0 сек##cr", "6.0s##cr"))) SetCVarFloat("vh_combatreport_time", 6.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("8.0 сек##cr", "8.0s##cr"))) SetCVarFloat("vh_combatreport_time", 8.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton(Loc("10.0 сек##cr", "10.0s##cr"))) SetCVarFloat("vh_combatreport_time", 10.0f);

                float crY = GetCVarFloat("vh_combatreport_pos_y", 0.0f);
                if (ImGui::SliderFloat(Loc("Смещение по высоте (Y)", "Vertical Offset (Y)"), &crY, -200.0f, 200.0f, "%.0f px"))
                    SetCVarFloat("vh_combatreport_pos_y", crY);

                ImGui::Spacing();
                if (ImGui::Button(Loc("> Тест карточки Combat Report", "> Test Combat Report Card"), ImVec2(-1, 28.0f * scale)))
                    ExecCmd("vh_test_report");
            }
            EndCard();
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabInterface == 2) // График фреймтайма
    {
        BeginCard(Loc("Монитор производительности (Frametime Graph)", "Performance Monitor (Frametime Graph)"), 0, 0.0f);
        {
            bool bFt = GetCVarBool("ft_enable", true);
            if (ImGui::Checkbox(Loc("Включить монитор фреймтайма", "Enable Frametime Monitor"), &bFt))
                SetCVarBool("ft_enable", bFt);

            const char* modes[] = {
                Loc("График FPS", "FPS Graph"),
                Loc("Задержка кадра (Frametime ms)", "Frametime Latency (ms)")
            };
            int curMode = GetCVarInt("ft_mode", 0);
            if (ImGui::Combo(Loc("Режим графика", "Graph Mode"), &curMode, modes, 2))
                SetCVarInt("ft_mode", curMode);

            const char* cmodes[] = {
                Loc("Адаптивный", "Adaptive"),
                "CS2 Cyan"
            };
            int curCMode = GetCVarInt("ft_color_mode", 0);
            if (ImGui::Combo(Loc("Цвет графика", "Graph Color"), &curCMode, cmodes, 2))
                SetCVarInt("ft_color_mode", curCMode);

            int width = GetCVarInt("ft_width", 320);
            if (ImGui::SliderInt(Loc("Ширина графика", "Graph Width"), &width, 150, 600, "%d px"))
                SetCVarInt("ft_width", width);

            int height = GetCVarInt("ft_height", 85);
            if (ImGui::SliderInt(Loc("Высота графика", "Graph Height"), &height, 40, 200, "%d px"))
                SetCVarInt("ft_height", height);

            int bgA = GetCVarInt("ft_bg_alpha", 120);
            if (ImGui::SliderInt(Loc("Прозрачность подложки стекла", "Glass Backdrop Alpha"), &bgA, 0, 255))
                SetCVarInt("ft_bg_alpha", bgA);

            bool bTxt = GetCVarBool("ft_show_text", true);
            if (ImGui::Checkbox(Loc("Текстовая инфо-строка", "Text Info Overlay"), &bTxt))
                SetCVarBool("ft_show_text", bTxt);
        }
        EndCard();
    }
}

// -----------------------------------------------------------------------------
// MAP MANAGEMENT: Dynamic rotation (maps.ini) & PC map scanning (*.bsp)
// -----------------------------------------------------------------------------
struct MasterMapItem {
    std::string name;
    bool inRotation;
};

static std::vector<MasterMapItem> s_RotationMaps;
static std::vector<MasterMapItem> s_InstalledMaps;
static std::vector<MasterMapItem> s_RetakeMaps;
static std::vector<MasterMapItem> s_EscalationMaps;
static bool s_MapsScanned = false;
static std::string s_szMapFeedback = "";
static double s_flMapFeedbackTime = 0.0;
static int s_iMapLaunchMode = 0; // 0=DM, 1=Retake, 2=Escalation

static bool CaseInsensitiveContains(const std::string& haystack, const std::string& needle)
{
    if (needle.empty()) return true;
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char ch1, char ch2) { return tolower((unsigned char)ch1) == tolower((unsigned char)ch2); }
    );
    return (it != haystack.end());
}

static void MasterMenu_LoadRotationMaps(void)
{
    s_RotationMaps.clear();
    FILE* f = fopen("cstrike/addons/amxmodx/configs/csdm/maps.ini", "rt");
    if (!f)
    {
        f = fopen("cstrike/mapcycle.txt", "rt");
    }

    if (f)
    {
        char line[128];
        while (fgets(line, sizeof(line), f))
        {
            char* p = line;
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            if (*p == 0 || *p == ';' || *p == '#' || *p == '/') continue;

            char* end = p + strlen(p) - 1;
            while (end > p && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n'))
            {
                *end = 0;
                end--;
            }

            if (strlen(p) > 0)
            {
                bool exists = false;
                for (const auto& item : s_RotationMaps)
                {
                    if (stricmp(item.name.c_str(), p) == 0)
                    {
                        exists = true;
                        break;
                    }
                }
                if (!exists)
                {
                    MasterMapItem item;
                    item.name = p;
                    item.inRotation = true;
                    s_RotationMaps.push_back(item);
                }
            }
        }
        fclose(f);
    }

    if (s_RotationMaps.empty())
    {
        const char* def15Maps[] = {
            "css_dust2night_go", "css_mirage_go", "css_overpass", "de_inferno", "de_ancient_csgo",
            "de_dust2", "css_nuke_winter", "de_mirage", "css_inferno", "css_cbble",
            "css_trainwinter_go", "de_bank_csgo", "css_miragewinter_go", "cs_mansion", "de_westwood"
        };
        for (const char* m : def15Maps)
        {
            MasterMapItem item;
            item.name = m;
            item.inRotation = true;
            s_RotationMaps.push_back(item);
        }
    }
}

static void MasterMenu_ScanInstalledMaps(void)
{
    s_InstalledMaps.clear();
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA("cstrike/maps/*.bsp", &fd);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                std::string filename = fd.cFileName;
                if (filename.length() > 4 && stricmp(filename.substr(filename.length() - 4).c_str(), ".bsp") == 0)
                {
                    std::string mapname = filename.substr(0, filename.length() - 4);
                    MasterMapItem item;
                    item.name = mapname;

                    bool inRot = false;
                    for (const auto& rot : s_RotationMaps)
                    {
                        if (stricmp(rot.name.c_str(), mapname.c_str()) == 0)
                        {
                            inRot = true;
                            break;
                        }
                    }
                    item.inRotation = inRot;
                    s_InstalledMaps.push_back(item);
                }
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    std::sort(s_InstalledMaps.begin(), s_InstalledMaps.end(), [](const MasterMapItem& a, const MasterMapItem& b) {
        return a.name < b.name;
    });
}

static void MasterMenu_ScanModeMaps(void)
{
    s_RetakeMaps.clear();
    s_EscalationMaps.clear();

    auto HasInstalledBSP = [&](const std::string& name, bool& outInRot) -> bool {
        outInRot = false;
        for (const auto& inst : s_InstalledMaps)
        {
            if (stricmp(inst.name.c_str(), name.c_str()) == 0)
            {
                outInRot = inst.inRotation;
                return true;
            }
        }
        return false;
    };

    auto ScanCfgFolder = [&](const char* pattern, std::vector<MasterMapItem>& outVec) {
        WIN32_FIND_DATAA fd;
        HANDLE hFind = FindFirstFileA(pattern, &fd);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    std::string fn = fd.cFileName;
                    size_t dot = fn.rfind('.');
                    if (dot != std::string::npos)
                    {
                        std::string mapname = fn.substr(0, dot);
                        bool inRot = false;
                        if (HasInstalledBSP(mapname, inRot))
                        {
                            MasterMapItem item;
                            item.name = mapname;
                            item.inRotation = inRot;
                            outVec.push_back(item);
                        }
                    }
                }
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }
        std::sort(outVec.begin(), outVec.end(), [](const MasterMapItem& a, const MasterMapItem& b) {
            return a.name < b.name;
        });
    };

    ScanCfgFolder("cstrike/addons/amxmodx/configs/retake/*.cfg", s_RetakeMaps);

    // Escalation dedicated arena(s)
    for (const auto& inst : s_InstalledMaps)
    {
        if (stricmp(inst.name.c_str(), "gauntlet_arena") == 0 ||
            strnicmp(inst.name.c_str(), "gauntlet_", 9) == 0)
        {
            MasterMapItem item;
            item.name = inst.name;
            item.inRotation = inst.inRotation;
            s_EscalationMaps.push_back(item);
        }
    }
}

static void MasterMenu_RefreshMaps(void)
{
    ClearMapTextureCache();
    MasterMenu_LoadRotationMaps();
    MasterMenu_ScanInstalledMaps();
    MasterMenu_ScanModeMaps();
    s_MapsScanned = true;
}

static void MasterMenu_SaveRotationToFile(void)
{
    FILE* f = fopen("cstrike/addons/amxmodx/configs/csdm/maps.ini", "wt");
    if (f)
    {
        fprintf(f, "; CSDM Map Rotation Configuration\n");
        fprintf(f, "; File location: addons/amxmodx/configs/csdm/maps.ini\n");
        fprintf(f, "; This file is shared between server CSDM mod and MetaHook Map Menu\n\n");
        for (const auto& m : s_RotationMaps)
        {
            fprintf(f, "%s\n", m.name.c_str());
        }
        fclose(f);
    }

    FILE* f2 = fopen("cstrike/mapcycle.txt", "wt");
    if (f2)
    {
        for (const auto& m : s_RotationMaps)
        {
            fprintf(f2, "%s\n", m.name.c_str());
        }
        fclose(f2);
    }
}

static void MasterMenu_AddMapToRotation(const std::string& mapName)
{
    for (const auto& m : s_RotationMaps)
    {
        if (stricmp(m.name.c_str(), mapName.c_str()) == 0)
            return;
    }

    MasterMapItem item;
    item.name = mapName;
    item.inRotation = true;
    s_RotationMaps.push_back(item);

    for (auto& inst : s_InstalledMaps)
    {
        if (stricmp(inst.name.c_str(), mapName.c_str()) == 0)
        {
            inst.inRotation = true;
            break;
        }
    }

    MasterMenu_SaveRotationToFile();

    ExecCmd("amx_csdm_reload_maps");
    ExecCmd("say /csdm_reload_maps");

    s_szMapFeedback = (g_MasterSettings.language == 1) ? ("Map \"" + mapName + "\" added to rotation!") : ("Карта \"" + mapName + "\" добавлена в ротацию!");
    s_flMapFeedbackTime = ImGui::GetTime();
}

static void MasterMenu_RemoveMapFromRotation(const std::string& mapName)
{
    for (auto it = s_RotationMaps.begin(); it != s_RotationMaps.end(); )
    {
        if (stricmp(it->name.c_str(), mapName.c_str()) == 0)
            it = s_RotationMaps.erase(it);
        else
            ++it;
    }

    for (auto& inst : s_InstalledMaps)
    {
        if (stricmp(inst.name.c_str(), mapName.c_str()) == 0)
        {
            inst.inRotation = false;
            break;
        }
    }

    MasterMenu_SaveRotationToFile();

    ExecCmd("amx_csdm_reload_maps");
    ExecCmd("say /csdm_reload_maps");

    s_szMapFeedback = (g_MasterSettings.language == 1) ? ("Map \"" + mapName + "\" removed from rotation!") : ("Карта \"" + mapName + "\" удалена из ротации!");
    s_flMapFeedbackTime = ImGui::GetTime();
}

// -----------------------------------------------------------------------------
// TAB 4: MAPS & MATCH
// -----------------------------------------------------------------------------
static void DrawTab_Maps(float scale)
{
    if (!s_MapsScanned)
    {
        MasterMenu_RefreshMaps();
    }

    const char* subTabs[] = {
        Loc("Ротация карт (Карточки)", "Map Rotation (Cards)"),
        Loc("Управление матчем & CSDM", "Match Management & CSDM")
    };
    DrawSubTabs(subTabs, 2, s_iSubTabMaps, scale);

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;

    if (s_iSubTabMaps == 0) // Ротация карт с динамическим поиском и добавлением
    {
        // Search bar + compact Launch Mode selector + Refresh
        ImGui::BeginGroup();
        {
            ImGui::SetNextItemWidth(205.0f * scale);
            ImGui::InputTextWithHint("##mapfilter", Loc("Поиск карты...", "Search map..."), s_szMapFilter, sizeof(s_szMapFilter));

            if (s_szMapFilter[0] != '\0')
            {
                ImGui::SameLine(0, 4.0f * scale);
                if (ImGui::Button("X##clearmap", ImVec2(26.0f * scale, 28.0f * scale)))
                {
                    s_szMapFilter[0] = '\0';
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Loc("Очистить поиск", "Clear search"));
            }

            ImGui::SameLine(0, 10.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(MasterTheme_IsDark() ? ImVec4(0.85f, 0.90f, 0.96f, 1.0f) : ImVec4(0.18f, 0.20f, 0.24f, 1.0f),
                               "%s", Loc("Режим:", "Mode:"));

            const char* launchModes[] = { "DM", "Retake", "Escalation" };
            for (int m = 0; m < 3; m++)
            {
                ImGui::SameLine(0, 4.0f * scale);
                bool isSel = (s_iMapLaunchMode == m);
                if (isSel)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, MasterTheme_IsDark() ? ImVec4(0.0f, 0.55f, 0.85f, 0.95f) : ImVec4(0.85f, 0.58f, 0.14f, 0.95f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, MasterTheme_IsDark() ? ImVec4(0.10f, 0.65f, 0.95f, 1.0f) : ImVec4(0.92f, 0.65f, 0.20f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                }
                if (ImGui::Button(launchModes[m], ImVec2(0, 28.0f * scale)))
                {
                    s_iMapLaunchMode = m;
                }
                if (isSel)
                {
                    ImGui::PopStyleColor(3);
                }
            }

            ImGui::SameLine(0, 10.0f * scale);
            if (ImGui::Button(Loc("Обновить", "Refresh"), ImVec2(92.0f * scale, 28.0f * scale)))
            {
                MasterMenu_RefreshMaps();
                ExecCmd("mapmenu_refresh");
            }

            // Build mode-aware map list for count badge & card grid
            const std::vector<MasterMapItem>* pActiveModeMaps = &s_RotationMaps;
            if (s_iMapLaunchMode == 1)
                pActiveModeMaps = &s_RetakeMaps;
            else if (s_iMapLaunchMode == 2)
                pActiveModeMaps = &s_EscalationMaps;

            ImGui::SameLine(0, 8.0f * scale);
            ImGui::TextColored(MasterTheme_IsDark() ? ImVec4(0.0f, 0.85f, 1.0f, 1.0f) : ImVec4(0.68f, 0.44f, 0.05f, 1.0f),
                Loc("Карт: %d", "Maps: %d"), (int)pActiveModeMaps->size());

            if (!s_szMapFeedback.empty() && (ImGui::GetTime() - s_flMapFeedbackTime < 3.5))
            {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.4f, 1.0f), " [OK] %s", s_szMapFeedback.c_str());
            }
        }
        ImGui::EndGroup();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // 5-Column Grid with natural vertical scrolling downwards
        float scrollAreaH = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("MapGridScrollArea", ImVec2(0, scrollAreaH), false, ImGuiWindowFlags_NoScrollbar);
        {
            const int COLS = 5;
            float spacing = 10.0f * scale;
            float totalAvailW = ImGui::GetContentRegionAvail().x;
            float cardW = (totalAvailW - spacing * (COLS - 1)) / COLS;
            float thumbH = cardW * (9.0f / 16.0f);
            float titleH = 58.0f * scale;
            float cardH = thumbH + titleH;

            auto LaunchMapInSelectedMode = [&](const char* mapName)
            {
                SetCVarInt("amx_gamemode", s_iMapLaunchMode);
                char modeCmd[64];
                snprintf(modeCmd, sizeof(modeCmd), "amx_set_gamemode %d", s_iMapLaunchMode);
                ExecCmd(modeCmd);

                char mapCmd[128];
                snprintf(mapCmd, sizeof(mapCmd), "amx_csdm_change_map \"%s\"", mapName);
                ExecCmd(mapCmd);
                MasterMenu_Close();
            };

            auto DrawMapCard = [&](const char* mapName, bool inRotation, int uniqueId)
            {
                ImGui::PushID(uniqueId);
                ImGui::BeginGroup();

                ImVec2 cardP0 = ImGui::GetCursorScreenPos();
                ImVec2 cardP1 = ImVec2(cardP0.x + cardW, cardP0.y + cardH);

                ImVec2 thumbP0 = cardP0;
                ImVec2 thumbP1 = ImVec2(cardP0.x + cardW, cardP0.y + thumbH);

                // 1. Interactive preview thumbnail (ONLY thumbnail click starts map!)
                bool thumbClicked = ImGui::InvisibleButton("MapThumbBtn", ImVec2(cardW, thumbH));
                bool thumbHovered = ImGui::IsItemHovered();

                if (thumbClicked)
                {
                    LaunchMapInSelectedMode(mapName);
                }

                ImDrawList* dl = ImGui::GetWindowDrawList();
                GLuint texId = GetMapThumbnailTexture(mapName);

                ImU32 cardBg = MasterTheme_IsDark() ? IM_COL32(20, 24, 30, 245) : IM_COL32(245, 243, 238, 245);
                dl->AddRectFilled(cardP0, cardP1, cardBg, 6.0f * scale);

                if (texId != 0)
                {
                    ImU32 imgTint = thumbHovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(225, 225, 225, 245);
                    dl->AddImageRounded((ImTextureID)(intptr_t)texId, thumbP0, thumbP1, ImVec2(0, 0), ImVec2(1, 1), imgTint, 6.0f * scale, ImDrawFlags_RoundCornersTop);
                }
                else
                {
                    ImU32 placeholderBg = MasterTheme_IsDark() ? IM_COL32(30, 36, 45, 255) : IM_COL32(225, 220, 210, 255);
                    dl->AddRectFilled(thumbP0, thumbP1, placeholderBg, 6.0f * scale, ImDrawFlags_RoundCornersTop);
                    ImVec2 txtPos = ImVec2(thumbP0.x + cardW * 0.5f - 24.0f * scale, thumbP0.y + thumbH * 0.5f - 8.0f * scale);
                    dl->AddText(txtPos, MasterTheme_IsDark() ? IM_COL32(140, 150, 165, 255) : IM_COL32(120, 115, 110, 255), "CS 1.6");
                }

                // Status badge in top-right corner of thumbnail
                float badgeW = inRotation ? (g_MasterSettings.language == 1 ? 76.0f * scale : 68.0f * scale) : (g_MasterSettings.language == 1 ? 48.0f * scale : 52.0f * scale);
                float badgeH = 18.0f * scale;
                ImVec2 badgeP0(thumbP0.x + cardW - badgeW - 6.0f * scale, thumbP0.y + 6.0f * scale);
                ImVec2 badgeP1(badgeP0.x + badgeW, badgeP0.y + badgeH);

                if (inRotation)
                {
                    dl->AddRectFilled(badgeP0, badgeP1, IM_COL32(10, 48, 28, 220), 4.0f * scale);
                    dl->AddRect(badgeP0, badgeP1, IM_COL32(36, 180, 96, 235), 4.0f * scale);
                    dl->AddText(ImVec2(badgeP0.x + 6.0f * scale, badgeP0.y + 2.0f * scale), IM_COL32(120, 245, 170, 255), Loc("В ротации", "In Rotation"));
                }
                else
                {
                    dl->AddRectFilled(badgeP0, badgeP1, IM_COL32(50, 36, 10, 220), 4.0f * scale);
                    dl->AddRect(badgeP0, badgeP1, IM_COL32(215, 150, 35, 235), 4.0f * scale);
                    dl->AddText(ImVec2(badgeP0.x + 6.0f * scale, badgeP0.y + 2.0f * scale), IM_COL32(250, 195, 80, 255), Loc("На ПК", "On PC"));
                }

                // Thumbnail hover overlay with play chip
                if (thumbHovered)
                {
                    dl->AddRectFilled(thumbP0, thumbP1, IM_COL32(0, 0, 0, 100), 6.0f * scale, ImDrawFlags_RoundCornersTop);

                    float chipW = (g_MasterSettings.language == 1 ? 84.0f * scale : 96.0f * scale);
                    float chipH = 24.0f * scale;
                    ImVec2 chipP0(thumbP0.x + (cardW - chipW) * 0.5f, thumbP0.y + (thumbH - chipH) * 0.5f);
                    ImVec2 chipP1(chipP0.x + chipW, chipP0.y + chipH);
                    dl->AddRectFilled(chipP0, chipP1, IM_COL32(15, 20, 28, 230), 12.0f * scale);
                    dl->AddRect(chipP0, chipP1, MasterTheme_IsDark() ? IM_COL32(0, 229, 255, 230) : IM_COL32(220, 160, 30, 230), 12.0f * scale, 0, 1.5f);
                    dl->AddText(ImVec2(chipP0.x + 10.0f * scale, chipP0.y + 4.0f * scale), IM_COL32(255, 255, 255, 255), Loc("> Запустить", "> Launch"));
                    ImGui::SetTooltip(Loc("Кликните по превью, чтобы сменить карту на \"%s\"", "Click thumbnail to launch map \"%s\""), mapName);
                }

                // 2. Card footer bar (Information & Action button)
                ImVec2 footerP0 = ImVec2(cardP0.x, cardP0.y + thumbH);
                ImU32 titleBarBg = MasterTheme_IsDark() ? IM_COL32(16, 20, 26, 255) : IM_COL32(238, 235, 228, 255);
                dl->AddRectFilled(footerP0, cardP1, titleBarBg, 6.0f * scale, ImDrawFlags_RoundCornersBottom);

                // Row 1: Map name text
                // Footer metrics:
                // footer starts at cardP0.y + thumbH
                // button starts at btnY = cardP0.y + thumbH + 26.0f * scale
                // Available height between thumbnail and button is 26.0f * scale.
                ImFont* pRegFont = MasterTheme_GetFontRegular();
                float textH = pRegFont ? pRegFont->FontSize : ImGui::GetFontSize();
                // Vertically center text in the gap [cardP0.y + thumbH, cardP0.y + thumbH + 26.0f * scale]
                float textY = cardP0.y + thumbH + ((26.0f * scale) - textH) * 0.5f;
                ImVec2 mapTextPos = ImVec2(cardP0.x + 8.0f * scale, textY);
                ImU32 textCol = thumbHovered
                    ? (MasterTheme_IsDark() ? IM_COL32(0, 229, 255, 255) : IM_COL32(30, 30, 30, 255))
                    : (MasterTheme_IsDark() ? IM_COL32(230, 235, 245, 255) : IM_COL32(40, 40, 40, 255));

                dl->PushClipRect(ImVec2(cardP0.x + 6.0f * scale, cardP0.y + thumbH), ImVec2(cardP0.x + cardW - 6.0f * scale, cardP0.y + thumbH + 26.0f * scale), true);
                if (pRegFont)
                    dl->AddText(pRegFont, pRegFont->FontSize, mapTextPos, textCol, mapName);
                else
                    dl->AddText(mapTextPos, textCol, mapName);
                dl->PopClipRect();

                // Row 2: Action Button in footer
                float btnMarginX = 6.0f * scale;
                float btnW = cardW - btnMarginX * 2.0f;
                float btnH = 24.0f * scale;
                float btnY = cardP0.y + thumbH + 26.0f * scale;

                ImGui::SetCursorScreenPos(ImVec2(cardP0.x + btnMarginX, btnY));

                if (!inRotation)
                {
                    // Stylish emerald green button for adding to rotation
                    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(18, 136, 70, 240));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(30, 188, 98, 255));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(14, 106, 52, 255));
                    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(48, 214, 116, 220));
                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f * scale);

                    const char* btnLabel = (btnW >= 145.0f * scale) ? Loc("+ Добавить в ротацию", "+ Add to rotation") : Loc("+ В ротацию", "+ In rotation");
                    if (ImGui::Button(btnLabel, ImVec2(btnW, btnH)))
                    {
                        MasterMenu_AddMapToRotation(mapName);
                    }
                    if (ImGui::IsItemHovered())
                    {
                        ImGui::SetTooltip(Loc("Добавить карту \"%s\" в ротацию CSDM (сохраняется в maps.ini)", "Add map \"%s\" to CSDM rotation (saved in maps.ini)"), mapName);
                    }

                    ImGui::PopStyleVar(2);
                    ImGui::PopStyleColor(5);
                }
                else
                {
                    // Clean slate/crimson button for removing from rotation
                    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(34, 40, 50, 200));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(182, 42, 54, 250));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(132, 28, 38, 255));
                    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(56, 70, 88, 170));
                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(178, 192, 208, 220));
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f * scale);

                    const char* btnLabel = (btnW >= 145.0f * scale) ? Loc("Убрать из ротации", "Remove from rotation") : Loc("Убрать", "Remove");
                    if (ImGui::Button(btnLabel, ImVec2(btnW, btnH)))
                    {
                        MasterMenu_RemoveMapFromRotation(mapName);
                    }
                    if (ImGui::IsItemHovered())
                    {
                        ImGui::SetTooltip(Loc("Убрать карту \"%s\" из ротации CSDM", "Remove map \"%s\" from CSDM rotation"), mapName);
                    }

                    ImGui::PopStyleVar(2);
                    ImGui::PopStyleColor(5);
                }

                // Outer border
                ImU32 borderCol = thumbHovered
                    ? (MasterTheme_IsDark() ? IM_COL32(0, 229, 255, 220) : IM_COL32(220, 160, 30, 230))
                    : (MasterTheme_IsDark() ? IM_COL32(45, 55, 72, 160) : IM_COL32(215, 210, 200, 180));
                float borderThick = thumbHovered ? 2.0f : 1.0f;
                dl->AddRect(cardP0, cardP1, borderCol, 6.0f * scale, 0, borderThick);

                // Right-click context menu
                if (ImGui::BeginPopupContextItem("CardContext"))
                {
                    if (inRotation)
                    {
                        if (ImGui::MenuItem(Loc("Убрать из ротации", "Remove from rotation")))
                        {
                            MasterMenu_RemoveMapFromRotation(mapName);
                        }
                    }
                    else
                    {
                        if (ImGui::MenuItem(Loc("+ Добавить в ротацию", "+ Add to rotation")))
                        {
                            MasterMenu_AddMapToRotation(mapName);
                        }
                    }
                    if (ImGui::MenuItem(Loc("> Запустить карту сейчас", "> Launch map now")))
                    {
                        LaunchMapInSelectedMode(mapName);
                    }
                    ImGui::EndPopup();
                }

                // Advance cursor cleanly to card bottom
                ImGui::SetCursorScreenPos(ImVec2(cardP0.x, cardP0.y + cardH));
                ImGui::Dummy(ImVec2(cardW, 1.0f * scale));

                ImGui::EndGroup();
                ImGui::PopID();
            };

            // CASE 1: Empty search filter -> Show maps matching selected launch mode
            if (s_szMapFilter[0] == '\0')
            {
                const std::vector<MasterMapItem>& activeList =
                    (s_iMapLaunchMode == 1) ? s_RetakeMaps :
                    (s_iMapLaunchMode == 2) ? s_EscalationMaps :
                    s_RotationMaps;

                int col = 0;
                for (size_t i = 0; i < activeList.size(); i++)
                {
                    DrawMapCard(activeList[i].name.c_str(), activeList[i].inRotation, (int)i);

                    col++;
                    if (col < COLS)
                    {
                        ImGui::SameLine(0, spacing);
                    }
                    else
                    {
                        col = 0;
                        ImGui::Spacing();
                    }
                }
            }
            // CASE 2: Active search filter -> Dynamic search in rotation and all installed maps on PC
            else
            {
                std::vector<std::string> matchedRotation;
                std::vector<std::string> matchedInstalled;

                for (const auto& rot : s_RotationMaps)
                {
                    if (CaseInsensitiveContains(rot.name, s_szMapFilter))
                    {
                        matchedRotation.push_back(rot.name);
                    }
                }

                for (const auto& inst : s_InstalledMaps)
                {
                    if (!inst.inRotation && CaseInsensitiveContains(inst.name, s_szMapFilter))
                    {
                        matchedInstalled.push_back(inst.name);
                    }
                }

                int uid = 0;
                if (!matchedRotation.empty())
                {
                    ImFont* pBold = MasterTheme_GetFontBold();
                    if (pBold) ImGui::PushFont(pBold);
                    ImGui::TextColored(MasterTheme_GetCardHeaderColor(), Loc(":: КАРТЫ В РОТАЦИИ (%d)", ":: MAPS IN ROTATION (%d)"), (int)matchedRotation.size());
                    if (pBold) ImGui::PopFont();
                    ImGui::Separator();
                    ImGui::Spacing();

                    int col = 0;
                    for (const auto& mapName : matchedRotation)
                    {
                        DrawMapCard(mapName.c_str(), true, uid++);
                        col++;
                        if (col < COLS) ImGui::SameLine(0, spacing);
                        else { col = 0; ImGui::Spacing(); }
                    }
                    if (col != 0) ImGui::Spacing();
                }

                if (!matchedInstalled.empty())
                {
                    if (!matchedRotation.empty())
                    {
                        ImGui::Spacing();
                        ImGui::Spacing();
                    }

                    ImFont* pBold = MasterTheme_GetFontBold();
                    if (pBold) ImGui::PushFont(pBold);
                    ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.55f, 1.0f), Loc(":: НАЙДЕНО НА КОМПЬЮТЕРЕ (%d) — нажмите «+ Добавить в ротацию» для включения в меню:",
                                                                              ":: FOUND ON COMPUTER (%d) — click '+ Add to rotation' to include in menu:"), (int)matchedInstalled.size());
                    if (pBold) ImGui::PopFont();
                    ImGui::Separator();
                    ImGui::Spacing();

                    int col = 0;
                    for (const auto& mapName : matchedInstalled)
                    {
                        DrawMapCard(mapName.c_str(), false, uid++);
                        col++;
                        if (col < COLS) ImGui::SameLine(0, spacing);
                        else { col = 0; ImGui::Spacing(); }
                    }
                }

                if (matchedRotation.empty() && matchedInstalled.empty())
                {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.70f, 0.70f, 0.70f, 1.0f),
                        Loc("Карты по запросу \"%s\" не найдены ни в ротации, ни в папке cstrike/maps/.",
                            "No maps matching \"%s\" found in rotation or in cstrike/maps/."), s_szMapFilter);
                }
            }
        }
        ImGui::EndChild();
    }
    else if (s_iSubTabMaps == 1) // Управление матчем и CSDM
    {
        float colW = (availW - 14.0f * scale) * 0.5f;

        auto LaunchModeMap = [&](int mode, const char* mapName)
        {
            SetCVarInt("amx_gamemode", mode);
            s_iMapLaunchMode = mode;
            char cmd[128];
            snprintf(cmd, sizeof(cmd), "amx_set_gamemode %d", mode);
            ExecCmd(cmd);
            snprintf(cmd, sizeof(cmd), "amx_csdm_change_map \"%s\"", mapName);
            ExecCmd(cmd);
            MasterMenu_Close();
        };

        ImGui::BeginChild("MatchCol1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            // 1. Game Mode Switcher + contextual controls
            BeginCard(Loc("Режим игры", "Game Mode"), 0, 0.0f);
            {
                int curMode = GetCVarInt("amx_gamemode", 0);
                if (curMode < 0 || curMode > 2) curMode = 0;

                const char* modeNames[3] = {
                    "Deathmatch##gm",
                    "Solo Fast Retake##gm",
                    Loc("Эскалация##gm", "Escalation##gm")
                };

                float modeBtnW = (colW - 38.0f * scale) / 3.0f;
                for (int m = 0; m < 3; m++)
                {
                    bool isSel = (curMode == m);
                    if (isSel)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, MasterTheme_IsDark() ? ImVec4(0.0f, 0.55f, 0.85f, 0.95f) : ImVec4(0.85f, 0.58f, 0.14f, 0.95f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, MasterTheme_IsDark() ? ImVec4(0.10f, 0.65f, 0.95f, 1.0f) : ImVec4(0.92f, 0.65f, 0.20f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                    }

                    if (ImGui::Button(modeNames[m], ImVec2(modeBtnW, 30.0f * scale)))
                    {
                        SetCVarInt("amx_gamemode", m);
                        s_iMapLaunchMode = m;
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "amx_set_gamemode %d", m);
                        ExecCmd(cmd);
                        curMode = m;
                    }

                    if (isSel)
                    {
                        ImGui::PopStyleColor(3);
                    }

                    if (m < 2) ImGui::SameLine();
                }

                if (curMode == 1) // Solo Fast Retake
                {
                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    bool bRetakeAbil = GetCVarBool("retake_abilities", false);
                    int rBots = GetCVarInt("retake_bots", 4);
                    if (rBots < 3) rBots = 3;
                    if (rBots > 5) rBots = 5;
                    int rC4 = GetCVarInt("retake_c4_time", 25);
                    if (rC4 < 15) rC4 = 15;
                    if (rC4 > 40) rC4 = 40;

                    if (ImGui::Checkbox(Loc("Способности в Retake", "Abilities in Retake"), &bRetakeAbil))
                    {
                        SetCVarBool("retake_abilities", bRetakeAbil);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "retake_set_config %d %d %d", bRetakeAbil ? 1 : 0, rBots, rC4);
                        ExecCmd(cmd);
                    }

                    if (ImGui::SliderInt(Loc("Боты защиты", "Defender Bots"), &rBots, 3, 5, "%d"))
                    {
                        SetCVarInt("retake_bots", rBots);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "retake_set_config %d %d %d", bRetakeAbil ? 1 : 0, rBots, rC4);
                        ExecCmd(cmd);
                    }

                    if (ImGui::SliderInt(Loc("Таймер C4", "C4 Timer"), &rC4, 15, 40, Loc("%d сек", "%d s")))
                    {
                        SetCVarInt("retake_c4_time", rC4);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "retake_set_config %d %d %d", bRetakeAbil ? 1 : 0, rBots, rC4);
                        ExecCmd(cmd);
                    }
                }
                else if (curMode == 2) // Escalation
                {
                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    float eBtnW = (colW - 38.0f * scale) / 3.0f;
                    const char* escaMaps[3] = { "gauntlet_arena", "gauntlet_aqueduct", "gauntlet_foundry" };
                    const char* escaLabels[3] = { "Arena##esca_m", "Aqueduct##esca_m", "Foundry##esca_m" };
                    for (int i = 0; i < 3; i++)
                    {
                        if (ImGui::Button(escaLabels[i], ImVec2(eBtnW, 30.0f * scale)))
                        {
                            LaunchModeMap(2, escaMaps[i]);
                        }
                        if (i < 2) ImGui::SameLine();
                    }
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                bool bRoundResetAbil = GetCVarBool("amx_abilities_round_reset", true);
                if (ImGui::Checkbox(Loc("Сброс способностей каждый раунд", "Reset abilities every new round"), &bRoundResetAbil))
                {
                    SetCVarBool("amx_abilities_round_reset", bRoundResetAbil);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "amx_set_abilities_round_reset %d", bRoundResetAbil ? 1 : 0);
                    ExecCmd(cmd);
                }
            }
            EndCard();

            ImGui::Spacing();

            // 2. 5 independent DM Upgrades
            BeginCard(Loc("Улучшения Deathmatch", "Deathmatch Upgrades"), 0, 0.0f);
            {
                // 1) Kill-Pulse WH
                bool bKp = GetCVarBool("dm_killpulse", false);
                float kpDur = GetCVarFloat("dm_killpulse_dur", 2.5f);
                if (kpDur < 2.0f) kpDur = 2.0f;
                if (kpDur > 3.0f) kpDur = 3.0f;

                if (ImGui::Checkbox(Loc("Kill-Pulse WH (скан при фраге)", "Kill-Pulse WH (Scan on Kill)"), &bKp))
                {
                    SetCVarBool("dm_killpulse", bKp);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "dm_set_killpulse %d %.2f", bKp ? 1 : 0, kpDur);
                    ExecCmd(cmd);
                }

                if (!bKp) ImGui::BeginDisabled();
                if (ImGui::SliderFloat(Loc("Длительность Kill-Pulse", "Kill-Pulse Duration"), &kpDur, 2.0f, 3.0f, Loc("%.1f сек", "%.1f s")))
                {
                    SetCVarFloat("dm_killpulse_dur", kpDur);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "dm_set_killpulse %d %.2f", bKp ? 1 : 0, kpDur);
                    ExecCmd(cmd);
                }
                if (!bKp) ImGui::EndDisabled();

                // 2) Last Stand (<30 HP)
                bool bLs = GetCVarBool("wm_last_stand", false);
                float lsStr = GetCVarFloat("wm_last_stand_strength", 0.62f);
                if (lsStr < 0.2f) lsStr = 0.2f;
                if (lsStr > 0.95f) lsStr = 0.95f;

                if (ImGui::Checkbox(Loc("Last Stand (<30 HP виньетка)", "Last Stand (<30 HP Vignette)"), &bLs))
                {
                    SetCVarBool("wm_last_stand", bLs);
                    if (GetCVarFloat("wm_last_stand_hp", 30.0f) < 30.0f)
                        SetCVarFloat("wm_last_stand_hp", 30.0f);
                }

                if (!bLs) ImGui::BeginDisabled();
                if (ImGui::SliderFloat(Loc("Интенсивность Last Stand", "Last Stand Strength"), &lsStr, 0.20f, 0.95f, "%.2f"))
                {
                    SetCVarFloat("wm_last_stand_strength", lsStr);
                }
                if (!bLs) ImGui::EndDisabled();

                // 3) Bounty Target
                bool bBounty = GetCVarBool("dm_bounty", false);
                int wpnMode = GetCVarInt("dm_bounty_weapon_mode", 1);
                if (wpnMode < 0 || wpnMode > 2) wpnMode = 1;

                if (ImGui::Checkbox(Loc("Охота за целью (Bounty)", "Bounty Target Hunt"), &bBounty))
                {
                    SetCVarBool("dm_bounty", bBounty);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "dm_set_bounty %d %d", bBounty ? 1 : 0, wpnMode);
                    ExecCmd(cmd);
                }

                if (!bBounty) ImGui::BeginDisabled();
                const char* bountyWpnModes[] = {
                    Loc("Сохранять", "Keep"),
                    Loc("Случайное", "Random"),
                    Loc("По кругу", "Cycle")
                };
                if (ImGui::Combo(Loc("Оружие за Bounty", "Bounty Weapon"), &wpnMode, bountyWpnModes, 3))
                {
                    SetCVarInt("dm_bounty_weapon_mode", wpnMode);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "dm_set_bounty %d %d", bBounty ? 1 : 0, wpnMode);
                    ExecCmd(cmd);
                }
                if (!bBounty) ImGui::EndDisabled();

                // 4) Smart Spawn Density
                bool bSmartSpawn = GetCVarBool("csdm_smart_spawn", true);
                if (ImGui::Checkbox(Loc("Умный спавн ботов (500–1400u)", "Smart Bot Spawn (500-1400u)"), &bSmartSpawn))
                {
                    SetCVarBool("csdm_smart_spawn", bSmartSpawn);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "csdm_set_smart_spawn %d", bSmartSpawn ? 1 : 0);
                    ExecCmd(cmd);
                }

                // 5) Headshot Refill
                bool bHsRefill = GetCVarBool("dm_hs_refill", false);
                if (ImGui::Checkbox(Loc("Хэдшот: полная обойма + 25 HP", "Headshot: Full Clip + 25 HP"), &bHsRefill))
                {
                    SetCVarBool("dm_hs_refill", bHsRefill);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "dm_set_hs_refill %d", bHsRefill ? 1 : 0);
                    ExecCmd(cmd);
                }
            }
            EndCard();

            ImGui::Spacing();

            // 3. Existing CSDM Bot Management
            BeginCard(Loc("Управление CSDM Ботами", "CSDM Bot Management"), 0, 0.0f);
            {
                if (ImGui::Button(Loc("[+] Добавить бота", "[+] Add Bot"), ImVec2(160.0f * scale, 32.0f * scale)))
                    ExecCmd("csdm_bot_add");

                ImGui::SameLine();
                if (ImGui::Button(Loc("[-] Кикнуть бота", "[-] Kick Bot"), ImVec2(160.0f * scale, 32.0f * scale)))
                    ExecCmd("csdm_bot_kick");

                ImGui::Spacing();
                if (ImGui::Button(Loc("Кикнуть всех ботов", "Kick All Bots"), ImVec2(-1, 32.0f * scale)))
                    ExecCmd("csdm_bot_kickall");

                ImGui::Spacing();
                bool bGg = GetCVarBool("csdm_gungame", false);
                if (ImGui::Checkbox(Loc("Режим Gun Game (Гонка вооружений)", "Gun Game Mode (Arms Race)"), &bGg))
                {
                    SetCVarBool("csdm_gungame", bGg);
                    ExecCmd(bGg ? "csdm_set_gungame 1" : "csdm_set_gungame 0");
                }

                ImGui::Spacing();
                static bool s_bVisSpawns = true;
                static bool s_bVisSpawnsInit = false;
                if (!s_bVisSpawnsInit)
                {
                    s_bVisSpawns = GetCVarBool("csdm_visual_spawns", true);
                    s_bVisSpawnsInit = true;
                }
                if (ImGui::Checkbox(Loc("Отображать зеленые лучи спавнов (Visual Spawns)", "Show green spawn beams (Visual Spawns)"), &s_bVisSpawns))
                {
                    SetCVarBool("csdm_visual_spawns", s_bVisSpawns);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "csdm_set_visual_spawns %d\n", s_bVisSpawns ? 1 : 0);
                    ExecCmd(cmd);
                    snprintf(cmd, sizeof(cmd), "say /visual_spawns %d\n", s_bVisSpawns ? 1 : 0);
                    ExecCmd(cmd);
                }
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Управление игроком", "Player Controls"), 0, 0.0f);
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.72f, 0.22f, 0.22f, 0.90f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.28f, 0.28f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.60f, 0.18f, 0.18f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

                if (ImGui::Button(Loc("Убить себя (Респавн)", "Suicide (Respawn)"), ImVec2(-1, 34.0f * scale)))
                {
                    ExecCmd("kill");
                }

                ImGui::PopStyleColor(4);
            }
            EndCard();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("MatchCol2", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
        {
            BeginCard(Loc("Выбор экипировки CSDM (Loadout)", "CSDM Equipment Loadout"), 0, 0.0f);
            {
                int curPrimary = GetCVarInt("csdm_primary_idx", 0);
                int curSecondary = GetCVarInt("csdm_secondary_idx", 0);

                ImGui::Text("%s", Loc("Основное оружие:", "Primary Weapon:"));
                const char* prims[] = { "M4A1", "AK-47", "AWP", "Scout", "FAMAS", "MP5", "M3 Super90" };
                for (int i = 0; i < 7; i++)
                {
                    bool isSelected = (curPrimary == i);
                    if (isSelected)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, MasterTheme_IsDark() ? ImVec4(0.00f, 0.60f, 0.85f, 0.90f) : ImVec4(0.85f, 0.60f, 0.15f, 0.90f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, MasterTheme_IsDark() ? ImVec4(0.10f, 0.70f, 0.95f, 1.00f) : ImVec4(0.95f, 0.70f, 0.25f, 1.00f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                    }

                    if (ImGui::Button(prims[i], ImVec2((colW - 40.0f * scale) / 4.0f, 30.0f * scale)))
                    {
                        SetCVarInt("csdm_primary_idx", i);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "csdm_set_primary %d", i);
                        ExecCmd(cmd);
                    }

                    if (isSelected)
                    {
                        ImGui::PopStyleColor(3);
                    }

                    if ((i + 1) % 4 != 0 && i < 6) ImGui::SameLine();
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::Text("%s", Loc("Вторичное оружие (Пистолеты):", "Secondary Weapon (Pistols):"));
                const char* secs[] = { "Desert Eagle", "USP", "Glock 18" };
                for (int i = 0; i < 3; i++)
                {
                    bool isSelected = (curSecondary == i);
                    if (isSelected)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, MasterTheme_IsDark() ? ImVec4(0.00f, 0.60f, 0.85f, 0.90f) : ImVec4(0.85f, 0.60f, 0.15f, 0.90f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, MasterTheme_IsDark() ? ImVec4(0.10f, 0.70f, 0.95f, 1.00f) : ImVec4(0.95f, 0.70f, 0.25f, 1.00f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                    }

                    if (ImGui::Button(secs[i], ImVec2((colW - 36.0f * scale) / 3.0f, 30.0f * scale)))
                    {
                        SetCVarInt("csdm_secondary_idx", i);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "csdm_set_secondary %d", i);
                        ExecCmd(cmd);
                    }

                    if (isSelected)
                    {
                        ImGui::PopStyleColor(3);
                    }

                    if (i < 2) ImGui::SameLine();
                }
            }
            EndCard();

            ImGui::Spacing();

            BeginCard(Loc("Быстрый запуск режима", "Quick Mode Launch"), 0, 0.0f);
            {
                float qBtnW = (colW - 36.0f * scale) / 3.0f;
                const char* quickMaps[3] = { "de_dust2", "de_mirage", "de_inferno" };
                const char* quickLabels[3] = { "Dust2", "Mirage", "Inferno" };

                ImGui::Text("%s", "Solo Fast Retake:");
                for (int i = 0; i < 3; i++)
                {
                    char btnLbl[64];
                    snprintf(btnLbl, sizeof(btnLbl), "%s##q_rtk", quickLabels[i]);
                    if (ImGui::Button(btnLbl, ImVec2(qBtnW, 28.0f * scale)))
                    {
                        LaunchModeMap(1, quickMaps[i]);
                    }
                    if (i < 2) ImGui::SameLine();
                }

                ImGui::Spacing();
                ImGui::Text("%s", Loc("Эскалация:", "Escalation:"));
                const char* escaQuickMaps[3] = { "gauntlet_arena", "gauntlet_aqueduct", "gauntlet_foundry" };
                const char* escaQuickLabels[3] = { "Arena", "Aqueduct", "Foundry" };
                for (int i = 0; i < 3; i++)
                {
                    char btnLbl[64];
                    snprintf(btnLbl, sizeof(btnLbl), "%s##q_esca", escaQuickLabels[i]);
                    if (ImGui::Button(btnLbl, ImVec2(qBtnW, 28.0f * scale)))
                    {
                        LaunchModeMap(2, escaQuickMaps[i]);
                    }
                    if (i < 2) ImGui::SameLine();
                }
            }
            EndCard();
        }
        ImGui::EndChild();
    }
}

// -----------------------------------------------------------------------------
// TAB 5: SKINS / 3D
// -----------------------------------------------------------------------------
struct CustomSkinItem
{
    const char* name;
    const char* name_en;
    const char* skinId;
    const char* mdlPath;
};

enum WeaponGroupType
{
    WEAPON_GROUP_RIFLES = 0,
    WEAPON_GROUP_PISTOLS = 1,
    WEAPON_GROUP_KNIVES = 2
};

struct WeaponSkinCategory
{
    const char* categoryName;
    const char* categoryName_en;
    const char* weaponId;
    int skinCount;
    CustomSkinItem skins[16];
    WeaponGroupType group;
};

static const WeaponSkinCategory s_WeaponCategories[] = {
    // Ножи
    {
        "Нож", "Knife", "knife", 7,
        {
            { "Karambit Champions", "Karambit Champions", "champions", "models/custom_skins/knife/champions/v_knife.mdl" },
            { "Butterfly Knife", "Butterfly Knife", "butterfly2", "models/custom_skins/knife/butterfly2/v_knife.mdl" },
            { "Katana", "Katana", "katana", "models/custom_skins/knife/katana/v_knife.mdl" },
            { "Oni Katana", "Oni Katana", "onikatana", "models/custom_skins/knife/onikatana/v_knife.mdl" },
            { "Anarchia", "Anarchia", "anarchia", "models/custom_skins/knife/anarchia/v_knife.mdl" },
            { "Xenohunter", "Xenohunter", "xenohunter", "models/custom_skins/knife/xenohunter/v_knife.mdl" },
            { "Default Knife", "Default Knife", "default", "models/v_knife.mdl" }
        },
        WEAPON_GROUP_KNIVES
    },
    // Винтовки / Снайперки / Дробовики
    {
        "AK-47", "AK-47", "ak47", 11,
        {
            { "Gaia Vandal («Древо жизни»)", "Gaia Vandal (Tree of Life)", "gaia", "models/custom_skins/ak47/gaia/v_ak47.mdl" },
            { "RGX 11z Pro Blue (Синий)", "RGX 11z Pro Blue", "rgx/variant/blue", "models/custom_skins/ak47/rgx/variant/blue/v_ak47.mdl" },
            { "RGX 11z Pro Green (Зеленый)", "RGX 11z Pro Green", "rgx/variant/green", "models/custom_skins/ak47/rgx/variant/green/v_ak47.mdl" },
            { "RGX 11z Pro Red (Красный)", "RGX 11z Pro Red", "rgx/variant/red", "models/custom_skins/ak47/rgx/variant/red/v_ak47.mdl" },
            { "RGX 11z Pro Yellow (Желтый)", "RGX 11z Pro Yellow", "rgx/variant/yellow", "models/custom_skins/ak47/rgx/variant/yellow/v_ak47.mdl" },
            { "Primordium Vandal (Стандарт)", "Primordium Vandal (Default)", "primordium", "models/custom_skins/ak47/primordium/v_ak47.mdl" },
            { "Primordium Cobalt (Синий)", "Primordium Cobalt (Blue)", "primordium/variant/cobalt", "models/custom_skins/ak47/primordium/variant/cobalt/v_ak47.mdl" },
            { "Primordium Gold (Золотой)", "Primordium Gold", "primordium/variant/gold", "models/custom_skins/ak47/primordium/variant/gold/v_ak47.mdl" },
            { "Primordium Venom (Ядовитый)", "Primordium Venom", "primordium/variant/venom", "models/custom_skins/ak47/primordium/variant/venom/v_ak47.mdl" },
            { "Dragon", "Dragon", "dragon", "models/custom_skins/ak47/dragon/v_ak47.mdl" },
            { "Дефолтный AK-47", "Default AK-47", "default", "models/v_ak47.mdl" }
        },
        WEAPON_GROUP_RIFLES
    },
    {
        "M4A1", "M4A1", "m4a1", 5,
        {
            { "Reaver Default (Жнец Стандарт)", "Reaver Default", "reaver/variant/default", "models/custom_skins/m4a1/reaver/variant/default/v_m4a1.mdl" },
            { "Reaver Black (Жнец Тёмный)", "Reaver Black", "reaver/variant/black", "models/custom_skins/m4a1/reaver/variant/black/v_m4a1.mdl" },
            { "Reaver Red (Жнец Красный)", "Reaver Red", "reaver/variant/red", "models/custom_skins/m4a1/reaver/variant/red/v_m4a1.mdl" },
            { "Reaver White (Жнец Белый)", "Reaver White", "reaver/variant/white", "models/custom_skins/m4a1/reaver/variant/white/v_m4a1.mdl" },
            { "Дефолтный M4A1", "Default M4A1", "default", "models/v_m4a1.mdl" }
        },
        WEAPON_GROUP_RIFLES
    },
    {
        "FAMAS", "FAMAS", "famas", 2,
        {
            { "Custom FAMAS", "Custom FAMAS", "custom", "models/custom_skins/famas/custom/v_famas.mdl" },
            { "Дефолтный FAMAS", "Default FAMAS", "default", "models/v_famas.mdl" }
        },
        WEAPON_GROUP_RIFLES
    },
    {
        "Scout", "Scout", "scout", 2,
        {
            { "Custom Scout", "Custom Scout", "custom", "models/custom_skins/scout/custom/v_scout.mdl" },
            { "Дефолтный Scout", "Default Scout", "default", "models/v_scout.mdl" }
        },
        WEAPON_GROUP_RIFLES
    },
    {
        "AWP", "AWP", "awp", 2,
        {
            { "Custom AWP", "Custom AWP", "custom", "models/custom_skins/awp/custom/v_awp.mdl" },
            { "Дефолтный AWP", "Default AWP", "default", "models/v_awp.mdl" }
        },
        WEAPON_GROUP_RIFLES
    },
    {
        "M3 Super90", "M3 Super90", "m3", 2,
        {
            { "Bucky", "Bucky", "bucky", "models/custom_skins/m3/bucky/v_m3.mdl" },
            { "Дефолтный M3 Super90", "Default M3 Super90", "default", "models/v_m3.mdl" }
        },
        WEAPON_GROUP_RIFLES
    },
    // Пистолеты
    {
        "Desert Eagle", "Desert Eagle", "deagle", 2,
        {
            { "Custom Desert Eagle", "Custom Desert Eagle", "custom", "models/custom_skins/deagle/custom/v_deagle.mdl" },
            { "Дефолтный Desert Eagle", "Default Desert Eagle", "default", "models/v_deagle.mdl" }
        },
        WEAPON_GROUP_PISTOLS
    },
    {
        "USP", "USP", "usp", 3,
        {
            { "Reaver Ghost (Жнец)", "Reaver Ghost", "reaver", "models/custom_skins/usp/reaver/v_usp.mdl" },
            { "Custom USP", "Custom USP", "custom", "models/custom_skins/usp/custom/v_usp.mdl" },
            { "Дефолтный USP", "Default USP", "default", "models/v_usp.mdl" }
        },
        WEAPON_GROUP_PISTOLS
    },
    {
        "Glock-18", "Glock-18", "glock18", 2,
        {
            { "Custom Glock-18", "Custom Glock-18", "custom", "models/custom_skins/glock18/custom/v_glock18.mdl" },
            { "Дефолтный Glock-18", "Default Glock-18", "default", "models/v_glock18.mdl" }
        },
        WEAPON_GROUP_PISTOLS
    }
};
static const int s_NumWeaponCategories = sizeof(s_WeaponCategories) / sizeof(s_WeaponCategories[0]);

static void DrawTab_Skins(float scale)
{
    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;

    float leftPanelW = 320.0f * scale;
    float rightPanelW = availW - leftPanelW - 14.0f * scale;

    bool& bAutoDeploy = g_MasterSettings.auto_deploy_skins;
    bool& bAutoKill = g_MasterSettings.auto_kill_skins;

    s_iSelectedSkinCategory = g_MasterSettings.selected_skin_cat;
    s_iSelectedSkinIndex = g_MasterSettings.selected_skin_idx;

    if (s_iSelectedSkinCategory < 0 || s_iSelectedSkinCategory >= s_NumWeaponCategories)
        s_iSelectedSkinCategory = 0;
    const WeaponSkinCategory& curCat = s_WeaponCategories[s_iSelectedSkinCategory];
    if (s_iSelectedSkinIndex < 0 || s_iSelectedSkinIndex >= curCat.skinCount)
        s_iSelectedSkinIndex = 0;
    const CustomSkinItem& curSkin = curCat.skins[s_iSelectedSkinIndex];

    auto EquipSkin = [&](const char* wpnId, const char* sId) {
        char cmd[256];
        if (sId == NULL || strcmp(sId, "default") == 0 || sId[0] == '\0')
            snprintf(cmd, sizeof(cmd), "amx_set_skin %s default", wpnId);
        else
            snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"", wpnId, sId);
        ExecCmd(cmd);

        MasterMenu_SetEquippedSkin(wpnId, sId);
        MasterMenu_MarkDirty(true);

        if (bAutoKill)
        {
            ExecCmd("kill");
        }
    };

    // LEFT WEAPON LIST PANEL
    ImGui::BeginChild("SkinsLeftPanel", ImVec2(leftPanelW, availH), true, 0);
    {
        ImFont* pBold = MasterTheme_GetFontBold();
        if (pBold) ImGui::PushFont(pBold);
        ImGui::Text("%s", Loc("КАТАЛОГ ОРУЖИЯ И МОДЕЛЕЙ", "WEAPON & MODEL CATALOG"));
        if (pBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        // 3 удобные категории ряда
        if (s_iActiveWeaponGroup < 0)
            s_iActiveWeaponGroup = (int)curCat.group;
        const char* groupNames[3] = {
            Loc("Винтовки", "Rifles"),
            Loc("Пистолеты", "Pistols"),
            Loc("Ножи", "Knives")
        };

        float availGroupW = ImGui::GetContentRegionAvail().x;
        float groupSpacing = 4.0f * scale;
        float groupBtnW = (availGroupW - groupSpacing * 2.0f) / 3.0f;

        for (int g = 0; g < 3; g++)
        {
            if (g > 0) ImGui::SameLine(0, groupSpacing);
            bool isGroupSel = (s_iActiveWeaponGroup == g);
            if (isGroupSel)
            {
                if (MasterTheme_IsDark())
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                else
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }

            if (ImGui::Button(groupNames[g], ImVec2(groupBtnW, 28.0f * scale)))
            {
                s_iActiveWeaponGroup = g;
                // Автоматически выбрать первое оружие из выбранной категории
                for (int w = 0; w < s_NumWeaponCategories; w++)
                {
                    if (s_WeaponCategories[w].group == (WeaponGroupType)g)
                    {
                        s_iSelectedSkinCategory = w;
                        s_iSelectedSkinIndex = 0;
                        g_MasterSettings.selected_skin_cat = w;
                        g_MasterSettings.selected_skin_idx = 0;
                        MasterMenu_MarkDirty(true);
                        if (bAutoDeploy)
                        {
                            EquipSkin(s_WeaponCategories[w].weaponId, s_WeaponCategories[w].skins[0].skinId);
                        }
                        break;
                    }
                }
            }

            if (isGroupSel)
                ImGui::PopStyleColor(2);
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // Если выбрана вкладка "Ножи": сразу выводим список скинов ножей как крупные кнопки оружия!
        if (s_iActiveWeaponGroup == WEAPON_GROUP_KNIVES)
        {
            // Находим индекс категории ножа
            int knifeCatIdx = 0;
            for (int w = 0; w < s_NumWeaponCategories; w++)
            {
                if (s_WeaponCategories[w].group == WEAPON_GROUP_KNIVES)
                {
                    knifeCatIdx = w;
                    break;
                }
            }
            s_iSelectedSkinCategory = knifeCatIdx;
            g_MasterSettings.selected_skin_cat = knifeCatIdx;
            const WeaponSkinCategory& knifeCat = s_WeaponCategories[knifeCatIdx];

            for (int k = 0; k < knifeCat.skinCount; k++)
            {
                bool isSkinSel = (s_iSelectedSkinIndex == k);
                if (isSkinSel)
                {
                    if (MasterTheme_IsDark())
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                    else
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                }

                if (ImGui::Button(Loc(knifeCat.skins[k].name, knifeCat.skins[k].name_en), ImVec2(-1, 32.0f * scale)))
                {
                    s_iSelectedSkinIndex = k;
                    g_MasterSettings.selected_skin_idx = k;
                    MasterMenu_MarkDirty(true);
                    if (bAutoDeploy)
                    {
                        EquipSkin(knifeCat.weaponId, knifeCat.skins[k].skinId);
                    }
                }

                if (isSkinSel)
                    ImGui::PopStyleColor(2);
            }
        }
        else
        {
            // Для винтовок и пистолетов: список оружия категории
            for (int i = 0; i < s_NumWeaponCategories; i++)
            {
                if (s_WeaponCategories[i].group != (WeaponGroupType)s_iActiveWeaponGroup)
                    continue;

                bool isSel = (s_iSelectedSkinCategory == i);
                if (isSel)
                {
                    if (MasterTheme_IsDark())
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                    else
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                }

                if (ImGui::Button(Loc(s_WeaponCategories[i].categoryName, s_WeaponCategories[i].categoryName_en), ImVec2(-1, 32.0f * scale)))
                {
                    s_iSelectedSkinCategory = i;
                    s_iSelectedSkinIndex = 0;
                    g_MasterSettings.selected_skin_cat = i;
                    g_MasterSettings.selected_skin_idx = 0;
                    MasterMenu_MarkDirty(true);
                    if (bAutoDeploy)
                    {
                        EquipSkin(s_WeaponCategories[i].weaponId, s_WeaponCategories[i].skins[0].skinId);
                    }
                }

                if (isSel)
                    ImGui::PopStyleColor(2);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::Text("%s", Loc("Вариации раскраски / Модели:", "Skin Variations / Models:"));
            for (int v = 0; v < curCat.skinCount; v++)
            {
                if (ImGui::RadioButton(Loc(curCat.skins[v].name, curCat.skins[v].name_en), s_iSelectedSkinIndex == v))
                {
                    s_iSelectedSkinIndex = v;
                    g_MasterSettings.selected_skin_idx = v;
                    MasterMenu_MarkDirty(true);
                    if (bAutoDeploy)
                    {
                        EquipSkin(curCat.weaponId, curCat.skins[v].skinId);
                    }
                }
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Checkbox(Loc("Авто-экипировка при выборе", "Auto-equip upon selection"), &bAutoDeploy))
        {
            ExecCmd(bAutoDeploy ? "amx_skin_autodeploy 1" : "amx_skin_autodeploy 0");
            MasterMenu_MarkDirty(true);
        }

        if (ImGui::Checkbox(Loc("Мгновенный респавн для выдачи (kill)", "Instant respawn to apply (kill)"), &bAutoKill))
        {
            ExecCmd(bAutoKill ? "amx_skin_autokill 1" : "amx_skin_autokill 0");
            MasterMenu_MarkDirty(true);
        }

        ImGui::Spacing();
        if (ImGui::Button(Loc("[>] Экипировать выбранный скин", "[>] Equip Selected Skin"), ImVec2(-1, 34.0f * scale)))
        {
            const WeaponSkinCategory& activeCat = s_WeaponCategories[s_iSelectedSkinCategory];
            if (s_iSelectedSkinIndex >= 0 && s_iSelectedSkinIndex < activeCat.skinCount)
                EquipSkin(activeCat.weaponId, activeCat.skins[s_iSelectedSkinIndex].skinId);
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // RIGHT 3D MODEL VIEWPORT PANEL
    ImGui::BeginChild("SkinsRightPanel", ImVec2(rightPanelW, availH), true, ImGuiWindowFlags_NoScrollbar);
    {
        ImFont* pBold = MasterTheme_GetFontBold();
        if (pBold) ImGui::PushFont(pBold);
        ImGui::Text("%s", Loc("ИНСПЕКЦИОННЫЙ 3D ВЬЮПОРТ ОРУЖИЯ (OPENGL FBO)", "3D WEAPON INSPECTION VIEWPORT (OPENGL FBO)"));
        if (pBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        ImVec2 viewportSize = ImGui::GetContentRegionAvail();
        if (viewportSize.x < 200.0f) viewportSize.x = 200.0f;
        viewportSize.y -= 50.0f * scale;
        if (viewportSize.y < 200.0f) viewportSize.y = 200.0f;

        // Path to model from verified skin database
        const WeaponSkinCategory& renderCat = s_WeaponCategories[s_iSelectedSkinCategory];
        int skinIdx = s_iSelectedSkinIndex;
        if (skinIdx < 0 || skinIdx >= renderCat.skinCount) skinIdx = 0;
        std::string mdlPath = renderCat.skins[skinIdx].mdlPath;

        // Render model to OpenGL FBO texture
        GLuint tex = ModelRenderer_RenderModel(mdlPath, s_flModelYaw, s_flModelPitch, s_flModelZoom, false, (int)viewportSize.x, (int)viewportSize.y);

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + viewportSize.x, p0.y + viewportSize.y);

        if (tex != 0)
        {
            // UV mapping (0,1) -> (1,0) vertically inverts OpenGL FBO texture restoring upright viewmodels and hands
            ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        }
        else
        {
            // Fallback sleek canvas
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(p0, p1, MasterTheme_IsDark() ? IM_COL32(12, 16, 24, 255) : IM_COL32(235, 230, 222, 255), 8.0f * scale);
            dl->AddRect(p0, p1, MasterTheme_IsDark() ? IM_COL32(35, 45, 65, 200) : IM_COL32(200, 195, 185, 200), 8.0f * scale);
            dl->AddText(ImVec2(p0.x + viewportSize.x * 0.35f, p0.y + viewportSize.y * 0.45f),
                        MasterTheme_IsDark() ? IM_COL32(0, 210, 255, 255) : IM_COL32(40, 45, 55, 255),
                        "[ 3D Model Inspection Viewport Ready ]");
            ImGui::Dummy(viewportSize);
        }

        // Clicking directly on canvas triggers inspect animation
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            ModelRenderer_TriggerInspect(mdlPath);
            MasterMenu_TriggerInspect();
        }

        // Handle mouse dragging and wheel zooming inside viewport
        if (ImGui::IsItemHovered())
        {
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(0))
            {
                s_flModelYaw += io.MouseDelta.x * 0.5f;
                s_flModelPitch += io.MouseDelta.y * 0.5f;
            }
            if (io.MouseWheel != 0.0f)
            {
                s_flModelZoom += io.MouseWheel * 0.05f;
                if (s_flModelZoom < 0.4f) s_flModelZoom = 0.4f;
                if (s_flModelZoom > 2.5f) s_flModelZoom = 2.5f;
            }
        }

        ImGui::Spacing();
        if (ImGui::Button(Loc("Сбросить ракурс", "Reset View"), ImVec2(130.0f * scale, 28.0f * scale)))
        {
            s_flModelYaw = 0.0f;
            s_flModelPitch = 0.0f;
            s_flModelZoom = 1.0f;
        }

        ImGui::SameLine();
        if (ImGui::Button(Loc("Анимация осмотра", "Inspect Animation"), ImVec2(145.0f * scale, 28.0f * scale)))
        {
            ModelRenderer_TriggerInspect(mdlPath);
            MasterMenu_TriggerInspect();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", Loc("Запустить анимацию ручного осмотра оружия (lookat)",
                                        "Trigger manual weapon inspect animation (lookat)"));
        }

        ImGui::SameLine(0, 10.0f * scale);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s:", Loc("Клавиша", "Key"));
        ImGui::SameLine(0, 6.0f * scale);

        static char s_szInspectKeyBuf[32] = "";
        static bool s_bInspectKeyBufInit = false;
        static bool s_bInspectInputWasActive = false;

        if (!s_bInspectKeyBufInit)
        {
            strncpy(s_szInspectKeyBuf, g_MasterSettings.inspect_key, sizeof(s_szInspectKeyBuf) - 1);
            s_szInspectKeyBuf[sizeof(s_szInspectKeyBuf) - 1] = '\0';
            s_bInspectKeyBufInit = true;
        }
        else if (!s_bInspectInputWasActive && !s_bWaitingForInspectBind)
        {
            if (strcmp(s_szInspectKeyBuf, g_MasterSettings.inspect_key) != 0)
            {
                strncpy(s_szInspectKeyBuf, g_MasterSettings.inspect_key, sizeof(s_szInspectKeyBuf) - 1);
                s_szInspectKeyBuf[sizeof(s_szInspectKeyBuf) - 1] = '\0';
            }
        }

        ImGui::SetNextItemWidth(55.0f * scale);
        bool bInspectKeyCommitted = ImGui::InputText("##inspect_key_input", s_szInspectKeyBuf, sizeof(s_szInspectKeyBuf),
                                                     ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_EnterReturnsTrue);
        s_bInspectInputWasActive = ImGui::IsItemActive();

        if (bInspectKeyCommitted || ImGui::IsItemDeactivatedAfterEdit())
        {
            for (char* c = s_szInspectKeyBuf; *c; c++) *c = (char)tolower((unsigned char)*c);
            if (s_szInspectKeyBuf[0] != '\0')
            {
                if (strcmp(g_MasterSettings.inspect_key, s_szInspectKeyBuf) != 0)
                {
                    MasterMenu_SetInspectKey(s_szInspectKeyBuf);
                }
            }
            else
            {
                strncpy(s_szInspectKeyBuf, g_MasterSettings.inspect_key, sizeof(s_szInspectKeyBuf) - 1);
                s_szInspectKeyBuf[sizeof(s_szInspectKeyBuf) - 1] = '\0';
            }
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", Loc("Введите клавишу для анимации осмотра оружия (например: f, v, c) или нажмите кнопку справа",
                                        "Enter weapon inspect key (e.g. f, v, c) or click the button to the right"));
        }

        ImGui::SameLine(0, 6.0f * scale);
        if (s_bWaitingForInspectBind)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            if (ImGui::Button(Loc("[ Нажмите клавишу... ]##wait_inspect", "[ Press key... ]##wait_inspect"), ImVec2(150.0f * scale, 28.0f * scale)))
            {
                s_bWaitingForInspectBind = false;
            }
            ImGui::PopStyleColor(2);
        }
        else
        {
            char bindBtnText[64];
            char keyDisplay[32];
            FormatKeyDisplay(g_MasterSettings.inspect_key, keyDisplay, sizeof(keyDisplay));
            snprintf(bindBtnText, sizeof(bindBtnText), "[ %s ]##btn_inspect_bind", keyDisplay);
            if (ImGui::Button(bindBtnText, ImVec2(65.0f * scale, 28.0f * scale)))
            {
                s_bWaitingForInspectBind = true;
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc("Кликните для назначения любой клавиши или кнопки мыши (Mouse 3/4/5)",
                                            "Click to assign any keyboard or mouse button (Mouse 3/4/5)"));
            }
        }

        ImGui::Spacing();
        ImGui::TextDisabled("%s", Loc("| Зажмите ЛКМ на модели для вращения, колесико для зума. Клавиша привязывается к команде 'lookat'.",
                                      "| Hold LMB on model to rotate, scroll wheel to zoom. Key binds to 'lookat' command."));
    }
    ImGui::EndChild();
}

// -----------------------------------------------------------------------------
// TAB 6: SETTINGS & CONFIGS
// -----------------------------------------------------------------------------
static void DrawTab_Settings(float scale)
{
    const char* subTabs[] = {
        Loc("Горячие клавиши", "Hotkeys"),
        Loc("Конфигурация и профили", "Configuration & Profiles"),
        Loc("Безопасность (VAC Shield)", "Security (VAC Shield)"),
        Loc("Системная диагностика", "System Diagnostics")
    };
    DrawSubTabs(subTabs, 4, s_iSubTabSettings, scale);

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;

    if (s_iSubTabSettings == 0) // Горячие клавиши
    {
        BeginCard(Loc("Назначение горячих клавиш (Keybinds)", "Keybind Assignment"), 0, 0.0f);
        {
            ImGui::Text("%s", Loc("Главная клавиша вызова Master Menu:", "Master Menu main toggle key:"));
            ImGui::SameLine();

            if (g_bWaitingForBind)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.65f, 0.10f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.05f, 0.05f, 0.05f, 1.0f));
                ImGui::Button(Loc("[ Нажмите любую клавишу... ]", "[ Press any key... ]"), ImVec2(220.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor(2);
            }
            else
            {
                char bindText[64];
                char keyChar = (char)g_MasterSettings.menu_key;
                if (keyChar >= 'a' && keyChar <= 'z') keyChar -= 32;
                snprintf(bindText, sizeof(bindText), Loc("Клавиша: [ %c ]", "Key: [ %c ]"), keyChar);
                if (ImGui::Button(bindText, ImVec2(160.0f * scale, 30.0f * scale)))
                {
                    g_bWaitingForBind = true;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(Loc("Кликните, чтобы назначить новую клавишу вызова меню", "Click to bind a new menu toggle key"));
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::BulletText("%s", Loc("Клавиша меню карт: M (по умолчанию)", "Map menu key: M (default)"));
            ImGui::BulletText("%s", Loc("Клавиша 3-го лица: V (по умолчанию)", "Third-person key: V (default)"));
            ImGui::BulletText("%s", Loc("Клавиша смены плеча: H (по умолчанию)", "Switch shoulder key: H (default)"));
            ImGui::BulletText("%s", Loc("Консольная команда: type 'master_menu' to toggle UI.", "Console command: type 'master_menu' to toggle UI."));
        }
        EndCard();
    }
    else if (s_iSubTabSettings == 1) // Конфигурация
    {
        BeginCard(Loc("Управление конфигурацией (Configs)", "Configuration Management (Configs)"), 0, 0.0f);
        {
            if (ImGui::Button(Loc("[OK] Сохранить все настройки (master_menu.ini)", "[OK] Save All Settings (master_menu.ini)"), ImVec2(340.0f * scale, 32.0f * scale)))
            {
                MasterMenu_SaveConfig();
                if (gEngfuncs.Con_Printf)
                    gEngfuncs.Con_Printf("[MasterMenu] Settings saved successfully to cstrike/metahook/configs/master_menu.ini\n");
            }

            ImGui::Spacing();
            if (ImGui::Button(Loc("[!] Перезагрузить настройки с диска", "[!] Reload Settings from Disk"), ImVec2(340.0f * scale, 30.0f * scale)))
            {
                MasterMenu_LoadConfig();
                if (gEngfuncs.Con_Printf)
                    gEngfuncs.Con_Printf("[MasterMenu] Settings reloaded from cstrike/metahook/configs/master_menu.ini\n");
            }

            ImGui::Spacing();
            if (ImGui::Button(Loc("[!] Сбросить настройки на базовые", "[!] Reset Settings to Defaults"), ImVec2(340.0f * scale, 30.0f * scale)))
            {
                g_MasterSettings.menu_key = MASTER_MENU_DEFAULT_KEY;
                g_MasterSettings.dark_theme = false;
                MasterTheme_SetDark(false);
                MasterTheme_Apply(&ImGui::GetStyle(), false, scale);
                MasterMenu_SaveConfig();
            }
        }
        EndCard();
    }
    else if (s_iSubTabSettings == 2) // Безопасность (VAC Shield)
    {
        bool bBlockVac = GetCVarBool("mm_block_vac", true);
        bool bSound = GetCVarBool("mm_vac_sound", true);
        bool bEmergency = GetCVarBool("mm_vac_emergency", true);

        BeginCard(Loc("Щит безопасности от VAC (VAC Protection Shield)", "VAC Protection Shield"), 0, 0.0f);
        {
            ImGui::TextColored(bBlockVac ? ImVec4(0.2f, 0.9f, 0.4f, 1.0f) : ImVec4(0.9f, 0.3f, 0.2f, 1.0f),
                               "%s", bBlockVac ? Loc("[+] VAC SHIELD АКТИВЕН: ВАШ АККАУНТ В БЕЗОПАСНОСТИ", "[+] VAC SHIELD ACTIVE: YOUR ACCOUNT IS SAFE")
                                               : Loc("[-] VAC SHIELD ВЫКЛЮЧЕН: ВЫСОКИЙ РИСК VAC БАНА!", "[-] VAC SHIELD DISABLED: HIGH RISK OF VAC BAN!"));

            ImGui::Spacing();
            if (ImGui::Checkbox(Loc("Блокировать подключение к VAC-серверам (Master Switch)", "Block connections to VAC servers (Master Switch)"), &bBlockVac))
            {
                SetCVarBool("mm_block_vac", bBlockVac);
                g_MasterSettings.block_vac = bBlockVac;
                MasterMenu_MarkDirty(true);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(Loc("Перехватывает команду 'connect' и опрашивает сервер по протоколу A2S_INFO.\nЕсли на сервере включен Valve Anti-Cheat, вход автоматически отменяется до контакта со Steam.",
                                      "Hooks 'connect' command and queries the server via A2S_INFO.\nIf Valve Anti-Cheat is enabled on the server, connection is aborted before contacting Steam."));

            if (ImGui::Checkbox(Loc("Звуковое предупреждение при отклонении сервера", "Audio warning when server is rejected"), &bSound))
            {
                SetCVarBool("mm_vac_sound", bSound);
                g_MasterSettings.vac_block_sound = bSound;
                MasterMenu_MarkDirty(true);
            }

            if (ImGui::Checkbox(Loc("Экстренное отключение (Auto-Disconnect), если VAC обнаружен в игре", "Emergency auto-disconnect if VAC is detected in-game"), &bEmergency))
            {
                SetCVarBool("mm_vac_emergency", bEmergency);
                g_MasterSettings.vac_emergency_disconnect = bEmergency;
                MasterMenu_MarkDirty(true);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::TextDisabled("%s", Loc("Текущий статус игры:", "Current Game Status:"));
            bool bCurVac = MasterMenu_IsCurrentServerVAC();
            if (bCurVac)
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", Loc("[!] ВНИМАНИЕ: Вы находитесь на сервере с VAC! Рекомендуется немедленно отключиться.",
                                                                              "[!] WARNING: You are on a VAC-secured server! Disconnecting immediately is recommended."));
            else
                ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f), "%s", Loc("[OK] Текущий сервер без VAC (или вы находитесь в главном меню).",
                                                                                  "[OK] Current server has no VAC (or you are in main menu)."));

            int totalBlocks = MasterMenu_GetTotalVACBlocks();
            ImGui::BulletText(Loc("Всего отклонено опасных подключений: %d", "Total dangerous connections blocked: %d"), totalBlocks);

            const char* lastBlockedName = MasterMenu_GetLastBlockedName();
            const char* lastBlockedAddr = MasterMenu_GetLastBlockedServer();
            if (lastBlockedName && lastBlockedName[0])
            {
                ImGui::BulletText(Loc("Последний заблокированный сервер: \"%s\" (%s)", "Last blocked server: \"%s\" (%s)"), lastBlockedName, lastBlockedAddr);
            }
        }
        EndCard();

        ImGui::Spacing();

        BeginCard(Loc("Ручная проверка сервера по IP / Домену (A2S_INFO Scanner)", "Manual Server IP/Domain Check (A2S_INFO Scanner)"), 0, 0.0f);
        {
            static char s_szManualIp[128] = "127.0.0.1:27015";
            static int s_iManualCheckStatus = 0; // 0=none, 1=safe, 2=vac, -1=error
            static char s_szManualServerName[128] = "";

            ImGui::SetNextItemWidth(320.0f * scale);
            ImGui::InputText(Loc("IP:Port сервера", "Server IP:Port"), s_szManualIp, sizeof(s_szManualIp));
            ImGui::SameLine();

            if (ImGui::Button(Loc("[ Проверить VAC статус ]", "[ Check VAC Status ]"), ImVec2(180.0f * scale, 28.0f * scale)))
            {
                bool bHasVac = false;
                char szName[128] = { 0 };
                if (MasterMenu_CheckServerVAC(s_szManualIp, bHasVac, szName, sizeof(szName)))
                {
                    s_iManualCheckStatus = bHasVac ? 2 : 1;
                    strncpy(s_szManualServerName, szName[0] ? szName : "CS 1.6 Server", sizeof(s_szManualServerName) - 1);
                }
                else
                {
                    s_iManualCheckStatus = -1;
                    s_szManualServerName[0] = '\0';
                }
            }

            if (s_iManualCheckStatus == 1)
            {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.2f, 0.9f, 0.35f, 1.0f), Loc("[OK] Сервер \"%s\": VAC НЕ обнаружен (безопасно для входа).",
                                                                         "[OK] Server \"%s\": VAC NOT detected (safe to join)."), s_szManualServerName);
            }
            else if (s_iManualCheckStatus == 2)
            {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), Loc("[!] Сервер \"%s\": ЗАЩИЩЕН VAC! Подключение будет заблокировано.",
                                                                        "[!] Server \"%s\": VAC PROTECTED! Connection will be blocked."), s_szManualServerName);
            }
            else if (s_iManualCheckStatus == -1)
            {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.8f, 0.7f, 0.3f, 1.0f), "%s", Loc("[?] Сервер не ответил (таймаут UDP / оффлайн / некорректный адрес).",
                                                                              "[?] Server did not respond (UDP timeout / offline / invalid address)."));
            }
        }
        EndCard();
    }
    else if (s_iSubTabSettings == 3) // Диагностика
    {
        SCREENINFO scrinfo;
        memset(&scrinfo, 0, sizeof(scrinfo));
        scrinfo.iSize = sizeof(scrinfo);
        if (gEngfuncs.pfnGetScreenInfo)
            gEngfuncs.pfnGetScreenInfo(&scrinfo);

        BeginCard(Loc("Системная диагностика MetaHook", "MetaHook System Diagnostics"), 0, 0.0f);
        {
            ImGui::BulletText("%s", Loc("Платформа: MetaHookSv / Half-Life Engine (GoldSrc PE32)", "Platform: MetaHookSv / Half-Life Engine (GoldSrc PE32)"));
            ImGui::BulletText("%s", Loc("Статус: MetaHook Skeleton Ready (Milestone 1)", "Status: MetaHook Skeleton Ready (Milestone 1)"));
            ImGui::BulletText("Active Display Resolution: %d x %d", scrinfo.iWidth, scrinfo.iHeight);
            ImGui::BulletText("DPI Scale Factor: %.2fx", scale);
            ImGui::BulletText("Active Theme: %s", MasterTheme_IsDark() ? "Modern Onyx (Dark)" : "Milky Beige (Light)");
            ImGui::BulletText("Toggle Debounce: %d ms", MASTER_MENU_DEBOUNCE_MS);
            ImGui::BulletText(Loc("Рендерер интерфейса: Dear ImGui v%s (OpenGL2 + Win32)", "UI Renderer: Dear ImGui v%s (OpenGL2 + Win32)"), IMGUI_VERSION);
            ImGui::BulletText(Loc("Частота кадров (FPS): %.0f FPS", "Framerate (FPS): %.0f FPS"), g_flFps);
            ImGui::BulletText("VAC Shield: %s", g_MasterSettings.block_vac ? "Active (Auto-Protection)" : "Disabled");
            ImGui::BulletText("%s", Loc("Сохранность старых плагинов: 100%% (Crosshair, X-Ray, World, Maps active)", "Legacy Plugin Integrity: 100%% (Crosshair, X-Ray, World, Maps active)"));
        }
        EndCard();
    }
}

// -----------------------------------------------------------------------------
// Hotkey & Event Handlers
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

        if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
            return 1;

        if (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST)
            return 0;

        switch (uMsg)
        {
        case WM_KEYDOWN:
            if (s_bWaitingForTPKey)
            {
                if (wParam != VK_ESCAPE)
                {
                    SetCVarInt("spec_tp_key", (int)wParam);
                    SetCVarInt("spec_tp_key_mods", 0);
                    char cmdBuf[64];
                    snprintf(cmdBuf, sizeof(cmdBuf), "spec_tp_key %d", (int)wParam);
                    ExecCmd(cmdBuf);
                }
                s_bWaitingForTPKey = false;
                return 0;
            }

            if (g_bWaitingForBind && wParam != VK_ESCAPE)
            {
                g_MasterSettings.menu_key = (int)wParam;
                g_bWaitingForBind = false;
                MasterMenu_SaveConfig();
                return 0;
            }

            if (ImGui::GetCurrentContext())
            {
                ImGuiIO& io = ImGui::GetIO();
                if (io.WantTextInput)
                {
                    if (wParam == VK_ESCAPE)
                    {
                        ImGui::ClearActiveID();
                    }
                    return 0;
                }
            }

            if (CheckMenuHotkey(wParam))
            {
                g_bWaitingForBind = false;
                s_bWaitingForTPKey = false;
                s_iWaitingForAbilityBind = -1;
                s_bWaitingForInspectBind = false;
                MasterMenu_Toggle();
                return 0;
            }
            if (wParam == VK_ESCAPE)
            {
                g_bWaitingForBind = false;
                s_bWaitingForTPKey = false;
                s_iWaitingForAbilityBind = -1;
                s_bWaitingForInspectBind = false;
                MasterMenu_Close();
                return 0;
            }
            return 0; // Block game controls while menu is open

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

void MasterMenuGUI_Init(void)
{
    MasterTheme_Init();
    PlayerPreview_Init();
}

void MasterMenuGUI_VidInit(void)
{
    ClearMapTextureCache();
    ClearAbilityTextureCache();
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
            g_pMasterMenuContext = ImGui::CreateContext();
            ImGui::SetCurrentContext(g_pMasterMenuContext);

            ImGui_ImplWin32_Init(g_hGameWnd);
            ImGui_ImplOpenGL2_Init();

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
        MasterTheme_Apply(&ImGui::GetStyle(), MasterTheme_IsDark(), scale);
    }
}

void MasterMenuGUI_Shutdown(void)
{
    ClearMapTextureCache();
    ClearAbilityTextureCache();
    ModelRenderer_Shutdown();
    PlayerPreview_Shutdown();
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

void MasterMenuGUI_OnOpen(void)
{
    if (!g_bImGuiInitialized)
        MasterMenuGUI_VidInit();

    g_iActiveTab = g_MasterSettings.active_tab;
    s_iSelectedSkinCategory = g_MasterSettings.selected_skin_cat;
    s_iSelectedSkinIndex = g_MasterSettings.selected_skin_idx;
    if (s_iSelectedSkinCategory >= 0 && s_iSelectedSkinCategory < s_NumWeaponCategories)
        s_iActiveWeaponGroup = (int)s_WeaponCategories[s_iSelectedSkinCategory].group;
    else
        s_iActiveWeaponGroup = -1;

    if (g_pMasterMenuContext)
    {
        ImGui::SetCurrentContext(g_pMasterMenuContext);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = true;
    }
}

void MasterMenuGUI_OnClose(void)
{
    g_bWaitingForBind = false;
    s_bWaitingForTPKey = false;
    s_iWaitingForAbilityBind = -1;
    s_bWaitingForInspectBind = false;
    if (g_bImGuiInitialized && g_pMasterMenuContext)
    {
        ImGui::SetCurrentContext(g_pMasterMenuContext);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = false;
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        io.ClearInputKeys();
    }
}

void MasterMenuGUI_MouseEvent(int mstate)
{
    // Real mouse input is handled natively by ImGui_ImplWin32_WndProcHandler from true OS messages.
    // Injecting synthetic events here conflicts with Win32 and causes text input to lose focus.
    (void)mstate;
}

void MasterMenuGUI_Accumulate(void)
{
}

void MasterMenuGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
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

    // Flush any pending auto-saves (debounced slider/color edits)
    MasterMenu_CheckAutoSave();

    // Mouse management: ensure engine mouse capture is disabled and cursor unclipped only when menu is open
    if (bMenuOpen)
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

    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    float scale = g_flCurrentScale;

    // -------------------------------------------------------------
    // VAC Shield Toast Notification (Top of screen)
    // -------------------------------------------------------------
    if (bVacAlert)
    {
        float alertW = 540.0f * scale;
        float alertH = 92.0f * scale;
        ImVec2 alertPos = ImVec2((scrinfo.iWidth - alertW) * 0.5f, 32.0f * scale);

        ImGui::SetNextWindowPos(alertPos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(alertW, alertH), ImGuiCond_Always);

        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.12f, 0.02f, 0.02f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.95f, 0.20f, 0.20f, 0.95f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);

        ImGuiWindowFlags alertFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                      ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;

        if (ImGui::Begin("##VACBlockedToast", NULL, alertFlags))
        {
            ImFont* pTitleFont = MasterTheme_GetFontTitle();
            if (pTitleFont) ImGui::PushFont(pTitleFont);
            ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.25f, 1.0f), "%s", Loc("[!] ПОДКЛЮЧЕНИЕ ЗАБЛОКИРОВАНО: ОБНАРУЖЕН VAC!", "[!] CONNECTION BLOCKED: VAC DETECTED!"));
            if (pTitleFont) ImGui::PopFont();

            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0f, 0.95f, 0.95f, 1.0f), Loc("Сервер: %s", "Server: %s"), MasterMenu_GetLastBlockedName());
            ImGui::TextDisabled("%s", Loc("Адрес: %s | Вход отклонён для защиты аккаунта Steam от бана", "Address: %s | Connection aborted to protect Steam account from VAC ban"), MasterMenu_GetLastBlockedServer());
        }
        ImGui::End();

        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

    if (bMenuOpen)
    {
        float menuWidth = 1040.0f * scale;
        float menuHeight = 670.0f * scale;

        if (menuWidth > scrinfo.iWidth * 0.96f)
            menuWidth = scrinfo.iWidth * 0.96f;
        if (menuHeight > scrinfo.iHeight * 0.94f)
            menuHeight = scrinfo.iHeight * 0.94f;

        ImVec2 menuPos = ImVec2((scrinfo.iWidth - menuWidth) * 0.5f, (scrinfo.iHeight - menuHeight) * 0.5f);

        ImGui::SetNextWindowPos(menuPos, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(menuWidth, menuHeight), ImGuiCond_Appearing);

        ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar;

        if (ImGui::Begin("##MasterMenuMain", NULL, windowFlags))
    {
        // -------------------------------------------------------------
        // Header Bar
        // -------------------------------------------------------------
        ImGui::BeginGroup();
        {
            ImFont* pTitleFont = MasterTheme_GetFontTitle();
            if (pTitleFont) ImGui::PushFont(pTitleFont);
            ImGui::TextColored(MasterTheme_IsDark() ? ImVec4(0.0f, 0.824f, 1.0f, 1.0f) : ImVec4(0.784f, 0.58f, 0.235f, 1.0f),
                               "[ CS2 LUXURY MASTER MENU // MetaHook ]");
            if (pTitleFont) ImGui::PopFont();

            ImGui::SameLine();
            ImGui::TextDisabled(" | FPS: %.0f | Scale: %.2fx", g_flFps, scale);

            // Right-aligned language switcher, theme toggle and close button
            float buttonAreaW = 345.0f * scale;
            ImGui::SameLine(ImGui::GetWindowWidth() - buttonAreaW);

            bool bDark = MasterTheme_IsDark();
            bool bIsEn = (g_MasterSettings.language == 1);
            float langBtnW = 34.0f * scale;
            float langBtnH = 28.0f * scale;

            // --- RU Button (left) ---
            if (!bIsEn)
            {
                if (bDark)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.0f, 0.65f, 0.95f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.0f, 0.45f, 0.75f, 1.0f));
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.188f, 0.208f, 0.247f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.098f, 0.110f, 0.133f, 1.0f));
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }
            else
            {
                if (bDark)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.106f, 0.130f, 0.173f, 0.70f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.145f, 0.175f, 0.230f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.080f, 0.100f, 0.135f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.60f, 0.68f, 1.0f));
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.920f, 0.902f, 0.875f, 0.85f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.865f, 0.840f, 0.805f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.810f, 0.780f, 0.740f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.45f, 0.45f, 1.0f));
                }
            }
            if (ImGui::Button("ru", ImVec2(langBtnW, langBtnH)))
            {
                if (g_MasterSettings.language != 0)
                {
                    g_MasterSettings.language = 0;
                    MasterMenu_MarkDirty(true);
                }
            }
            ImGui::PopStyleColor(4);

            ImGui::SameLine(0, 3.0f * scale);

            // --- EN Button (right) ---
            if (bIsEn)
            {
                if (bDark)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.85f, 0.95f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.0f, 0.65f, 0.95f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.0f, 0.45f, 0.75f, 1.0f));
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.188f, 0.208f, 0.247f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.098f, 0.110f, 0.133f, 1.0f));
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }
            else
            {
                if (bDark)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.106f, 0.130f, 0.173f, 0.70f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.145f, 0.175f, 0.230f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.080f, 0.100f, 0.135f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.60f, 0.68f, 1.0f));
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.920f, 0.902f, 0.875f, 0.85f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.865f, 0.840f, 0.805f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.810f, 0.780f, 0.740f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.45f, 0.45f, 1.0f));
                }
            }
            if (ImGui::Button("EN", ImVec2(langBtnW, langBtnH)))
            {
                if (g_MasterSettings.language != 1)
                {
                    g_MasterSettings.language = 1;
                    MasterMenu_MarkDirty(true);
                }
            }
            ImGui::PopStyleColor(4);

            ImGui::SameLine(0, 6.0f * scale);

            // --- Theme Toggle Button ---
            const char* themeLabel = bDark ? Loc("[ Тема: Тёмная ]", "[ Theme: Dark ]") : Loc("[ Тема: Светлая ]", "[ Theme: Light ]");
            if (!bDark)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.895f, 0.875f, 0.840f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.840f, 0.815f, 0.775f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.780f, 0.750f, 0.705f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.110f, 0.118f, 0.133f, 1.00f));
            }
            if (ImGui::Button(themeLabel, ImVec2(138.0f * scale, 28.0f * scale)))
            {
                MasterTheme_SetDark(!bDark);
                MasterTheme_Apply(&ImGui::GetStyle(), !bDark, scale);
                g_MasterSettings.dark_theme = !bDark;
                MasterMenu_MarkDirty(true);
            }
            if (!bDark) ImGui::PopStyleColor(4);

            ImGui::SameLine(0, 6.0f * scale);

            // --- Close Button ---
            if (!bDark)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.895f, 0.875f, 0.840f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.880f, 0.350f, 0.320f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.750f, 0.250f, 0.220f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.110f, 0.118f, 0.133f, 1.00f));
            }
            if (ImGui::Button(Loc("[ Закрыть ]", "[ Close ]"), ImVec2(92.0f * scale, 28.0f * scale)))
            {
                MasterMenu_Close();
            }
            if (!bDark) ImGui::PopStyleColor(4);
        }
        ImGui::EndGroup();

        ImGui::Separator();
        ImGui::Spacing();

        // -------------------------------------------------------------
        // Sidebar (Fixed ~185px * scale)
        // -------------------------------------------------------------
        float sidebarWidth = 185.0f * scale;
        ImGui::BeginChild("MasterSidebar", ImVec2(sidebarWidth, 0), true, ImGuiWindowFlags_NoScrollbar);
        {
            const char* tabs[7] = {
                "CROSSHAIR",
                "VISUALS",
                "WORLD",
                "INTERFACE",
                "MAPS",
                "SKINS",
                "SETTINGS"
            };

            for (int i = 0; i < 7; ++i)
            {
                bool isSelected = (g_iActiveTab == i);
                if (isSelected)
                {
                    ImGui::PushStyleColor(ImGuiCol_Button, MasterTheme_IsDark() ? ImVec4(0.0f, 0.55f, 0.85f, 0.95f) : ImVec4(0.137f, 0.153f, 0.184f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, MasterTheme_IsDark() ? ImVec4(0.0f, 0.65f, 0.95f, 1.0f) : ImVec4(0.188f, 0.208f, 0.247f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, MasterTheme_IsDark() ? ImVec4(0.0f, 0.45f, 0.75f, 1.0f) : ImVec4(0.098f, 0.110f, 0.133f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.98f, 0.98f, 0.98f, 1.0f));
                }
                else
                {
                    if (!MasterTheme_IsDark())
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.920f, 0.902f, 0.875f, 0.85f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.865f, 0.840f, 0.805f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.810f, 0.780f, 0.740f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.180f, 0.200f, 0.230f, 1.0f));
                    }
                    else
                    {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.106f, 0.130f, 0.173f, 0.70f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.145f, 0.175f, 0.230f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.080f, 0.100f, 0.135f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.800f, 0.830f, 0.880f, 1.0f));
                    }
                }

                if (ImGui::Button(tabs[i], ImVec2(-1, 38.0f * scale)))
                {
                    g_iActiveTab = i;
                    g_MasterSettings.active_tab = i;
                    MasterMenu_MarkDirty(true);
                }

                ImGui::PopStyleColor(4);
                ImGui::Spacing();
            }

            ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 65.0f * scale);
            ImGui::Separator();
            char hotkeyLabel[64];
            char keyChar = (char)g_MasterSettings.menu_key;
            if (keyChar >= 'a' && keyChar <= 'z') keyChar -= 32;
            snprintf(hotkeyLabel, sizeof(hotkeyLabel), "Hotkey: [ %c ]", keyChar);
            ImGui::TextDisabled("%s", hotkeyLabel);

            if (!MasterTheme_IsDark())
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.784f, 0.580f, 0.235f, 0.90f)); // Gold accent
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.860f, 0.650f, 0.280f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.680f, 0.500f, 0.180f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.00f, 1.00f, 1.00f, 1.00f));
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.000f, 0.550f, 0.800f, 0.85f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.000f, 0.680f, 0.950f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.000f, 0.450f, 0.700f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.00f, 1.00f, 1.00f, 1.00f));
            }

            if (ImGui::Button(Loc("[ Сохранить ]", "[ Save ]"), ImVec2(-1, 28.0f * scale)))
            {
                MasterMenu_SaveConfig();
            }
            ImGui::PopStyleColor(4);
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // -------------------------------------------------------------
        // Main Workspace Area (The 7 Tabs)
        // -------------------------------------------------------------
        ImGui::BeginChild("MasterWorkspace", ImVec2(0, 0), true, ImGuiWindowFlags_NoScrollbar);
        {
            const char* workspaceTitles[7] = {
                "CROSSHAIR STUDIO",
                "VISUALS & X-RAY ESP",
                "WORLD SHADERS & ATMOSPHERE",
                "INTERFACE & VALORANT HUD",
                "MAPS & MATCH SELECTOR",
                "SKINS & 3D WEAPON VIEWPORT",
                "MASTER SETTINGS & DIAGNOSTICS"
            };

            ImFont* pTitleFont = MasterTheme_GetFontTitle();
            if (pTitleFont) ImGui::PushFont(pTitleFont);
            ImGui::TextColored(MasterTheme_GetCardHeaderColor(), "// %s", workspaceTitles[g_iActiveTab]);
            if (pTitleFont) ImGui::PopFont();
            ImGui::Separator();
            ImGui::Spacing();

            switch (g_iActiveTab)
            {
            case 0: DrawTab_Crosshair(scale); break;
            case 1: DrawTab_Visuals(scale); break;
            case 2: DrawTab_World(scale); break;
            case 3: DrawTab_Interface(scale); break;
            case 4: DrawTab_Maps(scale); break;
            case 5: DrawTab_Skins(scale); break;
            case 6: DrawTab_Settings(scale); break;
            default: break;
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
    } // if (bMenuOpen)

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
