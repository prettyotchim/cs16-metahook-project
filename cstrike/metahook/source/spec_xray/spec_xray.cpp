#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <com_model.h>
#include <studio.h>
#include <r_studioint.h>
#include <triangleapi.h>
#include <event_api.h>
#include <pm_defs.h>
#include <pmtrace.h>
#include <edict.h>
#include "imgui/imgui.h"
#include "spec_xray.h"
#include "plugins.h"
#include "zeus_fx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <GL/gl.h>

#define MAX_PLAYERS 33

#define OBS_NONE         0
#define OBS_CHASE_LOCKED 1
#define OBS_CHASE_FREE   2
#define OBS_ROAMING      3
#define OBS_IN_EYE       4
#define OBS_MAP_FREE     5
#define OBS_MAP_CHASE    6

// CVars
cvar_t *spec_xray = NULL;
cvar_t *spec_xray_box = NULL;            // 0=off, 1=on
cvar_t *spec_xray_box_style = NULL;      // 0=Corner brackets (CS2), 1=Full rectangle, 2=Slim pill, 3=Corners with glow
cvar_t *spec_xray_corner_len = NULL;     // Corner length % (15 - 50)
cvar_t *spec_xray_thickness = NULL;      // Line thickness (1 - 5)
cvar_t *spec_xray_fill = NULL;           // Fill interior with faint tint (0 - 80 alpha)
cvar_t *spec_xray_name = NULL;           // Show player nickname (0/1)
cvar_t *spec_xray_health = NULL;         // Show health bar (0=off, 1=left bar, 2=bottom slim, 3=tag with HP number)
cvar_t *spec_xray_health_num = NULL;     // Show numeric HP text (0/1)
cvar_t *spec_xray_avatar = NULL;         // Show Steam avatar in nickname badge (0/1)
cvar_t *spec_xray_distance = NULL;       // Show distance in meters (0/1)
cvar_t *spec_xray_snaplines = NULL;      // 0=off, 1=bottom center to feet
cvar_t *spec_xray_head = NULL;           // Head marker (0=off, 1=hitbox+aura, 2=hitbox, 3=aura, 4=dot)
cvar_t *spec_xray_head_custom_color = NULL; // 0=off (use team/box color), 1=on (custom head color)
cvar_t *spec_xray_head_color = NULL;     // Head color RGB (default "255 215 0")
cvar_t *spec_xray_sight_line = NULL;     // 3D sight line forward (0/1)
cvar_t *spec_xray_skeleton = NULL;       // 3D studio bone skeleton (0/1)
cvar_t *spec_xray_skeleton_thick = NULL; // Skeleton line thickness (0.3 - 3.0 px, default 1.0)
cvar_t *spec_xray_skeleton_alpha = NULL; // Skeleton alpha (0=inherit overlay alpha, 10 - 255)
cvar_t *spec_xray_common_color = NULL;   // 0=off (T and CT separate), 1=on (single color for all)
cvar_t *spec_xray_color = NULL;          // Common color RGB string (default "0 220 255")
cvar_t *spec_xray_key = NULL;            // Quick toggle hotkey
cvar_t *spec_xray_t_color = NULL;        // T RGB
cvar_t *spec_xray_ct_color = NULL;       // CT RGB
cvar_t *spec_xray_alpha = NULL;          // General alpha (50 - 255)
cvar_t *spec_xray_fade_dist = NULL;      // Fade out beyond distance in meters (0=no fade, 50-200)
cvar_t *spec_xray_badge_style = NULL;    // 0=CS2 modern badge, 1=Minimal text only, 2=Dark card
cvar_t *spec_xray_unblock_pvs = NULL;    // 0=off, 1=on (Patches mp.dll PVS check so all players are replicated)
cvar_t *spec_xray_humans_only = NULL;    // 0=off (all players + bots), 1=on (only real human players)
cvar_t *spec_xray_hp_fill_alpha = NULL;  // 5 - 80% opacity for health fill inside box
cvar_t *spec_xray_rays = NULL;           // 0=off, 1=on: dynamic rays from model feet to enemies
cvar_t *spec_xray_team_rays = NULL;      // 0=off, 1=on: dynamic rays from model feet to teammates
cvar_t *spec_xray_rays_human_pink = NULL;// 0=off (white), 1=on: pink ray for humans
cvar_t *spec_xray_glow = NULL;           // 0=off, 1=on: enemy glow
cvar_t *spec_xray_glow_vis_only = NULL;  // 0=always, 1=only when enemy is NOT behind wall
cvar_t *spec_xray_glow_style = NULL;     // 0=Full 3D Model Glow, 1=Body Silhouette, 2=Wireframe Shell
cvar_t *spec_xray_glow_power = NULL;     // Glow strength / power (0.5 - 5.0)
cvar_t *spec_xray_glow_color = NULL;     // Custom RGB (default "255 45 45")
cvar_t *spec_xray_glow_team_col = NULL;  // 0=custom color, 1=team color
cvar_t *spec_xray_glow_team = NULL;      // Alias for master menu
cvar_t *spec_xray_glow_wall = NULL;      // 0=vis only, 1=through walls, 2=two-color
cvar_t *spec_xray_cull_hidden = NULL;    // 0=off, 1=on: skip 3D mesh/weapon/shadow GL draws for safely occluded players while preserving 100% native bone capture
cvar_t *spec_xray_perf = NULL;           // 0=off, 1=on: compact live micro-profiler overlay (ms breakdown & culled model counters)

// Escalation Round-Start Spawn WH Box CVars
cvar_t *esca_spawn_box = NULL;           // 0=off, 1=on: round-start spawn WH boxes in Escalation
cvar_t *esca_spawn_box_dur = NULL;       // 0.5..2.0s: duration of Escalation spawn WH boxes

// Third-Person Mode CVars
cvar_t *spec_tp = NULL;                  // 0=off, 1=on: Third-Person camera mode
cvar_t *spec_tp_dist = NULL;             // 30..220: camera distance behind player (default 85)
cvar_t *spec_tp_right = NULL;            // 0..60: shoulder horizontal offset magnitude (default 18)
cvar_t *spec_tp_up = NULL;               // -25..55: camera vertical height offset (default 10)
cvar_t *spec_tp_shoulder = NULL;         // 0=Right shoulder, 1=Left shoulder, 2=Center
cvar_t *spec_tp_aim_converge = NULL;     // 0=off, 1=on: exact parallax raycast convergence + MoveFix
cvar_t *spec_tp_collision = NULL;        // 0=off, 1=on: camera wall/corner collision prevention
cvar_t *spec_tp_smooth = NULL;           // 0=off, 1=on: smooth camera position transitions
cvar_t *spec_tp_smooth_speed = NULL;     // 5..40: camera position smoothing speed (default 18)
cvar_t *spec_tp_auto_scope = NULL;       // 0=off, 1=on: auto 1st-person when zoomed in with scope
cvar_t *spec_tp_model_alpha = NULL;      // 20..255: local player model base opacity (default 255)
cvar_t *spec_tp_close_fade = NULL;       // 0=off, 1=on: auto fade player model when camera is pushed close by wall
cvar_t *spec_tp_pitch_anim = NULL;       // 0=off, 1=on: sync local player upper-body pitch & yaw with live aim
cvar_t *spec_tp_laser = NULL;            // 0=off, 1=3D laser, 2=aim dot, 3=laser + dot
cvar_t *spec_tp_laser_color = NULL;      // RGB string (default "0 255 140")
cvar_t *spec_tp_key = NULL;              // VK code for quick 3rd-person toggle (default 69 = 'E')
cvar_t *spec_tp_key_mods = NULL;         // Modifiers for spec_tp_key
cvar_t *spec_tp_swap_key = NULL;         // VK code for quick shoulder swap (default 72 = 'H')
cvar_t *spec_tp_swap_key_mods = NULL;    // Modifiers for spec_tp_swap_key

static clientdata_t g_ClientData;
static bool g_bHasClientData = false;
static float g_flCurrentFOV = 90.0f;

// Third-Person runtime camera & aiming state
static bool  g_bTPWasActive = false;
static float g_flTPSmoothedDist = 85.0f;
static float g_flTPSmoothedRight = 18.0f;
static float g_flTPSmoothedUp = 10.0f;
static float g_flTPActualCamDist = 85.0f;
static float g_vecTPCamPos[3] = { 0.0f, 0.0f, 0.0f };
static float g_vecTPEyePos[3] = { 0.0f, 0.0f, 0.0f };
static float g_vecTPGunPos[3] = { 0.0f, 0.0f, 0.0f };
static float g_vecTPAimPoint[3] = { 0.0f, 0.0f, 0.0f };
static float g_vecTPRawViewAngles[3] = { 0.0f, 0.0f, 0.0f };
static float g_vecTPConvergedAngles[3] = { 0.0f, 0.0f, 0.0f };
static bool  g_bTPAimPointValid = false;

// DM Kill-Pulse WH, VIP Bounty, Escalation Spawn WH & Retake 3D C4 Marker transient state (cleared on VidInit/Reset)
static float g_flKillPulseEnd = 0.0f;
static float g_flKillPulseDur = 0.0f;
static bool  g_bKillPulseFFA  = false;
static bool  g_bBountyActive  = false;
static int   g_iBountyTarget  = 0;

static float g_flEscaBoxEnd   = 0.0f;
static float g_flEscaBoxDur   = 0.0f;
static int   g_iEscaBoxTeam   = 0;

static bool  g_bRetakeC4Active = false;
static int   g_iRetakeC4State = 0;
static char  g_szRetakeC4Site[4] = "A";
static float g_vecRetakeC4Pos[3] = { 0.0f, 0.0f, 0.0f };
static float g_flRetakeC4BombLeft = 0.0f;
static float g_flRetakeC4LastUpdate = 0.0f;
static float g_flRetakeRoundStart = 0.0f;

static bool  g_bEndScreenActive = false;
static float g_flEndScreenStart = 0.0f;
static float g_flEndScreenDur   = 0.0f;

static void SpecXRay_ClearTransientModeState(void)
{
	g_flKillPulseEnd = 0.0f;
	g_flKillPulseDur = 0.0f;
	g_bKillPulseFFA  = false;
	g_bBountyActive  = false;
	g_iBountyTarget  = 0;
	g_flEscaBoxEnd   = 0.0f;
	g_flEscaBoxDur   = 0.0f;
	g_iEscaBoxTeam   = 0;
	g_bRetakeC4Active = false;
	g_iRetakeC4State = 0;
	g_szRetakeC4Site[0] = 'A';
	g_szRetakeC4Site[1] = '\0';
	g_vecRetakeC4Pos[0] = g_vecRetakeC4Pos[1] = g_vecRetakeC4Pos[2] = 0.0f;
	g_flRetakeC4BombLeft = 0.0f;
	g_flRetakeC4LastUpdate = 0.0f;
	g_flRetakeRoundStart = 0.0f;
	g_bEndScreenActive = false;
	g_flEndScreenStart = 0.0f;
	g_flEndScreenDur   = 0.0f;
}

bool SpecXRay_IsEndScreenActive(void)
{
	cvar_t *pEndScreen = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_endscreen") : NULL;
	if (pEndScreen && pEndScreen->value <= 0.0f)
		return false;
	if (!g_bEndScreenActive)
		return false;

	float curTime = (float)gEngfuncs.GetClientTime();
	if (g_flEndScreenDur > 0.0f && curTime - g_flEndScreenStart > g_flEndScreenDur + 2.0f)
	{
		g_bEndScreenActive = false;
		g_flEndScreenStart = 0.0f;
		g_flEndScreenDur   = 0.0f;
		return false;
	}
	return true;
}

bool SpecXRay_IsRetakeC4Active(void)
{
	if (SpecXRay_IsEndScreenActive())
		return false;
	return (g_bRetakeC4Active && g_iRetakeC4State == 1);
}

bool SpecXRay_IsKillPulseActive(void)
{
	if (SpecXRay_IsEndScreenActive())
		return false;
	if (g_flKillPulseDur <= 0.0f || g_flKillPulseEnd <= 0.0f)
		return false;
	float curTime = (float)gEngfuncs.GetClientTime();
	return (curTime < g_flKillPulseEnd);
}

float SpecXRay_GetKillPulseAlphaFactor(void)
{
	if (g_flKillPulseDur <= 0.0f || g_flKillPulseEnd <= 0.0f)
		return 0.0f;
	float curTime = (float)gEngfuncs.GetClientTime();
	if (curTime >= g_flKillPulseEnd)
		return 0.0f;
	// Hold crisp 100% visibility for the first 60% of the pulse, then smoothly fade out over final 40%
	float remFrac = (g_flKillPulseEnd - curTime) / g_flKillPulseDur;
	if (remFrac >= 0.40f)
		return 1.0f;
	float f = remFrac / 0.40f;
	if (f < 0.0f) f = 0.0f;
	if (f > 1.0f) f = 1.0f;
	return f;
}

bool SpecXRay_IsBountyActive(void)
{
	if (SpecXRay_IsEndScreenActive())
		return false;
	return (g_bBountyActive && g_iBountyTarget >= 1 && g_iBountyTarget <= 32);
}

int SpecXRay_GetBountyTarget(void)
{
	return SpecXRay_IsBountyActive() ? g_iBountyTarget : 0;
}

bool SpecXRay_IsBountyTarget(int playerIndex)
{
	if (SpecXRay_IsEndScreenActive())
		return false;
	return (g_bBountyActive && playerIndex >= 1 && playerIndex <= 32 && playerIndex == g_iBountyTarget);
}

bool SpecXRay_IsEscaBoxActive(void)
{
	if (SpecXRay_IsEndScreenActive())
		return false;
	if (g_flEscaBoxDur <= 0.0f || g_flEscaBoxEnd <= 0.0f)
		return false;
	float curTime = (float)gEngfuncs.GetClientTime();
	return (curTime < g_flEscaBoxEnd);
}

float SpecXRay_GetEscaBoxAlphaFactor(void)
{
	if (g_flEscaBoxDur <= 0.0f || g_flEscaBoxEnd <= 0.0f)
		return 0.0f;
	float curTime = (float)gEngfuncs.GetClientTime();
	if (curTime >= g_flEscaBoxEnd)
		return 0.0f;
	float rem = g_flEscaBoxEnd - curTime;
	float fadeWin = (g_flEscaBoxDur < 0.25f) ? g_flEscaBoxDur : 0.25f;
	if (fadeWin <= 0.0f || rem >= fadeWin)
		return 1.0f;
	float f = rem / fadeWin;
	if (f < 0.0f) f = 0.0f;
	if (f > 1.0f) f = 1.0f;
	return f;
}

void SpecXRay_DirectorMessage(int iSize, void *pbuf)
{
	if (!pbuf || iSize < 6)
		return;

	const unsigned char *data = (const unsigned char *)pbuf;
	if (data[0] != 6) // DRC_CMD_MESSAGE
		return;

	// Intercept Zeus x27 Tag packets (ZEUS:S / ZEUS:N / ZEUS:F) cleanly
	for (int zi = 1; zi <= iSize - 5; zi++)
	{
		if (memcmp(data + zi, "ZEUS:", 5) == 0)
		{
			char zbuf[192];
			int rem = iSize - zi;
			int copyLen = (rem < (int)sizeof(zbuf) - 1) ? rem : (int)sizeof(zbuf) - 1;
			if (copyLen > 0)
				memcpy(zbuf, data + zi, copyLen);
			zbuf[copyLen] = '\0';
			ZeusFX_DirectorMessage(zbuf);
			return;
		}
	}

	for (int i = 1; i <= iSize - 5; i++)
	{
		if (memcmp(data + i, "DMKP:", 5) == 0)
		{
			char payload[64];
			int rem = iSize - (i + 5);
			int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
			if (copyLen > 0)
				memcpy(payload, data + i + 5, copyLen);
			payload[copyLen] = '\0';

			float dur = 0.0f;
			int ffa = 1;
			int parsed = sscanf(payload, "%f:%d", &dur, &ffa);
			if (parsed >= 1)
			{
				if (dur <= 0.0f)
				{
					g_flKillPulseEnd = 0.0f;
					g_flKillPulseDur = 0.0f;
					g_bKillPulseFFA  = false;
				}
				else
				{
					float curTime = (float)gEngfuncs.GetClientTime();
					g_flKillPulseDur = dur;
					g_flKillPulseEnd = curTime + dur;
					g_bKillPulseFFA  = (parsed >= 2) ? (ffa != 0) : true;
				}
			}
			return;
		}

		if (memcmp(data + i, "VIPB:", 5) == 0)
		{
			char payload[128];
			int rem = iSize - (i + 5);
			int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
			if (copyLen > 0)
				memcpy(payload, data + i + 5, copyLen);
			payload[copyLen] = '\0';

			int active = 0;
			int targetEnt = 0;
			float timeLeft = 0.0f;
			int streak = 0;
			int mapRecord = 0;
			float maxTime = 0.0f;
			if (sscanf(payload, "%d:%d:%f:%d:%d:%f", &active, &targetEnt, &timeLeft, &streak, &mapRecord, &maxTime) >= 2)
			{
				if (active > 0)
				{
					g_bBountyActive = true;
					g_iBountyTarget = (targetEnt >= 1 && targetEnt <= 32) ? targetEnt : 0;
				}
				else
				{
					g_bBountyActive = false;
					g_iBountyTarget = 0;
				}
			}
			return;
		}

		if (memcmp(data + i, "ESCB:", 5) == 0)
		{
			char payload[64];
			int rem = iSize - (i + 5);
			int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
			if (copyLen > 0)
				memcpy(payload, data + i + 5, copyLen);
			payload[copyLen] = '\0';

			float dur = 0.0f;
			int team = 0;
			int parsed = sscanf(payload, "%f:%d", &dur, &team);
			if (parsed >= 1)
			{
				if (dur <= 0.0f)
				{
					g_flEscaBoxEnd = 0.0f;
					g_flEscaBoxDur = 0.0f;
					g_iEscaBoxTeam = 0;
				}
				else
				{
					float curTime = (float)gEngfuncs.GetClientTime();
					g_flEscaBoxDur = dur;
					g_flEscaBoxEnd = curTime + dur;
					g_iEscaBoxTeam = (parsed >= 2) ? team : 0;
				}
			}
			return;
		}

		if (memcmp(data + i, "RETK:", 5) == 0)
		{
			char payload[160];
			int rem = iSize - (i + 5);
			int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
			if (copyLen > 0)
				memcpy(payload, data + i + 5, copyLen);
			payload[copyLen] = '\0';

			int active = 0, aliveBots = 0, wins = 0, streak = 0, state = 0;
			char siteBuf[8] = "A";
			float bombLeft = 0.0f, bx = 0.0f, by = 0.0f, bz = 0.0f;
			int parsed = sscanf(payload, "%d:%7[^:]:%d:%f:%d:%d:%d:%f:%f:%f",
				&active, siteBuf, &aliveBots, &bombLeft, &wins, &streak, &state, &bx, &by, &bz);
			if (parsed >= 7)
			{
				float curTime = (float)gEngfuncs.GetClientTime();
				bool wasLive = (g_bRetakeC4Active && g_iRetakeC4State == 1);
				bool posChanged = false;
				if (parsed >= 10)
				{
					float dx = bx - g_vecRetakeC4Pos[0];
					float dy = by - g_vecRetakeC4Pos[1];
					float dz = bz - g_vecRetakeC4Pos[2];
					posChanged = (dx * dx + dy * dy + dz * dz > 1024.0f);
					g_vecRetakeC4Pos[0] = bx;
					g_vecRetakeC4Pos[1] = by;
					g_vecRetakeC4Pos[2] = bz;
				}
				g_bRetakeC4Active = (active != 0 && parsed >= 10);
				g_iRetakeC4State = state;
				g_szRetakeC4Site[0] = siteBuf[0] ? siteBuf[0] : 'A';
				g_szRetakeC4Site[1] = '\0';
				g_flRetakeC4BombLeft = bombLeft;
				g_flRetakeC4LastUpdate = curTime;
				if (g_bRetakeC4Active && state == 1 && (!wasLive || posChanged))
				{
					g_flRetakeRoundStart = curTime;
				}
			}
			return;
		}

		if (memcmp(data + i, "ENDM:", 5) == 0)
		{
			char payload[64];
			int rem = iSize - (i + 5);
			int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
			if (copyLen > 0)
				memcpy(payload, data + i + 5, copyLen);
			payload[copyLen] = '\0';

			int active = 0;
			float dur = 0.0f;
			int parsed = sscanf(payload, "%d:%f", &active, &dur);
			if (parsed >= 1)
			{
				if (!active)
				{
					g_bEndScreenActive = false;
					g_flEndScreenStart = 0.0f;
					g_flEndScreenDur   = 0.0f;
				}
				else
				{
					g_bEndScreenActive = true;
					g_flEndScreenStart = (float)gEngfuncs.GetClientTime();
					g_flEndScreenDur   = (parsed >= 2 && dur >= 1.0f) ? dur : 8.0f;
				}
			}
			return;
		}
	}
}

// Player tracking state
struct PlayerInfoState
{
	bool active;
	bool alive;
	bool hasScoreAttrib;
	int  team;        // 1 = T, 2 = CT, 3 = SPEC
	int  health;      // 0 - 100
	char name[64];
	char model[64];
	float lastOrigin[3];
	float lastUpdateTime;
	int   lastMessageNum;
	int   deadAtMessageNum;
};

static PlayerInfoState g_Players[MAX_PLAYERS];

// Vector Transform helper
static inline void VectorTransform(const float in[3], const float matrix[3][4], float out[3])
{
	out[0] = in[0] * matrix[0][0] + in[1] * matrix[0][1] + in[2] * matrix[0][2] + matrix[0][3];
	out[1] = in[0] * matrix[1][0] + in[1] * matrix[1][1] + in[2] * matrix[1][2] + matrix[1][3];
	out[2] = in[0] * matrix[2][0] + in[1] * matrix[2][1] + in[2] * matrix[2][2] + matrix[2][3];
}

// Head Hitbox & 3D Orientation Tracking
struct PlayerHeadHitbox
{
	bool  valid;
	int   bone;
	float bbmin[3];
	float bbmax[3];
	float matrix[3][4];
	float worldCenter[3];
	float worldCorners[8][3];
	float radius;
};

// Player Bone Tracking & Animation Cache
struct PlayerBoneCache
{
	float worldPos[128][3];
	float captureOrigin[3];
	float lastCaptureTime;
	int   captureFrame;
	bool  valid;
	PlayerBoneMapping bones;
	PlayerHeadHitbox  head;
};

static PlayerBoneCache g_PlayerBones[MAX_PLAYERS] = { 0 };
static int g_SkeletonFrameCount = 1;
static int g_BoneCaptureCount = 0;   // diagnostic: how many times CapturePlayerBones was called
static int g_iSnapMsgCacheFrame = -1;
static int g_iSnapMsgCacheValue = 0;

static int SpecXRay_GetCurrentSnapshotMsg(void)
{
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	int localMsg = (SpecXRay_IsValidUserPtr(pLocal) && pLocal->curstate.messagenum > 0) ? pLocal->curstate.messagenum : 0;

	if (g_iSnapMsgCacheFrame == g_SkeletonFrameCount && g_iSnapMsgCacheValue > 0 && localMsg <= g_iSnapMsgCacheValue)
		return g_iSnapMsgCacheValue;

	int curMsg = localMsg;
	if (gEngfuncs.GetEntityByIndex)
	{
		int maxClients = gEngfuncs.GetMaxClients ? gEngfuncs.GetMaxClients() : 32;
		if (maxClients > 32) maxClients = 32;
		for (int idx = 1; idx <= maxClients; idx++)
		{
			cl_entity_t *pOther = gEngfuncs.GetEntityByIndex(idx);
			if (SpecXRay_IsValidUserPtr(pOther) && pOther->curstate.messagenum > curMsg)
			{
				curMsg = pOther->curstate.messagenum;
			}
		}
	}

	g_iSnapMsgCacheFrame = g_SkeletonFrameCount;
	g_iSnapMsgCacheValue = curMsg;
	return curMsg;
}

// Per-frame BSP wall occlusion cache for each player (with visibility hysteresis & temporal query reuse)
struct PlayerOcclusionCache
{
	int   frame;
	int   lastTraceFrame;
	int   lastSolid;
	bool  occluded;
	bool  withinXRayDist;
	float lastVisibleTime;
	float lastCamPos[3];
	float lastEntPos[3];
};
static PlayerOcclusionCache g_PlayerOcclusionCache[MAX_PLAYERS] = { 0 };

// Cached 3D ViewProjection matrix captured once per frame in HUD_DrawTransparentTriangles
static float g_matViewProj[16] = { 0 };
static float g_flProjScaleY = 0.0f; // |matProj[5]| * 0.5f: exact vertical projection scale (accounts for custom FOV & scope zoom)
static bool  g_bViewProjValid = false;
static int   g_iViewProjFrame = -1;

// Live micro-profiler telemetry (inspired by UnhobbleX par_prof.c)
struct SpecXRayPerfStats
{
	double curStudioMs;
	double curStudioFullMs;
	double curStudioBonesMs;
	double curSlowFullMs;
	char   curSlowFullModel[32];
	double curHudMs;
	double curOcclMs;
	int    curTraces;
	int    curFull;
	int    curBonesOnly;
	int    curSkipped;
	int    curBonesCaptured;
	int    curStartSolid;

	// Smoothed display values
	double avgFrameMs;
	double avgStudioMs;
	double avgStudioFullMs;
	double avgStudioBonesMs;
	double dispSlowFullMs;
	char   dispSlowFullModel[32];
	double avgHudMs;
	double avgOcclMs;
	double avgTraces;
	int    dispFull;
	int    dispBonesOnly;
	int    dispSkipped;
	int    dispBonesCaptured;
	int    dispStartSolid;
	bool   usedFastW2S;
	bool   hookReady;

	LARGE_INTEGER lastFrameQpc;
	LARGE_INTEGER qpcFreq;
	bool   initialized;
};
static SpecXRayPerfStats g_Perf = { 0 };

// Static per-studiohdr_t resolved bone & head hitbox cache (eliminates per-frame string scanning)
struct ResolvedModelBonesEntry
{
	const studiohdr_t *pHdr;
	int numbones;
	int numhitboxes;
	char name[64];
	PlayerBoneMapping bones;
	int headHitboxIdx;
};
static ResolvedModelBonesEntry g_ModelBoneCache[64] = { 0 };
static int g_ModelBoneCacheCount = 0;

// Server PVS Unblocker for local listen servers with bots
static void* g_pPvsPatchAddr = NULL;
static uint8_t g_origPvsByte = 0x75;
static bool g_bPvsPatched = false;
static HMODULE g_hLastMpModule = NULL;
static int s_iLastSyncedPvs = -1;

static bool SpecXRay_ApplyPvsPatch(bool enable)
{
	HMODULE hCurrentMp = GetModuleHandleA("mp.dll");
	if (hCurrentMp != g_hLastMpModule)
	{
		g_hLastMpModule = hCurrentMp;
		g_pPvsPatchAddr = NULL;
		g_bPvsPatched = false;
	}

	if (!g_pPvsPatchAddr && hCurrentMp)
	{
		PIMAGE_DOS_HEADER dos = (PIMAGE_DOS_HEADER)hCurrentMp;
		if (dos->e_magic == IMAGE_DOS_SIGNATURE)
		{
			PIMAGE_NT_HEADERS nt = (PIMAGE_NT_HEADERS)((uint8_t*)hCurrentMp + dos->e_lfanew);
			if (nt->Signature == IMAGE_NT_SIGNATURE)
			{
				uint8_t* pBase = (uint8_t*)hCurrentMp;
				DWORD size = nt->OptionalHeader.SizeOfImage;

				// 1. Signature for ENGINE_CHECK_PARM in AddToFullPack (Valve mp.dll):
				// FF 75 20 56 FF 15 ?? ?? ?? ?? 83 C4 08 85 C0 A1 ?? ?? ?? ?? F3 0F 10 00 [75/EB] 1F
				// 2. Signature for ENGINE_CHECK_PARM in AddToFullPack (ReGameDLL mp.dll):
				// FF 75 20 53 FF 15 ?? ?? ?? ?? 83 C4 08 85 C0 [75/EB] 13
				for (DWORD i = 0; i < size - 30; i++)
				{
					if (pBase[i] == 0xFF && pBase[i+1] == 0x75 && pBase[i+2] == 0x20 && pBase[i+3] == 0x56 &&
					    pBase[i+4] == 0xFF && pBase[i+5] == 0x15 &&
					    pBase[i+10] == 0x83 && pBase[i+11] == 0xC4 && pBase[i+12] == 0x08 &&
					    pBase[i+13] == 0x85 && pBase[i+14] == 0xC0 &&
					    pBase[i+20] == 0xF3 && pBase[i+21] == 0x0F && pBase[i+22] == 0x10 && pBase[i+23] == 0x00 &&
					    (pBase[i+24] == 0x75 || pBase[i+24] == 0xEB) && pBase[i+25] == 0x1F)
					{
						g_pPvsPatchAddr = (void*)(pBase + i + 24);
						g_origPvsByte = 0x75;
						break;
					}
					if (pBase[i] == 0xFF && pBase[i+1] == 0x75 && pBase[i+2] == 0x20 && pBase[i+3] == 0x53 &&
					    pBase[i+4] == 0xFF && pBase[i+5] == 0x15 &&
					    pBase[i+10] == 0x83 && pBase[i+11] == 0xC4 && pBase[i+12] == 0x08 &&
					    pBase[i+13] == 0x85 && pBase[i+14] == 0xC0 &&
					    (pBase[i+15] == 0x75 || pBase[i+15] == 0xEB) && pBase[i+16] == 0x13)
					{
						g_pPvsPatchAddr = (void*)(pBase + i + 15);
						g_origPvsByte = 0x75;
						break;
					}
				}
			}
		}
	}

	if (!g_pPvsPatchAddr)
		return false;

	if (enable && !g_bPvsPatched)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_pPvsPatchAddr, 1, PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			*(uint8_t*)g_pPvsPatchAddr = 0xEB; // JMP short +0x1F (bypass PVS check)
			VirtualProtect(g_pPvsPatchAddr, 1, oldProtect, &oldProtect);
			FlushInstructionCache(GetCurrentProcess(), g_pPvsPatchAddr, 1);
			g_bPvsPatched = true;
			gEngfuncs.pfnConsolePrint("[Caster X-Ray] Server PVS Unblocker active: mp.dll patched! Distant enemies behind walls will now be sent.\n");
		}
	}
	else if (!enable && g_bPvsPatched)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_pPvsPatchAddr, 1, PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			*(uint8_t*)g_pPvsPatchAddr = g_origPvsByte; // JNE short +0x1F (0x75)
			VirtualProtect(g_pPvsPatchAddr, 1, oldProtect, &oldProtect);
			FlushInstructionCache(GetCurrentProcess(), g_pPvsPatchAddr, 1);
			g_bPvsPatched = false;
			gEngfuncs.pfnConsolePrint("[Caster X-Ray] Server PVS Unblocker deactivated: mp.dll restored.\n");
		}
	}

	return g_bPvsPatched;
}

// Toast notification for toggle
static char g_szToastMsg[64] = { 0 };
static float g_flToastTime = 0.0f;

// Original user message hook pointers
static pfnUserMsgHook g_pfnOrigTeamInfo = NULL;
static pfnUserMsgHook g_pfnOrigScoreAttrib = NULL;
static pfnUserMsgHook g_pfnOrigScoreInfo = NULL;
static pfnUserMsgHook g_pfnOrigHealth = NULL;
static pfnUserMsgHook g_pfnOrigResetHUD = NULL;
static pfnUserMsgHook g_pfnOrigSpecHealth = NULL;

static cvar_t* RegisterCVar(const char* name, const char* defaultValue, int flags)
{
	cvar_t* pCvar = gEngfuncs.pfnGetCvarPointer(name);
	if (!pCvar)
	{
		pCvar = gEngfuncs.pfnRegisterVariable(name, defaultValue, flags);
	}
	return pCvar;
}

static void ParseColor(const char *str, int &r, int &g, int &b, int defR, int defG, int defB)
{
	if (!str || !str[0])
	{
		r = defR; g = defG; b = defB;
		return;
	}
	if (sscanf(str, "%d %d %d", &r, &g, &b) < 3)
	{
		r = defR; g = defG; b = defB;
	}
}

// -------------------------------------------------------------
// Steam Avatar & Bot Detection Subsystem
// -------------------------------------------------------------
struct SteamAvatarEntry
{
	uint64 steamId;
	GLuint tex;
	int width;
	int height;
};

#define MAX_CACHED_AVATARS 32
static SteamAvatarEntry g_AvatarCache[MAX_CACHED_AVATARS];
static int g_AvatarCacheCount = 0;

typedef void* (__cdecl *pfnSteamFriends_v017_t)(void);
typedef void* (__cdecl *pfnSteamUtils_v010_t)(void);
typedef void* (__cdecl *pfnSteamUser_v021_t)(void);
typedef int (__cdecl *pfnSteamAPI_GetHSteamUser_t)(void);
typedef void* (__cdecl *pfnSteamInternal_FindOrCreateUserInterface_t)(int hUser, const char *pszVersion);

typedef uint64 (__cdecl *pfnGetSteamID_t)(void* self);
typedef int (__cdecl *pfnGetMediumFriendAvatar_t)(void* self, uint64 steamId);
typedef bool (__cdecl *pfnRequestUserInformation_t)(void* self, uint64 steamId, bool bRequireNameOnly);
typedef bool (__cdecl *pfnGetImageSize_t)(void* self, int iImage, unsigned int *pnWidth, unsigned int *pnHeight);
typedef bool (__cdecl *pfnGetImageRGBA_t)(void* self, int iImage, unsigned char *pubDest, int nDestBufferSize);

static HMODULE g_hSteamAPI = NULL;
static pfnSteamUser_v021_t pfnSteamUser_v021 = NULL;
static pfnSteamFriends_v017_t pfnSteamFriends_v017 = NULL;
static pfnSteamUtils_v010_t pfnSteamUtils_v010 = NULL;
static pfnSteamAPI_GetHSteamUser_t pfnSteamAPI_GetHSteamUser = NULL;
static pfnSteamInternal_FindOrCreateUserInterface_t pfnSteamInternal_FindOrCreateUserInterface = NULL;

static pfnGetSteamID_t pfnGetSteamID = NULL;
static pfnGetMediumFriendAvatar_t pfnGetMediumFriendAvatar = NULL;
static pfnRequestUserInformation_t pfnRequestUserInformation = NULL;
static pfnGetImageSize_t pfnGetImageSize = NULL;
static pfnGetImageRGBA_t pfnGetImageRGBA = NULL;

static void InitSteamAPI(void)
{
	if (g_hSteamAPI && (pfnSteamFriends_v017 || pfnSteamInternal_FindOrCreateUserInterface))
		return;

	g_hSteamAPI = GetModuleHandleA("steam_api.dll");
	if (!g_hSteamAPI)
		g_hSteamAPI = LoadLibraryA("steam_api.dll");

	if (g_hSteamAPI)
	{
		pfnSteamFriends_v017 = (pfnSteamFriends_v017_t)GetProcAddress(g_hSteamAPI, "SteamAPI_SteamFriends_v017");
		pfnSteamUtils_v010 = (pfnSteamUtils_v010_t)GetProcAddress(g_hSteamAPI, "SteamAPI_SteamUtils_v010");
		pfnSteamUser_v021 = (pfnSteamUser_v021_t)GetProcAddress(g_hSteamAPI, "SteamAPI_SteamUser_v021");

		pfnSteamAPI_GetHSteamUser = (pfnSteamAPI_GetHSteamUser_t)GetProcAddress(g_hSteamAPI, "SteamAPI_GetHSteamUser");
		pfnSteamInternal_FindOrCreateUserInterface = (pfnSteamInternal_FindOrCreateUserInterface_t)GetProcAddress(g_hSteamAPI, "SteamInternal_FindOrCreateUserInterface");

		pfnGetSteamID = (pfnGetSteamID_t)GetProcAddress(g_hSteamAPI, "SteamAPI_ISteamUser_GetSteamID");
		pfnGetMediumFriendAvatar = (pfnGetMediumFriendAvatar_t)GetProcAddress(g_hSteamAPI, "SteamAPI_ISteamFriends_GetMediumFriendAvatar");
		pfnRequestUserInformation = (pfnRequestUserInformation_t)GetProcAddress(g_hSteamAPI, "SteamAPI_ISteamFriends_RequestUserInformation");
		pfnGetImageSize = (pfnGetImageSize_t)GetProcAddress(g_hSteamAPI, "SteamAPI_ISteamUtils_GetImageSize");
		pfnGetImageRGBA = (pfnGetImageRGBA_t)GetProcAddress(g_hSteamAPI, "SteamAPI_ISteamUtils_GetImageRGBA");
	}
}

static void* GetSteamFriends(void)
{
	InitSteamAPI();
	if (pfnSteamFriends_v017)
	{
		void* p = pfnSteamFriends_v017();
		if (p) return p;
	}
	if (pfnSteamInternal_FindOrCreateUserInterface)
	{
		int hUser = pfnSteamAPI_GetHSteamUser ? pfnSteamAPI_GetHSteamUser() : 0;
		const char* versions[] = { "SteamFriends017", "SteamFriends018", "SteamFriends016", "SteamFriends015" };
		for (size_t i = 0; i < sizeof(versions) / sizeof(versions[0]); i++)
		{
			void* p = pfnSteamInternal_FindOrCreateUserInterface(hUser, versions[i]);
			if (p) return p;
			if (hUser != 0)
			{
				p = pfnSteamInternal_FindOrCreateUserInterface(0, versions[i]);
				if (p) return p;
			}
		}
	}
	return NULL;
}

static void* GetSteamUtils(void)
{
	InitSteamAPI();
	if (pfnSteamUtils_v010)
	{
		void* p = pfnSteamUtils_v010();
		if (p) return p;
	}
	if (pfnSteamInternal_FindOrCreateUserInterface)
	{
		int hUser = pfnSteamAPI_GetHSteamUser ? pfnSteamAPI_GetHSteamUser() : 0;
		const char* versions[] = { "SteamUtils010", "SteamUtils011", "SteamUtils009", "SteamUtils008" };
		for (size_t i = 0; i < sizeof(versions) / sizeof(versions[0]); i++)
		{
			void* p = pfnSteamInternal_FindOrCreateUserInterface(0, versions[i]);
			if (p) return p;
		}
	}
	return NULL;
}

static void* GetSteamUser(void)
{
	InitSteamAPI();
	if (pfnSteamUser_v021)
	{
		void* p = pfnSteamUser_v021();
		if (p) return p;
	}
	if (pfnSteamInternal_FindOrCreateUserInterface)
	{
		int hUser = pfnSteamAPI_GetHSteamUser ? pfnSteamAPI_GetHSteamUser() : 0;
		const char* versions[] = { "SteamUser021", "SteamUser020", "SteamUser019", "SteamUser018" };
		for (size_t i = 0; i < sizeof(versions) / sizeof(versions[0]); i++)
		{
			void* p = pfnSteamInternal_FindOrCreateUserInterface(hUser, versions[i]);
			if (p) return p;
			if (hUser != 0)
			{
				p = pfnSteamInternal_FindOrCreateUserInterface(0, versions[i]);
				if (p) return p;
			}
		}
	}
	return NULL;
}

bool SpecXRay_IsPlayerBot(int playerIndex)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return true;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(playerIndex, &info);

	// The local human player is NEVER a bot
	if (info.thisplayer != 0 || (pLocal && playerIndex == pLocal->index))
		return false;

	// Check 1: Userinfo keys set by bots (YaPB, CS:CZ / zBot, ReGameDLL, CSDM)
	if (gEngfuncs.PlayerInfo_ValueForKey)
	{
		const char* val = gEngfuncs.PlayerInfo_ValueForKey(playerIndex, "*bot");
		if (val && val[0] != '\0' && (val[0] == '1' || !stricmp(val, "true") || !stricmp(val, "yes")))
			return true;

		// Note: Do NOT treat "*sid" as a bot marker — ReHLDS engine_i486.so sets "*sid"
		// for authenticated real Steam players too.

		val = gEngfuncs.PlayerInfo_ValueForKey(playerIndex, "bot");
		if (val && val[0] != '\0' && (val[0] == '1' || !stricmp(val, "true") || !stricmp(val, "yes")))
			return true;
	}

	// Check 2: Player Unique ID (Steam Auth)
	if (gEngfuncs.GetPlayerUniqueID)
	{
		char uid[64] = { 0 };
		if (!gEngfuncs.GetPlayerUniqueID(playerIndex, uid) || uid[0] == '\0')
		{
			return true;
		}
		if (!strnicmp(uid, "BOT", 3) || !strnicmp(uid, "bot", 3) ||
		    !stricmp(uid, "VALVE_ID_LAN") || !stricmp(uid, "STEAM_ID_LAN") || !stricmp(uid, "HLTV"))
		{
			return true;
		}
	}

	// Check 3: Real human players on Steam have a valid 64-bit SteamID in individual range
	if (info.m_nSteamID < 76561197960265728ULL)
		return true;

	// Check 4: YaPB avatars.cfg fake Steam IDs list
	static const uint64 s_yapbFakeSteamIDs[] = {
		76561198824784299ULL, 76561198007764214ULL, 76561198282309907ULL, 76561198173426854ULL,
		76561198189287387ULL, 76561198454548206ULL, 76561198813109996ULL, 76561198357926853ULL,
		76561198964532315ULL, 76561198078745340ULL, 76561198029448247ULL, 76561198971020119ULL,
		76561198281235027ULL, 76561198160435588ULL, 76561198451491670ULL, 76561198314767015ULL,
		76561198848243467ULL, 76561198798756599ULL, 76561198127882879ULL, 76561198049242617ULL,
		76561198247156514ULL, 76561198120614644ULL, 76561198205696041ULL, 76561198149965375ULL,
		76561198109600465ULL, 76561198094851203ULL, 76561198142543831ULL, 76561197997365684ULL,
		76561198975813864ULL, 76561198799029556ULL, 76561198187991066ULL, 76561198131984268ULL,
		76561198418691427ULL, 76561198165897856ULL, 76561198393573327ULL, 76561197987376673ULL,
		76561198198316937ULL, 76561198416777179ULL, 76561197969349762ULL, 76561198344695316ULL,
		76561198273780774ULL, 76561198179528373ULL, 76561198315042113ULL, 76561198815408627ULL,
		76561198835894201ULL, 76561198350551375ULL, 76561198433144450ULL, 76561198100425157ULL,
		76561198977884245ULL
	};
	for (size_t k = 0; k < sizeof(s_yapbFakeSteamIDs) / sizeof(s_yapbFakeSteamIDs[0]); k++)
	{
		if (info.m_nSteamID == s_yapbFakeSteamIDs[k])
			return true;
	}

	// Check 5: Bot name prefix
	if (info.name && (!strnicmp(info.name, "BOT", 3) || !strnicmp(info.name, "bot", 3)))
		return true;

	return false;
}

static bool IsHumanPlayer(int playerIndex, const hud_player_info_t &info)
{
	(void)info;
	return !SpecXRay_IsPlayerBot(playerIndex);
}

unsigned int SpecXRay_GetPlayerAvatar(int playerIndex, bool* pIsBot)
{
	if (pIsBot) *pIsBot = true;

	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return 0;

	// Robust bot detection: bots never get an avatar
	if (SpecXRay_IsPlayerBot(playerIndex))
	{
		if (pIsBot) *pIsBot = true;
		return 0;
	}

	if (pIsBot) *pIsBot = false;

	InitSteamAPI();

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(playerIndex, &info);

	bool isLocal = (pLocal && playerIndex == pLocal->index) || (info.thisplayer != 0);
	uint64 targetSteamID = 0;

	if (isLocal)
	{
		void* pUser = GetSteamUser();
		if (pUser && pfnGetSteamID)
		{
			targetSteamID = pfnGetSteamID(pUser);
		}

		if (targetSteamID == 0 && info.m_nSteamID != 0)
		{
			targetSteamID = info.m_nSteamID;
		}
	}
	else
	{
		targetSteamID = info.m_nSteamID;
	}

	if (targetSteamID == 0)
		return 0;

	// Check cache
	for (int i = 0; i < g_AvatarCacheCount; i++)
	{
		if (g_AvatarCache[i].steamId == targetSteamID)
			return g_AvatarCache[i].tex;
	}

	void* pFriends = GetSteamFriends();
	void* pUtils = GetSteamUtils();
	if (!pFriends || !pUtils || !pfnGetMediumFriendAvatar || !pfnGetImageSize || !pfnGetImageRGBA)
		return 0;

	int iImage = pfnGetMediumFriendAvatar(pFriends, targetSteamID);
	if (iImage <= 0)
	{
		if (pfnRequestUserInformation)
		{
			pfnRequestUserInformation(pFriends, targetSteamID, false);
		}
		return 0;
	}

	unsigned int w = 0, h = 0;
	if (!pfnGetImageSize(pUtils, iImage, &w, &h) || w == 0 || h == 0 || w > 256 || h > 256)
		return 0;

	unsigned char* rgba = (unsigned char*)malloc(w * h * 4);
	if (!rgba) return 0;

	if (!pfnGetImageRGBA(pUtils, iImage, rgba, (int)(w * h * 4)))
	{
		free(rgba);
		return 0;
	}

	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	glBindTexture(GL_TEXTURE_2D, 0);
	free(rgba);

	int cacheIdx = -1;
	if (g_AvatarCacheCount < MAX_CACHED_AVATARS)
	{
		cacheIdx = g_AvatarCacheCount++;
	}
	else
	{
		if (g_AvatarCache[0].tex)
		{
			glDeleteTextures(1, &g_AvatarCache[0].tex);
		}
		for (int i = 0; i < MAX_CACHED_AVATARS - 1; i++)
		{
			g_AvatarCache[i] = g_AvatarCache[i + 1];
		}
		cacheIdx = MAX_CACHED_AVATARS - 1;
	}

	g_AvatarCache[cacheIdx].steamId = targetSteamID;
	g_AvatarCache[cacheIdx].tex = tex;
	g_AvatarCache[cacheIdx].width = (int)w;
	g_AvatarCache[cacheIdx].height = (int)h;

	return tex;
}

static void ClearAvatarCache(void)
{
	for (int i = 0; i < g_AvatarCacheCount; i++)
	{
		if (g_AvatarCache[i].tex)
		{
			glDeleteTextures(1, &g_AvatarCache[i].tex);
			g_AvatarCache[i].tex = 0;
		}
	}
	memset(g_AvatarCache, 0, sizeof(g_AvatarCache));
	g_AvatarCacheCount = 0;
}

// Adaptive styling for tracer rays based on 3D distance and target type
static void GetRayStyle(float distMeters, bool bIsHuman, bool bHumanPink, int &r, int &g, int &b, float &thickness)
{
	// Adaptive thickness: 0.9px at >= 32m to 3.6px at <= 8m
	float thickT = (distMeters - 8.0f) / 24.0f;
	if (thickT < 0.0f) thickT = 0.0f;
	if (thickT > 1.0f) thickT = 1.0f;
	thickness = 3.6f - thickT * (3.6f - 0.9f);

	if (bIsHuman && bHumanPink)
	{
		// Human with pink option enabled:
		// Starts from vibrant Pink (255, 95, 185) when far,
		// smoothly reddening down to 10-5m (255, 30, 40)
		float t = (distMeters - 9.0f) / 21.0f; // 9m (0.0) to 30m (1.0)
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;

		r = 255;
		g = (int)(30.0f + t * (95.0f - 30.0f));
		b = (int)(40.0f + t * (185.0f - 40.0f));
	}
	else
	{
		// Standard: White in distance -> Yellow in 20-30m -> Red in 5-10m
		if (distMeters <= 10.0f)
		{
			// Critical close range (<= 10m): Bright Red
			r = 255;
			g = 30;
			b = 40;
		}
		else if (distMeters < 22.0f)
		{
			// 10m to 22m: Transitions Red -> Yellow (255, 225, 25)
			float f = (distMeters - 10.0f) / 12.0f;
			r = 255;
			g = (int)(30.0f + f * (225.0f - 30.0f));
			b = (int)(40.0f - f * (40.0f - 25.0f));
		}
		else if (distMeters < 32.0f)
		{
			// 22m to 32m: Begins yellowing from White -> Yellow
			float f = (distMeters - 22.0f) / 10.0f;
			r = 255;
			g = (int)(225.0f + f * (255.0f - 225.0f));
			b = (int)(25.0f  + f * (255.0f - 25.0f));
		}
		else
		{
			// Far range (>= 32m): Pure White
			r = 255;
			g = 255;
			b = 255;
		}
	}
}

// User Message Hooks
static int __MsgFunc_TeamInfo(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 2)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int idx = data[0];
		const char *teamName = (const char*)(data + 1);

		if (idx >= 1 && idx < MAX_PLAYERS)
		{
			if (!stricmp(teamName, "TERRORIST"))
				g_Players[idx].team = 1;
			else if (!stricmp(teamName, "CT"))
				g_Players[idx].team = 2;
			else if (!stricmp(teamName, "SPECTATOR"))
				g_Players[idx].team = 3;
			else
				g_Players[idx].team = 0;
		}
	}

	if (g_pfnOrigTeamInfo)
		return g_pfnOrigTeamInfo(pszName, iSize, pbuf);
	return 1;
}

static int __MsgFunc_ScoreAttrib(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 2)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int idx = data[0];
		int flags = data[1];

		if (idx >= 1 && idx < MAX_PLAYERS)
		{
			bool bWasDead = !g_Players[idx].alive;
			g_Players[idx].hasScoreAttrib = true;
			g_Players[idx].alive = !(flags & 1);
			if (!g_Players[idx].alive)
			{
				g_Players[idx].health = 0;
				cl_entity_t *pEnt = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(idx) : NULL;
				int snapMsg = SpecXRay_GetCurrentSnapshotMsg();
				if (SpecXRay_IsValidUserPtr(pEnt) && pEnt->curstate.messagenum > snapMsg)
					snapMsg = pEnt->curstate.messagenum;
				g_Players[idx].deadAtMessageNum = snapMsg;
				g_PlayerBones[idx].valid = false;
				g_PlayerBones[idx].head.valid = false;
			}
			else if (bWasDead)
			{
				// Keep deadAtMessageNum until a genuinely newer snapshot arrives so a player
				// respawning outside PVS never resurrects their stale pre-death entity state.
				if (g_Players[idx].health <= 0)
				{
					g_Players[idx].health = 100;
				}
				g_PlayerBones[idx].valid = false;
				g_PlayerBones[idx].head.valid = false;
			}
		}
	}

	if (g_pfnOrigScoreAttrib)
		return g_pfnOrigScoreAttrib(pszName, iSize, pbuf);
	return 1;
}

static int __MsgFunc_ScoreInfo(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 9)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int idx = data[0];
		short team = *(const short*)(data + 7);

		if (idx >= 1 && idx < MAX_PLAYERS)
		{
			if (team == 1 || team == 2)
				g_Players[idx].team = team;
		}
	}

	if (g_pfnOrigScoreInfo)
		return g_pfnOrigScoreInfo(pszName, iSize, pbuf);
	return 1;
}

static int __MsgFunc_Health(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 1)
	{
		cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
		if (pLocal && pLocal->index >= 1 && pLocal->index < MAX_PLAYERS)
		{
			int hp = *(const unsigned char*)pbuf;
			g_Players[pLocal->index].health = hp;
			g_Players[pLocal->index].alive = (hp > 0);
		}
	}

	if (g_pfnOrigHealth)
		return g_pfnOrigHealth(pszName, iSize, pbuf);
	return 1;
}

static int __MsgFunc_ResetHUD(const char *pszName, int iSize, void *pbuf)
{
	// ResetHUD fires only for the local player spawning; never blindly revive dead bots here
	// (other players' alive status is tracked authoritatively via ScoreAttrib).
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	if (pLocal && pLocal->index >= 1 && pLocal->index < MAX_PLAYERS)
	{
		g_Players[pLocal->index].health = 100;
		g_Players[pLocal->index].alive = true;
		g_Players[pLocal->index].hasScoreAttrib = true;
		g_Players[pLocal->index].deadAtMessageNum = 0;
	}

	if (g_pfnOrigResetHUD)
		return g_pfnOrigResetHUD(pszName, iSize, pbuf);
	return 1;
}


static int __MsgFunc_SpecHealth(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 1)
	{
		int target = g_ClientData.iuser2;
		if (target >= 1 && target < MAX_PLAYERS)
		{
			int hp = *(const unsigned char*)pbuf;
			g_Players[target].health = hp;
			if (hp <= 0)
				g_Players[target].alive = false;
			else
				g_Players[target].alive = true;
		}
	}

	if (g_pfnOrigSpecHealth)
		return g_pfnOrigSpecHealth(pszName, iSize, pbuf);
	return 1;
}

void SpecXRay_ShowToast(const char *msg)
{
	if (!msg) return;
	strncpy(g_szToastMsg, msg, sizeof(g_szToastMsg) - 1);
	g_szToastMsg[sizeof(g_szToastMsg) - 1] = '\0';
	g_flToastTime = (float)gEngfuncs.GetClientTime() + 2.5f;
}
#define ShowToast SpecXRay_ShowToast

static void Cmd_SpecXRayToggle(void)
{
	if (!spec_xray)
		return;

	float val = spec_xray->value;
	if (val > 0.0f)
	{
		gEngfuncs.Cvar_SetValue("spec_xray", 0.0f);
		ShowToast("CASTER X-RAY: [OFF]");
		gEngfuncs.pfnConsolePrint("[Caster X-Ray] Disabled\n");
	}
	else
	{
		gEngfuncs.Cvar_SetValue("spec_xray", 1.0f);
		ShowToast("CASTER X-RAY: [ON]");
		gEngfuncs.pfnConsolePrint("[Caster X-Ray] Enabled for Spectators\n");
		if (!spec_xray_unblock_pvs || spec_xray_unblock_pvs->value > 0.0f)
			SpecXRay_ApplyPvsPatch(true);
	}
}

static void Cmd_BoneDump(void)
{
	char buf[512];
	snprintf(buf, sizeof(buf), "[BoneDump] g_BoneCaptureCount=%d  g_SkeletonFrameCount=%d\n",
		g_BoneCaptureCount, g_SkeletonFrameCount);
	gEngfuncs.pfnConsolePrint(buf);

	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		if (!g_Players[i].active || !g_Players[i].alive)
			continue;

		auto &c = g_PlayerBones[i];
		auto &m = c.bones;
		float age = (float)gEngfuncs.GetClientTime() - c.lastCaptureTime;

		snprintf(buf, sizeof(buf),
			"  Player %d [%s] model=[%s] valid=%d age=%.2fs frame=%d\n",
			i, g_Players[i].name, g_Players[i].model, c.valid ? 1 : 0, age, c.captureFrame);
		gEngfuncs.pfnConsolePrint(buf);

		snprintf(buf, sizeof(buf),
			"    pelvis=%d spine=%d spine3=%d neck=%d head=%d\n",
			m.pelvis, m.spine, m.spine3, m.neck, m.head);
		gEngfuncs.pfnConsolePrint(buf);

		snprintf(buf, sizeof(buf),
			"    l_shoulder=%d l_upper=%d l_fore=%d l_hand=%d\n",
			m.l_shoulder, m.l_upperarm, m.l_forearm, m.l_hand);
		gEngfuncs.pfnConsolePrint(buf);

		snprintf(buf, sizeof(buf),
			"    r_shoulder=%d r_upper=%d r_fore=%d r_hand=%d\n",
			m.r_shoulder, m.r_upperarm, m.r_forearm, m.r_hand);
		gEngfuncs.pfnConsolePrint(buf);

		snprintf(buf, sizeof(buf),
			"    l_thigh=%d l_calf=%d l_foot=%d  r_thigh=%d r_calf=%d r_foot=%d\n",
			m.l_thigh, m.l_calf, m.l_foot, m.r_thigh, m.r_calf, m.r_foot);
		gEngfuncs.pfnConsolePrint(buf);

		if (c.valid)
		{
			snprintf(buf, sizeof(buf),
				"    captureOrigin=(%.1f, %.1f, %.1f)\n",
				c.captureOrigin[0], c.captureOrigin[1], c.captureOrigin[2]);
			gEngfuncs.pfnConsolePrint(buf);

			// Print world pos of ALL mapped bones
			struct { int idx; const char* name; } allKeys[] = {
				{m.pelvis,"pelvis"}, {m.spine,"spine"}, {m.spine3,"spine3"},
				{m.neck,"neck"}, {m.head,"head"},
				{m.l_shoulder,"l_shldr"}, {m.l_upperarm,"l_upper"}, {m.l_forearm,"l_fore"}, {m.l_hand,"l_hand"},
				{m.r_shoulder,"r_shldr"}, {m.r_upperarm,"r_upper"}, {m.r_forearm,"r_fore"}, {m.r_hand,"r_hand"},
				{m.l_thigh,"l_thigh"}, {m.l_calf,"l_calf"}, {m.l_foot,"l_foot"},
				{m.r_thigh,"r_thigh"}, {m.r_calf,"r_calf"}, {m.r_foot,"r_foot"}
			};
			for (int k = 0; k < 19; k++)
			{
				if (allKeys[k].idx >= 0 && allKeys[k].idx < 128)
				{
					snprintf(buf, sizeof(buf), "    %s[%d] world=(%.1f, %.1f, %.1f)\n",
						allKeys[k].name, allKeys[k].idx,
						c.worldPos[allKeys[k].idx][0], c.worldPos[allKeys[k].idx][1], c.worldPos[allKeys[k].idx][2]);
					gEngfuncs.pfnConsolePrint(buf);
				}
			}

			// Dump first 30 actual bone names from studiohdr if available
			cl_entity_t *pEnt = gEngfuncs.GetEntityByIndex(i);
			studiohdr_t *pHdr = NULL;
			if (pEnt && pEnt->model && g_pEngineStudio && g_pEngineStudio->Mod_Extradata)
				pHdr = (studiohdr_t *)g_pEngineStudio->Mod_Extradata(pEnt->model);
			if (pHdr && pHdr->numbones > 0 && pHdr->boneindex > 0)
			{
				mstudiobone_t *pb = (mstudiobone_t *)((byte *)pHdr + pHdr->boneindex);
				int nb = pHdr->numbones;
				if (nb > 30) nb = 30;
				snprintf(buf, sizeof(buf), "    [HDR] numbones=%d  first %d bone names:\n", pHdr->numbones, nb);
				gEngfuncs.pfnConsolePrint(buf);
				for (int b = 0; b < nb; b++)
				{
					snprintf(buf, sizeof(buf), "      bone[%d]=\"%.31s\" parent=%d\n", b, pb[b].name, pb[b].parent);
					gEngfuncs.pfnConsolePrint(buf);
				}
			}
		}
	}
}

void SpecXRay_Init(void)
{
	spec_xray          = RegisterCVar("spec_xray", "1", FCVAR_ARCHIVE);
	spec_xray_box      = RegisterCVar("spec_xray_box", "1", FCVAR_ARCHIVE);
	spec_xray_box_style= RegisterCVar("spec_xray_box_style", "0", FCVAR_ARCHIVE); // 0=3D Box, 1=CS2 Corners, 2=Full, 3=Glow Corners
	spec_xray_corner_len = RegisterCVar("spec_xray_corner_len", "28", FCVAR_ARCHIVE);
	spec_xray_thickness= RegisterCVar("spec_xray_thickness", "2", FCVAR_ARCHIVE);
	spec_xray_fill     = RegisterCVar("spec_xray_fill", "0", FCVAR_ARCHIVE);
	spec_xray_name     = RegisterCVar("spec_xray_name", "1", FCVAR_ARCHIVE);
	spec_xray_health   = RegisterCVar("spec_xray_health", "1", FCVAR_ARCHIVE);
	spec_xray_health_num = RegisterCVar("spec_xray_health_num", "1", FCVAR_ARCHIVE);
	spec_xray_avatar   = RegisterCVar("spec_xray_avatar", "1", FCVAR_ARCHIVE);
	spec_xray_distance = RegisterCVar("spec_xray_distance", "1", FCVAR_ARCHIVE);
	spec_xray_snaplines= RegisterCVar("spec_xray_snaplines", "0", FCVAR_ARCHIVE);
	spec_xray_head     = RegisterCVar("spec_xray_head", "1", FCVAR_ARCHIVE);
	spec_xray_head_custom_color = RegisterCVar("spec_xray_head_custom_color", "0", FCVAR_ARCHIVE);
	spec_xray_head_color        = RegisterCVar("spec_xray_head_color", "255 215 0", FCVAR_ARCHIVE);
	spec_xray_sight_line = RegisterCVar("spec_xray_sight_line", "1", FCVAR_ARCHIVE);
	spec_xray_skeleton = RegisterCVar("spec_xray_skeleton", "1", FCVAR_ARCHIVE);
	spec_xray_skeleton_thick    = RegisterCVar("spec_xray_skeleton_thick", "1.0", FCVAR_ARCHIVE);
	spec_xray_skeleton_alpha    = RegisterCVar("spec_xray_skeleton_alpha", "0", FCVAR_ARCHIVE);
	spec_xray_common_color = RegisterCVar("spec_xray_common_color", "1", FCVAR_ARCHIVE);
	spec_xray_color    = RegisterCVar("spec_xray_color", "0 220 255", FCVAR_ARCHIVE);
	spec_xray_key      = RegisterCVar("spec_xray_key", "x", FCVAR_ARCHIVE);
	spec_xray_t_color  = RegisterCVar("spec_xray_t_color", "235 125 35", FCVAR_ARCHIVE);  // Modern Amber CS2 T
	spec_xray_ct_color = RegisterCVar("spec_xray_ct_color", "45 155 245", FCVAR_ARCHIVE); // Modern Sapphire CS2 CT
	spec_xray_alpha    = RegisterCVar("spec_xray_alpha", "225", FCVAR_ARCHIVE);
	spec_xray_fade_dist= RegisterCVar("spec_xray_fade_dist", "0", FCVAR_ARCHIVE);
	spec_xray_badge_style = RegisterCVar("spec_xray_badge_style", "0", FCVAR_ARCHIVE); // 0=Modern CS2, 1=Minimal
	spec_xray_unblock_pvs = RegisterCVar("spec_xray_unblock_pvs", "1", FCVAR_ARCHIVE); // 1=Unblock PVS in mp.dll
	spec_xray_humans_only = RegisterCVar("spec_xray_humans_only", "0", FCVAR_ARCHIVE); // 0=all, 1=only real human players
	spec_xray_hp_fill_alpha = RegisterCVar("spec_xray_hp_fill_alpha", "25", FCVAR_ARCHIVE); // 5 - 80% HP fill opacity
	spec_xray_rays        = RegisterCVar("spec_xray_rays", "0", FCVAR_ARCHIVE); // 0=off, 1=on: enemy tracer rays
	spec_xray_team_rays   = RegisterCVar("spec_xray_team_rays", "0", FCVAR_ARCHIVE); // 0=off, 1=on: teammate tracer rays
	spec_xray_rays_human_pink = RegisterCVar("spec_xray_rays_human_pink", "0", FCVAR_ARCHIVE); // 0=off, 1=pink rays for humans
	spec_xray_glow            = RegisterCVar("spec_xray_glow", "1", FCVAR_ARCHIVE); // 0=off, 1=on: enemy glow
	spec_xray_glow_vis_only   = RegisterCVar("spec_xray_glow_vis_only", "0", FCVAR_ARCHIVE); // 0=always, 1=only when not behind wall
	spec_xray_glow_style      = RegisterCVar("spec_xray_glow_style", "0", FCVAR_ARCHIVE); // 0=Aura, 1=Model Shell, 2=Full
	spec_xray_glow_power      = RegisterCVar("spec_xray_glow_power", "2.0", FCVAR_ARCHIVE); // 0.5 - 5.0 strength
	spec_xray_glow_color      = RegisterCVar("spec_xray_glow_color", "255 45 45", FCVAR_ARCHIVE); // Custom RGB
	spec_xray_glow_team_col   = RegisterCVar("spec_xray_glow_team_col", "1", FCVAR_ARCHIVE); // 0=custom color, 1=team color
	spec_xray_glow_team       = RegisterCVar("spec_xray_glow_team", "1", FCVAR_ARCHIVE); // Alias for master menu
	spec_xray_glow_wall       = RegisterCVar("spec_xray_glow_wall", "0", FCVAR_ARCHIVE); // 0=vis only, 1=through walls, 2=two-color
	spec_xray_cull_hidden     = RegisterCVar("spec_xray_cull_hidden", "1", FCVAR_ARCHIVE); // 1=skip hidden 3D meshes while keeping 100% native bones
	spec_xray_perf            = RegisterCVar("spec_xray_perf", "0", 0); // 1=show live ms profiler overlay
	esca_spawn_box            = RegisterCVar("esca_spawn_box", "0", FCVAR_ARCHIVE);
	esca_spawn_box_dur        = RegisterCVar("esca_spawn_box_dur", "1.2", FCVAR_ARCHIVE);

	// Third-Person Mode CVars
	spec_tp               = RegisterCVar("spec_tp", "0", FCVAR_ARCHIVE);
	spec_tp_dist          = RegisterCVar("spec_tp_dist", "85", FCVAR_ARCHIVE);
	spec_tp_right         = RegisterCVar("spec_tp_right", "18", FCVAR_ARCHIVE);
	spec_tp_up            = RegisterCVar("spec_tp_up", "10", FCVAR_ARCHIVE);
	spec_tp_shoulder      = RegisterCVar("spec_tp_shoulder", "0", FCVAR_ARCHIVE);
	spec_tp_aim_converge  = RegisterCVar("spec_tp_aim_converge", "1", FCVAR_ARCHIVE);
	spec_tp_collision     = RegisterCVar("spec_tp_collision", "1", FCVAR_ARCHIVE);
	spec_tp_smooth        = RegisterCVar("spec_tp_smooth", "1", FCVAR_ARCHIVE);
	spec_tp_smooth_speed  = RegisterCVar("spec_tp_smooth_speed", "18", FCVAR_ARCHIVE);
	spec_tp_auto_scope    = RegisterCVar("spec_tp_auto_scope", "1", FCVAR_ARCHIVE);
	spec_tp_model_alpha   = RegisterCVar("spec_tp_model_alpha", "255", FCVAR_ARCHIVE);
	spec_tp_close_fade    = RegisterCVar("spec_tp_close_fade", "1", FCVAR_ARCHIVE);
	spec_tp_pitch_anim    = RegisterCVar("spec_tp_pitch_anim", "1", FCVAR_ARCHIVE);
	spec_tp_laser         = RegisterCVar("spec_tp_laser", "0", FCVAR_ARCHIVE);
	spec_tp_laser_color   = RegisterCVar("spec_tp_laser_color", "0 255 140", FCVAR_ARCHIVE);
	spec_tp_key           = RegisterCVar("spec_tp_key", "69", FCVAR_ARCHIVE);      // VK 'E' = 69
	spec_tp_key_mods      = RegisterCVar("spec_tp_key_mods", "0", FCVAR_ARCHIVE);
	spec_tp_swap_key      = RegisterCVar("spec_tp_swap_key", "72", FCVAR_ARCHIVE); // VK 'H' = 72
	spec_tp_swap_key_mods = RegisterCVar("spec_tp_swap_key_mods", "0", FCVAR_ARCHIVE);

	gEngfuncs.pfnAddCommand("spec_xray_toggle", Cmd_SpecXRayToggle);
	gEngfuncs.pfnAddCommand("spec_xray_bonedump", Cmd_BoneDump);
	gEngfuncs.pfnAddCommand("spec_tp_toggle", SpecXRay_ToggleThirdPerson);
	gEngfuncs.pfnAddCommand("spec_tp_shoulder_swap", SpecXRay_SwapShoulder);

	// Hook User Messages safely via MetaHook API
	if (g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
	{
		g_pfnOrigTeamInfo    = g_pMetaHookAPI->HookUserMsg("TeamInfo", __MsgFunc_TeamInfo);
		g_pfnOrigScoreAttrib = g_pMetaHookAPI->HookUserMsg("ScoreAttrib", __MsgFunc_ScoreAttrib);
		g_pfnOrigScoreInfo   = g_pMetaHookAPI->HookUserMsg("ScoreInfo", __MsgFunc_ScoreInfo);
		g_pfnOrigHealth      = g_pMetaHookAPI->HookUserMsg("Health", __MsgFunc_Health);
		g_pfnOrigResetHUD    = g_pMetaHookAPI->HookUserMsg("ResetHUD", __MsgFunc_ResetHUD);
		g_pfnOrigSpecHealth  = g_pMetaHookAPI->HookUserMsg("SpecHealth", __MsgFunc_SpecHealth);
	}

	memset(g_Players, 0, sizeof(g_Players));
	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		g_Players[i].health = 100;
		g_Players[i].alive = false;
		g_Players[i].hasScoreAttrib = false;
		g_Players[i].lastMessageNum = 0;
		g_Players[i].lastUpdateTime = 0.0f;
		g_Players[i].deadAtMessageNum = 0;
	}

	gEngfuncs.pfnConsolePrint("[Caster X-Ray v2.6] Plugin initialized (Smart Occlusion Culling + Fast Matrix W2S). Press [X] for X-Ray, [V] for Third-Person, [F5] for Settings GUI.\n");
}

void SpecXRay_VidInit(void)
{
	SpecXRay_ClearTransientModeState();
	if (g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
	{
		if (!g_pfnOrigSpecHealth)
			g_pfnOrigSpecHealth  = g_pMetaHookAPI->HookUserMsg("SpecHealth", __MsgFunc_SpecHealth);
	}
	memset(g_PlayerOcclusionCache, 0, sizeof(g_PlayerOcclusionCache));
	g_flProjScaleY = 0.0f;
	g_bViewProjValid = false;
	g_iViewProjFrame = -1;
	g_iSnapMsgCacheFrame = -1;
	g_iSnapMsgCacheValue = 0;
	g_ModelBoneCacheCount = 0;
	g_bTPWasActive = false;
	s_iLastSyncedPvs = -1;
	ClearAvatarCache();
}

void SpecXRay_Shutdown(void)
{
	SpecXRay_ClearTransientModeState();
	s_iLastSyncedPvs = -1;
	SpecXRay_ApplyPvsPatch(false);
	ClearAvatarCache();
}

void SpecXRay_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	(void)flTime;
	if (cdata && cdata->fov > 0.0f)
	{
		g_flCurrentFOV = cdata->fov;
	}
}

void SpecXRay_TxferPredictionData(struct clientdata_s *pcd)
{
	if (pcd)
	{
		memcpy(&g_ClientData, pcd, sizeof(clientdata_t));
		g_bHasClientData = true;
		if (pcd->fov > 0.0f)
			g_flCurrentFOV = pcd->fov;
	}
}

void SpecXRay_Reset(void)
{
	SpecXRay_ClearTransientModeState();
	ZeusFX_Reset();
	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		g_Players[i].health = 100;
		g_Players[i].alive = false;
		g_Players[i].hasScoreAttrib = false;
		g_Players[i].lastMessageNum = 0;
		g_Players[i].lastUpdateTime = 0.0f;
		g_Players[i].deadAtMessageNum = 0;
	}
	memset(g_PlayerBones, 0, sizeof(g_PlayerBones));
	memset(g_PlayerOcclusionCache, 0, sizeof(g_PlayerOcclusionCache));
	g_flProjScaleY = 0.0f;
	g_bViewProjValid = false;
	g_iViewProjFrame = -1;
	g_iSnapMsgCacheFrame = -1;
	g_iSnapMsgCacheValue = 0;
	g_ModelBoneCacheCount = 0;
	g_SkeletonFrameCount = 1;
	g_bTPWasActive = false;
	g_flCurrentFOV = 90.0f;
}

void SpecXRay_EndFrame(void)
{
	if (SpecXRay_IsPerfOverlayActive())
	{
		if (!g_Perf.initialized)
		{
			QueryPerformanceFrequency(&g_Perf.qpcFreq);
			QueryPerformanceCounter(&g_Perf.lastFrameQpc);
			g_Perf.initialized = true;
		}
		else if (g_Perf.qpcFreq.QuadPart > 0)
		{
			LARGE_INTEGER now;
			QueryPerformanceCounter(&now);
			double frameMs = (double)(now.QuadPart - g_Perf.lastFrameQpc.QuadPart) * 1000.0 / (double)g_Perf.qpcFreq.QuadPart;
			g_Perf.lastFrameQpc = now;
			if (frameMs > 0.05 && frameMs < 250.0)
			{
				const double a = 0.08;
				g_Perf.avgFrameMs       = (g_Perf.avgFrameMs  <= 0.0) ? frameMs                 : (g_Perf.avgFrameMs       * (1.0 - a) + frameMs                 * a);
				g_Perf.avgStudioMs      = (g_Perf.avgStudioMs <= 0.0) ? g_Perf.curStudioMs      : (g_Perf.avgStudioMs      * (1.0 - a) + g_Perf.curStudioMs      * a);
				g_Perf.avgStudioFullMs  = (g_Perf.avgStudioFullMs  <= 0.0) ? g_Perf.curStudioFullMs  : (g_Perf.avgStudioFullMs  * (1.0 - a) + g_Perf.curStudioFullMs  * a);
				g_Perf.avgStudioBonesMs = (g_Perf.avgStudioBonesMs <= 0.0) ? g_Perf.curStudioBonesMs : (g_Perf.avgStudioBonesMs * (1.0 - a) + g_Perf.curStudioBonesMs * a);
				g_Perf.avgHudMs         = (g_Perf.avgHudMs    <= 0.0) ? g_Perf.curHudMs         : (g_Perf.avgHudMs         * (1.0 - a) + g_Perf.curHudMs         * a);
				g_Perf.avgOcclMs        = (g_Perf.avgOcclMs   <= 0.0) ? g_Perf.curOcclMs        : (g_Perf.avgOcclMs        * (1.0 - a) + g_Perf.curOcclMs        * a);
				g_Perf.avgTraces        = (g_Perf.avgTraces   <= 0.0) ? (double)g_Perf.curTraces : (g_Perf.avgTraces       * (1.0 - a) + (double)g_Perf.curTraces * a);
			}
		}

		g_Perf.dispFull          = g_Perf.curFull;
		g_Perf.dispBonesOnly     = g_Perf.curBonesOnly;
		g_Perf.dispSkipped       = g_Perf.curSkipped;
		g_Perf.dispBonesCaptured = g_Perf.curBonesCaptured;
		g_Perf.dispStartSolid    = g_Perf.curStartSolid;
		g_Perf.usedFastW2S       = (g_bViewProjValid && g_iViewProjFrame == g_SkeletonFrameCount);
		if (g_Perf.curSlowFullMs > 0.05)
		{
			g_Perf.dispSlowFullMs = g_Perf.curSlowFullMs;
			strncpy(g_Perf.dispSlowFullModel, g_Perf.curSlowFullModel, sizeof(g_Perf.dispSlowFullModel) - 1);
			g_Perf.dispSlowFullModel[sizeof(g_Perf.dispSlowFullModel) - 1] = '\0';
		}
		else if (g_Perf.curFull == 0)
		{
			g_Perf.dispSlowFullMs *= 0.92;
			if (g_Perf.dispSlowFullMs < 0.05)
				g_Perf.dispSlowFullModel[0] = '\0';
		}
	}

	g_Perf.curStudioMs = 0.0;
	g_Perf.curStudioFullMs = 0.0;
	g_Perf.curStudioBonesMs = 0.0;
	g_Perf.curSlowFullMs = 0.0;
	g_Perf.curSlowFullModel[0] = '\0';
	g_Perf.curHudMs = 0.0;
	g_Perf.curOcclMs = 0.0;
	g_Perf.curTraces = 0;
	g_Perf.curFull = 0;
	g_Perf.curBonesOnly = 0;
	g_Perf.curSkipped = 0;
	g_Perf.curBonesCaptured = 0;
	g_Perf.curStartSolid = 0;

	g_SkeletonFrameCount++;
}

bool SpecXRay_IsPerfOverlayActive(void)
{
	return (spec_xray_perf && spec_xray_perf->value > 0.0f);
}

void SpecXRay_PerfAddStudioTime(double ms, int renderMode, const char *modelName)
{
	g_Perf.curStudioMs += ms;
	if (renderMode == SPEC_RENDER_SKIP_ALL)
	{
		g_Perf.curSkipped++;
	}
	else if (renderMode == SPEC_RENDER_BONES_ONLY)
	{
		g_Perf.curBonesOnly++;
		g_Perf.curStudioBonesMs += ms;
	}
	else
	{
		g_Perf.curFull++;
		g_Perf.curStudioFullMs += ms;
		if (ms > g_Perf.curSlowFullMs)
		{
			g_Perf.curSlowFullMs = ms;
			if (modelName && modelName[0])
			{
				const char *base = strrchr(modelName, '/');
				const char *base2 = strrchr(modelName, '\\');
				if (base2 && (!base || base2 > base)) base = base2;
				base = base ? (base + 1) : modelName;
				strncpy(g_Perf.curSlowFullModel, base, sizeof(g_Perf.curSlowFullModel) - 1);
				g_Perf.curSlowFullModel[sizeof(g_Perf.curSlowFullModel) - 1] = '\0';
			}
		}
	}
}

void SpecXRay_PerfSetHudTime(double ms)
{
	g_Perf.curHudMs = ms;
}

void SpecXRay_PerfSetHookReady(bool ready)
{
	g_Perf.hookReady = ready;
}

void SpecXRay_CaptureViewProjMatrix(void)
{
	float matMV[16], matProj[16];
	glGetFloatv(GL_MODELVIEW_MATRIX, matMV);
	glGetFloatv(GL_PROJECTION_MATRIX, matProj);

	// Validate that we captured an active 3D perspective projection matrix (not 2D ortho/identity)
	if (fabsf(matProj[0]) < 0.001f || fabsf(matProj[5]) < 0.001f || fabsf(matProj[11]) < 0.001f)
	{
		return;
	}

	// Column-major matrix multiplication: VP = Proj * MV
	for (int c = 0; c < 4; c++)
	{
		for (int r = 0; r < 4; r++)
		{
			g_matViewProj[c * 4 + r] =
				matProj[0 * 4 + r] * matMV[c * 4 + 0] +
				matProj[1 * 4 + r] * matMV[c * 4 + 1] +
				matProj[2 * 4 + r] * matMV[c * 4 + 2] +
				matProj[3 * 4 + r] * matMV[c * 4 + 3];
		}
	}

	g_flProjScaleY = fabsf(matProj[5]) * 0.5f;
	g_bViewProjValid = true;
	g_iViewProjFrame = g_SkeletonFrameCount;
}

bool SpecXRay_IsSpectator(void)
{
	if (gEngfuncs.IsSpectateOnly && gEngfuncs.IsSpectateOnly())
		return true;

	if (g_bHasClientData)
	{
		if (g_ClientData.iuser1 > OBS_NONE)
			return true;
		if (g_ClientData.deadflag != 0)
			return true;
	}

	cl_entity_t *pLocal = SafeGetLocalPlayer();
	if (pLocal && pLocal->index > 0 && pLocal->index < MAX_PLAYERS)
	{
		if (g_Players[pLocal->index].team == 3)
			return true;
		if (!g_Players[pLocal->index].alive && (!g_bHasClientData || g_ClientData.deadflag != 0))
			return true;
	}

	return false;
}

static bool SpecXRay_IsLocalPlayerDead(void)
{
	if (gEngfuncs.IsSpectateOnly && gEngfuncs.IsSpectateOnly())
		return false;

	cl_entity_t *pLocal = SafeGetLocalPlayer();
	if (!pLocal)
		return false;

	int localIdx = pLocal->index;
	// Keep Caster X-Ray active for pure spectators (team 3), disable only while dead waiting to respawn
	if (localIdx >= 1 && localIdx < MAX_PLAYERS && g_Players[localIdx].team == 3)
		return false;

	if (g_bHasClientData)
	{
		if (g_ClientData.deadflag != 0 || g_ClientData.iuser1 > OBS_NONE)
			return true;
		if (g_ClientData.health <= 0.0f &&
		    localIdx >= 1 && localIdx < MAX_PLAYERS &&
		    g_Players[localIdx].hasScoreAttrib && !g_Players[localIdx].alive)
			return true;
		return false;
	}

	if (localIdx >= 1 && localIdx < MAX_PLAYERS && g_Players[localIdx].hasScoreAttrib)
		return !g_Players[localIdx].alive;

	return false;
}

bool SpecXRay_IsActive(void)
{
	if (SpecXRay_IsEndScreenActive())
		return false;

	if (SpecXRay_IsLocalPlayerDead())
		return false;

	if (spec_xray && spec_xray->value > 0.0f)
		return true;

	if (SpecXRay_IsKillPulseActive() || SpecXRay_IsBountyActive() || SpecXRay_IsEscaBoxActive())
		return true;

	return false;
}

// ----------------------------------------------------------------------------
// Third-Person Camera & Precision Parallax Convergence Subsystem
// ----------------------------------------------------------------------------

extern void SpecXRayGUI_SyncCVarsToUI(void);

static inline void TP_AngleVectors(const float angles[3], float forward[3], float right[3], float up[3])
{
	float pitch = angles[0] * (3.1415926535f / 180.0f);
	float yaw   = angles[1] * (3.1415926535f / 180.0f);
	float roll  = angles[2] * (3.1415926535f / 180.0f);

	float sp = sinf(pitch), cp = cosf(pitch);
	float sy = sinf(yaw),   cy = cosf(yaw);
	float sr = sinf(roll),  cr = cosf(roll);

	if (forward)
	{
		forward[0] = cp * cy;
		forward[1] = cp * sy;
		forward[2] = -sp;
	}
	if (right)
	{
		right[0] = (-1.0f * sr * sp * cy + -1.0f * cr * -sy);
		right[1] = (-1.0f * sr * sp * sy + -1.0f * cr * cy);
		right[2] = -1.0f * sr * cp;
	}
	if (up)
	{
		up[0] = (cr * sp * cy + -sr * -sy);
		up[1] = (cr * sp * sy + -sr * cy);
		up[2] = cr * cp;
	}
}

static inline void TP_VectorAngles(const float forward[3], float angles[3])
{
	float dx = forward[0];
	float dy = forward[1];
	float dz = forward[2];
	float horiz = sqrtf(dx * dx + dy * dy);

	if (horiz < 1e-5f)
	{
		angles[0] = (dz > 0.0f) ? -89.0f : 89.0f;
		angles[1] = 0.0f;
		angles[2] = 0.0f;
	}
	else
	{
		angles[0] = atan2f(-dz, horiz) * (180.0f / 3.1415926535f);
		angles[1] = atan2f(dy, dx) * (180.0f / 3.1415926535f);
		angles[2] = 0.0f;
	}

	if (angles[0] > 89.0f)  angles[0] = 89.0f;
	if (angles[0] < -89.0f) angles[0] = -89.0f;
}

static inline float TP_NormalizeAngle(float a)
{
	while (a > 180.0f)  a -= 360.0f;
	while (a < -180.0f) a += 360.0f;
	return a;
}

bool SpecXRay_IsThirdPersonActive(void)
{
	if (SpecXRay_IsEndScreenActive())
		return false;

	if (!spec_tp || spec_tp->value <= 0.0f)
		return false;

	cl_entity_t *pLocal = SafeGetLocalPlayer();
	if (!pLocal)
		return false;

	// Disable Third-Person when dead or spectating so standard deathcam/spectator camera works cleanly
	if (SpecXRay_IsSpectator())
		return false;

	// Automatic 1st-person switch when zoomed in with sniper scope (AWP, Scout, AUG, SG552)
	if (!spec_tp_auto_scope || spec_tp_auto_scope->value > 0.0f)
	{
		float fov = g_flCurrentFOV;
		if (g_bHasClientData && g_ClientData.fov > 0.0f)
			fov = g_ClientData.fov;
		if (fov > 1.0f && fov < 65.0f)
			return false;
	}

	return true;
}

void SpecXRay_ToggleThirdPerson(void)
{
	if (!spec_tp)
		return;

	if (spec_tp->value > 0.0f)
	{
		gEngfuncs.Cvar_SetValue("spec_tp", 0.0f);
		ShowToast("ВИД ОТ 3-ГО ЛИЦА: [ВЫКЛ]");
		gEngfuncs.pfnConsolePrint("[Third-Person] Disabled (1st-person view)\n");
	}
	else
	{
		gEngfuncs.Cvar_SetValue("spec_tp", 1.0f);
		ShowToast("ВИД ОТ 3-ГО ЛИЦА: [ВКЛ]");
		gEngfuncs.pfnConsolePrint("[Third-Person] Enabled\n");
	}
	SpecXRayGUI_SyncCVarsToUI();
}

void SpecXRay_SwapShoulder(void)
{
	if (!spec_tp_shoulder)
		return;

	int cur = (int)spec_tp_shoulder->value;
	if (cur == 0)
	{
		gEngfuncs.Cvar_SetValue("spec_tp_shoulder", 1.0f);
		ShowToast("ПЛЕЧО КАМЕРЫ: [ЛЕВОЕ]");
	}
	else
	{
		gEngfuncs.Cvar_SetValue("spec_tp_shoulder", 0.0f);
		ShowToast("ПЛЕЧО КАМЕРЫ: [ПРАВОЕ]");
	}
	SpecXRayGUI_SyncCVarsToUI();
}

int SpecXRay_GetThirdPersonModelAlpha(void)
{
	int baseAlpha = spec_tp_model_alpha ? (int)spec_tp_model_alpha->value : 255;
	if (baseAlpha < 20) baseAlpha = 20;
	if (baseAlpha > 255) baseAlpha = 255;

	if (!spec_tp_close_fade || spec_tp_close_fade->value > 0.0f)
	{
		// When walls push the camera within [16..48] units of the player's eyes, smoothly fade model alpha
		// so the player's own head/shoulders never block the center crosshair!
		const float minHideDist = 16.0f;
		const float fadeStartDist = 48.0f;
		if (g_flTPActualCamDist <= minHideDist)
			return 0;
		if (g_flTPActualCamDist < fadeStartDist)
		{
			float f = (g_flTPActualCamDist - minHideDist) / (fadeStartDist - minHideDist);
			int faded = (int)((float)baseAlpha * f);
			if (faded < 0) faded = 0;
			return faded;
		}
	}

	return baseAlpha;
}

void SpecXRay_GetThirdPersonAimAngles(float outAngles[3])
{
	if (!outAngles)
		return;

	if (spec_tp_aim_converge && spec_tp_aim_converge->value > 0.0f &&
	    (g_vecTPConvergedAngles[0] != 0.0f || g_vecTPConvergedAngles[1] != 0.0f))
	{
		outAngles[0] = g_vecTPConvergedAngles[0];
		outAngles[1] = g_vecTPConvergedAngles[1];
		outAngles[2] = 0.0f;
	}
	else if (g_vecTPRawViewAngles[0] != 0.0f || g_vecTPRawViewAngles[1] != 0.0f)
	{
		outAngles[0] = g_vecTPRawViewAngles[0];
		outAngles[1] = g_vecTPRawViewAngles[1];
		outAngles[2] = 0.0f;
	}
	else
	{
		gEngfuncs.GetViewAngles(outAngles);
		outAngles[2] = 0.0f;
	}
}

// Trace along camera center ray against both world BSP and enemy studio hitboxes while ignoring local player
static void TP_TraceCrosshairAimRay(const float rayStart[3], const float rayEnd[3], int localEntIdx, float outHitPos[3])
{
	outHitPos[0] = rayEnd[0];
	outHitPos[1] = rayEnd[1];
	outHitPos[2] = rayEnd[2];

	if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlayerTrace)
	{
		gEngfuncs.pEventAPI->EV_PushPMStates();
		gEngfuncs.pEventAPI->EV_SetSolidPlayers(localEntIdx - 1);
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);

		int ignorePe = -1;
		if (gEngfuncs.pEventAPI->EV_GetPhysent)
		{
			for (int pe = 0; pe < 64; pe++)
			{
				physent_t *p = gEngfuncs.pEventAPI->EV_GetPhysent(pe);
				if (!p) break;
				if (p->info == localEntIdx)
				{
					ignorePe = pe;
					break;
				}
			}
		}

		pmtrace_t tr;
		memset(&tr, 0, sizeof(tr));
		gEngfuncs.pEventAPI->EV_PlayerTrace((float *)rayStart, (float *)rayEnd, PM_NORMAL | PM_GLASS_IGNORE, ignorePe, &tr);

		// Safety fallback if local player physent was still hit
		if (gEngfuncs.pEventAPI->EV_IndexFromTrace)
		{
			int hitEnt = gEngfuncs.pEventAPI->EV_IndexFromTrace(&tr);
			if (hitEnt == localEntIdx && tr.ent >= 0)
			{
				int skipPe = tr.ent;
				memset(&tr, 0, sizeof(tr));
				gEngfuncs.pEventAPI->EV_PlayerTrace((float *)rayStart, (float *)rayEnd, PM_NORMAL | PM_GLASS_IGNORE, skipPe, &tr);
			}
		}

		gEngfuncs.pEventAPI->EV_PopPMStates();

		if (tr.fraction < 1.0f && !tr.startsolid && !tr.allsolid &&
		    !isnan(tr.endpos[0]) && !isnan(tr.endpos[1]) && !isnan(tr.endpos[2]))
		{
			outHitPos[0] = tr.endpos[0];
			outHitPos[1] = tr.endpos[1];
			outHitPos[2] = tr.endpos[2];
			return;
		}
	}

	// Fallback to PM_TraceLine if pEventAPI is unavailable
	if (gEngfuncs.PM_TraceLine)
	{
		pmtrace_t *tr = gEngfuncs.PM_TraceLine((float *)rayStart, (float *)rayEnd, PM_TRACELINE_PHYSENTSONLY | PM_GLASS_IGNORE, 2, -1);
		if (tr && tr->fraction < 1.0f && !tr->startsolid && !tr->allsolid &&
		    !isnan(tr->endpos[0]) && !isnan(tr->endpos[1]) && !isnan(tr->endpos[2]))
		{
			outHitPos[0] = tr->endpos[0];
			outHitPos[1] = tr->endpos[1];
			outHitPos[2] = tr->endpos[2];
		}
	}
}

// Compute converged firing angles from gunPos to the 3D point under the center crosshair
static void TP_ComputeConvergedAngles(
	const float rawAngles[3],
	const float gunPos[3],
	const float shoulderPivot[3],
	int localEntIdx,
	float outAimPoint[3],
	float outConvergedAngles[3])
{
	float camFwd[3], camRight[3], camUp[3];
	TP_AngleVectors(rawAngles, camFwd, camRight, camUp);

	// The camera sits on the ray (shoulderPivot - camFwd * dist) and looks along +camFwd.
	// Therefore, the half-line starting at shoulderPivot along +camFwd is the EXACT center crosshair ray
	// at the depth of the player's eyes, invariant to camera distance!
	float rayStart[3] = {
		shoulderPivot[0],
		shoulderPivot[1],
		shoulderPivot[2]
	};
	float rayEnd[3] = {
		shoulderPivot[0] + camFwd[0] * 8192.0f,
		shoulderPivot[1] + camFwd[1] * 8192.0f,
		shoulderPivot[2] + camFwd[2] * 8192.0f
	};

	float hitPos[3];
	TP_TraceCrosshairAimRay(rayStart, rayEnd, localEntIdx, hitPos);

	// Enforce minimum forward distance in front of the player's eyes (36 units ~ 0.9m)
	// so standing face-first against a wall never swings aim angles sideways
	float dx = hitPos[0] - shoulderPivot[0];
	float dy = hitPos[1] - shoulderPivot[1];
	float dz = hitPos[2] - shoulderPivot[2];
	float forwardDist = dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2];

	const float minConvergeDist = 36.0f;
	if (forwardDist < minConvergeDist || isnan(forwardDist))
	{
		hitPos[0] = shoulderPivot[0] + camFwd[0] * minConvergeDist;
		hitPos[1] = shoulderPivot[1] + camFwd[1] * minConvergeDist;
		hitPos[2] = shoulderPivot[2] + camFwd[2] * minConvergeDist;
	}

	outAimPoint[0] = hitPos[0];
	outAimPoint[1] = hitPos[1];
	outAimPoint[2] = hitPos[2];

	float aimDir[3] = {
		hitPos[0] - gunPos[0],
		hitPos[1] - gunPos[1],
		hitPos[2] - gunPos[2]
	};

	float aimLenSq = aimDir[0] * aimDir[0] + aimDir[1] * aimDir[1] + aimDir[2] * aimDir[2];
	if (aimLenSq < 1.0f || isnan(aimLenSq) || isinf(aimLenSq))
	{
		outConvergedAngles[0] = rawAngles[0];
		outConvergedAngles[1] = rawAngles[1];
		outConvergedAngles[2] = 0.0f;
		return;
	}

	TP_VectorAngles(aimDir, outConvergedAngles);
	if (isnan(outConvergedAngles[0]) || isinf(outConvergedAngles[0]) ||
	    isnan(outConvergedAngles[1]) || isinf(outConvergedAngles[1]))
	{
		outConvergedAngles[0] = rawAngles[0];
		outConvergedAngles[1] = rawAngles[1];
		outConvergedAngles[2] = 0.0f;
		return;
	}

	// Safety bound on angular parallax correction (prevents extreme snaps in degenerate geometry)
	float dPitch = TP_NormalizeAngle(outConvergedAngles[0] - rawAngles[0]);
	float dYaw   = TP_NormalizeAngle(outConvergedAngles[1] - rawAngles[1]);
	const float maxParallaxDeg = 28.0f;
	if (dPitch >  maxParallaxDeg) dPitch =  maxParallaxDeg;
	if (dPitch < -maxParallaxDeg) dPitch = -maxParallaxDeg;
	if (dYaw   >  maxParallaxDeg) dYaw   =  maxParallaxDeg;
	if (dYaw   < -maxParallaxDeg) dYaw   = -maxParallaxDeg;

	outConvergedAngles[0] = rawAngles[0] + dPitch;
	outConvergedAngles[1] = TP_NormalizeAngle(rawAngles[1] + dYaw);
	outConvergedAngles[2] = 0.0f;
	if (outConvergedAngles[0] > 89.0f)  outConvergedAngles[0] = 89.0f;
	if (outConvergedAngles[0] < -89.0f) outConvergedAngles[0] = -89.0f;
}

static float TP_TraceWorldCameraSegment(const float start[3], const float end[3], int ignorePlayerIdx)
{
	if (isnan(start[0]) || isnan(start[1]) || isnan(start[2]) ||
	    isnan(end[0])   || isnan(end[1])   || isnan(end[2]))
		return 1.0f;

	int ignorePe = -1;
	if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_GetPhysent)
	{
		for (int pe = 0; pe < 64; pe++)
		{
			physent_t *p = gEngfuncs.pEventAPI->EV_GetPhysent(pe);
			if (!p) break;
			if (p->info == ignorePlayerIdx)
			{
				ignorePe = pe;
				break;
			}
		}
	}

	if (gEngfuncs.PM_TraceLine)
	{
		pmtrace_t *tr = gEngfuncs.PM_TraceLine((float *)start, (float *)end, PM_TRACELINE_PHYSENTSONLY | PM_STUDIO_IGNORE | PM_GLASS_IGNORE, 0, ignorePe);
		if (tr)
		{
			if (tr->allsolid || tr->startsolid)
				return 0.0f;
			if (isnan(tr->fraction) || isinf(tr->fraction))
				return 1.0f;
			if (tr->fraction < 0.0f) return 0.0f;
			if (tr->fraction > 1.0f) return 1.0f;
			return tr->fraction;
		}
	}

	return 1.0f;
}

static float g_vecCameraPos[3] = { 0 };
static float g_vecCameraFwd[3] = { 0 };
static float g_vecCameraRight[3] = { 0 };
static float g_vecCameraUp[3] = { 0 };
static bool  g_bCameraBasisValid = false;
static int   g_iCameraFrame = 0;

void SpecXRay_GetCameraOrigin(float outPos[3])
{
	if (g_vecCameraPos[0] != 0.0f || g_vecCameraPos[1] != 0.0f || g_vecCameraPos[2] != 0.0f)
	{
		outPos[0] = g_vecCameraPos[0];
		outPos[1] = g_vecCameraPos[1];
		outPos[2] = g_vecCameraPos[2];
		return;
	}

	if (g_pEngineStudio && g_pEngineStudio->GetViewInfo)
	{
		float u[3], r[3], f[3];
		g_pEngineStudio->GetViewInfo(outPos, u, r, f);
		if (outPos[0] != 0.0f || outPos[1] != 0.0f || outPos[2] != 0.0f)
			return;
	}

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (pLocal)
	{
		outPos[0] = pLocal->origin[0];
		outPos[1] = pLocal->origin[1];
		outPos[2] = pLocal->origin[2] + (pLocal->curstate.usehull == 1 ? 12.0f : 17.0f);
	}
}

void SpecXRay_GetCameraForward(float outFwd[3])
{
	if (g_vecCameraFwd[0] != 0.0f || g_vecCameraFwd[1] != 0.0f || g_vecCameraFwd[2] != 0.0f)
	{
		outFwd[0] = g_vecCameraFwd[0];
		outFwd[1] = g_vecCameraFwd[1];
		outFwd[2] = g_vecCameraFwd[2];
		return;
	}

	if (g_pEngineStudio && g_pEngineStudio->GetViewInfo)
	{
		float p[3], u[3], r[3];
		g_pEngineStudio->GetViewInfo(p, u, r, outFwd);
		if (outFwd[0] != 0.0f || outFwd[1] != 0.0f || outFwd[2] != 0.0f)
			return;
	}

	float viewAngles[3] = { 0 };
	gEngfuncs.GetViewAngles(viewAngles);
	float pRad = viewAngles[0] * (3.1415926535f / 180.0f);
	float yRad = viewAngles[1] * (3.1415926535f / 180.0f);
	outFwd[0] = cosf(pRad) * cosf(yRad);
	outFwd[1] = cosf(pRad) * sinf(yRad);
	outFwd[2] = -sinf(pRad);
}

void SpecXRay_V_CalcRefdef(struct ref_params_s *pparams)
{
	if (!pparams)
		return;

	g_iCameraFrame++;

	if (pparams->nextView != 0 || pparams->intermission != 0)
	{
		g_vecCameraPos[0] = pparams->vieworg[0];
		g_vecCameraPos[1] = pparams->vieworg[1];
		g_vecCameraPos[2] = pparams->vieworg[2];
		g_vecCameraFwd[0] = pparams->forward[0];
		g_vecCameraFwd[1] = pparams->forward[1];
		g_vecCameraFwd[2] = pparams->forward[2];
		g_vecCameraRight[0] = pparams->right[0];
		g_vecCameraRight[1] = pparams->right[1];
		g_vecCameraRight[2] = pparams->right[2];
		g_vecCameraUp[0] = pparams->up[0];
		g_vecCameraUp[1] = pparams->up[1];
		g_vecCameraUp[2] = pparams->up[2];
		g_bCameraBasisValid = true;
		return;
	}

	if (pparams->spectator != 0 || !SpecXRay_IsThirdPersonActive())
	{
		g_vecCameraPos[0] = pparams->vieworg[0];
		g_vecCameraPos[1] = pparams->vieworg[1];
		g_vecCameraPos[2] = pparams->vieworg[2];
		g_vecCameraFwd[0] = pparams->forward[0];
		g_vecCameraFwd[1] = pparams->forward[1];
		g_vecCameraFwd[2] = pparams->forward[2];
		g_vecCameraRight[0] = pparams->right[0];
		g_vecCameraRight[1] = pparams->right[1];
		g_vecCameraRight[2] = pparams->right[2];
		g_vecCameraUp[0] = pparams->up[0];
		g_vecCameraUp[1] = pparams->up[1];
		g_vecCameraUp[2] = pparams->up[2];
		g_bCameraBasisValid = true;
		g_bTPWasActive = false;
		g_bTPAimPointValid = false;
		return;
	}

	cl_entity_t *pLocal = SafeGetLocalPlayer();
	if (!pLocal)
		pLocal = gEngfuncs.GetLocalPlayer();

	if (pLocal && pLocal->index > 0)
	{
		pLocal->curstate.effects &= ~128; // ~EF_NODRAW
	}
	int localIdx = (pLocal && pLocal->index > 0) ? pLocal->index : (pparams->playernum + 1);

	// 1. Compute true 1st-person eye position using player origin and view offset.
	// CRITICAL: NEVER use pparams->vieworg here, because pparams->vieworg is the camera
	// output buffer overwritten with finalCamPos every frame. Reading pparams->vieworg
	// causes recursive displacement feedback that launches the camera into the void.
	float eyePos[3] = { 0 };
	if (pLocal && (pLocal->origin[0] != 0.0f || pLocal->origin[1] != 0.0f || pLocal->origin[2] != 0.0f) &&
	    !isnan(pLocal->origin[0]) && !isnan(pLocal->origin[1]) && !isnan(pLocal->origin[2]))
	{
		float viewH = (pLocal->curstate.usehull == 1) ? 12.0f : 17.0f;
		if (g_bHasClientData && g_ClientData.view_ofs[2] > 0.0f && g_ClientData.view_ofs[2] <= 32.0f)
			viewH = g_ClientData.view_ofs[2];
		else if (pparams && pparams->viewheight[2] > 0.0f && pparams->viewheight[2] <= 32.0f)
			viewH = pparams->viewheight[2];

		eyePos[0] = pLocal->origin[0];
		eyePos[1] = pLocal->origin[1];
		eyePos[2] = pLocal->origin[2] + viewH;
	}
	else if (pparams && (pparams->simorg[0] != 0.0f || pparams->simorg[1] != 0.0f || pparams->simorg[2] != 0.0f) &&
	         !isnan(pparams->simorg[0]) && !isnan(pparams->simorg[1]) && !isnan(pparams->simorg[2]))
	{
		eyePos[0] = pparams->simorg[0] + pparams->viewheight[0];
		eyePos[1] = pparams->simorg[1] + pparams->viewheight[1];
		eyePos[2] = pparams->simorg[2] + pparams->viewheight[2];
	}
	else if (g_bHasClientData && (g_ClientData.origin[0] != 0.0f || g_ClientData.origin[1] != 0.0f || g_ClientData.origin[2] != 0.0f) &&
	         !isnan(g_ClientData.origin[0]) && !isnan(g_ClientData.origin[1]) && !isnan(g_ClientData.origin[2]))
	{
		float viewH = (g_ClientData.view_ofs[2] > 0.0f && g_ClientData.view_ofs[2] <= 32.0f) ? g_ClientData.view_ofs[2] : 17.0f;
		eyePos[0] = g_ClientData.origin[0] + g_ClientData.view_ofs[0];
		eyePos[1] = g_ClientData.origin[1] + g_ClientData.view_ofs[1];
		eyePos[2] = g_ClientData.origin[2] + viewH;
	}
	else
	{
		eyePos[0] = 0.0f;
		eyePos[1] = 0.0f;
		eyePos[2] = 17.0f;
	}

	float gunPos[3] = { eyePos[0], eyePos[1], eyePos[2] };
	memcpy(g_vecTPEyePos, eyePos, sizeof(g_vecTPEyePos));
	memcpy(g_vecTPGunPos, gunPos, sizeof(g_vecTPGunPos));

	// 2. Read desired camera configuration
	float targetDist = spec_tp_dist ? spec_tp_dist->value : 85.0f;
	if (targetDist < 25.0f) targetDist = 25.0f;
	if (targetDist > 250.0f) targetDist = 250.0f;

	float rightMag = spec_tp_right ? fabsf(spec_tp_right->value) : 18.0f;
	if (rightMag > 75.0f) rightMag = 75.0f;

	int shoulderMode = spec_tp_shoulder ? (int)spec_tp_shoulder->value : 0;
	float targetRight = 0.0f;
	if (shoulderMode == 0)      targetRight =  rightMag; // Right shoulder
	else if (shoulderMode == 1) targetRight = -rightMag; // Left shoulder
	else                        targetRight =  0.0f;     // Center

	float targetUp = spec_tp_up ? spec_tp_up->value : 10.0f;
	if (targetUp < -35.0f) targetUp = -35.0f;
	if (targetUp > 65.0f)  targetUp = 65.0f;

	bool bSmooth = (!spec_tp_smooth || spec_tp_smooth->value > 0.0f);
	float smoothSpeed = (spec_tp_smooth_speed && spec_tp_smooth_speed->value > 1.0f) ? spec_tp_smooth_speed->value : 18.0f;
	float dt = pparams->frametime;
	if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;

	if (!g_bTPWasActive || !bSmooth)
	{
		g_flTPSmoothedRight = targetRight;
		g_flTPSmoothedUp    = targetUp;
		g_flTPSmoothedDist  = targetDist;
		g_bTPWasActive = true;
	}
	else
	{
		float alpha = 1.0f - expf(-smoothSpeed * dt);
		g_flTPSmoothedRight += (targetRight - g_flTPSmoothedRight) * alpha;
		g_flTPSmoothedUp    += (targetUp    - g_flTPSmoothedUp)    * alpha;
	}

	if (isnan(g_flTPSmoothedRight) || isinf(g_flTPSmoothedRight)) g_flTPSmoothedRight = targetRight;
	if (isnan(g_flTPSmoothedUp)    || isinf(g_flTPSmoothedUp))    g_flTPSmoothedUp    = targetUp;
	if (isnan(g_flTPSmoothedDist)  || isinf(g_flTPSmoothedDist))  g_flTPSmoothedDist  = targetDist;

	// 3. Calculate camera basis from true mouse viewangles
	float mouseAngles[3] = { 0 };
	gEngfuncs.GetViewAngles(mouseAngles);
	mouseAngles[2] = 0.0f;

	float camFwd[3], camRight[3], camUp[3];
	TP_AngleVectors(mouseAngles, camFwd, camRight, camUp);

	// 4. Compute shoulder pivot and resolve side-wall collision
	float shoulderPivot[3] = {
		eyePos[0] + camRight[0] * g_flTPSmoothedRight + camUp[0] * g_flTPSmoothedUp,
		eyePos[1] + camRight[1] * g_flTPSmoothedRight + camUp[1] * g_flTPSmoothedUp,
		eyePos[2] + camRight[2] * g_flTPSmoothedRight + camUp[2] * g_flTPSmoothedUp
	};

	bool bCollision = (!spec_tp_collision || spec_tp_collision->value > 0.0f);
	float allowedDist = targetDist;

	if (bCollision)
	{
		// Stage A: Prevent shoulder offset from clipping into a side wall or low ceiling
		float pivotDx = shoulderPivot[0] - eyePos[0];
		float pivotDy = shoulderPivot[1] - eyePos[1];
		float pivotDz = shoulderPivot[2] - eyePos[2];
		float pivotLen = sqrtf(pivotDx * pivotDx + pivotDy * pivotDy + pivotDz * pivotDz);
		if (pivotLen > 0.5f && !isnan(pivotLen))
		{
			float fracSide = TP_TraceWorldCameraSegment(eyePos, shoulderPivot, localIdx);
			if (fracSide < 1.0f)
			{
				const float sideMargin = 6.5f;
				float safeSideFrac = fracSide - (sideMargin / pivotLen);
				if (safeSideFrac < 0.0f) safeSideFrac = 0.0f;
				shoulderPivot[0] = eyePos[0] + pivotDx * safeSideFrac;
				shoulderPivot[1] = eyePos[1] + pivotDy * safeSideFrac;
				shoulderPivot[2] = eyePos[2] + pivotDz * safeSideFrac;
			}
		}

		// Stage B: Trace backward from shoulderPivot to ideal camera position
		// Plus 4 frustum-guard corner rays (+/- 5 units right/up) so OpenGL near plane never clips walls
		float idealCam[3] = {
			shoulderPivot[0] - camFwd[0] * targetDist,
			shoulderPivot[1] - camFwd[1] * targetDist,
			shoulderPivot[2] - camFwd[2] * targetDist
		};

		float minFrac = TP_TraceWorldCameraSegment(shoulderPivot, idealCam, localIdx);

		const float guardRadius = 5.0f;
		const float guardOffsets[4][2] = {
			{  guardRadius,  guardRadius },
			{ -guardRadius,  guardRadius },
			{  guardRadius, -guardRadius },
			{ -guardRadius, -guardRadius }
		};

		for (int g = 0; g < 4; g++)
		{
			float ox = camRight[0] * guardOffsets[g][0] + camUp[0] * guardOffsets[g][1];
			float oy = camRight[1] * guardOffsets[g][0] + camUp[1] * guardOffsets[g][1];
			float oz = camRight[2] * guardOffsets[g][0] + camUp[2] * guardOffsets[g][1];

			float gStart[3] = { shoulderPivot[0] + ox * 0.25f, shoulderPivot[1] + oy * 0.25f, shoulderPivot[2] + oz * 0.25f };
			float gEnd[3]   = { idealCam[0] + ox, idealCam[1] + oy, idealCam[2] + oz };
			float f = TP_TraceWorldCameraSegment(gStart, gEnd, localIdx);
			if (f < minFrac)
				minFrac = f;
		}

		if (minFrac < 1.0f)
		{
			const float wallCushion = 10.0f;
			allowedDist = minFrac * targetDist - wallCushion;
			if (allowedDist < 6.0f)
				allowedDist = 6.0f;
		}
	}

	if (isnan(allowedDist) || isinf(allowedDist) || allowedDist < 6.0f)
		allowedDist = 6.0f;
	if (allowedDist > targetDist)
		allowedDist = targetDist;

	if (bSmooth)
	{
		// Pull in fast when colliding with a wall so camera never clips; extend back out smoothly
		float distSpeed = (allowedDist < g_flTPSmoothedDist) ? (smoothSpeed * 3.2f) : smoothSpeed;
		float distAlpha = 1.0f - expf(-distSpeed * dt);
		g_flTPSmoothedDist += (allowedDist - g_flTPSmoothedDist) * distAlpha;
		if (g_flTPSmoothedDist > allowedDist + 2.0f && allowedDist < targetDist)
			g_flTPSmoothedDist = allowedDist;
	}
	else
	{
		g_flTPSmoothedDist = allowedDist;
	}

	if (isnan(g_flTPSmoothedDist) || isinf(g_flTPSmoothedDist) || g_flTPSmoothedDist < 6.0f)
		g_flTPSmoothedDist = allowedDist;

	// 5. Final 3rd-person camera position along the exact shoulder ray
	float finalCamPos[3] = {
		shoulderPivot[0] - camFwd[0] * g_flTPSmoothedDist,
		shoulderPivot[1] - camFwd[1] * g_flTPSmoothedDist,
		shoulderPivot[2] - camFwd[2] * g_flTPSmoothedDist
	};

	float camDx = finalCamPos[0] - eyePos[0];
	float camDy = finalCamPos[1] - eyePos[1];
	float camDz = finalCamPos[2] - eyePos[2];
	float distFromEye = sqrtf(camDx * camDx + camDy * camDy + camDz * camDz);

	// Fail-safe bounds clamp: ensure camera cannot drift into NaN/Inf or absurd distance
	if (isnan(finalCamPos[0]) || isnan(finalCamPos[1]) || isnan(finalCamPos[2]) ||
	    isinf(finalCamPos[0]) || isinf(finalCamPos[1]) || isinf(finalCamPos[2]) ||
	    distFromEye > (targetDist + 80.0f) || distFromEye < 1.0f)
	{
		finalCamPos[0] = eyePos[0] - camFwd[0] * targetDist;
		finalCamPos[1] = eyePos[1] - camFwd[1] * targetDist;
		finalCamPos[2] = eyePos[2] - camFwd[2] * targetDist;
		g_flTPSmoothedDist = targetDist;
		distFromEye = targetDist;
	}

	g_flTPActualCamDist = distFromEye;

	memcpy(g_vecTPCamPos, finalCamPos, sizeof(g_vecTPCamPos));
	pparams->vieworg[0] = finalCamPos[0];
	pparams->vieworg[1] = finalCamPos[1];
	pparams->vieworg[2] = finalCamPos[2];

	g_vecCameraPos[0] = finalCamPos[0];
	g_vecCameraPos[1] = finalCamPos[1];
	g_vecCameraPos[2] = finalCamPos[2];

	// Update camera basis vectors for pparams->viewangles
	TP_AngleVectors(pparams->viewangles, pparams->forward, pparams->right, pparams->up);

	g_vecCameraFwd[0] = pparams->forward[0];
	g_vecCameraFwd[1] = pparams->forward[1];
	g_vecCameraFwd[2] = pparams->forward[2];
	g_vecCameraRight[0] = pparams->right[0];
	g_vecCameraRight[1] = pparams->right[1];
	g_vecCameraRight[2] = pparams->right[2];
	g_vecCameraUp[0] = pparams->up[0];
	g_vecCameraUp[1] = pparams->up[1];
	g_vecCameraUp[2] = pparams->up[2];
	g_bCameraBasisValid = true;

	// 6. Update 3D crosshair aim point & converged angles for rendering and laser sight
	float gunShoulderPivot[3] = {
		gunPos[0] + (shoulderPivot[0] - eyePos[0]),
		gunPos[1] + (shoulderPivot[1] - eyePos[1]),
		gunPos[2] + (shoulderPivot[2] - eyePos[2])
	};
	memcpy(g_vecTPRawViewAngles, mouseAngles, sizeof(g_vecTPRawViewAngles));
	TP_ComputeConvergedAngles(
		mouseAngles,
		gunPos,
		gunShoulderPivot,
		localIdx,
		g_vecTPAimPoint,
		g_vecTPConvergedAngles);
	g_bTPAimPointValid = true;
}

void SpecXRay_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	(void)frametime;
	if (!active || !cmd || !SpecXRay_IsThirdPersonActive())
		return;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (!pLocal || pLocal->index <= 0)
		return;

	// Force draw local player in third-person view
	pLocal->curstate.effects &= ~128; // ~EF_NODRAW

	// Save the player's pure 1:1 mouse viewangles before any parallax convergence
	float rawAngles[3] = {
		cmd->viewangles[0],
		cmd->viewangles[1],
		cmd->viewangles[2]
	};
	memcpy(g_vecTPRawViewAngles, rawAngles, sizeof(g_vecTPRawViewAngles));

	if (!spec_tp_aim_converge || spec_tp_aim_converge->value <= 0.0f)
		return;

	// When climbing a ladder (MOVETYPE_FLY == 5) and not pressing attack, keep raw angles
	// so ladder climbing direction (up/down) behaves identically to 1st person
	if (pLocal->curstate.movetype == 5 && !(cmd->buttons & 1))
		return;

	// Determine exact server gun position (origin + view_ofs)
	float gunPos[3];
	if (g_bHasClientData && (g_ClientData.origin[0] != 0.0f || g_ClientData.origin[1] != 0.0f || g_ClientData.origin[2] != 0.0f))
	{
		gunPos[0] = g_ClientData.origin[0] + g_ClientData.view_ofs[0];
		gunPos[1] = g_ClientData.origin[1] + g_ClientData.view_ofs[1];
		gunPos[2] = g_ClientData.origin[2] + g_ClientData.view_ofs[2];
	}
	else if (g_vecTPGunPos[0] != 0.0f || g_vecTPGunPos[1] != 0.0f || g_vecTPGunPos[2] != 0.0f)
	{
		gunPos[0] = g_vecTPGunPos[0];
		gunPos[1] = g_vecTPGunPos[1];
		gunPos[2] = g_vecTPGunPos[2];
	}
	else
	{
		gunPos[0] = pLocal->origin[0];
		gunPos[1] = pLocal->origin[1];
		gunPos[2] = pLocal->origin[2] + (pLocal->curstate.usehull == 1 ? 12.0f : 17.0f);
	}

	float camFwd[3], camRight[3], camUp[3];
	TP_AngleVectors(rawAngles, camFwd, camRight, camUp);

	float shoulderPivot[3] = {
		gunPos[0] + camRight[0] * g_flTPSmoothedRight + camUp[0] * g_flTPSmoothedUp,
		gunPos[1] + camRight[1] * g_flTPSmoothedRight + camUp[1] * g_flTPSmoothedUp,
		gunPos[2] + camRight[2] * g_flTPSmoothedRight + camUp[2] * g_flTPSmoothedUp
	};

	if (!spec_tp_collision || spec_tp_collision->value > 0.0f)
	{
		float pivotDx = shoulderPivot[0] - gunPos[0];
		float pivotDy = shoulderPivot[1] - gunPos[1];
		float pivotDz = shoulderPivot[2] - gunPos[2];
		float pivotLen = sqrtf(pivotDx * pivotDx + pivotDy * pivotDy + pivotDz * pivotDz);
		if (pivotLen > 0.5f && !isnan(pivotLen))
		{
			float fracSide = TP_TraceWorldCameraSegment(gunPos, shoulderPivot, pLocal->index);
			if (fracSide < 1.0f)
			{
				const float sideMargin = 6.5f;
				float safeSideFrac = fracSide - (sideMargin / pivotLen);
				if (safeSideFrac < 0.0f) safeSideFrac = 0.0f;
				shoulderPivot[0] = gunPos[0] + pivotDx * safeSideFrac;
				shoulderPivot[1] = gunPos[1] + pivotDy * safeSideFrac;
				shoulderPivot[2] = gunPos[2] + pivotDz * safeSideFrac;
			}
		}
	}

	float convergedAngles[3] = { rawAngles[0], rawAngles[1], 0.0f };
	float aimPoint[3] = { 0.0f, 0.0f, 0.0f };
	TP_ComputeConvergedAngles(rawAngles, gunPos, shoulderPivot, pLocal->index, aimPoint, convergedAngles);

	if (!isnan(aimPoint[0]) && !isnan(aimPoint[1]) && !isnan(aimPoint[2]))
	{
		memcpy(g_vecTPAimPoint, aimPoint, sizeof(g_vecTPAimPoint));
		g_bTPAimPointValid = true;
	}
	if (!isnan(convergedAngles[0]) && !isnan(convergedAngles[1]))
	{
		memcpy(g_vecTPConvergedAngles, convergedAngles, sizeof(g_vecTPConvergedAngles));
	}

	// Only apply viewangles convergence and MoveFix when firing (+attack) OR when spec_tp_aim_converge >= 2
	// In GoldSrc, modifying cmd->viewangles while idle causes mouse look integration feedback
	// because the engine uses the last usercmd viewangles to add mouse deltas on next frame
	bool bShouldConvergeCmd = ((cmd->buttons & 1) != 0) || (spec_tp_aim_converge && spec_tp_aim_converge->value >= 2.0f);
	if (bShouldConvergeCmd && !isnan(convergedAngles[0]) && !isnan(convergedAngles[1]))
	{
		float deltaYawDeg = TP_NormalizeAngle(convergedAngles[1] - rawAngles[1]);
		if (fabsf(deltaYawDeg) > 0.001f && (cmd->forwardmove != 0.0f || cmd->sidemove != 0.0f))
		{
			float deltaRad = deltaYawDeg * (3.1415926535f / 180.0f);
			float cosD = cosf(deltaRad);
			float sinD = sinf(deltaRad);
			float origFwd  = cmd->forwardmove;
			float origSide = cmd->sidemove;
			cmd->forwardmove = cosD * origFwd - sinD * origSide;
			cmd->sidemove    = sinD * origFwd + cosD * origSide;
		}

		cmd->viewangles[0] = convergedAngles[0];
		cmd->viewangles[1] = convergedAngles[1];
	}
}

// Ultra-conservative visibility test specifically for 3D mesh culling:
// Tests a generous +-28u expanded envelope + gun tip so peeking limbs/weapons are NEVER hidden.
// Includes visibility hysteresis (0.25s) and UnhobbleX-style temporal cache reuse for distant occluded targets.
static bool SpecXRay_IsPlayerSafelyOccluded(int playerIndex, struct cl_entity_s *pEnt, const float viewPos[3], const float origin[3], float distSq)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS || !pEnt)
		return false;

	// Never cull close-range players (~5.5m / 220 units) to guarantee zero peek artifacts in CQB
	if (distSq < (220.0f * 220.0f))
		return false;

	float curTime = (float)gEngfuncs.GetClientTime();
	PlayerOcclusionCache &oc = g_PlayerOcclusionCache[playerIndex];

	// Visibility hysteresis: keep full 3D rendering for 0.25s after a player was last visible
	if (oc.lastSolid == pEnt->curstate.solid && oc.lastVisibleTime > 0.0f && curTime >= oc.lastVisibleTime && (curTime - oc.lastVisibleTime) < 0.25f)
		return false;

	// Same-frame cache hit
	if (oc.frame == g_SkeletonFrameCount && oc.lastSolid == pEnt->curstate.solid)
		return oc.occluded;

	// Temporal query reuse for distant, already-occluded players when neither camera nor player moved significantly
	if (oc.occluded && oc.lastSolid == pEnt->curstate.solid && distSq > (400.0f * 400.0f) &&
	    oc.lastTraceFrame > 0 && (g_SkeletonFrameCount - oc.lastTraceFrame) >= 0 && (g_SkeletonFrameCount - oc.lastTraceFrame) < 3)
	{
		float cdx = viewPos[0] - oc.lastCamPos[0];
		float cdy = viewPos[1] - oc.lastCamPos[1];
		float cdz = viewPos[2] - oc.lastCamPos[2];
		float edx = origin[0]  - oc.lastEntPos[0];
		float edy = origin[1]  - oc.lastEntPos[1];
		float edz = origin[2]  - oc.lastEntPos[2];
		if ((cdx * cdx + cdy * cdy + cdz * cdz) < (12.0f * 12.0f) &&
		    (edx * edx + edy * edy + edz * edz) < (12.0f * 12.0f))
		{
			oc.frame = g_SkeletonFrameCount;
			return true;
		}
	}

	if (!gEngfuncs.pEventAPI || !gEngfuncs.pEventAPI->EV_PlayerTrace)
		return false;

	bool bPerf = SpecXRay_IsPerfOverlayActive();
	LARGE_INTEGER t0 = { 0 }, freq = { 0 };
	if (bPerf)
	{
		QueryPerformanceFrequency(&freq);
		QueryPerformanceCounter(&t0);
	}

	bool isCorpse = (pEnt->curstate.solid == 0);
	bool isDucking = (pEnt->curstate.usehull == 1);

	float toPlayerX = origin[0] - viewPos[0];
	float toPlayerY = origin[1] - viewPos[1];
	float len2D = sqrtf(toPlayerX * toPlayerX + toPlayerY * toPlayerY);
	float sideSpread = isCorpse ? 36.0f : 28.0f;
	float sideX = 0.0f, sideY = 0.0f;
	if (len2D > 1.0f)
	{
		sideX = (-toPlayerY / len2D) * sideSpread;
		sideY = ( toPlayerX / len2D) * sideSpread;
	}

	float yaw = pEnt->angles[1];
	if (yaw == 0.0f && pEnt->curstate.angles[1] != 0.0f)
		yaw = pEnt->curstate.angles[1];
	float yawRad = yaw * (3.1415926535f / 180.0f);
	float entFwdX = cosf(yawRad) * sideSpread;
	float entFwdY = sinf(yawRad) * sideSpread;

	float zHead = origin[2] + (isCorpse ? 12.0f : (isDucking ? 24.0f : 40.0f));
	float zTop  = origin[2] + (isCorpse ?  4.0f : (isDucking ? 18.0f : 28.0f));
	float zMid  = origin[2] + (isCorpse ? -10.0f : (isDucking ?  4.0f : 12.0f));
	float zBot  = origin[2] + (isCorpse ? -30.0f : (isDucking ? -16.0f : -34.0f));

	float testPoints[9][3] = {
		{ origin[0],                 origin[1],                 zMid  }, // 0: Chest (fastest early-out for visible players)
		{ origin[0],                 origin[1],                 zHead }, // 1: Head / Top
		{ origin[0] - sideX,         origin[1] - sideY,         zTop  }, // 2: Left upper shoulder/gun
		{ origin[0] + sideX,         origin[1] + sideY,         zTop  }, // 3: Right upper shoulder/gun
		{ origin[0] - sideX,         origin[1] - sideY,         zMid  }, // 4: Left mid body
		{ origin[0] + sideX,         origin[1] + sideY,         zMid  }, // 5: Right mid body
		{ origin[0] - sideX * 0.85f, origin[1] - sideY * 0.85f, zBot  }, // 6: Left foot
		{ origin[0] + sideX * 0.85f, origin[1] + sideY * 0.85f, zBot  }, // 7: Right foot
		{ origin[0] + entFwdX,       origin[1] + entFwdY,       zMid  }, // 8: Forward weapon barrel tip
	};

	bool visible = false;
	int tracesRun = 0;
	int startSolidHits = 0;

	cl_entity_t *pLocalSkip = SafeGetLocalPlayer();
	int localSkipIdx = (pLocalSkip && pLocalSkip->index >= 1 && pLocalSkip->index <= 32) ? (pLocalSkip->index - 1) : -1;

	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetSolidPlayers(localSkipIdx);
	gEngfuncs.pEventAPI->EV_SetTraceHull(2); // Point hull

	for (int pt = 0; pt < 9; pt++)
	{
		pmtrace_t tr;
		memset(&tr, 0, sizeof(tr));
		// PM_WORLD_ONLY: trace strictly against static BSP world walls (physents[0]).
		// Never hits local player's own bbox, other players, glass, grates, fences, or doors!
		gEngfuncs.pEventAPI->EV_PlayerTrace((float *)viewPos, (float *)testPoints[pt], PM_WORLD_ONLY, -1, &tr);
		tracesRun++;

		if (tr.startsolid || tr.allsolid)
		{
			startSolidHits++;
			visible = true;
			break;
		}
		if (tr.fraction >= 0.97f)
		{
			visible = true;
			break;
		}
	}

	gEngfuncs.pEventAPI->EV_PopPMStates();

	oc.frame = g_SkeletonFrameCount;
	oc.lastTraceFrame = g_SkeletonFrameCount;
	oc.lastSolid = pEnt->curstate.solid;
	oc.occluded = !visible;
	oc.lastCamPos[0] = viewPos[0]; oc.lastCamPos[1] = viewPos[1]; oc.lastCamPos[2] = viewPos[2];
	oc.lastEntPos[0] = origin[0];  oc.lastEntPos[1] = origin[1];  oc.lastEntPos[2] = origin[2];
	if (visible)
	{
		oc.lastVisibleTime = curTime;
	}

	if (bPerf && freq.QuadPart > 0)
	{
		LARGE_INTEGER t1;
		QueryPerformanceCounter(&t1);
		g_Perf.curOcclMs += (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
		g_Perf.curTraces += tracesRun;
		g_Perf.curStartSolid += startSolidHits;
	}

	return !visible;
}

int SpecXRay_EvaluatePlayerRenderMode(int playerIndex, struct entity_state_s *pplayer, struct cl_entity_s *pEnt)
{
	(void)pplayer;

	if (SpecXRay_IsEndScreenActive())
		return SPEC_RENDER_FULL_VISIBLE;

	if (!spec_xray_cull_hidden || spec_xray_cull_hidden->value <= 0.0f)
		return SPEC_RENDER_FULL_VISIBLE;

	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return SPEC_RENDER_FULL_VISIBLE;

	if (!pEnt)
		pEnt = gEngfuncs.GetEntityByIndex(playerIndex);
	if (!SpecXRay_IsValidUserPtr(pEnt))
		return SPEC_RENDER_FULL_VISIBLE;

	// Never cull local player (third-person camera / viewmodel sync)
	cl_entity_t *pLocal = SafeGetLocalPlayer();
	if (pLocal && playerIndex == pLocal->index)
		return SPEC_RENDER_FULL_VISIBLE;

	// Dead corpses (solid == 0): X-Ray never renders them, so skip when safely occluded behind walls/camera
	bool bIsCorpse = (pEnt->curstate.solid == 0);

	// Never cull alive players when 3D Model Glow / Chams needs to draw through walls
	if (!bIsCorpse && SpecXRay_ShouldGlowPlayerModel(playerIndex, pEnt))
		return SPEC_RENDER_FULL_VISIBLE;

	float origin[3] = { pEnt->origin[0], pEnt->origin[1], pEnt->origin[2] };
	if (origin[0] == 0.0f && origin[1] == 0.0f && origin[2] == 0.0f)
	{
		origin[0] = pEnt->curstate.origin[0];
		origin[1] = pEnt->curstate.origin[1];
		origin[2] = pEnt->curstate.origin[2];
	}
	if (origin[0] == 0.0f && origin[1] == 0.0f && origin[2] == 0.0f)
		return SPEC_RENDER_FULL_VISIBLE;

	float viewPos[3] = { 0 };
	float camFwd[3] = { 0 };
	SpecXRay_GetCameraOrigin(viewPos);
	SpecXRay_GetCameraForward(camFwd);

	float dx = origin[0] - viewPos[0];
	float dy = origin[1] - viewPos[1];
	float dz = origin[2] - viewPos[2];
	float distSq = dx * dx + dy * dy + dz * dz;

	// Fast behind-camera cull (2 full player widths behind camera eye -> 100% off-screen)
	float distCam = 0.0f;
	float fwdLenSq = camFwd[0] * camFwd[0] + camFwd[1] * camFwd[1] + camFwd[2] * camFwd[2];
	if (fwdLenSq > 0.5f)
	{
		distCam = dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2];
		if (distCam < -64.0f)
		{
			return SPEC_RENDER_SKIP_ALL;
		}
	}

	// Conservative world-occlusion check (expanded box + weapon tip + CQB guard + 0.25s hysteresis)
	if (!SpecXRay_IsPlayerSafelyOccluded(playerIndex, pEnt, viewPos, origin, distSq))
	{
		return SPEC_RENDER_FULL_VISIBLE;
	}

	// Entity is GUARANTEED solidly behind a wall.
	// Dead corpses behind walls don't need X-Ray bones or 3D drawing -> skip completely!
	if (bIsCorpse)
	{
		return SPEC_RENDER_SKIP_ALL;
	}

	// If local player is dead or X-Ray is OFF (and player is neither Kill-Pulse enemy nor Bounty target), skip StudioDrawPlayer completely.
	bool bLocalDead = SpecXRay_IsLocalPlayerDead();
	bool bNormalXRay = !bLocalDead && (spec_xray && spec_xray->value > 0.0f);
	bool bSpecialTarget = !bLocalDead && (SpecXRay_IsBountyTarget(playerIndex) || (SpecXRay_IsKillPulseActive() && SpecXRay_IsPlayerEnemy(playerIndex)));
	if (!bNormalXRay && !bSpecialTarget)
	{
		return SPEC_RENDER_SKIP_ALL;
	}

	// Skip bone setup completely for occluded bots when humans-only WH filter is active
	if (!bSpecialTarget && spec_xray_humans_only && spec_xray_humans_only->value > 0.0f && SpecXRay_IsPlayerBot(playerIndex))
	{
		return SPEC_RENDER_SKIP_ALL;
	}

	// Beyond X-Ray fade distance -> X-Ray won't draw them anyway (never cull Kill-Pulse/Bounty targets)
	float maxFadeDist = (spec_xray_fade_dist && spec_xray_fade_dist->value > 10.0f) ? spec_xray_fade_dist->value : 0.0f;
	if (!bSpecialTarget && maxFadeDist > 10.0f)
	{
		float maxUnits = maxFadeDist / 0.0254f;
		if (distSq >= (maxUnits * maxUnits))
		{
			return SPEC_RENDER_SKIP_ALL;
		}
	}

	// Fast same-frame frustum cone cull for occluded players outside the screen edges:
	// Uses generous margins (covers up to ~118 deg HFOV + 64u body radius) so onscreen X-Ray targets are never clipped.
	if (g_bCameraBasisValid && fwdLenSq > 0.5f)
	{
		float absRight = fabsf(dx * g_vecCameraRight[0] + dy * g_vecCameraRight[1] + dz * g_vecCameraRight[2]);
		float absUp    = fabsf(dx * g_vecCameraUp[0]    + dy * g_vecCameraUp[1]    + dz * g_vecCameraUp[2]);
		if (distCam <= 0.0f)
		{
			if (absRight > 96.0f || absUp > 96.0f)
				return SPEC_RENDER_SKIP_ALL;
		}
		else if (absRight > (distCam * 1.65f + 64.0f) || absUp > (distCam * 1.25f + 64.0f))
		{
			return SPEC_RENDER_SKIP_ALL;
		}
	}

	// Only need native bones when skeleton or anatomical head highlight is enabled
	bool bNeedBones = (spec_xray_skeleton && spec_xray_skeleton->value > 0.0f) ||
	                  (spec_xray_head && spec_xray_head->value > 0.0f);
	if (!bNeedBones)
	{
		return SPEC_RENDER_SKIP_ALL;
	}

	// Run native StudioSetupBones + Hook_StudioSaveBones (100% authentic skeleton/head on all models),
	// and skip ALL lighting, remap colors, weapon merge, shadows, and 3D mesh draws!
	return SPEC_RENDER_BONES_ONLY;
}

static int InferTeamFromModel(const char *model)
{
	if (!model || !model[0]) return 0;
	char lower[128];
	strncpy(lower, model, sizeof(lower) - 1);
	lower[sizeof(lower) - 1] = '\0';
	for (char *p = lower; *p; p++)
	{
		if (*p >= 'A' && *p <= 'Z')
			*p = *p + ('a' - 'A');
	}

	if (strstr(lower, "terror") || strstr(lower, "leet") || strstr(lower, "arctic") ||
	    strstr(lower, "guerilla") || strstr(lower, "militia") || strstr(lower, "1337") ||
	    strstr(lower, "_t") || strstr(lower, "t_") || strstr(lower, "red"))
		return 1; // T

	if (strstr(lower, "urban") || strstr(lower, "gsg9") || strstr(lower, "sas") ||
	    strstr(lower, "gign") || strstr(lower, "spetsnaz") || strstr(lower, "vip") ||
	    strstr(lower, "_ct") || strstr(lower, "ct_") || strstr(lower, "blue"))
		return 2; // CT

	return 0;
}

bool SpecXRay_IsEscaBoxTarget(int playerIndex)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;
	if (!SpecXRay_IsEscaBoxActive())
		return false;
	if (!SpecXRay_IsPlayerEnemy(playerIndex))
		return false;

	if (g_iEscaBoxTeam == 1 || g_iEscaBoxTeam == 2)
	{
		int targetTeam = g_Players[playerIndex].team;
		if (targetTeam == 0)
		{
			hud_player_info_t info;
			memset(&info, 0, sizeof(info));
			gEngfuncs.pfnGetPlayerInfo(playerIndex, &info);
			if (info.model && info.model[0])
				targetTeam = InferTeamFromModel(info.model);
			if (targetTeam == 0)
			{
				cl_entity_t *pEnt = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(playerIndex) : NULL;
				if (pEnt && pEnt->model && pEnt->model->name)
					targetTeam = InferTeamFromModel(pEnt->model->name);
			}
			if (targetTeam != 0)
				g_Players[playerIndex].team = targetTeam;
		}
		if (targetTeam != 0 && targetTeam != g_iEscaBoxTeam)
			return false;
	}

	return true;
}

bool SpecXRay_IsPlayerEnemy(int playerIndex)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (!pLocal)
		return false;

	bool bSpec = SpecXRay_IsSpectator();

	int sourceIdx = pLocal->index;
	bool bWatchingPlayer = false;

	if (g_bHasClientData && (g_ClientData.iuser1 == OBS_IN_EYE || g_ClientData.iuser1 == OBS_CHASE_LOCKED) &&
	    g_ClientData.iuser2 > 0 && g_ClientData.iuser2 < MAX_PLAYERS)
	{
		sourceIdx = g_ClientData.iuser2;
		bWatchingPlayer = true;
	}

	// Never highlight the spectated person or the local player entity as an enemy
	if (playerIndex == sourceIdx || playerIndex == pLocal->index)
		return false;

	// VIP Bounty target is ALWAYS treated as an enemy (even if same CS team)
	if (SpecXRay_IsBountyTarget(playerIndex))
		return true;

	// Server-authoritative FFA flag sent inside DMKP:<dur>:<ffa> (works on dedicated servers where csdm_ffa/mp_freeforall are server-only)
	if (SpecXRay_IsKillPulseActive() && g_bKillPulseFFA)
		return true;

	int sourceTeam = (sourceIdx >= 1 && sourceIdx < MAX_PLAYERS) ? g_Players[sourceIdx].team : 0;
	int targetTeam = (playerIndex >= 1 && playerIndex < MAX_PLAYERS) ? g_Players[playerIndex].team : 0;

	// Resolve target player team if not known yet
	if (targetTeam == 0)
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(playerIndex, &info);
		if (info.model && info.model[0])
		{
			targetTeam = InferTeamFromModel(info.model);
		}
		if (targetTeam == 0)
		{
			cl_entity_t *pEnt = gEngfuncs.GetEntityByIndex(playerIndex);
			if (pEnt && pEnt->model && pEnt->model->name)
				targetTeam = InferTeamFromModel(pEnt->model->name);
		}
		if (targetTeam != 0)
			g_Players[playerIndex].team = targetTeam;
	}

	if (targetTeam == 3)
		return false;

	// In CSDM FFA / mp_freeforall, any non-local active player is an enemy
	cvar_t *cvFfa = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("csdm_ffa") : NULL;
	cvar_t *cvMpFfa = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mp_freeforall") : NULL;
	if ((cvFfa && cvFfa->value > 0.0f) || (cvMpFfa && cvMpFfa->value > 0.0f))
	{
		return true;
	}

	// If playing as a team member or watching a specific player
	if (!bSpec || bWatchingPlayer)
	{
		if (sourceTeam == 0)
		{
			hud_player_info_t sinfo;
			memset(&sinfo, 0, sizeof(sinfo));
			gEngfuncs.pfnGetPlayerInfo(sourceIdx, &sinfo);
			if (sinfo.model && sinfo.model[0])
			{
				sourceTeam = InferTeamFromModel(sinfo.model);
			}
			if (sourceTeam == 0)
			{
				cl_entity_t *pSrc = gEngfuncs.GetEntityByIndex(sourceIdx);
				if (pSrc && pSrc->model && pSrc->model->name)
					sourceTeam = InferTeamFromModel(pSrc->model->name);
			}
			if (sourceTeam != 0)
				g_Players[sourceIdx].team = sourceTeam;
		}

		if (sourceTeam == 1) // Source is Terrorist
			return (targetTeam == 2 || targetTeam == 0); // CT is enemy
		if (sourceTeam == 2) // Source is CT
			return (targetTeam == 1 || targetTeam == 0); // T is enemy
	}

	// In spectator roaming / broadcast mode or when team is unassigned: show all participating players
	return (targetTeam == 1 || targetTeam == 2 || (targetTeam == 0 && playerIndex != pLocal->index));
}

bool SpecXRay_IsPlayerVisible(int playerIndex, struct cl_entity_s *pEnt, float *pViewPos)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	if (g_PlayerOcclusionCache[playerIndex].frame == g_SkeletonFrameCount)
	{
		return !g_PlayerOcclusionCache[playerIndex].occluded;
	}

	if (!pEnt)
	{
		pEnt = gEngfuncs.GetEntityByIndex(playerIndex);
	}
	if (!pEnt)
		return false;

	float viewPos[3] = { 0 };
	if (pViewPos && (pViewPos[0] != 0.0f || pViewPos[1] != 0.0f || pViewPos[2] != 0.0f))
	{
		viewPos[0] = pViewPos[0];
		viewPos[1] = pViewPos[1];
		viewPos[2] = pViewPos[2];
	}
	else
	{
		SpecXRay_GetCameraOrigin(viewPos);
	}

	bool isDucking = (pEnt->curstate.usehull == 1);
	float origin[3];
	origin[0] = pEnt->origin[0];
	origin[1] = pEnt->origin[1];
	origin[2] = pEnt->origin[2];
	if (origin[0] == 0.0f && origin[1] == 0.0f && origin[2] == 0.0f)
	{
		origin[0] = pEnt->curstate.origin[0];
		origin[1] = pEnt->curstate.origin[1];
		origin[2] = pEnt->curstate.origin[2];
	}

	// 5 target sample points on the player model:
	// 1. Head / Eyes
	// 2. Chest / Upper Torso
	// 3. Pelvis / Center
	// 4. Left Shoulder / Body Side
	// 5. Right Shoulder / Body Side
	float testPoints[5][3];

	// 1. Head
	if (g_PlayerBones[playerIndex].valid && g_PlayerBones[playerIndex].head.valid)
	{
		testPoints[0][0] = g_PlayerBones[playerIndex].head.worldCenter[0];
		testPoints[0][1] = g_PlayerBones[playerIndex].head.worldCenter[1];
		testPoints[0][2] = g_PlayerBones[playerIndex].head.worldCenter[2];
	}
	else
	{
		testPoints[0][0] = origin[0];
		testPoints[0][1] = origin[1];
		testPoints[0][2] = origin[2] + (isDucking ? 18.0f : 26.0f);
	}

	// 2. Chest
	testPoints[1][0] = origin[0];
	testPoints[1][1] = origin[1];
	testPoints[1][2] = origin[2] + (isDucking ? 6.0f : 12.0f);

	// 3. Pelvis / base
	testPoints[2][0] = origin[0];
	testPoints[2][1] = origin[1];
	testPoints[2][2] = origin[2] + (isDucking ? -8.0f : -16.0f);

	// Calculate perpendicular side offsets for shoulder peeking
	float toPlayer[3] = { origin[0] - viewPos[0], origin[1] - viewPos[1], 0.0f };
	float len2D = sqrtf(toPlayer[0] * toPlayer[0] + toPlayer[1] * toPlayer[1]);
	float sideX = 0.0f, sideY = 0.0f;
	if (len2D > 1.0f)
	{
		sideX = (-toPlayer[1] / len2D) * 11.0f;
		sideY = ( toPlayer[0] / len2D) * 11.0f;
	}

	// 4. Left side
	testPoints[3][0] = testPoints[1][0] - sideX;
	testPoints[3][1] = testPoints[1][1] - sideY;
	testPoints[3][2] = testPoints[1][2];

	// 5. Right side
	testPoints[4][0] = testPoints[1][0] + sideX;
	testPoints[4][1] = testPoints[1][1] + sideY;
	testPoints[4][2] = testPoints[1][2];

	bool visible = false;

	if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlayerTrace)
	{
		cl_entity_t *pLocalVis = SafeGetLocalPlayer();
		int localSkipVis = (pLocalVis && pLocalVis->index >= 1 && pLocalVis->index <= 32) ? (pLocalVis->index - 1) : -1;

		gEngfuncs.pEventAPI->EV_PushPMStates();
		gEngfuncs.pEventAPI->EV_SetSolidPlayers(localSkipVis);
		gEngfuncs.pEventAPI->EV_SetTraceHull(2); // Point hull

		for (int pt = 0; pt < 5; pt++)
		{
			pmtrace_t tr;
			memset(&tr, 0, sizeof(tr));
			gEngfuncs.pEventAPI->EV_PlayerTrace((float*)viewPos, (float*)testPoints[pt], PM_WORLD_ONLY, -1, &tr);

			if (!tr.allsolid && !tr.startsolid && tr.fraction >= 0.98f)
			{
				visible = true;
				break;
			}
		}

		gEngfuncs.pEventAPI->EV_PopPMStates();
	}

	g_PlayerOcclusionCache[playerIndex].frame = g_SkeletonFrameCount;
	g_PlayerOcclusionCache[playerIndex].occluded = !visible;

	return visible;
}

void SpecXRay_GetPlayerGlowColor(int playerIndex, int &r, int &g, int &b)
{
	if (SpecXRay_IsBountyTarget(playerIndex))
	{
		r = 255; g = 215; b = 0;
		return;
	}

	cvar_t* cvTeam = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_xray_glow_team_col") : spec_xray_glow_team_col;
	cvar_t* cvTeamAlias = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_xray_glow_team") : spec_xray_glow_team;

	bool bTeamCol = true;
	auto CheckCVarFalse = [](cvar_t* cv) -> bool {
		if (!cv) return false;
		if (cv->value <= 0.0f) return true;
		if (cv->string && (cv->string[0] == '0' || stricmp(cv->string, "false") == 0 || stricmp(cv->string, "off") == 0)) return true;
		return false;
	};

	if (CheckCVarFalse(cvTeam) || CheckCVarFalse(cvTeamAlias))
	{
		bTeamCol = false;
	}
	else
	{
		bool cv1True = (cvTeam && cvTeam->value > 0.0f);
		bool cv2True = (cvTeamAlias && cvTeamAlias->value > 0.0f);
		bTeamCol = (cv1True || cv2True);
	}

	if (!bTeamCol)
	{
		r = 255; g = 3; b = 200; // Custom color fallback matching user's selected pink
		cvar_t* cvColor = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_xray_glow_color") : spec_xray_glow_color;
		if (cvColor && cvColor->string && cvColor->string[0])
		{
			ParseColor(cvColor->string, r, g, b, 255, 3, 200);
		}
		return;
	}

	int targetTeam = (playerIndex >= 1 && playerIndex < MAX_PLAYERS) ? g_Players[playerIndex].team : 0;
	if (targetTeam == 0)
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(playerIndex, &info);
		if (info.model && info.model[0])
			targetTeam = InferTeamFromModel(info.model);
		if (targetTeam == 0)
		{
			cl_entity_t *pEnt = gEngfuncs.GetEntityByIndex(playerIndex);
			if (pEnt && pEnt->model && pEnt->model->name)
				targetTeam = InferTeamFromModel(pEnt->model->name);
		}
		if (targetTeam != 0 && playerIndex >= 1 && playerIndex < MAX_PLAYERS)
			g_Players[playerIndex].team = targetTeam;
	}

	if (targetTeam == 1) // T
	{
		r = 235; g = 125; b = 35;
		cvar_t* cvT = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_xray_t_color") : spec_xray_t_color;
		if (cvT && cvT->string && cvT->string[0])
			ParseColor(cvT->string, r, g, b, 235, 125, 35);
		return;
	}
	else if (targetTeam == 2) // CT
	{
		r = 45; g = 155; b = 245;
		cvar_t* cvCT = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_xray_ct_color") : spec_xray_ct_color;
		if (cvCT && cvCT->string && cvCT->string[0])
			ParseColor(cvCT->string, r, g, b, 45, 155, 245);
		return;
	}
	else
	{
		r = 255; g = 255; b = 255;
	}
}

bool SpecXRay_IsPlayerAliveAndFresh(int playerIndex, struct cl_entity_s *pEnt, bool bRequireCurrentSnapshot)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	if (!pEnt)
		pEnt = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(playerIndex) : NULL;
	if (!SpecXRay_IsValidUserPtr(pEnt))
		return false;

	if (g_Players[playerIndex].team == 3)
		return false;

	if (pEnt->curstate.solid == 0 || (pEnt->model == NULL && pEnt->curstate.modelindex == 0) || (pEnt->curstate.effects & 128))
		return false;

	int curSnapMsg = SpecXRay_GetCurrentSnapshotMsg();
	int entMsg = pEnt->curstate.messagenum;

	// Authoritative ScoreAttrib check: never render dead/silent-killed players from frozen client entity state
	if (g_Players[playerIndex].hasScoreAttrib)
	{
		if (!g_Players[playerIndex].alive)
			return false;
		if (g_Players[playerIndex].deadAtMessageNum > 0)
		{
			if (entMsg <= 0 || entMsg <= g_Players[playerIndex].deadAtMessageNum)
				return false;
			g_Players[playerIndex].deadAtMessageNum = 0;
		}
	}
	else if (curSnapMsg > 0)
	{
		// Before first ScoreAttrib arrives for this slot, only accept live current-snapshot entities
		if (entMsg <= 0 || entMsg > curSnapMsg || (curSnapMsg - entMsg) > 10)
			return false;
	}

	// Never render stale PVS-culled player entities (causes static / leg-walking-in-place phantoms
	// on dedicated servers where caster_pvs_unblock == 1 while alive or unblocker is inactive).
	if (curSnapMsg > 0)
	{
		int maxSnapGap = bRequireCurrentSnapshot ? 15 : 12;
		if (entMsg <= 0 || entMsg > curSnapMsg || (curSnapMsg - entMsg) > maxSnapGap)
			return false;
	}

	return true;
}

bool SpecXRay_ShouldGlowPlayer(int playerIndex, struct cl_entity_s *pEnt)
{
	if (SpecXRay_IsEndScreenActive())
		return false;

	if (SpecXRay_IsLocalPlayerDead())
		return false;

	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	if (!pEnt)
	{
		pEnt = gEngfuncs.GetEntityByIndex(playerIndex);
	}

	bool bBounty = SpecXRay_IsBountyTarget(playerIndex);
	bool bPulse = SpecXRay_IsKillPulseActive();
	bool bNormalGlow = (spec_xray && spec_xray->value > 0.0f) && (spec_xray_glow && spec_xray_glow->value > 0.0f);

	if (!bBounty && !bPulse && !bNormalGlow)
		return false;

	if (!bBounty && !bPulse && spec_xray_humans_only && spec_xray_humans_only->value > 0.0f && SpecXRay_IsPlayerBot(playerIndex))
		return false;

	if (!SpecXRay_IsPlayerAliveAndFresh(playerIndex, pEnt, bBounty || bPulse))
		return false;

	if (!SpecXRay_IsPlayerEnemy(playerIndex))
		return false;

	float maxFadeDist = (spec_xray_fade_dist && spec_xray_fade_dist->value > 10.0f) ? spec_xray_fade_dist->value : 0.0f;
	if (!bBounty && !bPulse && maxFadeDist > 10.0f && pEnt)
	{
		float viewPos[3] = { 0 };
		SpecXRay_GetCameraOrigin(viewPos);
		float dx = pEnt->origin[0] - viewPos[0];
		float dy = pEnt->origin[1] - viewPos[1];
		float dz = pEnt->origin[2] - viewPos[2];
		float distMeters = sqrtf(dx * dx + dy * dy + dz * dz) * 0.0254f;
		if (distMeters > maxFadeDist)
			return false;
	}

	return true;
}

bool SpecXRay_ShouldGlowPlayerModel(int playerIndex, struct cl_entity_s *pEnt)
{
	if (SpecXRay_IsEndScreenActive())
		return false;

	if (SpecXRay_IsLocalPlayerDead())
		return false;

	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	if (!pEnt)
		pEnt = gEngfuncs.GetEntityByIndex(playerIndex);

	if (!SpecXRay_IsValidUserPtr(pEnt))
		return false;

	// Do not glow local player in first person
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	bool bIsLocalTP = (pLocal && playerIndex == pLocal->index && SpecXRay_IsThirdPersonActive());
	if (pLocal && playerIndex == pLocal->index && !bIsLocalTP)
		return false;

	bool bBounty = SpecXRay_IsBountyTarget(playerIndex);
	bool bPulse = SpecXRay_IsKillPulseActive() && SpecXRay_IsPlayerEnemy(playerIndex);
	bool bNormalGlow = (spec_xray_glow && spec_xray_glow->value > 0.0f);

	if (!bBounty && !bPulse && !bNormalGlow)
		return false;

	if (!bIsLocalTP && !bBounty && !bPulse && spec_xray_humans_only && spec_xray_humans_only->value > 0.0f && SpecXRay_IsPlayerBot(playerIndex))
		return false;

	if (!bIsLocalTP && !SpecXRay_IsPlayerAliveAndFresh(playerIndex, pEnt, bBounty || bPulse))
		return false;
	if (bIsLocalTP && pEnt->curstate.solid == 0)
		return false;

	float maxFadeDist = (spec_xray_fade_dist && spec_xray_fade_dist->value > 10.0f) ? spec_xray_fade_dist->value : 0.0f;
	if (!bBounty && !bPulse && maxFadeDist > 10.0f)
	{
		float viewPos[3] = { 0 };
		SpecXRay_GetCameraOrigin(viewPos);
		float dx = pEnt->origin[0] - viewPos[0];
		float dy = pEnt->origin[1] - viewPos[1];
		float dz = pEnt->origin[2] - viewPos[2];
		float distMeters = sqrtf(dx * dx + dy * dy + dz * dz) * 0.0254f;
		if (distMeters > maxFadeDist)
			return false;
	}

	return true;
}

bool SpecXRay_ShouldCaptureBonesForPlayer(int playerIndex, struct cl_entity_s *pEnt)
{
	if (SpecXRay_IsEndScreenActive())
		return false;

	if (SpecXRay_IsLocalPlayerDead())
		return false;

	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (pLocal && playerIndex == pLocal->index && SpecXRay_IsThirdPersonActive() && spec_tp_laser && spec_tp_laser->value > 0.0f)
	{
		if (g_PlayerBones[playerIndex].valid && g_PlayerBones[playerIndex].captureFrame == g_SkeletonFrameCount)
			return false;
		return true;
	}

	bool bNormalXRay = (spec_xray && spec_xray->value > 0.0f);
	bool bBounty = SpecXRay_IsBountyTarget(playerIndex);
	bool bPulse = SpecXRay_IsKillPulseActive() && SpecXRay_IsPlayerEnemy(playerIndex);

	if (!bNormalXRay && !bBounty && !bPulse)
		return false;

	if (!bBounty && !bPulse && spec_xray_humans_only && spec_xray_humans_only->value > 0.0f && SpecXRay_IsPlayerBot(playerIndex))
		return false;

	if (!bBounty && !bPulse && spec_xray_unblock_pvs && spec_xray_unblock_pvs->value <= 0.0f)
	{
		if (!SpecXRay_IsPlayerVisible(playerIndex, pEnt, NULL))
			return false;
	}

	if (!SpecXRay_IsPlayerAliveAndFresh(playerIndex, pEnt, bBounty || bPulse))
		return false;

	if (g_PlayerBones[playerIndex].valid && g_PlayerBones[playerIndex].captureFrame == g_SkeletonFrameCount)
		return false;

	float maxFadeDist = (spec_xray_fade_dist && spec_xray_fade_dist->value > 10.0f) ? spec_xray_fade_dist->value : 0.0f;
	if (!bBounty && !bPulse && maxFadeDist > 0.0f && pEnt)
	{
		if (pLocal)
		{
			float dx = pEnt->origin[0] - pLocal->origin[0];
			float dy = pEnt->origin[1] - pLocal->origin[1];
			float dz = pEnt->origin[2] - pLocal->origin[2];
			float maxUnits = maxFadeDist / 0.0254f;
			if ((dx * dx + dy * dy + dz * dz) >= (maxUnits * maxUnits))
				return false;
		}
	}

	return true;
}

static bool MatchEngineKeyToVK(int keynum, int vk, int requiredMods)
{
	if (vk <= 0)
		return false;

	bool ctrlDown  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
	bool shiftDown = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;
	bool altDown   = (GetKeyState(VK_MENU)    & 0x8000) != 0;

	if ((requiredMods & 1) && !ctrlDown && vk != VK_CONTROL) return false;
	if (!(requiredMods & 1) && ctrlDown && vk != VK_CONTROL) return false;
	if ((requiredMods & 2) && !shiftDown && vk != VK_SHIFT) return false;
	if (!(requiredMods & 2) && shiftDown && vk != VK_SHIFT) return false;
	if ((requiredMods & 4) && !altDown && vk != VK_MENU) return false;
	if (!(requiredMods & 4) && altDown && vk != VK_MENU) return false;

	if (vk >= 'A' && vk <= 'Z')
		return (keynum == vk || keynum == (vk + 32));
	if (vk >= '0' && vk <= '9')
		return (keynum == vk);
	if (vk >= VK_F1 && vk <= VK_F12)
		return (keynum == 135 + (vk - VK_F1));

	switch (vk)
	{
	case VK_TAB:      return (keynum == 9);
	case VK_RETURN:   return (keynum == 13);
	case VK_SPACE:    return (keynum == 32);
	case VK_CAPITAL:  return (keynum == 130);
	case VK_MENU:     return (keynum == 132);
	case VK_CONTROL:  return (keynum == 133);
	case VK_SHIFT:    return (keynum == 134);
	case VK_INSERT:   return (keynum == 147);
	case VK_DELETE:   return (keynum == 148);
	case VK_NEXT:     return (keynum == 149);
	case VK_PRIOR:    return (keynum == 150);
	case VK_HOME:     return (keynum == 151);
	case VK_END:      return (keynum == 152);
	case VK_MBUTTON:  return (keynum == 243);
	case VK_XBUTTON1: return (keynum == 244);
	case VK_XBUTTON2: return (keynum == 245);
	case VK_OEM_MINUS:return (keynum == '-');
	case VK_OEM_PLUS: return (keynum == '=');
	}
	return (keynum == vk);
}

int SpecXRay_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	(void)pszCurrentBinding;

	static cvar_t *s_pCvarMenuOpen = NULL;
	if (!s_pCvarMenuOpen && gEngfuncs.pfnGetCvarPointer)
		s_pCvarMenuOpen = gEngfuncs.pfnGetCvarPointer("mm_menu_open");
	if (s_pCvarMenuOpen && s_pCvarMenuOpen->value > 0.5f)
		return 0;

	// 1. Check Third-Person Mode quick toggle hotkey
	if (spec_tp_key && (int)spec_tp_key->value > 0)
	{
		int vk = (int)spec_tp_key->value;
		int mods = spec_tp_key_mods ? (int)spec_tp_key_mods->value : 0;
		if (MatchEngineKeyToVK(keynum, vk, mods))
		{
			if (down)
				SpecXRay_ToggleThirdPerson();
			return 1;
		}
	}

	// 2. Check Third-Person Shoulder Swap hotkey (when Third-Person is enabled)
	if (spec_tp && spec_tp->value > 0.0f && spec_tp_swap_key && (int)spec_tp_swap_key->value > 0)
	{
		int vk = (int)spec_tp_swap_key->value;
		int mods = spec_tp_swap_key_mods ? (int)spec_tp_swap_key_mods->value : 0;
		if (MatchEngineKeyToVK(keynum, vk, mods))
		{
			if (down)
				SpecXRay_SwapShoulder();
			return 1;
		}
	}

	// 3. Check X-Ray quick toggle key
	if (spec_xray_key && spec_xray_key->string && spec_xray_key->string[0])
	{
		char trigger = spec_xray_key->string[0];
		if (trigger >= 'A' && trigger <= 'Z')
			trigger += 32;

		if (keynum == trigger || keynum == (trigger - 32))
		{
			if (SpecXRay_IsSpectator() || (spec_xray && spec_xray->value >= 2.0f))
			{
				if (down)
					Cmd_SpecXRayToggle();
				return 1;
			}
		}
	}

	return 0;
}

// 2D Screen Space Drawing Helpers
static inline void DrawFilledRect(float x, float y, float w, float h, int r, int g, int b, int a)
{
	if (w <= 0.0f || h <= 0.0f) return;
	glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
	glRectf(x, y, x + w, y + h);
}

static inline void DrawOutlinedRect(float x, float y, float w, float h, float thickness, int r, int g, int b, int a)
{
	DrawFilledRect(x, y, w, thickness, r, g, b, a);
	DrawFilledRect(x, y + h - thickness, w, thickness, r, g, b, a);
	DrawFilledRect(x, y + thickness, thickness, h - 2 * thickness, r, g, b, a);
	DrawFilledRect(x + w - thickness, y + thickness, thickness, h - 2 * thickness, r, g, b, a);
}

// Tournament Style CS2 Corner Bracket with elegant outer dark shade
static void DrawCornerBoxCS2(float x, float y, float w, float h, float len, float thickness, int r, int g, int b, int a)
{
	if (len > w * 0.45f) len = w * 0.45f;
	if (len > h * 0.45f) len = h * 0.45f;

	float outOffset = 1.0f;
	float outThick = thickness + 2.0f;

	// Dark outer drop shadow / edge for crisp contrast against any bright or dark wall
	int shadowA = (a * 170) / 255;
	DrawFilledRect(x - outOffset, y - outOffset, len + outOffset * 2.0f, outThick, 0, 0, 0, shadowA);
	DrawFilledRect(x - outOffset, y - outOffset, outThick, len + outOffset * 2.0f, 0, 0, 0, shadowA);
	DrawFilledRect(x + w - len - outOffset, y - outOffset, len + outOffset * 2.0f, outThick, 0, 0, 0, shadowA);
	DrawFilledRect(x + w - thickness - outOffset, y - outOffset, outThick, len + outOffset * 2.0f, 0, 0, 0, shadowA);

	DrawFilledRect(x - outOffset, y + h - thickness - outOffset, len + outOffset * 2.0f, outThick, 0, 0, 0, shadowA);
	DrawFilledRect(x - outOffset, y + h - len - outOffset, outThick, len + outOffset * 2.0f, 0, 0, 0, shadowA);
	DrawFilledRect(x + w - len - outOffset, y + h - thickness - outOffset, len + outOffset * 2.0f, outThick, 0, 0, 0, shadowA);
	DrawFilledRect(x + w - thickness - outOffset, y + h - len - outOffset, outThick, len + outOffset * 2.0f, 0, 0, 0, shadowA);

	// Colored Crisp Inner Brackets
	DrawFilledRect(x, y, len, thickness, r, g, b, a);
	DrawFilledRect(x, y, thickness, len, r, g, b, a);
	DrawFilledRect(x + w - len, y, len, thickness, r, g, b, a);
	DrawFilledRect(x + w - thickness, y, thickness, len, r, g, b, a);

	DrawFilledRect(x, y + h - thickness, len, thickness, r, g, b, a);
	DrawFilledRect(x, y + h - len, thickness, len, r, g, b, a);
	DrawFilledRect(x + w - len, y + h - thickness, len, thickness, r, g, b, a);
	DrawFilledRect(x + w - thickness, y + h - len, thickness, len, r, g, b, a);
}

// Glow effect corner brackets (faint outer ring)
static void DrawGlowCornerBox(float x, float y, float w, float h, float len, float thickness, int r, int g, int b, int a)
{
	// Ambient glow layer
	int glowA = (a * 45) / 255;
	DrawCornerBoxCS2(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, len + 2.0f, thickness + 2.0f, r, g, b, glowA);
	// Crisp core
	DrawCornerBoxCS2(x, y, w, h, len, thickness, r, g, b, a);
}

static void DrawLine2D(float x1, float y1, float x2, float y2, float width, int r, int g, int b, int a)
{
	glLineWidth(width);
	glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
	glBegin(GL_LINES);
	glVertex2f(x1, y1);
	glVertex2f(x2, y2);
	glEnd();
	glLineWidth(1.0f);
}

static void DrawRing2D(float cx, float cy, float radius, float thickness, int segments, int r, int g, int b, int a)
{
	glLineWidth(thickness);
	glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
	glBegin(GL_LINE_LOOP);
	for (int i = 0; i < segments; i++)
	{
		float theta = 2.0f * 3.1415926f * (float)i / (float)segments;
		float x = radius * cosf(theta);
		float y = radius * sinf(theta);
		glVertex2f(cx + x, cy + y);
	}
	glEnd();
	glLineWidth(1.0f);
}

static void DrawCircle2D(float cx, float cy, float radius, int segments, int r, int g, int b, int a)
{
	glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
	glBegin(GL_POLYGON);
	for (int i = 0; i < segments; i++)
	{
		float theta = 2.0f * 3.1415926f * (float)i / (float)segments;
		float x = radius * cosf(theta);
		float y = radius * sinf(theta);
		glVertex2f(cx + x, cy + y);
	}
	glEnd();
}

static bool WorldToScreen(const float world[3], float &screenX, float &screenY, int screenW, int screenH)
{
	float ndcX = 0.0f, ndcY = 0.0f;

	// Fast path: 12-op cached OpenGL ViewProjection multiply (eliminates 600-900 TriAPI engine calls/frame)
	if (g_bViewProjValid && g_iViewProjFrame == g_SkeletonFrameCount)
	{
		const float *m = g_matViewProj;
		float wx = world[0], wy = world[1], wz = world[2];
		float clipW = m[3] * wx + m[7] * wy + m[11] * wz + m[15];
		if (clipW < 0.001f)
			return false;

		float invW = 1.0f / clipW;
		ndcX = (m[0] * wx + m[4] * wy + m[8]  * wz + m[12]) * invW;
		ndcY = (m[1] * wx + m[5] * wy + m[9]  * wz + m[13]) * invW;
	}
	else
	{
		float screen[3] = { 0 };
		if (!gEngfuncs.pTriAPI || !gEngfuncs.pTriAPI->WorldToScreen)
			return false;

		if (gEngfuncs.pTriAPI->WorldToScreen((float*)world, screen) != 0)
			return false;

		ndcX = screen[0];
		ndcY = screen[1];
	}

	// Continuous linear transformation from NDC [-1, +1] to screen pixels:
	screenX = (1.0f + ndcX) * 0.5f * (float)screenW;
	screenY = (1.0f - ndcY) * 0.5f * (float)screenH;

	// Allow points reasonably close to or slightly outside screen so primitives entering/exiting
	// the viewport boundaries are cleanly and smoothly clipped by ImGui instead of snapping or glitching.
	const float margin = 350.0f;
	return (screenX >= -margin && screenX <= (float)screenW + margin &&
	        screenY >= -margin && screenY <= (float)screenH + margin);
}

// 3D Oriented Bounding Box (Parallelepiped) rendering with ImDrawList anti-aliasing
static void DrawBox3D_ImGui(ImDrawList* drawList, const float origin[3], float entYaw, bool isDucking,
                            const float camPos[3], const float camFwd[3],
                            float thickness, int r, int g, int b, int curAlpha,
                            int screenW, int screenH, bool drawSightLine,
                            float &outMinX, float &outMinY, float &outMaxX, float &outMaxY,
                            int hp = -1, int hpMode = 0, int hpR = 255, int hpG = 255, int hpB = 255, float hpFillAlpha = 25.0f)
{
	float rad = entYaw * (3.1415926535f / 180.0f);
	float cosY = cosf(rad);
	float sinY = sinf(rad);

	// In GoldSrc coordinates:
	// yaw 0 = +X, yaw 90 = +Y
	// forward = (cosY, sinY, 0)
	// right = (sinY, -cosY, 0)
	float fwd[3] = { cosY, sinY, 0.0f };
	float right[3] = { sinY, -cosY, 0.0f };

	float xMin = -16.0f, xMax = 16.0f;
	float yMin = -16.0f, yMax = 16.0f;
	float zMin = isDucking ? -18.0f : -36.0f;
	float zMax = isDucking ?  32.0f :  36.0f;

	// 8 Local Box Vertices (lx, ly, lz)
	float localPts[8][3] = {
		{ xMin, yMin, zMin }, // 0: Back-Left Bottom
		{ xMax, yMin, zMin }, // 1: Front-Left Bottom
		{ xMax, yMax, zMin }, // 2: Front-Right Bottom
		{ xMin, yMax, zMin }, // 3: Back-Right Bottom
		{ xMin, yMin, zMax }, // 4: Back-Left Top
		{ xMax, yMin, zMax }, // 5: Front-Left Top
		{ xMax, yMax, zMax }, // 6: Front-Right Top
		{ xMin, yMax, zMax }, // 7: Back-Right Top
	};

	float worldPts[8][3];
	for (int i = 0; i < 8; i++)
	{
		worldPts[i][0] = origin[0] + fwd[0] * localPts[i][0] + right[0] * localPts[i][1];
		worldPts[i][1] = origin[1] + fwd[1] * localPts[i][0] + right[1] * localPts[i][1];
		worldPts[i][2] = origin[2] + localPts[i][2];
	}

	static const int edges[12][2] = {
		// Bottom face
		{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
		// Top face
		{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
		// Vertical pillars
		{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
	};

	const float nearZ = 6.0f;
	outMinX = 99999.0f; outMaxX = -99999.0f;
	outMinY = 99999.0f; outMaxY = -99999.0f;

	// 3D Volumetric Health Fill (modes 2 and 3: cleanly bounded inside 3D parallelepiped)
	if ((hpMode == 2 || hpMode == 3) && hp > 0)
	{
		float hpFrac = (float)hp / 100.0f;
		if (hpFrac > 1.0f) hpFrac = 1.0f;
		if (hpFrac < 0.0f) hpFrac = 0.0f;
		float zHp = zMin + (zMax - zMin) * hpFrac;

		int fillA = (int)(hpFillAlpha * (curAlpha / 255.0f));
		if (fillA > 0)
		{
			float localHpPts[8][3] = {
				{ xMin, yMin, zMin }, // 0
				{ xMax, yMin, zMin }, // 1
				{ xMax, yMax, zMin }, // 2
				{ xMin, yMax, zMin }, // 3
				{ xMin, yMin, zHp },  // 4
				{ xMax, yMin, zHp },  // 5
				{ xMax, yMax, zHp },  // 6
				{ xMin, yMax, zHp },  // 7
			};

			float worldHp[8][3];
			ImVec2 scrHp[8];
			bool validHp[8];

			for (int k = 0; k < 8; k++)
			{
				worldHp[k][0] = origin[0] + fwd[0] * localHpPts[k][0] + right[0] * localHpPts[k][1];
				worldHp[k][1] = origin[1] + fwd[1] * localHpPts[k][0] + right[1] * localHpPts[k][1];
				worldHp[k][2] = origin[2] + localHpPts[k][2];

				float distK = (worldHp[k][0] - camPos[0]) * camFwd[0] +
				              (worldHp[k][1] - camPos[1]) * camFwd[1] +
				              (worldHp[k][2] - camPos[2]) * camFwd[2];

				float sx = 0.0f, sy = 0.0f;
				if (distK >= nearZ && WorldToScreen(worldHp[k], sx, sy, screenW, screenH))
				{
					scrHp[k] = ImVec2(sx, sy);
					validHp[k] = true;
				}
				else
				{
					validHp[k] = false;
				}
			}

			// Faces: Front (+X), Right (+Y), Back (-X), Left (-Y), Top (+Z), Bottom (-Z)
			static const int faceIndices[6][4] = {
				{ 1, 2, 6, 5 }, // Front
				{ 2, 3, 7, 6 }, // Right
				{ 3, 0, 4, 7 }, // Back
				{ 0, 1, 5, 4 }, // Left
				{ 4, 5, 6, 7 }, // Top Cap
				{ 0, 3, 2, 1 }  // Bottom Cap
			};

			float faceNormals[6][3] = {
				{  fwd[0],   fwd[1],   0.0f },
				{  right[0], right[1], 0.0f },
				{ -fwd[0],  -fwd[1],   0.0f },
				{ -right[0],-right[1], 0.0f },
				{  0.0f,     0.0f,     1.0f },
				{  0.0f,     0.0f,    -1.0f }
			};

			ImU32 fillCol = IM_COL32(hpR, hpG, hpB, fillA);

			for (int f = 0; f < 6; f++)
			{
				int i0 = faceIndices[f][0];
				int i1 = faceIndices[f][1];
				int i2 = faceIndices[f][2];
				int i3 = faceIndices[f][3];

				if (!validHp[i0] || !validHp[i1] || !validHp[i2] || !validHp[i3])
					continue;

				// Face center
				float fc[3] = {
					(worldHp[i0][0] + worldHp[i1][0] + worldHp[i2][0] + worldHp[i3][0]) * 0.25f,
					(worldHp[i0][1] + worldHp[i1][1] + worldHp[i2][1] + worldHp[i3][1]) * 0.25f,
					(worldHp[i0][2] + worldHp[i1][2] + worldHp[i2][2] + worldHp[i3][2]) * 0.25f,
				};

				float toCam[3] = { fc[0] - camPos[0], fc[1] - camPos[1], fc[2] - camPos[2] };
				float dot = faceNormals[f][0] * toCam[0] + faceNormals[f][1] * toCam[1] + faceNormals[f][2] * toCam[2];

				// Only draw if facing camera
				if (dot < 0.0f)
				{
					drawList->AddQuadFilled(scrHp[i0], scrHp[i1], scrHp[i2], scrHp[i3], fillCol);
				}
			}

			// If health is below 100%, draw a crisp subtle level boundary ring at the meniscus
			if (hp < 100 && validHp[4] && validHp[5] && validHp[6] && validHp[7])
			{
				ImU32 rimCol = IM_COL32(hpR, hpG, hpB, (curAlpha * 180) / 255);
				drawList->AddLine(scrHp[4], scrHp[5], rimCol, 1.2f);
				drawList->AddLine(scrHp[5], scrHp[6], rimCol, 1.2f);
				drawList->AddLine(scrHp[6], scrHp[7], rimCol, 1.2f);
				drawList->AddLine(scrHp[7], scrHp[4], rimCol, 1.2f);
			}
		}
	}

	for (int e = 0; e < 12; e++)
	{
		int i1 = edges[e][0];
		int i2 = edges[e][1];

		float pA[3], pB[3];
		memcpy(pA, worldPts[i1], sizeof(pA));
		memcpy(pB, worldPts[i2], sizeof(pB));

		float distA = (pA[0] - camPos[0]) * camFwd[0] + (pA[1] - camPos[1]) * camFwd[1] + (pA[2] - camPos[2]) * camFwd[2];
		float distB = (pB[0] - camPos[0]) * camFwd[0] + (pB[1] - camPos[1]) * camFwd[1] + (pB[2] - camPos[2]) * camFwd[2];

		if (distA < nearZ && distB < nearZ)
			continue;

		if (distA < nearZ && distB >= nearZ)
		{
			float t = (nearZ - distA) / (distB - distA);
			for (int k = 0; k < 3; k++)
				pA[k] = pA[k] + t * (pB[k] - pA[k]);
		}
		else if (distB < nearZ && distA >= nearZ)
		{
			float t = (nearZ - distB) / (distA - distB);
			for (int k = 0; k < 3; k++)
				pB[k] = pB[k] + t * (pA[k] - pB[k]);
		}

		float sx1, sy1, sx2, sy2;
		if (WorldToScreen(pA, sx1, sy1, screenW, screenH) && WorldToScreen(pB, sx2, sy2, screenW, screenH))
		{
			// Subtle dark shadow line for crisp contrast against bright sky/textures
			float box3DShadow = (thickness <= 0.8f) ? 0.6f : (thickness <= 1.2f ? 0.9f : (thickness <= 2.0f ? 1.3f : 1.6f));
			drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(0, 0, 0, (curAlpha * 160) / 255), thickness + box3DShadow);
			// Colored anti-aliased core line
			drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(r, g, b, curAlpha), thickness);

			if (sx1 < outMinX) outMinX = sx1;
			if (sx1 > outMaxX) outMaxX = sx1;
			if (sy1 < outMinY) outMinY = sy1;
			if (sy1 > outMaxY) outMaxY = sy1;

			if (sx2 < outMinX) outMinX = sx2;
			if (sx2 > outMaxX) outMaxX = sx2;
			if (sy2 < outMinY) outMinY = sy2;
			if (sy2 > outMaxY) outMaxY = sy2;
		}
	}

	// 3D Sight Line pointing forward
	if (drawSightLine)
	{
		float headZ = isDucking ? 20.0f : 24.0f;
		float sightA[3] = { origin[0] + fwd[0] * 16.0f, origin[1] + fwd[1] * 16.0f, origin[2] + headZ };
		float sightB[3] = { origin[0] + fwd[0] * 45.0f, origin[1] + fwd[1] * 45.0f, origin[2] + headZ };

		float distA = (sightA[0] - camPos[0]) * camFwd[0] + (sightA[1] - camPos[1]) * camFwd[1] + (sightA[2] - camPos[2]) * camFwd[2];
		float distB = (sightB[0] - camPos[0]) * camFwd[0] + (sightB[1] - camPos[1]) * camFwd[1] + (sightB[2] - camPos[2]) * camFwd[2];

		if (distA >= nearZ || distB >= nearZ)
		{
			if (distA < nearZ)
			{
				float t = (nearZ - distA) / (distB - distA);
				for (int k = 0; k < 3; k++) sightA[k] = sightA[k] + t * (sightB[k] - sightA[k]);
			}
			else if (distB < nearZ)
			{
				float t = (nearZ - distB) / (distA - distB);
				for (int k = 0; k < 3; k++) sightB[k] = sightB[k] + t * (sightA[k] - sightB[k]);
			}

			float sx1, sy1, sx2, sy2;
			if (WorldToScreen(sightA, sx1, sy1, screenW, screenH) && WorldToScreen(sightB, sx2, sy2, screenW, screenH))
			{
				drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(0, 0, 0, (curAlpha * 160) / 255), thickness + 1.2f);
				drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(255, 255, 255, curAlpha), thickness);
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Studio Bone Anatomical Skeleton & Dynamic Multi-Model Resolution
// ----------------------------------------------------------------------------

static bool StrContainsCaseInsensitive(const char* haystack, const char* needle)
{
	if (!haystack || !needle) return false;
	size_t hlen = strlen(haystack);
	size_t nlen = strlen(needle);
	if (nlen > hlen) return false;
	for (size_t i = 0; i <= hlen - nlen; i++)
	{
		size_t j = 0;
		while (j < nlen && tolower((unsigned char)haystack[i + j]) == tolower((unsigned char)needle[j]))
			j++;
		if (j == nlen) return true;
	}
	return false;
}

static bool MatchSide(const char* name, char side)
{
	if (!name) return false;
	if (side == 'l' || side == 'L')
	{
		return StrContainsCaseInsensitive(name, " l ") ||
		       StrContainsCaseInsensitive(name, " l_") ||
		       StrContainsCaseInsensitive(name, "_l_") ||
		       StrContainsCaseInsensitive(name, ".l.") ||
		       StrContainsCaseInsensitive(name, "left") ||
		       StrContainsCaseInsensitive(name, "l upper") ||
		       StrContainsCaseInsensitive(name, "l fore") ||
		       StrContainsCaseInsensitive(name, "l hand") ||
		       StrContainsCaseInsensitive(name, "l thigh") ||
		       StrContainsCaseInsensitive(name, "l calf") ||
		       StrContainsCaseInsensitive(name, "l foot") ||
		       StrContainsCaseInsensitive(name, "l clavicle");
	}
	else
	{
		return StrContainsCaseInsensitive(name, " r ") ||
		       StrContainsCaseInsensitive(name, " r_") ||
		       StrContainsCaseInsensitive(name, "_r_") ||
		       StrContainsCaseInsensitive(name, ".r.") ||
		       StrContainsCaseInsensitive(name, "right") ||
		       StrContainsCaseInsensitive(name, "r upper") ||
		       StrContainsCaseInsensitive(name, "r fore") ||
		       StrContainsCaseInsensitive(name, "r hand") ||
		       StrContainsCaseInsensitive(name, "r thigh") ||
		       StrContainsCaseInsensitive(name, "r calf") ||
		       StrContainsCaseInsensitive(name, "r foot") ||
		       StrContainsCaseInsensitive(name, "r clavicle");
	}
}

static bool IsHelperBone(const char* name)
{
	if (!name) return true;
	return StrContainsCaseInsensitive(name, "sub") ||
	       StrContainsCaseInsensitive(name, "twist") ||
	       StrContainsCaseInsensitive(name, "outside") ||
	       StrContainsCaseInsensitive(name, "inside") ||
	       StrContainsCaseInsensitive(name, "finger") ||
	       StrContainsCaseInsensitive(name, "toe") ||
	       StrContainsCaseInsensitive(name, "wrist") ||
	       StrContainsCaseInsensitive(name, "ankle") ||
	       StrContainsCaseInsensitive(name, "knuckle") ||
	       StrContainsCaseInsensitive(name, "butt") ||
	       StrContainsCaseInsensitive(name, "cloth") ||
	       StrContainsCaseInsensitive(name, "hair") ||
	       StrContainsCaseInsensitive(name, "weapon") ||
	       StrContainsCaseInsensitive(name, "shield") ||
	       StrContainsCaseInsensitive(name, "bomb") ||
	       StrContainsCaseInsensitive(name, "smooth") ||
	       StrContainsCaseInsensitive(name, "object");
}

void SpecXRay_ResolveModelBones(void* pStudioHdr, PlayerBoneMapping& map)
{
	studiohdr_t* hdr = (studiohdr_t*)pStudioHdr;
	map.pelvis = -1; map.spine = -1; map.spine3 = -1; map.neck = -1; map.head = -1;
	map.l_shoulder = -1; map.l_upperarm = -1; map.l_forearm = -1; map.l_hand = -1;
	map.r_shoulder = -1; map.r_upperarm = -1; map.r_forearm = -1; map.r_hand = -1;
	map.l_thigh = -1; map.l_calf = -1; map.l_foot = -1;
	map.r_thigh = -1; map.r_calf = -1; map.r_foot = -1;

	if (!hdr || hdr->numbones <= 0 || hdr->boneindex <= 0)
		return;

	mstudiobone_t* pbones = (mstudiobone_t*)((byte*)hdr + hdr->boneindex);
	int nBones = hdr->numbones;
	if (nBones > 128) nBones = 128;

	// Pass 1: Direct name matching ignoring helper/twist bones
	for (int b = 0; b < nBones; b++)
	{
		const char* nm = pbones[b].name;
		if (IsHelperBone(nm))
			continue;

		if (map.pelvis == -1 && StrContainsCaseInsensitive(nm, "pelvis")) map.pelvis = b;
		if (map.head == -1 && StrContainsCaseInsensitive(nm, "head")) map.head = b;
		if (map.neck == -1 && StrContainsCaseInsensitive(nm, "neck")) map.neck = b;
		if (StrContainsCaseInsensitive(nm, "spine3") || StrContainsCaseInsensitive(nm, "spine2")) map.spine3 = b;
		if (map.spine == -1 && (StrContainsCaseInsensitive(nm, "spine1") || StrContainsCaseInsensitive(nm, "spine"))) map.spine = b;

		// Left side
		if (MatchSide(nm, 'l'))
		{
			if (map.l_hand == -1 && StrContainsCaseInsensitive(nm, "hand")) map.l_hand = b;
			else if (map.l_forearm == -1 && StrContainsCaseInsensitive(nm, "forearm")) map.l_forearm = b;
			else if (map.l_upperarm == -1 && StrContainsCaseInsensitive(nm, "upperarm")) map.l_upperarm = b;
			else if (map.l_shoulder == -1 && (StrContainsCaseInsensitive(nm, "clavicle") || StrContainsCaseInsensitive(nm, "shoulder"))) map.l_shoulder = b;
			else if (map.l_foot == -1 && StrContainsCaseInsensitive(nm, "foot")) map.l_foot = b;
			else if (map.l_calf == -1 && StrContainsCaseInsensitive(nm, "calf")) map.l_calf = b;
			else if (map.l_thigh == -1 && StrContainsCaseInsensitive(nm, "thigh")) map.l_thigh = b;
		}

		// Right side
		if (MatchSide(nm, 'r'))
		{
			if (map.r_hand == -1 && StrContainsCaseInsensitive(nm, "hand")) map.r_hand = b;
			else if (map.r_forearm == -1 && StrContainsCaseInsensitive(nm, "forearm")) map.r_forearm = b;
			else if (map.r_upperarm == -1 && StrContainsCaseInsensitive(nm, "upperarm")) map.r_upperarm = b;
			else if (map.r_shoulder == -1 && (StrContainsCaseInsensitive(nm, "clavicle") || StrContainsCaseInsensitive(nm, "shoulder"))) map.r_shoulder = b;
			else if (map.r_foot == -1 && StrContainsCaseInsensitive(nm, "foot")) map.r_foot = b;
			else if (map.r_calf == -1 && StrContainsCaseInsensitive(nm, "calf")) map.r_calf = b;
			else if (map.r_thigh == -1 && StrContainsCaseInsensitive(nm, "thigh")) map.r_thigh = b;
		}
	}

	// Pass 2: Parent tree hierarchy completion for missing joints
	if (map.neck == -1 && map.head != -1 && pbones[map.head].parent >= 0)
		map.neck = pbones[map.head].parent;
	if (map.spine3 == -1 && map.neck != -1 && pbones[map.neck].parent >= 0)
		map.spine3 = pbones[map.neck].parent;
	if (map.pelvis == -1)
		map.pelvis = (nBones > 1) ? 1 : 0;

	// Left arm parent chain: Hand -> Forearm -> UpperArm -> Clavicle
	if (map.l_hand != -1)
	{
		if (map.l_forearm == -1 && pbones[map.l_hand].parent >= 0)
			map.l_forearm = pbones[map.l_hand].parent;
		if (map.l_forearm != -1 && map.l_upperarm == -1 && pbones[map.l_forearm].parent >= 0)
			map.l_upperarm = pbones[map.l_forearm].parent;
		if (map.l_upperarm != -1 && map.l_shoulder == -1 && pbones[map.l_upperarm].parent >= 0)
			map.l_shoulder = pbones[map.l_upperarm].parent;
	}

	// Right arm parent chain: Hand -> Forearm -> UpperArm -> Clavicle
	if (map.r_hand != -1)
	{
		if (map.r_forearm == -1 && pbones[map.r_hand].parent >= 0)
			map.r_forearm = pbones[map.r_hand].parent;
		if (map.r_forearm != -1 && map.r_upperarm == -1 && pbones[map.r_forearm].parent >= 0)
			map.r_upperarm = pbones[map.r_forearm].parent;
		if (map.r_upperarm != -1 && map.r_shoulder == -1 && pbones[map.r_upperarm].parent >= 0)
			map.r_shoulder = pbones[map.r_upperarm].parent;
	}

	// Left leg parent chain: Foot -> Calf -> Thigh
	if (map.l_foot != -1)
	{
		if (map.l_calf == -1 && pbones[map.l_foot].parent >= 0)
			map.l_calf = pbones[map.l_foot].parent;
		if (map.l_calf != -1 && map.l_thigh == -1 && pbones[map.l_calf].parent >= 0)
			map.l_thigh = pbones[map.l_calf].parent;
	}

	// Right leg parent chain: Foot -> Calf -> Thigh
	if (map.r_foot != -1)
	{
		if (map.r_calf == -1 && pbones[map.r_foot].parent >= 0)
			map.r_calf = pbones[map.r_foot].parent;
		if (map.r_calf != -1 && map.r_thigh == -1 && pbones[map.r_calf].parent >= 0)
			map.r_thigh = pbones[map.r_calf].parent;
	}

	// Pass 3: Fallbacks by model bone count in case custom models have stripped symbolic links
	if (map.l_thigh == -1 || map.r_thigh == -1 || map.head == -1)
	{
		if (nBones >= 54) // 55-bone leet
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 7;
			if (map.l_shoulder == -1) map.l_shoulder = 9;
			if (map.l_upperarm == -1) map.l_upperarm = 10;
			if (map.l_forearm == -1) map.l_forearm = 11;
			if (map.l_hand == -1) map.l_hand = 12;
			if (map.r_shoulder == -1) map.r_shoulder = 24;
			if (map.r_upperarm == -1) map.r_upperarm = 25;
			if (map.r_forearm == -1) map.r_forearm = 26;
			if (map.r_hand == -1) map.r_hand = 27;
			if (map.l_thigh == -1) map.l_thigh = 42;
			if (map.l_calf == -1) map.l_calf = 43;
			if (map.l_foot == -1) map.l_foot = 44;
			if (map.r_thigh == -1) map.r_thigh = 48;
			if (map.r_calf == -1) map.r_calf = 49;
			if (map.r_foot == -1) map.r_foot = 50;
		}
		else if (nBones >= 50) // 53-bone urban, gsg9, terror, guerilla, vatb
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 7;
			if (map.l_shoulder == -1) map.l_shoulder = 9;
			if (map.l_upperarm == -1) map.l_upperarm = 10;
			if (map.l_forearm == -1) map.l_forearm = 11;
			if (map.l_hand == -1) map.l_hand = 12;
			if (map.r_shoulder == -1) map.r_shoulder = 23;
			if (map.r_upperarm == -1) map.r_upperarm = 24;
			if (map.r_forearm == -1) map.r_forearm = 25;
			if (map.r_hand == -1) map.r_hand = 26;
			if (map.l_thigh == -1) map.l_thigh = 40;
			if (map.l_calf == -1) map.l_calf = 41;
			if (map.l_foot == -1) map.l_foot = 42;
			if (map.r_thigh == -1) map.r_thigh = 46;
			if (map.r_calf == -1) map.r_calf = 47;
			if (map.r_foot == -1) map.r_foot = 48;
		}
		else if (nBones >= 35) // 37-bone sas
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 7;
			if (map.l_shoulder == -1) map.l_shoulder = 9;
			if (map.l_upperarm == -1) map.l_upperarm = 10;
			if (map.l_forearm == -1) map.l_forearm = 11;
			if (map.l_hand == -1) map.l_hand = 12;
			if (map.r_shoulder == -1) map.r_shoulder = 16;
			if (map.r_upperarm == -1) map.r_upperarm = 17;
			if (map.r_forearm == -1) map.r_forearm = 18;
			if (map.r_hand == -1) map.r_hand = 19;
			if (map.l_thigh == -1) map.l_thigh = 25;
			if (map.l_calf == -1) map.l_calf = 26;
			if (map.l_foot == -1) map.l_foot = 27;
			if (map.r_thigh == -1) map.r_thigh = 31;
			if (map.r_calf == -1) map.r_calf = 32;
			if (map.r_foot == -1) map.r_foot = 33;
		}
		else if (nBones >= 30) // 32-bone asuka
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 7;
			if (map.l_shoulder == -1) map.l_shoulder = 8;
			if (map.l_upperarm == -1) map.l_upperarm = 9;
			if (map.l_forearm == -1) map.l_forearm = 10;
			if (map.l_hand == -1) map.l_hand = 11;
			if (map.r_shoulder == -1) map.r_shoulder = 14;
			if (map.r_upperarm == -1) map.r_upperarm = 15;
			if (map.r_forearm == -1) map.r_forearm = 16;
			if (map.r_hand == -1) map.r_hand = 17;
			if (map.l_thigh == -1) map.l_thigh = 23;
			if (map.l_calf == -1) map.l_calf = 24;
			if (map.l_foot == -1) map.l_foot = 25;
			if (map.r_thigh == -1) map.r_thigh = 27;
			if (map.r_calf == -1) map.r_calf = 28;
			if (map.r_foot == -1) map.r_foot = 29;
		}
		else if (nBones == 24) // 24-bone vip
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 7;
			if (map.l_shoulder == -1) map.l_shoulder = 8;
			if (map.l_upperarm == -1) map.l_upperarm = 9;
			if (map.l_forearm == -1) map.l_forearm = 12;
			if (map.l_hand == -1) map.l_hand = 13;
			if (map.r_shoulder == -1) map.r_shoulder = 10;
			if (map.r_upperarm == -1) map.r_upperarm = 11;
			if (map.r_forearm == -1) map.r_forearm = 14;
			if (map.r_hand == -1) map.r_hand = 15;
			if (map.l_thigh == -1) map.l_thigh = 16;
			if (map.l_calf == -1) map.l_calf = 17;
			if (map.l_foot == -1) map.l_foot = 18;
			if (map.r_thigh == -1) map.r_thigh = 20;
			if (map.r_calf == -1) map.r_calf = 21;
			if (map.r_foot == -1) map.r_foot = 22;
		}
		else if (nBones == 23) // 23-bone arctic
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 15;
			if (map.l_shoulder == -1) map.l_shoulder = 7;
			if (map.l_upperarm == -1) map.l_upperarm = 8;
			if (map.l_forearm == -1) map.l_forearm = 9;
			if (map.l_hand == -1) map.l_hand = 10;
			if (map.r_shoulder == -1) map.r_shoulder = 11;
			if (map.r_upperarm == -1) map.r_upperarm = 12;
			if (map.r_forearm == -1) map.r_forearm = 13;
			if (map.r_hand == -1) map.r_hand = 14;
			if (map.l_thigh == -1) map.l_thigh = 16;
			if (map.l_calf == -1) map.l_calf = 17;
			if (map.l_foot == -1) map.l_foot = 18;
			if (map.r_thigh == -1) map.r_thigh = 19;
			if (map.r_calf == -1) map.r_calf = 20;
			if (map.r_foot == -1) map.r_foot = 21;
		}
		else if (nBones == 22) // 22-bone gign
		{
			if (map.pelvis == -1) map.pelvis = 1;
			if (map.spine == -1) map.spine = 2;
			if (map.spine3 == -1) map.spine3 = 5;
			if (map.neck == -1) map.neck = 6;
			if (map.head == -1) map.head = 7;
			if (map.l_shoulder == -1) map.l_shoulder = 8;
			if (map.l_upperarm == -1) map.l_upperarm = 9;
			if (map.l_forearm == -1) map.l_forearm = 10;
			if (map.l_hand == -1) map.l_hand = 11;
			if (map.r_shoulder == -1) map.r_shoulder = 12;
			if (map.r_upperarm == -1) map.r_upperarm = 13;
			if (map.r_forearm == -1) map.r_forearm = 14;
			if (map.r_hand == -1) map.r_hand = 15;
			if (map.l_thigh == -1) map.l_thigh = 16;
			if (map.l_calf == -1) map.l_calf = 17;
			if (map.l_foot == -1) map.l_foot = 18;
			if (map.r_thigh == -1) map.r_thigh = 19;
			if (map.r_calf == -1) map.r_calf = 20;
			if (map.r_foot == -1) map.r_foot = 21;
		}
	}
}

void SpecXRay_CapturePlayerBones(int playerIndex, struct cl_entity_s *pEnt, void *pStudioHdrVoid)
{
	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return;

	PlayerBoneCache &cache = g_PlayerBones[playerIndex];
	if (cache.valid && cache.captureFrame == g_SkeletonFrameCount)
		return;

	if (!g_pEngineStudio || !g_pEngineStudio->StudioGetBoneTransform)
		return;

	float (*bonematrix)[3][4] = (float (*)[3][4])g_pEngineStudio->StudioGetBoneTransform();
	if (!bonematrix)
		return;

	if (!pEnt)
		pEnt = gEngfuncs.GetEntityByIndex(playerIndex);

	studiohdr_t *pStudioHdr = (studiohdr_t *)pStudioHdrVoid;
	if (!pStudioHdr && pEnt && pEnt->model && g_pEngineStudio->Mod_Extradata)
	{
		pStudioHdr = (studiohdr_t *)g_pEngineStudio->Mod_Extradata(pEnt->model);
	}

	if (!pStudioHdr || pStudioHdr->numbones < 20)
		return;

	const char *hdrNm = pStudioHdr->name;
	if (hdrNm && hdrNm[0])
	{
		if (hdrNm[0] == 'p' && hdrNm[1] == '_') return;
		if (strstr(hdrNm, "p_") || strstr(hdrNm, "shield") || strstr(hdrNm, "w_") || strstr(hdrNm, "v_"))
			return;
	}

	int numBones = (pStudioHdr && pStudioHdr->numbones > 0) ? pStudioHdr->numbones : 53;
	if (numBones > 128) numBones = 128;

	// Store world positions directly from bone transformation matrix
	for (int b = 0; b < numBones; b++)
	{
		cache.worldPos[b][0] = bonematrix[b][0][3];
		cache.worldPos[b][1] = bonematrix[b][1][3];
		cache.worldPos[b][2] = bonematrix[b][2][3];
	}

	if (pEnt && (pEnt->origin[0] != 0.0f || pEnt->origin[1] != 0.0f || pEnt->origin[2] != 0.0f))
	{
		cache.captureOrigin[0] = pEnt->origin[0];
		cache.captureOrigin[1] = pEnt->origin[1];
		cache.captureOrigin[2] = pEnt->origin[2];
	}
	else if (pEnt && (pEnt->curstate.origin[0] != 0.0f || pEnt->curstate.origin[1] != 0.0f || pEnt->curstate.origin[2] != 0.0f))
	{
		cache.captureOrigin[0] = pEnt->curstate.origin[0];
		cache.captureOrigin[1] = pEnt->curstate.origin[1];
		cache.captureOrigin[2] = pEnt->curstate.origin[2];
	}
	else
	{
		cache.captureOrigin[0] = bonematrix[0][0][3];
		cache.captureOrigin[1] = bonematrix[0][1][3];
		cache.captureOrigin[2] = bonematrix[0][2][3];
	}

	mstudiobbox_t *pbboxes = NULL;
	if (pStudioHdr && pStudioHdr->numhitboxes > 0 && pStudioHdr->hitboxindex > 0)
	{
		pbboxes = (mstudiobbox_t *)((byte *)pStudioHdr + pStudioHdr->hitboxindex);
	}
	mstudiobone_t *pbones = NULL;
	if (pStudioHdr && pStudioHdr->numbones > 0 && pStudioHdr->boneindex > 0)
	{
		pbones = (mstudiobone_t *)((byte *)pStudioHdr + pStudioHdr->boneindex);
	}

	// Lookup or populate static per-model bone & head hitbox cache
	int cachedModelIdx = -1;
	for (int m = 0; m < g_ModelBoneCacheCount; m++)
	{
		if (g_ModelBoneCache[m].pHdr == pStudioHdr &&
		    g_ModelBoneCache[m].numbones == pStudioHdr->numbones &&
		    g_ModelBoneCache[m].numhitboxes == pStudioHdr->numhitboxes &&
		    strncmp(g_ModelBoneCache[m].name, pStudioHdr->name, sizeof(g_ModelBoneCache[m].name) - 1) == 0)
		{
			cachedModelIdx = m;
			break;
		}
	}

	int headHitboxIdx = -1;
	if (cachedModelIdx != -1)
	{
		cache.bones = g_ModelBoneCache[cachedModelIdx].bones;
		headHitboxIdx = g_ModelBoneCache[cachedModelIdx].headHitboxIdx;
	}
	else
	{
		SpecXRay_ResolveModelBones(pStudioHdr, cache.bones);

		if (pbboxes && pStudioHdr)
		{
			// Pass 1: GoldSrc standard HITGROUP_HEAD (group == 1)
			for (int h = 0; h < pStudioHdr->numhitboxes; h++)
			{
				if (pbboxes[h].group == 1)
				{
					if (cache.bones.head != -1 && pbboxes[h].bone == cache.bones.head)
					{
						headHitboxIdx = h;
						break;
					}
					if (headHitboxIdx == -1)
						headHitboxIdx = h;
				}
			}

			// Pass 2: Hitbox attached to resolved head bone
			if (headHitboxIdx == -1 && cache.bones.head != -1)
			{
				for (int h = 0; h < pStudioHdr->numhitboxes; h++)
				{
					if (pbboxes[h].bone == cache.bones.head)
					{
						headHitboxIdx = h;
						break;
					}
				}
			}

			// Pass 3: Hitbox attached to bone with 'head' in its name
			if (headHitboxIdx == -1 && pbones)
			{
				for (int h = 0; h < pStudioHdr->numhitboxes; h++)
				{
					int b = pbboxes[h].bone;
					if (b >= 0 && b < pStudioHdr->numbones)
					{
						if (StrContainsCaseInsensitive(pbones[b].name, "head"))
						{
							headHitboxIdx = h;
							break;
						}
					}
				}
			}
		}

		int slot = (g_ModelBoneCacheCount < 64) ? g_ModelBoneCacheCount++ : (g_SkeletonFrameCount % 64);
		g_ModelBoneCache[slot].pHdr = pStudioHdr;
		g_ModelBoneCache[slot].numbones = pStudioHdr->numbones;
		g_ModelBoneCache[slot].numhitboxes = pStudioHdr->numhitboxes;
		memset(g_ModelBoneCache[slot].name, 0, sizeof(g_ModelBoneCache[slot].name));
		strncpy(g_ModelBoneCache[slot].name, pStudioHdr->name, sizeof(g_ModelBoneCache[slot].name) - 1);
		g_ModelBoneCache[slot].bones = cache.bones;
		g_ModelBoneCache[slot].headHitboxIdx = headHitboxIdx;
	}

	// Extract accurate Head Hitbox and 3D orientation for tournament head highlighting
	cache.head.valid = false;

	int headBone = -1;
	float headMin[3], headMax[3];
	if (headHitboxIdx != -1 && pbboxes && headHitboxIdx < pStudioHdr->numhitboxes)
	{
		headBone = pbboxes[headHitboxIdx].bone;
		if (pbboxes[headHitboxIdx].group == 1)
		{
			headMin[0] = pbboxes[headHitboxIdx].bbmin[0];
			headMin[1] = pbboxes[headHitboxIdx].bbmin[1];
			headMin[2] = pbboxes[headHitboxIdx].bbmin[2];
			headMax[0] = pbboxes[headHitboxIdx].bbmax[0];
			headMax[1] = pbboxes[headHitboxIdx].bbmax[1];
			headMax[2] = pbboxes[headHitboxIdx].bbmax[2];
		}
		else
		{
			// Models compiled without $hbox (e.g. asuka / asuka_white) emit group=0
			// auto-generated boxes that wrap long hair down to the chest; use CS 1.6 HITGROUP_HEAD bounds.
			headMin[0] = -0.33f; headMin[1] = -4.50f; headMin[2] = -2.50f;
			headMax[0] =  8.00f; headMax[1] =  4.50f; headMax[2] =  2.50f;
		}
	}
	else if (cache.bones.head != -1)
	{
		headBone = cache.bones.head;
		headMin[0] = -0.33f; headMin[1] = -4.50f; headMin[2] = -2.50f;
		headMax[0] =  8.00f; headMax[1] =  4.50f; headMax[2] =  2.50f;
	}

	if (headBone >= 0 && headBone < numBones)
	{
		cache.head.bone = headBone;
		memcpy(cache.head.bbmin, headMin, sizeof(cache.head.bbmin));
		memcpy(cache.head.bbmax, headMax, sizeof(cache.head.bbmax));
		memcpy(cache.head.matrix, bonematrix[headBone], sizeof(cache.head.matrix));

		for (int c = 0; c < 8; c++)
		{
			float lpt[3] = {
				(c & 1) ? headMax[0] : headMin[0],
				(c & 2) ? headMax[1] : headMin[1],
				(c & 4) ? headMax[2] : headMin[2]
			};
			VectorTransform(lpt, cache.head.matrix, cache.head.worldCorners[c]);
		}

		float lCenter[3] = {
			(headMin[0] + headMax[0]) * 0.5f,
			(headMin[1] + headMax[1]) * 0.5f,
			(headMin[2] + headMax[2]) * 0.5f
		};
		VectorTransform(lCenter, cache.head.matrix, cache.head.worldCenter);

		float dx = headMax[0] - headMin[0];
		float dy = headMax[1] - headMin[1];
		float dz = headMax[2] - headMin[2];
		cache.head.radius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
		if (cache.head.radius < 4.0f) cache.head.radius = 6.5f;

		cache.head.valid = true;
	}

	cache.lastCaptureTime = (float)gEngfuncs.GetClientTime();
	cache.captureFrame = g_SkeletonFrameCount;
	cache.valid = true;
	g_BoneCaptureCount++;
	g_Perf.curBonesCaptured++;
}

enum JointIndex
{
	J_HEAD_TOP = 0,
	J_HEAD,
	J_NECK,
	J_SPINE3,
	J_SPINE,
	J_PELVIS,
	J_L_SHOULDER,
	J_L_UPPERARM,
	J_L_ELBOW,
	J_L_HAND,
	J_R_SHOULDER,
	J_R_UPPERARM,
	J_R_ELBOW,
	J_R_HAND,
	J_L_HIP,
	J_L_KNEE,
	J_L_FOOT,
	J_R_HIP,
	J_R_KNEE,
	J_R_FOOT,
	J_COUNT
};

struct ResolvedPlayerJoints
{
	int    frame;
	bool   valid;
	float  rawJoints[J_COUNT][3];
	bool   jointValid[J_COUNT];
	ImVec2 scrJoints[J_COUNT];
	bool   jointScreenValid[J_COUNT];
};
static ResolvedPlayerJoints g_ResolvedJoints[MAX_PLAYERS];

static bool ResolvePlayerJoints(int playerIndex, cl_entity_t* pEnt, const float entOrigin[3],
                                const float camPos[3], const float camFwd[3],
                                int screenW, int screenH, ResolvedPlayerJoints &outJoints)
{
	if (!pEnt || !entOrigin || playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return false;

	if (g_ResolvedJoints[playerIndex].frame == g_SkeletonFrameCount && g_ResolvedJoints[playerIndex].valid)
	{
		outJoints = g_ResolvedJoints[playerIndex];
		return true;
	}

	ResolvedPlayerJoints res;
	memset(&res, 0, sizeof(res));
	res.frame = g_SkeletonFrameCount;

	bool hasRealBones = false;
	float curTime = (float)gEngfuncs.GetClientTime();
	bool isDucking = (pEnt->curstate.usehull == 1);

	// 1. Try real animated studio bones captured directly from engine model rendering
	if (g_PlayerBones[playerIndex].valid &&
	    (curTime - g_PlayerBones[playerIndex].lastCaptureTime) < 1.2f)
	{
		auto &bCache = g_PlayerBones[playerIndex];
		const auto &bm = bCache.bones;

		float delta[3] = { 0.0f, 0.0f, 0.0f };
		if (bCache.captureFrame != g_SkeletonFrameCount && entOrigin)
		{
			delta[0] = entOrigin[0] - bCache.captureOrigin[0];
			delta[1] = entOrigin[1] - bCache.captureOrigin[1];
			delta[2] = entOrigin[2] - bCache.captureOrigin[2];
		}

		auto ExtractBone = [&](int bIdx, float out[3]) -> bool {
			if (bIdx < 0 || bIdx >= 128) return false;
			float wx = bCache.worldPos[bIdx][0] + delta[0];
			float wy = bCache.worldPos[bIdx][1] + delta[1];
			float wz = bCache.worldPos[bIdx][2] + delta[2];

			if (fabsf(wx) < 0.01f && fabsf(wy) < 0.01f && fabsf(wz) < 0.01f) return false;
			if (entOrigin)
			{
				float dx = wx - entOrigin[0];
				float dy = wy - entOrigin[1];
				float dz = wz - entOrigin[2];
				if (dx * dx + dy * dy + dz * dz > (120.0f * 120.0f)) return false;
			}

			out[0] = wx;
			out[1] = wy;
			out[2] = wz;
			return true;
		};

		if (ExtractBone(bm.pelvis, res.rawJoints[J_PELVIS])) res.jointValid[J_PELVIS] = true;
		if (ExtractBone(bm.spine, res.rawJoints[J_SPINE])) res.jointValid[J_SPINE] = true;
		if (ExtractBone(bm.spine3 != -1 ? bm.spine3 : bm.spine, res.rawJoints[J_SPINE3])) res.jointValid[J_SPINE3] = true;
		if (ExtractBone(bm.neck, res.rawJoints[J_NECK])) res.jointValid[J_NECK] = true;
		if (ExtractBone(bm.head, res.rawJoints[J_HEAD])) res.jointValid[J_HEAD] = true;

		// Shoulders and Arms
		if (ExtractBone(bm.l_shoulder != -1 ? bm.l_shoulder : bm.l_upperarm, res.rawJoints[J_L_SHOULDER])) res.jointValid[J_L_SHOULDER] = true;
		if (ExtractBone(bm.l_upperarm, res.rawJoints[J_L_UPPERARM])) res.jointValid[J_L_UPPERARM] = true;
		if (ExtractBone(bm.l_forearm, res.rawJoints[J_L_ELBOW])) res.jointValid[J_L_ELBOW] = true;
		if (ExtractBone(bm.l_hand, res.rawJoints[J_L_HAND])) res.jointValid[J_L_HAND] = true;

		if (ExtractBone(bm.r_shoulder != -1 ? bm.r_shoulder : bm.r_upperarm, res.rawJoints[J_R_SHOULDER])) res.jointValid[J_R_SHOULDER] = true;
		if (ExtractBone(bm.r_upperarm, res.rawJoints[J_R_UPPERARM])) res.jointValid[J_R_UPPERARM] = true;
		if (ExtractBone(bm.r_forearm, res.rawJoints[J_R_ELBOW])) res.jointValid[J_R_ELBOW] = true;
		if (ExtractBone(bm.r_hand, res.rawJoints[J_R_HAND])) res.jointValid[J_R_HAND] = true;

		// Legs
		if (ExtractBone(bm.l_thigh, res.rawJoints[J_L_HIP])) res.jointValid[J_L_HIP] = true;
		if (ExtractBone(bm.l_calf, res.rawJoints[J_L_KNEE])) res.jointValid[J_L_KNEE] = true;
		if (ExtractBone(bm.l_foot, res.rawJoints[J_L_FOOT])) res.jointValid[J_L_FOOT] = true;

		if (ExtractBone(bm.r_thigh, res.rawJoints[J_R_HIP])) res.jointValid[J_R_HIP] = true;
		if (ExtractBone(bm.r_calf, res.rawJoints[J_R_KNEE])) res.jointValid[J_R_KNEE] = true;
		if (ExtractBone(bm.r_foot, res.rawJoints[J_R_FOOT])) res.jointValid[J_R_FOOT] = true;

		// Synthesize Neck if not found
		if (!res.jointValid[J_NECK] && res.jointValid[J_L_SHOULDER] && res.jointValid[J_R_SHOULDER])
		{
			res.rawJoints[J_NECK][0] = 0.5f * (res.rawJoints[J_L_SHOULDER][0] + res.rawJoints[J_R_SHOULDER][0]);
			res.rawJoints[J_NECK][1] = 0.5f * (res.rawJoints[J_L_SHOULDER][1] + res.rawJoints[J_R_SHOULDER][1]);
			res.rawJoints[J_NECK][2] = 0.5f * (res.rawJoints[J_L_SHOULDER][2] + res.rawJoints[J_R_SHOULDER][2]);
			res.jointValid[J_NECK] = true;
		}

		// Synthesize Pelvis if not found
		if (!res.jointValid[J_PELVIS] && res.jointValid[J_L_HIP] && res.jointValid[J_R_HIP])
		{
			res.rawJoints[J_PELVIS][0] = 0.5f * (res.rawJoints[J_L_HIP][0] + res.rawJoints[J_R_HIP][0]);
			res.rawJoints[J_PELVIS][1] = 0.5f * (res.rawJoints[J_L_HIP][1] + res.rawJoints[J_R_HIP][1]);
			res.rawJoints[J_PELVIS][2] = 0.5f * (res.rawJoints[J_L_HIP][2] + res.rawJoints[J_R_HIP][2]) + 4.0f;
			res.jointValid[J_PELVIS] = true;
		}

		// Synthesize Spine3 if not found
		if (!res.jointValid[J_SPINE3] && res.jointValid[J_NECK] && res.jointValid[J_PELVIS])
		{
			res.rawJoints[J_SPINE3][0] = 0.5f * (res.rawJoints[J_NECK][0] + res.rawJoints[J_PELVIS][0]);
			res.rawJoints[J_SPINE3][1] = 0.5f * (res.rawJoints[J_NECK][1] + res.rawJoints[J_PELVIS][1]);
			res.rawJoints[J_SPINE3][2] = 0.5f * (res.rawJoints[J_NECK][2] + res.rawJoints[J_PELVIS][2]);
			res.jointValid[J_SPINE3] = true;
		}

		if (res.jointValid[J_HEAD])
		{
			res.rawJoints[J_HEAD_TOP][0] = res.rawJoints[J_HEAD][0];
			res.rawJoints[J_HEAD_TOP][1] = res.rawJoints[J_HEAD][1];
			res.rawJoints[J_HEAD_TOP][2] = res.rawJoints[J_HEAD][2] + 7.0f;
			res.jointValid[J_HEAD_TOP] = true;
		}
		else if (res.jointValid[J_NECK])
		{
			res.rawJoints[J_HEAD_TOP][0] = res.rawJoints[J_NECK][0];
			res.rawJoints[J_HEAD_TOP][1] = res.rawJoints[J_NECK][1];
			res.rawJoints[J_HEAD_TOP][2] = res.rawJoints[J_NECK][2] + 10.0f;
			res.jointValid[J_HEAD_TOP] = true;
		}

		if (res.jointValid[J_PELVIS] && (res.jointValid[J_NECK] || res.jointValid[J_HEAD]))
		{
			hasRealBones = true;
		}
	}

	// 2. Procedural kinematics fallback
	if (!hasRealBones)
	{
		for (int j = 0; j < J_COUNT; j++)
			res.jointValid[j] = true;

		float entYaw = pEnt->angles[1];
		if (entYaw == 0.0f && pEnt->curstate.angles[1] != 0.0f)
			entYaw = pEnt->curstate.angles[1];

		float rad = entYaw * (3.1415926535f / 180.0f);
		float cosY = cosf(rad);
		float sinY = sinf(rad);
		float fwd[3]   = { cosY, sinY, 0.0f };
		float right[3] = { sinY, -cosY, 0.0f };

		float entPitch = pEnt->angles[0];
		if (entPitch == 0.0f && pEnt->curstate.angles[0] != 0.0f)
			entPitch = pEnt->curstate.angles[0];
		float pitchRad = entPitch * (3.1415926535f / 180.0f);
		float sinP = sinf(pitchRad);
		float cosP = cosf(pitchRad);

		float mdx = pEnt->curstate.origin[0] - pEnt->prevstate.origin[0];
		float mdy = pEnt->curstate.origin[1] - pEnt->prevstate.origin[1];
		float moveDist = sqrtf(mdx * mdx + mdy * mdy);
		// Only animate procedural stride when the entity actually moved between snapshots
		// (gaitsequence is non-zero even for idle stances in CS 1.6 models)
		bool isMoving = (moveDist > 0.15f);

		float ox = entOrigin[0];
		float oy = entOrigin[1];
		float oz = entOrigin[2];

		if (!isDucking)
		{
			res.rawJoints[J_PELVIS][0]     = ox; res.rawJoints[J_PELVIS][1] = oy; res.rawJoints[J_PELVIS][2] = oz - 4.0f;
			res.rawJoints[J_SPINE][0]      = ox; res.rawJoints[J_SPINE][1]  = oy; res.rawJoints[J_SPINE][2]  = oz + 5.0f;
			res.rawJoints[J_SPINE3][0]     = ox; res.rawJoints[J_SPINE3][1] = oy; res.rawJoints[J_SPINE3][2] = oz + 14.0f;

			res.rawJoints[J_L_SHOULDER][0] = ox - right[0] * 8.0f;
			res.rawJoints[J_L_SHOULDER][1] = oy - right[1] * 8.0f;
			res.rawJoints[J_L_SHOULDER][2] = oz + 14.0f;

			res.rawJoints[J_R_SHOULDER][0] = ox + right[0] * 8.0f;
			res.rawJoints[J_R_SHOULDER][1] = oy + right[1] * 8.0f;
			res.rawJoints[J_R_SHOULDER][2] = oz + 14.0f;

			res.rawJoints[J_L_UPPERARM][0] = res.rawJoints[J_L_SHOULDER][0];
			res.rawJoints[J_L_UPPERARM][1] = res.rawJoints[J_L_SHOULDER][1];
			res.rawJoints[J_L_UPPERARM][2] = res.rawJoints[J_L_SHOULDER][2];

			res.rawJoints[J_R_UPPERARM][0] = res.rawJoints[J_R_SHOULDER][0];
			res.rawJoints[J_R_UPPERARM][1] = res.rawJoints[J_R_SHOULDER][1];
			res.rawJoints[J_R_UPPERARM][2] = res.rawJoints[J_R_SHOULDER][2];

			res.rawJoints[J_NECK][0]       = ox;
			res.rawJoints[J_NECK][1]       = oy;
			res.rawJoints[J_NECK][2]       = oz + 14.0f;

			res.rawJoints[J_HEAD][0]       = ox + fwd[0] * (2.0f * cosP);
			res.rawJoints[J_HEAD][1]       = oy + fwd[1] * (2.0f * cosP);
			res.rawJoints[J_HEAD][2]       = oz + 24.0f - sinP * 3.5f;

			res.rawJoints[J_HEAD_TOP][0]   = ox + fwd[0] * (2.0f * cosP);
			res.rawJoints[J_HEAD_TOP][1]   = oy + fwd[1] * (2.0f * cosP);
			res.rawJoints[J_HEAD_TOP][2]   = oz + 32.0f - sinP * 5.0f;

			res.rawJoints[J_L_ELBOW][0]    = res.rawJoints[J_L_SHOULDER][0] + fwd[0] * 5.5f - right[0] * 2.0f;
			res.rawJoints[J_L_ELBOW][1]    = res.rawJoints[J_L_SHOULDER][1] + fwd[1] * 5.5f - right[1] * 2.0f;
			res.rawJoints[J_L_ELBOW][2]    = oz + 4.0f - sinP * 3.5f;

			res.rawJoints[J_L_HAND][0]     = res.rawJoints[J_L_ELBOW][0] + fwd[0] * 8.5f + right[0] * 3.5f;
			res.rawJoints[J_L_HAND][1]     = res.rawJoints[J_L_ELBOW][1] + fwd[1] * 8.5f + right[1] * 3.5f;
			res.rawJoints[J_L_HAND][2]     = oz + 6.0f - sinP * 7.0f;

			res.rawJoints[J_R_ELBOW][0]    = res.rawJoints[J_R_SHOULDER][0] + fwd[0] * 4.5f + right[0] * 1.5f;
			res.rawJoints[J_R_ELBOW][1]    = res.rawJoints[J_R_SHOULDER][1] + fwd[1] * 4.5f + right[1] * 1.5f;
			res.rawJoints[J_R_ELBOW][2]    = oz + 4.5f - sinP * 3.5f;

			res.rawJoints[J_R_HAND][0]     = res.rawJoints[J_R_ELBOW][0] + fwd[0] * 8.5f - right[0] * 2.5f;
			res.rawJoints[J_R_HAND][1]     = res.rawJoints[J_R_ELBOW][1] + fwd[1] * 8.5f - right[1] * 2.5f;
			res.rawJoints[J_R_HAND][2]     = oz + 6.5f - sinP * 7.0f;

			res.rawJoints[J_L_HIP][0]      = res.rawJoints[J_PELVIS][0] - right[0] * 5.5f;
			res.rawJoints[J_L_HIP][1]      = res.rawJoints[J_PELVIS][1] - right[1] * 5.5f;
			res.rawJoints[J_L_HIP][2]      = oz - 6.0f;

			res.rawJoints[J_R_HIP][0]      = res.rawJoints[J_PELVIS][0] + right[0] * 5.5f;
			res.rawJoints[J_R_HIP][1]      = res.rawJoints[J_PELVIS][1] + right[1] * 5.5f;
			res.rawJoints[J_R_HIP][2]      = oz - 6.0f;

			float stride = isMoving ? (sinf(curTime * 12.0f) * 6.0f) : 0.0f;

			res.rawJoints[J_L_KNEE][0]     = res.rawJoints[J_L_HIP][0] + fwd[0] * (1.5f + stride);
			res.rawJoints[J_L_KNEE][1]     = res.rawJoints[J_L_HIP][1] + fwd[1] * (1.5f + stride);
			res.rawJoints[J_L_KNEE][2]     = oz - 20.0f;

			res.rawJoints[J_L_FOOT][0]     = res.rawJoints[J_L_HIP][0] + fwd[0] * stride;
			res.rawJoints[J_L_FOOT][1]     = res.rawJoints[J_L_HIP][1] + fwd[1] * stride;
			res.rawJoints[J_L_FOOT][2]     = oz - 35.0f;

			res.rawJoints[J_R_KNEE][0]     = res.rawJoints[J_R_HIP][0] + fwd[0] * (1.5f - stride);
			res.rawJoints[J_R_KNEE][1]     = res.rawJoints[J_R_HIP][1] + fwd[1] * (1.5f - stride);
			res.rawJoints[J_R_KNEE][2]     = oz - 20.0f;

			res.rawJoints[J_R_FOOT][0]     = res.rawJoints[J_R_HIP][0] - fwd[0] * stride;
			res.rawJoints[J_R_FOOT][1]     = res.rawJoints[J_R_HIP][1] - fwd[1] * stride;
			res.rawJoints[J_R_FOOT][2]     = oz - 35.0f;
		}
		else
		{
			// Ducking squat
			res.rawJoints[J_PELVIS][0]     = ox - fwd[0] * 2.0f; res.rawJoints[J_PELVIS][1] = oy - fwd[1] * 2.0f; res.rawJoints[J_PELVIS][2] = oz - 5.0f;
			res.rawJoints[J_SPINE][0]      = ox; res.rawJoints[J_SPINE][1] = oy; res.rawJoints[J_SPINE][2] = oz + 2.0f;
			res.rawJoints[J_SPINE3][0]     = ox + fwd[0] * 3.5f; res.rawJoints[J_SPINE3][1] = oy + fwd[1] * 3.5f; res.rawJoints[J_SPINE3][2] = oz + 9.5f;

			res.rawJoints[J_L_SHOULDER][0] = res.rawJoints[J_SPINE3][0] - right[0] * 7.5f;
			res.rawJoints[J_L_SHOULDER][1] = res.rawJoints[J_SPINE3][1] - right[1] * 7.5f;
			res.rawJoints[J_L_SHOULDER][2] = oz + 9.5f;

			res.rawJoints[J_R_SHOULDER][0] = res.rawJoints[J_SPINE3][0] + right[0] * 7.5f;
			res.rawJoints[J_R_SHOULDER][1] = res.rawJoints[J_SPINE3][1] + right[1] * 7.5f;
			res.rawJoints[J_R_SHOULDER][2] = oz + 9.5f;

			res.rawJoints[J_L_UPPERARM][0] = res.rawJoints[J_L_SHOULDER][0];
			res.rawJoints[J_L_UPPERARM][1] = res.rawJoints[J_L_SHOULDER][1];
			res.rawJoints[J_L_UPPERARM][2] = res.rawJoints[J_L_SHOULDER][2];

			res.rawJoints[J_R_UPPERARM][0] = res.rawJoints[J_R_SHOULDER][0];
			res.rawJoints[J_R_UPPERARM][1] = res.rawJoints[J_R_SHOULDER][1];
			res.rawJoints[J_R_UPPERARM][2] = res.rawJoints[J_R_SHOULDER][2];

			res.rawJoints[J_NECK][0]       = res.rawJoints[J_SPINE3][0];
			res.rawJoints[J_NECK][1]       = res.rawJoints[J_SPINE3][1];
			res.rawJoints[J_NECK][2]       = oz + 9.5f;

			res.rawJoints[J_HEAD][0]       = res.rawJoints[J_SPINE3][0] + fwd[0] * (2.0f * cosP);
			res.rawJoints[J_HEAD][1]       = res.rawJoints[J_SPINE3][1] + fwd[1] * (2.0f * cosP);
			res.rawJoints[J_HEAD][2]       = oz + 18.0f - sinP * 3.0f;

			res.rawJoints[J_HEAD_TOP][0]   = res.rawJoints[J_SPINE3][0] + fwd[0] * (2.0f * cosP);
			res.rawJoints[J_HEAD_TOP][1]   = res.rawJoints[J_SPINE3][1] + fwd[1] * (2.0f * cosP);
			res.rawJoints[J_HEAD_TOP][2]   = oz + 25.0f - sinP * 4.5f;

			res.rawJoints[J_L_ELBOW][0]    = res.rawJoints[J_L_SHOULDER][0] + fwd[0] * 6.0f;
			res.rawJoints[J_L_ELBOW][1]    = res.rawJoints[J_L_SHOULDER][1] + fwd[1] * 6.0f;
			res.rawJoints[J_L_ELBOW][2]    = oz + 2.5f - sinP * 3.0f;

			res.rawJoints[J_L_HAND][0]     = res.rawJoints[J_L_ELBOW][0] + fwd[0] * 8.0f + right[0] * 3.5f;
			res.rawJoints[J_L_HAND][1]     = res.rawJoints[J_L_ELBOW][1] + fwd[1] * 8.0f + right[1] * 3.5f;
			res.rawJoints[J_L_HAND][2]     = oz + 3.5f - sinP * 6.0f;

			res.rawJoints[J_R_ELBOW][0]    = res.rawJoints[J_R_SHOULDER][0] + fwd[0] * 5.0f;
			res.rawJoints[J_R_ELBOW][1]    = res.rawJoints[J_R_SHOULDER][1] + fwd[1] * 5.0f;
			res.rawJoints[J_R_ELBOW][2]    = oz + 3.0f - sinP * 3.0f;

			res.rawJoints[J_R_HAND][0]     = res.rawJoints[J_R_ELBOW][0] + fwd[0] * 8.0f - right[0] * 2.5f;
			res.rawJoints[J_R_HAND][1]     = res.rawJoints[J_R_ELBOW][1] + fwd[1] * 8.0f - right[1] * 2.5f;
			res.rawJoints[J_R_HAND][2]     = oz + 4.0f - sinP * 6.0f;

			res.rawJoints[J_L_HIP][0]      = res.rawJoints[J_PELVIS][0] - right[0] * 6.0f;
			res.rawJoints[J_L_HIP][1]      = res.rawJoints[J_PELVIS][1] - right[1] * 6.0f;
			res.rawJoints[J_L_HIP][2]      = oz - 6.5f;

			res.rawJoints[J_R_HIP][0]      = res.rawJoints[J_PELVIS][0] + right[0] * 6.0f;
			res.rawJoints[J_R_HIP][1]      = res.rawJoints[J_PELVIS][1] + right[1] * 6.0f;
			res.rawJoints[J_R_HIP][2]      = oz - 6.5f;

			float dStride = isMoving ? (sinf(curTime * 10.0f) * 3.5f) : 0.0f;

			res.rawJoints[J_L_KNEE][0]     = res.rawJoints[J_L_HIP][0] + fwd[0] * (10.0f + dStride);
			res.rawJoints[J_L_KNEE][1]     = res.rawJoints[J_L_HIP][1] + fwd[1] * (10.0f + dStride);
			res.rawJoints[J_L_KNEE][2]     = oz - 10.0f;

			res.rawJoints[J_L_FOOT][0]     = res.rawJoints[J_L_HIP][0] + fwd[0] * (1.5f + dStride);
			res.rawJoints[J_L_FOOT][1]     = res.rawJoints[J_L_HIP][1] + fwd[1] * (1.5f + dStride);
			res.rawJoints[J_L_FOOT][2]     = oz - 17.0f;

			res.rawJoints[J_R_KNEE][0]     = res.rawJoints[J_R_HIP][0] + fwd[0] * (10.0f - dStride);
			res.rawJoints[J_R_KNEE][1]     = res.rawJoints[J_R_HIP][1] + fwd[1] * (10.0f - dStride);
			res.rawJoints[J_R_KNEE][2]     = oz - 10.0f;

			res.rawJoints[J_R_FOOT][0]     = res.rawJoints[J_R_HIP][0] + fwd[0] * (1.5f - dStride);
			res.rawJoints[J_R_FOOT][1]     = res.rawJoints[J_R_HIP][1] + fwd[1] * (1.5f - dStride);
			res.rawJoints[J_R_FOOT][2]     = oz - 17.0f;
		}
	}

	const float nearZ = 6.0f;
	for (int j = 0; j < J_COUNT; j++)
	{
		if (!res.jointValid[j]) continue;
		float dist = (res.rawJoints[j][0] - camPos[0]) * camFwd[0] +
		             (res.rawJoints[j][1] - camPos[1]) * camFwd[1] +
		             (res.rawJoints[j][2] - camPos[2]) * camFwd[2];
		if (dist >= nearZ)
		{
			res.jointScreenValid[j] = WorldToScreen(res.rawJoints[j], res.scrJoints[j].x, res.scrJoints[j].y, screenW, screenH);
		}
	}

	res.valid = true;
	g_ResolvedJoints[playerIndex] = res;
	outJoints = res;
	return true;
}

static void DrawStudioSkeleton_ImGui(ImDrawList* drawList, int playerIndex, cl_entity_t* pEnt, const float entOrigin[3],
                                     const float camPos[3], const float camFwd[3],
                                     float scale, int r, int g, int b, int curAlpha,
                                     int screenW, int screenH)
{
	if (!drawList || !pEnt || !entOrigin)
		return;

	ResolvedPlayerJoints joints;
	if (!ResolvePlayerJoints(playerIndex, pEnt, entOrigin, camPos, camFwd, screenW, screenH, joints))
		return;

	const float nearZ = 10.0f;
	float skelThick = spec_xray_skeleton_thick ? spec_xray_skeleton_thick->value : 1.0f;
	if (skelThick < 0.3f) skelThick = 0.3f;
	float baseThick = skelThick * scale;

	int boneAlpha = curAlpha;
	if (spec_xray_skeleton_alpha && spec_xray_skeleton_alpha->value > 0.0f)
	{
		int baseBoneA = (int)spec_xray_skeleton_alpha->value;
		if (baseBoneA < 10) baseBoneA = 10;
		if (baseBoneA > 255) baseBoneA = 255;
		int overlayMaxAlpha = spec_xray_alpha ? (int)spec_xray_alpha->value : 225;
		if (overlayMaxAlpha < 30) overlayMaxAlpha = 30;
		if (overlayMaxAlpha > 255) overlayMaxAlpha = 255;
		if (curAlpha < overlayMaxAlpha)
			boneAlpha = (baseBoneA * curAlpha) / overlayMaxAlpha;
		else
			boneAlpha = baseBoneA;
	}

	float shadowOffset = (baseThick <= 0.8f) ? 0.6f : (baseThick <= 1.2f ? 0.9f : (baseThick <= 1.8f ? 1.3f : 1.6f));
	int shadowA = (boneAlpha * 150) / 255;
	ImU32 shadowCol = IM_COL32(0, 0, 0, shadowA);
	ImU32 boneCol   = IM_COL32(r, g, b, boneAlpha);

	struct BoneConnection
	{
		int iA, iB;
	};

	static const BoneConnection connections[] = {
		// Head & Neck
		{ J_HEAD_TOP,   J_HEAD },
		{ J_HEAD,       J_NECK },
		// Spine & Torso Core
		{ J_NECK,       J_SPINE3 },
		{ J_SPINE3,     J_SPINE },
		{ J_SPINE,      J_PELVIS },
		// Shoulder Crossbar
		{ J_L_SHOULDER, J_NECK },
		{ J_R_SHOULDER, J_NECK },
		// Left Arm
		{ J_L_SHOULDER, J_L_UPPERARM },
		{ J_L_UPPERARM, J_L_ELBOW },
		{ J_L_ELBOW,    J_L_HAND },
		// Right Arm
		{ J_R_SHOULDER, J_R_UPPERARM },
		{ J_R_UPPERARM, J_R_ELBOW },
		{ J_R_ELBOW,    J_R_HAND },
		// Left Leg
		{ J_PELVIS,     J_L_HIP },
		{ J_L_HIP,      J_L_KNEE },
		{ J_L_KNEE,     J_L_FOOT },
		// Right Leg
		{ J_PELVIS,     J_R_HIP },
		{ J_R_HIP,      J_R_KNEE },
		{ J_R_KNEE,     J_R_FOOT },
	};
	static const int numConnections = sizeof(connections) / sizeof(connections[0]);

	for (int c = 0; c < numConnections; c++)
	{
		int iA = connections[c].iA;
		int iB = connections[c].iB;

		if (!joints.jointValid[iA] || !joints.jointValid[iB])
			continue;

		float dSq = (joints.rawJoints[iA][0] - joints.rawJoints[iB][0]) * (joints.rawJoints[iA][0] - joints.rawJoints[iB][0]) +
		            (joints.rawJoints[iA][1] - joints.rawJoints[iB][1]) * (joints.rawJoints[iA][1] - joints.rawJoints[iB][1]) +
		            (joints.rawJoints[iA][2] - joints.rawJoints[iB][2]) * (joints.rawJoints[iA][2] - joints.rawJoints[iB][2]);
		if (dSq < 0.25f)
			continue;

		if (joints.jointScreenValid[iA] && joints.jointScreenValid[iB])
		{
			drawList->AddLine(joints.scrJoints[iA], joints.scrJoints[iB], shadowCol, baseThick + shadowOffset);
			drawList->AddLine(joints.scrJoints[iA], joints.scrJoints[iB], boneCol, baseThick);
		}
		else
		{
			float distA = (joints.rawJoints[iA][0] - camPos[0]) * camFwd[0] + (joints.rawJoints[iA][1] - camPos[1]) * camFwd[1] + (joints.rawJoints[iA][2] - camPos[2]) * camFwd[2];
			float distB = (joints.rawJoints[iB][0] - camPos[0]) * camFwd[0] + (joints.rawJoints[iB][1] - camPos[1]) * camFwd[1] + (joints.rawJoints[iB][2] - camPos[2]) * camFwd[2];

			if (distA < nearZ && distB < nearZ)
				continue;

			float pA[3], pB[3];
			memcpy(pA, joints.rawJoints[iA], sizeof(pA));
			memcpy(pB, joints.rawJoints[iB], sizeof(pB));

			if (distA < nearZ && distB >= nearZ)
			{
				float t = (nearZ - distA) / (distB - distA);
				for (int k = 0; k < 3; k++) pA[k] = pA[k] + t * (pB[k] - pA[k]);
			}
			else if (distB < nearZ && distA >= nearZ)
			{
				float t = (nearZ - distB) / (distA - distB);
				for (int k = 0; k < 3; k++) pB[k] = pB[k] + t * (pA[k] - pB[k]);
			}

			float sx1, sy1, sx2, sy2;
			if (WorldToScreen(pA, sx1, sy1, screenW, screenH) && WorldToScreen(pB, sx2, sy2, screenW, screenH))
			{
				drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), shadowCol, baseThick + shadowOffset);
				drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), boneCol, baseThick);
			}
		}
	}

	if (!joints.jointValid[J_HEAD] && joints.jointValid[J_HEAD_TOP] && joints.jointValid[J_NECK])
	{
		if (joints.jointScreenValid[J_HEAD_TOP] && joints.jointScreenValid[J_NECK])
		{
			drawList->AddLine(joints.scrJoints[J_HEAD_TOP], joints.scrJoints[J_NECK], shadowCol, baseThick + shadowOffset);
			drawList->AddLine(joints.scrJoints[J_HEAD_TOP], joints.scrJoints[J_NECK], boneCol, baseThick);
		}
		else
		{
			float distA = (joints.rawJoints[J_HEAD_TOP][0] - camPos[0]) * camFwd[0] + (joints.rawJoints[J_HEAD_TOP][1] - camPos[1]) * camFwd[1] + (joints.rawJoints[J_HEAD_TOP][2] - camPos[2]) * camFwd[2];
			float distB = (joints.rawJoints[J_NECK][0] - camPos[0]) * camFwd[0] + (joints.rawJoints[J_NECK][1] - camPos[1]) * camFwd[1] + (joints.rawJoints[J_NECK][2] - camPos[2]) * camFwd[2];

			if (distA >= nearZ || distB >= nearZ)
			{
				float pA[3], pB[3];
				memcpy(pA, joints.rawJoints[J_HEAD_TOP], sizeof(pA));
				memcpy(pB, joints.rawJoints[J_NECK], sizeof(pB));

				if (distA < nearZ)
				{
					float t = (nearZ - distA) / (distB - distA);
					for (int k = 0; k < 3; k++) pA[k] = pA[k] + t * (pB[k] - pA[k]);
				}
				else if (distB < nearZ)
				{
					float t = (nearZ - distB) / (distA - distB);
					for (int k = 0; k < 3; k++) pB[k] = pB[k] + t * (pA[k] - pB[k]);
				}

				float sx1, sy1, sx2, sy2;
				if (WorldToScreen(pA, sx1, sy1, screenW, screenH) && WorldToScreen(pB, sx2, sy2, screenW, screenH))
				{
					drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), shadowCol, baseThick + shadowOffset);
					drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), boneCol, baseThick);
				}
			}
		}
	}
}


// ----------------------------------------------------------------------------
// Tournament Head Highlighting (Anatomical 3D Hitbox, Volumetric Glow & Aura)
// ----------------------------------------------------------------------------
static void DrawHeadHighlight_ImGui(ImDrawList* drawList, int playerIndex, cl_entity_t* pEnt,
                                   const float entOrigin[3], const float camPos[3], const float camFwd[3],
                                   float scale, int r, int g, int b, int curAlpha,
                                   int screenW, int screenH, int headMode,
                                   bool customColor, int chr, int chg, int chb, float frameThick)
{
	if (headMode <= 0 || !drawList || !pEnt || !entOrigin)
		return;

	if (customColor)
	{
		r = chr;
		g = chg;
		b = chb;
	}

	float headCenter[3] = { 0 };
	float headCorners[8][3] = { 0 };
	float headRadius = 6.5f;
	bool  hasRealHead = false;
	float curTime = (float)gEngfuncs.GetClientTime();

	// 1. Try real animated studio head hitbox captured directly from engine model rendering
	if (playerIndex >= 1 && playerIndex < MAX_PLAYERS &&
	    g_PlayerBones[playerIndex].head.valid &&
	    (curTime - g_PlayerBones[playerIndex].lastCaptureTime) < 1.2f)
	{
		const auto &bCache = g_PlayerBones[playerIndex];
		float delta[3] = { 0.0f, 0.0f, 0.0f };
		if (bCache.captureFrame != g_SkeletonFrameCount && entOrigin)
		{
			delta[0] = entOrigin[0] - bCache.captureOrigin[0];
			delta[1] = entOrigin[1] - bCache.captureOrigin[1];
			delta[2] = entOrigin[2] - bCache.captureOrigin[2];
		}

		float candHeadCenter[3];
		candHeadCenter[0] = bCache.head.worldCenter[0] + delta[0];
		candHeadCenter[1] = bCache.head.worldCenter[1] + delta[1];
		candHeadCenter[2] = bCache.head.worldCenter[2] + delta[2];

		float hdx = candHeadCenter[0] - entOrigin[0];
		float hdy = candHeadCenter[1] - entOrigin[1];
		float hdz = candHeadCenter[2] - entOrigin[2];
		if (hdx * hdx + hdy * hdy <= (40.0f * 40.0f) && hdz >= -15.0f && hdz <= 55.0f)
		{
			headCenter[0] = candHeadCenter[0];
			headCenter[1] = candHeadCenter[1];
			headCenter[2] = candHeadCenter[2];

			for (int c = 0; c < 8; c++)
			{
				headCorners[c][0] = bCache.head.worldCorners[c][0] + delta[0];
				headCorners[c][1] = bCache.head.worldCorners[c][1] + delta[1];
				headCorners[c][2] = bCache.head.worldCorners[c][2] + delta[2];
			}

			headRadius = bCache.head.radius;
			hasRealHead = true;
		}
	}
	else
	{
		// 2. Procedural kinematics fallback
		bool isDucking = (pEnt->curstate.usehull == 1);
		float entYaw = pEnt->angles[1];
		if (entYaw == 0.0f && pEnt->curstate.angles[1] != 0.0f)
			entYaw = pEnt->curstate.angles[1];

		float rad = entYaw * (3.1415926535f / 180.0f);
		float cosY = cosf(rad);
		float sinY = sinf(rad);
		float fwd[3]   = { cosY, sinY, 0.0f };
		float right[3] = { sinY, -cosY, 0.0f };

		headCenter[0] = entOrigin[0] + fwd[0] * 2.0f;
		headCenter[1] = entOrigin[1] + fwd[1] * 2.0f;
		headCenter[2] = entOrigin[2] + (isDucking ? 18.0f : 25.0f);

		float xHalf = 4.2f, yHalf = 4.5f, zHalf = 3.8f;
		for (int c = 0; c < 8; c++)
		{
			float lx = (c & 1) ? xHalf : -xHalf;
			float ly = (c & 2) ? yHalf : -yHalf;
			float lz = (c & 4) ? zHalf : -zHalf;
			headCorners[c][0] = headCenter[0] + fwd[0] * lx + right[0] * ly;
			headCorners[c][1] = headCenter[1] + fwd[1] * lx + right[1] * ly;
			headCorners[c][2] = headCenter[2] + lz;
		}
		headRadius = 6.2f;
	}

	const float nearZ = 6.0f;
	float headEdgeThick = (frameThick > 0.0f ? frameThick * 0.85f : 1.1f) * scale;
	if (headEdgeThick < 0.5f) headEdgeThick = 0.5f;
	float headShadowOff = (headEdgeThick <= 0.8f) ? 0.6f : (headEdgeThick <= 1.2f ? 0.9f : 1.2f);

	// 3D Oriented Bounding Box Faces (Volumetric Glow) & Wireframe Edges
	if (headMode == 1 || headMode == 2)
	{
		// Pre-project the 8 head hitbox corners once
		ImVec2 scrCorners[8];
		bool cornerValid[8] = { false };
		for (int c = 0; c < 8; c++)
		{
			float dist = (headCorners[c][0] - camPos[0]) * camFwd[0] +
			             (headCorners[c][1] - camPos[1]) * camFwd[1] +
			             (headCorners[c][2] - camPos[2]) * camFwd[2];
			if (dist >= nearZ)
			{
				cornerValid[c] = WorldToScreen(headCorners[c], scrCorners[c].x, scrCorners[c].y, screenW, screenH);
			}
		}

		// 6 polygonal faces with subtle translucent team/common color fill
		static const int faces[6][4] = {
			{ 0, 1, 3, 2 }, // Bottom (Z min)
			{ 4, 5, 7, 6 }, // Top (Z max)
			{ 0, 1, 5, 4 }, // Front (Y min)
			{ 2, 3, 7, 6 }, // Back (Y max)
			{ 0, 2, 6, 4 }, // Left (X min)
			{ 1, 3, 7, 5 }  // Right (X max)
		};

		ImU32 faceColor = IM_COL32(r, g, b, (curAlpha * 35) / 255);

		for (int f = 0; f < 6; f++)
		{
			int i0 = faces[f][0], i1 = faces[f][1], i2 = faces[f][2], i3 = faces[f][3];
			if (cornerValid[i0] && cornerValid[i1] && cornerValid[i2] && cornerValid[i3])
			{
				ImVec2 quadPts[4] = { scrCorners[i0], scrCorners[i1], scrCorners[i2], scrCorners[i3] };
				drawList->AddConvexPolyFilled(quadPts, 4, faceColor);
			}
		}

		// 12 edges with dual-pass (contrast shadow + colored anti-aliased line)
		static const int edges[12][2] = {
			{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 }, // Bottom loop
			{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 }, // Top loop
			{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }  // Vertical pillars
		};

		for (int e = 0; e < 12; e++)
		{
			int i1 = edges[e][0];
			int i2 = edges[e][1];

			if (cornerValid[i1] && cornerValid[i2])
			{
				drawList->AddLine(scrCorners[i1], scrCorners[i2], IM_COL32(0, 0, 0, (curAlpha * 180) / 255), headEdgeThick + headShadowOff);
				drawList->AddLine(scrCorners[i1], scrCorners[i2], IM_COL32(r, g, b, curAlpha), headEdgeThick);
			}
			else
			{
				float pA[3], pB[3];
				memcpy(pA, headCorners[i1], sizeof(pA));
				memcpy(pB, headCorners[i2], sizeof(pB));

				float distA = (pA[0] - camPos[0]) * camFwd[0] + (pA[1] - camPos[1]) * camFwd[1] + (pA[2] - camPos[2]) * camFwd[2];
				float distB = (pB[0] - camPos[0]) * camFwd[0] + (pB[1] - camPos[1]) * camFwd[1] + (pB[2] - camPos[2]) * camFwd[2];

				if (distA < nearZ && distB < nearZ)
					continue;

				if (distA < nearZ && distB >= nearZ)
				{
					float t = (nearZ - distA) / (distB - distA);
					for (int k = 0; k < 3; k++) pA[k] = pA[k] + t * (pB[k] - pA[k]);
				}
				else if (distB < nearZ && distA >= nearZ)
				{
					float t = (nearZ - distB) / (distA - distB);
					for (int k = 0; k < 3; k++) pB[k] = pB[k] + t * (pA[k] - pB[k]);
				}

				float sx1, sy1, sx2, sy2;
				if (WorldToScreen(pA, sx1, sy1, screenW, screenH) && WorldToScreen(pB, sx2, sy2, screenW, screenH))
				{
					drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(0, 0, 0, (curAlpha * 180) / 255), headEdgeThick + headShadowOff);
					drawList->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(r, g, b, curAlpha), headEdgeThick);
				}
			}
		}
	}

	// Perspective-Scaled Head Aura & Precision Marker
	if (headMode == 1 || headMode == 3 || headMode == 4)
	{
		float distCenter = (headCenter[0] - camPos[0]) * camFwd[0] +
		                   (headCenter[1] - camPos[1]) * camFwd[1] +
		                   (headCenter[2] - camPos[2]) * camFwd[2];

		if (distCenter >= nearZ)
		{
			float scX, scY;
			if (WorldToScreen(headCenter, scX, scY, screenW, screenH))
			{
				float ptUp[3] = { headCenter[0], headCenter[1], headCenter[2] + headRadius };
				float scUpX, scUpY;
				float screenR = 6.0f * scale;
				if (WorldToScreen(ptUp, scUpX, scUpY, screenW, screenH))
				{
					screenR = fabsf(scUpY - scY);
				}
				if (screenR < 3.5f * scale) screenR = 3.5f * scale;
				if (screenR > 75.0f * scale) screenR = 75.0f * scale;

				if (headMode == 1 || headMode == 3)
				{
					// Layer 1: Outer soft ambient glow
					drawList->AddCircleFilled(ImVec2(scX, scY), screenR * 1.35f, IM_COL32(r, g, b, (curAlpha * 35) / 255), 20);
					// Layer 2: Mid-intensity aura
					drawList->AddCircleFilled(ImVec2(scX, scY), screenR * 0.90f, IM_COL32(r, g, b, (curAlpha * 55) / 255), 20);
					// Layer 3: Vibrant tournament ring with shadow
					drawList->AddCircle(ImVec2(scX, scY), screenR + 1.0f, IM_COL32(0, 0, 0, (curAlpha * 170) / 255), 20, headEdgeThick + headShadowOff);
					drawList->AddCircle(ImVec2(scX, scY), screenR, IM_COL32(r, g, b, curAlpha), 20, headEdgeThick);
					// Layer 4: Precision center pip
					drawList->AddCircleFilled(ImVec2(scX, scY), 2.0f * scale, IM_COL32(0, 0, 0, (curAlpha * 200) / 255));
					drawList->AddCircleFilled(ImVec2(scX, scY), 1.3f * scale, IM_COL32(255, 255, 255, curAlpha));
				}
				else if (headMode == 4)
				{
					// CS2 Precision Dot & ring
					float pipR = 3.8f * scale;
					drawList->AddCircle(ImVec2(scX, scY), pipR + 1.0f, IM_COL32(0, 0, 0, (curAlpha * 190) / 255), 16, headEdgeThick + headShadowOff);
					drawList->AddCircle(ImVec2(scX, scY), pipR, IM_COL32(r, g, b, curAlpha), 16, headEdgeThick);
					drawList->AddCircleFilled(ImVec2(scX, scY), 1.6f * scale, IM_COL32(255, 255, 255, curAlpha));
				}
			}
		}
	}
}

void SpecXRay_DrawEnemyGlow_Aura(ImDrawList* drawList, int playerIndex, struct cl_entity_s *pEnt,
                                 const float entOrigin[3], const float camPos[3], const float camFwd[3],
                                 float screenW, float screenH, float scale,
                                 int r, int g, int b, int curAlpha,
                                 float boxX, float boxY, float boxW, float boxH)
{
	(void)boxX; (void)boxY; (void)boxW;
	if (!drawList || !pEnt || !entOrigin || playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return;

	ResolvedPlayerJoints joints;
	if (!ResolvePlayerJoints(playerIndex, pEnt, entOrigin, camPos, camFwd, (int)screenW, (int)screenH, joints))
		return;

	int gStyle = (spec_xray_glow_style) ? (int)spec_xray_glow_style->value : GLOW_STYLE_FULL;
	float power = (spec_xray_glow_power) ? spec_xray_glow_power->value : 2.0f;
	if (power < 0.5f) power = 0.5f;
	if (power > 5.0f) power = 5.0f;

	float alphaFrac = (float)curAlpha / 255.0f;

	// Fill alpha: scales with glow power (0.12 - 0.44) and distance fade
	float fillAlphaFrac = (0.12f + (power / 5.0f) * 0.32f) * alphaFrac;
	int fillA = (int)(fillAlphaFrac * 255.0f);
	if (fillA < 12) fillA = 12;
	if (fillA > 255) fillA = 255;

	// Soft bloom outer halo alpha: subtle radiant glow
	int bloomA = (int)(fillA * 0.38f);
	if (bloomA < 4) bloomA = 4;

	// Wireframe Shell line alpha: radiant contour outline
	float shellAlphaFrac = (0.35f + (power / 5.0f) * 0.52f) * alphaFrac;
	int shellA = (int)(shellAlphaFrac * 255.0f);
	if (shellA < 20) shellA = 20;
	if (shellA > 255) shellA = 255;

	// Characteristic pixel scale from box height
	float unitPx = (boxH > 0.0f) ? (boxH / 72.0f) : (scale * 2.0f);
	if (unitPx < 0.28f) unitPx = 0.28f;

	float armThick   = 6.2f * unitPx;
	float legThick   = 8.0f * unitPx;
	float torsoThick = 15.0f * unitPx;
	float headRadius = 6.2f * unitPx;

	if (armThick < 2.0f * scale)   armThick = 2.0f * scale;
	if (legThick < 2.5f * scale)   legThick = 2.5f * scale;
	if (torsoThick < 4.5f * scale) torsoThick = 4.5f * scale;
	if (headRadius < 3.0f * scale) headRadius = 3.0f * scale;
	if (headRadius > 65.0f * scale) headRadius = 65.0f * scale;

	const float nearZ = 6.0f;

	auto GetClippedSegment = [&](int jA, int jB, ImVec2 &ptA, ImVec2 &ptB) -> bool {
		if (!joints.jointValid[jA] || !joints.jointValid[jB])
			return false;

		if (joints.jointScreenValid[jA] && joints.jointScreenValid[jB])
		{
			ptA = joints.scrJoints[jA];
			ptB = joints.scrJoints[jB];
			return true;
		}

		float distA = (joints.rawJoints[jA][0] - camPos[0]) * camFwd[0] +
		             (joints.rawJoints[jA][1] - camPos[1]) * camFwd[1] +
		             (joints.rawJoints[jA][2] - camPos[2]) * camFwd[2];
		float distB = (joints.rawJoints[jB][0] - camPos[0]) * camFwd[0] +
		             (joints.rawJoints[jB][1] - camPos[1]) * camFwd[1] +
		             (joints.rawJoints[jB][2] - camPos[2]) * camFwd[2];

		if (distA < nearZ && distB < nearZ)
			return false;

		float pA[3], pB[3];
		memcpy(pA, joints.rawJoints[jA], sizeof(pA));
		memcpy(pB, joints.rawJoints[jB], sizeof(pB));

		if (distA < nearZ && distB >= nearZ)
		{
			float t = (nearZ - distA) / (distB - distA);
			for (int k = 0; k < 3; k++) pA[k] = pA[k] + t * (pB[k] - pA[k]);
		}
		else if (distB < nearZ && distA >= nearZ)
		{
			float t = (nearZ - distB) / (distA - distB);
			for (int k = 0; k < 3; k++) pB[k] = pB[k] + t * (pA[k] - pB[k]);
		}

		float sx1, sy1, sx2, sy2;
		if (WorldToScreen(pA, sx1, sy1, (int)screenW, (int)screenH) &&
		    WorldToScreen(pB, sx2, sy2, (int)screenW, (int)screenH))
		{
			ptA = ImVec2(sx1, sy1);
			ptB = ImVec2(sx2, sy2);
			return true;
		}
		return false;
	};

	struct GlowSegment
	{
		int jA, jB;
		float thick;
	};

	const GlowSegment segments[] = {
		// Spine & Torso Core
		{ J_NECK,       J_SPINE3,    torsoThick * 0.9f },
		{ J_SPINE3,     J_SPINE,     torsoThick },
		{ J_SPINE,      J_PELVIS,    torsoThick * 0.95f },
		// Left Arm
		{ J_L_SHOULDER, J_L_ELBOW,   armThick },
		{ J_L_ELBOW,    J_L_HAND,    armThick * 0.85f },
		// Right Arm
		{ J_R_SHOULDER, J_R_ELBOW,   armThick },
		{ J_R_ELBOW,    J_R_HAND,    armThick * 0.85f },
		// Left Leg
		{ J_L_HIP,      J_L_KNEE,    legThick },
		{ J_L_KNEE,     J_L_FOOT,    legThick * 0.85f },
		// Right Leg
		{ J_R_HIP,      J_R_KNEE,    legThick },
		{ J_R_KNEE,     J_R_FOOT,    legThick * 0.85f },
		// Neck to Head
		{ J_NECK,       J_HEAD,      armThick * 0.9f }
	};
	const int numSegments = sizeof(segments) / sizeof(segments[0]);

	// Head Center Point
	ImVec2 headPt(0, 0);
	bool hasHeadPt = false;
	if (joints.jointScreenValid[J_HEAD])
	{
		headPt = joints.scrJoints[J_HEAD];
		hasHeadPt = true;
	}
	else if (joints.jointValid[J_HEAD])
	{
		float dist = (joints.rawJoints[J_HEAD][0] - camPos[0]) * camFwd[0] +
		             (joints.rawJoints[J_HEAD][1] - camPos[1]) * camFwd[1] +
		             (joints.rawJoints[J_HEAD][2] - camPos[2]) * camFwd[2];
		if (dist >= nearZ)
		{
			hasHeadPt = WorldToScreen(joints.rawJoints[J_HEAD], headPt.x, headPt.y, (int)screenW, (int)screenH);
		}
	}

	// Torso Quad Points (L_SHOULDER, R_SHOULDER, R_HIP, L_HIP)
	ImVec2 sL, sR, hR, hL;
	bool hasTorsoQuad = false;
	if (joints.jointScreenValid[J_L_SHOULDER] && joints.jointScreenValid[J_R_SHOULDER] &&
	    joints.jointScreenValid[J_R_HIP] && joints.jointScreenValid[J_L_HIP])
	{
		sL = joints.scrJoints[J_L_SHOULDER];
		sR = joints.scrJoints[J_R_SHOULDER];
		hR = joints.scrJoints[J_R_HIP];
		hL = joints.scrJoints[J_L_HIP];
		hasTorsoQuad = true;
	}

	// =========================================================================
	// PASS 1: Volumetric Silhouette / Chams / Body Aura (GLOW_STYLE_FULL or GLOW_STYLE_BODY)
	// =========================================================================
	if (gStyle == GLOW_STYLE_FULL || gStyle == GLOW_STYLE_BODY)
	{
		ImU32 colBloom = IM_COL32(r, g, b, bloomA);
		ImU32 colFill  = IM_COL32(r, g, b, fillA);

		// 1. Soft Outer Bloom Aura Halo
		for (int s = 0; s < numSegments; s++)
		{
			ImVec2 pA, pB;
			if (GetClippedSegment(segments[s].jA, segments[s].jB, pA, pB))
			{
				drawList->AddLine(pA, pB, colBloom, segments[s].thick * 1.75f);
			}
		}
		if (hasTorsoQuad)
		{
			ImVec2 tPts[4] = { sL, sR, hR, hL };
			drawList->AddConvexPolyFilled(tPts, 4, colBloom);
		}
		if (hasHeadPt)
		{
			drawList->AddCircleFilled(headPt, headRadius * 1.55f, colBloom, 22);
		}

		// 2. Inner Volumetric Silhouette (Solid Chams Fill)
		if (hasTorsoQuad)
		{
			ImVec2 tPts[4] = { sL, sR, hR, hL };
			drawList->AddConvexPolyFilled(tPts, 4, colFill);
		}
		for (int s = 0; s < numSegments; s++)
		{
			ImVec2 pA, pB;
			if (GetClippedSegment(segments[s].jA, segments[s].jB, pA, pB))
			{
				drawList->AddLine(pA, pB, colFill, segments[s].thick);
			}
		}
		if (hasHeadPt)
		{
			drawList->AddCircleFilled(headPt, headRadius, colFill, 22);
		}
	}

	// =========================================================================
	// PASS 2: 3D Wireframe Model Shell / Outline (GLOW_STYLE_FULL or GLOW_STYLE_SHELL)
	// =========================================================================
	if (gStyle == GLOW_STYLE_FULL || gStyle == GLOW_STYLE_SHELL)
	{
		float lineThick = (1.1f + power * 0.35f) * scale;
		if (lineThick < 0.6f) lineThick = 0.6f;
		float shadowOffset = (lineThick <= 1.0f) ? 0.7f : (lineThick <= 1.5f ? 1.0f : 1.4f);

		int shadowA = (shellA * 150) / 255;
		ImU32 shadowCol = IM_COL32(0, 0, 0, shadowA);
		ImU32 shellCol  = IM_COL32(r, g, b, shellA);

		auto DrawShellLine = [&](const ImVec2 &p1, const ImVec2 &p2, float th) {
			drawList->AddLine(p1, p2, shadowCol, th + shadowOffset);
			drawList->AddLine(p1, p2, shellCol, th);
		};

		// 1. Limb Capsule Shells: Contour edge lines, joint rings, and cross-lattice
		for (int s = 0; s < numSegments; s++)
		{
			// Skip neck segment in wireframe if torso quad / head already covers it
			if (segments[s].jA == J_NECK && segments[s].jB == J_HEAD && hasHeadPt)
				continue;

			ImVec2 pA, pB;
			if (GetClippedSegment(segments[s].jA, segments[s].jB, pA, pB))
			{
				float dx = pB.x - pA.x;
				float dy = pB.y - pA.y;
				float len = sqrtf(dx * dx + dy * dy);
				if (len < 1.0f) continue;

				float halfW = segments[s].thick * 0.5f;
				float nx = (-dy / len) * halfW;
				float ny = (dx / len) * halfW;

				ImVec2 aLeft(pA.x + nx, pA.y + ny);
				ImVec2 aRight(pA.x - nx, pA.y - ny);
				ImVec2 bLeft(pB.x + nx, pB.y + ny);
				ImVec2 bRight(pB.x - nx, pB.y - ny);

				// Outer contour edge lines
				DrawShellLine(aLeft, bLeft, lineThick);
				DrawShellLine(aRight, bRight, lineThick);

				// Joint end cap bands
				DrawShellLine(aLeft, aRight, lineThick * 0.85f);
				DrawShellLine(bLeft, bRight, lineThick * 0.85f);

				// Midpoint ring & diagonal lattice for authentic 3D wireframe mesh look
				if (len > 12.0f * scale)
				{
					ImVec2 midA((pA.x + pB.x) * 0.5f + nx * 0.95f, (pA.y + pB.y) * 0.5f + ny * 0.95f);
					ImVec2 midB((pA.x + pB.x) * 0.5f - nx * 0.95f, (pA.y + pB.y) * 0.5f - ny * 0.95f);
					DrawShellLine(midA, midB, lineThick * 0.75f);

					// Diagonal lattice
					DrawShellLine(aLeft, midB, lineThick * 0.65f);
					DrawShellLine(midA, bRight, lineThick * 0.65f);
				}
			}
		}

		// 2. Torso Wireframe Shell
		if (hasTorsoQuad)
		{
			// Perimeter contour
			DrawShellLine(sL, sR, lineThick);
			DrawShellLine(sR, hR, lineThick);
			DrawShellLine(hR, hL, lineThick);
			DrawShellLine(hL, sL, lineThick);

			// Diagonal internal cross-bracing
			DrawShellLine(sL, hR, lineThick * 0.75f);
			DrawShellLine(sR, hL, lineThick * 0.75f);

			// Mid-waist ring
			ImVec2 midL((sL.x + hL.x) * 0.5f, (sL.y + hL.y) * 0.5f);
			ImVec2 midR((sR.x + hR.x) * 0.5f, (sR.y + hR.y) * 0.5f);
			DrawShellLine(midL, midR, lineThick * 0.85f);
		}

		// 3. Head Wireframe Shell
		if (hasHeadPt)
		{
			// Outer contour ring
			drawList->AddCircle(headPt, headRadius + 1.0f, shadowCol, 22, lineThick + shadowOffset);
			drawList->AddCircle(headPt, headRadius, shellCol, 22, lineThick);

			// Cross axes (latitude & longitude wireframe)
			ImVec2 latA(headPt.x - headRadius * 0.95f, headPt.y);
			ImVec2 latB(headPt.x + headRadius * 0.95f, headPt.y);
			DrawShellLine(latA, latB, lineThick * 0.75f);

			ImVec2 lonA(headPt.x, headPt.y - headRadius * 0.95f);
			ImVec2 lonB(headPt.x, headPt.y + headRadius * 0.95f);
			DrawShellLine(lonA, lonB, lineThick * 0.75f);
		}
	}
}


void SpecXRay_Redraw(float time, int intermission)
{
	if (intermission != 0)
		return;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (!pLocal || pLocal->index <= 0)
		return;

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);
	int screenW = scrinfo.iWidth;
	int screenH = scrinfo.iHeight;
	if (screenW <= 0 || screenH <= 0)
		return;

	// Toast notification
	float curClientTime = (float)gEngfuncs.GetClientTime();
	if (g_flToastTime > curClientTime && g_szToastMsg[0])
	{
		float remaining = g_flToastTime - curClientTime;
		float alphaFactor = 1.0f;
		if (remaining < 0.5f)
			alphaFactor = remaining / 0.5f;

		int aBox = (int)(235.0f * alphaFactor);
		int aBorder = (int)(240.0f * alphaFactor);
		if (aBox < 0) aBox = 0;
		if (aBorder < 0) aBorder = 0;

		int toastW = 260;
		int toastH = 32;
		int toastX = (screenW - toastW) / 2;
		int toastY = 36;

		glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TRANSFORM_BIT | GL_CURRENT_BIT);
		glDisable(GL_DEPTH_TEST);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		glOrtho(0, screenW, screenH, 0, -1, 1);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadIdentity();

		glDisable(GL_TEXTURE_2D);
		DrawFilledRect((float)toastX, (float)toastY, (float)toastW, (float)toastH, 14, 18, 26, aBox);
		DrawOutlinedRect((float)toastX, (float)toastY, (float)toastW, (float)toastH, 1.5f, 0, 180, 255, aBorder);

		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPopMatrix();

		glEnable(GL_TEXTURE_2D);
		gEngfuncs.pfnDrawSetTextColor(0.1f * alphaFactor, 0.85f * alphaFactor, 1.0f * alphaFactor);
		int textLen = 0, textH = 0;
		gEngfuncs.pfnDrawConsoleStringLen(g_szToastMsg, &textLen, &textH);
		int textX = toastX + (toastW - textLen) / 2;
		int textY = toastY + (toastH - textH) / 2;
		gEngfuncs.pfnDrawConsoleString(textX, textY, g_szToastMsg);
		glPopAttrib();
	}
	else if (g_flToastTime <= curClientTime)
	{
		g_szToastMsg[0] = '\0';
	}

	// Sync PVS unblocker (mp.dll patch + listen-server AMXX cvar) on state change ONLY for normal X-Ray
	// (Kill-Pulse & VIP Bounty use selective server-side caster_pvs_set_pulse / caster_pvs_set_bounty natives)
	bool bWantPvs = (spec_xray && spec_xray->value > 0.0f) && (!spec_xray_unblock_pvs || spec_xray_unblock_pvs->value > 0.0f);
	int wantPvsState = bWantPvs ? 1 : 0;
	if (wantPvsState != s_iLastSyncedPvs)
	{
		s_iLastSyncedPvs = wantPvsState;
		SpecXRay_ApplyPvsPatch(bWantPvs);
		cvar_t *pCasterPvs = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("caster_pvs_unblock") : NULL;
		if (pCasterPvs)
		{
			gEngfuncs.Cvar_SetValue("caster_pvs_unblock", bWantPvs ? 2.0f : 0.0f);
		}
	}
}

void SpecXRay_RenderInGameHUD(ImDrawList* drawList, int screenW, int screenH, float scale, ImFont* pFontSmall, ImFont* pFontBoldSmall)
{
	if (!drawList)
		return;

	if (SpecXRay_IsEndScreenActive())
		return;

	// Render Zeus x27 Tag HUD (role pill, 6.0s stun bar, 3.0s reload/range bar, mini world stun bar)
	ZeusFX_RenderHUD(drawList, screenW, screenH, scale, pFontSmall, pFontBoldSmall);

	bool bLocalDead     = SpecXRay_IsLocalPlayerDead();
	bool bNormalXRay    = !bLocalDead && (spec_xray && spec_xray->value > 0.0f);
	bool bPulseActive   = !bLocalDead && SpecXRay_IsKillPulseActive();
	bool bBountyActive  = !bLocalDead && SpecXRay_IsBountyActive();
	bool bEscaBoxActive = !bLocalDead && SpecXRay_IsEscaBoxActive();
	bool bXRayActive    = bNormalXRay || bPulseActive || bBountyActive || bEscaBoxActive;
	bool bTPActive      = SpecXRay_IsThirdPersonActive();
	bool bRetakeC4      = SpecXRay_IsRetakeC4Active();
	if (!bXRayActive && !bTPActive && !bRetakeC4)
		return;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (!pLocal || pLocal->index <= 0)
	{
		return;
	}

	// Render Third-Person 3D Laser Sight & Convergence Aim Marker if enabled
	if (bTPActive && g_bTPAimPointValid && spec_tp_laser && (int)spec_tp_laser->value > 0)
	{
		int laserMode = (int)spec_tp_laser->value; // 1 = 3D Laser, 2 = Dot, 3 = Laser + Dot
		int lr = 0, lg = 255, lb = 140;
		if (spec_tp_laser_color)
			ParseColor(spec_tp_laser_color->string, lr, lg, lb, 0, 255, 140);

		float aimSX = 0.0f, aimSY = 0.0f;
		bool bAimOnScreen = WorldToScreen(g_vecTPAimPoint, aimSX, aimSY, screenW, screenH);

		if ((laserMode == 1 || laserMode == 3) && bAimOnScreen)
		{
			// Determine 3D weapon muzzle / right-hand origin on local player
			float muzzle3D[3] = { g_vecTPGunPos[0], g_vecTPGunPos[1], g_vecTPGunPos[2] - 4.0f };
			int localIdx = pLocal->index;
			if (localIdx >= 1 && localIdx < MAX_PLAYERS && g_PlayerBones[localIdx].valid)
			{
				int rHand = g_PlayerBones[localIdx].bones.r_hand;
				if (rHand >= 0 && rHand < 128)
				{
					muzzle3D[0] = g_PlayerBones[localIdx].worldPos[rHand][0];
					muzzle3D[1] = g_PlayerBones[localIdx].worldPos[rHand][1];
					muzzle3D[2] = g_PlayerBones[localIdx].worldPos[rHand][2] + 2.0f;
				}
			}
			else
			{
				float fwd[3], right[3], up[3];
				TP_AngleVectors(g_vecTPConvergedAngles, fwd, right, up);
				muzzle3D[0] = g_vecTPGunPos[0] + fwd[0] * 14.0f + right[0] * 5.0f - up[0] * 5.0f;
				muzzle3D[1] = g_vecTPGunPos[1] + fwd[1] * 14.0f + right[1] * 5.0f - up[1] * 5.0f;
				muzzle3D[2] = g_vecTPGunPos[2] + fwd[2] * 14.0f + right[2] * 5.0f - up[2] * 5.0f;
			}

			float muzSX = 0.0f, muzSY = 0.0f;
			if (WorldToScreen(muzzle3D, muzSX, muzSY, screenW, screenH))
			{
				// Outer soft neon laser glow + crisp inner core
				drawList->AddLine(ImVec2(muzSX, muzSY), ImVec2(aimSX, aimSY), IM_COL32(lr, lg, lb, 55), 3.6f * scale);
				drawList->AddLine(ImVec2(muzSX, muzSY), ImVec2(aimSX, aimSY), IM_COL32(lr, lg, lb, 195), 1.4f * scale);
			}
		}

		if ((laserMode == 2 || laserMode == 3) && bAimOnScreen)
		{
			drawList->AddCircleFilled(ImVec2(aimSX, aimSY), 4.5f * scale, IM_COL32(lr, lg, lb, 70), 16);
			drawList->AddCircle(ImVec2(aimSX, aimSY), 3.0f * scale, IM_COL32(0, 0, 0, 190), 16, 1.4f * scale);
			drawList->AddCircleFilled(ImVec2(aimSX, aimSY), 2.0f * scale, IM_COL32(lr, lg, lb, 245), 12);
		}
	}

	// Render CS2-style dynamic 3D Retake C4 Site Marker (works even when WH is OFF, fades near crosshair)
	if (bRetakeC4)
	{
		float curTime = (float)gEngfuncs.GetClientTime();
		float roundAge = curTime - g_flRetakeRoundStart;
		if (roundAge < 0.0f) roundAge = 0.0f;

		float elapsed = curTime - g_flRetakeC4LastUpdate;
		if (elapsed < 0.0f) elapsed = 0.0f;
		float bombRem = g_flRetakeC4BombLeft - elapsed;
		if (bombRem < 0.0f) bombRem = 0.0f;

		float camPos[3] = { 0 };
		float camFwd[3] = { 0 };
		SpecXRay_GetCameraOrigin(camPos);
		SpecXRay_GetCameraForward(camFwd);

		float markerWorld[3] = {
			g_vecRetakeC4Pos[0],
			g_vecRetakeC4Pos[1],
			g_vecRetakeC4Pos[2] + 26.0f
		};

		float dx = markerWorld[0] - camPos[0];
		float dy = markerWorld[1] - camPos[1];
		float dz = markerWorld[2] - camPos[2];
		float distUnits = sqrtf(dx * dx + dy * dy + dz * dz);
		float distMeters = distUnits / 39.37f;

		// Round-start prominence -> smooth fade to subtle ambient anchor
		float baseAlpha = 0.34f;
		if (roundAge < 2.8f)
		{
			baseAlpha = 0.90f;
		}
		else if (roundAge < 4.5f)
		{
			float t = (roundAge - 2.8f) / 1.7f;
			baseAlpha = 0.90f * (1.0f - t) + 0.34f * t;
		}

		bool isUrgent = (bombRem > 0.0f && bombRem <= 10.0f);
		float urgentPulse = isUrgent ? (0.78f + 0.22f * sinf(curTime * 9.0f)) : 1.0f;
		int accR = isUrgent ? 255 : 245;
		int accG = isUrgent ? 75 : 178;
		int accB = isUrgent ? 90 : 48;

		float sx = 0.0f, sy = 0.0f;
		bool onScreen = WorldToScreen(markerWorld, sx, sy, screenW, screenH);
		bool inBounds = onScreen && sx >= 20.0f && sx <= (float)screenW - 20.0f && sy >= 20.0f && sy <= (float)screenH - 20.0f;

		if (inBounds)
		{
			// Crosshair Fade: protect aim completely so marker NEVER blocks enemies near bomb
			float cx = (float)screenW * 0.5f;
			float cy = (float)screenH * 0.5f;
			float chDist = sqrtf((sx - cx) * (sx - cx) + (sy - cy) * (sy - cy));
			float chMin = 28.0f * scale;
			float chMax = 115.0f * scale;
			float chFade = 1.0f;
			if (chDist < chMax)
			{
				float u = (chDist - chMin) / (chMax - chMin);
				if (u < 0.0f) u = 0.0f;
				if (u > 1.0f) u = 1.0f;
				chFade = 0.14f + 0.86f * u;
			}

			// Keep alpha slightly readable during first 1.8s even if spawned looking toward site
			if (roundAge < 1.8f && chFade < 0.45f)
				chFade = 0.45f;

			float finalAlpha = baseAlpha * chFade * urgentPulse;
			int aMain = (int)(finalAlpha * 255.0f);
			int aBg   = (int)(finalAlpha * 165.0f);
			if (aMain > 255) aMain = 255;
			if (aMain < 18) aMain = 18;
			if (aBg > 200) aBg = 200;

			// Diamond size shrinks slightly when very close
			float r = (distUnits < 140.0f) ? (11.5f * scale) : (14.5f * scale);

			// Expanding subtle ping diamond on round start (0.0 .. 1.1s)
			if (roundAge < 1.1f)
			{
				float pt = roundAge / 1.1f;
				float pr = r * (1.0f + pt * 1.45f);
				int pa = (int)((1.0f - pt) * 190.0f * chFade);
				if (pa > 5)
				{
					ImVec2 pPts[4] = {
						ImVec2(sx, sy - pr),
						ImVec2(sx + pr, sy),
						ImVec2(sx, sy + pr),
						ImVec2(sx - pr, sy)
					};
					drawList->AddPolyline(pPts, 4, IM_COL32(accR, accG, accB, pa), ImDrawFlags_Closed, 1.6f * scale);
				}
			}

			ImVec2 dPts[4] = {
				ImVec2(sx, sy - r),
				ImVec2(sx + r, sy),
				ImVec2(sx, sy + r),
				ImVec2(sx - r, sy)
			};

			// Dark translucent diamond + crisp colored border
			drawList->AddConvexPolyFilled(dPts, 4, IM_COL32(12, 16, 24, aBg));
			drawList->AddPolyline(dPts, 4, IM_COL32(accR, accG, accB, aMain), ImDrawFlags_Closed, 1.7f * scale);

			// Site letter ('A' / 'B') centered inside diamond
			ImFont* siteFont = pFontBoldSmall ? pFontBoldSmall : (pFontSmall ? pFontSmall : ImGui::GetFont());
			if (siteFont)
			{
				float fSz = siteFont->FontSize * (distUnits < 140.0f ? 0.92f : 1.05f);
				ImVec2 tSz = siteFont->CalcTextSizeA(fSz, FLT_MAX, 0.0f, g_szRetakeC4Site);
				drawList->AddText(siteFont, fSz, ImVec2(sx - tSz.x * 0.5f + 1.0f, sy - tSz.y * 0.5f + 1.0f), IM_COL32(0, 0, 0, aBg), g_szRetakeC4Site);
				drawList->AddText(siteFont, fSz, ImVec2(sx - tSz.x * 0.5f, sy - tSz.y * 0.5f), IM_COL32(255, 248, 230, aMain), g_szRetakeC4Site);

				// Compact distance below diamond (or "[E]" defuse hint when right next to bomb)
				ImFont* subFont = pFontSmall ? pFontSmall : siteFont;
				char subText[20];
				if (distUnits <= 84.0f)
					snprintf(subText, sizeof(subText), "[E]");
				else if (distMeters >= 4.0f)
					snprintf(subText, sizeof(subText), "%dm", (int)(distMeters + 0.5f));
				else
					subText[0] = '\0';

				if (subText[0] != '\0')
				{
					float sSz = subFont->FontSize * 0.85f;
					ImVec2 mSz = subFont->CalcTextSizeA(sSz, FLT_MAX, 0.0f, subText);
					float my = sy + r + 2.5f * scale;
					drawList->AddText(subFont, sSz, ImVec2(sx - mSz.x * 0.5f + 1.0f, my + 1.0f), IM_COL32(0, 0, 0, aBg), subText);
					drawList->AddText(subFont, sSz, ImVec2(sx - mSz.x * 0.5f, my),
						(distUnits <= 84.0f) ? IM_COL32(110, 255, 210, aMain) : IM_COL32(235, 240, 248, (aMain * 215) / 255), subText);
				}
			}
		}
		else if (roundAge < 3.6f)
		{
			// Off-screen directional chevron ONLY during first 3.6s of round so player immediately turns to site
			float fadeOut = (roundAge < 2.6f) ? 1.0f : (1.0f - (roundAge - 2.6f));
			if (fadeOut > 0.05f)
			{
				// Project relative direction onto camera horizontal plane
				float invLen = (distUnits > 1.0f) ? (1.0f / distUnits) : 1.0f;
				float dirX = dx * invLen, dirY = dy * invLen;
				// Camera right vector on XY plane: (camFwd.y, -camFwd.x)
				float fwdLen = sqrtf(camFwd[0] * camFwd[0] + camFwd[1] * camFwd[1]);
				float fx = (fwdLen > 0.001f) ? (camFwd[0] / fwdLen) : 1.0f;
				float fy = (fwdLen > 0.001f) ? (camFwd[1] / fwdLen) : 0.0f;
				float rx = fy, ry = -fx;

				float dotF = dirX * fx + dirY * fy;
				float dotR = dirX * rx + dirY * ry;
				float ang = atan2f(-dotF, dotR); // screen-space angle (right=+x, up=-y)

				float cx = (float)screenW * 0.5f;
				float cy = (float)screenH * 0.5f;
				float orbit = ((screenW < screenH ? (float)screenW : (float)screenH) * 0.28f);
				float ix = cx + cosf(ang) * orbit;
				float iy = cy + sinf(ang) * orbit;

				int aOff = (int)(fadeOut * 210.0f);
				float sz = 9.0f * scale;
				float ux = cosf(ang), uy = sinf(ang);
				float px = -uy, py = ux;
				ImVec2 tip(ix + ux * sz, iy + uy * sz);
				ImVec2 left(ix - ux * (sz * 0.6f) + px * (sz * 0.75f), iy - uy * (sz * 0.6f) + py * (sz * 0.75f));
				ImVec2 right(ix - ux * (sz * 0.6f) - px * (sz * 0.75f), iy - uy * (sz * 0.6f) - py * (sz * 0.75f));
				drawList->AddTriangleFilled(tip, left, right, IM_COL32(accR, accG, accB, aOff));

				ImFont* siteFont = pFontBoldSmall ? pFontBoldSmall : (pFontSmall ? pFontSmall : ImGui::GetFont());
				if (siteFont)
				{
					float fSz = siteFont->FontSize * 0.9f;
					ImVec2 tSz = siteFont->CalcTextSizeA(fSz, FLT_MAX, 0.0f, g_szRetakeC4Site);
					float lx = ix - ux * (sz * 1.6f) - tSz.x * 0.5f;
					float ly = iy - uy * (sz * 1.6f) - tSz.y * 0.5f;
					drawList->AddText(siteFont, fSz, ImVec2(lx, ly), IM_COL32(255, 245, 220, aOff), g_szRetakeC4Site);
				}
			}
		}
	}

	if (!bXRayActive)
		return;

	float viewPos[3] = { 0 };
	float camUp[3] = { 0 };
	float camRight[3] = { 0 };
	float camFwd[3] = { 0 };

	SpecXRay_GetCameraOrigin(viewPos);
	SpecXRay_GetCameraForward(camFwd);

	// Exact vertical world-height-to-screen-height projection factor for this frame
	// (automatically tracks custom_fov, sniper scope zoom, aspect ratio, and gl_widescreen_yfov).
	float projScaleY = 0.666667f;
	if (g_bViewProjValid && g_iViewProjFrame == g_SkeletonFrameCount && g_flProjScaleY > 0.01f)
	{
		projScaleY = g_flProjScaleY;
	}
	else
	{
		float activeFov = g_flCurrentFOV;
		if (g_bHasClientData && g_ClientData.fov > 1.0f)
			activeFov = g_ClientData.fov;
		if (activeFov < 5.0f) activeFov = 90.0f;
		if (activeFov > 175.0f) activeFov = 175.0f;

		static cvar_t *s_pCvarWideYfov = NULL;
		if (!s_pCvarWideYfov && gEngfuncs.pfnGetCvarPointer)
			s_pCvarWideYfov = gEngfuncs.pfnGetCvarPointer("gl_widescreen_yfov");
		bool wideYfov = (!s_pCvarWideYfov || s_pCvarWideYfov->value != 0.0f);
		float aspectScale = wideYfov ? (4.0f / 3.0f) : ((float)screenW / (float)(screenH > 0 ? screenH : 1));
		float tanHalfH = tanf(activeFov * 0.5f * (3.1415926535f / 180.0f));
		if (tanHalfH > 0.001f)
			projScaleY = (aspectScale / tanHalfH) * 0.5f;
	}

	int maxClients = gEngfuncs.GetMaxClients();
	if (maxClients > 32) maxClients = 32;

	int alpha = spec_xray_alpha ? (int)spec_xray_alpha->value : 225;
	if (alpha < 30) alpha = 30;
	if (alpha > 255) alpha = 255;

	int comR = 0, comG = 220, comB = 255; // Common Neon Cyan
	int tR = 235, tG = 125, tB = 35;   // Amber Gold
	int ctR = 45, ctG = 155, ctB = 245; // Sapphire Blue
	if (spec_xray_color)    ParseColor(spec_xray_color->string, comR, comG, comB, 0, 220, 255);
	if (spec_xray_t_color)  ParseColor(spec_xray_t_color->string, tR, tG, tB, 235, 125, 35);
	if (spec_xray_ct_color) ParseColor(spec_xray_ct_color->string, ctR, ctG, ctB, 45, 155, 245);
	bool bCommonColor = (spec_xray_common_color && spec_xray_common_color->value > 0.0f);

	int headR = 255, headG = 215, headB = 0; // Default Gold
	if (spec_xray_head_color) ParseColor(spec_xray_head_color->string, headR, headG, headB, 255, 215, 0);
	bool bCustomHeadCol = (spec_xray_head_custom_color && spec_xray_head_custom_color->value > 0.0f);

	float maxFadeDist = (spec_xray_fade_dist && spec_xray_fade_dist->value > 0.0f) ? spec_xray_fade_dist->value : 0.0f;
	int boxStyle = spec_xray_box_style ? (int)spec_xray_box_style->value : 0;
	float cornerPercent = spec_xray_corner_len ? (spec_xray_corner_len->value / 100.0f) : 0.28f;
	if (cornerPercent < 0.15f) cornerPercent = 0.15f;
	if (cornerPercent > 0.48f) cornerPercent = 0.48f;
	float thickness = spec_xray_thickness ? spec_xray_thickness->value : 2.0f;
	if (thickness < 0.3f) thickness = 0.3f;
	if (thickness > 6.0f) thickness = 6.0f;

	ImFont* hudFont = pFontSmall ? pFontSmall : ImGui::GetFont();
	float fontSize = hudFont ? hudFont->FontSize : 12.0f;

	// Dynamic Rays Setup (Enemies and Teammates)
	bool bDrawRays = (spec_xray_rays && spec_xray_rays->value > 0.0f);
	bool bDrawTeamRays = bNormalXRay && (spec_xray_team_rays && spec_xray_team_rays->value > 0.0f);
	bool bHumanPink = (spec_xray_rays_human_pink && spec_xray_rays_human_pink->value > 0.0f);
	bool bHumansOnly = (spec_xray_humans_only && spec_xray_humans_only->value > 0.0f);
	cl_entity_t *pSourceEnt = pLocal;
	int sourceIdx = pLocal->index;
	if (g_bHasClientData && g_ClientData.iuser1 > OBS_NONE && g_ClientData.iuser2 > 0 && g_ClientData.iuser2 < MAX_PLAYERS)
	{
		cl_entity_t *pObs = gEngfuncs.GetEntityByIndex(g_ClientData.iuser2);
		if (pObs)
		{
			pSourceEnt = pObs;
			sourceIdx = g_ClientData.iuser2;
		}
	}
	int sourceTeam = (sourceIdx >= 1 && sourceIdx < MAX_PLAYERS) ? g_Players[sourceIdx].team : 0;

	// Check if local player is dead (OBS_NONE deathcam or deadflag set)
	bool bLocalIsDead = (g_bHasClientData ? (g_ClientData.deadflag != 0) : !g_Players[pLocal->index].alive);

	float myFeet3D[3];
	myFeet3D[0] = pSourceEnt->origin[0];
	myFeet3D[1] = pSourceEnt->origin[1];
	myFeet3D[2] = pSourceEnt->origin[2] - (pSourceEnt->curstate.usehull == 1 ? 18.0f : 36.0f);

	float myScreenFeetX = 0.0f, myScreenFeetY = 0.0f;
	bool bMyFeetOnScreen = WorldToScreen(myFeet3D, myScreenFeetX, myScreenFeetY, screenW, screenH);

	float rayStartX = (float)screenW * 0.5f;
	float rayStartY = (float)screenH;
	bool bCanDrawRays = true;

	if (bLocalIsDead && (!g_bHasClientData || g_ClientData.iuser1 == OBS_NONE))
	{
		// When player is dead and camera pulls back into deathcam:
		// Rays must ONLY originate from the player's corpse if it's visible on screen.
		// NEVER draw rays from the camera bottom when dead.
		if (bMyFeetOnScreen && myScreenFeetY >= 0.0f && myScreenFeetY <= (float)screenH)
		{
			rayStartX = myScreenFeetX;
			rayStartY = myScreenFeetY;
		}
		else
		{
			bCanDrawRays = false;
		}
	}
	else if (bMyFeetOnScreen && myScreenFeetY >= 0.0f && myScreenFeetY <= (float)screenH && 
	         (pSourceEnt != pLocal || bTPActive || (g_bHasClientData && g_ClientData.iuser1 != OBS_IN_EYE && g_ClientData.iuser1 != OBS_NONE)))
	{
		rayStartX = myScreenFeetX;
		rayStartY = myScreenFeetY;
	}

	for (int i = 1; i <= maxClients; i++)
	{
		// Don't render self in first person eye mode
		if (g_bHasClientData && g_ClientData.iuser1 == OBS_IN_EYE && g_ClientData.iuser2 == i)
			continue;

		// Don't render local player if alive
		if (i == pLocal->index && (!g_bHasClientData || g_ClientData.iuser1 == OBS_NONE))
			continue;

		cl_entity_t *pEnt = gEngfuncs.GetEntityByIndex(i);
		if (!pEnt)
			continue;

		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(i, &info);
		if (!info.name || !info.name[0])
		{
			g_Players[i].active = false;
			g_Players[i].alive = false;
			g_Players[i].hasScoreAttrib = false;
			g_Players[i].team = 0;
			g_Players[i].health = 100;
			g_Players[i].lastMessageNum = 0;
			g_Players[i].lastUpdateTime = 0.0f;
			g_Players[i].deadAtMessageNum = 0;
			g_PlayerBones[i].valid = false;
			g_PlayerBones[i].head.valid = false;
			continue;
		}

		g_Players[i].active = true;
		strncpy(g_Players[i].name, info.name, sizeof(g_Players[i].name) - 1);
		if (info.model && info.model[0])
			strncpy(g_Players[i].model, info.model, sizeof(g_Players[i].model) - 1);

		if (g_Players[i].team == 0)
			g_Players[i].team = InferTeamFromModel(g_Players[i].model);

		if (g_Players[i].team == 3)
			continue; // Spectator team

		bool bIsBountyTarget  = bBountyActive && (i == g_iBountyTarget);
		bool bIsPulseTarget   = bPulseActive && SpecXRay_IsPlayerEnemy(i);
		bool bIsEscaBoxTarget = bEscaBoxActive && SpecXRay_IsEscaBoxTarget(i);
		bool bEscaBoxOnly     = (!bNormalXRay && !bIsBountyTarget && !bIsPulseTarget && bIsEscaBoxTarget);

		// When spec_xray <= 0: ONLY render Bounty target, Kill-Pulse enemies, or Escalation Spawn Box enemies
		if (!bNormalXRay && !bIsBountyTarget && !bIsPulseTarget && !bIsEscaBoxTarget)
			continue;

		// Humans-only filter: hide all normal X-Ray overlays for bots
		if (!bIsBountyTarget && !bIsPulseTarget && !bIsEscaBoxTarget && bHumansOnly && SpecXRay_IsPlayerBot(i))
			continue;

		// Strict alive + freshness check (never render dead/silent-killed ghost entities)
		if (!SpecXRay_IsPlayerAliveAndFresh(i, pEnt, bIsBountyTarget || bIsPulseTarget || bIsEscaBoxTarget))
			continue;

		// When PVS bypass is disabled, only draw players in current server snapshot and direct line-of-sight
		// (Kill-Pulse, VIP Bounty & Escalation Spawn WH always bypass visibility-only skips)
		if (!bIsBountyTarget && !bIsPulseTarget && !bIsEscaBoxTarget && spec_xray_unblock_pvs && spec_xray_unblock_pvs->value <= 0.0f)
		{
			if (pLocal->curstate.messagenum > 0 && pEnt->curstate.messagenum != pLocal->curstate.messagenum)
				continue;
			if (!SpecXRay_IsPlayerVisible(i, pEnt, viewPos))
				continue;
		}

		// Real-time server health synchronization:
		// Priority 1: Local player HUD prediction data
		if (pLocal && i == pLocal->index && g_bHasClientData)
		{
			if (g_ClientData.health > 0.0f)
				g_Players[i].health = (int)g_ClientData.health;
			else if (g_Players[i].health <= 0 && g_ClientData.deadflag == 0)
				g_Players[i].health = 100;

			if (g_ClientData.deadflag == 0)
				g_Players[i].alive = true;
			else
				g_Players[i].alive = false;

			if (!g_Players[i].alive)
				continue;
		}
		else
		{
			bool bFreshSnap = (pLocal->curstate.messagenum <= 0 || pEnt->curstate.messagenum == pLocal->curstate.messagenum);
			// Priority 2: Real-time network delta encoding from caster_xray_unblocker (0xA500 | hp) — ONLY on fresh snapshots!
			int colormap = pEnt->curstate.colormap;
			if (bFreshSnap && ((colormap >> 8) & 0xFF) == 0xA5)
			{
				int netHp = colormap & 0xFF;
				g_Players[i].health = netHp;
				if (netHp <= 0)
				{
					g_Players[i].alive = false;
					continue;
				}
			}
			// Priority 3: Direct entity state health if sent by engine
			else if (bFreshSnap && pEnt->curstate.health > 0)
			{
				g_Players[i].health = pEnt->curstate.health;
			}
			// Priority 4: Safe baseline for active alive player
			else if (g_Players[i].health <= 0)
			{
				g_Players[i].health = 100;
			}
		}

		int hp = g_Players[i].health;
		if (hp < 0) hp = 0;
		if (hp > 100) hp = 100;

		// Track entity update time
		if (pEnt->curstate.messagenum > 0 && pEnt->curstate.messagenum != g_Players[i].lastMessageNum)
		{
			g_Players[i].lastMessageNum = pEnt->curstate.messagenum;
			g_Players[i].lastUpdateTime = (float)gEngfuncs.GetClientTime();
		}

		float origin[3];
		origin[0] = pEnt->origin[0];
		origin[1] = pEnt->origin[1];
		origin[2] = pEnt->origin[2];

		if (origin[0] == 0.0f && origin[1] == 0.0f && origin[2] == 0.0f)
		{
			origin[0] = pEnt->curstate.origin[0];
			origin[1] = pEnt->curstate.origin[1];
			origin[2] = pEnt->curstate.origin[2];
		}

		if (origin[0] == 0.0f && origin[1] == 0.0f && origin[2] == 0.0f)
			continue;

		float dx = origin[0] - viewPos[0];
		float dy = origin[1] - viewPos[1];
		float dz = origin[2] - viewPos[2];
		float distUnits = sqrtf(dx * dx + dy * dy + dz * dz);
		float distMeters = distUnits * 0.0254f;

		// Distance along camera view forward vector
		float distCam = dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2];
		if (distCam < 16.0f)
			continue; // Behind or clipping through camera near plane

		// Distance fade calculation (normal X-Ray only; never cull Kill-Pulse/Bounty/EscaBox targets)
		int curAlpha = alpha;
		if (!bIsBountyTarget && !bIsPulseTarget && !bIsEscaBoxTarget && maxFadeDist > 10.0f)
		{
			if (distMeters >= maxFadeDist)
				continue; // Out of range
			float fadeStart = maxFadeDist * 0.65f;
			if (distMeters > fadeStart)
			{
				float f = (maxFadeDist - distMeters) / (maxFadeDist - fadeStart);
				curAlpha = (int)((float)alpha * f);
				if (curAlpha < 20) continue;
			}
		}

		// Smooth 100% -> 0% alpha decay for Kill-Pulse-only targets when spec_xray <= 0
		if (!bNormalXRay && !bIsBountyTarget && bIsPulseTarget)
		{
			float pulseFactor = SpecXRay_GetKillPulseAlphaFactor();
			curAlpha = (int)((float)curAlpha * pulseFactor);
			if (curAlpha <= 1)
				continue;
		}
		else if (bEscaBoxOnly)
		{
			float escaFactor = SpecXRay_GetEscaBoxAlphaFactor();
			int escaBaseAlpha = (curAlpha < 200) ? 225 : curAlpha;
			curAlpha = (int)((float)escaBaseAlpha * escaFactor);
			if (curAlpha <= 1)
				continue;
		}

		int hpR = 70, hpG = 215, hpB = 110;
		if (hp >= 50)
		{
			float t = (hp - 50.0f) / 50.0f;
			hpR = (int)(240.0f - t * (240.0f - 70.0f));
			hpG = (int)(190.0f + t * (215.0f - 190.0f));
			hpB = (int)(35.0f  + t * (110.0f - 35.0f));
		}
		else
		{
			float t = hp / 50.0f;
			hpR = 240;
			hpG = (int)(45.0f + t * (190.0f - 45.0f));
			hpB = (int)(55.0f + t * (35.0f - 55.0f));
		}

		ImU32 hpCol = IM_COL32(hpR, hpG, hpB, curAlpha);
		int hpMode = spec_xray_health ? (int)spec_xray_health->value : 1;
		float hpFillAlpha = spec_xray_hp_fill_alpha ? spec_xray_hp_fill_alpha->value : 25.0f;
		if (hpFillAlpha < 5.0f) hpFillAlpha = 5.0f;
		if (hpFillAlpha > 80.0f) hpFillAlpha = 80.0f;

		// Dynamic line thickness to maintain clarity at long distances (prevents thick clumping)
		float dynThick = thickness * scale;
		if (distMeters > 20.0f)
		{
			float t = (distMeters - 20.0f) / 70.0f;
			if (t > 1.0f) t = 1.0f;
			dynThick = dynThick * (1.0f - 0.42f * t);
			if (dynThick < 0.3f) dynThick = 0.3f;
		}

		bool isDucking = (pEnt->curstate.usehull == 1);
		float bottomZ = origin[2] - (isDucking ? 18.0f : 36.0f);
		float topZ = bottomZ + (isDucking ? 42.0f : 72.0f);

		if (g_PlayerBones[i].head.valid && ((float)gEngfuncs.GetClientTime() - g_PlayerBones[i].lastCaptureTime) < 1.2f)
		{
			float deltaZ = 0.0f;
			if (g_PlayerBones[i].captureFrame != g_SkeletonFrameCount)
			{
				deltaZ = origin[2] - g_PlayerBones[i].captureOrigin[2];
			}

			// Head hitbox top Z: use the highest point of the head hitbox corners, or head center + radius
			float headTopZ = g_PlayerBones[i].head.worldCenter[2] + deltaZ + g_PlayerBones[i].head.radius * 0.85f;
			for (int c = 0; c < 8; c++)
			{
				float cz = g_PlayerBones[i].head.worldCorners[c][2] + deltaZ;
				if (cz > headTopZ)
					headTopZ = cz;
			}
			headTopZ += 1.0f; // slight padding for helmet/hair

			// Tight sanity check: ensure headTopZ is within physical player skull bounds
			// Standing: standard height 72 units -> range [66..76]
			// Ducking: standard height 42 units -> range [38..46]
			float minPlausible = bottomZ + (isDucking ? 38.0f : 66.0f);
			float maxPlausible = bottomZ + (isDucking ? 46.0f : 76.0f);
			if (headTopZ >= minPlausible && headTopZ <= maxPlausible)
			{
				topZ = headTopZ;
			}
		}

		float feetPos[3] = { origin[0], origin[1], bottomZ };
		float headPos[3] = { origin[0], origin[1], topZ };

		float screenFeetX = 0, screenFeetY = 0;
		float screenHeadX = 0, screenHeadY = 0;
		float screenCenterX = 0, screenCenterY = 0;

		bool bFeet = WorldToScreen(feetPos, screenFeetX, screenFeetY, screenW, screenH);
		bool bHead = WorldToScreen(headPos, screenHeadX, screenHeadY, screenW, screenH);
		bool bCenter = WorldToScreen(origin, screenCenterX, screenCenterY, screenW, screenH);

		if (!bFeet && !bHead && !bCenter)
			continue; // Frustum culled

		float boxH = 0.0f;
		float boxX = 0.0f;
		float boxY = 0.0f;
		float screenX = 0.0f;

		// Establish continuous horizontal screen center
		if (bCenter)
		{
			screenX = screenCenterX;
		}
		else if (bFeet && bHead)
		{
			screenX = (screenHeadX + screenFeetX) * 0.5f;
		}
		else if (bHead)
		{
			screenX = screenHeadX;
		}
		else if (bFeet)
		{
			screenX = screenFeetX;
		}
		else
		{
			continue;
		}

		float safeDist = (distCam > 20.0f) ? distCam : 20.0f;
		float heightSpan = topZ - bottomZ;
		float topFrac = (heightSpan > 1.0f) ? ((topZ - origin[2]) / heightSpan) : (isDucking ? 0.57f : 0.50f);
		float expectedH = ((float)screenH * (heightSpan * projScaleY)) / safeDist;

		if (bFeet && bHead)
		{
			boxH = fabsf(screenFeetY - screenHeadY);
			boxY = (screenHeadY < screenFeetY) ? screenHeadY : (screenFeetY - boxH);

			// Protect against projection blowups near camera edges (using FOV-aware expectedH)
			if (boxH < expectedH * 0.20f || boxH > expectedH * 1.85f)
			{
				boxH = expectedH;
				boxY = bCenter ? (screenCenterY - boxH * topFrac)
				               : ((screenHeadY < screenFeetY) ? screenHeadY : (screenFeetY - boxH));
			}
		}
		else if (bCenter && bFeet)
		{
			boxH = expectedH;
			boxY = screenFeetY - boxH;
		}
		else if (bCenter && bHead)
		{
			boxH = expectedH;
			boxY = screenHeadY;
		}
		else if (bCenter)
		{
			boxH = expectedH;
			boxY = screenCenterY - boxH * topFrac;
		}
		else if (bHead)
		{
			boxH = expectedH;
			boxY = screenHeadY;
		}
		else if (bFeet)
		{
			boxH = expectedH;
			boxY = screenFeetY - boxH;
		}
		else
		{
			continue;
		}

		if (boxH < 3.0f || boxH > (float)screenH * 15.0f)
			continue;

		float boxW = boxH * (isDucking ? 0.70f : 0.48f);
		boxX = screenX - boxW * 0.5f;

		// Cull boxes completely off-screen
		if (boxX + boxW < -500.0f || boxX > (float)screenW + 500.0f ||
		    boxY + boxH < -500.0f || boxY > (float)screenH + 500.0f)
			continue;

		int team = g_Players[i].team;
		int r, g, b;
		if (bIsBountyTarget)
		{
			r = 255; g = 215; b = 0; // VIP Bounty Gold override
		}
		else if (bEscaBoxOnly)
		{
			if (team == 1)
			{
				r = 255; g = 175; b = 45; // Escalation Spawn WH Amber accent (T)
			}
			else
			{
				r = 0; g = 225; b = 255; // Escalation Spawn WH Cyan accent (CT/Default)
			}
		}
		else if (bCommonColor)
		{
			r = comR; g = comG; b = comB;
		}
		else
		{
			r = (team == 1) ? tR : (team == 2) ? ctR : 210;
			g = (team == 1) ? tG : (team == 2) ? ctG : 210;
			b = (team == 1) ? tB : (team == 2) ? ctB : 210;
		}

		float outMinX = boxX;
		float outMinY = boxY;
		float outMaxX = boxX + boxW;
		float outMaxY = boxY + boxH;

		// Hardware-accelerated 3D Model Glow (Chams / Glow) is rendered directly in Hook_StudioDrawPoints (OpenGL)
		bool bDrawBox = (spec_xray_box && spec_xray_box->value > 0.0f);
		if (!bNormalXRay && (bIsBountyTarget || (!spec_xray_skeleton || spec_xray_skeleton->value <= 0.0f)))
		{
			bDrawBox = true;
		}
		bDrawBox |= bIsEscaBoxTarget;

		// 3D Parallelepiped Box
		if (bDrawBox && boxStyle == BOX_STYLE_3D)
		{
			float minX = 0, minY = 0, maxX = 0, maxY = 0;
			float entYaw = pEnt->angles[1];
			if (entYaw == 0.0f && pEnt->curstate.angles[1] != 0.0f)
				entYaw = pEnt->curstate.angles[1];

			bool bSight = bEscaBoxOnly ? false : (spec_xray_sight_line && spec_xray_sight_line->value > 0.0f);
			int boxHp = bEscaBoxOnly ? -1 : hp;
			int boxHpMode = bEscaBoxOnly ? 0 : hpMode;
			DrawBox3D_ImGui(drawList, origin, entYaw, isDucking, viewPos, camFwd, dynThick, r, g, b, curAlpha, screenW, screenH, bSight, minX, minY, maxX, maxY, boxHp, boxHpMode, hpR, hpG, hpB, hpFillAlpha);

			if (minX < maxX && minY < maxY)
			{
				outMinX = minX;
				outMinY = minY;
				outMaxX = maxX;
				outMaxY = maxY;
				boxX = minX;
				boxY = minY;
				boxW = maxX - minX;
				boxH = maxY - minY;
				screenX = (minX + maxX) * 0.5f;
			}
		}
		else if (bDrawBox)
		{
			// 2D Box Styles
			float boxShadowOff = (dynThick <= 0.8f) ? 0.6f : (dynThick <= 1.2f ? 0.9f : (dynThick <= 2.0f ? 1.3f : 1.7f));
			int shadowA = (curAlpha * 160) / 255;
			ImU32 shadowCol = IM_COL32(0, 0, 0, shadowA);
			ImU32 boxCol = IM_COL32(r, g, b, curAlpha);

			if (boxStyle == BOX_STYLE_2D_CORNERS)
			{
				float cLen = boxW * cornerPercent;
				if (cLen > boxW * 0.45f) cLen = boxW * 0.45f;
				if (cLen > boxH * 0.45f) cLen = boxH * 0.45f;

				float outTh = dynThick + boxShadowOff;
				drawList->AddRectFilled(ImVec2(boxX - 1, boxY - 1), ImVec2(boxX + cLen + 1, boxY + outTh), shadowCol);
				drawList->AddRectFilled(ImVec2(boxX - 1, boxY - 1), ImVec2(boxX + outTh, boxY + cLen + 1), shadowCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - cLen - 1, boxY - 1), ImVec2(boxX + boxW + 1, boxY + outTh), shadowCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - dynThick - 1, boxY - 1), ImVec2(boxX + boxW + 1, boxY + cLen + 1), shadowCol);

				drawList->AddRectFilled(ImVec2(boxX - 1, boxY + boxH - dynThick - 1), ImVec2(boxX + cLen + 1, boxY + boxH + 1), shadowCol);
				drawList->AddRectFilled(ImVec2(boxX - 1, boxY + boxH - cLen - 1), ImVec2(boxX + outTh, boxY + boxH + 1), shadowCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - cLen - 1, boxY + boxH - dynThick - 1), ImVec2(boxX + boxW + 1, boxY + boxH + 1), shadowCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - dynThick - 1, boxY + boxH - cLen - 1), ImVec2(boxX + boxW + 1, boxY + boxH + 1), shadowCol);

				drawList->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + cLen, boxY + dynThick), boxCol);
				drawList->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + dynThick, boxY + cLen), boxCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - cLen, boxY), ImVec2(boxX + boxW, boxY + dynThick), boxCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - dynThick, boxY), ImVec2(boxX + boxW, boxY + cLen), boxCol);

				drawList->AddRectFilled(ImVec2(boxX, boxY + boxH - dynThick), ImVec2(boxX + cLen, boxY + boxH), boxCol);
				drawList->AddRectFilled(ImVec2(boxX, boxY + boxH - cLen), ImVec2(boxX + dynThick, boxY + boxH), boxCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - cLen, boxY + boxH - dynThick), ImVec2(boxX + boxW, boxY + boxH), boxCol);
				drawList->AddRectFilled(ImVec2(boxX + boxW - dynThick, boxY + boxH - cLen), ImVec2(boxX + boxW, boxY + boxH), boxCol);
			}
			else if (boxStyle == BOX_STYLE_2D_RECT)
			{
				drawList->AddRect(ImVec2(boxX - 1.0f, boxY - 1.0f), ImVec2(boxX + boxW + 1.0f, boxY + boxH + 1.0f), shadowCol, 0, 0, dynThick + boxShadowOff);
				drawList->AddRect(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), boxCol, 0, 0, dynThick);
			}
			else if (boxStyle == BOX_STYLE_2D_GLOW)
			{
				drawList->AddRect(ImVec2(boxX - 2.0f, boxY - 2.0f), ImVec2(boxX + boxW + 2.0f, boxY + boxH + 2.0f), IM_COL32(r, g, b, (curAlpha * 50) / 255), 0, 0, dynThick + boxShadowOff);
				drawList->AddRect(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), boxCol, 0, 0, dynThick);
			}
		}

		// When normal X-Ray is OFF and target is Escalation Spawn WH only, draw ONLY the WH bounding box
		if (bEscaBoxOnly)
			continue;


		// Anatomical Studio Bone Skeleton (Player posture, arms, legs, torso)
		if (spec_xray_skeleton && spec_xray_skeleton->value > 0.0f)
		{
			DrawStudioSkeleton_ImGui(drawList, i, pEnt, origin, viewPos, camFwd, scale, r, g, b, curAlpha, screenW, screenH);
		}

		// Anatomical Tournament Head Highlight (3D Hitbox, Volumetric Glow & Aura)
		if (spec_xray_head && spec_xray_head->value > 0.0f)
		{
			bool bHeadCustom = bIsBountyTarget ? false : bCustomHeadCol;
			DrawHeadHighlight_ImGui(drawList, i, pEnt, origin, viewPos, camFwd, scale, r, g, b, curAlpha, screenW, screenH, (int)spec_xray_head->value, bHeadCustom, headR, headG, headB, thickness);
		}

		if (outMaxX <= outMinX || outMaxY <= outMinY)
			continue;

		if (outMaxX < -150.0f || outMinX > (float)screenW + 150.0f ||
		    outMaxY < -150.0f || outMinY > (float)screenH + 150.0f)
			continue;

		// 1. Dynamic Rays (from model feet to enemy or teammate feet)
		bool bIsEnemy = SpecXRay_IsPlayerEnemy(i);

		bool bShouldDrawRay = bCanDrawRays && i != sourceIdx && i != pLocal->index && ((bIsEnemy && bDrawRays) || (!bIsEnemy && bDrawTeamRays));
		if (bShouldDrawRay)
		{
			float rdx = origin[0] - pSourceEnt->origin[0];
			float rdy = origin[1] - pSourceEnt->origin[1];
			float rdz = origin[2] - pSourceEnt->origin[2];
			float distUnits = sqrtf(rdx * rdx + rdy * rdy + rdz * rdz);
			float distMeters = distUnits / 52.5f;

			float rayTargetX = bFeet ? screenFeetX : screenX;
			float rayTargetY = bFeet ? screenFeetY : (boxY + boxH);

			bool isTargetHuman = IsHumanPlayer(i, info);
			float rayThick = 1.0f;
			int rayR = 255, rayG = 255, rayB = 255;
			GetRayStyle(distMeters, isTargetHuman, bHumanPink, rayR, rayG, rayB, rayThick);

			int rayAlpha = (curAlpha * 190) / 255;
			int shadowAlpha = (curAlpha * 120) / 255;

			// Dark contrast shadow line underneath for clarity
			drawList->AddLine(ImVec2(rayStartX, rayStartY), ImVec2(rayTargetX, rayTargetY), IM_COL32(0, 0, 0, shadowAlpha), rayThick + 0.9f);
			// Vibrant adaptive ray
			drawList->AddLine(ImVec2(rayStartX, rayStartY), ImVec2(rayTargetX, rayTargetY), IM_COL32(rayR, rayG, rayB, rayAlpha), rayThick);
		}

		// 2. Minimal Snaplines
		if (spec_xray_snaplines && spec_xray_snaplines->value > 0.0f)
		{
			float snapTargetX = bFeet ? screenFeetX : screenX;
			float snapTargetY = bFeet ? screenFeetY : (boxY + boxH);
			int snapA = (curAlpha * 100) / 255;
			drawList->AddLine(ImVec2((float)screenW * 0.5f, (float)screenH), ImVec2(snapTargetX, snapTargetY), IM_COL32(0, 0, 0, (snapA * 140) / 255), 2.2f);
			drawList->AddLine(ImVec2((float)screenW * 0.5f, (float)screenH), ImVec2(snapTargetX, snapTargetY), IM_COL32(r, g, b, snapA), 1.2f);
		}

		// 3. Modern Health Display: Box Fill and/or Left Bar
		// Mode 2 or 3: Interior Health Box Fill (Only for 2D box styles; 3D boxes are filled volumetrically inside DrawBox3D_ImGui)
		if ((hpMode == 2 || hpMode == 3) && boxStyle != BOX_STYLE_3D)
		{
			int fillA = (int)(hpFillAlpha * (curAlpha / 255.0f));
			if (fillA > 0 && hp > 0)
			{
				float hpFrac = (float)hp / 100.0f;
				float fillH = boxH * hpFrac;
				float fillTop = outMaxY - fillH;
				drawList->AddRectFilled(ImVec2(outMinX, fillTop), ImVec2(outMaxX, outMaxY), IM_COL32(hpR, hpG, hpB, fillA), 2.0f);
			}
		}

		// Mode 1 or 3: Left Slim Segmented Bar
		if (hpMode == 1 || hpMode == 3)
		{
			float barW = 2.5f * scale;
			float barX = outMinX - barW - 3.5f * scale;
			float barY = outMinY;
			float barH = boxH;

			// Dark background track
			drawList->AddRectFilled(ImVec2(barX - 0.5f, barY - 0.5f), ImVec2(barX + barW + 0.5f, barY + barH + 0.5f), IM_COL32(10, 14, 20, (curAlpha * 210) / 255), 1.5f);

			float hpFrac = (float)hp / 100.0f;
			float curBarH = barH * hpFrac;
			float fillTop = barY + (barH - curBarH);

			drawList->AddRectFilled(ImVec2(barX, fillTop), ImVec2(barX + barW, barY + barH), hpCol, 1.5f);
		}

		// 4. Modern Esports Nickname Badge (Head Capsule - compact, sleek, Segoe UI)
		// Only display nickname over REAL human players (skip bots)
		bool bDrewNameBadge = false;
		float nameBadgeH = 0.0f;
		if (spec_xray_name && spec_xray_name->value > 0.0f && !SpecXRay_IsPlayerBot(i))
		{
			bool bWantAvatar = (spec_xray_avatar && spec_xray_avatar->value > 0.0f);
			bool isBot = false;
			GLuint avatarTex = bWantAvatar ? SpecXRay_GetPlayerAvatar(i, &isBot) : 0;

			ImVec2 nameSz = hudFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, g_Players[i].name);

			float padX = 5.5f * scale;
			float padY = 2.0f * scale;
			float badgeH = nameSz.y + padY * 2.0f;

			// Avatar size fitted exactly to text height to preserve compact scale
			float avSz = nameSz.y;
			float avGap = (avatarTex != 0) ? (3.5f * scale) : 0.0f;
			float avW = (avatarTex != 0) ? (avSz + avGap) : 0.0f;

			float badgeW = nameSz.x + avW + padX * 2.0f + 2.0f * scale;
			float badgeX = (outMinX + outMaxX) * 0.5f - badgeW * 0.5f;
			float badgeY = outMinY - badgeH - 3.5f * scale;

			// Semi-transparent acrylic glass backdrop (never giant solid black!)
			drawList->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), IM_COL32(12, 16, 24, (curAlpha * 190) / 255), 4.0f);
			// Left team/common color vertical accent bar
			drawList->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + 2.5f * scale, badgeY + badgeH), IM_COL32(r, g, b, curAlpha), 4.0f, ImDrawFlags_RoundCornersLeft);
			// Subtle hairline metallic border
			drawList->AddRect(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), IM_COL32(50, 65, 85, (curAlpha * 140) / 255), 4.0f, 0, 1.0f);

			float curDrawX = badgeX + padX + 2.0f * scale;

			// Steam Avatar rendering if player is on Steam and avatar texture loaded
			if (avatarTex)
			{
				float avY = badgeY + (badgeH - avSz) * 0.5f;
				drawList->AddImage((ImTextureID)(intptr_t)avatarTex, ImVec2(curDrawX, avY), ImVec2(curDrawX + avSz, avY + avSz), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, curAlpha));
				// Subtle 1px border around avatar for esports clarity
				drawList->AddRect(ImVec2(curDrawX, avY), ImVec2(curDrawX + avSz, avY + avSz), IM_COL32(255, 255, 255, (curAlpha * 80) / 255), 1.0f);
				curDrawX += avSz + avGap;
			}

			// Text drop shadow & crisp rendering (HP counter removed)
			float textY = badgeY + padY;
			drawList->AddText(hudFont, fontSize, ImVec2(curDrawX + 1.0f, textY + 1.0f), IM_COL32(0, 0, 0, (curAlpha * 190) / 255), g_Players[i].name);
			drawList->AddText(hudFont, fontSize, ImVec2(curDrawX, textY), IM_COL32(245, 248, 252, curAlpha), g_Players[i].name);
			bDrewNameBadge = true;
			nameBadgeH = badgeH;
		}

		// 4b. VIP Bounty Gold Tag (255, 215, 0)
		if (bIsBountyTarget)
		{
			ImFont* tagFont = pFontBoldSmall ? pFontBoldSmall : hudFont;
			float tagFontSize = tagFont ? tagFont->FontSize : fontSize;
			const char* szBounty = "BOUNTY";
			ImVec2 tagSz = tagFont->CalcTextSizeA(tagFontSize, FLT_MAX, 0.0f, szBounty);

			float padX = 6.0f * scale;
			float padY = 2.0f * scale;
			float tagH = tagSz.y + padY * 2.0f;
			float tagW = tagSz.x + padX * 2.0f + 2.5f * scale;
			float tagX = (outMinX + outMaxX) * 0.5f - tagW * 0.5f;
			float tagY = outMinY - tagH - 3.5f * scale;
			if (bDrewNameBadge)
				tagY -= (nameBadgeH + 3.0f * scale);

			drawList->AddRectFilled(ImVec2(tagX, tagY), ImVec2(tagX + tagW, tagY + tagH), IM_COL32(18, 15, 10, (curAlpha * 215) / 255), 4.0f * scale);
			drawList->AddRectFilled(ImVec2(tagX, tagY), ImVec2(tagX + 2.5f * scale, tagY + tagH), IM_COL32(255, 215, 0, curAlpha), 4.0f * scale, ImDrawFlags_RoundCornersLeft);
			drawList->AddRect(ImVec2(tagX, tagY), ImVec2(tagX + tagW, tagY + tagH), IM_COL32(255, 215, 0, (curAlpha * 185) / 255), 4.0f * scale, 0, 1.0f);

			float textX = tagX + padX + 2.0f * scale;
			float textY = tagY + padY;
			drawList->AddText(tagFont, tagFontSize, ImVec2(textX + 1.0f, textY + 1.0f), IM_COL32(0, 0, 0, (curAlpha * 200) / 255), szBounty);
			drawList->AddText(tagFont, tagFontSize, ImVec2(textX, textY), IM_COL32(255, 215, 0, curAlpha), szBounty);
		}

		// 5. Distance (Inscribed directly into the bottom-right corner of the frame)
		if (spec_xray_distance && spec_xray_distance->value > 0.0f)
		{
			char szDist[32];
			snprintf(szDist, sizeof(szDist), "%dm", (int)distMeters);

			ImVec2 distSz = hudFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, szDist);
			float padX = 4.0f * scale;
			float padY = 1.5f * scale;
			float dW = distSz.x + padX * 2.0f;
			float dH = distSz.y + padY * 2.0f;
			// Docked flush into the bottom-right corner of the box
			float dX = outMaxX - dW;
			float dY = outMaxY + 2.0f * scale;

			drawList->AddRectFilled(ImVec2(dX, dY), ImVec2(dX + dW, dY + dH), IM_COL32(12, 16, 24, (curAlpha * 185) / 255), 2.5f);
			drawList->AddRect(ImVec2(dX, dY), ImVec2(dX + dW, dY + dH), IM_COL32(55, 70, 90, (curAlpha * 130) / 255), 2.5f, 0, 1.0f);
			drawList->AddText(hudFont, fontSize, ImVec2(dX + padX + 1.0f, dY + padY + 1.0f), IM_COL32(0, 0, 0, (curAlpha * 180) / 255), szDist);
			drawList->AddText(hudFont, fontSize, ImVec2(dX + padX, dY + padY), IM_COL32(190, 220, 240, curAlpha), szDist);
		}
	}
}

void SpecXRay_RenderPerfOverlay(ImDrawList* drawList, int screenW, int screenH, float scale, ImFont* pFontSmall)
{
	(void)screenW;
	(void)screenH;
	if (!drawList || !SpecXRay_IsPerfOverlayActive())
		return;

	ImFont* font = pFontSmall ? pFontSmall : ImGui::GetFont();
	float fontSize = font ? font->FontSize : 12.0f;

	double fps = (g_Perf.avgFrameMs > 0.01) ? (1000.0 / g_Perf.avgFrameMs) : 0.0;
	double worldRestMs = g_Perf.avgFrameMs - g_Perf.avgStudioMs - g_Perf.avgHudMs;
	if (worldRestMs < 0.0) worldRestMs = 0.0;
	bool cullOn = (spec_xray_cull_hidden && spec_xray_cull_hidden->value > 0.0f);

	static cvar_t *s_pPerfFastPath = NULL;
	static bool s_bPerfCheckedFP = false;
	if (!s_bPerfCheckedFP)
	{
		s_bPerfCheckedFP = true;
		if (gEngfuncs.pfnGetCvarPointer)
			s_pPerfFastPath = gEngfuncs.pfnGetCvarPointer("studio_fastpath");
	}
	int fpVal = s_pPerfFastPath ? (int)s_pPerfFastPath->value : -1;

	char line1[224];
	char line2[224];
	char line3[224];
	snprintf(line1, sizeof(line1), "XRay Perf v2.7.1 | %.0f FPS (%.2f ms) | Cull:%s Hook:%s W2S:%s FP:%d",
	         fps, g_Perf.avgFrameMs, cullOn ? "ON" : "OFF",
	         g_Perf.hookReady ? "OK" : "FAIL",
	         g_Perf.usedFastW2S ? "MAT" : "TriAPI", fpVal);
	snprintf(line2, sizeof(line2), "Studio: %.2f ms (Full:%.2f Bones:%.2f Occl:%.2f/%.0ftr SS:%d) | HUD: %.2f ms | World+Rest: %.2f ms",
	         g_Perf.avgStudioMs, g_Perf.avgStudioFullMs, g_Perf.avgStudioBonesMs,
	         g_Perf.avgOcclMs, g_Perf.avgTraces, g_Perf.dispStartSolid, g_Perf.avgHudMs, worldRestMs);
	if (g_Perf.dispSlowFullModel[0])
	{
		snprintf(line3, sizeof(line3), "Models -> Full3D: %d | BonesOnly: %d | Skipped: %d | BonesCap: %d | PeakFull: %s (%.2fms)",
		         g_Perf.dispFull, g_Perf.dispBonesOnly, g_Perf.dispSkipped, g_Perf.dispBonesCaptured,
		         g_Perf.dispSlowFullModel, g_Perf.dispSlowFullMs);
	}
	else
	{
		snprintf(line3, sizeof(line3), "Models -> Full3D: %d | BonesOnly: %d | Skipped: %d | BonesCap: %d",
		         g_Perf.dispFull, g_Perf.dispBonesOnly, g_Perf.dispSkipped, g_Perf.dispBonesCaptured);
	}

	ImVec2 s1 = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, line1);
	ImVec2 s2 = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, line2);
	ImVec2 s3 = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, line3);
	float maxW = s1.x;
	if (s2.x > maxW) maxW = s2.x;
	if (s3.x > maxW) maxW = s3.x;

	float padX = 10.0f * scale;
	float padY = 7.0f * scale;
	float gapY = 3.0f * scale;
	float boxX = 14.0f * scale;
	float boxY = 14.0f * scale;
	float boxW = maxW + padX * 2.0f;
	float boxH = (s1.y + s2.y + s3.y) + gapY * 2.0f + padY * 2.0f;

	drawList->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), IM_COL32(10, 14, 22, 215), 6.0f * scale);
	drawList->AddRect(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), cullOn ? IM_COL32(0, 215, 160, 210) : IM_COL32(245, 165, 35, 210), 6.0f * scale, 0, 1.5f);

	float y = boxY + padY;
	drawList->AddText(font, fontSize, ImVec2(boxX + padX, y), cullOn ? IM_COL32(110, 255, 200, 255) : IM_COL32(255, 210, 110, 255), line1);
	y += s1.y + gapY;
	drawList->AddText(font, fontSize, ImVec2(boxX + padX, y), IM_COL32(225, 235, 245, 255), line2);
	y += s2.y + gapY;
	drawList->AddText(font, fontSize, ImVec2(boxX + padX, y), IM_COL32(175, 215, 255, 255), line3);
}

