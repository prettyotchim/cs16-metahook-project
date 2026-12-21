#pragma once

#include <metahook.h>
#include <cvardef.h>

extern cl_exportfuncs_t gExportfuncs;
extern mh_interface_t* g_pInterface;
extern metahook_api_t* g_pMetaHookAPI;
extern mh_enginesave_t* g_pMetaSave;
extern cl_enginefunc_t gEngfuncs;

void Borderless_Init(void);
void Borderless_InstallEngineHooks(void);
void Borderless_Shutdown(void);
