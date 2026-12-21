#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

/* Prevent mathlib.h from pulling in MSVC _asm blocks under GCC */
#define DID_VEC3_T_DEFINE
typedef float vec_t;
typedef vec_t vec3_t[3];

#include "const.h"
#include "progdefs.h"
#include "edict.h"
#include "entity_state.h"
#include "usercmd.h"
#include "eiface.h"
#include "pm_movevars.h"
#include "pm_defs.h"

#include "meta_api.h"
#include "ultrakill_protocol.h"
#include "ultrakill_pm_shared.h"

/* Compile-time ABI size assertions matching Metamod 5:13 & HLSDK */
static_assert(sizeof(plugin_info_t) == 36, "Metamod plugin_info_t must be 36 bytes");
static_assert(sizeof(meta_globals_t) == 20, "Metamod meta_globals_t must be 20 bytes");
static_assert(sizeof(META_FUNCTIONS) == 32, "Metamod META_FUNCTIONS must be 32 bytes");
static_assert(sizeof(gamedll_funcs_t) == 8, "Metamod gamedll_funcs_t must be 8 bytes");
static_assert(sizeof(mutil_funcs_t) == 72, "Metamod mutil_funcs_t must be 72 bytes");
static_assert(sizeof(enginefuncs_t) == 628, "HLSDK enginefuncs_t must be 628 bytes");
static_assert(sizeof(DLL_FUNCTIONS) == 200, "HLSDK DLL_FUNCTIONS must be 200 bytes");

/* Unique build signature for Windows Smart App Control cache freshness */
static const char *s_ukBuildSignature = "ULTRAKILL_MM v1.0.0 [" __DATE__ " " __TIME__ "]";
volatile int g_ukBuildTag = 1001;

/* Engine & Metamod globals */
enginefuncs_t g_engfuncs;
globalvars_t *gpGlobals = NULL;
meta_globals_t *gpMetaGlobals = NULL;
gamedll_funcs_t *gpGamedllFuncs = NULL;
mutil_funcs_t *gpMetaUtilFuncs = NULL;

plugin_info_t Plugin_info = {
	META_INTERFACE_VERSION,
	"ULTRAKILL",
	"1.0.0",
	__DATE__,
	"ULTRAKILL Mod",
	"local",
	"UK",
	PT_STARTUP,
	PT_ANYTIME
};

static DLL_FUNCTIONS g_FunctionTable;
static DLL_FUNCTIONS g_FunctionTablePost;

/* CVars */
static cvar_t g_CvarEnable        = { (char *)"uk_enable",         (char *)"0",    FCVAR_SERVER | FCVAR_EXTDLL, 0.0f, NULL };
static cvar_t g_CvarDashSpeed     = { (char *)"uk_dash_speed",     (char *)"1050", FCVAR_SERVER | FCVAR_EXTDLL, 1050.0f, NULL };
static cvar_t g_CvarSlideSpeed    = { (char *)"uk_slide_speed",    (char *)"720",  FCVAR_SERVER | FCVAR_EXTDLL, 720.0f, NULL };
static cvar_t g_CvarSlamSpeed     = { (char *)"uk_slam_speed",     (char *)"1800", FCVAR_SERVER | FCVAR_EXTDLL, 1800.0f, NULL };
static cvar_t g_CvarSlamJumpSpeed = { (char *)"uk_slam_jump_speed",(char *)"1250", FCVAR_SERVER | FCVAR_EXTDLL, 1250.0f, NULL };
static cvar_t g_CvarSlamSlideSpeed= { (char *)"uk_slam_slide_speed",(char *)"1400",FCVAR_SERVER | FCVAR_EXTDLL, 1400.0f, NULL };
static cvar_t g_CvarWalljumpPush  = { (char *)"uk_walljump_push",  (char *)"380",  FCVAR_SERVER | FCVAR_EXTDLL, 380.0f, NULL };
static cvar_t g_CvarWalljumpZ     = { (char *)"uk_walljump_z",     (char *)"340",  FCVAR_SERVER | FCVAR_EXTDLL, 340.0f, NULL };
static cvar_t g_CvarWhiplashSpeed = { (char *)"uk_whiplash_speed", (char *)"1400", FCVAR_SERVER | FCVAR_EXTDLL, 1400.0f, NULL };
static cvar_t g_CvarGravity       = { (char *)"uk_gravity",        (char *)"900",  FCVAR_SERVER | FCVAR_EXTDLL, 900.0f, NULL };
static cvar_t g_CvarJumpSpeed     = { (char *)"uk_jump_speed",     (char *)"310",  FCVAR_SERVER | FCVAR_EXTDLL, 310.0f, NULL };
static cvar_t g_CvarWalkSpeed     = { (char *)"uk_walk_speed",     (char *)"360",  FCVAR_SERVER | FCVAR_EXTDLL, 360.0f, NULL };

static cvar_t *g_pEnable        = NULL;
static cvar_t *g_pDashSpeed     = NULL;
static cvar_t *g_pSlideSpeed    = NULL;
static cvar_t *g_pSlamSpeed     = NULL;
static cvar_t *g_pSlamJumpSpeed = NULL;
static cvar_t *g_pSlamSlideSpeed= NULL;
static cvar_t *g_pWalljumpPush  = NULL;
static cvar_t *g_pWalljumpZ     = NULL;
static cvar_t *g_pWhiplashSpeed = NULL;
static cvar_t *g_pGravity       = NULL;
static cvar_t *g_pJumpSpeed     = NULL;
static cvar_t *g_pWalkSpeed     = NULL;

