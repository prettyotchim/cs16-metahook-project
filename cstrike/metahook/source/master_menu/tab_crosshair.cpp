#include "tab_crosshair.h"
#include "gui_common.h"
#include "master_menu.h"
#include "master_theme.h"
#include "master_widgets.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>

static int s_iSubTabCrosshair = 0;

void TabCrosshair_SetSubTab(int idx)
{
    if (idx < 0) idx = 0;
    if (idx > 2) idx = 2;
    s_iSubTabCrosshair = idx;
}

void DrawTab_Crosshair(float scale)
{
    const char* subTabs[] = {
        Loc("Основной", "Primary"),
        Loc("Отдача", "Follow Recoil"),
        Loc("Урон", "Damage")
    };
    Tac_Segmented("##ch_subtabs", &s_iSubTabCrosshair, subTabs, 3, 28.0f);
    ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

    float wsW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float availH = ImMax(1.0f, ImGui::GetContentRegionAvail().y);
    float gapW = 14.0f * scale;
    float leftW = floorf(wsW * 0.56f);
    float rightW = ImMax(1.0f, wsW - leftW - gapW);

    // -------------------------------------------------------------------------
    // LEFT COLUMN: Settings (smooth mousewheel scroll, no visible scrollbar)
    // -------------------------------------------------------------------------
    ImGui::BeginChild("CrosshairSettingsCol", ImVec2(leftW, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        float cardW = ImMax(1.0f, ImGui::GetContentRegionAvail().x - 4.0f * scale);

        if (s_iSubTabCrosshair == 0)
        {
            if (Tac_BeginModuleCard("ch_geom", Loc("Геометрия", "Geometry"), cardW, 0.0f))
            {
                bool bEn = GetCVarBool("ch_enable", true);
                if (Tac_Toggle(Loc("Включить кастомный прицел", "Enable Custom Crosshair"), &bEn))
                    SetCVarBool("ch_enable", bEn);

                bool bHideDef = GetCVarBool("ch_hide_default", true);
                if (Tac_Toggle(Loc("Скрыть дефолтный прицел CS", "Hide Default CS Crosshair"), &bHideDef))
                    SetCVarBool("ch_hide_default", bHideDef);

                int size = GetCVarInt("ch_size", 8);
                if (Tac_SliderInt(Loc("Длина линий", "Line Length"), &size, 1, 50, "%d px"))
                    SetCVarInt("ch_size", size);

                int gap = GetCVarInt("ch_gap", 2);
                if (Tac_SliderInt(Loc("Зазор (Gap)", "Crosshair Gap"), &gap, -15, 30, "%d px"))
                    SetCVarInt("ch_gap", gap);

                int thick = GetCVarInt("ch_thickness", 2);
                if (Tac_SliderInt(Loc("Толщина линий", "Line Thickness"), &thick, 1, 10, "%d px"))
                    SetCVarInt("ch_thickness", thick);

                bool bDot = GetCVarBool("ch_dot", false);
                if (Tac_Toggle(Loc("Точка в центре", "Center Dot"), &bDot))
                    SetCVarBool("ch_dot", bDot);

                if (bDot)
                {
                    int dotSize = GetCVarInt("ch_dot_size", 2);
                    if (Tac_SliderInt(Loc("Размер точки", "Dot Size"), &dotSize, 1, 10, "%d px"))
                        SetCVarInt("ch_dot_size", dotSize);
                }

                bool bTStyle = GetCVarBool("ch_t", false);
                if (Tac_Toggle(Loc("T-образный прицел", "T-Style Crosshair"), &bTStyle))
                    SetCVarBool("ch_t", bTStyle);
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("ch_style", Loc("Цвет и обводка", "Style & Color"), cardW, 0.0f))
            {
                float col[3] = {
                    (float)GetCVarInt("ch_color_r", 0) / 255.0f,
                    (float)GetCVarInt("ch_color_g", 255) / 255.0f,
                    (float)GetCVarInt("ch_color_b", 128) / 255.0f
                };
                if (Tac_ColorPicker(Loc("Цвет прицела##ch_col", "Crosshair Color##ch_col"), col))
                {
                    int ir = ImClamp((int)roundf(col[0] * 255.0f), 0, 255);
                    int ig = ImClamp((int)roundf(col[1] * 255.0f), 0, 255);
                    int ib = ImClamp((int)roundf(col[2] * 255.0f), 0, 255);
                    SetCVarInt("ch_color_r", ir);
                    SetCVarInt("ch_color_g", ig);
                    SetCVarInt("ch_color_b", ib);
                    SetCVarColor("ch_color", col);
                }

                int alpha = GetCVarInt("ch_alpha", 255);
                if (Tac_SliderInt(Loc("Прозрачность (Alpha)", "Opacity (Alpha)"), &alpha, 20, 255, "%d"))
                    SetCVarInt("ch_alpha", alpha);

                bool bOutline = GetCVarBool("ch_outline", true);
                if (Tac_Toggle(Loc("Внешняя обводка", "Outer Outline"), &bOutline))
                    SetCVarBool("ch_outline", bOutline);

                if (bOutline)
                {
                    int outThick = GetCVarInt("ch_outline_thickness", 1);
                    if (Tac_SliderInt(Loc("Толщина обводки", "Outline Thickness"), &outThick, 1, 4, "%d px"))
                        SetCVarInt("ch_outline_thickness", outThick);
                }

                bool bRainbow = GetCVarBool("ch_rainbow", false);
                if (Tac_Toggle(Loc("Перелив RGB (Chroma)", "RGB Chroma Cycle"), &bRainbow))
                    SetCVarBool("ch_rainbow", bRainbow);

                if (bRainbow)
                {
                    int rSpeed = GetCVarInt("ch_rainbow_speed", 20);
                    if (Tac_SliderInt(Loc("Скорость RGB", "RGB Speed"), &rSpeed, 1, 100, "%d%%"))
                        SetCVarInt("ch_rainbow_speed", rSpeed);
                }
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("ch_behav", Loc("Поведение", "Behavior"), cardW, 0.0f))
            {
                const char* modes[] = {
                    Loc("Классический (Статический)", "Classic (Static)"),
                    Loc("Динамический разброс CS", "Dynamic Spread (CS)"),
                    Loc("Плавная динамика", "Smooth Dynamic")
                };
                int curMode = GetCVarInt("ch_render_mode", 2);
                if (curMode < 0 || curMode > 2) curMode = 2;
                if (Tac_Combo(Loc("Режим анимации", "Animation Mode"), &curMode, modes, 3))
                    SetCVarInt("ch_render_mode", curMode);

                bool bSniper = GetCVarBool("ch_sniper_crosshair", false);
                if (Tac_Toggle(Loc("Прицел AWP/Scout (без зума)", "AWP / Scout Crosshair (No Zoom)"), &bSniper))
                    SetCVarBool("ch_sniper_crosshair", bSniper);

                bool bScope = GetCVarBool("ch_sniper", false);
                if (Tac_Toggle(Loc("Кастомная сетка снайпера", "Custom Sniper Scope"), &bScope))
                    SetCVarBool("ch_sniper", bScope);

                bool bSpec = GetCVarBool("ch_spectator", true);
                if (Tac_Toggle(Loc("Режим спектатора / HLTV", "Spectator / HLTV Mode"), &bSpec))
                    SetCVarBool("ch_spectator", bSpec);
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
        else if (s_iSubTabCrosshair == 1)
        {
            if (Tac_BeginModuleCard("ch_rec_marker", Loc("Маркер отдачи", "Recoil Marker"), cardW, 0.0f))
            {
                bool bRec = GetCVarBool("ch_recoil", true);
                if (Tac_Toggle(Loc("Прицел отдачи (Follow Recoil)", "Enable Follow Recoil"), &bRec))
                    SetCVarBool("ch_recoil", bRec);

                const char* styles[] = {
                    Loc("Точка", "Dot"),
                    Loc("Крестик", "Cross"),
                    Loc("Окружность", "Circle"),
                    Loc("Клон прицела", "Crosshair Clone")
                };
                int curStyle = GetCVarInt("ch_recoil_style", 0);
                if (curStyle < 0 || curStyle > 3) curStyle = 0;
                if (Tac_Combo(Loc("Форма маркера", "Marker Shape"), &curStyle, styles, 4))
                    SetCVarInt("ch_recoil_style", curStyle);

                int size = GetCVarInt("ch_recoil_size", 5);
                if (Tac_SliderInt(Loc("Размер маркера", "Marker Size"), &size, 1, 20, "%d px"))
                    SetCVarInt("ch_recoil_size", size);

                int gap = GetCVarInt("ch_recoil_gap", 3);
                if (Tac_SliderInt(Loc("Зазор маркера", "Marker Gap"), &gap, 0, 20, "%d px"))
                    SetCVarInt("ch_recoil_gap", gap);

                int thick = GetCVarInt("ch_recoil_thickness", 1);
                if (Tac_SliderInt(Loc("Толщина маркера", "Marker Thickness"), &thick, 1, 8, "%d px"))
                    SetCVarInt("ch_recoil_thickness", thick);

                bool bDot = GetCVarBool("ch_recoil_dot", true);
                if (Tac_Toggle(Loc("Центральная точка маркера", "Marker Center Dot"), &bDot))
                    SetCVarBool("ch_recoil_dot", bDot);

                if (bDot)
                {
                    int dotSz = GetCVarInt("ch_recoil_dot_size", 3);
                    if (Tac_SliderInt(Loc("Размер точки маркера", "Marker Dot Size"), &dotSz, 1, 8, "%d px"))
                        SetCVarInt("ch_recoil_dot_size", dotSz);
                }

                bool bRecT = GetCVarBool("ch_recoil_t", false);
                if (Tac_Toggle(Loc("T-образный маркер", "T-Style Marker"), &bRecT))
                    SetCVarBool("ch_recoil_t", bRecT);

                bool bOut = GetCVarBool("ch_recoil_outline", true);
                if (Tac_Toggle(Loc("Обводка маркера отдачи", "Recoil Marker Outline"), &bOut))
                    SetCVarBool("ch_recoil_outline", bOut);

                if (bOut)
                {
                    int outTh = GetCVarInt("ch_recoil_outline_thickness", 1);
                    if (Tac_SliderInt(Loc("Толщина обводки маркера", "Marker Outline Thickness"), &outTh, 1, 4, "%d px"))
                        SetCVarInt("ch_recoil_outline_thickness", outTh);
                }
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("ch_rec_dyn", Loc("Сглаживание и цвет", "Dynamics & Color"), cardW, 0.0f))
            {
                bool bHideIdle = GetCVarBool("ch_recoil_hide_idle", false);
                if (Tac_Toggle(Loc("Скрывать маркер в покое", "Hide Marker When Idle"), &bHideIdle))
                    SetCVarBool("ch_recoil_hide_idle", bHideIdle);

                bool bSmooth = GetCVarBool("ch_recoil_smooth", true);
                if (Tac_Toggle(Loc("Плавное сглаживание", "Smooth Interpolation"), &bSmooth))
                    SetCVarBool("ch_recoil_smooth", bSmooth);

                if (bSmooth)
                {
                    int spd = GetCVarInt("ch_recoil_smooth_speed", 38);
                    if (Tac_SliderInt(Loc("Скорость сглаживания", "Smoothing Speed"), &spd, 5, 40, "%d"))
                        SetCVarInt("ch_recoil_smooth_speed", spd);
                }

                float rcol[3] = {
                    (float)GetCVarInt("ch_recoil_color_r", 255) / 255.0f,
                    (float)GetCVarInt("ch_recoil_color_g", 75) / 255.0f,
                    (float)GetCVarInt("ch_recoil_color_b", 75) / 255.0f
                };
                if (Tac_ColorPicker(Loc("Цвет маркера отдачи##rec_col", "Recoil Marker Color##rec_col"), rcol))
                {
                    int ir = ImClamp((int)roundf(rcol[0] * 255.0f), 0, 255);
                    int ig = ImClamp((int)roundf(rcol[1] * 255.0f), 0, 255);
                    int ib = ImClamp((int)roundf(rcol[2] * 255.0f), 0, 255);
                    SetCVarInt("ch_recoil_color_r", ir);
                    SetCVarInt("ch_recoil_color_g", ig);
                    SetCVarInt("ch_recoil_color_b", ib);
                    SetCVarColor("ch_recoil_color", rcol);
                }

                int alpha = GetCVarInt("ch_recoil_alpha", 240);
                if (Tac_SliderInt(Loc("Прозрачность отдачи", "Recoil Opacity"), &alpha, 20, 255, "%d"))
                    SetCVarInt("ch_recoil_alpha", alpha);
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
        else // s_iSubTabCrosshair == 2 (Damage)
        {
            if (Tac_BeginModuleCard("ch_dmg_disp", Loc("Индикатор урона", "Damage Display"), cardW, 0.0f))
            {
                bool bDmg = GetCVarBool("ch_dmg_enable", true);
                if (Tac_Toggle(Loc("Счётчик урона", "Enable Damage Counter"), &bDmg))
                    SetCVarBool("ch_dmg_enable", bDmg);

                bool bAnimeHit = GetCVarBool("ch_anime_hit", true);
                if (Tac_Toggle(Loc("Кастомный спрайт попадания", "Custom Hit Sprite"), &bAnimeHit))
                {
                    SetCVarBool("ch_anime_hit", bAnimeHit);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "amx_anime_hit_enable %d", bAnimeHit ? 1 : 0);
                    ExecCmd(cmd);
                }

                const char* fonts[] = {
                    "Bahnschrift (CS2 / Valorant)",
                    Loc("Trebuchet Bold (Плавный игровой)", "Trebuchet Bold (Smooth Gaming)"),
                    Loc("Segoe UI Bold (Минимализм)", "Segoe UI Bold (Minimalist)"),
                    Loc("Impact (Классический жирный)", "Impact (Classic Bold)"),
                    Loc("Consolas (Моноширинный)", "Consolas (Monospace)"),
                    Loc("Arial Black (Классика)", "Arial Black (Classic)")
                };
                int curFont = GetCVarInt("ch_dmg_font", 0);
                if (curFont < 0 || curFont > 5) curFont = 0;
                if (Tac_Combo(Loc("Шрифт урона", "Damage Font"), &curFont, fonts, 6))
                    SetCVarInt("ch_dmg_font", curFont);

                int size = GetCVarInt("ch_dmg_size", 22);
                if (Tac_SliderInt(Loc("Размер шрифта", "Font Size"), &size, 10, 48, "%d pt"))
                    SetCVarInt("ch_dmg_size", size);

                int dur = GetCVarInt("ch_dmg_duration", 12);
                float durSec = ImClamp((float)dur * 0.1f, 0.5f, 3.0f);
                if (Tac_SliderFloat(Loc("Длительность показа", "Display Duration"), &durSec, 0.5f, 3.0f,
                                    Loc("%.1f сек", "%.1f sec"), 0.1f))
                {
                    SetCVarInt("ch_dmg_duration", (int)roundf(durSec * 10.0f));
                }

                const char* anims[] = {
                    Loc("Всплывание вверх (Float Up)", "Float Up"),
                    Loc("Отскок (Pop & Bounce)", "Pop & Bounce"),
                    Loc("Статичное затухание", "Static Fade"),
                    Loc("Разлёт (Burst)", "Burst")
                };
                int curAnim = GetCVarInt("ch_dmg_anim", 1);
                if (curAnim < 0 || curAnim > 3) curAnim = 1;
                if (Tac_Combo(Loc("Анимация появления", "Spawn Animation"), &curAnim, anims, 4))
                    SetCVarInt("ch_dmg_anim", curAnim);

                const char* posModes[] = {
                    Loc("Справа от прицела", "Right of Crosshair"),
                    Loc("Случайный разброс", "Random Spread"),
                    Loc("Смещение вправо", "Offset Right"),
                    Loc("Смещение влево", "Offset Left")
                };
                int curPos = GetCVarInt("ch_dmg_pos", 0);
                if (curPos < 0 || curPos > 3) curPos = 0;
                if (Tac_Combo(Loc("Позиция появления", "Spawn Position"), &curPos, posModes, 4))
                    SetCVarInt("ch_dmg_pos", curPos);

                int dist = GetCVarInt("ch_dmg_dist", 12);
                if (Tac_SliderInt(Loc("Дистанция от прицела", "Distance from Crosshair"), &dist, 0, 60, "%d px"))
                    SetCVarInt("ch_dmg_dist", dist);
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("ch_dmg_style", Loc("Стиль и звук", "Style & Audio"), cardW, 0.0f))
            {
                const char* cmodes[] = {
                    Loc("CS2 & Valorant (Белый / Янтарь / Коралл / Крит)", "CS2 & Valorant (White / Amber / Coral / Crit)"),
                    Loc("Apex Legends (Неоновый киберпанк / Золото)", "Apex Legends (Neon Cyberpunk / Gold)"),
                    Loc("Sunset Flame (Тёплый закатный градиент)", "Sunset Flame (Warm Sunset Gradient)"),
                    Loc("Свой фиксированный цвет", "Custom Static Color"),
                    Loc("Радужный перелив (Chroma RGB)", "Chroma RGB Gradient")
                };
                int curCMode = GetCVarInt("ch_dmg_color_mode", 0);
                if (curCMode < 0 || curCMode > 4) curCMode = 0;
                if (Tac_Combo(Loc("Цветовой режим", "Color Mode"), &curCMode, cmodes, 5))
                    SetCVarInt("ch_dmg_color_mode", curCMode);

                if (curCMode == 3)
                {
                    float dcol[3] = {
                        (float)GetCVarInt("ch_dmg_custom_r", 255) / 255.0f,
                        (float)GetCVarInt("ch_dmg_custom_g", 215) / 255.0f,
                        (float)GetCVarInt("ch_dmg_custom_b", 0) / 255.0f
                    };
                    if (Tac_ColorPicker(Loc("Цвет цифр урона##dmg_col", "Damage Number Color##dmg_col"), dcol))
                    {
                        SetCVarInt("ch_dmg_custom_r", ImClamp((int)roundf(dcol[0] * 255.0f), 0, 255));
                        SetCVarInt("ch_dmg_custom_g", ImClamp((int)roundf(dcol[1] * 255.0f), 0, 255));
                        SetCVarInt("ch_dmg_custom_b", ImClamp((int)roundf(dcol[2] * 255.0f), 0, 255));
                    }
                }

                const char* outlines[] = {
                    Loc("Без обводки", "None"),
                    Loc("Тонкая тень", "Thin Drop Shadow"),
                    Loc("Чёткая контрастная обводка", "Crisp Outline")
                };
                int curOut = GetCVarInt("ch_dmg_outline", 2);
                if (curOut < 0 || curOut > 2) curOut = 2;
                if (Tac_Combo(Loc("Обводка цифр", "Number Outline"), &curOut, outlines, 3))
                    SetCVarInt("ch_dmg_outline", curOut);

                bool bHs = GetCVarBool("ch_dmg_show_hs", true);
                if (Tac_Toggle(Loc("Маркер хэдшотов (HS)", "Headshot Marker (HS)"), &bHs))
                    SetCVarBool("ch_dmg_show_hs", bHs);

                const char* sounds[] = {
                    Loc("Без звука", "Muted"),
                    Loc("Звонкий колокольчик (Ding)", "Ding Bell"),
                    Loc("Хит CS:GO (Bodyshot)", "CS:GO Bodyshot Hit")
                };
                int curSnd = GetCVarInt("ch_dmg_sound", 1);
                if (curSnd < 0 || curSnd > 2) curSnd = 1;
                if (Tac_Combo(Loc("Звук попадания", "Hit Sound"), &curSnd, sounds, 3))
                    SetCVarInt("ch_dmg_sound", curSnd);

                ImGui::Spacing();
                if (Tac_Button(Loc("Тест выстрела", "Test Damage Hit"), ImVec2(-1, 30.0f * scale), TAC_BTN_PRIMARY))
                    ExecCmd("dmg_test");
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, gapW);

    // -------------------------------------------------------------------------
    // RIGHT COLUMN: Live Viewport (Strictly Pure Black Background ONLY)
    // -------------------------------------------------------------------------
    const TacPalette& p = MasterTheme_GetPalette();
    if (Tac_BeginModuleCard("ch_live_viewport", Loc("ПРОСМОТР ПРИЦЕЛА", "LIVE VIEWPORT"),
                            ImMax(1.0f, rightW - 4.0f * scale), ImMax(1.0f, availH - 4.0f * scale),
                            ImGuiWindowFlags_NoScrollbar))
    {
        ImVec2 canvasSize = ImGui::GetContentRegionAvail();
        canvasSize.x = ImMax(40.0f, canvasSize.x);
        canvasSize.y = ImMax(40.0f, canvasSize.y);

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + canvasSize.x, p0.y + canvasSize.y);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        dl->PushClipRect(p0, p1, true);

        // Strictly black background ONLY in both Light and Dark themes
        dl->AddRectFilled(p0, p1, IM_COL32(10, 12, 15, 255));

        ImVec2 center = ImVec2(p0.x + canvasSize.x * 0.5f, p0.y + canvasSize.y * 0.5f);

        // Subtle 26*scale grid centered on viewport
        float gridStep = 26.0f * scale;
        if (gridStep < 8.0f) gridStep = 8.0f;
        ImU32 gridCol = IM_COL32(255, 255, 255, 16);
        for (float x = fmodf(center.x - p0.x, gridStep); x < canvasSize.x; x += gridStep)
            dl->AddLine(ImVec2(p0.x + x, p0.y), ImVec2(p0.x + x, p1.y), gridCol, 1.0f);
        for (float y = fmodf(center.y - p0.y, gridStep); y < canvasSize.y; y += gridStep)
            dl->AddLine(ImVec2(p0.x, p0.y + y), ImVec2(p1.x, p0.y + y), gridCol, 1.0f);

        // Subtle center reticle guides
        ImU32 guideCol = IM_COL32(255, 255, 255, 28);
        dl->AddCircle(center, 44.0f * scale, guideCol, 36, 1.0f);
        dl->AddCircle(center, 96.0f * scale, guideCol, 48, 1.0f);

        // Crisp border & corner L-brackets in Accent
        dl->AddRect(p0, p1, ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);
        float brkLen = 14.0f * scale;
        float brkThick = 2.0f * scale;
        ImU32 accentU32 = ImGui::GetColorU32(p.Accent);
        // Top-Left
        dl->AddLine(ImVec2(p0.x, p0.y), ImVec2(p0.x + brkLen, p0.y), accentU32, brkThick);
        dl->AddLine(ImVec2(p0.x, p0.y), ImVec2(p0.x, p0.y + brkLen), accentU32, brkThick);
        // Top-Right
        dl->AddLine(ImVec2(p1.x - brkLen, p0.y), ImVec2(p1.x, p0.y), accentU32, brkThick);
        dl->AddLine(ImVec2(p1.x, p0.y), ImVec2(p1.x, p0.y + brkLen), accentU32, brkThick);
        // Bottom-Left
        dl->AddLine(ImVec2(p0.x, p1.y), ImVec2(p0.x + brkLen, p1.y), accentU32, brkThick);
        dl->AddLine(ImVec2(p0.x, p1.y - brkLen), ImVec2(p0.x, p1.y), accentU32, brkThick);
        // Bottom-Right
        dl->AddLine(ImVec2(p1.x - brkLen, p1.y), ImVec2(p1.x, p1.y), accentU32, brkThick);
        dl->AddLine(ImVec2(p1.x, p1.y - brkLen), ImVec2(p1.x, p1.y), accentU32, brkThick);

        // 1. Live Crosshair
        if (GetCVarBool("ch_enable", true))
        {
            float chSize = (float)GetCVarInt("ch_size", 8) * scale;
            float chGap = (float)GetCVarInt("ch_gap", 2) * scale;
            float chThick = (float)GetCVarInt("ch_thickness", 2) * scale;
            bool chDot = GetCVarBool("ch_dot", false);
            float chDotSize = (float)GetCVarInt("ch_dot_size", 2) * scale;
            bool chOut = GetCVarBool("ch_outline", true);
            float chOutThick = (float)GetCVarInt("ch_outline_thickness", 1) * scale;
            bool chT = GetCVarBool("ch_t", false);

            int r = GetCVarInt("ch_color_r", 0);
            int g = GetCVarInt("ch_color_g", 255);
            int b = GetCVarInt("ch_color_b", 128);
            int a = GetCVarInt("ch_alpha", 255);

            if (GetCVarBool("ch_rainbow", false))
            {
                float spd = (float)GetCVarInt("ch_rainbow_speed", 20);
                if (spd < 1.0f) spd = 1.0f;
                float hue = fmodf((float)ImGui::GetTime() * spd * 0.05f, 1.0f);
                if (hue < 0.0f) hue += 1.0f;
                float c = 1.0f;
                float x = c * (1.0f - fabsf(fmodf(hue * 6.0f, 2.0f) - 1.0f));
                float rf = 0.0f, gf = 0.0f, bf = 0.0f;
                int sector = (int)(hue * 6.0f) % 6;
                switch (sector)
                {
                case 0: rf = c; gf = x; bf = 0; break;
                case 1: rf = x; gf = c; bf = 0; break;
                case 2: rf = 0; gf = c; bf = x; break;
                case 3: rf = 0; gf = x; bf = c; break;
                case 4: rf = x; gf = 0; bf = c; break;
                case 5: rf = c; gf = 0; bf = x; break;
                }
                r = (int)(rf * 255.0f + 0.5f);
                g = (int)(gf * 255.0f + 0.5f);
                b = (int)(bf * 255.0f + 0.5f);
            }

            ImU32 chColor = IM_COL32(r, g, b, a);
            ImU32 outColor = IM_COL32(0, 0, 0, a);

            auto DrawBar = [&](float x0, float y0, float x1, float y1) {
                if (chOut)
                {
                    dl->AddRectFilled(ImVec2(x0 - chOutThick, y0 - chOutThick),
                                      ImVec2(x1 + chOutThick, y1 + chOutThick), outColor);
                }
                dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), chColor);
            };

            float halfThick = chThick * 0.5f;
            DrawBar(center.x - chGap - chSize, center.y - halfThick, center.x - chGap, center.y + halfThick);
            DrawBar(center.x + chGap, center.y - halfThick, center.x + chGap + chSize, center.y + halfThick);
            DrawBar(center.x - halfThick, center.y + chGap, center.x + halfThick, center.y + chGap + chSize);
            if (!chT)
                DrawBar(center.x - halfThick, center.y - chGap - chSize, center.x + halfThick, center.y - chGap);

            if (chDot)
            {
                float halfDot = chDotSize * 0.5f;
                DrawBar(center.x - halfDot, center.y - halfDot, center.x + halfDot, center.y + halfDot);
            }
        }

        // 2. Live Follow Recoil Marker
        if (GetCVarBool("ch_recoil", true))
        {
            ImVec2 recoilPos = ImVec2(center.x, center.y - 52.0f * scale);
            int rr = GetCVarInt("ch_recoil_color_r", 255);
            int rg = GetCVarInt("ch_recoil_color_g", 75);
            int rb = GetCVarInt("ch_recoil_color_b", 75);
            int ra = GetCVarInt("ch_recoil_alpha", 240);
            ImU32 rCol = IM_COL32(rr, rg, rb, ra);
            ImU32 rOut = IM_COL32(0, 0, 0, ra);

            int rStyle = GetCVarInt("ch_recoil_style", 0);
            float rSize = (float)GetCVarInt("ch_recoil_size", 5) * scale;
            float rGap = (float)GetCVarInt("ch_recoil_gap", 3) * scale;
            float rThick = (float)GetCVarInt("ch_recoil_thickness", 1) * scale;
            bool rDot = GetCVarBool("ch_recoil_dot", true);
            float rDotSz = (float)GetCVarInt("ch_recoil_dot_size", 3) * scale;
            bool rT = GetCVarBool("ch_recoil_t", false);
            bool rOutEn = GetCVarBool("ch_recoil_outline", true);
            float rOutTh = (float)GetCVarInt("ch_recoil_outline_thickness", 1) * scale;

            auto DrawRBar = [&](float x0, float y0, float x1, float y1) {
                if (rOutEn)
                {
                    dl->AddRectFilled(ImVec2(x0 - rOutTh, y0 - rOutTh),
                                      ImVec2(x1 + rOutTh, y1 + rOutTh), rOut);
                }
                dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), rCol);
            };

            if (rStyle == 0) // Dot
            {
                float rad = ImMax(2.0f * scale, rSize * 0.65f);
                if (rOutEn)
                    dl->AddCircleFilled(recoilPos, rad + rOutTh, rOut, 16);
                dl->AddCircleFilled(recoilPos, rad, rCol, 16);
            }
            else if (rStyle == 2) // Circle
            {
                float rad = ImMax(4.0f * scale, rSize * 1.4f);
                if (rOutEn)
                    dl->AddCircle(recoilPos, rad, rOut, 24, rThick + rOutTh * 2.0f);
                dl->AddCircle(recoilPos, rad, rCol, 24, rThick);
                if (rDot)
                    DrawRBar(recoilPos.x - rDotSz * 0.5f, recoilPos.y - rDotSz * 0.5f,
                             recoilPos.x + rDotSz * 0.5f, recoilPos.y + rDotSz * 0.5f);
            }
            else if (rStyle == 3) // Crosshair Clone
            {
                float ht = rThick * 0.5f;
                DrawRBar(recoilPos.x - rGap - rSize, recoilPos.y - ht, recoilPos.x - rGap, recoilPos.y + ht);
                DrawRBar(recoilPos.x + rGap, recoilPos.y - ht, recoilPos.x + rGap + rSize, recoilPos.y + ht);
                DrawRBar(recoilPos.x - ht, recoilPos.y + rGap, recoilPos.x + ht, recoilPos.y + rGap + rSize);
                if (!rT)
                    DrawRBar(recoilPos.x - ht, recoilPos.y - rGap - rSize, recoilPos.x + ht, recoilPos.y - rGap);
                if (rDot)
                    DrawRBar(recoilPos.x - rDotSz * 0.5f, recoilPos.y - rDotSz * 0.5f,
                             recoilPos.x + rDotSz * 0.5f, recoilPos.y + rDotSz * 0.5f);
            }
            else // Cross (rStyle == 1)
            {
                float ht = rThick * 0.5f;
                DrawRBar(recoilPos.x - rSize, recoilPos.y - ht, recoilPos.x + rSize, recoilPos.y + ht);
                DrawRBar(recoilPos.x - ht, recoilPos.y - (rT ? 0.0f : rSize), recoilPos.x + ht, recoilPos.y + rSize);
                if (rDot)
                    DrawRBar(recoilPos.x - rDotSz * 0.5f, recoilPos.y - rDotSz * 0.5f,
                             recoilPos.x + rDotSz * 0.5f, recoilPos.y + rDotSz * 0.5f);
            }

            ImFont* monoBold = MasterTheme_GetFontMonoBold();
            if (!monoBold) monoBold = ImGui::GetFont();
            dl->AddText(monoBold, monoBold->FontSize,
                        ImVec2(recoilPos.x + rSize + rGap + 10.0f * scale, recoilPos.y - monoBold->FontSize * 0.5f),
                        rCol, "RECOIL");
        }

        // 3. Live Damage Counter Sample
        if (GetCVarBool("ch_dmg_enable", true))
        {
            const char* dmgTxt = GetCVarBool("ch_dmg_show_hs", true) ? "-84 HP [CRIT]" : "-84 HP";
            int cMode = GetCVarInt("ch_dmg_color_mode", 0);
            ImU32 dmgCol = IM_COL32(255, 215, 0, 255);
            if (cMode == 1)
                dmgCol = IM_COL32(0, 235, 255, 255);
            else if (cMode == 2)
                dmgCol = IM_COL32(255, 130, 75, 255);
            else if (cMode == 3)
                dmgCol = IM_COL32(GetCVarInt("ch_dmg_custom_r", 255),
                                  GetCVarInt("ch_dmg_custom_g", 215),
                                  GetCVarInt("ch_dmg_custom_b", 0), 255);
            else if (cMode == 4)
            {
                float hue = fmodf((float)ImGui::GetTime() * 0.35f, 1.0f);
                ImVec4 rgb;
                ImGui::ColorConvertHSVtoRGB(hue, 0.9f, 1.0f, rgb.x, rgb.y, rgb.z);
                dmgCol = IM_COL32((int)(rgb.x * 255.0f), (int)(rgb.y * 255.0f), (int)(rgb.z * 255.0f), 255);
            }

            ImFont* boldFont = MasterTheme_GetFontBold();
            if (!boldFont) boldFont = ImGui::GetFont();
            ImVec2 dmgPos = ImVec2(center.x + 28.0f * scale, center.y - 34.0f * scale);
            int dmgOut = GetCVarInt("ch_dmg_outline", 2);
            if (dmgOut >= 2)
            {
                dl->AddText(boldFont, boldFont->FontSize, ImVec2(dmgPos.x - 1.0f, dmgPos.y), IM_COL32(0, 0, 0, 230), dmgTxt);
                dl->AddText(boldFont, boldFont->FontSize, ImVec2(dmgPos.x + 1.0f, dmgPos.y), IM_COL32(0, 0, 0, 230), dmgTxt);
                dl->AddText(boldFont, boldFont->FontSize, ImVec2(dmgPos.x, dmgPos.y - 1.0f), IM_COL32(0, 0, 0, 230), dmgTxt);
                dl->AddText(boldFont, boldFont->FontSize, ImVec2(dmgPos.x, dmgPos.y + 1.0f), IM_COL32(0, 0, 0, 230), dmgTxt);
            }
            else if (dmgOut == 1)
            {
                dl->AddText(boldFont, boldFont->FontSize, ImVec2(dmgPos.x + 1.5f, dmgPos.y + 1.5f), IM_COL32(0, 0, 0, 220), dmgTxt);
            }
            dl->AddText(boldFont, boldFont->FontSize, dmgPos, dmgCol, dmgTxt);
        }

        dl->PopClipRect();
        ImGui::Dummy(canvasSize);
    }
    Tac_EndModuleCard();
}
