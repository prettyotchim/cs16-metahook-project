#include "tab_world.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"

#include <windows.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

static int s_iSubTabWorld = 0;

void TabWorld_SetSubTab(int idx)
{
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    s_iSubTabWorld = idx;
}

// Skybox directory scanner state
static std::vector<std::string> s_SkyboxFileList;
static bool s_SkyboxListScanned = false;

// Custom particle path buffer
static char s_partCustomBuf[260] = "";
static bool s_partBufInited = false;

static void ScanSkyboxDirectory(void)
{
    s_SkyboxFileList.clear();
    s_SkyboxListScanned = true;

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA("cstrike/metahook/skyboxes/*.*", &fd);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                const char* ext = strrchr(fd.cFileName, '.');
                if (ext && (!stricmp(ext, ".png") || !stricmp(ext, ".jpg") || !stricmp(ext, ".jpeg") ||
                            !stricmp(ext, ".bmp") || !stricmp(ext, ".tga") || !stricmp(ext, ".gif")))
                {
                    s_SkyboxFileList.push_back(fd.cFileName);
                }
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    std::sort(s_SkyboxFileList.begin(), s_SkyboxFileList.end(), [](const std::string& a, const std::string& b) {
        return stricmp(a.c_str(), b.c_str()) < 0;
    });
}

static void DrawCardDivider(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float w = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    ImGui::Dummy(ImVec2(1.0f, 3.0f * scale));
    pos = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + 1.0f), ImGui::GetColorU32(p.LineSoft));
    ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));
}

static void DrawPathWell(const char* text, float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* mono = MasterTheme_GetFontMono();
    if (!mono) mono = ImGui::GetFont();

    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float h = 26.0f * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::InvisibleButton("##PathWell", ImVec2(availW, h));
    bool hov = ImGui::IsItemHovered();

    dl->AddRectFilled(pos, ImVec2(pos.x + availW, pos.y + h), ImGui::GetColorU32(p.Well));
    dl->AddRect(pos, ImVec2(pos.x + availW, pos.y + h), ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);

    float padX = 8.0f * scale;
    float ty = pos.y + (h - mono->FontSize) * 0.5f;
    bool truncated = false;
    Tac_DrawTruncatedText(dl, mono, mono->FontSize, ImVec2(pos.x + padX, ty),
                          ImMax(0.0f, availW - padX * 2.0f), ImGui::GetColorU32(p.InkSoft),
                          text ? text : "", &truncated);

    if (truncated && hov && text && text[0])
    {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(text);
        ImGui::EndTooltip();
    }
}

