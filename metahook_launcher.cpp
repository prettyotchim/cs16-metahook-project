#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// Control IDs for Win32 GUI Dialog
#define ID_RADIO_LOCAL   1001
#define ID_RADIO_FRIEND  1002
#define ID_LABEL_IP      1003
#define ID_EDIT_IP       1004
#define ID_RADIO_MENU    1005
#define ID_BTN_LAUNCH    IDOK
#define ID_BTN_EXIT      IDCANCEL

struct LaunchDialogData {
    int selectedMode;
    char targetIp[256];
    char savedIp[256];
    int coreCount;
    DWORD_PTR clientMask;
    DWORD_PTR serverMask;
    HWND hEditIp;
};

// Forward declarations
void TrimWhitespace(char *str);
void ComputeDynamicAffinity(DWORD_PTR procMask, DWORD_PTR &clientMask, DWORD_PTR &serverMask, int &outCoreCount);
bool SafeSetProcessAffinity(HANDLE hProc, DWORD_PTR mask, DWORD_PTR fallbackMask);
bool IsProcessRunning(const char *processName, DWORD *outPid = NULL);
void KillProcessByName(const char *processName);
void ApplyAffinityToProcess(DWORD pid, DWORD_PTR mask, DWORD priority);
void EnsureProtonFonts(const char *modulePath);
void EnsureRehldsJunctions(const char *modulePath);
void GetSavedServerIp(const char *modulePath, char *outIp, size_t maxLen);
void SaveServerIp(const char *modulePath, const char *ip);
int ShowLauncherGuiDialog(const char *modulePath, char *targetIp, size_t targetIpLen, const char *savedIp,
                          int coreCount, DWORD_PTR clientMask, DWORD_PTR serverMask);
int RunMode1_LocalGame(const char *modulePath, DWORD_PTR clientMask, DWORD_PTR serverMask, DWORD_PTR procMask, bool bDryRun = false);
int RunMode2_ConnectFriend(const char *modulePath, const char *targetIp, DWORD_PTR clientMask, DWORD_PTR procMask, bool bDryRun = false);
int RunMode3_MainMenu(const char *modulePath, DWORD_PTR clientMask, DWORD_PTR procMask, bool bDryRun = false);

// Helper: Trim leading and trailing whitespace / newlines
void TrimWhitespace(char *str) {
    if (!str) return;
    char *start = str;
    while (*start && (isspace((unsigned char)*start) || *start == '\r' || *start == '\n')) {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
    size_t len = strlen(str);
    while (len > 0 && (isspace((unsigned char)str[len - 1]) || str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}

// Dynamic hybrid-aware core topology discovery and affinity assignment
// On hybrid Intel CPUs (e.g., Core Ultra 7 255H), assigns ALL P-cores to Client
// (main GoldSrc thread + OpenGL driver worker threads + audio) and 4 separate E-cores to ReHLDS Server.
void ComputeDynamicAffinity(DWORD_PTR procMask, DWORD_PTR &clientMask, DWORD_PTR &serverMask, int &outCoreCount) {
    int coreIndices[64];
    int coreCount = 0;
    for (int i = 0; i < 64; i++) {
        if ((procMask >> i) & 1) {
            coreIndices[coreCount++] = i;
        }
    }

    outCoreCount = coreCount;
    clientMask = 0;
    serverMask = 0;

    if (coreCount <= 0) {
        clientMask = 1;
        serverMask = 1;
        return;
    }

    // Attempt Windows 10/11 hybrid P-core/E-core topology discovery via GetSystemCpuSetInformation
    typedef BOOL (WINAPI *PFN_GetSystemCpuSetInformation)(void*, ULONG, PULONG, HANDLE, ULONG);
    HMODULE hKernel = GetModuleHandleA("kernel32.dll");
    PFN_GetSystemCpuSetInformation pfnCpuSets = hKernel
        ? (PFN_GetSystemCpuSetInformation)GetProcAddress(hKernel, "GetSystemCpuSetInformation")
        : NULL;

    if (pfnCpuSets && coreCount >= 6) {
        ULONG bufLen = 0;
        pfnCpuSets(NULL, 0, &bufLen, NULL, 0);
        if (bufLen > 0 && bufLen < 65536) {
            unsigned char *buf = (unsigned char *)malloc(bufLen);
            if (buf) {
                if (pfnCpuSets(buf, bufLen, &bufLen, NULL, 0)) {
                    int lps[64];
                    unsigned char effs[64];
                    int found = 0;
                    unsigned char minEff = 255, maxEff = 0;
                    ULONG off = 0;
                    while (off + 20 <= bufLen) {
                        ULONG sz = *(ULONG *)(buf + off);
                        ULONG type = *(ULONG *)(buf + off + 4);
                        USHORT group = *(USHORT *)(buf + off + 12);
                        unsigned char lp = buf[off + 14];
                        unsigned char eff = buf[off + 18];
                        if (sz == 0) break;
                        if (type == 0 && group == 0 && lp < 64 && ((procMask >> lp) & 1) && found < 64) {
                            lps[found] = lp;
                            effs[found] = eff;
                            if (eff < minEff) minEff = eff;
                            if (eff > maxEff) maxEff = eff;
                            found++;
                        }
                        off += sz;
                    }
                    if (maxEff > minEff && found >= 6) {
                        DWORD_PTR pMask = 0;
                        DWORD_PTR eMask = 0;
                        int eAssigned = 0;
                        for (int i = 0; i < found; i++) {
                            if (effs[i] == maxEff) {
                                pMask |= ((DWORD_PTR)1 << lps[i]);
                            } else if (eAssigned < 4) {
                                eMask |= ((DWORD_PTR)1 << lps[i]);
                                eAssigned++;
                            }
                        }
                        if (pMask != 0 && eMask != 0) {
                            clientMask = pMask;
                            serverMask = eMask;
                            free(buf);
                            return;
                        }
                    }
                }
                free(buf);
            }
        }
    }

    if (coreCount <= 2) {
        // 1 or 2 cores: client and server share all available cores to avoid CPU starvation
        clientMask = procMask;
        serverMask = procMask;
    } else if (coreCount == 3 || coreCount == 4) {
        // 3-4 cores: clean 50/50 partition
        for (int i = 0; i < 2; i++) {
            clientMask |= ((DWORD_PTR)1 << coreIndices[i]);
        }
        for (int i = 2; i < coreCount; i++) {
            serverMask |= ((DWORD_PTR)1 << coreIndices[i]);
        }
    } else if (coreCount >= 5 && coreCount <= 7) {
        // 5-7 cores: client gets first 3 cores (game + OpenGL driver); server gets remaining
        for (int i = 0; i < 3; i++) {
            clientMask |= ((DWORD_PTR)1 << coreIndices[i]);
        }
        for (int i = 3; i < coreCount; i++) {
            serverMask |= ((DWORD_PTR)1 << coreIndices[i]);
        }
    } else {
        // 8+ homogeneous cores: client gets 4 cores (0..3); server gets 4 separate cores (4..7)
        for (int i = 0; i < 4; i++) {
            clientMask |= ((DWORD_PTR)1 << coreIndices[i]);
        }
        for (int i = 4; i < 8; i++) {
            serverMask |= ((DWORD_PTR)1 << coreIndices[i]);
        }
    }
}

bool SafeSetProcessAffinity(HANDLE hProc, DWORD_PTR mask, DWORD_PTR fallbackMask) {
    if (!SetProcessAffinityMask(hProc, mask)) {
        if (fallbackMask != 0 && fallbackMask != mask) {
            return SetProcessAffinityMask(hProc, fallbackMask) != 0;
        }
        return false;
    }
    return true;
}

bool IsProcessRunning(const char *processName, DWORD *outPid) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(pe);
    bool found = false;

    if (Process32First(hSnap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, processName) == 0) {
                if (outPid) *outPid = pe.th32ProcessID;
                found = true;
                break;
            }
        } while (Process32Next(hSnap, &pe));
    }

    CloseHandle(hSnap);
    return found;
}

