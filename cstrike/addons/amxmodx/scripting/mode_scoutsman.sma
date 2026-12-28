#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>
#include <fun>

#define PLUGIN "Mode: Flying Scoutsman DM"
#define VERSION "3.3"
#define AUTHOR "AI"

#define MODE_SCOUTSMAN 3

#define MAX_FFA_SPAWNS    48
#define MAX_TDM_SPAWNS    24
#define RESPAWN_DELAY     1.2
#define SPAWN_PROT_TIME   1.5

// Weapon / Player offsets (verified for CS 1.6 Windows HL25 & Linux ReHLDS)
#define m_pPlayer             41
#define m_flNextPrimaryAttack 46
#define m_iClip               51
#define m_fInReload           54
#define m_flNextAttack        83
#define m_pActiveItem         373
#define XO_WEAPON             4
#define XO_PLAYER             5

// Task IDs (isolated range 8700..8900)
#define TASK_SM_THINK        8700
#define TASK_SM_VISION       8701
#define TASK_SM_RELOAD_BOTS  8702
#define TASK_SM_EQUIP_BASE   8710
#define TASK_SM_JOIN_BASE    8750
#define TASK_SM_RESPAWN_BASE 8790
#define TASK_SM_PROT_BASE    8830

// CVars
new g_pCvarGameMode;
new g_pCvarAbilitiesEnable;
new g_pCvarCustomModels;
new g_pCvarGravity;
new g_pCvarAirAccel;
new g_pCvarAirAccuracy;
new g_pCvarBotCount;
new g_pCvarBotFairness; // 0=Chill, 1=Balanced, 2=Tough(Fair), 3=Classic YaPB, 4=Global (bot_skill 1-100)
new g_pCvarFFA;

// Saved original server/YaPB cvars (restored cleanly on deactivation)
new bool:g_bSavedOrigCvars = false;
new Float:g_flOrigGravity = 800.0;
new Float:g_flOrigAirAccel = 10.0;
new g_iOrigFallDamage = 1;
new Float:g_flOrigKnockback = 170.0;
new Float:g_flOrigBuyTime = 0.25;
new g_iOrigFreeForAll = 1;
new g_iOrigFriendlyFire = 0;
new g_iOrigYbDifficulty = 3;
new g_iOrigYbWallbang = 2;
new g_iOrigYbBotBuy = 1;
new g_iOrigYbStab = 1;
new g_iOrigYbIgnoreObj = 0;
new g_iOrigYbTkPunish = 1;
new Float:g_flOrigYbThinkFps = 26.0;

// Separate FFA and TDM spawn pools
new Float:g_vSpawnsFFA[MAX_FFA_SPAWNS][3];
new Float:g_vAnglesFFA[MAX_FFA_SPAWNS][3];
new Float:g_flSpawnUsedFFA[MAX_FFA_SPAWNS];
new g_iSpawnCountFFA = 0;

new Float:g_vSpawnsCT[MAX_TDM_SPAWNS][3];
new Float:g_vAnglesCT[MAX_TDM_SPAWNS][3];
new Float:g_flSpawnUsedCT[MAX_TDM_SPAWNS];
new g_iSpawnCountCT = 0;

new Float:g_vSpawnsT[MAX_TDM_SPAWNS][3];
new Float:g_vAnglesT[MAX_TDM_SPAWNS][3];
new Float:g_flSpawnUsedT[MAX_TDM_SPAWNS];
new g_iSpawnCountT = 0;

// Map metadata (void hazards such as go_dizzy)
new bool:g_bMapHasVoid = false;

// DM State
new bool:g_bModeActive = false;
new bool:g_bReloadingBots = false;
new g_iScoreCT = 0;
new g_iScoreT = 0;
new g_iPlayerFrags[33];
new bool:g_bProtected[33];
new Float:g_flNextBotReconcile = 0.0;
new g_iManualBotOverride = -1;
new bool:g_bBotsKicked = false;

// Per-player mid-air Scout hook state (humans)
new bool:g_bScoutHookActive[33];
new g_iScoutSavedFlags[33];
new Float:g_vScoutSavedVel[33][3];

// Per-bot custom aim wobble & mid-air accuracy state
new bool:g_bBotHookActive[33];
new g_iBotSavedFlags[33];
new Float:g_vBotSavedVel[33][3];
new Float:g_vBotSavedPunch[33][3];
new Float:g_flBotNextShotTry[33];

// Per-bot reaction tracking vs targets (anti-0ms flick oneshot)
new Float:g_flBotSawTime[33][33];
new Float:g_flBotLastSeen[33][33];
new Float:g_flBotReqReact[33][33];

// Per-bot jump & air-strafe AI
new Float:g_flBotNextJump[33];
new bool:g_bBotWasAir[33];
new Float:g_flBotNextStrafe[33];
new g_iBotStrafeDir[33];
new Float:g_flBotNextPush[33];
new g_iBotPushMode[33];
new Float:g_vBotLastPos[33][3];
new Float:g_flBotLastMoveTime[33];
new Float:g_flLastScreamTime[33];

public plugin_precache()
{
	precache_model("models/player/asuka/asuka.mdl");
	precache_model("models/player/asuka_white/asuka_white.mdl");
	precache_sound("buttons/blip2.wav");
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarGravity     = register_cvar("sm_gravity", "230");
	g_pCvarAirAccel    = register_cvar("sm_airaccel", "477");
	g_pCvarAirAccuracy = register_cvar("sm_air_accuracy", "1");
	g_pCvarBotCount    = register_cvar("sm_bot_count", "6");
	g_pCvarBotFairness = register_cvar("sm_bot_fairness", "1");
	g_pCvarFFA         = register_cvar("sm_ffa", "1");

	register_clcmd("scoutsman_set_config", "Cmd_SetConfig");
	register_srvcmd("scoutsman_set_config", "Cmd_SrvSetConfig");

	// Block buying and dropping while active
	register_clcmd("buy", "Cmd_BlockInMode");
	register_clcmd("autobuy", "Cmd_BlockInMode");
	register_clcmd("rebuy", "Cmd_BlockInMode");
	register_clcmd("cl_autobuy", "Cmd_BlockInMode");
	register_clcmd("cl_rebuy", "Cmd_BlockInMode");
	register_clcmd("cl_setautobuy", "Cmd_BlockInMode");
	register_clcmd("cl_setrebuy", "Cmd_BlockInMode");
	register_clcmd("drop", "Cmd_BlockInMode");

	// Bot management hooks from Master Menu / console
	register_concmd("csdm_bot_add", "Cmd_BotAdd");
	register_concmd("csdm_bot_kick", "Cmd_BotKick");
	register_concmd("csdm_bot_kickall", "Cmd_BotKickAll");
	register_clcmd("say /botadd", "Cmd_BotAdd");
	register_clcmd("say /botkick", "Cmd_BotKick");
	register_clcmd("say /botkickall", "Cmd_BotKickAll");

	// Team join convenience
	register_clcmd("chooseteam", "Cmd_ModeTeamJoin");
	register_clcmd("jointeam", "Cmd_ModeTeamJoin");
	register_clcmd("joinclass", "Cmd_ModeJoinClass");
	register_clcmd("menuselect", "Cmd_ModeJoinClass");
	register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");

	// Gameplay hooks
	register_forward(FM_CmdStart, "Fwd_CmdStart_Pre", 0);
	register_forward(FM_PlayerPreThink, "Fwd_PlayerPreThink_Pre", 0);
	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
	RegisterHam(Ham_TraceAttack, "player", "OnPlayerTraceAttack_Pre", 0);
	RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_scout", "OnScoutPrimaryAttack_Pre", 0);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_scout", "OnScoutPrimaryAttack_Post", 1);
	RegisterHam(Ham_Touch, "weaponbox", "OnWeaponPickupTouch", 0);
	RegisterHam(Ham_Touch, "armoury_entity", "OnWeaponPickupTouch", 0);
	RegisterHam(Ham_Use, "ambient_generic", "OnAmbientGenericUse_Pre", 0);
}

public plugin_cfg()
{
	g_pCvarGameMode        = get_cvar_pointer("amx_gamemode");
	g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable");
	g_pCvarCustomModels    = get_cvar_pointer("csdm_custom_models");

	DetectVoidHazard();
	LoadAllSpawns();

	set_task(0.25, "Task_ScoutsmanThink", TASK_SM_THINK, _, _, "b");
	set_task(0.10, "Task_BotVision", TASK_SM_VISION, _, _, "b");
}

public plugin_end()
{
	if (g_bModeActive)
	{
		RestoreOriginalCvars();
	}
}

public client_putinserver(id)
{
	ResetPlayerState(id);

	if (!is_user_bot(id) && g_bModeActive)
	{
		remove_task(TASK_SM_JOIN_BASE + id);
		set_task(0.6, "Task_EnsureHumanReady", TASK_SM_JOIN_BASE + id);
	}
}

public client_disconnected(id)
{
	ResetPlayerState(id);
	for (new i = 1; i <= 32; i++)
	{
		g_flBotSawTime[i][id] = 0.0;
		g_flBotLastSeen[i][id] = -10.0;
		g_flBotReqReact[i][id] = 0.0;
	}
	remove_task(TASK_SM_EQUIP_BASE + id);
	remove_task(TASK_SM_JOIN_BASE + id);
	remove_task(TASK_SM_RESPAWN_BASE + id);
	remove_task(TASK_SM_PROT_BASE + id);
}

stock ResetPlayerState(id)
{
	g_iPlayerFrags[id] = 0;
	g_bProtected[id] = false;
	g_bScoutHookActive[id] = false;
	g_bBotHookActive[id] = false;
	g_flBotNextShotTry[id] = 0.0;
	g_bBotWasAir[id] = false;
	g_flBotNextJump[id] = get_gametime() + random_float(0.25, 0.90);
	g_flBotNextStrafe[id] = 0.0;
	g_iBotStrafeDir[id] = random(2) ? 1 : -1;
	g_flBotNextPush[id] = 0.0;
	g_iBotPushMode[id] = random(2);
	g_flBotLastMoveTime[id] = get_gametime();
	g_flLastScreamTime[id] = -10.0;

	for (new j = 1; j <= 32; j++)
	{
		g_flBotSawTime[id][j] = 0.0;
		g_flBotLastSeen[id][j] = -10.0;
		g_flBotReqReact[id][j] = 0.0;
	}
}

stock ResetAllBotCombatMemory()
{
	new Float:now = get_gametime();
	for (new i = 1; i <= 32; i++)
	{
		g_flBotNextJump[i] = now + random_float(0.2, 0.8);
		g_flBotNextStrafe[i] = 0.0;
		g_flBotNextShotTry[i] = 0.0;
		g_bBotHookActive[i] = false;
		for (new j = 1; j <= 32; j++)
		{
			g_flBotSawTime[i][j] = 0.0;
			g_flBotLastSeen[i][j] = -10.0;
			g_flBotReqReact[i][j] = 0.0;
		}
	}
}

stock bool:IsModeDesired()
{
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	return (g_pCvarGameMode && get_pcvar_num(g_pCvarGameMode) == MODE_SCOUTSMAN);
}

stock bool:IsFFA()
{
	return (get_pcvar_num(g_pCvarFFA) > 0);
}

stock bool:IsEndScreenActive()
{
	return (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0);
}

