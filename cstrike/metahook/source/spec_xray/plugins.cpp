#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include "plugins.h"
#include "spec_xray.h"
#include "spec_xray_gui.h"
#include "zeus_fx.h"
#include <GL/gl.h>

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t gEngfuncs = { 0 };
mh_interface_t* g_pInterface = NULL;
metahook_api_t* g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;
struct engine_studio_api_s* g_pEngineStudio = NULL;
struct r_studio_interface_s* g_pStudioAPI = NULL;

void StudioRenderer_Shutdown(void);
void HUD_DirectorMessage(int iSize, void *pbuf);

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave)
{
	g_pInterface = pInterface;
	g_pMetaHookAPI = pAPI;
	g_pMetaSave = pSave;
}

void IPluginsV4::Shutdown(void)
{
	StudioRenderer_Shutdown();
	SpecXRay_Shutdown();
	SpecXRayGUI_Shutdown();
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
	pExportFunc->HUD_AddEntity = HUD_AddEntity;
	pExportFunc->HUD_TxferPredictionData = HUD_TxferPredictionData;
	pExportFunc->HUD_Reset = HUD_Reset;
	pExportFunc->HUD_Key_Event = HUD_Key_Event;
	pExportFunc->IN_MouseEvent = HUD_IN_MouseEvent;
	pExportFunc->IN_Accumulate = HUD_IN_Accumulate;
	pExportFunc->CL_CreateMove = HUD_CL_CreateMove;
	pExportFunc->CL_IsThirdPerson = HUD_CL_IsThirdPerson;
	pExportFunc->CL_CameraOffset = HUD_CL_CameraOffset;
	pExportFunc->V_CalcRefdef = HUD_V_CalcRefdef;
	pExportFunc->CAM_Think = HUD_CAM_Think;
	pExportFunc->HUD_DrawTransparentTriangles = HUD_DrawTransparentTriangles;
	pExportFunc->HUD_GetStudioModelInterface = HUD_GetStudioModelInterface;
	pExportFunc->HUD_DirectorMessage = HUD_DirectorMessage;
}

void IPluginsV4::ExitGame(int iResult)
{
}

const char *IPluginsV4::GetVersion(void)
{
	return "2.7.1 [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

static int *g_pClientCamThirdPerson = NULL;

static void EnsureClientCamThirdPersonPtr(void)
{
	if (g_pClientCamThirdPerson)
		return;

	// Method 1: Inspect gExportfuncs.CL_IsThirdPerson (exact instruction in CS 1.6 client_orig.dll: 83 3d [ptr] 00)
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

	// Method 2: Inspect gExportfuncs.CAM_Think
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

	// Method 3: Relative offset in client module if base is known (RVA 0x1275b4 in client_orig.dll)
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

static inline void SyncClientThirdPersonState(void)
{
	EnsureClientCamThirdPersonPtr();
	if (SpecXRay_IsValidUserPtr(g_pClientCamThirdPerson))
	{
		*g_pClientCamThirdPerson = SpecXRay_IsThirdPersonActive() ? 1 : 0;
	}
}

// HUD Hooks
void HUD_Init(void)
{
	EnsureClientCamThirdPersonPtr();
	if (gExportfuncs.HUD_Init)
		gExportfuncs.HUD_Init();
	SpecXRay_Init();
	SpecXRayGUI_Init();
	SpecXRayGUI_LoadConfig();
}

int HUD_VidInit(void)
{
	int result = 1;
	if (gExportfuncs.HUD_VidInit)
		result = gExportfuncs.HUD_VidInit();
	SpecXRay_VidInit();
	SpecXRayGUI_VidInit();
	SpecXRayGUI_LoadConfig();
	return result;
}

int HUD_Redraw(float time, int intermission)
{
	SyncClientThirdPersonState();

	int result = 1;
	if (gExportfuncs.HUD_Redraw)
		result = gExportfuncs.HUD_Redraw(time, intermission);

	// Render X-Ray in-game visuals
	SpecXRay_Redraw(time, intermission);

	// Render In-Game ImGui Configuration GUI (if open)
	SpecXRayGUI_Render(time);

	// Advance skeleton and occlusion frame counter deterministically once per rendered frame
	SpecXRay_EndFrame();

	return result;
}

int HUD_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	SyncClientThirdPersonState();

	int result = 1;
	if (gExportfuncs.HUD_UpdateClientData)
		result = gExportfuncs.HUD_UpdateClientData(cdata, flTime);
	SpecXRay_UpdateClientData(cdata, flTime);
	return result;
}

void HUD_TxferPredictionData(struct entity_state_s *ps, const struct entity_state_s *pps, struct clientdata_s *pcd, const struct clientdata_s *ppcd, struct weapon_data_s *wd, const struct weapon_data_s *pwd)
{
	if (gExportfuncs.HUD_TxferPredictionData)
		gExportfuncs.HUD_TxferPredictionData(ps, pps, pcd, ppcd, wd, pwd);
	SpecXRay_TxferPredictionData(pcd);
}

void HUD_Reset(void)
{
	SyncClientThirdPersonState();

	if (gExportfuncs.HUD_Reset)
		gExportfuncs.HUD_Reset();
	SpecXRay_Reset();
	SpecXRayGUI_Close();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
	// Check GUI hotkeys first
	int guiHandled = SpecXRayGUI_KeyEvent(down, keynum, pszCurrentBinding);
	if (guiHandled)
		return 0;

	// Do NOT trigger or swallow spec_tp_key / X-Ray hotkeys while Master Menu is open or capturing binds
	static cvar_t *s_pCvarMenuOpen = NULL;
	if (!s_pCvarMenuOpen && gEngfuncs.pfnGetCvarPointer)
		s_pCvarMenuOpen = gEngfuncs.pfnGetCvarPointer("mm_menu_open");
	if (s_pCvarMenuOpen && s_pCvarMenuOpen->value > 0.5f)
	{
		if (gExportfuncs.HUD_Key_Event)
			return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);
		return 1;
	}

	// Check X-Ray quick toggle key
	int handled = SpecXRay_KeyEvent(down, keynum, pszCurrentBinding);
	if (handled)
		return 0;

	if (gExportfuncs.HUD_Key_Event)
		return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

	return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
	if (SpecXRayGUI_IsOpen())
	{
		SpecXRayGUI_MouseEvent(mstate);
		return;
	}

	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
	if (SpecXRayGUI_IsOpen())
	{
		SpecXRayGUI_Accumulate();
		return;
	}

	if (gExportfuncs.IN_Accumulate)
		gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	SyncClientThirdPersonState();

	if (SpecXRayGUI_IsOpen())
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

	SpecXRay_CL_CreateMove(frametime, cmd, active);
}

int HUD_CL_IsThirdPerson(void)
{
	SyncClientThirdPersonState();

	if (SpecXRay_IsThirdPersonActive())
		return 1;

	if (gExportfuncs.CL_IsThirdPerson)
		return gExportfuncs.CL_IsThirdPerson();

	return 0;
}

void HUD_CL_CameraOffset(float *ofs)
{
	SyncClientThirdPersonState();

	if (SpecXRay_IsThirdPersonActive())
	{
		if (ofs)
		{
			ofs[0] = 0.0f;
			ofs[1] = 0.0f;
			ofs[2] = 0.0f;
		}
		return;
	}

	if (gExportfuncs.CL_CameraOffset)
		gExportfuncs.CL_CameraOffset(ofs);
}

