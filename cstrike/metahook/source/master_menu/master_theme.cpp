#include "master_theme.h"
#include "master_menu.h"
#include <imgui_impl_opengl2.h>
#include <stdio.h>

static ImFont* s_pFontRegular = NULL;
static ImFont* s_pFontBold = NULL;
static ImFont* s_pFontTitle = NULL;
static bool s_bDarkTheme = false;

void MasterTheme_Init(void)
{
    s_bDarkTheme = g_MasterSettings.dark_theme;
}

void MasterTheme_SetDark(bool bDark)
{
    s_bDarkTheme = bDark;
    g_MasterSettings.dark_theme = bDark;
}

bool MasterTheme_IsDark(void)
{
    return s_bDarkTheme;
}

ImVec4 MasterTheme_GetCardHeaderColor(void)
{
    // Light mode: #94661F (0.58f, 0.40f, 0.12f, 1.0f) for crisp gold-amber contrast on milky card
    // Dark mode: #00D2FF (0.00f, 0.824f, 1.00f, 1.0f) electric cyan
    return s_bDarkTheme ? ImVec4(0.00f, 0.824f, 1.00f, 1.0f) : ImVec4(0.58f, 0.40f, 0.12f, 1.0f);
}

ImFont* MasterTheme_GetFontRegular(void)
{
    return s_pFontRegular;
}

ImFont* MasterTheme_GetFontBold(void)
{
    return s_pFontBold;
}

ImFont* MasterTheme_GetFontTitle(void)
{
    return s_pFontTitle;
}

void MasterTheme_LoadFonts(ImGuiIO &io, float scale)
{
    io.Fonts->Clear();

    ImFontConfig config;
    config.OversampleH = 2;
    config.OversampleV = 2;
    config.PixelSnapH = true;

    float fontSize = 15.0f * scale;
    float boldSize = 17.0f * scale;
    float titleSize = 20.0f * scale;

    const ImWchar* glyphRanges = io.Fonts->GetGlyphRangesCyrillic();

    // 1. Regular UI Font
    s_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontSize, &config, glyphRanges);
    if (!s_pFontRegular)
        s_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", fontSize, &config, glyphRanges);
    if (!s_pFontRegular)
        s_pFontRegular = io.Fonts->AddFontDefault();

    // 2. Bold / Emphasized Font
    s_pFontBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", boldSize, &config, glyphRanges);
    if (!s_pFontBold)
        s_pFontBold = s_pFontRegular;

    // 3. Title / Section Header Font
    s_pFontTitle = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", titleSize, &config, glyphRanges);
    if (!s_pFontTitle)
        s_pFontTitle = s_pFontBold;

    if (io.BackendRendererUserData)
    {
        ImGui_ImplOpenGL2_DestroyDeviceObjects();
        ImGui_ImplOpenGL2_CreateDeviceObjects();
    }
}

