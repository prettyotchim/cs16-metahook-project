#include "tab_maps.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "master_menu.h"
#include "master_menu_gui.h"

#include <windows.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <cctype>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>

// -----------------------------------------------------------------------------
// MAP MANAGEMENT: Dynamic rotation (maps.ini) & PC map scanning (*.bsp)
// -----------------------------------------------------------------------------
struct MasterMapItem
{
    std::string name;
    bool inRotation;
};

static std::vector<MasterMapItem> s_RotationMaps;
static std::vector<MasterMapItem> s_InstalledMaps;
static std::vector<MasterMapItem> s_RetakeMaps;
static std::vector<MasterMapItem> s_EscalationMaps;
static std::vector<MasterMapItem> s_ScoutsmanMaps;
static std::vector<MasterMapItem> s_WinterMaps;
static bool s_bWinterTab = false;
static int  s_iWinterSubTab = 0; // 0 = Winter Maps, 1 = Snowball Fight mode
static bool s_MapsScanned = false;
static char s_szMapFilter[128] = "";
static std::string s_szMapFeedback = "";
static double s_flMapFeedbackTime = 0.0;

// Drag-and-drop reordering state
static bool s_DragPending = false;
static bool s_DragActive = false;
static bool s_DragFromThumb = false;
static bool s_DragIsWinter = false;
static int  s_DragSourceIdx = -1;
static int  s_DragTargetIdx = -1;
static std::string s_DragMapName;
static ImVec2 s_DragStartMouse(0.0f, 0.0f);
static ImVec2 s_DragGrabOffset(0.0f, 0.0f);
static std::unordered_map<std::string, ImVec2> s_CardAnimPos;
static float s_LastCardW = 0.0f;
static int   s_LastViewId = -1;
static int   s_LastDrawFrame = -1;

static void CancelMapDrag(void)
{
    s_DragPending = false;
    s_DragActive = false;
    s_DragFromThumb = false;
    s_DragSourceIdx = -1;
    s_DragTargetIdx = -1;
    s_DragMapName.clear();
}

void TabMaps_CancelDrag(void)
{
    CancelMapDrag();
}

void TabMaps_SetView(bool winterTab, int winterSubTab, int launchMode, int* pMapLaunchMode)
{
    CancelMapDrag();
    s_bWinterTab = winterTab;
    s_iWinterSubTab = (winterSubTab == 1) ? 1 : 0;
    s_szMapFilter[0] = '\0';
    if (!winterTab && pMapLaunchMode)
    {
        if (launchMode < 0) launchMode = 0;
        if (launchMode > 3) launchMode = 3;
        *pMapLaunchMode = launchMode;
    }
}

static bool CaseInsensitiveContains(const std::string& haystack, const std::string& needle)
{
    if (needle.empty())
        return true;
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

static bool IsWinterMapName(const std::string& name)
{
    std::string lower = name;
    for (char& ch : lower) ch = (char)tolower((unsigned char)ch);
    return lower.find("winter") != std::string::npos ||
           lower.find("xmas") != std::string::npos ||
           lower.find("snow") != std::string::npos ||
           lower.find("frost") != std::string::npos ||
           lower.find("ice") != std::string::npos ||
           lower.find("christmas") != std::string::npos;
}

static void MasterMenu_RebuildWinterMaps(void)
{
    s_WinterMaps.clear();
    auto AddUnique = [&](const std::string& name, bool inRot) {
        for (const auto& existing : s_WinterMaps)
        {
            if (stricmp(existing.name.c_str(), name.c_str()) == 0)
                return;
        }
        MasterMapItem item;
        item.name = name;
        item.inRotation = inRot;
        s_WinterMaps.push_back(item);
    };

    for (const auto& rot : s_RotationMaps)
    {
        if (IsWinterMapName(rot.name))
            AddUnique(rot.name, true);
    }

    // Ensure featured winter maps are always listed in the Winter collection if installed
    static const char* kFeaturedWinter[] = { "de_fort_winter", "bhop_winter_odyssey" };
    for (const char* featuredName : kFeaturedWinter)
    {
        for (const auto& inst : s_InstalledMaps)
        {
            if (stricmp(inst.name.c_str(), featuredName) == 0)
            {
                AddUnique(inst.name, inst.inRotation);
                break;
            }
        }
    }
}

static void MasterMenu_ScanModeMaps(void)
{
    s_RetakeMaps.clear();
    s_EscalationMaps.clear();
    s_ScoutsmanMaps.clear();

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
    ScanCfgFolder("cstrike/addons/amxmodx/configs/scoutsman/*.cfg", s_ScoutsmanMaps);

    auto AddUniqueEsca = [&](const std::string& mapname, bool inRot) {
        for (const auto& existing : s_EscalationMaps)
        {
            if (stricmp(existing.name.c_str(), mapname.c_str()) == 0)
                return;
        }
        MasterMapItem item;
        item.name = mapname;
        item.inRotation = inRot;
        s_EscalationMaps.push_back(item);
    };

    for (const auto& inst : s_InstalledMaps)
    {
        if (stricmp(inst.name.c_str(), "gauntlet_arena") == 0 ||
            strnicmp(inst.name.c_str(), "gauntlet_", 9) == 0)
        {
            AddUniqueEsca(inst.name, inst.inRotation);
        }
    }

    // Also discover curated Escalation arenas from configs/escalation/*.spawns.cfg
    {
        WIN32_FIND_DATAA fd;
        HANDLE hFind = FindFirstFileA("cstrike/addons/amxmodx/configs/escalation/*.spawns.cfg", &fd);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    std::string fn = fd.cFileName;
                    const size_t suffixLen = 11; // ".spawns.cfg"
                    if (fn.length() > suffixLen && stricmp(fn.substr(fn.length() - suffixLen).c_str(), ".spawns.cfg") == 0)
                    {
                        std::string mapname = fn.substr(0, fn.length() - suffixLen);
                        bool inRot = false;
                        if (HasInstalledBSP(mapname, inRot))
                            AddUniqueEsca(mapname, inRot);
                    }
                }
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }
        std::sort(s_EscalationMaps.begin(), s_EscalationMaps.end(), [](const MasterMapItem& a, const MasterMapItem& b) {
            return a.name < b.name;
        });
    }

    MasterMenu_RebuildWinterMaps();
}

