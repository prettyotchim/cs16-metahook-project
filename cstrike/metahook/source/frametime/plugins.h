#pragma once

#include <metahook.h>
#include <entity_state.h>

extern cl_exportfuncs_t gExportfuncs;
extern mh_interface_t* g_pInterface;
extern metahook_api_t* g_pMetaHookAPI;
extern mh_enginesave_t* g_pMetaSave;
extern cl_enginefunc_t gEngfuncs;

void HUD_Init(void);
int HUD_VidInit(void);
int HUD_Redraw(float time, int intermission);
int HUD_UpdateClientData(struct client_data_s *cdata, float flTime);
void HUD_Reset(void);
int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding);
void HUD_IN_MouseEvent(int mstate);
void HUD_IN_Accumulate(void);
void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active);
