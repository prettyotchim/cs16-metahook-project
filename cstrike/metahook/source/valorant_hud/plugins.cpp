#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include <ref_params.h>
#include "plugins.h"
#include "valorant_hud.h"
#include "valorant_gui.h"

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t gEngfuncs = { 0 };
mh_interface_t* g_pInterface = NULL;
metahook_api_t* g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;

// Unique build signature to ensure fresh SHA256 hash on rebuilds (prevents Windows CodeIntegrity hash cache 0xc0e90002)
static const char* s_vhBuildSignature = "ValorantHUD v2.1.1 [" __DATE__ " " __TIME__ "]";
volatile int g_vhBuildID = 1005;

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave)
{
	g_pInterface = pInterface;
	g_pMetaHookAPI = pAPI;
	g_pMetaSave = pSave;
}

void IPluginsV4::Shutdown(void)
{
	ValorantHUD_Shutdown();
}

static void (*g_pfnOrigFillRGBA)(int x, int y, int width, int height, int r, int g, int b, int a) = NULL;
static void (*g_pfnOrigFillRGBABlend)(int x, int y, int width, int height, int r, int g, int b, int a) = NULL;
static int g_iScreenWidth = 0;
static int g_iScreenHeight = 0;

static void My_FillRGBA(int x, int y, int width, int height, int r, int g, int b, int a)
{
	if (vh_enable && vh_enable->value > 0.0f && vh_hide_default && vh_hide_default->value > 0.0f)
	{
		// Suppress black spectator / cinema letterbox bars spanning across the screen
		if (r == 0 && g == 0 && b == 0)
		{
			if (g_iScreenWidth > 0 && width >= g_iScreenWidth - 10)
				return;
			if (width >= 600 && (y == 0 || (g_iScreenHeight > 0 && y + height >= g_iScreenHeight - 10)))
				return;
		}
	}
	if (g_pfnOrigFillRGBA)
		g_pfnOrigFillRGBA(x, y, width, height, r, g, b, a);
}

static void My_FillRGBABlend(int x, int y, int width, int height, int r, int g, int b, int a)
{
	if (vh_enable && vh_enable->value > 0.0f && vh_hide_default && vh_hide_default->value > 0.0f)
	{
		// Suppress black spectator / cinema letterbox bars spanning across the screen
		if (r == 0 && g == 0 && b == 0)
		{
			if (g_iScreenWidth > 0 && width >= g_iScreenWidth - 10)
				return;
			if (width >= 600 && (y == 0 || (g_iScreenHeight > 0 && y + height >= g_iScreenHeight - 10)))
				return;
		}
	}
	if (g_pfnOrigFillRGBABlend)
		g_pfnOrigFillRGBABlend(x, y, width, height, r, g, b, a);
}

void IPluginsV4::LoadEngine(cl_enginefunc_t *pEngfuncs)
{
	memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));

	if (pEngfuncs->pfnFillRGBA)
	{
		g_pfnOrigFillRGBA = pEngfuncs->pfnFillRGBA;
		pEngfuncs->pfnFillRGBA = My_FillRGBA;
	}
	if (pEngfuncs->pfnFillRGBABlend)
	{
		g_pfnOrigFillRGBABlend = pEngfuncs->pfnFillRGBABlend;
		pEngfuncs->pfnFillRGBABlend = My_FillRGBABlend;
	}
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
	pExportFunc->CL_IsThirdPerson = HUD_CL_IsThirdPerson;

	ValorantHUD_LoadClient();
}

void IPluginsV4::ExitGame(int iResult)
{
}

