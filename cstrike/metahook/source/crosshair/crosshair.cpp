#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <ref_params.h>
#include <triangleapi.h>
#include "crosshair.h"
#include "crosshair_gui.h"
#include "plugins.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <GL/gl.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef VectorCopy
#define VectorCopy(a,b) {(b)[0]=(a)[0];(b)[1]=(a)[1];(b)[2]=(a)[2];}
#endif

// CS 1.6 Weapon Constants
#define CSW_P228        1
#define CSW_SCOUT       3
#define CSW_HEGRENADE   4
#define CSW_XM1014      5
#define CSW_C4          6
#define CSW_MAC10       7
#define CSW_AUG         8
#define CSW_SMOKEGRENADE 9
#define CSW_ELITE       10
#define CSW_FIVESEVEN   11
#define CSW_UMP45       12
#define CSW_SG550       13
#define CSW_GALIL       14
#define CSW_FAMAS       15
#define CSW_USP         16
#define CSW_GLOCK18     17
#define CSW_AWP         18
#define CSW_MP5NAVY     19
#define CSW_M249        20
#define CSW_M3          21
#define CSW_M4A1        22
#define CSW_TMP         23
#define CSW_G3SG1       24
#define CSW_FLASHBANG   25
#define CSW_DEAGLE      26
#define CSW_SG552       27
#define CSW_AK47        28
#define CSW_KNIFE       29
#define CSW_P90         30

#define OBS_NONE         0
#define OBS_CHASE_LOCKED 1
#define OBS_CHASE_FREE   2
#define OBS_ROAMING      3
#define OBS_IN_EYE       4
#define OBS_MAP_FREE     5
#define OBS_MAP_CHASE    6

// Primary Crosshair CVars
static cvar_t *ch_enable = NULL;
static cvar_t *ch_hide_default = NULL;
static cvar_t *ch_size = NULL;
static cvar_t *ch_gap = NULL;
static cvar_t *ch_thickness = NULL;
static cvar_t *ch_dot = NULL;
static cvar_t *ch_dot_size = NULL;
static cvar_t *ch_color = NULL;
static cvar_t *ch_color_r = NULL;
static cvar_t *ch_color_g = NULL;
static cvar_t *ch_color_b = NULL;
static cvar_t *ch_alpha = NULL;
static cvar_t *ch_outline = NULL;
static cvar_t *ch_outline_thickness = NULL;
static cvar_t *ch_t = NULL;
static cvar_t *ch_sniper = NULL;
static cvar_t *ch_sniper_crosshair = NULL;
static cvar_t *ch_spectator = NULL;
static cvar_t *ch_render_mode = NULL;
static cvar_t *ch_rainbow = NULL;
static cvar_t *ch_rainbow_speed = NULL;
static cvar_t *ch_menu_key = NULL;
static cvar_t *ch_menu_key_mods = NULL;

// Damage Counter CVars
static cvar_t *ch_dmg_enable = NULL;
static cvar_t *ch_dmg_font = NULL;
static cvar_t *ch_dmg_size = NULL;
static cvar_t *ch_dmg_duration = NULL;
static cvar_t *ch_dmg_anim = NULL;
static cvar_t *ch_dmg_pos = NULL;
static cvar_t *ch_dmg_color_mode = NULL;
static cvar_t *ch_dmg_custom_r = NULL;
static cvar_t *ch_dmg_custom_g = NULL;
static cvar_t *ch_dmg_custom_b = NULL;
static cvar_t *ch_dmg_show_hs = NULL;
static cvar_t *ch_dmg_outline = NULL;
static cvar_t *ch_dmg_sound = NULL;
static cvar_t *ch_dmg_dist = NULL;

static cvar_t *ch_debug = NULL;

// Second Recoil Crosshair (Follow Recoil) CVars
static cvar_t *ch_recoil = NULL;
static cvar_t *ch_recoil_style = NULL;
static cvar_t *ch_recoil_size = NULL;
static cvar_t *ch_recoil_gap = NULL;
static cvar_t *ch_recoil_thickness = NULL;
static cvar_t *ch_recoil_dot = NULL;
static cvar_t *ch_recoil_dot_size = NULL;
static cvar_t *ch_recoil_color = NULL;
static cvar_t *ch_recoil_color_r = NULL;
static cvar_t *ch_recoil_color_g = NULL;
static cvar_t *ch_recoil_color_b = NULL;
static cvar_t *ch_recoil_alpha = NULL;
static cvar_t *ch_recoil_outline = NULL;
static cvar_t *ch_recoil_outline_thickness = NULL;
static cvar_t *ch_recoil_t = NULL;
static cvar_t *ch_recoil_hide_idle = NULL;
static cvar_t *ch_recoil_smooth = NULL;
static cvar_t *ch_recoil_smooth_speed = NULL;

// GPU Camera Motion Blur CVars
static cvar_t *ch_mb_enable = NULL;
static cvar_t *ch_mb_strength = NULL;
static cvar_t *ch_mb_center_focus = NULL;
static cvar_t *ch_mb_deadzone = NULL;
static cvar_t *ch_mb_samples = NULL;
static cvar_t *ch_mb_half_res = NULL;
static cvar_t *ch_mb_keep_weapon = NULL;
static cvar_t *ch_mb_movement = NULL;

static clientdata_t g_ClientData;
static bool g_bHasClientData = false;
static ref_params_t g_RefParams;
static bool g_bHasRefParams = false;


// Bullet tracer impact tracking from custom_fog.sma
static float g_vLastTracerHit[3] = { 0.0f, 0.0f, 0.0f };
static float g_flLastTracerTime = 0.0f;
static int   g_iTracerCount = 0;
static bool  g_bHasTracerHit = false;

// Recoil crosshair animation & fade state (reset cleanly on respawn / ResetHUD / VidInit)
static float g_flCurrentRecoilX = -1.0f;
static float g_flCurrentRecoilY = -1.0f;
static float g_flRecoilLastFrameTime = 0.0f;
static int   g_iLastRecoilTracerCount = 0;
static float g_flRecoilAlpha = -1.0f;

// Immediate respawn state tracking (bridges ResetHUD/Health -> next HUD_TxferPredictionData)
static bool  g_bRespawnPending = false;
static float g_flRespawnPendingUntil = 0.0f;

static void Crosshair_ResetRecoilState(void)
{
	g_flCurrentRecoilX = -1.0f;
	g_flCurrentRecoilY = -1.0f;
	g_flRecoilLastFrameTime = 0.0f;
	g_iLastRecoilTracerCount = g_iTracerCount;
	g_flRecoilAlpha = -1.0f;
	g_bHasTracerHit = false;
	g_flLastTracerTime = 0.0f;
}

static void* g_pfnDrawCrosshair = NULL;
static BYTE g_bOriginalByte = 0x55;
static bool g_bDefaultCrosshairHooked = false;
static int g_iLastHideState = -1;

static pfnUserMsgHook g_pfnOrigSayText = NULL;

// In-Game Chat Hook for /crosshair, !crosshair, /ch, /menu
static int __MsgFunc_SayText(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize > 2)
	{
		const char* pText = (const char*)pbuf;
		const char* str = pText + 1;
		if (strstr(str, "/crosshair") || strstr(str, "!crosshair") ||
			strstr(str, "/ch") || strstr(str, "!ch") ||
			strstr(str, "/menu") || strstr(str, "!menu"))
		{
			CrosshairGUI_Open();
		}
	}
	if (g_pfnOrigSayText)
		return g_pfnOrigSayText(pszName, iSize, pbuf);
	return 0;
}

// UserMessage Hook for Damage Indicator sent from server AMXX plugin
static pfnUserMsgHook g_pfnOrigMetaDmg = NULL;
static int __MsgFunc_MetaDmg(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 3)
	{
		unsigned char* b = (unsigned char*)pbuf;
		int damage = (int)b[0] | ((int)b[1] << 8);
		int isHeadshot = (int)b[2];
		DamageIndicator_Add(damage, isHeadshot);
	}
	if (g_pfnOrigMetaDmg)
		return g_pfnOrigMetaDmg(pszName, iSize, pbuf);
	return 0;
}

// UserMessage Hook for CS 1.6 Damage user message (when local player takes damage)
static pfnUserMsgHook g_pfnOrigDamage = NULL;
static int __MsgFunc_Damage(const char *pszName, int iSize, void *pbuf)
{
	if (g_pfnOrigDamage)
		return g_pfnOrigDamage(pszName, iSize, pbuf);
	return 0;
}

// UserMessage Hook for ResetHUD (player spawn / round reset -> immediate alive state on frame 0)
static pfnUserMsgHook g_pfnOrigResetHUD = NULL;
static int __MsgFunc_ResetHUD(const char *pszName, int iSize, void *pbuf)
{
	g_ClientData.deadflag = 0;
	if (g_ClientData.health <= 0.0f)
		g_ClientData.health = 100.0f;
	g_ClientData.iuser1 = OBS_NONE;
	if (g_ClientData.fov > 0.0f && g_ClientData.fov < 45.0f)
		g_ClientData.fov = 90.0f;
	memset(g_ClientData.punchangle, 0, sizeof(g_ClientData.punchangle));

	float curTime = gEngfuncs.GetClientTime ? (float)gEngfuncs.GetClientTime() : 0.0f;
	g_bRespawnPending = true;
	g_flRespawnPendingUntil = curTime + 0.25f;
	Crosshair_ResetRecoilState();

	if (g_pfnOrigResetHUD)
		return g_pfnOrigResetHUD(pszName, iSize, pbuf);
	return 0;
}

// UserMessage Hook for Health (immediate HP / alive detection on respawn)
static pfnUserMsgHook g_pfnOrigHealth = NULL;
static int __MsgFunc_Health(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 1)
	{
		const unsigned char *b = (const unsigned char *)pbuf;
		int hp = (int)b[0];
		bool wasDead = (g_ClientData.deadflag != 0 || g_ClientData.health <= 0.0f);
		g_ClientData.health = (float)hp;

		if (hp > 0)
		{
			g_ClientData.deadflag = 0;
			if (wasDead)
			{
				g_ClientData.iuser1 = OBS_NONE;
				float curTime = gEngfuncs.GetClientTime ? (float)gEngfuncs.GetClientTime() : 0.0f;
				g_bRespawnPending = true;
				g_flRespawnPendingUntil = curTime + 0.25f;
				Crosshair_ResetRecoilState();
			}
		}
		else
		{
			g_bRespawnPending = false;
			g_flRespawnPendingUntil = 0.0f;
		}
	}

	if (g_pfnOrigHealth)
		return g_pfnOrigHealth(pszName, iSize, pbuf);
	return 0;
}

// UserMessage Hook for DeathMsg (immediate death detection for local player)
static pfnUserMsgHook g_pfnOrigDeathMsg = NULL;
static int __MsgFunc_DeathMsg(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 2)
	{
		const unsigned char *data = (const unsigned char *)pbuf;
		int victim = (int)data[1];
		cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
		if (pLocal && victim == pLocal->index)
		{
			g_bRespawnPending = false;
			g_flRespawnPendingUntil = 0.0f;
			g_ClientData.deadflag = 1;
			g_ClientData.health = 0.0f;
			g_bHasTracerHit = false;
		}
	}

	if (g_pfnOrigDeathMsg)
		return g_pfnOrigDeathMsg(pszName, iSize, pbuf);
	return 0;
}

// Intercept DirectorMessage (DRC_CMD_MESSAGE = 6) used by custom_fog.sma (send_dhud_reliable / send_dhud_tracer)
void Crosshair_DirectorMessage(int iSize, void *pbuf)
{
	if (!pbuf || iSize < 2)
		return;

	unsigned char *data = (unsigned char *)pbuf;
	// Director message layout: data[0] is command opcode (DRC_CMD_MESSAGE = 6)
	if (data[0] == 6)
	{
		// 0. Ignore Valorant Combat Report & game-mode/upgrade packets (handled by valorant_hud / spec_xray)
		for (int i = 1; i <= iSize - 5; i++)
		{
			if ((data[i] == 'V' && data[i + 1] == 'R' && data[i + 2] == 'E' && data[i + 3] == 'P') ||
				memcmp(data + i, "DMKP:", 5) == 0 ||
				memcmp(data + i, "VIPB:", 5) == 0 ||
				memcmp(data + i, "RETK:", 5) == 0 ||
				memcmp(data + i, "ESCA:", 5) == 0 ||
				memcmp(data + i, "ESCB:", 5) == 0 ||
				memcmp(data + i, "SCOT:", 5) == 0 ||
				memcmp(data + i, "SNOW:", 5) == 0 ||
				memcmp(data + i, "ENDM:", 5) == 0 ||
				memcmp(data + i, "MTIM:", 5) == 0 ||
				memcmp(data + i, "BTAI:", 5) == 0 ||
				memcmp(data + i, "ZEUS:", 5) == 0 ||
				memcmp(data + i, "RINF:", 5) == 0 ||
				memcmp(data + i, "RADR:", 5) == 0 ||
				memcmp(data + i, "MVOT:", 5) == 0 ||
				memcmp(data + i, "HSH:", 4) == 0 ||
				memcmp(data + i, "SK:", 3) == 0)
				return;
		}

		// 1. Check for bullet tracer packet: "TR:x:y:z"
		for (int i = 1; i <= iSize - 5; i++)
		{
			if (data[i] == 'T' && data[i + 1] == 'R' && data[i + 2] == ':')
			{
				float tx = 0.0f, ty = 0.0f, tz = 0.0f;
				if (sscanf((const char *)(data + i + 3), "%f:%f:%f", &tx, &ty, &tz) == 3)
				{
					g_vLastTracerHit[0] = tx;
					g_vLastTracerHit[1] = ty;
					g_vLastTracerHit[2] = tz;
					g_flLastTracerTime = (float)gEngfuncs.GetClientTime();
					g_iTracerCount++;
					g_bHasTracerHit = true;
				}
				return;
			}
		}

		// 2. Check for damage counter packet (must be strictly digits only at payload offset 30)
		if (iSize <= 30)
			return;

		int p = 30;
		while (p < iSize && (data[p] == ' ' || data[p] == '\t'))
			p++;

		int dmgVal = 0;
		int digitCount = 0;
		while (p < iSize && data[p] >= '0' && data[p] <= '9')
		{
			if (dmgVal < 10000)
				dmgVal = dmgVal * 10 + (data[p] - '0');
			digitCount++;
			p++;
		}

		while (p < iSize && (data[p] == ' ' || data[p] == '\t' || data[p] == '\r' || data[p] == '\n'))
			p++;

		if (digitCount > 0 && (p >= iSize || data[p] == '\0') && dmgVal > 0 && dmgVal < 1000)
		{
			int isHs = (dmgVal >= 80) ? 1 : 0;
			DamageIndicator_Add(dmgVal, isHs);
		}
	}
}

