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
static bool s_MapsScanned = false;
static char s_szMapFilter[128] = "";
static std::string s_szMapFeedback = "";
static double s_flMapFeedbackTime = 0.0;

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

    MasterMenu_SaveRotationToFile();

    ExecCmd("amx_csdm_reload_maps");
    ExecCmd("say /csdm_reload_maps");

    s_szMapFeedback = (g_MasterSettings.language == 1)
                          ? ("Map \"" + mapName + "\" removed from rotation!")
                          : ("Карта \"" + mapName + "\" удалена из ротации!");
    s_flMapFeedbackTime = ImGui::GetTime();
}

// -----------------------------------------------------------------------------
// TAB 6: MAP BROWSER (Full-Height Direct Browser, No Subtabs)
// -----------------------------------------------------------------------------
void DrawTab_Maps(float scale, int* pMapLaunchMode)
{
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
    if (launchMode < 0 || launchMode > 2)
        launchMode = 0;

    // -------------------------------------------------------------------------
    // Top Toolbar: Search + Clear | Mode Pills | Refresh | Maps: N | Feedback
    // -------------------------------------------------------------------------
    float barH = 26.0f * scale;
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float searchW = ImClamp(availW * 0.24f, 150.0f * scale, 210.0f * scale);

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

        float modeSegW = ImClamp(availW * 0.28f, 190.0f * scale, 236.0f * scale);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("MapModeSegWrap", ImVec2(modeSegW, barH), false, ImGuiWindowFlags_NoScrollbar))
        {
            static const char* const s_LaunchModes[3] = { "DM", "Retake", "Escalation" };
            if (Tac_Segmented("MapModeSeg", &launchMode, s_LaunchModes, 3, 26.0f))
            {
                if (pMapLaunchMode)
                    *pMapLaunchMode = launchMode;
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
        if (launchMode == 1)
            pActiveModeMaps = &s_RetakeMaps;
        else if (launchMode == 2)
            pActiveModeMaps = &s_EscalationMaps;

        ImGui::SameLine(0.0f, 10.0f * scale);
        ImGui::AlignTextToFramePadding();
        ImGui::PushFont(monoBold);
        ImGui::TextColored(p.Accent, Loc("Карт: %d", "Maps: %d"), (int)pActiveModeMaps->size());
        ImGui::PopFont();

        if (!s_szMapFeedback.empty() && (ImGui::GetTime() - s_flMapFeedbackTime < 3.5))
        {
            ImGui::SameLine(0.0f, 8.0f * scale);
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(p.Success, "%s", s_szMapFeedback.c_str());
        }
    }
    ImGui::EndGroup();

    ImGui::Spacing();
    {
        ImDrawList* divDl = ImGui::GetWindowDrawList();
        ImVec2 divPos = ImGui::GetCursorScreenPos();
        divDl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.BorderInk));
        ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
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
            SetCVarInt("amx_gamemode", launchMode);
            if (pMapLaunchMode)
                *pMapLaunchMode = launchMode;

            char modeCmd[64];
            snprintf(modeCmd, sizeof(modeCmd), "amx_set_gamemode %d", launchMode);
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

            // 1. Thumbnail click target (ONLY thumbnail click launches map)
            bool thumbClicked = ImGui::InvisibleButton("MapThumbBtn", ImVec2(cardW, thumbH));
            bool thumbHovered = ImGui::IsItemHovered();

            if (thumbClicked)
            {
                LaunchMapInSelectedMode(mapName);
            }

            ImDrawList* dl = ImGui::GetWindowDrawList();
            float sh = 2.0f * scale;
            float round = 2.0f * scale;

            // Hard tactical drop shadow
            dl->AddRectFilled(
                ImVec2(cardP0.x + sh, cardP0.y + sh),
                ImVec2(cardP1.x + sh, cardP1.y + sh),
                ImGui::GetColorU32(p.ShadowHard),
                round);

            // Card background
            dl->AddRectFilled(cardP0, cardP1, ImGui::GetColorU32(p.Panel), round);

            // Thumbnail image or fallback
            GLuint texId = GetMapThumbnailTexture(mapName);
            if (texId != 0)
            {
                ImU32 imgTint = thumbHovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 230, 230, 245);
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
            const char* badgeTxt = inRotation ? Loc("В ротации", "In Rotation") : Loc("На ПК", "On PC");
            float badgeFontSize = ImMin(monoBold->FontSize, 11.0f * scale);
            ImVec2 badgeTxtSz = monoBold->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeTxt);
            float badgeW = ImMin(cardW - 12.0f * scale, badgeTxtSz.x + 12.0f * scale);
            float badgeH = 18.0f * scale;
            ImVec2 badgeP0(thumbP0.x + cardW - badgeW - 6.0f * scale, thumbP0.y + 6.0f * scale);
            ImVec2 badgeP1(badgeP0.x + badgeW, badgeP0.y + badgeH);

            ImVec4 badgeCol = inRotation ? p.Success : p.Accent;
            dl->AddRectFilled(badgeP0, badgeP1, ImGui::GetColorU32(p.HeaderBg));
            dl->AddRect(badgeP0, badgeP1, ImGui::GetColorU32(badgeCol), 0.0f, 0, 1.0f);
            Tac_DrawTruncatedText(dl, monoBold, badgeFontSize,
                                  ImVec2(badgeP0.x + 6.0f * scale, badgeP0.y + (badgeH - badgeFontSize) * 0.5f),
                                  ImMax(0.0f, badgeW - 12.0f * scale),
                                  ImGui::GetColorU32(badgeCol), badgeTxt);

            // Thumbnail hover overlay with Launch badge
            if (thumbHovered)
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

                ImGui::SetTooltip(Loc("Кликните по превью, чтобы сменить карту на \"%s\"", "Click thumbnail to launch map \"%s\""), mapName);
            }

            // 2. Card footer bar (Map name + Add/Remove rotation button)
            ImVec2 footerP0 = ImVec2(cardP0.x, cardP0.y + thumbH);
            dl->AddRectFilled(footerP0, cardP1, ImGui::GetColorU32(p.PanelHi), round, ImDrawFlags_RoundCornersBottom);
            dl->AddLine(footerP0, ImVec2(cardP1.x, footerP0.y), ImGui::GetColorU32(p.LineSoft), 1.0f);

            float textH = boldFont->FontSize;
            float textY = footerP0.y + ((26.0f * scale) - textH) * 0.5f;
            ImVec4 nameCol = thumbHovered ? p.Accent : p.Ink;
            bool nameTrunc = false;
            Tac_DrawTruncatedText(dl, boldFont, textH, ImVec2(cardP0.x + 8.0f * scale, textY),
                                  ImMax(0.0f, cardW - 16.0f * scale), ImGui::GetColorU32(nameCol), mapName, &nameTrunc);
            if (nameTrunc && ImGui::IsWindowHovered(ImGuiHoveredFlags_ForTooltip) &&
                ImGui::IsMouseHoveringRect(footerP0, ImVec2(cardP1.x, footerP0.y + 26.0f * scale)))
            {
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(mapName);
                ImGui::EndTooltip();
            }

            // Row 2: Action Button in footer
            float btnMarginX = 6.0f * scale;
            float btnW = ImMax(1.0f, cardW - btnMarginX * 2.0f);
            float btnH = 24.0f * scale;
            float btnY = footerP0.y + 26.0f * scale;

            ImGui::SetCursorScreenPos(ImVec2(cardP0.x + btnMarginX, btnY));
            if (!inRotation)
            {
                const char* btnLabel = (btnW >= 145.0f * scale) ? Loc("+ Добавить в ротацию", "+ Add to rotation") : Loc("+ В ротацию", "+ Add");
                if (Tac_Button(btnLabel, ImVec2(btnW, btnH), TAC_BTN_PRIMARY))
                {
                    MasterMenu_AddMapToRotation(mapName);
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip(Loc("Добавить карту \"%s\" в ротацию CSDM (сохраняется в maps.ini)", "Add map \"%s\" to CSDM rotation (saved in maps.ini)"), mapName);
                }
            }
            else
            {
                const char* btnLabel = (btnW >= 145.0f * scale) ? Loc("Убрать из ротации", "Remove from rotation") : Loc("Убрать", "Remove");
                if (Tac_Button(btnLabel, ImVec2(btnW, btnH), TAC_BTN_SECONDARY))
                {
                    MasterMenu_RemoveMapFromRotation(mapName);
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip(Loc("Убрать карту \"%s\" из ротации CSDM", "Remove map \"%s\" from CSDM rotation"), mapName);
                }
            }

            // Outer border
            ImVec4 borderCol = thumbHovered ? p.Accent : p.BorderInk;
            float borderThick = thumbHovered ? 2.0f : 1.0f;
            dl->AddRect(cardP0, cardP1, ImGui::GetColorU32(borderCol), round, 0, borderThick);

            // Right-click context menu
            if (ImGui::BeginPopupContextItem("CardContext"))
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
                if (ImGui::MenuItem(Loc("> Запустить карту сейчас", "> Launch map now")))
                    LaunchMapInSelectedMode(mapName);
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
                (launchMode == 1) ? s_RetakeMaps :
                (launchMode == 2) ? s_EscalationMaps :
                                    s_RotationMaps;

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
        // CASE 2: Active search filter -> Dynamic search in rotation and all installed maps on PC
        else
        {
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