stock DetectVoidHazard()
{
	g_bMapHasVoid = false;
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "trigger_hurt")) > 0)
	{
		new Float:dmg;
		pev(ent, pev_dmg, dmg);
		if (dmg >= 100.0)
		{
			g_bMapHasVoid = true;
			break;
		}
	}
}

// =============================================================================
// CONFIG COMMAND: scoutsman_set_config <grav> <airaccel> <airacc> <bots> <fairness> <ffa>
// =============================================================================
public Cmd_SetConfig(id)
{
	ApplyConfigFromArgs();
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetConfig()
{
	ApplyConfigFromArgs();
	return PLUGIN_HANDLED;
}

stock ApplyConfigFromArgs()
{
	new a1[16], a2[16], a3[8], a4[8], a5[8], a6[8];
	read_argv(1, a1, charsmax(a1));
	read_argv(2, a2, charsmax(a2));
	read_argv(3, a3, charsmax(a3));
	read_argv(4, a4, charsmax(a4));
	read_argv(5, a5, charsmax(a5));
	read_argv(6, a6, charsmax(a6));

	if (a1[0]) set_pcvar_num(g_pCvarGravity, clamp(str_to_num(a1), 100, 800));
	if (a2[0]) set_pcvar_num(g_pCvarAirAccel, clamp(str_to_num(a2), 10, 2000));
	if (a3[0]) set_pcvar_num(g_pCvarAirAccuracy, str_to_num(a3) > 0 ? 1 : 0);
	if (a4[0])
	{
		new bc = clamp(str_to_num(a4), 0, 12);
		set_pcvar_num(g_pCvarBotCount, bc);
		g_iManualBotOverride = -1;
		g_bBotsKicked = (bc == 0);
	}
	if (a5[0]) set_pcvar_num(g_pCvarBotFairness, clamp(str_to_num(a5), 0, 4));

	new bool:oldFFA = IsFFA();
	if (a6[0]) set_pcvar_num(g_pCvarFFA, str_to_num(a6) > 0 ? 1 : 0);
	new bool:newFFA = IsFFA();

	if (g_bModeActive)
	{
		ApplyPhysicsAndBotCvars();

		if (oldFFA != newFFA)
		{
			HandleFFAModeSwitch(newFFA);
		}
		else if (!g_bReloadingBots)
		{
			ReconcileBots();
		}
		SendHUDPacket(1);
	}
}

// Cleanly tears down old YaPB AI states/grudges/targets and respawns into the new spawn pool
stock HandleFFAModeSwitch(bool:newFFA)
{
	g_iScoreCT = 0;
	g_iScoreT = 0;
	for (new i = 1; i <= 32; i++)
		g_iPlayerFrags[i] = 0;

	ResetAllBotCombatMemory();

	for (new i = 0; i < g_iSpawnCountFFA; i++) g_flSpawnUsedFFA[i] = 0.0;
	for (new i = 0; i < g_iSpawnCountCT; i++)  g_flSpawnUsedCT[i] = 0.0;
	for (new i = 0; i < g_iSpawnCountT; i++)   g_flSpawnUsedT[i] = 0.0;

	// Apply team mode synchronously so YaPB never sees mixed mp_freeforall / yb_csdm_mode
	if (cvar_exists("mp_freeforall"))
		set_cvar_num("mp_freeforall", newFFA ? 1 : 0);
	if (cvar_exists("mp_friendlyfire"))
		set_cvar_num("mp_friendlyfire", 0);
	if (cvar_exists("yb_csdm_mode"))
		set_cvar_num("yb_csdm_mode", newFFA ? 2 : 1);
	if (cvar_exists("yb_tkpunish"))
		set_cvar_num("yb_tkpunish", 0);
	server_cmd("yb_csdm_mode %d", newFFA ? 2 : 1);
	server_cmd("yb_tkpunish 0");
	server_exec();

	// Kick all bots briefly so every bot spawns fresh with zero stale m_enemy / revenge memory
	g_bReloadingBots = true;
	if (cvar_exists("yb_quota"))
		set_cvar_num("yb_quota", 0);
	server_cmd("yb_quota_mode normal");
	server_cmd("yb_quota 0");
	server_cmd("yb kickall");

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_hltv(i))
			continue;
		if (is_user_bot(i))
		{
			server_cmd("kick #%d", get_user_userid(i));
		}
		else
		{
			new CsTeams:t = cs_get_user_team(i);
			if (t == CS_TEAM_T || t == CS_TEAM_CT)
				DoInstantRespawn(i);
		}
	}
	server_exec();

	remove_task(TASK_SM_RELOAD_BOTS);
	set_task(0.35, "Task_ReloadBotsAfterSwitch", TASK_SM_RELOAD_BOTS);

	client_print(0, print_chat, "[Scoutsman] Режим переключён: %s (спавны и боты перезагружены)",
		newFFA ? "Каждый сам за себя (FFA)" : "Командный DM (TDM)");
}

public Task_ReloadBotsAfterSwitch()
{
	g_bReloadingBots = false;
	if (!g_bModeActive || IsEndScreenActive())
		return;
	ApplyPhysicsAndBotCvars();
	ReconcileBots();
	SendHUDPacket(1);
}

// =============================================================================
// SEPARATE FFA & TDM SPAWN LOADING + SANITIZATION
// =============================================================================
stock bool:SanitizeSpawnOrigin(const Float:inOrg[3], Float:outOrg[3])
{
	static const Float:zOffsets[3] = { 0.0, 8.0, 16.0 };
	new tr = 0;

	for (new k = 0; k < 3; k++)
	{
		new Float:testOrg[3];
		testOrg[0] = inOrg[0];
		testOrg[1] = inOrg[1];
		testOrg[2] = inOrg[2] + zOffsets[k];

		engfunc(EngFunc_TraceHull, testOrg, testOrg, IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
		if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
			continue;

		// Drop cleanly to floor
		new Float:endPt[3];
		endPt[0] = testOrg[0];
		endPt[1] = testOrg[1];
		endPt[2] = testOrg[2] - 110.0;
		engfunc(EngFunc_TraceHull, testOrg, endPt, IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac < 1.0 && frac > 0.0)
		{
			get_tr2(tr, TR_vecEndPos, outOrg);
			outOrg[2] += 2.0;
		}
		else
		{
			outOrg[0] = testOrg[0];
			outOrg[1] = testOrg[1];
			outOrg[2] = testOrg[2];
		}
		return true;
	}
	return false;
}

stock LoadFFASpawnsFromFile(const szPath[])
{
	if (!file_exists(szPath))
		return 0;

	new f = fopen(szPath, "rt");
	if (!f)
		return 0;

	new line[160], sX[20], sY[20], sZ[20], sP[20], sYaw[20];
	new Float:rawOrg[3], Float:cleanOrg[3], Float:ang[3];
	new loaded = 0;

	while (!feof(f) && g_iSpawnCountFFA < MAX_FFA_SPAWNS)
	{
		line[0] = 0;
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue;

		sX[0] = sY[0] = sZ[0] = sP[0] = sYaw[0] = 0;
		if (parse(line, sX, charsmax(sX), sY, charsmax(sY), sZ, charsmax(sZ), sP, charsmax(sP), sYaw, charsmax(sYaw)) < 3)
			continue;

		rawOrg[0] = str_to_float(sX);
		rawOrg[1] = str_to_float(sY);
		rawOrg[2] = str_to_float(sZ);
		ang[0] = sP[0] ? str_to_float(sP) : 0.0;
		ang[1] = sYaw[0] ? str_to_float(sYaw) : 0.0;
		ang[2] = 0.0;

		if (SanitizeSpawnOrigin(rawOrg, cleanOrg))
		{
			g_vSpawnsFFA[g_iSpawnCountFFA] = cleanOrg;
			g_vAnglesFFA[g_iSpawnCountFFA] = ang;
			g_flSpawnUsedFFA[g_iSpawnCountFFA] = 0.0;
			g_iSpawnCountFFA++;
			loaded++;
		}
	}
	fclose(f);
	return loaded;
}

stock LoadTDMSpawnsFromFile(const szPath[])
{
	if (!file_exists(szPath))
		return 0;

	new f = fopen(szPath, "rt");
	if (!f)
		return 0;

	new line[160], sTeam[8], sX[20], sY[20], sZ[20], sP[20], sYaw[20];
	new Float:rawOrg[3], Float:cleanOrg[3], Float:ang[3];
	new loaded = 0;

	while (!feof(f))
	{
		line[0] = 0;
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue;

		sTeam[0] = sX[0] = sY[0] = sZ[0] = sP[0] = sYaw[0] = 0;
		if (parse(line, sTeam, charsmax(sTeam), sX, charsmax(sX), sY, charsmax(sY), sZ, charsmax(sZ), sP, charsmax(sP), sYaw, charsmax(sYaw)) < 4)
			continue;

		rawOrg[0] = str_to_float(sX);
		rawOrg[1] = str_to_float(sY);
		rawOrg[2] = str_to_float(sZ);
		ang[0] = sP[0] ? str_to_float(sP) : 0.0;
		ang[1] = sYaw[0] ? str_to_float(sYaw) : 0.0;
		ang[2] = 0.0;

		if (!SanitizeSpawnOrigin(rawOrg, cleanOrg))
			continue;

		if (equali(sTeam, "CT") && g_iSpawnCountCT < MAX_TDM_SPAWNS)
		{
			g_vSpawnsCT[g_iSpawnCountCT] = cleanOrg;
			g_vAnglesCT[g_iSpawnCountCT] = ang;
			g_flSpawnUsedCT[g_iSpawnCountCT] = 0.0;
			g_iSpawnCountCT++;
			loaded++;
		}
		else if (equali(sTeam, "T") && g_iSpawnCountT < MAX_TDM_SPAWNS)
		{
			g_vSpawnsT[g_iSpawnCountT] = cleanOrg;
			g_vAnglesT[g_iSpawnCountT] = ang;
			g_flSpawnUsedT[g_iSpawnCountT] = 0.0;
			g_iSpawnCountT++;
			loaded++;
		}
	}
	fclose(f);
	return loaded;
}

stock LoadNativeSpawnsFallback(bool:loadTDM, bool:loadFFA)
{
	new ent = -1;
	new Float:rawOrg[3], Float:cleanOrg[3], Float:ang[3];

	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_start")) > 0)
	{
		pev(ent, pev_origin, rawOrg);
		pev(ent, pev_angles, ang);
		if (!SanitizeSpawnOrigin(rawOrg, cleanOrg))
			continue;
		if (loadTDM && g_iSpawnCountCT < MAX_TDM_SPAWNS)
		{
			g_vSpawnsCT[g_iSpawnCountCT] = cleanOrg;
			g_vAnglesCT[g_iSpawnCountCT] = ang;
			g_flSpawnUsedCT[g_iSpawnCountCT] = 0.0;
			g_iSpawnCountCT++;
		}
		if (loadFFA && g_iSpawnCountFFA < MAX_FFA_SPAWNS)
		{
			g_vSpawnsFFA[g_iSpawnCountFFA] = cleanOrg;
			g_vAnglesFFA[g_iSpawnCountFFA] = ang;
			g_flSpawnUsedFFA[g_iSpawnCountFFA] = 0.0;
			g_iSpawnCountFFA++;
		}
	}

	ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_deathmatch")) > 0)
	{
		pev(ent, pev_origin, rawOrg);
		pev(ent, pev_angles, ang);
		if (!SanitizeSpawnOrigin(rawOrg, cleanOrg))
			continue;
		if (loadTDM && g_iSpawnCountT < MAX_TDM_SPAWNS)
		{
			g_vSpawnsT[g_iSpawnCountT] = cleanOrg;
			g_vAnglesT[g_iSpawnCountT] = ang;
			g_flSpawnUsedT[g_iSpawnCountT] = 0.0;
			g_iSpawnCountT++;
		}
		if (loadFFA && g_iSpawnCountFFA < MAX_FFA_SPAWNS)
		{
			g_vSpawnsFFA[g_iSpawnCountFFA] = cleanOrg;
			g_vAnglesFFA[g_iSpawnCountFFA] = ang;
			g_flSpawnUsedFFA[g_iSpawnCountFFA] = 0.0;
			g_iSpawnCountFFA++;
		}
	}
}

stock LoadAllSpawns()
{
	g_iSpawnCountFFA = 0;
	g_iSpawnCountCT = 0;
	g_iSpawnCountT = 0;

	new szCfgDir[64], szMap[32], szFFAPath[160], szTDMPath[160];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	get_mapname(szMap, charsmax(szMap));

	formatex(szFFAPath, charsmax(szFFAPath), "%s/scoutsman/spawns/%s.ffa.cfg", szCfgDir, szMap);
	formatex(szTDMPath, charsmax(szTDMPath), "%s/scoutsman/spawns/%s.tdm.cfg", szCfgDir, szMap);

	new ffaFromFile = LoadFFASpawnsFromFile(szFFAPath);
	new tdmFromFile = LoadTDMSpawnsFromFile(szTDMPath);

	new bool:needTDM = (g_iSpawnCountCT == 0 || g_iSpawnCountT == 0);
	new bool:needFFA = (g_iSpawnCountFFA == 0);

	if (needTDM || needFFA)
	{
		LoadNativeSpawnsFallback(needTDM, needFFA);
	}

	server_print("[Scoutsman] Spawns on %s: FFA=%d (%s), TDM CT=%d T=%d (%s), hasVoid=%d",
		szMap,
		g_iSpawnCountFFA, ffaFromFile > 0 ? "file" : "fallback",
		g_iSpawnCountCT, g_iSpawnCountT, tdmFromFile > 0 ? "file" : "fallback",
		g_bMapHasVoid ? 1 : 0);
}

stock DisableHostageEntity(ent)
{
	if (!pev_valid(ent))
		return;
	// Never call EngFunc_RemoveEntity on hostage_entity:
	// ReGameDLL's CHostageManager keeps raw CHostage* pointers in m_hostage[].
	// Freeing pvPrivateData crashes mp.dll (CBotManager::OnEvent -> m_improv) on cs_* maps.
	set_pev(ent, pev_solid, SOLID_NOT);
	set_pev(ent, pev_movetype, MOVETYPE_NONE);
	set_pev(ent, pev_takedamage, DAMAGE_NO);
	set_pev(ent, pev_deadflag, DEAD_DEAD);
	set_pev(ent, pev_health, 0.0);
	set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
	set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_DORMANT);
	set_pev(ent, pev_nextthink, 0.0);
	engfunc(EngFunc_SetSize, ent, Float:{0.0, 0.0, 0.0}, Float:{0.0, 0.0, 0.0});
	engfunc(EngFunc_SetOrigin, ent, Float:{0.0, 0.0, -4096.0});
}