void KillProcessByName(const char *processName) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(pe);

    if (Process32First(hSnap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, processName) == 0) {
                HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hProc) {
                    TerminateProcess(hProc, 0);
                    CloseHandle(hProc);
                }
            }
        } while (Process32Next(hSnap, &pe));
    }

    CloseHandle(hSnap);
}

void ApplyAffinityToProcess(DWORD pid, DWORD_PTR mask, DWORD priority) {
    HANDLE hProc = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (hProc) {
        SafeSetProcessAffinity(hProc, mask, 0);
        SetPriorityClass(hProc, priority);
        CloseHandle(hProc);
    }
}

void EnsureProtonFonts(const char *modulePath) {
    HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
    bool bIsWine = false;
    if (hNtdll && GetProcAddress(hNtdll, "wine_get_version") != NULL) {
        bIsWine = true;
    }

    char winFontsDir[MAX_PATH];
    if (GetWindowsDirectoryA(winFontsDir, MAX_PATH) == 0) {
        strcpy(winFontsDir, "C:\\Windows");
    }
    strcat(winFontsDir, "\\Fonts");

    char targetFont[MAX_PATH];
    snprintf(targetFont, sizeof(targetFont), "%s\\segoeui.ttf", winFontsDir);

    DWORD attrib = GetFileAttributesA(targetFont);
    if (bIsWine || attrib == INVALID_FILE_ATTRIBUTES) {
        const char *fontFiles[] = {
            "segoeui.ttf",
            "segoeuib.ttf",
            "seguisb.ttf",
            "segoeuii.ttf",
            "segoeuil.ttf",
            "segoeuisl.ttf",
            "segoeuiz.ttf",
            "seguisbi.ttf"
        };
        for (size_t i = 0; i < sizeof(fontFiles) / sizeof(fontFiles[0]); i++) {
            char srcPath[MAX_PATH];
            char dstPath[MAX_PATH];
            snprintf(srcPath, sizeof(srcPath), "%s\\cstrike\\fonts\\%s", modulePath, fontFiles[i]);
            snprintf(dstPath, sizeof(dstPath), "%s\\%s", winFontsDir, fontFiles[i]);
            if (GetFileAttributesA(srcPath) != INVALID_FILE_ATTRIBUTES) {
                if (GetFileAttributesA(dstPath) == INVALID_FILE_ATTRIBUTES) {
                    CopyFileA(srcPath, dstPath, FALSE);
                }
            }
        }
    }
}

