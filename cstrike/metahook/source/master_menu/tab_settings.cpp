#include "tab_settings.h"
#include "master_demos.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "plugins.h"

#include <metahook.h>
#include <cvardef.h>
#include <cdll_export.h>
#include <net_api.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int   s_iSubTabSettings = 0;
static float s_flSavedVolBeforeMute = 0.0f;
static bool  s_bVolSliderDragging = false;

static float VolumeToSliderPos(float vol)
{
    if (vol <= 0.0f) return 0.0f;
    if (vol >= 1.0f) return 1.0f;
    return powf(vol, 0.25f);
}

static float SliderPosToVolume(float t)
{
    if (t <= 0.005f) return 0.0f;
    if (t >= 0.995f) return 1.0f;
    float v = t * t * t * t;
    if (v < 0.01f)
        v = floorf(v * 10000.0f + 0.5f) / 10000.0f;
    else if (v < 0.1f)
        v = floorf(v * 1000.0f + 0.5f) / 1000.0f;
    else
        v = floorf(v * 100.0f + 0.5f) / 100.0f;
    return ImClamp(v, 0.0f, 1.0f);
}

static void FormatVolumeLabel(float vol, char* out, size_t outSize)
{
    if (vol <= 0.0f)
    {
        snprintf(out, outSize, "%s", Loc("ВЫКЛ (0)", "MUTED (0)"));
        return;
    }
    if (vol < 0.01f)
        snprintf(out, outSize, "%.4f", vol);
    else if (vol < 0.1f)
        snprintf(out, outSize, "%.3f", vol);
    else
        snprintf(out, outSize, "%.2f", vol);

    size_t len = strlen(out);
    while (len > 3 && out[len - 1] == '0' && out[len - 2] != '.')
        out[--len] = '\0';
}

static void ApplyGameVolume(float newVol, bool writeCfg)
{
    if (newVol < 0.0f) newVol = 0.0f;
    if (newVol > 2.0f) newVol = 2.0f;
    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue("volume", newVol);
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("volume");
        if (cv) cv->value = newVol;
    }
    if (writeCfg && gEngfuncs.pfnClientCmd)
        gEngfuncs.pfnClientCmd("host_writeconfig\n");
}

void TabSettings_SetSubTab(int idx)
{
    if (idx < 0) idx = 0;
    if (idx > 6) idx = 6;
    s_iSubTabSettings = idx;
}
static char  s_szConfigFeedback[160] = "";
static float s_flConfigFeedbackTimer = 0.0f;

static void DrawDiagnosticRow(ImDrawList* dl, const TacPalette& p, float scale,
                              ImFont* regFont, ImFont* monoBold,
                              const char* label, const char* value, bool drawSeparator)
{
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float rowH = 24.0f * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::Dummy(ImVec2(availW, rowH));
    bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);

    ImVec2 valSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, value ? value : "");
    float maxValW = ImMin(valSz.x, availW * 0.58f);
    float valX = pos.x + availW - maxValW;
    float valY = pos.y + (rowH - monoBold->FontSize) * 0.5f;

    float maxLabelW = ImMax(0.0f, valX - pos.x - 12.0f * scale);
    float labelY = pos.y + (rowH - regFont->FontSize) * 0.5f;

    bool labelTrunc = false;
    bool valTrunc = false;
    Tac_DrawTruncatedText(dl, regFont, regFont->FontSize, ImVec2(pos.x, labelY), maxLabelW,
                          ImGui::GetColorU32(p.InkSoft), label, &labelTrunc);
    Tac_DrawTruncatedText(dl, monoBold, monoBold->FontSize, ImVec2(valX, valY), maxValW,
                          ImGui::GetColorU32(p.Ink), value ? value : "", &valTrunc);

    if ((labelTrunc || valTrunc) && hovered)
    {
        ImGui::BeginTooltip();
        ImGui::Text("%s: %s", label ? label : "", value ? value : "");
        ImGui::EndTooltip();
    }

    if (drawSeparator)
    {
        dl->AddLine(ImVec2(pos.x, pos.y + rowH - 1.0f),
                    ImVec2(pos.x + availW, pos.y + rowH - 1.0f),
                    ImGui::GetColorU32(p.LineSoft), 1.0f);
    }
}