stock RemoveMapObjectives()
{
	new const szRemove[][] = {
		"hostage_entity", "func_hostage_rescue", "info_hostage_rescue",
		"func_bomb_target", "info_bomb_target"
	};
	for (new i = 0; i < sizeof(szRemove); i++)
	{
		new bool:bIsHostage = (equal(szRemove[i], "hostage_entity") != 0);
		new ent = -1;
		while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szRemove[i])) > 0)
		{
			if (bIsHostage)
				DisableHostageEntity(ent);
			else
				engfunc(EngFunc_RemoveEntity, ent);
		}
	}
}

stock bool:HasDirectLoS(const Float:a[3], const Float:b[3], ignoreEnt)
{
	new Float:eyeA[3], Float:eyeB[3], tr = 0;
	eyeA[0] = a[0]; eyeA[1] = a[1]; eyeA[2] = a[2] + 17.0;
	eyeB[0] = b[0]; eyeB[1] = b[1]; eyeB[2] = b[2] + 17.0;
	engfunc(EngFunc_TraceLine, eyeA, eyeB, IGNORE_MONSTERS, ignoreEnt, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	return (frac >= 0.99);
}

stock PickBestSpawn(id, Float:outOrg[3], Float:outAng[3])
{
	new bool:ffa = IsFFA();
	new CsTeams:myTeam = cs_get_user_team(id);
	new maxp = get_maxplayers();
	new Float:now = get_gametime();

	new total = 0;
	new poolType = 0; // 0=FFA, 1=CT, 2=T
	if (ffa && g_iSpawnCountFFA > 0)
	{
		poolType = 0;
		total = g_iSpawnCountFFA;
	}
	else if (myTeam == CS_TEAM_CT && g_iSpawnCountCT > 0)
	{
		poolType = 1;
		total = g_iSpawnCountCT;
	}
	else if (g_iSpawnCountT > 0)
	{
		poolType = 2;
		total = g_iSpawnCountT;
	}
	else if (g_iSpawnCountFFA > 0)
	{
		poolType = 0;
		total = g_iSpawnCountFFA;
		ffa = true;
	}

	if (total <= 0)
		return 0;

	new bestIdx = random(total);
	new Float:bestScore = -999999.0;

	for (new i = 0; i < total; i++)
	{
		new Float:cand[3], Float:lastUsed;
		if (poolType == 0)
		{
			cand = g_vSpawnsFFA[i];
			lastUsed = g_flSpawnUsedFFA[i];
		}
		else if (poolType == 1)
		{
			cand = g_vSpawnsCT[i];
			lastUsed = g_flSpawnUsedCT[i];
		}
		else
		{
			cand = g_vSpawnsT[i];
			lastUsed = g_flSpawnUsedT[i];
		}

		new Float:minEnemyDist = 99999.0;
		new Float:minAllyDist = 99999.0;
		new bool:enemyLoS = false;
		new bool:tooCloseAny = false;

		for (new p = 1; p <= maxp; p++)
		{
			if (p == id || !is_user_alive(p))
				continue;

			new Float:pPos[3];
			pev(p, pev_origin, pPos);
			new Float:d = vector_distance(cand, pPos);

			if (d < 64.0)
				tooCloseAny = true;

			new bool:isEnemy = ffa || (cs_get_user_team(p) != myTeam);
			if (isEnemy)
			{
				if (d < minEnemyDist)
					minEnemyDist = d;
				if (!enemyLoS && d < 1800.0 && HasDirectLoS(cand, pPos, id))
					enemyLoS = true;
			}
			else
			{
				if (d < minAllyDist)
					minAllyDist = d;
			}
		}

		new Float:score = 0.0;

		if (ffa)
		{
			// Active safe-engagement scoring across entire map:
			// avoid <400u spawnkills and avoid isolated far corners (>2000u)
			if (minEnemyDist >= 99990.0)
				score = 1000.0;
			else if (minEnemyDist < 360.0)
				score = -1800.0 + minEnemyDist;
			else if (minEnemyDist <= 1450.0)
				score = 1000.0 - floatabs(minEnemyDist - 850.0) * 0.45;
			else
				score = 720.0 - (minEnemyDist - 1450.0) * 0.25;

			if (enemyLoS)
				score -= 420.0;
			if (now - lastUsed < 4.5)
				score -= 320.0;
			score += random_float(0.0, 320.0);
		}
		else
		{
			// TDM: keep team spawns clean, separated from enemies and non-overlapping with teammates
			if (minEnemyDist >= 99990.0)
				score = 1000.0;
			else
				score = floatmin(minEnemyDist, 2200.0) * 0.55;

			if (minEnemyDist < 480.0)
				score -= 900.0;
			if (enemyLoS)
				score -= 380.0;
			if (minAllyDist < 128.0)
				score -= 220.0;
			if (now - lastUsed < 3.5)
				score -= 260.0;
			score += random_float(0.0, 220.0);
		}

		if (tooCloseAny)
			score -= 2500.0;

		if (score > bestScore)
		{
			bestScore = score;
			bestIdx = i;
		}
	}

	if (poolType == 0)
	{
		outOrg = g_vSpawnsFFA[bestIdx];
		outAng = g_vAnglesFFA[bestIdx];
		g_flSpawnUsedFFA[bestIdx] = now;
	}
	else if (poolType == 1)
	{
		outOrg = g_vSpawnsCT[bestIdx];
		outAng = g_vAnglesCT[bestIdx];
		g_flSpawnUsedCT[bestIdx] = now;
	}
	else
	{
		outOrg = g_vSpawnsT[bestIdx];
		outAng = g_vAnglesT[bestIdx];
		g_flSpawnUsedT[bestIdx] = now;
	}
	return 1;
}

// =============================================================================
// CVAR SAVE / APPLY / RESTORE
// =============================================================================
stock SaveOriginalCvars()
{
	if (g_bSavedOrigCvars)
		return;
	g_bSavedOrigCvars = true;

	g_flOrigGravity = get_cvar_float("sv_gravity");
	if (g_flOrigGravity < 100.0) g_flOrigGravity = 800.0;
	g_flOrigAirAccel = get_cvar_float("sv_airaccelerate");
	if (g_flOrigAirAccel < 1.0) g_flOrigAirAccel = 10.0;
	g_iOrigFallDamage = cvar_exists("mp_falldamage") ? get_cvar_num("mp_falldamage") : 1;
	g_flOrigKnockback = cvar_exists("mp_knockback") ? get_cvar_float("mp_knockback") : 170.0;
	g_flOrigBuyTime = cvar_exists("mp_buytime") ? get_cvar_float("mp_buytime") : 0.25;
	g_iOrigFreeForAll = cvar_exists("mp_freeforall") ? get_cvar_num("mp_freeforall") : 1;
	g_iOrigFriendlyFire = cvar_exists("mp_friendlyfire") ? get_cvar_num("mp_friendlyfire") : 0;

	g_iOrigYbDifficulty = cvar_exists("yb_difficulty") ? get_cvar_num("yb_difficulty") : 3;
	g_iOrigYbWallbang   = cvar_exists("yb_shoots_thru_walls") ? get_cvar_num("yb_shoots_thru_walls") : 2;
	g_iOrigYbBotBuy     = cvar_exists("yb_botbuy") ? get_cvar_num("yb_botbuy") : 1;
	g_iOrigYbStab       = cvar_exists("yb_stab_close_enemies") ? get_cvar_num("yb_stab_close_enemies") : 1;
	g_iOrigYbIgnoreObj  = cvar_exists("yb_ignore_objectives") ? get_cvar_num("yb_ignore_objectives") : 0;
	g_iOrigYbTkPunish   = cvar_exists("yb_tkpunish") ? get_cvar_num("yb_tkpunish") : 1;
	g_flOrigYbThinkFps  = cvar_exists("yb_think_fps") ? get_cvar_float("yb_think_fps") : 26.0;
	if (g_flOrigYbThinkFps < 24.0) g_flOrigYbThinkFps = 26.0;
}

stock ApplyPhysicsAndBotCvars()
{
	new grav = clamp(get_pcvar_num(g_pCvarGravity), 100, 800);
	new airaccel = clamp(get_pcvar_num(g_pCvarAirAccel), 10, 2000);
	new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
	new bool:ffa = IsFFA();

	set_cvar_num("sv_gravity", grav);
	set_cvar_num("sv_airaccelerate", airaccel);
	if (cvar_exists("mp_freeforall"))
		set_cvar_num("mp_freeforall", ffa ? 1 : 0);
	if (cvar_exists("mp_friendlyfire"))
		set_cvar_num("mp_friendlyfire", 0);
	if (cvar_exists("mp_round_infinite"))
		set_cvar_num("mp_round_infinite", 1);
	if (cvar_exists("mp_freezetime"))
		set_cvar_num("mp_freezetime", 0);
	if (cvar_exists("mp_falldamage"))
		set_cvar_num("mp_falldamage", 0);
	if (cvar_exists("mp_knockback"))
		set_cvar_float("mp_knockback", 100.0);
	if (cvar_exists("mp_buytime"))
		set_cvar_float("mp_buytime", 0.0);

	if (g_pCvarAbilitiesEnable)
		set_pcvar_num(g_pCvarAbilitiesEnable, 0);

	// Apply critical YaPB cvars synchronously too
	if (cvar_exists("yb_csdm_mode"))
		set_cvar_num("yb_csdm_mode", ffa ? 2 : 1);
	if (cvar_exists("yb_tkpunish"))
		set_cvar_num("yb_tkpunish", 0);
	if (cvar_exists("yb_think_fps"))
		set_cvar_float("yb_think_fps", 60.0);

	server_cmd("yb_csdm_mode %d", ffa ? 2 : 1);
	server_cmd("yb_tkpunish 0");
	server_cmd("yb_think_fps 60.0");
	server_cmd("yb_botbuy 0");
	server_cmd("yb_stab_close_enemies 0");
	server_cmd("yb_ignore_objectives 1");
	server_cmd("yb_preferred_personality ^"rusher^"");
	server_cmd("yb_camping_allowed 0");
	server_cmd("yb_walking_allowed 0");
	server_cmd("yb_join_team any");

	// Custom AI decouples active YaPB movement (yb_difficulty 2 or 3) from aim/reaction handicap!
	if (fairness == 0 || fairness == 1)
	{
		server_cmd("yb_difficulty 2");
		server_cmd("yb_shoots_thru_walls 0");
	}
	else if (fairness == 2)
	{
		server_cmd("yb_difficulty 3");
		server_cmd("yb_shoots_thru_walls 0");
	}
	else if (fairness == 4)
	{
		new gSkill = GetGlobalBotSkill();
		new ybDiff = (gSkill >= 90) ? 4 : ((gSkill >= 70) ? 3 : 2);
		server_cmd("yb_difficulty %d", ybDiff);
		server_cmd("yb_shoots_thru_walls 0");
	}
	else
	{
		server_cmd("yb_difficulty %d", g_iOrigYbDifficulty);
		server_cmd("yb_shoots_thru_walls %d", g_iOrigYbWallbang);
	}
}

stock RestoreOriginalCvars()
{
	if (!g_bSavedOrigCvars)
		return;
	g_bSavedOrigCvars = false;

	set_cvar_float("sv_gravity", g_flOrigGravity);
	set_cvar_float("sv_airaccelerate", g_flOrigAirAccel);
	if (cvar_exists("mp_falldamage"))
		set_cvar_num("mp_falldamage", g_iOrigFallDamage);
	if (cvar_exists("mp_knockback"))
		set_cvar_float("mp_knockback", g_flOrigKnockback);
	if (cvar_exists("mp_buytime"))
		set_cvar_float("mp_buytime", g_flOrigBuyTime);
	if (cvar_exists("mp_freeforall"))
		set_cvar_num("mp_freeforall", g_iOrigFreeForAll);
	if (cvar_exists("mp_friendlyfire"))
		set_cvar_num("mp_friendlyfire", g_iOrigFriendlyFire);

	server_cmd("yb_difficulty %d", g_iOrigYbDifficulty);
	server_cmd("yb_shoots_thru_walls %d", g_iOrigYbWallbang);
	server_cmd("yb_botbuy %d", g_iOrigYbBotBuy);
	server_cmd("yb_stab_close_enemies %d", g_iOrigYbStab);
	server_cmd("yb_ignore_objectives %d", g_iOrigYbIgnoreObj);
	server_cmd("yb_tkpunish %d", g_iOrigYbTkPunish);
	server_cmd("yb_think_fps %.1f", g_flOrigYbThinkFps);
}

// =============================================================================
// ACTIVATE / DEACTIVATE
// =============================================================================
stock ActivateScoutsmanMode()
{
	SaveOriginalCvars();
	g_bModeActive = true;
	g_bReloadingBots = false;
	g_iScoreCT = 0;
	g_iScoreT = 0;
	ResetAllBotCombatMemory();

	for (new i = 1; i <= 32; i++)
	{
		g_iPlayerFrags[i] = 0;
		g_bProtected[i] = false;
	}

	if (cvar_exists("amx_bots_paused") && get_cvar_num("amx_bots_paused") > 0)
	{
		g_bBotsKicked = true;
		g_iManualBotOverride = 0;
	}
	else
	{
		g_bBotsKicked = false;
		g_iManualBotOverride = -1;
	}

	RemoveMapObjectives();
	ApplyPhysicsAndBotCvars();
	ReconcileBots();

	// Clean stray dropped weaponbox entities
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "weaponbox")) > 0)
	{
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
	}

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_hltv(i))
			continue;

		new CsTeams:t = cs_get_user_team(i);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
		{
			if (!is_user_bot(i))
			{
				remove_task(TASK_SM_JOIN_BASE + i);
				set_task(0.3, "Task_EnsureHumanReady", TASK_SM_JOIN_BASE + i);
			}
			continue;
		}
		DoInstantRespawn(i);
	}

	SendHUDPacket(1);
}

