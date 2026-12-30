#include "master_demos.h"
#include "master_menu.h"
#include "plugins.h"

#include <metahook.h>
#include <cvardef.h>
#include <cdll_export.h>
#include <demo_api.h>
#include <net_api.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unordered_map>

// -----------------------------------------------------------------------------
// UTF-8 <-> UTF-16 helpers
// -----------------------------------------------------------------------------
std::wstring Demos_Utf8ToWide(const char* utf8)
{
    if (!utf8 || !utf8[0])
        return std::wstring();
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    UINT cp = CP_UTF8;
    if (len <= 0)
    {
        cp = CP_ACP;
        len = MultiByteToWideChar(cp, 0, utf8, -1, NULL, 0);
        if (len <= 0)
            return std::wstring();
    }
    std::wstring out((size_t)len, L'\0');
    MultiByteToWideChar(cp, 0, utf8, -1, &out[0], len);
    if (!out.empty() && out.back() == L'\0')
        out.pop_back();
    return out;
}

std::string Demos_WideToUtf8(const wchar_t* wide)
{
    if (!wide || !wide[0])
        return std::string();
    int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL);
    if (len <= 0)
        return std::string();
    std::string out((size_t)len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, &out[0], len, NULL, NULL);
    if (!out.empty() && out.back() == '\0')
        out.pop_back();
    return out;
}

void Demos_FormatBytes(uint64_t bytes, char* out, size_t outSize)
{
    if (!out || outSize == 0) return;
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    if (bytes >= (uint64_t)gb)
        snprintf(out, outSize, "%.2f %s", (double)bytes / gb, Loc("ГБ", "GB"));
    else if (bytes >= (uint64_t)mb)
        snprintf(out, outSize, "%.1f %s", (double)bytes / mb, Loc("МБ", "MB"));
    else if (bytes >= (uint64_t)kb)
        snprintf(out, outSize, "%.0f %s", (double)bytes / kb, Loc("КБ", "KB"));
    else
        snprintf(out, outSize, "%llu %s", (unsigned long long)bytes, Loc("Б", "B"));
}

void Demos_FormatDuration(float sec, char* out, size_t outSize)
{
    if (!out || outSize == 0) return;
    if (sec < 0.0f) sec = 0.0f;
    int total = (int)floorf(sec + 0.5f);
    int h = total / 3600;
    int m = (total % 3600) / 60;
    int s = total % 60;
    if (h > 0)
        snprintf(out, outSize, "%d:%02d:%02d", h, m, s);
    else
        snprintf(out, outSize, "%02d:%02d", m, s);
}

// -----------------------------------------------------------------------------
// Wine / Proton detection
// -----------------------------------------------------------------------------
static int s_iIsWine = -1;

bool Demos_IsRunningUnderWine(void)
{
    if (s_iIsWine < 0)
    {
        HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
        s_iIsWine = (hNtdll && GetProcAddress(hNtdll, "wine_get_version") != NULL) ? 1 : 0;
    }
    return s_iIsWine == 1;
}

// -----------------------------------------------------------------------------
// Safe CVar accessors
// -----------------------------------------------------------------------------
static float DemoCVarFloat(const char* name, float defVal)
{
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv) return cv->value;
    }
    return defVal;
}

static int DemoCVarInt(const char* name, int defVal)
{
    return (int)floorf(DemoCVarFloat(name, (float)defVal) + 0.5f);
}

static bool DemoCVarBool(const char* name, bool defVal)
{
    return DemoCVarFloat(name, defVal ? 1.0f : 0.0f) != 0.0f;
}

static const char* DemoCVarStr(const char* name, const char* defVal)
{
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv && cv->string) return cv->string;
    }
    return defVal ? defVal : "";
}

static void SetEngineCVarStr(const char* name, const char* val)
{
    if (!name || !val) return;
    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set((char*)name, (char*)val);
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv) cv->value = (float)atof(val);
    }
}

static void SendCmd(const char* cmd)
{
    if (gEngfuncs.pfnClientCmd && cmd && cmd[0])
        gEngfuncs.pfnClientCmd((char*)cmd);
}

// -----------------------------------------------------------------------------
// Path & filesystem helpers (Wide-char / UTF-8)
// -----------------------------------------------------------------------------
static std::wstring GetCwdWide(void)
{
    wchar_t buf[MAX_PATH * 2];
    DWORD len = GetCurrentDirectoryW((DWORD)(sizeof(buf) / sizeof(buf[0])), buf);
    if (len == 0 || len >= (DWORD)(sizeof(buf) / sizeof(buf[0])))
        return L".";
    while (len > 0 && (buf[len - 1] == L'\\' || buf[len - 1] == L'/'))
        buf[--len] = L'\0';
    return std::wstring(buf);
}

static std::string NormalizeDirUtf8(const std::string& raw)
{
    std::string s = raw;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '"'))
        s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '"'))
        s.pop_back();
    for (char& c : s)
        if (c == '/') c = '\\';
    while (s.size() > 3 && s.back() == '\\')
        s.pop_back();
    if (s.size() == 2 && s[1] == ':')
        s.push_back('\\');
    return s;
}

static std::wstring JoinWide(const std::wstring& a, const std::wstring& b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (a.back() == L'\\' || a.back() == L'/')
        return a + b;
    return a + L"\\" + b;
}

static std::string JoinUtf8(const std::string& a, const std::string& b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (a.back() == '\\' || a.back() == '/')
        return a + b;
    return a + "\\" + b;
}

static std::string GetParentDirUtf8(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos) return std::string();
    if (pos == 2 && path.size() >= 3 && path[1] == ':')
        return path.substr(0, 3);
    return path.substr(0, pos);
}

static std::string StripExtUtf8(const std::string& name)
{
    size_t dot = name.find_last_of('.');
    size_t sep = name.find_last_of("\\/");
    if (dot != std::string::npos && (sep == std::string::npos || dot > sep))
        return name.substr(0, dot);
    return name;
}

static std::string MetaPathForDemo(const std::string& demPath)
{
    return StripExtUtf8(demPath) + ".mmmeta";
}

static std::wstring GetCstrikeDirWide(void)
{
    return JoinWide(GetCwdWide(), L"cstrike");
}

std::string Demos_GetDefaultDir(void)
{
    return NormalizeDirUtf8(Demos_WideToUtf8(JoinWide(GetCstrikeDirWide(), L"demos").c_str()));
}

std::string Demos_GetResolvedDir(void)
{
    std::string cfg = NormalizeDirUtf8(DemoCVarStr("mm_demo_dir", ""));
    // Guard against legacy empty-string serialization bug that wrote dir=0 into master_menu.ini
    if (cfg.empty() || cfg == "0")
        return Demos_GetDefaultDir();

    // Relative path -> resolve against game root (Half-Life\)
    bool isAbs = (cfg.size() >= 3 && isalpha((unsigned char)cfg[0]) && cfg[1] == ':' && cfg[2] == '\\') ||
                 (cfg.size() >= 2 && cfg[0] == '\\' && cfg[1] == '\\');
    if (!isAbs)
        return NormalizeDirUtf8(Demos_WideToUtf8(JoinWide(GetCwdWide(), Demos_Utf8ToWide(cfg.c_str())).c_str()));
    return cfg;
}

bool Demos_EnsureDirExists(const std::string& dirUtf8)
{
    std::wstring wDir = Demos_Utf8ToWide(dirUtf8.c_str());
    if (wDir.empty()) return false;
    DWORD attr = GetFileAttributesW(wDir.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        return true;
    int rc = SHCreateDirectoryExW(NULL, wDir.c_str(), NULL);
    return (rc == ERROR_SUCCESS || rc == ERROR_ALREADY_EXISTS || rc == ERROR_FILE_EXISTS);
}

static bool FileExistsWide(const std::wstring& path)
{
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

static uint64_t GetFileSizeWide(const std::wstring& path)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad))
        return 0;
    return ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
}

static std::string ExtractCleanMapName(void)
{
    const char* lvl = gEngfuncs.pfnGetLevelName ? gEngfuncs.pfnGetLevelName() : NULL;
    if (!lvl || !lvl[0])
        return "";
    std::string s = lvl;
    size_t slash = s.find_last_of("/\\");
    if (slash != std::string::npos)
        s = s.substr(slash + 1);
    size_t dot = s.find_last_of('.');
    if (dot != std::string::npos)
        s = s.substr(0, dot);
    std::string clean;
    clean.reserve(s.size());
    for (char c : s)
    {
        if (isalnum((unsigned char)c) || c == '_' || c == '-')
            clean.push_back((char)tolower((unsigned char)c));
    }
    return clean;
}

