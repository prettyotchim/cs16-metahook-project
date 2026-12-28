#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>
#include <fun>

native csdm_get_player_weapons(id, &prim, &sec);

#define PLUGIN "Mode: Solo Fast Retake"
#define VERSION "2.1"
#define AUTHOR "AI"

#define MODE_RETAKE 1
#define MAX_SPOTS 18
#define MAX_DEF_SPAWNS 6
#define MAX_ATK_SPAWNS 4
#define MAX_PATROL_PTS 4
#define MAX_NAV_NODES 48
#define MAX_NAV_DEG 10
#define MAX_PATH_LEN 24

#define C4_FUSE_TIME 25.0
#define C4_DEFUSE_TIME 5.0
#define C4_DEFUSE_DIST 72.0
#define C4_EXPLODE_RADIUS 1750.0
#define C4_EXPLODE_MAX_DMG 500.0
#define ROUND_RESET_DELAY 1.5

#define INF_COST 999999

// Tactical zones (must match configs/retake/*.cfg)
enum {
	ZONE_SITE = 0,
	ZONE_BACKSITE = 1,
	ZONE_ELEVATED = 2,
	ZONE_FLANK_A = 3,
	ZONE_FLANK_B = 4,
	ZONE_AGGRO = 5,
	ZONE_COUNT = 6
};

// Role bitmasks in spot definitions
#define RM_ANCHOR    (1<<0)
#define RM_CROSSFIRE (1<<1)
#define RM_PEEKER    (1<<2)
#define RM_LURK      (1<<3)
#define RM_SUPPORT   (1<<4)

// Bot roles
enum {
	ROLE_ANCHOR = 0,
	ROLE_CROSSFIRE = 1,
	ROLE_PEEKER = 2,
	ROLE_LURK = 3,
	ROLE_SUPPORT = 4
};

// Dynamic round playbooks (anti-repetition!)
enum {
	PB_BALANCED = 0,
	PB_CROSSFIRE = 1,
	PB_TRAP_DELAY = 2,
	PB_AGGRO_MIX = 3,
	PB_DYNAMIC_SHIFT = 4,
	PB_COUNT = 5
};

// Bot tactical FSM states
enum {
	BS_HOLD = 0,
	BS_MOVE = 1,
	BS_ENGAGE = 2,
	BS_CONTEST_BOMB = 3,
	BS_CT_DEFUSE = 4
};

// Bot move intent (what to do on arrival)
enum {
	MOVE_HOLD = 0,      // settle into assigned spot and watch angle
	MOVE_PEEK = 1,      // brief info-peek then fall back to cover
	MOVE_FALLBACK = 2,  // retreat to safe site cover
	MOVE_TRADE = 3,     // investigate/trade teammate death or gunfire
	MOVE_FLANK = 4,     // delayed quiet lurk/flank route
	MOVE_CONTEST = 5,   // rush to bomb-watching angle on defuse
	MOVE_CT_SITE = 6    // CT bot retaking site toward bomb
};

// Nav flags / edge flags
#define NAV_CHOKE (1<<0)
#define NAV_HIGH  (1<<1)
#define EF_JUMP   (1<<0)
#define EF_DROP   (1<<1)
#define EF_CHOKE  (1<<2)

enum {
	RETAKE_IDLE = 0,
	RETAKE_LIVE = 1,
	RETAKE_ROUND_END = 2
};

// Task IDs
#define TASK_RETAKE_THINK 8100
#define TASK_ROUND_START  8101

// CVars
new g_pCvarGameMode;
new g_pCvarAbilitiesEnable;
new g_pCvarAbilitiesRoundReset;
new g_pCvarRetakeAbilities;
new g_pCvarRetakeBots;
new g_pCvarRetakeC4Time;
new g_pCvarCustomModels;

// Site config data (0 = A, 1 = B)
new bool:g_bSiteValid[2];
new Float:g_vPlantPos[2][3];
new Float:g_vAtkSpawns[2][MAX_ATK_SPAWNS][3];
new Float:g_flAtkYaws[2][MAX_ATK_SPAWNS];
new g_iAtkCount[2];

// Legacy fallbacks (kept for backwards-compatible configs)
new Float:g_vDefSpawns[2][MAX_DEF_SPAWNS][3];
new Float:g_flDefYaws[2][MAX_DEF_SPAWNS];
new g_iDefCount[2];
new Float:g_vPatrolPts[2][MAX_PATROL_PTS][3];
new g_iPatrolCount[2];

// Rich tactical spots per site
new g_iSpotCount[2];
new Float:g_vSpotPos[2][MAX_SPOTS][3];
new Float:g_flSpotYaw[2][MAX_SPOTS];
new Float:g_flSpotAltYaw[2][MAX_SPOTS];
new g_iSpotZone[2][MAX_SPOTS];
new g_iSpotRoles[2][MAX_SPOTS];
new bool:g_bSpotCrouch[2][MAX_SPOTS];
new g_iSpotNav[2][MAX_SPOTS];
new bool:g_bSpotLosBomb[2][MAX_SPOTS];
new g_iSpotCooldown[2][MAX_SPOTS]; // anti-memorization history (rounds remaining)

// Verified multi-floor tactical nav graph per site
new g_iNavCount[2];
new Float:g_vNavPos[2][MAX_NAV_NODES][3];
new g_iNavFlags[2][MAX_NAV_NODES];
new g_iNavDeg[2][MAX_NAV_NODES];
new g_iNavNbr[2][MAX_NAV_NODES][MAX_NAV_DEG];
new g_iNavCost[2][MAX_NAV_NODES][MAX_NAV_DEG];
new g_iNavEFlag[2][MAX_NAV_NODES][MAX_NAV_DEG];

// Round & C4 state
new bool:g_bModeActive = false;
new g_iRoundState = RETAKE_IDLE;
new g_iCurrentSite = 1; // flips to 0 (A) on first round
new g_iPlaybook = PB_BALANCED;
new g_iLastPlaybook = -1;
new g_iAtkNextIdx[2];
new g_iWins = 0;
new g_iStreak = 0;
new g_iBombEnt = 0;
new Float:g_vBombWorldPos[3];
new Float:g_flBombPlantTime = 0.0;
new Float:g_flBombExplodeTime = 0.0;
new Float:g_flNextBombBeep = 0.0;
new bool:g_bDefusing = false;
new g_iDefuser = 0;
new Float:g_flDefuseStart = 0.0;
new Float:g_flRoundStartTime = 0.0;
new Float:g_flNextBotReconcile = 0.0;
new bool:g_bAllowSpawn[33];
new bool:g_bDiedThisRound[33];
new bool:g_bBotsKicked = false;
new g_iManualBotOverride = -1;
new bool:g_bHasCsdm = true;

// Player preferred weapons (synced via csdm_core native & csdm_set_* commands)
new g_iPlayerPrimary[33];
new g_iPlayerSecondary[33];
new const g_szPrimaryEnts[][] = { "weapon_m4a1", "weapon_ak47", "weapon_awp", "weapon_scout", "weapon_famas", "weapon_mp5navy", "weapon_m3" };
new const g_szSecondaryEnts[][] = { "weapon_deagle", "weapon_usp", "weapon_glock18" };

// Sound / callout blackboard
new Float:g_vLastGunfirePos[3];
new Float:g_flLastGunfireTime = 0.0;
new Float:g_vLastNoisePos[3];
new Float:g_flLastNoiseTime = 0.0;
new Float:g_vLastDeathPos[3];
new Float:g_flLastDeathTime = 0.0;
new g_iTradeResponder = 0;
new Float:g_flTradeTriggerTime = 0.0;

// Dynamic bot tactical director state
new g_iBotRole[33];
new g_iBotState[33];
new g_iBotMoveIntent[33];
new g_iBotSpot[33];
new g_iBotPrevSpot[33];
new Float:g_vBotHoldOrigin[33][3];
new Float:g_flBotWatchYaw[33];
new Float:g_flBotAltYaw[33];
new Float:g_flBotCurYaw[33];
new Float:g_flBotTargetYaw[33];
new bool:g_bBotUseAltYaw[33];
new Float:g_flBotYawFlipTime[33];
new Float:g_flBotScanPhase[33];
new Float:g_flBotNextShift[33];
new Float:g_flBotShiftUntil[33];
new Float:g_flBotShiftDir[33];
new Float:g_flBotNextCrouch[33];
new Float:g_flBotCrouchUntil[33];
new Float:g_flBotHoldUntil[33];
new Float:g_flBotLurkWakeTime[33];
new bool:g_bBotHasPeeked[33];
new bool:g_bBotWalkPace[33];

// Combat & reaction memory
new Float:g_flBotLastSeenTime[33];
new Float:g_vBotLastSeenPos[33][3];
new Float:g_flBotAlertYaw[33];
new Float:g_flBotAlertUntil[33];
new Float:g_flBotReactReady[33];
new Float:g_flBotDefuseReact[33];
new Float:g_flBotFakeHoldUntil[33];
new Float:g_flBotLastCmdTime[33];
new Float:g_flBotLastDamageTime[33];
new Float:g_flBotPushUntil[33];
new g_iBotDmgAttacker[33];

// Pathfinding & unstuck state
new g_iBotPath[33][MAX_PATH_LEN];
new g_iBotPathLen[33];
new g_iBotPathStep[33];
new g_iBotGoalNode[33];
new Float:g_vBotFinalGoal[33][3];
new bool:g_bBotHasFinalGoal[33];
new Float:g_vBotLastPos[33][3];
new Float:g_flBotLastMoveTime[33];
new g_iBotStuckStage[33];
new Float:g_flBotDodgeUntil[33];
new Float:g_flBotDodgeSide[33];
new g_iBotBlockedU[33];
new g_iBotBlockedV[33];
new Float:g_flBotBlockedUntil[33];
new Float:g_flBotRerouteAfter[33];

// Sprites & messages
new g_iGlowSprite;
new g_iExplodeSprite;
new g_msgBarTime;

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (trap == 0 && equal(name, "csdm_get_player_weapons"))
	{
		g_bHasCsdm = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	precache_model("models/w_c4.mdl");
	g_iGlowSprite = precache_model("sprites/ledglow.spr");
	g_iExplodeSprite = precache_model("sprites/zerogxplode.spr");
	precache_sound("weapons/c4_beep1.wav");
	precache_sound("weapons/c4_disarm.wav");
	precache_sound("weapons/c4_disarmed.wav");
	precache_sound("weapons/c4_explode1.wav");
	precache_sound("weapons/c4_plant.wav");
	precache_sound("buttons/blip2.wav");
	precache_model("models/player/asuka/asuka.mdl");
	precache_model("models/player/asuka_white/asuka_white.mdl");
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarRetakeAbilities = register_cvar("retake_abilities", "0");
	g_pCvarRetakeBots = register_cvar("retake_bots", "4");
	g_pCvarRetakeC4Time = register_cvar("retake_c4_time", "25");

	register_clcmd("retake_set_config", "Cmd_SetConfig");
	register_srvcmd("retake_set_config", "Cmd_SrvSetConfig");
	register_clcmd("retake_status", "Cmd_RetakeStatus");
	register_srvcmd("retake_status", "Cmd_SrvRetakeStatus");

	// Listen for player loadout updates from Master Menu without blocking csdm_core
	register_clcmd("csdm_set_primary", "Cmd_HookPrimary");
	register_clcmd("csdm_set_secondary", "Cmd_HookSecondary");
	register_clcmd("csdm_set_weapons", "Cmd_HookWeapons");

	// Bot management sync from Master Menu / csdm_core
	register_concmd("csdm_bot_add", "Cmd_RetakeBotAdd");
	register_concmd("csdm_bot_kick", "Cmd_RetakeBotKick");
	register_concmd("csdm_bot_kickall", "Cmd_RetakeBotKickAll");
	register_clcmd("say /botadd", "Cmd_RetakeBotAdd");
	register_clcmd("say /botkick", "Cmd_RetakeBotKick");
	register_clcmd("say /botkickall", "Cmd_RetakeBotKickAll");

	// Seamless late team-join support
	register_clcmd("chooseteam", "Cmd_ModeTeamJoin");
	register_clcmd("jointeam", "Cmd_ModeTeamJoin");
	register_clcmd("joinclass", "Cmd_ModeJoinClass");
	register_clcmd("menuselect", "Cmd_ModeJoinClass");
	register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");

	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
	RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Post", 1);
	register_forward(FM_CmdStart, "Fwd_CmdStart");

	g_msgBarTime = get_user_msgid("BarTime");
}

public plugin_cfg()
{
	g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable");
	g_pCvarAbilitiesRoundReset = get_cvar_pointer("amx_abilities_round_reset");
	g_pCvarCustomModels = get_cvar_pointer("csdm_custom_models");

	LoadRetakeConfig();

	// 0.15s periodic think drives mode activation, bomb ticks, tactical director, and HUD updates
	set_task(0.15, "Task_RetakeThink", TASK_RETAKE_THINK, _, _, "b");
}

public plugin_end()
{
	CleanupBombEntity();
}

public client_putinserver(id)
{
	g_bAllowSpawn[id] = false;
	g_bDiedThisRound[id] = false;
	ResetBotTacticalState(id);
	g_iPlayerPrimary[id] = 0;
	g_iPlayerSecondary[id] = 0;

	if (!is_user_bot(id))
	{
		SyncPlayerWeaponsFromCore(id);
		if (g_bModeActive)
		{
			set_task(0.5, "Task_EnsureHumanCT", id + 8200);
		}
	}
}

public client_disconnected(id)
{
	g_bAllowSpawn[id] = false;
	g_bDiedThisRound[id] = false;
	ResetBotTacticalState(id);
	if (g_iDefuser == id)
	{
		g_bDefusing = false;
		g_iDefuser = 0;
	}
	if (g_iTradeResponder == id)
		g_iTradeResponder = 0;
	remove_task(id + 8200);
}

stock ResetBotTacticalState(id)
{
	g_iBotRole[id] = ROLE_ANCHOR;
	g_iBotState[id] = BS_HOLD;
	g_iBotMoveIntent[id] = MOVE_HOLD;
	g_iBotSpot[id] = -1;
	g_iBotPrevSpot[id] = -1;
	g_bBotUseAltYaw[id] = false;
	g_bBotHasPeeked[id] = false;
	g_bBotWalkPace[id] = false;
	g_flBotYawFlipTime[id] = 0.0;
	g_flBotScanPhase[id] = random_float(0.0, 6.28318);
	g_flBotNextShift[id] = 0.0;
	g_flBotShiftUntil[id] = 0.0;
	g_flBotShiftDir[id] = 1.0;
	g_flBotNextCrouch[id] = 0.0;
	g_flBotCrouchUntil[id] = 0.0;
	g_flBotHoldUntil[id] = 0.0;
	g_flBotLurkWakeTime[id] = 0.0;
	g_flBotLastSeenTime[id] = -10.0;
	g_flBotAlertUntil[id] = 0.0;
	g_flBotReactReady[id] = 0.0;
	g_flBotDefuseReact[id] = 0.0;
	g_flBotFakeHoldUntil[id] = 0.0;
	g_flBotLastCmdTime[id] = 0.0;
	g_flBotLastDamageTime[id] = -10.0;
	g_flBotPushUntil[id] = 0.0;
	g_iBotDmgAttacker[id] = 0;
	g_iBotPathLen[id] = 0;
	g_iBotPathStep[id] = 0;
	g_iBotGoalNode[id] = -1;
	g_bBotHasFinalGoal[id] = false;
	g_flBotLastMoveTime[id] = get_gametime();
	g_iBotStuckStage[id] = 0;
	g_flBotDodgeUntil[id] = 0.0;
	g_flBotDodgeSide[id] = 1.0;
	g_iBotBlockedU[id] = -1;
	g_iBotBlockedV[id] = -1;
	g_flBotBlockedUntil[id] = 0.0;
	g_flBotRerouteAfter[id] = 0.0;
}

public Cmd_RetakeStatus(id)
{
	PrintRetakeStatus(id);
	return PLUGIN_HANDLED;
}

public Cmd_SrvRetakeStatus()
{
	PrintRetakeStatus(0);
	return PLUGIN_HANDLED;
}

stock PrintRetakeStatus(target)
{
	new const pbNames[][] = { "BALANCED", "CROSSFIRE", "TRAP_DELAY", "AGGRO_MIX", "DYNAMIC_SHIFT" };
	new const roleNames[][] = { "ANCHOR", "CROSS", "PEEKER", "LURK", "SUPPORT" };
	new const stateNames[][] = { "HOLD", "MOVE", "ENGAGE", "CONTEST", "CT_DEF" };
	new const zoneNames[][] = { "SITE", "BACK", "ELEV", "FLK_A", "FLK_B", "AGGRO" };

	new s = clamp(g_iCurrentSite, 0, 1);
	if (target > 0)
		console_print(target, "[Retake v2] active=%d site=%s playbook=%s spots=%d nav=%d defusing=%d",
			g_bModeActive ? 1 : 0, (s == 0) ? "A" : "B", pbNames[g_iPlaybook], g_iSpotCount[s], g_iNavCount[s], g_bDefusing ? 1 : 0);
	else
		server_print("[Retake v2] active=%d site=%s playbook=%s spots=%d nav=%d defusing=%d",
			g_bModeActive ? 1 : 0, (s == 0) ? "A" : "B", pbNames[g_iPlaybook], g_iSpotCount[s], g_iNavCount[s], g_bDefusing ? 1 : 0);

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || !is_user_bot(i))
			continue;
		new szName[24];
		get_user_name(i, szName, charsmax(szName));
		new sp = g_iBotSpot[i];
		new zIdx = (0 <= sp < g_iSpotCount[s]) ? g_iSpotZone[s][sp] : 0;
		if (target > 0)
			console_print(target, "  Bot %-16s role=%-7s state=%-7s zone=%-5s spot=%2d path=%d/%d stuck=%d walk=%d",
				szName, roleNames[g_iBotRole[i]], stateNames[g_iBotState[i]], zoneNames[zIdx], sp,
				g_iBotPathStep[i], g_iBotPathLen[i], g_iBotStuckStage[i], g_bBotWalkPace[i] ? 1 : 0);
		else
			server_print("  Bot %-16s role=%-7s state=%-7s zone=%-5s spot=%2d path=%d/%d stuck=%d walk=%d",
				szName, roleNames[g_iBotRole[i]], stateNames[g_iBotState[i]], zoneNames[zIdx], sp,
				g_iBotPathStep[i], g_iBotPathLen[i], g_iBotStuckStage[i], g_bBotWalkPace[i] ? 1 : 0);
	}
}