stock DeactivateScoutsmanMode()
{
	g_bModeActive = false;
	g_bReloadingBots = false;
	remove_task(TASK_SM_RELOAD_BOTS);

	for (new i = 1; i <= 32; i++)
	{
		g_bScoutHookActive[i] = false;
		g_bBotHookActive[i] = false;
		ClearSpawnProtection(i);
		remove_task(TASK_SM_RESPAWN_BASE + i);
		remove_task(TASK_SM_EQUIP_BASE + i);
		remove_task(TASK_SM_JOIN_BASE + i);
	}

	RestoreOriginalCvars();
	SendHUDPacket(0);
}

// =============================================================================
// ENDLESS DM RESPAWN & SPAWN PROTECTION
// =============================================================================
stock DoInstantRespawn(id)
{
	if (!is_user_connected(id) || is_user_hltv(id))
		return;

	new CsTeams:t = cs_get_user_team(id);
	if (t != CS_TEAM_T && t != CS_TEAM_CT)
		return;

	remove_task(TASK_SM_RESPAWN_BASE + id);
	set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
	set_pdata_int(id, 121, 0, 5);
	set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
	ExecuteHamB(Ham_CS_RoundRespawn, id);
}

public Task_RespawnPlayer(taskid)
{
	new id = taskid - TASK_SM_RESPAWN_BASE;
	if (!g_bModeActive || IsEndScreenActive() || !is_user_connected(id) || is_user_hltv(id))
		return;
	if (is_user_alive(id))
		return;
	DoInstantRespawn(id);
}

stock GiveSpawnProtection(id)
{
	if (!is_user_alive(id))
		return;
	g_bProtected[id] = true;
	set_pev(id, pev_takedamage, DAMAGE_NO);
	if (IsFFA())
		set_rendering(id, kRenderFxGlowShell, 90, 205, 255, kRenderNormal, 14);
	else if (cs_get_user_team(id) == CS_TEAM_CT)
		set_rendering(id, kRenderFxGlowShell, 90, 170, 255, kRenderNormal, 14);
	else
		set_rendering(id, kRenderFxGlowShell, 255, 110, 90, kRenderNormal, 14);

	remove_task(TASK_SM_PROT_BASE + id);
	set_task(SPAWN_PROT_TIME, "Task_EndProtection", TASK_SM_PROT_BASE + id);
}

public Task_EndProtection(taskid)
{
	ClearSpawnProtection(taskid - TASK_SM_PROT_BASE);
}

stock ClearSpawnProtection(id)
{
	if (id < 1 || id > 32)
		return;
	remove_task(TASK_SM_PROT_BASE + id);
	if (g_bProtected[id])
	{
		g_bProtected[id] = false;
		if (is_user_alive(id))
		{
			set_pev(id, pev_takedamage, DAMAGE_AIM);
			set_rendering(id);
		}
	}
}

