#pragma once

#include <metahook.h>
#include "imgui/imgui.h"

void Frametime_Init(void);
void Frametime_VidInit(void);
void Frametime_Redraw(float time, int intermission);
void Frametime_Reset(void);
void Frametime_Shutdown(void);
int  Frametime_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void Frametime_MouseEvent(int mstate);
void Frametime_Accumulate(void);
void Frametime_CreateMove(float frametime, struct usercmd_s *cmd, int active);

bool Frametime_IsMenuOpen(void);
void Frametime_ToggleMenu(void);
