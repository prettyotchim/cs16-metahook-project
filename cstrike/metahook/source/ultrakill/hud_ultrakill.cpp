#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#endif
#include <metahook.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include <cvardef.h>
#include <entity_state.h>
#include <usercmd.h>
#include <ref_params.h>
#include <pm_defs.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "hud_ultrakill.h"
#include "fx_ultrakill.h"

static UKClientState g_UkState;
static fn_parsefunc g_pfnOrigSvcNewUserMsg = NULL;
static cvar_t *g_pCvarAutoBinds = NULL;
static double s_lastFrameTime = 0.0;
static float s_lastUpdateClientTime = 0.0f;

/* Bounds-checked GoldSrc UserMsg reader (avoids HLSDK/common/parsemsg.cpp macro pollution) */
class UKMsgReader {
public:
	UKMsgReader(const void *pbuf, int iSize)
		: m_buf(reinterpret_cast<const uint8_t *>(pbuf))
		, m_size((pbuf && iSize > 0) ? iSize : 0)
		, m_read(0)
		, m_bad(false)
	{
	}

	bool Bad(void) const { return m_bad; }

	int ReadByte(void) {
		if (!m_buf || m_read + 1 > m_size) {
			m_bad = true;
			return 0;
		}
		return (int)m_buf[m_read++];
	}

	int ReadShort(void) {
		if (!m_buf || m_read + 2 > m_size) {
			m_bad = true;
			return 0;
		}
		uint16_t lo = (uint16_t)m_buf[m_read];
		uint16_t hi = (uint16_t)m_buf[m_read + 1];
		m_read += 2;
		return (int)(int16_t)(lo | (hi << 8));
	}

	float ReadCoord(void) {
		return (float)ReadShort() * (1.0f / 8.0f);
	}

	void ReadString(char *out, int maxlen) {
		if (!out || maxlen <= 0) return;
		out[0] = '\0';
		if (!m_buf) {
			m_bad = true;
			return;
		}
		int pos = 0;
		bool foundNull = false;
		while (m_read < m_size) {
			uint8_t ch = m_buf[m_read++];
			if (ch == 0) {
				foundNull = true;
				break;
			}
			if (pos < maxlen - 1) {
				out[pos++] = (char)ch;
			}
		}
		out[pos] = '\0';
		if (!foundNull) {
			m_bad = true;
		}
	}

private:
	const uint8_t *m_buf;
	int m_size;
	int m_read;
	bool m_bad;
};

static void UK_ResetTransientState(bool clearEnabled) {
	if (clearEnabled) {
		g_UkState.enabled = false;
		g_UkState.explicitlyDisabled = false;
		g_UkState.hasReceivedToggle = false;
	}
	g_UkState.serverStamina = UK_MAX_STAMINA;
	g_UkState.flagsMask = 0u;
	g_UkState.railCdX10 = 0;
	g_UkState.whipCdX10 = 0;
	g_UkState.styleRank = UK_STYLE_NONE;
	g_UkState.stylePts = 0;
	g_UkState.activeWeapon = UK_WPN_NONE;

	g_UkState.whipActive = false;
	g_UkState.whipMode = UK_WHIP_NONE;
	g_UkState.whipTargetEnt = 0;
	g_UkState.whipTarget[0] = 0.0f;
	g_UkState.whipTarget[1] = 0.0f;
	g_UkState.whipTarget[2] = 0.0f;
	g_UkState.sawServerWhipPull = false;

	g_UkState.hasPredData = false;
	memset(&g_UkState.lastPredOut, 0, sizeof(g_UkState.lastPredOut));
	g_UkState.lastPredOut.stamina_0_300 = UK_MAX_STAMINA;
	memset(g_UkState.predVelocity, 0, sizeof(g_UkState.predVelocity));
	memset(g_UkState.predOrigin, 0, sizeof(g_UkState.predOrigin));
	memset(g_UkState.cachedClientVel, 0, sizeof(g_UkState.cachedClientVel));
	g_UkState.cachedClientViewOfsZ = UK_VIEW_OFS_STAND;
	g_UkState.cachedClientFlags = 0;
	g_UkState.cachedClientDeadflag = 0;
	g_UkState.hasCachedPostRun = false;

	g_UkState.smoothFovDelta = 0.0f;
	g_UkState.smoothRoll = 0.0f;
	g_UkState.smoothViewOfsZ = UK_VIEW_OFS_STAND;
	g_UkState.hitstopEndTime = 0.0f;
	g_UkState.parryFlashEndTime = 0.0f;
	g_UkState.localDead = false;
	g_UkState.camValid = false;

	g_UkState.keyDash = false;
	g_UkState.dashQueued = false;
	g_UkState.keySlide = false;
	g_UkState.keySlam = false;
	g_UkState.slamQueued = false;
	g_UkState.keyWhiplash = false;
	g_UkState.prevButtons = 0u;
	g_UkState.lastSideMove = 0.0f;
	g_UkState.lastForwardMove = 0.0f;

	g_UkState.feedCount = 0;
	memset(g_UkState.feed, 0, sizeof(g_UkState.feed));
	g_UkState.hasPlayedPredSound = false;
	g_UkState.lastPredSoundTimeMs = 0u;

	UK_FxReset();
}

static void PushStyleFeed(uint8_t evtType, const char *label) {
	if (!label || !label[0]) return;
	float now = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0f;

	if (g_UkState.feedCount >= UK_STYLE_FEED_MAX) {
		for (int i = 1; i < UK_STYLE_FEED_MAX; ++i) {
			g_UkState.feed[i - 1] = g_UkState.feed[i];
		}
		g_UkState.feedCount = UK_STYLE_FEED_MAX - 1;
	}

	UKStyleFeedEntry &e = g_UkState.feed[g_UkState.feedCount++];
	snprintf(e.label, sizeof(e.label), "%s", label);
	e.expireTime = now + 2.5f;
	e.evtType = evtType;
}