public Task_EnsureHumanCT(taskid)
{
	new id = taskid - 8200;
	if (!g_bModeActive || !is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
		return;

	new CsTeams:t = cs_get_user_team(id);
	if (t != CS_TEAM_T && t != CS_TEAM_CT)
		return;

	set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
	set_pdata_int(id, 121, 0, 5);

	if (CountHumanPlayers() <= 1)
	{
		if (t != CS_TEAM_CT)
			cs_set_user_team(id, CS_TEAM_CT);
		if (!is_user_alive(id) && g_iRoundState != RETAKE_ROUND_END)
		{
			remove_task(TASK_ROUND_START);
			StartRetakeRound();
		}
	}
	else if (!is_user_alive(id) && g_iRoundState != RETAKE_ROUND_END)
	{
		if (g_iRoundState == RETAKE_IDLE)
		{
			remove_task(TASK_ROUND_START);
			StartRetakeRound();
		}
		else if (g_iRoundState == RETAKE_LIVE && !g_bDiedThisRound[id])
		{
			if (t == CS_TEAM_T && g_iSpotCount[g_iCurrentSite] > 0)
			{
				new sIdx = random_num(0, g_iSpotCount[g_iCurrentSite] - 1);
				RespawnAndPlace(id, g_vSpotPos[g_iCurrentSite][sIdx], g_flSpotYaw[g_iCurrentSite][sIdx], false);
			}
			else if (t == CS_TEAM_CT && g_iAtkCount[g_iCurrentSite] > 0)
			{
				new sIdx = random_num(0, g_iAtkCount[g_iCurrentSite] - 1);
				RespawnAndPlace(id, g_vAtkSpawns[g_iCurrentSite][sIdx], g_flAtkYaws[g_iCurrentSite][sIdx], false);
			}
		}
	}
}

public Cmd_ModeTeamJoin(id)
{
	if (!g_bModeActive || !is_user_connected(id) || is_user_bot(id))
		return PLUGIN_CONTINUE;

	if (CountHumanPlayers() >= 2)
	{
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		return PLUGIN_CONTINUE;
	}

	new arg[16];
	read_argv(1, arg, charsmax(arg));
	new teamNum = str_to_num(arg);
	if (teamNum == 1 || teamNum == 2 || teamNum == 5 ||
	    equali(arg, "t") || equali(arg, "terrorist") || equali(arg, "ct") || equali(arg, "auto"))
	{
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		cs_set_user_team(id, CS_TEAM_CT);
		set_pdata_int(id, 121, 0, 5);
		if (!is_user_alive(id))
		{
			remove_task(id + 8200);
			set_task(0.25, "Task_EnsureHumanCT", id + 8200);
		}
	}
	return PLUGIN_CONTINUE;
}

public Cmd_ModeJoinClass(id)
{
	if (!g_bModeActive || !is_user_connected(id) || is_user_bot(id))
		return PLUGIN_CONTINUE;

	new CsTeams:t = cs_get_user_team(id);
	if ((t == CS_TEAM_T || t == CS_TEAM_CT) && !is_user_alive(id))
	{
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		if (CountHumanPlayers() <= 1 && t != CS_TEAM_CT)
			cs_set_user_team(id, CS_TEAM_CT);
		remove_task(id + 8200);
		set_task(0.3, "Task_EnsureHumanCT", id + 8200);
	}
	return PLUGIN_CONTINUE;
}

public Message_TeamInfo(msg_id, msg_dest, msg_entity)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;

	new id = get_msg_arg_int(1);
	if (!is_user_connected(id) || is_user_bot(id) || is_user_alive(id))
		return PLUGIN_CONTINUE;

	new szTeam[16];
	get_msg_arg_string(2, szTeam, charsmax(szTeam));
	if ((szTeam[0] == 'T' || szTeam[0] == 'C') && !task_exists(id + 8200) && g_iRoundState != RETAKE_ROUND_END)
	{
		set_task(0.35, "Task_EnsureHumanCT", id + 8200);
	}
	return PLUGIN_CONTINUE;
}

stock CountHumanPlayers()
{
	new cnt = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i))
			cnt++;
	}
	return cnt;
}

stock CountHumanTeam(CsTeams:team)
{
	new cnt = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i) && cs_get_user_team(i) == team)
			cnt++;
	}
	return cnt;
}

stock CountAliveTeam(CsTeams:team)
{
	new cnt = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_alive(i) && cs_get_user_team(i) == team)
			cnt++;
	}
	return cnt;
}

stock CountTeamMembers(CsTeams:team)
{
	new cnt = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_hltv(i) && cs_get_user_team(i) == team)
			cnt++;
	}
	return cnt;
}

stock CountConnectedBots()
{
	new cnt = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && is_user_bot(i))
			cnt++;
	}
	return cnt;
}

stock CountAliveBots()
{
	new cnt = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_alive(i) && is_user_bot(i))
			cnt++;
	}
	return cnt;
}

stock SyncPlayerWeaponsFromCore(id)
{
	if (!g_bHasCsdm || !is_user_connected(id) || is_user_bot(id))
		return;
	new p = 0, s = 0;
	csdm_get_player_weapons(id, p, s);
	if (0 <= p < sizeof(g_szPrimaryEnts))
		g_iPlayerPrimary[id] = p;
	if (0 <= s < sizeof(g_szSecondaryEnts))
		g_iPlayerSecondary[id] = s;
}

stock GetDesiredBotCount()
{
	if (cvar_exists("amx_bots_paused") && get_cvar_num("amx_bots_paused") > 0)
	{
		g_bBotsKicked = true;
		g_iManualBotOverride = 0;
		return 0;
	}
	if (g_bBotsKicked)
		return 0;
	if (g_iManualBotOverride >= 0)
		return clamp(g_iManualBotOverride, 0, 5);
	return clamp(get_pcvar_num(g_pCvarRetakeBots), 3, 5);
}

public Cmd_RetakeBotAdd(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;

	g_bBotsKicked = false;
	if (cvar_exists("amx_bots_paused"))
		set_cvar_num("amx_bots_paused", 0);

	new cur = (g_iManualBotOverride >= 0) ? g_iManualBotOverride : CountConnectedBots();
	g_iManualBotOverride = min(5, cur + 1);
	ReconcileBots();
	g_flNextBotReconcile = get_gametime() + 0.5;
	if (id > 0 && is_user_connected(id))
		client_print(id, print_chat, "[Retake] Добавлен бот (цель: %d)", g_iManualBotOverride);
	else
		server_print("[Retake] Добавлен бот (цель: %d)", g_iManualBotOverride);
	return PLUGIN_HANDLED;
}

public Cmd_RetakeBotKick(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;

	new cur = (g_iManualBotOverride >= 0) ? g_iManualBotOverride : CountConnectedBots();
	g_iManualBotOverride = max(0, cur - 1);
	if (g_iManualBotOverride <= 0)
	{
		g_iManualBotOverride = 0;
		g_bBotsKicked = true;
		if (cvar_exists("amx_bots_paused"))
			set_cvar_num("amx_bots_paused", 1);
	}
	g_flNextBotReconcile = get_gametime() + 0.5;
	if (id > 0 && is_user_connected(id))
		client_print(id, print_chat, "[Retake] Убран бот (осталось: %d)", g_iManualBotOverride);
	else
		server_print("[Retake] Убран бот (осталось: %d)", g_iManualBotOverride);
	return PLUGIN_HANDLED;
}

public Cmd_RetakeBotKickAll(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;

	g_bBotsKicked = true;
	g_iManualBotOverride = 0;
	if (cvar_exists("amx_bots_paused"))
		set_cvar_num("amx_bots_paused", 1);
	ReconcileBots();
	if (id > 0 && is_user_connected(id))
		client_print(id, print_chat, "[Retake] Все боты убраны");
	else
		server_print("[Retake] Все боты убраны");
	return PLUGIN_HANDLED;
}

stock bool:HasHumanInTeam()
{
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i) || is_user_hltv(i))
			continue;
		new CsTeams:t = cs_get_user_team(i);
		if (t == CS_TEAM_T || t == CS_TEAM_CT)
			return true;
	}
	return false;
}

public Cmd_HookPrimary(id)
{
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (!arg[0])
		return PLUGIN_CONTINUE;
	new p = str_to_num(arg);
	if (0 <= p < sizeof(g_szPrimaryEnts))
	{
		if (1 <= id <= 32)
			g_iPlayerPrimary[id] = p;
		else
		{
			new maxp = get_maxplayers();
			for (new i = 1; i <= maxp; i++)
				g_iPlayerPrimary[i] = p;
		}
	}
	return PLUGIN_CONTINUE;
}

public Cmd_HookSecondary(id)
{
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (!arg[0])
		return PLUGIN_CONTINUE;
	new s = str_to_num(arg);
	if (0 <= s < sizeof(g_szSecondaryEnts))
	{
		if (1 <= id <= 32)
			g_iPlayerSecondary[id] = s;
		else
		{
			new maxp = get_maxplayers();
			for (new i = 1; i <= maxp; i++)
				g_iPlayerSecondary[i] = s;
		}
	}
	return PLUGIN_CONTINUE;
}

public Cmd_HookWeapons(id)
{
	new arg1[8], arg2[8];
	read_argv(1, arg1, charsmax(arg1));
	read_argv(2, arg2, charsmax(arg2));
	if (arg1[0])
	{
		new p = str_to_num(arg1);
		if (0 <= p < sizeof(g_szPrimaryEnts))
		{
			if (1 <= id <= 32)
				g_iPlayerPrimary[id] = p;
			else
			{
				new maxp = get_maxplayers();
				for (new i = 1; i <= maxp; i++)
					g_iPlayerPrimary[i] = p;
			}
		}
	}
	if (arg2[0])
	{
		new s = str_to_num(arg2);
		if (0 <= s < sizeof(g_szSecondaryEnts))
		{
			if (1 <= id <= 32)
				g_iPlayerSecondary[id] = s;
			else
			{
				new maxp = get_maxplayers();
				for (new i = 1; i <= maxp; i++)
					g_iPlayerSecondary[i] = s;
			}
		}
	}
	return PLUGIN_CONTINUE;
}

public Cmd_SetConfig(id)
{
	ApplyConfigCommand();
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetConfig()
{
	ApplyConfigCommand();
	return PLUGIN_HANDLED;
}

stock ApplyConfigCommand()
{
	new arg1[16], arg2[16], arg3[16];
	read_argv(1, arg1, charsmax(arg1));
	read_argv(2, arg2, charsmax(arg2));
	read_argv(3, arg3, charsmax(arg3));

	if (arg1[0])
		set_pcvar_num(g_pCvarRetakeAbilities, clamp(str_to_num(arg1), 0, 1));
	if (arg2[0])
	{
		new prevBots = get_pcvar_num(g_pCvarRetakeBots);
		new bots = clamp(str_to_num(arg2), 3, 5);
		set_pcvar_num(g_pCvarRetakeBots, bots);
		if (bots != prevBots)
		{
			g_bBotsKicked = false;
			g_iManualBotOverride = -1;
			if (cvar_exists("amx_bots_paused"))
				set_cvar_num("amx_bots_paused", 0);
		}
	}
	if (arg3[0] && g_pCvarRetakeC4Time)
		set_pcvar_num(g_pCvarRetakeC4Time, clamp(str_to_num(arg3), 15, 40));

	if (IsModeActive())
	{
		if (g_pCvarAbilitiesEnable)
			set_pcvar_num(g_pCvarAbilitiesEnable, get_pcvar_num(g_pCvarRetakeAbilities) > 0 ? 1 : 0);
		if (get_pcvar_num(g_pCvarRetakeAbilities) == 0)
			server_cmd("amx_reset_abilities_cd 0");
		ReconcileBots();
	}
}

stock bool:IsModeActive()
{
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	return (g_pCvarGameMode && get_pcvar_num(g_pCvarGameMode) == MODE_RETAKE);
}

stock bool:IsEndScreenActive()
{
	return (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0);
}

stock ActivateRetakeMode()
{
	g_bModeActive = true;
	g_iRoundState = RETAKE_IDLE;
	g_iCurrentSite = 1; // flips to 0 (A)
	g_iWins = 0;
	g_iStreak = 0;
	g_flLastGunfireTime = 0.0;
	g_flLastNoiseTime = 0.0;
	g_flLastDeathTime = 0.0;

	if (g_pCvarAbilitiesEnable)
		set_pcvar_num(g_pCvarAbilitiesEnable, get_pcvar_num(g_pCvarRetakeAbilities) > 0 ? 1 : 0);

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

	server_cmd("yb_random_knife_attacks 0");

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i))
			SyncPlayerWeaponsFromCore(i);
	}

	ReconcileBots();
	remove_task(TASK_ROUND_START);
	if (HasHumanInTeam())
		set_task(0.8, "Task_StartRound", TASK_ROUND_START);
}

stock DeactivateRetakeMode()
{
	g_bModeActive = false;
	g_iRoundState = RETAKE_IDLE;
	remove_task(TASK_ROUND_START);
	CleanupBombEntity();
	CancelDefuse(true);

	server_cmd("yb_random_knife_attacks 1");

	for (new i = 1; i <= 32; i++)
	{
		g_bAllowSpawn[i] = false;
		ResetBotTacticalState(i);
	}

	SendRetakeHUD(0);
}

public Task_RetakeThink()
{
	new bool:shouldBeActive = IsModeActive();
	if (shouldBeActive && !g_bModeActive)
	{
		if (get_gametime() < 1.35)
			return;
		ActivateRetakeMode();
		return;
	}
	else if (!shouldBeActive && g_bModeActive)
	{
		DeactivateRetakeMode();
		return;
	}

	if (!g_bModeActive)
		return;

	new Float:curTime = get_gametime();

	if (g_pCvarAbilitiesEnable)
	{
		new wantAb = (get_pcvar_num(g_pCvarRetakeAbilities) > 0) ? 1 : 0;
		if (get_pcvar_num(g_pCvarAbilitiesEnable) != wantAb)
			set_pcvar_num(g_pCvarAbilitiesEnable, wantAb);
	}

	if (curTime >= g_flNextBotReconcile)
	{
		g_flNextBotReconcile = curTime + 1.5;
		ReconcileBots();
	}

	if (g_iRoundState == RETAKE_IDLE)
	{
		if (HasHumanInTeam() && !task_exists(TASK_ROUND_START))
			set_task(0.3, "Task_StartRound", TASK_ROUND_START);
	}
	else if (g_iRoundState == RETAKE_LIVE)
	{
		// C4 beep & glow
		if (curTime >= g_flNextBombBeep)
		{
			new Float:left = g_flBombExplodeTime - curTime;
			new Float:interval = (left <= 5.0) ? 0.35 : ((left <= 10.0) ? 0.65 : 1.0);
			g_flNextBombBeep = curTime + interval;

			if (g_iBombEnt > 0 && pev_valid(g_iBombEnt))
			{
				emit_sound(g_iBombEnt, CHAN_ITEM, "weapons/c4_beep1.wav", 0.75, ATTN_NORM, 0, PITCH_NORM);
				new Float:vPos[3];
				vPos[0] = g_vBombWorldPos[0];
				vPos[1] = g_vBombWorldPos[1];
				vPos[2] = g_vBombWorldPos[2] + 6.0;

				engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
				write_byte(TE_GLOWSPRITE);
				engfunc(EngFunc_WriteCoord, vPos[0]);
				engfunc(EngFunc_WriteCoord, vPos[1]);
				engfunc(EngFunc_WriteCoord, vPos[2]);
				write_short(g_iGlowSprite);
				write_byte(2);
				write_byte(5);
				write_byte(220);
				message_end();
			}
		}

		if (curTime >= g_flBombExplodeTime)
		{
			TriggerBombExplosion();
			return;
		}

		// Run the Tactical Retake AI Director!
		UpdateTacticalDirector(curTime);

		if (curTime - g_flRoundStartTime > 0.6)
		{
			new totalCT = CountTeamMembers(CS_TEAM_CT);
			new totalT = CountTeamMembers(CS_TEAM_T);
			new aliveCT = CountAliveTeam(CS_TEAM_CT);
			new aliveT = CountAliveTeam(CS_TEAM_T);

			if (totalCT > 0 && aliveCT == 0)
			{
				g_iStreak = 0;
				EndRetakeRound(false, (CountHumanPlayers() <= 1) ? "Retake failed" : "Attackers eliminated");
				return;
			}
			if (totalT > 0 && aliveT == 0)
			{
				g_iWins++;
				g_iStreak++;
				EndRetakeRound(true, "All defenders eliminated");
				return;
			}
		}
	}

	SendRetakeHUD(1);
}

public Task_StartRound()
{
	if (!g_bModeActive || !IsModeActive() || IsEndScreenActive())
		return;

	if (!HasHumanInTeam())
	{
		g_iRoundState = RETAKE_IDLE;
		return;
	}

	StartRetakeRound();
}

// =============================================================================
// PLAYBOOK, ROLE & ANTI-MEMORIZATION SPAWN ALLOCATION
// =============================================================================
stock PickNextPlaybook()
{
	new pb = random_num(0, PB_COUNT - 1);
	if (pb == g_iLastPlaybook)
		pb = (pb + random_num(1, PB_COUNT - 1)) % PB_COUNT;
	g_iLastPlaybook = pb;
	return pb;
}

