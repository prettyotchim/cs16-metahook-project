#pragma once

#include <imgui.h>
#include <stdbool.h>

struct TacPalette
{
    ImVec4 Chassis;      // WindowBg
    ImVec4 Sidebar;      // Left nav rail
    ImVec4 Panel;        // ChildBg / card body
    ImVec4 PanelHi;      // Elevated button / combo face
    ImVec4 Well;         // Recessed track / switch well (FrameBg)
    ImVec4 HeaderBg;     // Topbar, card headers, inverted badges
    ImVec4 HeaderText;   // Text inside HeaderBg
    ImVec4 Ink;          // Primary text & structural ink
    ImVec4 InkSoft;      // Secondary labels
    ImVec4 Muted;        // Disabled / muted text
    ImVec4 BorderInk;    // Crisp card/control border
    ImVec4 LineSoft;     // Internal dividers & minor ticks
    ImVec4 Accent;       // Light: #D91E36 | Dark: #39FF14
    ImVec4 AccentHover;  // Light: #EC2D46 | Dark: #6BFF4D
    ImVec4 AccentDark;   // Light: #9B1123 | Dark: #1FB80A
    ImVec4 AccentText;   // Text ON filled Accent (Light: #FFFFFF | Dark: #08120A)
    ImVec4 Success;      // Positive status
    ImVec4 Danger;       // Destructive action
    ImVec4 ShadowHard;   // Hard offset drop shadow
    ImVec4 Bevel;        // 1px top inner highlight
};

void MasterTheme_Init(void);
void MasterTheme_Shutdown(void);
void MasterTheme_Apply(ImGuiStyle *style, bool bDark, float scale);
void MasterTheme_LoadFonts(ImGuiIO &io, float scale);
void MasterTheme_SetDark(bool bDark);
bool MasterTheme_IsDark(void);
const TacPalette& MasterTheme_GetPalette(void);
ImVec4 MasterTheme_GetCardHeaderColor(void);

ImFont* MasterTheme_GetFontRegular(void);
ImFont* MasterTheme_GetFontBold(void);
ImFont* MasterTheme_GetFontTitle(void);
ImFont* MasterTheme_GetFontMono(void);
ImFont* MasterTheme_GetFontMonoBold(void);