void HUD_V_CalcRefdef(struct ref_params_s *pparams)
{
	SyncClientThirdPersonState();

	if (gExportfuncs.V_CalcRefdef)
		gExportfuncs.V_CalcRefdef(pparams);

	SpecXRay_V_CalcRefdef(pparams);
}

void HUD_CAM_Think(void)
{
	if (SpecXRay_IsThirdPersonActive())
	{
		SyncClientThirdPersonState();
		return;
	}

	if (gExportfuncs.CAM_Think)
		gExportfuncs.CAM_Think();
}

void HUD_DirectorMessage(int iSize, void *pbuf)
{
	SpecXRay_DirectorMessage(iSize, pbuf);

	if (gExportfuncs.HUD_DirectorMessage)
		gExportfuncs.HUD_DirectorMessage(iSize, pbuf);
}

void HUD_DrawTransparentTriangles(void)
{
	// Capture clean 3D OpenGL ModelView*Projection matrix once per frame for zero-overhead WorldToScreen
	SpecXRay_CaptureViewProjMatrix();
	ZeusFX_Draw3D();

	if (gExportfuncs.HUD_DrawTransparentTriangles)
		gExportfuncs.HUD_DrawTransparentTriangles();
}

#include <r_studioint.h>
#include <cl_entity.h>
#include <com_model.h>

#include <studio.h>

int HUD_AddEntity(int type, struct cl_entity_s *ent, const char *modelname)
{
	int result = 0;
	if (gExportfuncs.HUD_AddEntity)
		result = gExportfuncs.HUD_AddEntity(type, ent, modelname);

	if (type == 1 /*ET_PLAYER*/ && ent)
	{
		cl_entity_t *pLocal = SafeGetLocalPlayer();
		if (ent == pLocal)
		{
			if (SpecXRay_IsThirdPersonActive())
			{
				return 1; // Force engine to draw the local player in third person
			}
		}
		else
		{
			// Force other player entities into the visible render list when X-Ray + PVS bypass,
			// Kill-Pulse WH, VIP Bounty Target, or Escalation Spawn Box is active, even when spec_xray == 0 and spec_xray_unblock_pvs == 0!
			bool bIsBounty  = SpecXRay_IsBountyTarget(ent->index);
			bool bIsPulse   = SpecXRay_IsKillPulseActive();
			bool bIsEscaBox = SpecXRay_IsEscaBoxTarget(ent->index);
			if (bIsBounty || bIsPulse || bIsEscaBox)
			{
				if (SpecXRay_IsPlayerAliveAndFresh(ent->index, ent, true))
				{
					return 1;
				}
			}

			bool bAllowPvsBypass = (!spec_xray_unblock_pvs || spec_xray_unblock_pvs->value > 0.0f);
			bool bEndScreenKeepPvs = SpecXRay_IsEndScreenActive() && (spec_xray && spec_xray->value > 0.0f);
			if (bAllowPvsBypass && (SpecXRay_IsActive() || bEndScreenKeepPvs || (spec_xray_glow && spec_xray_glow->value > 0.0f)) &&
			    SpecXRay_IsPlayerAliveAndFresh(ent->index, ent, true))
			{
				return 1;
			}
		}
	}

	return result;
}

static r_studio_interface_t g_StudioInterfaceHook;
static int (*g_pfnStudioDrawPlayer)(int flags, struct entity_state_s *pplayer) = NULL;
static int (*g_pfnStudioDrawModel)(int flags) = NULL;

typedef void (__attribute__((thiscall)) *StudioSaveBones_t)(void *pthis);
static StudioSaveBones_t g_pfnStudioSaveBones = NULL;
static void **g_ppvStudioSaveBonesSlot = NULL;

typedef void (__attribute__((thiscall)) *StudioDrawPoints_t)(void *pthis);
static StudioDrawPoints_t g_pfnStudioDrawPoints = NULL;
static void **g_ppvStudioDrawPointsSlot = NULL;
static void __attribute__((thiscall)) Hook_StudioDrawPoints(void *pthis);

static int  (*g_pfnGetForceFaceFlags)(void) = NULL;
static void (*g_pfnStudioSetupModel)(int bodypart, void **ppbodypart, void **ppsubmodel) = NULL;
static void (*g_pfnSetRenderModel)(struct model_s *model) = NULL;
static void (*g_pfnStudioSetHeader)(void *header) = NULL;
static void (*g_pfnSetupRenderer)(int rendermode) = NULL;
static void (*g_pfnRestoreRenderer)(void) = NULL;
static void (*g_pfnGL_SetRenderMode)(int mode) = NULL;
static void (*g_pfnGL_StudioDrawShadow)(void) = NULL;
static void (*g_pfnStudioRenderShadow)(int iSprite, float *p1, float *p2, float *p3, float *p4) = NULL;

static struct model_s *g_pCurrentRenderModel = NULL;
static studiohdr_t *g_pCurrentStudioHeader = NULL;
static int g_CurrentDrawingPlayer = 0;
static bool g_PlayerCapturedThisDraw[33] = { false };

static void CheckAndCapturePlayerBones(studiohdr_t *hdr, cl_entity_t *pEntOverride = NULL)
{
	cl_entity_t *pCurEnt = pEntOverride;
	if (!pCurEnt && g_pEngineStudio && g_pEngineStudio->GetCurrentEntity)
		pCurEnt = g_pEngineStudio->GetCurrentEntity();

	int playerIndex = g_CurrentDrawingPlayer;
	if (pCurEnt && pCurEnt->index >= 1 && pCurEnt->index <= 32)
	{
		playerIndex = pCurEnt->index;
		g_CurrentDrawingPlayer = playerIndex;
	}

	if (playerIndex < 1 || playerIndex > 32)
		return;

	if (!pCurEnt || pCurEnt->index != playerIndex)
	{
		pCurEnt = gEngfuncs.GetEntityByIndex(playerIndex);
	}

	if (!pCurEnt || pCurEnt->index < 1 || pCurEnt->index > 32)
		return;

	if (g_PlayerCapturedThisDraw[playerIndex])
		return;

	if (!hdr && pCurEnt->model && g_pEngineStudio && g_pEngineStudio->Mod_Extradata)
	{
		hdr = (studiohdr_t *)g_pEngineStudio->Mod_Extradata(pCurEnt->model);
	}

	if (!hdr || hdr->numbones < 20)
		return;

	const char *hdrName = hdr->name;
	if (hdrName && hdrName[0])
	{
		if (hdrName[0] == 'p' && hdrName[1] == '_') return;
		if (strstr(hdrName, "p_") || strstr(hdrName, "shield") || strstr(hdrName, "w_") || strstr(hdrName, "v_"))
			return;
	}

	if (!g_pEngineStudio || !g_pEngineStudio->StudioGetBoneTransform)
		return;

	if (!SpecXRay_ShouldCaptureBonesForPlayer(playerIndex, pCurEnt))
		return;

	SpecXRay_CapturePlayerBones(playerIndex, pCurEnt, hdr);
	g_PlayerCapturedThisDraw[playerIndex] = true;
}