static void Cmd_Damage_Test(void)
{
	int testDmg = (rand() % 65) + 15;
	int isHs = (rand() % 4 == 0) ? 1 : 0;
	if (isHs) testDmg = 100 + (rand() % 50);
	DamageIndicator_Add(testDmg, isHs);
	gEngfuncs.Con_Printf("[DamageCounter] Test hit added: %d (HS: %d)\n", testDmg, isHs);
}


// Preset and help commands
static void Cmd_Crosshair_Help(void)
{
	gEngfuncs.Con_Printf("\n================ Custom Crosshair Plugin v1.2 ================\n");
	gEngfuncs.Con_Printf("  [F4] or [INSERT]            - Open In-Game GUI Settings Menu\n");
	gEngfuncs.Con_Printf("  ch_menu                     - Open In-Game GUI Settings Menu\n");
	gEngfuncs.Con_Printf("  Chat: /crosshair, !crosshair- Open In-Game GUI Settings Menu\n");
	gEngfuncs.Con_Printf("  ch_enable <0/1>             - Enable/Disable custom crosshair\n");
	gEngfuncs.Con_Printf("  ch_hide_default <0/1>      - Hide default CS 1.6 crosshair\n");
	gEngfuncs.Con_Printf("  ch_size <int>              - Line length in pixels (default 6)\n");
	gEngfuncs.Con_Printf("  ch_gap <int>               - Center gap in pixels (default 4)\n");
	gEngfuncs.Con_Printf("  ch_thickness <int>         - Line thickness in pixels (default 1)\n");
	gEngfuncs.Con_Printf("  ch_dot <0/1>               - Center dot (0=off, 1=on)\n");
	gEngfuncs.Con_Printf("  ch_dot_size <int>          - Center dot size in pixels (default 2)\n");
	gEngfuncs.Con_Printf("  ch_color \"R G B\"           - Color string (e.g. \"0 255 0\")\n");
	gEngfuncs.Con_Printf("  ch_alpha <0-255>           - Alpha / opacity (default 255)\n");
	gEngfuncs.Con_Printf("  ch_outline <0/1>           - Black outline (0=off, 1=on)\n");
	gEngfuncs.Con_Printf("  ch_outline_thickness <int> - Outline thickness (default 1)\n");
	gEngfuncs.Con_Printf("  ch_t <0/1>                 - T-style crosshair without top line\n");
	gEngfuncs.Con_Printf("  ch_sniper_crosshair <0/1>  - Draw crosshair on unscoped AWP/Scout\n");
	gEngfuncs.Con_Printf("  ch_render_mode <0/1/2>     - 0=OpenGL, 1=Engine, 2=Both (default 2)\n");
	gEngfuncs.Con_Printf("  ch_debug <0/1>             - Print debug info to console\n");
	gEngfuncs.Con_Printf("==============================================================\n\n");
}

static void Cmd_Crosshair_Preset(void)
{
	if (gEngfuncs.Cmd_Argc() < 2)
	{
		gEngfuncs.Con_Printf("Usage: ch_preset <dot | small | medium | large | t>\n");
		return;
	}

	const char* preset = gEngfuncs.Cmd_Argv(1);
	if (!stricmp(preset, "dot"))
	{
		CrosshairGUI_ApplyPreset(2);
		gEngfuncs.Con_Printf("[Crosshair] Applied 'dot' preset\n");
	}
	else if (!stricmp(preset, "small"))
	{
		CrosshairGUI_ApplyPreset(0);
		gEngfuncs.Con_Printf("[Crosshair] Applied 'small' preset\n");
	}
	else if (!stricmp(preset, "medium"))
	{
		CrosshairGUI_ApplyPreset(1);
		gEngfuncs.Con_Printf("[Crosshair] Applied 'medium' preset\n");
	}
	else if (!stricmp(preset, "large"))
	{
		CrosshairGUI_ApplyPreset(7);
		gEngfuncs.Con_Printf("[Crosshair] Applied 'large' preset\n");
	}
	else if (!stricmp(preset, "t"))
	{
		CrosshairGUI_ApplyPreset(6);
		gEngfuncs.Con_Printf("[Crosshair] Applied 't' preset\n");
	}
	else
	{
		gEngfuncs.Con_Printf("Unknown preset '%s'. Available: dot, small, medium, large, t\n", preset);
	}
}

