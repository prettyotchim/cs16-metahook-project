#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <usercmd.h>
#include <ref_params.h>
#include "valorant_hud.h"
#include "valorant_render.h"
#include "valorant_gui.h"
#include "valorant_stats.h"
#include "valorant_holo.h"
#include "valorant_radar.h"
#include "plugins.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <math.h>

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

ValorantHUDState g_HUDState;

// CVars
cvar_t *vh_enable = NULL;
cvar_t *vh_hide_default = NULL;
cvar_t *vh_scale = NULL;
cvar_t *vh_pink_r = NULL;
cvar_t *vh_pink_g = NULL;
cvar_t *vh_pink_b = NULL;
cvar_t *vh_accent_r = NULL;
cvar_t *vh_accent_g = NULL;
cvar_t *vh_accent_b = NULL;
cvar_t *vh_ammo_offset_x = NULL;
cvar_t *vh_menu_override = NULL;
cvar_t *vh_killfeed = NULL;
cvar_t *vh_combatreport = NULL;
cvar_t *vh_combatreport_time = NULL;
cvar_t *vh_menu_key = NULL;
cvar_t *vh_debug = NULL;
cvar_t *vh_scoreboard = NULL;
cvar_t *vh_dm_topbar = NULL;
cvar_t *vh_dm_topbar_alpha = NULL;
cvar_t *vh_dm_timer = NULL;

bool g_bSideMenuOpen = false;
float g_flMenuExpireTime = 0.0f;
float g_flMenuCloseTime = 0.0f;

bool g_bMatchScoreboardOpen = false;
bool g_bAllTimeScoreboardOpen = false;
float g_flLastTabPressTime = 0.0f;

bool ValorantHUD_IsMatchScoreboardOpen(void)
{
	return g_bMatchScoreboardOpen;
}

bool ValorantHUD_IsAllTimeScoreboardOpen(void)
{
	return g_bAllTimeScoreboardOpen;
}

bool ValorantHUD_IsScoreboardCursorActive(void)
{
	return g_bAllTimeScoreboardOpen;
}

static void ValorantHUD_UpdateModalCursorState(void)
{
	bool needCursor = ValorantGUI_IsOpen() || g_bAllTimeScoreboardOpen || ValorantMapVote_IsCursorActive();
	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(needCursor ? 1 : 0);
	}
	if (needCursor)
	{
		ClipCursor(NULL);
	}
	if (ImGui::GetCurrentContext())
	{
		ImGui::GetIO().MouseDrawCursor = needCursor;
	}
}

