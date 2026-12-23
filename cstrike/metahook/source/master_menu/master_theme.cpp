#include "master_theme.h"
#include "master_menu.h"
#include <GL/gl.h>
#include <imgui_impl_opengl2.h>
#include <math.h>
#include <stdio.h>

#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif

#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

typedef void (APIENTRY *PFN_Theme_glUseProgram)(GLuint program);
typedef void (APIENTRY *PFN_Theme_glActiveTexture)(GLenum texture);

static ImFont* s_pFontRegular  = NULL;
static ImFont* s_pFontBold     = NULL;
static ImFont* s_pFontTitle    = NULL;
static ImFont* s_pFontMono     = NULL;
static ImFont* s_pFontMonoBold = NULL;

static bool  s_bDarkTheme    = false;
static bool  s_bFontsLoaded  = false;
static float s_flLoadedScale = 0.0f;
static ImVector<ImWchar> s_GlyphRanges;

static const TacPalette s_LightPalette =
{
    ImVec4(0.835f, 0.851f, 0.824f, 0.99f), // Chassis     #D5D9D2
    ImVec4(0.784f, 0.804f, 0.769f, 1.00f), // Sidebar     #C8CDC4
    ImVec4(0.902f, 0.914f, 0.890f, 1.00f), // Panel       #E6E9E3
    ImVec4(0.941f, 0.949f, 0.929f, 1.00f), // PanelHi     #F0F2ED
    ImVec4(0.776f, 0.796f, 0.761f, 1.00f), // Well        #C6CBC2
    ImVec4(0.067f, 0.075f, 0.086f, 1.00f), // HeaderBg    #111316
    ImVec4(0.957f, 0.961f, 0.949f, 1.00f), // HeaderText  #F4F5F2
    ImVec4(0.067f, 0.075f, 0.086f, 1.00f), // Ink         #111316
    ImVec4(0.149f, 0.165f, 0.188f, 1.00f), // InkSoft     #262A30
    ImVec4(0.298f, 0.322f, 0.345f, 1.00f), // Muted       #4C5258
    ImVec4(0.118f, 0.133f, 0.157f, 1.00f), // BorderInk   #1E2228
    ImVec4(0.620f, 0.647f, 0.608f, 1.00f), // LineSoft    #9EA59B
    ImVec4(0.851f, 0.118f, 0.212f, 1.00f), // Accent      #D91E36
    ImVec4(0.925f, 0.176f, 0.275f, 1.00f), // AccentHover #EC2D46
    ImVec4(0.608f, 0.067f, 0.137f, 1.00f), // AccentDark  #9B1123
    ImVec4(1.000f, 1.000f, 1.000f, 1.00f), // AccentText  #FFFFFF
    ImVec4(0.059f, 0.545f, 0.341f, 1.00f), // Success     #0F8B57
    ImVec4(0.725f, 0.110f, 0.110f, 1.00f), // Danger      #B91C1C
    ImVec4(0.067f, 0.075f, 0.086f, 0.24f), // ShadowHard
    ImVec4(1.000f, 1.000f, 1.000f, 0.65f)  // Bevel
};

static const TacPalette s_DarkPalette =
{
    ImVec4(0.067f, 0.078f, 0.098f, 0.99f), // Chassis     #111419
    ImVec4(0.047f, 0.055f, 0.071f, 1.00f), // Sidebar     #0C0E12
    ImVec4(0.094f, 0.110f, 0.137f, 1.00f), // Panel       #181C23
    ImVec4(0.118f, 0.141f, 0.176f, 1.00f), // PanelHi     #1E242D
    ImVec4(0.039f, 0.047f, 0.059f, 1.00f), // Well        #0A0C0F
    ImVec4(0.031f, 0.039f, 0.051f, 1.00f), // HeaderBg    #080A0D
    ImVec4(0.941f, 0.949f, 0.961f, 1.00f), // HeaderText  #F0F2F5
    ImVec4(0.941f, 0.949f, 0.961f, 1.00f), // Ink         #F0F2F5
    ImVec4(0.796f, 0.824f, 0.855f, 1.00f), // InkSoft     #CBD2DA
    ImVec4(0.604f, 0.639f, 0.682f, 1.00f), // Muted       #9AA3AE
    ImVec4(0.180f, 0.208f, 0.251f, 1.00f), // BorderInk   #2E3540
    ImVec4(0.149f, 0.173f, 0.212f, 1.00f), // LineSoft    #262C36
    ImVec4(0.224f, 1.000f, 0.078f, 1.00f), // Accent      #39FF14
    ImVec4(0.420f, 1.000f, 0.302f, 1.00f), // AccentHover #6BFF4D
    ImVec4(0.122f, 0.722f, 0.039f, 1.00f), // AccentDark  #1FB80A
    ImVec4(0.031f, 0.071f, 0.039f, 1.00f), // AccentText  #08120A
    ImVec4(0.133f, 0.773f, 0.369f, 1.00f), // Success     #22C55E
    ImVec4(0.937f, 0.267f, 0.267f, 1.00f), // Danger      #EF4444
    ImVec4(0.000f, 0.000f, 0.000f, 0.55f), // ShadowHard
    ImVec4(1.000f, 1.000f, 1.000f, 0.07f)  // Bevel
};