stock AssignRolesForPlaybook(pb, count, roles[])
{
	// Always cap PEEKER <= 1 and LURK <= 1 so the team never rushes as a 5-man pack!
	for (new i = 0; i < count; i++)
		roles[i] = ROLE_SUPPORT;

	switch (pb)
	{
		case PB_BALANCED:
		{
			if (count >= 1) roles[0] = ROLE_ANCHOR;
			if (count >= 2) roles[1] = ROLE_CROSSFIRE;
			if (count >= 3) roles[2] = ROLE_PEEKER;
			if (count >= 4) roles[3] = ROLE_LURK;
			if (count >= 5) roles[4] = ROLE_SUPPORT;
		}
		case PB_CROSSFIRE:
		{
			if (count >= 1) roles[0] = ROLE_ANCHOR;
			if (count >= 2) roles[1] = ROLE_CROSSFIRE;
			if (count >= 3) roles[2] = ROLE_CROSSFIRE;
			if (count >= 4) roles[3] = ROLE_SUPPORT;
			if (count >= 5) roles[4] = ROLE_LURK;
		}
		case PB_TRAP_DELAY:
		{
			if (count >= 1) roles[0] = ROLE_ANCHOR;
			if (count >= 2) roles[1] = ROLE_ANCHOR;
			if (count >= 3) roles[2] = ROLE_CROSSFIRE;
			if (count >= 4) roles[3] = ROLE_LURK;
			if (count >= 5) roles[4] = ROLE_CROSSFIRE;
		}
		case PB_AGGRO_MIX:
		{
			if (count >= 1) roles[0] = ROLE_ANCHOR;
			if (count >= 2) roles[1] = ROLE_PEEKER;
			if (count >= 3) roles[2] = ROLE_CROSSFIRE;
			if (count >= 4) roles[3] = ROLE_SUPPORT;
			if (count >= 5) roles[4] = ROLE_LURK;
		}
		case PB_DYNAMIC_SHIFT:
		{
			if (count >= 1) roles[0] = ROLE_ANCHOR;
			if (count >= 2) roles[1] = ROLE_SUPPORT;
			if (count >= 3) roles[2] = ROLE_CROSSFIRE;
			if (count >= 4) roles[3] = ROLE_SUPPORT;
			if (count >= 5) roles[4] = ROLE_LURK;
		}
	}

	// Shuffle role order across bot slots so the same bot name isn't always stuck in one role
	for (new i = count - 1; i > 0; i--)
	{
		new j = random_num(0, i);
		new tmp = roles[i];
		roles[i] = roles[j];
		roles[j] = tmp;
	}
}

stock RoleToMask(role)
{
	switch (role)
	{
		case ROLE_ANCHOR:    return RM_ANCHOR;
		case ROLE_CROSSFIRE: return RM_CROSSFIRE;
		case ROLE_PEEKER:    return RM_PEEKER;
		case ROLE_LURK:      return RM_LURK;
		case ROLE_SUPPORT:   return RM_SUPPORT;
	}
	return RM_SUPPORT;
}

stock PickBestSpotForRole(site, role, const bool:usedSpot[], const bool:usedZone[], const Float:pickedPos[][3], pickedCnt, bool:allowElevated, bool:preferLosBomb, ignoreSpot)
{
	new cnt = g_iSpotCount[site];
	if (cnt <= 0)
		return -1;

	new rMask = RoleToMask(role);
	new bestIdx = -1;
	new Float:bestScore = -99999.0;

	for (new i = 0; i < cnt; i++)
	{
		if (usedSpot[i] || i == ignoreSpot)
			continue;

		new z = g_iSpotZone[site][i];
		if (!allowElevated && z == ZONE_ELEVATED)
			continue;

		new Float:score = random_float(0.0, 22.0); // fresh randomness every round!

		// Match role affinity strongly
		if (g_iSpotRoles[site][i] & rMask)
			score += 36.0;

		// Strongly spread teammates across DISTINCT zones (e.g. Palace/B-Apts + Site + Back + Flank!)
		if (!usedZone[z])
			score += 32.0;
		else
			score -= 18.0;

		// Boost elevated (Palace / B-Apartments / Balcony) for LURK / CROSSFIRE when not yet covered
		if (z == ZONE_ELEVATED && !usedZone[ZONE_ELEVATED] && (role == ROLE_LURK || role == ROLE_CROSSFIRE || role == ROLE_SUPPORT))
			score += 24.0;

		// Anti-memorization: penalize spots used in the previous 2 rounds!
		if (g_iSpotCooldown[site][i] > 0)
			score -= float(g_iSpotCooldown[site][i]) * 22.0;

		// Bomb sightline preference for anchors / defuse contest
		if (preferLosBomb && g_bSpotLosBomb[site][i])
			score += 24.0;

		// Anti-clump spatial separation from already assigned teammates
		new Float:minD = 9999.0;
		for (new p = 0; p < pickedCnt; p++)
		{
			new Float:d = get_distance_f(g_vSpotPos[site][i], pickedPos[p]);
			if (d < minD) minD = d;
		}
		if (pickedCnt > 0)
		{
			if (minD < 130.0) score -= 85.0;
			else if (minD < 210.0) score -= 30.0;
			else if (minD >= 300.0) score += 10.0;
		}

		if (score > bestScore)
		{
			bestScore = score;
			bestIdx = i;
		}
	}

	if (bestIdx == -1)
	{
		for (new i = 0; i < cnt; i++)
		{
			if (!usedSpot[i])
			{
				bestIdx = i;
				break;
			}
		}
	}
	return bestIdx;
}

stock bool:ComputeMicroJitter(const Float:basePos[3], Float:outPos[3], Float:maxRadius)
{
	// Apply tiny safe offset so player can't memorize the exact prefire pixel,
	// while guaranteeing 4-direction wall padding so bots never spawn rubbing a crate corner!
	outPos[0] = basePos[0];
	outPos[1] = basePos[1];
	outPos[2] = basePos[2] + 16.0;

	new Float:ang = random_float(0.0, 6.2831853);
	new Float:dist = random_float(6.0, maxRadius);
	new Float:cand[3];
	cand[0] = outPos[0] + floatcos(ang, radian) * dist;
	cand[1] = outPos[1] + floatsin(ang, radian) * dist;
	cand[2] = outPos[2];

	new tr = 0;
	engfunc(EngFunc_TraceHull, outPos, cand, IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	if (frac >= 0.96)
	{
		// Verify floor right beneath offset so we never jitter off a ledge/balcony!
		new Float:down[3];
		down[0] = cand[0];
		down[1] = cand[1];
		down[2] = cand[2] - 28.0;
		engfunc(EngFunc_TraceHull, cand, down, IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
		new Float:df;
		get_tr2(tr, TR_flFraction, df);
		if (df < 0.95)
		{
			// Verify 12u clearance in cardinal directions so bot isn't wedged flush on a crate edge
			new bool:roomOk = true;
			new const Float:chkX[] = { 12.0, -12.0, 0.0, 0.0 };
			new const Float:chkY[] = { 0.0, 0.0, 12.0, -12.0 };
			for (new c = 0; c < 4; c++)
			{
				new Float:edgePt[3];
				edgePt[0] = cand[0] + chkX[c];
				edgePt[1] = cand[1] + chkY[c];
				edgePt[2] = cand[2];
				engfunc(EngFunc_TraceHull, cand, edgePt, IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
				new Float:ef;
				get_tr2(tr, TR_flFraction, ef);
				if (ef < 0.90)
				{
					roomOk = false;
					break;
				}
			}
			if (roomOk)
			{
				outPos[0] = cand[0];
				outPos[1] = cand[1];
				outPos[2] = cand[2];
				return true;
			}
		}
	}
	return false;
}

stock StartRetakeRound()
{
	if (IsEndScreenActive())
		return;

	new nextSite = (g_iCurrentSite == 0) ? 1 : 0;
	if (!g_bSiteValid[nextSite])
		nextSite = g_bSiteValid[0] ? 0 : (g_bSiteValid[1] ? 1 : -1);

	if (nextSite == -1)
	{
		g_iRoundState = RETAKE_IDLE;
		client_print(0, print_chat, "[Retake] No bombsite config or func_bomb_target found on this map!");
		return;
	}

	g_iCurrentSite = nextSite;
	g_iRoundState = RETAKE_LIVE;
	g_iPlaybook = PickNextPlaybook();
	g_flRoundStartTime = get_gametime();
	g_flLastGunfireTime = 0.0;
	g_flLastNoiseTime = 0.0;
	g_flLastDeathTime = 0.0;
	g_iTradeResponder = 0;

	// Decay anti-memorization cooldowns from prior rounds
	for (new s = 0; s < g_iSpotCount[nextSite]; s++)
	{
		if (g_iSpotCooldown[nextSite][s] > 0)
			g_iSpotCooldown[nextSite][s]--;
	}

	CancelDefuse(true);
	CleanupBombEntity();
	CleanDroppedEntities();

	if (!g_pCvarAbilitiesRoundReset)
		g_pCvarAbilitiesRoundReset = get_cvar_pointer("amx_abilities_round_reset");
	if (!g_pCvarAbilitiesRoundReset || get_pcvar_num(g_pCvarAbilitiesRoundReset) > 0)
		server_cmd("amx_reset_abilities_cd 0");

	ReconcileBots();

	// Spawn planted C4 first so world bomb coords are exact before initializing bot state
	SpawnPlantedC4(nextSite);

	new atkIdx = 0;
	if (g_iAtkCount[nextSite] > 0)
	{
		atkIdx = g_iAtkNextIdx[nextSite] % g_iAtkCount[nextSite];
		g_iAtkNextIdx[nextSite] = (atkIdx + 1) % g_iAtkCount[nextSite];
	}

	new desiredBots = GetDesiredBotCount();
	new bool:bSoloHuman = (CountHumanPlayers() <= 1);
	new humanT = bSoloHuman ? 0 : CountHumanTeam(CS_TEAM_T);
	new humanCT = bSoloHuman ? 1 : CountHumanTeam(CS_TEAM_CT);
	new CsTeams:botTeam = (!bSoloHuman && humanT > 0 && humanCT == 0) ? CS_TEAM_CT : CS_TEAM_T;
	new maxp = get_maxplayers();

	new bool:usedSpot[MAX_SPOTS];
	new bool:usedZone[ZONE_COUNT];
	new Float:pickedPos[MAX_SPOTS][3];
	new pickedCnt = 0;
	new atkSpawnCursor = atkIdx;

	for (new i = 1; i <= 32; i++)
	{
		g_bDiedThisRound[i] = false;
		ResetBotTacticalState(i);
	}

	// Pass 1: Humans
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
			continue;

		new CsTeams:t = cs_get_user_team(id);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
			continue;

		if (bSoloHuman && t != CS_TEAM_CT)
		{
			cs_set_user_team(id, CS_TEAM_CT);
			t = CS_TEAM_CT;
		}

		if (t == CS_TEAM_T && g_iSpotCount[nextSite] > 0)
		{
			new sIdx = PickBestSpotForRole(nextSite, ROLE_ANCHOR, usedSpot, usedZone, pickedPos, pickedCnt, true, true, -1);
			if (sIdx >= 0)
			{
				usedSpot[sIdx] = true;
				usedZone[g_iSpotZone[nextSite][sIdx]] = true;
				pickedPos[pickedCnt][0] = g_vSpotPos[nextSite][sIdx][0];
				pickedPos[pickedCnt][1] = g_vSpotPos[nextSite][sIdx][1];
				pickedPos[pickedCnt][2] = g_vSpotPos[nextSite][sIdx][2];
				pickedCnt++;
				RespawnAndPlace(id, g_vSpotPos[nextSite][sIdx], g_flSpotYaw[nextSite][sIdx], false);
			}
		}
		else if (g_iAtkCount[nextSite] > 0)
		{
			new aIdx = atkSpawnCursor % g_iAtkCount[nextSite];
			atkSpawnCursor++;
			RespawnAndPlace(id, g_vAtkSpawns[nextSite][aIdx], g_flAtkYaws[nextSite][aIdx], false);
		}
	}

	// Collect bots to assign playbook roles cleanly
	new bots[16], nBots = 0;
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id))
			continue;
		if (cs_get_user_team(id) != botTeam)
			cs_set_user_team(id, botTeam);
		if (nBots < desiredBots && nBots < sizeof(bots))
			bots[nBots++] = id;
		else if (is_user_alive(id))
			user_silentkill(id);
	}

	new roles[16];
	AssignRolesForPlaybook(g_iPlaybook, nBots, roles);

	// Pass 2: Spawn bots with zone diversity + playbook roles + alive FSM timers
	for (new k = 0; k < nBots; k++)
	{
		new id = bots[k];
		if (botTeam == CS_TEAM_T && g_iSpotCount[nextSite] > 0)
		{
			new role = roles[k];
			new sIdx = PickBestSpotForRole(nextSite, role, usedSpot, usedZone, pickedPos, pickedCnt, true, (role == ROLE_ANCHOR), -1);
			if (sIdx < 0)
			{
				user_silentkill(id);
				continue;
			}

			usedSpot[sIdx] = true;
			usedZone[g_iSpotZone[nextSite][sIdx]] = true;
			g_iSpotCooldown[nextSite][sIdx] = 2;
			pickedPos[pickedCnt][0] = g_vSpotPos[nextSite][sIdx][0];
			pickedPos[pickedCnt][1] = g_vSpotPos[nextSite][sIdx][1];
			pickedPos[pickedCnt][2] = g_vSpotPos[nextSite][sIdx][2];
			pickedCnt++;

			new Float:vSpawn[3];
			ComputeMicroJitter(g_vSpotPos[nextSite][sIdx], vSpawn, 18.0);
			vSpawn[2] -= 16.0; // RespawnAndPlace adds +16.0 back

			new Float:yaw = g_flSpotYaw[nextSite][sIdx] + random_float(-8.0, 8.0);
			RespawnAndPlace(id, vSpawn, yaw, true);
			InitDefenderBotState(id, nextSite, sIdx, role, g_flRoundStartTime);

			// Live opening choreography: 2-3 bots immediately start moving on SEPARATE lanes
			// so the bombsite feels alive right away (never 5 frozen AFK statues, never 5-man rush!)
			if (role == ROLE_PEEKER)
			{
				new pSpot = PickRepositionSpot(id, nextSite, false, true, false);
				if (pSpot >= 0)
				{
					g_bBotHasPeeked[id] = true;
					StartPathToSpot(id, nextSite, pSpot, MOVE_PEEK, false, g_flRoundStartTime);
				}
			}
			else if (role == ROLE_LURK)
			{
				new fSpot = PickRepositionSpot(id, nextSite, false, false, true);
				if (fSpot >= 0)
				{
					g_flBotLurkWakeTime[id] = 0.0;
					StartPathToSpot(id, nextSite, fSpot, MOVE_FLANK, true, g_flRoundStartTime);
				}
			}
			else if (role == ROLE_SUPPORT && random_num(1, 100) <= 65)
			{
				new rSpot = PickRepositionSpot(id, nextSite, true, false, true);
				if (rSpot >= 0)
					StartPathToSpot(id, nextSite, rSpot, MOVE_HOLD, false, g_flRoundStartTime);
			}
		}
		else if (botTeam == CS_TEAM_CT && g_iAtkCount[nextSite] > 0)
		{
			new aIdx = atkSpawnCursor % g_iAtkCount[nextSite];
			atkSpawnCursor++;
			RespawnAndPlace(id, g_vAtkSpawns[nextSite][aIdx], g_flAtkYaws[nextSite][aIdx], true);
			InitAttackerBotState(id, nextSite, g_flRoundStartTime);
		}
		else if (is_user_alive(id))
		{
			user_silentkill(id);
		}
	}

	SendRetakeHUD(1);
}

stock InitDefenderBotState(id, site, spotIdx, role, Float:now)
{
	g_iBotRole[id] = role;
	g_iBotSpot[id] = spotIdx;
	g_iBotPrevSpot[id] = spotIdx;
	g_iBotState[id] = BS_HOLD;
	g_iBotMoveIntent[id] = MOVE_HOLD;
	pev(id, pev_origin, g_vBotHoldOrigin[id]);
	pev(id, pev_origin, g_vBotLastPos[id]);
	g_flBotLastMoveTime[id] = now;
	g_flBotWatchYaw[id] = g_flSpotYaw[site][spotIdx] + random_float(-7.0, 7.0);
	g_flBotAltYaw[id] = g_flSpotAltYaw[site][spotIdx] + random_float(-7.0, 7.0);
	g_flBotCurYaw[id] = g_flBotWatchYaw[id];
	g_flBotTargetYaw[id] = g_flBotWatchYaw[id];
	g_bBotUseAltYaw[id] = false;
	g_flBotYawFlipTime[id] = now + random_float(1.8, 3.2);
	g_flBotScanPhase[id] = random_float(0.0, 6.28318);
	g_flBotNextShift[id] = now + random_float(0.6, 1.8);
	g_flBotShiftUntil[id] = 0.0;
	g_flBotShiftDir[id] = (random_num(0, 1) == 0) ? -1.0 : 1.0;
	g_flBotNextCrouch[id] = now + random_float(5.5, 10.5);
	g_flBotCrouchUntil[id] = 0.0;
	g_flBotDefuseReact[id] = random_float(0.35, 0.95);
	g_bBotHasPeeked[id] = false;
	g_bBotWalkPace[id] = false;

	switch (role)
	{
		case ROLE_ANCHOR:
		{
			g_flBotHoldUntil[id] = now + random_float(4.2, 7.2);
			g_flBotLurkWakeTime[id] = 0.0;
		}
		case ROLE_CROSSFIRE:
		{
			g_flBotHoldUntil[id] = now + random_float(2.2, 4.8);
			g_flBotLurkWakeTime[id] = 0.0;
		}
		case ROLE_PEEKER:
		{
			// Info-peeker acts immediately off spawn
			g_flBotHoldUntil[id] = now + random_float(0.1, 0.45);
			g_flBotLurkWakeTime[id] = 0.0;
		}
		case ROLE_LURK:
		{
			// Lurker starts stalking/rotating quickly rather than waiting AFK
			g_flBotHoldUntil[id] = now + random_float(0.9, 2.2);
			g_flBotLurkWakeTime[id] = now + random_float(0.8, 2.2);
		}
		case ROLE_SUPPORT:
		{
			g_flBotHoldUntil[id] = (g_iPlaybook == PB_DYNAMIC_SHIFT) ? (now + random_float(0.3, 1.4)) : (now + random_float(0.8, 2.8));
			g_flBotLurkWakeTime[id] = 0.0;
		}
	}
}

stock InitAttackerBotState(id, site, Float:now)
{
	g_iBotRole[id] = ROLE_PEEKER;
	g_iBotSpot[id] = -1;
	g_iBotPrevSpot[id] = -1;
	g_iBotState[id] = BS_MOVE;
	g_iBotMoveIntent[id] = MOVE_CT_SITE;
	g_bBotWalkPace[id] = false;
	pev(id, pev_origin, g_vBotLastPos[id]);
	g_flBotLastMoveTime[id] = now;
	g_flBotCurYaw[id] = g_flAtkYaws[site][0];
	g_flBotTargetYaw[id] = g_flAtkYaws[site][0];
	StartPathToNode(id, site, 0, g_vBombWorldPos, MOVE_CT_SITE, false, now);
}

