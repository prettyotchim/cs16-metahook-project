#pragma once

#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>

// Forward declarations of engine & hook tables
extern cl_enginefunc_t gEngfuncs;
extern cl_exportfuncs_t gExportfuncs;
extern metahook_api_t* g_pMetaHookAPI;

// Crosshair lifecycle callbacks
void Crosshair_Init(void);
void Crosshair_VidInit(void);
void Crosshair_LoadClient(void);
void Crosshair_Shutdown(void);
void Crosshair_Reset(void);
void Crosshair_UpdateClientData(struct client_data_s *cdata, float flTime);
void Crosshair_TxferPredictionData(struct clientdata_s *pcd);
void Crosshair_PreCalcRefdef(struct ref_params_s *pparams);
void Crosshair_V_CalcRefdef(struct ref_params_s *pparams);
void Crosshair_DrawTransparentTriangles(void);
void Crosshair_PreRedraw(float time, int intermission);
void Crosshair_Redraw(float time, int intermission);
void MotionBlur_TriggerPreview(float durationSec);
bool MotionBlur_IsPreviewActive(void);
float MotionBlur_GetPreviewPhase(void);

// Input & usercmd callbacks
int  Crosshair_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void Crosshair_MouseEvent(int mstate);
void Crosshair_Accumulate(void);
void Crosshair_CreateMove(float frametime, struct usercmd_s *cmd, int active);
void Crosshair_DirectorMessage(int iSize, void *pbuf);

