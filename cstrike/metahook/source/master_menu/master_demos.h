#pragma once

#include <winsock2.h>
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <string>
#include <vector>

struct DemoBookmark
{
    float       timeSec;
    int         killsAtMark;
    std::string label;
};

struct DemoEntry
{
    std::string fileName;       // e.g. "auto_2026-12-29_13-20-01_de_dust2.dem"
    std::string fullPath;       // UTF-8 full path to .dem
    std::string metaPath;       // UTF-8 full path to .mmmeta
    std::string displayName;    // custom title or file stem
    std::string mapName;        // e.g. "de_dust2"
    std::string serverAddr;
    std::string createdIso;     // "2026-12-29 13:20"
    FILETIME    lastWriteTime;
    uint64_t    sizeBytes;
    float       durationSec;
    int         kills;
    int         deaths;
    int         headshots;
    bool        favorite;
    bool        recovered;
    bool        hasMeta;
    bool        hasSnapshot;
    bool        isManaged;      // auto_*.dem or has .mmmeta (safe for auto-cleanup)
    bool        willExpire;     // computed during refresh (retention or max_gb)
    std::vector<DemoBookmark> bookmarks;
};

struct DemoStorageStats
{
    std::string resolvedDir;    // UTF-8 absolute path
    int         totalCount;
    int         favoriteCount;
    int         managedCount;
    int         expiredCount;
    uint64_t    demosBytes;
    uint64_t    expiredBytes;
    uint64_t    diskFreeBytes;
    uint64_t    diskTotalBytes;
    bool        dirExists;
    bool        diskOk;
};

struct DemoPlaybackState
{
    bool        active;
    bool        starting;
    bool        viewDemoMode;
    bool        paused;
    bool        seeking;
    bool        hasSnapshot;
    bool        usingSnapshot;
    float       speedMult;
    float       elapsedSec;
    float       totalSec;
    float       seekTargetSec;
    std::string fullPath;
    std::string metaPath;
    std::string displayName;
    std::string mapName;
    std::vector<DemoBookmark> bookmarks;
};

// Runtime environment
bool Demos_IsRunningUnderWine(void);

// Lifecycle hooks (wired from plugins.cpp / master_menu.cpp)
void Demos_Init(void);
void Demos_Shutdown(void);
void Demos_OnVidInit(void);
void Demos_OnReset(void);
void Demos_OnFrame(void);
void Demos_OnHudRedraw(float flTime);

// Recording control
bool        Demos_IsRecording(void);
bool        Demos_IsStoppedThisMap(void);
bool        Demos_CanStartRecording(void);
bool        Demos_StartRecording(void);
void        Demos_StopRecording(void); // Manual stop: keeps paused for current map, resumes next match if autorecord=1
float       Demos_GetRecordingElapsed(void);
uint64_t    Demos_GetRecordingBytes(void);
const char* Demos_GetRecordingMap(void);
int         Demos_GetRecordingKills(void);
int         Demos_GetRecordingDeaths(void);
int         Demos_GetRecordingHeadshots(void);
int         Demos_GetRecordingBookmarkCount(void);
bool        Demos_AddBookmark(const char* label);

// Snapshot / live-config guard
bool        Demos_IsSnapshotActive(void);
const char* Demos_GetLiveBackupValue(const char* cvarName);

// Playback control
bool                     Demos_IsPlayingback(void);
const DemoPlaybackState& Demos_GetPlaybackState(void);
bool                     Demos_Play(const DemoEntry& entry, bool useViewDemo);
void                     Demos_StopPlayback(void);
void                     Demos_TogglePause(void);
void                     Demos_SetSpeed(float mult);
void                     Demos_SetUseSnapshot(bool useSnap);
void                     Demos_RestartCurrent(void);
void                     Demos_SeekTo(float targetSec);

// Playback overlay / cursor / hide-UI controls (independent from L Master Menu)
bool        Demos_IsControlPanelOpen(void);
void        Demos_SetControlPanelOpen(bool open);
void        Demos_ToggleControlPanel(void);
bool        Demos_IsHudHidden(void);
void        Demos_SetHudHidden(bool hidden);
void        Demos_ToggleHudHidden(void);
bool        Demos_MatchesKeyName(const char* cvarName, const char* keyName);
const char* Demos_GetReturnServer(void);

// Library & storage
std::string                   Demos_GetDefaultDir(void);
std::string                   Demos_GetResolvedDir(void);
void                          Demos_RefreshList(void);
const std::vector<DemoEntry>& Demos_GetEntries(void);
const DemoStorageStats&       Demos_GetStorageStats(void);
bool                          Demos_ToggleFavorite(const std::string& fullPath);
bool                          Demos_Rename(const std::string& fullPath, const std::string& newDisplayName);
bool                          Demos_Delete(const std::string& fullPath);
int                           Demos_CleanupExpired(bool dryRun, uint64_t* outBytes);
void                          Demos_MarkDirtyList(void);

// Explorer integration (Windows + Wine/Proton safe)
bool Demos_EnsureDirExists(const std::string& dirUtf8);
bool Demos_OpenFolderInExplorer(const char* optDirUtf8 = nullptr);
bool Demos_RevealFileInExplorer(const std::string& fullPathUtf8);

// UI helpers (defined in tab_settings_demos.cpp)
void DrawTab_SettingsDemos(float scale, int* piWaitingDemoBind);
void TabSettingsDemos_SetSubTab(int idx);
void Demos_DrawPlaybackOverlay(float scale, int scrW, int scrH, bool bMenuOpen);
bool Demos_ShouldDrawPlaybackOverlay(void);
const char* Demos_GetStatusMessage(void);
bool        Demos_IsStatusError(void);
void        Demos_SetStatusMessage(const char* msg, bool isError = false);

// UTF-8 / UTF-16 helpers (reused by gui_common.cpp)
std::wstring Demos_Utf8ToWide(const char* utf8);
std::string  Demos_WideToUtf8(const wchar_t* wide);
void         Demos_FormatBytes(uint64_t bytes, char* out, size_t outSize);
void         Demos_FormatDuration(float sec, char* out, size_t outSize);
