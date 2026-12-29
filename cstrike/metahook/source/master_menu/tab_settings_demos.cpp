#include "master_demos.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "plugins.h"

#include <metahook.h>
#include <cvardef.h>
#include <imgui_internal.h>
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int   s_iDemosSubTab = 0; // 0 = Settings, 1 = Recordings library
static char  s_szDirEditBuf[MAX_PATH * 3] = "";
static bool  s_bDirEditDirty = false;
static char  s_szDirLastSynced[MAX_PATH * 3] = "";
static char  s_szBookmarkLabel[64] = "";
static char  s_szSearchFilter[128] = "";
static int   s_iListFilterMode = 0; // 0 = All, 1 = Favorites
static int   s_iSortMode = 0;       // 0 = Newest, 1 = Size, 2 = Kills
static int   s_iVisibleCap = 50;

static std::string s_szRenamingPath = "";
static char        s_szRenameBuf[128] = "";
static std::string s_szConfirmDeletePath = "";
static double      s_dConfirmDeleteExpire = 0.0;

static bool ContainsCaseInsensitive(const std::string& hay, const char* needle)
{
    if (!needle || !needle[0]) return true;
    std::string h = hay;
    std::string n = needle;
    for (char& c : h) c = (char)tolower((unsigned char)c);
    for (char& c : n) c = (char)tolower((unsigned char)c);
    return h.find(n) != std::string::npos;
}

