#include "tab_interface.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "master_menu.h"
#include "model_renderer.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>

static int   s_iSubTabInterface = 0;

// Live 3D hologram preview state
static int   s_iPrevWeaponSlot  = 0;   // 0=Rifles, 1=Pistols, 2=Knife
static int   s_iPrevRifleType   = 0;   // 0=AWP, 1=AK-47, 2=M4A1, 3=FAMAS, 4=Scout
static int   s_iPrevPistolType  = 0;   // 0=Deagle, 1=USP, 2=Glock
static float s_flPrevYaw        = 0.0f;
static float s_flPrevPitch      = 0.0f;
static float s_flPrevZoom       = 1.0f;
static bool  s_bPrevHovered     = false;

void TabInterface_SetSubTab(int idx)
{
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    s_iSubTabInterface = idx;
}

static void DrawInterfaceDivider(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::Dummy(ImVec2(1.0f, 3.0f * scale));
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float w = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
    ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
}

static void ResolvePreviewWeapon(int slot, int rifleType, int pistolType, const char** outSkinKey, int* outCswId, const char** outDefaultMdl)
{
    if (slot == 0)
    {
        if (rifleType == 1)
        {
            *outSkinKey = "ak47";
            *outCswId = 28;
            *outDefaultMdl = "models/v_ak47.mdl";
        }
        else if (rifleType == 2)
        {
            *outSkinKey = "m4a1";
            *outCswId = 22;
            *outDefaultMdl = "models/v_m4a1.mdl";
        }
        else if (rifleType == 3)
        {
            *outSkinKey = "famas";
            *outCswId = 15;
            *outDefaultMdl = "models/v_famas.mdl";
        }
        else if (rifleType == 4)
        {
            *outSkinKey = "scout";
            *outCswId = 3;
            *outDefaultMdl = "models/v_scout.mdl";
        }
        else
        {
            *outSkinKey = "awp";
            *outCswId = 18;
            *outDefaultMdl = "models/v_awp.mdl";
        }
    }
    else if (slot == 1)
    {
        if (pistolType == 1)
        {
            *outSkinKey = "usp";
            *outCswId = 16;
            *outDefaultMdl = "models/v_usp.mdl";
        }
        else if (pistolType == 2)
        {
            *outSkinKey = "glock18";
            *outCswId = 17;
            *outDefaultMdl = "models/v_glock18.mdl";
        }
        else
        {
            *outSkinKey = "deagle";
            *outCswId = 26;
            *outDefaultMdl = "models/v_deagle.mdl";
        }
    }
    else
    {
        *outSkinKey = "knife";
        *outCswId = 29;
        *outDefaultMdl = "models/v_knife.mdl";
    }
}