/* Registered UserMsg IDs */
static int g_MsgToggle   = 0;
static int g_MsgState    = 0;
static int g_MsgWhiplash = 0;
static int g_MsgEvent    = 0;
static int g_MsgFx       = 0;

/* Authoritative Server State Guard (survives mp.dll PreThink overwrites on iuser4/fuser3) */
static uint32_t g_PackedState[33];
static uint8_t  g_SlamImpactSeq[33];
static uint8_t  g_SlamStorageSeq[33];
static int      g_PrevDeadflag[33];
static float    g_LastStateSentTime[33];
static uint8_t  g_LastStateMask[33];
static uint16_t g_LastSentStamina[33];
static bool     g_WhiplashActive[33];
static uint8_t  g_WhiplashMode[33];
static int16_t  g_WhiplashTargetEnt[33];
static float    g_WhiplashTarget[33][3];
static int16_t  g_RailCdX10[33];
static int16_t  g_WhipCdX10[33];
static uint8_t  g_StyleRank[33];
static int16_t  g_StylePts[33];
static uint8_t  g_ActiveWeapon[33];
static int8_t   g_LastSentToggleVal[33];
static float    g_LastToggleSyncTime[33];

static bool g_UkEnabled = false;
static bool g_ForceCvarSync = true;
static bool g_CvarsRegistered = false;

static inline int GetEdictIndex(const edict_t *e) {
	if (!e) return 0;
	return g_engfuncs.pfnIndexOfEdict(e);
}

static inline edict_t *GetEdictByIndex(int idx) {
	if (idx <= 0) return NULL;
	return g_engfuncs.pfnPEntityOfEntIndex(idx);
}

static inline bool IsValidPlayerIdx(int idx) {
	int maxc = (gpGlobals && gpGlobals->maxClients > 0 && gpGlobals->maxClients <= 32) ? gpGlobals->maxClients : 32;
	return idx >= 1 && idx <= maxc;
}

static inline bool IsHumanConnected(const edict_t *e) {
	if (!e || e->free || !e->pvPrivateData) return false;
	if (e->v.flags & FL_FAKECLIENT) return false;
	if (e->v.netname == 0) return false;
	return true;
}

static cvar_t *RegisterAndGetCvar(cvar_t *c) {
	g_engfuncs.pfnCVarRegister(c);
	cvar_t *ptr = g_engfuncs.pfnCVarGetPointer(c->name);
	return ptr ? ptr : c;
}

static int EnsureUserMsg(const char *name) {
	int id = 0;
	if (gpMetaUtilFuncs && gpMetaUtilFuncs->pfnGetUserMsgID) {
		id = GET_USER_MSG_ID(PLID, name, NULL);
	}
	if (id <= 0) {
		id = g_engfuncs.pfnRegUserMsg(name, -1);
	}
	return id;
}

static void RegisterAllUserMsgs(void) {
	g_MsgToggle   = EnsureUserMsg(UK_MSG_TOGGLE);
	g_MsgState    = EnsureUserMsg(UK_MSG_STATE);
	g_MsgWhiplash = EnsureUserMsg(UK_MSG_WHIPLASH);
	g_MsgEvent    = EnsureUserMsg(UK_MSG_EVENT);
	g_MsgFx       = EnsureUserMsg(UK_MSG_FX);
}

static void ResetPlayerState(int idx, edict_t *ent) {
	if (idx < 1 || idx > 32) return;
	g_PackedState[idx]       = 0u;
	g_SlamImpactSeq[idx]     = 0u;
	g_SlamStorageSeq[idx]    = 0u;
	g_PrevDeadflag[idx]      = ent ? ent->v.deadflag : DEAD_DEAD;
	g_LastStateSentTime[idx] = -10.0f;
	g_LastStateMask[idx]     = 0xFFu;
	g_LastSentStamina[idx]   = 0xFFFFu;
	g_WhiplashActive[idx]    = false;
	g_WhiplashMode[idx]      = UK_WHIP_NONE;
	g_WhiplashTargetEnt[idx] = 0;
	g_WhiplashTarget[idx][0] = 0.0f;
	g_WhiplashTarget[idx][1] = 0.0f;
	g_WhiplashTarget[idx][2] = 0.0f;
	g_RailCdX10[idx]         = 0;
	g_WhipCdX10[idx]         = 0;
	g_StyleRank[idx]         = UK_STYLE_NONE;
	g_StylePts[idx]          = 0;
	g_ActiveWeapon[idx]      = UK_WPN_NONE;
	g_LastSentToggleVal[idx] = -1;
	g_LastToggleSyncTime[idx]= -10.0f;

	if (ent && !ent->free) {
		ent->v.fuser1 = 0.0f;
		ent->v.fuser3 = 0.0f;
		ent->v.iuser4 = 0;
		ent->v.fuser4 = 0.0f;
		ent->v.euser2 = NULL;
		ent->v.vuser1[0] = 0.0f;
		ent->v.vuser1[1] = 0.0f;
		ent->v.vuser1[2] = 0.0f;
	}
}

static void SendUKToggle(edict_t *ent, bool enabled) {
	if (g_MsgToggle <= 0 || !IsHumanConnected(ent)) return;
	g_engfuncs.pfnMessageBegin(MSG_ONE, g_MsgToggle, NULL, ent);
	g_engfuncs.pfnWriteByte(enabled ? 1 : 0);
	g_engfuncs.pfnMessageEnd();
	int idx = GetEdictIndex(ent);
	if (IsValidPlayerIdx(idx)) {
		g_LastSentToggleVal[idx]  = enabled ? 1 : 0;
		g_LastToggleSyncTime[idx] = gpGlobals ? gpGlobals->time : 0.0f;
	}
}

