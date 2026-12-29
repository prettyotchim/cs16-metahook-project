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

enum DmMapSubTab
{
    DM_SUB_ALL = 0,
    DM_SUB_CLASSIC,
    DM_SUB_CSS,
    DM_SUB_SMALL,
    DM_SUB_VALORANT,
    DM_SUB_WINTER,
    DM_SUB_COUNT
};

static std::vector<MasterMapItem> s_RotationMaps;
static std::vector<MasterMapItem> s_DmClassicMaps;
static std::vector<MasterMapItem> s_DmCssMaps;
static std::vector<MasterMapItem> s_DmSmallMaps;
static std::vector<MasterMapItem> s_DmValorantMaps;
static std::vector<MasterMapItem> s_InstalledMaps;
static std::vector<MasterMapItem> s_RetakeMaps;
static std::vector<MasterMapItem> s_EscalationMaps;
static std::vector<MasterMapItem> s_ScoutsmanMaps;
static std::vector<MasterMapItem> s_WinterMaps;
static std::vector<MasterMapItem> s_BhopMaps;
static bool s_bOthersTab = false;
static int  s_iOthersSubTab = 0; // 0 = Snowballs, 1 = BHOP
static int  s_iDmSubTab = DM_SUB_ALL;
static bool s_MapsScanned = false;
static char s_szMapFilter[128] = "";
static std::string s_szMapFeedback = "";
static double s_flMapFeedbackTime = 0.0;

// Confirmation modal state for removing a map from rotation
static bool s_OpenRemoveConfirm = false;
static bool s_RemoveConfirmVisible = false;
static std::string s_PendingRemoveMap;

// Drag-and-drop reordering state
static bool s_DragPending = false;
static bool s_DragActive = false;
static bool s_DragFromThumb = false;
static int  s_DragViewId = -1;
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
    s_DragViewId = -1;
    s_DragSourceIdx = -1;
    s_DragTargetIdx = -1;
    s_DragMapName.clear();
}

static void RequestRemoveMapConfirm(const std::string& mapName)
{
    CancelMapDrag();
    s_PendingRemoveMap = mapName;
    s_OpenRemoveConfirm = true;
}

bool TabMaps_CancelRemoveConfirmIfOpen(void)
{
    if (s_RemoveConfirmVisible || s_OpenRemoveConfirm)
    {
        s_OpenRemoveConfirm = false;
        s_RemoveConfirmVisible = false;
        s_PendingRemoveMap.clear();
        return true;
    }
    return false;
}

void TabMaps_CancelDrag(void)
{
    CancelMapDrag();
}