stock RespawnAndPlace(id, const Float:vOrigin[3], Float:yaw, bool:isBot)
{
	g_bAllowSpawn[id] = true;
	set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
	set_pdata_int(id, 121, 0, 5);
	set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
	set_pev(id, pev_flags, pev(id, pev_flags) & ~(FL_DUCKING | FL_FROZEN));

	ExecuteHamB(Ham_CS_RoundRespawn, id);
	g_bAllowSpawn[id] = false;

	if (!is_user_alive(id))
		return;

	new Float:vSpawn[3], Float:vAng[3];
	vSpawn[0] = vOrigin[0];
	vSpawn[1] = vOrigin[1];
	vSpawn[2] = vOrigin[2] + 16.0;

	// Ensure player origin is never clipped into floor/crate on any map
	new tr = 0;
	for (new tries = 0; tries < 5; tries++)
	{
		engfunc(EngFunc_TraceHull, vSpawn, vSpawn, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
		if (!get_tr2(tr, TR_StartSolid) && !get_tr2(tr, TR_AllSolid))
			break;
		vSpawn[2] += 4.0;
	}

	vAng[0] = 0.0;
	vAng[1] = yaw;
	vAng[2] = 0.0;

	set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
	set_pev(id, pev_flags, pev(id, pev_flags) & ~(FL_DUCKING | FL_FROZEN));
	set_pev(id, pev_maxspeed, 250.0);
	engfunc(EngFunc_SetOrigin, id, vSpawn);
	set_pev(id, pev_angles, vAng);
	set_pev(id, pev_v_angle, vAng);
	set_pev(id, pev_fixangle, 1);

	EquipRetakeLoadout(id, isBot);
}

stock EquipRetakeLoadout(id, bool:isBot)
{
	if (!is_user_alive(id))
		return;

	strip_user_weapons(id);
	give_item(id, "weapon_knife");
	give_item(id, "item_assaultsuit");
	set_user_health(id, 100);
	cs_set_user_armor(id, 100, CS_ARMOR_VESTHELM);

	new CsTeams:team = cs_get_user_team(id);
	if (isBot)
	{
		cs_set_user_model(id, (team == CS_TEAM_CT) ? "gsg9" : "leet");
		new const botPrim[][] = { "weapon_ak47", "weapon_m4a1", "weapon_mp5navy" };
		new const botSec[][] = { "weapon_glock18", "weapon_deagle" };
		new p = random_num(0, sizeof(botPrim) - 1);
		new s = random_num(0, sizeof(botSec) - 1);
		give_item(id, botPrim[p]);
		give_item(id, botSec[s]);
		new wid = get_weaponid(botPrim[p]);
		if (wid) cs_set_user_bpammo(id, wid, 90);
		wid = get_weaponid(botSec[s]);
		if (wid) cs_set_user_bpammo(id, wid, 35);
		cs_set_user_defuse(id, (team == CS_TEAM_CT) ? 1 : 0);
		engclient_cmd(id, botPrim[p]);
	}
	else
	{
		SyncPlayerWeaponsFromCore(id);

		if (g_pCvarCustomModels && get_pcvar_num(g_pCvarCustomModels) > 0)
			cs_set_user_model(id, (team == CS_TEAM_T) ? "asuka" : "asuka_white");
		else
			cs_set_user_model(id, (team == CS_TEAM_T) ? "leet" : "urban");

		new pIdx = clamp(g_iPlayerPrimary[id], 0, sizeof(g_szPrimaryEnts) - 1);
		new sIdx = clamp(g_iPlayerSecondary[id], 0, sizeof(g_szSecondaryEnts) - 1);
		give_item(id, g_szPrimaryEnts[pIdx]);
		give_item(id, g_szSecondaryEnts[sIdx]);
		new wid = get_weaponid(g_szPrimaryEnts[pIdx]);
		if (wid) cs_set_user_bpammo(id, wid, 90);
		wid = get_weaponid(g_szSecondaryEnts[sIdx]);
		if (wid) cs_set_user_bpammo(id, wid, 100);
		cs_set_user_defuse(id, (team == CS_TEAM_CT) ? 1 : 0);
		engclient_cmd(id, g_szPrimaryEnts[pIdx]);
	}
}

public OnPlayerSpawn_Post(id)
{
	if (!g_bModeActive || IsEndScreenActive() || !is_user_alive(id))
		return;

	set_pev(id, pev_maxspeed, 250.0);
	if (pev(id, pev_flags) & FL_FROZEN)
		set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FROZEN);

	if (!g_bAllowSpawn[id] && is_user_bot(id))
	{
		new desiredBots = GetDesiredBotCount();
		if (desiredBots <= 0)
		{
			user_silentkill(id);
			return;
		}

		new bool:bSoloHuman = (CountHumanPlayers() <= 1);
		new CsTeams:botTeam = (!bSoloHuman && CountHumanTeam(CS_TEAM_T) > 0 && CountHumanTeam(CS_TEAM_CT) == 0) ? CS_TEAM_CT : CS_TEAM_T;
		if (cs_get_user_team(id) != botTeam)
			cs_set_user_team(id, botTeam);

		if (g_iRoundState == RETAKE_LIVE && CountAliveBots() <= desiredBots)
		{
			new s = g_iCurrentSite;
			if (botTeam == CS_TEAM_T && g_iSpotCount[s] > 0)
			{
				new sIdx = random_num(0, g_iSpotCount[s] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				ComputeMicroJitter(g_vSpotPos[s][sIdx], vSpawn, 14.0);
				vAng[0] = 0.0; vAng[1] = g_flSpotYaw[s][sIdx]; vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_v_angle, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, true);
				ResetBotTacticalState(id);
				InitDefenderBotState(id, s, sIdx, ROLE_SUPPORT, get_gametime());
			}
			else if (botTeam == CS_TEAM_CT && g_iAtkCount[s] > 0)
			{
				new aIdx = random_num(0, g_iAtkCount[s] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vAtkSpawns[s][aIdx][0];
				vSpawn[1] = g_vAtkSpawns[s][aIdx][1];
				vSpawn[2] = g_vAtkSpawns[s][aIdx][2] + 16.0;
				vAng[0] = 0.0; vAng[1] = g_flAtkYaws[s][aIdx]; vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_v_angle, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, true);
				ResetBotTacticalState(id);
				InitAttackerBotState(id, s, get_gametime());
			}
			else
			{
				user_silentkill(id);
			}
		}
		else if (g_iRoundState == RETAKE_LIVE)
		{
			user_silentkill(id);
		}
	}
	else if (!g_bAllowSpawn[id] && !is_user_bot(id))
	{
		new CsTeams:t = cs_get_user_team(id);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
			return;
		if (CountHumanPlayers() <= 1 && t != CS_TEAM_CT)
		{
			cs_set_user_team(id, CS_TEAM_CT);
			t = CS_TEAM_CT;
		}
		if (g_iRoundState == RETAKE_LIVE)
		{
			new s = g_iCurrentSite;
			if (t == CS_TEAM_T && g_iSpotCount[s] > 0)
			{
				new sIdx = random_num(0, g_iSpotCount[s] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vSpotPos[s][sIdx][0];
				vSpawn[1] = g_vSpotPos[s][sIdx][1];
				vSpawn[2] = g_vSpotPos[s][sIdx][2] + 16.0;
				vAng[0] = 0.0; vAng[1] = g_flSpotYaw[s][sIdx]; vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, false);
			}
			else if (t == CS_TEAM_CT && g_iAtkCount[s] > 0)
			{
				new aIdx = random_num(0, g_iAtkCount[s] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vAtkSpawns[s][aIdx][0];
				vSpawn[1] = g_vAtkSpawns[s][aIdx][1];
				vSpawn[2] = g_vAtkSpawns[s][aIdx][2] + 16.0;
				vAng[0] = 0.0; vAng[1] = g_flAtkYaws[s][aIdx]; vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, false);
			}
		}
	}
}

public OnPlayerTakeDamage_Post(victim, inflictor, attacker, Float:damage, damagebits)
{
	if (!g_bModeActive || g_iRoundState != RETAKE_LIVE)
		return;
	if (!is_user_alive(victim) || !is_user_bot(victim) || damage <= 0.0)
		return;

	new Float:now = get_gametime();
	g_flBotLastDamageTime[victim] = now;
	if (1 <= attacker <= 32 && attacker != victim && is_user_alive(attacker))
	{
		if (cs_get_user_team(attacker) != cs_get_user_team(victim))
		{
			g_iBotDmgAttacker[victim] = attacker;
			pev(attacker, pev_origin, g_vBotLastSeenPos[victim]);
			g_flBotLastSeenTime[victim] = now;

			new Float:vMy[3], Float:vAt[3];
			pev(victim, pev_origin, vMy);
			pev(attacker, pev_origin, vAt);
			g_flBotAlertYaw[victim] = floatatan2(vAt[1] - vMy[1], vAt[0] - vMy[0], degrees);
			g_flBotAlertUntil[victim] = now + random_float(3.0, 5.0);

			// Immediately yield to YaPB combat AI when taking enemy fire!
			g_iBotState[victim] = BS_ENGAGE;
		}
	}
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
	if (!g_bModeActive || g_iRoundState != RETAKE_LIVE)
		return;

	g_bDiedThisRound[victim] = true;

	// If a bot teammate died, alert nearby bots (callout!) & designate AT MOST 1 trade responder
	if (is_user_bot(victim))
	{
		new Float:now = get_gametime();
		new CsTeams:vTeam = cs_get_user_team(victim);
		pev(victim, pev_origin, g_vLastDeathPos);
		g_flLastDeathTime = now;

		new maxp = get_maxplayers();
		new bestTrader = 0;
		new Float:bestDist = 99999.0;

		for (new b = 1; b <= maxp; b++)
		{
			if (b == victim || !is_user_alive(b) || !is_user_bot(b))
				continue;
			if (cs_get_user_team(b) != vTeam)
				continue;

			new Float:vB[3];
			pev(b, pev_origin, vB);
			new Float:d = get_distance_f(vB, g_vLastDeathPos);

			// Everyone shifts watch angle toward the callout sector and nearby holders re-angle dynamically!
			if (g_iBotState[b] == BS_HOLD)
			{
				g_flBotAlertYaw[b] = floatatan2(g_vLastDeathPos[1] - vB[1], g_vLastDeathPos[0] - vB[0], degrees);
				g_flBotAlertUntil[b] = now + random_float(3.5, 6.0);
				if (d <= 950.0 && g_flBotHoldUntil[b] > now + 1.6)
					g_flBotHoldUntil[b] = now + random_float(0.5, 1.6);
			}

			// Only non-anchor bots within reasonable range can trade/investigate
			if (g_iBotRole[b] != ROLE_ANCHOR && g_iBotState[b] != BS_ENGAGE && g_iBotState[b] != BS_CONTEST_BOMB)
			{
				if (d < bestDist && d <= 900.0)
				{
					bestDist = d;
					bestTrader = b;
				}
			}
		}

		// Designate single delayed trade responder (0.55 - 1.45s human reaction!)
		if (bestTrader > 0 && (g_iTradeResponder <= 0 || !is_user_alive(g_iTradeResponder)))
		{
			g_iTradeResponder = bestTrader;
			g_flTradeTriggerTime = now + random_float(0.55, 1.45);
		}
	}

	g_iBotState[victim] = BS_HOLD;
	if (g_iDefuser == victim)
		CancelDefuse(true);
	if (g_iTradeResponder == victim)
		g_iTradeResponder = 0;

	new totalCT = CountTeamMembers(CS_TEAM_CT);
	new totalT = CountTeamMembers(CS_TEAM_T);
	new aliveCT = CountAliveTeam(CS_TEAM_CT);
	new aliveT = CountAliveTeam(CS_TEAM_T);

	if (totalCT > 0 && aliveCT == 0)
	{
		g_iStreak = 0;
		EndRetakeRound(false, (CountHumanPlayers() <= 1) ? "Retake failed" : "Attackers eliminated");
		return;
	}

	if (totalT > 0 && aliveT == 0)
	{
		g_iWins++;
		g_iStreak++;
		EndRetakeRound(true, "Site cleared!");
		return;
	}

	SendRetakeHUD(1);
}

stock EndRetakeRound(bool:ctWin, const msg[])
{
	if (g_iRoundState != RETAKE_LIVE)
		return;

	g_iRoundState = RETAKE_ROUND_END;
	CancelDefuse(true);
	CleanupBombEntity();

	if (ctWin)
	{
		emit_sound(0, CHAN_STATIC, "buttons/blip2.wav", 0.5, ATTN_NORM, 0, PITCH_NORM);
		client_print(0, print_center, "RETAKE WON! %s (Wins: %d | Streak: %d)", msg, g_iWins, g_iStreak);
	}
	else
	{
		client_print(0, print_center, "RETAKE LOST! %s", msg);
	}

	SendRetakeHUD(1);
	remove_task(TASK_ROUND_START);
	set_task(ROUND_RESET_DELAY, "Task_StartRound", TASK_ROUND_START);
}

stock TriggerBombExplosion()
{
	if (g_iRoundState != RETAKE_LIVE)
		return;

	g_iRoundState = RETAKE_ROUND_END;
	CancelDefuse(true);

	new Float:vPos[3];
	vPos[0] = g_vBombWorldPos[0];
	vPos[1] = g_vBombWorldPos[1];
	vPos[2] = g_vBombWorldPos[2] + 18.0;

	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2]);
	write_short(g_iExplodeSprite);
	write_byte(60);
	write_byte(14);
	write_byte(0);
	message_end();

	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2] + 48.0);
	write_short(g_iExplodeSprite);
	write_byte(45);
	write_byte(16);
	write_byte(0);
	message_end();

	emit_sound(0, CHAN_STATIC, "weapons/c4_explode1.wav", 0.95, ATTN_NONE, 0, PITCH_NORM);

	new inflictor = (g_iBombEnt > 0 && pev_valid(g_iBombEnt)) ? g_iBombEnt : 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i))
			continue;

		new Float:vP[3];
		pev(i, pev_origin, vP);
		new Float:dist = get_distance_f(vP, g_vBombWorldPos);
		if (dist < C4_EXPLODE_RADIUS)
		{
			new Float:falloff = 1.0 - (dist / C4_EXPLODE_RADIUS);
			new Float:dmg = C4_EXPLODE_MAX_DMG * falloff * (0.35 + 0.65 * falloff);
			if (dmg >= 1.0)
				ExecuteHamB(Ham_TakeDamage, i, inflictor, 0, dmg, DMG_BLAST);
		}
	}

	CleanupBombEntity();
	g_iStreak = 0;
	client_print(0, print_center, "RETAKE LOST! Bomb detonated!");
	SendRetakeHUD(1);
	remove_task(TASK_ROUND_START);
	set_task(ROUND_RESET_DELAY, "Task_StartRound", TASK_ROUND_START);
}

stock SpawnPlantedC4(site)
{
	CleanupBombEntity();

	new Float:vStart[3], Float:vEnd[3], Float:vHit[3];
	vStart[0] = g_vPlantPos[site][0];
	vStart[1] = g_vPlantPos[site][1];
	vStart[2] = g_vPlantPos[site][2] + 24.0;
	vEnd[0] = g_vPlantPos[site][0];
	vEnd[1] = g_vPlantPos[site][1];
	vEnd[2] = g_vPlantPos[site][2] - 160.0;

	engfunc(EngFunc_TraceLine, vStart, vEnd, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0)
	{
		get_tr2(0, TR_vecEndPos, vHit);
		g_vBombWorldPos[0] = vHit[0];
		g_vBombWorldPos[1] = vHit[1];
		g_vBombWorldPos[2] = vHit[2] + 1.0;
	}
	else
	{
		g_vBombWorldPos[0] = g_vPlantPos[site][0];
		g_vBombWorldPos[1] = g_vPlantPos[site][1];
		g_vBombWorldPos[2] = g_vPlantPos[site][2];
	}

	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
		return;

	set_pev(ent, pev_classname, "retake_c4");
	engfunc(EngFunc_SetModel, ent, "models/w_c4.mdl");
	set_pev(ent, pev_solid, SOLID_NOT);
	set_pev(ent, pev_movetype, MOVETYPE_NONE);
	engfunc(EngFunc_SetSize, ent, Float:{-4.0, -4.0, 0.0}, Float:{4.0, 4.0, 6.0});
	engfunc(EngFunc_SetOrigin, ent, g_vBombWorldPos);
	engfunc(EngFunc_DropToFloor, ent);

	pev(ent, pev_origin, g_vBombWorldPos);

	new Float:fuse = g_pCvarRetakeC4Time ? floatclamp(get_pcvar_float(g_pCvarRetakeC4Time), 15.0, 40.0) : C4_FUSE_TIME;
	g_iBombEnt = ent;
	g_flBombPlantTime = get_gametime();
	g_flBombExplodeTime = g_flBombPlantTime + fuse;
	g_flNextBombBeep = g_flBombPlantTime + 0.5;
	emit_sound(ent, CHAN_ITEM, "weapons/c4_plant.wav", 0.7, ATTN_NORM, 0, PITCH_NORM);
}

stock CleanupBombEntity()
{
	if (g_iBombEnt > 0 && pev_valid(g_iBombEnt))
		set_pev(g_iBombEnt, pev_flags, pev(g_iBombEnt, pev_flags) | FL_KILLME);
	g_iBombEnt = 0;

	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "retake_c4")) > 0)
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
}

stock CleanDroppedEntities()
{
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "weaponbox")) > 0)
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
}

stock CancelDefuse(bool:clearBar)
{
	if (g_bDefusing && g_iDefuser > 0 && is_user_connected(g_iDefuser))
	{
		if (clearBar)
		{
			message_begin(MSG_ONE_UNRELIABLE, g_msgBarTime, _, g_iDefuser);
			write_short(0);
			message_end();
		}
		if (is_user_alive(g_iDefuser))
			set_pev(g_iDefuser, pev_maxspeed, 250.0);
	}
	g_bDefusing = false;
	g_iDefuser = 0;
}

// =============================================================================
// ANGLE & LINE-OF-SIGHT HELPERS
// =============================================================================
stock Float:NormYawDelta(Float:target, Float:current)
{
	new Float:d = target - current;
	while (d > 180.0) d -= 360.0;
	while (d < -180.0) d += 360.0;
	return d;
}