void EnsureRehldsJunctions(const char *modulePath) {
    char rehldsDir[MAX_PATH];
    snprintf(rehldsDir, sizeof(rehldsDir), "%s\\rehlds_server", modulePath);
    DWORD attr = GetFileAttributesA(rehldsDir);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return;
    }

    typedef BOOLEAN (WINAPI *pfnCreateSymbolicLinkA)(LPCSTR, LPCSTR, DWORD);
    pfnCreateSymbolicLinkA pCreateSymLink = (pfnCreateSymbolicLinkA)GetProcAddress(
        GetModuleHandleA("kernel32.dll"), "CreateSymbolicLinkA");

    char cstrikeTarget[MAX_PATH];
    snprintf(cstrikeTarget, sizeof(cstrikeTarget), "%s\\cstrike", modulePath);
    char rehldsCstrike[MAX_PATH];
    snprintf(rehldsCstrike, sizeof(rehldsCstrike), "%s\\rehlds_server\\cstrike", modulePath);
    if (GetFileAttributesA(rehldsCstrike) == INVALID_FILE_ATTRIBUTES) {
        bool symlinkOk = false;
        if (pCreateSymLink) {
            // SYMBOLIC_LINK_FLAG_DIRECTORY = 0x1, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE = 0x2
            if (pCreateSymLink(rehldsCstrike, "..\\cstrike", 0x1 | 0x2) ||
                pCreateSymLink(rehldsCstrike, cstrikeTarget, 0x1 | 0x2)) {
                symlinkOk = true;
            }
        }
        if (!symlinkOk && GetFileAttributesA(rehldsCstrike) == INVALID_FILE_ATTRIBUTES) {
            char cmd[MAX_PATH * 3];
            snprintf(cmd, sizeof(cmd), "cmd.exe /c mklink /J \"%s\\rehlds_server\\cstrike\" \"%s\\cstrike\"", modulePath, modulePath);
            system(cmd);
        }
    }

    char valveTarget[MAX_PATH];
    snprintf(valveTarget, sizeof(valveTarget), "%s\\valve", modulePath);
    char rehldsValve[MAX_PATH];
    snprintf(rehldsValve, sizeof(rehldsValve), "%s\\rehlds_server\\valve", modulePath);
    if (GetFileAttributesA(rehldsValve) == INVALID_FILE_ATTRIBUTES) {
        bool symlinkOk = false;
        if (pCreateSymLink) {
            if (pCreateSymLink(rehldsValve, "..\\valve", 0x1 | 0x2) ||
                pCreateSymLink(rehldsValve, valveTarget, 0x1 | 0x2)) {
                symlinkOk = true;
            }
        }
        if (!symlinkOk && GetFileAttributesA(rehldsValve) == INVALID_FILE_ATTRIBUTES) {
            char cmd[MAX_PATH * 3];
            snprintf(cmd, sizeof(cmd), "cmd.exe /c mklink /J \"%s\\rehlds_server\\valve\" \"%s\\valve\"", modulePath, modulePath);
            system(cmd);
        }
    }

    char steamAppId[MAX_PATH];
    snprintf(steamAppId, sizeof(steamAppId), "%s\\rehlds_server\\steam_appid.txt", modulePath);
    if (GetFileAttributesA(steamAppId) == INVALID_FILE_ATTRIBUTES) {
        FILE *f = fopen(steamAppId, "w");
        if (f) {
            fprintf(f, "10\n");
            fclose(f);
        }
    }
}

void GetSavedServerIp(const char *modulePath, char *outIp, size_t maxLen) {
    char filePath[MAX_PATH];
    snprintf(filePath, sizeof(filePath), "%s\\server_ip.txt", modulePath);
    outIp[0] = '\0';
    FILE *f = fopen(filePath, "r");
    if (f) {
        if (fgets(outIp, (int)maxLen, f)) {
            TrimWhitespace(outIp);
        }
        fclose(f);
    }
    if (outIp[0] == '\0') {
        strncpy(outIp, "127.0.0.1:27015", maxLen - 1);
        outIp[maxLen - 1] = '\0';
    }
}

void SaveServerIp(const char *modulePath, const char *ip) {
    if (!ip) return;
    char cleanIp[256];
    strncpy(cleanIp, ip, sizeof(cleanIp) - 1);
    cleanIp[sizeof(cleanIp) - 1] = '\0';
    TrimWhitespace(cleanIp);
    if (cleanIp[0] == '\0') return;

    char filePath[MAX_PATH];
    snprintf(filePath, sizeof(filePath), "%s\\server_ip.txt", modulePath);
    FILE *f = fopen(filePath, "w");
    if (f) {
        fprintf(f, "%s\n", cleanIp);
        fclose(f);
    }
}