// =============================================================================
// CUSTOM BOT VISION TRACKER (0.10s) — anti-0ms instant flick shots vs humans
// =============================================================================
stock bool:BotCanSeeTarget(bot, target, bool:checkCone)
{
	new Float:bOrg[3], Float:tOrg[3], Float:bOff[3], Float:tOff[3];
	pev(bot, pev_origin, bOrg);
	pev(bot, pev_view_ofs, bOff);
	pev(target, pev_origin, tOrg);
	pev(target, pev_view_ofs, tOff);

	bOrg[0] += bOff[0]; bOrg[1] += bOff[1]; bOrg[2] += bOff[2];
	tOrg[0] += tOff[0]; tOrg[1] += tOff[1]; tOrg[2] += tOff[2];

	new Float:dx = tOrg[0] - bOrg[0];
	new Float:dy = tOrg[1] - bOrg[1];
	new Float:dz = tOrg[2] - bOrg[2];
	new Float:dist = floatsqroot(dx*dx + dy*dy + dz*dz);
	if (dist < 1.0 || dist > 4096.0)
		return false;

	if (checkCone)
	{
		new Float:ang[3], Float:fwd[3];
		pev(bot, pev_v_angle, ang);
		angle_vector(ang, ANGLEVECTOR_FORWARD, fwd);
		new Float:dot = (dx*fwd[0] + dy*fwd[1] + dz*fwd[2]) / dist;
		if (dot < -0.10) // roughly ~190 deg horizontal cone
			return false;
	}

	new tr = 0;
	engfunc(EngFunc_TraceLine, bOrg, tOrg, IGNORE_MONSTERS, bot, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	return (frac >= 0.985);
}

stock GetGlobalBotSkill()
{
	return cvar_exists("bot_skill") ? clamp(get_cvar_num("bot_skill"), 1, 100) : 50;
}

stock GetReactionRange(fairness, &Float:minR, &Float:maxR)
{
	switch (fairness)
	{
		case 0: { minR = 0.78; maxR = 1.12; } // Chill
		case 1: { minR = 0.46; maxR = 0.72; } // Balanced
		case 2: { minR = 0.26; maxR = 0.44; } // Tough (Fair)
		case 4:
		{
			new Float:t = float(GetGlobalBotSkill() - 1) / 99.0;
			minR = 0.92 + (0.14 - 0.92) * t;
			maxR = 1.28 + (0.28 - 1.28) * t;
		}
		default: { minR = 0.0; maxR = 0.0; }
	}
}

public Task_BotVision()
{
	if (!g_bModeActive || IsEndScreenActive())
		return;

	new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
	if (fairness == 3)
		return;

	new Float:minR, Float:maxR;
	GetReactionRange(fairness, minR, maxR);
	new Float:now = get_gametime();
	new maxp = get_maxplayers();
	new bool:ffa = IsFFA();

	for (new b = 1; b <= maxp; b++)
	{
		if (!is_user_alive(b) || !is_user_bot(b))
			continue;

		new CsTeams:bTeam = cs_get_user_team(b);
		for (new e = 1; e <= maxp; e++)
		{
			if (!is_user_alive(e) || e == b)
				continue;
			if (!ffa && cs_get_user_team(e) == bTeam)
				continue;

			if (BotCanSeeTarget(b, e, true))
			{
				if (now - g_flBotLastSeen[b][e] > 0.45)
				{
					g_flBotSawTime[b][e] = now;
					if (!is_user_bot(e))
					{
						new Float:airBonus = (pev(e, pev_flags) & FL_ONGROUND) ? 0.0 : 0.14;
						g_flBotReqReact[b][e] = random_float(minR, maxR) + airBonus;
					}
					else
					{
						g_flBotReqReact[b][e] = random_float(minR * 0.45, maxR * 0.55);
					}
				}
				g_flBotLastSeen[b][e] = now;
			}
		}
	}
}

// =============================================================================
// CUSTOM BOT JUMP, ANTI-CROUCH & SMOOTH USERCMD MOVEMENT ENGINE
// Drives bots cleanly through GoldSrc usercmd_s (PM_Move) with zero vel snaps!
// =============================================================================
stock bool:CanBotStand(id, const Float:org[3], flags, &Float:outHeadroom)
{
	new Float:standOrg[3];
	standOrg[0] = org[0];
	standOrg[1] = org[1];
	// When crouched (FL_DUCKING), origin is 18u above feet; standing hull origin is 36u above feet (+18u)
	standOrg[2] = org[2] + ((flags & FL_DUCKING) ? 18.0 : 0.0);

	new tr = 0;
	engfunc(EngFunc_TraceHull, standOrg, standOrg, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
	{
		if (flags & FL_DUCKING)
		{
			// Retry slightly higher to avoid false floor-lip hits on stairs/slopes
			standOrg[2] = org[2] + 20.0;
			engfunc(EngFunc_TraceHull, standOrg, standOrg, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
			if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
			{
				outHeadroom = 0.0;
				return false;
			}
		}
		else
		{
			outHeadroom = 0.0;
			return false;
		}
	}

	new Float:endPt[3];
	endPt[0] = standOrg[0];
	endPt[1] = standOrg[1];
	endPt[2] = standOrg[2] + 160.0;
	engfunc(EngFunc_TraceHull, standOrg, endPt, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	outHeadroom = frac * 160.0;
	return true;
}

stock bool:IsSideBlocked(id, const Float:org[3], flags, const Float:dirX, const Float:dirY, Float:dist)
{
	new Float:start[3], Float:endPt[3], tr = 0;
	start[0] = org[0];
	start[1] = org[1];
	start[2] = org[2] + ((flags & FL_DUCKING) ? 18.0 : 0.0);
	endPt[0] = start[0] + dirX * dist;
	endPt[1] = start[1] + dirY * dist;
	endPt[2] = start[2];
	engfunc(EngFunc_TraceHull, start, endPt, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	return (frac < 0.85);
}

stock bool:IsForwardDropSafe(id, const Float:org[3], flags, const Float:dirX, const Float:dirY)
{
	if (!g_bMapHasVoid)
		return true;

	new Float:start[3], Float:probe[3], Float:down[3], tr = 0;
	start[0] = org[0];
	start[1] = org[1];
	start[2] = org[2] + ((flags & FL_DUCKING) ? 18.0 : 0.0);

	probe[0] = start[0] + dirX * 120.0;
	probe[1] = start[1] + dirY * 120.0;
	probe[2] = start[2] + 12.0;

	engfunc(EngFunc_TraceHull, start, probe, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	if (frac < 0.90)
		return true; // wall ahead blocks falling off

	down[0] = probe[0];
	down[1] = probe[1];
	down[2] = probe[2] - 520.0;
	engfunc(EngFunc_TraceLine, probe, down, IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_flFraction, frac);
	return (frac < 0.92);
}

// YaPB's HandleWeapons() refuses to fire sniper rifles whenever |vel.x|, |vel.y|, or |vel.z| > 5.0 u/s.
// Since Flying Scoutsman keeps bots actively strafing and airborne in low gravity, we pull IN_ATTACK
// natively when YaPB aims cleanly at a visible enemy and the Scout is ready to fire.
stock TryBotScoutFire(id, Float:now, &buttons)
{
	if (now < g_flBotNextShotTry[id])
		return;
	if (get_pdata_float(id, m_flNextAttack, XO_PLAYER) > 0.0)
		return;

	new weapon = get_pdata_cbase(id, m_pActiveItem, XO_PLAYER);
	if (!pev_valid(weapon) || cs_get_weapon_id(weapon) != CSW_SCOUT)
		return;
	if (get_pdata_int(weapon, m_fInReload, XO_WEAPON))
		return;

	new clip = get_pdata_int(weapon, m_iClip, XO_WEAPON);
	if (clip <= 0)
	{
		if (cs_get_user_bpammo(id, CSW_SCOUT) > 0)
		{
			buttons |= IN_RELOAD;
			g_flBotNextShotTry[id] = now + 0.50;
		}
		return;
	}

	if (get_pdata_float(weapon, m_flNextPrimaryAttack, XO_WEAPON) > 0.0)
		return;

	new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
	new Float:coneMin = 0.990;
	switch (fairness)
	{
		case 0: coneMin = 0.985; // ~9.9 deg
		case 1: coneMin = 0.990; // ~8.1 deg
		case 2: coneMin = 0.993; // ~6.8 deg
		case 4:
		{
			new Float:t = float(GetGlobalBotSkill() - 1) / 99.0;
			coneMin = 0.983 + (0.994 - 0.983) * t;
		}
		default: coneMin = 0.994; // ~6.3 deg
	}

	new Float:bEye[3], Float:bOff[3], Float:vAng[3], Float:fwd[3];
	pev(id, pev_origin, bEye);
	pev(id, pev_view_ofs, bOff);
	bEye[0] += bOff[0]; bEye[1] += bOff[1]; bEye[2] += bOff[2];
	pev(id, pev_v_angle, vAng);
	angle_vector(vAng, ANGLEVECTOR_FORWARD, fwd);

	new CsTeams:bTeam = cs_get_user_team(id);
	new bool:ffa = IsFFA();
	new maxp = get_maxplayers();

	new bestTarget = 0;
	new Float:bestDot = coneMin;

	for (new e = 1; e <= maxp; e++)
	{
		if (e == id || !is_user_alive(e) || g_bProtected[e])
			continue;
		if (!ffa && cs_get_user_team(e) == bTeam)
			continue;

		new Float:eOrg[3], Float:eOff[3];
		pev(e, pev_origin, eOrg);
		pev(e, pev_view_ofs, eOff);

		new Float:eyePt[3], Float:chestPt[3];
		eyePt[0] = eOrg[0] + eOff[0];
		eyePt[1] = eOrg[1] + eOff[1];
		eyePt[2] = eOrg[2] + eOff[2];

		chestPt[0] = eOrg[0];
		chestPt[1] = eOrg[1];
		chestPt[2] = eOrg[2] + ((pev(e, pev_flags) & FL_DUCKING) ? 6.0 : 10.0);

		new Float:dx1 = eyePt[0] - bEye[0];
		new Float:dy1 = eyePt[1] - bEye[1];
		new Float:dz1 = eyePt[2] - bEye[2];
		new Float:d1 = floatsqroot(dx1*dx1 + dy1*dy1 + dz1*dz1);

		new Float:dx2 = chestPt[0] - bEye[0];
		new Float:dy2 = chestPt[1] - bEye[1];
		new Float:dz2 = chestPt[2] - bEye[2];
		new Float:d2 = floatsqroot(dx2*dx2 + dy2*dy2 + dz2*dz2);

		if (d1 < 1.0 || d2 < 1.0 || d2 > 4096.0)
			continue;

		new Float:dot1 = (dx1*fwd[0] + dy1*fwd[1] + dz1*fwd[2]) / d1;
		new Float:dot2 = (dx2*fwd[0] + dy2*fwd[1] + dz2*fwd[2]) / d2;
		new Float:dot = (dot1 > dot2) ? dot1 : dot2;

		// Close-range torso tolerance so bots still fire reliably up close
		new bool:closeHit = false;
		if (d2 < 320.0 && dot > 0.94)
		{
			new Float:perpSq = (d2 * d2) * floatmax(0.0, 1.0 - dot * dot);
			if (perpSq <= 32.0 * 32.0)
				closeHit = true;
		}

		if (dot >= bestDot || (closeHit && bestTarget == 0))
		{
			new Float:candPt[3];
			if (dot1 >= dot2)
				candPt = eyePt;
			else
				candPt = chestPt;

			new tr = 0;
			engfunc(EngFunc_TraceLine, bEye, candPt, IGNORE_MONSTERS, id, tr);
			new Float:frac;
			get_tr2(tr, TR_flFraction, frac);
			if (frac >= 0.985)
			{
				bestTarget = e;
				if (dot > bestDot)
					bestDot = dot;
			}
		}
	}

	if (!bestTarget)
	{
		g_flBotNextShotTry[id] = now + 0.04;
		return;
	}

	// Never shoot through a teammate in TDM
	if (!ffa)
	{
		new aimEnt, aimBody;
		get_user_aiming(id, aimEnt, aimBody, 4096);
		if (aimEnt >= 1 && aimEnt <= 32 && is_user_alive(aimEnt) && cs_get_user_team(aimEnt) == bTeam)
		{
			g_flBotNextShotTry[id] = now + 0.08;
			return;
		}
	}

	// Respect custom reaction delay before pulling the trigger
	if (fairness != 3)
	{
		if (now - g_flBotLastSeen[id][bestTarget] > 0.45)
		{
			new Float:minR, Float:maxR;
			GetReactionRange(fairness, minR, maxR);
			g_flBotSawTime[id][bestTarget] = now;
			if (!is_user_bot(bestTarget))
			{
				new Float:airBonus = (pev(bestTarget, pev_flags) & FL_ONGROUND) ? 0.0 : 0.14;
				g_flBotReqReact[id][bestTarget] = random_float(minR, maxR) + airBonus;
			}
			else
			{
				g_flBotReqReact[id][bestTarget] = random_float(minR * 0.45, maxR * 0.55);
			}
			g_flBotLastSeen[id][bestTarget] = now;
		}

		if (now - g_flBotSawTime[id][bestTarget] < g_flBotReqReact[id][bestTarget])
		{
			g_flBotNextShotTry[id] = now + 0.05;
			return;
		}
	}

	// Pull trigger cleanly (native CScout::PrimaryAttack runs in ItemPostFrame)
	buttons |= IN_ATTACK;
	buttons &= ~IN_ATTACK2;
	set_pev(id, pev_oldbuttons, pev(id, pev_oldbuttons) & ~IN_ATTACK);
	g_flBotNextShotTry[id] = now + 0.12;
}

public Fwd_CmdStart_Pre(id, uc_handle, seed)
{
	if (!g_bModeActive || IsEndScreenActive() || !is_user_alive(id) || !is_user_bot(id))
		return FMRES_IGNORED;

	new Float:now = get_gametime();
	new flags = pev(id, pev_flags);
	new bool:onGround = bool:(flags & FL_ONGROUND);
	new Float:org[3], Float:ang[3], Float:fwd[3], Float:right[3];
	pev(id, pev_origin, org);
	pev(id, pev_v_angle, ang);
	ang[0] = 0.0;
	angle_vector(ang, ANGLEVECTOR_FORWARD, fwd);
	angle_vector(ang, ANGLEVECTOR_RIGHT, right);

	new buttons = get_uc(uc_handle, UC_Buttons);
	new Float:fwdMove, Float:sideMove;
	get_uc(uc_handle, UC_ForwardMove, fwdMove);
	get_uc(uc_handle, UC_SideMove, sideMove);

	new Float:headroom = 0.0;
	new bool:canStand = CanBotStand(id, org, flags, headroom);

	// 1. Force bots to STAND upright everywhere except actual low vents/ducts!
	if (canStand)
	{
		buttons &= ~IN_DUCK;
		if (flags & FL_DUCKING)
		{
			set_pev(id, pev_bInDuck, 0);
			set_pev(id, pev_oldbuttons, pev(id, pev_oldbuttons) & ~IN_DUCK);
		}
	}

	// Periodically switch strafe / weave direction smoothly
	if (now >= g_flBotNextStrafe[id])
	{
		g_flBotNextStrafe[id] = now + random_float(0.55, 1.25);
		g_iBotStrafeDir[id] = -g_iBotStrafeDir[id];
	}
	if (now >= g_flBotNextPush[id])
	{
		g_flBotNextPush[id] = now + random_float(1.10, 2.40);
		g_iBotPushMode[id] = random(3); // 0=strafe only, 1=strafe+fwd, 2=strafe+back
	}

	// 2. Smooth usercmd movement (no velocity snaps!): prevent YaPB sniper freeze!
	new Float:moveMag = floatsqroot(fwdMove * fwdMove + sideMove * sideMove);
	new Float:sDir = float(g_iBotStrafeDir[id]);

	if (onGround)
	{
		if (moveMag < 160.0)
		{
			// YaPB slowed/stopped to scope or crouch-aim -> keep flowing upright ADAD combat movement!
			if (IsSideBlocked(id, org, flags, right[0] * sDir, right[1] * sDir, 52.0) ||
				!IsForwardDropSafe(id, org, flags, right[0] * sDir, right[1] * sDir))
			{
				g_iBotStrafeDir[id] = -g_iBotStrafeDir[id];
				sDir = float(g_iBotStrafeDir[id]);
			}

			sideMove = sDir * 250.0;
			if (g_iBotPushMode[id] == 1 && !IsSideBlocked(id, org, flags, fwd[0], fwd[1], 56.0) &&
				IsForwardDropSafe(id, org, flags, fwd[0], fwd[1]))
			{
				fwdMove = 165.0;
			}
			else if (g_iBotPushMode[id] == 2 && !IsSideBlocked(id, org, flags, -fwd[0], -fwd[1], 56.0) &&
				IsForwardDropSafe(id, org, flags, -fwd[0], -fwd[1]))
			{
				fwdMove = -135.0;
			}
		}
	}
	else
	{
		// Mid-air: smooth GoldSrc air-strafe via UC_SideMove (sv_airaccelerate 477 glides seamlessly!)
		if (IsSideBlocked(id, org, flags, right[0] * sDir, right[1] * sDir, 60.0) ||
			!IsForwardDropSafe(id, org, flags, right[0] * sDir, right[1] * sDir))
		{
			if (!g_bMapHasVoid)
			{
				g_iBotStrafeDir[id] = -g_iBotStrafeDir[id];
				sDir = float(g_iBotStrafeDir[id]);
				sideMove = sDir * 240.0;
			}
			else
			{
				sideMove = 0.0;
			}
		}
		else if (floatabs(sideMove) < 120.0)
		{
			sideMove = sDir * 240.0;
		}
	}

	// 3. Schedule crisp bunnyhop jumps on landing
	if (g_bBotWasAir[id] && onGround)
	{
		new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
		if (canStand && headroom >= 115.0)
		{
			if (fairness == 0)
				g_flBotNextJump[id] = now + random_float(0.32, 0.90);
			else if (fairness == 1)
				g_flBotNextJump[id] = now + random_float(0.14, 0.55);
			else if (fairness == 4)
			{
				new Float:t = float(GetGlobalBotSkill() - 1) / 99.0;
				g_flBotNextJump[id] = now + random_float(0.32 + (0.08 - 0.32) * t, 0.90 + (0.42 - 0.90) * t);
			}
			else
				g_flBotNextJump[id] = now + random_float(0.08, 0.42);
		}
		else if (canStand && headroom >= 68.0)
		{
			g_flBotNextJump[id] = now + random_float(0.80, 1.85);
		}
		else
		{
			g_flBotNextJump[id] = now + 1.5;
		}
	}
	g_bBotWasAir[id] = !onGround;

	// 4. Trigger clean native PM_Jump when timer fires and headroom permits
	if (onGround && canStand && headroom >= 68.0 && now >= g_flBotNextJump[id])
	{
		new Float:vel[3];
		pev(id, pev_velocity, vel);
		new Float:spdXY = floatsqroot(vel[0]*vel[0] + vel[1]*vel[1]);
		new Float:dirX = (spdXY > 30.0) ? (vel[0] / spdXY) : fwd[0];
		new Float:dirY = (spdXY > 30.0) ? (vel[1] / spdXY) : fwd[1];

		if (IsForwardDropSafe(id, org, flags, dirX, dirY))
		{
			buttons |= IN_JUMP;
			buttons &= ~IN_DUCK;
			set_pev(id, pev_oldbuttons, pev(id, pev_oldbuttons) & ~IN_JUMP);
			g_flBotNextJump[id] = now + 0.45;
		}
		else
		{
			g_flBotNextJump[id] = now + 0.50;
		}
	}

	// 5. Trigger native Scout shot while strafing/airborne (bypasses YaPB's |vel| <= 5 sniper lock)
	TryBotScoutFire(id, now, buttons);

	set_uc(uc_handle, UC_Buttons, buttons);
	set_uc(uc_handle, UC_ForwardMove, fwdMove);
	set_uc(uc_handle, UC_SideMove, sideMove);
	return FMRES_HANDLED;
}

public Fwd_PlayerPreThink_Pre(id)
{
	if (!g_bModeActive || IsEndScreenActive() || !is_user_alive(id) || !is_user_bot(id))
		return FMRES_IGNORED;

	// Mirror anti-duck cleanly before PM_Move in case another hook wrote pev_button
	new flags = pev(id, pev_flags);
	if ((flags & FL_DUCKING) || (pev(id, pev_button) & IN_DUCK))
	{
		new Float:org[3], Float:headroom = 0.0;
		pev(id, pev_origin, org);
		if (CanBotStand(id, org, flags, headroom))
		{
			set_pev(id, pev_button, pev(id, pev_button) & ~IN_DUCK);
			set_pev(id, pev_oldbuttons, pev(id, pev_oldbuttons) & ~IN_DUCK);
			set_pev(id, pev_bInDuck, 0);
		}
	}
	return FMRES_IGNORED;
}

// =============================================================================
// PERIODIC THINK
// =============================================================================
public Task_ScoutsmanThink()
{
	new bool:desired = IsModeDesired();
	if (desired && !g_bModeActive)
	{
		ActivateScoutsmanMode();
		return;
	}
	else if (!desired && g_bModeActive)
	{
		DeactivateScoutsmanMode();
		return;
	}
	if (!g_bModeActive || IsEndScreenActive())
		return;

	new Float:now = get_gametime();

	new wantGrav = clamp(get_pcvar_num(g_pCvarGravity), 100, 800);
	if (get_cvar_num("sv_gravity") != wantGrav)
		set_cvar_num("sv_gravity", wantGrav);

	new wantAir = clamp(get_pcvar_num(g_pCvarAirAccel), 10, 2000);
	if (get_cvar_num("sv_airaccelerate") != wantAir)
		set_cvar_num("sv_airaccelerate", wantAir);

	new wantFFA = IsFFA() ? 1 : 0;
	if (cvar_exists("mp_freeforall") && get_cvar_num("mp_freeforall") != wantFFA)
		set_cvar_num("mp_freeforall", wantFFA);
	if (cvar_exists("mp_friendlyfire") && get_cvar_num("mp_friendlyfire") != 0)
		set_cvar_num("mp_friendlyfire", 0);
	if (cvar_exists("yb_csdm_mode") && get_cvar_num("yb_csdm_mode") != (wantFFA ? 2 : 1))
		set_cvar_num("yb_csdm_mode", wantFFA ? 2 : 1);
	if (cvar_exists("yb_tkpunish") && get_cvar_num("yb_tkpunish") != 0)
		set_cvar_num("yb_tkpunish", 0);

	if (!g_bReloadingBots && now >= g_flNextBotReconcile)
	{
		g_flNextBotReconcile = now + 2.0;
		ReconcileBots();
	}

	// Ensure dead players always respawn & aggressively nudge camped/stuck bots
	new maxp = get_maxplayers();
	new ctCnt = 0, tCnt = 0;

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_hltv(i))
			continue;

		new CsTeams:t = cs_get_user_team(i);
		if (t == CS_TEAM_CT) ctCnt++;
		else if (t == CS_TEAM_T) tCnt++;
		else continue;

		if (!is_user_alive(i))
		{
			if (!task_exists(TASK_SM_RESPAWN_BASE + i))
				set_task(RESPAWN_DELAY, "Task_RespawnPlayer", TASK_SM_RESPAWN_BASE + i);
			continue;
		}

		if (is_user_bot(i))
		{
			new Float:pos[3];
			pev(i, pev_origin, pos);
			new Float:d = vector_distance(pos, g_vBotLastPos[i]);
			if (d > 32.0)
			{
				g_vBotLastPos[i] = pos;
				g_flBotLastMoveTime[i] = now;
			}
			else if (now - g_flBotLastMoveTime[i] > 5.0)
			{
				// Only unstick genuinely wedged geometry after 5s (no artificial teleport jerks!)
				if (pev(i, pev_flags) & FL_ONGROUND)
				{
					g_iBotStrafeDir[i] = -g_iBotStrafeDir[i];
					g_iBotPushMode[i] = 1;
					g_flBotNextJump[i] = now;
				}
				g_flBotLastMoveTime[i] = now;
			}
		}
	}

	// Keep TDM teams balanced by swapping a dead bot if imbalanced by >= 2
	if (!wantFFA && abs(ctCnt - tCnt) >= 2)
	{
		new CsTeams:fromTeam = (ctCnt > tCnt) ? CS_TEAM_CT : CS_TEAM_T;
		new CsTeams:toTeam = (ctCnt > tCnt) ? CS_TEAM_T : CS_TEAM_CT;
		for (new i = 1; i <= maxp; i++)
		{
			if (is_user_connected(i) && is_user_bot(i) && !is_user_alive(i) && cs_get_user_team(i) == fromTeam)
			{
				cs_set_user_team(i, toTeam);
				cs_set_user_model(i, (toTeam == CS_TEAM_CT) ? "gsg9" : "leet");
				break;
			}
		}
	}

	SendHUDPacket(1);
}

// =============================================================================
// PLAYER SPAWN / LOADOUT / WEAPON LOCK / PHYSICS / CUSTOM AI COMBAT
// =============================================================================
public OnPlayerSpawn_Post(id)
{
	if (!g_bModeActive || IsEndScreenActive() || !is_user_alive(id))
		return;

	g_bScoutHookActive[id] = false;
	g_bBotHookActive[id] = false;
	g_flBotNextShotTry[id] = 0.0;
	g_bBotWasAir[id] = false;
	remove_task(TASK_SM_RESPAWN_BASE + id);

	new Float:org[3], Float:ang[3];
	if (PickBestSpawn(id, org, ang))
	{
		set_pev(id, pev_origin, org);
		set_pev(id, pev_angles, ang);
		set_pev(id, pev_fixangle, 1);
		set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
	}

	if (is_user_bot(id))
	{
		cs_set_user_model(id, (cs_get_user_team(id) == CS_TEAM_CT) ? "gsg9" : "leet");
		g_flBotNextJump[id] = get_gametime() + random_float(0.25, 0.85);
		g_flBotNextStrafe[id] = get_gametime() + 0.4;
		for (new j = 1; j <= 32; j++)
		{
			g_flBotSawTime[j][id] = 0.0;
			g_flBotLastSeen[j][id] = -10.0;
			g_flBotSawTime[id][j] = 0.0;
			g_flBotLastSeen[id][j] = -10.0;
		}
	}
	else if (g_pCvarCustomModels && get_pcvar_num(g_pCvarCustomModels) > 0)
	{
		cs_set_user_model(id, (cs_get_user_team(id) == CS_TEAM_CT) ? "asuka_white" : "asuka");
	}

	GiveSpawnProtection(id);
	set_task(0.05, "Task_DelayedEquip", TASK_SM_EQUIP_BASE + id);
	g_flBotLastMoveTime[id] = get_gametime();
	pev(id, pev_origin, g_vBotLastPos[id]);
}

public Task_DelayedEquip(taskid)
{
	new id = taskid - TASK_SM_EQUIP_BASE;
	if (!g_bModeActive || !is_user_alive(id))
		return;
	EquipLoadout(id);
	set_pev(id, pev_maxspeed, 260.0);
}

stock EquipLoadout(id)
{
	if (!is_user_alive(id))
		return;
	strip_user_weapons(id);
	give_item(id, "weapon_knife");
	give_item(id, "weapon_scout");
	give_item(id, "item_assaultsuit");
	cs_set_user_bpammo(id, CSW_SCOUT, 90);
	engclient_cmd(id, "weapon_scout");
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
	if (!g_bModeActive || IsEndScreenActive())
		return;

	g_bScoutHookActive[victim] = false;
	g_bBotHookActive[victim] = false;
	ClearSpawnProtection(victim);

	if (attacker >= 1 && attacker <= 32 && attacker != victim && is_user_connected(attacker))
	{
		g_iPlayerFrags[attacker]++;

		if (!IsFFA())
		{
			new CsTeams:atkTeam = cs_get_user_team(attacker);
			new CsTeams:vicTeam = cs_get_user_team(victim);
			if (atkTeam == CS_TEAM_CT && vicTeam == CS_TEAM_T)
				g_iScoreCT++;
			else if (atkTeam == CS_TEAM_T && vicTeam == CS_TEAM_CT)
				g_iScoreT++;
		}

		if (is_user_alive(attacker))
		{
			new scoutEnt = find_ent_by_owner(-1, "weapon_scout", attacker);
			if (pev_valid(scoutEnt))
			{
				set_pdata_int(scoutEnt, m_iClip, 10, XO_WEAPON);
				cs_set_user_bpammo(attacker, CSW_SCOUT, 90);
			}
		}
	}

	if (!IsEndScreenActive())
	{
		remove_task(TASK_SM_RESPAWN_BASE + victim);
		set_task(RESPAWN_DELAY, "Task_RespawnPlayer", TASK_SM_RESPAWN_BASE + victim);
	}
	SendHUDPacket(1);
}

public OnPlayerTraceAttack_Pre(victim, attacker, Float:damage, Float:direction[3], tracehandle, damagebits)
{
	if (!g_bModeActive || !is_user_connected(victim))
		return HAM_IGNORED;

	if (attacker >= 1 && attacker <= 32 && attacker != victim && is_user_connected(attacker))
	{
		// Block friendly fire in TDM completely
		if (!IsFFA() && cs_get_user_team(attacker) == cs_get_user_team(victim))
			return HAM_SUPERCEDE;

		// Control bot headshot rate vs humans BEFORE 4x headshot multiplier runs!
		if (is_user_bot(attacker) && !is_user_bot(victim) && (damagebits & DMG_BULLET))
		{
			new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
			if (fairness != 3 && get_tr2(tracehandle, TR_iHitgroup) == HIT_HEAD)
			{
				new hsChance = 0;
				if (fairness == 1) hsChance = 15;
				else if (fairness == 2) hsChance = 35;
				else if (fairness == 4) hsChance = clamp(floatround(float(GetGlobalBotSkill() - 1) * 65.0 / 99.0), 0, 65);
				if (random(100) >= hsChance)
				{
					set_tr2(tracehandle, TR_iHitgroup, HIT_CHEST);
				}
			}
		}
	}
	return HAM_IGNORED;
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
	if (!g_bModeActive || !is_user_connected(victim))
		return HAM_IGNORED;

	// Cancel fall damage while preserving void trigger_hurt kills (dmg >= 500)
	if ((damagebits & DMG_FALL) && damage < 500.0)
		return HAM_SUPERCEDE;

	if (g_bProtected[victim] && damage < 500.0)
		return HAM_SUPERCEDE;

	if (attacker >= 1 && attacker <= 32 && attacker != victim && is_user_connected(attacker))
	{
		// Strict friendly-fire block in TDM
		if (!IsFFA() && cs_get_user_team(attacker) == cs_get_user_team(victim))
			return HAM_SUPERCEDE;

		// Bot fairness damage tuning vs human players
		if (is_user_bot(attacker) && !is_user_bot(victim))
		{
			new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
			if (fairness == 0)
			{
				if (damage > 42.0)
					SetHamParamFloat(4, 42.0);
			}
			else if (fairness == 1)
			{
				SetHamParamFloat(4, floatmin(damage * 0.85, 62.0));
			}
			else if (fairness == 4)
			{
				new gSkill = GetGlobalBotSkill();
				if (gSkill < 55)
				{
					new Float:t = float(gSkill - 1) / 54.0;
					new Float:dmgCap = 40.0 + (75.0 - 40.0) * t;
					new Float:dmgMult = 0.65 + (1.0 - 0.65) * t;
					SetHamParamFloat(4, floatmin(damage * dmgMult, dmgCap));
				}
			}
		}
	}

	return HAM_IGNORED;
}

// Find closest visible human target near the bot's crosshair ray
stock FindBotTargetHuman(bot, &Float:outDist)
{
	new Float:bOrg[3], Float:bOff[3], Float:vAng[3], Float:fwd[3];
	pev(bot, pev_origin, bOrg);
	pev(bot, pev_view_ofs, bOff);
	bOrg[0] += bOff[0]; bOrg[1] += bOff[1]; bOrg[2] += bOff[2];
	pev(bot, pev_v_angle, vAng);
	angle_vector(vAng, ANGLEVECTOR_FORWARD, fwd);

	new CsTeams:bTeam = cs_get_user_team(bot);
	new bool:ffa = IsFFA();
	new maxp = get_maxplayers();
	new best = 0;
	new Float:bestDot = 0.965; // ~15 deg cone around crosshair
	outDist = 1000.0;

	for (new h = 1; h <= maxp; h++)
	{
		if (!is_user_alive(h) || is_user_bot(h) || h == bot)
			continue;
		if (!ffa && cs_get_user_team(h) == bTeam)
			continue;

		new Float:hOrg[3], Float:hOff[3];
		pev(h, pev_origin, hOrg);
		pev(h, pev_view_ofs, hOff);
		hOrg[0] += hOff[0]; hOrg[1] += hOff[1]; hOrg[2] += hOff[2];

		new Float:dx = hOrg[0] - bOrg[0];
		new Float:dy = hOrg[1] - bOrg[1];
		new Float:dz = hOrg[2] - bOrg[2];
		new Float:d = floatsqroot(dx*dx + dy*dy + dz*dz);
		if (d < 1.0) continue;

		new Float:dot = (dx*fwd[0] + dy*fwd[1] + dz*fwd[2]) / d;
		if (dot > bestDot)
		{
			bestDot = dot;
			best = h;
			outDist = d;
		}
	}
	return best;
}

public OnScoutPrimaryAttack_Pre(weapon)
{
	if (!g_bModeActive || !pev_valid(weapon))
		return HAM_IGNORED;

	new id = get_pdata_cbase(weapon, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return HAM_IGNORED;

	g_bScoutHookActive[id] = false;
	g_bBotHookActive[id] = false;

	// Bot safety & custom combat controller
	if (is_user_bot(id))
	{
		// Safety net: in TDM never allow a bot to shoot a teammate even if YaPB hiccups
		if (!IsFFA())
		{
			new aimEnt, aimBody;
			get_user_aiming(id, aimEnt, aimBody, 4096);
			if (aimEnt >= 1 && aimEnt <= 32 && is_user_alive(aimEnt) && cs_get_user_team(aimEnt) == cs_get_user_team(id))
			{
				set_pdata_float(weapon, m_flNextPrimaryAttack, 0.15, XO_WEAPON);
				return HAM_SUPERCEDE;
			}
		}

		new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
		new Float:tDist = 800.0;
		new human = FindBotTargetHuman(id, tDist);

		if (fairness != 3 && human > 0)
		{
			new Float:now = get_gametime();
			// Enforce genuine human-like reaction delay after bot first acquires LoS
			if (now - g_flBotLastSeen[id][human] > 0.45)
			{
				new Float:minR, Float:maxR;
				GetReactionRange(fairness, minR, maxR);
				g_flBotSawTime[id][human] = now;
				g_flBotReqReact[id][human] = random_float(minR, maxR);
				g_flBotLastSeen[id][human] = now;
			}
			if (now - g_flBotSawTime[id][human] < g_flBotReqReact[id][human])
			{
				set_pdata_float(weapon, m_flNextPrimaryAttack, 0.08, XO_WEAPON);
				return HAM_SUPERCEDE;
			}
		}

		if (g_bProtected[id])
			ClearSpawnProtection(id);

		// Apply natural physical bullet spread via temporary punchangle AND spoof
		// grounded Scout accuracy so airborne bot shots fly cleanly toward aim instead of 15 deg random spread
		new Float:baseWobble, Float:botAirWobble, Float:targetAirWobble;
		if (fairness == 0)
		{
			baseWobble = 3.8; botAirWobble = 1.9; targetAirWobble = 1.3;
		}
		else if (fairness == 1)
		{
			baseWobble = 2.0; botAirWobble = 1.2; targetAirWobble = 0.9;
		}
		else if (fairness == 2)
		{
			baseWobble = 0.95; botAirWobble = 0.65; targetAirWobble = 0.50;
		}
		else if (fairness == 4)
		{
			new Float:t = float(GetGlobalBotSkill() - 1) / 99.0;
			baseWobble      = 4.00 + (0.40 - 4.00) * t;
			botAirWobble    = 2.00 + (0.35 - 2.00) * t;
			targetAirWobble = 1.40 + (0.30 - 1.40) * t;
		}
		else
		{
			baseWobble = 0.35; botAirWobble = 0.30; targetAirWobble = 0.25;
		}

		new Float:wobble = baseWobble;
		if (!(pev(id, pev_flags) & FL_ONGROUND))
			wobble += botAirWobble;
		if (human > 0)
		{
			new Float:hVel[3];
			pev(human, pev_velocity, hVel);
			new Float:hSpd = floatsqroot(hVel[0]*hVel[0] + hVel[1]*hVel[1]);
			if (!(pev(human, pev_flags) & FL_ONGROUND) || hSpd > 190.0)
				wobble += targetAirWobble;
			if (tDist < 380.0)
				wobble *= 0.72;
			else if (tDist > 1300.0)
				wobble *= 1.22;
		}

		new Float:theta = random_float(0.0, 6.28318);
		new Float:mag = floatsqroot(random_float(0.15, 1.0)) * wobble;

		g_bBotHookActive[id] = true;
		g_iBotSavedFlags[id] = pev(id, pev_flags);
		pev(id, pev_velocity, g_vBotSavedVel[id]);
		pev(id, pev_punchangle, g_vBotSavedPunch[id]);

		set_pev(id, pev_flags, g_iBotSavedFlags[id] | FL_ONGROUND | FL_DUCKING);
		set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});

		new Float:newPunch[3];
		newPunch[0] = g_vBotSavedPunch[id][0] + floatsin(theta, radian) * mag;
		newPunch[1] = g_vBotSavedPunch[id][1] + floatcos(theta, radian) * mag;
		newPunch[2] = g_vBotSavedPunch[id][2];
		set_pev(id, pev_punchangle, newPunch);
		return HAM_IGNORED;
	}

	// Human: shooting immediately ends spawn protection
	if (g_bProtected[id])
		ClearSpawnProtection(id);

	// Mid-air pinpoint accuracy ONLY for human players
	if (get_pcvar_num(g_pCvarAirAccuracy) > 0)
	{
		g_bScoutHookActive[id] = true;
		g_iScoutSavedFlags[id] = pev(id, pev_flags);
		pev(id, pev_velocity, g_vScoutSavedVel[id]);
		set_pev(id, pev_flags, g_iScoutSavedFlags[id] | FL_ONGROUND | FL_DUCKING);
		set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
	}
	return HAM_IGNORED;
}

public OnScoutPrimaryAttack_Post(weapon)
{
	if (!g_bModeActive || !pev_valid(weapon))
		return;

	new id = get_pdata_cbase(weapon, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return;

	if (g_bScoutHookActive[id])
	{
		g_bScoutHookActive[id] = false;
		set_pev(id, pev_flags, g_iScoutSavedFlags[id]);
		set_pev(id, pev_velocity, g_vScoutSavedVel[id]);

		new Float:punch[3];
		pev(id, pev_punchangle, punch);
		punch[0] *= 0.35;
		punch[1] *= 0.35;
		punch[2] *= 0.35;
		set_pev(id, pev_punchangle, punch);
	}
	else if (is_user_bot(id))
	{
		if (g_bBotHookActive[id])
		{
			g_bBotHookActive[id] = false;
			set_pev(id, pev_flags, g_iBotSavedFlags[id]);
			set_pev(id, pev_velocity, g_vBotSavedVel[id]);
			set_pev(id, pev_punchangle, g_vBotSavedPunch[id]);
		}

		new fairness = clamp(get_pcvar_num(g_pCvarBotFairness), 0, 4);
		new Float:nextAtk = get_pdata_float(weapon, m_flNextPrimaryAttack, XO_WEAPON);
		if (nextAtk > 0.5)
		{
			if (fairness == 0)
				set_pdata_float(weapon, m_flNextPrimaryAttack, nextAtk + 0.80, XO_WEAPON);
			else if (fairness == 1)
				set_pdata_float(weapon, m_flNextPrimaryAttack, nextAtk + 0.35, XO_WEAPON);
			else if (fairness == 2)
				set_pdata_float(weapon, m_flNextPrimaryAttack, nextAtk + 0.10, XO_WEAPON);
			else if (fairness == 4)
			{
				new Float:t = float(GetGlobalBotSkill() - 1) / 99.0;
				new Float:extra = (1.0 - t) * 0.85;
				if (extra > 0.02)
					set_pdata_float(weapon, m_flNextPrimaryAttack, nextAtk + extra, XO_WEAPON);
			}
		}
	}
}

public OnWeaponPickupTouch(ent, id)
{
	if (!g_bModeActive)
		return HAM_IGNORED;
	if (id >= 1 && id <= 32)
		return HAM_SUPERCEDE;
	return HAM_IGNORED;
}

// Intercept map-wide fall screams (e.g. go_dizzy ambience/fallscream.wav)
// and play them locally ONLY for the falling human player
public OnAmbientGenericUse_Pre(ent, caller, activator, use_type, Float:value)
{
	if (!pev_valid(ent))
		return HAM_IGNORED;

	new szMsg[96];
	pev(ent, pev_message, szMsg, charsmax(szMsg));
	if (containi(szMsg, "fallscream") == -1)
		return HAM_IGNORED;

	new target = 0;
	if (activator >= 1 && activator <= 32)
		target = activator;
	else if (caller >= 1 && caller <= 32)
		target = caller;

	if (target >= 1 && is_user_connected(target) && !is_user_bot(target))
	{
		new Float:now = get_gametime();
		if (now - g_flLastScreamTime[target] >= 3.5)
		{
			g_flLastScreamTime[target] = now;
			client_cmd(target, "spk ^"%s^"", szMsg);
		}
	}

	// Never broadcast the scream globally across the map
	return HAM_SUPERCEDE;
}

public Cmd_BlockInMode(id)
{
	if (g_bModeActive)
		return PLUGIN_HANDLED;
	return PLUGIN_CONTINUE;
}

// =============================================================================
// BOT MANAGEMENT & TEAM JOIN
// =============================================================================
stock ReconcileBots()
{
	if (!g_bModeActive || g_bReloadingBots)
		return;

	new desired = 0;
	if (!g_bBotsKicked)
	{
		desired = (g_iManualBotOverride >= 0) ? g_iManualBotOverride : clamp(get_pcvar_num(g_pCvarBotCount), 0, 12);
	}

	server_cmd("yb_quota_mode normal");
	server_cmd("yb_autovacate 0");
	server_cmd("yb_join_team any");
	server_cmd("yb_join_delay 0");
	if (cvar_exists("yb_quota"))
		set_cvar_num("yb_quota", desired);
	server_cmd("yb_quota %d", desired);

	if (desired == 0)
	{
		new maxp = get_maxplayers();
		for (new i = 1; i <= maxp; i++)
		{
			if (is_user_connected(i) && is_user_bot(i))
				server_cmd("kick #%d", get_user_userid(i));
		}
	}
}

public Cmd_BotAdd(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;
	g_bBotsKicked = false;
	new cur = CountBots();
	g_iManualBotOverride = clamp(cur + 1, 1, 12);
	set_pcvar_num(g_pCvarBotCount, g_iManualBotOverride);
	ReconcileBots();
	return PLUGIN_HANDLED;
}

public Cmd_BotKick(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;
	new cur = CountBots();
	new next = max(0, cur - 1);
	g_iManualBotOverride = next;
	g_bBotsKicked = (next == 0);
	set_pcvar_num(g_pCvarBotCount, next);
	ReconcileBots();
	return PLUGIN_HANDLED;
}

public Cmd_BotKickAll(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;
	g_iManualBotOverride = 0;
	g_bBotsKicked = true;
	set_pcvar_num(g_pCvarBotCount, 0);
	ReconcileBots();
	return PLUGIN_HANDLED;
}

public Cmd_ModeTeamJoin(id)
{
	if (!g_bModeActive || !is_user_connected(id) || is_user_bot(id))
		return PLUGIN_CONTINUE;
	remove_task(TASK_SM_JOIN_BASE + id);
	set_task(0.25, "Task_EnsureHumanReady", TASK_SM_JOIN_BASE + id);
	return PLUGIN_CONTINUE;
}

public Cmd_ModeJoinClass(id)
{
	if (!g_bModeActive || !is_user_connected(id) || is_user_bot(id))
		return PLUGIN_CONTINUE;
	remove_task(TASK_SM_JOIN_BASE + id);
	set_task(0.25, "Task_EnsureHumanReady", TASK_SM_JOIN_BASE + id);
	return PLUGIN_CONTINUE;
}

public Message_TeamInfo(msg_id, msg_dest, msg_entity)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;
	new id = get_msg_arg_int(1);
	if (id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id))
	{
		new teamName[16];
		get_msg_arg_string(2, teamName, charsmax(teamName));
		if (equal(teamName, "CT") || equal(teamName, "TERRORIST"))
		{
			remove_task(TASK_SM_JOIN_BASE + id);
			set_task(0.3, "Task_EnsureHumanReady", TASK_SM_JOIN_BASE + id);
		}
	}
	return PLUGIN_CONTINUE;
}

public Task_EnsureHumanReady(taskid)
{
	new id = taskid - TASK_SM_JOIN_BASE;
	if (!g_bModeActive || !is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
		return;

	new CsTeams:t = cs_get_user_team(id);
	if (t != CS_TEAM_T && t != CS_TEAM_CT)
	{
		cs_set_user_team(id, CS_TEAM_CT);
	}

	if (!is_user_alive(id))
		DoInstantRespawn(id);
}

// =============================================================================
// HELPERS & HUD PACKET (SCOT)
// =============================================================================
stock CountBots()
{
	new cnt = 0, maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
		if (is_user_connected(i) && is_user_bot(i))
			cnt++;
	return cnt;
}

stock CountActivePlayers()
{
	new cnt = 0, maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_hltv(i))
		{
			new CsTeams:t = cs_get_user_team(i);
			if (t == CS_TEAM_T || t == CS_TEAM_CT)
				cnt++;
		}
	}
	return cnt;
}

stock SendHUDPacket(active)
{
	new maxp = get_maxplayers();
	new ffa = IsFFA() ? 1 : 0;
	new grav = clamp(get_pcvar_num(g_pCvarGravity), 100, 800);
	new aliveTotal = CountActivePlayers();

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;

		new packet[128];
		if (!active)
		{
			copy(packet, charsmax(packet), "SCOT:0:0:0:0:0:800:0");
		}
		else
		{
			// SCOT:<active>:<ffa>:<scoreCT>:<scoreT>:<myFrags>:<gravity>:<players>
			formatex(packet, charsmax(packet), "SCOT:1:%d:%d:%d:%d:%d:%d",
				ffa, g_iScoreCT, g_iScoreT, g_iPlayerFrags[i], grav, aliveTotal);
		}

		new len = strlen(packet) + 31;
		message_begin(MSG_ONE, 51, _, i); // SVC_DIRECTOR = 51
		write_byte(len);
		write_byte(6);        // DRC_CMD_MESSAGE
		write_byte(0);
		write_long(0);
		write_long(_:-2.0);
		write_long(_:-2.0);
		write_long(_:0.0);
		write_long(_:0.0);
		write_long(_:0.0);
		write_long(_:0.0);
		write_string(packet);
		message_end();
	}
}
