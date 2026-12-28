#include "tab_interface.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>

static int s_iSubTabInterface = 0;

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

static void DrawSubtab_RibbonAndRadar(float scale)
{
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HudGeneralCard", Loc("Основные параметры HUD", "General HUD Parameters"), colW, 0.0f))
        {
            bool bEn = GetCVarBool("vh_enable", true);
            if (Tac_Toggle(Loc("Включить Valorant HUD", "Enable Valorant HUD"), &bEn))
                SetCVarBool("vh_enable", bEn);

            bool bHideDef = GetCVarBool("vh_hide_default", true);
            if (Tac_Toggle(Loc("Скрыть стандартный HUD CS 1.6", "Hide Default CS 1.6 HUD"), &bHideDef))
                SetCVarBool("vh_hide_default", bHideDef);

            bool bMenuOver = GetCVarBool("vh_menu_override", true);
            if (Tac_Toggle(Loc("Отображать меню AMXX/CSDM", "Display AMXX/CSDM Menus"), &bMenuOver))
                SetCVarBool("vh_menu_override", bMenuOver);

            bool bScoreboard = GetCVarBool("vh_scoreboard", true);
            if (Tac_Toggle(Loc("Таблица счёта Valorant (TAB)", "Valorant Scoreboard (TAB)"), &bScoreboard))
                SetCVarBool("vh_scoreboard", bScoreboard);

            bool bDmTopbar = GetCVarBool("vh_dm_topbar", true);
            if (Tac_Toggle(Loc("Полоса Deathmatch сверху", "Deathmatch Top Bar"), &bDmTopbar))
                SetCVarBool("vh_dm_topbar", bDmTopbar);

            bool bDmTimer = GetCVarBool("vh_dm_timer", true);
            if (Tac_Toggle(Loc("Таймер матча сверху", "Top Match Timer"), &bDmTimer))
                SetCVarBool("vh_dm_timer", bDmTimer);

            DrawInterfaceDivider(scale);

            float hudScale = GetCVarFloat("vh_scale", 1.0f);
            if (Tac_SliderFloat(Loc("Масштаб HUD", "HUD Scale"), &hudScale, 0.6f, 2.0f, "%.2fx"))
                SetCVarFloat("vh_scale", hudScale);

            const char* scaleLabels[3] = { "0.85x", "1.00x", "1.25x" };
            const float scaleVals[3] = { 0.85f, 1.00f, 1.25f };
            int scaleIdx = -1;
            for (int i = 0; i < 3; ++i)
            {
                if (fabsf(hudScale - scaleVals[i]) < 0.015f)
                {
                    scaleIdx = i;
                    break;
                }
            }
            if (Tac_PresetGrid("##HudScaleQuick", &scaleIdx, scaleLabels, 3, 3, 24.0f))
            {
                if (scaleIdx >= 0 && scaleIdx < 3)
                    SetCVarFloat("vh_scale", scaleVals[scaleIdx]);
            }

            float offX = GetCVarFloat("vh_ammo_offset_x", 0.0f);
            if (Tac_SliderFloat(Loc("Позиция правого блока (смещение X)", "Right Ammo Block Offset (X)"), &offX, 0.0f, 600.0f, "%.0f px"))
                SetCVarFloat("vh_ammo_offset_x", offX);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HudRadarCard", Loc("Круглый радар / Minimap", "Circular Radar / Minimap"), colW, 0.0f))
        {
            bool bMini = GetCVarBool("vh_minimap", true);
            if (Tac_Toggle(Loc("Круглый радар Valorant", "Valorant Circular Radar"), &bMini))
                SetCVarBool("vh_minimap", bMini);

            float miniSize = GetCVarFloat("vh_minimap_size", 115.0f);
            if (Tac_SliderFloat(Loc("Радиус радара", "Radar Radius"), &miniSize, 80.0f, 160.0f, "%.0f px"))
                SetCVarFloat("vh_minimap_size", miniSize);

            float miniZoom = GetCVarFloat("vh_minimap_zoom", 1.0f);
            if (Tac_SliderFloat(Loc("Зум карты", "Map Zoom"), &miniZoom, 0.5f, 2.5f, "%.1fx"))
                SetCVarFloat("vh_minimap_zoom", miniZoom);
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("HudPaletteCard", Loc("Цветовая палитра HUD", "HUD Color Palette"), colW, 0.0f))
        {
            float pr = GetCVarFloat("vh_pink_r", 255.0f);
            float pg = GetCVarFloat("vh_pink_g", 174.0f);
            float pb = GetCVarFloat("vh_pink_b", 201.0f);
            float pinkCol[3] = { pr / 255.0f, pg / 255.0f, pb / 255.0f };
            if (Tac_ColorPicker(Loc("Цвет ленты (Ribbon)", "Ribbon Color"), pinkCol, true))
            {
                SetCVarFloat("vh_pink_r", roundf(pinkCol[0] * 255.0f));
                SetCVarFloat("vh_pink_g", roundf(pinkCol[1] * 255.0f));
                SetCVarFloat("vh_pink_b", roundf(pinkCol[2] * 255.0f));
            }

            float ar = GetCVarFloat("vh_accent_r", 0.0f);
            float ag = GetCVarFloat("vh_accent_g", 245.0f);
            float ab = GetCVarFloat("vh_accent_b", 212.0f);
            float accentCol[3] = { ar / 255.0f, ag / 255.0f, ab / 255.0f };
            if (Tac_ColorPicker(Loc("Акцент здоровья (Accent)", "Health Accent Color"), accentCol, true))
            {
                SetCVarFloat("vh_accent_r", roundf(accentCol[0] * 255.0f));
                SetCVarFloat("vh_accent_g", roundf(accentCol[1] * 255.0f));
                SetCVarFloat("vh_accent_b", roundf(accentCol[2] * 255.0f));
            }

            DrawInterfaceDivider(scale);

            const char* themeNames[3] = { "Candy Pink", "Cherry Blossom", "Soft Violet" };
            int themeIdx = -1;
            if (fabsf(pr - 255.0f) < 2.0f && fabsf(pg - 174.0f) < 2.0f && fabsf(pb - 201.0f) < 2.0f)
                themeIdx = 0;
            else if (fabsf(pr - 255.0f) < 2.0f && fabsf(pg - 140.0f) < 2.0f && fabsf(pb - 180.0f) < 2.0f)
                themeIdx = 1;
            else if (fabsf(pr - 220.0f) < 2.0f && fabsf(pg - 160.0f) < 2.0f && fabsf(pb - 255.0f) < 2.0f)
                themeIdx = 2;

            if (Tac_PresetGrid("##HudThemePresets", &themeIdx, themeNames, 3, 3, 26.0f))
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
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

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

static void DrawSubtab_WeaponHologram(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HoloGeneralCard", Loc("Голограмма на оружии (3D HUD)", "Weapon 3D Hologram HUD"), colW, 0.0f))
        {
            bool bEn = GetCVarBool("vh_holo_enable", true);
            if (Tac_Toggle(Loc("Включить 3D голограмму на оружии", "Enable 3D Weapon Hologram"), &bEn))
                SetCVarBool("vh_holo_enable", bEn);

            bool bHideBottom = GetCVarBool("vh_holo_hide_bottom", true);
            if (Tac_Toggle(Loc("Скрывать нижние HP и патроны", "Auto-hide Bottom HP & Ammo"), &bHideBottom))
                SetCVarBool("vh_holo_hide_bottom", bHideBottom);

            bool bDepth = GetCVarBool("vh_holo_depth_test", true);
            if (Tac_Toggle(Loc("3D перекрытие руками и оружием", "3D Depth Occlusion by Weapon"), &bDepth))
                SetCVarBool("vh_holo_depth_test", bDepth);

            bool bLow = GetCVarBool("vh_holo_low_alert", true);
            if (Tac_Toggle(Loc("Подсветка низких HP и патронов", "Low HP / Ammo Alert Color"), &bLow))
                SetCVarBool("vh_holo_low_alert", bLow);

            DrawInterfaceDivider(scale);

            ImGui::TextColored(p.InkSoft, "%s", Loc("Режим привязки к кости оружия", "Weapon Bone Tracking Mode"));
            int followMode = GetCVarInt("vh_holo_follow_mode", 0);
            const char* modeLabels[2] = {
                Loc("Жёстко 1:1", "Rigid 1:1"),
                Loc("Плавный крен", "Soft Roll")
            };
            if (Tac_Segmented("##HoloFollowMode", &followMode, modeLabels, 2, 26.0f))
                SetCVarInt("vh_holo_follow_mode", followMode);

            DrawInterfaceDivider(scale);

            ImGui::TextColored(p.InkSoft, "%s", Loc("Отображаемые блоки", "Visible Stats"));
            bool bAmmo = GetCVarBool("vh_holo_show_ammo", true);
            if (Tac_Toggle(Loc("Патроны (магазин / резерв)", "Ammo (Clip / Reserve)"), &bAmmo))
                SetCVarBool("vh_holo_show_ammo", bAmmo);

            bool bHP = GetCVarBool("vh_holo_show_hp", true);
            if (Tac_Toggle(Loc("Здоровье (HP + полоска)", "Health (HP + Bar)"), &bHP))
                SetCVarBool("vh_holo_show_hp", bHP);

            bool bArmor = GetCVarBool("vh_holo_show_armor", true);
            if (Tac_Toggle(Loc("Броня (щит + полоска)", "Armor (Shield + Bar)"), &bArmor))
                SetCVarBool("vh_holo_show_armor", bArmor);

            bool bWasd = GetCVarBool("vh_holo_show_wasd", true);
            if (Tac_Toggle(Loc("Клавиши движения (WASD)", "Movement Keys (WASD)"), &bWasd))
                SetCVarBool("vh_holo_show_wasd", bWasd);

            bool bSpd = GetCVarBool("vh_holo_show_spd", true);
            if (Tac_Toggle(Loc("Скорость (SPD)", "Speed (SPD)"), &bSpd))
                SetCVarBool("vh_holo_show_spd", bSpd);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("HoloTransformCard", Loc("Позиция, масштаб и наклон", "Position, Scale & Tilt"), colW, 0.0f))
        {
            float holoScale = GetCVarFloat("vh_holo_scale", 1.0f);
            if (Tac_SliderFloat(Loc("Масштаб", "Scale"), &holoScale, 0.5f, 2.0f, "%.2fx"))
                SetCVarFloat("vh_holo_scale", holoScale);

            float holoAlpha = GetCVarFloat("vh_holo_alpha", 0.96f);
            if (Tac_SliderFloat(Loc("Непрозрачность", "Opacity"), &holoAlpha, 0.25f, 1.0f, "%.2f"))
                SetCVarFloat("vh_holo_alpha", holoAlpha);

            DrawInterfaceDivider(scale);

            float offX = GetCVarFloat("vh_holo_offset_x", 0.0f);
            if (Tac_SliderFloat(Loc("Смещение X (влево / вправо)", "Offset X (Left / Right)"), &offX, -10.0f, 10.0f, "%.1f"))
                SetCVarFloat("vh_holo_offset_x", offX);

            float offZ = GetCVarFloat("vh_holo_offset_z", 0.0f);
            if (Tac_SliderFloat(Loc("Смещение Z (вниз / вверх)", "Offset Z (Down / Up)"), &offZ, -10.0f, 10.0f, "%.1f"))
                SetCVarFloat("vh_holo_offset_z", offZ);

            float offY = GetCVarFloat("vh_holo_offset_y", 0.0f);
            if (Tac_SliderFloat(Loc("Глубина Y (дальше / ближе)", "Depth Y (Far / Near)"), &offY, -10.0f, 10.0f, "%.1f"))
                SetCVarFloat("vh_holo_offset_y", offY);

            DrawInterfaceDivider(scale);

            float tiltYaw = GetCVarFloat("vh_holo_tilt_yaw", 18.0f);
            if (Tac_SliderFloat(Loc("Поворот (Yaw)", "Tilt Yaw"), &tiltYaw, -50.0f, 50.0f, "%.0f deg"))
                SetCVarFloat("vh_holo_tilt_yaw", tiltYaw);

            float tiltPitch = GetCVarFloat("vh_holo_tilt_pitch", -4.0f);
            if (Tac_SliderFloat(Loc("Наклон (Pitch)", "Tilt Pitch"), &tiltPitch, -40.0f, 40.0f, "%.0f deg"))
                SetCVarFloat("vh_holo_tilt_pitch", tiltPitch);

            DrawInterfaceDivider(scale);

            if (Tac_Button(Loc("Сбросить позицию по умолчанию", "Reset Position to Default"), ImVec2(colW - 28.0f * scale, 28.0f * scale)))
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
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

void DrawTab_Interface(float scale)
{
    const char* subTabs[4] = {
        Loc("Ribbon HUD и Радар", "Ribbon & Radar"),
        Loc("Киллфид и Отчёт", "Killfeed & Report"),
        Loc("Фреймтайм", "Frametime"),
        Loc("Голограмма", "Hologram")
    };
    Tac_Segmented("##InterfaceSubTabs", &s_iSubTabInterface, subTabs, 4, 28.0f);
    ImGui::Spacing();

    switch (s_iSubTabInterface)
    {
    case 0: DrawSubtab_RibbonAndRadar(scale); break;
    case 1: DrawSubtab_KillfeedAndReport(scale); break;
    case 2: DrawSubtab_Frametime(scale); break;
    case 3: DrawSubtab_WeaponHologram(scale); break;
    default: s_iSubTabInterface = 0; DrawSubtab_RibbonAndRadar(scale); break;
    }
}