static std::string SanitizeFilenameStem(const std::string& in)
{
    std::string out;
    out.reserve(in.size());
    for (unsigned char c : in)
    {
        if (c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*')
            out.push_back('_');
        else if (c < 0x20)
            continue;
        else
            out.push_back((char)c);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
        out.pop_back();
    while (!out.empty() && out.front() == ' ')
        out.erase(out.begin());
    if (out.empty())
        out = "demo";
    return out;
}

static bool StartsWithInsensitive(const std::string& s, const char* prefix)
{
    size_t n = strlen(prefix);
    if (s.size() < n) return false;
    return _strnicmp(s.c_str(), prefix, n) == 0;
}

static bool EndsWithInsensitive(const std::string& s, const char* suffix)
{
    size_t n = strlen(suffix);
    if (s.size() < n) return false;
    return _stricmp(s.c_str() + (s.size() - n), suffix) == 0;
}

static uint64_t FileTimeToU64(const FILETIME& ft)
{
    return ((uint64_t)ft.dwHighDateTime << 32) | (uint64_t)ft.dwLowDateTime;
}

static std::string FormatLocalTimestampIso(const SYSTEMTIME& st)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
             (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute);
    return std::string(buf);
}

static std::string FormatFileTimestamp(const SYSTEMTIME& st)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d_%02d-%02d-%02d",
             (int)st.wYear, (int)st.wMonth, (int)st.wDay,
             (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    return std::string(buf);
}

static std::string FormatCompactTimestamp(const SYSTEMTIME& st)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "%04d%02d%02d_%02d%02d%02d",
             (int)st.wYear, (int)st.wMonth, (int)st.wDay,
             (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    return std::string(buf);
}

static std::string FileTimeToLocalIso(const FILETIME& ft)
{
    FILETIME localFt;
    SYSTEMTIME st;
    if (FileTimeToLocalFileTime(&ft, &localFt) && FileTimeToSystemTime(&localFt, &st))
        return FormatLocalTimestampIso(st);
    return "";
}

static std::string GetCurrentServerAddr(void)
{
    if (gEngfuncs.pNetAPI && gEngfuncs.pNetAPI->Status)
    {
        net_status_t ns;
        memset(&ns, 0, sizeof(ns));
        gEngfuncs.pNetAPI->Status(&ns);
        if (ns.connected && gEngfuncs.pNetAPI->AdrToString)
        {
            const char* s = gEngfuncs.pNetAPI->AdrToString(&ns.remote_address);
            if (s && s[0]) return std::string(s);
        }
    }
    return "";
}

static std::string EscapeMetaVal(const std::string& v)
{
    std::string out;
    out.reserve(v.size());
    for (char c : v)
    {
        if (c == '\r' || c == '\n') out.push_back(' ');
        else out.push_back(c);
    }
    return out;
}

// -----------------------------------------------------------------------------
// High-resolution wall clock
// -----------------------------------------------------------------------------
static double GetWallTimeSec(void)
{
    static LARGE_INTEGER s_freq = { 0 };
    if (s_freq.QuadPart == 0)
        QueryPerformanceFrequency(&s_freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (s_freq.QuadPart > 0) ? ((double)now.QuadPart / (double)s_freq.QuadPart) : (GetTickCount() * 0.001);
}

// -----------------------------------------------------------------------------
// Status feedback banner
// -----------------------------------------------------------------------------
static char   s_szStatusMsg[256] = "";
static bool   s_bStatusError = false;
static double s_dStatusExpire = 0.0;

void Demos_SetStatusMessage(const char* msg, bool isError)
{
    if (!msg) return;
    strncpy(s_szStatusMsg, msg, sizeof(s_szStatusMsg) - 1);
    s_szStatusMsg[sizeof(s_szStatusMsg) - 1] = '\0';
    s_bStatusError = isError;
    s_dStatusExpire = GetWallTimeSec() + 4.5;
}

const char* Demos_GetStatusMessage(void)
{
    if (s_szStatusMsg[0] && GetWallTimeSec() <= s_dStatusExpire)
        return s_szStatusMsg;
    return "";
}

bool Demos_IsStatusError(void)
{
    return s_bStatusError;
}

// -----------------------------------------------------------------------------
// .mmmeta serialization (Snapshot + Timeline + Bookmarks + Meta)
// -----------------------------------------------------------------------------
struct TimelineEvent
{
    float       timeSec;
    std::string key;
    std::string value;
};

struct MetaDocument
{
    std::string displayName;
    std::string mapName;
    std::string serverAddr;
    std::string createdIso;
    std::string fileStamp;
    float       durationSec = 0.0f;
    int         kills = 0;
    int         deaths = 0;
    int         headshots = 0;
    bool        favorite = false;
    bool        recovered = false;
    std::vector<DemoBookmark> bookmarks;
    std::vector<std::pair<std::string, std::string>> snapshot;
    std::vector<TimelineEvent> timeline;
};

static bool WriteMetaFile(const std::wstring& metaPathW, const MetaDocument& doc)
{
    FILE* fp = _wfopen(metaPathW.c_str(), L"wb");
    if (!fp)
        return false;

    fprintf(fp, "[Meta]\n");
    fprintf(fp, "version=1\n");
    fprintf(fp, "display_name=%s\n", EscapeMetaVal(doc.displayName).c_str());
    fprintf(fp, "map=%s\n", EscapeMetaVal(doc.mapName).c_str());
    fprintf(fp, "server=%s\n", EscapeMetaVal(doc.serverAddr).c_str());
    fprintf(fp, "created=%s\n", EscapeMetaVal(doc.createdIso).c_str());
    fprintf(fp, "duration=%.2f\n", doc.durationSec);
    fprintf(fp, "kills=%d\n", doc.kills);
    fprintf(fp, "deaths=%d\n", doc.deaths);
    fprintf(fp, "headshots=%d\n", doc.headshots);
    fprintf(fp, "favorite=%d\n", doc.favorite ? 1 : 0);
    fprintf(fp, "recovered=%d\n", doc.recovered ? 1 : 0);

    if (!doc.bookmarks.empty())
    {
        fprintf(fp, "\n[Bookmarks]\n");
        for (size_t i = 0; i < doc.bookmarks.size(); i++)
        {
            const auto& bm = doc.bookmarks[i];
            fprintf(fp, "mark_%u=%.2f|%d|%s\n", (unsigned)i, bm.timeSec, bm.killsAtMark,
                    EscapeMetaVal(bm.label).c_str());
        }
    }

    if (!doc.snapshot.empty())
    {
        fprintf(fp, "\n[Snapshot]\n");
        for (const auto& kv : doc.snapshot)
        {
            fprintf(fp, "%s=%s\n", kv.first.c_str(), EscapeMetaVal(kv.second).c_str());
        }
    }

    if (!doc.timeline.empty())
    {
        fprintf(fp, "\n[Timeline]\n");
        for (size_t i = 0; i < doc.timeline.size(); i++)
        {
            const auto& ev = doc.timeline[i];
            fprintf(fp, "ev_%u=%.2f|%s|%s\n", (unsigned)i, ev.timeSec,
                    ev.key.c_str(), EscapeMetaVal(ev.value).c_str());
        }
    }

    fclose(fp);
    return true;
}

static bool ReadMetaFile(const std::wstring& metaPathW, MetaDocument& doc)
{
    FILE* fp = _wfopen(metaPathW.c_str(), L"rb");
    if (!fp)
        return false;

    doc = MetaDocument();
    char line[4096];
    std::string section;

    while (fgets(line, sizeof(line), fp))
    {
        char* p = line;
        // Trim CRLF
        size_t len = strlen(p);
        while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == '\n'))
            p[--len] = '\0';
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == ';' || *p == '#')
            continue;
        if (*p == '[')
        {
            char* end = strchr(p, ']');
            if (end)
            {
                *end = '\0';
                section = (p + 1);
            }
            continue;
        }
        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = '\0';
        std::string key(p);
        std::string val(eq + 1);

        if (section == "Meta")
        {
            if (key == "display_name") doc.displayName = val;
            else if (key == "map") doc.mapName = val;
            else if (key == "server") doc.serverAddr = val;
            else if (key == "created") doc.createdIso = val;
            else if (key == "duration") doc.durationSec = (float)atof(val.c_str());
            else if (key == "kills") doc.kills = atoi(val.c_str());
            else if (key == "deaths") doc.deaths = atoi(val.c_str());
            else if (key == "headshots") doc.headshots = atoi(val.c_str());
            else if (key == "favorite") doc.favorite = (atoi(val.c_str()) != 0);
            else if (key == "recovered") doc.recovered = (atoi(val.c_str()) != 0);
        }
        else if (section == "Bookmarks")
        {
            size_t p1 = val.find('|');
            if (p1 != std::string::npos)
            {
                size_t p2 = val.find('|', p1 + 1);
                DemoBookmark bm;
                bm.timeSec = (float)atof(val.substr(0, p1).c_str());
                if (p2 != std::string::npos)
                {
                    bm.killsAtMark = atoi(val.substr(p1 + 1, p2 - p1 - 1).c_str());
                    bm.label = val.substr(p2 + 1);
                }
                else
                {
                    bm.killsAtMark = 0;
                    bm.label = val.substr(p1 + 1);
                }
                doc.bookmarks.push_back(bm);
            }
        }
        else if (section == "Snapshot")
        {
            if (!key.empty())
                doc.snapshot.push_back({ key, val });
        }
        else if (section == "Timeline")
        {
            size_t p1 = val.find('|');
            if (p1 != std::string::npos)
            {
                size_t p2 = val.find('|', p1 + 1);
                if (p2 != std::string::npos)
                {
                    TimelineEvent ev;
                    ev.timeSec = (float)atof(val.substr(0, p1).c_str());
                    ev.key = val.substr(p1 + 1, p2 - p1 - 1);
                    ev.value = val.substr(p2 + 1);
                    doc.timeline.push_back(ev);
                }
            }
        }
    }

    fclose(fp);
    return true;
}

static bool IsSnapshotCVar(const char* cvarName)
{
    if (!cvarName || !cvarName[0]) return false;
    // Track visual, crosshair, HUD, world, weather, headshot, frametime CVars (never demo/VAC/network/match cvars)
    return StartsWithInsensitive(cvarName, "ch_") ||
           StartsWithInsensitive(cvarName, "spec_xray_") ||
           StartsWithInsensitive(cvarName, "spec_tp_") ||
           StartsWithInsensitive(cvarName, "wm_") ||
           StartsWithInsensitive(cvarName, "vh_") ||
           StartsWithInsensitive(cvarName, "ft_");
}

static std::vector<std::pair<std::string, std::string>> CaptureVisualSnapshot(void)
{
    std::vector<std::pair<std::string, std::string>> snap;
    int count = MasterMenu_GetSnapshotCVarCount();
    snap.reserve((size_t)count + 8);
    for (int i = 0; i < count; i++)
    {
        const char* name = MasterMenu_GetSnapshotCVarName(i);
        if (!IsSnapshotCVar(name)) continue;
        const char* defV = MasterMenu_GetSnapshotCVarDefault(i);
        const char* curV = DemoCVarStr(name, defV ? defV : "");
        snap.push_back({ name, curV ? curV : "" });
    }
    return snap;
}

// -----------------------------------------------------------------------------
// Module state
// -----------------------------------------------------------------------------
static bool         s_bInitialized = false;
static pfnUserMsgHook s_pfnOrigDeathMsg = NULL;

// Level / recording state
struct PendingFinalization
{
    std::wstring wDemPath;
    std::wstring wMetaPath;
    MetaDocument doc;
    bool         isManual = false;
    double       startWall = 0.0;
    double       nextRetryWall = 0.0;
    double       lastStopSendWall = 0.0;
    int          stopSendCount = 0;
    bool         loggedWarning = false;
};

static std::string  s_szCurrentLevel = "";
static double       s_dLevelEnterWall = 0.0;
static bool         s_bUserStoppedThisMap = false;
static bool         s_bRecording = false;
static bool         s_bManualRecord = false;
static double       s_dRecStartWall = 0.0;
static double       s_dLastTimelinePoll = 0.0;
static double       s_dLastMetaFlush = 0.0;
static std::string  s_szRecStem = "";           // "mm_rec_YYYYMMDD_HHMMSS"
static std::wstring s_wRecDemPath = L"";
static std::wstring s_wRecMetaPath = L"";
static MetaDocument s_RecDoc;
static std::unordered_map<std::string, std::string> s_RecLastCvarValues;
static std::vector<PendingFinalization> s_PendingFinalizations;

// Playback & snapshot backup state
static DemoPlaybackState s_Playback;
static MetaDocument      s_PlaybackMeta;
static size_t            s_PlaybackTimelineIdx = 0;
static bool              s_bSnapshotActive = false;
static std::unordered_map<std::string, std::string> s_LiveBackup;
static std::vector<std::pair<std::string, std::string>> s_PlaybackOrigSnap;
static double            s_dPlaybackStartWall = 0.0;
static double            s_dPlaybackLastFrameWall = 0.0;
static double            s_dSmoothedRealFps = 100.0;
static int               s_iTmpSlot = 0;
static std::wstring      s_wActiveTmpDem = L"";
static std::string       s_szLastRestartPath = "";
static bool              s_bLastRestartViewDemo = false;
static bool              s_bPendingPlayWaitDisconnect = false;
static double            s_dPendingPlayIssuedWall = 0.0;
static double            s_dPendingPlayDiscSeenWall = 0.0;
static char              s_szPendingPlayCmd[160] = "";
static double            s_dPlaybackRightHandReapplyWall = 0.0;

// Playback UI controls (independent of Master Menu L), seek & return-to-server state
static bool              s_bDemoControlsOpen = false;
static bool              s_bDemoHudHidden = false;
static DWORD             s_dwLastCtrlToggleTick = 0;
static DWORD             s_dwLastHudHideToggleTick = 0;
static float             s_flAppliedHostFramerate = 0.0f;
static bool              s_bSeekRestorePaused = false;
static float             s_flSeekRestoreSpeed = 1.0f;
static bool              s_bSuppressNextReconnect = false;
static bool              s_bShuttingDown = false;
static std::string       s_szLastConnectedServer = "";
static std::string       s_szReturnServerAddr = "";
static bool              s_bPendingReconnect = false;
static double            s_dPendingReconnectWall = 0.0;
static std::string       s_szPendingReconnectAddr = "";
static double            s_dStopSuppressExternalWall = 0.0;

// Library cache
static std::vector<DemoEntry> s_Entries;
static DemoStorageStats       s_Stats;
static bool                   s_bListDirty = true;

// -----------------------------------------------------------------------------
// DeathMsg read-only tracker
// -----------------------------------------------------------------------------
static int __MsgFunc_DemoDeathMsg(const char* pszName, int iSize, void* pbuf)
{
    if (s_bRecording && pbuf && iSize >= 3 && gEngfuncs.GetLocalPlayer)
    {
        cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
        if (pLocal && pLocal->index >= 1 && pLocal->index <= 32)
        {
            const unsigned char* b = (const unsigned char*)pbuf;
            int killer = (int)b[0];
            int victim = (int)b[1];
            int isHs   = (int)b[2];
            if (killer == pLocal->index && victim != pLocal->index)
            {
                s_RecDoc.kills++;
                if (isHs) s_RecDoc.headshots++;
            }
            if (victim == pLocal->index)
            {
                s_RecDoc.deaths++;
            }
        }
    }
    if (s_pfnOrigDeathMsg)
        return s_pfnOrigDeathMsg(pszName, iSize, pbuf);
    return 0;
}

// -----------------------------------------------------------------------------
// Engine demo state helpers
// -----------------------------------------------------------------------------
static bool EngineIsRecording(void)
{
    if (gEngfuncs.pDemoAPI && gEngfuncs.pDemoAPI->IsRecording)
        return gEngfuncs.pDemoAPI->IsRecording() != 0;
    return false;
}

static bool EngineIsPlayingback(void)
{
    if (gEngfuncs.pDemoAPI && gEngfuncs.pDemoAPI->IsPlayingback)
        return gEngfuncs.pDemoAPI->IsPlayingback() != 0;
    return false;
}

