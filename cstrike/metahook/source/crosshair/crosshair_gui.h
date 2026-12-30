#pragma once

#include <metahook.h>
#include <windows.h>

// Crosshair GUI Lifecycle & Controls
void CrosshairGUI_Init(void);
void CrosshairGUI_VidInit(void);
void CrosshairGUI_Shutdown(void);
void CrosshairGUI_Render(float flTime);

bool CrosshairGUI_IsOpen(void);
void CrosshairGUI_Open(void);
void CrosshairGUI_Close(void);
void CrosshairGUI_Toggle(void);

// Input interceptors
int  CrosshairGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void CrosshairGUI_MouseEvent(int mstate);
void CrosshairGUI_Accumulate(void);
void CrosshairGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active);

// Settings persistence & presets
void CrosshairGUI_SyncCVarsToUI(void);
void CrosshairGUI_SyncUIToCVars(void);
void CrosshairGUI_SaveConfig(void);
void CrosshairGUI_LoadConfig(void);
void CrosshairGUI_ResetDefaults(void);
void CrosshairGUI_ApplyPreset(int index);

// Damage Indicator
void DamageIndicator_Add(int damage, int isHeadshot);
void DamageIndicator_Render(float time);
void DamageIndicator_Clear(void);

// Console command handlers
void Cmd_Crosshair_Menu_Toggle(void);