static void __attribute__((thiscall)) Hook_StudioSaveBones(void *pthis)
{
	if (g_pfnStudioSaveBones)
	{
		g_pfnStudioSaveBones(pthis);
	}

	if (SpecXRay_IsValidUserPtr(pthis))
	{
		// In GoldSrc CStudioModelRenderer:
		// *(cl_entity_t **)((char *)pthis + 0x30) is m_pCurrentEntity
		// *(studiohdr_t **)((char *)pthis + 0x44) is m_pStudioHeader
		cl_entity_t *pEnt = *(cl_entity_t **)((char *)pthis + 0x30);
		studiohdr_t *hdr = *(studiohdr_t **)((char *)pthis + 0x44);

		// STRICT CHECK: Only process valid player models [1..32]
		// Never allow dropped weapons, viewmodels, or world entities to touch player bone caches
		if (!SpecXRay_IsValidUserPtr(pEnt) || pEnt->index < 1 || pEnt->index > 32)
			return;

		int pIdx = pEnt->index;
		g_CurrentDrawingPlayer = pIdx;

		if (!g_PlayerCapturedThisDraw[pIdx])
		{
			CheckAndCapturePlayerBones(hdr ? hdr : g_pCurrentStudioHeader, pEnt);
		}
	}
}

static void HookStudioRenderer(void *pfnDrawPlayer)
{
	if (!pfnDrawPlayer)
		return;

	// Search for g_StudioRenderer pointer pattern in StudioDrawPlayer code
	// Pattern in client_orig.dll: A1 <p1> B9 <p2> 57 53 FF 50 64 (where p1 == p2 is g_StudioRenderer)
	const unsigned char *code = (const unsigned char *)pfnDrawPlayer;
	void *pRenderer = NULL;

	for (int i = 0; i < 1500; i++)
	{
		if (IsBadReadPtr(&code[i], 16))
			break;

		if (code[i] == 0xA1 && code[i + 5] == 0xB9)
		{
			void *p1 = *(void **)&code[i + 1];
			void *p2 = *(void **)&code[i + 6];

			if (p1 == p2 && p1 != NULL)
			{
				if (code[i + 10] == 0x57 && code[i + 11] == 0x53 &&
				    code[i + 12] == 0xFF && code[i + 13] == 0x50 && code[i + 14] == 0x64)
				{
					pRenderer = p1;
					break;
				}
				else if (!pRenderer)
				{
					pRenderer = p1;
				}
			}
		}
	}

	if (pRenderer && !IsBadReadPtr(pRenderer, sizeof(void *)))
	{
		void **vtable = *(void ***)pRenderer;
		if (vtable && !IsBadReadPtr(vtable, 30 * sizeof(void *)))
		{
			// Slot 8 (+0x20) is CStudioModelRenderer::StudioSaveBones
			if (vtable[8] && vtable[8] != (void *)Hook_StudioSaveBones)
			{
				DWORD oldProtect = 0;
				if (VirtualProtect(&vtable[8], sizeof(void *), PAGE_EXECUTE_READWRITE, &oldProtect))
				{
					g_pfnStudioSaveBones = (StudioSaveBones_t)vtable[8];
					vtable[8] = (void *)Hook_StudioSaveBones;
					g_ppvStudioSaveBonesSlot = &vtable[8];
					VirtualProtect(&vtable[8], sizeof(void *), oldProtect, &oldProtect);
				}
			}

			// Slot 18 (+0x48) is CStudioModelRenderer::StudioDrawPoints
			if (vtable[18] && vtable[18] != (void *)Hook_StudioDrawPoints)
			{
				DWORD oldProtect = 0;
				if (VirtualProtect(&vtable[18], sizeof(void *), PAGE_EXECUTE_READWRITE, &oldProtect))
				{
					g_pfnStudioDrawPoints = (StudioDrawPoints_t)vtable[18];
					vtable[18] = (void *)Hook_StudioDrawPoints;
					g_ppvStudioDrawPointsSlot = &vtable[18];
					VirtualProtect(&vtable[18], sizeof(void *), oldProtect, &oldProtect);
				}
			}
		}
	}
}

void StudioRenderer_Shutdown(void)
{
	if (g_ppvStudioSaveBonesSlot && g_pfnStudioSaveBones)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_ppvStudioSaveBonesSlot, sizeof(void *), PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			*g_ppvStudioSaveBonesSlot = (void *)g_pfnStudioSaveBones;
			VirtualProtect(g_ppvStudioSaveBonesSlot, sizeof(void *), oldProtect, &oldProtect);
		}
		g_ppvStudioSaveBonesSlot = NULL;
		g_pfnStudioSaveBones = NULL;
	}

	if (g_ppvStudioDrawPointsSlot && g_pfnStudioDrawPoints)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_ppvStudioDrawPointsSlot, sizeof(void *), PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			*g_ppvStudioDrawPointsSlot = (void *)g_pfnStudioDrawPoints;
			VirtualProtect(g_ppvStudioDrawPointsSlot, sizeof(void *), oldProtect, &oldProtect);
		}
		g_ppvStudioDrawPointsSlot = NULL;
		g_pfnStudioDrawPoints = NULL;
	}

	if (g_pEngineStudio)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_pEngineStudio, sizeof(engine_studio_api_t), PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			if (g_pfnSetupRenderer)
				g_pEngineStudio->SetupRenderer = g_pfnSetupRenderer;
			if (g_pfnRestoreRenderer)
				g_pEngineStudio->RestoreRenderer = g_pfnRestoreRenderer;
			if (g_pfnGL_SetRenderMode)
				g_pEngineStudio->GL_SetRenderMode = g_pfnGL_SetRenderMode;
			if (g_pfnGL_StudioDrawShadow)
				g_pEngineStudio->GL_StudioDrawShadow = g_pfnGL_StudioDrawShadow;
			if (g_pfnStudioRenderShadow)
				g_pEngineStudio->StudioRenderShadow = g_pfnStudioRenderShadow;
			VirtualProtect(g_pEngineStudio, sizeof(engine_studio_api_t), oldProtect, &oldProtect);
		}
		g_pfnSetupRenderer = NULL;
		g_pfnRestoreRenderer = NULL;
		g_pfnGL_SetRenderMode = NULL;
		g_pfnGL_StudioDrawShadow = NULL;
		g_pfnStudioRenderShadow = NULL;
	}
}

static void Hook_SetRenderModel(struct model_s *model)
{
	g_pCurrentRenderModel = model;
	if (g_pfnSetRenderModel)
		g_pfnSetRenderModel(model);
}

static void Hook_StudioSetHeader(void *header)
{
	g_pCurrentStudioHeader = (studiohdr_t *)header;
	if (g_pfnStudioSetHeader)
		g_pfnStudioSetHeader(header);
}

static void Hook_StudioSetupModel(int bodypart, void **ppbodypart, void **ppsubmodel)
{
	if (g_pfnStudioSetupModel)
		g_pfnStudioSetupModel(bodypart, ppbodypart, ppsubmodel);

	if (g_CurrentDrawingPlayer >= 1 && g_CurrentDrawingPlayer <= 32 && !g_PlayerCapturedThisDraw[g_CurrentDrawingPlayer])
	{
		CheckAndCapturePlayerBones(g_pCurrentStudioHeader);
	}
}