/* --- UserMsg Handlers --- */

static int MsgFunc_UKToggle(const char *pszName, int iSize, void *pbuf) {
	UKMsgReader r(pbuf, iSize);
	int en = r.ReadByte();
	if (!r.Bad()) {
		bool nextEnabled = (en != 0);
		bool prevEnabled = g_UkState.enabled;
		bool firstSync = !g_UkState.hasReceivedToggle;
		bool changed = (nextEnabled != prevEnabled);

		g_UkState.hasReceivedToggle = true;
		g_UkState.enabled = nextEnabled;
		g_UkState.explicitlyDisabled = !nextEnabled;

		if (changed) {
			UK_ResetTransientState(false);
			if (gEngfuncs.Con_Printf) {
				gEngfuncs.Con_Printf("[ULTRAKILL] Client mode %s\n", nextEnabled ? "ENABLED" : "DISABLED (Normal CSDM restored)");
			}
			bool autoBinds = (!g_pCvarAutoBinds || g_pCvarAutoBinds->value != 0.0f);
			if (autoBinds && gEngfuncs.pfnClientCmd) {
				if (nextEnabled) {
					gEngfuncs.pfnClientCmd("exec ultrakill_user.cfg\n");
				} else {
					gEngfuncs.pfnClientCmd("exec csdm_user.cfg\n");
				}
			}
		} else if (firstSync && !nextEnabled) {
			UK_ResetTransientState(false);
		}
	}
	return 1;
}

static int MsgFunc_UKState(const char *pszName, int iSize, void *pbuf) {
	UKMsgReader r(pbuf, iSize);
	int stamina = r.ReadShort();
	int flags = r.ReadByte();
	int railCdX10 = r.ReadShort();
	int whipCdX10 = r.ReadShort();
	int styleRank = r.ReadByte();
	int stylePts = r.ReadShort();
	int activeWpn = r.ReadByte();

	if (!r.Bad()) {
		/* UKToggle is the sole authority for enabling/disabling ULTRAKILL on the client */
		if (!g_UkState.enabled) {
			return 1;
		}
		if (stamina < 0) stamina = 0;
		if (stamina > (int)UK_MAX_STAMINA) stamina = (int)UK_MAX_STAMINA;
		g_UkState.serverStamina = (uint16_t)stamina;
		g_UkState.flagsMask = (uint8_t)flags;
		g_UkState.railCdX10 = (int16_t)railCdX10;
		g_UkState.whipCdX10 = (int16_t)whipCdX10;
		g_UkState.styleRank = (uint8_t)styleRank;
		g_UkState.stylePts = (int16_t)stylePts;
		g_UkState.activeWeapon = (uint8_t)activeWpn;

		if ((flags & UK_FLAG_WHIPLASH) != 0) {
			g_UkState.sawServerWhipPull = true;
		} else if (g_UkState.sawServerWhipPull) {
			g_UkState.whipActive = false;
			g_UkState.whipMode = UK_WHIP_NONE;
			g_UkState.sawServerWhipPull = false;
		}
	}
	return 1;
}

static int MsgFunc_UKWhiplash(const char *pszName, int iSize, void *pbuf) {
	UKMsgReader r(pbuf, iSize);
	int active = r.ReadByte();
	int mode = r.ReadByte();
	int targetEnt = r.ReadShort();
	float tx = r.ReadCoord();
	float ty = r.ReadCoord();
	float tz = r.ReadCoord();

	if (!r.Bad() && g_UkState.enabled) {
		g_UkState.whipActive = (active != 0);
		g_UkState.whipMode = (uint8_t)mode;
		g_UkState.whipTargetEnt = targetEnt;
		g_UkState.whipTarget[0] = tx;
		g_UkState.whipTarget[1] = ty;
		g_UkState.whipTarget[2] = tz;
		g_UkState.sawServerWhipPull = false;
		if (!g_UkState.whipActive) {
			g_UkState.whipMode = UK_WHIP_NONE;
		}
	}
	return 1;
}

static int MsgFunc_UKEvent(const char *pszName, int iSize, void *pbuf) {
	UKMsgReader r(pbuf, iSize);
	int evtType = r.ReadByte();
	int param1 = r.ReadByte();
	int param2 = r.ReadShort();
	char label[32];
	r.ReadString(label, sizeof(label));
	(void)param1;
	(void)param2;

	if (!r.Bad() && g_UkState.enabled) {
		float now = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0f;
		if (evtType == UK_EVT_PARRY || evtType == UK_EVT_HITSTOP) {
			g_UkState.hitstopEndTime = now + 0.060f;
			g_UkState.parryFlashEndTime = now + 0.10f;
		}
		if (label[0] != '\0') {
			PushStyleFeed((uint8_t)evtType, label);
		}
	}
	return 1;
}

static int MsgFunc_UKFx(const char *pszName, int iSize, void *pbuf) {
	UKMsgReader r(pbuf, iSize);
	int fxType = r.ReadByte();
	float p1[3], p2[3];
	p1[0] = r.ReadCoord();
	p1[1] = r.ReadCoord();
	p1[2] = r.ReadCoord();
	p2[0] = r.ReadCoord();
	p2[1] = r.ReadCoord();
	p2[2] = r.ReadCoord();
	int cr = r.ReadByte();
	int cg = r.ReadByte();
	int cb = r.ReadByte();

	if (!r.Bad() && g_UkState.enabled) {
		UK_FxSpawn((uint8_t)fxType, p1, p2, (uint8_t)cr, (uint8_t)cg, (uint8_t)cb);
	}
	return 1;
}

