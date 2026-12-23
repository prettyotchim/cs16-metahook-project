#include "tab_abilities.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "master_menu.h"
#include "master_menu_gui.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>

void DrawTab_Abilities(float scale, int* pWaitingAbilityIdx)
{
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);

    // -------------------------------------------------------------------------
    // Top Strip: amx_abilities_round_reset Toggle + right-aligned Reset Binds
    // -------------------------------------------------------------------------
    float stripH = 44.0f * scale;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.Panel);
    ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * scale, 8.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 2.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.5f);

    if (ImGui::BeginChild("AbilitiesTopStrip", ImVec2(availW, stripH), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar))
    {
        float innerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float btnGap = 14.0f * scale;
        float resetW = ImClamp(230.0f * scale, 150.0f * scale, innerW * 0.44f);
        float toggleW = ImMax(1.0f, innerW - resetW - btnGap);

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("AbilitiesResetToggleWrap", ImVec2(toggleW, 28.0f * scale), false, ImGuiWindowFlags_NoScrollbar))
        {
            bool bRoundReset = GetCVarBool("amx_abilities_round_reset", true);
            if (Tac_Toggle(Loc("Сброс способностей каждый раунд", "Reset abilities every new round"), &bRoundReset))
            {
                SetCVarBool("amx_abilities_round_reset", bRoundReset);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "amx_set_abilities_round_reset %d", bRoundReset ? 1 : 0);
                ExecCmd(cmd);
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        ImGui::SameLine(0.0f, btnGap);

        if (Tac_Button(Loc("Сбросить бинды по умолчанию", "Reset Default Binds"), ImVec2(resetW, 28.0f * scale), TAC_BTN_DARK))
        {
            if (pWaitingAbilityIdx)
                *pWaitingAbilityIdx = -1;
            MasterMenu_ResetAbilityBinds();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);

    ImGui::Spacing();

    // -------------------------------------------------------------------------
    // 3x2 Card Grid (all 6 cards fit cleanly without scrolling)
    // -------------------------------------------------------------------------
    const int numCols = 3;
    const int numRows = 2;
    float colSpacing = 12.0f * scale;
    float rowSpacing = 12.0f * scale;
    float shadowMargin = 3.0f * scale;

    float gridAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x - shadowMargin);
    float gridAvailH = ImMax(120.0f * scale, ImGui::GetContentRegionAvail().y - shadowMargin);

    float cardW = floorf((gridAvailW - colSpacing * (float)(numCols - 1)) / (float)numCols);
    float cardH = floorf((gridAvailH - rowSpacing * (float)(numRows - 1)) / (float)numRows);

    ImVec2 gridOrigin = ImGui::GetCursorScreenPos();

    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = regFont;

    for (int i = 0; i < NUM_SERVER_ABILITIES; ++i)
    {
        int col = i % numCols;
        int row = i / numCols;

        ImVec2 cardPos(
            gridOrigin.x + (float)col * (cardW + colSpacing),
            gridOrigin.y + (float)row * (cardH + rowSpacing)
        );
        ImGui::SetCursorScreenPos(cardPos);

        const char* abName = (g_MasterSettings.language == 1 && g_ServerAbilities[i].name_en)
                                 ? g_ServerAbilities[i].name_en
                                 : g_ServerAbilities[i].name;

        char cardId[32];
        snprintf(cardId, sizeof(cardId), "AbilityCard_%d", i);

        if (Tac_BeginModuleCard(cardId, abName, cardW, cardH, ImGuiWindowFlags_NoScrollbar))
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float innerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float btnH = 28.0f * scale;
            float btnGapY = 8.0f * scale;
            // Inside card: cursor starts at 38*scale below top, bottom padding is 10*scale
            float innerAvailH = ImMax(48.0f * scale, cardH - 48.0f * scale);
            float imgH = ImMax(36.0f * scale, innerAvailH - btnH - btnGapY);

            // 1. Ability Image Preview or Clean Themed Placeholder
            GLuint texId = GetAbilityTexture(g_ServerAbilities[i].id);
            ImVec2 imgP0 = ImGui::GetCursorScreenPos();
            ImVec2 imgP1(imgP0.x + innerW, imgP0.y + imgH);
            ImGui::Dummy(ImVec2(innerW, imgH));

            if (texId != 0)
            {
                dl->AddImage((ImTextureID)(intptr_t)texId, imgP0, imgP1, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f));
                dl->AddRect(imgP0, imgP1, ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);
            }
            else
            {
                dl->AddRectFilled(imgP0, imgP1, ImGui::GetColorU32(p.Well));
                dl->AddRectFilled(imgP0, ImVec2(imgP0.x + 3.0f * scale, imgP1.y), ImGui::GetColorU32(p.Accent));
                dl->AddRect(imgP0, imgP1, ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);

                const char* cmdTxt = g_ServerAbilities[i].cmd ? g_ServerAbilities[i].cmd : g_ServerAbilities[i].id;
                if (cmdTxt && cmdTxt[0])
                {
                    ImVec2 txtSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, cmdTxt);
                    float maxTxtW = ImMax(0.0f, innerW - 16.0f * scale);
                    float tx = (txtSz.x <= maxTxtW) ? (imgP0.x + (innerW - txtSz.x) * 0.5f) : (imgP0.x + 8.0f * scale);
                    float ty = imgP0.y + (imgH - monoBold->FontSize) * 0.5f;
                    Tac_DrawTruncatedText(dl, monoBold, monoBold->FontSize, ImVec2(tx, ty), maxTxtW, ImGui::GetColorU32(p.Muted), cmdTxt);
                }
            }

            // 2. Bind Button + Danger Unbind [X] Button
            ImGui::SetCursorScreenPos(ImVec2(imgP0.x, imgP1.y + btnGapY));

            float unbindW = 32.0f * scale;
            float btnSpacing = 6.0f * scale;
            float bindW = ImMax(40.0f * scale, innerW - unbindW - btnSpacing);

            bool isWaiting = (pWaitingAbilityIdx && *pWaitingAbilityIdx == i);
            if (isWaiting)
            {
                char waitBuf[64];
                snprintf(waitBuf, sizeof(waitBuf), "%s##wait_%d", Loc("Нажмите клавишу...", "Press key..."), i);
                if (Tac_Button(waitBuf, ImVec2(bindW, btnH), TAC_BTN_PRIMARY))
                {
                    *pWaitingAbilityIdx = -1;
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("Нажмите любую клавишу на клавиатуре или кнопку мыши (Mouse 3/4/5), либо ESC для отмены",
                                                "Press any keyboard key or mouse button (Mouse 3/4/5), or ESC to cancel"));
                }
            }
            else
            {
                char keyDisplay[32];
                if (g_ServerAbilities[i].boundKey[0])
                    FormatKeyDisplay(g_ServerAbilities[i].boundKey, keyDisplay, sizeof(keyDisplay));
                else
                    snprintf(keyDisplay, sizeof(keyDisplay), "--");

                char bindBtnText[64];
                snprintf(bindBtnText, sizeof(bindBtnText), "%s: %s##bind_%d", Loc("Бинд", "Bind"), keyDisplay, i);

                if (Tac_Button(bindBtnText, ImVec2(bindW, btnH), TAC_BTN_SECONDARY))
                {
                    if (pWaitingAbilityIdx)
                        *pWaitingAbilityIdx = i;
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("Кликните, чтобы назначить клавишу быстрого использования способности",
                                                "Click to assign key for quick ability activation"));
                }
            }

            ImGui::SameLine(0.0f, btnSpacing);

            char unbindId[32];
            snprintf(unbindId, sizeof(unbindId), "X##unbind_%d", i);
            if (Tac_Button(unbindId, ImVec2(unbindW, btnH), TAC_BTN_DANGER))
            {
                if (isWaiting && pWaitingAbilityIdx)
                    *pWaitingAbilityIdx = -1;
                MasterMenu_SetAbilityBind(i, "");
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc("Сбросить / удалить бинд для этой способности", "Clear / unbind this ability"));
            }
        }
        Tac_EndModuleCard();
    }

    // Reserve full grid bounds cleanly in parent layout
    ImGui::SetCursorScreenPos(ImVec2(gridOrigin.x, gridOrigin.y + (float)numRows * cardH + (float)(numRows - 1) * rowSpacing));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
}