static bool FileExistsA(const char* path)
{
    if (!path || !path[0])
        return false;
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

static ImFont* TryLoadFont(ImGuiIO& io, const char* path, float sizePixels, const ImFontConfig* cfg, const ImWchar* ranges)
{
    if (!FileExistsA(path))
        return NULL;
    return io.Fonts->AddFontFromFileTTF(path, sizePixels, cfg, ranges);
}

void MasterTheme_Init(void)
{
    s_bDarkTheme    = g_MasterSettings.dark_theme;
    s_bFontsLoaded  = false;
    s_flLoadedScale = 0.0f;
}

void MasterTheme_Shutdown(void)
{
    s_bFontsLoaded  = false;
    s_flLoadedScale = 0.0f;
    s_pFontRegular  = NULL;
    s_pFontBold     = NULL;
    s_pFontTitle    = NULL;
    s_pFontMono     = NULL;
    s_pFontMonoBold = NULL;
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

const TacPalette& MasterTheme_GetPalette(void)
{
    return s_bDarkTheme ? s_DarkPalette : s_LightPalette;
}

ImVec4 MasterTheme_GetCardHeaderColor(void)
{
    return MasterTheme_GetPalette().Accent;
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

ImFont* MasterTheme_GetFontMono(void)
{
    return s_pFontMono;
}

ImFont* MasterTheme_GetFontMonoBold(void)
{
    return s_pFontMonoBold;
}

void MasterTheme_LoadFonts(ImGuiIO &io, float scale)
{
    if (scale <= 0.0f)
        scale = 1.0f;

    if (s_bFontsLoaded && fabsf(scale - s_flLoadedScale) <= 0.01f)
        return;

    if (s_GlyphRanges.empty())
    {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesCyrillic());
        static const ImWchar extraRanges[] = {
            0x00B0, 0x00B0, // degree symbol
            0x2022, 0x2022, // bullet
            0x2013, 0x2014, // en-dash, em-dash
            0x2190, 0x2190, // left arrow
            0x2192, 0x2192, // right arrow
            0
        };
        builder.AddRanges(extraRanges);
        builder.BuildRanges(&s_GlyphRanges);
    }

    const ImWchar* glyphRanges = s_GlyphRanges.Data;

    io.Fonts->Clear();

    ImFontConfig cfgRegular;
    cfgRegular.OversampleH        = 2;
    cfgRegular.OversampleV        = 2;
    cfgRegular.PixelSnapH         = true;
    cfgRegular.RasterizerMultiply = 1.0f;

    ImFontConfig cfgBold = cfgRegular;
    cfgBold.RasterizerMultiply = 1.18f;

    ImFontConfig cfgTitle = cfgRegular;
    cfgTitle.RasterizerMultiply = 1.20f;

    ImFontConfig cfgMono = cfgRegular;
    cfgMono.RasterizerMultiply = 1.0f;

    ImFontConfig cfgMonoBold = cfgRegular;
    cfgMonoBold.RasterizerMultiply = 1.0f;

    const float szRegular = 14.5f * scale;
    const float szBold    = 15.0f * scale;
    const float szTitle   = 18.5f * scale;
    const float szMono    = 12.5f * scale;

    // 1. Regular UI Font
    s_pFontRegular = TryLoadFont(io, "C:\\Windows\\Fonts\\bahnschrift.ttf", szRegular, &cfgRegular, glyphRanges);
    if (!s_pFontRegular)
        s_pFontRegular = TryLoadFont(io, "C:\\Windows\\Fonts\\segoeui.ttf", szRegular, &cfgRegular, glyphRanges);
    if (!s_pFontRegular)
        s_pFontRegular = TryLoadFont(io, "C:\\Windows\\Fonts\\tahoma.ttf", szRegular, &cfgRegular, glyphRanges);
    if (!s_pFontRegular)
        s_pFontRegular = io.Fonts->AddFontDefault();

    // 2. Bold UI Font
    s_pFontBold = TryLoadFont(io, "C:\\Windows\\Fonts\\bahnschrift.ttf", szBold, &cfgBold, glyphRanges);
    if (!s_pFontBold)
        s_pFontBold = TryLoadFont(io, "C:\\Windows\\Fonts\\segoeuib.ttf", szBold, &cfgRegular, glyphRanges);
    if (!s_pFontBold)
        s_pFontBold = TryLoadFont(io, "C:\\Windows\\Fonts\\tahomabd.ttf", szBold, &cfgRegular, glyphRanges);
    if (!s_pFontBold)
        s_pFontBold = s_pFontRegular;

    // 3. Title / Section Header Font
    s_pFontTitle = TryLoadFont(io, "C:\\Windows\\Fonts\\bahnschrift.ttf", szTitle, &cfgTitle, glyphRanges);
    if (!s_pFontTitle)
        s_pFontTitle = TryLoadFont(io, "C:\\Windows\\Fonts\\seguisb.ttf", szTitle, &cfgTitle, glyphRanges);
    if (!s_pFontTitle)
        s_pFontTitle = TryLoadFont(io, "C:\\Windows\\Fonts\\segoeuib.ttf", szTitle, &cfgRegular, glyphRanges);
    if (!s_pFontTitle)
        s_pFontTitle = s_pFontBold;

    // 4. Monospace Font (badges, numeric readouts, hex, keys)
    s_pFontMono = TryLoadFont(io, "C:\\Windows\\Fonts\\consola.ttf", szMono, &cfgMono, glyphRanges);
    if (!s_pFontMono)
        s_pFontMono = TryLoadFont(io, "C:\\Windows\\Fonts\\tahoma.ttf", szMono, &cfgMono, glyphRanges);
    if (!s_pFontMono)
        s_pFontMono = s_pFontRegular;

    // 5. Monospace Bold Font
    s_pFontMonoBold = TryLoadFont(io, "C:\\Windows\\Fonts\\consolab.ttf", szMono, &cfgMonoBold, glyphRanges);
    if (!s_pFontMonoBold)
    {
        ImFontConfig cfgMonoFallbackBold = cfgMono;
        cfgMonoFallbackBold.RasterizerMultiply = 1.18f;
        s_pFontMonoBold = TryLoadFont(io, "C:\\Windows\\Fonts\\consola.ttf", szMono, &cfgMonoFallbackBold, glyphRanges);
    }
    if (!s_pFontMonoBold)
        s_pFontMonoBold = s_pFontMono;

    if (io.BackendRendererUserData != NULL)
    {
        PFN_Theme_glUseProgram pglUseProgram = reinterpret_cast<PFN_Theme_glUseProgram>((void*)wglGetProcAddress("glUseProgram"));
        if (!pglUseProgram)
            pglUseProgram = reinterpret_cast<PFN_Theme_glUseProgram>((void*)wglGetProcAddress("glUseProgramObjectARB"));

        PFN_Theme_glActiveTexture pglActiveTexture = reinterpret_cast<PFN_Theme_glActiveTexture>((void*)wglGetProcAddress("glActiveTexture"));
        if (!pglActiveTexture)
            pglActiveTexture = reinterpret_cast<PFN_Theme_glActiveTexture>((void*)wglGetProcAddress("glActiveTextureARB"));

        GLint lastProgram = 0;
        GLint lastActiveTex = GL_TEXTURE0;
        if (pglUseProgram)
        {
            glGetIntegerv(GL_CURRENT_PROGRAM, &lastProgram);
            pglUseProgram(0);
        }
        if (pglActiveTexture)
        {
            glGetIntegerv(GL_ACTIVE_TEXTURE, &lastActiveTex);
            pglActiveTexture(GL_TEXTURE0);
        }

        ImGui_ImplOpenGL2_DestroyDeviceObjects();
        io.Fonts->Build();
        ImGui_ImplOpenGL2_CreateDeviceObjects();

        if (pglActiveTexture)
            pglActiveTexture((GLenum)lastActiveTex);
        if (pglUseProgram)
            pglUseProgram((GLuint)lastProgram);
    }
    else
    {
        io.Fonts->Build();
    }

    s_bFontsLoaded  = true;
    s_flLoadedScale = scale;
}

void MasterTheme_Apply(ImGuiStyle *pStyle, bool bDark, float scale)
{
    if (!pStyle)
        return;

    if (scale <= 0.0f)
        scale = 1.0f;

    ImGuiStyle& style = *pStyle;
    ImVec4* colors = style.Colors;
    const TacPalette& p = bDark ? s_DarkPalette : s_LightPalette;

    // Geometry & Spatial Metrics (Swiss Tactical Industrial)
    style.WindowRounding    = 2.0f * scale;
    style.ChildRounding     = 2.0f * scale;
    style.FrameRounding     = 0.0f;
    style.PopupRounding     = 2.0f * scale;
    style.ScrollbarRounding = 0.0f;
    style.TabRounding       = 0.0f;
    style.GrabRounding      = 0.0f;

    style.WindowBorderSize  = 2.0f;
    style.ChildBorderSize   = 1.5f;
    style.PopupBorderSize   = 1.5f;
    style.FrameBorderSize   = 1.0f;

    style.WindowPadding     = ImVec2(10.0f * scale, 8.0f * scale);
    style.FramePadding      = ImVec2(8.0f * scale, 5.0f * scale);
    style.ItemSpacing       = ImVec2(8.0f * scale, 7.0f * scale);
    style.ItemInnerSpacing  = ImVec2(6.0f * scale, 5.0f * scale);
    style.ScrollbarSize     = 8.0f * scale;

    // Colors mapped strictly from TacPalette
    colors[ImGuiCol_Text]                 = p.Ink;
    colors[ImGuiCol_TextDisabled]         = p.Muted;

    colors[ImGuiCol_WindowBg]             = p.Chassis;
    colors[ImGuiCol_ChildBg]              = p.Panel;
    colors[ImGuiCol_PopupBg]              = p.PanelHi;

    colors[ImGuiCol_Border]               = p.BorderInk;
    colors[ImGuiCol_BorderShadow]         = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_FrameBg]              = p.Well;
    colors[ImGuiCol_FrameBgHovered]       = p.PanelHi;
    colors[ImGuiCol_FrameBgActive]        = p.Panel;

    colors[ImGuiCol_TitleBg]              = p.HeaderBg;
    colors[ImGuiCol_TitleBgActive]        = p.HeaderBg;
    colors[ImGuiCol_TitleBgCollapsed]     = p.HeaderBg;
    colors[ImGuiCol_MenuBarBg]            = p.HeaderBg;

    colors[ImGuiCol_ScrollbarBg]          = p.Well;
    colors[ImGuiCol_ScrollbarGrab]        = p.LineSoft;
    colors[ImGuiCol_ScrollbarGrabHovered] = p.Muted;
    colors[ImGuiCol_ScrollbarGrabActive]  = p.Accent;

    colors[ImGuiCol_CheckMark]            = p.Accent;
    colors[ImGuiCol_SliderGrab]           = p.Accent;
    colors[ImGuiCol_SliderGrabActive]     = p.AccentHover;

    colors[ImGuiCol_Button]               = p.PanelHi;
    colors[ImGuiCol_ButtonHovered]        = bDark ? p.BorderInk : p.Well;
    colors[ImGuiCol_ButtonActive]         = bDark ? ImVec4(0.122f, 0.722f, 0.039f, 0.35f) : p.LineSoft;

    colors[ImGuiCol_Header]               = p.Panel;
    if (bDark)
    {
        colors[ImGuiCol_HeaderHovered]    = p.PanelHi;
        colors[ImGuiCol_HeaderActive]     = ImVec4(0.122f, 0.722f, 0.039f, 0.35f);
    }
    else
    {
        colors[ImGuiCol_HeaderHovered]    = p.Well;
        colors[ImGuiCol_HeaderActive]     = ImVec4(0.851f, 0.118f, 0.212f, 0.22f);
    }

    colors[ImGuiCol_Separator]            = p.LineSoft;
    colors[ImGuiCol_SeparatorHovered]     = p.Accent;
    colors[ImGuiCol_SeparatorActive]      = p.AccentHover;

    colors[ImGuiCol_ResizeGrip]           = p.LineSoft;
    colors[ImGuiCol_ResizeGripHovered]    = p.Accent;
    colors[ImGuiCol_ResizeGripActive]     = p.AccentHover;

    colors[ImGuiCol_Tab]                  = p.Panel;
    colors[ImGuiCol_TabHovered]           = p.PanelHi;
    colors[ImGuiCol_TabSelected]          = p.HeaderBg;
    colors[ImGuiCol_TabSelectedOverline]  = p.Accent;
    colors[ImGuiCol_TabDimmed]            = p.Sidebar;
    colors[ImGuiCol_TabDimmedSelected]    = p.Panel;
    colors[ImGuiCol_TabDimmedSelectedOverline] = p.AccentDark;

    colors[ImGuiCol_TableHeaderBg]        = p.HeaderBg;
    colors[ImGuiCol_TableBorderStrong]    = p.BorderInk;
    colors[ImGuiCol_TableBorderLight]     = p.LineSoft;
    colors[ImGuiCol_TableRowBg]           = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_TableRowBgAlt]        = ImVec4(p.Ink.x, p.Ink.y, p.Ink.z, 0.03f);

    colors[ImGuiCol_TextSelectedBg]       = ImVec4(p.Accent.x, p.Accent.y, p.Accent.z, 0.28f);
    colors[ImGuiCol_NavCursor]            = p.Accent;
    colors[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.0f, 0.0f, 0.0f, 0.55f);
}
