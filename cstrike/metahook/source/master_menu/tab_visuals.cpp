#include "tab_visuals.h"
#include "gui_common.h"
#include "master_menu.h"
#include "master_menu_gui.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "player_preview.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>

static int s_iSubTabVisuals = 0;

static void FormatVKDisplay(int vk, char* outBuf, size_t bufSize)
{
    if (vk > 0)
    {
        char gsBuf[32] = { 0 };
        const char* gsKey = VirtualKeyToGoldSrcKey(vk, gsBuf, sizeof(gsBuf));
        FormatKeyDisplay(gsKey, outBuf, bufSize);
    }
    else
    {
        FormatKeyDisplay("", outBuf, bufSize);
    }
}

void DrawTab_Visuals(float scale, HWND hGameWnd, bool* pbWaitingTPKey, bool* pbWaitingSwapKey)
{
    const char* subTabs[] = {
        "Player ESP",
        "Chams / Glow",
        Loc("3-е лицо и FOV", "3rd Person & FOV")
    };
    Tac_Segmented("##vis_subtabs", &s_iSubTabVisuals, subTabs, 3, 28.0f);
    ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

    // Pinned, non-scrolling X-Ray Target Filter bar (applies to Player ESP and Chams / Glow)
    if (s_iSubTabVisuals == 0 || s_iSubTabVisuals == 1)
    {
        const TacPalette& p = MasterTheme_GetPalette();
        bool bHumansOnly = GetCVarBool("spec_xray_humans_only", false);

        float barW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float barH = 44.0f * scale;
        float rounding = 2.0f * scale;
        ImVec2 barPos = ImGui::GetCursorScreenPos();
        ImVec2 barMax(barPos.x + barW, barPos.y + barH);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Hard offset drop shadow (matches Tac_EndModuleCard)
        float shOff = 3.0f * scale;
        dl->AddRectFilled(
            ImVec2(barPos.x + shOff, barPos.y + shOff),
            ImVec2(barMax.x + shOff, barMax.y + shOff),
            ImGui::ColorConvertFloat4ToU32(p.ShadowHard),
            rounding);

        // Panel background + subtle accent tint wash when active
        dl->AddRectFilled(barPos, barMax, ImGui::ColorConvertFloat4ToU32(p.Panel), rounding);
        if (bHumansOnly)
        {
            ImVec4 tint = p.Accent;
            tint.w = MasterTheme_IsDark() ? 0.10f : 0.08f;
            dl->AddRectFilled(barPos, barMax, ImGui::ColorConvertFloat4ToU32(tint), rounding);
        }

        // Crisp border & left accent indicator strip
        ImU32 borderCol = ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.BorderInk);
        ImU32 stripCol  = ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.Muted);
        dl->AddRect(barPos, barMax, borderCol, rounding, 0, bHumansOnly ? 1.8f : 1.5f);
        dl->AddRectFilled(barPos, ImVec2(barPos.x + 4.0f * scale, barMax.y), stripCol);

        // 1px top inner bevel
        dl->AddLine(
            ImVec2(barPos.x + 4.0f * scale, barPos.y + 1.0f),
            ImVec2(barMax.x - 1.0f, barPos.y + 1.0f),
            ImGui::ColorConvertFloat4ToU32(p.Bevel), 1.0f);

        // Right-aligned segmented switch
        float padR = 10.0f * scale;
        float segW = barW * 0.38f;
        if (segW < 220.0f * scale) segW = 220.0f * scale;
        if (segW > 290.0f * scale) segW = 290.0f * scale;
        if (segW > barW * 0.56f) segW = ImMax(1.0f, barW * 0.56f);
        float segH = 26.0f;
        float segX = barMax.x - padR - segW;
        float segY = barPos.y + (barH - segH * scale) * 0.5f;

        // Left text stack (title + concise status hint)
        float textX = barPos.x + 14.0f * scale;
        float maxTextW = ImMax(1.0f, segX - textX - 14.0f * scale);

        ImFont* boldFont = MasterTheme_GetFontBold();
        if (!boldFont) boldFont = ImGui::GetFont();
        ImFont* regFont = MasterTheme_GetFontRegular();
        if (!regFont) regFont = ImGui::GetFont();

        const char* titleTxt = Loc("ФИЛЬТР ЦЕЛЕЙ X-RAY", "X-RAY TARGET FILTER");
        const char* descTxt = bHumansOnly
            ? Loc("Боксы, скелет, лучи и Glow скрыты на ботах", "Boxes, skeleton, rays & Glow hidden on bots")
            : Loc("X-Ray и Glow отображаются на людях и ботах", "X-Ray & Glow shown on humans and bots");

        float titleY = barPos.y + 6.0f * scale;
        float descY  = barPos.y + 24.0f * scale;
        float titleSize = boldFont->FontSize;
        float descSize  = ImMin(regFont->FontSize, 12.5f * scale);

        Tac_DrawTruncatedText(
            dl, boldFont, titleSize,
            ImVec2(textX, titleY), maxTextW,
            ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.Ink),
            titleTxt);

        Tac_DrawTruncatedText(
            dl, regFont, descSize,
            ImVec2(textX, descY), maxTextW,
            ImGui::ColorConvertFloat4ToU32(p.InkSoft),
            descTxt);

        // Place segmented switch inside the bar with zero child padding
        ImGui::SetCursorScreenPos(ImVec2(segX, segY));
        int filterIdx = bHumansOnly ? 1 : 0;
        const char* filterItems[] = {
            Loc("ВСЕ", "ALL"),
            Loc("ТОЛЬКО ЛЮДИ", "HUMANS ONLY")
        };
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("##xray_target_filter_seg", ImVec2(segW, segH * scale), false,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground))
        {
            if (Tac_Segmented("##xray_humans_only_seg", &filterIdx, filterItems, 2, segH))
            {
                SetCVarBool("spec_xray_humans_only", (filterIdx == 1));
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);

        // Advance layout cursor cleanly below the banner + shadow
        ImGui::SetCursorScreenPos(ImVec2(barPos.x, barMax.y + 8.0f * scale));
        ImGui::Dummy(ImVec2(barW, 1.0f));
    }

    float wsW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float availH = ImMax(1.0f, ImGui::GetContentRegionAvail().y);
    float gapW = 14.0f * scale;
    float leftW = floorf(wsW * 0.56f);
    float rightW = ImMax(1.0f, wsW - leftW - gapW);

    // -------------------------------------------------------------------------
    // LEFT COLUMN: Settings (smooth mousewheel scroll, no visible scrollbar)
    // -------------------------------------------------------------------------
    ImGui::BeginChild("VisualsSettingsCol", ImVec2(leftW, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        float cardW = ImMax(1.0f, ImGui::GetContentRegionAvail().x - 4.0f * scale);

        if (s_iSubTabVisuals == 0) // Player ESP
        {
            if (Tac_BeginModuleCard("vis_boxes", Loc("X-Ray и Боксы", "Master & Boxes"), cardW, 0.0f))
            {
                bool bXray = GetCVarBool("spec_xray", true);
                if (Tac_Toggle(Loc("Включить X-Ray (ESP)", "Enable X-Ray (ESP)"), &bXray))
                    SetCVarInt("spec_xray", bXray ? 1 : 0);

                bool bPvs = GetCVarBool("spec_xray_unblock_pvs", true);
                if (Tac_Toggle(Loc("Обход PVS (сквозь стены)", "Bypass PVS (Through Walls)"), &bPvs))
                    SetCVarBool("spec_xray_unblock_pvs", bPvs);

                bool bBox = GetCVarBool("spec_xray_box", true);
                if (Tac_Toggle(Loc("Отображать боксы игроков", "Show Player Boxes"), &bBox))
                    SetCVarBool("spec_xray_box", bBox);

                const char* boxStyles[] = {
                    Loc("3D Куб", "3D Box"),
                    Loc("Уголки CS2", "CS2 Corners"),
                    Loc("2D Прямоугольник", "2D Rectangle"),
                    Loc("Неоновые углы", "Neon Glowing Corners")
                };
                int bStyle = GetCVarInt("spec_xray_box_style", 1);
                if (bStyle < 0 || bStyle > 3) bStyle = 1;
                if (Tac_Combo(Loc("Стиль бокса", "Box Style"), &bStyle, boxStyles, 4))
                    SetCVarInt("spec_xray_box_style", bStyle);

                int cLen = GetCVarInt("spec_xray_corner_len", 28);
                if (Tac_SliderInt(Loc("Длина уголков", "Corner Length"), &cLen, 15, 50, "%d %%"))
                    SetCVarInt("spec_xray_corner_len", cLen);

                float thick = GetCVarFloat("spec_xray_thickness", 1.6f);
                if (Tac_SliderFloat(Loc("Толщина линий бокса", "Box Line Thickness"), &thick, 0.4f, 4.0f, "%.1f px", 0.1f))
                    SetCVarFloat("spec_xray_thickness", thick);

                int fillA = GetCVarInt("spec_xray_fill", 15);
                if (Tac_SliderInt(Loc("Заливка бокса (Alpha)", "Box Fill Alpha"), &fillA, 0, 80, "%d"))
                    SetCVarInt("spec_xray_fill", fillA);
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("vis_skel", Loc("Скелет и Голова", "Skeleton & Head"), cardW, 0.0f))
            {
                bool bSkel = GetCVarBool("spec_xray_skeleton", true);
                if (Tac_Toggle(Loc("Скелет игроков", "Player Skeleton"), &bSkel))
                    SetCVarBool("spec_xray_skeleton", bSkel);

                float skelThick = GetCVarFloat("spec_xray_skeleton_thick", 1.2f);
                if (Tac_SliderFloat(Loc("Толщина костей скелета", "Bone Thickness"), &skelThick, 0.3f, 3.0f, "%.1f px", 0.1f))
                    SetCVarFloat("spec_xray_skeleton_thick", skelThick);

                int skelAlpha = GetCVarInt("spec_xray_skeleton_alpha", 220);
                if (Tac_SliderInt(Loc("Прозрачность скелета", "Skeleton Opacity"), &skelAlpha, 20, 255, "%d"))
                    SetCVarInt("spec_xray_skeleton_alpha", skelAlpha);

                const char* headModes[] = {
                    Loc("Выкл", "Off"),
                    Loc("Хитбокс + Свечение", "Hitbox + Glow"),
                    Loc("Только хитбокс", "Hitbox Only"),
                    Loc("Только свечение", "Glow Only"),
                    Loc("Точка в центр", "Center Dot")
                };
                int headM = GetCVarInt("spec_xray_head", 1);
                if (headM < 0 || headM > 4) headM = 1;
                if (Tac_Combo(Loc("Хитбокс головы", "Head Hitbox"), &headM, headModes, 5))
                    SetCVarInt("spec_xray_head", headM);

                bool bHeadCol = GetCVarBool("spec_xray_head_custom_color", false);
                if (Tac_Toggle(Loc("Кастомный цвет хитбокса головы", "Custom Head Hitbox Color"), &bHeadCol))
                    SetCVarBool("spec_xray_head_custom_color", bHeadCol);

                if (bHeadCol)
                {
                    float headCol[3];
                    GetCVarColor("spec_xray_head_color", headCol, 1.0f, 0.0f, 0.0f);
                    if (Tac_ColorPicker(Loc("Цвет головы##head_col", "Head Color##head_col"), headCol))
                        SetCVarColor("spec_xray_head_color", headCol);
                }
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("vis_ind", Loc("Индикаторы и Лучи", "Indicators & Tracers"), cardW, 0.0f))
            {
                bool bName = GetCVarBool("spec_xray_name", true);
                if (Tac_Toggle(Loc("Имя игрока над головой", "Player Name Overhead"), &bName))
                    SetCVarBool("spec_xray_name", bName);

                bool bAvatar = GetCVarBool("spec_xray_avatar", true);
                if (Tac_Toggle(Loc("Аватарка Steam в плашке", "Steam Avatar in Badge"), &bAvatar))
                    SetCVarBool("spec_xray_avatar", bAvatar);

                const char* badgeStyles[] = {
                    "CS2 Modern",
                    Loc("Минималистичный", "Minimal"),
                    Loc("Тёмный", "Dark")
                };
                int curBadge = GetCVarInt("spec_xray_badge_style", 0);
                if (curBadge < 0 || curBadge > 2) curBadge = 0;
                if (Tac_Combo(Loc("Стиль плашки имени", "Name Badge Style"), &curBadge, badgeStyles, 3))
                    SetCVarInt("spec_xray_badge_style", curBadge);

                const char* hpModes[] = {
                    Loc("Выкл", "Off"),
                    Loc("Полоска здоровья слева", "Health Bar (Left)"),
                    Loc("Вертикальная заливка бокса", "Vertical Box Fill"),
                    Loc("Оба варианта", "Both Modes")
                };
                int curHp = GetCVarInt("spec_xray_health", 1);
                if (curHp < 0 || curHp > 3) curHp = 1;
                if (Tac_Combo(Loc("Индикатор здоровья (HP)", "Health (HP) Indicator"), &curHp, hpModes, 4))
                    SetCVarInt("spec_xray_health", curHp);

                if (curHp == 2 || curHp == 3)
                {
                    int fillAlpha = GetCVarInt("spec_xray_hp_fill_alpha", 25);
                    if (Tac_SliderInt(Loc("Прозрачность заливки HP", "HP Fill Opacity"), &fillAlpha, 5, 80, "%d%%"))
                        SetCVarInt("spec_xray_hp_fill_alpha", fillAlpha);
                }

                bool bHpNum = GetCVarBool("spec_xray_health_num", true);
                if (Tac_Toggle(Loc("Числовое значение HP", "Numeric HP Value"), &bHpNum))
                    SetCVarBool("spec_xray_health_num", bHpNum);

                bool bDist = GetCVarBool("spec_xray_distance", true);
                if (Tac_Toggle(Loc("Дистанция до цели", "Target Distance"), &bDist))
                    SetCVarBool("spec_xray_distance", bDist);

                bool bSight = GetCVarBool("spec_xray_sight_line", true);
                if (Tac_Toggle(Loc("3D-луч взгляда (Sight Line)", "3D Sight Line"), &bSight))
                    SetCVarBool("spec_xray_sight_line", bSight);

                bool bSnap = GetCVarBool("spec_xray_snaplines", false);
                if (Tac_Toggle(Loc("Линии к игрокам (Snaplines)", "Screen Snaplines"), &bSnap))
                    SetCVarBool("spec_xray_snaplines", bSnap);

                bool bRays = GetCVarBool("spec_xray_rays", true);
                if (Tac_Toggle(Loc("Динамические лучи к врагам", "Enemy Tracer Rays"), &bRays))
                    SetCVarBool("spec_xray_rays", bRays);

                bool bTeamRays = GetCVarBool("spec_xray_team_rays", false);
                if (Tac_Toggle(Loc("Лучи видимости к союзникам", "Teammate Tracer Rays"), &bTeamRays))
                    SetCVarBool("spec_xray_team_rays", bTeamRays);

                bool bHumanPink = GetCVarBool("spec_xray_rays_human_pink", false);
                if (Tac_Toggle(Loc("Розовые лучи для реальных игроков", "Pink Rays for Human Players"), &bHumanPink))
                    SetCVarBool("spec_xray_rays_human_pink", bHumanPink);
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("vis_colors", Loc("Цвета и Дистанция", "Colors & Fade"), cardW, 0.0f))
            {
                bool bCom = GetCVarBool("spec_xray_common_color", false);
                if (Tac_Toggle(Loc("Единый цвет для обеих команд", "Universal Color (No T / CT Split)"), &bCom))
                    SetCVarBool("spec_xray_common_color", bCom);

                if (bCom)
                {
                    float comCol[3];
                    GetCVarColor("spec_xray_color", comCol, 1.0f, 1.0f, 1.0f);
                    if (Tac_ColorPicker(Loc("Цвет боксов и скелета##com_col", "Box & Skeleton Color##com_col"), comCol))
                        SetCVarColor("spec_xray_color", comCol);
                }
                else
                {
                    float tCol[3];
                    GetCVarColor("spec_xray_t_color", tCol, 0.92f, 0.49f, 0.14f);
                    if (Tac_ColorPicker(Loc("Террористы (T)##t_col", "Terrorists (T)##t_col"), tCol))
                        SetCVarColor("spec_xray_t_color", tCol);

                    float ctCol[3];
                    GetCVarColor("spec_xray_ct_color", ctCol, 0.18f, 0.61f, 0.96f);
                    if (Tac_ColorPicker(Loc("Спецназ (CT)##ct_col", "Counter-Terrorists (CT)##ct_col"), ctCol))
                        SetCVarColor("spec_xray_ct_color", ctCol);
                }

                int alpha = GetCVarInt("spec_xray_alpha", 200);
                if (Tac_SliderInt(Loc("Общая непрозрачность ESP", "Overall ESP Opacity"), &alpha, 30, 255, "%d"))
                    SetCVarInt("spec_xray_alpha", alpha);

                int fadeDist = GetCVarInt("spec_xray_fade_dist", 180);
                if (Tac_SliderInt(Loc("Дистанция затухания", "Fade Distance"), &fadeDist, 0, 200,
                                  fadeDist == 0 ? Loc("Выкл", "Off") : Loc("%d м", "%d m")))
                    SetCVarInt("spec_xray_fade_dist", fadeDist);
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
        else if (s_iSubTabVisuals == 1) // Chams / Glow
        {
            if (Tac_BeginModuleCard("vis_glow", Loc("Свечение моделей", "Player Chams & Glow"), cardW, 0.0f))
            {
                bool bGlow = GetCVarBool("spec_xray_glow", true);
                if (Tac_Toggle(Loc("Включить свечение (Chams / Glow)", "Enable Player Glow (Chams / Glow)"), &bGlow))
                    SetCVarBool("spec_xray_glow", bGlow);

                const char* wallModes[] = {
                    Loc("Только при прямой видимости (Vis Only)", "Visible Only (Vis Only)"),
                    Loc("Сквозь стены (X-Ray / ESP)", "Through Walls (X-Ray / ESP)"),
                    Loc("Двухцветный (Видимый / За стеной)", "Two-Tone (Visible / Occluded)")
                };
                int curWallMode = GetCVarInt("spec_xray_glow_wall", 0);
                if (curWallMode < 0 || curWallMode > 2) curWallMode = 0;
                if (Tac_Combo(Loc("Режим видимости", "Visibility Mode"), &curWallMode, wallModes, 3))
                {
                    SetCVarInt("spec_xray_glow_wall", curWallMode);
                    SetCVarBool("spec_xray_glow_vis_only", (curWallMode == 0));
                }

                bool bVisOnly = GetCVarBool("spec_xray_glow_vis_only", false);
                if (Tac_Toggle(Loc("Скрывать свечение за стенами (Vis Only)", "Hide Glow Behind Walls (Vis Only)"), &bVisOnly))
                {
                    SetCVarBool("spec_xray_glow_vis_only", bVisOnly);
                    if (bVisOnly && curWallMode != 0)
                        SetCVarInt("spec_xray_glow_wall", 0);
                    else if (!bVisOnly && curWallMode == 0)
                        SetCVarInt("spec_xray_glow_wall", 1);
                }

                const char* gstyles[] = {
                    Loc("Контурная аура (Outline)", "Outline Aura"),
                    Loc("Оболочка модели (Model Shell)", "Model Shell"),
                    Loc("Полное сплошное свечение", "Full Solid Glow")
                };
                int curGStyle = GetCVarInt("spec_xray_glow_style", 1);
                if (curGStyle < 0 || curGStyle > 2) curGStyle = 1;
                if (Tac_Combo(Loc("Стиль свечения", "Glow Style"), &curGStyle, gstyles, 3))
                    SetCVarInt("spec_xray_glow_style", curGStyle);

                float gpow = GetCVarFloat("spec_xray_glow_power", 2.5f);
                if (Tac_SliderFloat(Loc("Интенсивность свечения", "Glow Intensity"), &gpow, 0.5f, 5.0f, "%.1fx", 0.1f))
                    SetCVarFloat("spec_xray_glow_power", gpow);

                bool bTeam = GetCVarBool("spec_xray_glow_team_col", true);
                if (Tac_Toggle(Loc("Цвета команд (T = Красный, CT = Синий)", "Inherit Team Colors (T / CT)"), &bTeam))
                {
                    SetCVarBool("spec_xray_glow_team_col", bTeam);
                    SetCVarBool("spec_xray_glow_team", bTeam);
                }

                if (!bTeam)
                {
                    float glowCol[3];
                    GetCVarColor("spec_xray_glow_color", glowCol, 1.0f, 0.18f, 0.18f);
                    if (Tac_ColorPicker(Loc("Цвет свечения##glow_col", "Custom Glow Color##glow_col"), glowCol))
                        SetCVarColor("spec_xray_glow_color", glowCol);
                }
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
        else // s_iSubTabVisuals == 2 (3rd Person & FOV)
        {
            if (Tac_BeginModuleCard("vis_fov", Loc("Угол обзора (FOV)", "Field of View"), cardW, 0.0f))
            {
                bool bCustomFov = GetCVarBool("spec_custom_fov", false);
                if (Tac_Toggle(Loc("Кастомный угол обзора (Custom FOV)", "Custom Field of View (FOV)"), &bCustomFov))
                {
                    SetCVarBool("spec_custom_fov", bCustomFov);
                    MasterMenu_ApplyCustomFOV();
                    MasterMenu_MarkDirty(true);
                }

                int fovVal = GetCVarInt("spec_custom_fov_value", 90);
                fovVal = 70 + ((fovVal - 70 + 2) / 5) * 5;
                fovVal = ImClamp(fovVal, 70, 150);

                if (!bCustomFov)
                    ImGui::BeginDisabled();

                if (Tac_SliderInt(Loc("Значение FOV", "FOV Value"), &fovVal, 70, 150, "%d°", 5))
                {
                    fovVal = ImClamp(fovVal, 70, 150);
                    SetCVarInt("spec_custom_fov_value", fovVal);
                    if (bCustomFov)
                        MasterMenu_ApplyCustomFOV();
                    MasterMenu_MarkDirty(true);
                }

                bool bLockVmFov = GetCVarBool("spec_custom_fov_lock_vm", false);
                if (Tac_Toggle(Loc("Не отдалять руки (FOV 90°)", "Lock Viewmodel Distance (90°)"), &bLockVmFov))
                {
                    SetCVarBool("spec_custom_fov_lock_vm", bLockVmFov);
                    MasterMenu_MarkDirty(true);
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("При высоком FOV руки и оружие остаются на стандартной дистанции (90°)",
                                                "Keep arms and weapon at standard distance (90°) at high FOV"));
                }

                if (!bCustomFov)
                    ImGui::EndDisabled();
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("vis_tp_cam", Loc("Камера 3-го лица", "Third-Person Camera"), cardW, 0.0f))
            {
                bool bTp = GetCVarBool("spec_tp", false);
                if (Tac_Toggle(Loc("Включить вид от 3-го лица", "Enable Third-Person View"), &bTp))
                    SetCVarBool("spec_tp", bTp);

                int tpKey = GetCVarInt("spec_tp_key", 69);
                char tpKeyDisp[64] = { 0 };
                if (tpKey > 0)
                    FormatVKDisplay(tpKey, tpKeyDisp, sizeof(tpKeyDisp));
                else if (g_ServerAbilities[5].boundKey[0])
                    FormatKeyDisplay(g_ServerAbilities[5].boundKey, tpKeyDisp, sizeof(tpKeyDisp));
                else
                    FormatKeyDisplay("", tpKeyDisp, sizeof(tpKeyDisp));
                bool bWaitingTP = (pbWaitingTPKey != nullptr) && *pbWaitingTPKey;
                bool bClearTP = false;
                if (Tac_KeybindRow("tp_toggle_key", Loc("Клавиша 3-го лица", "Third-Person Key"), tpKeyDisp, bWaitingTP, &bClearTP))
                {
                    if (pbWaitingTPKey) *pbWaitingTPKey = true;
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = false;
                }
                if (bClearTP)
                {
                    MasterMenu_SyncThirdPersonFromVK(0);
                }

                int swapKey = GetCVarInt("spec_tp_swap_key", 72);
                char swapKeyDisp[64] = { 0 };
                FormatVKDisplay(swapKey, swapKeyDisp, sizeof(swapKeyDisp));
                bool bWaitingSwap = (pbWaitingSwapKey != nullptr) && *pbWaitingSwapKey;
                bool bClearSwap = false;
                if (Tac_KeybindRow("tp_swap_key", Loc("Смена плеча", "Shoulder Swap Key"), swapKeyDisp, bWaitingSwap, &bClearSwap))
                {
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = true;
                    if (pbWaitingTPKey) *pbWaitingTPKey = false;
                }
                if (bClearSwap)
                {
                    SetCVarInt("spec_tp_swap_key", 0);
                    SetCVarInt("spec_tp_swap_key_mods", 0);
                }

                int dist = GetCVarInt("spec_tp_dist", 70);
                if (Tac_SliderInt(Loc("Дистанция камеры", "Camera Distance"), &dist, 30, 220, Loc("%d юн.", "%d u")))
                    SetCVarInt("spec_tp_dist", dist);

                int right = GetCVarInt("spec_tp_right", 14);
                if (Tac_SliderInt(Loc("Смещение плеча", "Shoulder Offset"), &right, 0, 60, Loc("%d юн.", "%d u")))
                    SetCVarInt("spec_tp_right", right);

                const char* shoulders[] = {
                    Loc("Правое плечо", "Right Shoulder"),
                    Loc("Левое плечо", "Left Shoulder"),
                    Loc("По центру", "Centered")
                };
                int shMode = GetCVarInt("spec_tp_shoulder", 0);
                if (shMode < 0 || shMode > 2) shMode = 0;
                if (Tac_Combo(Loc("Сторона плеча", "Shoulder Side"), &shMode, shoulders, 3))
                    SetCVarInt("spec_tp_shoulder", shMode);

                int up = GetCVarInt("spec_tp_up", 10);
                if (Tac_SliderInt(Loc("Высота камеры", "Camera Height"), &up, -25, 55, Loc("%d юн.", "%d u")))
                    SetCVarInt("spec_tp_up", up);

                bool bColl = GetCVarBool("spec_tp_collision", true);
                if (Tac_Toggle(Loc("Защита от коллизии со стенами", "Wall Collision Protection"), &bColl))
                    SetCVarBool("spec_tp_collision", bColl);

                bool bSmooth = GetCVarBool("spec_tp_smooth", true);
                if (Tac_Toggle(Loc("Плавная камера", "Smooth Camera Motion"), &bSmooth))
                    SetCVarBool("spec_tp_smooth", bSmooth);

                if (bSmooth)
                {
                    int spd = GetCVarInt("spec_tp_smooth_speed", 18);
                    if (Tac_SliderInt(Loc("Скорость сглаживания камеры", "Camera Smooth Speed"), &spd, 5, 40, "%d"))
                        SetCVarInt("spec_tp_smooth_speed", spd);
                }
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("vis_tp_shoot", Loc("Стрельба и Лазер", "Shooting & Laser"), cardW, 0.0f))
            {
                bool bConv = GetCVarBool("spec_tp_aim_converge", true);
                if (Tac_Toggle(Loc("Сведение параллакса (Aim Converge)", "Aim Convergence"), &bConv))
                    SetCVarBool("spec_tp_aim_converge", bConv);

                bool bScope = GetCVarBool("spec_tp_auto_scope", true);
                if (Tac_Toggle(Loc("Авто-1е лицо при зуме снайперки", "Auto-1st Person on Scope"), &bScope))
                    SetCVarBool("spec_tp_auto_scope", bScope);

                int mAlpha = GetCVarInt("spec_tp_model_alpha", 255);
                if (Tac_SliderInt(Loc("Прозрачность модели игрока", "Player Model Opacity"), &mAlpha, 20, 255, "%d"))
                    SetCVarInt("spec_tp_model_alpha", mAlpha);

                bool bCloseFade = GetCVarBool("spec_tp_close_fade", true);
                if (Tac_Toggle(Loc("Авто-прозрачность у стен", "Close-Wall Auto Fade"), &bCloseFade))
                    SetCVarBool("spec_tp_close_fade", bCloseFade);

                bool bPitch = GetCVarBool("spec_tp_pitch_anim", true);
                if (Tac_Toggle(Loc("Синхронизация наклона корпуса", "Vertical Torso Pitch Sync"), &bPitch))
                    SetCVarBool("spec_tp_pitch_anim", bPitch);

                const char* lasers[] = {
                    Loc("Выкл", "Off"),
                    Loc("3D Лазерный луч", "3D Laser Beam"),
                    Loc("Точка на стене", "Wall Impact Dot"),
                    Loc("Луч + Точка", "Beam + Impact Dot")
                };
                int curLaser = GetCVarInt("spec_tp_laser", 0);
                if (curLaser < 0 || curLaser > 3) curLaser = 0;
                if (Tac_Combo(Loc("Лазерный прицел ствола", "Barrel Laser Sight"), &curLaser, lasers, 4))
                    SetCVarInt("spec_tp_laser", curLaser);

                if (curLaser > 0)
                {
                    float laserCol[3];
                    GetCVarColor("spec_tp_laser_color", laserCol, 0.0f, 1.0f, 0.5f);
                    if (Tac_ColorPicker(Loc("Цвет лазера/точки##laser_col", "Laser / Dot Color##laser_col"), laserCol))
                        SetCVarColor("spec_tp_laser_color", laserCol);
                }
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, gapW);

    // -------------------------------------------------------------------------
    // RIGHT COLUMN: 3D Player Studio Preview
    // -------------------------------------------------------------------------
    ImGuiWindowFlags previewWinFlags = PlayerPreview_IsHovered() ? ImGuiWindowFlags_NoScrollWithMouse : 0;
    if (Tac_BeginModuleCard("player_preview", Loc("3D СТУДИЯ ИГРОКА", "3D PLAYER STUDIO"),
                            ImMax(1.0f, rightW - 4.0f * scale), ImMax(1.0f, availH - 4.0f * scale),
                            previewWinFlags))
    {
        ImVec2 innerAvail = ImGui::GetContentRegionAvail();
        PlayerPreview_Render(innerAvail.x, innerAvail.y, scale, hGameWnd);
    }
    Tac_EndModuleCard();
}