void MasterTheme_Apply(ImGuiStyle *pStyle, bool bDark, float scale)
{
    if (!pStyle)
        return;

    ImGuiStyle& style = *pStyle;
    ImVec4* colors = style.Colors;

    // Geometry & Spatial Metrics
    style.WindowRounding    = 10.0f * scale;
    style.ChildRounding     = 8.0f * scale;
    style.FrameRounding     = 6.0f * scale;
    style.PopupRounding     = 8.0f * scale;
    style.ScrollbarRounding = 6.0f * scale;
    style.TabRounding       = 6.0f * scale;
    style.GrabRounding      = 5.0f * scale;

    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;

    style.WindowPadding     = ImVec2(14.0f * scale, 14.0f * scale);
    style.FramePadding      = ImVec2(10.0f * scale, 6.0f * scale);
    style.ItemSpacing       = ImVec2(10.0f * scale, 8.0f * scale);
    style.ItemInnerSpacing  = ImVec2(8.0f * scale, 6.0f * scale);
    style.ScrollbarSize     = 10.0f * scale;

    if (!bDark)
    {
        // -------------------------------------------------------------
        // Theme 1: Luxury CS2 Milky Beige (Default)
        // -------------------------------------------------------------
        colors[ImGuiCol_WindowBg]             = ImVec4(0.965f, 0.953f, 0.933f, 0.98f); // Warm Linen (#F6F3EE)
        colors[ImGuiCol_ChildBg]              = ImVec4(0.980f, 0.973f, 0.961f, 1.00f); // Milky Card (#FAF8F5)
        colors[ImGuiCol_PopupBg]              = ImVec4(0.985f, 0.980f, 0.970f, 0.98f); // Soft Cream (#FAF9F7)

        colors[ImGuiCol_Border]               = ImVec4(0.886f, 0.867f, 0.835f, 0.85f); // Warm Sand (#E2DDD5)
        colors[ImGuiCol_BorderShadow]         = ImVec4(0.150f, 0.150f, 0.150f, 0.05f); // Subtle Ambient Shadow

        colors[ImGuiCol_Text]                 = ImVec4(0.110f, 0.118f, 0.133f, 1.00f); // Deep Anthracite (#1C1E22)
        colors[ImGuiCol_TextDisabled]         = ImVec4(0.435f, 0.463f, 0.510f, 1.00f); // Muted Slate (#6F7682)

        colors[ImGuiCol_FrameBg]              = ImVec4(0.920f, 0.902f, 0.875f, 0.90f); // Soft Beige Inset (#EAE6DF)
        colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.875f, 0.855f, 0.820f, 1.00f); // Warm Sand Hover (#DFDACF)
        colors[ImGuiCol_FrameBgActive]        = ImVec4(0.835f, 0.810f, 0.770f, 1.00f); // Pressed Inset (#D5CFC4)

        // Buttons (Warm Linen / Sand Cream in Milky Beige with crisp Anthracite text)
        colors[ImGuiCol_Button]               = ImVec4(0.895f, 0.875f, 0.840f, 1.00f); // Warm Sand (#E4DFD6)
        colors[ImGuiCol_ButtonHovered]        = ImVec4(0.840f, 0.815f, 0.775f, 1.00f); // Darker Sand (#D6D0C6)
        colors[ImGuiCol_ButtonActive]         = ImVec4(0.780f, 0.750f, 0.705f, 1.00f); // Pressed Sand (#C7BFA4)

        // CS2 Amber Gold & Accent Highlights
        colors[ImGuiCol_CheckMark]            = ImVec4(0.784f, 0.580f, 0.235f, 1.00f); // CS2 Warm Gold (#C8943C)
        colors[ImGuiCol_SliderGrab]           = ImVec4(0.137f, 0.153f, 0.184f, 1.00f); // Anthracite Grabber
        colors[ImGuiCol_SliderGrabActive]     = ImVec4(0.784f, 0.580f, 0.235f, 1.00f); // Gold When Dragged

        // Header & Pill Tabs
        colors[ImGuiCol_Header]               = ImVec4(0.920f, 0.902f, 0.875f, 0.90f);
        colors[ImGuiCol_HeaderHovered]        = ImVec4(0.875f, 0.855f, 0.820f, 1.00f);
        colors[ImGuiCol_HeaderActive]         = ImVec4(0.137f, 0.153f, 0.184f, 1.00f); // Solid Anthracite Active

        colors[ImGuiCol_ScrollbarBg]          = ImVec4(0.940f, 0.925f, 0.900f, 0.50f);
        colors[ImGuiCol_ScrollbarGrab]        = ImVec4(0.780f, 0.755f, 0.720f, 0.80f);
        colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.680f, 0.655f, 0.615f, 0.90f);
        colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.137f, 0.153f, 0.184f, 1.00f);
    }
    else
    {
        // -------------------------------------------------------------
        // Theme 2: Modern Onyx / Electric Cyan (Dark Mode)
        // -------------------------------------------------------------
        colors[ImGuiCol_WindowBg]             = ImVec4(0.055f, 0.067f, 0.090f, 0.98f); // Modern Onyx (#0E1117)
        colors[ImGuiCol_ChildBg]              = ImVec4(0.086f, 0.106f, 0.133f, 0.88f); // Dark Acrylic Card (#161B22)
        colors[ImGuiCol_PopupBg]              = ImVec4(0.075f, 0.090f, 0.118f, 0.98f); // #13171E

        colors[ImGuiCol_Border]               = ImVec4(0.240f, 0.285f, 0.360f, 0.65f); // Slate Border (#3D495C)
        colors[ImGuiCol_BorderShadow]         = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);

        colors[ImGuiCol_Text]                 = ImVec4(0.941f, 0.965f, 0.988f, 1.00f); // Crisp Off-White (#F0F6FC)
        colors[ImGuiCol_TextDisabled]         = ImVec4(0.68f, 0.72f, 0.78f, 1.0f); // High-contrast Steel (#ADB8C7)

        colors[ImGuiCol_FrameBg]              = ImVec4(0.038f, 0.050f, 0.070f, 0.95f); // Deep Recessed Trough (#0A0D12)
        colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.106f, 0.130f, 0.173f, 1.00f); // #1B212C
        colors[ImGuiCol_FrameBgActive]        = ImVec4(0.141f, 0.173f, 0.227f, 1.00f); // #242C3A

        // Buttons
        colors[ImGuiCol_Button]               = ImVec4(0.130f, 0.149f, 0.176f, 0.90f); // #21262D
        colors[ImGuiCol_ButtonHovered]        = ImVec4(0.184f, 0.212f, 0.259f, 1.00f); // #2F3642
        colors[ImGuiCol_ButtonActive]         = ImVec4(0.000f, 0.470f, 0.650f, 1.00f); // Cyan Touch

        // Electric Cyan Accents
        colors[ImGuiCol_CheckMark]            = ImVec4(0.000f, 0.824f, 1.000f, 1.00f); // Electric Cyan (#00D2FF)
        colors[ImGuiCol_SliderGrab]           = ImVec4(0.000f, 0.520f, 0.720f, 1.00f); // Deep Electric Cyan (#0085B8)
        colors[ImGuiCol_SliderGrabActive]     = ImVec4(0.200f, 0.900f, 1.000f, 1.00f);

        // Headers & Tabs
        colors[ImGuiCol_Header]               = ImVec4(0.130f, 0.165f, 0.220f, 0.85f);
        colors[ImGuiCol_HeaderHovered]        = ImVec4(0.170f, 0.220f, 0.290f, 0.95f);
        colors[ImGuiCol_HeaderActive]         = ImVec4(0.000f, 0.550f, 0.800f, 0.90f); // Cyan Active

        colors[ImGuiCol_ScrollbarBg]          = ImVec4(0.050f, 0.060f, 0.080f, 0.50f);
        colors[ImGuiCol_ScrollbarGrab]        = ImVec4(0.180f, 0.220f, 0.290f, 0.80f);
        colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.240f, 0.300f, 0.400f, 0.90f);
        colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.000f, 0.750f, 0.950f, 1.00f);
    }
}
