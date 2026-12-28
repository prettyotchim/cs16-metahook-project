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

void TabVisuals_SetSubTab(int idx)
{
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    s_iSubTabVisuals = idx;
}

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
        Loc("3-е лицо и FOV", "3rd Person & FOV"),
        Loc("Хэдшот CS2", "CS2 Headshot")
    };
    Tac_Segmented("##vis_subtabs", &s_iSubTabVisuals, subTabs, 4, 28.0f);
    ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

    // Dedicated balanced 2-column CS2 Headshot Impact layout
    if (s_iSubTabVisuals == 3)
    {
        float hsW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float hsH = ImMax(1.0f, ImGui::GetContentRegionAvail().y);
        float hsGap = 14.0f * scale;
        float hsLeftW = floorf((hsW - hsGap) * 0.5f);
        float hsRightW = ImMax(1.0f, hsW - hsLeftW - hsGap);

        bool bHsEn = GetCVarBool("wm_hs_enable", true);
        int hsMode = GetCVarInt("wm_hs_mode", 0);
        if (hsMode != 0) hsMode = 1;

        ImGui::BeginChild("VisHsLeftCol", ImVec2(hsLeftW, hsH), false, ImGuiWindowFlags_NoScrollbar);
        {
            float cW = ImMax(1.0f, ImGui::GetContentRegionAvail().x - 4.0f * scale);

            if (Tac_BeginModuleCard("vis_hs_main", Loc("Хэдшот как в CS2", "CS2 Headshot Impact"), cW, 0.0f))
            {
                if (Tac_Toggle(Loc("Включить CS2 эффект попадания в голову", "Enable CS2 Headshot Impact"), &bHsEn))
                    SetCVarBool("wm_hs_enable", bHsEn);

                ImGui::Spacing();
                const char* hsModes[] = {
                    Loc("Старый (по умолч.)", "Legacy (Default)"),
                    Loc("Новый (CS2)", "New (CS2)")
                };
                if (Tac_Segmented("##hs_mode_switch", &hsMode, hsModes, 2, 26.0f))
                {
                    SetCVarInt("wm_hs_mode", hsMode);
                    MasterMenu_MarkDirty(true);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "cs2_hs_set_mode %d", hsMode);
                    ExecCmd(cmd);
                }
            }
            Tac_EndModuleCard();

            ImGui::Spacing();

            if (!bHsEn) ImGui::BeginDisabled();

            if (hsMode == 1)
            {
                if (Tac_BeginModuleCard("vis_hs_sound_cs2", Loc("Звук CS2 (3 слоя, без синтеза)", "CS2 Audio (3 Layers, Raw WAV)"), cW, 0.0f))
                {
                    bool bSnd = GetCVarBool("wm_hs_sound", true);
                    if (Tac_Toggle(Loc("Звук попадания и убийства", "Headshot & Kill Sound"), &bSnd))
                        SetCVarBool("wm_hs_sound", bSnd);

                    int vol = GetCVarInt("wm_hs_volume", 115);
                    if (Tac_SliderInt(Loc("Громкость (WinMM канал)", "Volume (WinMM Stream)"), &vol, 0, 200, "%d%%", 5))
                        SetCVarInt("wm_hs_volume", vol);

                    ImGui::Spacing();
                    int wavMask = GetCVarInt("wm_hs_cs2_wav_mask", 0);
                    ImVec4 colOk(0.29f, 0.87f, 0.50f, 1.0f);
                    ImVec4 colWarn(0.98f, 0.75f, 0.14f, 1.0f);
                    ImGui::TextColored(ImVec4(0.85f, 0.88f, 0.92f, 1.0f), "%s",
                                       Loc("Файлы в cstrike\\metahook\\sounds\\:", "Files in cstrike\\metahook\\sounds\\:"));
                    ImGui::TextColored((wavMask & 1) ? colOk : colWarn, "  headshot_armor_e1.wav  [%s]",
                                       (wavMask & 1) ? "OK" : Loc("CS 1.6 fallback", "CS 1.6 fallback"));
                    ImGui::TextColored((wavMask & 2) ? colOk : colWarn, "  headshot_armor_flesh.wav  [%s]",
                                       (wavMask & 2) ? "OK" : Loc("CS 1.6 fallback", "CS 1.6 fallback"));
                    ImGui::TextColored((wavMask & 4) ? colOk : colWarn, "  headshot_noarmor_01..05.wav  [%s]",
                                       (wavMask & 4) ? "OK" : Loc("CS 1.6 fallback", "CS 1.6 fallback"));
                    ImGui::TextColored((wavMask & 8) ? colOk : colWarn, "  kill_doof_01.wav  [%s]",
                                       (wavMask & 8) ? "OK" : Loc("нет файла", "missing"));

                    ImGui::Spacing();
                    if (Tac_Button(Loc("Перечитать WAV", "Reload WAV Files"), ImVec2(-1, 28.0f * scale), TAC_BTN_SECONDARY))
                        ExecCmd("wm_hs_reload_wav");
                }
                Tac_EndModuleCard();

                ImGui::Spacing();

                if (Tac_BeginModuleCard("vis_hs_duck", Loc("Дакинг микса (soundmixers)", "Mix Ducking (soundmixers)"), cW, 0.0f))
                {
                    bool bDuck = GetCVarBool("wm_hs_duck_enable", true);
                    if (Tac_Toggle(Loc("Приглушать движок на HS / фраг", "Duck Engine Audio on HS / Kill"), &bDuck))
                        SetCVarBool("wm_hs_duck_enable", bDuck);

                    int duckHs = GetCVarInt("wm_hs_duck_hs", 75);
                    if (Tac_SliderInt(Loc("Громкость движка при HS (178 мс)", "Engine Vol on HS (178 ms)"), &duckHs, 20, 100, "%d%%", 5))
                        SetCVarInt("wm_hs_duck_hs", duckHs);

                    int duckKill = GetCVarInt("wm_hs_duck_kill", 70);
                    if (Tac_SliderInt(Loc("Громкость движка при фраге (255 мс)", "Engine Vol on Kill (255 ms)"), &duckKill, 20, 100, "%d%%", 5))
                        SetCVarInt("wm_hs_duck_kill", duckKill);
                }
                Tac_EndModuleCard();
            }
            else
            {
                if (Tac_BeginModuleCard("vis_hs_sound", Loc("Звук CS2 (без затухания)", "CS2 Audio (Non-Attenuated)"), cW, 0.0f))
                {
                    bool bSnd = GetCVarBool("wm_hs_sound", true);
                    if (Tac_Toggle(Loc("CS2 Dink + Crunch + Sub-Bass", "CS2 Dink + Crunch + Sub-Bass"), &bSnd))
                        SetCVarBool("wm_hs_sound", bSnd);

                    const char* sndStyles[] = {
                        Loc("CS2 Баланс (Dink + Crunch + Sub)", "CS2 Balanced (Dink + Crunch + Sub)"),
                        Loc("CS2 Тяжёлый удар (Heavy Bass)", "CS2 Heavy Impact (Boosted Bass)"),
                        Loc("Только чистый Dink", "Crisp Dink Only")
                    };
                    int sStyle = GetCVarInt("wm_hs_sound_style", 0);
                    if (sStyle < 0 || sStyle > 2) sStyle = 0;
                    if (Tac_Combo(Loc("Профиль звука", "Sound Profile"), &sStyle, sndStyles, 3))
                        SetCVarInt("wm_hs_sound_style", sStyle);

                    int vol = GetCVarInt("wm_hs_volume", 115);
                    if (Tac_SliderInt(Loc("Громкость хэдшота", "Headshot Volume"), &vol, 0, 200, "%d%%", 5))
                        SetCVarInt("wm_hs_volume", vol);

                    bool bValSnd = GetCVarBool("wm_hs_val_sound", true);
                    if (Tac_Toggle(Loc("Старый звук Valorant HS (сервер)", "Legacy Valorant HS Sound (Server)"), &bValSnd))
                    {
                        SetCVarBool("wm_hs_val_sound", bValSnd);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "cs2_hs_set_val_snd %d", bValSnd ? 1 : 0);
                        ExecCmd(cmd);
                    }
                }
                Tac_EndModuleCard();

                ImGui::Spacing();

                if (Tac_BeginModuleCard("vis_hs_vfx", Loc("3D Эффекты (HDR Bloom)", "3D Effects (HDR Bloom)"), cW, 0.0f))
                {
                    bool bSparks = GetCVarBool("wm_hs_sparks", true);
                    if (Tac_Toggle(Loc("Искры шлема и осколки", "Helmet Sparks & Shards"), &bSparks))
                        SetCVarBool("wm_hs_sparks", bSparks);

                    bool bBlood = GetCVarBool("wm_hs_blood", true);
                    if (Tac_Toggle(Loc("Брызги крови (мист + капли)", "Blood Spray (Mist + Droplets)"), &bBlood))
                        SetCVarBool("wm_hs_blood", bBlood);

                    bool bDlight = GetCVarBool("wm_hs_dlight", true);
                    if (Tac_Toggle(Loc("Вспышка света на модели и стенах", "Dynamic Impact Light Flash"), &bDlight))
                        SetCVarBool("wm_hs_dlight", bDlight);

                    float fxScale = GetCVarFloat("wm_hs_fx_scale", 1.0f);
                    if (Tac_SliderFloat(Loc("Масштаб 3D эффекта", "3D FX Scale"), &fxScale, 0.4f, 1.5f, "%.2fx", 0.05f))
                        SetCVarFloat("wm_hs_fx_scale", fxScale);
                }
                Tac_EndModuleCard();
            }

            if (!bHsEn) ImGui::EndDisabled();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
        ImGui::EndChild();

        ImGui::SameLine(0.0f, hsGap);

        ImGui::BeginChild("VisHsRightCol", ImVec2(hsRightW, hsH), false, ImGuiWindowFlags_NoScrollbar);
        {
            float cW = ImMax(1.0f, ImGui::GetContentRegionAvail().x - 4.0f * scale);
            if (!bHsEn) ImGui::BeginDisabled();

            if (hsMode == 1)
            {
                if (Tac_BeginModuleCard("vis_hs_cs2_hud", Loc("HUD и частицы CS2", "CS2 HUD & Particles"), cW, 0.0f))
                {
                    bool bCards = GetCVarBool("wm_hs_killcards", true);
                    if (Tac_Toggle(Loc("Нижние карточки убийств (on-kill)", "Bottom Kill Cards (on-kill)"), &bCards))
                        SetCVarBool("wm_hs_killcards", bCards);

                    bool bSparks = GetCVarBool("wm_hs_sparks", true);
                    if (Tac_Toggle(Loc("Короткие искры шлема", "Subtle Helmet Sparks"), &bSparks))
                        SetCVarBool("wm_hs_sparks", bSparks);

                    bool bBlood = GetCVarBool("wm_hs_blood", true);
                    if (Tac_Toggle(Loc("Направленная кровь", "Directional Blood Spray"), &bBlood))
                        SetCVarBool("wm_hs_blood", bBlood);

                    bool bDecal = GetCVarBool("wm_hs_wall_decal", true);
                    if (Tac_Toggle(Loc("След крови на стене за головой", "Exit Blood Decal on Wall"), &bDecal))
                    {
                        SetCVarBool("wm_hs_wall_decal", bDecal);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "cs2_hs_set_decal %d", bDecal ? 1 : 0);
                        ExecCmd(cmd);
                    }
                }
                Tac_EndModuleCard();
            }
            else
            {
                if (Tac_BeginModuleCard("vis_hs_impact", Loc("Импульс экрана и прицела", "Screen & Crosshair Feedback"), cW, 0.0f))
                {
                    bool bScr = GetCVarBool("wm_hs_screen_fx", true);
                    if (Tac_Toggle(Loc("Экранный импакт (контраст + края)", "Screen Impact (Contrast + Edges)"), &bScr))
                        SetCVarBool("wm_hs_screen_fx", bScr);

                    int scrStr = GetCVarInt("wm_hs_screen_strength", 65);
                    if (Tac_SliderInt(Loc("Сила экранного импульса", "Screen Pulse Strength"), &scrStr, 0, 100, "%d%%", 5))
                        SetCVarInt("wm_hs_screen_strength", scrStr);

                    int camPunch = GetCVarInt("wm_hs_cam_punch", 60);
                    if (Tac_SliderInt(Loc("Микро-зум камеры (FOV Punch)", "Camera Micro-Zoom (FOV Punch)"), &camPunch, 0, 100, "%d%%", 5))
                        SetCVarInt("wm_hs_cam_punch", camPunch);

                    bool bHitM = GetCVarBool("wm_hs_hitmarker", true);
                    if (Tac_Toggle(Loc("Маркер попадания на прицеле (X)", "Crosshair Confirm Tick (X)"), &bHitM))
                        SetCVarBool("wm_hs_hitmarker", bHitM);
                }
                Tac_EndModuleCard();

                ImGui::Spacing();

                if (Tac_BeginModuleCard("vis_hs_server", Loc("Физика отлёта (сервер)", "Knockback Physics (Server)"), cW, 0.0f))
                {
                    int kbForce = GetCVarInt("wm_hs_kb_force", 580);
                    if (Tac_SliderInt(Loc("Сила отлёта тела при HS", "Headshot Knockback Force"), &kbForce, 0, 1000,
                                      kbForce <= 0 ? Loc("Выкл", "Off") : Loc("%d u/s", "%d u/s"), 20))
                    {
                        SetCVarInt("wm_hs_kb_force", kbForce);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "cs2_hs_set_kb %d", kbForce);
                        ExecCmd(cmd);
                    }

                    bool bDecal = GetCVarBool("wm_hs_wall_decal", true);
                    if (Tac_Toggle(Loc("След крови на стене за головой", "Exit Blood Decal on Wall"), &bDecal))
                    {
                        SetCVarBool("wm_hs_wall_decal", bDecal);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "cs2_hs_set_decal %d", bDecal ? 1 : 0);
                        ExecCmd(cmd);
                    }
                }
                Tac_EndModuleCard();
            }

            if (!bHsEn) ImGui::EndDisabled();

            ImGui::Spacing();

            if (Tac_BeginModuleCard("vis_hs_test", Loc("Быстрый тест", "Quick Test"), cW, 0.0f))
            {
                if (Tac_Button(Loc("Тест: Убийство в шлем (Kill)", "Test: Helmet Kill"), ImVec2(-1, 32.0f * scale), TAC_BTN_PRIMARY))
                    ExecCmd("wm_hs_test_kill");

                ImGui::Spacing();

                if (Tac_Button(Loc("Тест: Динк по шлему (без убийства)", "Test: Helmet Dink (Non-Lethal)"), ImVec2(-1, 30.0f * scale), TAC_BTN_SECONDARY))
                    ExecCmd("wm_hs_test_dink");

                ImGui::Spacing();

                if (Tac_Button(Loc("Тест: Без шлема (Gush Kill)", "Test: Unarmored Kill (Gush)"), ImVec2(-1, 30.0f * scale), TAC_BTN_SECONDARY))
                    ExecCmd("wm_hs_test_flesh");

                if (hsMode == 1)
                {
                    ImGui::Spacing();
                    if (Tac_Button(Loc("Тест: Обычный фраг (KillCard)", "Test: Normal Kill (KillCard)"), ImVec2(-1, 30.0f * scale), TAC_BTN_SECONDARY))
                        ExecCmd("wm_hs_test_bodykill");
                }
            }
            Tac_EndModuleCard();

            ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
        }
        ImGui::EndChild();
        return;
    }

    // Pinned, prominent X-Ray Target Filter toggle bar (applies to Player ESP and Chams / Glow)
    if (s_iSubTabVisuals == 0 || s_iSubTabVisuals == 1)
    {
        const TacPalette& p = MasterTheme_GetPalette();
        bool bHumansOnly = GetCVarBool("spec_xray_humans_only", false);

        float barW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float barH = 54.0f * scale;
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

        // Panel background + clear accent tint wash when active
        dl->AddRectFilled(barPos, barMax, ImGui::ColorConvertFloat4ToU32(p.Panel), rounding);
        if (bHumansOnly)
        {
            ImVec4 tint = p.Accent;
            tint.w = MasterTheme_IsDark() ? 0.14f : 0.10f;
            dl->AddRectFilled(barPos, barMax, ImGui::ColorConvertFloat4ToU32(tint), rounding);
        }

        // Crisp border & bold left accent indicator bar
        ImU32 borderCol = ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.BorderInk);
        ImU32 stripCol  = ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.Muted);
        dl->AddRect(barPos, barMax, borderCol, rounding, 0, bHumansOnly ? 2.0f : 1.5f);
        dl->AddRectFilled(barPos, ImVec2(barPos.x + 6.0f * scale, barMax.y), stripCol);

        // 1px top inner bevel
        dl->AddLine(
            ImVec2(barPos.x + 6.0f * scale, barPos.y + 1.0f),
            ImVec2(barMax.x - 1.0f, barPos.y + 1.0f),
            ImGui::ColorConvertFloat4ToU32(p.Bevel), 1.0f);

        // Right-aligned large tactile ON/OFF toggle switch
        float padR = 14.0f * scale;
        float swW = 94.0f * scale;
        float swH = 30.0f * scale;
        float swX = barMax.x - padR - swW;
        float swY = barPos.y + (barH - swH) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(swX, swY));
        bool swPressed = ImGui::InvisibleButton("##xray_humans_only_toggle", ImVec2(swW, swH));
        bool swHovered = ImGui::IsItemHovered();
        if (swPressed)
        {
            bHumansOnly = !bHumansOnly;
            SetCVarBool("spec_xray_humans_only", bHumansOnly);
            MasterMenu_PlayClickSFX();
        }

        ImFont* boldFont = MasterTheme_GetFontBold();
        if (!boldFont) boldFont = ImGui::GetFont();
        ImFont* regFont = MasterTheme_GetFontRegular();
        if (!regFont) regFont = ImGui::GetFont();
        ImFont* monoBold = MasterTheme_GetFontMonoBold();
        if (!monoBold) monoBold = boldFont;

        // Track fill & border
        ImVec4 trackCol = bHumansOnly ? (swHovered ? p.AccentHover : p.Accent)
                                      : (swHovered ? p.PanelHi : p.Well);
        ImVec4 trackBorder = bHumansOnly ? (swHovered ? p.Ink : p.AccentDark)
                                         : (swHovered ? p.Ink : p.BorderInk);
        dl->AddRectFilled(ImVec2(swX, swY), ImVec2(swX + swW, swY + swH),
                          ImGui::ColorConvertFloat4ToU32(trackCol), rounding);
        dl->AddRect(ImVec2(swX, swY), ImVec2(swX + swW, swY + swH),
                    ImGui::ColorConvertFloat4ToU32(trackBorder), rounding, 0, 1.5f);

        // Sliding knob
        float knobPad = 3.0f * scale;
        float knobW = 34.0f * scale;
        float knobH = swH - knobPad * 2.0f;
        float knobX = bHumansOnly ? (swX + swW - knobPad - knobW) : (swX + knobPad);
        float knobY = swY + knobPad;
        ImVec4 knobCol = bHumansOnly ? p.HeaderBg : p.Panel;
        if (!bHumansOnly && !MasterTheme_IsDark())
            knobCol = ImVec4(0.98f, 0.98f, 0.97f, 1.0f);
        dl->AddRectFilled(ImVec2(knobX, knobY), ImVec2(knobX + knobW, knobY + knobH),
                          ImGui::ColorConvertFloat4ToU32(knobCol), rounding);
        dl->AddRect(ImVec2(knobX, knobY), ImVec2(knobX + knobW, knobY + knobH),
                    ImGui::ColorConvertFloat4ToU32(p.BorderInk), rounding, 0, 1.0f);

        // Tactile grip ticks on knob center
        float gripCx = knobX + knobW * 0.5f;
        float gripY0 = knobY + 6.0f * scale;
        float gripY1 = knobY + knobH - 6.0f * scale;
        ImU32 gripCol = ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.Muted);
        dl->AddLine(ImVec2(gripCx - 3.0f * scale, gripY0), ImVec2(gripCx - 3.0f * scale, gripY1), gripCol, 1.5f);
        dl->AddLine(ImVec2(gripCx + 3.0f * scale, gripY0), ImVec2(gripCx + 3.0f * scale, gripY1), gripCol, 1.5f);

        // Status text inside switch track (opposite knob)
        const char* swTxt = bHumansOnly ? Loc("ВКЛ", "ON") : Loc("ВЫКЛ", "OFF");
        float swTxtSize = ImMin(monoBold->FontSize, 13.0f * scale);
        ImVec2 swTxtSz = monoBold->CalcTextSizeA(swTxtSize, FLT_MAX, 0.0f, swTxt);
        float zoneX0 = bHumansOnly ? (swX + knobPad) : (knobX + knobW);
        float zoneX1 = bHumansOnly ? knobX : (swX + swW - knobPad);
        float swTxtX = zoneX0 + ((zoneX1 - zoneX0) - swTxtSz.x) * 0.5f;
        float swTxtY = swY + (swH - swTxtSz.y) * 0.5f;
        ImU32 swTxtCol = ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.AccentText : p.InkSoft);
        dl->AddText(monoBold, swTxtSize, ImVec2(swTxtX, swTxtY), swTxtCol, swTxt);

        // Left text stack (title + inline status pill + concise status hint)
        float textX = barPos.x + 16.0f * scale;
        float maxRowW = ImMax(1.0f, swX - textX - 16.0f * scale);

        const char* titleTxt = Loc("ВХ ТОЛЬКО НА ИГРОКОВ (БЕЗ БОТОВ)", "WH: REAL PLAYERS ONLY (NO BOTS)");
        const char* pillTxt  = bHumansOnly ? Loc("ТОЛЬКО ЛЮДИ", "HUMANS ONLY")
                                           : Loc("ВСЕ ЦЕЛИ", "ALL TARGETS");
        const char* descTxt  = bHumansOnly
            ? Loc("Боты скрыты: боксы, скелет, лучи и Glow только на реальных игроках", "Bots hidden: boxes, skeleton, rays & Glow on real players only")
            : Loc("ВХ и Glow сейчас отображаются и на людях, и на ботах", "WH & Glow currently shown on both humans and bots");

        float titleY = barPos.y + 8.0f * scale;
        float descY  = barPos.y + 30.0f * scale;
        float titleSize = boldFont->FontSize;
        float descSize  = ImMin(regFont->FontSize, 12.5f * scale);

        // Compute inline pill width so title + pill never collide
        float pillFontSz = ImMin(monoBold->FontSize, 11.0f * scale);
        ImVec2 pillTxtSz = monoBold->CalcTextSizeA(pillFontSz, FLT_MAX, 0.0f, pillTxt);
        float pillPadX = 7.0f * scale;
        float pillW = pillTxtSz.x + pillPadX * 2.0f;
        float pillH = 18.0f * scale;
        float pillGap = 10.0f * scale;

        ImVec2 fullTitleSz = boldFont->CalcTextSizeA(titleSize, FLT_MAX, 0.0f, titleTxt);
        float maxTitleW = ImMax(1.0f, maxRowW - pillW - pillGap);
        float drawTitleW = ImMin(fullTitleSz.x, maxTitleW);

        Tac_DrawTruncatedText(
            dl, boldFont, titleSize,
            ImVec2(textX, titleY), maxTitleW,
            ImGui::ColorConvertFloat4ToU32(bHumansOnly ? p.Accent : p.Ink),
            titleTxt);

        // Inline status badge pill
        float pillX = textX + drawTitleW + pillGap;
        float pillY = titleY + (titleSize - pillH) * 0.5f;
        if (pillX + pillW <= textX + maxRowW + 1.0f)
        {
            ImVec4 pillBg = bHumansOnly ? p.Accent : p.Well;
            ImVec4 pillFg = bHumansOnly ? p.AccentText : p.InkSoft;
            ImVec4 pillBr = bHumansOnly ? p.AccentDark : p.BorderInk;
            dl->AddRectFilled(ImVec2(pillX, pillY), ImVec2(pillX + pillW, pillY + pillH),
                              ImGui::ColorConvertFloat4ToU32(pillBg), 2.0f * scale);
            dl->AddRect(ImVec2(pillX, pillY), ImVec2(pillX + pillW, pillY + pillH),
                        ImGui::ColorConvertFloat4ToU32(pillBr), 2.0f * scale, 0, 1.0f);
            dl->AddText(monoBold, pillFontSz,
                        ImVec2(pillX + pillPadX, pillY + (pillH - pillTxtSz.y) * 0.5f),
                        ImGui::ColorConvertFloat4ToU32(pillFg), pillTxt);
        }

        Tac_DrawTruncatedText(
            dl, regFont, descSize,
            ImVec2(textX, descY), maxRowW,
            ImGui::ColorConvertFloat4ToU32(p.InkSoft),
            descTxt);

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