static void Cmd_Crosshair_Color_Green(void)
{
	gEngfuncs.Cvar_Set("ch_color", "0 255 0");
	gEngfuncs.Cvar_SetValue("ch_color_r", 0.0f);
	gEngfuncs.Cvar_SetValue("ch_color_g", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_b", 0.0f);
}

static void Cmd_Crosshair_Color_Red(void)
{
	gEngfuncs.Cvar_Set("ch_color", "255 0 0");
	gEngfuncs.Cvar_SetValue("ch_color_r", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_g", 0.0f);
	gEngfuncs.Cvar_SetValue("ch_color_b", 0.0f);
}

static void Cmd_Crosshair_Color_Cyan(void)
{
	gEngfuncs.Cvar_Set("ch_color", "0 255 255");
	gEngfuncs.Cvar_SetValue("ch_color_r", 0.0f);
	gEngfuncs.Cvar_SetValue("ch_color_g", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_b", 255.0f);
}

static void Cmd_Crosshair_Color_Yellow(void)
{
	gEngfuncs.Cvar_Set("ch_color", "255 255 0");
	gEngfuncs.Cvar_SetValue("ch_color_r", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_g", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_b", 0.0f);
}

static void Cmd_Crosshair_Color_White(void)
{
	gEngfuncs.Cvar_Set("ch_color", "255 255 255");
	gEngfuncs.Cvar_SetValue("ch_color_r", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_g", 255.0f);
	gEngfuncs.Cvar_SetValue("ch_color_b", 255.0f);
}

static cvar_t* RegisterCVar(const char* name, const char* defaultValue, int flags)
{
	cvar_t* pCvar = gEngfuncs.pfnGetCvarPointer(name);
	if (!pCvar)
	{
		pCvar = gEngfuncs.pfnRegisterVariable(name, defaultValue, flags);
	}
	return pCvar;
}

// Lifecycle implementations
void Crosshair_Init(void)
{
	ch_enable = RegisterCVar("ch_enable", "1", FCVAR_ARCHIVE);
	ch_hide_default = RegisterCVar("ch_hide_default", "1", FCVAR_ARCHIVE);
	ch_size = RegisterCVar("ch_size", "6", FCVAR_ARCHIVE);
	ch_gap = RegisterCVar("ch_gap", "4", FCVAR_ARCHIVE);
	ch_thickness = RegisterCVar("ch_thickness", "1", FCVAR_ARCHIVE);
	ch_dot = RegisterCVar("ch_dot", "0", FCVAR_ARCHIVE);
	ch_dot_size = RegisterCVar("ch_dot_size", "2", FCVAR_ARCHIVE);
	ch_color = RegisterCVar("ch_color", "0 255 0", FCVAR_ARCHIVE);
	ch_color_r = RegisterCVar("ch_color_r", "0", FCVAR_ARCHIVE);
	ch_color_g = RegisterCVar("ch_color_g", "255", FCVAR_ARCHIVE);
	ch_color_b = RegisterCVar("ch_color_b", "0", FCVAR_ARCHIVE);
	ch_alpha = RegisterCVar("ch_alpha", "255", FCVAR_ARCHIVE);
	ch_outline = RegisterCVar("ch_outline", "1", FCVAR_ARCHIVE);
	ch_outline_thickness = RegisterCVar("ch_outline_thickness", "1", FCVAR_ARCHIVE);
	ch_t = RegisterCVar("ch_t", "0", FCVAR_ARCHIVE);
	ch_sniper = RegisterCVar("ch_sniper", "0", FCVAR_ARCHIVE);
	ch_sniper_crosshair = RegisterCVar("ch_sniper_crosshair", "0", FCVAR_ARCHIVE);
	ch_spectator = RegisterCVar("ch_spectator", "1", FCVAR_ARCHIVE);
	ch_render_mode = RegisterCVar("ch_render_mode", "2", FCVAR_ARCHIVE);
	ch_rainbow = RegisterCVar("ch_rainbow", "0", FCVAR_ARCHIVE);
	ch_rainbow_speed = RegisterCVar("ch_rainbow_speed", "20", FCVAR_ARCHIVE);
	ch_menu_key = RegisterCVar("ch_menu_key", "0", FCVAR_ARCHIVE); // Default 0 (disabled, managed by master_menu)
	ch_menu_key_mods = RegisterCVar("ch_menu_key_mods", "0", FCVAR_ARCHIVE); // 0=None, 1=Ctrl, 2=Shift, 4=Alt

	// Register Damage Counter CVars
	ch_dmg_enable = RegisterCVar("ch_dmg_enable", "1", FCVAR_ARCHIVE);
	ch_dmg_font = RegisterCVar("ch_dmg_font", "0", FCVAR_ARCHIVE);
	ch_dmg_size = RegisterCVar("ch_dmg_size", "22", FCVAR_ARCHIVE);
	ch_dmg_duration = RegisterCVar("ch_dmg_duration", "12", FCVAR_ARCHIVE);
	ch_dmg_anim = RegisterCVar("ch_dmg_anim", "1", FCVAR_ARCHIVE);
	ch_dmg_pos = RegisterCVar("ch_dmg_pos", "0", FCVAR_ARCHIVE);
	ch_dmg_color_mode = RegisterCVar("ch_dmg_color_mode", "0", FCVAR_ARCHIVE);
	ch_dmg_custom_r = RegisterCVar("ch_dmg_custom_r", "255", FCVAR_ARCHIVE);
	ch_dmg_custom_g = RegisterCVar("ch_dmg_custom_g", "215", FCVAR_ARCHIVE);
	ch_dmg_custom_b = RegisterCVar("ch_dmg_custom_b", "0", FCVAR_ARCHIVE);
	ch_dmg_show_hs = RegisterCVar("ch_dmg_show_hs", "1", FCVAR_ARCHIVE);
	ch_dmg_outline = RegisterCVar("ch_dmg_outline", "2", FCVAR_ARCHIVE);
	ch_dmg_sound = RegisterCVar("ch_dmg_sound", "1", FCVAR_ARCHIVE);
	ch_dmg_dist = RegisterCVar("ch_dmg_dist", "12", FCVAR_ARCHIVE);

	ch_debug = RegisterCVar("ch_debug", "0", 0);

	// Register Second Recoil Crosshair (Follow Recoil) CVars
	ch_recoil = RegisterCVar("ch_recoil", "1", FCVAR_ARCHIVE);
	ch_recoil_style = RegisterCVar("ch_recoil_style", "0", FCVAR_ARCHIVE); // 0=Dot, 1=Cross, 2=Circle, 3=Clone
	ch_recoil_size = RegisterCVar("ch_recoil_size", "5", FCVAR_ARCHIVE);
	ch_recoil_gap = RegisterCVar("ch_recoil_gap", "3", FCVAR_ARCHIVE);
	ch_recoil_thickness = RegisterCVar("ch_recoil_thickness", "1", FCVAR_ARCHIVE);
	ch_recoil_dot = RegisterCVar("ch_recoil_dot", "1", FCVAR_ARCHIVE);
	ch_recoil_dot_size = RegisterCVar("ch_recoil_dot_size", "3", FCVAR_ARCHIVE);
	ch_recoil_color = RegisterCVar("ch_recoil_color", "255 75 75", FCVAR_ARCHIVE);
	ch_recoil_color_r = RegisterCVar("ch_recoil_color_r", "255", FCVAR_ARCHIVE);
	ch_recoil_color_g = RegisterCVar("ch_recoil_color_g", "75", FCVAR_ARCHIVE);
	ch_recoil_color_b = RegisterCVar("ch_recoil_color_b", "75", FCVAR_ARCHIVE);
	ch_recoil_alpha = RegisterCVar("ch_recoil_alpha", "240", FCVAR_ARCHIVE);
	ch_recoil_outline = RegisterCVar("ch_recoil_outline", "1", FCVAR_ARCHIVE);
	ch_recoil_outline_thickness = RegisterCVar("ch_recoil_outline_thickness", "1", FCVAR_ARCHIVE);
	ch_recoil_t = RegisterCVar("ch_recoil_t", "0", FCVAR_ARCHIVE);
	ch_recoil_hide_idle = RegisterCVar("ch_recoil_hide_idle", "0", FCVAR_ARCHIVE);
	ch_recoil_smooth = RegisterCVar("ch_recoil_smooth", "1", FCVAR_ARCHIVE);
	ch_recoil_smooth_speed = RegisterCVar("ch_recoil_smooth_speed", "38", FCVAR_ARCHIVE);

	// Register GPU Camera Motion Blur CVars
	ch_mb_enable = RegisterCVar("ch_mb_enable", "1", FCVAR_ARCHIVE);
	ch_mb_strength = RegisterCVar("ch_mb_strength", "100", FCVAR_ARCHIVE);
	ch_mb_center_focus = RegisterCVar("ch_mb_center_focus", "30", FCVAR_ARCHIVE);
	ch_mb_deadzone = RegisterCVar("ch_mb_deadzone", "6", FCVAR_ARCHIVE);
	ch_mb_samples = RegisterCVar("ch_mb_samples", "8", FCVAR_ARCHIVE);
	ch_mb_half_res = RegisterCVar("ch_mb_half_res", "1", FCVAR_ARCHIVE);
	ch_mb_keep_weapon = RegisterCVar("ch_mb_keep_weapon", "1", FCVAR_ARCHIVE);
	ch_mb_movement = RegisterCVar("ch_mb_movement", "0", FCVAR_ARCHIVE);

	// Register shared Valorant HUD CVars so they are accessible and loaded immediately
	RegisterCVar("vh_scale", "1.0", FCVAR_ARCHIVE);
	RegisterCVar("vh_ammo_offset_x", "0", FCVAR_ARCHIVE);

	gEngfuncs.pfnAddCommand("ch_help", Cmd_Crosshair_Help);
	gEngfuncs.pfnAddCommand("ch_preset", Cmd_Crosshair_Preset);
	gEngfuncs.pfnAddCommand("ch_color_green", Cmd_Crosshair_Color_Green);
	gEngfuncs.pfnAddCommand("ch_color_red", Cmd_Crosshair_Color_Red);
	gEngfuncs.pfnAddCommand("ch_color_cyan", Cmd_Crosshair_Color_Cyan);
	gEngfuncs.pfnAddCommand("ch_color_yellow", Cmd_Crosshair_Color_Yellow);
	gEngfuncs.pfnAddCommand("ch_color_white", Cmd_Crosshair_Color_White);

	// Register GUI commands & initialize GUI module
	CrosshairGUI_Init();

	gEngfuncs.pfnAddCommand("dmg_test", Cmd_Damage_Test);
	gEngfuncs.pfnAddCommand("damage_test", Cmd_Damage_Test);

	// Hook in-game chat and player lifecycle user messages
	if (g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
	{
		g_pfnOrigSayText  = g_pMetaHookAPI->HookUserMsg("SayText", __MsgFunc_SayText);
		g_pfnOrigMetaDmg  = g_pMetaHookAPI->HookUserMsg("MetaDmg", __MsgFunc_MetaDmg);
		g_pfnOrigDamage   = g_pMetaHookAPI->HookUserMsg("Damage", __MsgFunc_Damage);
		g_pfnOrigResetHUD = g_pMetaHookAPI->HookUserMsg("ResetHUD", __MsgFunc_ResetHUD);
		g_pfnOrigHealth   = g_pMetaHookAPI->HookUserMsg("Health", __MsgFunc_Health);
		g_pfnOrigDeathMsg = g_pMetaHookAPI->HookUserMsg("DeathMsg", __MsgFunc_DeathMsg);
	}

	memset(&g_ClientData, 0, sizeof(g_ClientData));
	g_ClientData.health = 100.0f;
	g_bHasClientData = false;
	memset(&g_RefParams, 0, sizeof(g_RefParams));
	g_bHasRefParams = false;

	gEngfuncs.Con_Printf("\n============================================================\n");
	gEngfuncs.Con_Printf("  [MetaHook] Custom Crosshair & GPU Motion Blur v1.5 loaded!\n");
	gEngfuncs.Con_Printf("  -> Feature: Dynamic Follow Recoil Crosshair & GLSL Motion Blur.\n");
	gEngfuncs.Con_Printf("  -> Press [F4] or [INSERT] in game to open GUI Settings Menu.\n");
	gEngfuncs.Con_Printf("  -> Or type 'ch_menu' in console, or '/crosshair' in chat.\n");
	gEngfuncs.Con_Printf("============================================================\n\n");
}

// ============================================================================
// GPU CAMERA VELOCITY MOTION BLUR ENGINE (OpenGL 2.0 GLSL Post-Process)
// ============================================================================
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_TEXTURE1
#define GL_TEXTURE1 0x84C1
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0 0x8CE0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_FRAMEBUFFER_BINDING
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#endif
#ifndef GL_RGBA8
#define GL_RGBA8 0x8058
#endif

typedef char GLchar_mb;
typedef GLuint (APIENTRY *PFN_glCreateShader_MB)(GLenum type);
typedef void   (APIENTRY *PFN_glShaderSource_MB)(GLuint shader, GLsizei count, const GLchar_mb* const* string, const GLint* length);
typedef void   (APIENTRY *PFN_glCompileShader_MB)(GLuint shader);
typedef void   (APIENTRY *PFN_glGetShaderiv_MB)(GLuint shader, GLenum pname, GLint* params);
typedef void   (APIENTRY *PFN_glGetShaderInfoLog_MB)(GLuint shader, GLsizei bufSize, GLsizei* length, GLchar_mb* infoLog);
typedef GLuint (APIENTRY *PFN_glCreateProgram_MB)(void);
typedef void   (APIENTRY *PFN_glAttachShader_MB)(GLuint program, GLuint shader);
typedef void   (APIENTRY *PFN_glLinkProgram_MB)(GLuint program);
typedef void   (APIENTRY *PFN_glGetProgramiv_MB)(GLuint program, GLenum pname, GLint* params);
typedef void   (APIENTRY *PFN_glUseProgram_MB)(GLuint program);
typedef void   (APIENTRY *PFN_glDeleteShader_MB)(GLuint shader);
typedef void   (APIENTRY *PFN_glDeleteProgram_MB)(GLuint program);
typedef GLboolean (APIENTRY *PFN_glIsProgram_MB)(GLuint program);
typedef GLint  (APIENTRY *PFN_glGetUniformLocation_MB)(GLuint program, const GLchar_mb* name);
typedef void   (APIENTRY *PFN_glUniform1i_MB)(GLint location, GLint v0);
typedef void   (APIENTRY *PFN_glUniform1f_MB)(GLint location, GLfloat v0);
typedef void   (APIENTRY *PFN_glUniform2f_MB)(GLint location, GLfloat v0, GLfloat v1);
typedef void   (APIENTRY *PFN_glActiveTexture_MB)(GLenum texture);
typedef void   (APIENTRY *PFN_glGenFramebuffers_MB)(GLsizei n, GLuint *framebuffers);
typedef void   (APIENTRY *PFN_glDeleteFramebuffers_MB)(GLsizei n, const GLuint *framebuffers);
typedef void   (APIENTRY *PFN_glBindFramebuffer_MB)(GLenum target, GLuint framebuffer);
typedef void   (APIENTRY *PFN_glFramebufferTexture2D_MB)(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
typedef GLenum (APIENTRY *PFN_glCheckFramebufferStatus_MB)(GLenum target);

static PFN_glCreateShader_MB       pglCreateShader       = NULL;
static PFN_glShaderSource_MB       pglShaderSource       = NULL;
static PFN_glCompileShader_MB      pglCompileShader      = NULL;
static PFN_glGetShaderiv_MB        pglGetShaderiv        = NULL;
static PFN_glGetShaderInfoLog_MB   pglGetShaderInfoLog   = NULL;
static PFN_glCreateProgram_MB      pglCreateProgram      = NULL;
static PFN_glAttachShader_MB       pglAttachShader       = NULL;
static PFN_glLinkProgram_MB        pglLinkProgram        = NULL;
static PFN_glGetProgramiv_MB       pglGetProgramiv       = NULL;
static PFN_glUseProgram_MB         pglUseProgram         = NULL;
static PFN_glDeleteShader_MB       pglDeleteShader       = NULL;
static PFN_glDeleteProgram_MB      pglDeleteProgram      = NULL;
static PFN_glIsProgram_MB          pglIsProgram          = NULL;
static PFN_glGetUniformLocation_MB pglGetUniformLocation = NULL;
static PFN_glUniform1i_MB          pglUniform1i          = NULL;
static PFN_glUniform1f_MB          pglUniform1f          = NULL;
static PFN_glUniform2f_MB          pglUniform2f          = NULL;
static PFN_glActiveTexture_MB      pglActiveTexture      = NULL;
static PFN_glGenFramebuffers_MB        pglGenFramebuffers        = NULL;
static PFN_glDeleteFramebuffers_MB     pglDeleteFramebuffers     = NULL;
static PFN_glBindFramebuffer_MB        pglBindFramebuffer        = NULL;
static PFN_glFramebufferTexture2D_MB   pglFramebufferTexture2D   = NULL;
static PFN_glCheckFramebufferStatus_MB pglCheckFramebufferStatus = NULL;

static bool   g_bMBGLProcsLoaded = false;
static bool   g_bMBShaderFailed  = false;
static bool   g_bMBHasFBO        = false;
static GLuint g_uiMBProgram      = 0;
static GLuint g_uiMBScreenTex    = 0;
static int    g_iMBTexWidth      = 0;
static int    g_iMBTexHeight     = 0;

static GLuint g_uiMBFBO          = 0;
static GLuint g_uiMBHalfTex      = 0;
static int    g_iMBHalfWidth     = 0;
static int    g_iMBHalfHeight    = 0;

static GLint  g_uLocScreenTex    = -1;
static GLint  g_uLocBlurVec      = -1;
static GLint  g_uLocRollVel      = -1;
static GLint  g_uLocForwardVel   = -1;
static GLint  g_uLocCenterFocus  = -1;
static GLint  g_uLocAspect       = -1;
static GLint  g_uLocFrameSeed    = -1;
static GLint  g_uLocSamples      = -1;

// Camera Velocity Tracking State
static bool   g_bHasPreRefdefAngles = false;
static float  g_vPreRefdefAngles[3] = { 0.0f, 0.0f, 0.0f };
static bool   g_bHasPrevCamState    = false;
static float  g_vPrevCamAngles[3]   = { 0.0f, 0.0f, 0.0f };
static float  g_vPrevCamOrigin[3]   = { 0.0f, 0.0f, 0.0f };

static float  g_flSmoothVelYaw      = 0.0f;
static float  g_flSmoothVelPitch    = 0.0f;
static float  g_flSmoothVelRoll     = 0.0f;
static float  g_flSmoothVelForward  = 0.0f;

static float  g_flFrameBlurVecX     = 0.0f;
static float  g_flFrameBlurVecY     = 0.0f;
static float  g_flFrameRollVel      = 0.0f;
static float  g_flFrameForwardVel   = 0.0f;
static bool   g_bFrameHasActiveBlur = false;
static bool   g_bMotionBlurAppliedThisFrame = false;
static unsigned int g_uMBFrameCounter = 0;

static LARGE_INTEGER g_MBTimerFreq  = { 0 };
static LARGE_INTEGER g_MBLastTick   = { 0 };
static bool   g_bMBTimerInit        = false;
static double g_dMBPreviewStartTime = 0.0;
static double g_dMBPreviewEndTime   = 0.0;
static bool   g_bMBPreviewCameraPan = false;
static bool   g_bMBHasSavedAngles   = false;
static float  g_vMBSavedAngles[3]   = { 0.0f, 0.0f, 0.0f };

static void Math_AngleVectors(const float angles[3], float forward[3], float right[3], float up[3]);

static double MotionBlur_GetTimeSec(void)
{
	if (!g_bMBTimerInit)
	{
		QueryPerformanceFrequency(&g_MBTimerFreq);
		QueryPerformanceCounter(&g_MBLastTick);
		g_bMBTimerInit = true;
	}
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (double)now.QuadPart / (double)(g_MBTimerFreq.QuadPart > 0 ? g_MBTimerFreq.QuadPart : 1);
}

void MotionBlur_TriggerPreview(float durationSec)
{
	double now = MotionBlur_GetTimeSec();
	if (now >= g_dMBPreviewEndTime)
	{
		g_dMBPreviewStartTime = now;
		if (durationSec >= 0.8f)
		{
			gEngfuncs.GetViewAngles(g_vMBSavedAngles);
			g_bMBHasSavedAngles = true;
			g_bMBPreviewCameraPan = true;
		}
	}
	else if (durationSec >= 0.8f && !g_bMBPreviewCameraPan)
	{
		gEngfuncs.GetViewAngles(g_vMBSavedAngles);
		g_bMBHasSavedAngles = true;
		g_bMBPreviewCameraPan = true;
		g_dMBPreviewStartTime = now;
	}

	double targetEnd = now + (double)durationSec;
	if (targetEnd > g_dMBPreviewEndTime)
		g_dMBPreviewEndTime = targetEnd;
}

bool MotionBlur_IsPreviewActive(void)
{
	if (g_dMBPreviewEndTime <= 0.0)
		return false;
	return (MotionBlur_GetTimeSec() < g_dMBPreviewEndTime);
}

float MotionBlur_GetPreviewPhase(void)
{
	double now = MotionBlur_GetTimeSec();
	if (now >= g_dMBPreviewEndTime || g_dMBPreviewEndTime <= g_dMBPreviewStartTime)
		return 0.0f;

	double total = g_dMBPreviewEndTime - g_dMBPreviewStartTime;
	if (total < 0.1) total = 0.1;
	float u = (float)((now - g_dMBPreviewStartTime) / total);
	if (u < 0.0f) u = 0.0f;
	if (u > 1.0f) u = 1.0f;

	float env = sinf(u * (float)M_PI);
	return sinf(u * (float)M_PI * 4.0f) * env;
}

static inline float MotionBlur_AngleDelta(float a, float b)
{
	float d = fmodf(a - b, 360.0f);
	if (d > 180.0f)  d -= 360.0f;
	if (d < -180.0f) d += 360.0f;
	return d;
}

static const char* g_szMotionBlurVS =
	"#version 120\n"
	"void main()\n"
	"{\n"
	"    gl_TexCoord[0] = gl_MultiTexCoord0;\n"
	"    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
	"}\n";

static const char* g_szMotionBlurFS =
	"#version 120\n"
	"uniform sampler2D u_ScreenTex;\n"
	"uniform vec2 u_BlurVec;\n"
	"uniform float u_RollVel;\n"
	"uniform float u_ForwardVel;\n"
	"uniform float u_CenterFocus;\n"
	"uniform float u_Aspect;\n"
	"uniform float u_FrameSeed;\n"
	"uniform float u_Samples;\n"
	"\n"
	"float InterleavedGradientNoise(vec2 pixelPos)\n"
	"{\n"
	"    vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);\n"
	"    return fract(magic.z * fract(dot(pixelPos, magic.xy)));\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"    vec2 uv = gl_TexCoord[0].xy;\n"
	"    vec2 p = uv * 2.0 - 1.0;\n"
	"\n"
	"    // True 3D perspective camera optical flow (rectilinear projection homography derivative)\n"
	"    float kPersp = 0.30;\n"
	"    vec2 flow;\n"
	"    flow.x = u_BlurVec.x * (1.0 + kPersp * p.x * p.x) + u_BlurVec.y * (kPersp * 0.5 * p.x * p.y);\n"
	"    flow.y = u_BlurVec.y * (1.0 + kPersp * p.y * p.y) + u_BlurVec.x * (kPersp * 0.5 * p.x * p.y);\n"
	"\n"
	"    // Optional movement radial optical flow & strafe banking\n"
	"    flow += p * u_ForwardVel;\n"
	"    vec2 aspectP = vec2(p.x * u_Aspect, p.y);\n"
	"    flow += vec2(-aspectP.y, aspectP.x / max(u_Aspect, 0.1)) * u_RollVel;\n"
	"\n"
	"    // Foveated crosshair focus: keep central aiming zone cleaner while peripheral vision blurs smoothly\n"
	"    float distFromCenter = length(aspectP);\n"
	"    float centerAtten = mix(1.0, smoothstep(0.03, 0.45, distFromCenter), u_CenterFocus);\n"
	"    flow *= centerAtten;\n"
	"\n"
	"    // Early exit if local pixel motion is negligible (alpha=0 preserves native framebuffer in composite)\n"
	"    if (dot(flow, flow) < 0.00000002)\n"
	"    {\n"
	"        gl_FragColor = vec4(texture2D(u_ScreenTex, uv).rgb, 0.0);\n"
	"        return;\n"
	"    }\n"
	"\n"
	"    // Sub-sample jitter via Jimenez Interleaved Gradient Noise (eliminates banding at high turn speeds)\n"
	"    float jitter = InterleavedGradientNoise(gl_FragCoord.xy + vec2(u_FrameSeed * 47.0, u_FrameSeed * 19.0)) - 0.5;\n"
	"\n"
	"    vec3 accumLinear = vec3(0.0);\n"
	"    vec3 accumGamma2 = vec3(0.0);\n"
	"    float accumWeight = 0.0;\n"
	"\n"
	"    int nSamples = int(clamp(u_Samples, 6.0, 16.0));\n"
	"    float invN = 1.0 / float(nSamples);\n"
	"\n"
	"    for (int i = 0; i < 16; ++i)\n"
	"    {\n"
	"        if (i >= nSamples) break;\n"
	"        float t = ((float(i) + 0.5 + jitter * 0.78) * invN) - 0.5;\n"
	"\n"
	"        // Fast polynomial Gaussian shutter profile (matches exp(-2.35 * t * t) with <0.4% error, no transcendental ALU calls)\n"
	"        float t2 = t * t;\n"
	"        float w = 1.0 - t2 * (2.25 - 1.9 * t2);\n"
	"\n"
	"        vec2 sampleUV = clamp(uv + flow * t, vec2(0.001, 0.001), vec2(0.999, 0.999));\n"
	"        vec3 sCol = texture2D(u_ScreenTex, sampleUV).rgb;\n"
	"\n"
	"        accumLinear += sCol * w;\n"
	"        accumGamma2 += (sCol * sCol) * w;\n"
	"        accumWeight += w;\n"
	"    }\n"
	"\n"
	"    float invW = 1.0 / max(accumWeight, 0.0001);\n"
	"    vec3 avgLin = accumLinear * invW;\n"
	"    vec3 avgRms = sqrt(max(accumGamma2 * invW, vec3(0.0)));\n"
	"    // Perceptual highlight-preserving blend (gamma ~1.7) so bright edges never look muddy\n"
	"    vec3 finalColor = mix(avgLin, avgRms, 0.60);\n"
	"\n"
	"    // Alpha blend mask: smooth transition from unblurred areas (alpha=0, keeping native full-res) to blurred areas\n"
	"    float flowLen = length(flow);\n"
	"    float motionAmount = smoothstep(0.0006, 0.0035, flowLen);\n"
	"    float blurMask = motionAmount * centerAtten;\n"
	"\n"
	"    gl_FragColor = vec4(finalColor, blurMask);\n"
	"}\n";

static bool MotionBlur_InitGLShader(void)
{
	if (g_bMBShaderFailed)
		return false;

	if (!g_bMBGLProcsLoaded)
	{
		pglCreateShader       = (PFN_glCreateShader_MB)wglGetProcAddress("glCreateShader");
		pglShaderSource       = (PFN_glShaderSource_MB)wglGetProcAddress("glShaderSource");
		pglCompileShader      = (PFN_glCompileShader_MB)wglGetProcAddress("glCompileShader");
		pglGetShaderiv        = (PFN_glGetShaderiv_MB)wglGetProcAddress("glGetShaderiv");
		pglGetShaderInfoLog   = (PFN_glGetShaderInfoLog_MB)wglGetProcAddress("glGetShaderInfoLog");
		pglCreateProgram      = (PFN_glCreateProgram_MB)wglGetProcAddress("glCreateProgram");
		pglAttachShader       = (PFN_glAttachShader_MB)wglGetProcAddress("glAttachShader");
		pglLinkProgram        = (PFN_glLinkProgram_MB)wglGetProcAddress("glLinkProgram");
		pglGetProgramiv       = (PFN_glGetProgramiv_MB)wglGetProcAddress("glGetProgramiv");
		pglUseProgram         = (PFN_glUseProgram_MB)wglGetProcAddress("glUseProgram");
		pglDeleteShader       = (PFN_glDeleteShader_MB)wglGetProcAddress("glDeleteShader");
		pglDeleteProgram      = (PFN_glDeleteProgram_MB)wglGetProcAddress("glDeleteProgram");
		pglIsProgram          = (PFN_glIsProgram_MB)wglGetProcAddress("glIsProgram");
		pglGetUniformLocation = (PFN_glGetUniformLocation_MB)wglGetProcAddress("glGetUniformLocation");
		pglUniform1i          = (PFN_glUniform1i_MB)wglGetProcAddress("glUniform1i");
		pglUniform1f          = (PFN_glUniform1f_MB)wglGetProcAddress("glUniform1f");
		pglUniform2f          = (PFN_glUniform2f_MB)wglGetProcAddress("glUniform2f");
		pglActiveTexture      = (PFN_glActiveTexture_MB)wglGetProcAddress("glActiveTexture");
		if (!pglActiveTexture)
			pglActiveTexture = (PFN_glActiveTexture_MB)wglGetProcAddress("glActiveTextureARB");

		pglGenFramebuffers    = (PFN_glGenFramebuffers_MB)wglGetProcAddress("glGenFramebuffers");
		if (!pglGenFramebuffers)
			pglGenFramebuffers = (PFN_glGenFramebuffers_MB)wglGetProcAddress("glGenFramebuffersEXT");

		pglDeleteFramebuffers = (PFN_glDeleteFramebuffers_MB)wglGetProcAddress("glDeleteFramebuffers");
		if (!pglDeleteFramebuffers)
			pglDeleteFramebuffers = (PFN_glDeleteFramebuffers_MB)wglGetProcAddress("glDeleteFramebuffersEXT");

		pglBindFramebuffer    = (PFN_glBindFramebuffer_MB)wglGetProcAddress("glBindFramebuffer");
		if (!pglBindFramebuffer)
			pglBindFramebuffer = (PFN_glBindFramebuffer_MB)wglGetProcAddress("glBindFramebufferEXT");

		pglFramebufferTexture2D = (PFN_glFramebufferTexture2D_MB)wglGetProcAddress("glFramebufferTexture2D");
		if (!pglFramebufferTexture2D)
			pglFramebufferTexture2D = (PFN_glFramebufferTexture2D_MB)wglGetProcAddress("glFramebufferTexture2DEXT");

		pglCheckFramebufferStatus = (PFN_glCheckFramebufferStatus_MB)wglGetProcAddress("glCheckFramebufferStatus");
		if (!pglCheckFramebufferStatus)
			pglCheckFramebufferStatus = (PFN_glCheckFramebufferStatus_MB)wglGetProcAddress("glCheckFramebufferStatusEXT");

		g_bMBHasFBO = (pglGenFramebuffers && pglDeleteFramebuffers && pglBindFramebuffer && pglFramebufferTexture2D && pglCheckFramebufferStatus);

		g_bMBGLProcsLoaded = true;
	}

	if (!pglCreateShader || !pglShaderSource || !pglCompileShader || !pglCreateProgram ||
	    !pglAttachShader || !pglLinkProgram || !pglUseProgram || !pglGetUniformLocation)
	{
		g_bMBShaderFailed = true;
		return false;
	}

	if (g_uiMBProgram != 0 && (!pglIsProgram || pglIsProgram(g_uiMBProgram)))
		return true;

	GLuint vs = pglCreateShader(GL_VERTEX_SHADER);
	pglShaderSource(vs, 1, &g_szMotionBlurVS, NULL);
	pglCompileShader(vs);
	GLint vsOk = 0;
	pglGetShaderiv(vs, GL_COMPILE_STATUS, &vsOk);
	if (!vsOk)
	{
		pglDeleteShader(vs);
		g_bMBShaderFailed = true;
		return false;
	}

	GLuint fs = pglCreateShader(GL_FRAGMENT_SHADER);
	pglShaderSource(fs, 1, &g_szMotionBlurFS, NULL);
	pglCompileShader(fs);
	GLint fsOk = 0;
	pglGetShaderiv(fs, GL_COMPILE_STATUS, &fsOk);
	if (!fsOk)
	{
		if (pglGetShaderInfoLog)
		{
			char logBuf[512] = { 0 };
			pglGetShaderInfoLog(fs, sizeof(logBuf) - 1, NULL, logBuf);
			gEngfuncs.Con_Printf("[MotionBlur] FS compile error: %s\n", logBuf);
		}
		pglDeleteShader(vs);
		pglDeleteShader(fs);
		g_bMBShaderFailed = true;
		return false;
	}

	GLuint prog = pglCreateProgram();
	pglAttachShader(prog, vs);
	pglAttachShader(prog, fs);
	pglLinkProgram(prog);

	pglDeleteShader(vs);
	pglDeleteShader(fs);

	GLint linkOk = 0;
	pglGetProgramiv(prog, GL_LINK_STATUS, &linkOk);
	if (!linkOk)
	{
		pglDeleteProgram(prog);
		g_bMBShaderFailed = true;
		return false;
	}

	g_uiMBProgram     = prog;
	g_uLocScreenTex   = pglGetUniformLocation(prog, "u_ScreenTex");
	g_uLocBlurVec     = pglGetUniformLocation(prog, "u_BlurVec");
	g_uLocRollVel     = pglGetUniformLocation(prog, "u_RollVel");
	g_uLocForwardVel  = pglGetUniformLocation(prog, "u_ForwardVel");
	g_uLocCenterFocus = pglGetUniformLocation(prog, "u_CenterFocus");
	g_uLocAspect      = pglGetUniformLocation(prog, "u_Aspect");
	g_uLocFrameSeed   = pglGetUniformLocation(prog, "u_FrameSeed");
	g_uLocSamples     = pglGetUniformLocation(prog, "u_Samples");

	gEngfuncs.Con_Printf("[MotionBlur] GLSL 1.20 GPU Shader ready! (FBO Downsampling %s)\n", g_bMBHasFBO ? "supported" : "unavailable");
	return true;
}

static void MotionBlur_ShutdownGL(void)
{
	if (g_uiMBScreenTex != 0)
	{
		glDeleteTextures(1, &g_uiMBScreenTex);
		g_uiMBScreenTex = 0;
	}
	if (g_uiMBHalfTex != 0)
	{
		glDeleteTextures(1, &g_uiMBHalfTex);
		g_uiMBHalfTex = 0;
	}
	if (g_uiMBFBO != 0 && pglDeleteFramebuffers)
	{
		pglDeleteFramebuffers(1, &g_uiMBFBO);
		g_uiMBFBO = 0;
	}
	if (g_uiMBProgram != 0 && pglDeleteProgram)
	{
		pglDeleteProgram(g_uiMBProgram);
		g_uiMBProgram = 0;
	}
	g_iMBTexWidth   = 0;
	g_iMBTexHeight  = 0;
	g_iMBHalfWidth  = 0;
	g_iMBHalfHeight = 0;
	g_bMBShaderFailed  = false;
	g_bMBGLProcsLoaded = false;
	g_bMBHasFBO        = false;
}

static void MotionBlur_UpdatePreviewCameraPan(struct ref_params_s *pparams)
{
	if (!g_bMBPreviewCameraPan)
		return;

	double now = MotionBlur_GetTimeSec();
	if (now >= g_dMBPreviewEndTime)
	{
		if (g_bMBHasSavedAngles)
		{
			gEngfuncs.SetViewAngles(g_vMBSavedAngles);
			if (pparams)
			{
				VectorCopy(g_vMBSavedAngles, pparams->viewangles);
				VectorCopy(g_vMBSavedAngles, pparams->cl_viewangles);
			}
			g_bMBHasSavedAngles = false;
		}
		g_bMBPreviewCameraPan = false;
		return;
	}

	double total = g_dMBPreviewEndTime - g_dMBPreviewStartTime;
	if (total < 0.2) total = 0.2;
	float u = (float)((now - g_dMBPreviewStartTime) / total);
	if (u < 0.0f) u = 0.0f;
	if (u > 1.0f) u = 1.0f;

	// Smooth sine-bell envelope (0 at start, 1 in middle, 0 at end)
	float env = sinf(u * (float)M_PI);
	// Two full left-right camera sweeps (+/- 38 degrees yaw, +/- 4 degrees pitch)
	float yawOffset   = sinf(u * (float)M_PI * 4.0f) * 38.0f * env;
	float pitchOffset = sinf(u * (float)M_PI * 2.0f) * 4.0f  * env;

	float panAngles[3] = {
		g_vMBSavedAngles[0] + pitchOffset,
		g_vMBSavedAngles[1] + yawOffset,
		g_vMBSavedAngles[2]
	};

	gEngfuncs.SetViewAngles(panAngles);
	if (pparams)
	{
		VectorCopy(panAngles, pparams->viewangles);
		VectorCopy(panAngles, pparams->cl_viewangles);
	}
}

static void MotionBlur_UpdateVelocity(struct ref_params_s *pparams)
{
	g_bMotionBlurAppliedThisFrame = false;
	g_bFrameHasActiveBlur = false;
	g_flFrameBlurVecX = 0.0f;
	g_flFrameBlurVecY = 0.0f;
	g_flFrameRollVel = 0.0f;
	g_flFrameForwardVel = 0.0f;

	if (!ch_mb_enable || ch_mb_enable->value <= 0.0f)
	{
		g_bHasPrevCamState = false;
		g_flSmoothVelYaw = 0.0f;
		g_flSmoothVelPitch = 0.0f;
		g_flSmoothVelRoll = 0.0f;
		g_flSmoothVelForward = 0.0f;
		return;
	}

	if (pparams && pparams->intermission != 0)
		return;

	// Use engine's precise frame delta time for silky-smooth, jitter-free velocity calculation
	float fdt = (pparams && pparams->frametime > 0.001f && pparams->frametime < 0.1f) ? pparams->frametime : 0.005f;

	double nowSec = MotionBlur_GetTimeSec();

	// Select pure camera angles (without weapon recoil punchangle so firing while still doesn't blur)
	float curAngles[3] = { 0.0f, 0.0f, 0.0f };
	float curOrigin[3] = { 0.0f, 0.0f, 0.0f };
	bool isDead = (pparams && pparams->health <= 0) || (g_bHasClientData && (g_ClientData.deadflag != 0 || g_ClientData.health <= 0.0f));

	if (pparams)
	{
		VectorCopy(pparams->vieworg, curOrigin);
		if (!isDead && g_bHasPreRefdefAngles)
		{
			VectorCopy(g_vPreRefdefAngles, curAngles);
		}
		else
		{
			curAngles[0] = pparams->viewangles[0] - pparams->punchangle[0];
			curAngles[1] = pparams->viewangles[1] - pparams->punchangle[1];
			curAngles[2] = pparams->viewangles[2] - pparams->punchangle[2];
		}
	}
	else
	{
		gEngfuncs.GetViewAngles(curAngles);
		cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
		if (pLocal) VectorCopy(pLocal->origin, curOrigin);
	}

	if (!g_bHasPrevCamState)
	{
		VectorCopy(curAngles, g_vPrevCamAngles);
		VectorCopy(curOrigin, g_vPrevCamOrigin);
		g_bHasPrevCamState = true;
		g_flSmoothVelYaw = 0.0f;
		g_flSmoothVelPitch = 0.0f;
		g_flSmoothVelRoll = 0.0f;
		g_flSmoothVelForward = 0.0f;
		return;
	}

	float dYaw   = MotionBlur_AngleDelta(curAngles[1], g_vPrevCamAngles[1]);
	float dPitch = MotionBlur_AngleDelta(curAngles[0], g_vPrevCamAngles[0]);
	float dRoll  = MotionBlur_AngleDelta(curAngles[2], g_vPrevCamAngles[2]);

	float dPos[3] = {
		curOrigin[0] - g_vPrevCamOrigin[0],
		curOrigin[1] - g_vPrevCamOrigin[1],
		curOrigin[2] - g_vPrevCamOrigin[2]
	};
	float moveDistSq = dPos[0] * dPos[0] + dPos[1] * dPos[1] + dPos[2] * dPos[2];

	VectorCopy(curAngles, g_vPrevCamAngles);
	VectorCopy(curOrigin, g_vPrevCamOrigin);

	// Guard against teleports, respawns, or spectator target switches
	if (fabsf(dYaw) > 85.0f || fabsf(dPitch) > 85.0f || moveDistSq > (400.0f * 400.0f))
	{
		g_flSmoothVelYaw = 0.0f;
		g_flSmoothVelPitch = 0.0f;
		g_flSmoothVelRoll = 0.0f;
		g_flSmoothVelForward = 0.0f;
		return;
	}

	float rawVelYaw   = dYaw / fdt;
	float rawVelPitch = dPitch / fdt;
	float rawVelRoll  = dRoll / fdt;

	// Movement optical flow (if enabled)
	float rawForwardFlow = 0.0f;
	float rawStrafeRoll  = 0.0f;
	if (ch_mb_movement && ch_mb_movement->value > 0.0f)
	{
		float fwd[3], right[3], up[3];
		Math_AngleVectors(curAngles, fwd, right, up);
		float velWorld[3] = { dPos[0] / fdt, dPos[1] / fdt, dPos[2] / fdt };
		float fwdSpeed    = velWorld[0] * fwd[0]   + velWorld[1] * fwd[1]   + velWorld[2] * fwd[2];
		float rightSpeed  = velWorld[0] * right[0] + velWorld[1] * right[1] + velWorld[2] * right[2];

		if (fabsf(fwdSpeed) > 150.0f)
		{
			float excess = (fabsf(fwdSpeed) - 150.0f) / 260.0f;
			if (excess > 1.8f) excess = 1.8f;
			rawForwardFlow = (fwdSpeed > 0.0f ? 1.0f : -1.0f) * excess * 0.016f;
		}
		if (fabsf(rightSpeed) > 130.0f)
		{
			// Strafe movement adds horizontal camera translation optical flow
			rawVelYaw -= rightSpeed * 0.22f;
			rawStrafeRoll = rightSpeed * 0.000018f;
		}
	}

	// Check if preview wave is active (when testing from the GUI menu)
	bool isPreviewActive = (nowSec < g_dMBPreviewEndTime);
	if (isPreviewActive)
	{
		double total = g_dMBPreviewEndTime - g_dMBPreviewStartTime;
		if (total < 0.2) total = 0.2;
		float u = (float)((nowSec - g_dMBPreviewStartTime) / total);
		if (u < 0.0f) u = 0.0f;
		if (u > 1.0f) u = 1.0f;
		float env = sinf(u * (float)M_PI);
		float synthYawVel   = cosf(u * (float)M_PI * 4.0f) * 440.0f * env;
		float synthPitchVel = cosf(u * (float)M_PI * 2.0f) * 45.0f  * env;
		if (fabsf(rawVelYaw) < fabsf(synthYawVel))
		{
			rawVelYaw   = synthYawVel;
			rawVelPitch = synthPitchVel;
		}
	}

	// Stable exponential moving average (tau ~8ms) — eliminates frame-to-frame jitter
	float alpha = 1.0f - expf(-fdt / 0.008f);

	g_flSmoothVelYaw     += (rawVelYaw     - g_flSmoothVelYaw)     * alpha;
	g_flSmoothVelPitch   += (rawVelPitch   - g_flSmoothVelPitch)   * alpha;
	g_flSmoothVelRoll    += ((rawVelRoll * 0.00020f + rawStrafeRoll) - g_flSmoothVelRoll) * alpha;
	g_flSmoothVelForward += (rawForwardFlow - g_flSmoothVelForward) * alpha;

	float smoothSpeed = sqrtf(g_flSmoothVelYaw * g_flSmoothVelYaw + g_flSmoothVelPitch * g_flSmoothVelPitch);
	float deadzone = ch_mb_deadzone ? ch_mb_deadzone->value : 6.0f;
	if (deadzone < 0.0f) deadzone = 0.0f;
	if (isPreviewActive) deadzone = 0.0f;

	// Continuous cubic smoothstep above deadzone (0.0 to 1.0) so there are no sudden frametime cliffs
	float deadzoneWeight = 1.0f;
	if (!isPreviewActive)
	{
		if (smoothSpeed <= deadzone)
		{
			deadzoneWeight = 0.0f;
		}
		else
		{
			float ramp = (smoothSpeed - deadzone) / 18.0f;
			if (ramp > 1.0f) ramp = 1.0f;
			deadzoneWeight = ramp * ramp * (3.0f - 2.0f * ramp);
		}
	}

	if (deadzoneWeight <= 0.0001f && fabsf(g_flSmoothVelForward) < 0.0004f)
	{
		return;
	}

	float strengthPct = ch_mb_strength ? ch_mb_strength->value : 100.0f;
	if (strengthPct < 5.0f)   strengthPct = 5.0f;
	if (strengthPct > 250.0f) strengthPct = 250.0f;
	float strengthNorm = strengthPct / 100.0f;

	// Scale sensitivity down smoothly if scoped with sniper rifle
	float fov = (g_bHasClientData && g_ClientData.fov > 10.0f) ? g_ClientData.fov : 90.0f;
	float fovScale = (fov < 60.0f) ? (fov / 90.0f) : 1.0f;

	// Shutter exposure time (~20ms at 100% strength)
	float shutterSec = 0.020f * strengthNorm * fovScale;
	float rawUVx = (g_flSmoothVelYaw   / 90.0f) * shutterSec * deadzoneWeight;
	float rawUVy = (g_flSmoothVelPitch / 90.0f) * shutterSec * 0.80f * deadzoneWeight;

	// Soft-knee hyperbolic tangent (tanh) saturation so fast 180-degree flicks glide without tearing
	float maxSpan = (0.045f + 0.075f * strengthNorm) * fovScale;
	float rawLen = sqrtf(rawUVx * rawUVx + rawUVy * rawUVy);
	if (rawLen > 0.00001f)
	{
		float satLen = maxSpan * tanhf(rawLen / maxSpan);
		float s = satLen / rawLen;
		g_flFrameBlurVecX = rawUVx * s;
		g_flFrameBlurVecY = rawUVy * s;
	}

	g_flFrameRollVel    = g_flSmoothVelRoll * strengthNorm;
	g_flFrameForwardVel = g_flSmoothVelForward * strengthNorm;

	float totalBlurSq = g_flFrameBlurVecX * g_flFrameBlurVecX +
	                    g_flFrameBlurVecY * g_flFrameBlurVecY +
	                    g_flFrameForwardVel * g_flFrameForwardVel;

	if (totalBlurSq > 0.00000002f)
	{
		g_bFrameHasActiveBlur = true;
	}
}

static void MotionBlur_ExecutePass(void)
{
	// When world_mod.dll is active, Motion Blur is executed directly on the Scene FBO
	// via Zero-Copy GPU ping-pong in HUD_DrawTransparentTriangles before R_DrawViewModel(),
	// preserving 100% weapon sharpness and eliminating glCopyTexSubImage2D / glGetIntegerv stalls (100 FPS on 3K).
	if (GetModuleHandleA("world_mod.dll") != NULL)
		return;

	if (g_bMotionBlurAppliedThisFrame || !g_bFrameHasActiveBlur)
		return;

	if (!ch_mb_enable || ch_mb_enable->value <= 0.0f)
		return;

	GLint vp[4] = { 0, 0, 0, 0 };
	glGetIntegerv(GL_VIEWPORT, vp);
	int vpX = vp[0];
	int vpY = vp[1];
	int vpW = vp[2];
	int vpH = vp[3];
	if (vpW <= 64 || vpH <= 64)
		return;

	bool hasShader = MotionBlur_InitGLShader();

	int halfW = vpW / 2;
	int halfH = vpH / 2;
	bool useHalfRes = (ch_mb_half_res && ch_mb_half_res->value > 0.0f) && g_bMBHasFBO && hasShader && (halfW >= 32 && halfH >= 32);

	g_bMotionBlurAppliedThisFrame = true;
	g_uMBFrameCounter++;

	// Save current OpenGL program, active texture unit, bound texture, FBO, and matrix mode
	GLint prevProg = 0;
	if (hasShader)
		glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);

	GLint prevActiveTex = GL_TEXTURE0;
	if (pglActiveTexture)
	{
		glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
		pglActiveTexture(GL_TEXTURE0);
	}

	GLint prevTex0 = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex0);

	GLint prevFBO = 0;
	if (g_bMBHasFBO)
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFBO);

	GLint prevMatrixMode = GL_MODELVIEW;
	glGetIntegerv(GL_MATRIX_MODE, &prevMatrixMode);

	glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_SCISSOR_BIT | GL_POLYGON_BIT | GL_CURRENT_BIT | GL_VIEWPORT_BIT);
	glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);

	// Allocate or resize screen copy texture in native 32-bit GL_RGBA8 format (zero format conversion cost!)
	if (g_uiMBScreenTex == 0)
	{
		glGenTextures(1, &g_uiMBScreenTex);
		g_iMBTexWidth = 0;
		g_iMBTexHeight = 0;
	}

	glBindTexture(GL_TEXTURE_2D, g_uiMBScreenTex);
	if (g_iMBTexWidth != vpW || g_iMBTexHeight != vpH)
	{
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, vpW, vpH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		g_iMBTexWidth = vpW;
		g_iMBTexHeight = vpH;
	}

	// Fast native VRAM-to-VRAM copy (<0.2ms)
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vpX, vpY, vpW, vpH);

	// Setup FBO & half-res texture if half-res mode is active
	if (useHalfRes)
	{
		if (g_uiMBHalfTex == 0)
		{
			glGenTextures(1, &g_uiMBHalfTex);
			g_iMBHalfWidth = 0;
			g_iMBHalfHeight = 0;
		}

		glBindTexture(GL_TEXTURE_2D, g_uiMBHalfTex);
		if (g_iMBHalfWidth != halfW || g_iMBHalfHeight != halfH)
		{
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, halfW, halfH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			g_iMBHalfWidth = halfW;
			g_iMBHalfHeight = halfH;
		}

		if (g_uiMBFBO == 0)
		{
			pglGenFramebuffers(1, &g_uiMBFBO);
		}

		pglBindFramebuffer(GL_FRAMEBUFFER, g_uiMBFBO);
		pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiMBHalfTex, 0);

		GLenum status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			pglBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFBO);
			useHalfRes = false;
		}
	}

	// Setup clean 2D unit-square projection for post-process pass
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_FOG);
	glEnable(GL_TEXTURE_2D);

	float aspect = (float)vpW / (float)vpH;

	if (hasShader)
	{
		float centerFocus = ch_mb_center_focus ? (ch_mb_center_focus->value / 100.0f) : 0.30f;
		if (centerFocus < 0.0f) centerFocus = 0.0f;
		if (centerFocus > 1.0f) centerFocus = 1.0f;

		int samples = ch_mb_samples ? (int)ch_mb_samples->value : 8;
		if (samples < 6)  samples = 6;
		if (samples > 16) samples = 16;

		float frameSeed = (float)(g_uMBFrameCounter % 64) / 64.0f;

		if (useHalfRes)
		{
			// PASS 1: Render motion blur into 2x downsampled half-res FBO (1/4 fillrate workload!)
			glViewport(0, 0, halfW, halfH);
			glDisable(GL_BLEND);

			glBindTexture(GL_TEXTURE_2D, g_uiMBScreenTex);
			pglUseProgram(g_uiMBProgram);
			if (g_uLocScreenTex   >= 0) pglUniform1i(g_uLocScreenTex, 0);
			if (g_uLocBlurVec     >= 0) pglUniform2f(g_uLocBlurVec, g_flFrameBlurVecX, g_flFrameBlurVecY * aspect);
			if (g_uLocRollVel     >= 0) pglUniform1f(g_uLocRollVel, g_flFrameRollVel);
			if (g_uLocForwardVel  >= 0) pglUniform1f(g_uLocForwardVel, g_flFrameForwardVel);
			if (g_uLocCenterFocus >= 0) pglUniform1f(g_uLocCenterFocus, centerFocus);
			if (g_uLocAspect      >= 0) pglUniform1f(g_uLocAspect, aspect);
			if (g_uLocFrameSeed   >= 0) pglUniform1f(g_uLocFrameSeed, frameSeed);
			if (g_uLocSamples     >= 0) pglUniform1f(g_uLocSamples, (float)samples);

			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
			glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
			glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
			glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
			glEnd();

			// PASS 2: Bilinear upscale & composite half-res blurred buffer back onto native framebuffer
			pglBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFBO);
			glViewport(vpX, vpY, vpW, vpH);
			pglUseProgram(0);

			if (pglActiveTexture)
			{
				pglActiveTexture(GL_TEXTURE1);
				glDisable(GL_TEXTURE_2D);
				pglActiveTexture(GL_TEXTURE0);
			}

			glDisable(GL_LIGHTING);
			glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

			glBindTexture(GL_TEXTURE_2D, g_uiMBHalfTex);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
			glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
			glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
			glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
			glEnd();
		}
		else
		{
			// Full-resolution single pass (fallback if FBO unavailable or disabled)
			glDisable(GL_BLEND);
			glBindTexture(GL_TEXTURE_2D, g_uiMBScreenTex);

			pglUseProgram(g_uiMBProgram);
			if (g_uLocScreenTex   >= 0) pglUniform1i(g_uLocScreenTex, 0);
			if (g_uLocBlurVec     >= 0) pglUniform2f(g_uLocBlurVec, g_flFrameBlurVecX, g_flFrameBlurVecY * aspect);
			if (g_uLocRollVel     >= 0) pglUniform1f(g_uLocRollVel, g_flFrameRollVel);
			if (g_uLocForwardVel  >= 0) pglUniform1f(g_uLocForwardVel, g_flFrameForwardVel);
			if (g_uLocCenterFocus >= 0) pglUniform1f(g_uLocCenterFocus, centerFocus);
			if (g_uLocAspect      >= 0) pglUniform1f(g_uLocAspect, aspect);
			if (g_uLocFrameSeed   >= 0) pglUniform1f(g_uLocFrameSeed, frameSeed);
			if (g_uLocSamples     >= 0) pglUniform1f(g_uLocSamples, (float)samples);

			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
			glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
			glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
			glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
			glEnd();
		}

		pglUseProgram((GLuint)prevProg);
	}
	else
	{
		// Hardware multi-tap fixed-function fallback
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glBindTexture(GL_TEXTURE_2D, g_uiMBScreenTex);

		const int kFallbackTaps = 8;
		for (int i = 0; i < kFallbackTaps; ++i)
		{
			float t = ((float)i / (float)(kFallbackTaps - 1)) - 0.5f;
			float ox = g_flFrameBlurVecX * t;
			float oy = (g_flFrameBlurVecY * aspect) * t;
			float alphaTap = 1.6f / (float)(i + 2);
			glColor4f(1.0f, 1.0f, 1.0f, alphaTap);
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f + ox, 0.0f + oy); glVertex2f(0.0f, 0.0f);
			glTexCoord2f(1.0f + ox, 0.0f + oy); glVertex2f(1.0f, 0.0f);
			glTexCoord2f(1.0f + ox, 1.0f + oy); glVertex2f(1.0f, 1.0f);
			glTexCoord2f(0.0f + ox, 1.0f + oy); glVertex2f(0.0f, 1.0f);
			glEnd();
		}
	}

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	glPopClientAttrib();
	glPopAttrib();

	// Explicitly restore GoldSrc's bound texture on unit 0, active texture unit, and FBO
	if (g_bMBHasFBO && pglBindFramebuffer)
		pglBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFBO);

	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex0);
	if (pglActiveTexture)
		pglActiveTexture((GLenum)prevActiveTex);

	glMatrixMode((GLenum)prevMatrixMode);
}