stock Float:StepYawToward(Float:current, Float:target, Float:maxStep)
{
	new Float:d = NormYawDelta(target, current);
	if (floatabs(d) <= maxStep)
		return target;
	return current + ((d > 0.0) ? maxStep : -maxStep);
}

stock bool:CanBotStandHere(id, const Float:org[3], flags)
{
	new Float:standOrg[3];
	standOrg[0] = org[0];
	standOrg[1] = org[1];
	standOrg[2] = org[2] + ((flags & FL_DUCKING) ? 18.0 : 0.0);

	new tr = 0;
	engfunc(EngFunc_TraceHull, standOrg, standOrg, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
		return false;
	return true;
}

stock bool:BotCanSeeEnemy(bot, &outEnemy, bool:useVisionCone)
{
	outEnemy = 0;
	new Float:vEye[3], Float:vOff[3], Float:vAng[3], Float:vFwd[3];
	pev(bot, pev_origin, vEye);
	pev(bot, pev_view_ofs, vOff);
	vEye[0] += vOff[0]; vEye[1] += vOff[1]; vEye[2] += vOff[2];

	pev(bot, pev_v_angle, vAng);
	angle_vector(vAng, ANGLEVECTOR_FORWARD, vFwd);

	new CsTeams:botTeam = cs_get_user_team(bot);
	new maxp = get_maxplayers();
	new tr = 0;

	for (new i = 1; i <= maxp; i++)
	{
		if (i == bot || !is_user_alive(i) || cs_get_user_team(i) == botTeam)
			continue;

		new Float:vE[3], Float:vEOff[3];
		pev(i, pev_origin, vE);
		pev(i, pev_view_ofs, vEOff);
		new Float:vEHead[3];
		vEHead[0] = vE[0] + vEOff[0];
		vEHead[1] = vE[1] + vEOff[1];
		vEHead[2] = vE[2] + vEOff[2];

		new Float:dx = vEHead[0] - vEye[0];
		new Float:dy = vEHead[1] - vEye[1];
		new Float:dz = vEHead[2] - vEye[2];
		new Float:d = floatsqroot(dx*dx + dy*dy + dz*dz);
		if (d < 1.0)
			continue;

		// Realistic 140-degree peripheral vision cone (ignored within 195u close-quarters sense)
		if (useVisionCone && d > 195.0)
		{
			new Float:dot = (dx*vFwd[0] + dy*vFwd[1] + dz*vFwd[2]) / d;
			if (dot < 0.34)
				continue;
		}

		// Head LOS check
		engfunc(EngFunc_TraceLine, vEye, vEHead, IGNORE_MONSTERS, bot, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac >= 0.96)
		{
			outEnemy = i;
			return true;
		}

		// Chest LOS check (catches peeking torso over boxes/ramps)
		new Float:vEChest[3];
		vEChest[0] = vE[0];
		vEChest[1] = vE[1];
		vEChest[2] = vE[2] + 8.0;
		engfunc(EngFunc_TraceLine, vEye, vEChest, IGNORE_MONSTERS, bot, tr);
		get_tr2(tr, TR_flFraction, frac);
		if (frac >= 0.96)
		{
			outEnemy = i;
			return true;
		}
	}
	return false;
}

stock bool:BotHasLOSToPoint(bot, const Float:vPt[3], Float:zOff)
{
	new Float:vEye[3], Float:vOff[3], Float:vTarget[3];
	pev(bot, pev_origin, vEye);
	pev(bot, pev_view_ofs, vOff);
	vEye[0] += vOff[0]; vEye[1] += vOff[1]; vEye[2] += vOff[2];
	vTarget[0] = vPt[0]; vTarget[1] = vPt[1]; vTarget[2] = vPt[2] + zOff;

	new tr = 0;
	engfunc(EngFunc_TraceLine, vEye, vTarget, IGNORE_MONSTERS, bot, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	return (frac >= 0.94);
}

stock Float:PickBestOpenSightlineYaw(bot, const Float:org[3])
{
	new Float:vEye[3];
	vEye[0] = org[0]; vEye[1] = org[1]; vEye[2] = org[2] + 22.0;

	new Float:bestYaw = 0.0;
	new Float:bestFrac = -1.0;
	new tr = 0;
	for (new k = 0; k < 12; k++)
	{
		new Float:yaw = float(k) * 30.0;
		new Float:rad = yaw * 3.14159265 / 180.0;
		new Float:vEnd[3];
		vEnd[0] = vEye[0] + floatcos(rad) * 520.0;
		vEnd[1] = vEye[1] + floatsin(rad) * 520.0;
		vEnd[2] = vEye[2];
		engfunc(EngFunc_TraceLine, vEye, vEnd, IGNORE_MONSTERS, bot, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac > bestFrac)
		{
			bestFrac = frac;
			bestYaw = yaw;
		}
	}
	return bestYaw;
}

// =============================================================================
// CONGESTION-WEIGHTED DIJKSTRA OVER VERIFIED MULTI-FLOOR NAV GRAPH
// Prevents 5 bots from ever choosing the same doorway or kitchen window!
// =============================================================================
stock FindNearestNavNode(site, const Float:pos[3], bool:strictZ)
{
	new nCnt = g_iNavCount[site];
	if (nCnt <= 0)
		return -1;

	new best = -1;
	new Float:bestScore = 999999.0;
	for (new i = 0; i < nCnt; i++)
	{
		new Float:dz = floatabs(g_vNavPos[site][i][2] - pos[2]);
		if (strictZ && dz > 56.0)
			continue;
		new Float:d = get_distance_f(g_vNavPos[site][i], pos) + dz * 1.5;
		if (d < bestScore)
		{
			bestScore = d;
			best = i;
		}
	}
	if (best == -1 && strictZ)
		return FindNearestNavNode(site, pos, false);
	return best;
}

stock bool:ComputeCongestedPath(bot, site, startNode, goalNode, Float:curTime)
{
	new nCnt = g_iNavCount[site];
	if (nCnt <= 0 || startNode < 0 || startNode >= nCnt || goalNode < 0 || goalNode >= nCnt)
		return false;

	if (startNode == goalNode)
	{
		g_iBotPath[bot][0] = goalNode;
		g_iBotPathLen[bot] = 1;
		g_iBotPathStep[bot] = 0;
		g_iBotGoalNode[bot] = goalNode;
		return true;
	}

	// Build dynamic edge & node crowd map from other alive teammates
	new nodeLoad[MAX_NAV_NODES];
	new bool:chokeInUse = false;
	new CsTeams:myTeam = cs_get_user_team(bot);
	new maxp = get_maxplayers();

	for (new t = 1; t <= maxp; t++)
	{
		if (t == bot || !is_user_alive(t) || !is_user_bot(t))
			continue;
		if (cs_get_user_team(t) != myTeam)
			continue;
		if (g_iBotState[t] == BS_MOVE)
		{
			for (new p = g_iBotPathStep[t]; p < g_iBotPathLen[t]; p++)
			{
				new nid = g_iBotPath[t][p];
				if (0 <= nid < nCnt)
				{
					nodeLoad[nid]++;
					if (g_iNavFlags[site][nid] & NAV_CHOKE)
						chokeInUse = true;
				}
			}
		}
		else if (0 <= g_iBotGoalNode[t] < nCnt)
		{
			nodeLoad[g_iBotGoalNode[t]]++;
		}
	}

	new dist[MAX_NAV_NODES];
	new prev[MAX_NAV_NODES];
	new bool:vis[MAX_NAV_NODES];
	for (new i = 0; i < nCnt; i++)
	{
		dist[i] = INF_COST;
		prev[i] = -1;
		vis[i] = false;
	}
	dist[startNode] = 0;

	new bool:useBlock = (curTime < g_flBotBlockedUntil[bot]);

	for (new iter = 0; iter < nCnt; iter++)
	{
		new u = -1;
		new bestD = INF_COST;
		for (new i = 0; i < nCnt; i++)
		{
			if (!vis[i] && dist[i] < bestD)
			{
				bestD = dist[i];
				u = i;
			}
		}
		if (u == -1 || u == goalNode)
			break;
		vis[u] = true;

		new deg = g_iNavDeg[site][u];
		for (new e = 0; e < deg; e++)
		{
			new v = g_iNavNbr[site][u][e];
			if (vis[v] || v < 0 || v >= nCnt)
				continue;

			new w = g_iNavCost[site][u][e];
			new ef = g_iNavEFlag[site][u][e];

			// Dynamic anti-clump penalty: split teammates across DIFFERENT lanes!
			w += nodeLoad[v] * 420;
			if (ef & EF_CHOKE)
				w += chokeInUse ? 900 : 240;
			if (ef & EF_JUMP)
				w += 85;
			if (useBlock && u == g_iBotBlockedU[bot] && v == g_iBotBlockedV[bot])
				w += 1800;

			// Slight per-bot randomness so two consecutive rotations don't look robotic
			w += random_num(0, 60);

			if (dist[u] + w < dist[v])
			{
				dist[v] = dist[u] + w;
				prev[v] = u;
			}
		}
	}

	if (prev[goalNode] == -1)
		return false;

	// Reconstruct reversed then flip into g_iBotPath
	new rev[MAX_NAV_NODES], rLen = 0;
	new cur = goalNode;
	while (cur != -1 && rLen < MAX_NAV_NODES)
	{
		rev[rLen++] = cur;
		if (cur == startNode)
			break;
		cur = prev[cur];
	}
	if (cur != startNode)
		return false;

	// Trim to MAX_PATH_LEN keeping the final segment
	new startOut = (rLen > MAX_PATH_LEN) ? (rLen - MAX_PATH_LEN) : 0;
	new pLen = 0;
	for (new i = rLen - 1; i >= startOut && pLen < MAX_PATH_LEN; i--)
		g_iBotPath[bot][pLen++] = rev[i];

	g_iBotPathLen[bot] = pLen;
	g_iBotPathStep[bot] = (pLen > 1) ? 1 : 0; // start heading straight to node 1 if already on node 0
	g_iBotGoalNode[bot] = goalNode;
	return (pLen > 0);
}

stock bool:StartPathToNode(bot, site, goalNode, const Float:finalGoal[3], intent, bool:walkPace, Float:curTime)
{
	new Float:vPos[3];
	pev(bot, pev_origin, vPos);
	new startNode = FindNearestNavNode(site, vPos, true);

	g_vBotFinalGoal[bot][0] = finalGoal[0];
	g_vBotFinalGoal[bot][1] = finalGoal[1];
	g_vBotFinalGoal[bot][2] = finalGoal[2];
	g_bBotHasFinalGoal[bot] = true;
	g_iBotMoveIntent[bot] = intent;
	g_bBotWalkPace[bot] = walkPace;
	g_iBotStuckStage[bot] = 0;
	g_flBotLastMoveTime[bot] = curTime;
	g_vBotLastPos[bot][0] = vPos[0];
	g_vBotLastPos[bot][1] = vPos[1];
	g_vBotLastPos[bot][2] = vPos[2];

	if (startNode >= 0 && goalNode >= 0 && ComputeCongestedPath(bot, site, startNode, goalNode, curTime))
	{
		g_iBotState[bot] = BS_MOVE;
		return true;
	}

	// Fallback: direct single-step move if finalGoal is nearby and unobstructed
	if (get_distance_f(vPos, finalGoal) <= 220.0)
	{
		g_iBotPathLen[bot] = 0;
		g_iBotPathStep[bot] = 0;
		g_iBotGoalNode[bot] = -1;
		g_iBotState[bot] = BS_MOVE;
		return true;
	}

	// Cannot find clean route -> hold smart nearby open angle instead of walking into a wall!
	EnterHoldHere(bot, curTime, random_float(4.0, 7.0));
	return false;
}

stock bool:StartPathToSpot(bot, site, spotIdx, intent, bool:walkPace, Float:curTime)
{
	if (spotIdx < 0 || spotIdx >= g_iSpotCount[site])
		return false;

	g_iBotPrevSpot[bot] = g_iBotSpot[bot];
	g_iBotSpot[bot] = spotIdx;
	g_flBotWatchYaw[bot] = g_flSpotYaw[site][spotIdx] + random_float(-7.0, 7.0);
	g_flBotAltYaw[bot] = g_flSpotAltYaw[site][spotIdx] + random_float(-7.0, 7.0);
	return StartPathToNode(bot, site, g_iSpotNav[site][spotIdx], g_vSpotPos[site][spotIdx], intent, walkPace, curTime);
}

stock Float:PickOpenEscapeYaw(bot, const Float:org[3], &Float:outFrac)
{
	new Float:bestYaw = 0.0;
	new Float:bestFrac = -1.0;
	new tr = 0;
	for (new k = 0; k < 8; k++)
	{
		new Float:yaw = float(k) * 45.0;
		new Float:rad = yaw * 3.14159265 / 180.0;
		new Float:vEnd[3];
		vEnd[0] = org[0] + floatcos(rad) * 64.0;
		vEnd[1] = org[1] + floatsin(rad) * 64.0;
		vEnd[2] = org[2] + 2.0;
		engfunc(EngFunc_TraceHull, org, vEnd, IGNORE_MONSTERS, HULL_HUMAN, bot, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac > bestFrac)
		{
			bestFrac = frac;
			bestYaw = yaw;
		}
	}
	outFrac = bestFrac;
	return bestYaw;
}

stock EnterHoldHere(bot, Float:curTime, Float:holdDur)
{
	g_iBotState[bot] = BS_HOLD;
	g_iBotMoveIntent[bot] = MOVE_HOLD;
	g_iBotPathLen[bot] = 0;
	g_bBotHasFinalGoal[bot] = false;
	g_bBotWalkPace[bot] = false;
	pev(bot, pev_origin, g_vBotHoldOrigin[bot]);
	new Float:yaw = PickBestOpenSightlineYaw(bot, g_vBotHoldOrigin[bot]);
	g_flBotWatchYaw[bot] = yaw;
	g_flBotAltYaw[bot] = yaw + ((random_num(0, 1) == 0) ? 45.0 : -45.0);
	g_flBotYawFlipTime[bot] = curTime + random_float(1.6, 3.0);
	g_flBotNextShift[bot] = curTime + random_float(0.8, 1.9);
	g_flBotNextCrouch[bot] = curTime + random_float(6.0, 11.0);
	g_flBotHoldUntil[bot] = curTime + holdDur;
}

stock PickRepositionSpot(bot, site, bool:preferBombLos, bool:preferAggro, bool:avoidAggro)
{
	new bool:usedSpot[MAX_SPOTS];
	new bool:usedZone[ZONE_COUNT];
	new Float:pickedPos[MAX_SPOTS][3];
	new pickedCnt = 0;

	new maxp = get_maxplayers();
	for (new t = 1; t <= maxp; t++)
	{
		if (t == bot || !is_user_alive(t) || !is_user_bot(t))
			continue;
		if (cs_get_user_team(t) != cs_get_user_team(bot))
			continue;
		new sp = g_iBotSpot[t];
		if (0 <= sp < g_iSpotCount[site])
		{
			usedSpot[sp] = true;
			usedZone[g_iSpotZone[site][sp]] = true;
		}
		if (pickedCnt < MAX_SPOTS)
		{
			pev(t, pev_origin, pickedPos[pickedCnt]);
			pickedCnt++;
		}
	}

	new cnt = g_iSpotCount[site];
	new best = -1;
	new Float:bestScore = -99999.0;
	new Float:vMy[3];
	pev(bot, pev_origin, vMy);

	for (new i = 0; i < cnt; i++)
	{
		if (usedSpot[i] || i == g_iBotSpot[bot] || i == g_iBotPrevSpot[bot])
			continue;

		new z = g_iSpotZone[site][i];
		if (avoidAggro && z == ZONE_AGGRO)
			continue;

		new Float:score = random_float(0.0, 26.0);
		if (preferAggro && z == ZONE_AGGRO)
			score += 55.0;
		if (preferBombLos && g_bSpotLosBomb[site][i])
			score += 38.0;
		if (!usedZone[z])
			score += 24.0;
		else
			score -= 14.0;

		// Prefer reachable reasonable rotation distance (180..720u)
		new Float:d = get_distance_f(vMy, g_vSpotPos[site][i]);
		if (d < 140.0) score -= 20.0;
		else if (d <= 650.0) score += 16.0;
		else score -= (d - 650.0) * 0.04;

		if (score > bestScore)
		{
			bestScore = score;
			best = i;
		}
	}

	if (best == -1)
		best = PickBestSpotForRole(site, g_iBotRole[bot], usedSpot, usedZone, pickedPos, pickedCnt, true, preferBombLos, g_iBotSpot[bot]);
	return best;
}

stock PickNearestNodeToPoint(site, const Float:pt[3], bool:requireBombLos)
{
	new nCnt = g_iNavCount[site];
	new best = -1;
	new Float:bestD = 999999.0;
	for (new i = 0; i < nCnt; i++)
	{
		new Float:d = get_distance_f(g_vNavPos[site][i], pt);
		if (requireBombLos)
		{
			new Float:vA[3], Float:vB[3];
			vA[0] = g_vNavPos[site][i][0]; vA[1] = g_vNavPos[site][i][1]; vA[2] = g_vNavPos[site][i][2] + 34.0;
			vB[0] = g_vBombWorldPos[0]; vB[1] = g_vBombWorldPos[1]; vB[2] = g_vBombWorldPos[2] + 16.0;
			engfunc(EngFunc_TraceLine, vA, vB, IGNORE_MONSTERS, 0, 0);
			new Float:frac;
			get_tr2(0, TR_flFraction, frac);
			if (frac < 0.94)
				continue;
		}
		if (d < bestD)
		{
			bestD = d;
			best = i;
		}
	}
	return best;
}

// =============================================================================
// TACTICAL RETAKE DIRECTOR (0.15s tick)
// =============================================================================
stock UpdateTacticalDirector(Float:curTime)
{
	new site = g_iCurrentSite;
	new Float:bombLeft = g_flBombExplodeTime - curTime;
	new maxp = get_maxplayers();

	// Wake up designated trade responder when reaction delay elapses
	if (g_iTradeResponder > 0)
	{
		if (!is_user_alive(g_iTradeResponder))
			g_iTradeResponder = 0;
		else if (curTime >= g_flTradeTriggerTime)
		{
			new trBot = g_iTradeResponder;
			g_iTradeResponder = 0;
			if (g_iBotState[trBot] != BS_ENGAGE && g_iBotState[trBot] != BS_CONTEST_BOMB)
			{
				new tgtNode = PickNearestNodeToPoint(site, g_vLastDeathPos, false);
				if (tgtNode >= 0)
				{
					StartPathToNode(trBot, site, tgtNode, g_vNavPos[site][tgtNode], MOVE_TRADE, false, curTime);
				}
			}
		}
	}

	// If gunfire happened recently, let 1 nearby bot trade/investigate AND shift a 2nd bot to crossfire!
	if (g_flLastGunfireTime > 0.0 && (curTime - g_flLastGunfireTime) <= 5.0 && g_iTradeResponder == 0)
	{
		new movingTraders = 0;
		for (new b = 1; b <= maxp; b++)
		{
			if (is_user_alive(b) && is_user_bot(b) && g_iBotState[b] == BS_MOVE && g_iBotMoveIntent[b] == MOVE_TRADE)
				movingTraders++;
		}
		if (movingTraders < 2)
		{
			new bestInv = 0;
			new Float:bestD = 1200.0;
			for (new b = 1; b <= maxp; b++)
			{
				if (!is_user_alive(b) || !is_user_bot(b) || cs_get_user_team(b) != CS_TEAM_T)
					continue;
				if (g_iBotState[b] != BS_HOLD)
					continue;
				new Float:vB[3];
				pev(b, pev_origin, vB);
				new Float:d = get_distance_f(vB, g_vLastGunfirePos);
				if (d < bestD && d > 220.0)
				{
					bestD = d;
					bestInv = b;
				}
			}
			if (bestInv > 0)
			{
				g_iTradeResponder = bestInv;
				g_flTradeTriggerTime = curTime + random_float(0.35, 0.95);
			}
		}
	}

	// Update every alive bot
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_alive(id) || !is_user_bot(id))
			continue;

		new Float:vPos[3];
		pev(id, pev_origin, vPos);
		new CsTeams:team = cs_get_user_team(id);

		// Check direct visual contact (140 deg cone or <= 195u close sense)
		new enemy = 0;
		if (BotCanSeeEnemy(id, enemy, (g_iBotState[id] != BS_ENGAGE)))
		{
			g_flBotLastSeenTime[id] = curTime;
			pev(enemy, pev_origin, g_vBotLastSeenPos[id]);
			g_iBotState[id] = BS_ENGAGE;
			continue;
		}

		// Handle CT bots (multi-human T side support!)
		if (team == CS_TEAM_CT)
		{
			UpdateCTBotDirector(id, site, vPos, bombLeft, curTime);
			continue;
		}

		// 1. Exiting ENGAGE cleanly once LOS is broken (NO cross-map chase into CT spawn!)
		if (g_iBotState[id] == BS_ENGAGE)
		{
			new Float:noLosDur = curTime - g_flBotLastSeenTime[id];
			if (noLosDur >= 1.55)
			{
				// Brief controlled check for PEEKER only (max 1 bot, healthy); everyone else holds or repositions!
				if (g_iBotRole[id] == ROLE_PEEKER && !g_bBotHasPeeked[id] && get_user_health(id) > 35 && noLosDur < 2.2)
				{
					g_bBotHasPeeked[id] = true;
					new nodeNear = PickNearestNodeToPoint(site, g_vBotLastSeenPos[id], false);
					if (nodeNear >= 0 && StartPathToNode(id, site, nodeNear, g_vBotLastSeenPos[id], MOVE_PEEK, false, curTime))
						continue;
				}

				// Reposition ~50% of the time so the player can't blindly prefire the exact same pixel!
				if (g_iBotRole[id] != ROLE_ANCHOR && random_num(1, 100) <= 55)
				{
					new nextSp = PickRepositionSpot(id, site, (bombLeft <= 10.0), false, true);
					if (nextSp >= 0 && StartPathToSpot(id, site, nextSp, MOVE_FALLBACK, false, curTime))
						continue;
				}

				// Hold the corner where the enemy vanished!
				EnterHoldHere(id, curTime, random_float(3.0, 5.5));
				g_flBotWatchYaw[id] = floatatan2(g_vBotLastSeenPos[id][1] - vPos[1], g_vBotLastSeenPos[id][0] - vPos[0], degrees);
				g_flBotTargetYaw[id] = g_flBotWatchYaw[id];
			}
			continue;
		}

		// 2. Defuse contest (staggered reaction + fake-defuse bait realism!)
		if (g_bDefusing)
		{
			if (curTime >= g_flDefuseStart + g_flBotDefuseReact[id])
			{
				g_flBotFakeHoldUntil[id] = curTime + random_float(1.6, 2.6);
				if (BotHasLOSToPoint(id, g_vBombWorldPos, 18.0))
				{
					g_iBotState[id] = BS_CONTEST_BOMB;
					g_flBotWatchYaw[id] = floatatan2(g_vBombWorldPos[1] - vPos[1], g_vBombWorldPos[0] - vPos[0], degrees);
					g_flBotTargetYaw[id] = g_flBotWatchYaw[id];
					continue;
				}
				else if (g_iBotState[id] != BS_MOVE || g_iBotMoveIntent[id] != MOVE_CONTEST)
				{
					new cSpot = PickRepositionSpot(id, site, true, false, true);
					if (cSpot >= 0 && g_bSpotLosBomb[site][cSpot])
						StartPathToSpot(id, site, cSpot, MOVE_CONTEST, false, curTime);
					else
					{
						new cNode = PickNearestNodeToPoint(site, g_vBombWorldPos, true);
						if (cNode < 0) cNode = 0;
						StartPathToNode(id, site, cNode, g_vBombWorldPos, MOVE_CONTEST, false, curTime);
					}
					continue;
				}
			}
		}
		else if (g_iBotState[id] == BS_CONTEST_BOMB && curTime >= g_flBotFakeHoldUntil[id])
		{
			// Fake-defuse hold expired -> resume smart holding/angle check
			EnterHoldHere(id, curTime, random_float(4.0, 8.0));
		}

		// 3. Sound reaction (respects silent walking — only gunfire or running speed > 158!)
		if (g_iBotState[id] == BS_HOLD)
		{
			if (g_flLastGunfireTime > 0.0 && (curTime - g_flLastGunfireTime) <= 2.8 && get_distance_f(vPos, g_vLastGunfirePos) <= 1400.0)
			{
				if (curTime >= g_flBotAlertUntil[id] - 2.0)
				{
					g_flBotAlertYaw[id] = floatatan2(g_vLastGunfirePos[1] - vPos[1], g_vLastGunfirePos[0] - vPos[0], degrees);
					g_flBotAlertUntil[id] = curTime + random_float(2.8, 4.5);
					// Wake up nearby holding bots to shift angles / peek actively!
					if (g_flBotHoldUntil[id] > curTime + 1.4)
						g_flBotHoldUntil[id] = curTime + random_float(0.6, 1.4);
				}
			}
			else if (g_flLastNoiseTime > 0.0 && (curTime - g_flLastNoiseTime) <= 1.2 && get_distance_f(vPos, g_vLastNoisePos) <= 650.0)
			{
				g_flBotAlertYaw[id] = floatatan2(g_vLastNoisePos[1] - vPos[1], g_vLastNoisePos[0] - vPos[0], degrees);
				g_flBotAlertUntil[id] = curTime + random_float(2.2, 3.6);
				if (g_iBotRole[id] != ROLE_ANCHOR && g_flBotHoldUntil[id] > curTime + 1.8)
					g_flBotHoldUntil[id] = curTime + random_float(0.8, 1.8);
			}
		}

		// 4. Active role-based transitions during BS_HOLD (alive CS rotations, NO AFK statues!)
		if (g_iBotState[id] == BS_HOLD && !g_bDefusing)
		{
			// Lurker creeps quietly along alternate flank/elevated routes
			if (g_iBotRole[id] == ROLE_LURK && g_flBotLurkWakeTime[id] > 0.0)
			{
				new bool:wake = (curTime >= g_flBotLurkWakeTime[id]) ||
				                (g_flLastDeathTime > 0.0 && curTime - g_flLastDeathTime < 3.0) ||
				                (bombLeft <= 15.0);
				if (wake)
				{
					g_flBotLurkWakeTime[id] = 0.0;
					new fSpot = PickRepositionSpot(id, site, (bombLeft <= 12.0), false, true);
					if (fSpot >= 0)
					{
						StartPathToSpot(id, site, fSpot, MOVE_FLANK, true, curTime);
						continue;
					}
				}
			}

			// Info-peeker steps out early to gather info, then rotates cleanly
			if (g_iBotRole[id] == ROLE_PEEKER && !g_bBotHasPeeked[id] && curTime >= g_flBotHoldUntil[id])
			{
				g_bBotHasPeeked[id] = true;
				new pSpot = PickRepositionSpot(id, site, false, true, false);
				if (pSpot >= 0 && StartPathToSpot(id, site, pSpot, MOVE_PEEK, false, curTime))
					continue;
			}

			// Dynamic rotation cadence: bots actively cycle between separate cover spots!
			if (curTime >= g_flBotHoldUntil[id])
			{
				new bool:wantMove = (g_iBotRole[id] != ROLE_ANCHOR) || (random_num(1, 100) <= 80);
				if (wantMove)
				{
					new bool:walkRotate = (g_iBotRole[id] == ROLE_LURK && bombLeft > 11.0);
					new rSpot = PickRepositionSpot(id, site, (g_iBotRole[id] == ROLE_ANCHOR || bombLeft <= 11.0), (g_iBotRole[id] == ROLE_PEEKER && random_num(0, 1) == 0), (g_iBotRole[id] == ROLE_ANCHOR));
					if (rSpot >= 0 && StartPathToSpot(id, site, rSpot, walkRotate ? MOVE_FLANK : MOVE_HOLD, walkRotate, curTime))
						continue;
				}
				g_flBotHoldUntil[id] = curTime + random_float(3.0, 5.2);
			}
		}

		// 5. Track movement & upgraded 3-tier unstuck recovery for BS_MOVE
		if (g_iBotState[id] == BS_MOVE)
		{
			if (get_distance_f(vPos, g_vBotLastPos[id]) >= 18.0)
			{
				g_vBotLastPos[id][0] = vPos[0];
				g_vBotLastPos[id][1] = vPos[1];
				g_vBotLastPos[id][2] = vPos[2];
				g_flBotLastMoveTime[id] = curTime;
				g_iBotStuckStage[id] = 0;
			}
			else
			{
				new Float:stuckDur = curTime - g_flBotLastMoveTime[id];
				if (stuckDur >= 2.1)
				{
					// Tier 3: slide out toward the WIDEST open direction & reroute to a brand new spot
					// instead of freezing glued to a crate corner!
					new Float:openFrac = 0.0;
					new Float:escYaw = PickOpenEscapeYaw(id, vPos, openFrac);
					if (openFrac >= 0.45)
					{
						new Float:radE = escYaw * 3.14159265 / 180.0;
						new Float:pushDist = floatmin(40.0, openFrac * 48.0);
						new Float:vEsc[3];
						vEsc[0] = vPos[0] + floatcos(radE, radian) * pushDist;
						vEsc[1] = vPos[1] + floatsin(radE, radian) * pushDist;
						vEsc[2] = vPos[2] + 4.0;
						new trE = 0;
						engfunc(EngFunc_TraceHull, vPos, vEsc, IGNORE_MONSTERS, HULL_HUMAN, id, trE);
						if (!get_tr2(trE, TR_StartSolid) && !get_tr2(trE, TR_AllSolid))
						{
							new Float:vOut[3];
							get_tr2(trE, TR_vecEndPos, vOut);
							engfunc(EngFunc_SetOrigin, id, vOut);
							vPos[0] = vOut[0]; vPos[1] = vOut[1]; vPos[2] = vOut[2];
						}
					}

					new altSp = PickRepositionSpot(id, site, (bombLeft <= 11.0), false, true);
					if (altSp >= 0 && altSp != g_iBotSpot[id])
					{
						g_flBotRerouteAfter[id] = curTime + 2.0;
						StartPathToSpot(id, site, altSp, MOVE_HOLD, false, curTime);
					}
					else
					{
						EnterHoldHere(id, curTime, random_float(2.0, 3.4));
					}
				}
				else if (stuckDur >= 1.15 && g_iBotStuckStage[id] < 2 && curTime >= g_flBotRerouteAfter[id])
				{
					// Tier 2: blacklist blocked edge (including step==0!) and pick alternate route/spot!
					g_iBotStuckStage[id] = 2;
					g_flBotRerouteAfter[id] = curTime + 2.2;
					new curN = FindNearestNavNode(site, vPos, true);
					if (g_iBotPathStep[id] < g_iBotPathLen[id])
					{
						new uBlk = (g_iBotPathStep[id] > 0) ? g_iBotPath[id][g_iBotPathStep[id] - 1] : curN;
						g_iBotBlockedU[id] = uBlk;
						g_iBotBlockedV[id] = g_iBotPath[id][g_iBotPathStep[id]];
						g_flBotBlockedUntil[id] = curTime + 10.0;
					}
					if (!ComputeCongestedPath(id, site, curN, g_iBotGoalNode[id], curTime))
					{
						new altSp = PickRepositionSpot(id, site, false, false, true);
						if (altSp >= 0 && altSp != g_iBotSpot[id])
							StartPathToSpot(id, site, altSp, MOVE_HOLD, false, curTime);
						else
							EnterHoldHere(id, curTime, random_float(2.0, 3.5));
					}
				}
				else if (stuckDur >= 0.55 && g_iBotStuckStage[id] < 1)
				{
					// Tier 1: dodge STRICTLY toward whichever side (+90 vs -90) is more open!
					g_iBotStuckStage[id] = 1;
					g_flBotDodgeUntil[id] = curTime + 0.50;
					new Float:radL = (g_flBotCurYaw[id] + 90.0) * 3.14159265 / 180.0;
					new Float:radR = (g_flBotCurYaw[id] - 90.0) * 3.14159265 / 180.0;
					new Float:vL[3], Float:vR[3];
					vL[0] = vPos[0] + floatcos(radL, radian) * 48.0;
					vL[1] = vPos[1] + floatsin(radL, radian) * 48.0;
					vL[2] = vPos[2] + 2.0;
					vR[0] = vPos[0] + floatcos(radR, radian) * 48.0;
					vR[1] = vPos[1] + floatsin(radR, radian) * 48.0;
					vR[2] = vPos[2] + 2.0;
					new trS = 0;
					new Float:fL, Float:fR;
					engfunc(EngFunc_TraceHull, vPos, vL, 0, HULL_HUMAN, id, trS);
					get_tr2(trS, TR_flFraction, fL);
					engfunc(EngFunc_TraceHull, vPos, vR, 0, HULL_HUMAN, id, trS);
					get_tr2(trS, TR_flFraction, fR);
					// GoldSrc sidemove: negative = LEFT, positive = RIGHT
					g_flBotDodgeSide[id] = (fL >= fR) ? -220.0 : 220.0;
				}
			}
		}
	}
}

