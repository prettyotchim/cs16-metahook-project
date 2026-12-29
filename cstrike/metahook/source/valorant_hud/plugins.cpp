#include <metahook.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <com_model.h>
#include <usercmd.h>
#include <ref_params.h>
#include <r_studioint.h>
#include <studio.h>
#include <event_api.h>
#include <stdio.h>
#include <stdarg.h>
#include <GL/gl.h>
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif
#include "plugins.h"
#include "valorant_hud.h"
#include "valorant_gui.h"
#include "valorant_holo.h"
#include "valorant_radar.h"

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

static void ValorantEndScreen_ShutdownStudioHooks(void);

typedef void (*PFN_VH_EV_PlaySound_t)(int ent, float* origin, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch);
static PFN_VH_EV_PlaySound_t g_pfnVHOrigEVPlaySound = NULL;
static event_api_t* g_pVHHookedEventAPI = NULL;

static void VH_Hook_EV_PlaySound(int ent, float* origin, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch)
{
	ValorantRadar_OnFireSound(ent, origin, sample);
	if (g_pfnVHOrigEVPlaySound)
		g_pfnVHOrigEVPlaySound(ent, origin, channel, sample, volume, attenuation, fFlags, pitch);
}

static void VH_InstallEventHooks(void)
{
	if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlaySound && gEngfuncs.pEventAPI->EV_PlaySound != VH_Hook_EV_PlaySound)
	{
		DWORD oldProt = 0;
		if (VirtualProtect(gEngfuncs.pEventAPI, sizeof(event_api_t), PAGE_EXECUTE_READWRITE, &oldProt))
		{
			g_pVHHookedEventAPI = gEngfuncs.pEventAPI;
			g_pfnVHOrigEVPlaySound = gEngfuncs.pEventAPI->EV_PlaySound;
			gEngfuncs.pEventAPI->EV_PlaySound = VH_Hook_EV_PlaySound;
			VirtualProtect(gEngfuncs.pEventAPI, sizeof(event_api_t), oldProt, &oldProt);
		}
	}
}

static void VH_RemoveEventHooks(void)
{
	if (g_pVHHookedEventAPI && g_pfnVHOrigEVPlaySound)
	{
		if (g_pVHHookedEventAPI->EV_PlaySound == VH_Hook_EV_PlaySound)
		{
			DWORD oldProt = 0;
			if (VirtualProtect(g_pVHHookedEventAPI, sizeof(event_api_t), PAGE_EXECUTE_READWRITE, &oldProt))
			{
				g_pVHHookedEventAPI->EV_PlaySound = g_pfnVHOrigEVPlaySound;
				VirtualProtect(g_pVHHookedEventAPI, sizeof(event_api_t), oldProt, &oldProt);
			}
		}
		g_pVHHookedEventAPI = NULL;
		g_pfnVHOrigEVPlaySound = NULL;
	}
}