void Crosshair_VidInit(void)
{
	g_iLastHideState = -1;
	g_bRespawnPending = false;
	g_flRespawnPendingUntil = 0.0f;
	Crosshair_ResetRecoilState();
	DamageIndicator_Clear();
	MotionBlur_ShutdownGL();
	g_bHasPrevCamState = false;
	CrosshairGUI_VidInit();
}

void Crosshair_Reset(void)
{
	CrosshairGUI_Close();
	g_bHasClientData = false;
	g_bHasRefParams = false;
	g_bRespawnPending = false;
	g_flRespawnPendingUntil = 0.0f;
	g_bHasTracerHit = false;
	g_bHasPrevCamState = false;
	g_bHasPreRefdefAngles = false;
	g_bMBPreviewCameraPan = false;
	g_bMBHasSavedAngles = false;
	g_flSmoothVelYaw = 0.0f;
	g_flSmoothVelPitch = 0.0f;
	g_flSmoothVelRoll = 0.0f;
	g_flSmoothVelForward = 0.0f;
	g_flLastTracerTime = 0.0f;
	g_iTracerCount = 0;
	memset(g_vLastTracerHit, 0, sizeof(g_vLastTracerHit));
	memset(&g_ClientData, 0, sizeof(g_ClientData));
	memset(&g_RefParams, 0, sizeof(g_RefParams));
	g_ClientData.health = 100.0f;
	g_ClientData.deadflag = 0;
	g_ClientData.iuser1 = 0;
	Crosshair_ResetRecoilState();
	DamageIndicator_Clear();
}