static void SendUKState(int idx, edict_t *ent, uint16_t stamina, uint8_t flags_mask) {
	if (g_MsgState <= 0 || !IsHumanConnected(ent)) return;
	g_engfuncs.pfnMessageBegin(MSG_ONE, g_MsgState, NULL, ent);
	g_engfuncs.pfnWriteShort((int)stamina);
	g_engfuncs.pfnWriteByte((int)flags_mask);
	g_engfuncs.pfnWriteShort((int)g_RailCdX10[idx]);
	g_engfuncs.pfnWriteShort((int)g_WhipCdX10[idx]);
	g_engfuncs.pfnWriteByte((int)g_StyleRank[idx]);
	g_engfuncs.pfnWriteShort((int)g_StylePts[idx]);
	g_engfuncs.pfnWriteByte((int)g_ActiveWeapon[idx]);
	g_engfuncs.pfnMessageEnd();
}

static void SendUKWhiplash(int idx, edict_t *ent) {
	if (g_MsgWhiplash <= 0 || !IsHumanConnected(ent)) return;
	g_engfuncs.pfnMessageBegin(MSG_ONE, g_MsgWhiplash, NULL, ent);
	g_engfuncs.pfnWriteByte(g_WhiplashActive[idx] ? 1 : 0);
	g_engfuncs.pfnWriteByte((int)g_WhiplashMode[idx]);
	g_engfuncs.pfnWriteShort((int)g_WhiplashTargetEnt[idx]);
	g_engfuncs.pfnWriteCoord(g_WhiplashTarget[idx][0]);
	g_engfuncs.pfnWriteCoord(g_WhiplashTarget[idx][1]);
	g_engfuncs.pfnWriteCoord(g_WhiplashTarget[idx][2]);
	g_engfuncs.pfnMessageEnd();
}

static void SendUKEvent(edict_t *ent, uint8_t evt_type, uint8_t param1, int16_t param2, const char *label) {
	if (g_MsgEvent <= 0 || !IsHumanConnected(ent)) return;
	g_engfuncs.pfnMessageBegin(MSG_ONE, g_MsgEvent, NULL, ent);
	g_engfuncs.pfnWriteByte((int)evt_type);
	g_engfuncs.pfnWriteByte((int)param1);
	g_engfuncs.pfnWriteShort((int)param2);
	g_engfuncs.pfnWriteString(label ? label : "");
	g_engfuncs.pfnMessageEnd();
}

static void BroadcastUKFx(uint8_t fx_type, float x1, float y1, float z1, float x2, float y2, float z2, int r, int g, int b) {
	if (g_MsgFx <= 0 || !gpGlobals) return;
	int maxc = (gpGlobals->maxClients > 0 && gpGlobals->maxClients <= 32) ? gpGlobals->maxClients : 32;
	for (int i = 1; i <= maxc; ++i) {
		edict_t *e = GetEdictByIndex(i);
		if (!IsHumanConnected(e)) continue;
		g_engfuncs.pfnMessageBegin(MSG_ONE_UNRELIABLE, g_MsgFx, NULL, e);
		g_engfuncs.pfnWriteByte((int)fx_type);
		g_engfuncs.pfnWriteCoord(x1);
		g_engfuncs.pfnWriteCoord(y1);
		g_engfuncs.pfnWriteCoord(z1);
		g_engfuncs.pfnWriteCoord(x2);
		g_engfuncs.pfnWriteCoord(y2);
		g_engfuncs.pfnWriteCoord(z2);
		g_engfuncs.pfnWriteByte(r);
		g_engfuncs.pfnWriteByte(g);
		g_engfuncs.pfnWriteByte(b);
		g_engfuncs.pfnMessageEnd();
	}
}

static void ApplyModeCvarsAndBroadcast(bool enabled, bool broadcast) {
	g_UkEnabled = enabled;
	if (enabled) {
		g_engfuncs.pfnCVarSetFloat("sv_maxvelocity", UK_SV_MAXVELOCITY_ON);
		g_engfuncs.pfnCVarSetFloat("sv_maxspeed", UK_SV_MAXSPEED_ON);
	} else {
		g_engfuncs.pfnCVarSetFloat("sv_maxvelocity", UK_SV_MAXVELOCITY_OFF);
		g_engfuncs.pfnCVarSetFloat("sv_maxspeed", UK_SV_MAXSPEED_OFF);
		int maxc = (gpGlobals && gpGlobals->maxClients > 0 && gpGlobals->maxClients <= 32) ? gpGlobals->maxClients : 32;
		for (int i = 1; i <= maxc; ++i) {
			edict_t *e = GetEdictByIndex(i);
			ResetPlayerState(i, e);
			if (e && !e->free) {
				e->v.gravity = 0.0f;
				e->v.fuser2 = 0.0f;
				if (e->v.deadflag == DEAD_NO) {
					if (e->v.flags & FL_DUCKING) {
						e->v.view_ofs[2] = UK_VIEW_OFS_DUCK;
					} else {
						e->v.view_ofs[2] = UK_VIEW_OFS_STAND;
					}
					e->v.maxspeed = 250.0f;
					float hspeed = sqrtf(e->v.velocity[0] * e->v.velocity[0] + e->v.velocity[1] * e->v.velocity[1]);
					if (hspeed > 260.0f) {
						float scale = 250.0f / hspeed;
						e->v.velocity[0] *= scale;
						e->v.velocity[1] *= scale;
					}
				}
				if (broadcast && IsHumanConnected(e)) {
					SendUKWhiplash(i, e);
				}
			}
		}
	}
	if (broadcast && gpGlobals) {
		int maxc = (gpGlobals->maxClients > 0 && gpGlobals->maxClients <= 32) ? gpGlobals->maxClients : 32;
		for (int i = 1; i <= maxc; ++i) {
			edict_t *e = GetEdictByIndex(i);
			SendUKToggle(e, enabled);
		}
	}
}