static void MasterMenu_RefreshMaps(void)
{
    CancelMapDrag();
    s_CardAnimPos.clear();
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

static void MasterMenu_CommitMapReorder(bool isWinterList, int srcIdx, int dstIdx)
{
    if (srcIdx == dstIdx || srcIdx < 0 || dstIdx < 0)
        return;

    if (!isWinterList)
    {
        if (srcIdx >= (int)s_RotationMaps.size() || dstIdx >= (int)s_RotationMaps.size())
            return;
        MasterMapItem moved = s_RotationMaps[srcIdx];
        s_RotationMaps.erase(s_RotationMaps.begin() + srcIdx);
        s_RotationMaps.insert(s_RotationMaps.begin() + dstIdx, moved);
    }
    else
    {
        if (srcIdx >= (int)s_WinterMaps.size() || dstIdx >= (int)s_WinterMaps.size())
            return;
        MasterMapItem moved = s_WinterMaps[srcIdx];
        s_WinterMaps.erase(s_WinterMaps.begin() + srcIdx);
        s_WinterMaps.insert(s_WinterMaps.begin() + dstIdx, moved);

        // Mirror the new winter order onto the slots occupied by winter maps inside s_RotationMaps
        std::vector<size_t> rotSlots;
        for (size_t i = 0; i < s_RotationMaps.size(); ++i)
        {
            if (IsWinterMapName(s_RotationMaps[i].name))
                rotSlots.push_back(i);
        }

        std::vector<MasterMapItem> orderedInRot;
        for (const auto& wm : s_WinterMaps)
        {
            if (wm.inRotation && IsWinterMapName(wm.name))
                orderedInRot.push_back(wm);
        }

        if (orderedInRot.size() == rotSlots.size())
        {
            for (size_t k = 0; k < rotSlots.size(); ++k)
                s_RotationMaps[rotSlots[k]] = orderedInRot[k];
        }
    }

    MasterMenu_SaveRotationToFile();
    ExecCmd("amx_csdm_reload_maps");
    ExecCmd("say /csdm_reload_maps");

    s_szMapFeedback = (g_MasterSettings.language == 1)
                          ? "Map order saved!"
                          : "Порядок карт сохранён!";
    s_flMapFeedbackTime = ImGui::GetTime();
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
    for (auto& rtk : s_RetakeMaps)
    {
        if (stricmp(rtk.name.c_str(), mapName.c_str()) == 0)
        {
            rtk.inRotation = true;
            break;
        }
    }
    for (auto& esc : s_EscalationMaps)
    {
        if (stricmp(esc.name.c_str(), mapName.c_str()) == 0)
        {
            esc.inRotation = true;
            break;
        }
    }
    for (auto& sm : s_ScoutsmanMaps)
    {
        if (stricmp(sm.name.c_str(), mapName.c_str()) == 0)
        {
            sm.inRotation = true;
            break;
        }
    }
    MasterMenu_RebuildWinterMaps();
    CancelMapDrag();

    MasterMenu_SaveRotationToFile();

    ExecCmd("amx_csdm_reload_maps");
    ExecCmd("say /csdm_reload_maps");

    s_szMapFeedback = (g_MasterSettings.language == 1)
                          ? ("Map \"" + mapName + "\" added to rotation!")
                          : ("Карта \"" + mapName + "\" добавлена в ротацию!");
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
    for (auto& rtk : s_RetakeMaps)
    {
        if (stricmp(rtk.name.c_str(), mapName.c_str()) == 0)
        {
            rtk.inRotation = false;
            break;
        }
    }
    for (auto& esc : s_EscalationMaps)
    {
        if (stricmp(esc.name.c_str(), mapName.c_str()) == 0)
        {
            esc.inRotation = false;
            break;
        }
    }
    for (auto& sm : s_ScoutsmanMaps)
    {
        if (stricmp(sm.name.c_str(), mapName.c_str()) == 0)
        {
            sm.inRotation = false;
            break;
        }
    }
    MasterMenu_RebuildWinterMaps();
    CancelMapDrag();

    MasterMenu_SaveRotationToFile();

    ExecCmd("amx_csdm_reload_maps");
    ExecCmd("say /csdm_reload_maps");

    s_szMapFeedback = (g_MasterSettings.language == 1)
                          ? ("Map \"" + mapName + "\" removed from rotation!")
                          : ("Карта \"" + mapName + "\" удалена из ротации!");
    s_flMapFeedbackTime = ImGui::GetTime();
}

static void SendSnowballConfigCmd(void)
{
    int snFFA     = GetCVarBool("snow_ffa", false) ? 1 : 0;
    int snOne     = GetCVarBool("snow_oneshot", false) ? 1 : 0;
    int snRmb     = ImClamp(GetCVarInt("snow_rmb_mode", 0), 0, 1);
    int snDmg     = ImClamp(GetCVarInt("snow_damage", 35), 15, 100);
    int snGrav    = 800;
    int snBots    = ImClamp(GetCVarInt("snow_bot_count", 6), 0, 12);
    int snFrost   = GetCVarBool("snow_frost", true) ? 1 : 0;
    int snBounce  = GetCVarBool("snow_bounce", true) ? 1 : 0;
    int snGifts   = GetCVarBool("snow_gifts", true) ? 1 : 0;
    int snFire    = GetCVarBool("snow_campfires", true) ? 1 : 0;
    int snTurr    = GetCVarBool("snow_snowman_turret", true) ? 1 : 0;
    int snEvents  = GetCVarBool("snow_events", true) ? 1 : 0;
    int snJingle  = GetCVarBool("snow_jingle", true) ? 1 : 0;
    int snAutoWin = GetCVarBool("snow_auto_winter", true) ? 1 : 0;
    int snHill    = GetCVarBool("snow_hill", true) ? 1 : 0;

    char cmd[192];
    snprintf(cmd, sizeof(cmd), "snowball_set_config %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
             snFFA, snOne, snRmb, snDmg, snGrav, snBots, snFrost, snBounce, snGifts, snFire, snTurr, snEvents, snJingle, snAutoWin, snHill);
    ExecCmd(cmd);
    MasterMenu_MarkDirty(true);
}

static void LaunchSnowballMode(const char* mapName, int* pMapLaunchMode)
{
    bool isAlreadyWinter = (mapName && IsWinterMapName(mapName));
    if (GetCVarBool("snow_auto_winter", true))
    {
        if (!isAlreadyWinter)
            SetCVarBool("wm_winter_dust", true);
        if (GetCVarInt("wm_weather_mode", 0) == 0)
        {
            SetCVarBool("wm_weather_dynamic", false);
            SetCVarInt("wm_weather_mode", 3); // Snowfall
            SetCVarFloat("wm_weather_intensity", isAlreadyWinter ? 0.75f : 1.05f);
            SetCVarFloat("wm_weather_wind", 0.45f);
            SetCVarFloat("wm_weather_size", 1.00f);
            if (!isAlreadyWinter)
            {
                SetCVarBool("wm_weather_snow_cover", true);
                SetCVarFloat("wm_weather_snow_amount", 0.72f);
            }
        }
        else if (!isAlreadyWinter)
        {
            SetCVarBool("wm_weather_snow_cover", true);
        }
    }

    SendSnowballConfigCmd();
    SetCVarInt("amx_gamemode", 4);
    if (pMapLaunchMode)
        *pMapLaunchMode = 0;

    ExecCmd("amx_set_gamemode 4");
    if (mapName && mapName[0])
    {
        char mapCmd[128];
        snprintf(mapCmd, sizeof(mapCmd), "amx_csdm_change_map \"%s\"", mapName);
        ExecCmd(mapCmd);
    }
    MasterMenu_Close();
}

static void DrawWinterSnowballSubTab(float scale, int* pMapLaunchMode)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = ImGui::GetFont();
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float availH = ImMax(80.0f * scale, ImGui::GetContentRegionAvail().y);
    float colGap = 14.0f * scale;
    float col1W = floorf((availW - colGap) * 0.47f);
    float col2W = ImMax(1.0f, availW - col1W - colGap);

    bool bActive = (GetCVarInt("amx_gamemode", 0) == 4);

    // -------------------------------------------------------------------------
    // COLUMN 1: Launch, Holiday Actions, Controls
    // -------------------------------------------------------------------------
    ImGui::BeginChild("WinterSnowCol1", ImVec2(col1W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("SnowLaunchCard", Loc("Снежки на Дасте — Запуск", "Snowball Fight — Launch")))
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(p.InkSoft, "%s", Loc("Статус:", "Status:"));
            ImGui::SameLine(0.0f, 8.0f * scale);
            ImGui::PushFont(monoBold);
            ImGui::TextColored(bActive ? p.Success : p.Muted, "%s",
                               bActive ? Loc("РЕЖИМ АКТИВЕН", "MODE ACTIVE")
                                       : Loc("ВЫКЛЮЧЕН", "OFFLINE"));
            ImGui::PopFont();

            ImGui::Spacing();

            float btnRowW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            if (!bActive)
            {
                if (Tac_Button(Loc("Запустить Dust2 2x2 Xmas (с гирляндами)", "Play Dust2 2x2 Xmas (Garlands)"), ImVec2(btnRowW, 34.0f * scale), TAC_BTN_PRIMARY))
                {
                    LaunchSnowballMode("de_dust2_2x2_xmas", pMapLaunchMode);
                }
            }
            else
            {
                float halfW = floorf((btnRowW - 8.0f * scale) * 0.5f);
                if (Tac_Button(Loc("Перезапуск 2x2 Xmas", "Restart 2x2 Xmas"), ImVec2(halfW, 32.0f * scale), TAC_BTN_PRIMARY))
                {
                    LaunchSnowballMode("de_dust2_2x2_xmas", pMapLaunchMode);
                }
                ImGui::SameLine(0.0f, 8.0f * scale);
                if (Tac_Button(Loc("Остановить (в DM)", "Stop (to DM)"), ImVec2(btnRowW - halfW - 8.0f * scale, 32.0f * scale), TAC_BTN_DANGER))
                {
                    SetCVarInt("amx_gamemode", 0);
                    ExecCmd("amx_set_gamemode 0");
                }
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            // Featured 6-biome parkour / curb-hopping bunnyhop trail: bhop_winter_odyssey
            GLuint odysseyTex = GetMapThumbnailTexture("bhop_winter_odyssey");
            float odThumbW = 112.0f * scale;
            float odThumbH = 63.0f * scale;
            ImVec2 tp0 = ImGui::GetCursorScreenPos();
            ImVec2 tp1(tp0.x + odThumbW, tp0.y + odThumbH);
            ImDrawList* cardDl = ImGui::GetWindowDrawList();
            if (odysseyTex != 0)
            {
                cardDl->AddImageRounded((ImTextureID)(intptr_t)odysseyTex, tp0, tp1,
                                        ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                        IM_COL32(255, 255, 255, 255), 3.0f * scale);
                cardDl->AddRect(tp0, tp1, ImGui::GetColorU32(p.BorderInk), 3.0f * scale, 0, 1.0f);
            }
            else
            {
                cardDl->AddRectFilled(tp0, tp1, ImGui::GetColorU32(p.Well), 3.0f * scale);
                cardDl->AddRect(tp0, tp1, ImGui::GetColorU32(p.BorderInk), 3.0f * scale, 0, 1.0f);
            }
            ImGui::Dummy(ImVec2(odThumbW, odThumbH));
            ImGui::SameLine(0.0f, 10.0f * scale);

            ImGui::BeginGroup();
            {
                ImGui::PushFont(boldFont);
                ImGui::TextColored(p.Ink, "%s", Loc("Бхоп-трасса: Winter Odyssey", "Bhop Trail: Winter Odyssey"));
                ImGui::PopFont();
                ImGui::TextColored(p.InkSoft, "%s", Loc("6 биомов • Бордюры, вода, замок", "6 Biomes • Curbs, water, castle"));
                float subBtnGap = 6.0f * scale;
                float subRowW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                float subHalfW = floorf((subRowW - subBtnGap) * 0.5f);
                if (Tac_Button(Loc("В снежках", "Snowballs"), ImVec2(subHalfW, 26.0f * scale), TAC_BTN_PRIMARY))
                {
                    LaunchSnowballMode("bhop_winter_odyssey", pMapLaunchMode);
                }
                ImGui::SameLine(0.0f, subBtnGap);
                if (Tac_Button(Loc("Свободный бхоп", "Free Bhop (DM)"), ImVec2(subRowW - subHalfW - subBtnGap, 26.0f * scale), TAC_BTN_SECONDARY))
                {
                    SetCVarInt("amx_gamemode", 0);
                    if (pMapLaunchMode)
                        *pMapLaunchMode = 0;
                    ExecCmd("amx_set_gamemode 0");
                    ExecCmd("amx_csdm_change_map \"bhop_winter_odyssey\"");
                    MasterMenu_Close();
                }
            }
            ImGui::EndGroup();
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("SnowActionsCard", Loc("Праздничные действия (в матче)", "Holiday Actions (In-Match)")))
        {
            float rowW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float gap = 8.0f * scale;
            float halfW = floorf((rowW - gap) * 0.5f);
            if (!bActive) ImGui::BeginDisabled();

            if (Tac_Button(Loc("Запустить салют", "Fireworks Show"), ImVec2(halfW, 28.0f * scale), TAC_BTN_PRIMARY))
                ExecCmd("snowball_action fireworks");
            ImGui::SameLine(0.0f, gap);
            if (Tac_Button(Loc("Сбросить подарки", "Drop Gifts"), ImVec2(rowW - halfW - gap, 28.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("snowball_action gifts");

            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));

            if (Tac_Button(Loc("Новогодний джингл", "Holiday Jingle"), ImVec2(halfW, 28.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("snowball_action jingle");
            ImGui::SameLine(0.0f, gap);
            if (Tac_Button(Loc("Мини-событие!", "Random Event!"), ImVec2(rowW - halfW - gap, 28.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("snowball_action event");

            if (!bActive) ImGui::EndDisabled();

            if (!bActive)
            {
                ImGui::Spacing();
                ImGui::TextColored(p.Muted, "%s", Loc("Кнопки активны во время матча в снежки.", "Buttons activate during a Snowball match."));
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("SnowControlsCard", Loc("Управление и фишки", "Controls & Arsenal")))
        {
            auto DrawHintRow = [&](const char* key, const char* desc)
            {
                ImGui::PushFont(monoBold);
                ImGui::TextColored(p.Accent, "%s", key);
                ImGui::PopFont();
                ImGui::SameLine(86.0f * scale);
                ImGui::TextColored(p.InkSoft, "%s", desc);
            };
            DrawHintRow(Loc("ЛКМ", "LMB"), Loc("Клик = дуга • Удержание = ледяной лазер", "Tap = lob • Hold = flat ice laser"));
            DrawHintRow(Loc("ПКМ", "RMB"), Loc("Огненная снежная бомба (3 + реген 8с) / Залп x3", "Explosive snow-bomb (3 + 8s regen) / Volley x3"));
            DrawHintRow("[R]", Loc("Выпить горячее какао (+50 HP, скорость)", "Drink hot cocoa (+50 HP, speed)"));
            DrawHintRow("[G]", Loc("Поставить коробку салюта (раскидывает)", "Place fireworks box (radial push)"));
            DrawHintRow("[Q]", Loc("Поставить снеговика-турель (120 HP)", "Place turret snowman (120 HP)"));
            DrawHintRow(Loc("Цель", "Goal"), Loc("Захватите круг (100%, 3с) и держите до 50 очков", "Capture ring (100%, 3s) & hold to 50 pts"));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, colGap);

    // -------------------------------------------------------------------------
    // COLUMN 2: Gameplay Rules & Festive Modifiers
    // -------------------------------------------------------------------------
    ImGui::BeginChild("WinterSnowCol2", ImVec2(col2W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("SnowRulesCard", Loc("Настройки режима", "Snowball Rules")))
        {
            bool changed = false;

            int ffa = GetCVarBool("snow_ffa", false) ? 1 : 0;
            const char* teamModes[2] = { Loc("Команды (TDM)", "Teams (TDM)"), Loc("Каждый за себя", "Free-For-All") };
            if (Tac_Segmented("SnowFFASeg", &ffa, teamModes, 2, 26.0f))
            {
                SetCVarBool("snow_ffa", ffa != 0);
                changed = true;
            }

            ImGui::Spacing();

            int oneshot = GetCVarBool("snow_oneshot", false) ? 1 : 0;
            const char* hitModes[2] = { Loc("Весёлый (HP)", "Fun (HP)"), Loc("Ваншот (1 хит)", "One-Shot") };
            if (Tac_Segmented("SnowOneShotSeg", &oneshot, hitModes, 2, 26.0f))
            {
                SetCVarBool("snow_oneshot", oneshot != 0);
                changed = true;
            }

            ImGui::Spacing();

            int rmbMode = ImClamp(GetCVarInt("snow_rmb_mode", 0), 0, 1);
            const char* rmbModes[2] = { Loc("ПКМ: Бомба (AoE)", "RMB: Snow-Bomb"), Loc("ПКМ: Залп x3", "RMB: Volley x3") };
            if (Tac_Segmented("SnowRmbSeg", &rmbMode, rmbModes, 2, 26.0f))
            {
                SetCVarInt("snow_rmb_mode", rmbMode);
                changed = true;
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            int bots = ImClamp(GetCVarInt("snow_bot_count", 6), 0, 12);
            if (Tac_SliderInt(Loc("Количество ботов", "Bot Count"), &bots, 0, 12, "%d"))
            {
                SetCVarInt("snow_bot_count", bots);
                changed = true;
            }

            int dmg = ImClamp(GetCVarInt("snow_damage", 35), 15, 100);
            if (oneshot != 0) ImGui::BeginDisabled();
            if (Tac_SliderInt(Loc("Урон снежка", "Snowball Damage"), &dmg, 15, 100, "%d HP"))
            {
                SetCVarInt("snow_damage", dmg);
                changed = true;
            }
            if (oneshot != 0) ImGui::EndDisabled();

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            auto SnowToggle = [&](const char* label, const char* cvar, bool defVal)
            {
                bool v = GetCVarBool(cvar, defVal);
                if (Tac_Toggle(label, &v))
                {
                    SetCVarBool(cvar, v);
                    changed = true;
                }
            };

            SnowToggle(Loc("Царь Ёлки (захват круга до 50 очков)", "King of the Tree (Capture Ring to 50)"), "snow_hill", true);
            SnowToggle(Loc("Обморожение и заморозка (3 хита)", "Frost Chill & Freeze (3 hits)"), "snow_frost", true);
            SnowToggle(Loc("Отскок снежков от стен (рикошет)", "Wall Ricochet Bounce"), "snow_bounce", true);
            SnowToggle(Loc("Подарки со столбом света (бомба/какао/салют)", "Beamed Gifts (Bomb/Cocoa/Salute)"), "snow_gifts", true);
            SnowToggle(Loc("Костры (согревают, лечат, дают какао)", "Warm Campfires (Heal & Cocoa)"), "snow_campfires", true);
            SnowToggle(Loc("Снеговики-турели (кидают снежки)", "Turret Snowmen (Auto-throw)"), "snow_snowman_turret", true);
            SnowToggle(Loc("Мини-события (буран, Санта, бомбы, салют)", "Mini-Events (Blizzard, Santa, Bombs)"), "snow_events", true);
            SnowToggle(Loc("Новогодний джингл (старт / финал)", "Christmas Jingle (Start / End)"), "snow_jingle", true);
            SnowToggle(Loc("Авто-зима на обычном Dust при запуске", "Auto-Winter on plain Dust"), "snow_auto_winter", true);

            if (changed)
                SendSnowballConfigCmd();
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();
}

// -----------------------------------------------------------------------------
// TAB 6: MAP BROWSER (Full-Height Direct Browser, No Subtabs)
// -----------------------------------------------------------------------------
void DrawTab_Maps(float scale, int* pMapLaunchMode)
{
    int curFrame = ImGui::GetFrameCount();
    if (s_LastDrawFrame < 0 || curFrame - s_LastDrawFrame > 1)
    {
        CancelMapDrag();
    }
    s_LastDrawFrame = curFrame;

    if (!s_MapsScanned)
    {
        MasterMenu_RefreshMaps();
    }

    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    int launchMode = pMapLaunchMode ? *pMapLaunchMode : 0;
    if (launchMode < 0 || launchMode > 3)
        launchMode = 0;

    // -------------------------------------------------------------------------
    // Top Toolbar: Search + Clear | Mode Pills | Refresh | Maps: N | Feedback
    // -------------------------------------------------------------------------
    float barH = 26.0f * scale;
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float searchW = ImClamp(availW * 0.21f, 130.0f * scale, 180.0f * scale);

    ImGui::BeginGroup();
    {
        ImGui::SetNextItemWidth(searchW);
        ImGui::InputTextWithHint("##mapfilter", Loc("Поиск карты...", "Search map..."), s_szMapFilter, sizeof(s_szMapFilter));

        if (s_szMapFilter[0] != '\0')
        {
            ImGui::SameLine(0.0f, 4.0f * scale);
            if (Tac_Button("X##clearmap", ImVec2(26.0f * scale, barH), TAC_BTN_DANGER))
            {
                s_szMapFilter[0] = '\0';
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc("Очистить поиск", "Clear search"));
        }

        ImGui::SameLine(0.0f, 10.0f * scale);

        float modeSegW = ImClamp(availW * 0.50f, 380.0f * scale, 470.0f * scale);
        int activeView = s_bWinterTab ? 4 : launchMode;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("MapModeSegWrap", ImVec2(modeSegW, barH), false, ImGuiWindowFlags_NoScrollbar))
        {
            const char* modeTabs[5] = { "DM", "Retake", "Escalation", "Scouts", Loc("Зимние", "Winter") };
            if (Tac_Segmented("MapModeSeg", &activeView, modeTabs, 5, 26.0f))
            {
                if (activeView == 4)
                {
                    s_bWinterTab = true;
                }
                else
                {
                    s_bWinterTab = false;
                    launchMode = activeView;
                    if (pMapLaunchMode)
                        *pMapLaunchMode = launchMode;
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        ImGui::SameLine(0.0f, 10.0f * scale);
        if (Tac_Button(Loc("Обновить", "Refresh"), ImVec2(92.0f * scale, barH), TAC_BTN_SECONDARY))
        {
            MasterMenu_RefreshMaps();
            ExecCmd("mapmenu_refresh");
        }

        const std::vector<MasterMapItem>* pActiveModeMaps = &s_RotationMaps;
        if (s_bWinterTab)
            pActiveModeMaps = &s_WinterMaps;
        else if (launchMode == 1)
            pActiveModeMaps = &s_RetakeMaps;
        else if (launchMode == 2)
            pActiveModeMaps = &s_EscalationMaps;
        else if (launchMode == 3)
            pActiveModeMaps = &s_ScoutsmanMaps;

        if (s_bWinterTab && s_iWinterSubTab == 1)
        {
            ImGui::SameLine(0.0f, 10.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::PushFont(monoBold);
            ImGui::TextColored(p.Accent, "%s", Loc("Режим: Снежки", "Mode: Snowballs"));
            ImGui::PopFont();
        }
        else
        {
            ImGui::SameLine(0.0f, 10.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::PushFont(monoBold);
            ImGui::TextColored(p.Accent, Loc("Карт: %d", "Maps: %d"), (int)pActiveModeMaps->size());
            ImGui::PopFont();
        }

        if (!s_szMapFeedback.empty() && (ImGui::GetTime() - s_flMapFeedbackTime < 3.5))
        {
            ImGui::SameLine(0.0f, 8.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(p.Success, "%s", s_szMapFeedback.c_str());
        }
    }
    ImGui::EndGroup();

    // Separate subtab strip inside Winter tab: [Winter Maps | Snowballs]
    if (s_bWinterTab)
    {
        ImGui::Spacing();
        float subSegW = ImClamp(availW * 0.36f, 260.0f * scale, 360.0f * scale);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("WinterSubTabWrap", ImVec2(subSegW, 26.0f * scale), false, ImGuiWindowFlags_NoScrollbar))
        {
            const char* winterSubTabs[2] = { Loc("Зимние карты", "Winter Maps"), Loc("Снежки", "Snowballs") };
            Tac_Segmented("WinterSubTabSeg", &s_iWinterSubTab, winterSubTabs, 2, 26.0f);
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();
    {
        ImDrawList* divDl = ImGui::GetWindowDrawList();
        ImVec2 divPos = ImGui::GetCursorScreenPos();
        divDl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.BorderInk));
        ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
    }

    if (s_bWinterTab && s_iWinterSubTab == 1 && s_szMapFilter[0] == '\0')
    {
        CancelMapDrag();
        DrawWinterSnowballSubTab(scale, pMapLaunchMode);
        return;
    }

    // -------------------------------------------------------------------------
    // 5-Column Wheel-Scrollable Grid (No visible scrollbar)
    // -------------------------------------------------------------------------
    float scrollAreaH = ImMax(80.0f * scale, ImGui::GetContentRegionAvail().y);
    ImGui::BeginChild("MapGridScrollArea", ImVec2(0.0f, scrollAreaH), false, ImGuiWindowFlags_NoScrollbar);
    {
        const int COLS = 5;
        float spacing = 10.0f * scale;
        float shadowPad = 3.0f * scale;
        float totalAvailW = ImMax(100.0f * scale, ImGui::GetContentRegionAvail().x - shadowPad);
        float cardW = floorf((totalAvailW - spacing * (float)(COLS - 1)) / (float)COLS);
        float thumbH = floorf(cardW * (9.0f / 16.0f));
        float footerH = 58.0f * scale;
        float cardH = thumbH + footerH;

        auto LaunchMapInSelectedMode = [&](const char* mapName)
        {
            int effMode = s_bWinterTab ? 0 : launchMode;
            SetCVarInt("amx_gamemode", effMode);
            if (!s_bWinterTab && pMapLaunchMode)
                *pMapLaunchMode = effMode;

            MasterMenu_SendWeaponsSync();

            char modeCmd[64];
            snprintf(modeCmd, sizeof(modeCmd), "amx_set_gamemode %d", effMode);
            ExecCmd(modeCmd);

            char mapCmd[128];
            snprintf(mapCmd, sizeof(mapCmd), "amx_csdm_change_map \"%s\"", mapName);
            ExecCmd(mapCmd);
            MasterMenu_Close();
        };

        auto DrawCardVisuals = [&](ImDrawList* dl, ImVec2 cardP0, const char* mapName, bool inRotation, bool thumbHovered, bool isDragged)
        {
            ImVec2 cardP1 = ImVec2(cardP0.x + cardW, cardP0.y + cardH);
            ImVec2 thumbP0 = cardP0;
            ImVec2 thumbP1 = ImVec2(cardP0.x + cardW, cardP0.y + thumbH);

            float sh = isDragged ? (6.0f * scale) : (2.0f * scale);
            float round = 2.0f * scale;

            // Drop shadow (larger when lifted during drag)
            ImVec4 shCol = isDragged ? ImVec4(0.0f, 0.0f, 0.0f, 0.42f) : p.ShadowHard;
            dl->AddRectFilled(
                ImVec2(cardP0.x + sh, cardP0.y + sh),
                ImVec2(cardP1.x + sh, cardP1.y + sh),
                ImGui::GetColorU32(shCol),
                round);

            // Card background
            dl->AddRectFilled(cardP0, cardP1, ImGui::GetColorU32(p.Panel), round);

            // Thumbnail image or fallback
            GLuint texId = GetMapThumbnailTexture(mapName);
            if (texId != 0)
            {
                ImU32 imgTint = (thumbHovered || isDragged) ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 230, 230, 245);
                dl->AddImageRounded((ImTextureID)(intptr_t)texId, thumbP0, thumbP1, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                    imgTint, round, ImDrawFlags_RoundCornersTop);
            }
            else
            {
                dl->AddRectFilled(thumbP0, thumbP1, ImGui::GetColorU32(p.Well), round, ImDrawFlags_RoundCornersTop);
                const char* fallbackTxt = "CS 1.6";
                ImVec2 fbSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, fallbackTxt);
                dl->AddText(monoBold, monoBold->FontSize,
                            ImVec2(thumbP0.x + (cardW - fbSz.x) * 0.5f, thumbP0.y + (thumbH - monoBold->FontSize) * 0.5f),
                            ImGui::GetColorU32(p.Muted), fallbackTxt);
            }

            // Status badge in top-right corner of thumbnail
            bool isModeDedicatedTab = (!s_bWinterTab && (launchMode == 1 || launchMode == 2 || launchMode == 3));
            const char* badgeTxt = isModeDedicatedTab
                ? ((launchMode == 1) ? "Retake" : ((launchMode == 2) ? "Escalation" : "Scouts"))
                : (inRotation ? Loc("В ротации", "In Rotation") : Loc("На ПК", "On PC"));
            float badgeFontSize = ImMin(monoBold->FontSize, 11.0f * scale);
            ImVec2 badgeTxtSz = monoBold->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeTxt);
            float badgeW = ImMin(cardW - 12.0f * scale, badgeTxtSz.x + 12.0f * scale);
            float badgeH = 18.0f * scale;
            ImVec2 badgeP0(thumbP0.x + cardW - badgeW - 6.0f * scale, thumbP0.y + 6.0f * scale);
            ImVec2 badgeP1(badgeP0.x + badgeW, badgeP0.y + badgeH);

            ImVec4 badgeCol = (isModeDedicatedTab || inRotation) ? p.Success : p.Accent;
            dl->AddRectFilled(badgeP0, badgeP1, ImGui::GetColorU32(p.HeaderBg));
            dl->AddRect(badgeP0, badgeP1, ImGui::GetColorU32(badgeCol), 0.0f, 0, 1.0f);
            Tac_DrawTruncatedText(dl, monoBold, badgeFontSize,
                                  ImVec2(badgeP0.x + 6.0f * scale, badgeP0.y + (badgeH - badgeFontSize) * 0.5f),
                                  ImMax(0.0f, badgeW - 12.0f * scale),
                                  ImGui::GetColorU32(badgeCol), badgeTxt);

            // Thumbnail hover overlay with Launch badge (only when not dragging)
            if (thumbHovered && !s_DragActive && !isDragged)
            {
                dl->AddRectFilled(thumbP0, thumbP1, IM_COL32(0, 0, 0, 115), round, ImDrawFlags_RoundCornersTop);

                const char* chipTxt = Loc("> Запустить", "> Launch");
                ImVec2 chipSz = boldFont->CalcTextSizeA(boldFont->FontSize, FLT_MAX, 0.0f, chipTxt);
                float chipW = ImMin(cardW - 16.0f * scale, chipSz.x + 18.0f * scale);
                float chipH = 24.0f * scale;
                ImVec2 chipP0(thumbP0.x + (cardW - chipW) * 0.5f, thumbP0.y + (thumbH - chipH) * 0.5f);
                ImVec2 chipP1(chipP0.x + chipW, chipP0.y + chipH);

                dl->AddRectFilled(chipP0, chipP1, ImGui::GetColorU32(p.HeaderBg));
                dl->AddRect(chipP0, chipP1, ImGui::GetColorU32(p.Accent), 0.0f, 0, 1.5f);
                Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                      ImVec2(chipP0.x + 9.0f * scale, chipP0.y + (chipH - boldFont->FontSize) * 0.5f),
                                      ImMax(0.0f, chipW - 18.0f * scale),
                                      ImGui::GetColorU32(p.HeaderText), chipTxt);
            }

            // Card footer bar (Map name)
            ImVec2 footerP0 = ImVec2(cardP0.x, cardP0.y + thumbH);
            dl->AddRectFilled(footerP0, cardP1, ImGui::GetColorU32(p.PanelHi), round, ImDrawFlags_RoundCornersBottom);
            dl->AddLine(footerP0, ImVec2(cardP1.x, footerP0.y), ImGui::GetColorU32(p.LineSoft), 1.0f);

            float textH = boldFont->FontSize;
            float textY = footerP0.y + ((26.0f * scale) - textH) * 0.5f;
            ImVec4 nameCol = (thumbHovered || isDragged) ? p.Accent : p.Ink;
            Tac_DrawTruncatedText(dl, boldFont, textH, ImVec2(cardP0.x + 8.0f * scale, textY),
                                  ImMax(0.0f, cardW - 16.0f * scale), ImGui::GetColorU32(nameCol), mapName, nullptr);

            // If dragged on foreground, also draw a matching static footer button visual so the card looks complete
            if (isDragged)
            {
                float btnMarginX = 6.0f * scale;
                float btnW = ImMax(1.0f, cardW - btnMarginX * 2.0f);
                float btnH = 24.0f * scale;
                ImVec2 bP0(cardP0.x + btnMarginX, footerP0.y + 26.0f * scale);
                ImVec2 bP1(bP0.x + btnW, bP0.y + btnH);
                const char* btnLabel = !inRotation
                    ? ((btnW >= 145.0f * scale) ? Loc("+ Добавить в ротацию", "+ Add to rotation") : Loc("+ В ротацию", "+ Add"))
                    : ((btnW >= 145.0f * scale) ? Loc("Убрать из ротации", "Remove from rotation") : Loc("Убрать", "Remove"));
                dl->AddRectFilled(bP0, bP1, ImGui::GetColorU32(inRotation ? p.Well : p.Accent), 2.0f * scale);
                dl->AddRect(bP0, bP1, ImGui::GetColorU32(inRotation ? p.BorderInk : p.AccentDark), 2.0f * scale, 0, 1.0f);
                ImVec2 lSz = boldFont->CalcTextSizeA(boldFont->FontSize, FLT_MAX, 0.0f, btnLabel);
                Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                      ImVec2(bP0.x + ImMax(4.0f * scale, (btnW - lSz.x) * 0.5f), bP0.y + (btnH - boldFont->FontSize) * 0.5f),
                                      btnW - 8.0f * scale, ImGui::GetColorU32(inRotation ? p.InkSoft : p.AccentText), btnLabel);
            }

            // Outer border
            ImVec4 borderCol = (thumbHovered || isDragged) ? p.Accent : p.BorderInk;
            float borderThick = isDragged ? 2.5f : (thumbHovered ? 2.0f : 1.0f);
            dl->AddRect(cardP0, cardP1, ImGui::GetColorU32(borderCol), round, 0, borderThick);
        };

        auto DrawMapCard = [&](const char* mapName, bool inRotation, int uniqueId, ImVec2* pExplicitPos = nullptr, bool allowDrag = false, int sourceIdx = -1)
        {
            ImGui::PushID(uniqueId);
            ImGui::BeginGroup();

            if (pExplicitPos)
                ImGui::SetCursorScreenPos(*pExplicitPos);

            ImVec2 cardP0 = ImGui::GetCursorScreenPos();
            ImVec2 cardP1 = ImVec2(cardP0.x + cardW, cardP0.y + cardH);
            ImVec2 footerP0 = ImVec2(cardP0.x, cardP0.y + thumbH);

            // 1. Thumbnail hit target (click launches map; drag reorders when allowDrag=true)
            bool thumbReleased = ImGui::InvisibleButton("MapThumbBtn", ImVec2(cardW, thumbH));
            bool thumbHovered = ImGui::IsItemHovered() && !s_DragActive;
            bool thumbPressed = ImGui::IsItemActivated();

            // 2. Title bar hit target (drag reorders cleanly without accidental launch)
            ImGui::SetCursorScreenPos(footerP0);
            ImGui::InvisibleButton("MapTitleDragBtn", ImVec2(cardW, 26.0f * scale));
            bool titlePressed = ImGui::IsItemActivated();
            bool titleHovered = ImGui::IsItemHovered() && !s_DragActive;

            if (allowDrag)
            {
                if ((thumbPressed || titlePressed) && !s_DragActive)
                {
                    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                    {
                        s_DragPending = true;
                        s_DragFromThumb = thumbPressed;
                        s_DragIsWinter = s_bWinterTab;
                        s_DragSourceIdx = sourceIdx;
                        s_DragTargetIdx = sourceIdx;
                        s_DragMapName = mapName;
                        s_DragStartMouse = ImGui::GetIO().MousePos;
                        s_DragGrabOffset = ImVec2(s_DragStartMouse.x - cardP0.x, s_DragStartMouse.y - cardP0.y);
                    }
                    else if (thumbPressed)
                    {
                        // Rapid down+up coalesced into a single frame: still launch cleanly
                        MasterMenu_PlayClickSFX();
                        LaunchMapInSelectedMode(mapName);
                    }
                }
                else if (thumbReleased && !s_DragPending && !s_DragActive)
                {
                    MasterMenu_PlayClickSFX();
                    LaunchMapInSelectedMode(mapName);
                }
            }
            else if (thumbReleased && !s_DragActive)
            {
                MasterMenu_PlayClickSFX();
                LaunchMapInSelectedMode(mapName);
            }

            ImDrawList* dl = ImGui::GetWindowDrawList();
            DrawCardVisuals(dl, cardP0, mapName, inRotation, thumbHovered, false);

            if (thumbHovered)
            {
                if (allowDrag)
                    ImGui::SetTooltip(Loc("Клик — запустить \"%s\"\nЗажмите и перетащите — сменить позицию", "Click — launch \"%s\"\nDrag & drop — reorder"), mapName);
                else
                    ImGui::SetTooltip(Loc("Кликните по превью, чтобы сменить карту на \"%s\"", "Click thumbnail to launch map \"%s\""), mapName);
            }
            else if (titleHovered && allowDrag)
            {
                ImGui::SetTooltip("%s", mapName);
            }

            // Row 2: Action Button in footer (suppressed during active drag)
            bool isModeDedicatedTab = (!s_bWinterTab && (launchMode == 1 || launchMode == 2 || launchMode == 3));
            float btnMarginX = 6.0f * scale;
            float btnW = ImMax(1.0f, cardW - btnMarginX * 2.0f);
            float btnH = 24.0f * scale;
            float btnY = footerP0.y + 26.0f * scale;

            ImGui::SetCursorScreenPos(ImVec2(cardP0.x + btnMarginX, btnY));
            if (s_DragActive)
            {
                ImGui::BeginDisabled();
            }
            if (isModeDedicatedTab)
            {
                const char* modeBtnLabel = Loc("> Запустить", "> Launch");
                if (Tac_Button(modeBtnLabel, ImVec2(btnW, btnH), TAC_BTN_PRIMARY) && !s_DragActive)
                {
                    LaunchMapInSelectedMode(mapName);
                }
                if (ImGui::IsItemHovered() && !s_DragActive)
                {
                    ImGui::SetTooltip(Loc("Запустить карту \"%s\" в режиме %s", "Launch \"%s\" in %s mode"),
                                      mapName, (launchMode == 1) ? "Retake" : ((launchMode == 2) ? "Escalation" : "Scoutsman"));
                }
            }
            else if (!inRotation)
            {
                const char* btnLabel = (btnW >= 145.0f * scale) ? Loc("+ Добавить в ротацию", "+ Add to rotation") : Loc("+ В ротацию", "+ Add");
                if (Tac_Button(btnLabel, ImVec2(btnW, btnH), TAC_BTN_PRIMARY) && !s_DragActive)
                {
                    MasterMenu_AddMapToRotation(mapName);
                }
                if (ImGui::IsItemHovered() && !s_DragActive)
                {
                    ImGui::SetTooltip(Loc("Добавить карту \"%s\" в ротацию CSDM (сохраняется в maps.ini)", "Add map \"%s\" to CSDM rotation (saved in maps.ini)"), mapName);
                }
            }
            else
            {
                const char* btnLabel = (btnW >= 145.0f * scale) ? Loc("Убрать из ротации", "Remove from rotation") : Loc("Убрать", "Remove");
                if (Tac_Button(btnLabel, ImVec2(btnW, btnH), TAC_BTN_SECONDARY) && !s_DragActive)
                {
                    MasterMenu_RemoveMapFromRotation(mapName);
                }
                if (ImGui::IsItemHovered() && !s_DragActive)
                {
                    ImGui::SetTooltip(Loc("Убрать карту \"%s\" из ротации CSDM", "Remove map \"%s\" from CSDM rotation"), mapName);
                }
            }
            if (s_DragActive)
            {
                ImGui::EndDisabled();
            }

            // Right-click context menu (only when not dragging)
            if (!s_DragActive && ImGui::BeginPopupContextItem("CardContext"))
            {
                if (!isModeDedicatedTab)
                {
                    if (inRotation)
                    {
                        if (ImGui::MenuItem(Loc("Убрать из ротации", "Remove from rotation")))
                            MasterMenu_RemoveMapFromRotation(mapName);
                    }
                    else
                    {
                        if (ImGui::MenuItem(Loc("+ Добавить в ротацию", "+ Add to rotation")))
                            MasterMenu_AddMapToRotation(mapName);
                    }
                }
                if (ImGui::MenuItem(Loc("> Запустить карту сейчас", "> Launch map now")))
                    LaunchMapInSelectedMode(mapName);
                ImGui::EndPopup();
            }

            // Advance cursor cleanly to card bottom when not using explicit slot positions
            if (!pExplicitPos)
            {
                ImGui::SetCursorScreenPos(ImVec2(cardP0.x, cardP0.y + cardH));
                ImGui::Dummy(ImVec2(cardW, 1.0f * scale));
            }

            ImGui::EndGroup();
            ImGui::PopID();
        };

        // CASE 1: Empty search filter -> Show maps matching selected tab
        if (s_szMapFilter[0] == '\0')
        {
            const std::vector<MasterMapItem>& activeList =
                s_bWinterTab       ? s_WinterMaps :
                (launchMode == 1)  ? s_RetakeMaps :
                (launchMode == 2)  ? s_EscalationMaps :
                (launchMode == 3)  ? s_ScoutsmanMaps :
                                     s_RotationMaps;

            int curViewId = s_bWinterTab ? 4 : launchMode;
            bool allowDragReorder = (s_bWinterTab || launchMode == 0);

            if (curViewId != s_LastViewId || fabsf(cardW - s_LastCardW) > 1.0f)
            {
                CancelMapDrag();
                s_CardAnimPos.clear();
                s_LastViewId = curViewId;
                s_LastCardW = cardW;
            }

            if (allowDragReorder)
            {
                float rowSpacing = 8.0f * scale;
                int itemCount = (int)activeList.size();
                int numRows = (itemCount > 0) ? ((itemCount + COLS - 1) / COLS) : 0;
                float totalGridH = (numRows > 0) ? ((float)numRows * cardH + (float)(numRows - 1) * rowSpacing + shadowPad) : 0.0f;
                ImVec2 gridOrigin = ImGui::GetCursorScreenPos();
                ImGuiIO& io = ImGui::GetIO();
                float dt = ImClamp(io.DeltaTime, 0.001f, 0.05f);

                auto SlotLocalPos = [&](int slotIdx) -> ImVec2 {
                    int c = slotIdx % COLS;
                    int r = slotIdx / COLS;
                    return ImVec2((float)c * (cardW + spacing), (float)r * (cardH + rowSpacing));
                };

                // Handle active drag state transitions (threshold, cancel, auto-scroll, target slot)
                if (s_DragPending || s_DragActive)
                {
                    if (s_DragSourceIdx < 0 || s_DragSourceIdx >= itemCount ||
                        s_DragIsWinter != s_bWinterTab ||
                        activeList[s_DragSourceIdx].name != s_DragMapName)
                    {
                        CancelMapDrag();
                    }
                    else if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                    {
                        CancelMapDrag();
                    }
                    else if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                    {
                        if (!s_DragActive)
                        {
                            if (ImGui::IsMousePosValid(&io.MousePos) && ImGui::IsMousePosValid(&s_DragStartMouse))
                            {
                                float dx = io.MousePos.x - s_DragStartMouse.x;
                                float dy = io.MousePos.y - s_DragStartMouse.y;
                                if (sqrtf(dx * dx + dy * dy) >= 10.0f * scale)
                                {
                                    s_DragActive = true;
                                }
                            }
                        }

                        if (s_DragActive)
                        {
                            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);

                            // Smooth edge auto-scroll inside MapGridScrollArea
                            float vpTop = ImGui::GetWindowPos().y;
                            float vpBot = vpTop + ImGui::GetWindowHeight();
                            float margin = 44.0f * scale;
                            float curScroll = ImGui::GetScrollY();
                            float maxScroll = ImGui::GetScrollMaxY();
                            float newScroll = curScroll;
                            if (io.MousePos.y < vpTop + margin && curScroll > 0.0f)
                            {
                                float factor = ImClamp(1.0f - (io.MousePos.y - vpTop) / margin, 0.0f, 1.5f);
                                newScroll = ImMax(0.0f, curScroll - 480.0f * scale * factor * dt);
                                ImGui::SetScrollY(newScroll);
                            }
                            else if (io.MousePos.y > vpBot - margin && curScroll < maxScroll)
                            {
                                float factor = ImClamp(1.0f - (vpBot - io.MousePos.y) / margin, 0.0f, 1.5f);
                                newScroll = ImMin(maxScroll, curScroll + 480.0f * scale * factor * dt);
                                ImGui::SetScrollY(newScroll);
                            }
                            gridOrigin.y += (curScroll - newScroll);

                            // Compute target grid slot from dragged card center (live shifting!)
                            float centerLocalX = (io.MousePos.x - s_DragGrabOffset.x) - gridOrigin.x + cardW * 0.5f;
                            float centerLocalY = (io.MousePos.y - s_DragGrabOffset.y) - gridOrigin.y + cardH * 0.5f;
                            int tCol = ImClamp((int)floorf(centerLocalX / (cardW + spacing)), 0, COLS - 1);
                            int tRow = ImClamp((int)floorf(centerLocalY / (cardH + rowSpacing)), 0, ImMax(0, numRows - 1));
                            int tIdx = ImClamp(tRow * COLS + tCol, 0, ImMax(0, itemCount - 1));
                            s_DragTargetIdx = tIdx;
                        }
                    }
                    else // Left mouse released
                    {
                        if (s_DragActive)
                        {
                            int src = s_DragSourceIdx;
                            int dst = s_DragTargetIdx;
                            bool isW = s_DragIsWinter;
                            std::string draggedName = s_DragMapName;
                            ImVec2 dropLocal(
                                (io.MousePos.x - s_DragGrabOffset.x) - gridOrigin.x,
                                (io.MousePos.y - s_DragGrabOffset.y) - gridOrigin.y
                            );
                            CancelMapDrag();

                            if (dst != src)
                            {
                                MasterMenu_CommitMapReorder(isW, src, dst);
                                MasterMenu_PlayClickSFX();
                                // Let the dropped card glide smoothly from release point into its final slot
                                s_CardAnimPos[draggedName] = dropLocal;
                            }
                        }
                        else
                        {
                            bool fromThumb = s_DragFromThumb;
                            std::string clickedMap = s_DragMapName;
                            CancelMapDrag();
                            if (fromThumb && !clickedMap.empty())
                            {
                                MasterMenu_PlayClickSFX();
                                LaunchMapInSelectedMode(clickedMap.c_str());
                            }
                        }
                    }
                }

                // Build live display order (all other cards shift out of the way in real time!)
                std::vector<int> displayOrder(itemCount);
                for (int i = 0; i < itemCount; ++i) displayOrder[i] = i;
                if (s_DragActive && s_DragSourceIdx >= 0 && s_DragSourceIdx < itemCount &&
                    s_DragTargetIdx >= 0 && s_DragTargetIdx < itemCount && s_DragSourceIdx != s_DragTargetIdx)
                {
                    int movedIdx = displayOrder[s_DragSourceIdx];
                    displayOrder.erase(displayOrder.begin() + s_DragSourceIdx);
                    displayOrder.insert(displayOrder.begin() + s_DragTargetIdx, movedIdx);
                }

                // Draw crisp drop-slot placeholder beneath the active drag position
                if (s_DragActive && s_DragTargetIdx >= 0 && s_DragTargetIdx < itemCount)
                {
                    ImVec2 slotLocal = SlotLocalPos(s_DragTargetIdx);
                    ImVec2 ph0(gridOrigin.x + slotLocal.x, gridOrigin.y + slotLocal.y);
                    ImVec2 ph1(ph0.x + cardW, ph0.y + cardH);
                    ImDrawList* bgDl = ImGui::GetWindowDrawList();
                    ImVec4 phBg = ImVec4(p.Accent.x, p.Accent.y, p.Accent.z, MasterTheme_IsDark() ? 0.14f : 0.10f);
                    bgDl->AddRectFilled(ph0, ph1, ImGui::GetColorU32(phBg), 2.0f * scale);
                    bgDl->AddRect(ph0, ph1, ImGui::GetColorU32(p.Accent), 2.0f * scale, 0, 2.0f);

                    const char* dropTxt = Loc("СЮДА", "DROP");
                    ImVec2 dSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, dropTxt);
                    bgDl->AddText(monoBold, monoBold->FontSize,
                                  ImVec2(ph0.x + (cardW - dSz.x) * 0.5f, ph0.y + (cardH - monoBold->FontSize) * 0.5f),
                                  ImGui::GetColorU32(p.Accent), dropTxt);
                }

                // Smoothly animate and draw every non-dragged card
                float lerpT = ImClamp(1.0f - expf(-18.0f * dt), 0.0f, 1.0f);
                for (int slot = 0; slot < itemCount; ++slot)
                {
                    int origIdx = displayOrder[slot];
                    if (s_DragActive && origIdx == s_DragSourceIdx)
                        continue;

                    const MasterMapItem& item = activeList[origIdx];
                    ImVec2 targetLocal = SlotLocalPos(slot);
                    auto it = s_CardAnimPos.find(item.name);
                    if (it == s_CardAnimPos.end())
                    {
                        s_CardAnimPos[item.name] = targetLocal;
                    }
                    else
                    {
                        ImVec2& cur = it->second;
                        cur.x += (targetLocal.x - cur.x) * lerpT;
                        cur.y += (targetLocal.y - cur.y) * lerpT;
                        if (fabsf(targetLocal.x - cur.x) < 0.4f && fabsf(targetLocal.y - cur.y) < 0.4f)
                            cur = targetLocal;
                    }

                    ImVec2 curLocal = s_CardAnimPos[item.name];
                    ImVec2 drawPos(gridOrigin.x + curLocal.x, gridOrigin.y + curLocal.y);
                    DrawMapCard(item.name.c_str(), item.inRotation, origIdx, &drawPos, true, origIdx);
                }

                // Reserve full scrollable area height deterministically (zero layout jump)
                ImGui::SetCursorScreenPos(gridOrigin);
                ImGui::Dummy(ImVec2(totalAvailW, totalGridH));

                // Draw the lifted dragged card on top of everything
                if (s_DragActive && s_DragSourceIdx >= 0 && s_DragSourceIdx < itemCount)
                {
                    const MasterMapItem& draggedItem = activeList[s_DragSourceIdx];
                    ImVec2 dragPos(io.MousePos.x - s_DragGrabOffset.x, io.MousePos.y - s_DragGrabOffset.y);
                    ImDrawList* fgDl = ImGui::GetForegroundDrawList();
                    DrawCardVisuals(fgDl, dragPos, draggedItem.name.c_str(), draggedItem.inRotation, true, true);
                }
            }
            else
            {
                int col = 0;
                for (size_t i = 0; i < activeList.size(); ++i)
                {
                    DrawMapCard(activeList[i].name.c_str(), activeList[i].inRotation, (int)i);

                    col++;
                    if (col < COLS)
                    {
                        ImGui::SameLine(0.0f, spacing);
                    }
                    else
                    {
                        col = 0;
                        ImGui::Spacing();
                    }
                }
            }
        }
        // CASE 2: Active search filter -> Dynamic search in rotation and all installed maps on PC
        else
        {
            CancelMapDrag();
            std::vector<std::string> matchedRotation;
            std::vector<std::string> matchedInstalled;

            for (const auto& rot : s_RotationMaps)
            {
                if (CaseInsensitiveContains(rot.name, s_szMapFilter))
                    matchedRotation.push_back(rot.name);
            }

            for (const auto& inst : s_InstalledMaps)
            {
                if (!inst.inRotation && CaseInsensitiveContains(inst.name, s_szMapFilter))
                    matchedInstalled.push_back(inst.name);
            }

            int uid = 0;
            if (!matchedRotation.empty())
            {
                ImGui::PushFont(boldFont);
                ImGui::TextColored(p.Ink, Loc("КАРТЫ В РОТАЦИИ (%d)", "MAPS IN ROTATION (%d)"), (int)matchedRotation.size());
                ImGui::PopFont();
                ImGui::Separator();
                ImGui::Spacing();

                int col = 0;
                for (const auto& mapName : matchedRotation)
                {
                    DrawMapCard(mapName.c_str(), true, uid++);
                    col++;
                    if (col < COLS) ImGui::SameLine(0.0f, spacing);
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

                ImGui::PushFont(boldFont);
                ImGui::TextColored(p.Success, Loc("НАЙДЕНО НА КОМПЬЮТЕРЕ (%d) — нажмите «+ Добавить в ротацию»:",
                                                  "FOUND ON COMPUTER (%d) — click '+ Add to rotation':"), (int)matchedInstalled.size());
                ImGui::PopFont();
                ImGui::Separator();
                ImGui::Spacing();

                int col = 0;
                for (const auto& mapName : matchedInstalled)
                {
                    DrawMapCard(mapName.c_str(), false, uid++);
                    col++;
                    if (col < COLS) ImGui::SameLine(0.0f, spacing);
                    else { col = 0; ImGui::Spacing(); }
                }
            }

            if (matchedRotation.empty() && matchedInstalled.empty())
            {
                ImGui::Spacing();
                ImGui::TextColored(p.Muted,
                    Loc("Карты по запросу \"%s\" не найдены ни в ротации, ни в папке cstrike/maps/.",
                        "No maps matching \"%s\" found in rotation or in cstrike/maps/."), s_szMapFilter);
            }
        }
    }
    ImGui::EndChild();
}