void Crosshair_PreCalcRefdef(struct ref_params_s *pparams)
{
	MotionBlur_UpdatePreviewCameraPan(pparams);
	if (pparams)
	{
		VectorCopy(pparams->viewangles, g_vPreRefdefAngles);
		g_bHasPreRefdefAngles = true;
	}
}

void Crosshair_V_CalcRefdef(struct ref_params_s *pparams)
{
	if (pparams)
	{
		memcpy(&g_RefParams, pparams, sizeof(g_RefParams));
		g_bHasRefParams = true;
		MotionBlur_UpdateVelocity(pparams);
	}
}

void Crosshair_DrawTransparentTriangles(void)
{
	// When ch_mb_keep_weapon is enabled (default), execute Motion Blur right at the end of R_RenderScene()
	// BEFORE R_DrawViewModel() draws the 1st-person weapon, so hands & gun stay 100% razor-sharp!
	bool keepWeapon = (!ch_mb_keep_weapon || ch_mb_keep_weapon->value > 0.0f);
	bool isDead = (g_bHasClientData && (g_ClientData.deadflag != 0 || g_ClientData.health <= 0.0f));
	if (keepWeapon || isDead)
	{
		MotionBlur_ExecutePass();
	}
}

void Crosshair_PreRedraw(float time, int intermission)
{
	if (intermission != 0)
		return;

	// If ch_mb_keep_weapon is 0 (blur both 3D world and weapon viewmodel), or if DrawTransparentTriangles
	// wasn't called this frame, execute Motion Blur right before any 2D HUD / Crosshair / Menu is drawn!
	if (!g_bMotionBlurAppliedThisFrame)
	{
		MotionBlur_ExecutePass();
	}
}