stock UpdateCTBotDirector(id, site, const Float:vPos[3], Float:bombLeft, Float:curTime)
{
	if (g_iBotState[id] == BS_ENGAGE)
	{
		if (curTime - g_flBotLastSeenTime[id] >= 1.5)
		{
			StartPathToNode(id, site, 0, g_vBombWorldPos, MOVE_CT_SITE, false, curTime);
		}
		return;
	}

	new Float:dBomb = get_distance_f(vPos, g_vBombWorldPos);
	new aliveT = CountAliveTeam(CS_TEAM_T);

	// Defuse when site clear or low fuse time
	if (dBomb <= C4_DEFUSE_DIST - 8.0 && (aliveT == 0 || bombLeft <= 8.5))
	{
		g_iBotState[id] = BS_CT_DEFUSE;
		return;
	}

	if (g_iBotState[id] != BS_MOVE)
	{
		StartPathToNode(id, site, 0, g_vBombWorldPos, MOVE_CT_SITE, (dBomb < 600.0 && aliveT > 0 && bombLeft > 11.0), curTime);
	}
}

// =============================================================================
// FM_CmdStart: HUMAN DEFUSE + NOISE TRACKING + TACTICAL BOT STEERING
// =============================================================================
public Fwd_CmdStart(id, uc_handle, seed)
{
	if (!g_bModeActive || g_iRoundState != RETAKE_LIVE || !is_user_alive(id))
		return FMRES_IGNORED;

	new Float:curTime = get_gametime();
	new buttons = get_uc(uc_handle, UC_Buttons);

	// 1. Human: sound tracking + C4 defuse
	if (!is_user_bot(id))
	{
		if (cs_get_user_team(id) != CS_TEAM_CT)
			return FMRES_IGNORED;

		if (buttons & IN_ATTACK)
		{
			pev(id, pev_origin, g_vLastGunfirePos);
			g_flLastGunfireTime = curTime;
		}
		else if (pev(id, pev_flags) & FL_ONGROUND)
		{
			new Float:vel[3];
			pev(id, pev_velocity, vel);
			new Float:spd = floatsqroot(vel[0]*vel[0] + vel[1]*vel[1]);
			// Running footsteps make noise; silent shift-walking (<= 145) sneaks cleanly!
			if (spd > 158.0)
			{
				pev(id, pev_origin, g_vLastNoisePos);
				g_flLastNoiseTime = curTime;
			}
		}

		new Float:vPos[3];
		pev(id, pev_origin, vPos);
		new Float:dist = get_distance_f(vPos, g_vBombWorldPos);

		if ((buttons & IN_USE) && dist <= C4_DEFUSE_DIST)
		{
			if (!g_bDefusing)
			{
				g_bDefusing = true;
				g_iDefuser = id;
				g_flDefuseStart = curTime;

				message_begin(MSG_ONE, g_msgBarTime, _, id);
				write_short(floatround(C4_DEFUSE_TIME));
				message_end();

				emit_sound(id, CHAN_ITEM, "weapons/c4_disarm.wav", 0.75, ATTN_NORM, 0, PITCH_NORM);
			}

			if (g_iDefuser == id)
			{
				set_uc(uc_handle, UC_ForwardMove, 0.0);
				set_uc(uc_handle, UC_SideMove, 0.0);
				set_pev(id, pev_maxspeed, 1.0);

				if (curTime - g_flDefuseStart >= C4_DEFUSE_TIME)
				{
					CancelDefuse(true);
					emit_sound(0, CHAN_STATIC, "weapons/c4_disarmed.wav", 0.85, ATTN_NORM, 0, PITCH_NORM);
					g_iWins++;
					g_iStreak++;
					EndRetakeRound(true, "Bomb has been defused!");
				}
			}
		}
		else if (g_bDefusing && g_iDefuser == id)
		{
			CancelDefuse(true);
		}
		return FMRES_IGNORED;
	}

	// 2. Bots: full native YaPB control when engaging in combat!
	new dtValid = (g_flBotLastCmdTime[id] > 0.0);
	new Float:dt = dtValid ? floatclamp(curTime - g_flBotLastCmdTime[id], 0.004, 0.05) : 0.015;
	g_flBotLastCmdTime[id] = curTime;

	if (g_iBotState[id] == BS_ENGAGE)
		return FMRES_IGNORED;

	// Instant reflex check on enemy LOS right in CmdStart so bots never ignore a peeking player!
	new enemy = 0;
	if (BotCanSeeEnemy(id, enemy, true))
	{
		g_flBotLastSeenTime[id] = curTime;
		pev(enemy, pev_origin, g_vBotLastSeenPos[id]);
		g_iBotState[id] = BS_ENGAGE;
		return FMRES_IGNORED;
	}

	if (g_iBotState[id] == BS_CT_DEFUSE)
	{
		new Float:vPos[3];
		pev(id, pev_origin, vPos);
		new Float:yaw = floatatan2(g_vBombWorldPos[1] - vPos[1], g_vBombWorldPos[0] - vPos[0], degrees);
		g_flBotCurYaw[id] = StepYawToward(g_flBotCurYaw[id], yaw, 280.0 * dt);
		new Float:ang[3]; ang[0] = 20.0; ang[1] = g_flBotCurYaw[id]; ang[2] = 0.0;
		set_uc(uc_handle, UC_ViewAngles, ang);
		set_uc(uc_handle, UC_ForwardMove, 0.0);
		set_uc(uc_handle, UC_SideMove, 0.0);
		set_uc(uc_handle, UC_Buttons, (buttons & ~(IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT)) | IN_USE | IN_DUCK);
		return FMRES_HANDLED;
	}

	// Ensure `angle_vector` and `BotCanSeeEnemy` work even if plugin executes before player aims:
	if (g_iBotState[id] == BS_HOLD || g_iBotState[id] == BS_CONTEST_BOMB)
	{
		ExecHoldCmdStart(id, uc_handle, buttons, curTime, dt);
		return FMRES_HANDLED;
	}

	if (g_iBotState[id] == BS_MOVE)
	{
		ExecMoveCmdStart(id, uc_handle, buttons, curTime, dt);
		return FMRES_HANDLED;
	}

	return FMRES_IGNORED;
}

