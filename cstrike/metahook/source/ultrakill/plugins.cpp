#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#endif
#include <metahook.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include <entity_state.h>
#include <usercmd.h>
#include <string.h>

#include "hud_ultrakill.h"
#include "fx_ultrakill.h"

cl_exportfuncs_t gExportfuncs = {};
cl_enginefunc_t gEngfuncs = {};
mh_interface_t *g_pInterface = NULL;
metahook_api_t *g_pMetaHookAPI = NULL;
mh_enginesave_t *g_pMetaSave = NULL;

static const char *s_ukBuildSignature = "ULTRAKILL v1.0.0 [" __DATE__ " " __TIME__ "]";

static void Hook_HUD_Init(void) {
	if (gExportfuncs.HUD_Init) {
		gExportfuncs.HUD_Init();
	}
	UK_HudInit();
}

static int Hook_HUD_VidInit(void) {
	int res = 1;
	if (gExportfuncs.HUD_VidInit) {
		res = gExportfuncs.HUD_VidInit();
	}
	UK_HudVidInit();
	return res;
}

static int Hook_HUD_Redraw(float time, int intermission) {
	int res = 1;
	if (gExportfuncs.HUD_Redraw) {
		res = gExportfuncs.HUD_Redraw(time, intermission);
	}
	UK_HudRedraw(time, intermission);
	return res;
}

static int Hook_HUD_UpdateClientData(struct client_data_s *cdata, float flTime) {
	int res = 1;
	if (gExportfuncs.HUD_UpdateClientData) {
		res = gExportfuncs.HUD_UpdateClientData(cdata, flTime);
	}
	UK_HudUpdateClientData(cdata, flTime);
	return res;
}

static void Hook_HUD_Reset(void) {
	if (gExportfuncs.HUD_Reset) {
		gExportfuncs.HUD_Reset();
	}
	UK_HudReset();
}

static void Hook_HUD_PlayerMove(struct playermove_s *ppmove, qboolean server) {
	if (UK_HudPlayerMove(ppmove, server)) {
		return;
	}
	if (gExportfuncs.HUD_PlayerMove) {
		gExportfuncs.HUD_PlayerMove(ppmove, server);
	}
}

static void Hook_HUD_PlayerMoveInit(struct playermove_s *ppmove) {
	if (gExportfuncs.HUD_PlayerMoveInit) {
		gExportfuncs.HUD_PlayerMoveInit(ppmove);
	}
	UK_HudPlayerMoveInit(ppmove);
}

static void Hook_HUD_TxferPredictionData(
	struct entity_state_s *ps,
	const struct entity_state_s *pps,
	struct clientdata_s *pcd,
	const struct clientdata_s *ppcd,
	struct weapon_data_s *wd,
	const struct weapon_data_s *pwd)
{
	if (gExportfuncs.HUD_TxferPredictionData) {
		gExportfuncs.HUD_TxferPredictionData(ps, pps, pcd, ppcd, wd, pwd);
	}
	UK_HudTxferPredictionData(pcd, ppcd);
}

static void Hook_HUD_PostRunCmd(
	struct local_state_s *from,
	struct local_state_s *to,
	struct usercmd_s *cmd,
	int runfuncs,
	double time,
	unsigned int random_seed)
{
	if (gExportfuncs.HUD_PostRunCmd) {
		gExportfuncs.HUD_PostRunCmd(from, to, cmd, runfuncs, time, random_seed);
	}
	UK_HudPostRunCmd(from, to, cmd, runfuncs, time, random_seed);
}

static void Hook_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active) {
	if (gExportfuncs.CL_CreateMove) {
		gExportfuncs.CL_CreateMove(frametime, cmd, active);
	}
	UK_HudCreateMove(frametime, cmd, active);
}

static void Hook_V_CalcRefdef(struct ref_params_s *pparams) {
	if (gExportfuncs.V_CalcRefdef) {
		gExportfuncs.V_CalcRefdef(pparams);
	}
	UK_HudCalcRefdef(pparams);
}

static void Hook_HUD_DrawTransparentTriangles(void) {
	if (UK_IsEnabled()) {
		UK_FxDrawTransparentTriangles();
	}
	if (gExportfuncs.HUD_DrawTransparentTriangles) {
		gExportfuncs.HUD_DrawTransparentTriangles();
	}
}

static void Hook_HUD_Frame(double time) {
	if (gExportfuncs.HUD_Frame) {
		gExportfuncs.HUD_Frame(time);
	}
	UK_HudFrame(time);
}

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave) {
	g_pInterface = pInterface;
	g_pMetaHookAPI = pAPI;
	g_pMetaSave = pSave;
}

void IPluginsV4::Shutdown(void) {
	UK_HudShutdown();
}

void IPluginsV4::LoadEngine(cl_enginefunc_t *pEngineFuncs) {
	if (pEngineFuncs) {
		memcpy(&gEngfuncs, pEngineFuncs, sizeof(gEngfuncs));
	}
}

void IPluginsV4::LoadClient(cl_exportfuncs_t *pExportFuncs) {
	if (!pExportFuncs) return;
	memcpy(&gExportfuncs, pExportFuncs, sizeof(gExportfuncs));

	pExportFuncs->HUD_Init = Hook_HUD_Init;
	pExportFuncs->HUD_VidInit = Hook_HUD_VidInit;
	pExportFuncs->HUD_Redraw = Hook_HUD_Redraw;
	pExportFuncs->HUD_UpdateClientData = Hook_HUD_UpdateClientData;
	pExportFuncs->HUD_Reset = Hook_HUD_Reset;
	pExportFuncs->HUD_PlayerMove = Hook_HUD_PlayerMove;
	pExportFuncs->HUD_PlayerMoveInit = Hook_HUD_PlayerMoveInit;
	pExportFuncs->HUD_TxferPredictionData = Hook_HUD_TxferPredictionData;
	pExportFuncs->HUD_PostRunCmd = Hook_HUD_PostRunCmd;
	pExportFuncs->CL_CreateMove = Hook_CL_CreateMove;
	pExportFuncs->V_CalcRefdef = Hook_V_CalcRefdef;
	pExportFuncs->HUD_DrawTransparentTriangles = Hook_HUD_DrawTransparentTriangles;
	pExportFuncs->HUD_Frame = Hook_HUD_Frame;
}

void IPluginsV4::ExitGame(int iResult) {
	(void)iResult;
}

const char *IPluginsV4::GetVersion(void) {
	return s_ukBuildSignature;
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);