// Window Procedure for Native Win32 Launcher GUI Dialog
static LRESULT CALLBACK LaunchDialogWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    LaunchDialogData *pData = (LaunchDialogData*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);

    switch (uMsg) {
    case WM_CREATE: {
        CREATESTRUCTW *pcs = (CREATESTRUCTW*)lParam;
        pData = (LaunchDialogData*)pcs->lpCreateParams;
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)pData);

        HFONT hGuiFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        HWND hTitle = CreateWindowExW(0, L"STATIC", L"Counter-Strike 1.6 MetaHook HD",
            WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 16, 440, 24, hWnd, NULL, pcs->hInstance, NULL);

        char szTopology[256];
        snprintf(szTopology, sizeof(szTopology), "Доступно ядер CPU: %d  |  Client Mask: 0x%04IX  |  Server Mask: 0x%04IX",
            pData->coreCount, pData->clientMask, pData->serverMask);
        wchar_t wTopology[256] = {0};
        MultiByteToWideChar(CP_UTF8, 0, szTopology, -1, wTopology, 256);
        HWND hSubtitle = CreateWindowExW(0, L"STATIC", wTopology,
            WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 42, 440, 18, hWnd, NULL, pcs->hInstance, NULL);

        HWND hGroup = CreateWindowExW(0, L"BUTTON", L"Режимы запуска",
            WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 16, 66, 452, 178, hWnd, NULL, pcs->hInstance, NULL);

        HWND hRadio1 = CreateWindowExW(0, L"BUTTON", L"1. Одиночная игра с ботами (Локальный ReHLDS 27016 + MetaHookSv)",
            WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 32, 90, 420, 24, hWnd, (HMENU)ID_RADIO_LOCAL, pcs->hInstance, NULL);

        HWND hRadio2 = CreateWindowExW(0, L"BUTTON", L"2. Подключение к серверу друга (+connect IP:Port)",
            WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON, 32, 120, 420, 24, hWnd, (HMENU)ID_RADIO_FRIEND, pcs->hInstance, NULL);

        HWND hRadio3 = CreateWindowExW(0, L"BUTTON", L"3. Главное меню (только клиент)",
            WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON, 32, 184, 420, 24, hWnd, (HMENU)ID_RADIO_MENU, pcs->hInstance, NULL);

        HWND hLblIp = CreateWindowExW(0, L"STATIC", L"Адрес сервера:",
            WS_CHILD | WS_VISIBLE | WS_GROUP | SS_LEFT, 54, 150, 100, 20, hWnd, (HMENU)ID_LABEL_IP, pcs->hInstance, NULL);

        wchar_t wSavedIp[256] = {0};
        MultiByteToWideChar(CP_UTF8, 0, pData->savedIp, -1, wSavedIp, 256);
        HWND hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", wSavedIp,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 158, 148, 220, 24, hWnd, (HMENU)ID_EDIT_IP, pcs->hInstance, NULL);
        pData->hEditIp = hEdit;

        HWND hBtnLaunch = CreateWindowExW(0, L"BUTTON", L"Играть",
            WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP, 240, 260, 110, 32, hWnd, (HMENU)ID_BTN_LAUNCH, pcs->hInstance, NULL);

        HWND hBtnExit = CreateWindowExW(0, L"BUTTON", L"Выход",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 358, 260, 110, 32, hWnd, (HMENU)ID_BTN_EXIT, pcs->hInstance, NULL);

        HWND controls[] = { hTitle, hSubtitle, hGroup, hRadio1, hRadio2, hLblIp, hEdit, hRadio3, hBtnLaunch, hBtnExit };
        for (size_t i = 0; i < sizeof(controls) / sizeof(controls[0]); i++) {
            if (controls[i]) SendMessageW(controls[i], WM_SETFONT, (WPARAM)hGuiFont, TRUE);
        }

        CheckRadioButton(hWnd, ID_RADIO_LOCAL, ID_RADIO_MENU, ID_RADIO_LOCAL);
        EnableWindow(hEdit, FALSE);
        return 0;
    }

    case WM_COMMAND: {
        WORD id = LOWORD(wParam);
        if (id == ID_RADIO_LOCAL || id == ID_RADIO_MENU) {
            CheckRadioButton(hWnd, ID_RADIO_LOCAL, ID_RADIO_MENU, id);
            if (pData && pData->hEditIp) EnableWindow(pData->hEditIp, FALSE);
        } else if (id == ID_RADIO_FRIEND) {
            CheckRadioButton(hWnd, ID_RADIO_LOCAL, ID_RADIO_MENU, id);
            if (pData && pData->hEditIp) {
                EnableWindow(pData->hEditIp, TRUE);
                if ((GetKeyState(VK_LBUTTON) & 0x8000) != 0) {
                    SetFocus(pData->hEditIp);
                }
            }
        } else if (id == ID_BTN_LAUNCH) {
            if (IsDlgButtonChecked(hWnd, ID_RADIO_LOCAL) == BST_CHECKED) {
                pData->selectedMode = 1;
            } else if (IsDlgButtonChecked(hWnd, ID_RADIO_FRIEND) == BST_CHECKED) {
                pData->selectedMode = 2;
                if (pData->hEditIp) {
                    wchar_t wBuf[256] = {0};
                    GetWindowTextW(pData->hEditIp, wBuf, 256);
                    char utf8Buf[256] = {0};
                    WideCharToMultiByte(CP_UTF8, 0, wBuf, -1, utf8Buf, sizeof(utf8Buf), NULL, NULL);
                    TrimWhitespace(utf8Buf);
                    if (utf8Buf[0] != '\0') {
                        strncpy(pData->targetIp, utf8Buf, sizeof(pData->targetIp) - 1);
                    } else {
                        strncpy(pData->targetIp, pData->savedIp, sizeof(pData->targetIp) - 1);
                    }
                }
            } else if (IsDlgButtonChecked(hWnd, ID_RADIO_MENU) == BST_CHECKED) {
                pData->selectedMode = 3;
            }
            DestroyWindow(hWnd);
        } else if (id == ID_BTN_EXIT) {
            pData->selectedMode = 0;
            DestroyWindow(hWnd);
        }
        return 0;
    }

    case DM_GETDEFID:
        return MAKELRESULT(ID_BTN_LAUNCH, DC_HASDEFID);

    case WM_CLOSE:
        if (pData) pData->selectedMode = 0;
        DestroyWindow(hWnd);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