static void ResetHostFramerate(void)
{
    s_flAppliedHostFramerate = 0.0f;
    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue("host_framerate", 0.0f);
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("host_framerate");
        if (cv) cv->value = 0.0f;
    }
}

static void ApplyHostFramerate(float fr)
{
    if (fr < 0.0f) fr = 0.0f;
    s_flAppliedHostFramerate = fr;
    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue("host_framerate", fr);
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("host_framerate");
        if (cv) cv->value = fr;
    }
}

// -----------------------------------------------------------------------------
// Engine-level demo pause helper (supports both playdemo and viewdemo in HL25)
// GoldSrc's `setpause`/`unpause` console commands return early when sv.active == 0,
// so they do nothing during demo playback.
// -----------------------------------------------------------------------------
typedef void (__attribute__((thiscall)) *PFN_DemoPlayer_SetPaused_t)(void* pthis, bool bPaused);
typedef bool (__attribute__((thiscall)) *PFN_DemoPlayer_IsPaused_t)(void* pthis);

struct EngineDemoPausePointers
{
    bool    scanned;
    bool    loggedMissing;
    float*  pDemoSpeed;       // playdemo playback speed multiplier in hw.dll
    double* pRealtime;        // host realtime clock in hw.dll
    float*  pDemoStartTime;   // cls.demostarttime in hw.dll
    int*    pClPaused;        // cl.paused in hw.dll
    void**  ppDemoPlayer;     // active IDemoPlayer* pointer in hw.dll
    int*    pDemoPlayerMode;  // viewdemo active flag in hw.dll
};

static EngineDemoPausePointers s_DemoPausePtrs = { 0 };
static bool   s_bEnginePauseApplied = false;
static bool   s_bEnginePauseWasViewDemo = false;
static float  s_flSavedDemoSpeed = 1.0f;
static double s_dSavedDemoElapsed = 0.0;

static const unsigned char* ScanMaskedPatternInRange(const unsigned char* base, DWORD size, const int* pat, size_t len)
{
    if (!base || len == 0 || size < len)
        return NULL;
    for (DWORD i = 0; i + len <= size; i++)
    {
        if (pat[0] >= 0 && base[i] != (unsigned char)pat[0])
            continue;
        bool ok = true;
        for (size_t k = 1; k < len; k++)
        {
            if (pat[k] >= 0 && base[i + k] != (unsigned char)pat[k])
            {
                ok = false;
                break;
            }
        }
        if (ok)
            return base + i;
    }
    return NULL;
}

static void EnsureEngineDemoPausePointers(void)
{
    if (s_DemoPausePtrs.scanned)
        return;

    HMODULE hHw = GetModuleHandleA("hw.dll");
    if (!hHw)
        return;

    s_DemoPausePtrs.scanned = true;

    unsigned char* base = (unsigned char*)hHw;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (IsBadReadPtr(dos, sizeof(IMAGE_DOS_HEADER)) || dos->e_magic != IMAGE_DOS_SIGNATURE)
        return;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (IsBadReadPtr(nt, sizeof(IMAGE_NT_HEADERS)) || nt->Signature != IMAGE_NT_SIGNATURE)
        return;

    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (int s = 0; s < nt->FileHeader.NumberOfSections; s++, sec++)
    {
        if (memcmp(sec->Name, ".text", 5) != 0)
            continue;

        const unsigned char* textStart = base + sec->VirtualAddress;
        DWORD textSize = sec->Misc.VirtualSize;

        // 1. CL_ReadDemoMessage: demoSpeed * realtime - cls.demostarttime
        static const int kPatReadDemo[] = {
            0xF3, 0x0F, 0x10, 0x05, -1, -1, -1, -1,
            0x33, 0xC9,
            0x0F, 0x5A, 0xC0,
            0x83, 0xC4, 0x18,
            0x89, 0x85, -1, -1, -1, -1,
            0xF2, 0x0F, 0x59, 0x05, -1, -1, -1, -1,
            0x66, 0x0F, 0x5A, 0xD0,
            0x0F, 0x28, 0xCA,
            0xF3, 0x0F, 0x5C, 0x0D, -1, -1, -1, -1
        };
        if (const unsigned char* hit = ScanMaskedPatternInRange(textStart, textSize, kPatReadDemo, sizeof(kPatReadDemo) / sizeof(kPatReadDemo[0])))
        {
            float*  pSpd = *(float**)(hit + 4);
            double* pRt  = *(double**)(hit + 26);
            float*  pSt  = *(float**)(hit + 41);
            if (pSpd && pRt && pSt &&
                !IsBadWritePtr(pSpd, sizeof(float)) &&
                !IsBadReadPtr(pRt, sizeof(double)) &&
                !IsBadWritePtr(pSt, sizeof(float)))
            {
                s_DemoPausePtrs.pDemoSpeed = pSpd;
                s_DemoPausePtrs.pRealtime = pRt;
                s_DemoPausePtrs.pDemoStartTime = pSt;
            }
        }

        // 2. CL_Parse_SetPause: cl.paused
        static const int kPatSetPause[] = {
            0xE8, -1, -1, -1, -1,
            0xA3, -1, -1, -1, -1,
            0xE8, -1, -1, -1, -1,
            0x85, 0xC0,
            0x75, 0x11,
            0x39, 0x05, -1, -1, -1, -1,
            0x0F, 0x85
        };
        if (const unsigned char* hit = ScanMaskedPatternInRange(textStart, textSize, kPatSetPause, sizeof(kPatSetPause) / sizeof(kPatSetPause[0])))
        {
            int* p1 = *(int**)(hit + 6);
            int* p2 = *(int**)(hit + 21);
            if (p1 && p1 == p2 && !IsBadWritePtr(p1, sizeof(int)))
                s_DemoPausePtrs.pClPaused = p1;
        }

        // 3. DemoPlayer_IsActive: g_pDemoPlayer + g_bDemoPlayerMode
        static const int kPatDemoPlayer[] = {
            0x83, 0x3D, -1, -1, -1, -1, 0x00,
            0x74, 0x0F,
            0x83, 0x3D, -1, -1, -1, -1, 0x00,
            0x74, 0x06,
            0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3,
            0x33, 0xC0, 0xC3
        };
        if (const unsigned char* hit = ScanMaskedPatternInRange(textStart, textSize, kPatDemoPlayer, sizeof(kPatDemoPlayer) / sizeof(kPatDemoPlayer[0])))
        {
            void** ppDP = *(void***)(hit + 2);
            int*   pMod = *(int**)(hit + 11);
            if (ppDP && pMod && !IsBadReadPtr(ppDP, sizeof(void*)) && !IsBadReadPtr(pMod, sizeof(int)))
            {
                s_DemoPausePtrs.ppDemoPlayer = ppDP;
                s_DemoPausePtrs.pDemoPlayerMode = pMod;
            }
        }
        break;
    }
}

static bool IsViewDemoPlayerActive(void)
{
    EnsureEngineDemoPausePointers();
    if (!s_DemoPausePtrs.ppDemoPlayer || !s_DemoPausePtrs.pDemoPlayerMode)
        return false;
    void* pDP = *s_DemoPausePtrs.ppDemoPlayer;
    int mode = *s_DemoPausePtrs.pDemoPlayerMode;
    if (!pDP || mode == 0 || IsBadReadPtr(pDP, sizeof(void*)))
        return false;
    void** vt = *(void***)pDP;
    if (!vt || IsBadReadPtr(vt, 28 * sizeof(void*)))
        return false;
    return (vt[24] != NULL && vt[27] != NULL);
}

static bool GetViewDemoPlayerPaused(void)
{
    if (!IsViewDemoPlayerActive())
        return false;
    void* pDP = *s_DemoPausePtrs.ppDemoPlayer;
    void** vt = *(void***)pDP;
    return ((PFN_DemoPlayer_IsPaused_t)vt[27])(pDP);
}

static void ApplyEngineDemoPause(bool pause, bool restoreTiming)
{
    EnsureEngineDemoPausePointers();
    bool inViewDemo = IsViewDemoPlayerActive();

    if (pause)
    {
        if (inViewDemo)
        {
            void* pDP = *s_DemoPausePtrs.ppDemoPlayer;
            void** vt = *(void***)pDP;
            ((PFN_DemoPlayer_SetPaused_t)vt[24])(pDP, true);
            s_bEnginePauseWasViewDemo = true;
            s_bEnginePauseApplied = true;
            if (s_DemoPausePtrs.pClPaused)
                *s_DemoPausePtrs.pClPaused = 1;
        }
        else if (s_DemoPausePtrs.pDemoSpeed && s_DemoPausePtrs.pRealtime && s_DemoPausePtrs.pDemoStartTime)
        {
            if (!s_bEnginePauseApplied)
            {
                float curSpd = *s_DemoPausePtrs.pDemoSpeed;
                s_flSavedDemoSpeed = (curSpd > 0.0001f && curSpd <= 100.0f) ? curSpd : 1.0f;
                s_dSavedDemoElapsed = (double)s_flSavedDemoSpeed * (*s_DemoPausePtrs.pRealtime) - (double)(*s_DemoPausePtrs.pDemoStartTime);
                if (s_dSavedDemoElapsed < 0.0)
                    s_dSavedDemoElapsed = 0.0;
            }
            *s_DemoPausePtrs.pDemoSpeed = 0.0f;
            *s_DemoPausePtrs.pDemoStartTime = 10000000.0f;
            s_bEnginePauseWasViewDemo = false;
            s_bEnginePauseApplied = true;
            if (s_DemoPausePtrs.pClPaused)
                *s_DemoPausePtrs.pClPaused = 1;
        }
        else if (!s_DemoPausePtrs.loggedMissing)
        {
            s_DemoPausePtrs.loggedMissing = true;
            if (gEngfuncs.Con_Printf)
                gEngfuncs.Con_Printf("[Demos] Warning: engine demo pause pointers not found in hw.dll.\n");
        }
        return;
    }

    // Unpause / full reset
    if (s_bEnginePauseApplied)
    {
        if (s_bEnginePauseWasViewDemo)
        {
            if (inViewDemo)
            {
                void* pDP = *s_DemoPausePtrs.ppDemoPlayer;
                void** vt = *(void***)pDP;
                ((PFN_DemoPlayer_SetPaused_t)vt[24])(pDP, false);
            }
        }
        else if (s_DemoPausePtrs.pDemoSpeed && s_DemoPausePtrs.pRealtime && s_DemoPausePtrs.pDemoStartTime)
        {
            float spd = (s_flSavedDemoSpeed > 0.0001f && s_flSavedDemoSpeed <= 100.0f) ? s_flSavedDemoSpeed : 1.0f;
            if (restoreTiming)
            {
                *s_DemoPausePtrs.pDemoSpeed = spd;
                *s_DemoPausePtrs.pDemoStartTime = (float)((double)spd * (*s_DemoPausePtrs.pRealtime) - s_dSavedDemoElapsed);
            }
            else
            {
                *s_DemoPausePtrs.pDemoSpeed = 1.0f;
            }
        }
    }
    else if (!restoreTiming && !inViewDemo && s_DemoPausePtrs.pDemoSpeed)
    {
        *s_DemoPausePtrs.pDemoSpeed = 1.0f;
    }

    if (s_DemoPausePtrs.pClPaused && (s_bEnginePauseApplied || !restoreTiming))
        *s_DemoPausePtrs.pClPaused = 0;

    s_bEnginePauseApplied = false;
    s_bEnginePauseWasViewDemo = false;
}

static bool IsValidReconnectAddr(const std::string& addr)
{
    if (addr.empty()) return false;
    if (StartsWithInsensitive(addr, "loopback")) return false;
    if (StartsWithInsensitive(addr, "local")) return false;
    return true;
}

static void ScheduleReconnectIfNeeded(double now)
{
    if (s_bShuttingDown || s_bSuppressNextReconnect)
    {
        s_bSuppressNextReconnect = false;
        return;
    }
    if (!DemoCVarBool("mm_demo_return_server", true))
    {
        s_szReturnServerAddr.clear();
        return;
    }
    if (IsValidReconnectAddr(s_szReturnServerAddr))
    {
        s_bPendingReconnect = true;
        s_dPendingReconnectWall = now + 0.30;
        s_szPendingReconnectAddr = s_szReturnServerAddr;
    }
    s_szReturnServerAddr.clear();
}