static void EnsureSingleUserMsg(const char *name, pfnUserMsgHook handler) {
	if (!g_pMetaHookAPI || !g_pMetaHookAPI->FindUserMsgHook || !g_pMetaHookAPI->HookUserMsg) return;
	usermsg_t *msg = g_pMetaHookAPI->FindUserMsgHook(name);
	if (msg && msg->function != handler) {
		g_pMetaHookAPI->HookUserMsg(name, handler);
		if (gEngfuncs.Con_Printf) {
			gEngfuncs.Con_Printf("[ULTRAKILL] Hooked UserMsg: %s (id=%d)\n", name, msg->index);
		}
	}
}

static void UK_EnsureUserMsgHooks(void) {
	EnsureSingleUserMsg(UK_MSG_TOGGLE,   MsgFunc_UKToggle);
	EnsureSingleUserMsg(UK_MSG_STATE,    MsgFunc_UKState);
	EnsureSingleUserMsg(UK_MSG_WHIPLASH, MsgFunc_UKWhiplash);
	EnsureSingleUserMsg(UK_MSG_EVENT,    MsgFunc_UKEvent);
	EnsureSingleUserMsg(UK_MSG_FX,       MsgFunc_UKFx);
}

static void Hook_SVC_NewUserMsg(void) {
	if (g_pfnOrigSvcNewUserMsg) {
		g_pfnOrigSvcNewUserMsg();
	}
	UK_EnsureUserMsgHooks();
}

/* --- Console Commands --- */

static void Cmd_PlusDash(void) {
	if (!g_UkState.enabled) return;
	g_UkState.keyDash = true;
	g_UkState.dashQueued = true;
}

static void Cmd_MinusDash(void) {
	g_UkState.keyDash = false;
	if (!g_UkState.enabled) {
		g_UkState.dashQueued = false;
	}
}

static void Cmd_PlusSlide(void) {
	if (!g_UkState.enabled) return;
	g_UkState.keySlide = true;
}

static void Cmd_MinusSlide(void) {
	g_UkState.keySlide = false;
}

static void Cmd_PlusSlam(void) {
	if (!g_UkState.enabled) return;
	g_UkState.keySlam = true;
	g_UkState.slamQueued = true;
}

static void Cmd_MinusSlam(void) {
	g_UkState.keySlam = false;
	if (!g_UkState.enabled) {
		g_UkState.slamQueued = false;
	}
}

static void Cmd_PlusWhiplash(void) {
	if (!g_UkState.enabled) return;
	g_UkState.keyWhiplash = true;
	if (gEngfuncs.pfnServerCmd) {
		gEngfuncs.pfnServerCmd("+uk_whiplash\n");
	}
}

static void Cmd_MinusWhiplash(void) {
	g_UkState.keyWhiplash = false;
	g_UkState.whipActive = false;
	g_UkState.whipMode = UK_WHIP_NONE;
	g_UkState.sawServerWhipPull = false;
	if (g_UkState.enabled && gEngfuncs.pfnServerCmd) {
		gEngfuncs.pfnServerCmd("-uk_whiplash\n");
	}
}

static void ForwardServerAbilityCmd(const char *cmdLine) {
	if (g_UkState.enabled && gEngfuncs.pfnServerCmd) {
		gEngfuncs.pfnServerCmd(cmdLine);
	}
}

static void Cmd_Parry(void)      { ForwardServerAbilityCmd("uk_parry\n"); }
static void Cmd_Coin(void)       { ForwardServerAbilityCmd("uk_coin\n"); }
static void Cmd_Railcannon(void) { ForwardServerAbilityCmd("uk_railcannon\n"); }
static void Cmd_Rocket(void)     { ForwardServerAbilityCmd("uk_rocket\n"); }
static void Cmd_Marksman(void)   { ForwardServerAbilityCmd("uk_marksman\n"); }
static void Cmd_Shotgun(void)    { ForwardServerAbilityCmd("uk_shotgun\n"); }

static void Cmd_Toggle(void) {
	if (!gEngfuncs.pfnServerCmd) return;
	if (gEngfuncs.Cmd_Argc && gEngfuncs.Cmd_Argc() >= 2 && gEngfuncs.Cmd_Argv) {
		const char *arg = gEngfuncs.Cmd_Argv(1);
		char buf[64];
		snprintf(buf, sizeof(buf), "uk_toggle %s\n", arg ? arg : "");
		gEngfuncs.pfnServerCmd(buf);
	} else {
		gEngfuncs.pfnServerCmd("uk_toggle\n");
	}
}

static void Cmd_BindDefaults(void) {
	if (!gEngfuncs.pfnClientCmd) return;
	gEngfuncs.pfnClientCmd("exec ultrakill_user.cfg\n");
	if (gEngfuncs.Con_Printf) {
		gEngfuncs.Con_Printf("[ULTRAKILL] Applied ULTRAKILL keybinds (exec ultrakill_user.cfg)\n");
	}
}

static void Cmd_RestoreBinds(void) {
	if (!gEngfuncs.pfnClientCmd) return;
	gEngfuncs.pfnClientCmd("exec csdm_user.cfg\n");
	if (gEngfuncs.Con_Printf) {
		gEngfuncs.Con_Printf("[ULTRAKILL] Restored Normal CSDM keybinds (exec csdm_user.cfg)\n");
	}
}

/* --- Public Lifecycle & Hook Implementations --- */

bool UK_IsEnabled(void) {
	return g_UkState.enabled;
}

const UKClientState *UK_GetClientState(void) {
	return &g_UkState;
}

