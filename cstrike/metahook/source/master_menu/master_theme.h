#pragma once

#include <imgui.h>
#include <stdbool.h>

void MasterTheme_Init(void);
void MasterTheme_Apply(ImGuiStyle *style, bool bDark, float scale);
void MasterTheme_LoadFonts(ImGuiIO &io, float scale);
void MasterTheme_SetDark(bool bDark);
bool MasterTheme_IsDark(void);
ImVec4 MasterTheme_GetCardHeaderColor(void);

ImFont* MasterTheme_GetFontRegular(void);
ImFont* MasterTheme_GetFontBold(void);
ImFont* MasterTheme_GetFontTitle(void);