static void ClearPlaybackRuntimeFlags(void)
{
    s_bDemoControlsOpen = false;
    s_bDemoHudHidden = false;
    s_bSeekRestorePaused = false;
    s_flSeekRestoreSpeed = 1.0f;
}

bool Demos_IsControlPanelOpen(void)
{
    return s_bDemoControlsOpen && Demos_IsPlayingback();
}

void Demos_SetControlPanelOpen(bool open)
{
    if (!Demos_IsPlayingback())
    {
        s_bDemoControlsOpen = false;
        return;
    }
    if (open)
        s_bDemoHudHidden = false;
    s_bDemoControlsOpen = open;
}

void Demos_ToggleControlPanel(void)
{
    if (!Demos_IsPlayingback())
    {
        s_bDemoControlsOpen = false;
        return;
    }
    DWORD nowTick = GetTickCount();
    if (nowTick - s_dwLastCtrlToggleTick < 150)
        return;
    s_dwLastCtrlToggleTick = nowTick;

    if (s_bDemoHudHidden)
    {
        s_bDemoHudHidden = false;
        s_bDemoControlsOpen = true;
    }
    else
    {
        s_bDemoControlsOpen = !s_bDemoControlsOpen;
    }
}

bool Demos_IsHudHidden(void)
{
    return s_bDemoHudHidden;
}

void Demos_SetHudHidden(bool hidden)
{
    s_bDemoHudHidden = hidden;
    if (hidden)
        s_bDemoControlsOpen = false;
}

void Demos_ToggleHudHidden(void)
{
    if (!Demos_IsPlayingback())
        return;
    DWORD nowTick = GetTickCount();
    if (nowTick - s_dwLastHudHideToggleTick < 150)
        return;
    s_dwLastHudHideToggleTick = nowTick;

    s_bDemoHudHidden = !s_bDemoHudHidden;
    if (s_bDemoHudHidden)
        s_bDemoControlsOpen = false;
}

bool Demos_MatchesKeyName(const char* cvarName, const char* keyName)
{
    if (!cvarName || !cvarName[0] || !keyName || !keyName[0])
        return false;
    const char* bound = DemoCVarStr(cvarName, "");
    if (!bound || !bound[0])
        return false;
    return (_stricmp(keyName, bound) == 0);
}

const char* Demos_GetReturnServer(void)
{
    return s_szReturnServerAddr.c_str();
}

static void CleanupTempPlaybackFiles(void)
{
    std::wstring csDir = GetCstrikeDirWide();
    const wchar_t* names[2] = { L"mm_play_tmp_a.dem", L"mm_play_tmp_b.dem" };
    for (int i = 0; i < 2; i++)
    {
        std::wstring p = JoinWide(csDir, names[i]);
        if (FileExistsWide(p))
            DeleteFileW(p.c_str());
    }
    s_wActiveTmpDem.clear();
}

// -----------------------------------------------------------------------------
// Snapshot backup / restore (protects live master_menu.ini!)
// -----------------------------------------------------------------------------
bool Demos_IsSnapshotActive(void)
{
    return s_bSnapshotActive;
}

const char* Demos_GetLiveBackupValue(const char* cvarName)
{
    if (!s_bSnapshotActive || !cvarName)
        return NULL;
    auto it = s_LiveBackup.find(cvarName);
    if (it == s_LiveBackup.end())
        return NULL;
    return it->second.c_str();
}

static void RestoreLiveBackup(void)
{
    if (!s_bSnapshotActive)
        return;
    for (const auto& kv : s_LiveBackup)
        SetEngineCVarStr(kv.first.c_str(), kv.second.c_str());
    s_LiveBackup.clear();
    s_bSnapshotActive = false;
    s_Playback.usingSnapshot = false;
}

static void ApplySnapshot(const std::vector<std::pair<std::string, std::string>>& snap)
{
    if (snap.empty()) return;
    if (!s_bSnapshotActive)
    {
        s_LiveBackup.clear();
        for (const auto& kv : snap)
        {
            if (IsSnapshotCVar(kv.first.c_str()))
                s_LiveBackup[kv.first] = DemoCVarStr(kv.first.c_str(), "");
        }
        // Also backup any timeline keys that might differ from initial snapshot
        for (const auto& ev : s_PlaybackMeta.timeline)
        {
            if (IsSnapshotCVar(ev.key.c_str()) && s_LiveBackup.find(ev.key) == s_LiveBackup.end())
                s_LiveBackup[ev.key] = DemoCVarStr(ev.key.c_str(), "");
        }
        s_bSnapshotActive = true;
    }
    for (const auto& kv : snap)
    {
        if (IsSnapshotCVar(kv.first.c_str()))
            SetEngineCVarStr(kv.first.c_str(), kv.second.c_str());
    }
    s_Playback.usingSnapshot = true;
}

void Demos_SetUseSnapshot(bool useSnap)
{
    if (!s_Playback.active || !s_Playback.hasSnapshot)
        return;
    if (useSnap)
    {
        ApplySnapshot(s_PlaybackOrigSnap);
        // Replay timeline events up to current timestamp
        s_PlaybackTimelineIdx = 0;
        while (s_PlaybackTimelineIdx < s_PlaybackMeta.timeline.size() &&
               s_PlaybackMeta.timeline[s_PlaybackTimelineIdx].timeSec <= s_Playback.elapsedSec)
        {
            const auto& ev = s_PlaybackMeta.timeline[s_PlaybackTimelineIdx];
            if (IsSnapshotCVar(ev.key.c_str()))
                SetEngineCVarStr(ev.key.c_str(), ev.value.c_str());
            s_PlaybackTimelineIdx++;
        }
    }
    else
    {
        RestoreLiveBackup();
    }
}

// -----------------------------------------------------------------------------
// Filename collision-free mover
// -----------------------------------------------------------------------------
static std::string BuildUniqueDestStem(const std::string& targetDirUtf8, const std::string& baseStem, bool allowReuseOrphanMeta = false)
{
    if (allowReuseOrphanMeta)
    {
        std::wstring demW = Demos_Utf8ToWide(JoinUtf8(targetDirUtf8, baseStem + ".dem").c_str());
        std::wstring metaW = Demos_Utf8ToWide(JoinUtf8(targetDirUtf8, baseStem + ".mmmeta").c_str());
        if (!FileExistsWide(demW) && FileExistsWide(metaW))
            return baseStem;
    }
    std::string candidate = baseStem;
    for (int i = 2; i < 1000; i++)
    {
        std::wstring demW = Demos_Utf8ToWide(JoinUtf8(targetDirUtf8, candidate + ".dem").c_str());
        std::wstring metaW = Demos_Utf8ToWide(JoinUtf8(targetDirUtf8, candidate + ".mmmeta").c_str());
        if (!FileExistsWide(demW) && !FileExistsWide(metaW))
            return candidate;
        char buf[64];
        snprintf(buf, sizeof(buf), "_%d", i);
        candidate = baseStem + buf;
    }
    return baseStem;
}

static void EnqueueCurrentRecordingForFinalize(double now, bool sendStopCmd)
{
    if (sendStopCmd)
        SendCmd("stop\n");

    if (!s_wRecDemPath.empty())
    {
        PendingFinalization pf;
        pf.wDemPath = s_wRecDemPath;
        pf.wMetaPath = s_wRecMetaPath;
        pf.doc = s_RecDoc;
        pf.isManual = s_bManualRecord;
        pf.startWall = now;
        pf.nextRetryWall = now + 0.25;
        pf.lastStopSendWall = sendStopCmd ? now : 0.0;
        pf.stopSendCount = sendStopCmd ? 1 : 0;
        s_PendingFinalizations.push_back(pf);
    }

    s_bRecording = false;
    s_bManualRecord = false;
    s_szRecStem.clear();
    s_wRecDemPath.clear();
    s_wRecMetaPath.clear();
    s_RecLastCvarValues.clear();
}