const char *IPluginsV4::GetVersion(void)
{
	return "1.0.6 [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

// HUD Hooks
void HUD_Init(void)
{
	gExportfuncs.HUD_Init();
	ValorantHUD_Init();
}

int HUD_VidInit(void)
{
	int result = gExportfuncs.HUD_VidInit();
	ValorantHUD_VidInit();

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	if (gEngfuncs.pfnGetScreenInfo)
	{
		gEngfuncs.pfnGetScreenInfo(&scrinfo);
		g_iScreenWidth = scrinfo.iWidth;
		g_iScreenHeight = scrinfo.iHeight;
	}

	return result;
}

int HUD_Redraw(float time, int intermission)
{
	float curTime = gEngfuncs.GetClientTime();
	if (g_flMenuCloseTime > 0.0f && curTime >= g_flMenuCloseTime)
	{
		g_bSideMenuOpen = false;
		g_flMenuCloseTime = 0.0f;
	}
	if (g_bSideMenuOpen && curTime > g_flMenuExpireTime)
	{
		g_bSideMenuOpen = false;
	}

	cvar_t *hud_draw = gEngfuncs.pfnGetCvarPointer("hud_draw");
	float origHudDraw = hud_draw ? hud_draw->value : 1.0f;

	bool bCustomHud = (vh_enable && vh_enable->value > 0.0f);
	bool bHideDef = (vh_hide_default && vh_hide_default->value > 0.0f);
	bool bMenuOverride = (vh_menu_override && vh_menu_override->value > 0.0f);

	if (ValorantEndScreen_IsActive())
	{
		if (hud_draw) hud_draw->value = 0.0f;
	}
	else if (bCustomHud && bHideDef)
	{
		bool bIsScoped = (g_HUDState.fov > 0.0f && g_HUDState.fov < 85.0f);

		if (bMenuOverride && g_bSideMenuOpen)
		{
			// Side mod menu (AMXX, CSDM gun menu) is active -> let client.dll draw with hud_draw = 1!
			if (hud_draw) hud_draw->value = 1.0f;
		}
		else if (!g_HUDState.isAlive)
		{
			// Hide default HUD sprites while still letting client.dll render VGUI2 menus (team selection, spectator UI)
			if (hud_draw) hud_draw->value = 0.0f;
		}
		else if (bIsScoped)
		{
			// Player is scoped with sniper rifle (AWP, Scout, G3SG1, SG550) -> must let client.dll draw scope sprite & lines!
			if (hud_draw) hud_draw->value = 1.0f;
		}
		else
		{
			// Normal gameplay -> hide default CS 1.6 health/armor/ammo/money!
			if (hud_draw) hud_draw->value = 0.0f;
		}
	}

	int result = gExportfuncs.HUD_Redraw(time, intermission);

	if (hud_draw)
		hud_draw->value = origHudDraw;

	ValorantHUD_Redraw(time, intermission);
	return result;
}

int HUD_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	int result = gExportfuncs.HUD_UpdateClientData(cdata, flTime);
	ValorantHUD_UpdateClientData(cdata, flTime);
	return result;
}

void HUD_TxferPredictionData(struct entity_state_s *ps, const struct entity_state_s *pps, struct clientdata_s *pcd, const struct clientdata_s *ppcd, struct weapon_data_s *wd, const struct weapon_data_s *pwd)
{
	gExportfuncs.HUD_TxferPredictionData(ps, pps, pcd, ppcd, wd, pwd);
	ValorantHUD_TxferPredictionData(pcd);
}