void UK_HudInit(void) {
	memset(&g_UkState, 0, sizeof(g_UkState));
	UK_ResetTransientState(true);
	UK_FxInit();

	if (gEngfuncs.pfnAddCommand) {
		gEngfuncs.pfnAddCommand("+uk_dash", Cmd_PlusDash);
		gEngfuncs.pfnAddCommand("-uk_dash", Cmd_MinusDash);
		gEngfuncs.pfnAddCommand("+uk_slide", Cmd_PlusSlide);
		gEngfuncs.pfnAddCommand("-uk_slide", Cmd_MinusSlide);
		gEngfuncs.pfnAddCommand("+uk_slam", Cmd_PlusSlam);
		gEngfuncs.pfnAddCommand("-uk_slam", Cmd_MinusSlam);
		gEngfuncs.pfnAddCommand("+uk_whiplash", Cmd_PlusWhiplash);
		gEngfuncs.pfnAddCommand("-uk_whiplash", Cmd_MinusWhiplash);
		gEngfuncs.pfnAddCommand("uk_parry", Cmd_Parry);
		gEngfuncs.pfnAddCommand("uk_coin", Cmd_Coin);
		gEngfuncs.pfnAddCommand("uk_railcannon", Cmd_Railcannon);
		gEngfuncs.pfnAddCommand("uk_rocket", Cmd_Rocket);
		gEngfuncs.pfnAddCommand("uk_marksman", Cmd_Marksman);
		gEngfuncs.pfnAddCommand("uk_shotgun", Cmd_Shotgun);
		gEngfuncs.pfnAddCommand("uk_toggle", Cmd_Toggle);
		gEngfuncs.pfnAddCommand("uk_bind_defaults", Cmd_BindDefaults);
		gEngfuncs.pfnAddCommand("uk_restore_binds", Cmd_RestoreBinds);
	}

	if (gEngfuncs.pfnRegisterVariable) {
		g_pCvarAutoBinds = gEngfuncs.pfnRegisterVariable("uk_auto_binds", "1", FCVAR_ARCHIVE);
	}

	if (g_pMetaHookAPI && g_pMetaHookAPI->HookCLParseFuncByName) {
		g_pfnOrigSvcNewUserMsg = g_pMetaHookAPI->HookCLParseFuncByName("svc_newusermsg", Hook_SVC_NewUserMsg);
	}

	UK_EnsureUserMsgHooks();

	if (gEngfuncs.Con_Printf) {
		gEngfuncs.Con_Printf("[ULTRAKILL] Client plugin initialized (svc_newusermsg=%s)\n",
			g_pfnOrigSvcNewUserMsg ? "HOOKED" : "MISSING");
	}
}

void UK_HudVidInit(void) {
	/* New map load or server change: start clean OFF until server sends authoritative UKToggle */
	UK_ResetTransientState(true);
	UK_EnsureUserMsgHooks();
}

void UK_HudShutdown(void) {
	UK_FxShutdown();
	UK_ResetTransientState(true);
}

void UK_HudReset(void) {
	/* Preserve authoritative enabled/explicitlyDisabled across round restarts; only clear transient FX/input */
	UK_ResetTransientState(false);
}

void UK_HudFrame(double time) {
	s_lastFrameTime = time;
	(void)s_lastFrameTime;
	UK_EnsureUserMsgHooks();
}

void UK_HudPlayerMoveInit(struct playermove_s *ppmove) {
	(void)ppmove;
}

bool UK_HudPlayerMove(struct playermove_s *ppmove, qboolean server) {
	(void)server;
	if (!g_UkState.enabled || !ppmove) {
		return false;
	}

	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	const bool whipActive = (g_UkState.whipActive && g_UkState.whipMode == UK_WHIP_PULL_SELF);
	UKMoveOutput out;

	if (!UK_PM_Move(ppmove, &cfg, true, whipActive, g_UkState.whipTarget, &out)) {
		return false;
	}

	g_UkState.lastPredOut = out;
	g_UkState.predVelocity[0] = ppmove->velocity[0];
	g_UkState.predVelocity[1] = ppmove->velocity[1];
	g_UkState.predVelocity[2] = ppmove->velocity[2];
	g_UkState.predOrigin[0] = ppmove->origin[0];
	g_UkState.predOrigin[1] = ppmove->origin[1];
	g_UkState.predOrigin[2] = ppmove->origin[2];
	g_UkState.hasPredData = true;

	if (ppmove->runfuncs != 0 && out.evt_mask != 0) {
		uint32_t nowMs = (ppmove->time > 0.0f) ? (uint32_t)(ppmove->time * 1000.0f) : 0u;
		if (!g_UkState.hasPlayedPredSound || (nowMs - g_UkState.lastPredSoundTimeMs >= 40u)) {
			if (out.evt_mask & UK_MOVEEVT_DASH) {
				if (gEngfuncs.pfnPlaySoundByName) {
					gEngfuncs.pfnPlaySoundByName("weapons/gauss2.wav", 0.30f);
				}
				g_UkState.lastPredSoundTimeMs = nowMs;
				g_UkState.hasPlayedPredSound = true;
			} else if (out.evt_mask & UK_MOVEEVT_WALLJUMP) {
				if (gEngfuncs.pfnPlaySoundByName) {
					gEngfuncs.pfnPlaySoundByName("buttons/blip1.wav", 0.25f);
				}
				g_UkState.lastPredSoundTimeMs = nowMs;
				g_UkState.hasPlayedPredSound = true;
			} else if (out.evt_mask & UK_MOVEEVT_SLAM_IMPACT) {
				if (gEngfuncs.pfnPlaySoundByName) {
					gEngfuncs.pfnPlaySoundByName("weapons/explode3.wav", 0.35f);
				}
				g_UkState.lastPredSoundTimeMs = nowMs;
				g_UkState.hasPlayedPredSound = true;
			}
		}
	}

	return true;
}