static int Hook_GetForceFaceFlags(void)
{
	if (g_CurrentDrawingPlayer >= 1 && g_CurrentDrawingPlayer <= 32 && !g_PlayerCapturedThisDraw[g_CurrentDrawingPlayer])
	{
		CheckAndCapturePlayerBones(g_pCurrentStudioHeader);
	}

	if (g_pfnGetForceFaceFlags)
		return g_pfnGetForceFaceFlags();

	return 0;
}

#ifndef GL_COMBINE
#define GL_COMBINE 0x8570
#endif
#ifndef GL_COMBINE_RGB
#define GL_COMBINE_RGB 0x8571
#endif
#ifndef GL_COMBINE_ALPHA
#define GL_COMBINE_ALPHA 0x8572
#endif
#ifndef GL_SOURCE0_RGB
#define GL_SOURCE0_RGB 0x8580
#endif
#ifndef GL_SOURCE0_ALPHA
#define GL_SOURCE0_ALPHA 0x8588
#endif
#ifndef GL_OPERAND0_RGB
#define GL_OPERAND0_RGB 0x8590
#endif
#ifndef GL_OPERAND0_ALPHA
#define GL_OPERAND0_ALPHA 0x8598
#endif
#ifndef GL_CONSTANT
#define GL_CONSTANT 0x8576
#endif

void SpecXRay_DrawPlayerModelGlow(int playerIndex, int flags, struct entity_state_s *pplayer)
{
	(void)playerIndex; (void)flags; (void)pplayer;
}

static bool s_bInGlowDraw = false;
static bool s_bSkipHiddenMesh = false;

static void Hook_SetupRenderer(int rendermode)
{
	if (s_bInGlowDraw || s_bSkipHiddenMesh)
		return;

	if (g_pfnSetupRenderer)
		g_pfnSetupRenderer(rendermode);
}

static void Hook_RestoreRenderer(void)
{
	if (s_bInGlowDraw || s_bSkipHiddenMesh)
		return;

	if (g_pfnRestoreRenderer)
		g_pfnRestoreRenderer();
}

static void Hook_GL_SetRenderMode(int mode)
{
	if (s_bInGlowDraw || s_bSkipHiddenMesh)
		return;

	if (g_pfnGL_SetRenderMode)
		g_pfnGL_SetRenderMode(mode);
}

static void Hook_GL_StudioDrawShadow(void)
{
	if (s_bInGlowDraw || s_bSkipHiddenMesh)
		return;

	if (g_pfnGL_StudioDrawShadow)
		g_pfnGL_StudioDrawShadow();
}

static void Hook_StudioRenderShadow(int iSprite, float *p1, float *p2, float *p3, float *p4)
{
	if (s_bInGlowDraw || s_bSkipHiddenMesh)
		return;

	if (g_pfnStudioRenderShadow)
		g_pfnStudioRenderShadow(iSprite, p1, p2, p3, p4);
}

static void* Glow_GetGLProc(const char* name)
{
	void* p = (void*)wglGetProcAddress(name);
	if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
	{
		static HMODULE hSDL = GetModuleHandleA("SDL2.dll");
		if (hSDL)
		{
			typedef void* (*pfnSDL_GL_GetProcAddress)(const char*);
			static pfnSDL_GL_GetProcAddress pSDL_GetProc = (pfnSDL_GL_GetProcAddress)GetProcAddress(hSDL, "SDL_GL_GetProcAddress");
			if (pSDL_GetProc)
				p = pSDL_GetProc(name);
		}
	}
	if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
	{
		static HMODULE hGL = GetModuleHandleA("opengl32.dll");
		if (hGL)
			p = (void*)GetProcAddress(hGL, name);
	}
	return p;
}

typedef char GLchar;
typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum type);
typedef void   (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint shader, GLsizei count, const char* const* string, const GLint* length);
typedef void   (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint shader);
typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void   (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint program, GLuint shader);
typedef void   (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint program);
typedef void   (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint program);
typedef void   (APIENTRY *PFNGLDELETESHADERPROC)(GLuint shader);
typedef void   (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint program);
typedef GLint  (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint program, const char* name);
typedef void   (APIENTRY *PFNGLUNIFORM4FPROC)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3);
typedef void   (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint shader, GLenum pname, GLint* params);
typedef void   (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint program, GLenum pname, GLint* params);

static PFNGLCREATESHADERPROC       g_pfnGLCreateShader = NULL;
static PFNGLSHADERSOURCEPROC       g_pfnGLShaderSource = NULL;
static PFNGLCOMPILESHADERPROC      g_pfnGLCompileShader = NULL;
static PFNGLCREATEPROGRAMPROC      g_pfnGLCreateProgram = NULL;
static PFNGLATTACHSHADERPROC       g_pfnGLAttachShader = NULL;
static PFNGLLINKPROGRAMPROC        g_pfnGLLinkProgram = NULL;
static PFNGLUSEPROGRAMPROC         g_pfnGLUseProgram = NULL;
static PFNGLDELETESHADERPROC       g_pfnGLDeleteShader = NULL;
static PFNGLDELETEPROGRAMPROC      g_pfnGLDeleteProgram = NULL;
static PFNGLGETUNIFORMLOCATIONPROC g_pfnGLGetUniformLocation = NULL;
static PFNGLUNIFORM4FPROC          g_pfnGLUniform4f = NULL;
static PFNGLGETSHADERIVPROC        g_pfnGLGetShaderiv = NULL;
static PFNGLGETPROGRAMIVPROC       g_pfnGLGetProgramiv = NULL;

static GLuint g_uiGlowProgram = 0;
static GLint  g_locGlowColor = -1;
static bool   g_bGlowShaderInitAttempted = false;
static bool   g_bGlowShaderReady = false;