static UKPhysicsConfig BuildPhysicsConfig(void) {
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	if (g_pDashSpeed && g_pDashSpeed->value > 0.0f)         cfg.dash_speed       = g_pDashSpeed->value;
	if (g_pSlideSpeed && g_pSlideSpeed->value > 0.0f)       cfg.slide_speed      = g_pSlideSpeed->value;
	if (g_pSlamSpeed && g_pSlamSpeed->value > 0.0f)         cfg.slam_speed       = g_pSlamSpeed->value;
	if (g_pSlamJumpSpeed && g_pSlamJumpSpeed->value > 0.0f) cfg.slam_jump_speed  = g_pSlamJumpSpeed->value;
	if (g_pSlamSlideSpeed && g_pSlamSlideSpeed->value > 0.0f)cfg.slam_slide_speed= g_pSlamSlideSpeed->value;
	if (g_pWalljumpPush && g_pWalljumpPush->value > 0.0f)   cfg.walljump_push    = g_pWalljumpPush->value;
	if (g_pWalljumpZ && g_pWalljumpZ->value > 0.0f)         cfg.walljump_z       = g_pWalljumpZ->value;
	if (g_pWhiplashSpeed && g_pWhiplashSpeed->value > 0.0f) cfg.whiplash_speed   = g_pWhiplashSpeed->value;
	if (g_pGravity && g_pGravity->value > 0.0f)             cfg.gravity          = g_pGravity->value;
	if (g_pJumpSpeed && g_pJumpSpeed->value > 0.0f)         cfg.jump_speed       = g_pJumpSpeed->value;
	if (g_pWalkSpeed && g_pWalkSpeed->value > 0.0f)         cfg.walk_speed       = g_pWalkSpeed->value;
	cfg.max_velocity = UK_MAX_NET_VELOCITY;
	return cfg;
}

/* --- Server Console Commands --- */

static void Cmd_UkToggle(void) {
	int argc = g_engfuncs.pfnCmd_Argc();
	bool next_state = !g_UkEnabled;
	if (argc >= 2) {
		const char *arg = g_engfuncs.pfnCmd_Argv(1);
		if (arg && arg[0] != '\0') {
			next_state = (atoi(arg) != 0);
		}
	}
	if (g_pEnable) {
		g_engfuncs.pfnCvar_DirectSet(g_pEnable, next_state ? (char *)"1" : (char *)"0");
	} else {
		g_engfuncs.pfnCVarSetFloat("uk_enable", next_state ? 1.0f : 0.0f);
	}
	ApplyModeCvarsAndBroadcast(next_state, true);
	g_engfuncs.pfnServerPrint(next_state ? "[ULTRAKILL] Mode ENABLED\n" : "[ULTRAKILL] Mode DISABLED (Normal CSDM restored)\n");
}

static void Cmd_UkSrvWhiplash(void) {
	/* uk_srv_whiplash <player_idx> <active> <mode> <target_ent> <tx> <ty> <tz> */
	if (g_engfuncs.pfnCmd_Argc() < 8) return;
	int idx = atoi(g_engfuncs.pfnCmd_Argv(1));
	if (!IsValidPlayerIdx(idx)) return;

	bool active = (atoi(g_engfuncs.pfnCmd_Argv(2)) != 0);
	if (!g_UkEnabled && active) return;
	uint8_t mode = (uint8_t)atoi(g_engfuncs.pfnCmd_Argv(3));
	int16_t tent = (int16_t)atoi(g_engfuncs.pfnCmd_Argv(4));
	float tx = (float)atof(g_engfuncs.pfnCmd_Argv(5));
	float ty = (float)atof(g_engfuncs.pfnCmd_Argv(6));
	float tz = (float)atof(g_engfuncs.pfnCmd_Argv(7));

	g_WhiplashActive[idx]    = active;
	g_WhiplashMode[idx]      = mode;
	g_WhiplashTargetEnt[idx] = tent;
	g_WhiplashTarget[idx][0] = tx;
	g_WhiplashTarget[idx][1] = ty;
	g_WhiplashTarget[idx][2] = tz;

	edict_t *ent = GetEdictByIndex(idx);
	if (ent && !ent->free) {
		ent->v.vuser1[0] = tx;
		ent->v.vuser1[1] = ty;
		ent->v.vuser1[2] = tz;
		ent->v.euser2 = (active && mode == UK_WHIP_PULL_SELF) ? ent : NULL;
		SendUKWhiplash(idx, ent);
	}
}

