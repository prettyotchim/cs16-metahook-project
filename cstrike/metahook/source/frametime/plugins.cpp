#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include "plugins.h"
#include "frametime.h"

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t gEngfuncs = { 0 };
mh_interface_t* g_pInterface = NULL;
metahook_api_t* g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave)
{
	g_pInterface = pInterface;
	g_pMetaHookAPI = pAPI;
	g_pMetaSave = pSave;
}

void IPluginsV4::Shutdown(void)
{
	Frametime_Shutdown();
}

void IPluginsV4::LoadEngine(cl_enginefunc_t *pEngfuncs)
{
	memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));
}

void IPluginsV4::LoadClient(cl_exportfuncs_t *pExportFunc)
{
	memcpy(&gExportfuncs, pExportFunc, sizeof(gExportfuncs));

	pExportFunc->HUD_Init = HUD_Init;
	pExportFunc->HUD_VidInit = HUD_VidInit;
	pExportFunc->HUD_Redraw = HUD_Redraw;
	pExportFunc->HUD_UpdateClientData = HUD_UpdateClientData;
	pExportFunc->HUD_Reset = HUD_Reset;
	pExportFunc->HUD_Key_Event = HUD_Key_Event;
	pExportFunc->IN_MouseEvent = HUD_IN_MouseEvent;
	pExportFunc->IN_Accumulate = HUD_IN_Accumulate;
	pExportFunc->CL_CreateMove = HUD_CL_CreateMove;
}

void IPluginsV4::ExitGame(int iResult)
{
}

const char *IPluginsV4::GetVersion(void)
{
	return "1.1.1 [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

// HUD Hooks
void HUD_Init(void)
{
	gExportfuncs.HUD_Init();
	Frametime_Init();
}

int HUD_VidInit(void)
{
	int result = gExportfuncs.HUD_VidInit();
	Frametime_VidInit();
	return result;
}

int HUD_Redraw(float time, int intermission)
{
	int result = gExportfuncs.HUD_Redraw(time, intermission);
	Frametime_Redraw(time, intermission);
	return result;
}

int HUD_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	return gExportfuncs.HUD_UpdateClientData(cdata, flTime);
}

void HUD_Reset(void)
{
	gExportfuncs.HUD_Reset();
	Frametime_Reset();
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
	int handled = Frametime_KeyEvent(down, keynum, pszCurrentBinding);
	if (handled)
		return 0; // Handled / swallowed

	if (gExportfuncs.HUD_Key_Event)
		return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

	return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
	if (Frametime_IsMenuOpen())
	{
		Frametime_MouseEvent(mstate);
		return;
	}

	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
	if (Frametime_IsMenuOpen())
	{
		Frametime_Accumulate();
		return;
	}

	if (gExportfuncs.IN_Accumulate)
		gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (Frametime_IsMenuOpen())
	{
		Frametime_CreateMove(frametime, cmd, active);
		return;
	}

	if (gExportfuncs.CL_CreateMove)
		gExportfuncs.CL_CreateMove(frametime, cmd, active);
}