static void DrawSubtab_Atmosphere(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();

    // Top Master Card (2x2 grid)
    if (Tac_BeginModuleCard("WorldMasterCard", Loc("Управление миром (Master)", "World Master Control"), 0.0f, 0.0f))
    {
        float availW = ImGui::GetContentRegionAvail().x;
        float colGap = 14.0f * scale;
        float colW = floorf((availW - colGap) * 0.5f);
        ImVec2 gridStart = ImGui::GetCursorScreenPos();

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::BeginChild("##WorldMasterL", ImVec2(colW, 0.0f), ImGuiChildFlags_AutoResizeY,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
            bool bMasterEnable = GetCVarBool("wm_enable", true);
            if (Tac_Toggle(Loc("Шейдерная модуляция мира", "World Shader Modulation"), &bMasterEnable))
                SetCVarBool("wm_enable", bMasterEnable);

            bool bVmExclude = GetCVarBool("wm_viewmodel_exclude", true);
            if (Tac_Toggle(Loc("Исключить руки и оружие", "Exclude Hands & Weapon"), &bVmExclude))
                SetCVarBool("wm_viewmodel_exclude", bVmExclude);
        }
        ImGui::EndChild();
        float colLMaxY = ImGui::GetItemRectMax().y;

        ImGui::SetCursorScreenPos(ImVec2(gridStart.x + colW + colGap, gridStart.y));
        ImGui::BeginChild("##WorldMasterR", ImVec2(colW, 0.0f), ImGuiChildFlags_AutoResizeY,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
            bool bWinterDust = GetCVarBool("wm_winter_dust", true);
            if (Tac_Toggle(Loc("Зимний даст (Dust / Dust2)", "Winter Dust (Dust / Dust2)"), &bWinterDust))
                SetCVarBool("wm_winter_dust", bWinterDust);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Мгновенно заменяет песчаные текстуры карт Dust / Dust2 на снежные прямо во время игры.",
                    "Instantly swaps sand textures of Dust / Dust2 maps with snowy textures in real time."));

            if (Tac_Button(Loc("Сбросить мир", "Reset World Defaults"), ImVec2(-1, 26.0f * scale), TAC_BTN_DARK))
                ExecCmd("wm_reset");
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        float colRMaxY = ImGui::GetItemRectMax().y;

        ImGui::SetCursorScreenPos(ImVec2(gridStart.x, ImMax(colLMaxY, colRMaxY)));
        ImGui::Dummy(ImVec2(1.0f, 0.0f));
    }
    Tac_EndModuleCard();

    ImGui::Spacing();

    // Presets Card (7 presets in 4-col grid)
    if (Tac_BeginModuleCard("WorldPresetsCard", Loc("Единый выбор атмосферы (в 1 клик)", "Visual Atmosphere Presets (1-Click)"), 0.0f, 0.0f))
    {
        const char* presets[7] = {
            "CS2 Clean",
            Loc("Глубокая ночь", "Deep Night"),
            Loc("Закат / Golden", "Sunset / Golden"),
            Loc("Нуар (B&W)", "Noir (B&W)"),
            Loc("Асфальт Dark", "Asphalt Dark"),
            "Cyberpunk 2077",
            "Synthwave 80s"
        };
        const int presetIds[7] = { 1, 5, 4, 3, 6, 2, 7 };
        int clickedPreset = -1;
        if (Tac_PresetGrid("##WorldPresetsGrid", &clickedPreset, presets, 7, 4, 28.0f))
        {
            if (clickedPreset >= 0 && clickedPreset < 7)
            {
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "wm_preset %d", presetIds[clickedPreset]);
                ExecCmd(cmd);
            }
        }
        ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
    }
    Tac_EndModuleCard();

    ImGui::Spacing();

    // 2 Columns: Color Grading | World Lighting + Scaling
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WorldColorGrading", Loc("Цветокоррекция экрана", "Color Grading"), colW, 0.0f))
        {
            bool bGrad = GetCVarBool("wm_grading", true);
            if (Tac_Toggle(Loc("Включить цветокоррекцию", "Enable Color Grading"), &bGrad))
                SetCVarBool("wm_grading", bGrad);

            bool bSkyExcl = GetCVarBool("wm_sky_exclude_grading", true);
            if (Tac_Toggle(Loc("Исключать небо из цветокоррекции", "Exclude Skybox from Grading"), &bSkyExcl))
                SetCVarBool("wm_sky_exclude_grading", bSkyExcl);

            float sat = GetCVarFloat("wm_saturation", 1.25f);
            if (Tac_SliderFloat(Loc("Насыщенность (Vibrance)", "Saturation (Vibrance)"), &sat, 0.0f, 3.0f, "%.2fx"))
                SetCVarFloat("wm_saturation", sat);

            float cont = GetCVarFloat("wm_contrast", 1.15f);
            if (Tac_SliderFloat(Loc("Контраст", "Contrast"), &cont, 0.5f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_contrast", cont);

            float bright = GetCVarFloat("wm_brightness", 1.05f);
            if (Tac_SliderFloat(Loc("Яркость / Экспозиция", "Brightness / Exposure"), &bright, 0.5f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_brightness", bright);

            float temp = GetCVarFloat("wm_temperature", 0.0f);
            if (Tac_SliderFloat(Loc("Температура (Холод / Тепло)", "Temperature (Cool / Warm)"), &temp, -1.0f, 1.0f, "%.2f"))
                SetCVarFloat("wm_temperature", temp);

            float sharp = GetCVarFloat("wm_sharpen", 0.2f);
            if (Tac_SliderFloat(Loc("Чёткость / Резкость (Clarity)", "Clarity / Sharpen"), &sharp, 0.0f, 1.0f, "%.2f"))
                SetCVarFloat("wm_sharpen", sharp);

            bool bFastSharp = GetCVarBool("wm_fast_sharpen", true);
            if (Tac_Toggle(Loc("Быстрая резкость (Fast Sharpen)", "Fast Sharpen"), &bFastSharp))
                SetCVarBool("wm_fast_sharpen", bFastSharp);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WorldLightingCard", Loc("Освещение мира", "World Lighting"), colW, 0.0f))
        {
            bool bNight = GetCVarBool("wm_night", false);
            if (Tac_Toggle(Loc("Режим ночи", "Night Mode"), &bNight))
                SetCVarBool("wm_night", bNight);

            if (bNight)
            {
                float dark = GetCVarFloat("wm_night_darkness", 0.65f);
                if (Tac_SliderFloat(Loc("Затемнение ночи", "Night Darkness"), &dark, 0.1f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_night_darkness", dark);
            }

            bool bSunset = GetCVarBool("wm_sunset", false);
            if (Tac_Toggle(Loc("Режим заката", "Sunset Mode"), &bSunset))
                SetCVarBool("wm_sunset", bSunset);

            if (bSunset)
            {
                float warmth = GetCVarFloat("wm_sunset_warmth", 0.75f);
                if (Tac_SliderFloat(Loc("Теплота золотых лучей", "Golden Rays Warmth"), &warmth, 0.1f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_sunset_warmth", warmth);
            }

            bool bAsphalt = GetCVarBool("wm_asphalt", false);
            if (Tac_Toggle(Loc("Стиль Асфальт", "Asphalt Style"), &bAsphalt))
                SetCVarBool("wm_asphalt", bAsphalt);

            if (bAsphalt)
            {
                float aspDark = GetCVarFloat("wm_asphalt_darkness", 0.50f);
                if (Tac_SliderFloat(Loc("Затемнение асфальта", "Asphalt Darkness"), &aspDark, 0.1f, 1.0f, "%.2f"))
                    SetCVarFloat("wm_asphalt_darkness", aspDark);
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("WorldScalingCard", Loc("Оптимизация 3K+ / Масштаб", "3K+ Optimization & Scaling"), colW, 0.0f))
        {
            const char* auto3kModes[3] = {
                Loc("Выкл (Нативный 3K)", "Off (Native 3K)"),
                Loc("Тяжёлые буферы (PostFX + Вода)", "Heavy Buffers (PostFX + Water)"),
                Loc("Вся 3D-сцена + буферы (Макс. FPS)", "Full 3D Scene + Buffers (Max FPS)")
            };
            int auto3k = GetCVarInt("wm_3k_autoscale", 2);
            if (auto3k < 0) auto3k = 0;
            if (auto3k > 2) auto3k = 2;
            if (Tac_Combo(Loc("Оптимизация 3K+", "3K+ Optimization"), &auto3k, auto3kModes, 3))
                SetCVarInt("wm_3k_autoscale", auto3k);

            const char* renderScales[4] = {
                Loc("Авто / Нативный", "Auto / Native"),
                Loc("Баланс (1080p)", "Balanced (1080p)"),
                Loc("Производительность (50%)", "Performance (50%)"),
                Loc("Ультра (720p)", "Ultra (720p)")
            };
            int rScale = GetCVarInt("wm_render_scale", 0);
            if (rScale < 0) rScale = 0;
            if (rScale > 3) rScale = 3;
            if (Tac_Combo(Loc("Масштаб рендера", "Render Scale"), &rScale, renderScales, 4))
                SetCVarInt("wm_render_scale", rScale);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

    (void)p;
    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

static void DrawSubtab_SkyAndLight(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WorldCustomSky", Loc("Кастомный скайбокс", "Custom Skybox"), colW, 0.0f))
        {
            bool bSkyEnable = GetCVarBool("wm_custom_sky_enable", false);
            if (Tac_Toggle(Loc("Включить кастомный скайбокс", "Enable Custom Skybox"), &bSkyEnable))
                SetCVarBool("wm_custom_sky_enable", bSkyEnable);

            bool bSkyExcl = GetCVarBool("wm_sky_exclude_grading", true);
            if (Tac_Toggle(Loc("Исключить небо из цветокоррекции##sky", "Exclude Skybox from Grading##sky"), &bSkyExcl))
                SetCVarBool("wm_sky_exclude_grading", bSkyExcl);

            DrawCardDivider(scale);

            if (IsSkyboxDialogActive())
            {
                ImGui::TextColored(p.Accent, "%s", Loc("[Проводник открыт... Выберите файл]", "[Explorer open... Select a file]"));
            }
            else
            {
                if (Tac_Button(Loc("Открыть проводник (файл на ПК...)", "Open Explorer (file on PC...)"), ImVec2(-1, 28.0f * scale), TAC_BTN_SECONDARY))
                    StartSkyboxAsyncDialog();
            }

            if (!s_SkyboxListScanned)
                ScanSkyboxDirectory();

            ImGui::Spacing();

            if (Tac_Button(Loc("Обновить пресеты ('skyboxes/')", "Refresh Presets ('skyboxes/')"), ImVec2(-1, 26.0f * scale), TAC_BTN_SECONDARY))
                ScanSkyboxDirectory();

            char cntBuf[64];
            snprintf(cntBuf, sizeof(cntBuf), Loc("Найдено пресетов: %d", "Presets found: %d"), (int)s_SkyboxFileList.size());
            ImGui::TextColored(p.Muted, "%s", cntBuf);

            if (!s_SkyboxFileList.empty())
            {
                const char* curSky = GetCVarString("wm_custom_sky_path", "");
                int curSel = -1;
                for (size_t i = 0; i < s_SkyboxFileList.size(); i++)
                {
                    if (curSky && strstr(curSky, s_SkyboxFileList[i].c_str()) != NULL)
                    {
                        curSel = (int)i;
                        break;
                    }
                }

                const char* previewText = (curSel >= 0) ? s_SkyboxFileList[curSel].c_str() : Loc("Выберите пресет...", "Select preset...");
                if (Tac_BeginCombo(Loc("Пресет скайбокса", "Skybox Preset"), previewText))
                {
                    for (size_t i = 0; i < s_SkyboxFileList.size(); i++)
                    {
                        bool isSelected = (curSel == (int)i);
                        if (ImGui::Selectable(s_SkyboxFileList[i].c_str(), isSelected))
                        {
                            char fullPath[MAX_PATH];
                            snprintf(fullPath, sizeof(fullPath), "cstrike/metahook/skyboxes/%s", s_SkyboxFileList[i].c_str());
                            SetCVarString("wm_custom_sky_path", fullPath);
                            SetCVarBool("wm_custom_sky_enable", true);
                        }
                        if (isSelected)
                            ImGui::SetItemDefaultFocus();
                    }
                    Tac_EndCombo();
                }
            }

            const char* curPath = GetCVarString("wm_custom_sky_path", "");
            const char* displayPath = (curPath && curPath[0]) ? curPath : Loc("Стандартное небо карты", "Default map skybox");
            DrawPathWell(displayPath, scale);

            ImGui::Spacing();
            if (Tac_Button(Loc("Сбросить на стандартное небо карты", "Reset to Default Map Skybox"), ImVec2(-1, 26.0f * scale), TAC_BTN_DARK))
            {
                SetCVarBool("wm_custom_sky_enable", false);
                SetCVarString("wm_custom_sky_path", "");
            }
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("WorldSkyProj", Loc("Проекция и анимация скайбокса", "Skybox Projection & Animation"), colW, 0.0f))
        {
            const char* projectionModes[3] = {
                Loc("360° Сферическая панорама", "360° Spherical Panorama"),
                Loc("Небесный купол (Dome)", "Celestial Dome"),
                Loc("Цилиндрический горизонт", "Cylindrical Horizon")
            };
            int curMode = GetCVarInt("wm_custom_sky_mode", 0);
            if (curMode < 0) curMode = 0;
            if (curMode > 2) curMode = 2;
            if (Tac_Combo(Loc("Геометрия проекции", "Projection Geometry"), &curMode, projectionModes, 3))
                SetCVarInt("wm_custom_sky_mode", curMode);

            float brightness = GetCVarFloat("wm_custom_sky_brightness", 1.0f);
            if (Tac_SliderFloat(Loc("Яркость / Экспозиция", "Brightness / Exposure"), &brightness, 0.1f, 3.0f, "%.2fx"))
                SetCVarFloat("wm_custom_sky_brightness", brightness);

            float rotSpeed = GetCVarFloat("wm_custom_sky_rotation_speed", 0.0f);
            if (Tac_SliderFloat(Loc("Скорость вращения неба", "Sky Rotation Speed"), &rotSpeed, -10.0f, 10.0f, "%.1f"))
                SetCVarFloat("wm_custom_sky_rotation_speed", rotSpeed);

            const char* rotLabels[3] = {
                Loc("0 (Стоп)", "0 (Stop)"),
                Loc("1 (Медленно)", "1 (Slow)"),
                Loc("-1 (Реверс)", "-1 (Reverse)")
            };
            int rotIdx = -1;
            if (fabsf(rotSpeed - 0.0f) < 0.05f) rotIdx = 0;
            else if (fabsf(rotSpeed - 1.0f) < 0.05f) rotIdx = 1;
            else if (fabsf(rotSpeed + 1.0f) < 0.05f) rotIdx = 2;

            if (Tac_PresetGrid("##SkyRotQuick", &rotIdx, rotLabels, 3, 3, 24.0f))
            {
                const float rotVals[3] = { 0.0f, 1.0f, -1.0f };
                if (rotIdx >= 0 && rotIdx < 3)
                    SetCVarFloat("wm_custom_sky_rotation_speed", rotVals[rotIdx]);
            }

            float horizon = GetCVarFloat("wm_custom_sky_horizon", 0.0f);
            if (Tac_SliderFloat(Loc("Смещение горизонта (Elevation)", "Horizon Offset (Elevation)"), &horizon, -1.0f, 1.0f, "%.2f"))
                SetCVarFloat("wm_custom_sky_horizon", horizon);

            if (Tac_Button(Loc("Сбросить горизонт", "Reset Horizon"), ImVec2(-1, 24.0f * scale), TAC_BTN_SECONDARY))
                SetCVarFloat("wm_custom_sky_horizon", 0.0f);

            float animSpeed = GetCVarFloat("wm_custom_sky_anim_speed", 1.0f);
            if (Tac_SliderFloat(Loc("Скорость анимации GIF", "GIF Animation Speed"), &animSpeed, 0.1f, 5.0f, "%.2fx"))
                SetCVarFloat("wm_custom_sky_anim_speed", animSpeed);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WorldProcSky", Loc("Процедурное небо и лучи", "Procedural Sky & God Rays"), colW, 0.0f))
        {
            bool bProcSky = GetCVarBool("wm_proc_sky", true);
            if (Tac_Toggle(Loc("Процедурное живое небо + облака", "Procedural Live Sky + Clouds"), &bProcSky))
                SetCVarBool("wm_proc_sky", bProcSky);

            float cloudCov = GetCVarFloat("wm_sky_cloud_cov", 0.48f);
            if (Tac_SliderFloat(Loc("Плотность облаков", "Cloud Coverage"), &cloudCov, 0.0f, 1.0f, "%.2f"))
                SetCVarFloat("wm_sky_cloud_cov", cloudCov);

            float cloudSpd = GetCVarFloat("wm_sky_cloud_speed", 1.0f);
            if (Tac_SliderFloat(Loc("Скорость ветра облаков", "Cloud Wind Speed"), &cloudSpd, 0.0f, 3.0f, "%.2fx"))
                SetCVarFloat("wm_sky_cloud_speed", cloudSpd);

            float sunElev = GetCVarFloat("wm_sky_sun_elev", 32.0f);
            if (Tac_SliderFloat(Loc("Высота солнца (°)", "Sun Elevation (°)"), &sunElev, 5.0f, 85.0f, "%.0f°"))
                SetCVarFloat("wm_sky_sun_elev", sunElev);

            float sunAzim = GetCVarFloat("wm_sky_sun_azim", 42.0f);
            if (Tac_SliderFloat(Loc("Азимут солнца (°)", "Sun Azimuth (°)"), &sunAzim, 0.0f, 360.0f, "%.0f°"))
                SetCVarFloat("wm_sky_sun_azim", sunAzim);

            if (GetCVarBool("wm_weather_dynamic", false))
            {
                ImGui::TextColored(p.Accent, "%s", Loc("Высота солнца и облака сейчас движутся по циклу погоды.", "Sun elevation & clouds are driven by Dynamic Weather."));
            }

            DrawCardDivider(scale);

            bool bGodRays = GetCVarBool("wm_godrays", true);
            if (Tac_Toggle(Loc("Объёмные солнечные лучи (God Rays)", "Volumetric God Rays"), &bGodRays))
                SetCVarBool("wm_godrays", bGodRays);

            float grInt = GetCVarFloat("wm_godrays_intensity", 0.45f);
            if (Tac_SliderFloat(Loc("Интенсивность лучей", "God Rays Intensity"), &grInt, 0.0f, 1.5f, "%.2f"))
                SetCVarFloat("wm_godrays_intensity", grInt);

            float grDecay = GetCVarFloat("wm_godrays_decay", 0.95f);
            if (Tac_SliderFloat(Loc("Длина шлейфа лучей", "God Rays Decay"), &grDecay, 0.85f, 0.99f, "%.3f"))
                SetCVarFloat("wm_godrays_decay", grDecay);
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("WorldPostFX", Loc("Контактные тени и HDR Bloom", "GTAO Shadows & HDR Bloom"), colW, 0.0f))
        {
            bool bGtao = GetCVarBool("wm_gtao", true);
            if (Tac_Toggle(Loc("GTAO / Контактные тени", "GTAO / Contact Shadows"), &bGtao))
                SetCVarBool("wm_gtao", bGtao);

            float gtaoInt = GetCVarFloat("wm_gtao_intensity", 0.75f);
            if (Tac_SliderFloat(Loc("Сила контактных теней", "Shadow Intensity"), &gtaoInt, 0.0f, 1.5f, "%.2f"))
                SetCVarFloat("wm_gtao_intensity", gtaoInt);

            float gtaoRad = GetCVarFloat("wm_gtao_radius", 28.0f);
            if (Tac_SliderFloat(Loc("Радиус теней (юниты)", "Shadow Radius (units)"), &gtaoRad, 8.0f, 64.0f, "%.0f u"))
                SetCVarFloat("wm_gtao_radius", gtaoRad);

            DrawCardDivider(scale);

            bool bBloom = GetCVarBool("wm_bloom", true);
            if (Tac_Toggle(Loc("HDR Bloom (Dual Kawase)", "HDR Bloom (Dual Kawase)"), &bBloom))
                SetCVarBool("wm_bloom", bBloom);

            float bloomInt = GetCVarFloat("wm_bloom_intensity", 0.55f);
            if (Tac_SliderFloat(Loc("Яркость свечения (Bloom)", "Bloom Intensity"), &bloomInt, 0.0f, 2.0f, "%.2f"))
                SetCVarFloat("wm_bloom_intensity", bloomInt);

            float bloomThr = GetCVarFloat("wm_bloom_threshold", 0.78f);
            if (Tac_SliderFloat(Loc("Порог яркости", "Luminance Threshold"), &bloomThr, 0.3f, 1.5f, "%.2f"))
                SetCVarFloat("wm_bloom_threshold", bloomThr);

            float bloomSpr = GetCVarFloat("wm_bloom_spread", 1.0f);
            if (Tac_SliderFloat(Loc("Радиус рассеивания", "Bloom Spread"), &bloomSpr, 0.4f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_bloom_spread", bloomSpr);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

static const float kDynDefaultB[5] = { 0.28f, 0.41f, 0.51f, 0.63f, 0.85f };
static const float kDynMinSeg = 0.04f;
static int s_iDynDragHandle = -1;
static float s_flDynDragStartB[5] = { 0.28f, 0.41f, 0.51f, 0.63f, 0.85f };
static float s_flDynDragCurB[5] = { 0.28f, 0.41f, 0.51f, 0.63f, 0.85f };
static bool s_bDynScrubbing = false;
static DWORD s_dwDynLastSeekMs = 0;

static void SanitizeTimelineBounds(const float rawB[5], float outB[5])
{
    float u[7] = { 0.0f, 0.28f, 0.41f, 0.51f, 0.63f, 0.85f, 1.0f };
    for (int i = 0; i < 5; ++i)
    {
        float v = rawB[i];
        if (!(v >= 0.0f && v <= 1.0f))
            v = kDynDefaultB[i];
        float lo = (float)(i + 1) * kDynMinSeg;
        float hi = 1.0f - (float)(5 - i) * kDynMinSeg;
        u[i + 1] = ImClamp(v, lo, hi);
    }
    for (int i = 1; i <= 5; ++i)
        if (u[i] < u[i - 1] + kDynMinSeg) u[i] = u[i - 1] + kDynMinSeg;
    for (int i = 5; i >= 1; --i)
        if (u[i] > u[i + 1] - kDynMinSeg) u[i] = u[i + 1] - kDynMinSeg;
    for (int i = 0; i < 5; ++i)
        outB[i] = u[i + 1];
}

static void ApplyTimelineHandleDrag(int idx, float targetX, const float startB[5], float outB[5])
{
    float startU[7] = { 0.0f, startB[0], startB[1], startB[2], startB[3], startB[4], 1.0f };
    float minX = (float)(idx + 1) * kDynMinSeg;
    float maxX = 1.0f - (float)(5 - idx) * kDynMinSeg;
    float x = ImClamp(targetX, minX, maxX);
    float origX = startU[idx + 1];

    float outU[7];
    outU[0] = 0.0f;
    outU[6] = 1.0f;
    outU[idx + 1] = x;

    if (x <= origX)
    {
        // Moving LEFT: compress left phases proportionally on slack; only adjacent right phase expands
        int leftCount = idx + 1;
        float minSum = (float)leftCount * kDynMinSeg;
        float oldSlack = origX - minSum;
        float newSlack = x - minSum;
        float scaleRatio = (oldSlack > 1e-5f) ? ImClamp(newSlack / oldSlack, 0.0f, 1.0f) : 0.0f;
        for (int s = 0; s < leftCount; ++s)
        {
            float origLen = startU[s + 1] - startU[s];
            float newLen = kDynMinSeg + ImMax(0.0f, origLen - kDynMinSeg) * scaleRatio;
            outU[s + 1] = (s == leftCount - 1) ? x : (outU[s] + newLen);
        }
        for (int k = idx + 2; k <= 5; ++k)
            outU[k] = startU[k];
    }
    else
    {
        // Moving RIGHT: only adjacent left phase expands; compress right phases proportionally on slack
        for (int k = 1; k <= idx; ++k)
            outU[k] = startU[k];

        int rightCount = 5 - idx;
        float minSum = (float)rightCount * kDynMinSeg;
        float oldSlack = (1.0f - origX) - minSum;
        float newSlack = (1.0f - x) - minSum;
        float scaleRatio = (oldSlack > 1e-5f) ? ImClamp(newSlack / oldSlack, 0.0f, 1.0f) : 0.0f;
        float acc = x;
        for (int s = idx + 1; s < 6; ++s)
        {
            float origLen = startU[s + 1] - startU[s];
            float newLen = kDynMinSeg + ImMax(0.0f, origLen - kDynMinSeg) * scaleRatio;
            acc += newLen;
            outU[s + 1] = (s == 5) ? 1.0f : acc;
        }
    }

    for (int i = 0; i < 5; ++i)
        outB[i] = outU[i + 1];
}

static void FormatCompactDuration(float sec, char* buf, size_t bufSize)
{
    if (sec < 0.0f) sec = 0.0f;
    if (sec < 60.0f)
    {
        if (sec < 10.0f)
            snprintf(buf, bufSize, Loc("%.1fс", "%.1fs"), sec);
        else
            snprintf(buf, bufSize, Loc("%.0fс", "%.0fs"), sec);
    }
    else
    {
        int mins = (int)(sec / 60.0f);
        int rem = (int)(sec + 0.5f) - mins * 60;
        if (rem >= 60) { mins++; rem -= 60; }
        snprintf(buf, bufSize, "%d:%02d", mins, rem);
    }
}

static void WriteTimelineBoundsCVars(const float b[5])
{
    SetCVarFloat("wm_weather_dyn_b0", b[0]);
    SetCVarFloat("wm_weather_dyn_b1", b[1]);
    SetCVarFloat("wm_weather_dyn_b2", b[2]);
    SetCVarFloat("wm_weather_dyn_b3", b[3]);
    SetCVarFloat("wm_weather_dyn_b4", b[4]);
}

static void DrawSubtab_WeatherAndFog(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    int weatherMode = GetCVarInt("wm_weather_mode", 0);
    if (weatherMode < 0) weatherMode = 0;
    if (weatherMode > 4) weatherMode = 4;

    bool bDyn = GetCVarBool("wm_weather_dynamic", false);
    float dynSpeed = GetCVarFloat("wm_weather_dyn_speed", 1.0f);
    if (dynSpeed < 0.1f) dynSpeed = 0.1f;
    if (dynSpeed > 10.0f) dynSpeed = 10.0f;

    if (Tac_BeginModuleCard("WeatherModeCard", Loc("Режим погоды и пресеты (в 1 клик)", "Weather Mode & 1-Click Presets"), 0.0f, 0.0f))
    {
        const char* modeNames[5] = {
            Loc("Выкл", "Off"),
            Loc("Лёгкий дождь", "Light Rain"),
            Loc("Ливень + Гроза", "Heavy Storm"),
            Loc("Снегопад", "Snowfall"),
            Loc("Метель", "Blizzard")
        };

        int segMode = bDyn ? -1 : weatherMode;
        if (Tac_Segmented("##WeatherModeSeg", &segMode, modeNames, 5, 28.0f))
        {
            weatherMode = segMode;
            SetCVarBool("wm_weather_dynamic", false);
            bDyn = false;
            SetCVarInt("wm_weather_mode", weatherMode);
            if (weatherMode == 1)
            {
                SetCVarFloat("wm_weather_intensity", 0.70f);
                SetCVarFloat("wm_weather_wind", 0.35f);
                SetCVarFloat("wm_weather_size", 0.90f);
                SetCVarBool("wm_weather_lens_drops", true);
                SetCVarFloat("wm_weather_lens_strength", 0.55f);
                SetCVarBool("wm_weather_lightning", false);
            }
            else if (weatherMode == 2)
            {
                SetCVarFloat("wm_weather_intensity", 1.45f);
                SetCVarFloat("wm_weather_wind", 1.25f);
                SetCVarFloat("wm_weather_size", 1.15f);
                SetCVarBool("wm_weather_lens_drops", true);
                SetCVarFloat("wm_weather_lens_strength", 0.95f);
                SetCVarBool("wm_weather_lightning", true);
                SetCVarFloat("wm_weather_lightning_freq", 1.25f);
            }
            else if (weatherMode == 3)
            {
                SetCVarFloat("wm_weather_intensity", 0.95f);
                SetCVarFloat("wm_weather_wind", 0.45f);
                SetCVarFloat("wm_weather_size", 1.05f);
                SetCVarBool("wm_weather_snow_cover", true);
                SetCVarFloat("wm_weather_snow_amount", 0.70f);
            }
            else if (weatherMode == 4)
            {
                SetCVarFloat("wm_weather_intensity", 1.65f);
                SetCVarFloat("wm_weather_wind", 1.65f);
                SetCVarFloat("wm_weather_size", 1.15f);
                SetCVarBool("wm_weather_snow_cover", true);
                SetCVarFloat("wm_weather_snow_amount", 0.92f);
            }
            MasterMenu_MarkDirty(true);
        }
        ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
    }
    Tac_EndModuleCard();

    ImGui::Spacing();

    if (Tac_BeginModuleCard("WeatherDynamicCard", Loc("Динамическая смена погоды", "Dynamic Weather Cycle"), 0.0f, 0.0f))
    {
        float dynAvailW = ImGui::GetContentRegionAvail().x;
        float dynGap = 16.0f * scale;
        float dynColW = floorf((dynAvailW - dynGap) * 0.5f);
        ImVec2 dynStart = ImGui::GetCursorScreenPos();

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::BeginChild("##WeatherDynL", ImVec2(dynColW, 0.0f), ImGuiChildFlags_AutoResizeY,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
            if (Tac_Toggle(Loc("Динамическая смена погоды", "Dynamic Weather Cycle"), &bDyn))
            {
                SetCVarBool("wm_weather_dynamic", bDyn);
                if (bDyn)
                {
                    if (!GetCVarBool("wm_enable", true))
                        SetCVarBool("wm_enable", true);
                    if (!GetCVarBool("wm_proc_sky", true))
                        SetCVarBool("wm_proc_sky", true);
                    if (weatherMode >= 3)
                    {
                        weatherMode = 0;
                        SetCVarInt("wm_weather_mode", 0);
                    }
                }
                MasterMenu_MarkDirty(true);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Плавно сменяет утро, пик дня (лужи высыхают), низкое солнце, облачность, дождь, грозу и прояснение.\nДнём без цветовых фильтров — только солнце, лучи, облака и лёгкая динамическая дымка. Без ночи и снега.\nВаши сохранённые настройки солнца/лучей/луж не меняются при выключении.",
                    "Smoothly cycles morning, peak day (puddles dry out), low sun, clouds, rain, storm, and wet sunbreak.\nNo color-tint filters in daytime — only sun, god rays, clouds, and subtle dynamic haze. No night or snow.\nYour saved sun/rays/puddle settings stay untouched when turned off."));

            float cycleSec = 180.0f / ImMax(dynSpeed, 0.1f);
            char cycleBuf[96];
            if (cycleSec >= 60.0f)
            {
                int mins = (int)(cycleSec / 60.0f);
                int secs = (int)(cycleSec + 0.5f) - mins * 60;
                if (secs >= 60) { mins++; secs -= 60; }
                snprintf(cycleBuf, sizeof(cycleBuf), Loc("Полный цикл: %d мин %02d сек  •  Без снега", "Full cycle: %d min %02d s  •  No snow"), mins, secs);
            }
            else
            {
                snprintf(cycleBuf, sizeof(cycleBuf), Loc("Полный цикл: %.0f сек  •  Без снега", "Full cycle: %.0f s  •  No snow"), cycleSec);
            }
            ImGui::TextColored(p.Muted, "%s", cycleBuf);
        }
        ImGui::EndChild();
        float dynLMaxY = ImGui::GetItemRectMax().y;

        ImGui::SetCursorScreenPos(ImVec2(dynStart.x + dynColW + dynGap, dynStart.y));
        ImGui::BeginChild("##WeatherDynR", ImVec2(dynColW, 0.0f), ImGuiChildFlags_AutoResizeY,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
            if (Tac_SliderFloat(Loc("Скорость смены погоды", "Weather Cycle Speed"), &dynSpeed, 0.1f, 10.0f, "%.1fx", 0.1f))
            {
                SetCVarFloat("wm_weather_dyn_speed", dynSpeed);
                MasterMenu_MarkDirty(false);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "0.1x (~30 мин) • 1.0x (~3 мин) • 5.0x (~36 сек) • 10.0x (~18 сек)",
                    "0.1x (~30 min) • 1.0x (~3 min) • 5.0x (~36 s) • 10.0x (~18 s)"));
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        float dynRMaxY = ImGui::GetItemRectMax().y;

        ImGui::SetCursorScreenPos(ImVec2(dynStart.x, ImMax(dynLMaxY, dynRMaxY)));

        if (bDyn)
        {
            DrawCardDivider(scale);

            static const char* kBoundNames[5] = {
                "wm_weather_dyn_b0", "wm_weather_dyn_b1", "wm_weather_dyn_b2",
                "wm_weather_dyn_b3", "wm_weather_dyn_b4"
            };
            float rawB[5];
            for (int i = 0; i < 5; ++i)
                rawB[i] = GetCVarFloat(kBoundNames[i], kDynDefaultB[i]);
            float b[5];
            if (s_iDynDragHandle >= 0)
                memcpy(b, s_flDynDragCurB, sizeof(b));
            else
                SanitizeTimelineBounds(rawB, b);

            float edges[7] = { 0.0f, b[0], b[1], b[2], b[3], b[4], 1.0f };
            bool boundsModified = false;
            for (int i = 0; i < 5; ++i)
            {
                if (fabsf(b[i] - kDynDefaultB[i]) > 0.002f)
                {
                    boundsModified = true;
                    break;
                }
            }

            float cycleSec = 180.0f / ImMax(dynSpeed, 0.1f);
            float phase = GetCVarFloat("wm_weather_dyn_phase", 0.0f);
            phase = phase - floorf(phase);
            if (phase < 0.0f) phase += 1.0f;
            float dynElev = GetCVarFloat("wm_weather_dyn_elev", 32.0f);
            float dynRain = GetCVarFloat("wm_weather_dyn_rain", 0.0f);
            float dynWet  = GetCVarFloat("wm_weather_dyn_wet", 0.0f);

            int activeStage = 0;
            if (phase < b[0])      activeStage = 0;
            else if (phase < b[1]) activeStage = 1;
            else if (phase < b[2]) activeStage = 2;
            else if (phase < b[3]) activeStage = 3;
            else if (phase < b[4]) activeStage = 4;
            else                   activeStage = 5;

            const char* stageName = Loc("Утро", "Morning");
            if (activeStage == 0)
            {
                float subT = (b[0] > 1e-4f) ? (phase / b[0]) : 0.0f;
                stageName = (subT < 0.36f) ? Loc("Утро (лужи сохнут)", "Morning (drying)") : Loc("Пик дня", "Peak Day");
            }
            else if (activeStage == 1) stageName = Loc("Низкое солнце", "Low Sun");
            else if (activeStage == 2) stageName = Loc("Набегают тучи", "Clouds Gathering");
            else if (activeStage == 3) stageName = Loc("Лёгкий дождь", "Light Rain");
            else if (activeStage == 4)
            {
                float spanS = b[4] - b[3];
                float subT = (spanS > 1e-4f) ? ((phase - b[3]) / spanS) : 0.0f;
                stageName = (subT < 0.55f) ? Loc("Ливень и гроза", "Heavy Storm") : Loc("Гроза уходит", "Storm Easing");
            }
            else stageName = Loc("Прояснение (лужи)", "Sunbreak (wet)");

            float infoW = ImGui::GetContentRegionAvail().x;
            float nextBtnW = 104.0f * scale;
            float resetBtnW = 68.0f * scale;
            float btnGap = 6.0f * scale;
            float rightControlsW = nextBtnW + (boundsModified ? (resetBtnW + btnGap) : 0.0f);
            float infoH = 24.0f * scale;
            ImVec2 infoPos = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImFont* boldFont = MasterTheme_GetFontBold();
            ImFont* regFont = MasterTheme_GetFontRegular();
            if (!boldFont) boldFont = ImGui::GetFont();
            if (!regFont) regFont = ImGui::GetFont();

            float dotR = 4.0f * scale;
            dl->AddCircleFilled(ImVec2(infoPos.x + dotR + 2.0f * scale, infoPos.y + infoH * 0.5f), dotR, ImGui::GetColorU32(p.Accent));

            char statusBuf[128];
            int rainPct = (int)(ImClamp(dynRain, 0.0f, 1.0f) * 100.0f + 0.5f);
            int wetPct  = (int)(ImClamp(dynWet, 0.0f, 1.0f) * 100.0f + 0.5f);
            if (rainPct >= 2)
                snprintf(statusBuf, sizeof(statusBuf), Loc("%s   •   Солнце %.0f°   •   Дождь %d%%", "%s   •   Sun %.0f°   •   Rain %d%%"), stageName, dynElev, rainPct);
            else if (wetPct >= 5)
                snprintf(statusBuf, sizeof(statusBuf), Loc("%s   •   Солнце %.0f°   •   Влага %d%%", "%s   •   Sun %.0f°   •   Wetness %d%%"), stageName, dynElev, wetPct);
            else
                snprintf(statusBuf, sizeof(statusBuf), Loc("%s   •   Солнце %.0f°   •   Сухо", "%s   •   Sun %.0f°   •   Dry"), stageName, dynElev);

            Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize,
                                  ImVec2(infoPos.x + dotR * 2.0f + 8.0f * scale, infoPos.y + (infoH - boldFont->FontSize) * 0.5f),
                                  ImMax(10.0f, infoW - rightControlsW - 20.0f * scale),
                                  ImGui::GetColorU32(p.Ink), statusBuf);

            float nextX = infoPos.x + infoW - nextBtnW;
            if (boundsModified)
            {
                ImGui::SetCursorScreenPos(ImVec2(nextX - btnGap - resetBtnW, infoPos.y));
                if (Tac_Button(Loc("Сброс", "Reset"), ImVec2(resetBtnW, infoH), TAC_BTN_DARK))
                {
                    s_iDynDragHandle = -1;
                    s_bDynScrubbing = false;
                    WriteTimelineBoundsCVars(kDynDefaultB);
                    MasterMenu_MarkDirty(true);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Loc("Вернуть стандартные длительности фаз", "Restore default phase durations"));
            }
            ImGui::SetCursorScreenPos(ImVec2(nextX, infoPos.y));
            if (Tac_Button(Loc("След. фаза", "Next Phase"), ImVec2(nextBtnW, infoH), TAC_BTN_SECONDARY))
                ExecCmd("wm_weather_dyn_next");

            const char* stageLabels[6] = {
                Loc("Пик дня", "Day"),
                Loc("Закат", "Sunset"),
                Loc("Тучи", "Clouds"),
                Loc("Дождь", "Rain"),
                Loc("Гроза", "Storm"),
                Loc("Проясн.", "Break")
            };

            // Interactive hit area: top rain-window bracket strip + taller phase bar
            ImVec2 hitOrigin = ImVec2(infoPos.x, infoPos.y + infoH + 6.0f * scale);
            float bracketH = 19.0f * scale;
            float barH = 26.0f * scale;
            float totalHitH = bracketH + barH;
            ImVec2 barPos = ImVec2(hitOrigin.x, hitOrigin.y + bracketH);

            ImGui::SetCursorScreenPos(hitOrigin);
            ImGui::InvisibleButton("##DynWeatherTimeline", ImVec2(infoW, totalHitH));
            bool isHovered = ImGui::IsItemHovered();
            bool isActive = ImGui::IsItemActive();
            ImVec2 mouse = ImGui::GetIO().MousePos;

            // Find hovered divider handle (handles 2 & 4 also extend into the rain bracket above)
            int hoveredHandle = -1;
            float handleHitRad = 7.0f * scale;
            if (isHovered && s_iDynDragHandle < 0 && !s_bDynScrubbing)
            {
                bool inBarY = (mouse.y >= barPos.y - 3.0f * scale && mouse.y <= barPos.y + barH + 3.0f * scale);
                bool inBracketY = (mouse.y >= hitOrigin.y && mouse.y < barPos.y);
                float bestDist = handleHitRad + 1.0f;
                for (int i = 0; i < 5; ++i)
                {
                    if (!inBarY && !(inBracketY && (i == 2 || i == 4)))
                        continue;
                    float hx = barPos.x + infoW * b[i];
                    float d = fabsf(mouse.x - hx);
                    if (d <= handleHitRad && d < bestDist)
                    {
                        bestDist = d;
                        hoveredHandle = i;
                    }
                }
            }

            if (ImGui::IsItemActivated())
            {
                if (hoveredHandle >= 0)
                {
                    s_iDynDragHandle = hoveredHandle;
                    memcpy(s_flDynDragStartB, b, sizeof(b));
                    memcpy(s_flDynDragCurB, b, sizeof(b));
                }
                else if (mouse.y >= barPos.y - 2.0f * scale)
                {
                    s_bDynScrubbing = true;
                    float seekP = ImClamp((mouse.x - barPos.x) / ImMax(infoW, 1.0f), 0.0f, 0.999f);
                    char seekCmd[64];
                    snprintf(seekCmd, sizeof(seekCmd), "wm_weather_dyn_seek %.4f", seekP);
                    ExecCmd(seekCmd);
                    phase = seekP;
                    s_dwDynLastSeekMs = GetTickCount();
                }
            }

            if (s_iDynDragHandle >= 0)
            {
                if (isActive && ImGui::IsMouseDown(0))
                {
                    float targetX = (mouse.x - barPos.x) / ImMax(infoW, 1.0f);
                    ApplyTimelineHandleDrag(s_iDynDragHandle, targetX, s_flDynDragStartB, s_flDynDragCurB);
                    memcpy(b, s_flDynDragCurB, sizeof(b));
                    WriteTimelineBoundsCVars(b);
                    MasterMenu_MarkDirty(false);
                }
                else
                {
                    WriteTimelineBoundsCVars(s_flDynDragCurB);
                    MasterMenu_MarkDirty(true);
                    s_iDynDragHandle = -1;
                }
            }
            else if (s_bDynScrubbing)
            {
                float seekP = ImClamp((mouse.x - barPos.x) / ImMax(infoW, 1.0f), 0.0f, 0.999f);
                DWORD nowMs = GetTickCount();
                if (isActive && ImGui::IsMouseDown(0))
                {
                    if ((nowMs - s_dwDynLastSeekMs) >= 45)
                    {
                        char seekCmd[64];
                        snprintf(seekCmd, sizeof(seekCmd), "wm_weather_dyn_seek %.4f", seekP);
                        ExecCmd(seekCmd);
                        s_dwDynLastSeekMs = nowMs;
                    }
                    phase = seekP;
                }
                else
                {
                    char seekCmd[64];
                    snprintf(seekCmd, sizeof(seekCmd), "wm_weather_dyn_seek %.4f", seekP);
                    ExecCmd(seekCmd);
                    phase = seekP;
                    s_bDynScrubbing = false;
                }
            }

            // Recompute edges/activeStage after any live drag update
            edges[0] = 0.0f; edges[6] = 1.0f;
            for (int i = 0; i < 5; ++i) edges[i + 1] = b[i];
            if (phase < b[0])      activeStage = 0;
            else if (phase < b[1]) activeStage = 1;
            else if (phase < b[2]) activeStage = 2;
            else if (phase < b[3]) activeStage = 3;
            else if (phase < b[4]) activeStage = 4;
            else                   activeStage = 5;

            if (s_iDynDragHandle >= 0 || hoveredHandle >= 0)
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            else if (isHovered && mouse.y >= barPos.y)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

            bool bDark = MasterTheme_IsDark();
            static const int kSegRGB[6][3] = {
                { 232, 186,  84 }, // Day (warm sun)
                { 230, 122,  80 }, // Sunset (soft peach)
                { 118, 136, 164 }, // Clouds (cool slate)
                {  62, 148, 232 }, // Rain (sky blue)
                {  86,  98, 218 }, // Storm (deep indigo)
                {  74, 184, 176 }  // Break (wet teal)
            };

            // 1) Rain + Storm Window Bracket directly above the timeline
            float rainX0 = barPos.x + infoW * b[2];
            float rainX1 = barPos.x + infoW * b[4];
            float rainFrac = ImMax(0.0f, b[4] - b[2]);
            int rainTotalPct = (int)(rainFrac * 100.0f + 0.5f);
            char rainDurStr[32];
            FormatCompactDuration(rainFrac * cycleSec, rainDurStr, sizeof(rainDurStr));
            char rainBadge[64];
            snprintf(rainBadge, sizeof(rainBadge), Loc("Дождь + гроза: %d%% (%s)", "Rain + Storm: %d%% (%s)"), rainTotalPct, rainDurStr);

            bool rainHandleHot = (hoveredHandle == 2 || hoveredHandle == 4 || s_iDynDragHandle == 2 || s_iDynDragHandle == 4);
            ImU32 rainLineCol = rainHandleHot ? ImGui::GetColorU32(p.Accent)
                              : (bDark ? IM_COL32(104, 174, 248, 225) : IM_COL32(36, 110, 198, 225));
            ImU32 rainFillCol = bDark ? IM_COL32(72, 132, 224, 52) : IM_COL32(68, 136, 220, 44);

            float brkTop = hitOrigin.y + 8.0f * scale;
            dl->AddRectFilled(ImVec2(rainX0, brkTop), ImVec2(rainX1, barPos.y), rainFillCol);
            dl->AddLine(ImVec2(rainX0, brkTop), ImVec2(rainX1, brkTop), rainLineCol, 1.5f * scale);
            dl->AddLine(ImVec2(rainX0, brkTop), ImVec2(rainX0, barPos.y), rainLineCol, rainHandleHot ? 2.5f * scale : 2.0f * scale);
            dl->AddLine(ImVec2(rainX1, brkTop), ImVec2(rainX1, barPos.y), rainLineCol, rainHandleHot ? 2.5f * scale : 2.0f * scale);

            // Small crisp label above/centered on the rain bracket (auto-shortens when narrow)
            float badgeFs = ImMin(regFont->FontSize, 11.0f * scale);
            ImVec2 badgeSize = regFont->CalcTextSizeA(badgeFs, FLT_MAX, 0.0f, rainBadge);
            const char* showBadge = rainBadge;
            if (badgeSize.x + 8.0f * scale > (rainX1 - rainX0))
            {
                snprintf(rainBadge, sizeof(rainBadge), "%d%% (%s)", rainTotalPct, rainDurStr);
                badgeSize = regFont->CalcTextSizeA(badgeFs, FLT_MAX, 0.0f, rainBadge);
            }
            if (badgeSize.x + 8.0f * scale > (rainX1 - rainX0))
            {
                snprintf(rainBadge, sizeof(rainBadge), "%d%%", rainTotalPct);
                badgeSize = regFont->CalcTextSizeA(badgeFs, FLT_MAX, 0.0f, rainBadge);
            }
            float bx = ImClamp((rainX0 + rainX1 - badgeSize.x) * 0.5f, barPos.x + 2.0f * scale, barPos.x + infoW - badgeSize.x - 2.0f * scale);
            float by = hitOrigin.y;
            float pillPad = 4.0f * scale;
            ImU32 pillBg = ImGui::GetColorU32(p.Panel);
            dl->AddRectFilled(ImVec2(bx - pillPad, by), ImVec2(bx + badgeSize.x + pillPad, by + badgeFs + 2.0f * scale), pillBg, 2.0f * scale);
            dl->AddText(regFont, badgeFs, ImVec2(bx, by + 0.5f * scale), rainLineCol, showBadge);

            // 2) Main 6-segment color-coded timeline bar
            dl->AddRectFilled(barPos, ImVec2(barPos.x + infoW, barPos.y + barH), ImGui::GetColorU32(p.Well));

            float segLabelFs = ImMin(boldFont->FontSize, 11.5f * scale);
            for (int i = 0; i < 6; ++i)
            {
                float sx0 = barPos.x + infoW * edges[i];
                float sx1 = barPos.x + infoW * edges[i + 1];
                float segW = sx1 - sx0;
                bool isCur = (activeStage == i);
                bool isRainSeg = (i == 3 || i == 4);

                int alpha;
                if (bDark)
                    alpha = isCur ? 195 : (isRainSeg ? 128 : 96);
                else
                    alpha = isCur ? 185 : (isRainSeg ? 124 : 92);

                ImU32 segCol = IM_COL32(kSegRGB[i][0], kSegRGB[i][1], kSegRGB[i][2], alpha);
                dl->AddRectFilled(ImVec2(sx0, barPos.y), ImVec2(sx1, barPos.y + barH), segCol);

                if (isCur)
                {
                    dl->AddRectFilled(ImVec2(sx0, barPos.y), ImVec2(sx1, barPos.y + 2.0f * scale), ImGui::GetColorU32(p.Accent));
                }

                // Inside-bar label: Name + % -> Name -> % (never clips/overlaps)
                int segPct = (int)((edges[i + 1] - edges[i]) * 100.0f + 0.5f);
                char fullLbl[48];
                snprintf(fullLbl, sizeof(fullLbl), "%s %d%%", stageLabels[i], segPct);
                char pctLbl[16];
                snprintf(pctLbl, sizeof(pctLbl), "%d%%", segPct);

                ImFont* fUse = isCur ? boldFont : regFont;
                float drawFs = ImMin(fUse->FontSize, segLabelFs);
                const char* pickText = NULL;
                ImVec2 ts = fUse->CalcTextSizeA(drawFs, FLT_MAX, 0.0f, fullLbl);
                if (ts.x + 10.0f * scale <= segW)
                    pickText = fullLbl;
                else
                {
                    ts = fUse->CalcTextSizeA(drawFs, FLT_MAX, 0.0f, stageLabels[i]);
                    if (ts.x + 8.0f * scale <= segW)
                        pickText = stageLabels[i];
                    else
                    {
                        ts = fUse->CalcTextSizeA(drawFs, FLT_MAX, 0.0f, pctLbl);
                        if (ts.x + 6.0f * scale <= segW)
                            pickText = pctLbl;
                    }
                }
                if (pickText)
                {
                    float lx = sx0 + (segW - ts.x) * 0.5f;
                    float ly = barPos.y + (barH - drawFs) * 0.5f;
                    ImU32 txtCol = isCur
                        ? (bDark ? IM_COL32(255, 255, 255, 255) : IM_COL32(18, 22, 28, 255))
                        : (bDark ? IM_COL32(236, 240, 246, 230) : IM_COL32(28, 32, 38, 220));
                    if (bDark)
                        dl->AddText(fUse, drawFs, ImVec2(lx + 1.0f, ly + 1.0f), IM_COL32(0, 0, 0, 140), pickText);
                    dl->AddText(fUse, drawFs, ImVec2(lx, ly), txtCol, pickText);
                }
            }

            // Elapsed bottom accent stripe up to playhead
            float headX = barPos.x + infoW * ImClamp(phase, 0.0f, 1.0f);
            dl->AddRectFilled(ImVec2(barPos.x, barPos.y + barH - 2.5f * scale),
                              ImVec2(headX, barPos.y + barH),
                              ImGui::GetColorU32(p.Accent));
            dl->AddRect(barPos, ImVec2(barPos.x + infoW, barPos.y + barH), ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);

            // 3) 5 Draggable divider handles (b2 & b4 emphasized as rain start / storm end)
            for (int i = 0; i < 5; ++i)
            {
                float hx = barPos.x + infoW * b[i];
                bool isHot = (hoveredHandle == i || s_iDynDragHandle == i);
                bool isRainEdge = (i == 2 || i == 4);
                float halfW = isHot ? 2.5f * scale : (isRainEdge ? 2.0f * scale : 1.0f * scale);
                ImU32 hCol = isHot ? ImGui::GetColorU32(p.Accent)
                           : (isRainEdge ? rainLineCol : ImGui::GetColorU32(p.BorderInk));

                dl->AddRectFilled(ImVec2(hx - halfW, barPos.y - (isHot || isRainEdge ? 2.0f * scale : 0.0f)),
                                  ImVec2(hx + halfW, barPos.y + barH + (isHot || isRainEdge ? 2.0f * scale : 0.0f)),
                                  hCol, 1.0f * scale);
                if (isHot || isRainEdge)
                {
                    float gripY0 = barPos.y + barH * 0.30f;
                    float gripY1 = barPos.y + barH * 0.70f;
                    dl->AddLine(ImVec2(hx, gripY0), ImVec2(hx, gripY1), ImGui::GetColorU32(p.Panel), 1.0f);
                }
            }

            // 4) Live playhead needle + crisp triangle cap
            dl->AddRectFilled(ImVec2(headX - 1.0f * scale, barPos.y - 2.0f * scale),
                              ImVec2(headX + 1.0f * scale, barPos.y + barH + 2.0f * scale),
                              ImGui::GetColorU32(p.Ink));
            dl->AddTriangleFilled(
                ImVec2(headX - 4.0f * scale, barPos.y + barH + 5.0f * scale),
                ImVec2(headX + 4.0f * scale, barPos.y + barH + 5.0f * scale),
                ImVec2(headX, barPos.y + barH + 0.5f * scale),
                ImGui::GetColorU32(p.Accent));

            // 5) Per-phase duration labels under the bar (updates live with speed AND dragging!)
            ImVec2 durRow = ImVec2(barPos.x, barPos.y + barH + 6.0f * scale);
            float durFs = ImMin(regFont->FontSize, 10.5f * scale);
            ImGui::SetCursorScreenPos(durRow);
            ImGui::Dummy(ImVec2(infoW, durFs + 2.0f * scale));
            for (int i = 0; i < 6; ++i)
            {
                float sx0 = barPos.x + infoW * edges[i];
                float sx1 = barPos.x + infoW * edges[i + 1];
                float segW = sx1 - sx0;
                if (segW < 30.0f * scale)
                    continue;
                char dStr[24];
                FormatCompactDuration((edges[i + 1] - edges[i]) * cycleSec, dStr, sizeof(dStr));
                ImVec2 ts = regFont->CalcTextSizeA(durFs, FLT_MAX, 0.0f, dStr);
                ImU32 col = ImGui::GetColorU32((activeStage == i) ? p.Ink : p.Muted);
                dl->AddText(regFont, durFs, ImVec2(sx0 + (segW - ts.x) * 0.5f, durRow.y), col, dStr);
            }

            // Helpful subtle one-line hint
            ImGui::TextColored(p.Muted, "%s", Loc(
                "Тяните границы фаз — соседние автоматически сжимаются  •  Клик по шкале — перемотка",
                "Drag phase borders — neighbors auto-compress  •  Click bar — seek phase"));

            // Live tooltip for dragging / hovering handles or segments
            if (s_iDynDragHandle >= 0 || hoveredHandle >= 0)
            {
                int hi = (s_iDynDragHandle >= 0) ? s_iDynDragHandle : hoveredHandle;
                float lFrac = edges[hi + 1] - edges[hi];
                float rFrac = edges[hi + 2] - edges[hi + 1];
                char lDur[24], rDur[24], totDur[24];
                FormatCompactDuration(lFrac * cycleSec, lDur, sizeof(lDur));
                FormatCompactDuration(rFrac * cycleSec, rDur, sizeof(rDur));
                FormatCompactDuration((b[4] - b[2]) * cycleSec, totDur, sizeof(totDur));
                if (hi >= 2 && hi <= 4)
                {
                    ImGui::SetTooltip("%s: %d%% (%s)  |  %s: %d%% (%s)\n%s: %d%% (%s)",
                        stageLabels[hi], (int)(lFrac * 100.0f + 0.5f), lDur,
                        stageLabels[hi + 1], (int)(rFrac * 100.0f + 0.5f), rDur,
                        Loc("Дождь + гроза", "Rain + Storm"), (int)((b[4] - b[2]) * 100.0f + 0.5f), totDur);
                }
                else
                {
                    ImGui::SetTooltip("%s: %d%% (%s)  |  %s: %d%% (%s)",
                        stageLabels[hi], (int)(lFrac * 100.0f + 0.5f), lDur,
                        stageLabels[hi + 1], (int)(rFrac * 100.0f + 0.5f), rDur);
                }
            }
            else if (isHovered && !s_bDynScrubbing && mouse.y >= barPos.y)
            {
                float hp = ImClamp((mouse.x - barPos.x) / ImMax(infoW, 1.0f), 0.0f, 1.0f);
                int hSeg = 5;
                for (int i = 0; i < 6; ++i)
                {
                    if (hp <= edges[i + 1]) { hSeg = i; break; }
                }
                float hFrac = edges[hSeg + 1] - edges[hSeg];
                char hDur[24];
                FormatCompactDuration(hFrac * cycleSec, hDur, sizeof(hDur));
                ImGui::SetTooltip("%s: %d%% (%s)\n%s",
                    stageLabels[hSeg], (int)(hFrac * 100.0f + 0.5f), hDur,
                    Loc("Клик — перейти в эту фазу", "Click to jump to this phase"));
            }
        }
        ImGui::Dummy(ImVec2(1.0f, 1.0f * scale));
    }
    Tac_EndModuleCard();

    ImGui::Spacing();

    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WeatherPrecipCard", Loc("Осадки, эффекты и снег", "Precipitation, Effects & Snow"), colW, 0.0f))
        {
            float wIntens = GetCVarFloat("wm_weather_intensity", 1.0f);
            if (Tac_SliderFloat(Loc("Интенсивность осадков", "Precipitation Intensity"), &wIntens, 0.1f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_weather_intensity", wIntens);

            float wWind = GetCVarFloat("wm_weather_wind", 0.65f);
            if (Tac_SliderFloat(Loc("Сила ветра", "Wind Strength"), &wWind, 0.0f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_weather_wind", wWind);

            float wWindDir = GetCVarFloat("wm_weather_wind_dir", 35.0f);
            if (Tac_SliderFloat(Loc("Направление ветра", "Wind Direction"), &wWindDir, 0.0f, 360.0f, "%.0f deg"))
                SetCVarFloat("wm_weather_wind_dir", wWindDir);

            float wSize = GetCVarFloat("wm_weather_size", 1.0f);
            if (Tac_SliderFloat(Loc("Размер капель / снежинок", "Drop / Flake Scale"), &wSize, 0.5f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_weather_size", wSize);

            float wAtm = GetCVarFloat("wm_weather_atmosphere", 1.0f);
            if (Tac_SliderFloat(Loc("Атмосферность и затемнение", "Storm / Winter Atmosphere"), &wAtm, 0.0f, 1.5f, "%.2fx"))
                SetCVarFloat("wm_weather_atmosphere", wAtm);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Грозовое затемнение, влажный блеск стен, зимний холод и погодная дымка.",
                    "Controls overcast storm darkness, wet sheen, winter mood, and weather haze."));

            bool bRoofClip = GetCVarBool("wm_weather_roof_clip", true);
            if (Tac_Toggle(Loc("Проверка крыш (сухо в помещениях)", "Roof Height Map (Dry Indoors)"), &bRoofClip))
                SetCVarBool("wm_weather_roof_clip", bRoofClip);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Отсекает дождь, снег и снежный покров под крышами и в тоннелях.",
                    "Clips rain, snow, and snow accumulation under roofs and inside tunnels."));

            DrawCardDivider(scale);

            bool bLens = GetCVarBool("wm_weather_lens_drops", true);
            if (Tac_Toggle(Loc("Капли по краям экрана", "Screen-Edge Lens Drops"), &bLens))
                SetCVarBool("wm_weather_lens_drops", bLens);

            float lensStr = GetCVarFloat("wm_weather_lens_strength", 0.75f);
            if (Tac_SliderFloat(Loc("Сила капель на экране", "Lens Drops Strength"), &lensStr, 0.1f, 1.5f, "%.2fx"))
                SetCVarFloat("wm_weather_lens_strength", lensStr);

            bool bLight = GetCVarBool("wm_weather_lightning", true);
            if (Tac_Toggle(Loc("Молнии и раскаты грома", "Lightning & Thunder"), &bLight))
                SetCVarBool("wm_weather_lightning", bLight);

            float lFreq = GetCVarFloat("wm_weather_lightning_freq", 1.0f);
            if (Tac_SliderFloat(Loc("Частота молний", "Lightning Frequency"), &lFreq, 0.2f, 2.5f, "%.2fx"))
                SetCVarFloat("wm_weather_lightning_freq", lFreq);

            DrawCardDivider(scale);

            bool bSnowCov = GetCVarBool("wm_weather_snow_cover", true);
            if (Tac_Toggle(Loc("Снежный покров на любой карте", "Dynamic Snow Cover"), &bSnowCov))
                SetCVarBool("wm_weather_snow_cover", bSnowCov);

            float snowAmt = GetCVarFloat("wm_weather_snow_amount", 0.75f);
            if (Tac_SliderFloat(Loc("Плотность снега на карте", "Snow Cover Density"), &snowAmt, 0.1f, 1.0f, "%.2f"))
                SetCVarFloat("wm_weather_snow_amount", snowAmt);
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("WeatherAudioCard", Loc("Атмосферный звук (Ambient Audio)", "Ambient Weather Audio"), colW, 0.0f))
        {
            bool bSound = GetCVarBool("wm_weather_sound", true);
            if (Tac_Toggle(Loc("Эмбиент-звук погоды", "Enable Weather Ambient Sound"), &bSound))
                SetCVarBool("wm_weather_sound", bSound);

            float wVol = GetCVarFloat("wm_weather_sound_vol", 0.35f) * 100.0f;
            if (Tac_SliderFloat(Loc("Громкость погоды", "Weather Volume"), &wVol, 0.0f, 100.0f, "%.0f%%"))
                SetCVarFloat("wm_weather_sound_vol", wVol * 0.01f);

            bool bMuffle = GetCVarBool("wm_weather_sound_muffle", true);
            if (Tac_Toggle(Loc("Приглушение звука под крышей", "Muffle Sound Indoors"), &bMuffle))
                SetCVarBool("wm_weather_sound_muffle", bMuffle);

            DrawCardDivider(scale);

            if (Tac_Button(Loc("Сбросить настройки погоды", "Reset Weather Defaults"), ImVec2(-1, 26.0f * scale), TAC_BTN_DARK))
            {
                SetCVarInt("wm_weather_mode", 0);
                SetCVarFloat("wm_weather_intensity", 1.0f);
                SetCVarFloat("wm_weather_wind", 0.65f);
                SetCVarFloat("wm_weather_wind_dir", 35.0f);
                SetCVarFloat("wm_weather_size", 1.0f);
                SetCVarBool("wm_weather_roof_clip", true);
                SetCVarBool("wm_weather_lens_drops", true);
                SetCVarFloat("wm_weather_lens_strength", 0.75f);
                SetCVarBool("wm_weather_lightning", true);
                SetCVarFloat("wm_weather_lightning_freq", 1.0f);
                SetCVarBool("wm_weather_snow_cover", true);
                SetCVarFloat("wm_weather_snow_amount", 0.75f);
                SetCVarFloat("wm_weather_atmosphere", 1.0f);
                SetCVarBool("wm_weather_sound", true);
                SetCVarFloat("wm_weather_sound_vol", 0.35f);
                SetCVarBool("wm_weather_sound_muffle", true);
                SetCVarBool("wm_weather_dynamic", false);
                SetCVarFloat("wm_weather_dyn_speed", 1.0f);
                WriteTimelineBoundsCVars(kDynDefaultB);
                s_iDynDragHandle = -1;
                s_bDynScrubbing = false;
            }
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WorldFogCard", Loc("Атмосферный 3D-туман (World Fog)", "Atmospheric 3D World Fog"), colW, 0.0f))
        {
            bool bFogEnable = GetCVarBool("wm_fog", false);
            if (Tac_Toggle(Loc("Включить 3D-туман мира", "Enable World Fog"), &bFogEnable))
                SetCVarBool("wm_fog", bFogEnable);

            const char* fogPresets[6] = {
                Loc("Утренняя дымка", "Morning Haze"),
                "Silent Hill",
                Loc("Киберпанк", "Cyberpunk"),
                Loc("Закатный персик", "Sunset Peach"),
                Loc("Глубокая ночь", "Deep Night"),
                Loc("Песчаная буря", "Sandstorm")
            };
            int curFogPreset = GetCVarInt("wm_fog_preset", 0);
            int fogGridIdx = (curFogPreset >= 1 && curFogPreset <= 6) ? (curFogPreset - 1) : -1;
            if (Tac_PresetGrid("##FogPresetsGrid", &fogGridIdx, fogPresets, 6, 3, 26.0f))
            {
                if (fogGridIdx >= 0 && fogGridIdx < 6)
                {
                    int pid = fogGridIdx + 1;
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "wm_fog_preset %d", pid);
                    ExecCmd(cmd);
                    SetCVarInt("wm_fog_preset", pid);
                    SetCVarBool("wm_fog", true);
                }
            }

            DrawCardDivider(scale);

            float density = GetCVarFloat("wm_fog_density", 0.60f);
            if (Tac_SliderFloat(Loc("Плотность / Густота", "Density / Thickness"), &density, 0.01f, 1.0f, "%.2f"))
            {
                SetCVarFloat("wm_fog_density", density);
                SetCVarInt("wm_fog_preset", 0);
            }

            float fogStart = GetCVarFloat("wm_fog_start", 256.0f);
            if (Tac_SliderFloat(Loc("Начало тумана (Start)", "Fog Start Distance"), &fogStart, 0.0f, 4000.0f, "%.0f u"))
            {
                float fogEnd = GetCVarFloat("wm_fog_end", 2500.0f);
                if (fogEnd < fogStart + 16.0f)
                    SetCVarFloat("wm_fog_end", fogStart + 16.0f);
                SetCVarFloat("wm_fog_start", fogStart);
                SetCVarInt("wm_fog_preset", 0);
            }

            float fogEnd = GetCVarFloat("wm_fog_end", 2500.0f);
            if (Tac_SliderFloat(Loc("Горизонт тумана (End)", "Fog End Horizon"), &fogEnd, 256.0f, 8000.0f, "%.0f u"))
            {
                float fogStartCur = GetCVarFloat("wm_fog_start", 256.0f);
                if (fogStartCur > fogEnd - 16.0f)
                    SetCVarFloat("wm_fog_start", fogEnd - 16.0f);
                SetCVarFloat("wm_fog_end", fogEnd);
                SetCVarInt("wm_fog_preset", 0);
            }

            const char* curves[3] = {
                Loc("Экспоненциальный (Exp2)", "Smooth Exponential (Exp2)"),
                Loc("Линейный спад (Linear)", "Linear Falloff (Linear)"),
                Loc("Экспоненциальная дымка (Exp)", "Exponential Haze (Exp)")
            };
            int curCurve = GetCVarInt("wm_fog_curve", 0);
            if (curCurve < 0) curCurve = 0;
            if (curCurve > 2) curCurve = 2;
            if (Tac_Combo(Loc("Кривая затухания", "Falloff Curve"), &curCurve, curves, 3))
            {
                SetCVarInt("wm_fog_curve", curCurve);
                SetCVarInt("wm_fog_preset", 0);
            }

            float fogCol[3] = {
                GetCVarFloat("wm_fog_color_r", 0.65f),
                GetCVarFloat("wm_fog_color_g", 0.72f),
                GetCVarFloat("wm_fog_color_b", 0.82f)
            };
            if (Tac_ColorPicker(Loc("Цвет тумана", "Fog Color"), fogCol, true))
            {
                SetCVarFloat("wm_fog_color_r", fogCol[0]);
                SetCVarFloat("wm_fog_color_g", fogCol[1]);
                SetCVarFloat("wm_fog_color_b", fogCol[2]);
                SetCVarInt("wm_fog_preset", 0);
            }

            DrawCardDivider(scale);

            bool bExclWorld = GetCVarBool("wm_fog_exclude_world", true);
            if (Tac_Toggle(Loc("Изолировать от освещения мира", "Isolate from World Lighting"), &bExclWorld))
            {
                SetCVarBool("wm_fog_exclude_world", bExclWorld);
                SetCVarInt("wm_fog_preset", 0);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Освещение мира (ночь, закат, асфальт) и цветокоррекция экрана не будут накладываться на туман и искажать его чистый цвет.",
                    "World lighting (night, sunset, asphalt) and screen grading will not tint or distort fog color."));

            bool bExclSky = GetCVarBool("wm_fog_exclude_sky", false);
            if (Tac_Toggle(Loc("Исключать небо из тумана", "Exclude Sky from Fog"), &bExclSky))
            {
                SetCVarBool("wm_fog_exclude_sky", bExclSky);
                SetCVarInt("wm_fog_preset", 0);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Когда включено: скайбокс остается контрастным и чистым.\nКогда выключено: скайбокс реалистично погружается в туманную дымку на горизонте.",
                    "When enabled: skybox stays sharp and clear.\nWhen disabled: skybox realistically blends into the distant fog horizon."));

            bool bHeight = GetCVarBool("wm_fog_height_enable", false);
            if (Tac_Toggle(Loc("Приземный туман (Высотный Z)", "Ground Fog (Z-Height Falloff)"), &bHeight))
            {
                SetCVarBool("wm_fog_height_enable", bHeight);
                SetCVarInt("wm_fog_preset", 0);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Loc(
                    "Ограничивает высоту тумана по вертикальной оси Z, создавая стелющуюся дымку в низинах карты.",
                    "Restricts fog height along the vertical Z axis, creating a rolling ground mist in map lowlands."));

            if (bHeight)
            {
                float hStart = GetCVarFloat("wm_fog_height_start", -200.0f);
                if (Tac_SliderFloat(Loc("Базовая высота Z (Пол)", "Base Z Height (Floor)"), &hStart, -2000.0f, 2000.0f, "%.0f u"))
                {
                    float hEnd = GetCVarFloat("wm_fog_height_end", 400.0f);
                    if (hEnd < hStart + 16.0f)
                        SetCVarFloat("wm_fog_height_end", hStart + 16.0f);
                    SetCVarFloat("wm_fog_height_start", hStart);
                }

                float hEnd = GetCVarFloat("wm_fog_height_end", 400.0f);
                if (Tac_SliderFloat(Loc("Верхняя граница Z (Вершина)", "Ceiling Z Height (Top)"), &hEnd, -2000.0f, 2000.0f, "%.0f u"))
                {
                    float hStartCur = GetCVarFloat("wm_fog_height_start", -200.0f);
                    if (hStartCur > hEnd - 16.0f)
                        SetCVarFloat("wm_fog_height_start", hEnd - 16.0f);
                    SetCVarFloat("wm_fog_height_end", hEnd);
                }
            }

            DrawCardDivider(scale);

            if (Tac_Button(Loc("Сбросить туман по умолчанию", "Reset Fog to Defaults"), ImVec2(-1, 26.0f * scale), TAC_BTN_DARK))
            {
                SetCVarBool("wm_fog", false);
                SetCVarInt("wm_fog_preset", 0);
                SetCVarFloat("wm_fog_density", 0.60f);
                SetCVarFloat("wm_fog_start", 256.0f);
                SetCVarFloat("wm_fog_end", 2500.0f);
                SetCVarFloat("wm_fog_color_r", 0.65f);
                SetCVarFloat("wm_fog_color_g", 0.72f);
                SetCVarFloat("wm_fog_color_b", 0.82f);
                SetCVarInt("wm_fog_curve", 0);
                SetCVarBool("wm_fog_exclude_world", true);
                SetCVarBool("wm_fog_exclude_sky", false);
                SetCVarBool("wm_fog_height_enable", false);
                SetCVarFloat("wm_fog_height_start", -200.0f);
                SetCVarFloat("wm_fog_height_end", 400.0f);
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

static void DrawSubtab_WaterAndMaterials(float scale)
{
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("WaterPuddlesCard", Loc("Реалистичная вода и лужи (SSR)", "Realistic Water & Wet Puddles"), colW, 0.0f))
        {
            bool bWater = GetCVarBool("wm_water", true);
            if (Tac_Toggle(Loc("Реалистичная вода (3D волны / SSR)", "Realistic Water (3D Waves / SSR)"), &bWater))
                SetCVarBool("wm_water", bWater);

            float waveScale = GetCVarFloat("wm_water_wave_scale", 1.0f);
            if (Tac_SliderFloat(Loc("Высота и сила волн", "Wave Height & Scale"), &waveScale, 0.0f, 2.5f, "%.2fx"))
                SetCVarFloat("wm_water_wave_scale", waveScale);

            float clarity = GetCVarFloat("wm_water_clarity", 1.0f);
            if (Tac_SliderFloat(Loc("Прозрачность и глубина", "Clarity & Depth Absorption"), &clarity, 0.2f, 3.0f, "%.2f"))
                SetCVarFloat("wm_water_clarity", clarity);

            float refract = GetCVarFloat("wm_water_refract", 1.0f);
            if (Tac_SliderFloat(Loc("Сила преломления", "Refraction Strength"), &refract, 0.0f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_water_refract", refract);

            float foam = GetCVarFloat("wm_water_foam", 1.0f);
            if (Tac_SliderFloat(Loc("Береговая пена и круги", "Shore Foam & Ripples"), &foam, 0.0f, 2.0f, "%.2fx"))
                SetCVarFloat("wm_water_foam", foam);

            DrawCardDivider(scale);

            bool bPuddles = GetCVarBool("wm_puddles", false);
            if (Tac_Toggle(Loc("Мокрый пол и лужи (SSR)", "Wet Floor & Puddles (SSR)"), &bPuddles))
                SetCVarBool("wm_puddles", bPuddles);

            float pudCov = GetCVarFloat("wm_puddle_coverage", 0.45f);
            if (Tac_SliderFloat(Loc("Количество луж", "Puddle Coverage"), &pudCov, 0.05f, 0.95f, "%.2f"))
                SetCVarFloat("wm_puddle_coverage", pudCov);

            float pudRefl = GetCVarFloat("wm_puddle_reflect", 0.75f);
            if (Tac_SliderFloat(Loc("Отражения в лужах", "Puddle Reflection"), &pudRefl, 0.0f, 1.5f, "%.2fx"))
                SetCVarFloat("wm_puddle_reflect", pudRefl);

            float pudRain = GetCVarFloat("wm_puddle_rain", 0.60f);
            if (Tac_SliderFloat(Loc("Рябь от капель дождя", "Raindrop Ripples"), &pudRain, 0.0f, 1.5f, "%.2fx"))
                SetCVarFloat("wm_puddle_rain", pudRain);
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("NeonGridCard", Loc("Процедурная 3D-сетка Трон (Neon)", "Procedural Tron 3D Grid (Neon)"), colW, 0.0f))
        {
            bool bGrid = GetCVarBool("wm_neon_grid", false);
            if (Tac_Toggle(Loc("Включить неоновую сетку", "Enable Procedural Neon Grid"), &bGrid))
                SetCVarBool("wm_neon_grid", bGrid);

            float step = GetCVarFloat("wm_neon_grid_spacing", 64.0f);
            if (Tac_SliderFloat(Loc("Шаг сетки", "Grid Spacing"), &step, 16.0f, 256.0f, "%.0f units"))
                SetCVarFloat("wm_neon_grid_spacing", step);

            const char* gridPresets[2] = { "64u", "128u" };
            int gridIdx = -1;
            if (fabsf(step - 64.0f) < 0.5f) gridIdx = 0;
            else if (fabsf(step - 128.0f) < 0.5f) gridIdx = 1;

            if (Tac_PresetGrid("##NeonGridQuick", &gridIdx, gridPresets, 2, 2, 24.0f))
            {
                SetCVarFloat("wm_neon_grid_spacing", (gridIdx == 0) ? 64.0f : 128.0f);
            }

            float thick = GetCVarFloat("wm_neon_grid_width", 1.2f);
            if (Tac_SliderFloat(Loc("Толщина линий", "Line Width"), &thick, 0.5f, 4.0f, "%.1f px"))
                SetCVarFloat("wm_neon_grid_width", thick);

            float intens = GetCVarFloat("wm_neon_intensity", 1.2f);
            if (Tac_SliderFloat(Loc("Интенсивность неона", "Neon Intensity"), &intens, 0.2f, 3.0f, "%.1fx"))
                SetCVarFloat("wm_neon_intensity", intens);

            bool bSky = GetCVarBool("wm_neon_exclude_sky", true);
            if (Tac_Toggle(Loc("Исключать небо (только мир)", "Exclude Sky (World Only)"), &bSky))
                SetCVarBool("wm_neon_exclude_sky", bSky);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("ChromeCard", Loc("Металлический хром (Metallic Chrome)", "Metallic Chrome"), colW, 0.0f))
        {
            bool bChrome = GetCVarBool("wm_chrome", false);
            if (Tac_Toggle(Loc("Включить зеркальный хром", "Enable Specular Chrome"), &bChrome))
                SetCVarBool("wm_chrome", bChrome);

            const char* styles[6] = {
                Loc("Полированное серебро", "Polished Silver"),
                Loc("Имперское золото", "Imperial Gold"),
                Loc("Кибер-бронза", "Cyber Bronze"),
                Loc("Титановый синий", "Titanium Blue"),
                Loc("Жидкая ртуть", "Liquid Mercury"),
                Loc("Изумруд", "Emerald")
            };
            int cStyle = GetCVarInt("wm_chrome_style", 0);
            if (cStyle < 0) cStyle = 0;
            if (cStyle > 5) cStyle = 5;
            if (Tac_Combo(Loc("Стиль металла", "Metal Style"), &cStyle, styles, 6))
                SetCVarInt("wm_chrome_style", cStyle);

            float refl = GetCVarFloat("wm_chrome_reflectivity", 0.75f);
            if (Tac_SliderFloat(Loc("Зеркальность", "Reflectivity"), &refl, 0.0f, 1.0f, "%.2f"))
                SetCVarFloat("wm_chrome_reflectivity", refl);

            float fres = GetCVarFloat("wm_chrome_fresnel", 2.5f);
            if (Tac_SliderFloat(Loc("Френелевский блеск", "Fresnel Shine"), &fres, 1.0f, 5.0f, "%.1f"))
                SetCVarFloat("wm_chrome_fresnel", fres);

            DrawCardDivider(scale);

            bool bChVm = GetCVarBool("wm_chrome_viewmodel", false);
            if (Tac_Toggle(Loc("Chrome на руках/оружии", "Chrome on Viewmodel"), &bChVm))
                SetCVarBool("wm_chrome_viewmodel", bChVm);

            bool bChPl = GetCVarBool("wm_chrome_players", false);
            if (Tac_Toggle(Loc("Chrome на игроках", "Chrome on Players"), &bChPl))
                SetCVarBool("wm_chrome_players", bChPl);

            bool bChWp = GetCVarBool("wm_chrome_weapons", true);
            if (Tac_Toggle(Loc("Chrome на оружии мира", "Chrome on World Weapons"), &bChWp))
                SetCVarBool("wm_chrome_weapons", bChWp);

            bool bChPr = GetCVarBool("wm_chrome_props", true);
            if (Tac_Toggle(Loc("Chrome на моделях мира", "Chrome on World Props"), &bChPr))
                SetCVarBool("wm_chrome_props", bChPr);

            bool bChBr = GetCVarBool("wm_chrome_brushes", true);
            if (Tac_Toggle(Loc("Chrome на браш-объектах", "Chrome on Map Brush Objects"), &bChBr))
                SetCVarBool("wm_chrome_brushes", bChBr);

            bool bChWd = GetCVarBool("wm_chrome_world", true);
            if (Tac_Toggle(Loc("Chrome на стенах и полу карты", "Chrome on Map Walls & Floor"), &bChWd))
                SetCVarBool("wm_chrome_world", bChWd);
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("SkinLightCard", Loc("Освещение скинов (Rim & Specular)", "Skin Lighting (Rim & Specular)"), colW, 0.0f))
        {
            bool bSkinLight = GetCVarBool("wm_skin_light", true);
            if (Tac_Toggle(Loc("Rim-Light и блики на скинах", "Skin Rim-Light & Specular"), &bSkinLight))
                SetCVarBool("wm_skin_light", bSkinLight);

            bool bSkinPlayers = GetCVarBool("wm_skin_light_players", false);
            if (Tac_Toggle(Loc("Rim-Light на игроках/оружии", "Rim-Light on Players/Weapons"), &bSkinPlayers))
                SetCVarBool("wm_skin_light_players", bSkinPlayers);

            float rimInt = GetCVarFloat("wm_skin_rim_intensity", 0.65f);
            if (Tac_SliderFloat(Loc("Сила контрового света (Rim)", "Rim-Light Intensity"), &rimInt, 0.0f, 2.0f, "%.2f"))
                SetCVarFloat("wm_skin_rim_intensity", rimInt);

            float specInt = GetCVarFloat("wm_skin_spec_intensity", 0.70f);
            if (Tac_SliderFloat(Loc("Металлический блик (Specular)", "Metallic Specular"), &specInt, 0.0f, 2.0f, "%.2f"))
                SetCVarFloat("wm_skin_spec_intensity", specInt);
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col2Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, ImMax(col1Bottom, col2Bottom) + 4.0f * scale));
    ImGui::Dummy(ImVec2(1.0f, 0.0f));
}

static void DrawSubtab_BlurAndParticles(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = 14.0f * scale;
    float colW = floorf((availW - colGap) * 0.5f);
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("MotionBlurCard", Loc("Кинематографичный GPU Motion Blur", "Cinematic GPU Motion Blur"), colW, 0.0f))
        {
            bool bMb = GetCVarBool("ch_mb_enable", true);
            if (Tac_Toggle(Loc("Включить Motion Blur", "Enable Motion Blur"), &bMb))
                SetCVarBool("ch_mb_enable", bMb);

            int str = GetCVarInt("ch_mb_strength", 100);
            if (Tac_SliderInt(Loc("Сила размытия (Strength)", "Blur Strength"), &str, 10, 250, "%d %%"))
                SetCVarInt("ch_mb_strength", str);

            int foc = GetCVarInt("ch_mb_center_focus", 30);
            if (Tac_SliderInt(Loc("Фокус чёткости в центре", "Center Screen Focus"), &foc, 0, 100, "%d %%"))
                SetCVarInt("ch_mb_center_focus", foc);

            int dead = GetCVarInt("ch_mb_deadzone", 6);
            if (Tac_SliderInt(Loc("Порог микро-доводки", "Micro-Aim Deadzone"), &dead, 0, 60, Loc("%d град/с", "%d deg/s")))
                SetCVarInt("ch_mb_deadzone", dead);

            int samp = GetCVarInt("ch_mb_samples", 8);
            if (Tac_SliderInt(Loc("Число сэмплов GPU", "GPU Sample Count"), &samp, 6, 16, "%d"))
                SetCVarInt("ch_mb_samples", samp);

            bool bHalf = GetCVarBool("ch_mb_half_res", true);
            if (Tac_Toggle(Loc("Половинный FBO буфер (2x)", "Half-Res FBO Buffer (2x)"), &bHalf))
                SetCVarBool("ch_mb_half_res", bHalf);

            bool bWeapon = GetCVarBool("ch_mb_keep_weapon", true);
            if (Tac_Toggle(Loc("Исключить оружие (Viewmodel)", "Exclude Weapon (Viewmodel)"), &bWeapon))
                SetCVarBool("ch_mb_keep_weapon", bWeapon);

            bool bMove = GetCVarBool("ch_mb_movement", false);
            if (Tac_Toggle(Loc("Размытие при движении (Strafe/Run)", "Movement Blur (Strafe/Run)"), &bMove))
                SetCVarBool("ch_mb_movement", bMove);

            DrawCardDivider(scale);

            if (Tac_Button(Loc("Тест Motion Blur", "Test Motion Blur"), ImVec2(-1, 28.0f * scale), TAC_BTN_PRIMARY))
                ExecCmd("ch_mb_test");
            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndGroup();
    float col1Bottom = ImGui::GetItemRectMax().y;

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x + colW + colGap, rowStart.y));
    ImGui::BeginGroup();
    {
        if (Tac_BeginModuleCard("ParticlesCard", Loc("Атмосферные партиклы", "Atmospheric Particles"), colW, 0.0f))
        {
            bool bPartEnable = GetCVarBool("wm_part_enable", false);
            if (Tac_Toggle(Loc("Включить атмосферные партиклы", "Enable Atmospheric Particles"), &bPartEnable))
            {
                SetCVarBool("wm_part_enable", bPartEnable);
                if (bPartEnable && !GetCVarBool("wm_enable", true))
                    SetCVarBool("wm_enable", true);
                MasterMenu_MarkDirty(true);
            }

            const char* partPresets[6] = {
                Loc("Отключить", "Disable"),
                Loc("Солнечная пыль", "Sun Dust"),
                Loc("Кибер-искры", "Cyber Embers"),
                Loc("Лепестки сакуры", "Sakura Petals"),
                Loc("Светлячки", "Fireflies"),
                Loc("Зимний снег", "Winter Snow")
            };
            int activePartPreset = bPartEnable ? GetCVarInt("wm_part_preset", 1) : 0;
            if (activePartPreset < 0 || activePartPreset > 5) activePartPreset = -1;
            if (Tac_PresetGrid("##PartPresetsGrid", &activePartPreset, partPresets, 6, 3, 26.0f))
            {
                if (activePartPreset >= 0 && activePartPreset < 6)
                {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "wm_part_preset %d", activePartPreset);
                    ExecCmd(cmd);
                    SetCVarInt("wm_part_preset", activePartPreset);
                    SetCVarBool("wm_part_enable", activePartPreset > 0);
                    if (activePartPreset > 0 && !GetCVarBool("wm_enable", true))
                        SetCVarBool("wm_enable", true);
                    MasterMenu_MarkDirty(true);
                }
            }

            DrawCardDivider(scale);

            const char* shapes[6] = {
                Loc("Автоматически (По пресету)", "Auto (By Preset)"),
                Loc("Мягкая сфера (Radial Glow)", "Radial Soft Glow"),
                Loc("Искрящаяся звезда (Spark Star)", "Spark Star"),
                Loc("Лепесток сакуры (Sakura Petal)", "Sakura Petal"),
                Loc("Кристальная снежинка (Snowflake)", "Snowflake"),
                Loc("Кастомная текстура PNG (Custom PNG)", "Custom PNG Texture")
            };
            int curShape = GetCVarInt("wm_part_shape", 0);
            if (curShape < 0) curShape = 0;
            if (curShape > 5) curShape = 5;
            if (Tac_Combo(Loc("Форма партиклов (Shape)", "Particle Shape"), &curShape, shapes, 6))
                SetCVarInt("wm_part_shape", curShape);

            int pCount = GetCVarInt("wm_part_count", 1200);
            if (Tac_SliderInt(Loc("Количество / Плотность", "Particle Count / Density"), &pCount, 100, 3500, "%d"))
                SetCVarInt("wm_part_count", pCount);

            float pSize = GetCVarFloat("wm_part_size", 14.0f);
            if (Tac_SliderFloat(Loc("Размер частиц", "Particle Size"), &pSize, 2.0f, 50.0f, "%.1f px"))
                SetCVarFloat("wm_part_size", pSize);

            float pSpeed = GetCVarFloat("wm_part_speed", 1.0f);
            if (Tac_SliderFloat(Loc("Скорость движения", "Movement Speed"), &pSpeed, 0.05f, 3.5f, "%.2fx"))
                SetCVarFloat("wm_part_speed", pSpeed);

            float pTurb = GetCVarFloat("wm_part_turbulence", 0.8f);
            if (Tac_SliderFloat(Loc("Турбулентность / Вихри", "Turbulence / Swirl"), &pTurb, 0.0f, 3.0f, "%.2fx"))
                SetCVarFloat("wm_part_turbulence", pTurb);

            DrawCardDivider(scale);

            float windX = GetCVarFloat("wm_part_wind_x", 15.0f);
            if (Tac_SliderFloat(Loc("Ветер X (Запад / Восток)", "Wind X (West / East)"), &windX, -80.0f, 80.0f, "%.1f u/s"))
                SetCVarFloat("wm_part_wind_x", windX);

            float windY = GetCVarFloat("wm_part_wind_y", 8.0f);
            if (Tac_SliderFloat(Loc("Ветер Y (Юг / Север)", "Wind Y (South / North)"), &windY, -80.0f, 80.0f, "%.1f u/s"))
                SetCVarFloat("wm_part_wind_y", windY);

            float windZ = GetCVarFloat("wm_part_wind_z", -5.0f);
            if (Tac_SliderFloat(Loc("Ветер Z (Падение / Подъём)", "Wind Z (Fall / Rise)"), &windZ, -80.0f, 80.0f, "%.1f u/s"))
                SetCVarFloat("wm_part_wind_z", windZ);

            if (Tac_Button(Loc("Сбросить ветер (Штиль)", "Reset Wind (Calm)"), ImVec2(-1, 24.0f * scale), TAC_BTN_SECONDARY))
            {
                SetCVarFloat("wm_part_wind_x", 0.0f);
                SetCVarFloat("wm_part_wind_y", 0.0f);
                SetCVarFloat("wm_part_wind_z", 0.0f);
            }

            DrawCardDivider(scale);

            float pCol[4] = {
                GetCVarFloat("wm_part_color_r", 1.0f),
                GetCVarFloat("wm_part_color_g", 0.85f),
                GetCVarFloat("wm_part_color_b", 0.45f),
                GetCVarFloat("wm_part_color_a", 0.80f)
            };
            if (Tac_ColorPicker4(Loc("Цвет и прозрачность (RGBA)", "Color & Opacity (RGBA)"), pCol, true))
            {
                SetCVarFloat("wm_part_color_r", pCol[0]);
                SetCVarFloat("wm_part_color_g", pCol[1]);
                SetCVarFloat("wm_part_color_b", pCol[2]);
                SetCVarFloat("wm_part_color_a", pCol[3]);
            }

            float glow = GetCVarFloat("wm_part_glow", 1.3f);
            if (Tac_SliderFloat(Loc("Яркость свечения (Glow)", "Glow Intensity Boost"), &glow, 0.2f, 3.0f, "%.2fx"))
                SetCVarFloat("wm_part_glow", glow);

            DrawCardDivider(scale);

            if (!s_partBufInited)
            {
                const char* curP = GetCVarString("wm_part_custom_path", "");
                if (curP && strcmp(curP, "0") != 0)
                {
                    strncpy(s_partCustomBuf, curP, sizeof(s_partCustomBuf) - 1);
                    s_partCustomBuf[sizeof(s_partCustomBuf) - 1] = '\0';
                }
                else
                {
                    s_partCustomBuf[0] = '\0';
                }
                s_partBufInited = true;
            }

            const char* picked = GetLastPickedParticlePath();
            if (picked && picked[0])
            {
                strncpy(s_partCustomBuf, picked, sizeof(s_partCustomBuf) - 1);
                s_partCustomBuf[sizeof(s_partCustomBuf) - 1] = '\0';
                ClearLastPickedParticlePath();
            }

            if (IsParticleDialogActive())
            {
                ImGui::TextColored(p.Accent, "%s", Loc("[Проводник открыт... Выберите файл]", "[Explorer open... Select a file]"));
            }
            else
            {
                if (Tac_Button(Loc("Открыть проводник (выбрать PNG...)", "Open Explorer (choose PNG...)"), ImVec2(-1, 26.0f * scale), TAC_BTN_SECONDARY))
                    StartParticleAsyncDialog();
            }

            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##PartCustomPath",
                                     Loc("Путь к PNG (или через проводник)", "Path to PNG (or via Explorer)"),
                                     s_partCustomBuf, sizeof(s_partCustomBuf));

            if (Tac_Button(Loc("Применить PNG спрайт", "Apply PNG Sprite"), ImVec2(-1, 26.0f * scale), TAC_BTN_SECONDARY))
            {
                if (strcmp(s_partCustomBuf, "0") == 0)
                    s_partCustomBuf[0] = '\0';
                SetCVarString("wm_part_custom_path", s_partCustomBuf);
                SetCVarInt("wm_part_shape", 5); // PARTICLE_SHAPE_CUSTOM_PNG
                MasterMenu_MarkDirty(true);
            }

            DrawCardDivider(scale);

            if (Tac_Button(Loc("Сбросить партиклы по умолчанию", "Reset Particles to Defaults"), ImVec2(-1, 26.0f * scale), TAC_BTN_DARK))
            {
                ExecCmd("wm_part_preset 1");
                MasterMenu_MarkDirty(true);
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

void DrawTab_World(float scale)
{
    const char* subTabs[5] = {
        Loc("Атмосфера", "Atmosphere"),
        Loc("Небо и Свет", "Sky & Light"),
        Loc("Погода и Туман", "Weather & Fog"),
        Loc("Вода и Материалы", "Water & Mat."),
        Loc("Блюр и Партиклы", "Blur & Particles")
    };
    Tac_Segmented("##WorldSubTabs", &s_iSubTabWorld, subTabs, 5, 28.0f);
    ImGui::Spacing();

    switch (s_iSubTabWorld)
    {
    case 0: DrawSubtab_Atmosphere(scale); break;
    case 1: DrawSubtab_SkyAndLight(scale); break;
    case 2: DrawSubtab_WeatherAndFog(scale); break;
    case 3: DrawSubtab_WaterAndMaterials(scale); break;
    case 4: DrawSubtab_BlurAndParticles(scale); break;
    default: s_iSubTabWorld = 0; DrawSubtab_Atmosphere(scale); break;
    }
}
