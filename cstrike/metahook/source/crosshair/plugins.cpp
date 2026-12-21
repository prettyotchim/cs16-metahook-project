#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include "plugins.h"
#include "crosshair.h"
#include "crosshair_gui.h"

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t gEngfuncs = { 0 };
mh_interface_t* g_pInterface = NULL;
metahook_api_t* g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;

// Unique build signature to ensure fresh SHA256 hash on rebuilds (prevents Windows CodeIntegrity hash cache 0xc0e90002)
static const char* s_chBuildSignature = "Crosshair v2.1.2 [" __DATE__ " " __TIME__ "]";
volatile int g_chBuildID = 2006;

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave)
{
	g_pInterface = pInterface;
	g_pMetaHookAPI = pAPI;
	g_pMetaSave = pSave;
}

void IPluginsV4::Shutdown(void)
{
	Crosshair_Shutdown();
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
	pExportFunc->HUD_TxferPredictionData = HUD_TxferPredictionData;
	pExportFunc->HUD_Reset = HUD_Reset;
	pExportFunc->HUD_Key_Event = HUD_Key_Event;
	pExportFunc->IN_MouseEvent = HUD_IN_MouseEvent;
	pExportFunc->IN_Accumulate = HUD_IN_Accumulate;
	pExportFunc->CL_CreateMove = HUD_CL_CreateMove;
	pExportFunc->HUD_DirectorMessage = HUD_DirectorMessage;
	pExportFunc->V_CalcRefdef = HUD_V_CalcRefdef;
	pExportFunc->HUD_DrawTransparentTriangles = HUD_DrawTransparentTriangles;

	Crosshair_LoadClient();
}

void IPluginsV4::ExitGame(int iResult)
{
}

const char *IPluginsV4::GetVersion(void)
{
	return "1.4.0 [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

// HUD Hooks
void HUD_Init(void)
{
	gExportfuncs.HUD_Init();
	Crosshair_Init();
}

int HUD_VidInit(void)
{
	int result = gExportfuncs.HUD_VidInit();
	Crosshair_VidInit();
	return result;
}

int HUD_Redraw(float time, int intermission)
{
	Crosshair_PreRedraw(time, intermission);
	int result = gExportfuncs.HUD_Redraw(time, intermission);
	Crosshair_Redraw(time, intermission);
	return result;
}

int HUD_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	int result = gExportfuncs.HUD_UpdateClientData(cdata, flTime);
	Crosshair_UpdateClientData(cdata, flTime);
	return result;
}

void HUD_TxferPredictionData(struct entity_state_s *ps, const struct entity_state_s *pps, struct clientdata_s *pcd, const struct clientdata_s *ppcd, struct weapon_data_s *wd, const struct weapon_data_s *pwd)
{
	gExportfuncs.HUD_TxferPredictionData(ps, pps, pcd, ppcd, wd, pwd);
	Crosshair_TxferPredictionData(pcd);
}

void HUD_Reset(void)
{
	gExportfuncs.HUD_Reset();
	Crosshair_Reset();
	CrosshairGUI_Close();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
	int handled = Crosshair_KeyEvent(down, keynum, pszCurrentBinding);
	if (handled)
		return 0; // Handled / swallowed

	if (gExportfuncs.HUD_Key_Event)
		return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

	return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
	if (CrosshairGUI_IsOpen())
	{
		Crosshair_MouseEvent(mstate);
		return; // Swallow mouse click from game actions
	}

	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
	if (CrosshairGUI_IsOpen())
	{
		Crosshair_Accumulate();
		return; // Don't let engine accumulate mouse deltas into viewangles
	}

	if (gExportfuncs.IN_Accumulate)
		gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (CrosshairGUI_IsOpen())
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
}

void HUD_DirectorMessage(int iSize, void *pbuf)
{
	Crosshair_DirectorMessage(iSize, pbuf);

	// Forward to next plugin (e.g. valorant_hud.dll)
	if (gExportfuncs.HUD_DirectorMessage)
		gExportfuncs.HUD_DirectorMessage(iSize, pbuf);
}

void HUD_V_CalcRefdef(struct ref_params_s *pparams)
{
	Crosshair_PreCalcRefdef(pparams);

	if (gExportfuncs.V_CalcRefdef)
		gExportfuncs.V_CalcRefdef(pparams);

	Crosshair_V_CalcRefdef(pparams);
}

void HUD_DrawTransparentTriangles(void)
{
	if (gExportfuncs.HUD_DrawTransparentTriangles)
		gExportfuncs.HUD_DrawTransparentTriangles();

	Crosshair_DrawTransparentTriangles();
}


