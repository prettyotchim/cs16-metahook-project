#include "tab_match.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "master_menu.h"
#include "master_menu_gui.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>

void DrawTab_Match(float scale, int* pMapLaunchMode)
{
    const TacPalette& p = MasterTheme_GetPalette();

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    float col2W = ImMax(1.0f, availW - colW - colGap);

    auto LaunchModeMap = [&](int mode, const char* mapName)
    {
        SetCVarInt("amx_gamemode", mode);
        if (pMapLaunchMode)
            *pMapLaunchMode = mode;

        MasterMenu_SendWeaponsSync();

        char cmd[128];
        snprintf(cmd, sizeof(cmd), "amx_set_gamemode %d", mode);
        ExecCmd(cmd);
        snprintf(cmd, sizeof(cmd), "amx_csdm_change_map \"%s\"", mapName);
        ExecCmd(cmd);
        MasterMenu_Close();
    };

    // =========================================================================
    // COLUMN 1: MODES & GAMEPLAY + QUICK LAUNCH
    // =========================================================================
    ImGui::BeginChild("MatchSub0Col1", ImVec2(colW, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("MatchGameModeCard", Loc("Режим игры", "Game Mode")))
        {
            int curMode = ImClamp(GetCVarInt("amx_gamemode", 0), 0, 2);
            const char* modeNames[3] = {
                "Deathmatch",
                "Solo Fast Retake",
                Loc("Эскалация", "Escalation")
            };

            if (Tac_Segmented("GameModeSeg", &curMode, modeNames, 3, 28.0f))
            {
                SetCVarInt("amx_gamemode", curMode);
                if (pMapLaunchMode)
                    *pMapLaunchMode = curMode;

                MasterMenu_SendWeaponsSync();

                char cmd[64];
                snprintf(cmd, sizeof(cmd), "amx_set_gamemode %d", curMode);
                ExecCmd(cmd);

                if (curMode == 2)
                {
                    bool bEscaBox = GetCVarBool("esca_spawn_box", false);
                    float escaDur = ImClamp(GetCVarFloat("esca_spawn_box_dur", 1.2f), 0.5f, 2.0f);
                    snprintf(cmd, sizeof(cmd), "esca_set_spawn_box %d %.2f", bEscaBox ? 1 : 0, escaDur);
                    ExecCmd(cmd);
                }
            }

            if (curMode == 1) // Solo Fast Retake
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                bool bRetakeAbil = GetCVarBool("retake_abilities", false);
                int rBots = ImClamp(GetCVarInt("retake_bots", 4), 3, 5);
                int rC4 = ImClamp(GetCVarInt("retake_c4_time", 25), 15, 40);

                auto SendRetakeConfig = [&]()
                {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "retake_set_config %d %d %d", bRetakeAbil ? 1 : 0, rBots, rC4);
                    ExecCmd(cmd);
                };

                if (Tac_Toggle(Loc("Способности в Retake", "Abilities in Retake"), &bRetakeAbil))
                {
                    SetCVarBool("retake_abilities", bRetakeAbil);
                    SendRetakeConfig();
                }

                if (Tac_SliderInt(Loc("Боты защиты", "Defender Bots"), &rBots, 3, 5, "%d"))
                {
                    SetCVarInt("retake_bots", rBots);
                    SendRetakeConfig();
                }

                if (Tac_SliderInt(Loc("Таймер C4", "C4 Timer"), &rC4, 15, 40, Loc("%d сек", "%d s")))
                {
                    SetCVarInt("retake_c4_time", rC4);
                    SendRetakeConfig();
                }
            }
            else if (curMode == 2) // Escalation
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                bool bEscaBox = GetCVarBool("esca_spawn_box", false);
                float escaDur = ImClamp(GetCVarFloat("esca_spawn_box_dur", 1.2f), 0.5f, 2.0f);

                auto SendEscaBoxConfig = [&]()
                {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "esca_set_spawn_box %d %.2f", bEscaBox ? 1 : 0, escaDur);
                    ExecCmd(cmd);
                };

                if (Tac_Toggle(Loc("Подсветка ботов при спавне (ВХ)", "Spawn Bot Highlight (WH Boxes)"), &bEscaBox))
                {
                    SetCVarBool("esca_spawn_box", bEscaBox);
                    SendEscaBoxConfig();
                }

                if (!bEscaBox) ImGui::BeginDisabled();
                if (Tac_SliderFloat(Loc("Длительность подсветки", "Highlight Duration"), &escaDur, 0.5f, 2.0f, Loc("%.1f сек", "%.1f s"), 0.1f))
                {
                    SetCVarFloat("esca_spawn_box_dur", escaDur);
                    SendEscaBoxConfig();
                }
                if (!bEscaBox) ImGui::EndDisabled();

                ImGui::Spacing();

                static const char* const s_EscaMaps[4] = { "gauntlet_arena", "gauntlet_aqueduct", "gauntlet_foundry", "aim_training_outside" };
                static const char* const s_EscaLabels[4] = { "Arena", "Aqueduct", "Foundry", "Training" };
                int escaPick = -1;
                if (Tac_PresetGrid("EscaDirectMaps", &escaPick, s_EscaLabels, 4, 2, 28.0f) && escaPick >= 0 && escaPick < 4)
                {
                    LaunchModeMap(2, s_EscaMaps[escaPick]);
                }
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            bool bRoundResetAbil = GetCVarBool("amx_abilities_round_reset", true);
            if (Tac_Toggle(Loc("Сброс способностей каждый раунд", "Reset abilities every new round"), &bRoundResetAbil))
            {
                SetCVarBool("amx_abilities_round_reset", bRoundResetAbil);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "amx_set_abilities_round_reset %d", bRoundResetAbil ? 1 : 0);
                ExecCmd(cmd);
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("QuickModeLaunchCard", Loc("Быстрый запуск режима", "Quick Mode Launch")))
        {
            ImGui::TextColored(p.InkSoft, "%s", "Solo Fast Retake:");
            static const char* const s_QuickRtkMaps[3] = { "de_dust2", "de_mirage", "de_inferno" };
            static const char* const s_QuickRtkLabels[3] = { "Dust2", "Mirage", "Inferno" };
            int rtkPick = -1;
            if (Tac_PresetGrid("QuickRetakeGrid", &rtkPick, s_QuickRtkLabels, 3, 3, 28.0f) && rtkPick >= 0 && rtkPick < 3)
            {
                LaunchModeMap(1, s_QuickRtkMaps[rtkPick]);
            }

            ImGui::Spacing();

            ImGui::TextColored(p.InkSoft, "%s", Loc("Эскалация:", "Escalation:"));
            static const char* const s_QuickEscaMaps[4] = { "gauntlet_arena", "gauntlet_aqueduct", "gauntlet_foundry", "aim_training_outside" };
            static const char* const s_QuickEscaLabels[4] = { "Arena", "Aqueduct", "Foundry", "Training" };
            int escaPick = -1;
            if (Tac_PresetGrid("QuickEscaGrid", &escaPick, s_QuickEscaLabels, 4, 2, 28.0f) && escaPick >= 0 && escaPick < 4)
            {
                LaunchModeMap(2, s_QuickEscaMaps[escaPick]);
            }
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, colGap);

    // =========================================================================
    // COLUMN 2: DEATHMATCH UPGRADES & MOVEMENT
    // =========================================================================
    ImGui::BeginChild("MatchSub0Col2", ImVec2(col2W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("DmUpgradesCard", Loc("Улучшения Deathmatch и Движение", "Deathmatch Upgrades & Movement")))
        {
            // 1) Kill-Pulse WH
            bool bKp = GetCVarBool("dm_killpulse", false);
            float kpDur = ImClamp(GetCVarFloat("dm_killpulse_dur", 2.5f), 2.0f, 3.0f);

            if (Tac_Toggle(Loc("Kill-Pulse WH (скан при фраге)", "Kill-Pulse WH (Scan on Kill)"), &bKp))
            {
                SetCVarBool("dm_killpulse", bKp);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "dm_set_killpulse %d %.2f", bKp ? 1 : 0, kpDur);
                ExecCmd(cmd);
            }

            if (!bKp) ImGui::BeginDisabled();
            if (Tac_SliderFloat(Loc("Длительность Kill-Pulse", "Kill-Pulse Duration"), &kpDur, 2.0f, 3.0f, Loc("%.1f сек", "%.1f s"), 0.1f))
            {
                SetCVarFloat("dm_killpulse_dur", kpDur);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "dm_set_killpulse %d %.2f", bKp ? 1 : 0, kpDur);
                ExecCmd(cmd);
            }
            if (!bKp) ImGui::EndDisabled();

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            // 2) Last Stand (<HP vignette)
            bool bLs = GetCVarBool("wm_last_stand", false);
            float lsStr = ImClamp(GetCVarFloat("wm_last_stand_strength", 0.62f), 0.20f, 0.95f);
            int lsHp = ImClamp(GetCVarInt("wm_last_stand_hp", 30), 15, 50);

            if (Tac_Toggle(Loc("Last Stand (виньетка при низком HP)", "Last Stand (Low HP Vignette)"), &bLs))
            {
                SetCVarBool("wm_last_stand", bLs);
                if (GetCVarFloat("wm_last_stand_hp", 30.0f) < 15.0f)
                    SetCVarFloat("wm_last_stand_hp", 30.0f);
            }

            if (!bLs) ImGui::BeginDisabled();
            if (Tac_SliderFloat(Loc("Интенсивность Last Stand", "Last Stand Strength"), &lsStr, 0.20f, 0.95f, "%.2f", 0.01f))
            {
                SetCVarFloat("wm_last_stand_strength", lsStr);
            }
            if (Tac_SliderInt(Loc("Порог HP Last Stand", "Last Stand HP Threshold"), &lsHp, 15, 50, "%d HP", 1))
            {
                SetCVarInt("wm_last_stand_hp", lsHp);
            }
            if (!bLs) ImGui::EndDisabled();

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            // 3) Bounty Target
            bool bBounty = GetCVarBool("dm_bounty", false);
            int wpnMode = ImClamp(GetCVarInt("dm_bounty_weapon_mode", 1), 0, 2);

            if (Tac_Toggle(Loc("Охота за целью (Bounty)", "Bounty Target Hunt"), &bBounty))
            {
                SetCVarBool("dm_bounty", bBounty);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "dm_set_bounty %d %d", bBounty ? 1 : 0, wpnMode);
                ExecCmd(cmd);
            }

            if (!bBounty) ImGui::BeginDisabled();
            const char* bountyWpnModes[3] = {
                Loc("Сохранять", "Keep"),
                Loc("Случайное", "Random"),
                Loc("По кругу", "Cycle")
            };
            if (Tac_Combo(Loc("Оружие за Bounty", "Bounty Weapon"), &wpnMode, bountyWpnModes, 3))
            {
                SetCVarInt("dm_bounty_weapon_mode", wpnMode);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "dm_set_bounty %d %d", bBounty ? 1 : 0, wpnMode);
                ExecCmd(cmd);
            }
            if (!bBounty) ImGui::EndDisabled();

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            // 4) Smart Spawn Density
            bool bSmartSpawn = GetCVarBool("csdm_smart_spawn", true);
            if (Tac_Toggle(Loc("Умный спавн ботов (500-1400u)", "Smart Bot Spawn (500-1400u)"), &bSmartSpawn))
            {
                SetCVarBool("csdm_smart_spawn", bSmartSpawn);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "csdm_set_smart_spawn %d", bSmartSpawn ? 1 : 0);
                ExecCmd(cmd);
            }

            // 5) Headshot Refill
            bool bHsRefill = GetCVarBool("dm_hs_refill", false);
            if (Tac_Toggle(Loc("Хэдшот: полная обойма + 25 HP", "Headshot: Full Clip + 25 HP"), &bHsRefill))
            {
                SetCVarBool("dm_hs_refill", bHsRefill);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "dm_set_hs_refill %d", bHsRefill ? 1 : 0);
                ExecCmd(cmd);
            }

            // 6) Auto Bunnyhop
            bool bBhop = GetCVarBool("spec_bhop", false);
            if (Tac_Toggle(Loc("Авто-распрыжка (Bunnyhop)", "Auto Bunnyhop (Bhop)"), &bBhop))
            {
                SetCVarBool("spec_bhop", bBhop);
                MasterMenu_ApplyBhop();
            }
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();
}