void UK_HudTxferPredictionData(struct clientdata_s *pcd, const struct clientdata_s *ppcd) {
	if (!g_UkState.enabled || !pcd || !ppcd) {
		return;
	}
	pcd->fuser1 = ppcd->fuser1;
	pcd->fuser3 = ppcd->fuser3;
	pcd->iuser4 = ppcd->iuser4;
}

void UK_HudPostRunCmd(struct local_state_s *from, struct local_state_s *to, struct usercmd_s *cmd, int runfuncs, double time, unsigned int random_seed) {
	(void)from;
	(void)cmd;
	(void)time;
	(void)random_seed;
	if (!g_UkState.enabled || !runfuncs || !to) {
		return;
	}
	g_UkState.cachedClientVel[0] = to->client.velocity[0];
	g_UkState.cachedClientVel[1] = to->client.velocity[1];
	g_UkState.cachedClientVel[2] = to->client.velocity[2];
	g_UkState.cachedClientViewOfsZ = to->client.view_ofs[2];
	g_UkState.cachedClientFlags = to->client.flags;
	g_UkState.cachedClientDeadflag = to->client.deadflag;
	g_UkState.hasCachedPostRun = true;
}

void UK_HudCreateMove(float frametime, struct usercmd_s *cmd, int active) {
	(void)frametime;
	if (!active || !cmd || !g_UkState.enabled) {
		g_UkState.dashQueued = false;
		g_UkState.slamQueued = false;
		return;
	}

	g_UkState.lastForwardMove = cmd->forwardmove;
	g_UkState.lastSideMove = cmd->sidemove;

	if (g_UkState.keyDash || g_UkState.dashQueued) {
		cmd->buttons |= UK_BTN_DASH;
		g_UkState.dashQueued = false;
	}

	if (g_UkState.keySlide || g_UkState.keySlam || g_UkState.slamQueued) {
		cmd->buttons |= UK_BTN_SLIDE;
		g_UkState.slamQueued = false;
	}

	if (g_UkState.whipActive && g_UkState.whipMode == UK_WHIP_PULL_SELF) {
		const bool risingJump = ((cmd->buttons & IN_JUMP) != 0) && ((g_UkState.prevButtons & IN_JUMP) == 0);
		const bool dashPressed = ((cmd->buttons & UK_BTN_DASH) != 0);

		if (risingJump || dashPressed || !g_UkState.keyWhiplash) {
			g_UkState.whipActive = false;
			g_UkState.whipMode = UK_WHIP_NONE;
			g_UkState.sawServerWhipPull = false;
			if (risingJump || dashPressed) {
				g_UkState.keyWhiplash = false;
				if (gEngfuncs.pfnServerCmd) {
					gEngfuncs.pfnServerCmd("-uk_whiplash\n");
				}
			}
		} else {
			cmd->buttons |= UK_BTN_WHIPLASH_PULL;
		}
	}

	g_UkState.prevButtons = cmd->buttons;
}

int UK_HudUpdateClientData(struct client_data_s *cdata, float flTime) {
	float dt = flTime - s_lastUpdateClientTime;
	if (flTime == flTime) {
		s_lastUpdateClientTime = flTime;
	}
	if (!(dt > 0.0f)) dt = 0.01f;
	else if (dt > 0.05f) dt = 0.05f;

	if (!g_UkState.enabled || !cdata || g_UkState.localDead) {
		g_UkState.smoothFovDelta = 0.0f;
		return 1;
	}

	const bool isScoped = (cdata->fov > 0.0f && cdata->fov < 75.0f);
	float targetDelta = 0.0f;

	if (!isScoped && !g_UkState.localDead) {
		const float *vel = g_UkState.hasCachedPostRun ? g_UkState.cachedClientVel
			: (g_UkState.hasPredData ? g_UkState.predVelocity : NULL);
		if (vel) {
			float speed = sqrtf(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]);
			if (speed > 360.0f) {
				targetDelta = (speed - 360.0f) * 0.015f;
				if (targetDelta > 16.0f) targetDelta = 16.0f;
			}
		}
	}

	float alpha = 1.0f - expf(-12.0f * dt);
	g_UkState.smoothFovDelta += (targetDelta - g_UkState.smoothFovDelta) * alpha;

	if (!isScoped && cdata->fov >= 75.0f) {
		cdata->fov += g_UkState.smoothFovDelta;
		if (cdata->fov > 145.0f) cdata->fov = 145.0f;
	}

	return 1;
}