static bool TryFinalizeOne(PendingFinalization& pf, double now, bool forceImmediate)
{
    if (pf.wDemPath.empty())
        return true;

    if (!forceImmediate && now < pf.nextRetryWall)
        return false;

    // If engine still reports recording active, nudge it with stop (up to 5 times, 1s apart)
    if (!s_bRecording && EngineIsRecording())
    {
        if (pf.stopSendCount < 5 && (now - pf.lastStopSendWall >= 1.0))
        {
            SendCmd("stop\n");
            pf.lastStopSendWall = now;
            pf.stopSendCount++;
        }
        pf.nextRetryWall = now + 0.35;
        if (!forceImmediate)
            return false;
    }

    if (!FileExistsWide(pf.wDemPath))
    {
        if (!pf.wMetaPath.empty() && FileExistsWide(pf.wMetaPath))
            DeleteFileW(pf.wMetaPath.c_str());
        return true;
    }

    // Verify hw.dll has completely closed the write handle before moving!
    HANDLE hCheck = CreateFileW(pf.wDemPath.c_str(), GENERIC_READ | DELETE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (hCheck == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (!pf.loggedWarning && (now - pf.startWall > 15.0))
        {
            pf.loggedWarning = true;
            if (gEngfuncs.Con_Printf)
                gEngfuncs.Con_Printf("[Demos] Waiting for engine to release demo file handle (err=%lu)...\n", (unsigned long)err);
        }
        pf.nextRetryWall = now + 0.5;
        return false; // NEVER drop or abandon the recording while locked!
    }
    CloseHandle(hCheck);

    uint64_t demSize = GetFileSizeWide(pf.wDemPath);
    int minSec = DemoCVarInt("mm_demo_min_duration_sec", 15);
    if (minSec < 0) minSec = 0;

    bool discardShort = (!pf.isManual && minSec > 0 && pf.doc.durationSec < (float)minSec) || (demSize < 512);
    if (discardShort)
    {
        DeleteFileW(pf.wDemPath.c_str());
        if (!pf.wMetaPath.empty() && FileExistsWide(pf.wMetaPath))
            DeleteFileW(pf.wMetaPath.c_str());
        if (demSize >= 512 && gEngfuncs.Con_Printf)
            gEngfuncs.Con_Printf("[Demos] Short recording discarded (< %d sec).\n", minSec);
        return true;
    }

    std::string targetDir = Demos_GetResolvedDir();
    if (!Demos_EnsureDirExists(targetDir))
        targetDir = Demos_GetDefaultDir();
    Demos_EnsureDirExists(targetDir);

    std::string mapPart = SanitizeFilenameStem(pf.doc.mapName.empty() ? "unknown" : pf.doc.mapName);
    std::string stamp = pf.doc.fileStamp.empty() ? "session" : pf.doc.fileStamp;
    std::string baseStem = "auto_" + stamp + "_" + mapPart;
    std::string finalStem = BuildUniqueDestStem(targetDir, baseStem, false);

    std::wstring dstDemW = Demos_Utf8ToWide(JoinUtf8(targetDir, finalStem + ".dem").c_str());
    std::wstring dstMetaW = Demos_Utf8ToWide(JoinUtf8(targetDir, finalStem + ".mmmeta").c_str());

    bool moved = (MoveFileExW(pf.wDemPath.c_str(), dstDemW.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING) != 0);
    if (!moved)
    {
        // Only try default cstrike\demos fallback if targetDir differs from defaultDir
        std::string fallbackDir = Demos_GetDefaultDir();
        if (_stricmp(targetDir.c_str(), fallbackDir.c_str()) != 0)
        {
            Demos_EnsureDirExists(fallbackDir);
            finalStem = BuildUniqueDestStem(fallbackDir, baseStem, false);
            dstDemW = Demos_Utf8ToWide(JoinUtf8(fallbackDir, finalStem + ".dem").c_str());
            dstMetaW = Demos_Utf8ToWide(JoinUtf8(fallbackDir, finalStem + ".mmmeta").c_str());
            moved = (MoveFileExW(pf.wDemPath.c_str(), dstDemW.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING) != 0);
        }
    }

    if (!moved)
    {
        // Keep queued and retry later — NEVER write orphaned .mmmeta or clear pf.wDemPath!
        pf.nextRetryWall = now + 0.5;
        return false;
    }

    if (DemoCVarBool("mm_demo_save_snapshot", true) || pf.doc.favorite || !pf.doc.bookmarks.empty())
        WriteMetaFile(dstMetaW, pf.doc);
    if (!pf.wMetaPath.empty() && FileExistsWide(pf.wMetaPath))
        DeleteFileW(pf.wMetaPath.c_str());

    char msg[256];
    char sizeBuf[32];
    Demos_FormatBytes(demSize, sizeBuf, sizeof(sizeBuf));
    snprintf(msg, sizeof(msg), Loc("Сохранена демка: %s.dem (%s)", "Demo saved: %s.dem (%s)"),
             finalStem.c_str(), sizeBuf);
    Demos_SetStatusMessage(msg, false);
    if (gEngfuncs.Con_Printf)
        gEngfuncs.Con_Printf("[Demos] Saved %s.dem (%s)\n", finalStem.c_str(), sizeBuf);

    Demos_CleanupExpired(false, NULL);
    s_bListDirty = true;
    return true;
}

static void ProcessPendingFinalizations(double now, bool forceImmediate = false)
{
    for (size_t i = 0; i < s_PendingFinalizations.size(); )
    {
        if (TryFinalizeOne(s_PendingFinalizations[i], now, forceImmediate))
            s_PendingFinalizations.erase(s_PendingFinalizations.begin() + (ptrdiff_t)i);
        else
            i++;
    }
}

static void RecoverOrphanedRecordings(void)
{
    std::wstring csDir = GetCstrikeDirWide();
    std::wstring pattern = JoinWide(csDir, L"mm_rec_*.dem");
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    std::string targetDir = Demos_GetResolvedDir();
    Demos_EnsureDirExists(targetDir);

    do
    {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        std::wstring srcDemW = JoinWide(csDir, fd.cFileName);
        std::string fileUtf8 = Demos_WideToUtf8(fd.cFileName);
        std::string stem = StripExtUtf8(fileUtf8);
        std::wstring srcMetaW = JoinWide(csDir, Demos_Utf8ToWide((stem + ".mmmeta").c_str()));
        uint64_t sz = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
        if (sz < 1024)
        {
            DeleteFileW(srcDemW.c_str());
            if (FileExistsWide(srcMetaW)) DeleteFileW(srcMetaW.c_str());
            continue;
        }

        MetaDocument doc;
        bool hasSrcMeta = FileExistsWide(srcMetaW) && ReadMetaFile(srcMetaW, doc);

        std::string stamp = stem;
        if (StartsWithInsensitive(stamp, "mm_rec_"))
            stamp = stamp.substr(7);
        // Convert YYYYMMDD_HHMMSS -> YYYY-MM-DD_HH-MM-SS to match auto_ naming
        if (stamp.size() == 15 && stamp[8] == '_')
        {
            stamp = stamp.substr(0, 4) + "-" + stamp.substr(4, 2) + "-" + stamp.substr(6, 2) + "_" +
                    stamp.substr(9, 2) + "-" + stamp.substr(11, 2) + "-" + stamp.substr(13, 2);
        }

        // If an orphaned auto_<stamp>_<map>.mmmeta already exists without its .dem, pair them cleanly!
        std::string dstStem;
        bool pairedOrphanMeta = false;
        if (!hasSrcMeta)
        {
            std::wstring metaPat = Demos_Utf8ToWide(JoinUtf8(targetDir, "auto_" + stamp + "_*.mmmeta").c_str());
            WIN32_FIND_DATAW mfd;
            HANDLE hMeta = FindFirstFileW(metaPat.c_str(), &mfd);
            if (hMeta != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if (mfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                    std::string mStem = StripExtUtf8(Demos_WideToUtf8(mfd.cFileName));
                    std::wstring checkDem = Demos_Utf8ToWide(JoinUtf8(targetDir, mStem + ".dem").c_str());
                    if (!FileExistsWide(checkDem))
                    {
                        dstStem = mStem;
                        pairedOrphanMeta = true;
                        break;
                    }
                } while (FindNextFileW(hMeta, &mfd));
                FindClose(hMeta);
            }
        }

        if (!pairedOrphanMeta)
        {
            if (doc.mapName.empty()) doc.mapName = "recovered";
            if (doc.createdIso.empty()) doc.createdIso = FileTimeToLocalIso(fd.ftLastWriteTime);
            doc.recovered = true;
            dstStem = BuildUniqueDestStem(targetDir, "auto_" + stamp + "_" + SanitizeFilenameStem(doc.mapName), true);
        }

        std::wstring dstDemW = Demos_Utf8ToWide(JoinUtf8(targetDir, dstStem + ".dem").c_str());
        std::wstring dstMetaW = Demos_Utf8ToWide(JoinUtf8(targetDir, dstStem + ".mmmeta").c_str());

        if (MoveFileExW(srcDemW.c_str(), dstDemW.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING))
        {
            if (!pairedOrphanMeta)
                WriteMetaFile(dstMetaW, doc);
            if (FileExistsWide(srcMetaW)) DeleteFileW(srcMetaW.c_str());
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

// -----------------------------------------------------------------------------
// Recording public API
// -----------------------------------------------------------------------------
bool Demos_IsRecording(void)
{
    return s_bRecording || EngineIsRecording();
}

bool Demos_IsStoppedThisMap(void)
{
    return s_bUserStoppedThisMap;
}

bool Demos_CanStartRecording(void)
{
    if (Demos_IsPlayingback()) return false;
    if (!gEngfuncs.GetLocalPlayer || !gEngfuncs.pfnGetLevelName) return false;
    cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
    if (!pLocal || pLocal->index < 1 || pLocal->index > 32) return false;
    std::string map = ExtractCleanMapName();
    return !map.empty();
}

static bool StartRecordingInternal(bool isManual)
{
    if (Demos_IsPlayingback())
    {
        Demos_SetStatusMessage(Loc("Нельзя начать запись во время просмотра демки.", "Cannot record while playing a demo."), true);
        return false;
    }
    if (!Demos_CanStartRecording())
    {
        Demos_SetStatusMessage(Loc("Сначала зайдите на карту.", "Join a match first to record."), true);
        return false;
    }
    if (Demos_IsRecording())
    {
        if (isManual)
            return true;
        return true;
    }

    // Also flush any completed previous recordings whose handles are now free
    ProcessPendingFinalizations(GetWallTimeSec(), false);
    if (EngineIsRecording())
        return false;

    SYSTEMTIME st;
    GetLocalTime(&st);

    std::string mapName = ExtractCleanMapName();
    s_szRecStem = "mm_rec_" + FormatCompactTimestamp(st);
    std::wstring csDir = GetCstrikeDirWide();
    s_wRecDemPath = JoinWide(csDir, Demos_Utf8ToWide((s_szRecStem + ".dem").c_str()));
    s_wRecMetaPath = JoinWide(csDir, Demos_Utf8ToWide((s_szRecStem + ".mmmeta").c_str()));

    s_RecDoc = MetaDocument();
    s_RecDoc.mapName = mapName;
    s_RecDoc.serverAddr = GetCurrentServerAddr();
    s_RecDoc.createdIso = FormatLocalTimestampIso(st);
    s_RecDoc.fileStamp = FormatFileTimestamp(st);
    s_RecDoc.displayName = mapName + "  (" + s_RecDoc.createdIso + ")";
    s_RecLastCvarValues.clear();
    if (DemoCVarBool("mm_demo_save_snapshot", true))
    {
        s_RecDoc.snapshot = CaptureVisualSnapshot();
        for (const auto& kv : s_RecDoc.snapshot)
            s_RecLastCvarValues[kv.first] = kv.second;
        WriteMetaFile(s_wRecMetaPath, s_RecDoc);
    }

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "record %s\n", s_szRecStem.c_str());
    SendCmd(cmd);

    s_bRecording = true;
    s_bManualRecord = isManual;
    s_bUserStoppedThisMap = false;
    s_dRecStartWall = GetWallTimeSec();
    s_dLastTimelinePoll = s_dRecStartWall;
    s_dLastMetaFlush = s_dRecStartWall;

    if (isManual)
        Demos_SetStatusMessage(Loc("Запись начата.", "Recording started."), false);
    return true;
}

bool Demos_StartRecording(void)
{
    return StartRecordingInternal(true);
}

static void StopRecordingInternal(bool userInitiated)
{
    if (userInitiated)
        s_bUserStoppedThisMap = true;

    if (!s_bRecording && !EngineIsRecording())
        return;

    if (s_bRecording)
        s_RecDoc.durationSec = (float)(GetWallTimeSec() - s_dRecStartWall);

    EnqueueCurrentRecordingForFinalize(GetWallTimeSec(), true);

    if (userInitiated)
    {
        if (DemoCVarBool("mm_demo_autorecord", true))
            Demos_SetStatusMessage(Loc("Запись остановлена до следующего матча.", "Recording stopped until next match."), false);
        else
            Demos_SetStatusMessage(Loc("Запись остановлена.", "Recording stopped."), false);
    }
}

void Demos_StopRecording(void)
{
    StopRecordingInternal(true);
}

float Demos_GetRecordingElapsed(void)
{
    if (!s_bRecording) return 0.0f;
    return (float)(GetWallTimeSec() - s_dRecStartWall);
}

uint64_t Demos_GetRecordingBytes(void)
{
    if (!s_bRecording || s_wRecDemPath.empty()) return 0;
    return GetFileSizeWide(s_wRecDemPath);
}

const char* Demos_GetRecordingMap(void)
{
    return s_RecDoc.mapName.c_str();
}

int Demos_GetRecordingKills(void) { return s_RecDoc.kills; }
int Demos_GetRecordingDeaths(void) { return s_RecDoc.deaths; }
int Demos_GetRecordingHeadshots(void) { return s_RecDoc.headshots; }
int Demos_GetRecordingBookmarkCount(void) { return (int)s_RecDoc.bookmarks.size(); }

bool Demos_AddBookmark(const char* label)
{
    if (!s_bRecording)
    {
        Demos_SetStatusMessage(Loc("Метки доступны только во время записи.", "Bookmarks are available while recording."), true);
        return false;
    }
    DemoBookmark bm;
    bm.timeSec = Demos_GetRecordingElapsed();
    bm.killsAtMark = s_RecDoc.kills;
    if (label && label[0])
        bm.label = label;
    else
    {
        char buf[64];
        snprintf(buf, sizeof(buf), Loc("Момент #%d", "Highlight #%d"), (int)s_RecDoc.bookmarks.size() + 1);
        bm.label = buf;
    }
    s_RecDoc.bookmarks.push_back(bm);
    s_RecDoc.durationSec = bm.timeSec;
    if (!s_wRecMetaPath.empty())
        WriteMetaFile(s_wRecMetaPath, s_RecDoc);

    char tBuf[32], msg[160];
    Demos_FormatDuration(bm.timeSec, tBuf, sizeof(tBuf));
    snprintf(msg, sizeof(msg), Loc("Метка добавлена: %s (%s)", "Bookmark added: %s (%s)"), bm.label.c_str(), tBuf);
    Demos_SetStatusMessage(msg, false);
    if (gEngfuncs.Con_Printf)
        gEngfuncs.Con_Printf("[Demos] Bookmark @ %s: %s\n", tBuf, bm.label.c_str());
    return true;
}

// -----------------------------------------------------------------------------
// Playback public API
// -----------------------------------------------------------------------------
bool Demos_IsPlayingback(void)
{
    return s_Playback.active || s_Playback.starting || EngineIsPlayingback();
}

const DemoPlaybackState& Demos_GetPlaybackState(void)
{
    return s_Playback;
}

static bool StagePlaybackFile(const std::string& fullPathUtf8, std::string& outStem)
{
    std::wstring srcW = Demos_Utf8ToWide(fullPathUtf8.c_str());
    if (!FileExistsWide(srcW))
        return false;

    std::wstring csDir = GetCstrikeDirWide();
    s_iTmpSlot ^= 1;
    const wchar_t* tmpName = s_iTmpSlot ? L"mm_play_tmp_b.dem" : L"mm_play_tmp_a.dem";
    std::wstring dstW = JoinWide(csDir, tmpName);
    if (FileExistsWide(dstW))
        DeleteFileW(dstW.c_str());

    // Try hardlink first (instant, 0 extra disk space on same NTFS/Linux volume), fallback to CopyFileW
    if (!CreateHardLinkW(dstW.c_str(), srcW.c_str(), NULL))
    {
        if (!CopyFileW(srcW.c_str(), dstW.c_str(), FALSE))
            return false;
    }

    s_wActiveTmpDem = dstW;
    outStem = s_iTmpSlot ? "mm_play_tmp_b" : "mm_play_tmp_a";
    return true;
}

static bool Demos_PlayInternal(const DemoEntry& entry, bool useViewDemo, bool isInternalRestart)
{
    if (entry.fullPath.empty())
        return false;

    s_bPendingReconnect = false;
    s_szPendingReconnectAddr.clear();
    s_bSuppressNextReconnect = false;

    // Remember which server to return to when playback ends (only on fresh launch from live game!)
    if (!isInternalRestart && !s_Playback.active && !s_Playback.starting)
    {
        std::string curMap = ExtractCleanMapName();
        if (!curMap.empty())
        {
            std::string addr = GetCurrentServerAddr();
            if (!IsValidReconnectAddr(addr) && IsValidReconnectAddr(s_szLastConnectedServer))
                addr = s_szLastConnectedServer;
            s_szReturnServerAddr = IsValidReconnectAddr(addr) ? addr : "";
        }
        else
        {
            s_szReturnServerAddr.clear();
        }
        ClearPlaybackRuntimeFlags();
    }

    // Stop active recording cleanly without suppressing autorecord on future matches
    if (s_bRecording || EngineIsRecording())
    {
        StopRecordingInternal(false);
    }

    RestoreLiveBackup();
    ResetHostFramerate();
    ApplyEngineDemoPause(false, false);

    std::string stagedStem;
    if (!StagePlaybackFile(entry.fullPath, stagedStem))
    {
        Demos_SetStatusMessage(Loc("Не удалось подготовить файл демки для запуска.", "Failed to stage demo file for playback."), true);
        return false;
    }

    bool keepSeeking = isInternalRestart && s_Playback.seeking;
    float keepSeekTarget = s_Playback.seekTargetSec;

    // Load metadata & snapshot
    s_Playback = DemoPlaybackState();
    s_PlaybackMeta = MetaDocument();
    s_PlaybackOrigSnap.clear();
    s_PlaybackTimelineIdx = 0;

    std::wstring metaW = Demos_Utf8ToWide(entry.metaPath.c_str());
    if (!entry.metaPath.empty() && FileExistsWide(metaW))
        ReadMetaFile(metaW, s_PlaybackMeta);

    s_Playback.starting = true;
    s_Playback.active = false;
    s_Playback.viewDemoMode = useViewDemo;
    s_Playback.paused = false;
    s_Playback.seeking = keepSeeking;
    s_Playback.seekTargetSec = keepSeeking ? keepSeekTarget : 0.0f;
    s_Playback.speedMult = keepSeeking ? s_flSeekRestoreSpeed : 1.0f;
    s_Playback.elapsedSec = 0.0f;
    s_Playback.totalSec = (s_PlaybackMeta.durationSec > 0.0f) ? s_PlaybackMeta.durationSec : entry.durationSec;
    s_Playback.fullPath = entry.fullPath;
    s_Playback.metaPath = entry.metaPath;
    s_Playback.displayName = entry.displayName;
    s_Playback.mapName = entry.mapName;
    s_Playback.bookmarks = s_PlaybackMeta.bookmarks;
    s_Playback.hasSnapshot = !s_PlaybackMeta.snapshot.empty();
    s_PlaybackOrigSnap = s_PlaybackMeta.snapshot;

    s_szLastRestartPath = entry.fullPath;
    s_bLastRestartViewDemo = useViewDemo;
    s_dPlaybackStartWall = GetWallTimeSec();
    s_dPlaybackLastFrameWall = s_dPlaybackStartWall;
    s_dPlaybackRightHandReapplyWall = 0.0;

    if (s_Playback.hasSnapshot && DemoCVarBool("mm_demo_restore_snapshot", true))
        ApplySnapshot(s_PlaybackOrigSnap);

    if (MasterMenu_IsOpen())
        MasterMenu_Close();

    MasterMenu_ApplyRightHand();

    char cmd[160];
    snprintf(cmd, sizeof(cmd), "%s %s\n", useViewDemo ? "viewdemo" : "playdemo", stagedStem.c_str());

    // ValveSoftware/halflife #1115: disconnect cleanly before invoking playdemo/viewdemo.
    if (!ExtractCleanMapName().empty() && !EngineIsPlayingback())
    {
        strncpy(s_szPendingPlayCmd, cmd, sizeof(s_szPendingPlayCmd) - 1);
        s_szPendingPlayCmd[sizeof(s_szPendingPlayCmd) - 1] = '\0';
        s_bPendingPlayWaitDisconnect = true;
        s_dPendingPlayIssuedWall = s_dPlaybackStartWall;
        s_dPendingPlayDiscSeenWall = 0.0;
        SendCmd("disconnect\n");
    }
    else
    {
        s_bPendingPlayWaitDisconnect = false;
        s_szPendingPlayCmd[0] = '\0';
        SendCmd(cmd);
    }
    return true;
}

bool Demos_Play(const DemoEntry& entry, bool useViewDemo)
{
    return Demos_PlayInternal(entry, useViewDemo, false);
}

void Demos_StopPlayback(void)
{
    double now = GetWallTimeSec();
    ResetHostFramerate();
    ApplyEngineDemoPause(false, false);
    if (EngineIsPlayingback() || s_Playback.active || s_Playback.starting)
        SendCmd("stopdemo\n");
    RestoreLiveBackup();
    s_bPendingPlayWaitDisconnect = false;
    s_szPendingPlayCmd[0] = '\0';
    s_dPlaybackRightHandReapplyWall = 0.0;
    s_dStopSuppressExternalWall = now + 0.6;
    s_Playback = DemoPlaybackState();
    s_PlaybackMeta = MetaDocument();
    s_PlaybackOrigSnap.clear();
    s_PlaybackTimelineIdx = 0;
    ClearPlaybackRuntimeFlags();
    ScheduleReconnectIfNeeded(now);
}

void Demos_TogglePause(void)
{
    if (!s_Playback.active && !EngineIsPlayingback())
        return;
    if (s_Playback.seeking)
    {
        // Clicking Pause cancels an active seek cleanly
        s_Playback.seeking = false;
        s_Playback.seekTargetSec = 0.0f;
        s_Playback.speedMult = s_flSeekRestoreSpeed;
        ResetHostFramerate();
    }
    s_Playback.paused = !s_Playback.paused;
    if (s_Playback.paused)
    {
        ResetHostFramerate();
        ApplyEngineDemoPause(true, false);
    }
    else
    {
        ApplyEngineDemoPause(false, true);
        if (fabsf(s_Playback.speedMult - 1.0f) >= 0.01f && s_dSmoothedRealFps > 5.0)
        {
            double fr = (double)s_Playback.speedMult / s_dSmoothedRealFps;
            if (fr < 0.0005) fr = 0.0005;
            if (fr > 0.1) fr = 0.1;
            ApplyHostFramerate((float)fr);
        }
    }
}

void Demos_SetSpeed(float mult)
{
    if (mult < 0.1f) mult = 0.1f;
    if (mult > 8.0f) mult = 8.0f;
    s_Playback.speedMult = mult;
    if (s_Playback.seeking)
    {
        s_flSeekRestoreSpeed = mult;
        return;
    }
    if (!s_Playback.active && !EngineIsPlayingback())
        return;
    if (s_Playback.paused || fabsf(mult - 1.0f) < 0.01f)
    {
        ResetHostFramerate();
        return;
    }
    double fps = (s_dSmoothedRealFps > 10.0) ? s_dSmoothedRealFps : 100.0;
    double fr = (double)mult / fps;
    if (fr < 0.0005) fr = 0.0005;
    if (fr > 0.1) fr = 0.1;
    ApplyHostFramerate((float)fr);
}

static void Demos_RestartCurrentInternal(bool isSeekRestart)
{
    if (s_szLastRestartPath.empty())
        return;
    if (!isSeekRestart)
    {
        s_Playback.seeking = false;
        s_Playback.seekTargetSec = 0.0f;
    }
    for (const auto& e : s_Entries)
    {
        if (e.fullPath == s_szLastRestartPath)
        {
            Demos_PlayInternal(e, s_bLastRestartViewDemo, true);
            return;
        }
    }
    DemoEntry tmp;
    tmp.fullPath = s_szLastRestartPath;
    tmp.metaPath = MetaPathForDemo(s_szLastRestartPath);
    tmp.displayName = s_Playback.displayName;
    tmp.mapName = s_Playback.mapName;
    tmp.durationSec = s_Playback.totalSec;
    Demos_PlayInternal(tmp, s_bLastRestartViewDemo, true);
}

void Demos_RestartCurrent(void)
{
    Demos_RestartCurrentInternal(false);
}

void Demos_SeekTo(float targetSec)
{
    if (!s_Playback.active && !s_Playback.starting)
        return;
    if (s_Playback.totalSec <= 0.1f)
        return;
    if (targetSec < 0.0f) targetSec = 0.0f;
    if (targetSec > s_Playback.totalSec) targetSec = s_Playback.totalSec;

    if (!s_Playback.seeking)
    {
        s_bSeekRestorePaused = s_Playback.paused;
        s_flSeekRestoreSpeed = s_Playback.speedMult;
    }

    s_Playback.seeking = true;
    s_Playback.seekTargetSec = targetSec;

    if (targetSec + 0.25f < s_Playback.elapsedSec)
    {
        // Backward seek: GoldSrc .dem is forward-only, so restart silently and fast-forward
        Demos_RestartCurrentInternal(true);
        return;
    }

    if (s_Playback.paused)
    {
        s_Playback.paused = false;
        ApplyEngineDemoPause(false, true);
    }
    ApplyHostFramerate(0.08f);
}

// -----------------------------------------------------------------------------
// Library scan & auto-cleanup
// -----------------------------------------------------------------------------
static std::string GuessMapFromFileName(const std::string& fileName)
{
    std::string stem = StripExtUtf8(fileName);
    // Expected: auto_YYYY-MM-DD_HH-MM-SS_<map>
    if (StartsWithInsensitive(stem, "auto_") && stem.size() > 25 && stem[24] == '_')
        return stem.substr(25);
    return "";
}

static void RecomputeExpiryLocked(void)
{
    int retDays = DemoCVarInt("mm_demo_retention_days", 14);
    float maxGb = DemoCVarFloat("mm_demo_max_gb", 5.0f);
    if (retDays < 0) retDays = 0;
    if (maxGb < 0.0f) maxGb = 0.0f;

    FILETIME nowFt;
    GetSystemTimeAsFileTime(&nowFt);
    uint64_t nowU64 = FileTimeToU64(nowFt);
    const uint64_t ticksPerDay = 864000000000ULL;
    uint64_t maxAgeTicks = (uint64_t)retDays * ticksPerDay;
    uint64_t maxBytes = (maxGb > 0.0f) ? (uint64_t)((double)maxGb * 1024.0 * 1024.0 * 1024.0) : 0ULL;

    s_Stats.expiredCount = 0;
    s_Stats.expiredBytes = 0;
    uint64_t keptManagedBytes = 0;

    std::vector<size_t> survivors;
    for (size_t i = 0; i < s_Entries.size(); i++)
    {
        auto& e = s_Entries[i];
        e.willExpire = false;
        bool isPlaying = (s_Playback.active || s_Playback.starting) && (s_Playback.fullPath == e.fullPath);
        if (!e.isManaged || e.favorite || isPlaying)
        {
            if (e.isManaged)
                keptManagedBytes += e.sizeBytes;
            continue;
        }
        uint64_t fileU64 = FileTimeToU64(e.lastWriteTime);
        uint64_t age = (nowU64 > fileU64) ? (nowU64 - fileU64) : 0ULL;
        if (retDays > 0 && age > maxAgeTicks)
        {
            e.willExpire = true;
            s_Stats.expiredCount++;
            s_Stats.expiredBytes += e.sizeBytes;
        }
        else
        {
            survivors.push_back(i);
            keptManagedBytes += e.sizeBytes;
        }
    }

    if (maxBytes > 0 && keptManagedBytes > maxBytes)
    {
        // Sort survivors oldest-first
        std::sort(survivors.begin(), survivors.end(), [](size_t a, size_t b) {
            return FileTimeToU64(s_Entries[a].lastWriteTime) < FileTimeToU64(s_Entries[b].lastWriteTime);
        });
        for (size_t idx : survivors)
        {
            if (keptManagedBytes <= maxBytes)
                break;
            auto& e = s_Entries[idx];
            e.willExpire = true;
            keptManagedBytes = (keptManagedBytes > e.sizeBytes) ? (keptManagedBytes - e.sizeBytes) : 0ULL;
            s_Stats.expiredCount++;
            s_Stats.expiredBytes += e.sizeBytes;
        }
    }
}

void Demos_RefreshList(void)
{
    s_bListDirty = false;
    s_Entries.clear();
    s_Stats = DemoStorageStats();
    s_Stats.resolvedDir = Demos_GetResolvedDir();

    std::wstring wDir = Demos_Utf8ToWide(s_Stats.resolvedDir.c_str());
    DWORD attr = GetFileAttributesW(wDir.c_str());
    s_Stats.dirExists = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));

    // Disk free/total space (walk up to existing parent if folder doesn't exist yet)
    std::wstring queryW = wDir;
    while (!queryW.empty())
    {
        DWORD qa = GetFileAttributesW(queryW.c_str());
        if (qa != INVALID_FILE_ATTRIBUTES && (qa & FILE_ATTRIBUTE_DIRECTORY))
            break;
        size_t pos = queryW.find_last_of(L"\\/");
        if (pos == std::wstring::npos) { queryW.clear(); break; }
        if (pos == 2 && queryW.size() >= 3 && queryW[1] == L':')
        {
            queryW = queryW.substr(0, 3);
            break;
        }
        queryW = queryW.substr(0, pos);
    }
    if (!queryW.empty())
    {
        ULARGE_INTEGER freeAvail, totalBytes, totalFree;
        if (GetDiskFreeSpaceExW(queryW.c_str(), &freeAvail, &totalBytes, &totalFree))
        {
            s_Stats.diskFreeBytes = freeAvail.QuadPart;
            s_Stats.diskTotalBytes = totalBytes.QuadPart;
            s_Stats.diskOk = true;
        }
    }

    if (!s_Stats.dirExists)
        return;

    std::wstring pattern = JoinWide(wDir, L"*.dem");
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        std::string fileName = Demos_WideToUtf8(fd.cFileName);
        if (StartsWithInsensitive(fileName, "mm_rec_") || StartsWithInsensitive(fileName, "mm_play_tmp_"))
            continue;

        DemoEntry e;
        e.fileName = fileName;
        e.fullPath = JoinUtf8(s_Stats.resolvedDir, fileName);
        e.metaPath = MetaPathForDemo(e.fullPath);
        e.lastWriteTime = fd.ftLastWriteTime;
        e.sizeBytes = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;

        std::wstring metaW = Demos_Utf8ToWide(e.metaPath.c_str());
        MetaDocument doc;
        e.hasMeta = FileExistsWide(metaW) && ReadMetaFile(metaW, doc);
        if (e.hasMeta)
        {
            e.displayName = doc.displayName.empty() ? StripExtUtf8(fileName) : doc.displayName;
            e.mapName = doc.mapName.empty() ? GuessMapFromFileName(fileName) : doc.mapName;
            e.serverAddr = doc.serverAddr;
            e.createdIso = doc.createdIso.empty() ? FileTimeToLocalIso(fd.ftLastWriteTime) : doc.createdIso;
            e.durationSec = doc.durationSec;
            e.kills = doc.kills;
            e.deaths = doc.deaths;
            e.headshots = doc.headshots;
            e.favorite = doc.favorite;
            e.recovered = doc.recovered;
            e.hasSnapshot = !doc.snapshot.empty();
            e.bookmarks = doc.bookmarks;
        }
        else
        {
            e.displayName = StripExtUtf8(fileName);
            e.mapName = GuessMapFromFileName(fileName);
            e.createdIso = FileTimeToLocalIso(fd.ftLastWriteTime);
            e.durationSec = 0.0f;
            e.kills = e.deaths = e.headshots = 0;
            e.favorite = false;
            e.recovered = false;
            e.hasSnapshot = false;
        }

        e.isManaged = e.hasMeta || StartsWithInsensitive(fileName, "auto_");

        s_Stats.totalCount++;
        s_Stats.demosBytes += e.sizeBytes;
        if (e.favorite) s_Stats.favoriteCount++;
        if (e.isManaged) s_Stats.managedCount++;
        s_Entries.push_back(e);
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);

    // Default sort: newest first
    std::sort(s_Entries.begin(), s_Entries.end(), [](const DemoEntry& a, const DemoEntry& b) {
        return FileTimeToU64(a.lastWriteTime) > FileTimeToU64(b.lastWriteTime);
    });

    RecomputeExpiryLocked();
}

