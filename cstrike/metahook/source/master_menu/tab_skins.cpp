#include "tab_skins.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "model_renderer.h"

#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <float.h>
#include <string>

struct CustomSkinItem
{
    const char* name;
    const char* name_en;
    const char* skinId;
    const char* mdlPath;
};

enum WeaponGroupType
{
    WEAPON_GROUP_RIFLES  = 0,
    WEAPON_GROUP_PISTOLS = 1,
    WEAPON_GROUP_KNIVES  = 2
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
    // Knives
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
    // Rifles / Snipers / Shotguns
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
    // Pistols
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
static const int s_NumWeaponCategories = (int)(sizeof(s_WeaponCategories) / sizeof(s_WeaponCategories[0]));

static float s_flModelYaw = 0.0f;
static float s_flModelPitch = 0.0f;
static float s_flModelZoom = 1.0f;
static bool  s_bViewportHovered = false;

static void EquipWeaponSkin(const char* wpnId, const char* sId, bool bAutoKill)
{
    if (!wpnId || !wpnId[0])
        return;

    const char* safeId = (sId && sId[0]) ? sId : "default";
    char cmd[256];
    if (strcmp(safeId, "default") == 0)
        snprintf(cmd, sizeof(cmd), "amx_set_skin %s default", wpnId);
    else
        snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"", wpnId, safeId);
    ExecCmd(cmd);

    MasterMenu_SetEquippedSkin(wpnId, safeId);
    MasterMenu_SaveConfig();

    if (bAutoKill)
        ExecCmd("kill");
}