static void Cmd_UkSrvState(void) {
	/* uk_srv_state <player_idx> <rail_cd_x10> <whip_cd_x10> <style_rank> <style_pts> <active_uk_weapon> */
	if (!g_UkEnabled) return;
	if (g_engfuncs.pfnCmd_Argc() < 7) return;
	int idx = atoi(g_engfuncs.pfnCmd_Argv(1));
	if (!IsValidPlayerIdx(idx)) return;

	g_RailCdX10[idx]    = (int16_t)atoi(g_engfuncs.pfnCmd_Argv(2));
	g_WhipCdX10[idx]    = (int16_t)atoi(g_engfuncs.pfnCmd_Argv(3));
	g_StyleRank[idx]    = (uint8_t)atoi(g_engfuncs.pfnCmd_Argv(4));
	g_StylePts[idx]     = (int16_t)atoi(g_engfuncs.pfnCmd_Argv(5));
	g_ActiveWeapon[idx] = (uint8_t)atoi(g_engfuncs.pfnCmd_Argv(6));

	edict_t *ent = GetEdictByIndex(idx);
	if (ent && !ent->free) {
		UKPackedMoveState s = UK_DecodePacked21(g_PackedState[idx]);
		uint16_t stamina = (uint16_t)(UK_MAX_STAMINA - s.stamina_used);
		uint8_t mask = g_LastStateMask[idx];
		if (mask == 0xFFu) mask = 0u;
		SendUKState(idx, ent, stamina, mask);
	}
}

static void Cmd_UkSrvEvent(void) {
	/* uk_srv_event <player_idx> <event_type> <param1> <param2> <label> */
	if (!g_UkEnabled) return;
	if (g_engfuncs.pfnCmd_Argc() < 6) return;
	int idx = atoi(g_engfuncs.pfnCmd_Argv(1));
	if (!IsValidPlayerIdx(idx)) return;

	uint8_t evt_type = (uint8_t)atoi(g_engfuncs.pfnCmd_Argv(2));
	uint8_t param1   = (uint8_t)atoi(g_engfuncs.pfnCmd_Argv(3));
	int16_t param2   = (int16_t)atoi(g_engfuncs.pfnCmd_Argv(4));
	const char *lbl  = g_engfuncs.pfnCmd_Argv(5);

	edict_t *ent = GetEdictByIndex(idx);
	if (ent && !ent->free) {
		SendUKEvent(ent, evt_type, param1, param2, lbl);
	}
}

static void Cmd_UkSrvFx(void) {
	/* uk_srv_fx <fx_type> <x1> <y1> <z1> <x2> <y2> <z2> <r> <g> <b> */
	if (!g_UkEnabled) return;
	if (g_engfuncs.pfnCmd_Argc() < 11) return;
	uint8_t fx_type = (uint8_t)atoi(g_engfuncs.pfnCmd_Argv(1));
	float x1 = (float)atof(g_engfuncs.pfnCmd_Argv(2));
	float y1 = (float)atof(g_engfuncs.pfnCmd_Argv(3));
	float z1 = (float)atof(g_engfuncs.pfnCmd_Argv(4));
	float x2 = (float)atof(g_engfuncs.pfnCmd_Argv(5));
	float y2 = (float)atof(g_engfuncs.pfnCmd_Argv(6));
	float z2 = (float)atof(g_engfuncs.pfnCmd_Argv(7));
	int r    = atoi(g_engfuncs.pfnCmd_Argv(8));
	int g    = atoi(g_engfuncs.pfnCmd_Argv(9));
	int b    = atoi(g_engfuncs.pfnCmd_Argv(10));
	BroadcastUKFx(fx_type, x1, y1, z1, x2, y2, z2, r, g, b);
}

static void Cmd_UkStatus(void) {
	char buf[256];
	snprintf(buf, sizeof(buf),
		"[ULTRAKILL] enabled=%d sv_maxvelocity=%.0f sv_maxspeed=%.0f msgs=(UKToggle:%d UKState:%d UKWhiplash:%d UKEvent:%d UKFx:%d)\n",
		g_UkEnabled ? 1 : 0,
		g_engfuncs.pfnCVarGetFloat("sv_maxvelocity"),
		g_engfuncs.pfnCVarGetFloat("sv_maxspeed"),
		g_MsgToggle, g_MsgState, g_MsgWhiplash, g_MsgEvent, g_MsgFx);
	g_engfuncs.pfnServerPrint(buf);
}

static void RegisterCvarsAndCommands(void) {
	if (g_CvarsRegistered) return;
	g_CvarsRegistered = true;

	g_pEnable        = RegisterAndGetCvar(&g_CvarEnable);
	g_pDashSpeed     = RegisterAndGetCvar(&g_CvarDashSpeed);
	g_pSlideSpeed    = RegisterAndGetCvar(&g_CvarSlideSpeed);
	g_pSlamSpeed     = RegisterAndGetCvar(&g_CvarSlamSpeed);
	g_pSlamJumpSpeed = RegisterAndGetCvar(&g_CvarSlamJumpSpeed);
	g_pSlamSlideSpeed= RegisterAndGetCvar(&g_CvarSlamSlideSpeed);
	g_pWalljumpPush  = RegisterAndGetCvar(&g_CvarWalljumpPush);
	g_pWalljumpZ     = RegisterAndGetCvar(&g_CvarWalljumpZ);
	g_pWhiplashSpeed = RegisterAndGetCvar(&g_CvarWhiplashSpeed);
	g_pGravity       = RegisterAndGetCvar(&g_CvarGravity);
	g_pJumpSpeed     = RegisterAndGetCvar(&g_CvarJumpSpeed);
	g_pWalkSpeed     = RegisterAndGetCvar(&g_CvarWalkSpeed);

	g_engfuncs.pfnAddServerCommand((char *)"uk_toggle",       Cmd_UkToggle);
	g_engfuncs.pfnAddServerCommand((char *)"uk_status",       Cmd_UkStatus);
	g_engfuncs.pfnAddServerCommand((char *)"uk_srv_whiplash", Cmd_UkSrvWhiplash);
	g_engfuncs.pfnAddServerCommand((char *)"uk_srv_state",    Cmd_UkSrvState);
	g_engfuncs.pfnAddServerCommand((char *)"uk_srv_event",    Cmd_UkSrvEvent);
	g_engfuncs.pfnAddServerCommand((char *)"uk_srv_fx",       Cmd_UkSrvFx);
}