void TabMaps_SetView(bool othersTab, int othersSubTab, int launchMode, int dmSubTab, int* pMapLaunchMode)
{
    CancelMapDrag();
    TabMaps_CancelRemoveConfirmIfOpen();
    s_bOthersTab = othersTab;
    s_iOthersSubTab = (othersSubTab == 1) ? 1 : 0;
    s_szMapFilter[0] = '\0';
    if (!othersTab)
    {
        if (launchMode < 0) launchMode = 0;
        if (launchMode > 3) launchMode = 3;
        if (pMapLaunchMode)
            *pMapLaunchMode = launchMode;
        if (dmSubTab >= 0 && dmSubTab < DM_SUB_COUNT)
            s_iDmSubTab = dmSubTab;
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

static std::string ToLowerStr(const std::string& name)
{
    std::string lower = name;
    for (char& ch : lower) ch = (char)tolower((unsigned char)ch);
    return lower;
}

static bool IsClassicMapName(const std::string& name)
{
    static const char* kClassicMaps[] = {
        "de_dust2",
        "de_mirage",
        "de_inferno",
        "de_tuscan",
        "de_aztec",
        "cs_mansion"
    };
    for (const char* m : kClassicMaps)
    {
        if (stricmp(name.c_str(), m) == 0)
            return true;
    }
    return false;
}

static bool IsCssMapName(const std::string& name)
{
    static const char* kExplicitCssMaps[] = {
        "css_dust2night_go",
        "css_mirage_go",
        "css_inferno",
        "css_overpass",
        "de_ancient_csgo",
        "css_nuke_winter",
        "css_cbble",
        "css_trainwinter_go",
        "de_bank_csgo",
        "css_miragewinter_go"
    };
    for (const char* m : kExplicitCssMaps)
    {
        if (stricmp(name.c_str(), m) == 0)
            return true;
    }
    std::string lower = ToLowerStr(name);
    return (lower.rfind("css_", 0) == 0) ||
           (lower.length() >= 5 && lower.compare(lower.length() - 5, 5, "_csgo") == 0);
}

static bool IsSmallMapName(const std::string& name)
{
    static const char* kSmallMaps[] = {
        "cs_mansion",
        "aim_training_outside",
        "cs_japansion",
        "gg_death-arena_cs16"
    };
    for (const char* m : kSmallMaps)
    {
        if (stricmp(name.c_str(), m) == 0)
            return true;
    }
    return false;
}

static bool IsValorantMapName(const std::string& name)
{
    std::string lower = ToLowerStr(name);
    return lower.find("valorant") != std::string::npos;
}

static bool IsWinterMapName(const std::string& name)
{
    std::string lower = ToLowerStr(name);
    return lower.find("winter") != std::string::npos ||
           lower.find("xmas") != std::string::npos ||
           lower.find("snow") != std::string::npos ||
           lower.find("frost") != std::string::npos ||
           lower.find("ice") != std::string::npos ||
           lower.find("christmas") != std::string::npos;
}

static bool IsBhopMapName(const std::string& name)
{
    std::string lower = ToLowerStr(name);
    return lower.rfind("bhop_", 0) == 0;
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

static void MasterMenu_RebuildBhopMaps(void)
{
    s_BhopMaps.clear();
    for (const auto& inst : s_InstalledMaps)
    {
        if (IsBhopMapName(inst.name))
            s_BhopMaps.push_back(inst);
    }
    // Keep featured bhop_winter_odyssey pinned first
    std::sort(s_BhopMaps.begin(), s_BhopMaps.end(), [](const MasterMapItem& a, const MasterMapItem& b) {
        bool aFeat = (stricmp(a.name.c_str(), "bhop_winter_odyssey") == 0);
        bool bFeat = (stricmp(b.name.c_str(), "bhop_winter_odyssey") == 0);
        if (aFeat != bFeat) return aFeat;
        return a.name < b.name;
    });
}

static void MasterMenu_RebuildDmCategories(bool keepWinterOrder = false)
{
    s_DmClassicMaps.clear();
    s_DmCssMaps.clear();
    s_DmSmallMaps.clear();
    s_DmValorantMaps.clear();

    for (const auto& rot : s_RotationMaps)
    {
        if (IsClassicMapName(rot.name))
            s_DmClassicMaps.push_back(rot);
        if (IsCssMapName(rot.name))
            s_DmCssMaps.push_back(rot);
        if (IsSmallMapName(rot.name))
            s_DmSmallMaps.push_back(rot);
        if (IsValorantMapName(rot.name))
            s_DmValorantMaps.push_back(rot);
    }

    if (!keepWinterOrder)
        MasterMenu_RebuildWinterMaps();
    MasterMenu_RebuildBhopMaps();
}

static std::vector<MasterMapItem>* GetDmSubTabVector(int dmSubTab)
{
    switch (dmSubTab)
    {
    case DM_SUB_CLASSIC:  return &s_DmClassicMaps;
    case DM_SUB_CSS:      return &s_DmCssMaps;
    case DM_SUB_SMALL:    return &s_DmSmallMaps;
    case DM_SUB_VALORANT: return &s_DmValorantMaps;
    case DM_SUB_WINTER:   return &s_WinterMaps;
    case DM_SUB_ALL:
    default:              return &s_RotationMaps;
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

    MasterMenu_RebuildDmCategories(false);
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

static void MasterMenu_CommitMapReorder(int dmSubTab, int srcIdx, int dstIdx)
{
    if (srcIdx == dstIdx || srcIdx < 0 || dstIdx < 0)
        return;

    std::vector<MasterMapItem>* pList = GetDmSubTabVector(dmSubTab);
    if (!pList || srcIdx >= (int)pList->size() || dstIdx >= (int)pList->size())
        return;

    if (dmSubTab == DM_SUB_ALL)
    {
        MasterMapItem moved = s_RotationMaps[srcIdx];
        s_RotationMaps.erase(s_RotationMaps.begin() + srcIdx);
        s_RotationMaps.insert(s_RotationMaps.begin() + dstIdx, moved);
        MasterMenu_RebuildDmCategories(false);
    }
    else
    {
        // Remember which slots in s_RotationMaps belong to this subtab's in-rotation maps
        std::vector<std::string> viewRotNames;
        viewRotNames.reserve(pList->size());
        for (const auto& item : *pList)
        {
            if (item.inRotation)
                viewRotNames.push_back(item.name);
        }

        MasterMapItem moved = (*pList)[srcIdx];
        pList->erase(pList->begin() + srcIdx);
        pList->insert(pList->begin() + dstIdx, moved);

        std::vector<size_t> rotSlots;
        for (size_t i = 0; i < s_RotationMaps.size(); ++i)
        {
            for (const auto& name : viewRotNames)
            {
                if (stricmp(s_RotationMaps[i].name.c_str(), name.c_str()) == 0)
                {
                    rotSlots.push_back(i);
                    break;
                }
            }
        }

        std::vector<MasterMapItem> orderedInRot;
        for (const auto& item : *pList)
        {
            if (item.inRotation)
                orderedInRot.push_back(item);
        }

        if (orderedInRot.size() == rotSlots.size())
        {
            for (size_t k = 0; k < rotSlots.size(); ++k)
                s_RotationMaps[rotSlots[k]] = orderedInRot[k];
        }

        MasterMenu_RebuildDmCategories(dmSubTab == DM_SUB_WINTER);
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
    MasterMenu_RebuildDmCategories(false);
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
    MasterMenu_RebuildDmCategories(false);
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

static void LaunchFreeMap(const char* mapName, int* pMapLaunchMode)
{
    SetCVarInt("amx_gamemode", 0);
    if (pMapLaunchMode)
        *pMapLaunchMode = 0;

    MasterMenu_SendWeaponsSync();
    ExecCmd("amx_set_gamemode 0");
    if (mapName && mapName[0])
    {
        char mapCmd[128];
        snprintf(mapCmd, sizeof(mapCmd), "amx_csdm_change_map \"%s\"", mapName);
        ExecCmd(mapCmd);
    }
    MasterMenu_Close();
}

static void DrawOthersModeCard(const char* id, const char* thumbMap, const char* title,
                               const char* subtitle, const char* badgeText, ImVec4 badgeCol,
                               bool active, float width, float height, float scale, bool* outClicked)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + width, p0.y + height);
    bool clicked = ImGui::InvisibleButton(id, ImVec2(width, height));
    bool hovered = ImGui::IsItemHovered();
    if (clicked)
    {
        MasterMenu_PlayClickSFX();
        if (outClicked) *outClicked = true;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    float round = 3.0f * scale;
    float sh = active ? (3.0f * scale) : (2.0f * scale);
    dl->AddRectFilled(ImVec2(p0.x + sh, p0.y + sh), ImVec2(p1.x + sh, p1.y + sh),
                      ImGui::GetColorU32(p.ShadowHard), round);

    ImVec4 bgCol = active ? p.HeaderBg : (hovered ? p.PanelHi : p.Panel);
    dl->AddRectFilled(p0, p1, ImGui::GetColorU32(bgCol), round);

    if (active)
    {
        float barH = ImMax(3.0f, 3.5f * scale);
        dl->AddRectFilled(ImVec2(p0.x, p1.y - barH), p1, ImGui::GetColorU32(p.Accent), round, ImDrawFlags_RoundCornersBottom);
    }

    // Left 16:9 thumbnail inside tile
    float pad = 10.0f * scale;
    float thumbH = height - pad * 2.0f;
    float thumbW = floorf(thumbH * (16.0f / 9.0f));
    ImVec2 t0(p0.x + pad, p0.y + pad);
    ImVec2 t1(t0.x + thumbW, t0.y + thumbH);
    GLuint texId = (thumbMap && thumbMap[0]) ? GetMapThumbnailTexture(thumbMap) : 0;
    if (texId != 0)
    {
        dl->AddImageRounded((ImTextureID)(intptr_t)texId, t0, t1,
                            ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                            active || hovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(220, 220, 220, 235),
                            2.0f * scale);
    }
    else
    {
        dl->AddRectFilled(t0, t1, ImGui::GetColorU32(p.Well), 2.0f * scale);
        const char* fb = "MODE";
        ImVec2 fbSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, fb);
        dl->AddText(monoBold, monoBold->FontSize,
                    ImVec2(t0.x + (thumbW - fbSz.x) * 0.5f, t0.y + (thumbH - monoBold->FontSize) * 0.5f),
                    ImGui::GetColorU32(p.Muted), fb);
    }
    dl->AddRect(t0, t1, ImGui::GetColorU32(active ? p.Accent : p.BorderInk), 2.0f * scale, 0, active ? 1.5f : 1.0f);

    // Right text block
    float textX = t1.x + 12.0f * scale;
    float rightEdge = p1.x - pad;
    float badgeFontSize = ImMin(monoBold->FontSize, 11.0f * scale);
    float badgeW = 0.0f;
    if (badgeText && badgeText[0])
    {
        ImVec2 bSz = monoBold->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeText);
        badgeW = bSz.x + 14.0f * scale;
        float badgeH = 20.0f * scale;
        ImVec2 b0(rightEdge - badgeW, p0.y + pad + 1.0f * scale);
        ImVec2 b1(rightEdge, b0.y + badgeH);
        ImVec4 bBg = active ? ImVec4(badgeCol.x, badgeCol.y, badgeCol.z, 0.22f) : p.Well;
        dl->AddRectFilled(b0, b1, ImGui::GetColorU32(bBg), 2.0f * scale);
        dl->AddRect(b0, b1, ImGui::GetColorU32(badgeCol), 2.0f * scale, 0, 1.0f);
        dl->AddText(monoBold, badgeFontSize,
                    ImVec2(b0.x + 7.0f * scale, b0.y + (badgeH - badgeFontSize) * 0.5f),
                    ImGui::GetColorU32(badgeCol), badgeText);
    }

    float titleSize = boldFont->FontSize + 2.0f * scale;
    float maxTitleW = ImMax(10.0f, (badgeW > 0.0f ? (rightEdge - badgeW - 8.0f * scale) : rightEdge) - textX);
    ImVec4 titleCol = active ? p.HeaderText : p.Ink;
    Tac_DrawTruncatedText(dl, boldFont, titleSize, ImVec2(textX, p0.y + pad + 2.0f * scale),
                          maxTitleW, ImGui::GetColorU32(titleCol), title);

    float maxSubW = ImMax(10.0f, rightEdge - textX);
    ImVec4 subCol = active ? ImVec4(p.HeaderText.x, p.HeaderText.y, p.HeaderText.z, 0.80f) : p.InkSoft;
    Tac_DrawTruncatedText(dl, regFont, regFont->FontSize, ImVec2(textX, p0.y + pad + titleSize + 7.0f * scale),
                          maxSubW, ImGui::GetColorU32(subCol), subtitle);

    // Outer border
    dl->AddRect(p0, p1, ImGui::GetColorU32(active ? p.Accent : (hovered ? p.InkSoft : p.BorderInk)),
                round, 0, active ? 2.0f : 1.5f);
}

static void DrawOthersSnowballSubTab(float scale, int* pMapLaunchMode)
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
    ImGui::BeginChild("OthersSnowCol1", ImVec2(col1W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("SnowLaunchCard", Loc("Снежки — Запуск", "Snowball Fight — Launch")))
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

            // Clean 16:9 Dust2 Xmas banner preview
            float bannerMaxW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float bannerH = ImMin(150.0f * scale, floorf(bannerMaxW * (9.0f / 16.0f)));
            float bannerW = floorf(bannerH * (16.0f / 9.0f));
            if (bannerW > bannerMaxW)
            {
                bannerW = bannerMaxW;
                bannerH = floorf(bannerW * (9.0f / 16.0f));
            }
            float offsetX = floorf((bannerMaxW - bannerW) * 0.5f);
            ImVec2 curPos = ImGui::GetCursorScreenPos();
            ImVec2 bp0(curPos.x + offsetX, curPos.y);
            ImVec2 bp1(bp0.x + bannerW, bp0.y + bannerH);
            ImDrawList* cardDl = ImGui::GetWindowDrawList();
            GLuint dustXmasTex = GetMapThumbnailTexture("de_dust2_2x2_xmas");
            if (dustXmasTex != 0)
            {
                cardDl->AddImageRounded((ImTextureID)(intptr_t)dustXmasTex, bp0, bp1,
                                        ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                        IM_COL32(255, 255, 255, 255), 3.0f * scale);
            }
            else
            {
                cardDl->AddRectFilled(bp0, bp1, ImGui::GetColorU32(p.Well), 3.0f * scale);
            }
            cardDl->AddRect(bp0, bp1, ImGui::GetColorU32(bActive ? p.Success : p.BorderInk), 3.0f * scale, 0, bActive ? 1.5f : 1.0f);

            // Map tag badge on thumbnail
            const char* mapTag = "de_dust2_2x2_xmas";
            float tagFontSz = ImMin(monoBold->FontSize, 11.0f * scale);
            ImVec2 tagSz = monoBold->CalcTextSizeA(tagFontSz, FLT_MAX, 0.0f, mapTag);
            ImVec2 tg0(bp0.x + 8.0f * scale, bp1.y - 24.0f * scale);
            ImVec2 tg1(tg0.x + tagSz.x + 12.0f * scale, tg0.y + 18.0f * scale);
            cardDl->AddRectFilled(tg0, tg1, ImGui::GetColorU32(p.HeaderBg), 2.0f * scale);
            cardDl->AddRect(tg0, tg1, ImGui::GetColorU32(p.Accent), 2.0f * scale, 0, 1.0f);
            cardDl->AddText(monoBold, tagFontSz, ImVec2(tg0.x + 6.0f * scale, tg0.y + (18.0f * scale - tagFontSz) * 0.5f),
                            ImGui::GetColorU32(p.HeaderText), mapTag);

            ImGui::Dummy(ImVec2(bannerMaxW, bannerH));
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
    ImGui::BeginChild("OthersSnowCol2", ImVec2(col2W, availH), false, ImGuiWindowFlags_NoScrollbar);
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

static void DrawOthersBhopSubTab(float scale, int* pMapLaunchMode)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float availH = ImMax(80.0f * scale, ImGui::GetContentRegionAvail().y);
    float colGap = 14.0f * scale;
    float col1W = floorf((availW - colGap) * 0.45f);
    float col2W = ImMax(1.0f, availW - col1W - colGap);

    // -------------------------------------------------------------------------
    // COLUMN 1: Featured Trail (Winter Odyssey) + Bhop Settings
    // -------------------------------------------------------------------------
    ImGui::BeginChild("OthersBhopCol1", ImVec2(col1W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("BhopFeaturedCard", Loc("Главная трасса — Winter Odyssey", "Featured Trail — Winter Odyssey")))
        {
            float bannerMaxW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float bannerH = ImMin(156.0f * scale, floorf(bannerMaxW * (9.0f / 16.0f)));
            float bannerW = floorf(bannerH * (16.0f / 9.0f));
            if (bannerW > bannerMaxW)
            {
                bannerW = bannerMaxW;
                bannerH = floorf(bannerW * (9.0f / 16.0f));
            }
            float offsetX = floorf((bannerMaxW - bannerW) * 0.5f);
            ImVec2 curPos = ImGui::GetCursorScreenPos();
            ImVec2 bp0(curPos.x + offsetX, curPos.y);
            ImVec2 bp1(bp0.x + bannerW, bp0.y + bannerH);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            GLuint odysseyTex = GetMapThumbnailTexture("bhop_winter_odyssey");
            if (odysseyTex != 0)
            {
                dl->AddImageRounded((ImTextureID)(intptr_t)odysseyTex, bp0, bp1,
                                    ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                    IM_COL32(255, 255, 255, 255), 3.0f * scale);
            }
            else
            {
                dl->AddRectFilled(bp0, bp1, ImGui::GetColorU32(p.Well), 3.0f * scale);
            }
            dl->AddRect(bp0, bp1, ImGui::GetColorU32(p.Accent), 3.0f * scale, 0, 1.5f);

            const char* zeusBadge = "ZEUS TAG";
            float bfz = ImMin(monoBold->FontSize, 11.0f * scale);
            ImVec2 bSz = monoBold->CalcTextSizeA(bfz, FLT_MAX, 0.0f, zeusBadge);
            ImVec2 z0(bp1.x - bSz.x - 18.0f * scale, bp0.y + 8.0f * scale);
            ImVec2 z1(bp1.x - 8.0f * scale, z0.y + 18.0f * scale);
            dl->AddRectFilled(z0, z1, ImGui::GetColorU32(p.HeaderBg), 2.0f * scale);
            dl->AddRect(z0, z1, ImGui::GetColorU32(p.Success), 2.0f * scale, 0, 1.0f);
            dl->AddText(monoBold, bfz, ImVec2(z0.x + 5.0f * scale, z0.y + (18.0f * scale - bfz) * 0.5f),
                        ImGui::GetColorU32(p.Success), zeusBadge);

            ImGui::Dummy(ImVec2(bannerMaxW, bannerH));
            ImGui::Spacing();

            ImGui::PushFont(boldFont);
            ImGui::TextColored(p.Ink, "%s", "bhop_winter_odyssey");
            ImGui::PopFont();
            ImGui::TextColored(p.InkSoft, "%s", Loc("6 биомов • Бордюры, вода, замок", "6 Biomes • Curbs, water, castle"));
            ImGui::TextWrapped("%s", Loc("В свободном режиме на трассе автоматически включается Zeus Tag (без урона от падения).",
                                         "Free mode enables built-in Zeus Tag on this trail (no fall damage)."));

            ImGui::Spacing();
            if (Tac_Button(Loc("> Запустить Winter Odyssey", "> Launch Winter Odyssey"),
                           ImVec2(ImMax(1.0f, ImGui::GetContentRegionAvail().x), 34.0f * scale), TAC_BTN_PRIMARY))
            {
                LaunchFreeMap("bhop_winter_odyssey", pMapLaunchMode);
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("BhopSettingsCard", Loc("Настройки распрыжки (BHOP)", "Bunnyhop Settings")))
        {
            bool bBhop = GetCVarBool("spec_bhop", true);
            if (Tac_Toggle(Loc("Авто-распрыжка (Bunnyhop)", "Auto Bunnyhop (Bhop)"), &bBhop))
            {
                SetCVarBool("spec_bhop", bBhop);
                MasterMenu_ApplyBhop();
            }

            bool bBhopPred = GetCVarBool("mm_bhop_predict", true);
            if (Tac_Toggle(Loc("Предсказание авто-bhop (без приклеивания)", "Auto-Bhop Prediction (No Floor Stick)"), &bBhopPred))
            {
                SetCVarBool("mm_bhop_predict", bBhopPred);
            }
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, colGap);

    // -------------------------------------------------------------------------
    // COLUMN 2: All Installed BHOP Maps on PC
    // -------------------------------------------------------------------------
    ImGui::BeginChild("OthersBhopCol2", ImVec2(col2W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("BhopMapsCard", Loc("Все BHOP карты на ПК", "All BHOP Maps on PC")))
        {
            ImGui::PushFont(monoBold);
            ImGui::TextColored(p.Accent, Loc("Найдено карт: %d", "Maps found: %d"), (int)s_BhopMaps.size());
            ImGui::PopFont();
            ImGui::Spacing();

            if (s_BhopMaps.empty())
            {
                ImGui::TextColored(p.Muted, "%s", Loc("Файлы bhop_*.bsp не найдены в cstrike/maps/.",
                                                     "No bhop_*.bsp files found in cstrike/maps/."));
            }
            else
            {
                const int COLS = 2;
                float spacing = 10.0f * scale;
                float totalW = ImMax(80.0f * scale, ImGui::GetContentRegionAvail().x);
                float cardW = floorf((totalW - spacing * (float)(COLS - 1)) / (float)COLS);
                float thumbH = floorf(cardW * (9.0f / 16.0f));
                float footerH = 58.0f * scale;
                float cardH = thumbH + footerH;

                ImDrawList* dl = ImGui::GetWindowDrawList();
                int col = 0;
                for (size_t i = 0; i < s_BhopMaps.size(); ++i)
                {
                    const std::string& mapName = s_BhopMaps[i].name;
                    bool isOdyssey = (stricmp(mapName.c_str(), "bhop_winter_odyssey") == 0);

                    ImGui::PushID((int)i + 5000);
                    ImGui::BeginGroup();

                    ImVec2 cardP0 = ImGui::GetCursorScreenPos();
                    ImVec2 cardP1(cardP0.x + cardW, cardP0.y + cardH);
                    ImVec2 thumbP1(cardP0.x + cardW, cardP0.y + thumbH);

                    bool thumbClick = ImGui::InvisibleButton("BhopThumbBtn", ImVec2(cardW, thumbH));
                    bool thumbHover = ImGui::IsItemHovered();
                    if (thumbClick)
                    {
                        MasterMenu_PlayClickSFX();
                        LaunchFreeMap(mapName.c_str(), pMapLaunchMode);
                    }

                    float round = 2.0f * scale;
                    dl->AddRectFilled(cardP0, cardP1, ImGui::GetColorU32(p.PanelHi), round);

                    GLuint texId = GetMapThumbnailTexture(mapName.c_str());
                    if (texId != 0)
                    {
                        dl->AddImageRounded((ImTextureID)(intptr_t)texId, cardP0, thumbP1,
                                            ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                            thumbHover ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 230, 230, 245),
                                            round, ImDrawFlags_RoundCornersTop);
                    }
                    else
                    {
                        dl->AddRectFilled(cardP0, thumbP1, ImGui::GetColorU32(p.Well), round, ImDrawFlags_RoundCornersTop);
                        const char* fb = "BHOP";
                        ImVec2 fbSz = monoBold->CalcTextSizeA(monoBold->FontSize + 2.0f * scale, FLT_MAX, 0.0f, fb);
                        dl->AddText(monoBold, monoBold->FontSize + 2.0f * scale,
                                    ImVec2(cardP0.x + (cardW - fbSz.x) * 0.5f, cardP0.y + (thumbH - (monoBold->FontSize + 2.0f * scale)) * 0.5f),
                                    ImGui::GetColorU32(p.Muted), fb);
                    }

                    const char* badgeTxt = isOdyssey ? "Zeus Tag" : "BHOP";
                    ImVec4 badgeCol = isOdyssey ? p.Success : p.Accent;
                    float bfz = ImMin(monoBold->FontSize, 11.0f * scale);
                    ImVec2 bSz = monoBold->CalcTextSizeA(bfz, FLT_MAX, 0.0f, badgeTxt);
                    float bW = bSz.x + 12.0f * scale;
                    ImVec2 b0(thumbP1.x - bW - 6.0f * scale, cardP0.y + 6.0f * scale);
                    ImVec2 b1(b0.x + bW, b0.y + 18.0f * scale);
                    dl->AddRectFilled(b0, b1, ImGui::GetColorU32(p.HeaderBg));
                    dl->AddRect(b0, b1, ImGui::GetColorU32(badgeCol), 0.0f, 0, 1.0f);
                    dl->AddText(monoBold, bfz, ImVec2(b0.x + 6.0f * scale, b0.y + (18.0f * scale - bfz) * 0.5f),
                                ImGui::GetColorU32(badgeCol), badgeTxt);

                    if (thumbHover)
                    {
                        dl->AddRectFilled(cardP0, thumbP1, IM_COL32(0, 0, 0, 115), round, ImDrawFlags_RoundCornersTop);
                        const char* chip = Loc("> Запустить", "> Launch");
                        ImVec2 cSz = boldFont->CalcTextSizeA(boldFont->FontSize, FLT_MAX, 0.0f, chip);
                        float cW = ImMin(cardW - 14.0f * scale, cSz.x + 16.0f * scale);
                        ImVec2 c0(cardP0.x + (cardW - cW) * 0.5f, cardP0.y + (thumbH - 22.0f * scale) * 0.5f);
                        ImVec2 c1(c0.x + cW, c0.y + 22.0f * scale);
                        dl->AddRectFilled(c0, c1, ImGui::GetColorU32(p.HeaderBg));
                        dl->AddRect(c0, c1, ImGui::GetColorU32(p.Accent), 0.0f, 0, 1.5f);
                        Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                              ImVec2(c0.x + 8.0f * scale, c0.y + (22.0f * scale - boldFont->FontSize) * 0.5f),
                                              cW - 16.0f * scale, ImGui::GetColorU32(p.HeaderText), chip);
                    }

                    ImVec2 footerP0(cardP0.x, cardP0.y + thumbH);
                    dl->AddLine(footerP0, ImVec2(cardP1.x, footerP0.y), ImGui::GetColorU32(p.LineSoft), 1.0f);
                    bool nameTrunc = false;
                    Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                          ImVec2(cardP0.x + 8.0f * scale, footerP0.y + (26.0f * scale - boldFont->FontSize) * 0.5f),
                                          ImMax(0.0f, cardW - 16.0f * scale),
                                          ImGui::GetColorU32(thumbHover ? p.Accent : p.Ink), mapName.c_str(), &nameTrunc);
                    if (thumbHover)
                        ImGui::SetTooltip("%s", mapName.c_str());

                    float btnMarginX = 6.0f * scale;
                    ImGui::SetCursorScreenPos(ImVec2(cardP0.x + btnMarginX, footerP0.y + 26.0f * scale));
                    if (Tac_Button(Loc("> Запустить", "> Launch"), ImVec2(ImMax(1.0f, cardW - btnMarginX * 2.0f), 24.0f * scale), TAC_BTN_PRIMARY))
                    {
                        LaunchFreeMap(mapName.c_str(), pMapLaunchMode);
                    }

                    dl->AddRect(cardP0, cardP1, ImGui::GetColorU32(thumbHover ? p.Accent : p.BorderInk), round, 0, thumbHover ? 2.0f : 1.0f);

                    ImGui::SetCursorScreenPos(ImVec2(cardP0.x, cardP0.y + cardH));
                    ImGui::Dummy(ImVec2(cardW, 1.0f * scale));

                    ImGui::EndGroup();
                    ImGui::PopID();

                    col++;
                    if (col < COLS)
                        ImGui::SameLine(0.0f, spacing);
                    else
                    {
                        col = 0;
                        ImGui::Spacing();
                    }
                }
            }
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
        TabMaps_CancelRemoveConfirmIfOpen();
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
        int activeView = s_bOthersTab ? 4 : launchMode;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("MapModeSegWrap", ImVec2(modeSegW, barH), false, ImGuiWindowFlags_NoScrollbar))
        {
            const char* modeTabs[5] = { "DM", "Retake", "Escalation", "Scouts", Loc("Другое", "Others") };
            if (Tac_Segmented("MapModeSeg", &activeView, modeTabs, 5, 26.0f))
            {
                if (activeView == 4)
                {
                    s_bOthersTab = true;
                    TabMaps_CancelRemoveConfirmIfOpen();
                }
                else
                {
                    s_bOthersTab = false;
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

        const std::vector<MasterMapItem>* pActiveModeMaps = GetDmSubTabVector(s_iDmSubTab);
        if (!s_bOthersTab)
        {
            if (launchMode == 1)
                pActiveModeMaps = &s_RetakeMaps;
            else if (launchMode == 2)
                pActiveModeMaps = &s_EscalationMaps;
            else if (launchMode == 3)
                pActiveModeMaps = &s_ScoutsmanMaps;
        }

        if (s_bOthersTab)
        {
            ImGui::SameLine(0.0f, 10.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::PushFont(monoBold);
            if (s_iOthersSubTab == 0)
                ImGui::TextColored(p.Accent, "%s", Loc("Режим: Снежки", "Mode: Snowballs"));
            else
                ImGui::TextColored(p.Accent, Loc("BHOP • Карт: %d", "BHOP • Maps: %d"), (int)s_BhopMaps.size());
            ImGui::PopFont();
        }
        else
        {
            ImGui::SameLine(0.0f, 10.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::PushFont(monoBold);
            ImGui::TextColored(p.Accent, Loc("Карт: %d", "Maps: %d"), pActiveModeMaps ? (int)pActiveModeMaps->size() : 0);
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

    // Level-2 DM category bar: [All | Classic | CS:S | Small | Valorant | Winter]
    if (!s_bOthersTab && launchMode == 0 && s_szMapFilter[0] == '\0')
    {
        ImGui::Spacing();
        const char* catPrefix = Loc("КАТЕГОРИЯ:", "CATEGORY:");
        float prefixFontSz = ImMin(monoBold->FontSize, 11.5f * scale);
        float prefixW = monoBold->CalcTextSizeA(prefixFontSz, FLT_MAX, 0.0f, catPrefix).x;
        ImGui::AlignTextToFramePadding();
        ImGui::PushFont(monoBold);
        ImGui::TextColored(p.Muted, "%s", catPrefix);
        ImGui::PopFont();
        ImGui::SameLine(0.0f, 10.0f * scale);

        float subSegW = ImMax(280.0f * scale, ImMin(availW - prefixW - 12.0f * scale, 640.0f * scale));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("DmSubTabWrap", ImVec2(subSegW, 24.0f * scale), false, ImGuiWindowFlags_NoScrollbar))
        {
            const char* dmSubTabs[DM_SUB_COUNT] = {
                Loc("Все", "All"),
                Loc("Классика", "Classic"),
                "CS:S",
                Loc("Малые", "Small"),
                "Valorant",
                Loc("Зимние", "Winter")
            };
            if (Tac_Segmented("DmSubTabSeg", &s_iDmSubTab, dmSubTabs, DM_SUB_COUNT, 24.0f))
            {
                CancelMapDrag();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }

    // Distinct two-card mode selector inside Others tab: [SNOWBALLS] | [BHOP]
    if (s_bOthersTab && s_szMapFilter[0] == '\0')
    {
        ImGui::Spacing();
        CancelMapDrag();

        float tileGap = 12.0f * scale;
        float tileW = floorf((availW - tileGap) * 0.5f);
        float tileH = 74.0f * scale;

        bool snowActive = (GetCVarInt("amx_gamemode", 0) == 4);
        const char* snowBadge = snowActive ? Loc("АКТИВЕН", "ACTIVE") : Loc("РЕЖИМ", "MODE");
        ImVec4 snowBadgeCol = snowActive ? p.Success : p.Muted;

        char bhopBadge[48];
        snprintf(bhopBadge, sizeof(bhopBadge), Loc("%d КАРТ", "%d MAPS"), (int)s_BhopMaps.size());
        bool bhopOn = GetCVarBool("spec_bhop", true);
        ImVec4 bhopBadgeCol = bhopOn ? p.Success : p.Accent;

        bool clickSnow = false;
        bool clickBhop = false;
        DrawOthersModeCard(
            "OthersTileSnow",
            "de_dust2_2x2_xmas",
            Loc("СНЕЖКИ", "SNOWBALLS"),
            Loc("Dust2 Xmas • Бомбы, какао, Царь Ёлки", "Dust2 Xmas • Bombs, cocoa, Capture Ring"),
            snowBadge, snowBadgeCol,
            s_iOthersSubTab == 0,
            tileW, tileH, scale, &clickSnow);

        ImGui::SameLine(0.0f, tileGap);

        DrawOthersModeCard(
            "OthersTileBhop",
            "bhop_winter_odyssey",
            "BHOP",
            Loc("Паркур, Zeus Tag и все bhop-карты", "Parkour, Zeus Tag & all bhop maps"),
            bhopBadge, bhopBadgeCol,
            s_iOthersSubTab == 1,
            availW - tileW - tileGap, tileH, scale, &clickBhop);

        if (clickSnow) s_iOthersSubTab = 0;
        if (clickBhop) s_iOthersSubTab = 1;
    }

    ImGui::Spacing();
    {
        ImDrawList* divDl = ImGui::GetWindowDrawList();
        ImVec2 divPos = ImGui::GetCursorScreenPos();
        divDl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.BorderInk));
        ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
    }

    if (s_bOthersTab && s_szMapFilter[0] == '\0')
    {
        CancelMapDrag();
        if (s_iOthersSubTab == 0)
            DrawOthersSnowballSubTab(scale, pMapLaunchMode);
        else
            DrawOthersBhopSubTab(scale, pMapLaunchMode);
        return;
    }

    auto LaunchMapInSelectedMode = [&](const char* mapName)
    {
        int effMode = s_bOthersTab ? 0 : launchMode;
        SetCVarInt("amx_gamemode", effMode);
        if (!s_bOthersTab && pMapLaunchMode)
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
            bool isModeDedicatedTab = (!s_bOthersTab && (launchMode == 1 || launchMode == 2 || launchMode == 3));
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
                        s_DragViewId = s_iDmSubTab;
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
            bool isModeDedicatedTab = (!s_bOthersTab && (launchMode == 1 || launchMode == 2 || launchMode == 3));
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
                    RequestRemoveMapConfirm(mapName);
                }
                if (ImGui::IsItemHovered() && !s_DragActive)
                {
                    ImGui::SetTooltip(Loc("Убрать карту \"%s\" из ротации CSDM (с подтверждением)", "Remove map \"%s\" from CSDM rotation (asks confirmation)"), mapName);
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
                            RequestRemoveMapConfirm(mapName);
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
                (launchMode == 1)  ? s_RetakeMaps :
                (launchMode == 2)  ? s_EscalationMaps :
                (launchMode == 3)  ? s_ScoutsmanMaps :
                                     *GetDmSubTabVector(s_iDmSubTab);

            int curViewId = (launchMode == 0) ? s_iDmSubTab : (100 + launchMode);
            bool allowDragReorder = (!s_bOthersTab && launchMode == 0);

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
                        s_DragViewId != curViewId ||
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
                            int dragSubTab = s_DragViewId;
                            std::string draggedName = s_DragMapName;
                            ImVec2 dropLocal(
                                (io.MousePos.x - s_DragGrabOffset.x) - gridOrigin.x,
                                (io.MousePos.y - s_DragGrabOffset.y) - gridOrigin.y
                            );
                            CancelMapDrag();

                            if (dst != src)
                            {
                                MasterMenu_CommitMapReorder(dragSubTab, src, dst);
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

    // -------------------------------------------------------------------------
    // Centered Confirmation Modal for Removing a Map from Rotation
    // -------------------------------------------------------------------------
    if (s_OpenRemoveConfirm && !s_PendingRemoveMap.empty())
    {
        ImGui::OpenPopup("##RemoveMapConfirmModal");
        s_OpenRemoveConfirm = false;
    }

    ImVec2 modalCenter = ImGui::GetMainViewport()->GetCenter();
    float maxModalW = 520.0f * scale;
    if (ImGuiWindow* mainWin = ImGui::FindWindowByName("##MasterMenuMain"))
    {
        modalCenter = ImVec2(mainWin->Pos.x + mainWin->Size.x * 0.5f,
                             mainWin->Pos.y + mainWin->Size.y * 0.5f);
        maxModalW = ImMax(300.0f * scale, mainWin->Size.x - 40.0f * scale);
    }

    float modalW = ImClamp(460.0f * scale, 320.0f * scale, maxModalW);
    ImGui::SetNextWindowPos(modalCenter, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(modalW, 0.0f), ImGuiCond_Always);

    ImGui::PushStyleColor(ImGuiCol_PopupBg, p.Panel);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0.0f, 0.0f, 0.0f, MasterTheme_IsDark() ? 0.62f : 0.42f));
    ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 3.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    ImGuiWindowFlags modalFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                                  ImGuiWindowFlags_AlwaysAutoResize;
    s_RemoveConfirmVisible = false;
    if (ImGui::BeginPopupModal("##RemoveMapConfirmModal", nullptr, modalFlags))
    {
        if (s_PendingRemoveMap.empty() || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            s_PendingRemoveMap.clear();
            s_RemoveConfirmVisible = false;
            ImGui::CloseCurrentPopup();
        }
        else
        {
            s_RemoveConfirmVisible = true;
            ImDrawList* mdl = ImGui::GetWindowDrawList();
            ImVec2 wp = ImGui::GetWindowPos();
            float ww = ImGui::GetWindowWidth();
            float hdrH = 34.0f * scale;

            // Header bar matching Tac_BeginModuleCard aesthetic
            mdl->AddRectFilled(wp, ImVec2(wp.x + ww, wp.y + hdrH), ImGui::GetColorU32(p.HeaderBg), 3.0f * scale, ImDrawFlags_RoundCornersTop);
            mdl->AddRectFilled(ImVec2(wp.x, wp.y + hdrH - 2.0f), ImVec2(wp.x + ww, wp.y + hdrH), ImGui::GetColorU32(p.Danger));

            float sq = 6.0f * scale;
            mdl->AddRectFilled(ImVec2(wp.x + 12.0f * scale, wp.y + (hdrH - 2.0f - sq) * 0.5f),
                               ImVec2(wp.x + 12.0f * scale + sq, wp.y + (hdrH - 2.0f - sq) * 0.5f + sq),
                               ImGui::GetColorU32(p.Danger));

            const char* hdrTitle = Loc("УДАЛЕНИЕ КАРТЫ ИЗ РОТАЦИИ", "REMOVE MAP FROM ROTATION");
            Tac_DrawTruncatedText(mdl, boldFont, boldFont->FontSize,
                                  ImVec2(wp.x + 26.0f * scale, wp.y + (hdrH - 2.0f - boldFont->FontSize) * 0.5f),
                                  ImMax(10.0f, ww - 40.0f * scale), ImGui::GetColorU32(p.HeaderText), hdrTitle);

            float padX = 16.0f * scale;
            float padY = 14.0f * scale;
            float innerW = ImMax(100.0f * scale, ww - padX * 2.0f);

            ImGui::SetCursorScreenPos(ImVec2(wp.x + padX, wp.y + hdrH + padY));

            // Thumbnail + Confirmation message row
            float tW = 128.0f * scale;
            float tH = 72.0f * scale;
            ImVec2 t0 = ImGui::GetCursorScreenPos();
            ImVec2 t1(t0.x + tW, t0.y + tH);
            GLuint texId = GetMapThumbnailTexture(s_PendingRemoveMap.c_str());
            if (texId != 0)
            {
                mdl->AddImageRounded((ImTextureID)(intptr_t)texId, t0, t1,
                                     ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                     IM_COL32(255, 255, 255, 255), 2.0f * scale);
            }
            else
            {
                mdl->AddRectFilled(t0, t1, ImGui::GetColorU32(p.Well), 2.0f * scale);
                const char* fb = "CS 1.6";
                ImVec2 fbSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, fb);
                mdl->AddText(monoBold, monoBold->FontSize,
                             ImVec2(t0.x + (tW - fbSz.x) * 0.5f, t0.y + (tH - monoBold->FontSize) * 0.5f),
                             ImGui::GetColorU32(p.Muted), fb);
            }
            mdl->AddRect(t0, t1, ImGui::GetColorU32(p.BorderInk), 2.0f * scale, 0, 1.0f);

            float textBlockX = t1.x + 14.0f * scale;
            float textBlockW = ImMax(60.0f * scale, (wp.x + ww - padX) - textBlockX);

            ImGui::SetCursorScreenPos(ImVec2(textBlockX, t0.y));
            ImGui::BeginGroup();
            ImGui::PushTextWrapPos(textBlockX + textBlockW);
            ImGui::PushFont(monoBold);
            ImGui::TextColored(p.Accent, "%s", s_PendingRemoveMap.c_str());
            ImGui::PopFont();
            ImGui::Spacing();
            ImGui::TextColored(p.Ink, "%s", Loc("Точно убрать эту карту из ротации?", "Remove this map from rotation?"));
            ImGui::Spacing();
            ImGui::TextColored(p.InkSoft, "%s", Loc("Чтобы просто сменить карту, нажмите на её превью.", "To switch to this map, click its thumbnail."));
            ImGui::PopTextWrapPos();
            ImGui::EndGroup();

            float contentBottom = ImMax(t1.y, ImGui::GetItemRectMax().y);
            float divY = contentBottom + 14.0f * scale;
            mdl->AddLine(ImVec2(wp.x + padX, divY), ImVec2(wp.x + ww - padX, divY), ImGui::GetColorU32(p.LineSoft), 1.0f);

            // Action row: [Cancel]  [> Launch Map]  [Remove]
            float btnY = divY + 12.0f * scale;
            float btnGap = 10.0f * scale;
            float btnH = 30.0f * scale;
            float btnW = floorf((innerW - btnGap * 2.0f) / 3.0f);

            ImGui::SetCursorScreenPos(ImVec2(wp.x + padX, btnY));
            if (Tac_Button(Loc("Отмена", "Cancel"), ImVec2(btnW, btnH), TAC_BTN_SECONDARY))
            {
                s_PendingRemoveMap.clear();
                s_RemoveConfirmVisible = false;
                ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine(0.0f, btnGap);
            if (Tac_Button(Loc("> Запустить", "> Launch"), ImVec2(btnW, btnH), TAC_BTN_PRIMARY))
            {
                std::string mapToLaunch = s_PendingRemoveMap;
                s_PendingRemoveMap.clear();
                s_RemoveConfirmVisible = false;
                ImGui::CloseCurrentPopup();
                LaunchMapInSelectedMode(mapToLaunch.c_str());
            }

            ImGui::SameLine(0.0f, btnGap);
            if (Tac_Button(Loc("Удалить", "Remove"), ImVec2(innerW - btnW * 2.0f - btnGap * 2.0f, btnH), TAC_BTN_DANGER))
            {
                std::string mapToRemove = s_PendingRemoveMap;
                s_PendingRemoveMap.clear();
                s_RemoveConfirmVisible = false;
                ImGui::CloseCurrentPopup();
                MasterMenu_RemoveMapFromRotation(mapToRemove);
            }

            // Explicit bottom padding inside AlwaysAutoResize modal
            ImGui::SetCursorScreenPos(ImVec2(wp.x + padX, btnY + btnH));
            ImGui::Dummy(ImVec2(innerW, padY));
        }
        ImGui::EndPopup();
    }

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(3);
}
