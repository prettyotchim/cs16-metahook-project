#pragma once

#include <winsock2.h>
#include <windows.h>

void PlayerPreview_Init(void);
void PlayerPreview_Shutdown(void);
void PlayerPreview_Render(float canvasW, float canvasH, float scale, HWND hGameWnd);
bool PlayerPreview_IsHovered(void);
void PlayerPreview_SaveConfig(void);
void PlayerPreview_LoadConfig(void);

extern int   g_iPreviewTeam;
extern int   g_iPreviewModelChoice;
extern int   g_iPreviewAnimMode;
extern int   g_iPreviewBgType;
extern float g_flPreviewCamDist;
extern float g_flPreviewYaw;
extern char  g_szCustomModelPath[MAX_PATH];