void IPluginsV4::Shutdown(void)
{
	VH_RemoveEventHooks();
	ValorantEndScreen_ShutdownStudioHooks();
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
	pExportFunc->HUD_GetStudioModelInterface = HUD_GetStudioModelInterface;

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
	VH_InstallEventHooks();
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

	bool bEndScreen = ValorantEndScreen_IsActive();
	static bool s_bHidIntermissionScores = false;
	if (bEndScreen)
	{
		if (hud_draw) hud_draw->value = 0.0f;
		if (intermission != 0 && !s_bHidIntermissionScores)
		{
			s_bHidIntermissionScores = true;
			if (gEngfuncs.pfnClientCmd)
				gEngfuncs.pfnClientCmd("-showscores\n");
		}
	}
	else
	{
		s_bHidIntermissionScores = false;
	}
	if (!bEndScreen && bCustomHud && bHideDef)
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

	int result = gExportfuncs.HUD_Redraw(time, bEndScreen ? 0 : intermission);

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
	if (ValorantGUI_IsOpen() || ValorantHUD_IsScoreboardCursorActive() || ValorantMapVote_IsCursorActive())
	{
		ValorantHUD_MouseEvent(mstate);
		return;
	}

	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
	if (ValorantGUI_IsOpen() || ValorantHUD_IsScoreboardCursorActive() || ValorantMapVote_IsCursorActive())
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
		ValorantHUD_UpdateMoveKeys(NULL);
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

	if (ValorantGUI_IsOpen() || ValorantHUD_IsScoreboardCursorActive() || ValorantMapVote_IsCursorActive())
	{
		ValorantHUD_UpdateMoveKeys(NULL);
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

	ValorantHUD_UpdateMoveKeys(cmd);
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

	if (pparams && !bEndScreen)
		ValorantHUD_UpdateSimVel(pparams->simvel);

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

// =========================================================================
// Studio Model Renderer hooks for zero-jitter CS2 End-of-Match bone emotes
// =========================================================================
typedef void (__attribute__((thiscall)) *VH_StudioDrawPoints_t)(void *pthis);

static engine_studio_api_t *g_pVHEngineStudio = NULL;
static r_studio_interface_t g_VHStudioHook = { 0 };
static int (*g_pfnVHOrigStudioDrawPlayer)(int flags, struct entity_state_s *pplayer) = NULL;
static VH_StudioDrawPoints_t g_pfnVHPrevStudioDrawPoints = NULL;
static void **g_ppvVHStudioDrawPointsSlot = NULL;
static int s_iVHActiveEndScreenSlot = -1;
static unsigned int s_uVHLoggedDrawPlayerMask = 0;
static unsigned int s_uVHLoggedDrawPointsMask = 0;
static int s_iVHLastLoggedLocalSeq = -1;
static float s_flVHLastFastPathBeforePause = -1.0f;

void ValorantEndScreen_ResetDebugLog(void)
{
	s_uVHLoggedDrawPlayerMask = 0;
	s_uVHLoggedDrawPointsMask = 0;
	FILE *f = fopen("cstrike/metahook/endscreen_debug.log", "w");
	if (!f) f = fopen("metahook/endscreen_debug.log", "w");
	if (f) { fprintf(f, "[VH] EndScreen started (log reset)\n"); fclose(f); }
}

static void VH_EndScreenLog(const char *fmt, ...)
{
	FILE *f = fopen("cstrike/metahook/endscreen_debug.log", "a");
	if (!f) f = fopen("metahook/endscreen_debug.log", "a");
	if (!f) return;
	va_list ap;
	va_start(ap, fmt);
	vfprintf(f, fmt, ap);
	va_end(ap);
	fprintf(f, "\n");
	fclose(f);
}

static void __attribute__((thiscall)) VH_Hook_StudioDrawPoints(void *pthis)
{
	if (!ValorantEndScreen_IsActive())
		ValorantHolo_CaptureFromStudioDrawPoints(pthis, g_pVHEngineStudio);

	if (s_iVHActiveEndScreenSlot >= 0 && ValorantEndScreen_IsActive() &&
	    g_pVHEngineStudio && g_pVHEngineStudio->StudioGetBoneTransform &&
	    pthis && !IsBadReadPtr(pthis, 0x50))
	{
		studiohdr_t *hdr = *(studiohdr_t **)((char *)pthis + 0x44);
		if (hdr && !IsBadReadPtr(hdr, sizeof(studiohdr_t)) &&
		    hdr->numbones >= 16 && hdr->numbones <= 128)
		{
			const char *hn = hdr->name;
			bool isAttachment = (hn && hn[0] && (strstr(hn, "p_") || strstr(hn, "w_") || strstr(hn, "v_")));
			if (isAttachment)
			{
				// Hide third-person weapon attachments during CS2 emotes!
				return;
			}

			float (*boneMat)[3][4] = (float (*)[3][4])g_pVHEngineStudio->StudioGetBoneTransform();
			float (*lightMat)[3][4] = g_pVHEngineStudio->StudioGetLightTransform
				? (float (*)[3][4])g_pVHEngineStudio->StudioGetLightTransform()
				: NULL;

			if (s_iVHActiveEndScreenSlot >= 0 && s_iVHActiveEndScreenSlot < 16 &&
			    !(s_uVHLoggedDrawPointsMask & (1u << s_iVHActiveEndScreenSlot)))
			{
				s_uVHLoggedDrawPointsMask |= (1u << s_iVHActiveEndScreenSlot);
				GLint curProg = 0, envMode = 0, texBind = 0;
				GLfloat curCol[4] = { 0 };
				glGetIntegerv(GL_CURRENT_PROGRAM, &curProg);
				glGetIntegerv(GL_TEXTURE_BINDING_2D, &texBind);
				glGetTexEnviv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, &envMode);
				glGetFloatv(GL_CURRENT_COLOR, curCol);
				int amb = -999;
				float shade = -999.0f, lc[3] = { -1, -1, -1 };
				BYTE *hwBase = (BYTE *)GetModuleHandleA("hw.dll");
				if (hwBase && !IsBadReadPtr(hwBase + 0x1223710, 12))
				{
					amb = *(int *)(hwBase + 0x121c06c);
					shade = *(float *)(hwBase + 0x121c068);
					memcpy(lc, hwBase + 0x1223710, sizeof(lc));
				}
				cl_entity_t *pEntDbg = *(cl_entity_t **)((char *)pthis + 0x30);
				int rMode = -1, rFx = -1, rAmt = -1, cMap = -1;
				unsigned char rCol[3] = { 0, 0, 0 };
				if (pEntDbg && !IsBadReadPtr(pEntDbg, sizeof(cl_entity_t)))
				{
					rMode = pEntDbg->curstate.rendermode;
					rFx = pEntDbg->curstate.renderfx;
					rAmt = pEntDbg->curstate.renderamt;
					cMap = pEntDbg->curstate.colormap;
					rCol[0] = pEntDbg->curstate.rendercolor.r;
					rCol[1] = pEntDbg->curstate.rendercolor.g;
					rCol[2] = pEntDbg->curstate.rendercolor.b;
				}
				VH_EndScreenLog(
					"[DrawPoints] slot=%d numbones=%d hdr='%s' fp=%.0f prog=%d tex2d=%d texBind=%d cull=%d light=%d blend=%d env=0x%x glCol=(%.2f,%.2f,%.2f,%.2f) amb=%d shade=%.1f lc=(%.2f,%.2f,%.2f) rMode=%d rFx=%d rAmt=%d rCol=(%u,%u,%u) cmap=%d bone0=(%.1f,%.1f,%.1f) err=0x%x",
					s_iVHActiveEndScreenSlot, hdr->numbones, hn ? hn : "NULL", s_flVHLastFastPathBeforePause,
					curProg, glIsEnabled(GL_TEXTURE_2D) ? 1 : 0, texBind, glIsEnabled(GL_CULL_FACE) ? 1 : 0,
					glIsEnabled(GL_LIGHTING) ? 1 : 0, glIsEnabled(GL_BLEND) ? 1 : 0, envMode,
					curCol[0], curCol[1], curCol[2], curCol[3],
					amb, shade, lc[0], lc[1], lc[2],
					rMode, rFx, rAmt, rCol[0], rCol[1], rCol[2], cMap,
					boneMat ? boneMat[0][0][3] : 0.0f, boneMat ? boneMat[0][1][3] : 0.0f, boneMat ? boneMat[0][2][3] : 0.0f,
					(unsigned)glGetError());
			}

			if (boneMat && !IsBadWritePtr(boneMat, hdr->numbones * sizeof(float[3][4])))
			{
				static float s_origBones[128][3][4];
				static float s_origLight[128][3][4];
				size_t bytes = (size_t)hdr->numbones * sizeof(float[3][4]);
				memcpy(s_origBones, boneMat, bytes);
				ValorantEndScreen_ApplyBoneEmote(s_iVHActiveEndScreenSlot, hdr, boneMat);

				bool copyLight = (lightMat && lightMat != boneMat && !IsBadWritePtr(lightMat, bytes));
				if (copyLight)
				{
					memcpy(s_origLight, lightMat, bytes);
					ValorantEndScreen_ApplyBoneEmote(s_iVHActiveEndScreenSlot, hdr, lightMat);
				}

				if (g_pfnVHPrevStudioDrawPoints)
					g_pfnVHPrevStudioDrawPoints(pthis);

				memcpy(boneMat, s_origBones, bytes);
				if (copyLight)
					memcpy(lightMat, s_origLight, bytes);
				return;
			}
		}
		else if (s_iVHActiveEndScreenSlot >= 0 && s_iVHActiveEndScreenSlot < 16 &&
		         !(s_uVHLoggedDrawPointsMask & (1u << s_iVHActiveEndScreenSlot)))
		{
			s_uVHLoggedDrawPointsMask |= (1u << s_iVHActiveEndScreenSlot);
			VH_EndScreenLog("[DrawPoints] hdr invalid or numbones out of range: hdr=%p numbones=%d",
				hdr, hdr ? hdr->numbones : -1);
		}
	}

	if (g_pfnVHPrevStudioDrawPoints)
		g_pfnVHPrevStudioDrawPoints(pthis);
}

static void VH_HookStudioRenderer(void)
{
	if (g_ppvVHStudioDrawPointsSlot)
		return;

	HMODULE hClient = GetModuleHandleA("client_orig.dll");
	if (!hClient)
		hClient = GetModuleHandleA("client.dll");
	if (!hClient)
		return;

	// Scan PE .text section for the exact verified g_StudioRenderer pattern (same as spec_xray):
	// A1 <p1> B9 <p2> 57 53 FF 50 64 (where p1 == p2 is &g_StudioRenderer)
	unsigned char *base = (unsigned char *)hClient;
	IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
	if (!dos || IsBadReadPtr(dos, sizeof(IMAGE_DOS_HEADER)) || dos->e_magic != IMAGE_DOS_SIGNATURE)
		return;
	IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
	if (!nt || IsBadReadPtr(nt, sizeof(IMAGE_NT_HEADERS)) || nt->Signature != IMAGE_NT_SIGNATURE)
		return;

	void *pRenderer = NULL;
	IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
	for (int s = 0; s < nt->FileHeader.NumberOfSections && !pRenderer; s++, sec++)
	{
		if (memcmp(sec->Name, ".text", 5) != 0)
			continue;
		unsigned char *start = base + sec->VirtualAddress;
		DWORD size = sec->Misc.VirtualSize;
		if (size < 32) continue;
		for (DWORD i = 0; i + 16 < size; i++)
		{
			if (start[i] == 0xA1 && start[i + 5] == 0xB9 &&
			    start[i + 10] == 0x57 && start[i + 11] == 0x53 &&
			    start[i + 12] == 0xFF && start[i + 13] == 0x50 && start[i + 14] == 0x64)
			{
				void *p1 = *(void **)&start[i + 1];
				void *p2 = *(void **)&start[i + 6];
				if (p1 == p2 && p1 != NULL && !IsBadReadPtr(p1, sizeof(void *)))
				{
					pRenderer = p1;
					break;
				}
			}
		}
	}

	if (!pRenderer)
		return;

	void **vtable = *(void ***)pRenderer;
	if (!vtable || IsBadReadPtr(vtable, 24 * sizeof(void *)))
		return;

	// Slot 18 (+0x48) is CStudioModelRenderer::StudioDrawPoints — chains cleanly with spec_xray!
	if (vtable[18] && vtable[18] != (void *)VH_Hook_StudioDrawPoints)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(&vtable[18], sizeof(void *), PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			g_pfnVHPrevStudioDrawPoints = (VH_StudioDrawPoints_t)vtable[18];
			vtable[18] = (void *)VH_Hook_StudioDrawPoints;
			g_ppvVHStudioDrawPointsSlot = &vtable[18];
			VirtualProtect(&vtable[18], sizeof(void *), oldProtect, &oldProtect);
			VH_EndScreenLog("[HookStudioRenderer] Hooked vtable[18]: pRenderer=%p prev=%p", pRenderer, g_pfnVHPrevStudioDrawPoints);
		}
	}
}