static void InitGlowShader(void)
{
	if (g_bGlowShaderInitAttempted)
		return;
	g_bGlowShaderInitAttempted = true;

	g_pfnGLCreateShader       = (PFNGLCREATESHADERPROC)Glow_GetGLProc("glCreateShader");
	g_pfnGLShaderSource       = (PFNGLSHADERSOURCEPROC)Glow_GetGLProc("glShaderSource");
	g_pfnGLCompileShader      = (PFNGLCOMPILESHADERPROC)Glow_GetGLProc("glCompileShader");
	g_pfnGLCreateProgram      = (PFNGLCREATEPROGRAMPROC)Glow_GetGLProc("glCreateProgram");
	g_pfnGLAttachShader       = (PFNGLATTACHSHADERPROC)Glow_GetGLProc("glAttachShader");
	g_pfnGLLinkProgram        = (PFNGLLINKPROGRAMPROC)Glow_GetGLProc("glLinkProgram");
	g_pfnGLUseProgram         = (PFNGLUSEPROGRAMPROC)Glow_GetGLProc("glUseProgram");
	g_pfnGLDeleteShader       = (PFNGLDELETESHADERPROC)Glow_GetGLProc("glDeleteShader");
	g_pfnGLDeleteProgram      = (PFNGLDELETEPROGRAMPROC)Glow_GetGLProc("glDeleteProgram");
	g_pfnGLGetUniformLocation = (PFNGLGETUNIFORMLOCATIONPROC)Glow_GetGLProc("glGetUniformLocation");
	g_pfnGLUniform4f          = (PFNGLUNIFORM4FPROC)Glow_GetGLProc("glUniform4f");
	g_pfnGLGetShaderiv        = (PFNGLGETSHADERIVPROC)Glow_GetGLProc("glGetShaderiv");
	g_pfnGLGetProgramiv       = (PFNGLGETPROGRAMIVPROC)Glow_GetGLProc("glGetProgramiv");

	if (!g_pfnGLCreateShader || !g_pfnGLShaderSource || !g_pfnGLCompileShader || !g_pfnGLCreateProgram ||
	    !g_pfnGLAttachShader || !g_pfnGLLinkProgram || !g_pfnGLUseProgram || !g_pfnGLGetUniformLocation || !g_pfnGLUniform4f)
	{
		return;
	}

	const char* vsSrc =
		"#version 120\n"
		"void main() {\n"
		"    gl_Position = ftransform();\n"
		"}\n";

	const char* fsSrc =
		"#version 120\n"
		"uniform vec4 u_glowColor;\n"
		"void main() {\n"
		"    gl_FragColor = u_glowColor;\n"
		"}\n";

	GLuint vs = g_pfnGLCreateShader(0x8B31 /* GL_VERTEX_SHADER */);
	g_pfnGLShaderSource(vs, 1, &vsSrc, NULL);
	g_pfnGLCompileShader(vs);

	GLuint fs = g_pfnGLCreateShader(0x8B30 /* GL_FRAGMENT_SHADER */);
	g_pfnGLShaderSource(fs, 1, &fsSrc, NULL);
	g_pfnGLCompileShader(fs);

	g_uiGlowProgram = g_pfnGLCreateProgram();
	g_pfnGLAttachShader(g_uiGlowProgram, vs);
	g_pfnGLAttachShader(g_uiGlowProgram, fs);
	g_pfnGLLinkProgram(g_uiGlowProgram);

	GLint linked = 0;
	if (g_pfnGLGetProgramiv) g_pfnGLGetProgramiv(g_uiGlowProgram, 0x8B82 /* GL_LINK_STATUS */, &linked);

	g_pfnGLDeleteShader(vs);
	g_pfnGLDeleteShader(fs);

	if (linked)
	{
		g_locGlowColor = g_pfnGLGetUniformLocation(g_uiGlowProgram, "u_glowColor");
		g_bGlowShaderReady = (g_locGlowColor >= 0);
	}
}