/* --- DLL_FUNCTIONS Hooks (Pre & Post) --- */

static void Hook_GameInit(void) {
	RegisterCvarsAndCommands();
	RegisterAllUserMsgs();
	RETURN_META(MRES_IGNORED);
}

static void Hook_ServerActivate(edict_t *pEdictList, int edictCount, int clientMax) {
	(void)pEdictList;
	(void)edictCount;
	(void)clientMax;
	RegisterAllUserMsgs();
	if (gpMetaUtilFuncs && gpMetaUtilFuncs->pfnLogMessage) {
		LOG_MESSAGE(PLID, "UserMsgs ready: UKToggle=%d UKState=%d UKWhiplash=%d UKEvent=%d UKFx=%d",
			g_MsgToggle, g_MsgState, g_MsgWhiplash, g_MsgEvent, g_MsgFx);
	}
	for (int i = 1; i <= 32; ++i) {
		ResetPlayerState(i, NULL);
	}
	g_ForceCvarSync = true;
	RETURN_META(MRES_IGNORED);
}

static void Hook_StartFrame(void) {
	bool nowEnabled = (g_pEnable ? (g_pEnable->value != 0.0f) : false);
	if (g_ForceCvarSync || (nowEnabled != g_UkEnabled)) {
		bool changed = (nowEnabled != g_UkEnabled);
		bool wasForce = g_ForceCvarSync;
		g_ForceCvarSync = false;
		ApplyModeCvarsAndBroadcast(nowEnabled, changed || wasForce);
	} else if (g_UkEnabled) {
		/* Keep sv_maxvelocity/sv_maxspeed valid if server.cfg or map change reset them */
		if (g_engfuncs.pfnCVarGetFloat("sv_maxvelocity") < UK_SV_MAXVELOCITY_ON) {
			g_engfuncs.pfnCVarSetFloat("sv_maxvelocity", UK_SV_MAXVELOCITY_ON);
		}
		if (g_engfuncs.pfnCVarGetFloat("sv_maxspeed") < UK_SV_MAXSPEED_ON) {
			g_engfuncs.pfnCVarSetFloat("sv_maxspeed", UK_SV_MAXSPEED_ON);
		}
	}

	/* Authoritative periodic 1-byte UKToggle sync so clients can never desync after HUD_VidInit/reconnect */
	if (gpGlobals && g_MsgToggle > 0) {
		float now = gpGlobals->time;
		int8_t curVal = g_UkEnabled ? 1 : 0;
		int maxc = (gpGlobals->maxClients > 0 && gpGlobals->maxClients <= 32) ? gpGlobals->maxClients : 32;
		for (int i = 1; i <= maxc; ++i) {
			edict_t *e = GetEdictByIndex(i);
			if (!IsHumanConnected(e)) continue;
			if (g_LastSentToggleVal[i] != curVal || fabsf(now - g_LastToggleSyncTime[i]) >= 2.0f) {
				SendUKToggle(e, g_UkEnabled);
			}
		}
	}
	RETURN_META(MRES_IGNORED);
}

static void Hook_ClientPutInServer(edict_t *pEntity) {
	int idx = GetEdictIndex(pEntity);
	if (IsValidPlayerIdx(idx)) {
		ResetPlayerState(idx, pEntity);
	}
	SendUKToggle(pEntity, g_UkEnabled);
	RETURN_META(MRES_IGNORED);
}

static void Hook_ClientDisconnect(edict_t *pEntity) {
	int idx = GetEdictIndex(pEntity);
	if (IsValidPlayerIdx(idx)) {
		ResetPlayerState(idx, pEntity);
	}
	RETURN_META(MRES_IGNORED);
}

static void Hook_CmdStart(const edict_t *player, const struct usercmd_s *cmd, unsigned int random_seed) {
	(void)player;
	(void)cmd;
	(void)random_seed;
	RETURN_META(MRES_IGNORED);
}

static void Hook_CmdEnd(const edict_t *player) {
	(void)player;
	RETURN_META(MRES_IGNORED);
}

static void Hook_PlayerPreThink_Post(edict_t *pEntity) {
	if (!pEntity || pEntity->free) {
		RETURN_META(MRES_IGNORED);
	}
	int idx = GetEdictIndex(pEntity);
	if (IsValidPlayerIdx(idx)) {
		/* Reset packed movement state on alive spawn transition (!= DEAD_NO -> DEAD_NO) */
		if (g_PrevDeadflag[idx] != DEAD_NO && pEntity->v.deadflag == DEAD_NO) {
			g_PackedState[idx] = 0u;
			g_SlamImpactSeq[idx] = 0u;
			g_SlamStorageSeq[idx] = 0u;
			g_WhiplashActive[idx] = false;
			g_WhiplashMode[idx] = UK_WHIP_NONE;
			pEntity->v.fuser1 = 0.0f;
			pEntity->v.fuser3 = 0.0f;
			pEntity->v.iuser4 = 0;
			pEntity->v.fuser4 = 0.0f;
			pEntity->v.euser2 = NULL;
			if (IsHumanConnected(pEntity)) {
				SendUKToggle(pEntity, g_UkEnabled);
			}
		}
		g_PrevDeadflag[idx] = pEntity->v.deadflag;
	}
	if (g_UkEnabled) {
		pEntity->v.fuser2 = 0.0f;
	}
	RETURN_META(MRES_IGNORED);
}