static void CopyUtf8ToClipboard(const std::string& text)
{
    if (text.empty()) return;
    std::wstring w = Demos_Utf8ToWide(text.c_str());
    if (w.empty()) return;
    if (!OpenClipboard(NULL)) return;
    EmptyClipboard();
    size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem)
    {
        void* p = GlobalLock(hMem);
        if (p)
        {
            memcpy(p, w.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

static void DrawStatusBanner(ImDrawList* dl, const TacPalette& p, float scale, ImFont* boldFont,
                             const ImVec4& accentCol, const char* text)
{
    float bannerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float bannerH = 34.0f * scale;
    ImVec2 bPos = ImGui::GetCursorScreenPos();

    dl->AddRectFilled(bPos, ImVec2(bPos.x + bannerW, bPos.y + bannerH), ImGui::GetColorU32(p.Well));
    dl->AddRectFilled(bPos, ImVec2(bPos.x + 4.0f * scale, bPos.y + bannerH), ImGui::GetColorU32(accentCol));
    dl->AddRect(bPos, ImVec2(bPos.x + bannerW, bPos.y + bannerH), ImGui::GetColorU32(accentCol), 0.0f, 0, 1.5f);

    Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                          ImVec2(bPos.x + 12.0f * scale, bPos.y + (bannerH - boldFont->FontSize) * 0.5f),
                          ImMax(0.0f, bannerW - 20.0f * scale),
                          ImGui::GetColorU32(accentCol), text);
    ImGui::Dummy(ImVec2(bannerW, bannerH));
}

static void DrawHorizontalDivider(ImDrawList* dl, const TacPalette& p, float scale)
{
    ImGui::Spacing();
    ImVec2 divPos = ImGui::GetCursorScreenPos();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    dl->AddRectFilled(divPos, ImVec2(divPos.x + availW, divPos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
    ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));
}

void TabSettingsDemos_SetSubTab(int idx)
{
    if (idx < 0) idx = 0;
    if (idx > 1) idx = 1;
    s_iDemosSubTab = idx;
}

void DrawTab_SettingsDemos(float scale, int* piWaitingDemoBind)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    const bool bRecording = Demos_IsRecording();
    const bool bPlaying   = Demos_IsPlayingback();
    const bool bAutoRec   = GetCVarBool("mm_demo_autorecord", true);
    const bool bStopped   = Demos_IsStoppedThisMap();
    const bool bCanRec    = Demos_CanStartRecording();
    const bool bWine      = Demos_IsRunningUnderWine();
    const DemoStorageStats& stats = Demos_GetStorageStats();

    // Sync dir text field when not actively editing
    if (!s_bDirEditDirty && strcmp(s_szDirLastSynced, stats.resolvedDir.c_str()) != 0)
    {
        strncpy(s_szDirEditBuf, stats.resolvedDir.c_str(), sizeof(s_szDirEditBuf) - 1);
        s_szDirEditBuf[sizeof(s_szDirEditBuf) - 1] = '\0';
        strncpy(s_szDirLastSynced, stats.resolvedDir.c_str(), sizeof(s_szDirLastSynced) - 1);
        s_szDirLastSynced[sizeof(s_szDirLastSynced) - 1] = '\0';
    }

    // Two sub-tabs inside Settings -> Demos: 0 = Settings, 1 = Recordings Library
    char recTabLabel[64];
    snprintf(recTabLabel, sizeof(recTabLabel), Loc("Записи (%d)", "Recordings (%d)"), stats.totalCount);
    const char* demoSubTabs[2] = {
        Loc("Настройки", "Settings"),
        recTabLabel
    };
    Tac_Segmented("##demos_subtabs", &s_iDemosSubTab, demoSubTabs, 2, 26.0f);
    if (s_iDemosSubTab != 0 && piWaitingDemoBind)
        *piWaitingDemoBind = -1;
    ImGui::Spacing();

    if (s_iDemosSubTab == 0)
    {
    // -------------------------------------------------------------------------
    // Card 1: Recording & Status
    // -------------------------------------------------------------------------
    if (Tac_BeginModuleCard("settings_demos_rec", Loc("ЗАПИСЬ И СТАТУС", "RECORDING & STATUS"), 0.0f, 0.0f))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        char banner[256];
        ImVec4 bannerCol = p.Muted;

        if (bPlaying)
        {
            const DemoPlaybackState& pb = Demos_GetPlaybackState();
            snprintf(banner, sizeof(banner), Loc("ВОСПРОИЗВЕДЕНИЕ: %s", "PLAYING BACK: %s"),
                     pb.displayName.empty() ? "Demo" : pb.displayName.c_str());
            bannerCol = p.Accent;
        }
        else if (bRecording)
        {
            char durBuf[32], szBuf[32];
            Demos_FormatDuration(Demos_GetRecordingElapsed(), durBuf, sizeof(durBuf));
            Demos_FormatBytes(Demos_GetRecordingBytes(), szBuf, sizeof(szBuf));
            snprintf(banner, sizeof(banner),
                     Loc("ИДЁТ ЗАПИСЬ: %s · %s · %s · %dK/%dD", "RECORDING: %s · %s · %s · %dK/%dD"),
                     Demos_GetRecordingMap(), durBuf, szBuf,
                     Demos_GetRecordingKills(), Demos_GetRecordingDeaths());
            bannerCol = p.Danger;
        }
        else if (bStopped && bAutoRec && bCanRec)
        {
            snprintf(banner, sizeof(banner), "%s",
                     Loc("ПАУЗА ДО СЛЕДУЮЩЕГО МАТЧА (АВТОЗАПИСЬ ПРОДОЛЖИТСЯ)",
                         "PAUSED UNTIL NEXT MATCH (AUTO-RECORD WILL RESUME)"));
            bannerCol = ImVec4(0.95f, 0.65f, 0.14f, 1.0f);
        }
        else if (bCanRec)
        {
            snprintf(banner, sizeof(banner), "%s", Loc("ГОТОВО К ЗАПИСИ", "READY TO RECORD"));
            bannerCol = p.Success;
        }
        else
        {
            snprintf(banner, sizeof(banner), "%s",
                     Loc("ГЛАВНОЕ МЕНЮ — ЗАПИСЬ НАЧНЁТСЯ ПРИ ВХОДЕ НА КАРТУ",
                         "MAIN MENU — RECORDING STARTS UPON JOINING A MATCH"));
            bannerCol = p.Muted;
        }

        DrawStatusBanner(dl, p, scale, boldFont, bannerCol, banner);
        ImGui::Spacing();

        // Big prominent Start / Stop button
        float fullW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        if (bPlaying)
        {
            if (Tac_Button(Loc("Остановить просмотр демки", "Stop Demo Playback"),
                           ImVec2(fullW, 44.0f * scale), TAC_BTN_DANGER))
                Demos_StopPlayback();
        }
        else if (bRecording)
        {
            if (Tac_Button(Loc("Остановить запись", "Stop Recording"),
                           ImVec2(fullW, 44.0f * scale), TAC_BTN_DANGER))
                Demos_StopRecording();
        }
        else
        {
            if (!bCanRec) ImGui::BeginDisabled();
            if (Tac_Button(Loc("Начать запись сейчас", "Start Recording Now"),
                           ImVec2(fullW, 44.0f * scale), TAC_BTN_PRIMARY))
                Demos_StartRecording();
            if (!bCanRec) ImGui::EndDisabled();
        }

        ImGui::Spacing();

        bool autoVal = bAutoRec;
        if (Tac_Toggle(Loc("Автозапись каждого матча", "Auto-record every match"), &autoVal))
        {
            SetCVarBool("mm_demo_autorecord", autoVal);
            MasterMenu_MarkDirty(true);
        }
        ImGui::TextColored(p.Muted, "%s",
                           Loc("При ручной остановке текущий матч не перезаписывается; следующий матч снова запишется автоматически.",
                               "Manual stop pauses only the current match; recording resumes automatically on the next map."));

        if (bRecording)
        {
            DrawHorizontalDivider(dl, p, scale);
            float gap = 8.0f * scale;
            float btnW = ImClamp(fullW * 0.34f, 150.0f * scale, 220.0f * scale);
            float inputW = ImMax(80.0f, fullW - btnW - gap);
            ImGui::SetNextItemWidth(inputW);
            ImGui::InputTextWithHint("##demo_bm_label",
                                     Loc("Подпись метки (необязательно, например Ace)", "Bookmark label (optional, e.g. Ace)"),
                                     s_szBookmarkLabel, sizeof(s_szBookmarkLabel));
            ImGui::SameLine(0.0f, gap);
            if (Tac_Button(Loc("+ Метка момента", "+ Add Bookmark"), ImVec2(btnW, 28.0f * scale), TAC_BTN_SECONDARY))
            {
                Demos_AddBookmark(s_szBookmarkLabel);
                s_szBookmarkLabel[0] = '\0';
            }
            if (Demos_GetRecordingBookmarkCount() > 0)
            {
                ImGui::TextColored(p.InkSoft, Loc("Меток в текущей записи: %d", "Bookmarks in current recording: %d"),
                                   Demos_GetRecordingBookmarkCount());
            }
        }

        const char* statusMsg = Demos_GetStatusMessage();
        if (statusMsg && statusMsg[0])
        {
            ImGui::Spacing();
            ImGui::TextColored(Demos_IsStatusError() ? p.Danger : p.Success, "%s", statusMsg);
        }

        // Demo hotkeys directly visible on the first screen without scrolling
        DrawHorizontalDivider(dl, p, scale);
        ImGui::TextColored(p.InkSoft, "%s", Loc("ГОРЯЧИЕ КЛАВИШИ ДЕМОК:", "DEMO HOTKEYS:"));

        char dispBuf[32] = { 0 };
        int waitIdx = piWaitingDemoBind ? *piWaitingDemoBind : -1;

        // 0: Bookmark key (during live recording)
        {
            const char* markKey = GetCVarString("mm_demo_mark_key", "");
            FormatKeyDisplay(markKey, dispBuf, sizeof(dispBuf));
            bool clr = false;
            if (Tac_KeybindRow("hk_demo_mark",
                               Loc("Метка момента (во время записи)", "Highlight bookmark (while recording)"),
                               dispBuf, (waitIdx == 0), &clr))
            {
                if (piWaitingDemoBind) *piWaitingDemoBind = 0;
            }
            if (clr)
            {
                SetCVarString("mm_demo_mark_key", "");
                MasterMenu_MarkDirty(true);
            }
        }

        // 1: Demo playback control panel + cursor (independent from L menu)
        {
            const char* ctrlKey = GetCVarString("mm_demo_ctrl_key", "f3");
            FormatKeyDisplay(ctrlKey, dispBuf, sizeof(dispBuf));
            bool clr = false;
            if (Tac_KeybindRow("hk_demo_ctrl",
                               Loc("Управление демкой (курсор + таймлайн)", "Demo controls (cursor + timeline)"),
                               dispBuf, (waitIdx == 1), &clr))
            {
                if (piWaitingDemoBind) *piWaitingDemoBind = 1;
            }
            if (clr)
            {
                SetCVarString("mm_demo_ctrl_key", "");
                MasterMenu_MarkDirty(true);
            }
        }

        // 2: Hide/show demo interface completely
        {
            const char* hideKey = GetCVarString("mm_demo_hide_hud_key", "j");
            FormatKeyDisplay(hideKey, dispBuf, sizeof(dispBuf));
            bool clr = false;
            if (Tac_KeybindRow("hk_demo_hide_hud",
                               Loc("Скрыть / показать интерфейс демки", "Hide / show demo interface"),
                               dispBuf, (waitIdx == 2), &clr))
            {
                if (piWaitingDemoBind) *piWaitingDemoBind = 2;
            }
            if (clr)
            {
                SetCVarString("mm_demo_hide_hud_key", "");
                MasterMenu_MarkDirty(true);
            }
        }
        ImGui::TextColored(p.Muted, "%s",
                           Loc("Нажмите ESC или ПКМ при ожидании назначения для отмены.",
                               "Press ESC or right-click while waiting to cancel binding."));
    }
    Tac_EndModuleCard();

    ImGui::Spacing();

    // -------------------------------------------------------------------------
    // Card 2: Storage & Auto-Cleanup
    // -------------------------------------------------------------------------
    if (Tac_BeginModuleCard("settings_demos_storage", Loc("ХРАНИЛИЩЕ И АВТООЧИСТКА", "STORAGE & AUTO-CLEANUP"), 0.0f, 0.0f))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float gap = 8.0f * scale;

        ImGui::TextColored(p.InkSoft, "%s", Loc("Папка сохранения записей:", "Demo storage folder:"));
        float defBtnW = ImClamp(availW * 0.22f, 110.0f * scale, 150.0f * scale);
        float copyBtnW = ImClamp(availW * 0.16f, 84.0f * scale, 120.0f * scale);
        float pathW = ImMax(100.0f, availW - defBtnW - copyBtnW - gap * 2.0f);

        ImGui::SetNextItemWidth(pathW);
        if (ImGui::InputText("##demo_dir_input", s_szDirEditBuf, sizeof(s_szDirEditBuf),
                             ImGuiInputTextFlags_EnterReturnsTrue))
        {
            SetCVarString("mm_demo_dir", s_szDirEditBuf);
            Demos_EnsureDirExists(Demos_GetResolvedDir());
            Demos_MarkDirtyList();
            MasterMenu_MarkDirty(true);
            s_bDirEditDirty = false;
            strncpy(s_szDirLastSynced, Demos_GetResolvedDir().c_str(), sizeof(s_szDirLastSynced) - 1);
        }
        if (ImGui::IsItemActive())
            s_bDirEditDirty = true;
        else if (s_bDirEditDirty && !ImGui::IsItemFocused())
            s_bDirEditDirty = false;

        ImGui::SameLine(0.0f, gap);
        if (Tac_Button(Loc("Копировать", "Copy"), ImVec2(copyBtnW, 28.0f * scale), TAC_BTN_SECONDARY))
        {
            CopyUtf8ToClipboard(stats.resolvedDir);
            Demos_SetStatusMessage(Loc("Путь скопирован в буфер обмена.", "Path copied to clipboard."), false);
        }

        ImGui::SameLine(0.0f, gap);
        if (Tac_Button(Loc("По умолчанию", "Default"), ImVec2(defBtnW, 28.0f * scale), TAC_BTN_SECONDARY))
        {
            SetCVarString("mm_demo_dir", "");
            Demos_EnsureDirExists(Demos_GetDefaultDir());
            Demos_MarkDirtyList();
            MasterMenu_MarkDirty(true);
            s_bDirEditDirty = false;
            s_szDirLastSynced[0] = '\0';
        }

        ImGui::Spacing();
        float halfW = floorf((availW - gap) * 0.5f);
        if (IsDemoFolderDialogActive())
        {
            ImGui::BeginDisabled();
            Tac_Button(Loc("Проводник открыт... Выберите папку", "Picker open... Select a folder"),
                       ImVec2(halfW, 32.0f * scale), TAC_BTN_SECONDARY);
            ImGui::EndDisabled();
        }
        else
        {
            if (Tac_Button(Loc("Выбрать папку...", "Choose Folder..."),
                           ImVec2(halfW, 32.0f * scale), TAC_BTN_SECONDARY))
                StartDemoFolderAsyncDialog();
        }

        ImGui::SameLine(0.0f, gap);
        if (Tac_Button(bWine ? Loc("Открыть папку (Wine/xdg-open)", "Open Folder (Wine/xdg-open)")
                             : Loc("Открыть в Проводнике Windows", "Open in Windows Explorer"),
                       ImVec2(halfW, 32.0f * scale), TAC_BTN_PRIMARY))
        {
            Demos_OpenFolderInExplorer();
        }

        if (bWine)
        {
            ImGui::TextColored(p.Muted, "%s",
                               Loc("Обнаружен Proton/Wine: путь Z:\\... соответствует папке в файловой системе Linux.",
                                   "Proton/Wine detected: Z:\\... paths map directly to your Linux filesystem."));
        }

        DrawHorizontalDivider(dl, p, scale);

        // Storage usage & disk space bar
        char demoSzBuf[32], freeBuf[32], totalBuf[32];
        Demos_FormatBytes(stats.demosBytes, demoSzBuf, sizeof(demoSzBuf));
        Demos_FormatBytes(stats.diskFreeBytes, freeBuf, sizeof(freeBuf));
        Demos_FormatBytes(stats.diskTotalBytes, totalBuf, sizeof(totalBuf));

        ImGui::TextColored(p.Ink, Loc("Занято демками: %s  (%d записей · %d в избранном)",
                                      "Demos usage: %s  (%d recordings · %d pinned)"),
                           demoSzBuf, stats.totalCount, stats.favoriteCount);
        if (stats.diskOk)
        {
            ImGui::TextColored(p.InkSoft, Loc("Свободно на диске: %s из %s",
                                              "Disk free: %s of %s"), freeBuf, totalBuf);
            float barH = 10.0f * scale;
            ImVec2 barPos = ImGui::GetCursorScreenPos();
            dl->AddRectFilled(barPos, ImVec2(barPos.x + availW, barPos.y + barH), ImGui::GetColorU32(p.Well));
            double totalD = (double)(stats.diskTotalBytes > 0 ? stats.diskTotalBytes : 1);
            double usedD = (stats.diskTotalBytes >= stats.diskFreeBytes)
                ? (double)(stats.diskTotalBytes - stats.diskFreeBytes) : 0.0;
            float usedFrac = ImClamp((float)(usedD / totalD), 0.0f, 1.0f);
            float demoFrac = ImClamp((float)((double)stats.demosBytes / totalD), 0.0f, 1.0f);
            if (usedFrac > 0.0f)
                dl->AddRectFilled(barPos, ImVec2(barPos.x + availW * usedFrac, barPos.y + barH), ImGui::GetColorU32(p.BorderInk));
            if (demoFrac > 0.002f || stats.demosBytes > 0)
            {
                float dw = ImMax(4.0f * scale, availW * demoFrac);
                dl->AddRectFilled(barPos, ImVec2(ImMin(barPos.x + availW, barPos.x + dw), barPos.y + barH), ImGui::GetColorU32(p.Accent));
            }
            dl->AddRect(barPos, ImVec2(barPos.x + availW, barPos.y + barH), ImGui::GetColorU32(p.LineSoft));
            ImGui::Dummy(ImVec2(availW, barH));
        }

        DrawHorizontalDivider(dl, p, scale);

        // Retention days presets + slider
        int retDays = GetCVarInt("mm_demo_retention_days", 14);
        ImGui::TextColored(p.InkSoft, "%s", Loc("Автоудаление записей старше:", "Auto-delete recordings older than:"));
        static const int kRetPresets[6] = { 0, 3, 7, 14, 30, 90 };
        const char* kRetLabels[6] = {
            Loc("Никогда", "Never"), Loc("3 д", "3 d"), Loc("7 д", "7 d"),
            Loc("14 д", "14 d"), Loc("30 д", "30 d"), Loc("90 д", "90 d")
        };
        float pBtnW = floorf((availW - gap * 5.0f) / 6.0f);
        for (int i = 0; i < 6; i++)
        {
            if (i > 0) ImGui::SameLine(0.0f, gap);
            bool isCur = (retDays == kRetPresets[i]);
            if (Tac_Button(kRetLabels[i], ImVec2(pBtnW, 26.0f * scale),
                           isCur ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
            {
                retDays = kRetPresets[i];
                SetCVarInt("mm_demo_retention_days", retDays);
                Demos_MarkDirtyList();
                MasterMenu_MarkDirty(true);
            }
        }
        char retFmt[48];
        if (retDays == 0)
            snprintf(retFmt, sizeof(retFmt), "%s", Loc("Никогда (0)", "Never (0)"));
        else
            snprintf(retFmt, sizeof(retFmt), Loc("%d дн", "%d days"), retDays);
        if (Tac_SliderInt(Loc("Срок хранения (дней)", "Retention (days)"), &retDays, 0, 365, retFmt))
        {
            SetCVarInt("mm_demo_retention_days", retDays);
            Demos_MarkDirtyList();
            MasterMenu_MarkDirty(true);
        }

        float maxGb = GetCVarFloat("mm_demo_max_gb", 5.0f);
        char gbFmt[48];
        if (maxGb <= 0.01f)
            snprintf(gbFmt, sizeof(gbFmt), "%s", Loc("Без лимита", "Unlimited"));
        else
            snprintf(gbFmt, sizeof(gbFmt), Loc("%.1f ГБ", "%.1f GB"), maxGb);
        if (Tac_SliderFloat(Loc("Лимит объёма папки (ГБ)", "Folder size cap (GB)"), &maxGb, 0.0f, 50.0f, gbFmt, 0.5f))
        {
            SetCVarFloat("mm_demo_max_gb", maxGb);
            Demos_MarkDirtyList();
            MasterMenu_MarkDirty(true);
        }

        int minSec = GetCVarInt("mm_demo_min_duration_sec", 15);
        char minFmt[48];
        snprintf(minFmt, sizeof(minFmt), Loc("%d сек", "%d sec"), minSec);
        if (Tac_SliderInt(Loc("Не сохранять обрывки короче", "Discard auto-clips shorter than"), &minSec, 0, 60, minFmt))
        {
            SetCVarInt("mm_demo_min_duration_sec", minSec);
            MasterMenu_MarkDirty(true);
        }

        ImGui::Spacing();
        char expSzBuf[32];
        Demos_FormatBytes(stats.expiredBytes, expSzBuf, sizeof(expSzBuf));
        char cleanLbl[160];
        if (stats.expiredCount > 0)
            snprintf(cleanLbl, sizeof(cleanLbl),
                     Loc("Очистить устаревшие сейчас (%d шт. / %s)", "Clean Up Expired Now (%d files / %s)"),
                     stats.expiredCount, expSzBuf);
        else
            snprintf(cleanLbl, sizeof(cleanLbl), "%s", Loc("Устаревших записей нет", "No Expired Recordings"));

        if (stats.expiredCount == 0) ImGui::BeginDisabled();
        if (Tac_Button(cleanLbl, ImVec2(availW, 30.0f * scale),
                       stats.expiredCount > 0 ? TAC_BTN_DANGER : TAC_BTN_SECONDARY))
        {
            uint64_t freed = 0;
            int removed = Demos_CleanupExpired(false, &freed);
            char fBuf[32], msg[160];
            Demos_FormatBytes(freed, fBuf, sizeof(fBuf));
            snprintf(msg, sizeof(msg), Loc("Удалено записей: %d (освобождено %s)", "Removed %d recordings (%s freed)"),
                     removed, fBuf);
            Demos_SetStatusMessage(msg, false);
        }
        if (stats.expiredCount == 0) ImGui::EndDisabled();

        ImGui::TextColored(p.Muted, "%s",
                           Loc("Избранные записи (★) и чужие .dem-файлы без метаданных никогда не удаляются автоматически.",
                               "Pinned favorites (★) and unrelated .dem files are never auto-deleted."));
    }
    Tac_EndModuleCard();

    ImGui::Spacing();

    // -------------------------------------------------------------------------
    // Card 3: Snapshot & Playback Preferences
    // -------------------------------------------------------------------------
    if (Tac_BeginModuleCard("settings_demos_playback", Loc("СНИМОК НАСТРОЕК И ПРОСМОТР", "SNAPSHOT & PLAYBACK"), 0.0f, 0.0f))
    {
        bool bSaveSnap = GetCVarBool("mm_demo_save_snapshot", true);
        if (Tac_Toggle(Loc("Сохранять снимок визуальных настроек (.mmmeta)", "Save visual settings snapshot (.mmmeta)"), &bSaveSnap))
        {
            SetCVarBool("mm_demo_save_snapshot", bSaveSnap);
            MasterMenu_MarkDirty(true);
        }

        bool bRestSnap = GetCVarBool("mm_demo_restore_snapshot", true);
        if (Tac_Toggle(Loc("Восстанавливать настройки матча при просмотре", "Restore match visual settings during playback"), &bRestSnap))
        {
            SetCVarBool("mm_demo_restore_snapshot", bRestSnap);
            MasterMenu_MarkDirty(true);
        }
        ImGui::TextColored(p.Muted, "%s",
                           Loc("На время просмотра живой master_menu.ini защищён — после выхода вернутся ваши текущие настройки.",
                               "Your live master_menu.ini is protected — current settings are restored when playback ends."));

        bool bHud = GetCVarBool("mm_demo_playback_hud", true);
        if (Tac_Toggle(Loc("Компактная панель управления во время playdemo", "Show compact control bar during playdemo"), &bHud))
        {
            SetCVarBool("mm_demo_playback_hud", bHud);
            MasterMenu_MarkDirty(true);
        }

        bool bReturnSrv = GetCVarBool("mm_demo_return_server", true);
        if (Tac_Toggle(Loc("Возвращаться на сервер после окончания демки", "Return to server when demo playback ends"), &bReturnSrv))
        {
            SetCVarBool("mm_demo_return_server", bReturnSrv);
            MasterMenu_MarkDirty(true);
        }

        ImGui::Spacing();
        int defPlayer = GetCVarInt("mm_demo_default_player", 0);
        const char* playerItems[2] = {
            Loc("Плеер MetaHook (playdemo)", "MetaHook Overlay (playdemo)"),
            Loc("Таймлайн HL25 (viewdemo)", "HL25 Timeline (viewdemo)")
        };
        if (Tac_Segmented("##demo_default_player", &defPlayer, playerItems, 2, 28.0f))
        {
            SetCVarInt("mm_demo_default_player", defPlayer);
            MasterMenu_MarkDirty(true);
        }
    }
    Tac_EndModuleCard();
    }
    else
    {
    // -------------------------------------------------------------------------
    // Card 4: Demo Library Browser
    // -------------------------------------------------------------------------
    if (Tac_BeginModuleCard("settings_demos_list", Loc("БИБЛИОТЕКА ЗАПИСЕЙ", "RECORDINGS LIBRARY"), 0.0f, 0.0f))
    {
        float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float gap = 6.0f * scale;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Filter row
        float refreshW = 34.0f * scale;
        float sortW = ImClamp(availW * 0.22f, 110.0f * scale, 150.0f * scale);
        float favBtnW = ImClamp(availW * 0.24f, 110.0f * scale, 150.0f * scale);
        float searchW = ImMax(90.0f, availW - refreshW - sortW - favBtnW - gap * 3.0f);

        ImGui::SetNextItemWidth(searchW);
        ImGui::InputTextWithHint("##demo_search", Loc("Поиск по карте или названию...", "Search map or title..."),
                                 s_szSearchFilter, sizeof(s_szSearchFilter));

        ImGui::SameLine(0.0f, gap);
        const char* fLbl = (s_iListFilterMode == 0) ? Loc("Все записи", "All") : Loc("★ Избранные", "★ Pinned");
        if (Tac_Button(fLbl, ImVec2(favBtnW, 28.0f * scale),
                       (s_iListFilterMode == 1) ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
        {
            s_iListFilterMode = (s_iListFilterMode == 0) ? 1 : 0;
        }

        ImGui::SameLine(0.0f, gap);
        const char* sortItems[3] = { Loc("Новые", "Newest"), Loc("Размер", "Size"), Loc("Киллы", "Kills") };
        ImGui::SetNextItemWidth(sortW);
        ImGui::Combo("##demo_sort", &s_iSortMode, sortItems, 3);

        ImGui::SameLine(0.0f, gap);
        if (Tac_Button("R", ImVec2(refreshW, 28.0f * scale), TAC_BTN_SECONDARY))
            Demos_RefreshList();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", Loc("Обновить список", "Refresh list"));

        ImGui::Spacing();

        const std::vector<DemoEntry>& all = Demos_GetEntries();
        std::vector<size_t> filtered;
        filtered.reserve(all.size());
        for (size_t i = 0; i < all.size(); i++)
        {
            const DemoEntry& e = all[i];
            if (s_iListFilterMode == 1 && !e.favorite) continue;
            if (s_szSearchFilter[0])
            {
                bool match = ContainsCaseInsensitive(e.displayName, s_szSearchFilter) ||
                             ContainsCaseInsensitive(e.mapName, s_szSearchFilter) ||
                             ContainsCaseInsensitive(e.fileName, s_szSearchFilter);
                if (!match) continue;
            }
            filtered.push_back(i);
        }

        std::sort(filtered.begin(), filtered.end(), [&all](size_t a, size_t b) {
            const DemoEntry& ea = all[a];
            const DemoEntry& eb = all[b];
            if (s_iSortMode == 1) return ea.sizeBytes > eb.sizeBytes;
            if (s_iSortMode == 2) return ea.kills > eb.kills;
            uint64_t ta = ((uint64_t)ea.lastWriteTime.dwHighDateTime << 32) | ea.lastWriteTime.dwLowDateTime;
            uint64_t tb = ((uint64_t)eb.lastWriteTime.dwHighDateTime << 32) | eb.lastWriteTime.dwLowDateTime;
            return ta > tb;
        });

        if (filtered.empty())
        {
            ImGui::Dummy(ImVec2(1.0f, 10.0f * scale));
            ImGui::TextColored(p.Muted, "%s",
                               all.empty()
                                   ? Loc("Записей пока нет. Сыграйте матч или нажмите «Начать запись сейчас».",
                                         "No recordings yet. Play a match or click 'Start Recording Now'.")
                                   : Loc("По заданному фильтру ничего не найдено.",
                                         "No recordings match the current filter."));
        }
        else
        {
            int defPlayer = GetCVarInt("mm_demo_default_player", 0);
            double nowWall = ImGui::GetTime();
            int showCount = ImMin((int)filtered.size(), s_iVisibleCap);

            for (int rowIdx = 0; rowIdx < showCount; rowIdx++)
            {
                const DemoEntry& e = all[filtered[rowIdx]];
                ImGui::PushID(e.fullPath.c_str());

                float rowH = 58.0f * scale;
                float thumbW = 86.0f * scale;
                float thumbH = 48.0f * scale;
                ImVec2 rowPos = ImGui::GetCursorScreenPos();

                dl->AddRectFilled(rowPos, ImVec2(rowPos.x + availW, rowPos.y + rowH),
                                  ImGui::GetColorU32(e.favorite ? p.HeaderBg : p.Well));
                if (e.favorite)
                    dl->AddRectFilled(rowPos, ImVec2(rowPos.x + 3.0f * scale, rowPos.y + rowH), ImGui::GetColorU32(p.Accent));
                else if (e.willExpire)
                    dl->AddRectFilled(rowPos, ImVec2(rowPos.x + 3.0f * scale, rowPos.y + rowH), ImGui::GetColorU32(p.Danger));
                dl->AddRect(rowPos, ImVec2(rowPos.x + availW, rowPos.y + rowH), ImGui::GetColorU32(p.LineSoft));

                // Map thumbnail
                ImVec2 tPos(rowPos.x + 6.0f * scale, rowPos.y + (rowH - thumbH) * 0.5f);
                GLuint mapTex = e.mapName.empty() ? 0 : GetMapThumbnailTexture(e.mapName.c_str());
                if (mapTex != 0)
                {
                    dl->AddImage((ImTextureID)(intptr_t)mapTex, tPos, ImVec2(tPos.x + thumbW, tPos.y + thumbH));
                }
                else
                {
                    dl->AddRectFilled(tPos, ImVec2(tPos.x + thumbW, tPos.y + thumbH), ImGui::GetColorU32(p.Panel));
                    const char* mapLbl = e.mapName.empty() ? "DEM" : e.mapName.c_str();
                    Tac_DrawTruncatedText(dl, monoBold, monoBold->FontSize * 0.85f,
                                          ImVec2(tPos.x + 6.0f * scale, tPos.y + (thumbH - monoBold->FontSize * 0.85f) * 0.5f),
                                          thumbW - 12.0f * scale, ImGui::GetColorU32(p.Muted), mapLbl);
                }

                // Right-side action buttons sizing
                float bPlayW = 34.0f * scale;
                float bViewW = 34.0f * scale;
                float bFavW  = 30.0f * scale;
                float bRenW  = 30.0f * scale;
                float bDirW  = 30.0f * scale;
                float bDelW  = (s_szConfirmDeletePath == e.fullPath && nowWall < s_dConfirmDeleteExpire) ? 74.0f * scale : 30.0f * scale;
                float bGap   = 4.0f * scale;
                float totalBtnsW = bPlayW + bViewW + bFavW + bRenW + bDirW + bDelW + bGap * 5.0f;

                float textX = tPos.x + thumbW + 10.0f * scale;
                float textMaxW = ImMax(60.0f, (rowPos.x + availW - totalBtnsW - 12.0f * scale) - textX);

                // Title or inline rename input
                if (s_szRenamingPath == e.fullPath)
                {
                    ImGui::SetCursorScreenPos(ImVec2(textX, rowPos.y + 6.0f * scale));
                    ImGui::SetNextItemWidth(textMaxW);
                    if (ImGui::InputText("##rename", s_szRenameBuf, sizeof(s_szRenameBuf), ImGuiInputTextFlags_EnterReturnsTrue))
                    {
                        Demos_Rename(e.fullPath, s_szRenameBuf);
                        s_szRenamingPath.clear();
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_Escape))
                        s_szRenamingPath.clear();
                }
                else
                {
                    Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                          ImVec2(textX, rowPos.y + 8.0f * scale), textMaxW,
                                          ImGui::GetColorU32(p.Ink), e.displayName.c_str());
                }

                // Metadata subtitle line
                char szBuf[32], durBuf[32], metaLine[256];
                Demos_FormatBytes(e.sizeBytes, szBuf, sizeof(szBuf));
                if (e.durationSec > 0.0f)
                    Demos_FormatDuration(e.durationSec, durBuf, sizeof(durBuf));
                else
                    snprintf(durBuf, sizeof(durBuf), "--:--");

                if (e.hasMeta)
                {
                    snprintf(metaLine, sizeof(metaLine), "%s · %s · %s · %s · %dK/%dD (%dHS)%s%s",
                             e.mapName.empty() ? "?" : e.mapName.c_str(),
                             e.createdIso.c_str(), durBuf, szBuf,
                             e.kills, e.deaths, e.headshots,
                             e.recovered ? Loc(" · [восст.]", " · [recovered]") : "",
                             e.willExpire ? Loc(" · [устарела]", " · [expiring]") : "");
                }
                else
                {
                    snprintf(metaLine, sizeof(metaLine), "%s · %s · %s",
                             e.mapName.empty() ? "external" : e.mapName.c_str(),
                             e.createdIso.c_str(), szBuf);
                }

                Tac_DrawTruncatedText(dl, regFont, regFont->FontSize * 0.90f,
                                      ImVec2(textX, rowPos.y + 32.0f * scale), textMaxW,
                                      ImGui::GetColorU32(e.willExpire ? p.Danger : p.Muted), metaLine);

                // Action buttons aligned vertically
                float bx = rowPos.x + availW - totalBtnsW - 8.0f * scale;
                float by = rowPos.y + (rowH - 28.0f * scale) * 0.5f;

                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Tac_Button(">", ImVec2(bPlayW, 28.0f * scale),
                               defPlayer == 0 ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                    Demos_Play(e, false);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Loc("Смотреть (плеер MetaHook / playdemo)", "Watch (MetaHook overlay / playdemo)"));
                bx += bPlayW + bGap;

                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Tac_Button("#", ImVec2(bViewW, 28.0f * scale),
                               defPlayer == 1 ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                    Demos_Play(e, true);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Loc("Смотреть с перемоткой (HL25 viewdemo)", "Watch with seek timeline (HL25 viewdemo)"));
                bx += bViewW + bGap;

                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Tac_Button(e.favorite ? "★" : "☆", ImVec2(bFavW, 28.0f * scale),
                               e.favorite ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                    Demos_ToggleFavorite(e.fullPath);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", e.favorite
                                          ? Loc("Убрать из избранного", "Unpin favorite")
                                          : Loc("Закрепить (защитить от автоудаления)", "Pin (protect from auto-delete)"));
                bx += bFavW + bGap;

                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Tac_Button("E", ImVec2(bRenW, 28.0f * scale), TAC_BTN_SECONDARY))
                {
                    s_szRenamingPath = e.fullPath;
                    strncpy(s_szRenameBuf, e.displayName.c_str(), sizeof(s_szRenameBuf) - 1);
                    s_szRenameBuf[sizeof(s_szRenameBuf) - 1] = '\0';
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Loc("Переименовать", "Rename"));
                bx += bRenW + bGap;

                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Tac_Button("D", ImVec2(bDirW, 28.0f * scale), TAC_BTN_SECONDARY))
                    Demos_RevealFileInExplorer(e.fullPath);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", bWine ? Loc("Открыть папку", "Open folder") : Loc("Показать в Проводнике", "Show in Explorer"));
                bx += bDirW + bGap;

                bool armed = (s_szConfirmDeletePath == e.fullPath && nowWall < s_dConfirmDeleteExpire);
                ImGui::SetCursorScreenPos(ImVec2(bx, by));
                if (Tac_Button(armed ? Loc("Удалить?", "Delete?") : "X",
                               ImVec2(bDelW, 28.0f * scale), armed ? TAC_BTN_DANGER : TAC_BTN_SECONDARY))
                {
                    if (armed)
                    {
                        Demos_Delete(e.fullPath);
                        s_szConfirmDeletePath.clear();
                    }
                    else
                    {
                        s_szConfirmDeletePath = e.fullPath;
                        s_dConfirmDeleteExpire = nowWall + 3.0;
                    }
                }
                if (!armed && ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Loc("Удалить запись", "Delete recording"));

                // Advance cursor cleanly to next row
                ImGui::SetCursorScreenPos(ImVec2(rowPos.x, rowPos.y + rowH + 4.0f * scale));
                ImGui::Dummy(ImVec2(1.0f, 0.0f));
                ImGui::PopID();

                // Bookmark tooltip on hovering title area
                if (!e.bookmarks.empty() &&
                    ImGui::IsMouseHoveringRect(ImVec2(textX, rowPos.y), ImVec2(textX + textMaxW, rowPos.y + rowH)))
                {
                    ImGui::BeginTooltip();
                    ImGui::TextColored(p.Accent, Loc("Метки моментов (%d):", "Bookmarks (%d):"), (int)e.bookmarks.size());
                    for (const auto& bm : e.bookmarks)
                    {
                        char bmT[32];
                        Demos_FormatDuration(bm.timeSec, bmT, sizeof(bmT));
                        ImGui::Text("  %s — %s (%dK)", bmT, bm.label.c_str(), bm.killsAtMark);
                    }
                    ImGui::EndTooltip();
                }
            }

            if ((int)filtered.size() > showCount)
            {
                char moreLbl[96];
                snprintf(moreLbl, sizeof(moreLbl), Loc("Показать ещё (%d)", "Show more (%d)"),
                         (int)filtered.size() - showCount);
                if (Tac_Button(moreLbl, ImVec2(availW, 28.0f * scale), TAC_BTN_SECONDARY))
                    s_iVisibleCap += 50;
            }
        }
    }
    Tac_EndModuleCard();
    }
}