const std::vector<DemoEntry>& Demos_GetEntries(void)
{
    if (s_bListDirty)
        Demos_RefreshList();
    return s_Entries;
}

const DemoStorageStats& Demos_GetStorageStats(void)
{
    if (s_bListDirty)
        Demos_RefreshList();
    return s_Stats;
}

void Demos_MarkDirtyList(void)
{
    s_bListDirty = true;
}

bool Demos_ToggleFavorite(const std::string& fullPath)
{
    std::wstring metaW = Demos_Utf8ToWide(MetaPathForDemo(fullPath).c_str());
    MetaDocument doc;
    if (FileExistsWide(metaW))
        ReadMetaFile(metaW, doc);
    else
    {
        for (const auto& e : s_Entries)
        {
            if (e.fullPath == fullPath)
            {
                doc.displayName = e.displayName;
                doc.mapName = e.mapName;
                doc.createdIso = e.createdIso;
                break;
            }
        }
    }
    doc.favorite = !doc.favorite;
    bool ok = WriteMetaFile(metaW, doc);
    s_bListDirty = true;
    return ok;
}

bool Demos_Rename(const std::string& fullPath, const std::string& newDisplayName)
{
    std::string trimmed = newDisplayName;
    while (!trimmed.empty() && (trimmed.front() == ' ' || trimmed.front() == '\t')) trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && (trimmed.back() == ' ' || trimmed.back() == '\t')) trimmed.pop_back();
    if (trimmed.empty())
        return false;

    std::wstring metaW = Demos_Utf8ToWide(MetaPathForDemo(fullPath).c_str());
    MetaDocument doc;
    if (FileExistsWide(metaW))
        ReadMetaFile(metaW, doc);
    else
    {
        for (const auto& e : s_Entries)
        {
            if (e.fullPath == fullPath)
            {
                doc.mapName = e.mapName;
                doc.createdIso = e.createdIso;
                break;
            }
        }
    }
    doc.displayName = trimmed;
    bool ok = WriteMetaFile(metaW, doc);
    s_bListDirty = true;
    return ok;
}

