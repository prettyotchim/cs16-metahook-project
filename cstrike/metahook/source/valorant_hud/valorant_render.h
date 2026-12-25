#pragma once

#include "imgui/imgui.h"

extern ImFont* g_pFontHugeBold;
extern ImFont* g_pFontMediumBold;
extern ImFont* g_pFontSmall;
extern ImFont* g_pFontTiny;

extern ImFont* g_pFontCS2Title;
extern ImFont* g_pFontCS2Sub;
extern ImFont* g_pFontCS2Header;
extern ImFont* g_pFontCS2Row;
extern ImFont* g_pFontCS2Digits;

void ValorantRender_Init(void);
void ValorantRender_VidInit(void);
void ValorantRender_Shutdown(void);
void ValorantRender_Draw(float time);
void ValorantRender_TriggerKeybindPrompt(void);
void ValorantRender_DismissKeybindPrompt(void);

void DrawCS2MatchScoreboard(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime);
void DrawCS2AllTimeScoreboard(float screenW, float screenH, float scale, float curTime);
void DrawCS16MapVote(float screenW, float screenH, float curTime);