// -----------------------------------------------------------------------------
// Compact Demo Playback Overlay (NO recording indicator — playback ONLY!)
// -----------------------------------------------------------------------------
bool Demos_ShouldDrawPlaybackOverlay(void)
{
    return Demos_IsPlayingback() && !Demos_IsHudHidden() && GetCVarBool("mm_demo_playback_hud", true);
}

void Demos_DrawPlaybackOverlay(float scale, int scrW, int scrH, bool bMenuOpen)
{
    if (!Demos_ShouldDrawPlaybackOverlay())
        return;

    const TacPalette& p = MasterTheme_GetPalette();
    const DemoPlaybackState& pb = Demos_GetPlaybackState();
    const bool bInteractive = bMenuOpen || Demos_IsControlPanelOpen();

    char ctrlDisp[32] = { 0 };
    char hideDisp[32] = { 0 };
    FormatKeyDisplay(GetCVarString("mm_demo_ctrl_key", "f3"), ctrlDisp, sizeof(ctrlDisp));
    FormatKeyDisplay(GetCVarString("mm_demo_hide_hud_key", "j"), hideDisp, sizeof(hideDisp));
    if (!ctrlDisp[0]) strncpy(ctrlDisp, "F3", sizeof(ctrlDisp) - 1);
    if (!hideDisp[0]) strncpy(hideDisp, "J", sizeof(hideDisp) - 1);

    float barW = bInteractive ? ImMin(860.0f * scale, scrW * 0.94f) : ImMin(540.0f * scale, scrW * 0.86f);
    float barH = bInteractive ? 90.0f * scale : 44.0f * scale;
    ImVec2 barPos((scrW - barW) * 0.5f, scrH - barH - (bInteractive ? 18.0f * scale : 20.0f * scale));

    ImGui::SetNextWindowPos(barPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(barW, barH), ImGuiCond_Always);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
    if (!bInteractive)
        flags |= ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(p.HeaderBg.x, p.HeaderBg.y, p.HeaderBg.z, 0.93f));
    ImGui::PushStyleColor(ImGuiCol_Border, p.Accent);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * scale, 6.0f * scale));

    if (ImGui::Begin("##DemoPlaybackOverlay", NULL, flags))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float innerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);

        char curBuf[32], totBuf[32], seekBuf[32];
        Demos_FormatDuration(pb.elapsedSec, curBuf, sizeof(curBuf));
        if (pb.totalSec > 0.0f)
            Demos_FormatDuration(pb.totalSec, totBuf, sizeof(totBuf));
        else
            snprintf(totBuf, sizeof(totBuf), "--:--");

        // Top info line
        char line[256];
        if (pb.seeking)
        {
            Demos_FormatDuration(pb.seekTargetSec, seekBuf, sizeof(seekBuf));
            snprintf(line, sizeof(line), Loc(">>  ПЕРЕМОТКА -> %s  (%s / %s)  ·  %s",
                                             ">>  SEEKING -> %s  (%s / %s)  ·  %s"),
                     seekBuf, curBuf, totBuf,
                     pb.displayName.empty() ? "Demo" : pb.displayName.c_str());
        }
        else if (bInteractive)
        {
            snprintf(line, sizeof(line), "%s  %s  ·  %s / %s  ·  %.2gx   [%s — %s]",
                     pb.paused ? "II" : ">",
                     pb.displayName.empty() ? "Demo" : pb.displayName.c_str(),
                     curBuf, totBuf, pb.speedMult,
                     ctrlDisp, Loc("закрыть курсор", "close cursor"));
        }
        else
        {
            snprintf(line, sizeof(line), "%s  %s  ·  %s / %s  ·  %.2gx   [%s — %s  ·  %s — %s]",
                     pb.paused ? "II" : ">",
                     pb.displayName.empty() ? "Demo" : pb.displayName.c_str(),
                     curBuf, totBuf, pb.speedMult,
                     ctrlDisp, Loc("управление", "controls"),
                     hideDisp, Loc("скрыть", "hide"));
        }
        ImGui::TextColored(pb.seeking ? ImVec4(1.0f, 0.85f, 0.25f, 1.0f) : p.HeaderText, "%s", line);

        // Timeline bar (clickable seek track when interactive and totalSec known!)
        float trackH = bInteractive ? 12.0f * scale : 6.0f * scale;
        float hitPadY = bInteractive ? 4.0f * scale : 0.0f;
        ImVec2 pp = ImGui::GetCursorScreenPos();
        ImVec2 trackMin(pp.x, pp.y + hitPadY);
        ImVec2 trackMax(pp.x + innerW, trackMin.y + trackH);

        dl->AddRectFilled(trackMin, trackMax, ImGui::GetColorU32(p.Well));
        dl->AddRect(trackMin, trackMax, ImGui::GetColorU32(p.LineSoft));

        if (pb.totalSec > 0.1f)
        {
            float frac = ImClamp(pb.elapsedSec / pb.totalSec, 0.0f, 1.0f);
            float fillX = trackMin.x + innerW * frac;
            dl->AddRectFilled(trackMin, ImVec2(fillX, trackMax.y), ImGui::GetColorU32(p.Accent));

            // Yellow bookmark ticks
            for (const auto& bm : pb.bookmarks)
            {
                float bf = ImClamp(bm.timeSec / pb.totalSec, 0.0f, 1.0f);
                float bx = trackMin.x + innerW * bf;
                dl->AddRectFilled(ImVec2(bx - 1.5f * scale, trackMin.y - 2.0f * scale),
                                  ImVec2(bx + 1.5f * scale, trackMax.y + 2.0f * scale),
                                  ImGui::GetColorU32(ImVec4(1.0f, 0.85f, 0.25f, 1.0f)));
            }

            // Target seek marker while seeking
            if (pb.seeking)
            {
                float sf = ImClamp(pb.seekTargetSec / pb.totalSec, 0.0f, 1.0f);
                float sx = trackMin.x + innerW * sf;
                dl->AddLine(ImVec2(sx, trackMin.y - 3.0f * scale), ImVec2(sx, trackMax.y + 3.0f * scale),
                            ImGui::GetColorU32(ImVec4(1.0f, 0.85f, 0.25f, 1.0f)), 2.0f * scale);
            }

            // Crisp playhead knob when interactive
            if (bInteractive)
            {
                float knobR = 6.5f * scale;
                float knobY = (trackMin.y + trackMax.y) * 0.5f;
                dl->AddCircleFilled(ImVec2(fillX, knobY), knobR, ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)));
                dl->AddCircle(ImVec2(fillX, knobY), knobR, ImGui::GetColorU32(p.Accent), 0, 1.8f);
            }
        }

        if (bInteractive)
        {
            ImGui::SetCursorScreenPos(pp);
            bool trackClicked = ImGui::InvisibleButton("##demo_seek_bar", ImVec2(innerW, trackH + hitPadY * 2.0f));
            bool trackHovered = ImGui::IsItemHovered();
            if (trackHovered && pb.totalSec > 0.1f)
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                float mx = ImGui::GetIO().MousePos.x;
                float hf = ImClamp((mx - trackMin.x) / innerW, 0.0f, 1.0f);
                float hoverSec = hf * pb.totalSec;
                float hx = trackMin.x + innerW * hf;
                dl->AddLine(ImVec2(hx, trackMin.y - 2.0f * scale), ImVec2(hx, trackMax.y + 2.0f * scale),
                            ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 0.70f)), 1.2f);

                // Find nearby bookmark for rich tooltip
                const DemoBookmark* nearBm = nullptr;
                float bestDiff = pb.totalSec * 0.025f;
                for (const auto& bm : pb.bookmarks)
                {
                    float d = fabsf(bm.timeSec - hoverSec);
                    if (d <= bestDiff)
                    {
                        bestDiff = d;
                        nearBm = &bm;
                    }
                }
                char hBuf[32];
                Demos_FormatDuration(nearBm ? nearBm->timeSec : hoverSec, hBuf, sizeof(hBuf));
                if (nearBm)
                    ImGui::SetTooltip("%s — %s (%dK)", hBuf, nearBm->label.c_str(), nearBm->killsAtMark);
                else
                    ImGui::SetTooltip(Loc("Перейти к %s", "Seek to %s"), hBuf);

                if (trackClicked)
                    Demos_SeekTo(nearBm ? nearBm->timeSec : hoverSec);
            }
            else if (trackHovered)
            {
                ImGui::SetTooltip("%s", Loc("Перемотка доступна для демок с метаданными (.mmmeta)",
                                            "Timeline seeking requires .mmmeta duration metadata"));
            }
        }
        else
        {
            ImGui::Dummy(ImVec2(innerW, trackH + 4.0f * scale));
        }

        if (bInteractive)
        {
            ImGui::SetCursorScreenPos(ImVec2(pp.x, trackMax.y + 7.0f * scale));
            float gap = 5.0f * scale;
            float btnH = 26.0f * scale;

            if (Tac_Button(Loc("С начала", "Restart"), ImVec2(76.0f * scale, btnH), TAC_BTN_SECONDARY))
                Demos_RestartCurrent();
            ImGui::SameLine(0.0f, gap);

            if (Tac_Button(pb.paused ? Loc("Продолжить", "Play") : Loc("Пауза", "Pause"),
                           ImVec2(88.0f * scale, btnH), pb.paused ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                Demos_TogglePause();
            ImGui::SameLine(0.0f, gap);

            static const float kSpeeds[5] = { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
            static const char* kSpdLbl[5] = { "0.25x", "0.5x", "1x", "2x", "4x" };
            for (int i = 0; i < 5; i++)
            {
                bool active = (!pb.seeking && fabsf(pb.speedMult - kSpeeds[i]) < 0.02f);
                if (Tac_Button(kSpdLbl[i], ImVec2(48.0f * scale, btnH), active ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                    Demos_SetSpeed(kSpeeds[i]);
                ImGui::SameLine(0.0f, gap);
            }

            if (pb.hasSnapshot)
            {
                if (Tac_Button(pb.usingSnapshot ? Loc("Снимок", "Snapshot") : Loc("Текущие", "Live"),
                               ImVec2(78.0f * scale, btnH), pb.usingSnapshot ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                    Demos_SetUseSnapshot(!pb.usingSnapshot);
                ImGui::SameLine(0.0f, gap);
            }

            bool bXray = GetCVarInt("spec_xray", 0) > 0;
            if (Tac_Button("X-Ray", ImVec2(54.0f * scale, btnH), bXray ? TAC_BTN_PRIMARY : TAC_BTN_SECONDARY))
                SetCVarInt("spec_xray", bXray ? 0 : 1);
            ImGui::SameLine(0.0f, gap);

            if (Tac_Button(Loc("Скрыть UI", "Hide UI"), ImVec2(78.0f * scale, btnH), TAC_BTN_SECONDARY))
                Demos_SetHudHidden(true);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(Loc("Скрыть интерфейс демки (%s — вернуть)", "Hide demo interface (%s to restore)"), hideDisp);
            ImGui::SameLine(0.0f, gap);

            bool hasRet = (GetCVarBool("mm_demo_return_server", true) && Demos_GetReturnServer()[0] != '\0');
            if (Tac_Button(Loc("Стоп", "Stop"), ImVec2(-1.0f, btnH), TAC_BTN_DANGER))
                Demos_StopPlayback();
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", hasRet
                                      ? Loc("Остановить просмотр и вернуться на сервер", "Stop playback and return to server")
                                      : Loc("Остановить просмотр", "Stop playback"));
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}