bool Demos_Delete(const std::string& fullPath)
{
    if ((s_Playback.active || s_Playback.starting) && s_Playback.fullPath == fullPath)
    {
        Demos_SetStatusMessage(Loc("Остановите просмотр перед удалением этой демки.", "Stop playback before deleting this demo."), true);
        return false;
    }
    std::wstring demW = Demos_Utf8ToWide(fullPath.c_str());
    std::wstring metaW = Demos_Utf8ToWide(MetaPathForDemo(fullPath).c_str());
    bool ok = (DeleteFileW(demW.c_str()) != 0);
    if (FileExistsWide(metaW))
        DeleteFileW(metaW.c_str());
    s_bListDirty = true;
    return ok;
}

int Demos_CleanupExpired(bool dryRun, uint64_t* outBytes)
{
    Demos_RefreshList();
    int count = 0;
    uint64_t bytes = 0;

    std::vector<std::string> toDelete;
    for (const auto& e : s_Entries)
    {
        if (e.willExpire)
        {
            count++;
            bytes += e.sizeBytes;
            if (!dryRun)
                toDelete.push_back(e.fullPath);
        }
    }

    if (!dryRun && !toDelete.empty())
    {
        for (const auto& p : toDelete)
        {
            DeleteFileW(Demos_Utf8ToWide(p.c_str()).c_str());
            std::wstring metaW = Demos_Utf8ToWide(MetaPathForDemo(p).c_str());
            if (FileExistsWide(metaW))
                DeleteFileW(metaW.c_str());
        }
        Demos_RefreshList();
    }

    if (outBytes)
        *outBytes = bytes;
    return count;
}

// -----------------------------------------------------------------------------
// Explorer integration (Windows + Wine/Proton)
// -----------------------------------------------------------------------------
bool Demos_OpenFolderInExplorer(const char* optDirUtf8)
{
    std::string dir = (optDirUtf8 && optDirUtf8[0]) ? NormalizeDirUtf8(optDirUtf8) : Demos_GetResolvedDir();
    Demos_EnsureDirExists(dir);
    std::wstring wDir = Demos_Utf8ToWide(dir.c_str());
    HINSTANCE res = ShellExecuteW(NULL, L"open", wDir.c_str(), NULL, NULL, SW_SHOWNORMAL);
    if ((intptr_t)res <= 32)
    {
        // Fallback explicit explorer.exe
        std::wstring params = L"\"" + wDir + L"\"";
        res = ShellExecuteW(NULL, L"open", L"explorer.exe", params.c_str(), NULL, SW_SHOWNORMAL);
    }
    bool ok = ((intptr_t)res > 32);
    if (!ok)
        Demos_SetStatusMessage(Loc("Не удалось открыть Проводник.", "Failed to open file explorer."), true);
    return ok;
}

bool Demos_RevealFileInExplorer(const std::string& fullPathUtf8)
{
    if (fullPathUtf8.empty())
        return false;

    if (Demos_IsRunningUnderWine())
    {
        // Wine's explorer.exe handles /select, inconsistently across Proton versions -> open parent folder cleanly
        std::string parent = GetParentDirUtf8(fullPathUtf8);
        return Demos_OpenFolderInExplorer(parent.c_str());
    }

    std::wstring wPath = Demos_Utf8ToWide(fullPathUtf8.c_str());
    if (!FileExistsWide(wPath))
        return Demos_OpenFolderInExplorer(GetParentDirUtf8(fullPathUtf8).c_str());

    std::wstring params = L"/select,\"" + wPath + L"\"";
    HINSTANCE res = ShellExecuteW(NULL, L"open", L"explorer.exe", params.c_str(), NULL, SW_SHOWNORMAL);
    return ((intptr_t)res > 32);
}