static void Hook_PM_Move(struct playermove_s *ppmove, qboolean server) {
	(void)server;
	if (!g_UkEnabled || !ppmove) {
		RETURN_META(MRES_IGNORED);
	}

	int playerIdx = ppmove->player_index + 1;
	if (!IsValidPlayerIdx(playerIdx)) {
		RETURN_META(MRES_IGNORED);
	}

	if (ppmove->dead || ppmove->deadflag != DEAD_NO || ppmove->spectator || ppmove->movetype != MOVETYPE_WALK) {
		RETURN_META(MRES_IGNORED);
	}

	edict_t *ent = GetEdictByIndex(playerIdx);

	/* Restore authoritative packed state before PM_Move (guards against mp.dll PreThink clobber) */
	UK_SplitPacked21(g_PackedState[playerIdx], &ppmove->fuser1, &ppmove->fuser3, &ppmove->iuser4);

	bool whip_active = false;
	const float *whip_target = NULL;
	if (ent && !ent->free && ent->v.euser2 == ent) {
		whip_active = true;
		whip_target = ent->v.vuser1;
		ppmove->vuser1[0] = ent->v.vuser1[0];
		ppmove->vuser1[1] = ent->v.vuser1[1];
		ppmove->vuser1[2] = ent->v.vuser1[2];
	} else if (g_WhiplashActive[playerIdx] && g_WhiplashMode[playerIdx] == UK_WHIP_PULL_SELF) {
		whip_active = true;
		whip_target = g_WhiplashTarget[playerIdx];
	}

	UKPhysicsConfig cfg = BuildPhysicsConfig();
	UKMoveOutput out;
	if (!UK_PM_Move(ppmove, &cfg, true, whip_active, whip_target, &out)) {
		RETURN_META(MRES_IGNORED);
	}

	/* Save authoritative packed state after PM_Move */
	g_PackedState[playerIdx] = UK_JoinPacked21(ppmove->fuser1, ppmove->fuser3, ppmove->iuser4);

	if (out.evt_mask & UK_MOVEEVT_SLAM_IMPACT) {
		g_SlamImpactSeq[playerIdx] = (uint8_t)((g_SlamImpactSeq[playerIdx] + 1u) & 0xFu);
	}
	if (out.evt_mask & UK_MOVEEVT_SLAM_STORAGE) {
		g_SlamStorageSeq[playerIdx] = (uint8_t)((g_SlamStorageSeq[playerIdx] + 1u) & 0xFu);
	}

	if (ent && !ent->free) {
		ent->v.fuser4 = UK_PackServerFuser4(
			out.has_iframes,
			out.is_sliding,
			out.is_slamming,
			out.is_whiplash_pulling,
			g_SlamImpactSeq[playerIdx],
			g_SlamStorageSeq[playerIdx],
			out.walljumps_used,
			out.stamina_0_300);

		uint8_t flags_mask = 0u;
		if (out.is_sliding)          flags_mask |= UK_FLAG_SLIDING;
		if (out.is_slamming)         flags_mask |= UK_FLAG_SLAMMING;
		if (out.is_whiplash_pulling) flags_mask |= UK_FLAG_WHIPLASH;
		if (out.has_iframes)         flags_mask |= UK_FLAG_IFRAME;
		if (out.is_slam_grace)       flags_mask |= UK_FLAG_SLAM_GRACE;
		flags_mask |= (uint8_t)((out.walljumps_used & 0x3u) << UK_FLAG_WALLJUMP_SHIFT);
		if (out.is_dashing)          flags_mask |= UK_FLAG_DASHING;

		float now = gpGlobals ? gpGlobals->time : 0.0f;
		int stam_diff = (int)out.stamina_0_300 - (int)g_LastSentStamina[playerIdx];
		if (stam_diff < 0) stam_diff = -stam_diff;

		if (flags_mask != g_LastStateMask[playerIdx] ||
		    stam_diff >= 10 ||
		    (out.stamina_0_300 == UK_MAX_STAMINA && g_LastSentStamina[playerIdx] != UK_MAX_STAMINA) ||
		    fabsf(now - g_LastStateSentTime[playerIdx]) >= 0.05f) {
			SendUKState(playerIdx, ent, out.stamina_0_300, flags_mask);
			g_LastStateSentTime[playerIdx] = now;
			g_LastStateMask[playerIdx]     = flags_mask;
			g_LastSentStamina[playerIdx]   = out.stamina_0_300;
		}
	}

	RETURN_META(MRES_SUPERCEDE);
}

static void Hook_UpdateClientData_Post(const struct edict_s *ent, int sendweapons, struct clientdata_s *cd) {
	(void)sendweapons;
	if (!g_UkEnabled || !ent || ent->free || !cd) {
		RETURN_META(MRES_IGNORED);
	}
	if (ent->v.deadflag == DEAD_NO && ent->v.iuser1 == 0) {
		int idx = GetEdictIndex(ent);
		if (IsValidPlayerIdx(idx)) {
			UK_SplitPacked21(g_PackedState[idx], &cd->fuser1, &cd->fuser3, &cd->iuser4);
		}
	}
	RETURN_META(MRES_IGNORED);
}