static void ValorantEndScreen_ShutdownStudioHooks(void)
{
	if (g_ppvVHStudioDrawPointsSlot && g_pfnVHPrevStudioDrawPoints)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_ppvVHStudioDrawPointsSlot, sizeof(void *), PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			*g_ppvVHStudioDrawPointsSlot = (void *)g_pfnVHPrevStudioDrawPoints;
			VirtualProtect(g_ppvVHStudioDrawPointsSlot, sizeof(void *), oldProtect, &oldProtect);
		}
		g_ppvVHStudioDrawPointsSlot = NULL;
		g_pfnVHPrevStudioDrawPoints = NULL;
	}
}

static int VH_Hook_StudioDrawPlayer(int flags, struct entity_state_s *pplayer)
{
	if (!g_pfnVHOrigStudioDrawPlayer)
		return 0;

	if (!ValorantEndScreen_IsActive() || !pplayer || !g_pVHEngineStudio || !g_pVHEngineStudio->GetCurrentEntity)
	{
		if (pplayer && g_pVHEngineStudio && g_pVHEngineStudio->GetCurrentEntity)
		{
			cl_entity_t *pEnt = g_pVHEngineStudio->GetCurrentEntity();
			cl_entity_t *pLoc = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
			if (pEnt && pLoc && pEnt->index == pLoc->index && pEnt->curstate.sequence != s_iVHLastLoggedLocalSeq)
			{
				s_iVHLastLoggedLocalSeq = pEnt->curstate.sequence;
				VH_EndScreenLog("[LocalTP] mdl='%s' seq=%d gait=%d ang0=%.2f curAng0=%.2f blend0=%u prevBlend0=%u",
					pEnt->model ? pEnt->model->name : "NULL",
					pEnt->curstate.sequence, pEnt->curstate.gaitsequence,
					pEnt->angles[0], pEnt->curstate.angles[0],
					(unsigned)pEnt->curstate.blending[0], (unsigned)pEnt->latched.prevblending[0]);
			}
		}
		return g_pfnVHOrigStudioDrawPlayer(flags, pplayer);
	}

	cl_entity_t *pCurEnt = g_pVHEngineStudio->GetCurrentEntity();
	int pIdx = pCurEnt ? pCurEnt->index : pplayer->number;
	int slotIdx = ValorantEndScreen_FindSlotByPlayerId(pIdx);
	if (slotIdx < 0)
		return g_pfnVHOrigStudioDrawPlayer(flags, pplayer);

	// Ensure StudioDrawPoints vtable hook is installed
	VH_HookStudioRenderer();

	// Pause csldr GPU studio_fastpath so vertices skin directly from our modified bonetransform!
	static cvar_t *s_pCvarFastPath = NULL;
	static bool s_bLookedUpFP = false;
	if (!s_bLookedUpFP)
	{
		s_bLookedUpFP = true;
		if (gEngfuncs.pfnGetCvarPointer)
			s_pCvarFastPath = gEngfuncs.pfnGetCvarPointer("studio_fastpath");
	}
	float savedFastPath = 0.0f;
	bool pausedFP = false;
	s_flVHLastFastPathBeforePause = s_pCvarFastPath ? s_pCvarFastPath->value : -1.0f;
	if (s_pCvarFastPath && s_pCvarFastPath->value != 0.0f)
	{
		savedFastPath = s_pCvarFastPath->value;
		s_pCvarFastPath->value = 0.0f;
		pausedFP = true;
	}

	if (slotIdx >= 0 && slotIdx < 16 && !(s_uVHLoggedDrawPlayerMask & (1u << slotIdx)))
	{
		s_uVHLoggedDrawPlayerMask |= (1u << slotIdx);
		const ValorantEndScreenSlot &sDbg = g_HUDState.endScreen.slots[slotIdx];
		VH_EndScreenLog("[DrawPlayer] slot=%d pIdx=%d mdl='%s' origOrg=(%.1f,%.1f,%.1f) slotOrg=(%.1f,%.1f,%.1f) fp=%.0f plrMode=%d plrFx=%d plrAmt=%d hookSlot=%p",
			slotIdx, pIdx,
			(pCurEnt && pCurEnt->model) ? pCurEnt->model->name : "NULL",
			pCurEnt ? pCurEnt->origin[0] : 0.0f, pCurEnt ? pCurEnt->origin[1] : 0.0f, pCurEnt ? pCurEnt->origin[2] : 0.0f,
			sDbg.origin[0], sDbg.origin[1], sDbg.origin[2] + 36.0f,
			s_flVHLastFastPathBeforePause,
			pplayer->rendermode, pplayer->renderfx, pplayer->renderamt, g_ppvVHStudioDrawPointsSlot);
	}

	// Save entity & state fields so we lock a 100% jitter-free standing idle1 base pose facing camera
	const ValorantEndScreenSlot &slot = g_HUDState.endScreen.slots[slotIdx];
	float yaw = 0.0f;
	ValorantEndScreen_GetSlotFacingYaw(slotIdx, yaw);
	float lockedOrg[3] = { slot.origin[0], slot.origin[1], slot.origin[2] + 36.0f };
	float lockedAng[3] = { 0.0f, yaw, 0.0f };

	cl_entity_t savedEnt;
	entity_state_t savedPlr;
	if (pCurEnt)
	{
		savedEnt = *pCurEnt;
		memcpy(pCurEnt->origin, lockedOrg, sizeof(lockedOrg));
		memcpy(pCurEnt->angles, lockedAng, sizeof(lockedAng));
		memcpy(pCurEnt->latched.prevorigin, lockedOrg, sizeof(lockedOrg));
		memcpy(pCurEnt->latched.prevangles, lockedAng, sizeof(lockedAng));
		memcpy(pCurEnt->curstate.origin, lockedOrg, sizeof(lockedOrg));
		memcpy(pCurEnt->curstate.angles, lockedAng, sizeof(lockedAng));
		pCurEnt->curstate.sequence = 1;
		pCurEnt->curstate.gaitsequence = 1;
		pCurEnt->curstate.frame = 0.0f;
		pCurEnt->curstate.framerate = 0.0f;
		pCurEnt->curstate.usehull = 0;
		pCurEnt->curstate.weaponmodel = 0; // Hide gun during emote!
		pCurEnt->latched.prevsequence = 1;
		pCurEnt->latched.prevframe = 0.0f;
		memset(pCurEnt->curstate.controller, 127, sizeof(pCurEnt->curstate.controller));
		memset(pCurEnt->curstate.blending, 127, sizeof(pCurEnt->curstate.blending));
		memset(pCurEnt->latched.prevcontroller, 127, sizeof(pCurEnt->latched.prevcontroller));
		memset(pCurEnt->latched.prevblending, 127, sizeof(pCurEnt->latched.prevblending));
	}

	savedPlr = *pplayer;
	memcpy(pplayer->origin, lockedOrg, sizeof(lockedOrg));
	memcpy(pplayer->angles, lockedAng, sizeof(lockedAng));
	pplayer->sequence = 1;
	pplayer->gaitsequence = 1;
	pplayer->frame = 0.0f;
	pplayer->framerate = 0.0f;
	pplayer->usehull = 0;
	pplayer->weaponmodel = 0;
	memset(pplayer->controller, 127, sizeof(pplayer->controller));
	memset(pplayer->blending, 127, sizeof(pplayer->blending));

	int prevSlot = s_iVHActiveEndScreenSlot;
	s_iVHActiveEndScreenSlot = slotIdx;
	int res = g_pfnVHOrigStudioDrawPlayer(flags, pplayer);
	s_iVHActiveEndScreenSlot = prevSlot;

	if (pausedFP && s_pCvarFastPath)
		s_pCvarFastPath->value = savedFastPath;

	*pplayer = savedPlr;
	if (pCurEnt)
		*pCurEnt = savedEnt;

	return res;
}