void Crosshair_LoadClient(void)
{
	void* pClientBase = g_pMetaHookAPI->GetClientBase();
	DWORD dwClientSize = g_pMetaHookAPI->GetClientSize();

	if (pClientBase && dwClientSize > 0)
	{
		// Unique signature for DrawCrosshair in CS 1.6 client.dll:
		// 55 8B EC 83 EC 28 8B 0D
		const char sig[] = "\x55\x8B\xEC\x83\xEC\x28\x8B\x0D";
		g_pfnDrawCrosshair = g_pMetaHookAPI->SearchPattern(pClientBase, dwClientSize, sig, 8);

		if (g_pfnDrawCrosshair)
		{
			g_bOriginalByte = g_pMetaHookAPI->ReadBYTE(g_pfnDrawCrosshair);
			g_bDefaultCrosshairHooked = true;
			gEngfuncs.Con_Printf("[Crosshair] Located CS 1.6 DrawCrosshair at %p (byte 0x%02X)\n", g_pfnDrawCrosshair, g_bOriginalByte);
		}
		else
		{
			gEngfuncs.Con_Printf("[Crosshair] Warning: DrawCrosshair pattern not found; fallback to cvar suppression.\n");
		}
	}
}

void Crosshair_Shutdown(void)
{
	MotionBlur_ShutdownGL();
	CrosshairGUI_Shutdown();

	// Restore original DrawCrosshair byte
	if (g_pfnDrawCrosshair && g_bDefaultCrosshairHooked)
	{
		g_pMetaHookAPI->WriteBYTE(g_pfnDrawCrosshair, g_bOriginalByte);
	}
}


void Crosshair_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	if (cdata)
	{
		g_ClientData.fov = cdata->fov;
	}
}

void Crosshair_TxferPredictionData(struct clientdata_s *pcd)
{
	if (pcd)
	{
		bool pcdAlive = (pcd->deadflag == 0 && pcd->health > 0.0f);
		if (pcdAlive)
		{
			g_bRespawnPending = false;
			g_flRespawnPendingUntil = 0.0f;
			memcpy(&g_ClientData, pcd, sizeof(g_ClientData));
		}
		else if (g_bRespawnPending && gEngfuncs.GetClientTime && (float)gEngfuncs.GetClientTime() < g_flRespawnPendingUntil)
		{
			float savedHealth = g_ClientData.health;
			memcpy(&g_ClientData, pcd, sizeof(g_ClientData));
			g_ClientData.deadflag = 0;
			g_ClientData.health = (savedHealth > 0.0f) ? savedHealth : 100.0f;
			g_ClientData.iuser1 = OBS_NONE;
		}
		else
		{
			g_bRespawnPending = false;
			g_flRespawnPendingUntil = 0.0f;
			memcpy(&g_ClientData, pcd, sizeof(g_ClientData));
		}
		g_bHasClientData = true;
	}
}

int Crosshair_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	return CrosshairGUI_KeyEvent(down, keynum, pszCurrentBinding);
}

void Crosshair_MouseEvent(int mstate)
{
	CrosshairGUI_MouseEvent(mstate);
}

void Crosshair_Accumulate(void)
{
	CrosshairGUI_Accumulate();
}

void Crosshair_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	CrosshairGUI_CreateMove(frametime, cmd, active);
}

static inline void DrawBox(int x, int y, int w, int h, int r, int g, int b, int a)
{
	if (w <= 0 || h <= 0)
		return;

	int mode = ch_render_mode ? (int)ch_render_mode->value : 2;

	// Mode 0 or 2: OpenGL direct screen quad
	if (mode == 0 || mode == 2)
	{
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);

		glRecti(x, y, x + w, y + h);

		glEnable(GL_TEXTURE_2D);
	}

	// Mode 1 or 2: Engine FillRGBA fallback
	if (mode == 1 || mode == 2)
	{
		if (gEngfuncs.pfnFillRGBABlend)
		{
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
		}
		else if (gEngfuncs.pfnFillRGBA)
		{
			gEngfuncs.pfnFillRGBA(x, y, w, h, r, g, b, a);
		}
	}
}

static void Math_AngleVectors(const float angles[3], float forward[3], float right[3], float up[3])
{
	float angle;
	float sr, sp, sy, cr, cp, cy;

	angle = angles[0] * ((float)M_PI / 180.0f);
	sp = sinf(angle);
	cp = cosf(angle);

	angle = angles[1] * ((float)M_PI / 180.0f);
	sy = sinf(angle);
	cy = cosf(angle);

	angle = angles[2] * ((float)M_PI / 180.0f);
	sr = sinf(angle);
	cr = cosf(angle);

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

static bool WorldToScreen(const float world[3], float &screenX, float &screenY, int screenW, int screenH)
{
	float screen[3] = { 0 };
	if (!gEngfuncs.pTriAPI || !gEngfuncs.pTriAPI->WorldToScreen)
		return false;

	if (gEngfuncs.pTriAPI->WorldToScreen((float*)world, screen) != 0)
		return false;

	if (screen[0] > 1.2f || screen[0] < -1.2f || screen[1] > 1.2f || screen[1] < -1.2f)
		return false;

	screenX = (1.0f + screen[0]) * 0.5f * (float)screenW;
	screenY = (1.0f - screen[1]) * 0.5f * (float)screenH;
	return true;
}

static bool ProjectWorldToScreen(const float world[3], float &screenX, float &screenY, int screenW, int screenH, float fov)
{
	if (!g_bHasRefParams)
		return false;

	float dir[3];
	dir[0] = world[0] - g_RefParams.vieworg[0];
	dir[1] = world[1] - g_RefParams.vieworg[1];
	dir[2] = world[2] - g_RefParams.vieworg[2];

	float forward[3], right[3], up[3];
	// Always calculate vectors directly from viewangles which contain the true recoiled view!
	Math_AngleVectors(g_RefParams.viewangles, forward, right, up);

	float zCam = dir[0] * forward[0] + dir[1] * forward[1] + dir[2] * forward[2];
	if (zCam <= 1.0f)
		return false; // Point is behind the player's camera

	float xCam = dir[0] * right[0] + dir[1] * right[1] + dir[2] * right[2];
	float yCam = dir[0] * up[0]    + dir[1] * up[1]    + dir[2] * up[2];

	float fovVal = (fov > 0.0f) ? fov : 90.0f;
	float halfFovRad = fovVal * 0.5f * ((float)M_PI / 180.0f);
	float tanHalfFov = tanf(halfFovRad);
	if (tanHalfFov < 0.001f) tanHalfFov = 0.001f;

	float fl = (2.0f * (float)screenH) / (3.0f * tanHalfFov);

	screenX = ((float)screenW * 0.5f) + (xCam / zCam) * fl;
	screenY = ((float)screenH * 0.5f) - (yCam / zCam) * fl;
	return true;
}

static bool GetBulletScreenCoords(const float world[3], float &screenX, float &screenY, int screenW, int screenH, float fov)
{
	// Priority 1: Engine's TriAPI WorldToScreen (uses exact GPU view/projection matrix)
	if (WorldToScreen(world, screenX, screenY, screenW, screenH))
		return true;

	// Priority 2: Mathematical projection using vieworg and recoiled viewangles
	return ProjectWorldToScreen(world, screenX, screenY, screenW, screenH, fov);
}


static void DrawCircleGL(int cx, int cy, float radius, int r, int g, int b, int a, float thickness, bool outline)
{
	int mode = ch_render_mode ? (int)ch_render_mode->value : 2;
	if (mode == 0 || mode == 2)
	{
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		const int segments = 28;
		if (outline)
		{
			glLineWidth(thickness + 2.0f);
			glColor4ub(0, 0, 0, (GLubyte)a);
			glBegin(GL_LINE_LOOP);
			for (int i = 0; i < segments; i++)
			{
				float theta = 2.0f * (float)M_PI * (float)i / (float)segments;
				glVertex2f((float)cx + cosf(theta) * radius, (float)cy + sinf(theta) * radius);
			}
			glEnd();
		}

		glLineWidth(thickness);
		glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < segments; i++)
		{
			float theta = 2.0f * (float)M_PI * (float)i / (float)segments;
			glVertex2f((float)cx + cosf(theta) * radius, (float)cy + sinf(theta) * radius);
		}
		glEnd();

		glLineWidth(1.0f);
		glEnable(GL_TEXTURE_2D);
	}
}