static void __attribute__((thiscall)) Hook_StudioDrawPoints(void *pthis)
{
	if (s_bInGlowDraw)
	{
		if (g_pfnStudioDrawPoints)
			g_pfnStudioDrawPoints(pthis);
		return;
	}

	// Fast-path for safely occluded players behind walls (SPEC_RENDER_BONES_ONLY):
	// StudioSetupBones + Hook_StudioSaveBones have ALREADY captured 100% native bones!
	// Run safety bone-capture fallback if needed, then skip all 3D mesh/weapon OpenGL calls.
	if (s_bSkipHiddenMesh)
	{
		if (SpecXRay_IsValidUserPtr(pthis))
		{
			cl_entity_t *pCurEntSkip = *(cl_entity_t **)((char *)pthis + 0x30);
			if (!SpecXRay_IsValidUserPtr(pCurEntSkip))
				pCurEntSkip = NULL;
			int pIdxSkip = (pCurEntSkip && pCurEntSkip->index >= 1 && pCurEntSkip->index <= 32) ? pCurEntSkip->index : g_CurrentDrawingPlayer;
			if (pIdxSkip >= 1 && pIdxSkip <= 32 && !g_PlayerCapturedThisDraw[pIdxSkip])
			{
				studiohdr_t *hdrSkip = *(studiohdr_t **)((char *)pthis + 0x44);
				CheckAndCapturePlayerBones(hdrSkip ? hdrSkip : g_pCurrentStudioHeader, pCurEntSkip);
			}
		}
		return;
	}

	// Suppress server-injected team GlowShell before drawing base model
	if (SpecXRay_IsValidUserPtr(pthis))
	{
		cl_entity_t *pEntCheck = *(cl_entity_t **)((char *)pthis + 0x30);
		if (SpecXRay_IsValidUserPtr(pEntCheck))
		{
			if (pEntCheck->curstate.renderfx == 19 /* kRenderFxGlowShell */)
			{
				pEntCheck->curstate.renderfx = kRenderFxNone;
			}
		}
	}

	// 1. Draw standard model mesh first
	if (g_pfnStudioDrawPoints)
		g_pfnStudioDrawPoints(pthis);

	if (!SpecXRay_IsValidUserPtr(pthis))
		return;

	cl_entity_t *pCurEnt = *(cl_entity_t **)((char *)pthis + 0x30);
	if (!SpecXRay_IsValidUserPtr(pCurEnt))
		pCurEnt = NULL;

	int pIdx = (pCurEnt && pCurEnt->index >= 1 && pCurEnt->index <= 32) ? pCurEnt->index : g_CurrentDrawingPlayer;
	if (pIdx < 1 || pIdx > 32)
		return;

	if (!pCurEnt)
		pCurEnt = gEngfuncs.GetEntityByIndex(pIdx);

	if (!SpecXRay_IsValidUserPtr(pCurEnt))
		return;

	if (!g_PlayerCapturedThisDraw[pIdx])
	{
		studiohdr_t *hdr = *(studiohdr_t **)((char *)pthis + 0x44);
		CheckAndCapturePlayerBones(hdr ? hdr : g_pCurrentStudioHeader, pCurEnt);
	}

	if (!SpecXRay_ShouldGlowPlayerModel(pIdx, pCurEnt))
		return;

	int glowR = 255, glowG = 45, glowB = 45;
	SpecXRay_GetPlayerGlowColor(pIdx, glowR, glowG, glowB);

	int gStyle = (spec_xray_glow_style) ? (int)spec_xray_glow_style->value : 0;
	float power = (spec_xray_glow_power) ? spec_xray_glow_power->value : 2.2f;
	if (power < 0.5f) power = 0.5f;
	if (power > 5.0f) power = 5.0f;

	bool bBountyTarget = SpecXRay_IsBountyTarget(pIdx);
	bool bPulseTarget  = SpecXRay_IsKillPulseActive() && SpecXRay_IsPlayerEnemy(pIdx);
	bool bNormalXRay   = (spec_xray && spec_xray->value > 0.0f);
	bool bNormalGlow   = (spec_xray_glow && spec_xray_glow->value > 0.0f);

	int wallMode = (spec_xray_glow_wall) ? (int)spec_xray_glow_wall->value : 0;
	if ((bBountyTarget || bPulseTarget) && wallMode == 0)
	{
		wallMode = 1; // Ensure VIP Bounty and Kill-Pulse WH glow through walls
	}

	float fR = (float)glowR / 255.0f;
	float fG = (float)glowG / 255.0f;
	float fB = (float)glowB / 255.0f;

	// Ensure minimum vibrancy without altering chosen hue
	float maxC = fR;
	if (fG > maxC) maxC = fG;
	if (fB > maxC) maxC = fB;
	if (maxC > 0.001f && maxC < 0.60f)
	{
		float scale = 0.60f / maxC;
		fR *= scale; fG *= scale; fB *= scale;
	}

	s_bInGlowDraw = true;

	// Temporarily make entity translucent during glow draw so internal engine checks don't reset blending
	int origEntMode = pCurEnt->curstate.rendermode;
	int origEntAmt  = pCurEnt->curstate.renderamt;
	pCurEnt->curstate.rendermode = kRenderTransTexture;
	pCurEnt->curstate.renderamt  = 255;
	pCurEnt->curstate.renderfx   = kRenderFxNone;

	glPushAttrib(GL_ALL_ATTRIB_BITS);

	// Disable fixed-function lighting, fog, and culling
	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_CULL_FACE);

	InitGlowShader();
	bool bUseShader = g_bGlowShaderReady && (g_pfnGLUseProgram != NULL) && (g_pfnGLUniform4f != NULL);

	if (!bUseShader)
	{
		// Fallback for systems without shaders: configure texture combiners
		glEnable(GL_TEXTURE_2D);
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, 0x1E01); // GL_REPLACE
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_CONSTANT);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, 0x0300); // GL_SRC_COLOR
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, 0x1E01); // GL_REPLACE
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_CONSTANT);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, 0x0302); // GL_SRC_ALPHA
	}

	glEnable(GL_BLEND);

	float bA = 0.55f + (power / 5.0f) * 0.40f;
	if (bA > 0.95f) bA = 0.95f;
	float sA = 0.85f + (power / 5.0f) * 0.15f;
	if (sA > 1.0f) sA = 1.0f;

	if (bPulseTarget && !bBountyTarget && !(bNormalXRay && bNormalGlow))
	{
		float pulseAlpha = SpecXRay_GetKillPulseAlphaFactor();
		bA *= pulseAlpha;
		sA *= pulseAlpha;
	}

	auto SetGlowUniform = [&](float r, float g, float b, float a) {
		if (bUseShader) {
			g_pfnGLUseProgram(g_uiGlowProgram);
			g_pfnGLUniform4f(g_locGlowColor, r, g, b, a);
		} else {
			float c[4] = { r, g, b, a };
			glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, c);
			glColor4f(r, g, b, a);
		}
	};

	// -------------------------------------------------------------
	// Render Passes
	// -------------------------------------------------------------
	if (wallMode == 2)
	{
		// Two-Color Mode:
		// Pass 1: Occluded / Behind Wall (GL_GREATER)
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_GREATER);
		glDepthMask(GL_FALSE);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		float occR = fR * 0.35f;
		float occG = fG * 0.35f;
		float occB = fB * 0.35f;
		if (occR + occG + occB < 0.25f) occB = 0.65f;

		if (gStyle == 1 || gStyle == 2)
		{
			SetGlowUniform(occR, occG, occB, bA * 0.70f);
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			g_pfnStudioDrawPoints(pthis);
		}
		if (gStyle == 0 || gStyle == 2)
		{
			SetGlowUniform(occR, occG, occB, sA * 0.75f);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glEnable(GL_LINE_SMOOTH);
			glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
			glLineWidth(2.0f + power * 0.7f);
			g_pfnStudioDrawPoints(pthis);
		}

		// Pass 2: Visible in Direct Sight (GL_LEQUAL)
		glDepthFunc(GL_LEQUAL);
		if (gStyle == 1 || gStyle == 2)
		{
			SetGlowUniform(fR, fG, fB, bA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			glEnable(GL_POLYGON_OFFSET_FILL);
			glPolygonOffset(-2.0f, -2.0f);
			g_pfnStudioDrawPoints(pthis);
		}
		if (gStyle == 0 || gStyle == 2)
		{
			if (gStyle == 2) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			SetGlowUniform(fR, fG, fB, sA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glEnable(GL_LINE_SMOOTH);
			glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
			glLineWidth(2.2f + power * 0.9f);
			glEnable(GL_POLYGON_OFFSET_LINE);
			glPolygonOffset(-2.5f, -2.5f);
			g_pfnStudioDrawPoints(pthis);
		}
	}
	else if (wallMode == 0)
	{
		// Mode 0: Hardware Vis-Only (Only in direct line-of-sight, zero behind walls)
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDepthMask(GL_FALSE);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		if (gStyle == 1 || gStyle == 2)
		{
			SetGlowUniform(fR, fG, fB, bA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			glEnable(GL_POLYGON_OFFSET_FILL);
			glPolygonOffset(-2.0f, -2.0f);
			g_pfnStudioDrawPoints(pthis);
		}

		if (gStyle == 0 || gStyle == 2)
		{
			if (gStyle == 2) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			SetGlowUniform(fR, fG, fB, sA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glEnable(GL_LINE_SMOOTH);
			glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
			glLineWidth(2.2f + power * 0.9f);
			glEnable(GL_POLYGON_OFFSET_LINE);
			glPolygonOffset(-2.5f, -2.5f);
			g_pfnStudioDrawPoints(pthis);
		}
	}
	else
	{
		// Mode 1: Through Walls (ESP / X-Ray)
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		if (gStyle == 1 || gStyle == 2)
		{
			SetGlowUniform(fR, fG, fB, bA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			glEnable(GL_POLYGON_OFFSET_FILL);
			glPolygonOffset(-1.0f, -1.0f);
			g_pfnStudioDrawPoints(pthis);
		}

		if (gStyle == 0 || gStyle == 2)
		{
			if (gStyle == 2) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			SetGlowUniform(fR, fG, fB, sA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glEnable(GL_LINE_SMOOTH);
			glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
			glLineWidth(2.2f + power * 0.9f);
			glEnable(GL_POLYGON_OFFSET_LINE);
			glPolygonOffset(-1.5f, -1.5f);
			g_pfnStudioDrawPoints(pthis);
		}
	}

	if (bUseShader)
	{
		g_pfnGLUseProgram(0);
	}

	glPopAttrib();

	pCurEnt->curstate.rendermode = origEntMode;
	pCurEnt->curstate.renderamt  = origEntAmt;

	s_bInGlowDraw = false;
}

static int Hook_StudioDrawModel(int flags)
{
	int res = 0;
	if (g_pfnStudioDrawModel)
	{
		res = g_pfnStudioDrawModel(flags);
	}
	return res;
}

static int Hook_StudioDrawPlayer(int flags, struct entity_state_s *pplayer)
{
	bool bPerf = SpecXRay_IsPerfOverlayActive();
	LARGE_INTEGER qpcStart = { 0 }, qpcFreq = { 0 };
	if (bPerf)
	{
		QueryPerformanceFrequency(&qpcFreq);
		QueryPerformanceCounter(&qpcStart);
	}

	int prevPlayer = g_CurrentDrawingPlayer;
	int pNum = (SpecXRay_IsValidUserPtr(pplayer) && pplayer->number >= 1 && pplayer->number < 33) ? pplayer->number : 0;

	cl_entity_t *pCurEnt = (g_pEngineStudio && g_pEngineStudio->GetCurrentEntity) ? g_pEngineStudio->GetCurrentEntity() : NULL;
	if (!SpecXRay_IsValidUserPtr(pCurEnt))
		pCurEnt = NULL;

	if ((pNum < 1 || pNum > 32) && pCurEnt && pCurEnt->index >= 1 && pCurEnt->index <= 32)
	{
		pNum = pCurEnt->index;
	}

	g_CurrentDrawingPlayer = pNum;

	if (pNum >= 1 && pNum <= 32)
	{
		g_PlayerCapturedThisDraw[pNum] = false;
	}

	if (g_pfnStudioDrawPlayer && !g_ppvStudioDrawPointsSlot)
	{
		HookStudioRenderer((void *)g_pfnStudioDrawPlayer);
	}
	SpecXRay_PerfSetHookReady(g_ppvStudioDrawPointsSlot != NULL);

	// Smart Occlusion Mesh Culling:
	// - SPEC_RENDER_SKIP_ALL: player/corpse is safely occluded or off-screen and doesn't need bones
	//     (player MDL events are only invisible muzzle flashes 5001/5011 behind walls; footsteps/gunshots are server-driven)
	// - SPEC_RENDER_BONES_ONLY: alive player is safely occluded behind a wall, on-screen, X-Ray skeleton/head ON ->
	//     pass flags = 0 into StudioDrawPlayer so client_orig runs native StudioProcessGait + StudioSetUpTransform +
	//     StudioSetupBones + Hook_StudioSaveBones, then returns IMMEDIATELY skipping lighting, remap colors,
	//     3D mesh, 3KB weapon entity copy + StudioMergeBones, and cl_shadows StudioRenderShadow!
	// - SPEC_RENDER_FULL_VISIBLE: visible, close-range, peeking hysteresis, glow ON, or local 3rd-person
	int renderMode = SPEC_RENDER_FULL_VISIBLE;
	if (pNum >= 1 && pNum <= 32 && g_ppvStudioDrawPointsSlot != NULL)
	{
		renderMode = SpecXRay_EvaluatePlayerRenderMode(pNum, pplayer, pCurEnt);
	}

	if (renderMode == SPEC_RENDER_SKIP_ALL)
	{
		g_CurrentDrawingPlayer = prevPlayer;
		if (bPerf && qpcFreq.QuadPart > 0)
		{
			LARGE_INTEGER qpcEnd;
			QueryPerformanceCounter(&qpcEnd);
			double ms = (double)(qpcEnd.QuadPart - qpcStart.QuadPart) * 1000.0 / (double)qpcFreq.QuadPart;
			SpecXRay_PerfAddStudioTime(ms, renderMode);
		}
		return 0;
	}

	cl_entity_t *pLocal = SafeGetLocalPlayer();
	bool bIsLocalThirdPerson = (pLocal && pNum == pLocal->index && SpecXRay_IsThirdPersonActive());

	int origEntRenderMode = 0, origEntRenderAmt = 0, origEntRenderFx = 0;
	int origPlrRenderMode = 0, origPlrRenderAmt = 0, origPlrRenderFx = 0;
	bool bModifiedRender = false;
	float origEntAngles[3] = { 0 };
	float origPlrAngles[3] = { 0 };
	bool bModifiedAngles = false;

	// Suppress server-injected team GlowShell (19) so engine StudioDrawModel never forces red/blue glow
	if (pCurEnt && pCurEnt->curstate.renderfx == 19)
	{
		pCurEnt->curstate.renderfx = kRenderFxNone;
	}
	if (pplayer && pplayer->renderfx == 19)
	{
		pplayer->renderfx = kRenderFxNone;
	}

	if (bIsLocalThirdPerson)
	{
		int tpAlpha = SpecXRay_GetThirdPersonModelAlpha();
		if (tpAlpha <= 8)
		{
			// Camera is pushed right up against the player's head by a wall -> hide model so it never blocks crosshair
			g_CurrentDrawingPlayer = prevPlayer;
			return 0;
		}

		// Synchronize local player upper-body pitch blending and yaw with live aim
		if (!spec_tp_pitch_anim || spec_tp_pitch_anim->value > 0.0f)
		{
			float aimAngles[3] = { 0.0f, 0.0f, 0.0f };
			SpecXRay_GetThirdPersonAimAngles(aimAngles);

			// In GoldSrc CGameStudioModelRenderer::StudioPlayerBlend, pEnt->angles[0] is multiplied by +3.0f
			// (matching server pev->angles[0] = -v_angle[0] / 3.0f).
			float blendPitch = -aimAngles[0] / 3.0f;
			if (blendPitch > 15.0f) blendPitch = 15.0f;
			if (blendPitch < -15.0f) blendPitch = -15.0f;

			bModifiedAngles = true;
			if (pCurEnt)
			{
				origEntAngles[0] = pCurEnt->angles[0];
				origEntAngles[1] = pCurEnt->angles[1];
				origEntAngles[2] = pCurEnt->angles[2];

				pCurEnt->angles[0] = blendPitch;
				pCurEnt->angles[1] = aimAngles[1];
				pCurEnt->angles[2] = 0.0f;
			}
			if (pplayer)
			{
				origPlrAngles[0] = pplayer->angles[0];
				origPlrAngles[1] = pplayer->angles[1];
				origPlrAngles[2] = pplayer->angles[2];

				pplayer->angles[0] = blendPitch;
				pplayer->angles[1] = aimAngles[1];
				pplayer->angles[2] = 0.0f;
			}
		}

		if (tpAlpha < 255)
		{
			bModifiedRender = true;
			if (pCurEnt)
			{
				origEntRenderMode = pCurEnt->curstate.rendermode;
				origEntRenderAmt  = pCurEnt->curstate.renderamt;
				origEntRenderFx   = pCurEnt->curstate.renderfx;
				pCurEnt->curstate.rendermode = kRenderTransTexture;
				pCurEnt->curstate.renderamt  = tpAlpha;
				pCurEnt->curstate.renderfx   = kRenderFxNone;
			}
			if (pplayer)
			{
				origPlrRenderMode = pplayer->rendermode;
				origPlrRenderAmt  = pplayer->renderamt;
				origPlrRenderFx   = pplayer->renderfx;
				pplayer->rendermode = kRenderTransTexture;
				pplayer->renderamt  = tpAlpha;
				pplayer->renderfx   = kRenderFxNone;
			}
		}
	}

	int res = 0;
	if (g_pfnStudioDrawPlayer)
	{
		bool prevSkipMesh = s_bSkipHiddenMesh;
		cvar_t *pFastPath = NULL;
		float savedFastPath = 0.0f;

		int drawFlags = flags;
		if (renderMode == SPEC_RENDER_BONES_ONLY)
		{
			s_bSkipHiddenMesh = true;
			// When Hook_StudioSaveBones is active (normal client_orig.dll path), clearing STUDIO_RENDER|STUDIO_EVENTS
			// makes CGameStudioModelRenderer::StudioDrawPlayer return immediately after StudioSetupBones + StudioSaveBones,
			// skipping StudioDynamicLight (R_LightPoint), StudioEntityLight, StudioSetupLighting, StudioSetRemapColors,
			// StudioRenderModel, weapon StudioMergeBones, and cl_shadows StudioRenderShadow while preserving 100% native bones!
			if (g_ppvStudioSaveBonesSlot != NULL)
			{
				drawFlags = 0;
			}
			// Temporarily pause csldr studio_fastpath while skipping hidden mesh so csldr skips
			// GPU shader bind / bone UBO uploads / unbind in SetupRenderer & RestoreRenderer too.
			static cvar_t *s_pCvarStudioFastPath = NULL;
			static bool s_bLookedUpFastPath = false;
			if (!s_bLookedUpFastPath)
			{
				s_bLookedUpFastPath = true;
				if (gEngfuncs.pfnGetCvarPointer)
					s_pCvarStudioFastPath = gEngfuncs.pfnGetCvarPointer("studio_fastpath");
			}
			if (s_pCvarStudioFastPath && s_pCvarStudioFastPath->value != 0.0f)
			{
				pFastPath = s_pCvarStudioFastPath;
				savedFastPath = pFastPath->value;
				pFastPath->value = 0.0f;
			}
		}

		res = g_pfnStudioDrawPlayer(drawFlags, pplayer);

		if (pFastPath)
		{
			pFastPath->value = savedFastPath;
		}
		s_bSkipHiddenMesh = prevSkipMesh;

		if (renderMode == SPEC_RENDER_FULL_VISIBLE)
		{
			SpecXRay_DrawPlayerModelGlow(pNum, flags, pplayer);
		}
	}

	if (bModifiedAngles)
	{
		if (pCurEnt)
		{
			pCurEnt->angles[0] = origEntAngles[0];
			pCurEnt->angles[1] = origEntAngles[1];
			pCurEnt->angles[2] = origEntAngles[2];
		}
		if (pplayer)
		{
			pplayer->angles[0] = origPlrAngles[0];
			pplayer->angles[1] = origPlrAngles[1];
			pplayer->angles[2] = origPlrAngles[2];
		}
	}

	if (bModifiedRender)
	{
		if (pCurEnt)
		{
			pCurEnt->curstate.rendermode = origEntRenderMode;
			pCurEnt->curstate.renderamt  = origEntRenderAmt;
			pCurEnt->curstate.renderfx   = origEntRenderFx;
		}
		if (pplayer)
		{
			pplayer->rendermode = origPlrRenderMode;
			pplayer->renderamt  = origPlrRenderAmt;
			pplayer->renderfx   = origPlrRenderFx;
		}
	}

	g_CurrentDrawingPlayer = prevPlayer;

	if (bPerf && qpcFreq.QuadPart > 0)
	{
		LARGE_INTEGER qpcEnd;
		QueryPerformanceCounter(&qpcEnd);
		double ms = (double)(qpcEnd.QuadPart - qpcStart.QuadPart) * 1000.0 / (double)qpcFreq.QuadPart;
		const char *mdlName = (g_pCurrentStudioHeader && g_pCurrentStudioHeader->name[0])
			? g_pCurrentStudioHeader->name
			: ((pCurEnt && pCurEnt->model) ? pCurEnt->model->name : NULL);
		SpecXRay_PerfAddStudioTime(ms, renderMode, mdlName);
	}

	return res;
}

int HUD_GetStudioModelInterface(int version, struct r_studio_interface_s **ppinterface, struct engine_studio_api_s *pstudio)
{
	if (pstudio)
	{
		g_pEngineStudio = pstudio;

		DWORD oldProtect = 0;
		VirtualProtect(pstudio, sizeof(engine_studio_api_t), PAGE_EXECUTE_READWRITE, &oldProtect);

		if (pstudio->GetForceFaceFlags && pstudio->GetForceFaceFlags != Hook_GetForceFaceFlags)
		{
			g_pfnGetForceFaceFlags = pstudio->GetForceFaceFlags;
			pstudio->GetForceFaceFlags = Hook_GetForceFaceFlags;
		}

		if (pstudio->StudioSetupModel && pstudio->StudioSetupModel != Hook_StudioSetupModel)
		{
			g_pfnStudioSetupModel = pstudio->StudioSetupModel;
			pstudio->StudioSetupModel = Hook_StudioSetupModel;
		}

		if (pstudio->SetRenderModel && pstudio->SetRenderModel != Hook_SetRenderModel)
		{
			g_pfnSetRenderModel = pstudio->SetRenderModel;
			pstudio->SetRenderModel = Hook_SetRenderModel;
		}

		if (pstudio->StudioSetHeader && pstudio->StudioSetHeader != Hook_StudioSetHeader)
		{
			g_pfnStudioSetHeader = pstudio->StudioSetHeader;
			pstudio->StudioSetHeader = Hook_StudioSetHeader;
		}

		if (pstudio->SetupRenderer && pstudio->SetupRenderer != Hook_SetupRenderer)
		{
			g_pfnSetupRenderer = pstudio->SetupRenderer;
			pstudio->SetupRenderer = Hook_SetupRenderer;
		}

		if (pstudio->RestoreRenderer && pstudio->RestoreRenderer != Hook_RestoreRenderer)
		{
			g_pfnRestoreRenderer = pstudio->RestoreRenderer;
			pstudio->RestoreRenderer = Hook_RestoreRenderer;
		}

		if (pstudio->GL_SetRenderMode && pstudio->GL_SetRenderMode != Hook_GL_SetRenderMode)
		{
			g_pfnGL_SetRenderMode = pstudio->GL_SetRenderMode;
			pstudio->GL_SetRenderMode = Hook_GL_SetRenderMode;
		}

		if (pstudio->GL_StudioDrawShadow && pstudio->GL_StudioDrawShadow != Hook_GL_StudioDrawShadow)
		{
			g_pfnGL_StudioDrawShadow = pstudio->GL_StudioDrawShadow;
			pstudio->GL_StudioDrawShadow = Hook_GL_StudioDrawShadow;
		}

		if (pstudio->StudioRenderShadow && pstudio->StudioRenderShadow != Hook_StudioRenderShadow)
		{
			g_pfnStudioRenderShadow = pstudio->StudioRenderShadow;
			pstudio->StudioRenderShadow = Hook_StudioRenderShadow;
		}

		VirtualProtect(pstudio, sizeof(engine_studio_api_t), oldProtect, &oldProtect);
	}

	int result = 0;
	if (gExportfuncs.HUD_GetStudioModelInterface)
	{
		result = gExportfuncs.HUD_GetStudioModelInterface(version, ppinterface, pstudio);
	}

	if (ppinterface && *ppinterface)
	{
		g_pStudioAPI = *ppinterface;

		// Dynamically hook CStudioModelRenderer::StudioSaveBones (slot 8)
		HookStudioRenderer((void *)(*ppinterface)->StudioDrawPlayer);

		memcpy(&g_StudioInterfaceHook, *ppinterface, sizeof(r_studio_interface_t));
		g_pfnStudioDrawPlayer = g_StudioInterfaceHook.StudioDrawPlayer;
		g_pfnStudioDrawModel  = g_StudioInterfaceHook.StudioDrawModel;

		g_StudioInterfaceHook.StudioDrawPlayer = Hook_StudioDrawPlayer;
		if (g_pfnStudioDrawModel)
		{
			g_StudioInterfaceHook.StudioDrawModel = Hook_StudioDrawModel;
		}

		*ppinterface = &g_StudioInterfaceHook;
	}

	return result;
}