void UK_HudCalcRefdef(struct ref_params_s *pparams) {
	if (!pparams || pparams->nextView != 0) return;

	g_UkState.localDead = (pparams->spectator != 0 || pparams->health <= 0 || pparams->intermission != 0);

	if (!g_UkState.enabled || g_UkState.localDead) {
		g_UkState.smoothRoll = 0.0f;
		g_UkState.smoothViewOfsZ = UK_VIEW_OFS_STAND;
		g_UkState.hitstopEndTime = 0.0f;
		g_UkState.camOrg[0] = pparams->vieworg[0];
		g_UkState.camOrg[1] = pparams->vieworg[1];
		g_UkState.camOrg[2] = pparams->vieworg[2];
		g_UkState.camFwd[0] = pparams->forward[0];
		g_UkState.camFwd[1] = pparams->forward[1];
		g_UkState.camFwd[2] = pparams->forward[2];
		g_UkState.camRight[0] = pparams->right[0];
		g_UkState.camRight[1] = pparams->right[1];
		g_UkState.camRight[2] = pparams->right[2];
		g_UkState.camUp[0] = pparams->up[0];
		g_UkState.camUp[1] = pparams->up[1];
		g_UkState.camUp[2] = pparams->up[2];
		g_UkState.camValid = true;
		return;
	}

	float dt = pparams->frametime;
	if (!(dt > 0.0f)) dt = 0.01f;
	else if (dt > 0.05f) dt = 0.05f;

	const bool isSliding = (g_UkState.hasPredData && g_UkState.lastPredOut.is_sliding) ||
		((g_UkState.flagsMask & UK_FLAG_SLIDING) != 0);

	/* 1. Slide camera roll */
	float targetRoll = 0.0f;
	if (isSliding) {
		if (g_UkState.lastSideMove < -10.0f) {
			targetRoll = -5.5f;
		} else if (g_UkState.lastSideMove > 10.0f) {
			targetRoll = 5.5f;
		} else {
			float lat = pparams->simvel[0] * pparams->right[0] + pparams->simvel[1] * pparams->right[1];
			targetRoll = (lat < -40.0f) ? -5.0f : 5.0f;
		}
	}
	float rollAlpha = 1.0f - expf(-18.0f * dt);
	g_UkState.smoothRoll += (targetRoll - g_UkState.smoothRoll) * rollAlpha;
	pparams->viewangles[2] += g_UkState.smoothRoll;

	/* 2. Smooth slide eye-height interpolation */
	float targetOfsZ = UK_VIEW_OFS_STAND;
	if (isSliding) {
		targetOfsZ = UK_VIEW_OFS_SLIDE;
	} else if ((g_UkState.hasCachedPostRun && (g_UkState.cachedClientFlags & FL_DUCKING) != 0) ||
		pparams->viewheight[2] < 15.0f) {
		targetOfsZ = UK_VIEW_OFS_DUCK;
	}
	float ofsAlpha = 1.0f - expf(-20.0f * dt);
	g_UkState.smoothViewOfsZ += (targetOfsZ - g_UkState.smoothViewOfsZ) * ofsAlpha;
	float deltaZ = g_UkState.smoothViewOfsZ - pparams->viewheight[2];
	if (deltaZ > 15.0f) deltaZ = 15.0f;
	if (deltaZ < -15.0f) deltaZ = -15.0f;
	pparams->vieworg[2] += deltaZ;

	/* 3. Hitstop camera punch / tilt */
	float now = pparams->time;
	if (now < g_UkState.hitstopEndTime) {
		float env = (g_UkState.hitstopEndTime - now) / 0.060f;
		if (env < 0.0f) env = 0.0f;
		if (env > 1.0f) env = 1.0f;
		pparams->viewangles[0] -= 2.2f * env;
		pparams->viewangles[2] += 3.2f * env;
	}

	if (gEngfuncs.pfnAngleVectors) {
		gEngfuncs.pfnAngleVectors(pparams->viewangles, pparams->forward, pparams->right, pparams->up);
	}

	g_UkState.camOrg[0] = pparams->vieworg[0];
	g_UkState.camOrg[1] = pparams->vieworg[1];
	g_UkState.camOrg[2] = pparams->vieworg[2];
	g_UkState.camFwd[0] = pparams->forward[0];
	g_UkState.camFwd[1] = pparams->forward[1];
	g_UkState.camFwd[2] = pparams->forward[2];
	g_UkState.camRight[0] = pparams->right[0];
	g_UkState.camRight[1] = pparams->right[1];
	g_UkState.camRight[2] = pparams->right[2];
	g_UkState.camUp[0] = pparams->up[0];
	g_UkState.camUp[1] = pparams->up[1];
	g_UkState.camUp[2] = pparams->up[2];
	g_UkState.camValid = true;
}

/* --- 2D HUD Drawing Helpers --- */

static void DrawRect2D(float x, float y, float w, float h, float r, float g, float b, float a) {
	if (w <= 0.0f || h <= 0.0f || a <= 0.0f) return;
	glColor4f(r, g, b, a);
	glBegin(GL_QUADS);
	glVertex2f(x, y);
	glVertex2f(x + w, y);
	glVertex2f(x + w, y + h);
	glVertex2f(x, y + h);
	glEnd();
}

static void DrawRectOutline2D(float x, float y, float w, float h, float r, float g, float b, float a) {
	glColor4f(r, g, b, a);
	glBegin(GL_LINE_LOOP);
	glVertex2f(x, y);
	glVertex2f(x + w, y);
	glVertex2f(x + w, y + h);
	glVertex2f(x, y + h);
	glEnd();
}

static const char *GetStyleRankName(uint8_t rank) {
	switch (rank) {
	case UK_STYLE_D:         return "D - DESTRUCTIVE";
	case UK_STYLE_C:         return "C - CHAOTIC";
	case UK_STYLE_B:         return "B - BRUTAL";
	case UK_STYLE_A:         return "A - ANARCHIC";
	case UK_STYLE_S:         return "S - SUPREME";
	case UK_STYLE_SS:        return "SS - SADISTIC";
	case UK_STYLE_SSS:       return "SSS - SHITSTORM";
	case UK_STYLE_ULTRAKILL: return "ULTRAKILL";
	case UK_STYLE_NONE:
	default:                 return "";
	}
}