static void DrawCrosshairElement(int cx, int cy, int size, int gap, int th, int dot, int dot_size, int outline, int out_th, bool t_style, int r, int g, int b, int a)
{
	int half_th = th / 2;
	int odd_th = (th % 2 != 0) ? 1 : 0;

	// Calculate bar rectangles
	int lx = cx - gap - size;
	int ly = cy - half_th;
	int lw = size;
	int lh = th;

	int rx = cx + gap + odd_th;
	int ry = cy - half_th;
	int rw = size;
	int rh = th;

	int tx = cx - half_th;
	int ty = cy - gap - size;
	int tw = th;
	int th_bar = size;

	int bx = cx - half_th;
	int by = cy + gap + odd_th;
	int bw = th;
	int bh = size;

	int half_dot = dot_size / 2;
	int dot_x = cx - half_dot;
	int dot_y = cy - half_dot;
	int dot_w = dot_size;
	int dot_h = dot_size;

	// 1. Draw black outline if enabled
	if (outline > 0)
	{
		int out_a = a;
		if (size > 0)
		{
			DrawBox(lx - out_th, ly - out_th, lw + 2 * out_th, lh + 2 * out_th, 0, 0, 0, out_a);
			DrawBox(rx - out_th, ry - out_th, rw + 2 * out_th, rh + 2 * out_th, 0, 0, 0, out_a);
			if (!t_style)
			{
				DrawBox(tx - out_th, ty - out_th, tw + 2 * out_th, th_bar + 2 * out_th, 0, 0, 0, out_a);
			}
			DrawBox(bx - out_th, by - out_th, bw + 2 * out_th, bh + 2 * out_th, 0, 0, 0, out_a);
		}

		if (dot > 0)
		{
			DrawBox(dot_x - out_th, dot_y - out_th, dot_w + 2 * out_th, dot_h + 2 * out_th, 0, 0, 0, out_a);
		}
	}

	// 2. Draw colored crosshair bars
	if (size > 0)
	{
		DrawBox(lx, ly, lw, lh, r, g, b, a);
		DrawBox(rx, ry, rw, rh, r, g, b, a);
		if (!t_style)
		{
			DrawBox(tx, ty, tw, th_bar, r, g, b, a);
		}
		DrawBox(bx, by, bw, bh, r, g, b, a);
	}

	// 3. Draw center dot
	if (dot > 0)
	{
		DrawBox(dot_x, dot_y, dot_w, dot_h, r, g, b, a);
	}
}

static void UpdateDefaultCrosshairPatch(void)
{
	if (!ch_enable || !ch_hide_default)
		return;

	int shouldHide = (ch_enable->value > 0.0f && ch_hide_default->value > 0.0f) ? 1 : 0;
	if (shouldHide != g_iLastHideState)
	{
		g_iLastHideState = shouldHide;

		if (g_pfnDrawCrosshair && g_bDefaultCrosshairHooked)
		{
			BYTE byteToWrite = shouldHide ? 0xC3 : g_bOriginalByte;
			g_pMetaHookAPI->WriteBYTE(g_pfnDrawCrosshair, byteToWrite);
		}

		if (shouldHide)
		{
			cvar_t *c_trans = gEngfuncs.pfnGetCvarPointer("cl_crosshair_translucent");
			cvar_t *c_color = gEngfuncs.pfnGetCvarPointer("cl_crosshair_color");
			if (c_trans) gEngfuncs.Cvar_SetValue("cl_crosshair_translucent", 1.0f);
			if (c_color) gEngfuncs.Cvar_Set("cl_crosshair_color", "0 0 0");
		}
	}
}

