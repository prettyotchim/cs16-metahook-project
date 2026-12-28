#pragma once

#include <metahook.h>
#include "imgui/imgui.h"

// Client-side CS:GO Zeus x27 Tag 3D FX & HUD renderer (active on bhop_winter_odyssey).
// Protocol (SVC_DIRECTOR DRC_CMD_MESSAGE):
//   ZEUS:S:<active>:<players>:<taggerId>:<stunId>:<stunLeft>:<stunMax>:<cdLeft>:<cdMax>:<range>
//   ZEUS:N:<taggerId>:<name>
//   ZEUS:F:<sx>:<sy>:<sz>:<ex>:<ey>:<ez>:<hitId>

void ZeusFX_Reset(void);
bool ZeusFX_DirectorMessage(const char *msg);
void ZeusFX_Draw3D(void);
void ZeusFX_RenderHUD(ImDrawList *drawList, int screenW, int screenH, float scale, ImFont *pFontSmall, ImFont *pFontBoldSmall);
bool ZeusFX_IsActive(void);
