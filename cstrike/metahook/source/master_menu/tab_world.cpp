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

static void DrawSubtab_WeatherAndFog(float scale)
{
    int weatherMode = GetCVarInt("wm_weather_mode", 0);
    if (weatherMode < 0) weatherMode = 0;
    if (weatherMode > 4) weatherMode = 4;

    if (Tac_BeginModuleCard("WeatherModeCard", Loc("Режим погоды и пресеты (в 1 клик)", "Weather Mode & 1-Click Presets"), 0.0f, 0.0f))
    {
        const char* modeNames[5] = {
            Loc("Выкл", "Off"),
            Loc("Лёгкий дождь", "Light Rain"),
            Loc("Ливень + Гроза", "Heavy Storm"),
            Loc("Снегопад", "Snowfall"),
            Loc("Метель", "Blizzard")
        };

        if (Tac_Segmented("##WeatherModeSeg", &weatherMode, modeNames, 5, 28.0f))
        {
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
        }
        ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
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
