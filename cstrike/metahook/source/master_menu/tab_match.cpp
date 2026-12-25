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
            int curMode = ImClamp(GetCVarInt("amx_gamemode", 0), 0, 4);
            const char* modeNames[5] = {
                "DM",
                "Retake",
                Loc("Эскалация", "Escalation"),
                Loc("Снайперы", "Scoutsman"),
                Loc("Снежки", "Snow")
            };

            if (Tac_Segmented("GameModeSeg", &curMode, modeNames, 5, 28.0f))
            {
                SetCVarInt("amx_gamemode", curMode);
                if (pMapLaunchMode && curMode <= 3)
                    *pMapLaunchMode = curMode;

                MasterMenu_SendWeaponsSync();

                char cmd[128];
                snprintf(cmd, sizeof(cmd), "amx_set_gamemode %d", curMode);
                ExecCmd(cmd);

                if (curMode == 2)
                {
                    bool bEscaBox = GetCVarBool("esca_spawn_box", false);
                    float escaDur = ImClamp(GetCVarFloat("esca_spawn_box_dur", 1.2f), 0.5f, 2.0f);
                    snprintf(cmd, sizeof(cmd), "esca_set_spawn_box %d %.2f", bEscaBox ? 1 : 0, escaDur);
                    ExecCmd(cmd);
                }
                else if (curMode == 3)
                {
                    int smGrav = ImClamp(GetCVarInt("sm_gravity", 230), 100, 800);
                    int smAir = ImClamp(GetCVarInt("sm_airaccel", 477), 10, 2000);
                    int smAirAcc = GetCVarBool("sm_air_accuracy", true) ? 1 : 0;
                    int smBots = ImClamp(GetCVarInt("sm_bot_count", 6), 0, 12);
                    int smFair = ImClamp(GetCVarInt("sm_bot_fairness", 1), 0, 3);
                    int smFFA = GetCVarBool("sm_ffa", true) ? 1 : 0;
                    snprintf(cmd, sizeof(cmd), "scoutsman_set_config %d %d %d %d %d %d", smGrav, smAir, smAirAcc, smBots, smFair, smFFA);
                    ExecCmd(cmd);
                }
            }

            auto DrawModeDurationSlider = [&](int modeIdx, const char* cvarName)
            {
                int tl = ImClamp(GetCVarInt(cvarName, 10), 5, 10);
                int prevTl = tl;
                if (Tac_SliderInt(Loc("Длительность матча", "Match Duration"), &tl, 5, 10, Loc("%d мин", "%d min")))
                {
                    if (tl != prevTl)
                    {
                        SetCVarInt(cvarName, tl);
                        char cmd[64];
                        snprintf(cmd, sizeof(cmd), "amx_set_mode_timelimit %d %d", modeIdx, tl);
                        ExecCmd(cmd);
                    }
                }
            };

            if (curMode == 0) // Deathmatch
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                DrawModeDurationSlider(0, "dm_timelimit");
            }
            else if (curMode == 1) // Solo Fast Retake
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

                DrawModeDurationSlider(1, "retake_timelimit");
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

                DrawModeDurationSlider(2, "esca_timelimit");

                ImGui::Spacing();

                static const char* const s_EscaMaps[4] = { "gauntlet_arena", "gauntlet_aqueduct", "gauntlet_foundry", "aim_training_outside" };
                static const char* const s_EscaLabels[4] = { "Arena", "Aqueduct", "Foundry", "Training" };
                int escaPick = -1;
                if (Tac_PresetGrid("EscaDirectMaps", &escaPick, s_EscaLabels, 4, 2, 28.0f) && escaPick >= 0 && escaPick < 4)
                {
                    LaunchModeMap(2, s_EscaMaps[escaPick]);
                }
            }
            else if (curMode == 3) // Flying Scoutsman
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                int smGrav = ImClamp(GetCVarInt("sm_gravity", 230), 100, 800);
                int smAir = ImClamp(GetCVarInt("sm_airaccel", 477), 10, 2000);
                bool bAirAcc = GetCVarBool("sm_air_accuracy", true);
                int smBots = ImClamp(GetCVarInt("sm_bot_count", 6), 0, 12);
                int smFair = ImClamp(GetCVarInt("sm_bot_fairness", 1), 0, 3);
                int smFFA = GetCVarBool("sm_ffa", true) ? 1 : 0;

                auto SendScoutsmanConfig = [&]()
                {
                    char cmd[128];
                    snprintf(cmd, sizeof(cmd), "scoutsman_set_config %d %d %d %d %d %d",
                        smGrav, smAir, bAirAcc ? 1 : 0, smBots, smFair, smFFA);
                    ExecCmd(cmd);
                };

                const char* smTeams[2] = {
                    Loc("Командный DM", "Team DM"),
                    Loc("Каждый сам за себя", "Free-For-All")
                };
                if (Tac_Segmented("ScoutsmanFFASeg", &smFFA, smTeams, 2, 26.0f))
                {
                    SetCVarBool("sm_ffa", smFFA != 0);
                    SendScoutsmanConfig();
                }

                ImGui::Spacing();

                if (Tac_Toggle(Loc("Точность в воздухе (игрокам)", "Mid-Air Accuracy (Humans)"), &bAirAcc))
                {
                    SetCVarBool("sm_air_accuracy", bAirAcc);
                    SendScoutsmanConfig();
                }

                if (Tac_SliderInt(Loc("Гравитация", "Gravity"), &smGrav, 100, 800, "%d"))
                {
                    SetCVarInt("sm_gravity", smGrav);
                    SendScoutsmanConfig();
                }

                if (Tac_SliderInt(Loc("Контроль в воздухе", "Air Accelerate"), &smAir, 10, 2000, "%d"))
                {
                    SetCVarInt("sm_airaccel", smAir);
                    SendScoutsmanConfig();
                }

                if (Tac_SliderInt(Loc("Количество ботов", "Bot Count"), &smBots, 0, 12, "%d"))
                {
                    SetCVarInt("sm_bot_count", smBots);
                    SendScoutsmanConfig();
                }

                const char* fairModes[4] = {
                    Loc("Лёгкий (чиловый)", "Easy (Chill)"),
                    Loc("Сбалансированный", "Balanced"),
                    Loc("Жёсткий (без аимбота)", "Tough (Fair Aim)"),
                    Loc("Классический YaPB", "Classic YaPB")
                };
                if (Tac_Combo(Loc("Баланс ботов", "Bot Fairness"), &smFair, fairModes, 4))
                {
                    SetCVarInt("sm_bot_fairness", smFair);
                    SendScoutsmanConfig();
                }

                DrawModeDurationSlider(3, "sm_timelimit");
            }
            else if (curMode == 4) // Winter Snowball Fight
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(p.InkSoft, "%s",
                    Loc("Новогодний режим «Снежки на Дасте» активен.\nВсе настройки и запуск: Карты -> Зимние -> Снежки.",
                        "Winter Snowball Fight mode is active.\nConfigure & launch in: Maps -> Winter -> Snowballs."));
                ImGui::Spacing();
                DrawModeDurationSlider(4, "snow_timelimit");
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

            ImGui::Spacing();

            ImGui::TextColored(p.InkSoft, "%s", Loc("Перелётные снайперы:", "Flying Scoutsman:"));
            static const char* const s_QuickScoutMaps[6] = { "go_dizzy", "de_lake_csgo", "de_safehouse_csgo", "scoutzknivez_oasis", "cs_office", "cs_assault" };
            static const char* const s_QuickScoutLabels[6] = { "Dizzy", "Lake", "Safehouse", "Oasis", "Office", "Assault" };
            int scoutPick = -1;
            if (Tac_PresetGrid("QuickScoutGrid", &scoutPick, s_QuickScoutLabels, 6, 3, 28.0f) && scoutPick >= 0 && scoutPick < 6)
            {
                LaunchModeMap(3, s_QuickScoutMaps[scoutPick]);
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
            bool bBhop = GetCVarBool("spec_bhop", true);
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
