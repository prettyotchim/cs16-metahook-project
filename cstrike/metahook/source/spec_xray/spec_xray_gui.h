#pragma once

#include <metahook.h>
#include <windows.h>

// Spec X-Ray GUI Lifecycle
void SpecXRayGUI_Init(void);
void SpecXRayGUI_VidInit(void);
void SpecXRayGUI_Shutdown(void);
void SpecXRayGUI_Render(float flTime);

bool SpecXRayGUI_IsOpen(void);
void SpecXRayGUI_Open(void);
void SpecXRayGUI_Close(void);
void SpecXRayGUI_Toggle(void);

// Input interceptors
int  SpecXRayGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void SpecXRayGUI_MouseEvent(int mstate);
void SpecXRayGUI_Accumulate(void);
void SpecXRayGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active);

// Sync & Config
void SpecXRayGUI_SyncCVarsToUI(void);
void SpecXRayGUI_SyncUIToCVars(void);
void SpecXRayGUI_SaveConfig(void);
void SpecXRayGUI_LoadConfig(void);
void SpecXRayGUI_ResetDefaults(void);

// Hotkey / trigger command
void Cmd_SpecXRay_Menu_Toggle(void);