void HUD_Reset(void)
{
	gExportfuncs.HUD_Reset();
	ValorantHUD_Reset();
	ValorantGUI_Close();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
	int handled = ValorantHUD_KeyEvent(down, keynum, pszCurrentBinding);
	if (handled)
		return 0; // Handled / swallowed for GUI menu

	if (gExportfuncs.HUD_Key_Event)
		return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

	return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
	if (ValorantGUI_IsOpen() || ValorantHUD_IsScoreboardCursorActive())
	{
		ValorantHUD_MouseEvent(mstate);
		return;
	}

	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
	if (ValorantGUI_IsOpen() || ValorantHUD_IsScoreboardCursorActive())
	{
		ValorantHUD_Accumulate();
		return;
	}

	if (gExportfuncs.IN_Accumulate)
		gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (ValorantEndScreen_IsActive())
	{
		if (cmd)
		{
			memset(cmd, 0, sizeof(*cmd));
			float look[3] = { 0 };
			if (ValorantEndScreen_GetLocalLookAngles(look))
			{
				cmd->viewangles[0] = look[0];
				cmd->viewangles[1] = look[1];
				cmd->viewangles[2] = look[2];
			}
			else
			{
				gEngfuncs.GetViewAngles(cmd->viewangles);
			}
		}
		return;
	}

	if (ValorantGUI_IsOpen() || ValorantHUD_IsScoreboardCursorActive())
	{
		// While menu/scoreboard is active, DO NOT run client.dll's CreateMove because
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
	ValorantHUD_DirectorMessage(iSize, pbuf);

	if (gExportfuncs.HUD_DirectorMessage)
		gExportfuncs.HUD_DirectorMessage(iSize, pbuf);
}

static int *g_pClientCamThirdPerson = NULL;

static void EnsureClientCamThirdPersonPtr(void)
{
	if (g_pClientCamThirdPerson)
		return;

	if (gExportfuncs.CL_IsThirdPerson)
	{
		const unsigned char *code = (const unsigned char *)gExportfuncs.CL_IsThirdPerson;
		if (!IsBadReadPtr(code, 32))
		{
			for (int i = 0; i < 24; i++)
			{
				if (code[i] == 0x83 && code[i + 1] == 0x3D && code[i + 6] == 0x00)
				{
					int *pVar = *(int **)&code[i + 2];
					if (pVar && !IsBadReadPtr(pVar, sizeof(int)))
					{
						g_pClientCamThirdPerson = pVar;
						return;
					}
				}
			}
		}
	}

	if (gExportfuncs.CAM_Think)
	{
		const unsigned char *code = (const unsigned char *)gExportfuncs.CAM_Think;
		if (!IsBadReadPtr(code, 64))
		{
			for (int i = 0; i < 48; i++)
			{
				if (code[i] == 0x83 && code[i + 1] == 0x3D && code[i + 6] == 0x00)
				{
					int *pVar = *(int **)&code[i + 2];
					if (pVar && !IsBadReadPtr(pVar, sizeof(int)))
					{
						g_pClientCamThirdPerson = pVar;
						return;
					}
				}
			}
		}
	}

	HMODULE hClient = GetModuleHandleA("client.dll");
	if (!hClient)
		hClient = GetModuleHandleA("client_orig.dll");
	if (hClient)
	{
		int *pVar = (int *)((char *)hClient + 0x1275b4);
		if (pVar && !IsBadReadPtr(pVar, sizeof(int)))
		{
			g_pClientCamThirdPerson = pVar;
			return;
		}
	}
}

void HUD_V_CalcRefdef(struct ref_params_s *pparams)
{
	bool bEndScreen = ValorantEndScreen_IsActive();
	if (bEndScreen)
	{
		EnsureClientCamThirdPersonPtr();
		if (g_pClientCamThirdPerson && !IsBadWritePtr(g_pClientCamThirdPerson, sizeof(int)))
			*g_pClientCamThirdPerson = 1;
	}

	if (gExportfuncs.V_CalcRefdef)
		gExportfuncs.V_CalcRefdef(pparams);

	if (bEndScreen)
	{
		EnsureClientCamThirdPersonPtr();
		if (g_pClientCamThirdPerson && !IsBadWritePtr(g_pClientCamThirdPerson, sizeof(int)))
			*g_pClientCamThirdPerson = 1;
		ValorantEndScreen_CalcRefdef(pparams);
	}
}

int HUD_CL_IsThirdPerson(void)
{
	if (ValorantEndScreen_IsActive())
	{
		EnsureClientCamThirdPersonPtr();
		if (g_pClientCamThirdPerson && !IsBadWritePtr(g_pClientCamThirdPerson, sizeof(int)))
			*g_pClientCamThirdPerson = 1;
		return 1;
	}

	if (gExportfuncs.CL_IsThirdPerson)
		return gExportfuncs.CL_IsThirdPerson();

	return 0;
}