void DrawTab_Skins(float scale, bool* pbWaitingInspectBind)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    float wsW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float availH = ImMax(220.0f * scale, ImGui::GetContentRegionAvail().y);
    float colGap = 14.0f * scale;
    float leftW = floorf(wsW * 0.48f);
    float rightW = ImMax(1.0f, wsW - leftW - colGap);

    bool& bAutoDeploy = g_MasterSettings.auto_deploy_skins;
    bool& bAutoKill = g_MasterSettings.auto_kill_skins;

    int catIdx = g_MasterSettings.selected_skin_cat;
    if (catIdx < 0 || catIdx >= s_NumWeaponCategories)
        catIdx = 0;
    g_MasterSettings.selected_skin_cat = catIdx;

    int skinIdx = g_MasterSettings.selected_skin_idx;
    if (skinIdx < 0 || skinIdx >= s_WeaponCategories[catIdx].skinCount)
        skinIdx = 0;
    g_MasterSettings.selected_skin_idx = skinIdx;

    // -------------------------------------------------------------------------
    // Left Column: Zero-Scroll-to-Apply Skin Catalog
    // -------------------------------------------------------------------------
    if (Tac_BeginModuleCard("skins_cat", Loc("КАТАЛОГ СКИНОВ", "SKIN CATALOG"), leftW, availH, ImGuiWindowFlags_NoScrollbar))
    {
        // 1. Group Bar (Rifles | Pistols | Knives)
        int activeGroup = (int)s_WeaponCategories[catIdx].group;
        const char* groupNames[3] = {
            Loc("Винтовки", "Rifles"),
            Loc("Пистолеты", "Pistols"),
            Loc("Ножи", "Knives")
        };

        if (Tac_Segmented("##skin_groups", &activeGroup, groupNames, 3, 26.0f))
        {
            for (int w = 0; w < s_NumWeaponCategories; ++w)
            {
                if (s_WeaponCategories[w].group == (WeaponGroupType)activeGroup)
                {
                    catIdx = w;
                    skinIdx = 0;
                    g_MasterSettings.selected_skin_cat = w;
                    g_MasterSettings.selected_skin_idx = 0;
                    MasterMenu_MarkDirty(true);
                    if (bAutoDeploy)
                        EquipWeaponSkin(s_WeaponCategories[w].weaponId, s_WeaponCategories[w].skins[0].skinId, bAutoKill);
                    break;
                }
            }
        }

        // 2. Horizontal Weapon Chips (skipped for Knives so all height goes to knife skins)
        if (activeGroup != WEAPON_GROUP_KNIVES)
        {
            const char* chipNames[8] = { nullptr };
            int chipCatIndices[8] = { 0 };
            int chipCount = 0;
            int activeChipIdx = 0;

            for (int w = 0; w < s_NumWeaponCategories && chipCount < 8; ++w)
            {
                if ((int)s_WeaponCategories[w].group == activeGroup)
                {
                    chipNames[chipCount] = Loc(s_WeaponCategories[w].categoryName, s_WeaponCategories[w].categoryName_en);
                    chipCatIndices[chipCount] = w;
                    if (w == catIdx)
                        activeChipIdx = chipCount;
                    ++chipCount;
                }
            }

            if (chipCount > 0)
            {
                const int cols = 3;
                const float chipRowH = 26.0f;
                ImVec2 gridStart = ImGui::GetCursorScreenPos();
                float gridAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                float chipGap = 6.0f * scale;
                float chipW = floorf((gridAvailW - chipGap * (float)(cols - 1)) / (float)cols);
                if (chipW < 12.0f * scale) chipW = 12.0f * scale;
                float chipH = chipRowH * scale;
                float itemSpY = ImGui::GetStyle().ItemSpacing.y;

                if (Tac_PresetGrid("##skin_weapons", &activeChipIdx, chipNames, chipCount, cols, chipRowH))
                {
                    int nextCat = chipCatIndices[activeChipIdx];
                    if (nextCat != catIdx)
                    {
                        catIdx = nextCat;
                        skinIdx = 0;
                        g_MasterSettings.selected_skin_cat = nextCat;
                        g_MasterSettings.selected_skin_idx = 0;
                        MasterMenu_MarkDirty(true);
                        if (bAutoDeploy)
                            EquipWeaponSkin(s_WeaponCategories[nextCat].weaponId, s_WeaponCategories[nextCat].skins[0].skinId, bAutoKill);
                    }
                }

                // Draw subtle Accent dot on chips that have a non-default skin equipped
                ImDrawList* dl = ImGui::GetWindowDrawList();
                for (int c = 0; c < chipCount; ++c)
                {
                    const char* eq = MasterMenu_GetEquippedSkin(s_WeaponCategories[chipCatIndices[c]].weaponId);
                    if (eq && eq[0] && strcmp(eq, "default") != 0)
                    {
                        int col = c % cols;
                        int row = c / cols;
                        float x1 = gridStart.x + (float)col * (chipW + chipGap) + chipW;
                        float y0 = gridStart.y + (float)row * (chipH + itemSpY);
                        ImVec2 dotCenter(x1 - 6.0f * scale, y0 + 6.0f * scale);
                        ImVec4 dotCol = (c == activeChipIdx) ? p.AccentText : p.Accent;
                        dl->AddCircleFilled(dotCenter, 2.8f * scale, ImGui::GetColorU32(dotCol));
                    }
                }
            }
        }

        // Refresh active category reference after potential switch
        const WeaponSkinCategory& activeCat = s_WeaponCategories[catIdx];
        if (skinIdx < 0 || skinIdx >= activeCat.skinCount)
        {
            skinIdx = 0;
            g_MasterSettings.selected_skin_idx = 0;
        }
        const CustomSkinItem& curSkin = activeCat.skins[skinIdx];
        const char* equippedForCat = MasterMenu_GetEquippedSkin(activeCat.weaponId);

        // 3. Dynamic Pinned Footer Height Calculation (never clips!)
        float insideW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float insideH = ImMax(1.0f, ImGui::GetContentRegionAvail().y);
        float itemSpY = ImGui::GetStyle().ItemSpacing.y;

        bool twoColToggles = (insideW >= 320.0f * scale);
        float toggleH = 26.0f * scale;
        float togglesH = twoColToggles ? toggleH : (toggleH * 2.0f + itemSpY);
        float divGap = 9.0f * scale;
        float ctaGap = 9.0f * scale;
        float ctaH = 34.0f * scale;
        float footerBottomPad = 4.0f * scale;
        float footerH = divGap + togglesH + ctaGap + ctaH + footerBottomPad;

        float listH = ImMax(60.0f * scale, insideH - footerH - itemSpY);

        // 4. Dedicated Scrollable Skin List
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f * scale, 6.0f * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f * scale, 5.0f * scale));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, p.Well);
        ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);

        if (ImGui::BeginChild("SkinListScroll", ImVec2(-1.0f, listH), ImGuiChildFlags_Borders, 0))
        {
            ImDrawList* ldl = ImGui::GetWindowDrawList();
            float rowH = 30.0f * scale;

            for (int v = 0; v < activeCat.skinCount; ++v)
            {
                const CustomSkinItem& item = activeCat.skins[v];
                float rowW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                ImVec2 rPos = ImGui::GetCursorScreenPos();

                ImGui::PushID(v);
                bool clicked = ImGui::InvisibleButton("##skin_row", ImVec2(rowW, rowH));
                bool hovered = ImGui::IsItemHovered();
                bool dblClicked = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

                bool isSelected = (skinIdx == v);
                bool isEquipped = (equippedForCat && equippedForCat[0])
                                      ? (strcmp(equippedForCat, item.skinId) == 0)
                                      : (strcmp(item.skinId, "default") == 0);

                ImVec4 rowBg = isSelected ? p.HeaderBg : (hovered ? p.PanelHi : p.Panel);
                ImVec4 rowBorder = isSelected ? p.Accent : (hovered ? p.Accent : p.LineSoft);
                ImVec4 rowText = isSelected ? p.HeaderText : (hovered ? p.Ink : p.InkSoft);

                ldl->AddRectFilled(rPos, ImVec2(rPos.x + rowW, rPos.y + rowH), ImGui::GetColorU32(rowBg));
                if (isSelected)
                {
                    ldl->AddRectFilled(rPos, ImVec2(rPos.x + 3.5f * scale, rPos.y + rowH), ImGui::GetColorU32(p.Accent));
                }
                ldl->AddRect(rPos, ImVec2(rPos.x + rowW, rPos.y + rowH), ImGui::GetColorU32(rowBorder), 0.0f, 0, isSelected ? 1.5f : 1.0f);

                float rightReserve = 10.0f * scale;
                if (isEquipped)
                {
                    const char* badgeTxt = Loc("НАДЕТ", "EQUIPPED");
                    float badgeFontSize = ImMin(monoBold->FontSize, 11.5f * scale);
                    ImVec2 bSz = monoBold->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeTxt);
                    float bPadX = 6.0f * scale;
                    float bW = bSz.x + bPadX * 2.0f;
                    float bH = 18.0f * scale;
                    float bX = rPos.x + rowW - 8.0f * scale - bW;
                    float bY = rPos.y + (rowH - bH) * 0.5f;

                    ImVec4 badgeBg = p.Success;
                    ImVec4 badgeFg = MasterTheme_IsDark() ? ImVec4(0.031f, 0.071f, 0.039f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    ldl->AddRectFilled(ImVec2(bX, bY), ImVec2(bX + bW, bY + bH), ImGui::GetColorU32(badgeBg));
                    ldl->AddText(monoBold, badgeFontSize,
                                 ImVec2(bX + bPadX, bY + (bH - badgeFontSize) * 0.5f),
                                 ImGui::GetColorU32(badgeFg), badgeTxt);
                    rightReserve = (rPos.x + rowW) - bX + 8.0f * scale;
                }

                const char* skinName = Loc(item.name, item.name_en);
                ImFont* nameFont = isSelected ? boldFont : regFont;
                float textX = rPos.x + 10.0f * scale;
                float textY = rPos.y + (rowH - nameFont->FontSize) * 0.5f;
                float maxTextW = ImMax(0.0f, (rPos.x + rowW - rightReserve) - textX);

                bool truncated = false;
                Tac_DrawTruncatedText(ldl, nameFont, nameFont->FontSize,
                                      ImVec2(textX, textY), maxTextW,
                                      ImGui::GetColorU32(rowText), skinName, &truncated);
                if (truncated && hovered)
                {
                    ImGui::BeginTooltip();
                    ImGui::TextUnformatted(skinName);
                    ImGui::EndTooltip();
                }

                if (dblClicked)
                {
                    skinIdx = v;
                    g_MasterSettings.selected_skin_idx = v;
                    EquipWeaponSkin(activeCat.weaponId, item.skinId, bAutoKill);
                }
                else if (clicked)
                {
                    skinIdx = v;
                    g_MasterSettings.selected_skin_idx = v;
                    MasterMenu_MarkDirty(true);
                    if (bAutoDeploy)
                        EquipWeaponSkin(activeCat.weaponId, item.skinId, bAutoKill);
                }

                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);

        // 5. Pinned Always-Visible Footer
        ImDrawList* fdl = ImGui::GetWindowDrawList();
        ImVec2 divPos = ImGui::GetCursorScreenPos();
        float divY = divPos.y + 3.0f * scale;
        fdl->AddRectFilled(ImVec2(divPos.x, divY), ImVec2(divPos.x + insideW, divY + 1.5f), ImGui::GetColorU32(p.LineSoft));
        ImGui::SetCursorScreenPos(ImVec2(divPos.x, divPos.y + divGap));

        if (twoColToggles)
        {
            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(5.0f * scale, 0.0f));
            if (ImGui::BeginTable("##SkinsFooterToggles", 2, ImGuiTableFlags_NoPadOuterX | ImGuiTableFlags_SizingStretchSame))
            {
                ImGui::TableNextColumn();
                if (Tac_Toggle(Loc("Авто-выдача", "Auto-equip"), &bAutoDeploy))
                {
                    ExecCmd(bAutoDeploy ? "amx_skin_autodeploy 1" : "amx_skin_autodeploy 0");
                    MasterMenu_MarkDirty(true);
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("Автоматически выдавать скин при выборе в списке",
                                                "Automatically equip skin on selection"));
                }

                ImGui::TableNextColumn();
                if (Tac_Toggle(Loc("Авто-респавн", "Auto-kill"), &bAutoKill))
                {
                    ExecCmd(bAutoKill ? "amx_skin_autokill 1" : "amx_skin_autokill 0");
                    MasterMenu_MarkDirty(true);
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("Мгновенный респавн (kill) для немедленной смены модели",
                                                "Instant respawn (kill) to apply model immediately"));
                }
                ImGui::EndTable();
            }
            ImGui::PopStyleVar();
        }
        else
        {
            if (Tac_Toggle(Loc("Авто-выдача", "Auto-equip"), &bAutoDeploy))
            {
                ExecCmd(bAutoDeploy ? "amx_skin_autodeploy 1" : "amx_skin_autodeploy 0");
                MasterMenu_MarkDirty(true);
            }
            if (Tac_Toggle(Loc("Авто-респавн", "Auto-kill"), &bAutoKill))
            {
                ExecCmd(bAutoKill ? "amx_skin_autokill 1" : "amx_skin_autokill 0");
                MasterMenu_MarkDirty(true);
            }
        }

        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ctaGap - itemSpY);
        if (Tac_Button(Loc("Экипировать скин", "Equip Skin"), ImVec2(-1.0f, ctaH), TAC_BTN_PRIMARY))
        {
            EquipWeaponSkin(activeCat.weaponId, curSkin.skinId, bAutoKill);
        }
    }
    Tac_EndModuleCard();

    ImGui::SameLine(0.0f, colGap);

    // -------------------------------------------------------------------------
    // Right Column: 3D Weapon Viewport (OpenGL FBO)
    // -------------------------------------------------------------------------
    const WeaponSkinCategory& renderCat = s_WeaponCategories[catIdx];
    int renderSkinIdx = g_MasterSettings.selected_skin_idx;
    if (renderSkinIdx < 0 || renderSkinIdx >= renderCat.skinCount)
        renderSkinIdx = 0;
    std::string mdlPath = renderCat.skins[renderSkinIdx].mdlPath;

    if (Tac_BeginModuleCard("skins_vp", Loc("3D ОСМОТР ОРУЖИЯ", "3D WEAPON VIEWPORT"), rightW, availH,
                            s_bViewportHovered ? ImGuiWindowFlags_NoScrollWithMouse : 0))
    {
        float vpAvailW = ImMax(100.0f, ImGui::GetContentRegionAvail().x);
        float vpAvailH = ImMax(100.0f, ImGui::GetContentRegionAvail().y);
        float canvasH = ImMax(180.0f * scale, vpAvailH - 70.0f * scale);
        ImVec2 viewportSize(vpAvailW, canvasH);

        GLuint tex = ModelRenderer_RenderModel(mdlPath, s_flModelYaw, s_flModelPitch, s_flModelZoom, false,
                                               (int)viewportSize.x, (int)viewportSize.y);

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + viewportSize.x, p0.y + viewportSize.y);
        ImDrawList* vdl = ImGui::GetWindowDrawList();

        vdl->AddRectFilled(p0, p1, IM_COL32(10, 12, 15, 255));

        if (tex != 0)
        {
            ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        }
        else
        {
            const char* readyTxt = Loc("3D вьюпорт готов к осмотру", "3D Weapon Viewport Ready");
            ImVec2 rSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, readyTxt);
            vdl->AddText(monoBold, monoBold->FontSize,
                         ImVec2(p0.x + (viewportSize.x - rSz.x) * 0.5f, p0.y + (viewportSize.y - monoBold->FontSize) * 0.5f),
                         ImGui::GetColorU32(p.Accent), readyTxt);
            ImGui::Dummy(viewportSize);
        }

        // Crisp tactical border + corner L-brackets in Accent
        vdl->AddRect(p0, p1, ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.5f);
        float br = 12.0f * scale;
        ImU32 accentU32 = ImGui::GetColorU32(p.Accent);
        float bt = 2.0f;
        // Top-left
        vdl->AddLine(p0, ImVec2(p0.x + br, p0.y), accentU32, bt);
        vdl->AddLine(p0, ImVec2(p0.x, p0.y + br), accentU32, bt);
        // Top-right
        vdl->AddLine(ImVec2(p1.x - br, p0.y), ImVec2(p1.x, p0.y), accentU32, bt);
        vdl->AddLine(ImVec2(p1.x - 1.0f, p0.y), ImVec2(p1.x - 1.0f, p0.y + br), accentU32, bt);
        // Bottom-left
        vdl->AddLine(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p0.x + br, p1.y - 1.0f), accentU32, bt);
        vdl->AddLine(ImVec2(p0.x, p1.y - br), ImVec2(p0.x, p1.y), accentU32, bt);
        // Bottom-right
        vdl->AddLine(ImVec2(p1.x - br, p1.y - 1.0f), ImVec2(p1.x, p1.y - 1.0f), accentU32, bt);
        vdl->AddLine(ImVec2(p1.x - 1.0f, p1.y - br), ImVec2(p1.x - 1.0f, p1.y), accentU32, bt);

        // Canvas interaction: click-to-inspect, drag-to-rotate, wheel-to-zoom
        s_bViewportHovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            ModelRenderer_TriggerInspect(mdlPath);
            MasterMenu_TriggerInspect();
        }
        if (s_bViewportHovered)
        {
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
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

        // Single-Row Bottom Toolbar (30% | 32% | 38% strictly summing to availW)
        float tbAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float btnGap = 6.0f * scale;
        float usableW = ImMax(30.0f, tbAvailW - btnGap * 2.0f);
        float wReset = floorf(usableW * 0.30f);
        float wInspect = floorf(usableW * 0.32f);
        float wBind = ImMax(10.0f, usableW - wReset - wInspect);
        float btnH = 28.0f * scale;

        if (Tac_Button(Loc("Сброс", "Reset View"), ImVec2(wReset, btnH), TAC_BTN_SECONDARY))
        {
            s_flModelYaw = 0.0f;
            s_flModelPitch = 0.0f;
            s_flModelZoom = 1.0f;
        }

        ImGui::SameLine(0.0f, btnGap);
        if (Tac_Button(Loc("Осмотр", "Inspect"), ImVec2(wInspect, btnH), TAC_BTN_PRIMARY))
        {
            ModelRenderer_TriggerInspect(mdlPath);
            MasterMenu_TriggerInspect();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", Loc("Запустить анимацию осмотра оружия (lookat)",
                                        "Trigger weapon inspect animation (lookat)"));
        }

        ImGui::SameLine(0.0f, btnGap);
        bool bWaitingInspect = (pbWaitingInspectBind && *pbWaitingInspectBind);
        if (bWaitingInspect)
        {
            if (Tac_Button(Loc("Нажмите...##wait_insp", "Press key...##wait_insp"), ImVec2(wBind, btnH), TAC_BTN_DANGER))
            {
                *pbWaitingInspectBind = false;
            }
        }
        else
        {
            char keyDisp[32] = { 0 };
            char bindLabel[64] = { 0 };
            FormatKeyDisplay(g_MasterSettings.inspect_key, keyDisp, sizeof(keyDisp));
            snprintf(bindLabel, sizeof(bindLabel), Loc("Кл: %s##insp_bind", "Key: %s##insp_bind"), keyDisp);
            if (Tac_Button(bindLabel, ImVec2(wBind, btnH), TAC_BTN_DARK))
            {
                if (pbWaitingInspectBind)
                    *pbWaitingInspectBind = true;
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc("Кликните для привязки клавиши или кнопки мыши (Mouse 3/4/5) к команде 'lookat'",
                                            "Click to bind a keyboard or mouse button (Mouse 3/4/5) to 'lookat'"));
            }
        }

        // Single-line mouse hint below toolbar
        const char* hintText = Loc("ЛКМ — вращение / осмотр, колёсико — зум. Клавиша привязывается к 'lookat'.",
                                   "Drag LMB to rotate, click to inspect, wheel to zoom. Key binds to 'lookat'.");
        ImVec2 hintPos = ImGui::GetCursorScreenPos();
        float hintW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float hintH = regFont->FontSize + 2.0f * scale;
        ImGui::Dummy(ImVec2(hintW, hintH));
        bool hintHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);
        bool hintTrunc = false;
        Tac_DrawTruncatedText(vdl, regFont, regFont->FontSize, hintPos, hintW,
                              ImGui::GetColorU32(p.Muted), hintText, &hintTrunc);
        if (hintTrunc && hintHovered)
        {
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(hintText);
            ImGui::EndTooltip();
        }
    }
    Tac_EndModuleCard();
}