void Crosshair_Redraw(float time, int intermission)
{
	UpdateDefaultCrosshairPatch();

	// Render floating damage indicators
	DamageIndicator_Render(time);

	// Render In-Game GUI Overlay if active
	CrosshairGUI_Render(time);

	// Fill the hardcoded center gap left by CS 1.6 HL25 CHudSniperScope::Draw()
	// (client_orig.dll calls GetProportionalScaledValue(10) and in OpenGL mode
	//  draws 1px black lines at x = w/2 and y = h/2 + 1 with a ±gap hole around the center).
	if (intermission == 0 && g_bHasClientData && g_ClientData.fov > 0.0f && g_ClientData.fov < 45.0f)
	{
		bool isDead = (g_ClientData.deadflag != 0 || g_ClientData.health <= 0.0f);
		bool inScopeView = (!isDead && g_ClientData.iuser1 == OBS_NONE) || (g_ClientData.iuser1 == OBS_IN_EYE);
		if (inScopeView)
		{
			SCREENINFO sc;
			memset(&sc, 0, sizeof(sc));
			sc.iSize = sizeof(sc);
			gEngfuncs.pfnGetScreenInfo(&sc);
			if (sc.iWidth > 0 && sc.iHeight > 0)
			{
				int bx = sc.iWidth / 2;
				int by = sc.iHeight / 2;
				int gap = (int)(10.0f * ((float)sc.iHeight / 480.0f)) + 2;
				if (gap < 12) gap = 12;

				// Exact 1px match to client_orig.dll OpenGL branch: vertical x = bx, horizontal y = by+1
				DrawBox(bx, by - gap, 1, gap * 2, 0, 0, 0, 255);
				DrawBox(bx - gap, by + 1, gap * 2, 1, 0, 0, 0, 255);
			}
		}
	}

	if (!ch_enable || ch_enable->value <= 0.0f)
		return;

	if (intermission != 0)
		return;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (!pLocal || pLocal->index <= 0)
		return;

	if (g_bHasClientData)
	{
		bool isDead = (g_ClientData.deadflag != 0 || g_ClientData.health <= 0.0f);
		if (isDead)
		{
			if (!ch_spectator || ch_spectator->value <= 0.0f)
				return;

			int obsMode = g_ClientData.iuser1;
			if (obsMode != OBS_NONE &&
				obsMode != OBS_CHASE_LOCKED &&
				obsMode != OBS_CHASE_FREE &&
				obsMode != OBS_ROAMING &&
				obsMode != OBS_IN_EYE)
				return;
		}

		if (!isDead || g_ClientData.iuser1 == OBS_IN_EYE)
		{
			int weaponId = g_ClientData.m_iId;
			bool isSniper = (weaponId == CSW_AWP || weaponId == CSW_SCOUT || weaponId == CSW_G3SG1 || weaponId == CSW_SG550);

			if (g_ClientData.fov > 0.0f && g_ClientData.fov < 45.0f)
			{
				if (!ch_sniper || ch_sniper->value <= 0.0f)
					return;
			}
			else if (isSniper && (weaponId == CSW_AWP || weaponId == CSW_SCOUT))
			{
				if (!ch_sniper_crosshair || ch_sniper_crosshair->value <= 0.0f)
					return;
			}
		}
	}

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	static float s_flLastDebugPrint = 0.0f;
	if (ch_debug && ch_debug->value > 0.0f && (time - s_flLastDebugPrint > 1.0f || time < s_flLastDebugPrint))
	{
		s_flLastDebugPrint = time;
		gEngfuncs.Con_Printf("[Crosshair Debug] res=%dx%d, hp=%.0f, wpn=%d, fov=%.0f, dead=%d, obs=%d, hasData=%d\n",
			scrinfo.iWidth, scrinfo.iHeight,
			g_ClientData.health, g_ClientData.m_iId, g_ClientData.fov,
			g_ClientData.deadflag, g_ClientData.iuser1, (int)g_bHasClientData);
	}

	int cx = scrinfo.iWidth / 2;
	int cy = scrinfo.iHeight / 2;

	int size = ch_size ? (int)ch_size->value : 6;
	int gap = ch_gap ? (int)ch_gap->value : 4;
	int th = ch_thickness ? (int)ch_thickness->value : 1;
	if (th < 1) th = 1;

	int dot = ch_dot ? (int)ch_dot->value : 0;
	int dot_size = ch_dot_size ? (int)ch_dot_size->value : 2;
	if (dot_size < 1) dot_size = 1;

	int outline = ch_outline ? (int)ch_outline->value : 1;
	int out_th = ch_outline_thickness ? (int)ch_outline_thickness->value : 1;
	if (out_th < 1) out_th = 1;

	bool t_style = (ch_t && ch_t->value > 0.0f);

	int r = 0, g = 255, b = 0, a = 255;
	if (ch_rainbow && ch_rainbow->value > 0.0f)
	{
		float spd = (ch_rainbow_speed && ch_rainbow_speed->value > 0.0f) ? ch_rainbow_speed->value : 20.0f;
		float hue = fmodf(time * spd * 0.05f, 1.0f);
		if (hue < 0.0f) hue += 1.0f;

		// 7-color rainbow cycle: Red, Orange, Yellow, Green, Cyan, Blue, Violet
		float c = 1.0f;
		float x = c * (1.0f - fabsf(fmodf(hue * 6.0f, 2.0f) - 1.0f));
		float rf = 0.0f, gf = 0.0f, bf = 0.0f;
		int sector = (int)(hue * 6.0f) % 6;
		switch (sector)
		{
		case 0: rf = c; gf = x; bf = 0; break;
		case 1: rf = x; gf = c; bf = 0; break;
		case 2: rf = 0; gf = c; bf = x; break;
		case 3: rf = 0; gf = x; bf = c; break;
		case 4: rf = x; gf = 0; bf = c; break;
		case 5: rf = c; gf = 0; bf = x; break;
		}
		r = (int)(rf * 255.0f + 0.5f);
		g = (int)(gf * 255.0f + 0.5f);
		b = (int)(bf * 255.0f + 0.5f);
	}
	else
	{
		static int s_last_ch_r = -1, s_last_ch_g = -1, s_last_ch_b = -1;
		static char s_last_ch_color_str[64] = "";

		int cur_r = ch_color_r ? (int)ch_color_r->value : 0;
		int cur_g = ch_color_g ? (int)ch_color_g->value : 255;
		int cur_b = ch_color_b ? (int)ch_color_b->value : 0;
		const char *cur_str = (ch_color && ch_color->string) ? ch_color->string : "";

		if (s_last_ch_r == -1) // First frame initialization
		{
			int str_r = -1, str_g = -1, str_b = -1;
			bool str_valid = (sscanf(cur_str, "%d %d %d", &str_r, &str_g, &str_b) == 3);

			// If separate RGB cvars differ from default (0, 255, 0), prefer them
			if (ch_color_r && ch_color_g && ch_color_b && (cur_r != 0 || cur_g != 255 || cur_b != 0))
			{
				r = cur_r; g = cur_g; b = cur_b;
				char buf[64];
				snprintf(buf, sizeof(buf), "%d %d %d", r, g, b);
				if (gEngfuncs.Cvar_Set) gEngfuncs.Cvar_Set("ch_color", buf);
				strncpy(s_last_ch_color_str, buf, sizeof(s_last_ch_color_str) - 1);
			}
			else if (str_valid)
			{
				r = str_r; g = str_g; b = str_b;
				if (ch_color_r) gEngfuncs.Cvar_SetValue("ch_color_r", (float)r);
				if (ch_color_g) gEngfuncs.Cvar_SetValue("ch_color_g", (float)g);
				if (ch_color_b) gEngfuncs.Cvar_SetValue("ch_color_b", (float)b);
				strncpy(s_last_ch_color_str, cur_str, sizeof(s_last_ch_color_str) - 1);
			}
			else
			{
				r = cur_r; g = cur_g; b = cur_b;
				strncpy(s_last_ch_color_str, cur_str, sizeof(s_last_ch_color_str) - 1);
			}
			s_last_ch_r = r; s_last_ch_g = g; s_last_ch_b = b;
		}
		else
		{
			bool rgb_changed = (cur_r != s_last_ch_r || cur_g != s_last_ch_g || cur_b != s_last_ch_b);
			bool str_changed = (strcmp(cur_str, s_last_ch_color_str) != 0);

			if (rgb_changed)
			{
				r = cur_r; g = cur_g; b = cur_b;
				char buf[64];
				snprintf(buf, sizeof(buf), "%d %d %d", r, g, b);
				if (gEngfuncs.Cvar_Set) gEngfuncs.Cvar_Set("ch_color", buf);
				strncpy(s_last_ch_color_str, buf, sizeof(s_last_ch_color_str) - 1);
				s_last_ch_r = r; s_last_ch_g = g; s_last_ch_b = b;
			}
			else if (str_changed)
			{
				int str_r = -1, str_g = -1, str_b = -1;
				if (sscanf(cur_str, "%d %d %d", &str_r, &str_g, &str_b) == 3)
				{
					r = str_r; g = str_g; b = str_b;
					if (ch_color_r) gEngfuncs.Cvar_SetValue("ch_color_r", (float)r);
					if (ch_color_g) gEngfuncs.Cvar_SetValue("ch_color_g", (float)g);
					if (ch_color_b) gEngfuncs.Cvar_SetValue("ch_color_b", (float)b);
					s_last_ch_r = r; s_last_ch_g = g; s_last_ch_b = b;
				}
				strncpy(s_last_ch_color_str, cur_str, sizeof(s_last_ch_color_str) - 1);
			}
			else
			{
				r = cur_r; g = cur_g; b = cur_b;
			}
		}
	}
	if (ch_alpha) a = (int)ch_alpha->value;

	if (r < 0) r = 0; if (r > 255) r = 255;
	if (g < 0) g = 0; if (g > 255) g = 255;
	if (b < 0) b = 0; if (b > 255) b = 255;
	if (a < 0) a = 0; 	if (a > 255) a = 255;

	// 1. Draw Primary Center Crosshair (Fixed in screen center)
	DrawCrosshairElement(cx, cy, size, gap, th, dot, dot_size, outline, out_th, t_style, r, g, b, a);

	// 2. Draw Second Dynamic Recoil Crosshair (Follow Recoil)
	if (ch_recoil && ch_recoil->value > 0.0f)
	{
		float curTime = (float)gEngfuncs.GetClientTime();
		float dt = time - g_flRecoilLastFrameTime;
		if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;
		g_flRecoilLastFrameTime = time;

		if (g_flCurrentRecoilX < 0.0f)
		{
			g_flCurrentRecoilX = (float)cx;
			g_flCurrentRecoilY = (float)cy;
		}

		float fov = (g_ClientData.fov > 0.0f) ? g_ClientData.fov : 90.0f;
		float halfFovRad = fov * 0.5f * ((float)M_PI / 180.0f);
		float tanHalfFov = tanf(halfFovRad);
		if (tanHalfFov < 0.001f) tanHalfFov = 0.001f;
		float fl = (2.0f * (float)scrinfo.iHeight) / (3.0f * tanHalfFov);

		float target_rx = (float)cx;
		float target_ry = (float)cy;
		bool bIsShooting = false;
		bool bNewTracerShot = (g_iTracerCount != g_iLastRecoilTracerCount);
		g_iLastRecoilTracerCount = g_iTracerCount;

		float timeSinceTracer = curTime - g_flLastTracerTime;

		// 1. Primary: instantaneous client-side punchangle tracking (0 ms lag on high ping)
		float punch[3] = { 0.0f, 0.0f, 0.0f };
		bool bHasPunchSource = false;
		if (g_bHasClientData)
		{
			punch[0] = g_ClientData.punchangle[0];
			punch[1] = g_ClientData.punchangle[1];
			bHasPunchSource = true;
		}
		else if (g_bHasRefParams)
		{
			punch[0] = g_RefParams.punchangle[0];
			punch[1] = g_RefParams.punchangle[1];
			bHasPunchSource = true;
		}

		if (bHasPunchSource && (fabsf(punch[0]) > 0.03f || fabsf(punch[1]) > 0.03f))
		{
			float pitchRad = punch[0] * ((float)M_PI / 180.0f);
			float yawRad   = punch[1] * ((float)M_PI / 180.0f);

			target_rx = (float)cx - (tanf(yawRad) * fl);
			target_ry = (float)cy + (tanf(pitchRad) * fl);
			bIsShooting = true;
		}

		// 2. Fallback: server tracer endpoint tracking (only if punchangle is unavailable)
		if (!bHasPunchSource && g_bHasTracerHit && timeSinceTracer >= 0.0f && timeSinceTracer < 0.15f && g_bHasRefParams)
		{
			float projX = 0.0f, projY = 0.0f;
			if (GetBulletScreenCoords(g_vLastTracerHit, projX, projY, scrinfo.iWidth, scrinfo.iHeight, fov))
			{
				target_rx = projX;
				target_ry = projY;
				bIsShooting = true;
			}
		}

		bool enableSmooth = (!ch_recoil_smooth || ch_recoil_smooth->value > 0.0f);
		float smoothSpeed = (ch_recoil_smooth_speed && ch_recoil_smooth_speed->value > 0.0f) ? ch_recoil_smooth_speed->value : 38.0f;

		if (bIsShooting)
		{
			if (enableSmooth)
			{
				// Fluid, organic animation between bullet recoil positions (no lag, 38/sec covers ~80% in 40ms)
				float factor = 1.0f - expf(-smoothSpeed * dt);
				g_flCurrentRecoilX += (target_rx - g_flCurrentRecoilX) * factor;
				g_flCurrentRecoilY += (target_ry - g_flCurrentRecoilY) * factor;
			}
			else
			{
				g_flCurrentRecoilX = target_rx;
				g_flCurrentRecoilY = target_ry;
			}
		}
		else
		{
			// Firing stopped: crisp, smooth decay back to center (NO twitching or lingering!)
			float returnSpeed = 22.0f;
			float factor = 1.0f - expf(-returnSpeed * dt);
			g_flCurrentRecoilX += ((float)cx - g_flCurrentRecoilX) * factor;
			g_flCurrentRecoilY += ((float)cy - g_flCurrentRecoilY) * factor;

			if (fabsf(g_flCurrentRecoilX - (float)cx) < 0.5f && fabsf(g_flCurrentRecoilY - (float)cy) < 0.5f)
			{
				g_flCurrentRecoilX = (float)cx;
				g_flCurrentRecoilY = (float)cy;
			}
		}

		int rx = (int)(g_flCurrentRecoilX + 0.5f);
		int ry = (int)(g_flCurrentRecoilY + 0.5f);

		if (rx < 0) rx = 0;
		if (rx >= scrinfo.iWidth) rx = scrinfo.iWidth - 1;
		if (ry < 0) ry = 0;
		if (ry >= scrinfo.iHeight) ry = scrinfo.iHeight - 1;

		bool hasRecoil = (rx != cx || ry != cy);
		bool hideIdle = (ch_recoil_hide_idle && ch_recoil_hide_idle->value > 0.0f);

		// Style and color parameters for recoil crosshair
		int rec_style = ch_recoil_style ? (int)ch_recoil_style->value : 0;
		int rec_r = 255, rec_g = 75, rec_b = 75, rec_a = 240;

		static int s_last_rec_r = -1, s_last_rec_g = -1, s_last_rec_b = -1;
		static char s_last_rec_color_str[64] = "";

		int cur_rr = ch_recoil_color_r ? (int)ch_recoil_color_r->value : 255;
		int cur_rg = ch_recoil_color_g ? (int)ch_recoil_color_g->value : 75;
		int cur_rb = ch_recoil_color_b ? (int)ch_recoil_color_b->value : 75;
		const char *cur_rstr = (ch_recoil_color && ch_recoil_color->string) ? ch_recoil_color->string : "";

		if (s_last_rec_r == -1) // First frame
		{
			int str_r = -1, str_g = -1, str_b = -1;
			bool str_valid = (sscanf(cur_rstr, "%d %d %d", &str_r, &str_g, &str_b) == 3);

			if (ch_recoil_color_r && ch_recoil_color_g && ch_recoil_color_b && (cur_rr != 255 || cur_rg != 75 || cur_rb != 75))
			{
				rec_r = cur_rr; rec_g = cur_rg; rec_b = cur_rb;
				char buf[64];
				snprintf(buf, sizeof(buf), "%d %d %d", rec_r, rec_g, rec_b);
				if (gEngfuncs.Cvar_Set) gEngfuncs.Cvar_Set("ch_recoil_color", buf);
				strncpy(s_last_rec_color_str, buf, sizeof(s_last_rec_color_str) - 1);
			}
			else if (str_valid)
			{
				rec_r = str_r; rec_g = str_g; rec_b = str_b;
				if (ch_recoil_color_r) gEngfuncs.Cvar_SetValue("ch_recoil_color_r", (float)rec_r);
				if (ch_recoil_color_g) gEngfuncs.Cvar_SetValue("ch_recoil_color_g", (float)rec_g);
				if (ch_recoil_color_b) gEngfuncs.Cvar_SetValue("ch_recoil_color_b", (float)rec_b);
				strncpy(s_last_rec_color_str, cur_rstr, sizeof(s_last_rec_color_str) - 1);
			}
			else
			{
				rec_r = cur_rr; rec_g = cur_rg; rec_b = cur_rb;
				strncpy(s_last_rec_color_str, cur_rstr, sizeof(s_last_rec_color_str) - 1);
			}
			s_last_rec_r = rec_r; s_last_rec_g = rec_g; s_last_rec_b = rec_b;
		}
		else
		{
			bool rgb_changed = (cur_rr != s_last_rec_r || cur_rg != s_last_rec_g || cur_rb != s_last_rec_b);
			bool str_changed = (strcmp(cur_rstr, s_last_rec_color_str) != 0);

			if (rgb_changed)
			{
				rec_r = cur_rr; rec_g = cur_rg; rec_b = cur_rb;
				char buf[64];
				snprintf(buf, sizeof(buf), "%d %d %d", rec_r, rec_g, rec_b);
				if (gEngfuncs.Cvar_Set) gEngfuncs.Cvar_Set("ch_recoil_color", buf);
				strncpy(s_last_rec_color_str, buf, sizeof(s_last_rec_color_str) - 1);
				s_last_rec_r = rec_r; s_last_rec_g = rec_g; s_last_rec_b = rec_b;
			}
			else if (str_changed)
			{
				int str_r = -1, str_g = -1, str_b = -1;
				if (sscanf(cur_rstr, "%d %d %d", &str_r, &str_g, &str_b) == 3)
				{
					rec_r = str_r; rec_g = str_g; rec_b = str_b;
					if (ch_recoil_color_r) gEngfuncs.Cvar_SetValue("ch_recoil_color_r", (float)rec_r);
					if (ch_recoil_color_g) gEngfuncs.Cvar_SetValue("ch_recoil_color_g", (float)rec_g);
					if (ch_recoil_color_b) gEngfuncs.Cvar_SetValue("ch_recoil_color_b", (float)rec_b);
					s_last_rec_r = rec_r; s_last_rec_g = rec_g; s_last_rec_b = rec_b;
				}
				strncpy(s_last_rec_color_str, cur_rstr, sizeof(s_last_rec_color_str) - 1);
			}
			else
			{
				rec_r = cur_rr; rec_g = cur_rg; rec_b = cur_rb;
			}
		}
		if (ch_recoil_alpha) rec_a = (int)ch_recoil_alpha->value;

		if (rec_r < 0) rec_r = 0; if (rec_r > 255) rec_r = 255;
		if (rec_g < 0) rec_g = 0; if (rec_g > 255) rec_g = 255;
		if (rec_b < 0) rec_b = 0; if (rec_b > 255) rec_b = 255;
		if (rec_a < 0) rec_a = 0; if (rec_a > 255) rec_a = 255;

		// Smooth alpha fade in/out so the recoil crosshair doesn't pop in abruptly
		float maxAlpha = (float)rec_a;
		float targetAlpha = (hideIdle && !bIsShooting && !hasRecoil) ? 0.0f : maxAlpha;
		if (g_flRecoilAlpha < 0.0f)
		{
			g_flRecoilAlpha = targetAlpha;
		}
		else
		{
			float alphaSpeed = bIsShooting ? 35.0f : 18.0f;
			g_flRecoilAlpha += (targetAlpha - g_flRecoilAlpha) * (1.0f - expf(-alphaSpeed * dt));
		}
		int drawAlpha = (int)(g_flRecoilAlpha + 0.5f);
		if (drawAlpha < 0) drawAlpha = 0;
		if (drawAlpha > 255) drawAlpha = 255;

		if (drawAlpha > 2)
		{
			if (ch_debug && ch_debug->value > 0.0f && (time - s_flLastDebugPrint > 0.5f || time < s_flLastDebugPrint))
			{
				gEngfuncs.Con_Printf("[Crosshair Recoil] shoot=%d newShot=%d tracerAge=%.3f rx=%d ry=%d cx=%d cy=%d\n",
					(int)bIsShooting, (int)bNewTracerShot, timeSinceTracer, rx, ry, cx, cy);
			}

			int rec_size = ch_recoil_size ? (int)ch_recoil_size->value : 5;
			int rec_gap = ch_recoil_gap ? (int)ch_recoil_gap->value : 3;
			int rec_th = ch_recoil_thickness ? (int)ch_recoil_thickness->value : 1;
			if (rec_th < 1) rec_th = 1;
			int rec_dot = ch_recoil_dot ? (int)ch_recoil_dot->value : 1;
			int rec_dot_size = ch_recoil_dot_size ? (int)ch_recoil_dot_size->value : 3;
			if (rec_dot_size < 1) rec_dot_size = 1;
			int rec_outline = ch_recoil_outline ? (int)ch_recoil_outline->value : 1;
			int rec_out_th = ch_recoil_outline_thickness ? (int)ch_recoil_outline_thickness->value : 1;
			if (rec_out_th < 1) rec_out_th = 1;
			bool rec_t_style = (ch_recoil_t && ch_recoil_t->value > 0.0f);

			if (rec_style == 0) // Dot style
			{
				int half_rd = rec_dot_size / 2;
				int rdx = rx - half_rd;
				int rdy = ry - half_rd;
				if (rec_outline > 0)
				{
					DrawBox(rdx - rec_out_th, rdy - rec_out_th, rec_dot_size + 2 * rec_out_th, rec_dot_size + 2 * rec_out_th, 0, 0, 0, drawAlpha);
				}
				DrawBox(rdx, rdy, rec_dot_size, rec_dot_size, rec_r, rec_g, rec_b, drawAlpha);
			}
			else if (rec_style == 1) // Cross style
			{
				DrawCrosshairElement(rx, ry, rec_size, rec_gap, rec_th, rec_dot, rec_dot_size, rec_outline, rec_out_th, rec_t_style, rec_r, rec_g, rec_b, drawAlpha);
			}
			else if (rec_style == 2) // Circle style
			{
				float radius = (float)(rec_size + rec_gap);
				if (radius < 3.0f) radius = 3.0f;
				DrawCircleGL(rx, ry, radius, rec_r, rec_g, rec_b, drawAlpha, (float)rec_th, rec_outline > 0);
				if (rec_dot > 0)
				{
					int half_rd = rec_dot_size / 2;
					int rdx = rx - half_rd;
					int rdy = ry - half_rd;
					if (rec_outline > 0)
					{
						DrawBox(rdx - rec_out_th, rdy - rec_out_th, rec_dot_size + 2 * rec_out_th, rec_dot_size + 2 * rec_out_th, 0, 0, 0, drawAlpha);
					}
					DrawBox(rdx, rdy, rec_dot_size, rec_dot_size, rec_r, rec_g, rec_b, drawAlpha);
				}
			}
			else if (rec_style == 3) // Clone of main crosshair
			{
				DrawCrosshairElement(rx, ry, size, gap, th, dot, dot_size, outline, out_th, t_style, rec_r, rec_g, rec_b, drawAlpha);
			}
		}
	}
}