void DrawTab_Settings(float scale, float fps,
                      bool* pbWaitingMenuBind,
                      bool* pbWaitingTPKey,
                      bool* pbWaitingXRayKey,
                      bool* pbWaitingSwapKey,
                      bool* pbWaitingInspectBind,
                      int* piWaitingDemoBind)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    const char* subTabs[7] = {
        Loc("Клавиши", "Hotkeys"),
        Loc("Конфиг", "Config"),
        Loc("VAC", "VAC"),
        Loc("Сеть", "Network"),
        Loc("Система", "System"),
        Loc("Звук", "Audio"),
        Loc("Демки", "Demos")
    };
    Tac_Segmented("##settings_subtabs", &s_iSubTabSettings, subTabs, 7, 28.0f);
    if (s_iSubTabSettings != 6 && piWaitingDemoBind)
        *piWaitingDemoBind = -1;
    ImGui::Spacing();

    if (s_iSubTabSettings == 0)
    {
        // ---------------------------------------------------------------------
        // Subtab 0: Hotkeys
        // ---------------------------------------------------------------------
        if (Tac_BeginModuleCard("settings_hotkeys", Loc("НАЗНАЧЕНИЕ ГОРЯЧИХ КЛАВИШ", "HOTKEY BINDINGS"), 0.0f, 0.0f))
        {
            char vkBuf[32] = { 0 };
            char dispBuf[32] = { 0 };

            // 1. Menu Toggle Key (g_MasterSettings.menu_key) - outClearClicked = nullptr so it cannot be unbound to 0
            {
                const char* gsKey = VirtualKeyToGoldSrcKey(g_MasterSettings.menu_key, vkBuf, sizeof(vkBuf));
                FormatKeyDisplay(gsKey, dispBuf, sizeof(dispBuf));
                bool waiting = (pbWaitingMenuBind && *pbWaitingMenuBind);
                if (Tac_KeybindRow("hk_menu_toggle",
                                   Loc("Клавиша открытия Master Menu", "Master Menu Toggle Key"),
                                   dispBuf, waiting, nullptr))
                {
                    if (pbWaitingMenuBind) *pbWaitingMenuBind = true;
                    if (pbWaitingTPKey) *pbWaitingTPKey = false;
                    if (pbWaitingXRayKey) *pbWaitingXRayKey = false;
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = false;
                    if (pbWaitingInspectBind) *pbWaitingInspectBind = false;
                }
            }

            // 2. X-Ray Toggle Key (spec_xray_key - GoldSrc string)
            {
                const char* xrayKey = GetCVarString("spec_xray_key", "x");
                FormatKeyDisplay(xrayKey, dispBuf, sizeof(dispBuf));
                bool clrXRay = false;
                bool waiting = (pbWaitingXRayKey && *pbWaitingXRayKey);
                if (Tac_KeybindRow("hk_xray_toggle",
                                   Loc("Быстрое переключение X-Ray (ESP)", "Quick X-Ray (ESP) Toggle Key"),
                                   dispBuf, waiting, &clrXRay))
                {
                    if (pbWaitingXRayKey) *pbWaitingXRayKey = true;
                    if (pbWaitingMenuBind) *pbWaitingMenuBind = false;
                    if (pbWaitingTPKey) *pbWaitingTPKey = false;
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = false;
                    if (pbWaitingInspectBind) *pbWaitingInspectBind = false;
                }
                if (clrXRay)
                {
                    SetCVarString("spec_xray_key", "");
                }
            }

            // 3. Third-Person Camera Key (spec_tp_key - Windows VK int)
            {
                int tpVk = GetCVarInt("spec_tp_key", 69);
                if (tpVk > 0)
                {
                    const char* gsKey = VirtualKeyToGoldSrcKey(tpVk, vkBuf, sizeof(vkBuf));
                    FormatKeyDisplay(gsKey, dispBuf, sizeof(dispBuf));
                }
                else if (g_ServerAbilities[5].boundKey[0])
                {
                    FormatKeyDisplay(g_ServerAbilities[5].boundKey, dispBuf, sizeof(dispBuf));
                }
                else
                {
                    FormatKeyDisplay("", dispBuf, sizeof(dispBuf));
                }
                bool clrTP = false;
                bool waiting = (pbWaitingTPKey && *pbWaitingTPKey);
                if (Tac_KeybindRow("hk_tp_toggle",
                                   Loc("Камера от 3-го лица (Third-Person)", "Third-Person Camera Key"),
                                   dispBuf, waiting, &clrTP))
                {
                    if (pbWaitingTPKey) *pbWaitingTPKey = true;
                    if (pbWaitingMenuBind) *pbWaitingMenuBind = false;
                    if (pbWaitingXRayKey) *pbWaitingXRayKey = false;
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = false;
                    if (pbWaitingInspectBind) *pbWaitingInspectBind = false;
                }
                if (clrTP)
                {
                    MasterMenu_SyncThirdPersonFromVK(0);
                }
            }

            // 4. Shoulder Swap Key (spec_tp_swap_key - Windows VK int)
            {
                int swapVk = GetCVarInt("spec_tp_swap_key", 72);
                if (swapVk > 0)
                {
                    const char* gsKey = VirtualKeyToGoldSrcKey(swapVk, vkBuf, sizeof(vkBuf));
                    FormatKeyDisplay(gsKey, dispBuf, sizeof(dispBuf));
                }
                else
                {
                    FormatKeyDisplay("", dispBuf, sizeof(dispBuf));
                }
                bool clrSwap = false;
                bool waiting = (pbWaitingSwapKey && *pbWaitingSwapKey);
                if (Tac_KeybindRow("hk_tp_swap",
                                   Loc("Смена плеча (в 3-м лице)", "Shoulder Swap Key (3rd Person)"),
                                   dispBuf, waiting, &clrSwap))
                {
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = true;
                    if (pbWaitingMenuBind) *pbWaitingMenuBind = false;
                    if (pbWaitingTPKey) *pbWaitingTPKey = false;
                    if (pbWaitingXRayKey) *pbWaitingXRayKey = false;
                    if (pbWaitingInspectBind) *pbWaitingInspectBind = false;
                }
                if (clrSwap)
                {
                    SetCVarInt("spec_tp_swap_key", 0);
                    SetCVarInt("spec_tp_swap_key_mods", 0);
                }
            }

            // 5. Weapon Inspect Key (g_MasterSettings.inspect_key - GoldSrc string)
            {
                FormatKeyDisplay(g_MasterSettings.inspect_key, dispBuf, sizeof(dispBuf));
                bool clrInspect = false;
                bool waiting = (pbWaitingInspectBind && *pbWaitingInspectBind);
                if (Tac_KeybindRow("hk_weapon_inspect",
                                   Loc("Осмотр оружия (lookat)", "Weapon Inspect Key (lookat)"),
                                   dispBuf, waiting, &clrInspect))
                {
                    if (pbWaitingInspectBind) *pbWaitingInspectBind = true;
                    if (pbWaitingMenuBind) *pbWaitingMenuBind = false;
                    if (pbWaitingTPKey) *pbWaitingTPKey = false;
                    if (pbWaitingXRayKey) *pbWaitingXRayKey = false;
                    if (pbWaitingSwapKey) *pbWaitingSwapKey = false;
                }
                if (clrInspect)
                {
                    MasterMenu_SetInspectKey("");
                }
            }

            ImGui::Spacing();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 divPos = ImGui::GetCursorScreenPos();
            float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            dl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
            ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

            ImGui::TextColored(p.InkSoft, "%s",
                               Loc("Нажмите клавишу при ожидании назначения; ESC — отмена.",
                                   "Press any key while waiting to assign; ESC cancels binding."));
            ImGui::TextColored(p.Muted, "%s",
                               Loc("Меню карт (mapmenu): клавиша M по умолчанию (сохраняется в map_menu.ini).",
                                   "Map Menu (mapmenu): M key by default (stored in map_menu.ini)."));
            ImGui::TextColored(p.Muted, "%s",
                               Loc("Консольные команды: master_menu, mm_menu, lookat",
                                   "Console commands: master_menu, mm_menu, lookat"));
        }
        Tac_EndModuleCard();
    }
    else if (s_iSubTabSettings == 1)
    {
        // ---------------------------------------------------------------------
        // Subtab 1: Config
        // ---------------------------------------------------------------------
        if (Tac_BeginModuleCard("settings_config", Loc("УПРАВЛЕНИЕ КОНФИГУРАЦИЕЙ", "CONFIGURATION MANAGEMENT"), 0.0f, 0.0f))
        {
            ImGui::TextColored(p.InkSoft, "%s",
                               Loc("Основной файл: cstrike/metahook/configs/master_menu.ini",
                                   "Primary config: cstrike/metahook/configs/master_menu.ini"));
            ImGui::TextColored(p.Muted, "%s",
                               Loc("Автосинхронизация: world_mod.ini, spec_xray.cfg, crosshair.cfg, map_menu.ini, config.cfg",
                                   "Auto-synced: world_mod.ini, spec_xray.cfg, crosshair.cfg, map_menu.ini, config.cfg"));
            ImGui::Spacing();

            float cfgBtnW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            if (Tac_Button(Loc("Сохранить конфигурацию", "Save Config"), ImVec2(cfgBtnW, 34.0f * scale), TAC_BTN_PRIMARY))
            {
                MasterMenu_SaveConfig();
                if (gEngfuncs.Con_Printf)
                    gEngfuncs.Con_Printf("[MasterMenu] Settings saved to cstrike/metahook/configs/master_menu.ini\n");
                snprintf(s_szConfigFeedback, sizeof(s_szConfigFeedback), "%s",
                         Loc("Конфигурация сохранена на диск.", "Configuration saved to disk."));
                s_flConfigFeedbackTimer = 3.0f;
            }

            if (Tac_Button(Loc("Перезагрузить с диска", "Reload from Disk"), ImVec2(-1.0f, 32.0f * scale), TAC_BTN_SECONDARY))
            {
                MasterMenu_LoadConfig();
                MasterTheme_SetDark(g_MasterSettings.dark_theme);
                MasterTheme_Apply(&ImGui::GetStyle(), g_MasterSettings.dark_theme, scale);
                if (gEngfuncs.Con_Printf)
                    gEngfuncs.Con_Printf("[MasterMenu] Settings reloaded from cstrike/metahook/configs/master_menu.ini\n");
                snprintf(s_szConfigFeedback, sizeof(s_szConfigFeedback), "%s",
                         Loc("Настройки перезагружены с диска.", "Configuration reloaded from disk."));
                s_flConfigFeedbackTimer = 3.0f;
            }

            ImGui::Spacing();
            if (Tac_Button(Loc("Сбросить всё по умолчанию", "Reset All to Defaults"), ImVec2(-1.0f, 32.0f * scale), TAC_BTN_DANGER))
            {
                ExecCmd("wm_reset");
                MasterMenu_ResetAbilityBinds();

                g_MasterSettings.menu_key = MASTER_MENU_DEFAULT_KEY;
                g_MasterSettings.menu_key_mods = 0;
                g_MasterSettings.dark_theme = false;
                g_MasterSettings.auto_deploy_skins = false;
                g_MasterSettings.auto_kill_skins = false;
                MasterMenu_SetInspectKey("f");

                SetCVarString("spec_xray_key", "x");
                MasterMenu_SyncThirdPersonFromVK(69);
                SetCVarInt("spec_tp_swap_key", 72);
                SetCVarInt("spec_tp_swap_key_mods", 0);

                SetCVarBool("mm_block_vac", true);
                SetCVarBool("mm_vac_sound", true);
                SetCVarBool("mm_vac_emergency", true);
                SetCVarBool("mm_bhop_predict", true);
                SetCVarBool("mm_opt_weapon_switch", true);
                g_MasterSettings.block_vac = true;
                g_MasterSettings.vac_block_sound = true;
                g_MasterSettings.vac_emergency_disconnect = true;

                MasterTheme_SetDark(false);
                MasterTheme_Apply(&ImGui::GetStyle(), false, scale);
                MasterMenu_SaveConfig();

                snprintf(s_szConfigFeedback, sizeof(s_szConfigFeedback), "%s",
                         Loc("Выполнен сброс настроек к значениям по умолчанию.", "All settings reset to factory defaults."));
                s_flConfigFeedbackTimer = 3.5f;
            }

            if (s_flConfigFeedbackTimer > 0.0f && s_szConfigFeedback[0])
            {
                s_flConfigFeedbackTimer -= ImGui::GetIO().DeltaTime;
                ImGui::Spacing();
                ImGui::TextColored(p.Success, "%s", s_szConfigFeedback);
            }
        }
        Tac_EndModuleCard();
    }
    else if (s_iSubTabSettings == 2)
    {
        // ---------------------------------------------------------------------
        // Subtab 2: VAC Shield
        // ---------------------------------------------------------------------
        bool bBlockVac = GetCVarBool("mm_block_vac", true);
        bool bSound = GetCVarBool("mm_vac_sound", true);
        bool bEmergency = GetCVarBool("mm_vac_emergency", true);

        if (Tac_BeginModuleCard("settings_vac", Loc("ЩИТ БЕЗОПАСНОСТИ ОТ VAC", "VAC PROTECTION SHIELD"), 0.0f, 0.0f))
        {
            // Status Banner
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float bannerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float bannerH = 34.0f * scale;
            ImVec2 bPos = ImGui::GetCursorScreenPos();
            ImVec4 statusCol = bBlockVac ? p.Success : p.Danger;

            dl->AddRectFilled(bPos, ImVec2(bPos.x + bannerW, bPos.y + bannerH), ImGui::GetColorU32(p.Well));
            dl->AddRectFilled(bPos, ImVec2(bPos.x + 4.0f * scale, bPos.y + bannerH), ImGui::GetColorU32(statusCol));
            dl->AddRect(bPos, ImVec2(bPos.x + bannerW, bPos.y + bannerH), ImGui::GetColorU32(statusCol), 0.0f, 0, 1.5f);

            const char* bannerTxt = bBlockVac
                ? Loc("VAC SHIELD АКТИВЕН: АККАУНТ ЗАЩИЩЁН", "VAC SHIELD ACTIVE: ACCOUNT PROTECTED")
                : Loc("VAC SHIELD ОТКЛЮЧЁН: ВЫСОКИЙ РИСК VAC БАНА!", "VAC SHIELD DISABLED: HIGH RISK OF VAC BAN!");
            Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                  ImVec2(bPos.x + 12.0f * scale, bPos.y + (bannerH - boldFont->FontSize) * 0.5f),
                                  ImMax(0.0f, bannerW - 20.0f * scale),
                                  ImGui::GetColorU32(statusCol), bannerTxt);
            ImGui::Dummy(ImVec2(bannerW, bannerH));
            ImGui::Spacing();

            if (Tac_Toggle(Loc("Блокировать подключение к VAC-серверам (Master Switch)", "Block connections to VAC servers (Master Switch)"), &bBlockVac))
            {
                SetCVarBool("mm_block_vac", bBlockVac);
                g_MasterSettings.block_vac = bBlockVac;
                MasterMenu_MarkDirty(true);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc("Перехватывает 'connect' и опрашивает сервер по A2S_INFO.\nПри наличии VAC подключение отменяется до контакта со Steam.",
                                            "Hooks 'connect' and queries server via A2S_INFO.\nIf VAC is active, connection is aborted before contacting Steam."));
            }

            if (Tac_Toggle(Loc("Звуковое предупреждение при отклонении сервера", "Audio warning when server is rejected"), &bSound))
            {
                SetCVarBool("mm_vac_sound", bSound);
                g_MasterSettings.vac_block_sound = bSound;
                MasterMenu_MarkDirty(true);
            }

            if (Tac_Toggle(Loc("Экстренное отключение (Auto-Disconnect) при VAC в игре", "Emergency auto-disconnect if VAC detected in-game"), &bEmergency))
            {
                SetCVarBool("mm_vac_emergency", bEmergency);
                g_MasterSettings.vac_emergency_disconnect = bEmergency;
                MasterMenu_MarkDirty(true);
            }

            ImGui::Spacing();
            ImVec2 divPos = ImGui::GetCursorScreenPos();
            float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            dl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
            ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

            bool bCurVac = MasterMenu_IsCurrentServerVAC();
            if (bCurVac)
            {
                ImGui::TextColored(p.Danger, "%s",
                                   Loc("ВНИМАНИЕ: Текущий сервер защищён VAC! Рекомендуется отключиться.",
                                       "WARNING: Current server is VAC-secured! Disconnecting is recommended."));
            }
            else
            {
                ImGui::TextColored(p.Success, "%s",
                                   Loc("Текущий статус: сервер без VAC (или главное меню).",
                                       "Current status: No VAC detected (or in main menu)."));
            }

            int totalBlocks = MasterMenu_GetTotalVACBlocks();
            ImGui::TextColored(p.InkSoft, Loc("Всего отклонено опасных подключений: %d", "Total dangerous connections blocked: %d"), totalBlocks);

            const char* lastBlockedName = MasterMenu_GetLastBlockedName();
            const char* lastBlockedAddr = MasterMenu_GetLastBlockedServer();
            if (lastBlockedName && lastBlockedName[0])
            {
                ImGui::TextColored(p.Muted, Loc("Последний заблокированный сервер: \"%s\" (%s)", "Last blocked server: \"%s\" (%s)"),
                                   lastBlockedName, lastBlockedAddr ? lastBlockedAddr : "");
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("settings_vac_scan", Loc("РУЧНАЯ ПРОВЕРКА СЕРВЕРА (A2S_INFO SCANNER)", "MANUAL SERVER CHECK (A2S_INFO SCANNER)"), 0.0f, 0.0f))
        {
            static char s_szManualIp[128] = "127.0.0.1:27015";
            static int  s_iManualCheckStatus = 0; // 0=none, 1=safe, 2=vac, -1=error
            static char s_szManualServerName[128] = "";

            float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float btnW = ImClamp(availW * 0.30f, 130.0f * scale, 190.0f * scale);
            float gap = 8.0f * scale;
            float inputW = ImMax(80.0f, availW - btnW - gap);

            ImGui::TextColored(p.InkSoft, "%s", Loc("IP:Port или домен сервера:", "Server IP:Port or domain:"));
            ImGui::SetNextItemWidth(inputW);
            ImGui::InputText("##vac_manual_ip", s_szManualIp, sizeof(s_szManualIp));
            ImGui::SameLine(0.0f, gap);

            if (Tac_Button(Loc("Проверить VAC", "Check VAC Status"), ImVec2(btnW, 28.0f * scale), TAC_BTN_PRIMARY))
            {
                bool bHasVac = false;
                char szName[128] = { 0 };
                if (MasterMenu_CheckServerVAC(s_szManualIp, bHasVac, szName, sizeof(szName)))
                {
                    s_iManualCheckStatus = bHasVac ? 2 : 1;
                    strncpy(s_szManualServerName, szName[0] ? szName : "CS 1.6 Server", sizeof(s_szManualServerName) - 1);
                    s_szManualServerName[sizeof(s_szManualServerName) - 1] = '\0';
                }
                else
                {
                    s_iManualCheckStatus = -1;
                    s_szManualServerName[0] = '\0';
                }
            }

            if (s_iManualCheckStatus == 1)
            {
                ImGui::Spacing();
                ImGui::TextColored(p.Success, Loc("Сервер \"%s\": VAC НЕ обнаружен (безопасно для входа).",
                                                  "Server \"%s\": VAC NOT detected (safe to join)."), s_szManualServerName);
            }
            else if (s_iManualCheckStatus == 2)
            {
                ImGui::Spacing();
                ImGui::TextColored(p.Danger, Loc("Сервер \"%s\": ЗАЩИЩЕН VAC! Подключение будет заблокировано.",
                                                 "Server \"%s\": VAC PROTECTED! Connection will be blocked."), s_szManualServerName);
            }
            else if (s_iManualCheckStatus == -1)
            {
                ImGui::Spacing();
                ImGui::TextColored(p.Muted, "%s",
                                   Loc("Сервер не ответил (таймаут UDP / оффлайн / некорректный адрес).",
                                       "Server did not respond (UDP timeout / offline / invalid address)."));
            }
        }
        Tac_EndModuleCard();
    }
    else if (s_iSubTabSettings == 3)
    {
        // ---------------------------------------------------------------------
        // Subtab 3: Network & High-Ping Optimization
        // ---------------------------------------------------------------------
        net_status_t ns;
        memset(&ns, 0, sizeof(ns));
        if (gEngfuncs.pNetAPI && gEngfuncs.pNetAPI->Status)
            gEngfuncs.pNetAPI->Status(&ns);

        if (Tac_BeginModuleCard("settings_net_live", Loc("СОСТОЯНИЕ СОЕДИНЕНИЯ", "LIVE CONNECTION STATUS"), 0.0f, 0.0f))
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            char pingBuf[32];
            char lossBuf[32];
            char rateBuf[32];
            char interpBuf[32];

            if (ns.connected)
            {
                snprintf(pingBuf, sizeof(pingBuf), "%.0f ms", ns.latency * 1000.0);
                snprintf(lossBuf, sizeof(lossBuf), "%d%%", ns.packet_loss);
            }
            else
            {
                snprintf(pingBuf, sizeof(pingBuf), "%s", Loc("не в игре", "disconnected"));
                snprintf(lossBuf, sizeof(lossBuf), "-");
            }
            snprintf(rateBuf, sizeof(rateBuf), "%.0f B/s", GetCVarFloat("rate", 100000.0f));
            snprintf(interpBuf, sizeof(interpBuf), "%.3f s (%.0f ms)",
                     GetCVarFloat("ex_interp", 0.025f), GetCVarFloat("ex_interp", 0.025f) * 1000.0f);

            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Состояние", "Status"),
                              ns.connected ? Loc("Подключён", "Connected") : Loc("Главное меню", "Main menu"), true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Текущий пинг", "Current Ping"), pingBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Потери пакетов (loss)", "Packet Loss"), lossBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Полоса (rate)", "Bandwidth (rate)"), rateBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Интерполяция (ex_interp)", "Interpolation (ex_interp)"), interpBuf, false);

            ImGui::Spacing();
            if (Tac_Button(Loc("Применить пресет для пинга 100–220 мс", "Apply High-Ping Preset (100–220 ms)"), ImVec2(-1.0f, 32.0f * scale), TAC_BTN_PRIMARY))
            {
                SetCVarFloat("rate", 100000.0f);
                SetCVarFloat("cl_updaterate", 101.0f);
                SetCVarFloat("cl_cmdrate", 101.0f);
                SetCVarFloat("cl_cmdbackup", 2.0f);
                SetCVarFloat("ex_interp", 0.025f);
                SetCVarFloat("cl_smoothtime", 0.03f);
                SetCVarFloat("fps_max", 144.0f);
                SetCVarBool("mm_bhop_predict", true);
                SetCVarBool("mm_opt_weapon_switch", true);
                MasterMenu_MarkDirty(true);
                snprintf(s_szConfigFeedback, sizeof(s_szConfigFeedback), "%s",
                         Loc("Сетевой пресет применён.", "High-ping preset applied."));
                s_flConfigFeedbackTimer = 3.0f;
            }
            if (s_flConfigFeedbackTimer > 0.0f && s_szConfigFeedback[0])
            {
                s_flConfigFeedbackTimer -= ImGui::GetIO().DeltaTime;
                ImGui::Spacing();
                ImGui::TextColored(p.Success, "%s", s_szConfigFeedback);
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("settings_net_tuning", Loc("НАСТРОЙКА ОТЗЫВЧИВОСТИ И ПРЕДСКАЗАНИЯ", "RESPONSIVENESS & PREDICTION"), 0.0f, 0.0f))
        {
            bool bBhopPred = GetCVarBool("mm_bhop_predict", true);
            if (Tac_Toggle(Loc("Предсказание авто-bhop (без приклеивания к полу)", "Client auto-bhop prediction (no floor sticking)"), &bBhopPred))
            {
                SetCVarBool("mm_bhop_predict", bBhopPred);
                MasterMenu_MarkDirty(true);
            }

            bool bOptSwitch = GetCVarBool("mm_opt_weapon_switch", true);
            if (Tac_Toggle(Loc("Мгновенное визуальное переключение оружия", "Instant optimistic weapon switch"), &bOptSwitch))
            {
                SetCVarBool("mm_opt_weapon_switch", bOptSwitch);
                MasterMenu_MarkDirty(true);
            }

            bool bLowLat = GetCVarBool("gl_lowlatency", false);
            if (Tac_Toggle(Loc("Режим низкой задержки кадра (gl_lowlatency, тест)", "Low-latency frame pacing (gl_lowlatency, test)"), &bLowLat))
            {
                SetCVarBool("gl_lowlatency", bLowLat);
            }

            ImGui::Spacing();

            float flInterp = GetCVarFloat("ex_interp", 0.025f);
            if (Tac_SliderFloat(Loc("Задержка моделей (ex_interp)", "Model interp (ex_interp)"), &flInterp, 0.010f, 0.100f, "%.3f s", 0.005f))
                SetCVarFloat("ex_interp", flInterp);

            float flSmooth = GetCVarFloat("cl_smoothtime", 0.03f);
            if (Tac_SliderFloat(Loc("Сглаживание откатов (cl_smoothtime)", "Correction smoothing (cl_smoothtime)"), &flSmooth, 0.01f, 0.10f, "%.2f s", 0.01f))
                SetCVarFloat("cl_smoothtime", flSmooth);

            float flRate = GetCVarFloat("rate", 100000.0f);
            if (Tac_SliderFloat(Loc("Макс. трафик (rate)", "Max bandwidth (rate)"), &flRate, 30000.0f, 100000.0f, "%.0f", 5000.0f))
                SetCVarFloat("rate", flRate);

            int iBackup = GetCVarInt("cl_cmdbackup", 2);
            if (Tac_SliderInt(Loc("Повтор команд (cl_cmdbackup)", "Command backup (cl_cmdbackup)"), &iBackup, 0, 5))
                SetCVarInt("cl_cmdbackup", iBackup);

            int iFpsMax = GetCVarInt("fps_max", 144);
            if (Tac_SliderInt(Loc("Лимит FPS (fps_max)", "FPS limit (fps_max)"), &iFpsMax, 60, 240, "%d", 10))
                SetCVarInt("fps_max", iFpsMax);
        }
        Tac_EndModuleCard();
    }
    else if (s_iSubTabSettings == 4)
    {
        // ---------------------------------------------------------------------
        // Subtab 4: System Diagnostics
        // ---------------------------------------------------------------------
        SCREENINFO scrinfo;
        memset(&scrinfo, 0, sizeof(scrinfo));
        scrinfo.iSize = sizeof(scrinfo);
        if (gEngfuncs.pfnGetScreenInfo)
            gEngfuncs.pfnGetScreenInfo(&scrinfo);

        if (Tac_BeginModuleCard("settings_system", Loc("СИСТЕМНАЯ ДИАГНОСТИКА", "SYSTEM DIAGNOSTICS"), 0.0f, 0.0f))
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();

            char resBuf[64];
            snprintf(resBuf, sizeof(resBuf), "%d x %d", scrinfo.iWidth, scrinfo.iHeight);

            char scaleBuf[32];
            snprintf(scaleBuf, sizeof(scaleBuf), "%.2fx", scale);

            char debounceBuf[32];
            snprintf(debounceBuf, sizeof(debounceBuf), "%d ms", MASTER_MENU_DEBOUNCE_MS);

            char imguiBuf[64];
            snprintf(imguiBuf, sizeof(imguiBuf), "Dear ImGui v%s (OpenGL2 + Win32)", IMGUI_VERSION);

            char fpsBuf[32];
            snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS", fps);

            const char* themeStr = MasterTheme_IsDark()
                ? Loc("Тёмная (Acid-Green Tactical)", "Dark (Acid-Green Tactical)")
                : Loc("Светлая (Concrete / Crimson)", "Light (Concrete / Crimson)");

            const char* langStr = (g_MasterSettings.language == 1) ? "English (EN)" : "Русский (RU)";

            const char* vacStr = GetCVarBool("mm_block_vac", true)
                ? Loc("Активен (Автозащита)", "Active (Auto-Protection)")
                : Loc("Отключён", "Disabled");

            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Платформа", "Platform"),
                              "MetaHookSv / GoldSrc HL25 PE32", true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Разрешение экрана", "Display Resolution"),
                              resBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Масштаб DPI", "DPI Scale"),
                              scaleBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Активная тема", "Active Theme"),
                              themeStr, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Язык интерфейса", "UI Language"),
                              langStr, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Антидребезг меню", "Toggle Debounce"),
                              debounceBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Рендерер UI", "UI Renderer"),
                              imguiBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Частота кадров", "Live FPS"),
                              fpsBuf, true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Активные модули", "Active Modules"),
                              "crosshair, spec_xray, world_mod, valorant_hud, frametime, map_menu", true);
            DrawDiagnosticRow(dl, p, scale, regFont, monoBold,
                              Loc("Защита VAC Shield", "VAC Shield Status"),
                              vacStr, false);
        }
        Tac_EndModuleCard();
    }
    else if (s_iSubTabSettings == 5)
    {
        // ---------------------------------------------------------------------
        // Subtab 5: Audio (reads live engine 'volume' cvar directly — never stored in master_menu.ini)
        // ---------------------------------------------------------------------
        if (Tac_BeginModuleCard("settings_audio", Loc("ГРОМКОСТЬ ИГРЫ", "GAME AUDIO"), 0.0f, 0.0f))
        {
            cvar_t* cvVol = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("volume") : NULL;
            if (!cvVol)
            {
                ImGui::TextColored(p.Danger, "%s",
                                   Loc("Переменная движка 'volume' недоступна.", "Engine cvar 'volume' is unavailable."));
            }
            else
            {
                float curVol = cvVol->value;
                if (curVol < 0.0f) curVol = 0.0f;

                char volLabel[32];
                FormatVolumeLabel(curVol, volLabel, sizeof(volLabel));

                // Non-linear perceptual curve (volume = t^4):
                // ~0.005 sits near 27%, ~0.05 sits near 47%, full 1.0 is at 100%
                float sliderPos = VolumeToSliderPos(curVol);
                bool volChanged = Tac_SliderFloat(Loc("Громкость игры (volume)", "Game Volume (volume)"),
                                                  &sliderPos, 0.0f, 1.0f, volLabel);
                bool sliderActive = ImGui::IsItemActive();
                if (volChanged)
                {
                    float nextVol = SliderPosToVolume(sliderPos);
                    if (nextVol > 0.0f)
                        s_flSavedVolBeforeMute = nextVol;
                    ApplyGameVolume(nextVol, false);
                    s_bVolSliderDragging = true;
                }
                else if (s_bVolSliderDragging && !sliderActive)
                {
                    s_bVolSliderDragging = false;
                    if (gEngfuncs.pfnClientCmd)
                        gEngfuncs.pfnClientCmd("host_writeconfig\n");
                }

                // Scale ticks caption for quick orientation
                ImGui::TextColored(p.Muted, "0     |     0.005     |     0.05     |     0.25     |     1.0");
                ImGui::Spacing();

                // Mute toggle + exact numeric input
                float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                float gap = 8.0f * scale;
                float muteW = ImClamp(availW * 0.34f, 130.0f * scale, 180.0f * scale);
                bool isMuted = (curVol <= 0.00001f);

                if (Tac_Button(isMuted ? Loc("Включить звук", "Unmute") : Loc("Выключить звук", "Mute"),
                               ImVec2(muteW, 30.0f * scale),
                               isMuted ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                {
                    if (isMuted)
                    {
                        float restoreVol = (s_flSavedVolBeforeMute > 0.00001f) ? s_flSavedVolBeforeMute : 0.05f;
                        ApplyGameVolume(restoreVol, true);
                    }
                    else
                    {
                        s_flSavedVolBeforeMute = curVol;
                        ApplyGameVolume(0.0f, true);
                    }
                }

                ImGui::SameLine(0.0f, gap);
                float inputW = ImClamp(availW * 0.30f, 110.0f * scale, 160.0f * scale);
                ImGui::SetNextItemWidth(inputW);
                float editVol = curVol;
                if (ImGui::InputFloat(Loc("Точно##vol_exact", "Exact##vol_exact"), &editVol, 0.0f, 0.0f, "%.4f",
                                      ImGuiInputTextFlags_EnterReturnsTrue))
                {
                    if (editVol > 0.0f)
                        s_flSavedVolBeforeMute = ImClamp(editVol, 0.0f, 2.0f);
                    ApplyGameVolume(editVol, true);
                }

                ImGui::Spacing();

                // Quick volume presets (only applied on explicit click)
                static const float kVolPresets[7] = { 0.0f, 0.005f, 0.01f, 0.05f, 0.1f, 0.25f, 0.5f };
                static const char* kVolLabels[7]  = { "0", "0.005", "0.01", "0.05", "0.1", "0.25", "0.5" };
                float btnW = floorf((availW - gap * 6.0f) / 7.0f);
                for (int i = 0; i < 7; i++)
                {
                    if (i > 0) ImGui::SameLine(0.0f, gap);
                    bool isCur = (fabsf(curVol - kVolPresets[i]) < ((kVolPresets[i] < 0.01f) ? 0.0002f : 0.002f));
                    if (Tac_Button(kVolLabels[i], ImVec2(btnW, 28.0f * scale),
                                   isCur ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                    {
                        if (kVolPresets[i] > 0.0f)
                            s_flSavedVolBeforeMute = kVolPresets[i];
                        ApplyGameVolume(kVolPresets[i], true);
                    }
                }

                ImGui::Spacing();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImVec2 divPos = ImGui::GetCursorScreenPos();
                dl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
                ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

                ImGui::TextColored(p.InkSoft, "%s",
                                   Loc("Нелинейная шкала: тихий диапазон растянут для точной настройки (0.005 ≈ 27%, 0.05 ≈ 47%).",
                                       "Perceptual curve: quiet range is expanded for fine tuning (0.005 ≈ 27%, 0.05 ≈ 47%)."));
                ImGui::TextColored(p.Muted, "%s",
                                   Loc("Хранится только в вашем config.cfg (volume) — чужие настройки громкости не перезаписываются.",
                                       "Stored only in your own config.cfg (volume) — never overwritten by master_menu.ini."));
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("settings_headshot", Loc("ЭФФЕКТ ХЭДШОТА CS2", "CS2 HEADSHOT IMPACT"), 0.0f, 0.0f))
        {
            bool bHsEn = GetCVarBool("wm_hs_enable", true);
            if (Tac_Toggle(Loc("Включить эффект хэдшота CS2", "Enable CS2 Headshot Impact"), &bHsEn))
            {
                SetCVarBool("wm_hs_enable", bHsEn);
                MasterMenu_MarkDirty(true);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "cs2_hs_set_enable %d", bHsEn ? 1 : 0);
                ExecCmd(cmd);
            }

            ImGui::Spacing();
            ImGui::TextColored(p.InkSoft, "%s", Loc("Звуки по отдельности:", "Individual Sounds:"));

            bool bValKill = GetCVarBool("wm_hs_val_kill_snd", false);
            bool bValHs   = GetCVarBool("wm_hs_val_hs_snd", false);
            if (Tac_Toggle(Loc("Звуки кила Valorant (kill1..5)", "Valorant Kill Sounds (kill1..5)"), &bValKill))
            {
                SetCVarBool("wm_hs_val_kill_snd", bValKill);
                MasterMenu_MarkDirty(true);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "cs2_hs_set_sounds %d %d", bValKill ? 1 : 0, bValHs ? 1 : 0);
                ExecCmd(cmd);
            }

            if (Tac_Toggle(Loc("Звук хэдшота Valorant (headshot.wav)", "Valorant Headshot Sound (headshot.wav)"), &bValHs))
            {
                SetCVarBool("wm_hs_val_hs_snd", bValHs);
                MasterMenu_MarkDirty(true);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "cs2_hs_set_sounds %d %d", bValKill ? 1 : 0, bValHs ? 1 : 0);
                ExecCmd(cmd);
            }

            if (!bHsEn)
                ImGui::BeginDisabled();

            bool bSnd = GetCVarBool("wm_hs_sound", true);
            if (Tac_Toggle(Loc("Звук хэдшота CS2 («динь» + кровь)", "CS2 Headshot Sound (Dink + Flesh)"), &bSnd))
                SetCVarBool("wm_hs_sound", bSnd);

            int hsVol = GetCVarInt("wm_hs_volume", 115);
            if (Tac_SliderInt(Loc("Громкость хэдшота (WinMM)", "Headshot Volume (WinMM)"), &hsVol, 0, 200, "%d%%", 5))
                SetCVarInt("wm_hs_volume", hsVol);

            ImGui::TextColored(p.Muted, "%s",
                               Loc("Примечание: штатный bhit_helmet-1.wav самой CS 1.6 звучит отдельно от этих переключателей.",
                                   "Note: CS 1.6's built-in bhit_helmet-1.wav plays separately from these toggles."));

            ImGui::Spacing();
            int wavMask = GetCVarInt("wm_hs_cs2_wav_mask", 0);
            ImVec4 colOk(0.29f, 0.87f, 0.50f, 1.0f);
            ImVec4 colWarn(0.98f, 0.75f, 0.14f, 1.0f);
            ImGui::TextColored(p.InkSoft, "%s",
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

            ImGui::Spacing();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float divW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            ImVec2 divPos = ImGui::GetCursorScreenPos();
            dl->AddRectFilled(divPos, ImVec2(divPos.x + divW, divPos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
            ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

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

            if (!bHsEn)
                ImGui::EndDisabled();

            ImGui::Spacing();
            float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float gap = 8.0f * scale;
            float halfW = floorf((availW - gap) * 0.5f);

            if (Tac_Button(Loc("Тест: В шлем (Kill)", "Test: Helmet Kill"), ImVec2(halfW, 30.0f * scale), TAC_BTN_PRIMARY))
                ExecCmd("wm_hs_test_kill");
            ImGui::SameLine(0.0f, gap);
            if (Tac_Button(Loc("Тест: Динк по шлему", "Test: Helmet Dink"), ImVec2(halfW, 30.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("wm_hs_test_dink");

            ImGui::Spacing();

            if (Tac_Button(Loc("Тест: Без шлема (Kill)", "Test: Unarmored Kill"), ImVec2(halfW, 28.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("wm_hs_test_flesh");
            ImGui::SameLine(0.0f, gap);
            if (Tac_Button(Loc("Тест: Обычный фраг", "Test: Normal Kill"), ImVec2(halfW, 28.0f * scale), TAC_BTN_SECONDARY))
                ExecCmd("wm_hs_test_bodykill");
        }
        Tac_EndModuleCard();
    }
    else if (s_iSubTabSettings == 6)
    {
        DrawTab_SettingsDemos(scale, piWaitingDemoBind);
    }
}