int HUD_GetStudioModelInterface(int version, struct r_studio_interface_s **ppinterface, struct engine_studio_api_s *pstudio)
{
	if (pstudio)
		g_pVHEngineStudio = pstudio;

	s_uVHLoggedDrawPlayerMask = 0;
	s_uVHLoggedDrawPointsMask = 0;
	// Reset debug log fresh each session
	{
		FILE *f = fopen("cstrike/metahook/endscreen_debug.log", "w");
		if (!f) f = fopen("metahook/endscreen_debug.log", "w");
		if (f) { fprintf(f, "[VH] HUD_GetStudioModelInterface called (pstudio=%p)\n", pstudio); fclose(f); }
	}

	int res = 0;
	if (gExportfuncs.HUD_GetStudioModelInterface)
		res = gExportfuncs.HUD_GetStudioModelInterface(version, ppinterface, pstudio);

	if (ppinterface && *ppinterface)
	{
		VH_HookStudioRenderer();
		memcpy(&g_VHStudioHook, *ppinterface, sizeof(r_studio_interface_t));
		g_pfnVHOrigStudioDrawPlayer = g_VHStudioHook.StudioDrawPlayer;
		VH_EndScreenLog("[HUD_GetStudioModelInterface] origDrawPlayer=%p hookSlot=%p",
			g_pfnVHOrigStudioDrawPlayer, g_ppvVHStudioDrawPointsSlot);
		if (g_pfnVHOrigStudioDrawPlayer)
		{
			g_VHStudioHook.StudioDrawPlayer = VH_Hook_StudioDrawPlayer;
			*ppinterface = &g_VHStudioHook;
		}
	}

	return res;
}