stock ExecHoldCmdStart(id, uc_handle, buttons, Float:curTime, Float:dt)
{
	new Float:vPos[3];
	pev(id, pev_origin, vPos);
	new flags = pev(id, pev_flags);
	new site = g_iCurrentSite;

	// Choose active watch yaw (alert callout > alternate angle > primary watch yaw)
	new Float:baseYaw;
	// Alive human sweeping & angle flipping
	if (curTime >= g_flBotYawFlipTime[id])
	{
		g_bBotUseAltYaw[id] = !g_bBotUseAltYaw[id];
		g_flBotYawFlipTime[id] = curTime + random_float(1.8, 3.3);
	}
	if (curTime < g_flBotAlertUntil[id])
		baseYaw = g_flBotAlertYaw[id];
	else
		baseYaw = g_bBotUseAltYaw[id] ? g_flBotAltYaw[id] : g_flBotWatchYaw[id];

	// Alive subtle scan (+/- 15 deg) so bots look like human hands actively clearing corners
	new Float:scan = floatsin(curTime * 1.45 + g_flBotScanPhase[id], radian) * 15.0;
	new Float:targetYaw = baseYaw + scan;
	g_flBotCurYaw[id] = StepYawToward(g_flBotCurYaw[id], targetYaw, 215.0 * dt);

	new Float:vNewAng[3];
	vNewAng[0] = 0.0;
	vNewAng[1] = g_flBotCurYaw[id];
	vNewAng[2] = 0.0;
	set_uc(uc_handle, UC_ViewAngles, vNewAng);

	// Frequent visible shoulder/jiggle-peek around cover spot (verified clear by TraceHull!)
	new Float:fwdMove = 0.0;
	new Float:sideMove = 0.0;
	if (curTime >= g_flBotNextShift[id] && g_iBotState[id] == BS_HOLD)
	{
		g_flBotNextShift[id] = curTime + random_float(1.6, 3.1);
		g_flBotShiftUntil[id] = curTime + random_float(0.38, 0.72);
		g_flBotShiftDir[id] = (random_num(0, 1) == 0) ? -1.0 : 1.0;
	}

	if (curTime < g_flBotShiftUntil[id])
	{
		// GoldSrc: +sidemove moves RIGHT (yaw - 90), -sidemove moves LEFT (yaw + 90)
		new Float:radR = (g_flBotCurYaw[id] - 90.0) * 3.14159265 / 180.0;
		new Float:dirX = floatcos(radR) * g_flBotShiftDir[id];
		new Float:dirY = floatsin(radR) * g_flBotShiftDir[id];
		new Float:vTest[3];
		vTest[0] = vPos[0] + dirX * 44.0;
		vTest[1] = vPos[1] + dirY * 44.0;
		vTest[2] = vPos[2];

		new tr = 0;
		engfunc(EngFunc_TraceHull, vPos, vTest, 0, HULL_HUMAN, id, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac >= 0.88)
		{
			sideMove = g_flBotShiftDir[id] * 185.0;
		}
		else
		{
			// Try the opposite shoulder direction immediately instead of freezing!
			g_flBotShiftDir[id] = -g_flBotShiftDir[id];
			vTest[0] = vPos[0] - dirX * 44.0;
			vTest[1] = vPos[1] - dirY * 44.0;
			engfunc(EngFunc_TraceHull, vPos, vTest, 0, HULL_HUMAN, id, tr);
			get_tr2(tr, TR_flFraction, frac);
			if (frac >= 0.88)
				sideMove = g_flBotShiftDir[id] * 185.0;
			else
				g_flBotShiftUntil[id] = 0.0;
		}
	}
	else if (get_distance_f(vPos, g_vBotHoldOrigin[id]) > 46.0 && get_distance_f(vPos, g_vBotHoldOrigin[id]) < 140.0)
	{
		// Softly drift back toward cover origin after jiggling
		new Float:dx = g_vBotHoldOrigin[id][0] - vPos[0];
		new Float:dy = g_vBotHoldOrigin[id][1] - vPos[1];
		new Float:vFwd[3], Float:vRight[3];
		angle_vector(vNewAng, ANGLEVECTOR_FORWARD, vFwd);
		angle_vector(vNewAng, ANGLEVECTOR_RIGHT, vRight);
		new Float:len = floatsqroot(dx*dx + dy*dy);
		if (len > 1.0)
		{
			fwdMove = ((dx*vFwd[0] + dy*vFwd[1]) / len) * 145.0;
			sideMove = ((dx*vRight[0] + dy*vRight[1]) / len) * 145.0;
		}
	}

	// Rare, brief crouch-peek behind cover (no sitting crouched AFK for 3 seconds!)
	new newButtons = buttons & ~(IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_JUMP | IN_ATTACK);
	new bool:crouchOk = (0 <= g_iBotSpot[id] < g_iSpotCount[site]) ? g_bSpotCrouch[site][g_iBotSpot[id]] : false;
	if (crouchOk && curTime >= g_flBotNextCrouch[id])
	{
		g_flBotNextCrouch[id] = curTime + random_float(6.0, 11.5);
		if (random_num(1, 100) <= 35)
			g_flBotCrouchUntil[id] = curTime + random_float(0.8, 1.5);
	}
	if (crouchOk && curTime < g_flBotCrouchUntil[id])
	{
		newButtons |= IN_DUCK;
	}
	else
	{
		if (CanBotStandHere(id, vPos, flags))
			newButtons &= ~IN_DUCK;
	}

	set_uc(uc_handle, UC_ForwardMove, fwdMove);
	set_uc(uc_handle, UC_SideMove, sideMove);
	set_uc(uc_handle, UC_Buttons, newButtons);
}

stock ExecMoveCmdStart(id, uc_handle, buttons, Float:curTime, Float:dt)
{
	new site = g_iCurrentSite;
	new Float:vPos[3];
	pev(id, pev_origin, vPos);

	new Float:vWp[3];
	new eflag = 0;

	if (g_iBotPathStep[id] < g_iBotPathLen[id])
	{
		new curNode = g_iBotPath[id][g_iBotPathStep[id]];
		vWp[0] = g_vNavPos[site][curNode][0];
		vWp[1] = g_vNavPos[site][curNode][1];
		vWp[2] = g_vNavPos[site][curNode][2] + 16.0;

		// Check edge flag from previous node -> current node
		if (g_iBotPathStep[id] > 0)
		{
			new prevNode = g_iBotPath[id][g_iBotPathStep[id] - 1];
			new deg = g_iNavDeg[site][prevNode];
			for (new e = 0; e < deg; e++)
			{
				if (g_iNavNbr[site][prevNode][e] == curNode)
				{
					eflag = g_iNavEFlag[site][prevNode][e];
					break;
				}
			}
		}

		// Horizontal arrival check with LOS verification so we never cut blindly across crates!
		new Float:hdist = floatsqroot((vWp[0]-vPos[0])*(vWp[0]-vPos[0]) + (vWp[1]-vPos[1])*(vWp[1]-vPos[1]));
		new bool:wpReached = false;
		if (hdist <= 28.0 && floatabs(vWp[2] - vPos[2]) <= 96.0)
		{
			wpReached = true;
		}
		else if (hdist <= 48.0 && floatabs(vWp[2] - vPos[2]) <= 96.0)
		{
			new trWp = 0;
			engfunc(EngFunc_TraceHull, vPos, vWp, IGNORE_MONSTERS, HULL_HUMAN, id, trWp);
			new Float:wpFrac;
			get_tr2(trWp, TR_flFraction, wpFrac);
			if (wpFrac >= 0.85)
				wpReached = true;
		}
		if (wpReached)
		{
			g_iBotPathStep[id]++;
			if (g_iBotPathStep[id] < g_iBotPathLen[id])
			{
				curNode = g_iBotPath[id][g_iBotPathStep[id]];
				vWp[0] = g_vNavPos[site][curNode][0];
				vWp[1] = g_vNavPos[site][curNode][1];
				vWp[2] = g_vNavPos[site][curNode][2] + 16.0;
			}
		}
	}

	// Reached end of nav chain -> move cleanly to exact final goal spot
	if (g_iBotPathStep[id] >= g_iBotPathLen[id])
	{
		if (g_bBotHasFinalGoal[id])
		{
			vWp[0] = g_vBotFinalGoal[id][0];
			vWp[1] = g_vBotFinalGoal[id][1];
			vWp[2] = g_vBotFinalGoal[id][2] + 16.0;
			new Float:hFinal = floatsqroot((vWp[0]-vPos[0])*(vWp[0]-vPos[0]) + (vWp[1]-vPos[1])*(vWp[1]-vPos[1]));
			if (hFinal <= 54.0 && floatabs(vWp[2] - vPos[2]) <= 72.0)
			{
				OnBotArrived(id, site, curTime);
				ExecHoldCmdStart(id, uc_handle, buttons, curTime, dt);
				return;
			}
		}
		else
		{
			OnBotArrived(id, site, curTime);
			ExecHoldCmdStart(id, uc_handle, buttons, curTime, dt);
			return;
		}
	}

	new Float:dx = vWp[0] - vPos[0];
	new Float:dy = vWp[1] - vPos[1];
	new Float:moveYaw = floatatan2(dy, dx, degrees);

	// Multi-ray TraceHull obstacle feelers (0, +38, -38, +72, -72)
	new tr = 0;
	new Float:rad0 = moveYaw * 3.14159265 / 180.0;
	new Float:vFwdEnd[3];
	vFwdEnd[0] = vPos[0] + floatcos(rad0) * 46.0;
	vFwdEnd[1] = vPos[1] + floatsin(rad0) * 46.0;
	vFwdEnd[2] = vPos[2] + 2.0;

	engfunc(EngFunc_TraceHull, vPos, vFwdEnd, 0, HULL_HUMAN, id, tr);
	new Float:fracFwd;
	get_tr2(tr, TR_flFraction, fracFwd);

	new Float:speed = g_bBotWalkPace[id] ? 135.0 : 240.0;
	new Float:sideMove = 0.0;
	new newButtons = (buttons & ~(IN_BACK | IN_ATTACK | IN_DUCK)) | IN_FORWARD;

	if (eflag & EF_JUMP)
	{
		// Jump cleanly across ledges / boxes
		if (pev(id, pev_flags) & FL_ONGROUND)
			newButtons |= IN_JUMP;
	}

	if (curTime < g_flBotDodgeUntil[id])
	{
		sideMove = g_flBotDodgeSide[id];
		if ((pev(id, pev_flags) & FL_ONGROUND) && random_num(1, 10) == 1)
			newButtons |= IN_JUMP;
	}
	else if (fracFwd < 0.88)
	{
		// Check if low step/ledge can be hopped cleanly
		new Float:vLow[3], Float:vHigh[3];
		vLow[0] = vPos[0]; vLow[1] = vPos[1]; vLow[2] = vPos[2] + 26.0;
		vHigh[0] = vFwdEnd[0]; vHigh[1] = vFwdEnd[1]; vHigh[2] = vPos[2] + 26.0;
		engfunc(EngFunc_TraceHull, vLow, vHigh, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
		new Float:fracHigh;
		get_tr2(tr, TR_flFraction, fracHigh);
		if (fracHigh >= 0.92 && (pev(id, pev_flags) & FL_ONGROUND))
		{
			newButtons |= IN_JUMP;
		}
		else
		{
			// Pick clearest side feeler (do NOT compound yaw + same-side strafe into crate corners!)
			new Float:bestFrac = 0.0;
			new Float:bestAngOff = 0.0;
			new const Float:candOffs[] = { 38.0, -38.0, 72.0, -72.0, 105.0, -105.0 };
			for (new k = 0; k < 6; k++)
			{
				new Float:rr = (moveYaw + candOffs[k]) * 3.14159265 / 180.0;
				new Float:vT[3];
				vT[0] = vPos[0] + floatcos(rr) * 64.0;
				vT[1] = vPos[1] + floatsin(rr) * 64.0;
				vT[2] = vPos[2] + 2.0;
				engfunc(EngFunc_TraceHull, vPos, vT, 0, HULL_HUMAN, id, tr);
				new Float:ff;
				get_tr2(tr, TR_flFraction, ff);
				if (ff > bestFrac)
				{
					bestFrac = ff;
					bestAngOff = candOffs[k];
				}
			}
			moveYaw += (bestFrac >= 0.25) ? bestAngOff : 135.0;
		}
	}

	// Wall-repulsion centering: smoothly slide AWAY from nearby crate corners & doorframes!
	if (curTime >= g_flBotDodgeUntil[id])
	{
		new Float:radFL = (moveYaw + 50.0) * 3.14159265 / 180.0;
		new Float:radFR = (moveYaw - 50.0) * 3.14159265 / 180.0;
		new Float:vFL[3], Float:vFR[3];
		vFL[0] = vPos[0] + floatcos(radFL, radian) * 42.0;
		vFL[1] = vPos[1] + floatsin(radFL, radian) * 42.0;
		vFL[2] = vPos[2] + 2.0;
		vFR[0] = vPos[0] + floatcos(radFR, radian) * 42.0;
		vFR[1] = vPos[1] + floatsin(radFR, radian) * 42.0;
		vFR[2] = vPos[2] + 2.0;
		new Float:fLeft, Float:fRight;
		engfunc(EngFunc_TraceHull, vPos, vFL, 0, HULL_HUMAN, id, tr);
		get_tr2(tr, TR_flFraction, fLeft);
		engfunc(EngFunc_TraceHull, vPos, vFR, 0, HULL_HUMAN, id, tr);
		get_tr2(tr, TR_flFraction, fRight);
		if (fRight < fLeft - 0.12)
			sideMove -= (1.0 - fRight) * 140.0; // wall on RIGHT -> slide LEFT (-sidemove)
		else if (fLeft < fRight - 0.12)
			sideMove += (1.0 - fLeft) * 140.0;  // wall on LEFT -> slide RIGHT (+sidemove)
	}

	// Teammate separation repulsion so two bots fan out smoothly around corners!
	new CsTeams:myTeam = cs_get_user_team(id);
	new maxp = get_maxplayers();
	for (new t = 1; t <= maxp; t++)
	{
		if (t == id || !is_user_alive(t) || !is_user_bot(t) || cs_get_user_team(t) != myTeam)
			continue;
		new Float:vT[3];
		pev(t, pev_origin, vT);
		new Float:td = get_distance_f(vPos, vT);
		if (td > 1.0 && td < 64.0)
		{
			new Float:rx = (vPos[0] - vT[0]) / td;
			new Float:ry = (vPos[1] - vT[1]) / td;
			new Float:radR = (moveYaw - 90.0) * 3.14159265 / 180.0;
			sideMove += (rx * floatcos(radR) + ry * floatsin(radR)) * 110.0;
		}
	}

	g_flBotCurYaw[id] = StepYawToward(g_flBotCurYaw[id], moveYaw, 340.0 * dt);

	// Pivot cleanly on sharp corners instead of drifting wide into doorframes!
	new Float:yawErr = floatabs(NormYawDelta(moveYaw, g_flBotCurYaw[id]));
	if (yawErr > 95.0)
	{
		speed = 0.0;
		sideMove = 0.0;
		newButtons &= ~IN_FORWARD;
	}
	else if (yawErr > 35.0)
	{
		speed *= floatclamp(floatcos(yawErr * 3.14159265 / 180.0, radian), 0.25, 1.0);
	}

	new Float:vNewAng[3];
	vNewAng[0] = 0.0;
	vNewAng[1] = g_flBotCurYaw[id];
	vNewAng[2] = 0.0;
	set_uc(uc_handle, UC_ViewAngles, vNewAng);
	set_uc(uc_handle, UC_ForwardMove, speed);
	set_uc(uc_handle, UC_SideMove, floatclamp(sideMove, -220.0, 220.0));
	set_uc(uc_handle, UC_Buttons, newButtons);
}

stock OnBotArrived(id, site, Float:curTime)
{
	pev(id, pev_origin, g_vBotHoldOrigin[id]);
	g_iBotPathLen[id] = 0;
	g_bBotHasFinalGoal[id] = false;
	g_bBotWalkPace[id] = false;

	new intent = g_iBotMoveIntent[id];
	g_iBotMoveIntent[id] = MOVE_HOLD;

	if (intent == MOVE_CONTEST)
	{
		g_iBotState[id] = BS_CONTEST_BOMB;
		g_flBotWatchYaw[id] = floatatan2(g_vBombWorldPos[1] - g_vBotHoldOrigin[id][1], g_vBombWorldPos[0] - g_vBotHoldOrigin[id][0], degrees);
		g_flBotAltYaw[id] = g_flBotWatchYaw[id];
		g_flBotTargetYaw[id] = g_flBotWatchYaw[id];
		return;
	}

	if (intent == MOVE_PEEK)
	{
		// Brief info-peek (1.1-2.0s) then fall back/rotate cleanly!
		g_iBotState[id] = BS_HOLD;
		g_flBotHoldUntil[id] = curTime + random_float(1.1, 2.0);
		if (0 <= g_iBotSpot[id] < g_iSpotCount[site])
		{
			g_flBotWatchYaw[id] = g_flSpotYaw[site][g_iBotSpot[id]];
			g_flBotAltYaw[id] = g_flSpotAltYaw[site][g_iBotSpot[id]];
		}
		g_flBotYawFlipTime[id] = curTime + random_float(1.0, 1.8);
		g_flBotNextShift[id] = curTime + random_float(0.4, 1.1);
		return;
	}

	if (intent == MOVE_TRADE)
	{
		g_iBotState[id] = BS_HOLD;
		g_flBotHoldUntil[id] = curTime + random_float(2.0, 3.8);
		new Float:lookYaw = floatatan2(g_vLastDeathPos[1] - g_vBotHoldOrigin[id][1], g_vLastDeathPos[0] - g_vBotHoldOrigin[id][0], degrees);
		g_flBotWatchYaw[id] = lookYaw;
		g_flBotAltYaw[id] = lookYaw + ((random_num(0, 1) == 0) ? 35.0 : -35.0);
		g_flBotNextShift[id] = curTime + random_float(0.5, 1.2);
		return;
	}

	if (intent == MOVE_CT_SITE)
	{
		g_iBotState[id] = BS_CT_DEFUSE;
		return;
	}

	// Default arrival: active cover hold with jiggle-checks & short rotation rhythm
	g_iBotState[id] = BS_HOLD;
	if (0 <= g_iBotSpot[id] < g_iSpotCount[site])
	{
		g_flBotWatchYaw[id] = g_flSpotYaw[site][g_iBotSpot[id]] + random_float(-6.0, 6.0);
		g_flBotAltYaw[id] = g_flSpotAltYaw[site][g_iBotSpot[id]] + random_float(-6.0, 6.0);
	}
	else
	{
		new Float:yaw = PickBestOpenSightlineYaw(id, g_vBotHoldOrigin[id]);
		g_flBotWatchYaw[id] = yaw;
		g_flBotAltYaw[id] = yaw + 40.0;
	}
	g_flBotYawFlipTime[id] = curTime + random_float(1.6, 3.2);
	g_flBotNextShift[id] = curTime + random_float(0.7, 1.9);
	g_flBotNextCrouch[id] = curTime + random_float(6.0, 11.0);
	g_flBotHoldUntil[id] = curTime + ((g_iBotRole[id] == ROLE_ANCHOR) ? random_float(4.2, 7.2) : random_float(2.6, 5.2));
}

// =============================================================================
// BOT QUOTA & HUD PACKET
// =============================================================================
stock ReconcileBots()
{
	new desiredBots = GetDesiredBotCount();
	new bool:bSoloHuman = (CountHumanPlayers() <= 1);
	new humanT = bSoloHuman ? 0 : CountHumanTeam(CS_TEAM_T);
	new humanCT = bSoloHuman ? 1 : CountHumanTeam(CS_TEAM_CT);
	new CsTeams:botTeam = (!bSoloHuman && humanT > 0 && humanCT == 0) ? CS_TEAM_CT : CS_TEAM_T;
	new maxp = get_maxplayers();
	new botList[32], botCount = 0;

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i))
			continue;

		if (is_user_bot(i))
		{
			botList[botCount++] = i;
			if (cs_get_user_team(i) != botTeam)
				cs_set_user_team(i, botTeam);
		}
		else if (!is_user_hltv(i))
		{
			if (bSoloHuman)
			{
				new CsTeams:t = cs_get_user_team(i);
				if (t == CS_TEAM_T)
					cs_set_user_team(i, CS_TEAM_CT);
			}
		}
	}

	server_cmd("yb_quota_mode normal");
	server_cmd("yb_autovacate 0");
	server_cmd("yb_join_team %s", (botTeam == CS_TEAM_CT) ? "ct" : "t");
	server_cmd("yb_join_delay 0");
	server_cmd("yb_random_knife_attacks 0");
	if (cvar_exists("yb_quota"))
		set_cvar_num("yb_quota", desiredBots);
	server_cmd("yb_quota %d", desiredBots);

	if (desiredBots == 0)
	{
		for (new i = 0; i < botCount; i++)
			server_cmd("kick #%d", get_user_userid(botList[i]));
	}
	else if (botCount > desiredBots)
	{
		for (new i = desiredBots; i < botCount; i++)
			server_cmd("kick #%d", get_user_userid(botList[i]));
	}
}

