#pragma once

#include <windows.h>

void MapMenuGUI_Init(void);
void MapMenuGUI_VidInit(void);
void MapMenuGUI_Shutdown(void);
void MapMenuGUI_Render(float flTime);

bool MapMenuGUI_IsOpen(void);
void MapMenuGUI_Open(void);
void MapMenuGUI_Close(void);
void MapMenuGUI_Toggle(void);
void MapMenuGUI_MouseEvent(int mstate);

LRESULT MapMenuGUI_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