void ValorantHUD_OpenAllTimeScoreboard(void)
{
	if (ValorantMapVote_IsActive())
		return;
	g_bAllTimeScoreboardOpen = true;
	g_bMatchScoreboardOpen = false;
	ValorantHUD_UpdateModalCursorState();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

void ValorantHUD_CloseAllTimeScoreboard(void)
{
	if (!g_bAllTimeScoreboardOpen)
		return;
	g_bAllTimeScoreboardOpen = false;
	ValorantHUD_UpdateModalCursorState();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

static void ResetMapVoteStruct(void)
{
	memset(&g_HUDState.mapVote, 0, sizeof(g_HUDState.mapVote));
	for (int i = 0; i < MAX_PLAYERS; i++)
		g_HUDState.mapVote.votes[i] = -1;
	g_HUDState.mapVote.localChoice = -1;
	g_HUDState.mapVote.winnerIdx = -1;
}

void ValorantMapVote_Close(void)
{
	bool wasActive = g_HUDState.mapVote.active;
	ResetMapVoteStruct();
	if (wasActive)
	{
		ValorantHUD_UpdateModalCursorState();
	}
}

bool ValorantMapVote_IsActive(void)
{
	ValorantMapVoteState& mv = g_HUDState.mapVote;
	if (!mv.active)
		return false;

	float curTime = gEngfuncs.GetClientTime();
	float maxHold = mv.preview ? (mv.duration + 6.0f) : (mv.duration + 25.0f);
	if (mv.duration > 0.0f && curTime - mv.startTime > maxHold)
	{
		ValorantMapVote_Close();
		return false;
	}
	return true;
}

bool ValorantMapVote_IsCursorActive(void)
{
	return ValorantMapVote_IsActive();
}

bool ValorantMapVote_IsPreview(void)
{
	return ValorantMapVote_IsActive() && g_HUDState.mapVote.preview;
}

void ValorantMapVote_CastVote(int slot)
{
	ValorantMapVoteState& mv = g_HUDState.mapVote;
	if (!ValorantMapVote_IsActive() || mv.revealing)
		return;
	if (slot < 0 || slot >= mv.count)
		return;
	if (mv.localChoice == slot)
		return;

	mv.localChoice = slot;
	if (gEngfuncs.GetLocalPlayer)
	{
		cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
		if (pLocal && pLocal->index >= 1 && pLocal->index < MAX_PLAYERS)
			mv.votes[pLocal->index] = slot;
	}

	if (gEngfuncs.pfnClientCmd)
	{
		char cmd[64];
		snprintf(cmd, sizeof(cmd), "csdm_mapvote %d\n", slot);
		gEngfuncs.pfnClientCmd(cmd);
	}
}

void ValorantMapVote_CancelPreview(void)
{
	if (!ValorantMapVote_IsPreview())
		return;
	ValorantMapVote_Close();
	if (gEngfuncs.pfnClientCmd)
		gEngfuncs.pfnClientCmd("csdm_mapvote_cancel\n");
}

static pfnUserMsgHook g_pfnOrigHealth = NULL;
static pfnUserMsgHook g_pfnOrigBattery = NULL;
static pfnUserMsgHook g_pfnOrigCurWeapon = NULL;
static pfnUserMsgHook g_pfnOrigAmmoX = NULL;
static pfnUserMsgHook g_pfnOrigWeaponList = NULL;

// Authoritative weaponId -> AmmoX index map (seeded with CS 1.6 defaults, updated by WeaponList)
static int g_WeaponAmmoType[32];

static void InitDefaultWeaponAmmoTypes(void)
{
	for (int i = 0; i < 32; ++i)
		g_WeaponAmmoType[i] = -1;
	g_WeaponAmmoType[CSW_P228]         = 9;
	g_WeaponAmmoType[CSW_SCOUT]        = 2;
	g_WeaponAmmoType[CSW_HEGRENADE]    = 12;
	g_WeaponAmmoType[CSW_XM1014]       = 5;
	g_WeaponAmmoType[CSW_C4]           = 14;
	g_WeaponAmmoType[CSW_MAC10]        = 6;
	g_WeaponAmmoType[CSW_AUG]          = 4;
	g_WeaponAmmoType[CSW_SMOKEGRENADE] = 13;
	g_WeaponAmmoType[CSW_ELITE]        = 10;
	g_WeaponAmmoType[CSW_FIVESEVEN]    = 7;
	g_WeaponAmmoType[CSW_UMP45]        = 6;
	g_WeaponAmmoType[CSW_SG550]        = 4;
	g_WeaponAmmoType[CSW_GALIL]        = 4;
	g_WeaponAmmoType[CSW_FAMAS]        = 4;
	g_WeaponAmmoType[CSW_USP]          = 6;
	g_WeaponAmmoType[CSW_GLOCK18]      = 10;
	g_WeaponAmmoType[CSW_AWP]          = 1;
	g_WeaponAmmoType[CSW_MP5NAVY]      = 10;
	g_WeaponAmmoType[CSW_M249]         = 3;
	g_WeaponAmmoType[CSW_M3]           = 5;
	g_WeaponAmmoType[CSW_M4A1]         = 4;
	g_WeaponAmmoType[CSW_TMP]          = 10;
	g_WeaponAmmoType[CSW_G3SG1]        = 2;
	g_WeaponAmmoType[CSW_FLASHBANG]    = 11;
	g_WeaponAmmoType[CSW_DEAGLE]       = 8;
	g_WeaponAmmoType[CSW_SG552]        = 4;
	g_WeaponAmmoType[CSW_AK47]         = 2;
	g_WeaponAmmoType[CSW_KNIFE]        = -1;
	g_WeaponAmmoType[CSW_P90]          = 7;
}

static void RefreshActiveAmmoReserve(void)
{
	int id = g_HUDState.weaponId;
	if (id >= 0 && id < 32)
	{
		int ammoType = g_WeaponAmmoType[id];
		if (ammoType >= 0 && ammoType < 32)
			g_HUDState.ammoReserve = g_HUDState.ammoByIndex[ammoType];
		else
			g_HUDState.ammoReserve = -1;
	}
}
static pfnUserMsgHook g_pfnOrigMoney = NULL;
static pfnUserMsgHook g_pfnOrigRoundTime = NULL;
static pfnUserMsgHook g_pfnOrigTeamScore = NULL;
static pfnUserMsgHook g_pfnOrigTeamInfo = NULL;
static pfnUserMsgHook g_pfnOrigScoreAttrib = NULL;
static pfnUserMsgHook g_pfnOrigScoreInfo = NULL;
static pfnUserMsgHook g_pfnOrigDeathMsg = NULL;
static pfnUserMsgHook g_pfnOrigRadar = NULL;
static pfnUserMsgHook g_pfnOrigSayText = NULL;
static pfnUserMsgHook g_pfnOrigResetHUD = NULL;
static pfnUserMsgHook g_pfnOrigShowMenu = NULL;

static cvar_t* RegisterCVar(const char* name, const char* defaultValue, int flags)
{
	cvar_t* pCvar = gEngfuncs.pfnGetCvarPointer(name);
	if (!pCvar)
	{
		pCvar = gEngfuncs.pfnRegisterVariable(name, defaultValue, flags);
	}
	return pCvar;
}

static const char* GetWeaponDisplayName(int weaponId)
{
	switch (weaponId)
	{
	case CSW_AK47: return "AK-47";
	case CSW_M4A1: return "M4A1-S";
	case CSW_AWP: return "AWP";
	case CSW_DEAGLE: return "DESERT EAGLE";
	case CSW_USP: return "USP-S";
	case CSW_GLOCK18: return "GLOCK-18";
	case CSW_MP5NAVY: return "MP5";
	case CSW_FAMAS: return "FAMAS";
	case CSW_GALIL: return "GALIL AR";
	case CSW_AUG: return "AUG";
	case CSW_SG552: return "SG 553";
	case CSW_SCOUT: return "SSG 08";
	case CSW_XM1014: return "XM1014";
	case CSW_M3: return "M3 PUMP";
	case CSW_MAC10: return "MAC-10";
	case CSW_TMP: return "TMP";
	case CSW_UMP45: return "UMP-45";
	case CSW_P90: return "P90";
	case CSW_FIVESEVEN: return "FIVE-SEVEN";
	case CSW_ELITE: return "DUAL DUALIES";
	case CSW_P228: return "P228";
	case CSW_KNIFE: return "MELEE";
	case CSW_HEGRENADE: return "HE GRENADE";
	case CSW_FLASHBANG: return "FLASHBANG";
	case CSW_SMOKEGRENADE: return "SMOKE";
	case CSW_C4: return "SPIKE / C4";
	default: return "WEAPON";
	}
}

// User Message Hooks
static int __MsgFunc_Health(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 1)
	{
		unsigned char* b = (unsigned char*)pbuf;
		g_HUDState.health = (int)b[0];
	}
	if (g_pfnOrigHealth)
		return g_pfnOrigHealth(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_Battery(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 1)
	{
		unsigned char* b = (unsigned char*)pbuf;
		if (iSize >= 2)
			g_HUDState.armor = (int)b[0] | ((int)b[1] << 8);
		else
			g_HUDState.armor = (int)b[0];
	}
	if (g_pfnOrigBattery)
		return g_pfnOrigBattery(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_CurWeapon(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 3)
	{
		unsigned char* b = (unsigned char*)pbuf;
		int iState = (int)b[0];
		int iId = (int)b[1];
		int iClip = (int)b[2];

		if (iState)
		{
			g_HUDState.weaponId = iId;
			g_HUDState.clip = (iClip == 255) ? -1 : iClip;
			strncpy(g_HUDState.weaponName, GetWeaponDisplayName(iId), sizeof(g_HUDState.weaponName) - 1);
			RefreshActiveAmmoReserve();
		}
	}
	if (g_pfnOrigCurWeapon)
		return g_pfnOrigCurWeapon(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_WeaponList(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 9)
	{
		const unsigned char* data = (const unsigned char*)pbuf;
		int len = 0;
		while (len < iSize && data[len] != '\0')
			len++;
		if (len + 9 <= iSize)
		{
			const unsigned char* p = data + len + 1;
			signed char ammo1 = (signed char)p[0];
			int wpnId = (int)p[6];
			if (wpnId >= 0 && wpnId < 32)
			{
				g_WeaponAmmoType[wpnId] = (int)ammo1;
				if (wpnId == g_HUDState.weaponId)
					RefreshActiveAmmoReserve();
			}
		}
	}
	if (g_pfnOrigWeaponList)
		return g_pfnOrigWeaponList(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_AmmoX(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 2)
	{
		unsigned char* b = (unsigned char*)pbuf;
		int iAmmoIndex = (int)b[0];
		int iAmount = (int)b[1];
		if (iAmmoIndex >= 0 && iAmmoIndex < 32)
		{
			g_HUDState.ammoByIndex[iAmmoIndex] = iAmount;
			if (g_HUDState.weaponId >= 0 && g_HUDState.weaponId < 32 &&
			    g_WeaponAmmoType[g_HUDState.weaponId] == iAmmoIndex)
			{
				g_HUDState.ammoReserve = iAmount;
			}
		}
	}
	if (g_pfnOrigAmmoX)
		return g_pfnOrigAmmoX(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_Money(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 4)
	{
		unsigned char* b = (unsigned char*)pbuf;
		g_HUDState.money = (int)b[0] | ((int)b[1] << 8) | ((int)b[2] << 16) | ((int)b[3] << 24);
	}
	if (g_pfnOrigMoney)
		return g_pfnOrigMoney(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_RoundTime(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 2)
	{
		unsigned char* b = (unsigned char*)pbuf;
		g_HUDState.roundTimeSeconds = (int)b[0] | ((int)b[1] << 8);
		g_HUDState.roundTimeReceived = gEngfuncs.GetClientTime();
	}
	if (g_pfnOrigRoundTime)
		return g_pfnOrigRoundTime(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_TeamScore(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 4)
	{
		const char* str = (const char*)pbuf;
		int strLen = (int)strlen(str);
		if (iSize >= strLen + 3)
		{
			unsigned char* b = (unsigned char*)pbuf + strLen + 1;
			int score = (int)b[0] | ((int)b[1] << 8);
			if (!stricmp(str, "TERRORIST"))
				g_HUDState.scoreT = score;
			else if (!stricmp(str, "CT"))
				g_HUDState.scoreCT = score;
		}
	}
	if (g_pfnOrigTeamScore)
		return g_pfnOrigTeamScore(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_TeamInfo(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 2)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int idx = data[0];
		const char *teamStr = (const char*)(data + 1);

		if (idx >= 1 && idx < MAX_PLAYERS)
		{
			if (!stricmp(teamStr, "TERRORIST"))
				g_HUDState.players[idx].team = 1;
			else if (!stricmp(teamStr, "CT"))
				g_HUDState.players[idx].team = 2;
			else if (!stricmp(teamStr, "SPECTATOR"))
				g_HUDState.players[idx].team = 3;
			else
				g_HUDState.players[idx].team = 0;

			g_HUDState.players[idx].active = (g_HUDState.players[idx].team > 0);
		}
	}
	if (g_pfnOrigTeamInfo)
		return g_pfnOrigTeamInfo(pszName, iSize, pbuf);
	return 0;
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
			g_HUDState.players[idx].alive = ((flags & 1) == 0); // 1 = dead
			g_HUDState.players[idx].hasC4 = ((flags & 2) != 0); // 2 = bomb carrier
			g_HUDState.players[idx].isVIP = ((flags & 4) != 0); // 4 = VIP
		}
	}
	if (g_pfnOrigScoreAttrib)
		return g_pfnOrigScoreAttrib(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_ScoreInfo(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 9)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int idx = data[0];
		int frags = (short)((int)data[1] | ((int)data[2] << 8));
		int deaths = (short)((int)data[3] | ((int)data[4] << 8));
		int team = (int)data[7] | ((int)data[8] << 8);

		if (idx >= 1 && idx < MAX_PLAYERS)
		{
			g_HUDState.players[idx].frags = frags;
			g_HUDState.players[idx].deaths = deaths;
			if (team == 1 || team == 2 || team == 3)
				g_HUDState.players[idx].team = team;

			ValorantStats_UpdateFromScoreInfo(idx, frags, deaths);
		}
	}
	if (g_pfnOrigScoreInfo)
		return g_pfnOrigScoreInfo(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_Radar(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 7)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int idx = data[0];
		if (idx >= 1 && idx < MAX_PLAYERS)
		{
			// GoldSrc WRITE_COORD encodes signed 16-bit fixed-point scaled by 8.0f
			short x = (short)(data[1] | (data[2] << 8));
			short y = (short)(data[3] | (data[4] << 8));
			short z = (short)(data[5] | (data[6] << 8));
			ValorantRadar_OnRadarUserMsg(idx, (float)x / 8.0f, (float)y / 8.0f, (float)z / 8.0f);
		}
	}
	if (g_pfnOrigRadar)
		return g_pfnOrigRadar(pszName, iSize, pbuf);
	return 0;
}

#include <GL/gl.h>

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
		// Versioned interface accessors
		pfnSteamFriends_v017 = (pfnSteamFriends_v017_t)GetProcAddress(g_hSteamAPI, "SteamAPI_SteamFriends_v017");
		pfnSteamUtils_v010 = (pfnSteamUtils_v010_t)GetProcAddress(g_hSteamAPI, "SteamAPI_SteamUtils_v010");
		pfnSteamUser_v021 = (pfnSteamUser_v021_t)GetProcAddress(g_hSteamAPI, "SteamAPI_SteamUser_v021");

		// Factory functions fallback
		pfnSteamAPI_GetHSteamUser = (pfnSteamAPI_GetHSteamUser_t)GetProcAddress(g_hSteamAPI, "SteamAPI_GetHSteamUser");
		pfnSteamInternal_FindOrCreateUserInterface = (pfnSteamInternal_FindOrCreateUserInterface_t)GetProcAddress(g_hSteamAPI, "SteamInternal_FindOrCreateUserInterface");

		// Flat interface methods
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
			if (hUser != 0)
			{
				p = pfnSteamInternal_FindOrCreateUserInterface(hUser, versions[i]);
				if (p) return p;
			}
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
		const char* versions[] = { "SteamUser023", "SteamUser022", "SteamUser021", "SteamUser020", "SteamUser019" };
		for (size_t i = 0; i < sizeof(versions) / sizeof(versions[0]); i++)
		{
			void* p = pfnSteamInternal_FindOrCreateUserInterface(hUser, versions[i]);
			if (p) return p;
			if (hUser != 0)
			{
				p = pfnSteamInternal_FindOrCreateUserInterface(0, versions[i]);
				if (p) return p;
			}
			p = pfnSteamInternal_FindOrCreateUserInterface(1, versions[i]);
			if (p) return p;
		}
	}
	return NULL;
}

bool ValorantHUD_IsPlayerBot(int playerIndex)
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
		// "*bot" is the standard GoldSrc bot userinfo key ("1", "true", "yes", etc.)
		const char* val = gEngfuncs.PlayerInfo_ValueForKey(playerIndex, "*bot");
		if (val && val[0] != '\0' && (val[0] == '1' || !stricmp(val, "true") || !stricmp(val, "yes")))
			return true;

		// Note: Do NOT treat "*sid" as a bot marker — ReHLDS engine_i486.so sets "*sid"
		// for authenticated real Steam players too. Fake YaPB SteamIDs are caught by Check 4.

		// "bot" key used by various bot mods
		val = gEngfuncs.PlayerInfo_ValueForKey(playerIndex, "bot");
		if (val && val[0] != '\0' && (val[0] == '1' || !stricmp(val, "true") || !stricmp(val, "yes")))
			return true;
	}

	// Check 2: Player Unique ID (Steam Auth)
	// In Steam GoldSrc, real connected human players ALWAYS have a valid unique ID (MD5 hash / auth ID).
	// Bots fail GetPlayerUniqueID (returns 0) or return "BOT", "bot", "VALVE_ID_LAN", "HLTV".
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

	// Check 3: Real human players on Steam have a valid non-zero 64-bit Steam ID in valid SteamID64 individual range
	if (info.m_nSteamID < 76561197960265728ULL)
		return true;

	// Check 4: YaPB avatars.cfg fake Steam IDs list
	// YaPB assigns 64-bit Steam IDs from this list to simulate avatars in scoreboard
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
	for (size_t i = 0; i < sizeof(s_yapbFakeSteamIDs) / sizeof(s_yapbFakeSteamIDs[0]); i++)
	{
		if (info.m_nSteamID == s_yapbFakeSteamIDs[i])
			return true;
	}

	// Check 5: Bot name prefix
	if (info.name && (!strnicmp(info.name, "BOT", 3) || !strnicmp(info.name, "bot", 3)))
		return true;

	return false;
}

unsigned int ValorantHUD_GetPlayerAvatar(int playerIndex, bool* pIsBot)
{
	if (pIsBot) *pIsBot = true;

	if (playerIndex < 1 || playerIndex >= MAX_PLAYERS)
		return 0;

	// Robust bot detection: bots never get an avatar
	if (ValorantHUD_IsPlayerBot(playerIndex))
	{
		if (pIsBot) *pIsBot = true;
		return 0;
	}

	// Verified human player!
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
		// For the local player, try ISteamUser first, fallback to player info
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

	return ValorantHUD_GetAvatarBySteamID(targetSteamID);
}

unsigned int ValorantHUD_GetAvatarBySteamID(uint64 targetSteamID)
{
	if (targetSteamID == 0)
		return 0;

	// Check cache
	for (int i = 0; i < g_AvatarCacheCount; i++)
	{
		if (g_AvatarCache[i].steamId == targetSteamID)
			return g_AvatarCache[i].tex;
	}

	InitSteamAPI();

	void* pFriends = GetSteamFriends();
	void* pUtils = GetSteamUtils();
	if (!pFriends || !pUtils || !pfnGetMediumFriendAvatar || !pfnGetImageSize || !pfnGetImageRGBA)
		return 0;

	int iImage = pfnGetMediumFriendAvatar(pFriends, targetSteamID);
	if (iImage <= 0)
	{
		// Steam hasn't loaded avatar into local memory yet, request download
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
		// Evict oldest texture to avoid GL texture leak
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

static int __MsgFunc_DeathMsg(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 4)
	{
		const unsigned char *data = (const unsigned char*)pbuf;
		int killer = data[0];
		int victim = data[1];
		int isHeadshot = data[2];
		const char *weapon = (const char*)(data + 3);

		char killerName[32] = "World";
		char victimName[32] = "Player";
		int kTeam = 0;
		int vTeam = 0;

		hud_player_info_t info;
		if (killer >= 1 && killer < MAX_PLAYERS)
		{
			gEngfuncs.pfnGetPlayerInfo(killer, &info);
			if (info.name && info.name[0])
				strncpy(killerName, info.name, sizeof(killerName) - 1);
			kTeam = g_HUDState.players[killer].team;
			if (killer != victim)
				g_HUDState.playerRoundKills[killer]++;
		}
		if (victim >= 1 && victim < MAX_PLAYERS)
		{
			gEngfuncs.pfnGetPlayerInfo(victim, &info);
			if (info.name && info.name[0])
				strncpy(victimName, info.name, sizeof(victimName) - 1);
			vTeam = g_HUDState.players[victim].team;
			g_HUDState.players[victim].alive = false;
			g_HUDState.playerRoundKills[victim] = 0;
		}

		cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
		bool isKillerLocal = (pLocal && killer == pLocal->index);
		int streak = (killer >= 1 && killer < MAX_PLAYERS && killer != victim) ? g_HUDState.playerRoundKills[killer] : 0;

		ValorantHUD_AddKillNotice(killerName, victimName, weapon, killer, victim, kTeam, vTeam, isHeadshot != 0, isKillerLocal, streak);
		ValorantStats_OnDeathMsg(killer, victim, isHeadshot != 0, weapon);
		ValorantRadar_OnDeathMsg(victim);

		if (pLocal && victim == pLocal->index)
		{
			g_HUDState.isAlive = false;
		}
	}
	if (g_pfnOrigDeathMsg)
		return g_pfnOrigDeathMsg(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_ResetHUD(const char *pszName, int iSize, void *pbuf)
{
	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		if (g_HUDState.players[i].active && g_HUDState.players[i].team != 3)
		{
			g_HUDState.players[i].alive = true;
			g_HUDState.players[i].health = 100;
		}
	}
	memset(g_HUDState.playerRoundKills, 0, sizeof(g_HUDState.playerRoundKills));
	g_HUDState.bombPlanted = false;
	g_HUDState.bombDefuseProgress = 0.0f;
	ValorantRadar_OnRoundReset();

	if (g_pfnOrigResetHUD)
		return g_pfnOrigResetHUD(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_SayText(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize > 2)
	{
		const char* pText = (const char*)pbuf;
		const char* str = pText + 1;
		if (strstr(str, "/vh") || strstr(str, "!vh") ||
			strstr(str, "/valorant") || strstr(str, "!valorant") ||
			strstr(str, "/hud") || strstr(str, "!hud"))
		{
			ValorantGUI_Open();
		}
	}
	if (g_pfnOrigSayText)
		return g_pfnOrigSayText(pszName, iSize, pbuf);
	return 0;
}

static int __MsgFunc_ShowMenu(const char *pszName, int iSize, void *pbuf)
{
	if (pbuf && iSize >= 4)
	{
		unsigned char* data = (unsigned char*)pbuf;
		short keys = (short)(data[0] | (data[1] << 8));
		char displayTime = (char)data[2];
		const char* menuString = (iSize > 4) ? (const char*)(data + 4) : "";

		if (keys != 0 && menuString && menuString[0] != '\0')
		{
			g_bSideMenuOpen = true;
			float curTime = gEngfuncs.GetClientTime();
			if (displayTime > 0)
				g_flMenuExpireTime = curTime + (float)displayTime;
			else
				g_flMenuExpireTime = curTime + 60.0f;

			// Cancel pending close timer
			g_flMenuCloseTime = 0.0f;
		}
		else
		{
			// Server explicitly closed the menu
			g_bSideMenuOpen = false;
			g_flMenuCloseTime = 0.0f;
		}
	}
	if (g_pfnOrigShowMenu)
		return g_pfnOrigShowMenu(pszName, iSize, pbuf);
	return 0;
}

void ValorantHUD_AddKillNotice(const char* killer, const char* victim, const char* weapon, int killerId, int victimId, int kTeam, int vTeam, bool isHs, bool isLocal, int streak, int isKillerBot, int isVictimBot)
{
	int maxNotices = (vh_killfeed_max && vh_killfeed_max->value >= 3.0f) ? (int)vh_killfeed_max->value : 5;
	if (maxNotices > MAX_KILL_NOTICES) maxNotices = MAX_KILL_NOTICES;

	// Shift notices
	for (int i = maxNotices - 1; i > 0; i--)
	{
		g_HUDState.killNotices[i] = g_HUDState.killNotices[i - 1];
	}

	strncpy(g_HUDState.killNotices[0].killer, killer, 31);
	strncpy(g_HUDState.killNotices[0].victim, victim, 31);
	strncpy(g_HUDState.killNotices[0].weapon, weapon, 31);
	g_HUDState.killNotices[0].killerId = killerId;
	g_HUDState.killNotices[0].victimId = victimId;
	g_HUDState.killNotices[0].killerTeam = kTeam;
	g_HUDState.killNotices[0].victimTeam = vTeam;
	g_HUDState.killNotices[0].isHeadshot = isHs;
	g_HUDState.killNotices[0].isKillerLocal = isLocal;
	g_HUDState.killNotices[0].streak = streak;

	bool bKillerBot = (isKillerBot == -1) ? (killerId <= 0 || ValorantHUD_IsPlayerBot(killerId)) : (isKillerBot != 0);
	bool bVictimBot = (isVictimBot == -1) ? (victimId <= 0 || ValorantHUD_IsPlayerBot(victimId)) : (isVictimBot != 0);

	g_HUDState.killNotices[0].isKillerBot = bKillerBot;
	g_HUDState.killNotices[0].isVictimBot = bVictimBot;
	g_HUDState.killNotices[0].timestamp = gEngfuncs.GetClientTime();

	if (g_HUDState.killNoticeCount < maxNotices)
		g_HUDState.killNoticeCount++;
}

void ValorantHUD_ShowCombatReport(int killer, int dmgDealt, int hitsDealt, int killerHp, int killerArmor, int dmgTaken, int hitsTaken, int isHs, const char* weapon)
{
	if (!vh_combatreport || vh_combatreport->value <= 0.0f)
		return;

	g_HUDState.combatReport.active = true;
	g_HUDState.combatReport.killerId = killer;
	g_HUDState.combatReport.dmgDealt = dmgDealt;
	g_HUDState.combatReport.hitsDealt = hitsDealt;
	g_HUDState.combatReport.killerRemainingHp = killerHp;
	g_HUDState.combatReport.killerArmor = killerArmor;
	g_HUDState.combatReport.dmgTaken = dmgTaken;
	g_HUDState.combatReport.hitsTaken = hitsTaken;
	g_HUDState.combatReport.isHeadshot = (isHs != 0);
	g_HUDState.combatReport.showTime = gEngfuncs.GetClientTime();
	if (!vh_combatreport_time && gEngfuncs.pfnGetCvarPointer)
		vh_combatreport_time = gEngfuncs.pfnGetCvarPointer("vh_combatreport_time");
	g_HUDState.combatReport.duration = (vh_combatreport_time && vh_combatreport_time->value > 0.5f) ? vh_combatreport_time->value : 6.0f;

	strncpy(g_HUDState.combatReport.killerName, "Enemy", sizeof(g_HUDState.combatReport.killerName) - 1);
	g_HUDState.combatReport.killerTeam = 0;
	if (killer >= 1 && killer < MAX_PLAYERS)
	{
		hud_player_info_t info;
		gEngfuncs.pfnGetPlayerInfo(killer, &info);
		if (info.name && info.name[0])
			strncpy(g_HUDState.combatReport.killerName, info.name, sizeof(g_HUDState.combatReport.killerName) - 1);
		g_HUDState.combatReport.killerTeam = g_HUDState.players[killer].team;
	}

	if (weapon && weapon[0])
		strncpy(g_HUDState.combatReport.killerWeapon, weapon, sizeof(g_HUDState.combatReport.killerWeapon) - 1);
	else
		strncpy(g_HUDState.combatReport.killerWeapon, "weapon", sizeof(g_HUDState.combatReport.killerWeapon) - 1);
}

static void ValorantHUD_ClearModeStates(void)
{
	memset(&g_HUDState.vipBounty, 0, sizeof(g_HUDState.vipBounty));
	memset(&g_HUDState.retake, 0, sizeof(g_HUDState.retake));
	memset(&g_HUDState.escalation, 0, sizeof(g_HUDState.escalation));
	memset(&g_HUDState.scoutsman, 0, sizeof(g_HUDState.scoutsman));
	memset(&g_HUDState.snowball, 0, sizeof(g_HUDState.snowball));
	memset(&g_HUDState.endScreen, 0, sizeof(g_HUDState.endScreen));
	ValorantMapVote_Close();
}

bool ValorantEndScreen_IsActive(void)
{
	if (vh_endscreen && vh_endscreen->value <= 0.0f)
		return false;
	if (!g_HUDState.endScreen.active)
		return false;

	float curTime = gEngfuncs.GetClientTime();
	// For real map changes, keep holding the endscreen camera far past duration so slow
	// server/map transitions never snap back to a frozen 1st-person weapon camera.
	// Preview mode still auto-expires shortly after duration as a safety net.
	bool isPreview = (g_HUDState.endScreen.nextMap[0] != '\0' &&
	                  _stricmp(g_HUDState.endScreen.nextMap, "PREVIEW") == 0);
	float maxHold = isPreview
		? (g_HUDState.endScreen.duration + 2.0f)
		: (g_HUDState.endScreen.duration + 25.0f);
	if (g_HUDState.endScreen.duration > 0.0f &&
	    curTime - g_HUDState.endScreen.startTime > maxHold)
	{
		g_HUDState.endScreen.active = false;
		return false;
	}
	return true;
}

void ValorantEndScreen_CalcRefdef(struct ref_params_s *pparams)
{
	if (!pparams || !g_HUDState.endScreen.active)
		return;

	const ValorantEndScreenState& es = g_HUDState.endScreen;
	float curTime = gEngfuncs.GetClientTime();
	float elapsed = curTime - es.startTime;
	if (elapsed < 0.0f) elapsed = 0.0f;
	float dur = (es.duration > 0.1f) ? es.duration : 8.0f;
	float t = elapsed / dur;
	if (t > 1.0f) t = 1.0f;

	// Build orthonormal camera basis from base look direction
	float fx = es.camLook[0] - es.camOrigin[0];
	float fy = es.camLook[1] - es.camOrigin[1];
	float fz = es.camLook[2] - es.camOrigin[2];
	float flen = sqrtf(fx * fx + fy * fy + fz * fz);
	if (flen > 0.001f) { fx /= flen; fy /= flen; fz /= flen; }
	else { fx = 1.0f; fy = 0.0f; fz = 0.0f; }

	// Right = normalize(cross(fwd, worldUp))
	float rx = fy;
	float ry = -fx;
	float rlen = sqrtf(rx * rx + ry * ry);
	if (rlen > 0.001f) { rx /= rlen; ry /= rlen; }
	else { rx = 0.0f; ry = -1.0f; }

	// Smooth cinematic ease-out dolly back + gentle curved drift + subtle breathing
	float ease = 1.0f - (1.0f - t) * (1.0f - t);
	float dollyBack = 28.0f * ease;
	float sideCurve = sinf(t * 2.5f) * 16.0f;
	float vertRise  = 7.0f * ease + sinf(elapsed * 0.8f) * 1.4f;

	float camPos[3] = {
		es.camOrigin[0] - fx * dollyBack + rx * sideCurve,
		es.camOrigin[1] - fy * dollyBack + ry * sideCurve,
		es.camOrigin[2] - fz * dollyBack + vertRise
	};

	float lookPos[3] = {
		es.camLook[0] + rx * (sinf(t * 2.5f) * 2.8f),
		es.camLook[1] + ry * (sinf(t * 2.5f) * 2.8f),
		es.camLook[2] + 2.0f * ease
	};

	float dx = lookPos[0] - camPos[0];
	float dy = lookPos[1] - camPos[1];
	float dz = lookPos[2] - camPos[2];
	float dist2d = sqrtf(dx * dx + dy * dy);
	float pitch = -atan2f(dz, dist2d) * (180.0f / 3.14159265f);
	float yaw   =  atan2f(dy, dx) * (180.0f / 3.14159265f);

	pparams->vieworg[0] = camPos[0];
	pparams->vieworg[1] = camPos[1];
	pparams->vieworg[2] = camPos[2];

	pparams->viewangles[0] = pitch;
	pparams->viewangles[1] = yaw;
	pparams->viewangles[2] = 0.0f;

	pparams->cl_viewangles[0] = pitch;
	pparams->cl_viewangles[1] = yaw;
	pparams->cl_viewangles[2] = 0.0f;

	pparams->punchangle[0] = 0.0f;
	pparams->punchangle[1] = 0.0f;
	pparams->punchangle[2] = 0.0f;

	pparams->crosshairangle[0] = 0.0f;
	pparams->crosshairangle[1] = 0.0f;
	pparams->crosshairangle[2] = 0.0f;

	pparams->viewentity = 0;
	pparams->intermission = 0;
}

int ValorantEndScreen_FindSlotByPlayerId(int playerId)
{
	if (!g_HUDState.endScreen.active)
		return -1;
	for (int s = 0; s < g_HUDState.endScreen.count; s++)
	{
		if (g_HUDState.endScreen.slots[s].playerId == playerId)
			return s;
	}
	return -1;
}

void ValorantEndScreen_GetSlotFacingYaw(int slotIdx, float &outYaw)
{
	if (slotIdx < 0 || slotIdx >= g_HUDState.endScreen.count)
	{
		outYaw = 0.0f;
		return;
	}
	const ValorantEndScreenSlot& slot = g_HUDState.endScreen.slots[slotIdx];
	float dx = g_HUDState.endScreen.camOrigin[0] - slot.origin[0];
	float dy = g_HUDState.endScreen.camOrigin[1] - slot.origin[1];
	outYaw = atan2f(dy, dx) * (180.0f / 3.14159265f);
}

bool ValorantEndScreen_GetLocalLookAngles(float out[3])
{
	if (!g_HUDState.endScreen.active)
		return false;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	if (!pLocal)
		return false;

	int localId = pLocal->index;
	for (int s = 0; s < g_HUDState.endScreen.count; s++)
	{
		if (g_HUDState.endScreen.slots[s].playerId == localId)
		{
			float dx = g_HUDState.endScreen.camOrigin[0] - g_HUDState.endScreen.slots[s].origin[0];
			float dy = g_HUDState.endScreen.camOrigin[1] - g_HUDState.endScreen.slots[s].origin[1];
			float yaw = atan2f(dy, dx) * (180.0f / 3.14159265f);
			out[0] = 0.0f;
			out[1] = yaw;
			out[2] = 0.0f;
			return true;
		}
	}
	return false;
}

static int SplitColonFields(char* buf, const char** outFields, int maxFields)
{
	if (!buf || maxFields <= 0)
		return 0;

	int count = 0;
	char* p = buf;
	while (count < maxFields)
	{
		outFields[count++] = p;
		char* sep = strchr(p, ':');
		if (!sep)
			break;
		*sep = '\0';
		p = sep + 1;
	}
	return count;
}

void ValorantHUD_DirectorMessage(int iSize, void *pbuf)
{
	if (!pbuf || iSize < 6)
		return;

	unsigned char *data = (unsigned char *)pbuf;
	if (data[0] == 6) // DRC_CMD_MESSAGE
	{
		for (int i = 1; i <= iSize - 6; i++)
		{
			if (data[i+4] != ':')
				continue;

			bool isVrep = (data[i] == 'V' && data[i+1] == 'R' && data[i+2] == 'E' && data[i+3] == 'P');
			bool isVipb = (data[i] == 'V' && data[i+1] == 'I' && data[i+2] == 'P' && data[i+3] == 'B');
			bool isRetk = (data[i] == 'R' && data[i+1] == 'E' && data[i+2] == 'T' && data[i+3] == 'K');
			bool isEsca = (data[i] == 'E' && data[i+1] == 'S' && data[i+2] == 'C' && data[i+3] == 'A');
			bool isScot = (data[i] == 'S' && data[i+1] == 'C' && data[i+2] == 'O' && data[i+3] == 'T');
			bool isSnow = (data[i] == 'S' && data[i+1] == 'N' && data[i+2] == 'O' && data[i+3] == 'W');
			bool isEndm = (data[i] == 'E' && data[i+1] == 'N' && data[i+2] == 'D' && data[i+3] == 'M');
			bool isMvot = (data[i] == 'M' && data[i+1] == 'V' && data[i+2] == 'O' && data[i+3] == 'T');
			bool isRinf = (data[i] == 'R' && data[i+1] == 'I' && data[i+2] == 'N' && data[i+3] == 'F');
			bool isRadr = (data[i] == 'R' && data[i+1] == 'A' && data[i+2] == 'D' && data[i+3] == 'R');
			bool isDmkp = (data[i] == 'D' && data[i+1] == 'M' && data[i+2] == 'K' && data[i+3] == 'P');

			if (!isVrep && !isVipb && !isRetk && !isEsca && !isScot && !isSnow && !isEndm && !isMvot && !isRinf && !isRadr && !isDmkp)
				continue;

			int remain = iSize - (i + 5);
			if (remain <= 0)
				break;

			char payload[256];
			int copyLen = (remain < (int)sizeof(payload) - 1) ? remain : (int)sizeof(payload) - 1;
			memcpy(payload, data + i + 5, copyLen);
			payload[copyLen] = '\0';

			// Trim trailing CR/LF if present
			for (int k = 0; payload[k]; k++)
			{
				if (payload[k] == '\r' || payload[k] == '\n')
				{
					payload[k] = '\0';
					break;
				}
			}

			float curTime = gEngfuncs.GetClientTime();

			if (isVrep)
			{
				int killer = 0, dmgDealt = 0, hitsDealt = 0, killerHp = 0, killerArmor = 0;
				int dmgTaken = 0, hitsTaken = 0, isHs = 0;
				char wpn[32] = { 0 };
				if (sscanf(payload, "%d:%d:%d:%d:%d:%d:%d:%d:%31s",
					&killer, &dmgDealt, &hitsDealt, &killerHp, &killerArmor,
					&dmgTaken, &hitsTaken, &isHs, wpn) >= 8)
				{
					ValorantHUD_ShowCombatReport(killer, dmgDealt, hitsDealt, killerHp, killerArmor, dmgTaken, hitsTaken, isHs, wpn);
				}
			}
			else if (isVipb)
			{
				// VIPB:<active>:<targetEnt>:<timeLeft>:<streak>:<mapRecord>:<maxTime>
				const char* fields[8] = { 0 };
				int n = SplitColonFields(payload, fields, 8);
				if (n >= 5)
				{
					int active = atoi(fields[0]);
					g_HUDState.vipBounty.active = (active != 0);
					g_HUDState.vipBounty.targetEnt = atoi(fields[1]);
					g_HUDState.vipBounty.timeLeft = (float)atof(fields[2]);
					g_HUDState.vipBounty.streak = atoi(fields[3]);
					g_HUDState.vipBounty.mapRecord = atoi(fields[4]);
					float maxTime = (n >= 6) ? (float)atof(fields[5]) : 14.0f;
					if (maxTime <= 0.0f) maxTime = 14.0f;
					g_HUDState.vipBounty.maxTime = maxTime;
					g_HUDState.vipBounty.lastUpdateTime = curTime;
				}
			}
			else if (isRetk)
			{
				// RETK:<active>:<site>:<aliveBots>:<bombLeft>:<wins>:<streak>:<state>[:<bx>:<by>:<bz>]
				const char* fields[12] = { 0 };
				int n = SplitColonFields(payload, fields, 12);
				if (n >= 7)
				{
					int active = atoi(fields[0]);
					g_HUDState.retake.active = (active != 0);
					if (fields[1][0] != '\0')
					{
						strncpy(g_HUDState.retake.site, fields[1], sizeof(g_HUDState.retake.site) - 1);
						g_HUDState.retake.site[sizeof(g_HUDState.retake.site) - 1] = '\0';
					}
					else
					{
						strncpy(g_HUDState.retake.site, "A", sizeof(g_HUDState.retake.site) - 1);
					}
					g_HUDState.retake.aliveBots = atoi(fields[2]);
					g_HUDState.retake.bombLeft = (float)atof(fields[3]);
					g_HUDState.retake.wins = atoi(fields[4]);
					g_HUDState.retake.streak = atoi(fields[5]);
					g_HUDState.retake.state = atoi(fields[6]);
					g_HUDState.retake.lastUpdateTime = curTime;
				}
			}
			else if (isEsca)
			{
				// ESCA:<active>:<wave>:<aliveBots>:<streak>:<bestStreak>:<state>
				const char* fields[8] = { 0 };
				int n = SplitColonFields(payload, fields, 8);
				if (n >= 6)
				{
					int active = atoi(fields[0]);
					g_HUDState.escalation.active = (active != 0);
					g_HUDState.escalation.wave = atoi(fields[1]);
					g_HUDState.escalation.aliveBots = atoi(fields[2]);
					g_HUDState.escalation.streak = atoi(fields[3]);
					g_HUDState.escalation.bestStreak = atoi(fields[4]);
					g_HUDState.escalation.state = atoi(fields[5]);
					g_HUDState.escalation.lastUpdateTime = curTime;
				}
			}
			else if (isScot)
			{
				// SCOT:<active>:<ffa>:<scoreCT>:<scoreT>:<myFrags>:<gravity>:<players>
				const char* fields[8] = { 0 };
				int n = SplitColonFields(payload, fields, 8);
				if (n >= 7)
				{
					int active = atoi(fields[0]);
					g_HUDState.scoutsman.active = (active != 0);
					g_HUDState.scoutsman.ffa = (atoi(fields[1]) != 0);
					g_HUDState.scoutsman.scoreCT = atoi(fields[2]);
					g_HUDState.scoutsman.scoreT = atoi(fields[3]);
					g_HUDState.scoutsman.myFrags = atoi(fields[4]);
					g_HUDState.scoutsman.gravity = atoi(fields[5]);
					g_HUDState.scoutsman.players = atoi(fields[6]);
					g_HUDState.scoutsman.lastUpdateTime = curTime;
				}
			}
			else if (isSnow)
			{
				// SNOW:0
				// SNOW:1:<ffa>:<scCT>:<scT>:<limit>:<frags>:<hill>:<zone>:<owner>:<capPct>:<inZone>:<rotSec>:<hx,hy,hz>:<evt>:<evtLeft>:<infBomb>:<isSanta>:<bombs>:<bombMax>:<bombCd10>:<cocoa>:<fw>:<sm>:<smCd10>:<chgPct>:<gCnt>:<gifts>
				const char* fields[30] = { 0 };
				int n = SplitColonFields(payload, fields, 30);
				if (n >= 1 && atoi(fields[0]) == 0)
				{
					memset(&g_HUDState.snowball, 0, sizeof(g_HUDState.snowball));
				}
				else if (n >= 26)
				{
					ValorantSnowballState& sb = g_HUDState.snowball;
					sb.active      = true;
					sb.ffa         = (atoi(fields[1]) != 0);
					sb.scoreCT     = atoi(fields[2]);
					sb.scoreT      = atoi(fields[3]);
					sb.scoreLimit  = atoi(fields[4]);
					if (sb.scoreLimit <= 0) sb.scoreLimit = 50;
					sb.myFrags     = atoi(fields[5]);
					sb.hillEnabled = (atoi(fields[6]) != 0);
					strncpy(sb.zoneName, fields[7], sizeof(sb.zoneName) - 1);
					sb.zoneName[sizeof(sb.zoneName) - 1] = '\0';
					sb.hillOwner   = atoi(fields[8]);
					sb.capturePct  = atoi(fields[9]);
					if (sb.capturePct < -100) sb.capturePct = -100;
					if (sb.capturePct > 100) sb.capturePct = 100;
					sb.inZone      = (atoi(fields[10]) != 0);
					sb.rotateSec   = atoi(fields[11]);
					float hx = 0.0f, hy = 0.0f, hz = 0.0f;
					sscanf(fields[12], "%f,%f,%f", &hx, &hy, &hz);
					sb.hillOrigin[0] = hx; sb.hillOrigin[1] = hy; sb.hillOrigin[2] = hz;
					sb.activeEvent = atoi(fields[13]);
					sb.eventLeft   = atoi(fields[14]);
					sb.infBombs    = (atoi(fields[15]) != 0);
					sb.isSanta     = (atoi(fields[16]) != 0);
					sb.bombs       = atoi(fields[17]);
					sb.bombMax     = atoi(fields[18]);
					sb.bombCd      = (float)atoi(fields[19]) * 0.1f;
					sb.cocoa       = atoi(fields[20]);
					sb.fireworks   = atoi(fields[21]);
					sb.snowmen     = atoi(fields[22]);
					sb.snowmanCd   = (float)atoi(fields[23]) * 0.1f;
					sb.chargePct   = atoi(fields[24]);
					sb.giftCount   = 0;
					if (n >= 27 && fields[26][0] != '\0')
					{
						char gbuf[128];
						strncpy(gbuf, fields[26], sizeof(gbuf) - 1);
						gbuf[sizeof(gbuf) - 1] = '\0';
						char* tok = strtok(gbuf, ";");
						while (tok && sb.giftCount < SNOW_MAX_GIFTS)
						{
							int gt = 0; float gx = 0.0f, gy = 0.0f, gz = 0.0f;
							if (sscanf(tok, "%d,%f,%f,%f", &gt, &gx, &gy, &gz) == 4)
							{
								sb.gifts[sb.giftCount].type = gt;
								sb.gifts[sb.giftCount].origin[0] = gx;
								sb.gifts[sb.giftCount].origin[1] = gy;
								sb.gifts[sb.giftCount].origin[2] = gz;
								sb.giftCount++;
							}
							tok = strtok(NULL, ";");
						}
					}
					sb.lastUpdateTime = curTime;
				}
			}
			else if (isEndm)
			{
				// ENDM:0
				// ENDM:1:<dur>:<cx>:<cy>:<cz>:<lx>:<ly>:<lz>:<nextMap>:<cnt>:<id,x,y,z,k,d;...>
				const char* fields[12] = { 0 };
				int n = SplitColonFields(payload, fields, 12);
				if (n >= 1)
				{
					int active = atoi(fields[0]);
					if (!active)
					{
						memset(&g_HUDState.endScreen, 0, sizeof(g_HUDState.endScreen));
					}
					else if (n >= 11)
					{
						ValorantEndScreenState es;
						memset(&es, 0, sizeof(es));
						es.active = true;
						es.startTime = curTime;
						es.duration = (float)atof(fields[1]);
						if (es.duration < 1.0f) es.duration = 8.0f;

						es.camOrigin[0] = (float)atof(fields[2]);
						es.camOrigin[1] = (float)atof(fields[3]);
						es.camOrigin[2] = (float)atof(fields[4]);

						es.camLook[0] = (float)atof(fields[5]);
						es.camLook[1] = (float)atof(fields[6]);
						es.camLook[2] = (float)atof(fields[7]);

						float dx = es.camLook[0] - es.camOrigin[0];
						float dy = es.camLook[1] - es.camOrigin[1];
						float dz = es.camLook[2] - es.camOrigin[2];
						float dist2d = sqrtf(dx * dx + dy * dy);
						es.camAngles[0] = -atan2f(dz, dist2d) * (180.0f / 3.14159265f);
						es.camAngles[1] = atan2f(dy, dx) * (180.0f / 3.14159265f);
						es.camAngles[2] = 0.0f;

						strncpy(es.nextMap, fields[8], sizeof(es.nextMap) - 1);
						es.nextMap[sizeof(es.nextMap) - 1] = '\0';

						int declaredCnt = atoi(fields[9]);
						if (declaredCnt > ENDSCREEN_MAX_SLOTS) declaredCnt = ENDSCREEN_MAX_SLOTS;

						const char* pSlot = fields[10];
						int parsed = 0;
						while (pSlot && *pSlot && parsed < declaredCnt)
						{
							int pid = 0, fr = 0, dt = 0, anim = -1;
							float sx = 0.0f, sy = 0.0f, sz = 0.0f;
							int got = sscanf(pSlot, "%d,%f,%f,%f,%d,%d,%d", &pid, &sx, &sy, &sz, &fr, &dt, &anim);
							if (got >= 6)
							{
								es.slots[parsed].playerId = pid;
								es.slots[parsed].origin[0] = sx;
								es.slots[parsed].origin[1] = sy;
								es.slots[parsed].origin[2] = sz;
								es.slots[parsed].frags = fr;
								es.slots[parsed].deaths = dt;
								es.slots[parsed].animId = (got >= 7 && anim >= 0) ? anim : parsed;
								parsed++;
							}
							const char* semi = strchr(pSlot, ';');
							if (!semi) break;
							pSlot = semi + 1;
						}
						es.count = parsed;
						g_HUDState.endScreen = es;
						ValorantEndScreen_ResetDebugLog();
					}
				}
			}
			else if (isRinf)
			{
				ValorantRadar_OnDirectorInfo(payload);
			}
			else if (isRadr)
			{
				ValorantRadar_OnDirectorData(payload);
			}
			else if (isDmkp)
			{
				float dur = 0.0f;
				int ffa = 0;
				int parsed = sscanf(payload, "%f:%d", &dur, &ffa);
				if (parsed >= 1)
					ValorantRadar_OnKillPulse(dur, (parsed >= 2) ? ffa : 0);
			}
			else if (isMvot)
			{
				// MVOT:0
				// MVOT:1:<dur>:<preview>:<m0>[:<m1>[:<m2>]]
				// MVOT:2:<id>=<slot>;<id>=<slot>;...
				// MVOT:3:<winnerIdx>:<winnerMap>
				const char* fields[8] = { 0 };
				int n = SplitColonFields(payload, fields, 8);
				if (n >= 1)
				{
					int cmdType = atoi(fields[0]);
					if (cmdType == 0)
					{
						ValorantMapVote_Close();
					}
					else if (cmdType == 1 && n >= 4)
					{
						ResetMapVoteStruct();
						ValorantMapVoteState& mv = g_HUDState.mapVote;
						mv.active = true;
						mv.revealing = false;
						mv.startTime = curTime;
						mv.duration = (float)atof(fields[1]);
						if (mv.duration < 1.0f) mv.duration = 5.0f;
						mv.preview = (atoi(fields[2]) != 0);

						int mapCount = 0;
						for (int f = 3; f < n && mapCount < MAPVOTE_MAX_MAPS; f++)
						{
							if (fields[f] && fields[f][0] != '\0')
							{
								strncpy(mv.maps[mapCount], fields[f], sizeof(mv.maps[mapCount]) - 1);
								mv.maps[mapCount][sizeof(mv.maps[mapCount]) - 1] = '\0';
								mapCount++;
							}
						}
						mv.count = mapCount;

						if (mv.count > 0)
						{
							g_bMatchScoreboardOpen = false;
							g_bAllTimeScoreboardOpen = false;
							g_bSideMenuOpen = false;
							ValorantHUD_UpdateModalCursorState();
							if (gEngfuncs.pfnClientCmd)
								gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
						}
						else
						{
							ValorantMapVote_Close();
						}
					}
					else if (cmdType == 2)
					{
						ValorantMapVoteState& mv = g_HUDState.mapVote;
						if (mv.active)
						{
							for (int k = 0; k < MAX_PLAYERS; k++)
								mv.votes[k] = -1;
							mv.localChoice = -1;

							cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
							int localId = pLocal ? pLocal->index : 0;

							if (n >= 2 && fields[1] && fields[1][0] != '\0')
							{
								const char* p = fields[1];
								while (p && *p)
								{
									int pid = 0, slot = -1;
									if (sscanf(p, "%d=%d", &pid, &slot) == 2)
									{
										if (pid >= 1 && pid < MAX_PLAYERS && slot >= 0 && slot < mv.count)
										{
											mv.votes[pid] = slot;
											if (pid == localId)
												mv.localChoice = slot;
										}
									}
									const char* semi = strchr(p, ';');
									if (!semi) break;
									p = semi + 1;
								}
							}
						}
					}
					else if (cmdType == 3 && n >= 3)
					{
						ValorantMapVoteState& mv = g_HUDState.mapVote;
						if (mv.active)
						{
							mv.revealing = true;
							int wIdx = atoi(fields[1]);
							if (wIdx < 0 || wIdx >= mv.count) wIdx = 0;
							mv.winnerIdx = wIdx;
							strncpy(mv.winnerMap, fields[2], sizeof(mv.winnerMap) - 1);
							mv.winnerMap[sizeof(mv.winnerMap) - 1] = '\0';
						}
					}
				}
			}
			break;
		}
	}
}

static void Cmd_ValorantMenu(void)
{
	ValorantGUI_Open();
}

static void Cmd_ValorantTestKeybinds(void)
{
	ValorantRender_TriggerKeybindPrompt();
	gEngfuncs.Con_Printf("[ValorantHUD] Triggered keybinds overlay prompt!\n");
}

static void Cmd_ValorantTestDmg(void)
{
	g_HUDState.health = (rand() % 95) + 5;
	g_HUDState.armor = (rand() % 90) + 10;
	gEngfuncs.Con_Printf("[ValorantHUD] Test HP set to: %d, Armor: %d\n", g_HUDState.health, g_HUDState.armor);
}

static void Cmd_ValorantCheckAvatar(void)
{
	InitSteamAPI();
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	int targetIndex = pLocal ? pLocal->index : 1;
	if (gEngfuncs.Cmd_Argc() >= 2)
	{
		int idx = atoi(gEngfuncs.Cmd_Argv(1));
		if (idx >= 1 && idx < MAX_PLAYERS)
			targetIndex = idx;
	}

	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(targetIndex, &info);

	void* pUser = GetSteamUser();
	void* pFriends = GetSteamFriends();
	void* pUtils = GetSteamUtils();

	uint64 userSteamId = 0;
	if (pUser && pfnGetSteamID)
	{
		userSteamId = pfnGetSteamID(pUser);
	}

	bool isBotDetected = ValorantHUD_IsPlayerBot(targetIndex);
	bool isBot = false;
	unsigned int tex = ValorantHUD_GetPlayerAvatar(targetIndex, &isBot);

	gEngfuncs.Con_Printf("================ [ValorantHUD Avatar Diagnostic] ================\n");
	gEngfuncs.Con_Printf("Player Index: %d\n", targetIndex);
	gEngfuncs.Con_Printf("Player Name: '%s'\n", info.name ? info.name : "NULL");
	gEngfuncs.Con_Printf("Info.m_nSteamID: %llu\n", info.m_nSteamID);
	gEngfuncs.Con_Printf("IsPlayerBot(): %s\n", isBotDetected ? "YES (BOT)" : "NO (HUMAN)");
	gEngfuncs.Con_Printf("SteamUser(): %p, GetSteamID(): %llu\n", pUser, userSteamId);
	gEngfuncs.Con_Printf("SteamFriends(): %p, SteamUtils(): %p\n", pFriends, pUtils);
	gEngfuncs.Con_Printf("Avatar Texture GL ID: %u (isBot=%d)\n", tex, isBot ? 1 : 0);
	gEngfuncs.Con_Printf("=================================================================\n");
}

static void Cmd_ValorantTestKill(void)
{
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	int localId = pLocal ? pLocal->index : 1;
	ValorantHUD_AddKillNotice("Me", "simslater", "vandal", localId, 2, 2, 1, true, true, 1);
	gEngfuncs.Con_Printf("[ValorantHUD] Added test kill notice (Single kill)!\n");
}

static void Cmd_ValorantTestKillStreak(void)
{
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	int localId = pLocal ? pLocal->index : 1;
	ValorantHUD_AddKillNotice("Me", "Enemy_Ace", "vandal", localId, 2, 2, 1, true, true, 4);
	gEngfuncs.Con_Printf("[ValorantHUD] Added test kill notice with Streak IV!\n");
}

static void Cmd_ValorantTestKillPvP(void)
{
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	int localId = pLocal ? pLocal->index : 1;
	int fakeVictimId = (localId == 2) ? 3 : 2;
	ValorantHUD_AddKillNotice("Me", "Player_Two", "ak47", localId, fakeVictimId, 2, 1, true, true, 1, 0, 0);
	gEngfuncs.Con_Printf("[ValorantHUD] Added test PvP (Human vs Human) kill notice!\n");
}

static void Cmd_ValorantTestReport(void)
{
	ValorantHUD_ShowCombatReport(1, 120, 4, 30, 0, 150, 3, 1, "ak47");
	gEngfuncs.Con_Printf("[ValorantHUD] Preview Combat Report triggered (120 dealt / 150 taken).\n");
}

cvar_t *vh_killfeed_alpha = NULL;
cvar_t *vh_killfeed_avatars = NULL;
cvar_t *vh_killfeed_streaks = NULL;
cvar_t *vh_killfeed_me_name = NULL;
cvar_t *vh_killfeed_pvp_highlight = NULL;
cvar_t *vh_killfeed_time = NULL;
cvar_t *vh_killfeed_max = NULL;
cvar_t *vh_combatreport_pos_y = NULL;
cvar_t *vh_combatreport_show_enemy_hp = NULL;
cvar_t *vh_endscreen = NULL;
cvar_t *mm_lang = NULL;

bool ValorantHUD_IsEnglish(void)
{
	if (!mm_lang && gEngfuncs.pfnGetCvarPointer)
		mm_lang = gEngfuncs.pfnGetCvarPointer("mm_lang");
	return (mm_lang && mm_lang->value >= 0.5f);
}

const char* VHLoc(const char* ru, const char* en)
{
	return ValorantHUD_IsEnglish() ? en : ru;
}

void ValorantHUD_Init(void)
{
	vh_enable = RegisterCVar("vh_enable", "1", FCVAR_ARCHIVE);
	vh_hide_default = RegisterCVar("vh_hide_default", "1", FCVAR_ARCHIVE);
	vh_scale = RegisterCVar("vh_scale", "1.0", FCVAR_ARCHIVE);
	vh_pink_r = RegisterCVar("vh_pink_r", "255", FCVAR_ARCHIVE);
	vh_pink_g = RegisterCVar("vh_pink_g", "174", FCVAR_ARCHIVE);
	vh_pink_b = RegisterCVar("vh_pink_b", "201", FCVAR_ARCHIVE);
	vh_accent_r = RegisterCVar("vh_accent_r", "0", FCVAR_ARCHIVE);
	vh_accent_g = RegisterCVar("vh_accent_g", "245", FCVAR_ARCHIVE);
	vh_accent_b = RegisterCVar("vh_accent_b", "212", FCVAR_ARCHIVE);
	vh_ammo_offset_x = RegisterCVar("vh_ammo_offset_x", "0", FCVAR_ARCHIVE);
	vh_menu_override = RegisterCVar("vh_menu_override", "1", FCVAR_ARCHIVE);

	vh_killfeed = RegisterCVar("vh_killfeed", "1", FCVAR_ARCHIVE);
	vh_killfeed_alpha = RegisterCVar("vh_killfeed_alpha", "210", FCVAR_ARCHIVE);
	vh_killfeed_avatars = RegisterCVar("vh_killfeed_avatars", "1", FCVAR_ARCHIVE);
	vh_killfeed_streaks = RegisterCVar("vh_killfeed_streaks", "1", FCVAR_ARCHIVE);
	vh_killfeed_me_name = RegisterCVar("vh_killfeed_me_name", "1", FCVAR_ARCHIVE);
	vh_killfeed_pvp_highlight = RegisterCVar("vh_killfeed_pvp_highlight", "1", FCVAR_ARCHIVE);
	vh_killfeed_time = RegisterCVar("vh_killfeed_time", "5.0", FCVAR_ARCHIVE);
	vh_killfeed_max = RegisterCVar("vh_killfeed_max", "5", FCVAR_ARCHIVE);

	vh_combatreport = RegisterCVar("vh_combatreport", "1", FCVAR_ARCHIVE);
	vh_combatreport_time = RegisterCVar("vh_combatreport_time", "6.0", FCVAR_ARCHIVE);
	vh_combatreport_pos_y = RegisterCVar("vh_combatreport_pos_y", "40", FCVAR_ARCHIVE);
	vh_combatreport_show_enemy_hp = RegisterCVar("vh_combatreport_show_enemy_hp", "1", FCVAR_ARCHIVE);
	vh_scoreboard = RegisterCVar("vh_scoreboard", "1", FCVAR_ARCHIVE);
	vh_dm_topbar = RegisterCVar("vh_dm_topbar", "1", FCVAR_ARCHIVE);
	vh_dm_topbar_alpha = RegisterCVar("vh_dm_topbar_alpha", "0.85", FCVAR_ARCHIVE);
	vh_dm_timer = RegisterCVar("vh_dm_timer", "1", FCVAR_ARCHIVE);
	vh_endscreen = RegisterCVar("vh_endscreen", "1", FCVAR_ARCHIVE);
	mm_lang = RegisterCVar("mm_lang", "0", 0);

	ValorantHolo_RegisterCVars(RegisterCVar);
	ValorantRadar_RegisterCVars(RegisterCVar);

	vh_menu_key = RegisterCVar("vh_menu_key", "0", FCVAR_ARCHIVE); // 0 = disabled (managed by master_menu)
	vh_debug = RegisterCVar("vh_debug", "0", 0);

	ValorantStats_Init();

	gEngfuncs.pfnAddCommand("vh_menu", Cmd_ValorantMenu);
	gEngfuncs.pfnAddCommand("vh_test_dmg", Cmd_ValorantTestDmg);
	gEngfuncs.pfnAddCommand("vh_test_kill", Cmd_ValorantTestKill);
	gEngfuncs.pfnAddCommand("vh_test_kill_streak", Cmd_ValorantTestKillStreak);
	gEngfuncs.pfnAddCommand("vh_test_kill_pvp", Cmd_ValorantTestKillPvP);
	gEngfuncs.pfnAddCommand("vh_test_report", Cmd_ValorantTestReport);
	gEngfuncs.pfnAddCommand("vh_check_avatar", Cmd_ValorantCheckAvatar);
	gEngfuncs.pfnAddCommand("vh_test_keys", Cmd_ValorantTestKeybinds);

	// Hook User Messages
	if (g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
	{
		g_pfnOrigHealth      = g_pMetaHookAPI->HookUserMsg("Health", __MsgFunc_Health);
		g_pfnOrigBattery     = g_pMetaHookAPI->HookUserMsg("Battery", __MsgFunc_Battery);
		g_pfnOrigCurWeapon   = g_pMetaHookAPI->HookUserMsg("CurWeapon", __MsgFunc_CurWeapon);
		g_pfnOrigAmmoX       = g_pMetaHookAPI->HookUserMsg("AmmoX", __MsgFunc_AmmoX);
		g_pfnOrigWeaponList  = g_pMetaHookAPI->HookUserMsg("WeaponList", __MsgFunc_WeaponList);
		g_pfnOrigMoney       = g_pMetaHookAPI->HookUserMsg("Money", __MsgFunc_Money);
		g_pfnOrigRoundTime   = g_pMetaHookAPI->HookUserMsg("RoundTime", __MsgFunc_RoundTime);
		g_pfnOrigTeamScore   = g_pMetaHookAPI->HookUserMsg("TeamScore", __MsgFunc_TeamScore);
		g_pfnOrigTeamInfo    = g_pMetaHookAPI->HookUserMsg("TeamInfo", __MsgFunc_TeamInfo);
		g_pfnOrigScoreAttrib = g_pMetaHookAPI->HookUserMsg("ScoreAttrib", __MsgFunc_ScoreAttrib);
		g_pfnOrigScoreInfo   = g_pMetaHookAPI->HookUserMsg("ScoreInfo", __MsgFunc_ScoreInfo);
		g_pfnOrigRadar       = g_pMetaHookAPI->HookUserMsg("Radar", __MsgFunc_Radar);
		g_pfnOrigDeathMsg    = g_pMetaHookAPI->HookUserMsg("DeathMsg", __MsgFunc_DeathMsg);
		g_pfnOrigResetHUD    = g_pMetaHookAPI->HookUserMsg("ResetHUD", __MsgFunc_ResetHUD);
		g_pfnOrigSayText     = g_pMetaHookAPI->HookUserMsg("SayText", __MsgFunc_SayText);
		g_pfnOrigShowMenu    = g_pMetaHookAPI->HookUserMsg("ShowMenu", __MsgFunc_ShowMenu);
	}

	memset(&g_HUDState, 0, sizeof(g_HUDState));
	InitDefaultWeaponAmmoTypes();
	ResetMapVoteStruct();
	g_HUDState.health = 100;
	g_HUDState.armor = 100;
	g_HUDState.clip = 30;
	g_HUDState.ammoReserve = 90;
	g_HUDState.weaponId = CSW_AK47;
	g_HUDState.ammoByIndex[2] = 90;
	strncpy(g_HUDState.weaponName, "AK-47", sizeof(g_HUDState.weaponName) - 1);
	g_HUDState.money = 16000;
	g_HUDState.isAlive = true;

	ValorantHUD_LoadConfig();
	ValorantRender_Init();
	ValorantRadar_Init();
	ValorantHolo_Init();
	ValorantGUI_Init();

	gEngfuncs.Con_Printf("\n============================================================\n");
	gEngfuncs.Con_Printf("  [MetaHook] Valorant Candy Ribbon HUD Plugin loaded!\n");
	gEngfuncs.Con_Printf("  -> Press [F6] in game to open HUD Settings Menu.\n");
	gEngfuncs.Con_Printf("  -> Or type 'vh_menu' in console, or '/vh' in chat.\n");
	gEngfuncs.Con_Printf("============================================================\n\n");
}

void ValorantHUD_LoadConfig(void)
{
	FILE* f = fopen("cstrike/crosshair.cfg", "r");
	if (f)
	{
		char line[256];
		while (fgets(line, sizeof(line), f))
		{
			char key[64], val[128];
			if (sscanf(line, "%63s %127[^\r\n]", key, val) == 2)
			{
				if (!strncmp(key, "vh_", 3) && strncmp(key, "vh_radar_", 9) != 0)
				{
					char *v = val;
					if (*v == '"')
					{
						v++;
						size_t len = strlen(v);
						if (len > 0 && v[len - 1] == '"') v[len - 1] = 0;
					}
					cvar_t *cv = gEngfuncs.pfnGetCvarPointer(key);
					if (cv)
					{
						gEngfuncs.Cvar_Set(key, v);
					}
				}
			}
		}
		fclose(f);
	}
}

void ValorantHUD_SaveConfig(void)
{
	// Read existing non-vh_ lines from cstrike/crosshair.cfg
	FILE* f = fopen("cstrike/crosshair.cfg", "r");
	std::string nonVhContent = "";
	if (f)
	{
		char line[512];
		while (fgets(line, sizeof(line), f))
		{
			if (strncmp(line, "vh_", 3) != 0 && strstr(line, "Valorant HUD") == NULL)
			{
				nonVhContent += line;
			}
		}
		fclose(f);
	}

	// Write back with updated vh_ settings
	f = fopen("cstrike/crosshair.cfg", "w");
	if (!f) return;

	fputs(nonVhContent.c_str(), f);
	if (!nonVhContent.empty() && nonVhContent.back() != '\n')
		fputc('\n', f);

	fprintf(f, "\n// Valorant HUD & Interface\n");
	if (vh_enable) fprintf(f, "vh_enable %d\n", (int)vh_enable->value);
	if (vh_hide_default) fprintf(f, "vh_hide_default %d\n", (int)vh_hide_default->value);
	if (vh_menu_override) fprintf(f, "vh_menu_override %d\n", (int)vh_menu_override->value);
	if (vh_ammo_offset_x) fprintf(f, "vh_ammo_offset_x %.1f\n", vh_ammo_offset_x->value);
	if (vh_scale) fprintf(f, "vh_scale %.2f\n", vh_scale->value);
	if (vh_killfeed) fprintf(f, "vh_killfeed %d\n", (int)vh_killfeed->value);
	if (vh_killfeed_avatars) fprintf(f, "vh_killfeed_avatars %d\n", (int)vh_killfeed_avatars->value);
	if (vh_killfeed_streaks) fprintf(f, "vh_killfeed_streaks %d\n", (int)vh_killfeed_streaks->value);
	if (vh_killfeed_me_name) fprintf(f, "vh_killfeed_me_name %d\n", (int)vh_killfeed_me_name->value);
	if (vh_killfeed_pvp_highlight) fprintf(f, "vh_killfeed_pvp_highlight %d\n", (int)vh_killfeed_pvp_highlight->value);
	if (vh_killfeed_alpha) fprintf(f, "vh_killfeed_alpha %.0f\n", vh_killfeed_alpha->value);
	if (vh_killfeed_time) fprintf(f, "vh_killfeed_time %.1f\n", vh_killfeed_time->value);
	if (vh_killfeed_max) fprintf(f, "vh_killfeed_max %.0f\n", vh_killfeed_max->value);
	if (vh_combatreport) fprintf(f, "vh_combatreport %d\n", (int)vh_combatreport->value);
	if (vh_combatreport_show_enemy_hp) fprintf(f, "vh_combatreport_show_enemy_hp %d\n", (int)vh_combatreport_show_enemy_hp->value);
	if (vh_combatreport_time) fprintf(f, "vh_combatreport_time %.1f\n", vh_combatreport_time->value);
	if (vh_combatreport_pos_y) fprintf(f, "vh_combatreport_pos_y %.0f\n", vh_combatreport_pos_y->value);
	if (vh_scoreboard) fprintf(f, "vh_scoreboard %d\n", (int)vh_scoreboard->value);
	if (vh_dm_topbar_alpha) fprintf(f, "vh_dm_topbar_alpha %.2f\n", vh_dm_topbar_alpha->value);
	if (vh_holo_enable) fprintf(f, "vh_holo_enable %d\n", (int)vh_holo_enable->value);
	if (vh_holo_hide_bottom) fprintf(f, "vh_holo_hide_bottom %d\n", (int)vh_holo_hide_bottom->value);
	if (vh_holo_depth_test) fprintf(f, "vh_holo_depth_test %d\n", (int)vh_holo_depth_test->value);
	if (vh_holo_follow_mode) fprintf(f, "vh_holo_follow_mode %d\n", (int)vh_holo_follow_mode->value);
	if (vh_holo_knife_mode) fprintf(f, "vh_holo_knife_mode %d\n", (int)vh_holo_knife_mode->value);
	if (vh_holo_scale) fprintf(f, "vh_holo_scale %.2f\n", vh_holo_scale->value);
	if (vh_holo_alpha) fprintf(f, "vh_holo_alpha %.2f\n", vh_holo_alpha->value);
	if (vh_holo_offset_x) fprintf(f, "vh_holo_offset_x %.1f\n", vh_holo_offset_x->value);
	if (vh_holo_offset_y) fprintf(f, "vh_holo_offset_y %.1f\n", vh_holo_offset_y->value);
	if (vh_holo_offset_z) fprintf(f, "vh_holo_offset_z %.1f\n", vh_holo_offset_z->value);
	if (vh_holo_tilt_yaw) fprintf(f, "vh_holo_tilt_yaw %.1f\n", vh_holo_tilt_yaw->value);
	if (vh_holo_tilt_pitch) fprintf(f, "vh_holo_tilt_pitch %.1f\n", vh_holo_tilt_pitch->value);
	if (vh_holo_show_ammo) fprintf(f, "vh_holo_show_ammo %d\n", (int)vh_holo_show_ammo->value);
	if (vh_holo_show_hp) fprintf(f, "vh_holo_show_hp %d\n", (int)vh_holo_show_hp->value);
	if (vh_holo_show_armor) fprintf(f, "vh_holo_show_armor %d\n", (int)vh_holo_show_armor->value);
	if (vh_holo_show_wasd) fprintf(f, "vh_holo_show_wasd %d\n", (int)vh_holo_show_wasd->value);
	if (vh_holo_show_spd) fprintf(f, "vh_holo_show_spd %d\n", (int)vh_holo_show_spd->value);
	if (vh_holo_low_alert) fprintf(f, "vh_holo_low_alert %d\n", (int)vh_holo_low_alert->value);

	fclose(f);
}

static bool g_bKeyPromptTriggered = false;

void ValorantHUD_VidInit(void)
{
	ValorantHUD_ClearModeStates();
	ValorantHUD_LoadConfig();
	g_bKeyPromptTriggered = false;
	// Clean up and release all cached avatar OpenGL textures on video reset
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

	if ((vh_hide_default && vh_hide_default->value > 0.0f) || (vh_radar_enable && vh_radar_enable->value > 0.0f))
	{
		gEngfuncs.pfnClientCmd("hideradar\n");
	}
	ValorantRender_VidInit();
	ValorantRadar_VidInit();
	ValorantHolo_VidInit();
	ValorantGUI_VidInit();
}

void ValorantHUD_Reset(void)
{
	ValorantGUI_Close();
	ValorantHUD_CloseAllTimeScoreboard();
	g_bMatchScoreboardOpen = false;
	ValorantStats_ResetMatch();
	memset(g_HUDState.players, 0, sizeof(g_HUDState.players));
	memset(g_HUDState.playerRoundKills, 0, sizeof(g_HUDState.playerRoundKills));
	memset(g_HUDState.ammoByIndex, 0, sizeof(g_HUDState.ammoByIndex));
	g_HUDState.speed2D = 0.0f;
	g_HUDState.moveKeys = 0;
	g_HUDState.roundTimeSeconds = 0;
	g_HUDState.health = 100;
	g_HUDState.isAlive = true;
	g_HUDState.bombPlanted = false;
	g_HUDState.bombDefuseProgress = 0.0f;
	ValorantHUD_ClearModeStates();
	ValorantRadar_Reset();
	g_bSideMenuOpen = false;
	g_flMenuCloseTime = 0.0f;
}

void ValorantHUD_Shutdown(void)
{
	ValorantStats_Shutdown();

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

	ValorantRender_Shutdown();
	ValorantRadar_Shutdown();
	ValorantHolo_Shutdown();
	ValorantGUI_Shutdown();
}

void ValorantHUD_LoadClient(void)
{
}

void ValorantHUD_UpdateClientData(struct client_data_s *cdata, float flTime)
{
	if (cdata)
	{
		g_HUDState.fov = cdata->fov;
	}
}

static float s_flLastSimVelTime = -1000.0f;

void ValorantHUD_UpdateSimVel(const float simvel[3])
{
	if (!simvel)
		return;
	float curTime = gEngfuncs.GetClientTime();
	s_flLastSimVelTime = curTime;
	g_HUDState.speed2D = sqrtf(simvel[0] * simvel[0] + simvel[1] * simvel[1]);
}

void ValorantHUD_TxferPredictionData(struct clientdata_s *pcd)
{
	if (pcd)
	{
		g_HUDState.health = (int)pcd->health;
		g_HUDState.isAlive = (pcd->health > 0.0f && pcd->deadflag == 0);
		g_HUDState.isSpectating = (pcd->iuser1 > 0);
		g_HUDState.specMode = pcd->iuser1;
		g_HUDState.specTarget = pcd->iuser2;
		g_HUDState.fov = pcd->fov;
		// Only fall back to unpredicted packet velocity if V_CalcRefdef simvel hasn't run recently
		float curTime = gEngfuncs.GetClientTime();
		if (curTime - s_flLastSimVelTime > 0.25f)
			g_HUDState.speed2D = sqrtf(pcd->velocity[0] * pcd->velocity[0] + pcd->velocity[1] * pcd->velocity[1]);

		// Keybind prompt on spawn removed per user request
		g_bKeyPromptTriggered = true;
	}
}

void ValorantHUD_UpdateMoveKeys(const struct usercmd_s *cmd)
{
	if (!cmd)
	{
		g_HUDState.moveKeys = 0;
		return;
	}
	int mask = 0;
	unsigned short b = cmd->buttons;
	if ((b & (1u << 3))  || cmd->forwardmove >  1.0f) mask |= 1; // W / IN_FORWARD
	if ((b & (1u << 4))  || cmd->forwardmove < -1.0f) mask |= 2; // S / IN_BACK
	if ((b & (1u << 9))  || cmd->sidemove    < -1.0f) mask |= 4; // A / IN_MOVELEFT
	if ((b & (1u << 10)) || cmd->sidemove    >  1.0f) mask |= 8; // D / IN_MOVERIGHT
	g_HUDState.moveKeys = mask;
}

void ValorantHUD_Redraw(float time, int intermission)
{
	if ((!vh_enable || vh_enable->value <= 0.0f) && !ValorantGUI_IsOpen() && !g_bSideMenuOpen && !g_bMatchScoreboardOpen && !g_bAllTimeScoreboardOpen && !ValorantMapVote_IsActive())
	{
		// Render Valorant HUD overlay (contains keybind prompt and GUI)
		ValorantRender_Draw(time);
		return;
	}

	if (intermission != 0 && !ValorantEndScreen_IsActive() && !ValorantMapVote_IsActive())
		return;

	// Render Valorant HUD overlay, scoreboard, map vote, and GUI menu within a single ImGui frame
	ValorantRender_Draw(time);
}

int ValorantHUD_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	// -1. Post-EndScreen CS 1.6 3-Map Vote Overlay
	if (ValorantMapVote_IsActive())
	{
		if (down)
		{
			bool isSlot1 = (keynum == '1' || keynum == 97) ||
				(pszCurrentBinding && strstr(pszCurrentBinding, "slot1") && !strstr(pszCurrentBinding, "slot10"));
			bool isSlot2 = (keynum == '2' || keynum == 98) ||
				(pszCurrentBinding && strstr(pszCurrentBinding, "slot2"));
			bool isSlot3 = (keynum == '3' || keynum == 99) ||
				(pszCurrentBinding && strstr(pszCurrentBinding, "slot3"));

			if (isSlot1) { ValorantMapVote_CastVote(0); return 1; }
			if (isSlot2) { ValorantMapVote_CastVote(1); return 1; }
			if (isSlot3) { ValorantMapVote_CastVote(2); return 1; }
			if (keynum == 27 && ValorantMapVote_IsPreview())
			{
				ValorantMapVote_CancelPreview();
				return 1;
			}
			// Swallow other gameplay keys while voting overlay is shown
			if (keynum == '`' || keynum == '~' || keynum == 123)
				return 0;
			return 1;
		}
		return 1;
	}

	// 0. Handle TAB key and All-Time Scoreboard
	if (vh_scoreboard && vh_scoreboard->value > 0.0f)
	{
		bool isTabKey = (keynum == 9) || (pszCurrentBinding && (strstr(pszCurrentBinding, "+showscores") || strstr(pszCurrentBinding, "showscores")));
		static bool s_bTabPhysicallyDown = false;
		static float s_flLastTabReleaseTime = 0.0f;

		if (isTabKey)
		{
			float curTime = gEngfuncs.GetClientTime();
			if (down)
			{
				if (s_bTabPhysicallyDown)
				{
					// Key is being continuously held down -> ignore typematic repeats!
					return 1;
				}
				s_bTabPhysicallyDown = true;

				// Only consider double-tap if a release happened within the last 0.35s!
				if (s_flLastTabReleaseTime > 0.0f && (curTime - s_flLastTabReleaseTime) <= 0.35f)
				{
					// Genuine double-tap detected!
					s_flLastTabReleaseTime = 0.0f; // Consume
					if (g_bAllTimeScoreboardOpen)
					{
						ValorantHUD_CloseAllTimeScoreboard();
					}
					else
					{
						ValorantHUD_OpenAllTimeScoreboard();
					}
					g_bMatchScoreboardOpen = false;
					return 1;
				}

				// Normal first press: show Match Scoreboard
				if (!g_bAllTimeScoreboardOpen)
				{
					g_bMatchScoreboardOpen = true;
				}
				return 1;
			}
			else
			{
				// Physical key release!
				s_bTabPhysicallyDown = false;
				s_flLastTabReleaseTime = curTime;

				if (g_bMatchScoreboardOpen)
				{
					g_bMatchScoreboardOpen = false;
					return 1;
				}
				if (g_bAllTimeScoreboardOpen)
				{
					return 1;
				}
			}
		}

		if (g_bAllTimeScoreboardOpen && down)
		{
			if (keynum == 27) // ESC closes All-Time Scoreboard
			{
				ValorantHUD_CloseAllTimeScoreboard();
				return 1;
			}
			// Block other game keys from firing while all-time modal is open
			return 1;
		}
	}

	if (g_bSideMenuOpen && down)
	{
		// 1. ESC cancels / closes menu immediately
		if (keynum == 27)
		{
			g_bSideMenuOpen = false;
			g_flMenuCloseTime = 0.0f;
			ValorantRender_DismissKeybindPrompt();
		}
		// 2. Digit 0 or Numpad 0 (Exit / Close slot in CS 1.6 / AMXX)
		else if (keynum == '0' || keynum == 96 || (pszCurrentBinding && strstr(pszCurrentBinding, "slot10")))
		{
			// Give server a short 0.4s window to acknowledge or send keys=0
			g_flMenuCloseTime = gEngfuncs.GetClientTime() + 0.4f;
		}
		// 3. Digits 1..9 or Numpad 1..9 (Slot selections that can open nested submenus, advanced settings, or new pages)
		else if ((keynum >= '1' && keynum <= '9') || (keynum >= 97 && keynum <= 105) ||
		         (pszCurrentBinding && (strstr(pszCurrentBinding, "slot") || strstr(pszCurrentBinding, "menuselect"))))
		{
			// CRUCIAL FOR SUB-MENUS & MULTI-PAGE MENUS:
			// DO NOT forcefully close the menu immediately!
			// If this selection opens a submenu or new page (e.g. 1 -> Pistols, or nested settings),
			// the server will send a new ShowMenu message within network ping.
			// When that new ShowMenu arrives, it immediately resets g_flMenuCloseTime = 0.0f, keeping the submenu active.
			// We only keep a generous fallback timer (3.0s) in case this was the final selection AND the server mod
			// neglected to send keys == 0.
			g_flMenuCloseTime = gEngfuncs.GetClientTime() + 3.0f;
		}
	}

	return ValorantGUI_KeyEvent(down, keynum, pszCurrentBinding);
}

void ValorantHUD_MouseEvent(int mstate)
{
	ValorantGUI_MouseEvent(mstate);
}

void ValorantHUD_Accumulate(void)
{
	ValorantGUI_Accumulate();
}

void ValorantHUD_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	ValorantGUI_CreateMove(frametime, cmd, active);
}