static void GetStyleRankColor(uint8_t rank, float *r, float *g, float *b) {
	switch (rank) {
	case UK_STYLE_D:         *r = 0.65f; *g = 0.70f; *b = 0.75f; break;
	case UK_STYLE_C:         *r = 0.30f; *g = 0.90f; *b = 0.45f; break;
	case UK_STYLE_B:         *r = 0.95f; *g = 0.85f; *b = 0.25f; break;
	case UK_STYLE_A:         *r = 1.00f; *g = 0.55f; *b = 0.15f; break;
	case UK_STYLE_S:         *r = 1.00f; *g = 0.22f; *b = 0.22f; break;
	case UK_STYLE_SS:        *r = 0.95f; *g = 0.10f; *b = 0.45f; break;
	case UK_STYLE_SSS:       *r = 1.00f; *g = 0.85f; *b = 0.15f; break;
	case UK_STYLE_ULTRAKILL: *r = 0.20f; *g = 0.95f; *b = 1.00f; break;
	default:                 *r = 0.55f; *g = 0.60f; *b = 0.68f; break;
	}
}

static const char *GetWeaponLabel(uint8_t wpn) {
	switch (wpn) {
	case UK_WPN_MARKSMAN:   return "MARKSMAN";
	case UK_WPN_SHOTGUN:    return "SHOTGUN";
	case UK_WPN_RAILCANNON: return "RAILCANNON";
	case UK_WPN_ROCKET:     return "ROCKET";
	case UK_WPN_FEEDBACKER: return "FEEDBACKER";
	default:                return "CS 1.6 ARSENAL";
	}
}

