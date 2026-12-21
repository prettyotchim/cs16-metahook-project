#pragma once

#include <windows.h>
#include <stdbool.h>

struct usercmd_s;

void WorldModGUI_RegisterCommands(void);
void WorldModGUI_Init(void);
void WorldModGUI_VidInit(void);
void WorldModGUI_Shutdown(void);
void WorldModGUI_Render(float flTime);

void WorldModGUI_Toggle(void);
void WorldModGUI_Open(void);
void WorldModGUI_Close(void);
bool WorldModGUI_IsOpen(void);

int WorldModGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void WorldModGUI_MouseEvent(int mstate);
void WorldModGUI_Accumulate(void);
void WorldModGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active);
