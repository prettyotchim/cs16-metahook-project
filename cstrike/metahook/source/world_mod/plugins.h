#pragma once

#include <metahook.h>

extern cl_exportfuncs_t gExportfuncs;
extern cl_enginefunc_t gEngfuncs;
extern mh_interface_t* g_pInterface;
extern metahook_api_t* g_pMetaHookAPI;
extern mh_enginesave_t* g_pMetaSave;

void HUD_Init(void);
int  HUD_VidInit(void);
int  HUD_Redraw(float time, int intermission);
int  HUD_UpdateClientData(struct client_data_s *cdata, float flTime);
void HUD_Reset(void);
int  HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding);
void HUD_IN_MouseEvent(int mstate);
void HUD_IN_Accumulate(void);
void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active);
void HUD_DrawTransparentTriangles(void);
void HUD_V_CalcRefdef(struct ref_params_s *pparams);
int  HUD_GetStudioModelInterface(int version, struct r_studio_interface_s **ppinterface, struct engine_studio_api_s *pstudio);