/* --- Metamod 5:13 Required Exports --- */

extern "C" void __stdcall GiveFnptrsToDll(enginefuncs_t *pengfuncsFromEngine, globalvars_t *pGlobals) {
	memcpy(&g_engfuncs, pengfuncsFromEngine, sizeof(g_engfuncs));
	gpGlobals = pGlobals;
}

extern "C" void Meta_Init(void) {
	(void)s_ukBuildSignature;
	for (int i = 0; i <= 32; ++i) {
		g_PackedState[i] = 0u;
		g_SlamImpactSeq[i] = 0u;
		g_SlamStorageSeq[i] = 0u;
		g_PrevDeadflag[i] = DEAD_DEAD;
		g_LastStateSentTime[i] = -10.0f;
		g_LastStateMask[i] = 0xFFu;
		g_LastSentStamina[i] = 0xFFFFu;
		g_WhiplashActive[i] = false;
		g_WhiplashMode[i] = UK_WHIP_NONE;
		g_WhiplashTargetEnt[i] = 0;
		g_WhiplashTarget[i][0] = g_WhiplashTarget[i][1] = g_WhiplashTarget[i][2] = 0.0f;
		g_RailCdX10[i] = 0;
		g_WhipCdX10[i] = 0;
		g_StyleRank[i] = UK_STYLE_NONE;
		g_StylePts[i] = 0;
		g_ActiveWeapon[i] = UK_WPN_NONE;
		g_LastSentToggleVal[i] = -1;
		g_LastToggleSyncTime[i] = -10.0f;
	}
}

extern "C" int Meta_Query(const char *interfaceVersion, plugin_info_t **pPlugInfo, mutil_funcs_t *pMetaUtilFuncs) {
	(void)interfaceVersion;
	*pPlugInfo = &Plugin_info;
	gpMetaUtilFuncs = pMetaUtilFuncs;
	return 1;
}

extern "C" int Meta_Attach(PLUG_LOADTIME now, META_FUNCTIONS *pFunctionTable, meta_globals_t *pMGlobals, gamedll_funcs_t *pGamedllFuncs) {
	(void)now;
	if (!pFunctionTable || !pMGlobals || !pGamedllFuncs) {
		return 0;
	}
	gpMetaGlobals  = pMGlobals;
	gpGamedllFuncs = pGamedllFuncs;

	memset(pFunctionTable, 0, sizeof(META_FUNCTIONS));
	pFunctionTable->pfnGetEntityAPI2      = GetEntityAPI2;
	pFunctionTable->pfnGetEntityAPI2_Post = GetEntityAPI2_Post;

	RegisterCvarsAndCommands();
	if (gpMetaUtilFuncs && gpMetaUtilFuncs->pfnLogMessage) {
		LOG_MESSAGE(PLID, "ULTRAKILL Metamod plugin attached (%s)", s_ukBuildSignature);
	}
	return 1;
}

extern "C" int Meta_Detach(PLUG_LOADTIME now, PL_UNLOAD_REASON reason) {
	(void)now;
	(void)reason;
	return 1;
}

extern "C" int GetEntityAPI2(DLL_FUNCTIONS *pFunctionTable, int *interfaceVersion) {
	if (!pFunctionTable || !interfaceVersion) return 0;
	if (*interfaceVersion != INTERFACE_VERSION) {
		*interfaceVersion = INTERFACE_VERSION;
		return 0;
	}
	memset(pFunctionTable, 0, sizeof(DLL_FUNCTIONS));
	memset(&g_FunctionTable, 0, sizeof(DLL_FUNCTIONS));

	g_FunctionTable.pfnGameInit         = Hook_GameInit;
	g_FunctionTable.pfnServerActivate   = Hook_ServerActivate;
	g_FunctionTable.pfnStartFrame       = Hook_StartFrame;
	g_FunctionTable.pfnClientPutInServer= Hook_ClientPutInServer;
	g_FunctionTable.pfnClientDisconnect = Hook_ClientDisconnect;
	g_FunctionTable.pfnCmdStart         = Hook_CmdStart;
	g_FunctionTable.pfnCmdEnd           = Hook_CmdEnd;
	g_FunctionTable.pfnPM_Move          = Hook_PM_Move;

	memcpy(pFunctionTable, &g_FunctionTable, sizeof(DLL_FUNCTIONS));
	return 1;
}

extern "C" int GetEntityAPI2_Post(DLL_FUNCTIONS *pFunctionTable, int *interfaceVersion) {
	if (!pFunctionTable || !interfaceVersion) return 0;
	if (*interfaceVersion != INTERFACE_VERSION) {
		*interfaceVersion = INTERFACE_VERSION;
		return 0;
	}
	memset(pFunctionTable, 0, sizeof(DLL_FUNCTIONS));
	memset(&g_FunctionTablePost, 0, sizeof(DLL_FUNCTIONS));

	g_FunctionTablePost.pfnPlayerPreThink   = Hook_PlayerPreThink_Post;
	g_FunctionTablePost.pfnUpdateClientData = Hook_UpdateClientData_Post;

	memcpy(pFunctionTable, &g_FunctionTablePost, sizeof(DLL_FUNCTIONS));
	return 1;
}