int ShowLauncherGuiDialog(const char *modulePath, char *targetIp, size_t targetIpLen, const char *savedIp,
                          int coreCount, DWORD_PTR clientMask, DWORD_PTR serverMask) {
    (void)modulePath;
    HINSTANCE hInstance = GetModuleHandleA(NULL);
    const wchar_t CLASS_NAME[] = L"CS16LauncherDialogClass";

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = LaunchDialogWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassExW(&wc);

    LaunchDialogData data;
    ZeroMemory(&data, sizeof(data));
    data.selectedMode = 0;
    data.coreCount = coreCount;
    data.clientMask = clientMask;
    data.serverMask = serverMask;
    strncpy(data.savedIp, savedIp, sizeof(data.savedIp) - 1);
    data.targetIp[0] = '\0';

    RECT rc = { 0, 0, 484, 304 };
    AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    int winWidth = rc.right - rc.left;
    int winHeight = rc.bottom - rc.top;
    int posX = (GetSystemMetrics(SM_CXSCREEN) - winWidth) / 2;
    int posY = (GetSystemMetrics(SM_CYSCREEN) - winHeight) / 2;

    HWND hWnd = CreateWindowExW(
        0,
        CLASS_NAME,
        L"Counter-Strike 1.6 MetaHook HD — Режим запуска",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
        posX, posY, winWidth, winHeight,
        NULL, NULL, hInstance, &data
    );

    if (!hWnd) return 0;

    ShowWindow(hWnd, SW_SHOW);
    SetForegroundWindow(hWnd);
    UpdateWindow(hWnd);
    HWND hRadioFocus = GetDlgItem(hWnd, ID_RADIO_LOCAL);
    if (hRadioFocus) SetFocus(hRadioFocus);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(hWnd, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UnregisterClassW(CLASS_NAME, hInstance);

    if (data.selectedMode == 2 && data.targetIp[0] != '\0') {
        strncpy(targetIp, data.targetIp, targetIpLen - 1);
        targetIp[targetIpLen - 1] = '\0';
    }

    return data.selectedMode;
}

int RunMode1_LocalGame(const char *modulePath, DWORD_PTR clientMask, DWORD_PTR serverMask, DWORD_PTR procMask, bool bDryRun) {
    if (bDryRun) {
        printf("[Dry-Run] Mode 1: Local game configured (ClientMask: 0x%04IX, ServerMask: 0x%04IX).\n", clientMask, serverMask);
        return 0;
    }
    printf("\n[Режим 1] Запуск одиночной игры в 2 процесса...\n");
    printf("[1/5] Проверка окружения ReHLDS и шрифтов...\n");
    EnsureRehldsJunctions(modulePath);
    EnsureProtonFonts(modulePath);

    printf("[2/5] Очистка предыдущих процессов игры...\n");
    KillProcessByName("hlds.exe");
    KillProcessByName("metahook.exe");
    KillProcessByName("hl.exe");
    Sleep(300);

    printf("[3/5] Запуск локального сервера ReHLDS (порт 27016, YaPB боты)...\n");
    STARTUPINFOA siHlds;
    PROCESS_INFORMATION piHlds;
    ZeroMemory(&siHlds, sizeof(siHlds));
    siHlds.cb = sizeof(siHlds);
    siHlds.dwFlags = STARTF_USESHOWWINDOW;
    siHlds.wShowWindow = SW_HIDE;
    ZeroMemory(&piHlds, sizeof(piHlds));

    char szHldsCmd[] = "rehlds_server\\hlds.exe -game cstrike -console -noipx -insecure +ip 0.0.0.0 +port 27016 +maxplayers 20 +map de_dust2 +sys_ticrate 1000 +sv_rehlds_stringcmdrate_max_burst 5000 +sv_rehlds_stringcmdrate_max_avg 2000 +sv_rehlds_stringcmdrate_burst_punish -1 +sv_rehlds_stringcmdrate_avg_punish -1 +sv_rehlds_movecmdrate_max_burst 5000 +sv_rehlds_movecmdrate_max_avg 2000 +sv_rehlds_movecmdrate_burst_punish -1 +sv_rehlds_movecmdrate_avg_punish -1";
    char szServerDir[MAX_PATH];
    snprintf(szServerDir, sizeof(szServerDir), "%s\\rehlds_server", modulePath);

    BOOL bServerStarted = CreateProcessA(
        NULL,
        szHldsCmd,
        NULL,
        NULL,
        FALSE,
        CREATE_NO_WINDOW | ABOVE_NORMAL_PRIORITY_CLASS,
        NULL,
        szServerDir,
        &siHlds,
        &piHlds
    );

    if (!bServerStarted) {
        printf("[ОШИБКА] Не удалось запустить rehlds_server\\hlds.exe! Код ошибки: %lu\n", GetLastError());
        MessageBoxW(NULL, L"Не удалось запустить hlds.exe (ReHLDS)!", L"Ошибка MetaHook Launcher", MB_OK | MB_ICONERROR);
        return 1;
    }

    SafeSetProcessAffinity(piHlds.hProcess, serverMask, procMask);
    SetPriorityClass(piHlds.hProcess, ABOVE_NORMAL_PRIORITY_CLASS);
    printf("        Сервер успешно запущен (PID %lu, Affinity: 0x%IX, Priority: ABOVE_NORMAL)\n", piHlds.dwProcessId, serverMask);

    printf("[4/5] Инициализация сокета сервера (ожидание до 3.5 сек)...\n");
    bool hldsCrashed = false;
    DWORD hldsExitCode = 0;
    for (int waitMs = 0; waitMs < 3500; waitMs += 250) {
        DWORD wr = WaitForSingleObject(piHlds.hProcess, 250);
        if (wr == WAIT_OBJECT_0) {
            GetExitCodeProcess(piHlds.hProcess, &hldsExitCode);
            hldsCrashed = true;
            break;
        }
    }
    if (hldsCrashed) {
        printf("[ОШИБКА] Сервер hlds.exe завершился до запуска клиента (код выхода: %lu)!\n", hldsExitCode);
        MessageBoxW(NULL, L"Локальный сервер ReHLDS (hlds.exe) неожиданно завершился при старте!", L"Ошибка MetaHook Launcher", MB_OK | MB_ICONERROR);
        CloseHandle(piHlds.hThread);
        CloseHandle(piHlds.hProcess);
        return 1;
    }

    printf("[5/5] Запуск клиента MetaHookSv (+connect 127.0.0.1:27016)...\n");
    STARTUPINFOA siMeta;
    PROCESS_INFORMATION piMeta;
    ZeroMemory(&siMeta, sizeof(siMeta));
    siMeta.cb = sizeof(siMeta);
    ZeroMemory(&piMeta, sizeof(piMeta));

    char szMetaCmd[] = "metahook.exe -gl -insecure -game cstrike +connect 127.0.0.1:27016";

    BOOL bClientStarted = CreateProcessA(
        NULL,
        szMetaCmd,
        NULL,
        NULL,
        FALSE,
        HIGH_PRIORITY_CLASS,
        NULL,
        NULL,
        &siMeta,
        &piMeta
    );

    if (bClientStarted) {
        SafeSetProcessAffinity(piMeta.hProcess, clientMask, procMask);
        SetPriorityClass(piMeta.hProcess, HIGH_PRIORITY_CLASS);
        CloseHandle(piMeta.hThread);
        printf("        Клиент запущен (Affinity: 0x%IX, Priority: HIGH)\n", clientMask);
    } else {
        printf("[ОШИБКА] Не удалось запустить metahook.exe!\n");
        MessageBoxW(NULL, L"Не удалось запустить metahook.exe!", L"Ошибка MetaHook Launcher", MB_OK | MB_ICONERROR);
        TerminateProcess(piHlds.hProcess, 0);
        CloseHandle(piHlds.hThread);
        CloseHandle(piHlds.hProcess);
        return 1;
    }

    printf("\n>>> Игра запущена. Сервер работает в фоновом режиме.\n");
    printf(">>> Ожидание завершения игры...\n");

    // Wait directly on metahook.exe process (eliminates 45-second sleep polling loop)
    WaitForSingleObject(piMeta.hProcess, INFINITE);
    CloseHandle(piMeta.hProcess);
    printf("\nПроцесс metahook.exe завершён (игрок вышел из игры).\n");

    printf("[Очистка] Остановка фонового сервера ReHLDS...\n");
    TerminateProcess(piHlds.hProcess, 0);
    CloseHandle(piHlds.hThread);
    CloseHandle(piHlds.hProcess);
    KillProcessByName("hlds.exe");
    printf("[Завершено] Все процессы успешно остановлены.\n");

    return 0;
}

int RunMode2_ConnectFriend(const char *modulePath, const char *targetIp, DWORD_PTR clientMask, DWORD_PTR procMask, bool bDryRun) {
    if (bDryRun) {
        printf("[Dry-Run] Mode 2: Connect friend target %s (ClientMask: 0x%04IX).\n", targetIp, clientMask);
        return 0;
    }
    printf("\n[Режим 2] Подключение к серверу друга (+connect %s)...\n", targetIp);
    EnsureProtonFonts(modulePath);

    KillProcessByName("metahook.exe");
    KillProcessByName("hl.exe");
    Sleep(300);

    STARTUPINFOA siMeta;
    PROCESS_INFORMATION piMeta;
    ZeroMemory(&siMeta, sizeof(siMeta));
    siMeta.cb = sizeof(siMeta);
    ZeroMemory(&piMeta, sizeof(piMeta));

    char szMetaCmd[512];
    snprintf(szMetaCmd, sizeof(szMetaCmd), "metahook.exe -gl -insecure -game cstrike +connect %s", targetIp);

    BOOL bClientStarted = CreateProcessA(
        NULL,
        szMetaCmd,
        NULL,
        NULL,
        FALSE,
        HIGH_PRIORITY_CLASS,
        NULL,
        NULL,
        &siMeta,
        &piMeta
    );

    if (!bClientStarted) {
        printf("[ОШИБКА] Не удалось запустить metahook.exe!\n");
        MessageBoxW(NULL, L"Не удалось запустить metahook.exe!", L"Ошибка MetaHook Launcher", MB_OK | MB_ICONERROR);
        return 1;
    }

    SafeSetProcessAffinity(piMeta.hProcess, clientMask, procMask);
    SetPriorityClass(piMeta.hProcess, HIGH_PRIORITY_CLASS);
    CloseHandle(piMeta.hThread);

    printf(">>> Клиент запущен. Подключение к %s...\n", targetIp);
    printf(">>> Ожидание завершения игры...\n");

    // Wait directly on metahook.exe process (eliminates 45-second sleep polling loop)
    WaitForSingleObject(piMeta.hProcess, INFINITE);
    CloseHandle(piMeta.hProcess);

    printf("[Завершено] Клиент закрыт.\n");
    return 0;
}

int RunMode3_MainMenu(const char *modulePath, DWORD_PTR clientMask, DWORD_PTR procMask, bool bDryRun) {
    if (bDryRun) {
        printf("[Dry-Run] Mode 3: Main menu client (ClientMask: 0x%04IX).\n", clientMask);
        return 0;
    }
    printf("\n[Режим 3] Запуск клиента (Главное меню)...\n");
    EnsureProtonFonts(modulePath);

    KillProcessByName("metahook.exe");
    KillProcessByName("hl.exe");
    Sleep(300);

    STARTUPINFOA siMeta;
    PROCESS_INFORMATION piMeta;
    ZeroMemory(&siMeta, sizeof(siMeta));
    siMeta.cb = sizeof(siMeta);
    ZeroMemory(&piMeta, sizeof(piMeta));

    char szMetaCmd[] = "metahook.exe -gl -insecure -game cstrike";

    BOOL bClientStarted = CreateProcessA(
        NULL,
        szMetaCmd,
        NULL,
        NULL,
        FALSE,
        HIGH_PRIORITY_CLASS,
        NULL,
        NULL,
        &siMeta,
        &piMeta
    );

    if (!bClientStarted) {
        printf("[ОШИБКА] Не удалось запустить metahook.exe!\n");
        MessageBoxW(NULL, L"Не удалось запустить metahook.exe!", L"Ошибка MetaHook Launcher", MB_OK | MB_ICONERROR);
        return 1;
    }

    SafeSetProcessAffinity(piMeta.hProcess, clientMask, procMask);
    SetPriorityClass(piMeta.hProcess, HIGH_PRIORITY_CLASS);
    CloseHandle(piMeta.hThread);

    printf(">>> Клиент запущен. Переход в главное меню...\n");
    printf(">>> Ожидание завершения игры...\n");

    // Wait directly on metahook.exe process (eliminates 45-second sleep polling loop)
    WaitForSingleObject(piMeta.hProcess, INFINITE);
    CloseHandle(piMeta.hProcess);

    printf("[Завершено] Клиент закрыт.\n");
    return 0;
}

int main(int argc, char *argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    // 1. Устанавливаем рабочую папку
    char szModulePath[MAX_PATH];
    GetModuleFileNameA(NULL, szModulePath, MAX_PATH);
    char *pLastSlash = strrchr(szModulePath, '\\');
    if (pLastSlash) {
        *pLastSlash = '\0';
        SetCurrentDirectoryA(szModulePath);
    }

    // 2. Расчет динамической топологии ядер процессора
    DWORD_PTR procMask = 0, sysMask = 0;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &procMask, &sysMask) || procMask == 0) {
        procMask = 0xFF;
    }

    DWORD_PTR clientMask = 0, serverMask = 0;
    int coreCount = 0;
    ComputeDynamicAffinity(procMask, clientMask, serverMask, coreCount);

    // 3. Анализ аргументов командной строки
    int selectedMode = 0;
    char targetIp[256] = "";
    bool bDryRun = false;
    bool bForceGui = false;

    for (int i = 1; i < argc; i++) {
        if (_stricmp(argv[i], "-local") == 0 || _stricmp(argv[i], "1") == 0) {
            selectedMode = 1;
        } else if (_stricmp(argv[i], "-connect") == 0 || _stricmp(argv[i], "2") == 0) {
            selectedMode = 2;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                strncpy(targetIp, argv[++i], sizeof(targetIp) - 1);
                TrimWhitespace(targetIp);
            }
        } else if (_stricmp(argv[i], "-menu") == 0 || _stricmp(argv[i], "3") == 0) {
            selectedMode = 3;
        } else if (_stricmp(argv[i], "-gui") == 0 || _stricmp(argv[i], "--gui") == 0) {
            bForceGui = true;
        } else if (_stricmp(argv[i], "-dry-run") == 0) {
            bDryRun = true;
        } else if (_stricmp(argv[i], "-print-affinity") == 0) {
            printf("%IX %IX\n", clientMask, serverMask);
            return 0;
        } else if (_stricmp(argv[i], "-set-ip") == 0 || _stricmp(argv[i], "-save-ip") == 0) {
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                SaveServerIp(szModulePath, argv[++i]);
                printf("Saved server IP: %s\n", argv[i]);
                return 0;
            }
        } else if (_stricmp(argv[i], "-help") == 0 || _stricmp(argv[i], "--help") == 0 || _stricmp(argv[i], "/?") == 0) {
            printf("Counter-Strike 1.6 MetaHook HD Launcher\n");
            printf("Использование:\n");
            printf("  metahook_launcher.exe              Интерактивное меню выбора режима\n");
            printf("  metahook_launcher.exe -gui         Режим выбора в окне (Win32 GUI)\n");
            printf("  metahook_launcher.exe -local       Режим 1: 2-процессная игра с ботами\n");
            printf("  metahook_launcher.exe -connect IP  Режим 2: Подключение к серверу друга\n");
            printf("  metahook_launcher.exe -menu        Режим 3: Главное меню клиента\n");
            printf("  metahook_launcher.exe -dry-run     Тестовый запуск без порождения процессов\n");
            return 0;
        }
    }

    char savedIp[256];
    GetSavedServerIp(szModulePath, savedIp, sizeof(savedIp));

    // 4. Если режим не задан через CLI, проверяем интерактивность stdin и Win32 GUI fallback
    if (selectedMode == 0) {
        DWORD consoleMode = 0;
        HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
        bool isCharStdin = (hIn != INVALID_HANDLE_VALUE && hIn != NULL &&
                            GetFileType(hIn) == FILE_TYPE_CHAR &&
                            GetConsoleMode(hIn, &consoleMode) != 0);

        HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
        bool bIsWine = (hNtdll && GetProcAddress(hNtdll, "wine_get_version") != NULL);
        bool bHasSteamEnv = (getenv("SteamAppId") != NULL || getenv("SteamGameId") != NULL ||
                             getenv("STEAM_COMPAT_DATA_PATH") != NULL);
        bool isInteractive = isCharStdin && !(bIsWine && bHasSteamEnv);

        if (bForceGui || !isInteractive) {
            // Explicit -gui or non-interactive console (Steam on Windows/Linux Proton, closed pipe)
            if (!bDryRun) {
                HWND hCon = GetConsoleWindow();
                DWORD pids[2] = {0, 0};
                if (hCon && GetConsoleProcessList(pids, 2) <= 1) {
                    ShowWindow(hCon, SW_HIDE);
                }
            }
            selectedMode = ShowLauncherGuiDialog(szModulePath, targetIp, sizeof(targetIp), savedIp,
                                                 coreCount, clientMask, serverMask);
            if (selectedMode == 0) {
                return 0; // User clicked Exit or closed dialog
            }
        } else {
            // Interactive console TTY (CMD, PowerShell, terminal)
            printf("================================================================\n");
            printf("          Counter-Strike 1.6 MetaHook HD Launcher\n");
            printf("================================================================\n");
            printf(" Доступно ядер CPU: %d | Client Mask: 0x%04IX | Server Mask: 0x%04IX\n",
                   coreCount, clientMask, serverMask);
            printf("----------------------------------------------------------------\n");
            printf(" [1] Одиночная игра с ботами (Локальный ReHLDS 27016 + MetaHookSv)\n");
            printf(" [2] Подключение к серверу друга (+connect IP:Port)\n");
            printf(" [3] Главное меню (только клиент)\n");
            printf(" [4] Выход\n");
            printf("----------------------------------------------------------------\n");
            printf(" Выберите режим [1-4] (по умолчанию 1): ");

            char inputBuf[128] = "";
            if (fgets(inputBuf, sizeof(inputBuf), stdin)) {
                TrimWhitespace(inputBuf);
                if (inputBuf[0] == '\0' || strcmp(inputBuf, "1") == 0) {
                    selectedMode = 1;
                } else if (strcmp(inputBuf, "2") == 0) {
                    selectedMode = 2;
                } else if (strcmp(inputBuf, "3") == 0) {
                    selectedMode = 3;
                } else if (strcmp(inputBuf, "4") == 0) {
                    printf("Выход.\n");
                    return 0;
                } else {
                    printf("Неверный ввод, выбран режим 1 по умолчанию.\n");
                    selectedMode = 1;
                }
            } else {
                // Unexpected stdin EOF (e.g. Wine/Proton pseudo-console) -> Win32 GUI fallback
                if (!bDryRun) {
                    HWND hCon = GetConsoleWindow();
                    DWORD pids[2] = {0, 0};
                    if (hCon && GetConsoleProcessList(pids, 2) <= 1) {
                        ShowWindow(hCon, SW_HIDE);
                    }
                }
                selectedMode = ShowLauncherGuiDialog(szModulePath, targetIp, sizeof(targetIp), savedIp,
                                                     coreCount, clientMask, serverMask);
                if (selectedMode == 0) {
                    return 0;
                }
            }
        }
    }

    // 5. Обработка выбранного режима
    if (selectedMode == 1) {
        return RunMode1_LocalGame(szModulePath, clientMask, serverMask, procMask, bDryRun);
    } else if (selectedMode == 2) {
        if (targetIp[0] == '\0') {
            printf(" Введите адрес сервера друга [по умолчанию %s]: ", savedIp);
            char ipBuf[256] = "";
            if (fgets(ipBuf, sizeof(ipBuf), stdin)) {
                TrimWhitespace(ipBuf);
                if (ipBuf[0] != '\0') {
                    strncpy(targetIp, ipBuf, sizeof(targetIp) - 1);
                } else {
                    strncpy(targetIp, savedIp, sizeof(targetIp) - 1);
                }
            } else {
                strncpy(targetIp, savedIp, sizeof(targetIp) - 1);
            }
        }
        SaveServerIp(szModulePath, targetIp);
        return RunMode2_ConnectFriend(szModulePath, targetIp, clientMask, procMask, bDryRun);
    } else if (selectedMode == 3) {
        return RunMode3_MainMenu(szModulePath, clientMask, procMask, bDryRun);
    }

    return 0;
}