stock SendRetakeHUD(active)
{
	new Float:bombLeft = 0.0;
	if (active && g_iRoundState == RETAKE_LIVE)
	{
		bombLeft = g_flBombExplodeTime - get_gametime();
		if (bombLeft < 0.0) bombLeft = 0.0;
	}

	new packet[160];
	formatex(packet, charsmax(packet), "RETK:%d:%s:%d:%.1f:%d:%d:%d:%.1f:%.1f:%.1f",
		active,
		(g_iCurrentSite == 0) ? "A" : "B",
		active ? CountAliveTeam(CS_TEAM_T) : 0,
		bombLeft,
		g_iWins,
		g_iStreak,
		active ? g_iRoundState : 0,
		g_vBombWorldPos[0],
		g_vBombWorldPos[1],
		g_vBombWorldPos[2]);

	new maxp = get_maxplayers();
	new len = strlen(packet) + 31;
	new msgType = active ? MSG_ONE_UNRELIABLE : MSG_ONE;

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;

		message_begin(msgType, 51, _, i);
		write_byte(len);
		write_byte(6);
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

// =============================================================================
// CONFIG LOADER (v2 spot/nav/link + full legacy fallback!)
// =============================================================================
stock AddNavEdge(site, u, v, cost, eflag)
{
	if (u < 0 || u >= MAX_NAV_NODES || v < 0 || v >= MAX_NAV_NODES || u == v)
		return;
	new deg = g_iNavDeg[site][u];
	for (new e = 0; e < deg; e++)
	{
		if (g_iNavNbr[site][u][e] == v)
			return;
	}
	if (deg >= MAX_NAV_DEG)
		return;
	g_iNavNbr[site][u][deg] = v;
	g_iNavCost[site][u][deg] = cost;
	g_iNavEFlag[site][u][deg] = eflag;
	g_iNavDeg[site][u] = deg + 1;
}

stock LoadRetakeConfig()
{
	for (new s = 0; s < 2; s++)
	{
		g_bSiteValid[s] = false;
		g_iDefCount[s] = 0;
		g_iAtkCount[s] = 0;
		g_iPatrolCount[s] = 0;
		g_iSpotCount[s] = 0;
		g_iNavCount[s] = 0;
		for (new i = 0; i < MAX_SPOTS; i++)
			g_iSpotCooldown[s][i] = 0;
		for (new n = 0; n < MAX_NAV_NODES; n++)
			g_iNavDeg[s][n] = 0;
	}

	new szMap[32], szCfgDir[64], szFile[128];
	get_mapname(szMap, charsmax(szMap));
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szFile, charsmax(szFile), "%s/retake/%s.cfg", szCfgDir, szMap);

	if (file_exists(szFile))
	{
		new file = fopen(szFile, "rt");
		if (file)
		{
			new line[192], key[32];
			new a[10][24];
			new curSite = -1;

			while (!feof(file))
			{
				line[0] = 0;
				fgets(file, line, charsmax(line));
				trim(line);
				if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
					continue;

				if (equali(line, "[A]")) { curSite = 0; continue; }
				if (equali(line, "[B]")) { curSite = 1; continue; }
				if (curSite < 0 || curSite > 1) continue;

				key[0] = 0;
				for (new t = 0; t < 10; t++) a[t][0] = 0;
				parse(line, key, charsmax(key),
					a[0], 23, a[1], 23, a[2], 23, a[3], 23, a[4], 23,
					a[5], 23, a[6], 23, a[7], 23, a[8], 23, a[9], 23);

				if (equali(key, "plant_pos"))
				{
					g_vPlantPos[curSite][0] = str_to_float(a[0]);
					g_vPlantPos[curSite][1] = str_to_float(a[1]);
					g_vPlantPos[curSite][2] = str_to_float(a[2]);
					g_bSiteValid[curSite] = true;
				}
				else if (equali(key, "def_spawn") && g_iDefCount[curSite] < MAX_DEF_SPAWNS)
				{
					new idx = g_iDefCount[curSite]++;
					g_vDefSpawns[curSite][idx][0] = str_to_float(a[0]);
					g_vDefSpawns[curSite][idx][1] = str_to_float(a[1]);
					g_vDefSpawns[curSite][idx][2] = str_to_float(a[2]);
					g_flDefYaws[curSite][idx] = str_to_float(a[3]);
				}
				else if (equali(key, "atk_spawn") && g_iAtkCount[curSite] < MAX_ATK_SPAWNS)
				{
					new idx = g_iAtkCount[curSite]++;
					g_vAtkSpawns[curSite][idx][0] = str_to_float(a[0]);
					g_vAtkSpawns[curSite][idx][1] = str_to_float(a[1]);
					g_vAtkSpawns[curSite][idx][2] = str_to_float(a[2]);
					g_flAtkYaws[curSite][idx] = str_to_float(a[3]);
				}
				else if (equali(key, "patrol_pt") && g_iPatrolCount[curSite] < MAX_PATROL_PTS)
				{
					new idx = g_iPatrolCount[curSite]++;
					g_vPatrolPts[curSite][idx][0] = str_to_float(a[0]);
					g_vPatrolPts[curSite][idx][1] = str_to_float(a[1]);
					g_vPatrolPts[curSite][idx][2] = str_to_float(a[2]);
				}
				else if (equali(key, "spot") && g_iSpotCount[curSite] < MAX_SPOTS)
				{
					new idx = g_iSpotCount[curSite]++;
					g_vSpotPos[curSite][idx][0] = str_to_float(a[0]);
					g_vSpotPos[curSite][idx][1] = str_to_float(a[1]);
					g_vSpotPos[curSite][idx][2] = str_to_float(a[2]);
					g_flSpotYaw[curSite][idx] = str_to_float(a[3]);
					g_flSpotAltYaw[curSite][idx] = str_to_float(a[4]);
					g_iSpotZone[curSite][idx] = clamp(str_to_num(a[5]), 0, ZONE_COUNT - 1);
					g_iSpotRoles[curSite][idx] = str_to_num(a[6]);
					g_bSpotCrouch[curSite][idx] = (str_to_num(a[7]) > 0);
					g_iSpotNav[curSite][idx] = max(0, str_to_num(a[8]));
					g_bSpotLosBomb[curSite][idx] = (str_to_num(a[9]) > 0);
				}
				else if (equali(key, "nav"))
				{
					new nid = str_to_num(a[0]);
					if (0 <= nid < MAX_NAV_NODES)
					{
						g_vNavPos[curSite][nid][0] = str_to_float(a[1]);
						g_vNavPos[curSite][nid][1] = str_to_float(a[2]);
						g_vNavPos[curSite][nid][2] = str_to_float(a[3]);
						g_iNavFlags[curSite][nid] = str_to_num(a[4]);
						if (nid + 1 > g_iNavCount[curSite])
							g_iNavCount[curSite] = nid + 1;
					}
				}
				else if (equali(key, "link"))
				{
					new u = str_to_num(a[0]);
					new v = str_to_num(a[1]);
					new cost = max(1, str_to_num(a[2]));
					new bidir = str_to_num(a[3]);
					new eflag = str_to_num(a[4]);
					AddNavEdge(curSite, u, v, cost, eflag);
					if (bidir)
						AddNavEdge(curSite, v, u, cost, eflag);
				}
			}
			fclose(file);
		}
	}

	if (!g_bSiteValid[0] && !g_bSiteValid[1])
		BuildFallbackRetakeSites();

	// Synthesize spots/nav fallback for any legacy config lacking spot/nav lines
	for (new s = 0; s < 2; s++)
	{
		if (!g_bSiteValid[s])
			continue;

		if (g_iSpotCount[s] == 0)
		{
			for (new i = 0; i < g_iDefCount[s] && g_iSpotCount[s] < MAX_SPOTS; i++)
			{
				new idx = g_iSpotCount[s]++;
				g_vSpotPos[s][idx][0] = g_vDefSpawns[s][i][0];
				g_vSpotPos[s][idx][1] = g_vDefSpawns[s][i][1];
				g_vSpotPos[s][idx][2] = g_vDefSpawns[s][i][2];
				g_flSpotYaw[s][idx] = g_flDefYaws[s][i];
				g_flSpotAltYaw[s][idx] = g_flDefYaws[s][i] + 40.0;
				g_iSpotZone[s][idx] = i % ZONE_COUNT;
				g_iSpotRoles[s][idx] = RM_ANCHOR | RM_CROSSFIRE | RM_SUPPORT | RM_LURK;
				g_bSpotCrouch[s][idx] = false;
				g_iSpotNav[s][idx] = idx;
				g_bSpotLosBomb[s][idx] = true;
			}
		}

		if (g_iNavCount[s] == 0 && g_iSpotCount[s] > 0)
		{
			g_vNavPos[s][0][0] = g_vPlantPos[s][0];
			g_vNavPos[s][0][1] = g_vPlantPos[s][1];
			g_vNavPos[s][0][2] = g_vPlantPos[s][2];
			g_iNavCount[s] = 1;
			for (new i = 0; i < g_iSpotCount[s] && g_iNavCount[s] < MAX_NAV_NODES; i++)
			{
				new nid = g_iNavCount[s]++;
				g_vNavPos[s][nid][0] = g_vSpotPos[s][i][0];
				g_vNavPos[s][nid][1] = g_vSpotPos[s][i][1];
				g_vNavPos[s][nid][2] = g_vSpotPos[s][i][2];
				g_iSpotNav[s][i] = nid;
			}
			// Connect only LOS-clear fallback edges
			for (new u = 0; u < g_iNavCount[s]; u++)
			{
				for (new v = u + 1; v < g_iNavCount[s]; v++)
				{
					new Float:vA[3], Float:vB[3];
					vA[0] = g_vNavPos[s][u][0]; vA[1] = g_vNavPos[s][u][1]; vA[2] = g_vNavPos[s][u][2] + 20.0;
					vB[0] = g_vNavPos[s][v][0]; vB[1] = g_vNavPos[s][v][1]; vB[2] = g_vNavPos[s][v][2] + 20.0;
					engfunc(EngFunc_TraceHull, vA, vB, IGNORE_MONSTERS, HULL_HUMAN, 0, 0);
					new Float:frac;
					get_tr2(0, TR_flFraction, frac);
					if (frac >= 0.96)
					{
						new cost = floatround(get_distance_f(g_vNavPos[s][u], g_vNavPos[s][v]));
						AddNavEdge(s, u, v, max(1, cost), 0);
						AddNavEdge(s, v, u, max(1, cost), 0);
					}
				}
			}
		}

		// Clamp spot nav IDs safely
		for (new i = 0; i < g_iSpotCount[s]; i++)
		{
			if (g_iSpotNav[s][i] >= g_iNavCount[s])
				g_iSpotNav[s][i] = 0;
		}
	}

	server_print("[Retake v2] Loaded %s | A(valid=%d spots=%d nav=%d) B(valid=%d spots=%d nav=%d)",
		szMap, g_bSiteValid[0], g_iSpotCount[0], g_iNavCount[0],
		g_bSiteValid[1], g_iSpotCount[1], g_iNavCount[1]);
}

stock BuildFallbackRetakeSites()
{
	new ent = -1, s = 0;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "func_bomb_target")) > 0 && s < 2)
	{
		new Float:vMin[3], Float:vMax[3];
		pev(ent, pev_absmin, vMin);
		pev(ent, pev_absmax, vMax);
		g_vPlantPos[s][0] = (vMin[0] + vMax[0]) * 0.5;
		g_vPlantPos[s][1] = (vMin[1] + vMax[1]) * 0.5;
		g_vPlantPos[s][2] = vMin[2] + 4.0;
		g_bSiteValid[s] = true;

		new sp = -1;
		while ((sp = engfunc(EngFunc_FindEntityByString, sp, "classname", "info_player_start")) > 0 && g_iAtkCount[s] < MAX_ATK_SPAWNS)
		{
			new Float:vSp[3];
			pev(sp, pev_origin, vSp);
			new idx = g_iAtkCount[s]++;
			g_vAtkSpawns[s][idx][0] = vSp[0];
			g_vAtkSpawns[s][idx][1] = vSp[1];
			g_vAtkSpawns[s][idx][2] = vSp[2];
			g_flAtkYaws[s][idx] = floatatan2(g_vPlantPos[s][1] - vSp[1], g_vPlantPos[s][0] - vSp[0], degrees);
		}

		g_vDefSpawns[s][0][0] = g_vPlantPos[s][0] + 64.0;
		g_vDefSpawns[s][0][1] = g_vPlantPos[s][1];
		g_vDefSpawns[s][0][2] = g_vPlantPos[s][2];
		g_flDefYaws[s][0] = 0.0;
		g_iDefCount[s] = 1;
		s++;
	}
}
