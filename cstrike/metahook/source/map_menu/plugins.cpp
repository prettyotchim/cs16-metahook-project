#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include "plugins.h"
#include "map_menu.h"
#include "map_menu_gui.h"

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
	MapMenu_Shutdown();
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
	return "1.0.5 [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

// HUD Hooks
void HUD_Init(void)
{
	if (gExportfuncs.HUD_Init)
		gExportfuncs.HUD_Init();

	MapMenu_Init();
}

int HUD_VidInit(void)
{
	int result = 0;
	if (gExportfuncs.HUD_VidInit)
		result = gExportfuncs.HUD_VidInit();

	MapMenu_VidInit();
	return result;
}

int HUD_Redraw(float time, int intermission)
{
	int result = 0;
	if (gExportfuncs.HUD_Redraw)
		result = gExportfuncs.HUD_Redraw(time, intermission);

	MapMenu_Redraw(time, intermission);
	return result;
}

void HUD_Reset(void)
{
	if (gExportfuncs.HUD_Reset)
		gExportfuncs.HUD_Reset();

	MapMenu_Reset();
	MapMenuGUI_Close();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
	if (MapMenu_KeyEvent(down, keynum, pszCurrentBinding))
		return 0; // Handled

	if (gExportfuncs.HUD_Key_Event)
		return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

	return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
	if (MapMenuGUI_IsOpen())
	{
		MapMenu_MouseEvent(mstate);
		return; // Swallow game clicks while menu is open
	}

	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
	if (MapMenuGUI_IsOpen())
	{
		return; // Stop engine from locking / recentering cursor to center of screen
	}

	if (gExportfuncs.IN_Accumulate)
		gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (MapMenuGUI_IsOpen())
	{
		// While menu is active, DO NOT run client.dll's CreateMove because
		// client.dll IN_MouseMove calls SetCursorPos, locking cursor to screen center!
		if (cmd)
		{
			memset(cmd, 0, sizeof(*cmd));
			gEngfuncs.GetViewAngles(cmd->viewangles);
		}
		return;
	}

	if (gExportfuncs.CL_CreateMove)
		gExportfuncs.CL_CreateMove(frametime, cmd, active);

	MapMenu_CreateMove(frametime, cmd, active);
}