int UK_HudRedraw(float time, int intermission) {
	if (!g_UkState.enabled || intermission != 0 || g_UkState.localDead) {
		return 1;
	}

	SCREENINFO scr;
	memset(&scr, 0, sizeof(scr));
	scr.iSize = sizeof(scr);
	if (gEngfuncs.pfnGetScreenInfo) {
		gEngfuncs.pfnGetScreenInfo(&scr);
	}
	if (scr.iWidth < 320 || scr.iHeight < 240) {
		return 1;
	}

	const float w = (float)scr.iWidth;
	const float h = (float)scr.iHeight;
	float s = h / 720.0f;
	if (s < 0.75f) s = 0.75f;
	if (s > 1.80f) s = 1.80f;

	/* Expire old style feed entries */
	int keep = 0;
	for (int i = 0; i < g_UkState.feedCount; ++i) {
		if (time <= g_UkState.feed[i].expireTime) {
			if (keep != i) g_UkState.feed[keep] = g_UkState.feed[i];
			keep++;
		}
	}
	g_UkState.feedCount = keep;

	const uint16_t stamina = g_UkState.hasPredData ? g_UkState.lastPredOut.stamina_0_300 : g_UkState.serverStamina;

	/* --- Phase 1: Pure 2D OpenGL Shapes --- */
	glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_TRANSFORM_BIT);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0.0, (double)scr.iWidth, (double)scr.iHeight, 0.0, -1.0, 1.0);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_LIGHTING);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	/* 1. Parry screen flash vignette */
	if (time < g_UkState.parryFlashEndTime) {
		float fa = ((g_UkState.parryFlashEndTime - time) / 0.10f) * 0.25f;
		if (fa > 0.0f) {
			float bdr = 10.0f * s;
			DrawRect2D(0.0f, 0.0f, w, bdr, 0.70f, 0.96f, 1.0f, fa);
			DrawRect2D(0.0f, h - bdr, w, bdr, 0.70f, 0.96f, 1.0f, fa);
			DrawRect2D(0.0f, bdr, bdr, h - bdr * 2.0f, 0.70f, 0.96f, 1.0f, fa);
			DrawRect2D(w - bdr, bdr, bdr, h - bdr * 2.0f, 0.70f, 0.96f, 1.0f, fa);
		}
	}

	/* 2. Style Meter Panel (right-middle, clear of valorant_hud killfeed & ammo) */
	const float styleX = w - 235.0f * s;
	const float styleY = h * 0.36f;
	const float styleW = 215.0f * s;
	const float styleH = 44.0f * s + (float)(g_UkState.feedCount > 0 ? g_UkState.feedCount : 0) * (18.0f * s);
	float rr = 0.55f, rg = 0.60f, rb = 0.68f;
	GetStyleRankColor(g_UkState.styleRank, &rr, &rg, &rb);

	if (g_UkState.styleRank > UK_STYLE_NONE || g_UkState.feedCount > 0) {
		DrawRect2D(styleX, styleY, styleW, styleH, 0.04f, 0.05f, 0.08f, 0.72f);
		DrawRect2D(styleX, styleY, 4.0f * s, styleH, rr, rg, rb, 0.95f);
		DrawRectOutline2D(styleX, styleY, styleW, styleH, rr, rg, rb, 0.45f);

		float ptsFrac = (float)(g_UkState.stylePts % 100) / 100.0f;
		if (g_UkState.styleRank == UK_STYLE_ULTRAKILL) ptsFrac = 1.0f;
		if (ptsFrac < 0.0f) ptsFrac = 0.0f;
		if (ptsFrac > 1.0f) ptsFrac = 1.0f;
		DrawRect2D(styleX + 10.0f * s, styleY + 26.0f * s, styleW - 18.0f * s, 6.0f * s, 0.15f, 0.18f, 0.22f, 0.90f);
		DrawRect2D(styleX + 10.0f * s, styleY + 26.0f * s, (styleW - 18.0f * s) * ptsFrac, 6.0f * s, rr, rg, rb, 0.95f);
	}

	/* 3. Bottom-Center Dash Stamina (3 charges 0..300) + Cooldowns + Active Weapon */
	const float panelW = 230.0f * s;
	const float panelH = 54.0f * s;
	const float panelX = w * 0.5f - panelW * 0.5f;
	const float panelY = h - 78.0f * s;

	DrawRect2D(panelX, panelY, panelW, panelH, 0.04f, 0.05f, 0.08f, 0.72f);
	DrawRectOutline2D(panelX, panelY, panelW, panelH, 0.20f, 0.80f, 1.00f, 0.45f);

	const float barGap = 4.0f * s;
	const float barW = (panelW - 16.0f * s - barGap * 2.0f) / 3.0f;
	const float barH = 9.0f * s;
	const float barY = panelY + 8.0f * s;

	for (int i = 0; i < 3; ++i) {
		float bx = panelX + 8.0f * s + (float)i * (barW + barGap);
		float chargeFrac = (float)((int)stamina - i * 100) / 100.0f;
		if (chargeFrac < 0.0f) chargeFrac = 0.0f;
		if (chargeFrac > 1.0f) chargeFrac = 1.0f;

		DrawRect2D(bx, barY, barW, barH, 0.14f, 0.18f, 0.24f, 0.90f);
		if (chargeFrac >= 0.999f) {
			DrawRect2D(bx, barY, barW, barH, 0.15f, 0.90f, 1.00f, 0.95f);
		} else if (chargeFrac > 0.0f) {
			DrawRect2D(bx, barY, barW * chargeFrac, barH, 0.40f, 0.65f, 0.80f, 0.75f);
		}
	}

	/* Cooldown bars: Whiplash (left) & Railcannon (right) */
	float whipReady = 1.0f - ((float)g_UkState.whipCdX10 / 40.0f);
	if (whipReady < 0.0f) whipReady = 0.0f;
	if (whipReady > 1.0f) whipReady = 1.0f;
	float railReady = 1.0f - ((float)g_UkState.railCdX10 / 160.0f);
	if (railReady < 0.0f) railReady = 0.0f;
	if (railReady > 1.0f) railReady = 1.0f;

	const float cdW = (panelW - 22.0f * s) * 0.5f;
	const float cdY = panelY + 23.0f * s;
	DrawRect2D(panelX + 8.0f * s, cdY, cdW, 5.0f * s, 0.14f, 0.18f, 0.22f, 0.90f);
	DrawRect2D(panelX + 8.0f * s, cdY, cdW * whipReady, 5.0f * s, 0.30f, 0.95f, 0.55f, 0.90f);

	DrawRect2D(panelX + 14.0f * s + cdW, cdY, cdW, 5.0f * s, 0.14f, 0.18f, 0.22f, 0.90f);
	DrawRect2D(panelX + 14.0f * s + cdW, cdY, cdW * railReady, 5.0f * s, 0.30f, 0.80f, 1.00f, 0.90f);

	/* Compact 3-pip stamina bar right below crosshair */
	const float crossW = 14.0f * s;
	const float crossGap = 3.0f * s;
	const float crossStartX = w * 0.5f - (crossW * 3.0f + crossGap * 2.0f) * 0.5f;
	const float crossY = h * 0.5f + 26.0f * s;
	for (int i = 0; i < 3; ++i) {
		float cx = crossStartX + (float)i * (crossW + crossGap);
		float cf = (float)((int)stamina - i * 100) / 100.0f;
		if (cf < 0.0f) cf = 0.0f;
		if (cf > 1.0f) cf = 1.0f;
		DrawRect2D(cx, crossY, crossW, 3.0f * s, 0.05f, 0.07f, 0.10f, 0.65f);
		if (cf > 0.0f) {
			DrawRect2D(cx, crossY, crossW * cf, 3.0f * s,
				cf >= 0.999f ? 0.20f : 0.45f,
				cf >= 0.999f ? 0.92f : 0.68f,
				1.0f, 0.85f);
		}
	}

	/* Restore matrices & GL state BEFORE calling pfnDrawConsoleString */
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glPopAttrib();
	glEnable(GL_TEXTURE_2D);

	/* --- Phase 2: Engine Console String Text --- */
	if (gEngfuncs.pfnDrawSetTextColor && gEngfuncs.pfnDrawConsoleString) {
		char txt[64];

		if (g_UkState.styleRank > UK_STYLE_NONE || g_UkState.feedCount > 0) {
			if (g_UkState.styleRank > UK_STYLE_NONE) {
				const char *rankName = GetStyleRankName(g_UkState.styleRank);
				if (rankName[0] != '\0') {
					gEngfuncs.pfnDrawSetTextColor(rr, rg, rb);
					snprintf(txt, sizeof(txt), "%s [%d]", rankName, (int)g_UkState.stylePts);
					gEngfuncs.pfnDrawConsoleString((int)(styleX + 10.0f * s), (int)(styleY + 6.0f * s), txt);
				}
			}

			if (g_UkState.feedCount > 0) {
				gEngfuncs.pfnDrawSetTextColor(0.95f, 0.95f, 0.95f);
				for (int i = 0; i < g_UkState.feedCount; ++i) {
					snprintf(txt, sizeof(txt), "%s", g_UkState.feed[i].label);
					gEngfuncs.pfnDrawConsoleString((int)(styleX + 12.0f * s), (int)(styleY + 38.0f * s + (float)i * 18.0f * s), txt);
				}
			}
		}

		gEngfuncs.pfnDrawSetTextColor(0.75f, 0.95f, 1.0f);
		snprintf(txt, sizeof(txt), "WHIP %s | RAIL %s | %s",
			(g_UkState.whipCdX10 <= 0) ? "RDY" : "CD",
			(g_UkState.railCdX10 <= 0) ? "RDY" : "CD",
			GetWeaponLabel(g_UkState.activeWeapon));
		gEngfuncs.pfnDrawConsoleString((int)(panelX + 10.0f * s), (int)(panelY + 34.0f * s), txt);
	}

	return 1;
}