static void DrawSubtab_HudAndHologram(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float availW = avail.x;
    float colGap = 14.0f * scale;
    float leftW = floorf(availW * 0.48f);
    float rightW = availW - leftW - colGap;
    float splitH = ImMax(280.0f * scale, avail.y - 2.0f * scale);
    float shadowPad = 4.0f * scale;
    float leftCardW = ImMax(120.0f, leftW - shadowPad);
    float rightCardW = ImMax(120.0f, rightW - shadowPad);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    bool bHoloEnabled = GetCVarBool("vh_holo_enable", true);
    int hudMode = bHoloEnabled ? 0 : 1; // 0 = 3D Hologram, 1 = Classic HUD

    // -------------------------------------------------------------------------
    // Left Column: Scrollable settings pane (preview on right stays pinned!)
    // -------------------------------------------------------------------------
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("HudHoloLeftScroll", ImVec2(leftW, splitH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("HudStyleCard", Loc("Стиль HUD", "HUD Style"), leftCardW, 0.0f))
        {
            const char* styleLabels[2] = {
                Loc("3D Голограмма", "3D Hologram"),
                Loc("Классический HUD", "Classic HUD")
            };
            if (Tac_Segmented("##HudStyleSwitch", &hudMode, styleLabels, 2, 28.0f))
            {
                bool useHolo = (hudMode == 0);
                SetCVarBool("vh_holo_enable", useHolo);
                SetCVarBool("vh_holo_hide_bottom", useHolo);
                bHoloEnabled = useHolo;
            }

            DrawInterfaceDivider(scale);

            // Compact 2-column essential toggles
            float cardAvail = ImGui::GetContentRegionAvail().x;
            float halfW = floorf((cardAvail - 8.0f * scale) * 0.5f);

            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(4.0f * scale, 1.0f * scale));
            if (ImGui::BeginTable("##HudCoreToggles", 2, ImGuiTableFlags_NoPadOuterX | ImGuiTableFlags_SizingStretchSame))
            {
                ImGui::TableNextColumn();
                bool bEn = GetCVarBool("vh_enable", true);
                if (Tac_Toggle(Loc("Valorant HUD", "Valorant HUD"), &bEn))
                    SetCVarBool("vh_enable", bEn);

                ImGui::TableNextColumn();
                bool bHideDef = GetCVarBool("vh_hide_default", true);
                if (Tac_Toggle(Loc("Скрыть HUD CS", "Hide CS HUD"), &bHideDef))
                    SetCVarBool("vh_hide_default", bHideDef);

                ImGui::TableNextColumn();
                bool bSb = GetCVarBool("vh_scoreboard", true);
                if (Tac_Toggle(Loc("Скорборд TAB", "TAB Scoreboard"), &bSb))
                    SetCVarBool("vh_scoreboard", bSb);

                ImGui::TableNextColumn();
                bool bDm = GetCVarBool("vh_dm_topbar", true);
                if (Tac_Toggle(Loc("Полоса DM", "DM Top Bar"), &bDm))
                    SetCVarBool("vh_dm_topbar", bDm);

                ImGui::TableNextColumn();
                bool bDmTimer = GetCVarBool("vh_dm_timer", true);
                if (Tac_Toggle(Loc("Таймер матча", "Match Timer"), &bDmTimer))
                    SetCVarBool("vh_dm_timer", bDmTimer);

                ImGui::TableNextColumn();
                bool bMenuOver = GetCVarBool("vh_menu_override", true);
                if (Tac_Toggle(Loc("Меню CSDM", "CSDM Menus"), &bMenuOver))
                    SetCVarBool("vh_menu_override", bMenuOver);

                ImGui::EndTable();
            }
            ImGui::PopStyleVar();
            (void)halfW;

            if (GetCVarBool("vh_dm_topbar", true))
            {
                DrawInterfaceDivider(scale);
                int dmAlphaPct = (int)roundf(GetCVarFloat("vh_dm_topbar_alpha", 0.85f) * 100.0f);
                if (dmAlphaPct < 15) dmAlphaPct = 15;
                if (dmAlphaPct > 100) dmAlphaPct = 100;
                if (Tac_SliderInt(Loc("Прозрачность полосы DM", "DM Bar Opacity"), &dmAlphaPct, 15, 100, "%d%%"))
                    SetCVarFloat("vh_dm_topbar_alpha", (float)dmAlphaPct / 100.0f);
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (bHoloEnabled)
        {
            if (Tac_BeginModuleCard("HudHoloCard", Loc("Настройка голограммы", "Hologram Settings"), leftCardW, 0.0f))
            {
                ImGui::TextColored(p.InkSoft, "%s", Loc("Что показывать", "Visible Elements"));
                ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(4.0f * scale, 1.0f * scale));
                if (ImGui::BeginTable("##HoloElemGrid", 2, ImGuiTableFlags_NoPadOuterX | ImGuiTableFlags_SizingStretchSame))
                {
                    ImGui::TableNextColumn();
                    bool bAmmo = GetCVarBool("vh_holo_show_ammo", true);
                    if (Tac_Toggle(Loc("Патроны", "Ammo"), &bAmmo))
                        SetCVarBool("vh_holo_show_ammo", bAmmo);

                    ImGui::TableNextColumn();
                    bool bHP = GetCVarBool("vh_holo_show_hp", true);
                    if (Tac_Toggle(Loc("Здоровье", "Health"), &bHP))
                        SetCVarBool("vh_holo_show_hp", bHP);

                    ImGui::TableNextColumn();
                    bool bArmor = GetCVarBool("vh_holo_show_armor", true);
                    if (Tac_Toggle(Loc("Броня", "Armor"), &bArmor))
                        SetCVarBool("vh_holo_show_armor", bArmor);

                    ImGui::TableNextColumn();
                    bool bWasd = GetCVarBool("vh_holo_show_wasd", true);
                    if (Tac_Toggle("WASD", &bWasd))
                        SetCVarBool("vh_holo_show_wasd", bWasd);

                    ImGui::TableNextColumn();
                    bool bSpd = GetCVarBool("vh_holo_show_spd", true);
                    if (Tac_Toggle(Loc("Скорость", "Speed"), &bSpd))
                        SetCVarBool("vh_holo_show_spd", bSpd);

                    ImGui::TableNextColumn();
                    bool bLow = GetCVarBool("vh_holo_low_alert", true);
                    if (Tac_Toggle(Loc("Красный лоу", "Low Alert"), &bLow))
                        SetCVarBool("vh_holo_low_alert", bLow);

                    ImGui::EndTable();
                }
                ImGui::PopStyleVar();

                DrawInterfaceDivider(scale);

                ImGui::TextColored(p.InkSoft, "%s", Loc("Привязка для ножа", "Knife Attachment"));
                int knifeMode = GetCVarInt("vh_holo_knife_mode", 3);
                if (knifeMode < 0 || knifeMode > 3) knifeMode = 3;
                const char* knifeLabels[4] = {
                    Loc("К ножу", "Blade"),
                    Loc("Прав. рука", "R-Hand"),
                    Loc("Лев. рука", "L-Hand"),
                    Loc("Статично", "Static")
                };
                if (Tac_Segmented("##HoloKnifeMode", &knifeMode, knifeLabels, 4, 26.0f))
                    SetCVarInt("vh_holo_knife_mode", knifeMode);

                DrawInterfaceDivider(scale);

                ImGui::TextColored(p.InkSoft, "%s", Loc("Движение", "Tracking"));
                int followMode = GetCVarInt("vh_holo_follow_mode", 0);
                const char* followLabels[2] = {
                    Loc("Жёстко 1:1", "Rigid 1:1"),
                    Loc("Мягкий крен", "Soft Roll")
                };
                if (Tac_Segmented("##HoloFollowMode", &followMode, followLabels, 2, 24.0f))
                    SetCVarInt("vh_holo_follow_mode", followMode);

                bool bDepth = GetCVarBool("vh_holo_depth_test", true);
                if (Tac_Toggle(Loc("3D перекрытие оружием", "3D Weapon Occlusion"), &bDepth))
                    SetCVarBool("vh_holo_depth_test", bDepth);

                bool bHideBot = GetCVarBool("vh_holo_hide_bottom", true);
                if (Tac_Toggle(Loc("Скрывать нижний HUD", "Hide Bottom HUD"), &bHideBot))
                    SetCVarBool("vh_holo_hide_bottom", bHideBot);

                DrawInterfaceDivider(scale);

                float holoScale = GetCVarFloat("vh_holo_scale", 1.0f);
                if (Tac_SliderFloat(Loc("Размер", "Size"), &holoScale, 0.5f, 2.0f, "%.2fx"))
                    SetCVarFloat("vh_holo_scale", holoScale);

                float holoAlpha = GetCVarFloat("vh_holo_alpha", 0.96f);
                if (Tac_SliderFloat(Loc("Яркость", "Opacity"), &holoAlpha, 0.25f, 1.0f, "%.2f"))
                    SetCVarFloat("vh_holo_alpha", holoAlpha);

                float offX = GetCVarFloat("vh_holo_offset_x", 0.0f);
                if (Tac_SliderFloat(Loc("Влево / Вправо", "Left / Right"), &offX, -10.0f, 10.0f, "%.1f"))
                    SetCVarFloat("vh_holo_offset_x", offX);

                float offZ = GetCVarFloat("vh_holo_offset_z", 0.0f);
                if (Tac_SliderFloat(Loc("Ниже / Выше", "Down / Up"), &offZ, -10.0f, 10.0f, "%.1f"))
                    SetCVarFloat("vh_holo_offset_z", offZ);

                float offY = GetCVarFloat("vh_holo_offset_y", 0.0f);
                if (Tac_SliderFloat(Loc("Дальше / Ближе", "Far / Near"), &offY, -10.0f, 10.0f, "%.1f"))
                    SetCVarFloat("vh_holo_offset_y", offY);

                float tiltYaw = GetCVarFloat("vh_holo_tilt_yaw", 18.0f);
                if (Tac_SliderFloat(Loc("Поворот к камере", "Turn Angle"), &tiltYaw, -50.0f, 50.0f, "%.0f°"))
                    SetCVarFloat("vh_holo_tilt_yaw", tiltYaw);

                float tiltPitch = GetCVarFloat("vh_holo_tilt_pitch", -4.0f);
                if (Tac_SliderFloat(Loc("Наклон вверх/вниз", "Pitch Angle"), &tiltPitch, -40.0f, 40.0f, "%.0f°"))
                    SetCVarFloat("vh_holo_tilt_pitch", tiltPitch);

                DrawInterfaceDivider(scale);

                if (Tac_Button(Loc("Сбросить позицию", "Reset Position"), ImVec2(-1.0f, 26.0f * scale), TAC_BTN_SECONDARY))
                {
                    SetCVarFloat("vh_holo_scale", 1.0f);
                    SetCVarFloat("vh_holo_alpha", 0.96f);
                    SetCVarFloat("vh_holo_offset_x", 0.0f);
                    SetCVarFloat("vh_holo_offset_y", 0.0f);
                    SetCVarFloat("vh_holo_offset_z", 0.0f);
                    SetCVarFloat("vh_holo_tilt_yaw", 18.0f);
                    SetCVarFloat("vh_holo_tilt_pitch", -4.0f);
                }
            }
            Tac_EndModuleCard();
        }
        else
        {
            if (Tac_BeginModuleCard("HudClassicCard", Loc("Классический Ribbon HUD", "Classic Ribbon HUD"), leftCardW, 0.0f))
            {
                float hudScale = GetCVarFloat("vh_scale", 1.0f);
                if (Tac_SliderFloat(Loc("Масштаб HUD", "HUD Scale"), &hudScale, 0.6f, 2.0f, "%.2fx"))
                    SetCVarFloat("vh_scale", hudScale);

                float offX = GetCVarFloat("vh_ammo_offset_x", 0.0f);
                if (Tac_SliderFloat(Loc("Смещение патронов (X)", "Ammo Offset (X)"), &offX, 0.0f, 600.0f, "%.0f px"))
                    SetCVarFloat("vh_ammo_offset_x", offX);

                DrawInterfaceDivider(scale);

                float pr = GetCVarFloat("vh_pink_r", 255.0f);
                float pg = GetCVarFloat("vh_pink_g", 174.0f);
                float pb = GetCVarFloat("vh_pink_b", 201.0f);
                float pinkCol[3] = { pr / 255.0f, pg / 255.0f, pb / 255.0f };
                if (Tac_ColorPicker(Loc("Цвет ленты", "Ribbon Color"), pinkCol, true))
                {
                    SetCVarFloat("vh_pink_r", roundf(pinkCol[0] * 255.0f));
                    SetCVarFloat("vh_pink_g", roundf(pinkCol[1] * 255.0f));
                    SetCVarFloat("vh_pink_b", roundf(pinkCol[2] * 255.0f));
                }

                float ar = GetCVarFloat("vh_accent_r", 0.0f);
                float ag = GetCVarFloat("vh_accent_g", 245.0f);
                float ab = GetCVarFloat("vh_accent_b", 212.0f);
                float accentCol[3] = { ar / 255.0f, ag / 255.0f, ab / 255.0f };
                if (Tac_ColorPicker(Loc("Цвет акцента HP", "HP Accent"), accentCol, true))
                {
                    SetCVarFloat("vh_accent_r", roundf(accentCol[0] * 255.0f));
                    SetCVarFloat("vh_accent_g", roundf(accentCol[1] * 255.0f));
                    SetCVarFloat("vh_accent_b", roundf(accentCol[2] * 255.0f));
                }

                const char* themeNames[3] = { "Candy Pink", "Cherry Blossom", "Soft Violet" };
                int themeIdx = -1;
                if (fabsf(pr - 255.0f) < 2.0f && fabsf(pg - 174.0f) < 2.0f && fabsf(pb - 201.0f) < 2.0f) themeIdx = 0;
                else if (fabsf(pr - 255.0f) < 2.0f && fabsf(pg - 140.0f) < 2.0f && fabsf(pb - 180.0f) < 2.0f) themeIdx = 1;
                else if (fabsf(pr - 220.0f) < 2.0f && fabsf(pg - 160.0f) < 2.0f && fabsf(pb - 255.0f) < 2.0f) themeIdx = 2;

                if (Tac_PresetGrid("##HudThemePresets", &themeIdx, themeNames, 3, 3, 24.0f))
                {
                    if (themeIdx == 0)
                    {
                        SetCVarFloat("vh_pink_r", 255.0f); SetCVarFloat("vh_pink_g", 174.0f); SetCVarFloat("vh_pink_b", 201.0f);
                        SetCVarFloat("vh_accent_r", 0.0f); SetCVarFloat("vh_accent_g", 245.0f); SetCVarFloat("vh_accent_b", 212.0f);
                    }
                    else if (themeIdx == 1)
                    {
                        SetCVarFloat("vh_pink_r", 255.0f); SetCVarFloat("vh_pink_g", 140.0f); SetCVarFloat("vh_pink_b", 180.0f);
                        SetCVarFloat("vh_accent_r", 255.0f); SetCVarFloat("vh_accent_g", 182.0f); SetCVarFloat("vh_accent_b", 193.0f);
                    }
                    else if (themeIdx == 2)
                    {
                        SetCVarFloat("vh_pink_r", 220.0f); SetCVarFloat("vh_pink_g", 160.0f); SetCVarFloat("vh_pink_b", 255.0f);
                        SetCVarFloat("vh_accent_r", 140.0f); SetCVarFloat("vh_accent_g", 230.0f); SetCVarFloat("vh_accent_b", 255.0f);
                    }
                }
            }
            Tac_EndModuleCard();
        }
        ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // -------------------------------------------------------------------------
    // Right Column: Pinned non-scrolling 3D Weapon + Hologram Preview
    // -------------------------------------------------------------------------
    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + leftW + colGap, rowStart.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("HudHoloRightFixed", ImVec2(rightW, splitH), false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    {
        if (Tac_BeginModuleCard("HudPreviewCard", Loc("3D ПРЕВЬЮ НА ОРУЖИИ", "3D WEAPON PREVIEW"), rightCardW, 0.0f,
                                ImGuiWindowFlags_NoScrollWithMouse))
        {
            const char* wpnTabs[3] = {
                Loc("Винтовки", "Rifles"),
                Loc("Пистолеты", "Pistols"),
                Loc("Нож", "Knife")
            };
            if (Tac_Segmented("##HoloPrevWeapon", &s_iPrevWeaponSlot, wpnTabs, 3, 26.0f))
            {
                s_flPrevYaw = 0.0f;
                s_flPrevPitch = 0.0f;
                s_flPrevZoom = 1.0f;
            }

            if (s_iPrevWeaponSlot == 0)
            {
                const char* rifleTabs[5] = { "AWP", "AK-47", "M4A1", "FAMAS", "Scout" };
                if (Tac_Segmented("##HoloPrevRifle", &s_iPrevRifleType, rifleTabs, 5, 22.0f))
                {
                    s_flPrevYaw = 0.0f;
                    s_flPrevPitch = 0.0f;
                    s_flPrevZoom = 1.0f;
                }
            }
            else if (s_iPrevWeaponSlot == 1)
            {
                const char* pistolTabs[3] = { "Deagle", "USP", "Glock" };
                if (Tac_Segmented("##HoloPrevPistol", &s_iPrevPistolType, pistolTabs, 3, 22.0f))
                {
                    s_flPrevYaw = 0.0f;
                    s_flPrevPitch = 0.0f;
                    s_flPrevZoom = 1.0f;
                }
            }

            const char* skinKey = "awp";
            int cswId = 18;
            const char* defaultMdl = "models/v_awp.mdl";
            ResolvePreviewWeapon(s_iPrevWeaponSlot, s_iPrevRifleType, s_iPrevPistolType, &skinKey, &cswId, &defaultMdl);

            const char* equippedId = MasterMenu_GetEquippedSkin(skinKey);
            const char* mdlPathC = MasterMenu_GetSkinViewModelPath(skinKey, equippedId);
            if (!mdlPathC || !mdlPathC[0])
                mdlPathC = defaultMdl;

            const char* paintMdl = nullptr;
            const char* paintPath = nullptr;
            unsigned int paintMask = 0u;
            MasterMenu_GetSkinPaintInfo(skinKey, equippedId, &paintMdl, &paintPath, &paintMask);
            if (paintMdl && paintMdl[0])
                mdlPathC = paintMdl;
            std::string mdlPath(mdlPathC);

            HoloPreviewParams holo;
            holo.enable     = bHoloEnabled;
            holo.weaponId   = cswId;
            holo.depthTest  = GetCVarBool("vh_holo_depth_test", true);
            holo.followMode = GetCVarInt("vh_holo_follow_mode", 0);
            holo.knifeMode  = GetCVarInt("vh_holo_knife_mode", 3);
            holo.scale      = GetCVarFloat("vh_holo_scale", 1.0f);
            holo.alpha      = GetCVarFloat("vh_holo_alpha", 0.96f);
            holo.offsetX    = GetCVarFloat("vh_holo_offset_x", 0.0f);
            holo.offsetY    = GetCVarFloat("vh_holo_offset_y", 0.0f);
            holo.offsetZ    = GetCVarFloat("vh_holo_offset_z", 0.0f);
            holo.tiltYaw    = GetCVarFloat("vh_holo_tilt_yaw", 18.0f);
            holo.tiltPitch  = GetCVarFloat("vh_holo_tilt_pitch", -4.0f);
            holo.showAmmo   = GetCVarBool("vh_holo_show_ammo", true);
            holo.showHP     = GetCVarBool("vh_holo_show_hp", true);
            holo.showArmor  = GetCVarBool("vh_holo_show_armor", true);
            holo.showWASD   = GetCVarBool("vh_holo_show_wasd", true);
            holo.showSPD    = GetCVarBool("vh_holo_show_spd", true);
            holo.lowAlert   = GetCVarBool("vh_holo_low_alert", true);

            float btnH = 28.0f * scale;
            float hintH = regFont->FontSize + 6.0f * scale;
            float footerReserve = btnH + hintH + 26.0f * scale;
            float remainH = (rowStart.y + splitH - shadowPad) - ImGui::GetCursorScreenPos().y - footerReserve;
            float vpW = ImMax(160.0f, ImGui::GetContentRegionAvail().x);
            float vpH = ImClamp(remainH, 160.0f * scale, ImMax(240.0f * scale, vpW * 0.78f));
            ImVec2 vpSz(vpW, vpH);

            GLuint tex = ModelRenderer_RenderModel(mdlPath, s_flPrevYaw, s_flPrevPitch, s_flPrevZoom, false,
                                                   (int)vpSz.x, (int)vpSz.y, paintPath, paintMask, &holo);

            ImVec2 p0 = ImGui::GetCursorScreenPos();
            ImVec2 p1(p0.x + vpSz.x, p0.y + vpSz.y);
            ImDrawList* vdl = ImGui::GetWindowDrawList();
            vdl->AddRectFilled(p0, p1, IM_COL32(10, 12, 15, 255));

            if (tex != 0)
            {
                vdl->AddImage((ImTextureID)(intptr_t)tex, p0, p1, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            }
            ImGui::InvisibleButton("##HoloPrevHit", vpSz);
            s_bPrevHovered = ImGui::IsItemHovered();
            bool prevActive = ImGui::IsItemActive();

            // Crisp tactical border + corner brackets
            vdl->AddRect(p0, p1, ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.5f);
            float br = 12.0f * scale;
            ImU32 acc = ImGui::GetColorU32(p.Accent);
            vdl->AddLine(p0, ImVec2(p0.x + br, p0.y), acc, 2.0f);
            vdl->AddLine(p0, ImVec2(p0.x, p0.y + br), acc, 2.0f);
            vdl->AddLine(ImVec2(p1.x - br, p0.y), ImVec2(p1.x, p0.y), acc, 2.0f);
            vdl->AddLine(ImVec2(p1.x - 1.0f, p0.y), ImVec2(p1.x - 1.0f, p0.y + br), acc, 2.0f);
            vdl->AddLine(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p0.x + br, p1.y - 1.0f), acc, 2.0f);
            vdl->AddLine(ImVec2(p0.x, p1.y - br), ImVec2(p0.x, p1.y), acc, 2.0f);
            vdl->AddLine(ImVec2(p1.x - br, p1.y - 1.0f), ImVec2(p1.x, p1.y - 1.0f), acc, 2.0f);
            vdl->AddLine(ImVec2(p1.x - 1.0f, p1.y - br), ImVec2(p1.x - 1.0f, p1.y), acc, 2.0f);

            // Interaction: click-to-inspect (without triggering during camera drag), drag-to-rotate, wheel-to-zoom
            static bool s_bPrevWasDragged = false;
            if (ImGui::IsItemActivated())
                s_bPrevWasDragged = false;
            if (prevActive && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
            {
                ImGuiIO& io = ImGui::GetIO();
                s_flPrevYaw += io.MouseDelta.x * 0.5f;
                s_flPrevPitch += io.MouseDelta.y * 0.5f;
                if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 4.0f))
                    s_bPrevWasDragged = true;
            }
            if (ImGui::IsItemDeactivated() && !s_bPrevWasDragged && s_bPrevHovered)
                ModelRenderer_TriggerInspect(mdlPath);
            if (s_bPrevHovered)
            {
                ImGuiIO& io = ImGui::GetIO();
                if (io.MouseWheel != 0.0f)
                {
                    s_flPrevZoom += io.MouseWheel * 0.05f;
                    if (s_flPrevZoom < 0.5f) s_flPrevZoom = 0.5f;
                    if (s_flPrevZoom > 2.2f) s_flPrevZoom = 2.2f;
                }
            }

            float tbW = ImGui::GetContentRegionAvail().x;
            float btnGap = 6.0f * scale;
            float btnW = floorf((tbW - btnGap) * 0.5f);
            if (Tac_Button(Loc("Сброс вида", "Reset View"), ImVec2(btnW, btnH), TAC_BTN_SECONDARY))
            {
                s_flPrevYaw = 0.0f;
                s_flPrevPitch = 0.0f;
                s_flPrevZoom = 1.0f;
            }
            ImGui::SameLine(0.0f, btnGap);
            if (Tac_Button(Loc("Осмотр (клик)", "Inspect (Click)"), ImVec2(tbW - btnW - btnGap, btnH), TAC_BTN_PRIMARY))
            {
                ModelRenderer_TriggerInspect(mdlPath);
            }

            const char* hint = Loc("Кликните по оружию — осмотр, тяните ЛКМ — вращение, колёсико — зум.",
                                   "Click weapon to inspect, drag LMB to rotate, wheel to zoom.");
            ImGui::Dummy(ImVec2(1.0f, 1.0f * scale));
            ImVec2 hPos = ImGui::GetCursorScreenPos();
            float hW = ImGui::GetContentRegionAvail().x;
            ImGui::Dummy(ImVec2(hW, regFont->FontSize + 2.0f * scale));
            Tac_DrawTruncatedText(vdl, regFont, regFont->FontSize, hPos, hW, ImGui::GetColorU32(p.Muted), hint, nullptr);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, rowStart.y + splitH));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

static void DrawSubtab_Radar(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    bool bRadar = GetCVarBool("vh_radar_enable", true);

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HudRadarCard", Loc("Радар", "Radar"), colW, 0.0f))
        {
            if (Tac_Toggle(Loc("Включить радар", "Enable Radar"), &bRadar))
            {
                SetCVarBool("vh_radar_enable", bRadar);
                if (bRadar)
                    ExecCmd("hideradar");
            }

            if (bRadar)
            {
                DrawInterfaceDivider(scale);

                ImGui::TextColored(p.InkSoft, "%s", Loc("Стиль карты", "Map Style"));
                int rStyle = GetCVarInt("vh_radar_style", 0);
                if (rStyle < 0 || rStyle > 1) rStyle = 0;
                const char* rStyleLabels[2] = {
                    Loc("Текстуры (свет)", "Textured (Lit)"),
                    Loc("Такт. схема", "Tactical")
                };
                if (Tac_Segmented("##RadarStyleSwitch", &rStyle, rStyleLabels, 2, 26.0f))
                    SetCVarInt("vh_radar_style", rStyle);

                DrawInterfaceDivider(scale);

                ImGui::TextColored(p.InkSoft, "%s", Loc("Враги на радаре", "Enemy Visibility"));
                int rEnemies = GetCVarInt("vh_radar_enemies", 0);
                if (rEnemies < 0 || rEnemies > 2) rEnemies = 0;
                const char* rEnemyLabels[3] = {
                    Loc("Только PVS", "PVS Only"),
                    Loc("CS2 стиль", "CS2 Style"),
                    Loc("Все враги", "All Enemies")
                };
                if (Tac_Segmented("##RadarEnemyMode", &rEnemies, rEnemyLabels, 3, 26.0f))
                    SetCVarInt("vh_radar_enemies", rEnemies);
            }
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    float col2Bottom = rowStart.y;
    if (bRadar)
    {
        ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
        ImGui::BeginGroup();
        {
            if (Tac_BeginModuleCard("HudRadarLayoutCard", Loc("Вид и масштаб", "Appearance & Scale"), colW, 0.0f))
            {
                bool bRotate = GetCVarBool("vh_radar_rotate", true);
                if (Tac_Toggle(Loc("Вращать с камерой", "Rotate with Camera"), &bRotate))
                    SetCVarBool("vh_radar_rotate", bRotate);

                DrawInterfaceDivider(scale);

                int rAlphaPct = (int)roundf(GetCVarFloat("vh_radar_alpha", 0.85f) * 100.0f);
                if (rAlphaPct < 25) rAlphaPct = 25;
                if (rAlphaPct > 100) rAlphaPct = 100;
                if (Tac_SliderInt(Loc("Прозрачность", "Opacity"), &rAlphaPct, 25, 100, "%d%%"))
                    SetCVarFloat("vh_radar_alpha", (float)rAlphaPct / 100.0f);

                float rSize = GetCVarFloat("vh_radar_size", 120.0f);
                if (Tac_SliderFloat(Loc("Размер", "Size"), &rSize, 80.0f, 170.0f, "%.0f px"))
                    SetCVarFloat("vh_radar_size", rSize);

                float rZoom = GetCVarFloat("vh_radar_zoom", 1.15f);
                if (Tac_SliderFloat(Loc("Зум", "Zoom"), &rZoom, 0.5f, 2.5f, "%.2fx"))
                    SetCVarFloat("vh_radar_zoom", rZoom);
            }
            Tac_EndModuleCard();
        }
        ImGui::EndGroup();
        col2Bottom = ImGui::GetItemRectMax().y;
    }

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

static void DrawSubtab_KillfeedAndReport(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HudKillfeedCard", Loc("Стилизованный киллфид Valorant", "Stylized Valorant Killfeed"), colW, 0.0f))
        {
            ImGui::TextColored(p.InkSoft, "%s", Loc("Оповещения об убийствах в правом верхнем углу", "Top-right corner elimination feed"));

            bool bKf = GetCVarBool("vh_killfeed", true);
            if (Tac_Toggle(Loc("Стилизованный киллфид", "Stylized Killfeed"), &bKf))
                SetCVarBool("vh_killfeed", bKf);

            bool bAv = GetCVarBool("vh_killfeed_avatars", true);
            if (Tac_Toggle(Loc("Аватары Steam профилей", "Steam Profile Avatars"), &bAv))
                SetCVarBool("vh_killfeed_avatars", bAv);

            bool bStr = GetCVarBool("vh_killfeed_streaks", true);
            if (Tac_Toggle(Loc("Серии убийств (Streaks)", "Kill Streaks"), &bStr))
                SetCVarBool("vh_killfeed_streaks", bStr);

            bool bMe = GetCVarBool("vh_killfeed_me_name", true);
            if (Tac_Toggle(Loc("Выделение своих фрагов", "Highlight Own Frags"), &bMe))
                SetCVarBool("vh_killfeed_me_name", bMe);

            bool bPvpHl = GetCVarBool("vh_killfeed_pvp_highlight", true);
            if (Tac_Toggle(Loc("Подсветка PvP (игрок vs игрок)", "PvP Highlight (Human vs Human)"), &bPvpHl))
                SetCVarBool("vh_killfeed_pvp_highlight", bPvpHl);

            DrawInterfaceDivider(scale);

            float kfTime = GetCVarFloat("vh_killfeed_time", 5.0f);
            if (Tac_SliderFloat(Loc("Длительность киллфида", "Killfeed Duration"), &kfTime, 1.5f, 12.0f, Loc("%.1f сек", "%.1f s")))
                SetCVarFloat("vh_killfeed_time", kfTime);

            const char* kfPresetLabels[4] = {
                Loc("2.0 сек##kf", "2.0s##kf"),
                Loc("3.5 сек##kf", "3.5s##kf"),
                Loc("5.0 сек##kf", "5.0s##kf"),
                Loc("7.0 сек##kf", "7.0s##kf")
            };
            const float kfPresetVals[4] = { 2.0f, 3.5f, 5.0f, 7.0f };
            int kfIdx = -1;
            for (int i = 0; i < 4; ++i)
            {
                if (fabsf(kfTime - kfPresetVals[i]) < 0.05f)
                {
                    kfIdx = i;
                    break;
                }
            }
            if (Tac_PresetGrid("##KfTimePresets", &kfIdx, kfPresetLabels, 4, 4, 24.0f))
            {
                if (kfIdx >= 0 && kfIdx < 4)
                    SetCVarFloat("vh_killfeed_time", kfPresetVals[kfIdx]);
            }

            int kfMax = GetCVarInt("vh_killfeed_max", 5);
            if (Tac_SliderInt(Loc("Максимум строк (Max Rows)", "Max Visible Rows"), &kfMax, 1, 10, "%d"))
                SetCVarInt("vh_killfeed_max", kfMax);

            int kfAlpha = GetCVarInt("vh_killfeed_alpha", 210);
            if (Tac_SliderInt(Loc("Прозрачность фона", "Backdrop Alpha"), &kfAlpha, 50, 255, "%d"))
                SetCVarInt("vh_killfeed_alpha", kfAlpha);

            DrawInterfaceDivider(scale);

            float cardAvailW = ImGui::GetContentRegionAvail().x;
            float btnW = floorf(cardAvailW * 0.48f);
            float btnGap = ImMax(4.0f * scale, cardAvailW - btnW * 2.0f);
            if (Tac_Button(Loc("Тест: Фраг", "Test: Single Frag"), ImVec2(btnW, 28.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("vh_test_kill");
            ImGui::SameLine(0.0f, btnGap);
            if (Tac_Button(Loc("Тест: Серия IV", "Test: Streak IV"), ImVec2(btnW, 28.0f * scale), TAC_BTN_PRIMARY))
                ExecCmd("vh_test_kill_streak");
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
            if (Tac_Button(Loc("Тест: PvP (огонь)", "Test: PvP (Fire)"), ImVec2(-1, 28.0f * scale), TAC_BTN_PRIMARY))
                ExecCmd("vh_test_kill_pvp");
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HudCombatReportCard", Loc("Сводка после смерти (Combat Report)", "Combat Report (Post-Mortem)"), colW, 0.0f))
        {
            ImGui::TextColored(p.InkSoft, "%s", Loc("Плашка урона и инфо об убийце по центру экрана", "Damage card & killer summary in screen center"));

            bool bCr = GetCVarBool("vh_combatreport", true);
            if (Tac_Toggle(Loc("Включить Combat Report", "Enable Combat Report"), &bCr))
                SetCVarBool("vh_combatreport", bCr);

            bool bCrHp = GetCVarBool("vh_combatreport_show_enemy_hp", true);
            if (Tac_Toggle(Loc("HP и броня противника", "Show Enemy HP & Armor"), &bCrHp))
                SetCVarBool("vh_combatreport_show_enemy_hp", bCrHp);

            DrawInterfaceDivider(scale);

            float crTime = GetCVarFloat("vh_combatreport_time", 6.0f);
            if (Tac_SliderFloat(Loc("Длительность плашки смерти", "Death Card Duration"), &crTime, 1.5f, 15.0f, Loc("%.1f сек", "%.1f s")))
                SetCVarFloat("vh_combatreport_time", crTime);

            const char* crPresetLabels[5] = {
                Loc("2 с##cr", "2s##cr"),
                Loc("4 с##cr", "4s##cr"),
                Loc("6 с##cr", "6s##cr"),
                Loc("8 с##cr", "8s##cr"),
                Loc("10 с##cr", "10s##cr")
            };
            const float crPresetVals[5] = { 2.0f, 4.0f, 6.0f, 8.0f, 10.0f };
            int crIdx = -1;
            for (int i = 0; i < 5; ++i)
            {
                if (fabsf(crTime - crPresetVals[i]) < 0.05f)
                {
                    crIdx = i;
                    break;
                }
            }
            if (Tac_PresetGrid("##CrTimePresets", &crIdx, crPresetLabels, 5, 5, 24.0f))
            {
                if (crIdx >= 0 && crIdx < 5)
                    SetCVarFloat("vh_combatreport_time", crPresetVals[crIdx]);
            }

            float crY = GetCVarFloat("vh_combatreport_pos_y", 0.0f);
            if (Tac_SliderFloat(Loc("Смещение по высоте (Y)", "Vertical Offset (Y)"), &crY, -200.0f, 200.0f, "%.0f px"))
                SetCVarFloat("vh_combatreport_pos_y", crY);

            DrawInterfaceDivider(scale);

            if (Tac_Button(Loc("Тест карточки Combat Report", "Test Combat Report Card"), ImVec2(-1, 28.0f * scale), TAC_BTN_PRIMARY))
                ExecCmd("vh_test_report");
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

static void DrawSubtab_Frametime(float scale)
{
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("FtGeneralCard", Loc("Монитор производительности", "Frametime Graph Monitor"), colW, 0.0f))
        {
            bool bFt = GetCVarBool("ft_enable", true);
            if (Tac_Toggle(Loc("Включить монитор фреймтайма", "Enable Frametime Monitor"), &bFt))
                SetCVarBool("ft_enable", bFt);

            const char* modes[2] = {
                Loc("График FPS", "FPS Graph"),
                Loc("Задержка кадра (Frametime ms)", "Frametime Latency (ms)")
            };
            int curMode = GetCVarInt("ft_mode", 0);
            if (curMode < 0) curMode = 0;
            if (curMode > 1) curMode = 1;
            if (Tac_Combo(Loc("Режим графика", "Graph Mode"), &curMode, modes, 2))
                SetCVarInt("ft_mode", curMode);

            const char* cmodes[2] = {
                Loc("Адаптивный (Зелёный -> Красный)", "Adaptive (Green -> Red)"),
                "CS2 Cyan"
            };
            int curCMode = GetCVarInt("ft_color_mode", 0);
            if (curCMode < 0) curCMode = 0;
            if (curCMode > 1) curCMode = 1;
            if (Tac_Combo(Loc("Цвет графика", "Graph Color"), &curCMode, cmodes, 2))
                SetCVarInt("ft_color_mode", curCMode);

            int width = GetCVarInt("ft_width", 320);
            if (Tac_SliderInt(Loc("Ширина графика", "Graph Width"), &width, 150, 600, "%d px"))
                SetCVarInt("ft_width", width);

            int height = GetCVarInt("ft_height", 85);
            if (Tac_SliderInt(Loc("Высота графика", "Graph Height"), &height, 40, 200, "%d px"))
                SetCVarInt("ft_height", height);

            int bgA = GetCVarInt("ft_bg_alpha", 120);
            if (Tac_SliderInt(Loc("Прозрачность подложки стекла", "Glass Backdrop Alpha"), &bgA, 0, 255, "%d"))
                SetCVarInt("ft_bg_alpha", bgA);

            bool bTxt = GetCVarBool("ft_show_text", true);
            if (Tac_Toggle(Loc("Текстовая инфо-строка", "Text Info Overlay"), &bTxt))
                SetCVarBool("ft_show_text", bTxt);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("FtLayoutCard", Loc("Позиция, шкала и лимиты FPS", "Position, Scale & FPS Limits"), colW, 0.0f))
        {
            int marginX = GetCVarInt("ft_margin_x", 16);
            if (Tac_SliderInt(Loc("Отступ от края (X)", "Horizontal Margin (X)"), &marginX, 0, 200, "%d px"))
                SetCVarInt("ft_margin_x", marginX);

            int marginY = GetCVarInt("ft_margin_y", 16);
            if (Tac_SliderInt(Loc("Отступ от края (Y)", "Vertical Margin (Y)"), &marginY, 0, 200, "%d px"))
                SetCVarInt("ft_margin_y", marginY);

            float lineThick = GetCVarFloat("ft_line_thick", 1.8f);
            if (Tac_SliderFloat(Loc("Толщина линии графика", "Graph Line Thickness"), &lineThick, 0.5f, 4.0f, "%.1f px"))
                SetCVarFloat("ft_line_thick", lineThick);

            bool bTargetLines = GetCVarBool("ft_show_target_lines", true);
            if (Tac_Toggle(Loc("Целевые линии шкалы (100/60/30)", "Target Scale Lines (100/60/30)"), &bTargetLines))
                SetCVarBool("ft_show_target_lines", bTargetLines);

            DrawInterfaceDivider(scale);

            int maxFps = GetCVarInt("ft_max_fps", 0);
            if (Tac_SliderInt(Loc("Верх шкалы Max FPS (0 = авто)", "Max FPS Ceiling (0 = auto)"), &maxFps, 0, 500, "%d FPS"))
                SetCVarInt("ft_max_fps", maxFps);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "0 = автоматически брать fps_max из игры, либо задайте вручную (100, 144, 240, 300).",
                    "0 = auto-detect from engine fps_max, or set manually (100, 144, 240, 300)."));

            int minFps = GetCVarInt("ft_min_fps", 0);
            if (Tac_SliderInt(Loc("Низ шкалы Min FPS", "Min FPS Floor"), &minFps, 0, 200, "%d FPS"))
                SetCVarInt("ft_min_fps", minFps);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

void DrawTab_Interface(float scale)
{
    const char* subTabs[4] = {
        Loc("HUD и Голограмма", "HUD & Hologram"),
        Loc("Радар", "Radar"),
        Loc("Киллфид и Отчёт", "Killfeed & Report"),
        Loc("Фреймтайм", "Frametime")
    };
    Tac_Segmented("##InterfaceSubTabs", &s_iSubTabInterface, subTabs, 4, 28.0f);
    ImGui::Spacing();

    switch (s_iSubTabInterface)
    {
    case 0: DrawSubtab_HudAndHologram(scale); break;
    case 1: DrawSubtab_Radar(scale); break;
    case 2: DrawSubtab_KillfeedAndReport(scale); break;
    case 3: DrawSubtab_Frametime(scale); break;
    default: s_iSubTabInterface = 0; DrawSubtab_HudAndHologram(scale); break;
    }
}