// -----------------------------------------------------------------------------
// Lifecycle hooks
// -----------------------------------------------------------------------------
void Demos_Init(void)
{
    if (s_bInitialized)
        return;
    s_bInitialized = true;

    ResetHostFramerate();
    CleanupTempPlaybackFiles();
    Demos_EnsureDirExists(Demos_GetDefaultDir());
    RecoverOrphanedRecordings();
    Demos_CleanupExpired(false, NULL);

    if (g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
        s_pfnOrigDeathMsg = g_pMetaHookAPI->HookUserMsg("DeathMsg", __MsgFunc_DemoDeathMsg);

    s_bListDirty = true;
}

void Demos_Shutdown(void)
{
    s_bShuttingDown = true;
    s_bPendingReconnect = false;
    s_szPendingReconnectAddr.clear();
    s_szReturnServerAddr.clear();
    double now = GetWallTimeSec();
    ResetHostFramerate();
    ApplyEngineDemoPause(false, false);
    RestoreLiveBackup();
    ClearPlaybackRuntimeFlags();
    if (s_bRecording || EngineIsRecording())
    {
        if (s_bRecording)
            s_RecDoc.durationSec = (float)(now - s_dRecStartWall);
        EnqueueCurrentRecordingForFinalize(now - 0.5, true);
    }
    ProcessPendingFinalizations(now, true);
    CleanupTempPlaybackFiles();
}

void Demos_OnVidInit(void)
{
    double now = GetWallTimeSec();
    std::string newLvl = ExtractCleanMapName();
    if (s_bRecording && !newLvl.empty() && !s_RecDoc.mapName.empty() && newLvl != s_RecDoc.mapName)
    {
        s_RecDoc.durationSec = (float)(now - s_dRecStartWall);
        EnqueueCurrentRecordingForFinalize(now, true);
    }
    if (!newLvl.empty() && newLvl != s_szCurrentLevel)
    {
        // New match / map change -> allow autorecord again
        s_bUserStoppedThisMap = false;
    }
    s_szCurrentLevel = newLvl;
    s_dLevelEnterWall = now;
}

void Demos_OnReset(void)
{
    // If HUD reset happens right after connecting on the same map, refresh ready timer gently
    if (!s_bRecording && !Demos_IsPlayingback())
        s_dLevelEnterWall = GetWallTimeSec() - 0.5;
}

void Demos_OnFrame(void)
{
    double now = GetWallTimeSec();
    if (s_dPlaybackLastFrameWall > 0.0)
    {
        double dt = now - s_dPlaybackLastFrameWall;
        if (dt > 0.0005 && dt < 0.25)
        {
            double instFps = 1.0 / dt;
            s_dSmoothedRealFps = s_dSmoothedRealFps * 0.92 + instFps * 0.08;
        }
    }
    double frameDt = (s_dPlaybackLastFrameWall > 0.0 && now > s_dPlaybackLastFrameWall && (now - s_dPlaybackLastFrameWall) < 0.5)
        ? (now - s_dPlaybackLastFrameWall) : 0.0;
    s_dPlaybackLastFrameWall = now;

    // 1. Process pending recording finalizations (retries cleanly until hw.dll releases file handles!)
    if (!s_PendingFinalizations.empty())
        ProcessPendingFinalizations(now, false);

    // 1b. Return to previous server after demo ends or Stop is clicked
    if (s_bPendingReconnect && now >= s_dPendingReconnectWall)
    {
        s_bPendingReconnect = false;
        std::string addr = s_szPendingReconnectAddr;
        s_szPendingReconnectAddr.clear();
        if (!s_Playback.active && !s_Playback.starting && !EngineIsPlayingback() &&
            ExtractCleanMapName().empty() && IsValidReconnectAddr(addr))
        {
            char cmd[192];
            snprintf(cmd, sizeof(cmd), "connect %s\n", addr.c_str());
            SendCmd(cmd);
        }
    }

    // Track last connected server while in live game (for return-to-server after demo ends)
    if (!s_Playback.active && !s_Playback.starting && !EngineIsPlayingback())
    {
        std::string idleMap = ExtractCleanMapName();
        if (idleMap.empty())
        {
            s_szCurrentLevel.clear();
            if (!s_bRecording)
                s_bUserStoppedThisMap = false;
        }
        else
        {
            std::string addr = GetCurrentServerAddr();
            if (IsValidReconnectAddr(addr))
                s_szLastConnectedServer = addr;
        }
    }

    // 2. Detect map change / disconnect while recording
    if (s_bRecording)
    {
        std::string curMap = ExtractCleanMapName();
        bool engRec = EngineIsRecording();
        bool grace = (now - s_dRecStartWall) < 2.0;

        if (!grace && (!engRec || curMap.empty() || (!s_RecDoc.mapName.empty() && curMap != s_RecDoc.mapName)))
        {
            s_RecDoc.durationSec = (float)(now - s_dRecStartWall);
            bool mapChanged = (!s_RecDoc.mapName.empty() && curMap != s_RecDoc.mapName);
            EnqueueCurrentRecordingForFinalize(now, engRec);
            if (mapChanged)
                s_bUserStoppedThisMap = false; // new match will auto-record
            ProcessPendingFinalizations(now, false);
        }
        else
        {
            s_RecDoc.durationSec = (float)(now - s_dRecStartWall);

            // Sample visual CVar changes every 1.0s into timeline
            if (DemoCVarBool("mm_demo_save_snapshot", true) && (now - s_dLastTimelinePoll >= 1.0))
            {
                s_dLastTimelinePoll = now;
                if (s_RecDoc.timeline.size() < 2000)
                {
                    int cnt = MasterMenu_GetSnapshotCVarCount();
                    for (int i = 0; i < cnt; i++)
                    {
                        const char* name = MasterMenu_GetSnapshotCVarName(i);
                        if (!IsSnapshotCVar(name)) continue;
                        const char* cur = DemoCVarStr(name, MasterMenu_GetSnapshotCVarDefault(i));
                        std::string curStr = cur ? cur : "";
                        auto it = s_RecLastCvarValues.find(name);
                        if (it == s_RecLastCvarValues.end() || it->second != curStr)
                        {
                            s_RecLastCvarValues[name] = curStr;
                            TimelineEvent ev;
                            ev.timeSec = s_RecDoc.durationSec;
                            ev.key = name;
                            ev.value = curStr;
                            s_RecDoc.timeline.push_back(ev);
                        }
                    }
                }
            }

            // Flush .mmmeta every 15s for crash safety
            if (DemoCVarBool("mm_demo_save_snapshot", true) && (now - s_dLastMetaFlush >= 15.0))
            {
                s_dLastMetaFlush = now;
                if (!s_wRecMetaPath.empty())
                    WriteMetaFile(s_wRecMetaPath, s_RecDoc);
            }
        }
    }

    // 3. Track playback lifecycle
    if (s_bPendingPlayWaitDisconnect)
    {
        bool disconnected = ExtractCleanMapName().empty();
        if (disconnected && s_dPendingPlayDiscSeenWall <= 0.0)
            s_dPendingPlayDiscSeenWall = now;

        bool readyAfterDisc = (s_dPendingPlayDiscSeenWall > 0.0 && (now - s_dPendingPlayDiscSeenWall) >= 0.15);
        bool timedOut = (now - s_dPendingPlayIssuedWall) >= 0.85;
        if (readyAfterDisc || timedOut)
        {
            s_bPendingPlayWaitDisconnect = false;
            s_dPlaybackStartWall = now;
            MasterMenu_ApplyRightHand();
            if (s_szPendingPlayCmd[0])
            {
                SendCmd(s_szPendingPlayCmd);
                s_szPendingPlayCmd[0] = '\0';
            }
        }
    }

    bool engPlay = EngineIsPlayingback();
    if (s_Playback.starting)
    {
        if (s_bPendingPlayWaitDisconnect)
        {
            // Keep waiting cleanly while disconnect settles before firing playdemo/viewdemo
        }
        else if (engPlay)
        {
            s_Playback.starting = false;
            s_Playback.active = true;
            s_dPlaybackStartWall = now;
            s_dPlaybackRightHandReapplyWall = now + 0.35;
            MasterMenu_ApplyRightHand();
            if (s_Playback.seeking)
                ApplyHostFramerate(0.08f);
        }
        else if (now - s_dPlaybackStartWall > 3.5)
        {
            // Failed to start playback
            s_Playback.starting = false;
            s_Playback.active = false;
            s_dPlaybackRightHandReapplyWall = 0.0;
            ResetHostFramerate();
            ApplyEngineDemoPause(false, false);
            RestoreLiveBackup();
            CleanupTempPlaybackFiles();
            ClearPlaybackRuntimeFlags();
            ScheduleReconnectIfNeeded(now);
        }
    }
    else if (s_Playback.active)
    {
        if (s_dPlaybackRightHandReapplyWall > 0.0 && now >= s_dPlaybackRightHandReapplyWall)
        {
            s_dPlaybackRightHandReapplyWall = 0.0;
            MasterMenu_ApplyRightHand();
        }
        if (!engPlay)
        {
            // Playback finished or stopped naturally
            ResetHostFramerate();
            ApplyEngineDemoPause(false, false);
            RestoreLiveBackup();
            s_Playback = DemoPlaybackState();
            s_PlaybackMeta = MetaDocument();
            s_PlaybackOrigSnap.clear();
            s_PlaybackTimelineIdx = 0;
            CleanupTempPlaybackFiles();
            ClearPlaybackRuntimeFlags();
            s_bListDirty = true;
            ScheduleReconnectIfNeeded(now);
        }
        else if (s_Playback.seeking)
        {
            // GoldSrc advances demo time by host_framerate per frame while seeking
            float step = (s_flAppliedHostFramerate > 0.0f) ? s_flAppliedHostFramerate : (float)frameDt;
            s_Playback.elapsedSec += step;

            if (s_Playback.usingSnapshot && s_bSnapshotActive)
            {
                while (s_PlaybackTimelineIdx < s_PlaybackMeta.timeline.size() &&
                       s_PlaybackMeta.timeline[s_PlaybackTimelineIdx].timeSec <= s_Playback.elapsedSec)
                {
                    const auto& ev = s_PlaybackMeta.timeline[s_PlaybackTimelineIdx];
                    if (IsSnapshotCVar(ev.key.c_str()))
                        SetEngineCVarStr(ev.key.c_str(), ev.value.c_str());
                    s_PlaybackTimelineIdx++;
                }
            }

            if (s_Playback.elapsedSec >= s_Playback.seekTargetSec)
            {
                s_Playback.seeking = false;
                s_Playback.seekTargetSec = 0.0f;
                s_Playback.speedMult = s_flSeekRestoreSpeed;
                s_Playback.paused = s_bSeekRestorePaused;
                if (s_Playback.paused)
                {
                    ResetHostFramerate();
                    ApplyEngineDemoPause(true, false);
                }
                else if (fabsf(s_Playback.speedMult - 1.0f) >= 0.01f && s_dSmoothedRealFps > 10.0)
                {
                    double fr = (double)s_Playback.speedMult / s_dSmoothedRealFps;
                    if (fr < 0.0005) fr = 0.0005;
                    if (fr > 0.1) fr = 0.1;
                    ApplyHostFramerate((float)fr);
                }
                else
                {
                    ResetHostFramerate();
                }
            }
        }
        else
        {
            if (IsViewDemoPlayerActive())
            {
                bool dpPaused = GetViewDemoPlayerPaused();
                if (dpPaused != s_Playback.paused)
                {
                    s_Playback.paused = dpPaused;
                    s_bEnginePauseApplied = dpPaused;
                    s_bEnginePauseWasViewDemo = dpPaused;
                    if (s_DemoPausePtrs.pClPaused)
                        *s_DemoPausePtrs.pClPaused = dpPaused ? 1 : 0;
                    if (dpPaused)
                        ResetHostFramerate();
                    else if (fabsf(s_Playback.speedMult - 1.0f) >= 0.01f && s_dSmoothedRealFps > 10.0)
                    {
                        double fr = (double)s_Playback.speedMult / s_dSmoothedRealFps;
                        if (fr < 0.0005) fr = 0.0005;
                        if (fr > 0.1) fr = 0.1;
                        ApplyHostFramerate((float)fr);
                    }
                }
            }
            if (!s_Playback.paused)
            {
                float step = (s_flAppliedHostFramerate > 0.0f)
                    ? s_flAppliedHostFramerate
                    : (float)(frameDt * (double)s_Playback.speedMult);
                s_Playback.elapsedSec += step;

                // Dynamically keep host_framerate aligned with real FPS when speed != 1x
                if (fabsf(s_Playback.speedMult - 1.0f) >= 0.01f && s_dSmoothedRealFps > 10.0)
                {
                    double fr = (double)s_Playback.speedMult / s_dSmoothedRealFps;
                    if (fr < 0.0005) fr = 0.0005;
                    if (fr > 0.1) fr = 0.1;
                    ApplyHostFramerate((float)fr);
                }

                // Apply timeline visual changes during demo playback
                if (s_Playback.usingSnapshot && s_bSnapshotActive)
                {
                    while (s_PlaybackTimelineIdx < s_PlaybackMeta.timeline.size() &&
                           s_PlaybackMeta.timeline[s_PlaybackTimelineIdx].timeSec <= s_Playback.elapsedSec)
                    {
                        const auto& ev = s_PlaybackMeta.timeline[s_PlaybackTimelineIdx];
                        if (IsSnapshotCVar(ev.key.c_str()))
                            SetEngineCVarStr(ev.key.c_str(), ev.value.c_str());
                        s_PlaybackTimelineIdx++;
                    }
                }
            }
        }
    }
    else if (engPlay && now >= s_dStopSuppressExternalWall)
    {
        // External playdemo/viewdemo launched from console
        s_Playback = DemoPlaybackState();
        s_Playback.active = true;
        s_Playback.speedMult = 1.0f;
        s_Playback.mapName = ExtractCleanMapName();
        s_Playback.displayName = s_Playback.mapName.empty() ? "Demo Playback" : s_Playback.mapName;
    }
}

void Demos_OnHudRedraw(float flTime)
{
    (void)flTime;
    if (Demos_IsPlayingback() || s_bRecording || EngineIsRecording())
        return;

    std::string curMap = ExtractCleanMapName();
    if (curMap.empty())
        return;

    if (curMap != s_szCurrentLevel)
    {
        s_szCurrentLevel = curMap;
        s_bUserStoppedThisMap = false;
        s_dLevelEnterWall = GetWallTimeSec();
    }

    if (!DemoCVarBool("mm_demo_autorecord", true) || s_bUserStoppedThisMap)
        return;
    if (!Demos_CanStartRecording())
        return;
    if (GetWallTimeSec() - s_dLevelEnterWall < 1.5)
        return;

    StartRecordingInternal(false);
}
