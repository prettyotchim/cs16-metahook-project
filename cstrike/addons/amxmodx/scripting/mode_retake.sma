#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>
#include <fun>

native csdm_get_player_weapons(id, &prim, &sec);

#define PLUGIN "Mode: Solo Fast Retake"
#define VERSION "1.0"
#define AUTHOR "AI"

#define MODE_RETAKE 1
#define MAX_DEF_SPAWNS 6
#define MAX_ATK_SPAWNS 4
#define MAX_PATROL_PTS 4
#define C4_FUSE_TIME 25.0
#define C4_DEFUSE_TIME 5.0
#define C4_DEFUSE_DIST 72.0
#define C4_EXPLODE_RADIUS 1750.0
#define C4_EXPLODE_MAX_DMG 500.0
#define ROUND_RESET_DELAY 1.5

enum {
	ROLE_ANCHOR = 0, // Tight site anchor (<= 460u from bomb)
	ROLE_ROAMER = 1  // Active near-site rotater (<= 680u from bomb)
};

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
new Float:g_vDefSpawns[2][MAX_DEF_SPAWNS][3];
new Float:g_flDefYaws[2][MAX_DEF_SPAWNS];
new g_iDefCount[2];
new Float:g_vAtkSpawns[2][MAX_ATK_SPAWNS][3];
new Float:g_flAtkYaws[2][MAX_ATK_SPAWNS];
new g_iAtkCount[2];
new Float:g_vPatrolPts[2][MAX_PATROL_PTS][3];
new g_iPatrolCount[2];

// Round & C4 state
new bool:g_bModeActive = false;
new g_iRoundState = RETAKE_IDLE;
new g_iCurrentSite = 1; // flips to 0 (A) on first round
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

// Bot site-anchor & smart rotation steering state
new g_iBotRole[33];
new Float:g_vBotGoal[33][3];
new Float:g_vBotLastPos[33][3];
new Float:g_flBotLastMoveTime[33];
new Float:g_flBotGoalSwitchTime[33];
new bool:g_bBotSteerActive[33];
new bool:g_bBotReturning[33];
new g_iInvestigatorBot = 0;
new Float:g_vLastGunfirePos[3];
new Float:g_flLastGunfireTime = 0.0;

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

	// Seamless late team-join support (mirrors csdm_core so human never gets stuck dead in spectator)
	register_clcmd("chooseteam", "Cmd_ModeTeamJoin");
	register_clcmd("jointeam", "Cmd_ModeTeamJoin");
	register_clcmd("joinclass", "Cmd_ModeJoinClass");
	register_clcmd("menuselect", "Cmd_ModeJoinClass");
	register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");

	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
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

	// 0.2s periodic think drives mode activation, bomb ticks, bot anti-AFK steering, and HUD updates
	set_task(0.2, "Task_RetakeThink", TASK_RETAKE_THINK, _, _, "b");
}

public plugin_end()
{
	CleanupBombEntity();
}

public client_putinserver(id)
{
	g_bAllowSpawn[id] = false;
	g_bDiedThisRound[id] = false;
	g_bBotSteerActive[id] = false;
	g_bBotReturning[id] = false;
	g_iBotRole[id] = ROLE_ANCHOR;
	g_flBotLastMoveTime[id] = get_gametime();
	g_flBotGoalSwitchTime[id] = 0.0;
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
	g_bBotSteerActive[id] = false;
	if (g_iDefuser == id)
	{
		g_bDefusing = false;
		g_iDefuser = 0;
	}
	remove_task(id + 8200);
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
		{
			cs_set_user_team(id, CS_TEAM_CT);
		}
		if (!is_user_alive(id) && g_iRoundState != RETAKE_ROUND_END)
		{
			// Start a fresh Retake round immediately so late-joining solo player never sits dead watching bots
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
			// Newly connected 2nd+ human spawns immediately into their chosen team
			if (t == CS_TEAM_T && g_iDefCount[g_iCurrentSite] > 0)
			{
				new sIdx = random_num(0, g_iDefCount[g_iCurrentSite] - 1);
				RespawnAndPlace(id, g_vDefSpawns[g_iCurrentSite][sIdx], g_flDefYaws[g_iCurrentSite][sIdx], false);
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
		// Multi-human: allow free team choice (T or CT)
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		return PLUGIN_CONTINUE;
	}

	new arg[16];
	read_argv(1, arg, charsmax(arg));
	new teamNum = str_to_num(arg);
	// Solo human: 1=T, 2=CT, 5=Auto -> force human straight into CT and launch a fresh round (ignore 6=Spectator)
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
	{
		new ab = clamp(str_to_num(arg1), 0, 1);
		set_pcvar_num(g_pCvarRetakeAbilities, ab);
	}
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
	{
		new c4t = clamp(str_to_num(arg3), 15, 40);
		set_pcvar_num(g_pCvarRetakeC4Time, c4t);
	}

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

stock ActivateRetakeMode()
{
	g_bModeActive = true;
	g_iRoundState = RETAKE_IDLE;
	g_iCurrentSite = 1; // will flip to 0 (A)
	g_iWins = 0;
	g_iStreak = 0;
	g_flLastGunfireTime = 0.0;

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

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i))
			SyncPlayerWeaponsFromCore(i);
	}

	ReconcileBots();
	remove_task(TASK_ROUND_START);
	if (HasHumanInTeam())
	{
		set_task(0.8, "Task_StartRound", TASK_ROUND_START);
	}
}

stock DeactivateRetakeMode()
{
	g_bModeActive = false;
	g_iRoundState = RETAKE_IDLE;
	remove_task(TASK_ROUND_START);
	CleanupBombEntity();
	CancelDefuse(true);

	for (new i = 1; i <= 32; i++)
	{
		g_bAllowSpawn[i] = false;
		g_bBotSteerActive[i] = false;
	}

	SendRetakeHUD(0);
}

public Task_RetakeThink()
{
	new bool:shouldBeActive = IsModeActive();
	if (shouldBeActive && !g_bModeActive)
	{
		// Wait slightly on fresh map load so mode_coordinator post-map sync finishes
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

	// Keep abilities gate synced
	if (g_pCvarAbilitiesEnable)
	{
		new wantAb = (get_pcvar_num(g_pCvarRetakeAbilities) > 0) ? 1 : 0;
		if (get_pcvar_num(g_pCvarAbilitiesEnable) != wantAb)
			set_pcvar_num(g_pCvarAbilitiesEnable, wantAb);
	}

	// Periodically reconcile teams & YaPB quota
	if (curTime >= g_flNextBotReconcile)
	{
		g_flNextBotReconcile = curTime + 1.5;
		ReconcileBots();
	}

	// Live round updates
	if (g_iRoundState == RETAKE_IDLE)
	{
		if (HasHumanInTeam() && !task_exists(TASK_ROUND_START))
		{
			set_task(0.3, "Task_StartRound", TASK_ROUND_START);
		}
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
				write_byte(2);  // life (0.1s)
				write_byte(5);  // scale (0.1x)
				write_byte(220); // brightness
				message_end();
			}
		}

		// C4 explosion check
		if (curTime >= g_flBombExplodeTime)
		{
			TriggerBombExplosion();
			return;
		}

		// Update per-bot anti-AFK steering & check alive counts
		UpdateBotSteering(curTime);

		// Safety check if no live round end triggered yet (e.g. bot kicked/disconnected)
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

stock bool:IsEndScreenActive()
{
	return (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0);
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

stock StartRetakeRound()
{
	if (IsEndScreenActive())
		return;

	// Pick next site (alternate A <-> B)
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
	g_flRoundStartTime = get_gametime();
	g_flLastGunfireTime = 0.0;
	g_iInvestigatorBot = 0;
	CancelDefuse(true);
	CleanupBombEntity();
	CleanDroppedEntities();

	// Reset all abilities cooldowns & active states at the start of every new Retake round
	if (!g_pCvarAbilitiesRoundReset)
		g_pCvarAbilitiesRoundReset = get_cvar_pointer("amx_abilities_round_reset");
	if (!g_pCvarAbilitiesRoundReset || get_pcvar_num(g_pCvarAbilitiesRoundReset) > 0)
	{
		server_cmd("amx_reset_abilities_cd 0");
	}

	ReconcileBots();

	// Pick rotating attacker spawn
	new atkIdx = 0;
	if (g_iAtkCount[nextSite] > 0)
	{
		atkIdx = g_iAtkNextIdx[nextSite] % g_iAtkCount[nextSite];
		g_iAtkNextIdx[nextSite] = (atkIdx + 1) % g_iAtkCount[nextSite];
	}

	// Shuffle defender spawn indices
	new defOrder[MAX_DEF_SPAWNS];
	new defCnt = g_iDefCount[nextSite];
	for (new i = 0; i < defCnt; i++)
		defOrder[i] = i;
	for (new i = defCnt - 1; i > 0; i--)
	{
		new j = random_num(0, i);
		new tmp = defOrder[i];
		defOrder[i] = defOrder[j];
		defOrder[j] = tmp;
	}

	new desiredBots = GetDesiredBotCount();
	new bool:bSoloHuman = (CountHumanPlayers() <= 1);
	new humanT = bSoloHuman ? 0 : CountHumanTeam(CS_TEAM_T);
	new humanCT = bSoloHuman ? 1 : CountHumanTeam(CS_TEAM_CT);
	new CsTeams:botTeam = (!bSoloHuman && humanT > 0 && humanCT == 0) ? CS_TEAM_CT : CS_TEAM_T;
	new maxp = get_maxplayers();
	new defAssigned = 0;
	new botAssigned = 0;
	new atkSpawnCursor = atkIdx;

	for (new i = 1; i <= 32; i++)
		g_bDiedThisRound[i] = false;

	// Pass 1: Humans (solo -> CT; 2+ humans -> respect chosen team T or CT)
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
			continue;

		g_bBotSteerActive[id] = false;
		new CsTeams:t = cs_get_user_team(id);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
			continue;

		if (bSoloHuman && t != CS_TEAM_CT)
		{
			cs_set_user_team(id, CS_TEAM_CT);
			t = CS_TEAM_CT;
		}

		if (t == CS_TEAM_T && defCnt > 0)
		{
			new sIdx = defOrder[defAssigned % defCnt];
			defAssigned++;
			RespawnAndPlace(id,
				g_vDefSpawns[nextSite][sIdx],
				g_flDefYaws[nextSite][sIdx],
				false);
		}
		else if (g_iAtkCount[nextSite] > 0)
		{
			new aIdx = atkSpawnCursor % g_iAtkCount[nextSite];
			atkSpawnCursor++;
			RespawnAndPlace(id,
				g_vAtkSpawns[nextSite][aIdx],
				g_flAtkYaws[nextSite][aIdx],
				false);
		}
	}

	// Pass 2: Bots fill defender (or attacker if all humans are T) slots up to desiredBots
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id))
			continue;

		g_bBotSteerActive[id] = false;
		if (cs_get_user_team(id) != botTeam)
			cs_set_user_team(id, botTeam);

		if (botAssigned < desiredBots && ((botTeam == CS_TEAM_T && defCnt > 0) || (botTeam == CS_TEAM_CT && g_iAtkCount[nextSite] > 0)))
		{
			if (botTeam == CS_TEAM_T)
			{
				new sIdx = defOrder[(defAssigned + botAssigned) % defCnt];
				RespawnAndPlace(id,
					g_vDefSpawns[nextSite][sIdx],
					g_flDefYaws[nextSite][sIdx],
					true);

				// Half anchor tight to site, half roam near site approaches
				g_iBotRole[id] = (botAssigned < (desiredBots + 1) / 2) ? ROLE_ANCHOR : ROLE_ROAMER;
				g_bBotReturning[id] = false;
				AssignNewBotGoal(id, g_flRoundStartTime, false);
			}
			else
			{
				new aIdx = atkSpawnCursor % g_iAtkCount[nextSite];
				atkSpawnCursor++;
				RespawnAndPlace(id,
					g_vAtkSpawns[nextSite][aIdx],
					g_flAtkYaws[nextSite][aIdx],
					true);

				g_iBotRole[id] = ROLE_ROAMER;
				g_bBotReturning[id] = false;
				g_vBotGoal[id][0] = g_vBombWorldPos[0];
				g_vBotGoal[id][1] = g_vBombWorldPos[1];
				g_vBotGoal[id][2] = g_vBombWorldPos[2];
			}

			pev(id, pev_origin, g_vBotLastPos[id]);
			g_flBotLastMoveTime[id] = g_flRoundStartTime;
			botAssigned++;
		}
		else if (is_user_alive(id))
		{
			user_silentkill(id);
		}
	}

	// Spawn planted C4 at plant_pos
	SpawnPlantedC4(nextSite);
	SendRetakeHUD(1);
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
	vSpawn[2] = vOrigin[2] + 15.0;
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

	// If engine spawned a newly added bot outside StartRetakeRound during live play:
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
			if (botTeam == CS_TEAM_T && g_iDefCount[g_iCurrentSite] > 0)
			{
				new sIdx = random_num(0, g_iDefCount[g_iCurrentSite] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vDefSpawns[g_iCurrentSite][sIdx][0];
				vSpawn[1] = g_vDefSpawns[g_iCurrentSite][sIdx][1];
				vSpawn[2] = g_vDefSpawns[g_iCurrentSite][sIdx][2] + 15.0;
				vAng[0] = 0.0;
				vAng[1] = g_flDefYaws[g_iCurrentSite][sIdx];
				vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, true);
				g_iBotRole[id] = (CountAliveBots() % 2 == 0) ? ROLE_ANCHOR : ROLE_ROAMER;
				g_bBotReturning[id] = false;
				AssignNewBotGoal(id, get_gametime(), false);
				pev(id, pev_origin, g_vBotLastPos[id]);
				g_flBotLastMoveTime[id] = get_gametime();
			}
			else if (botTeam == CS_TEAM_CT && g_iAtkCount[g_iCurrentSite] > 0)
			{
				new aIdx = random_num(0, g_iAtkCount[g_iCurrentSite] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vAtkSpawns[g_iCurrentSite][aIdx][0];
				vSpawn[1] = g_vAtkSpawns[g_iCurrentSite][aIdx][1];
				vSpawn[2] = g_vAtkSpawns[g_iCurrentSite][aIdx][2] + 15.0;
				vAng[0] = 0.0;
				vAng[1] = g_flAtkYaws[g_iCurrentSite][aIdx];
				vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, true);
				g_iBotRole[id] = ROLE_ROAMER;
				g_bBotReturning[id] = false;
				g_vBotGoal[id][0] = g_vBombWorldPos[0];
				g_vBotGoal[id][1] = g_vBombWorldPos[1];
				g_vBotGoal[id][2] = g_vBombWorldPos[2];
				pev(id, pev_origin, g_vBotLastPos[id]);
				g_flBotLastMoveTime[id] = get_gametime();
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
			if (t == CS_TEAM_T && g_iDefCount[g_iCurrentSite] > 0)
			{
				new sIdx = random_num(0, g_iDefCount[g_iCurrentSite] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vDefSpawns[g_iCurrentSite][sIdx][0];
				vSpawn[1] = g_vDefSpawns[g_iCurrentSite][sIdx][1];
				vSpawn[2] = g_vDefSpawns[g_iCurrentSite][sIdx][2] + 15.0;
				vAng[0] = 0.0;
				vAng[1] = g_flDefYaws[g_iCurrentSite][sIdx];
				vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, false);
			}
			else if (t == CS_TEAM_CT && g_iAtkCount[g_iCurrentSite] > 0)
			{
				new aIdx = random_num(0, g_iAtkCount[g_iCurrentSite] - 1);
				new Float:vSpawn[3], Float:vAng[3];
				vSpawn[0] = g_vAtkSpawns[g_iCurrentSite][aIdx][0];
				vSpawn[1] = g_vAtkSpawns[g_iCurrentSite][aIdx][1];
				vSpawn[2] = g_vAtkSpawns[g_iCurrentSite][aIdx][2] + 15.0;
				vAng[0] = 0.0;
				vAng[1] = g_flAtkYaws[g_iCurrentSite][aIdx];
				vAng[2] = 0.0;
				engfunc(EngFunc_SetOrigin, id, vSpawn);
				set_pev(id, pev_angles, vAng);
				set_pev(id, pev_fixangle, 1);
				EquipRetakeLoadout(id, false);
			}
		}
	}
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
	if (!g_bModeActive || g_iRoundState != RETAKE_LIVE)
		return;

	g_bBotSteerActive[victim] = false;
	g_bDiedThisRound[victim] = true;

	if (g_iDefuser == victim)
		CancelDefuse(true);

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

	for (new i = 1; i <= 32; i++)
		g_bBotSteerActive[i] = false;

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

	// Mark round ended BEFORE applying blast damage so OnPlayerKilled_Post won't double-trigger EndRetakeRound
	g_iRoundState = RETAKE_ROUND_END;
	CancelDefuse(true);

	for (new i = 1; i <= 32; i++)
	{
		g_bBotSteerActive[i] = false;
		g_bBotReturning[i] = false;
	}

	new Float:vPos[3];
	vPos[0] = g_vBombWorldPos[0];
	vPos[1] = g_vBombWorldPos[1];
	vPos[2] = g_vBombWorldPos[2] + 18.0;

	// Double explosion visual for authentic C4 feel
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2]);
	write_short(g_iExplodeSprite);
	write_byte(60); // scale
	write_byte(14); // framerate
	write_byte(0);  // flags
	message_end();

	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2] + 48.0);
	write_short(g_iExplodeSprite);
	write_byte(45); // scale
	write_byte(16); // framerate
	write_byte(0);  // flags
	message_end();

	emit_sound(0, CHAN_STATIC, "weapons/c4_explode1.wav", 0.95, ATTN_NONE, 0, PITCH_NORM);

	// Authentic CS 1.6 C4 blast radius damage (1750u radius, 500 max dmg)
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
			// Quadratic-blended curve: ~500 dmg at 0u, ~200 dmg at 650u, ~110 dmg at 930u (lethal across site & nearby approaches)
			new Float:dmg = C4_EXPLODE_MAX_DMG * falloff * (0.35 + 0.65 * falloff);
			if (dmg >= 1.0)
			{
				ExecuteHamB(Ham_TakeDamage, i, inflictor, 0, dmg, DMG_BLAST);
			}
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

	// Trace straight down from plant_pos to rest C4 cleanly on the actual floor (never floating in mid-air)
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

	// Read back final grounded origin so HUD marker, glow, defuse & blast match exact model position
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
	{
		set_pev(g_iBombEnt, pev_flags, pev(g_iBombEnt, pev_flags) | FL_KILLME);
	}
	g_iBombEnt = 0;

	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "retake_c4")) > 0)
	{
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
	}
}

stock CleanDroppedEntities()
{
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "weaponbox")) > 0)
	{
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
	}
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

public Fwd_CmdStart(id, uc_handle, seed)
{
	if (!g_bModeActive || g_iRoundState != RETAKE_LIVE || !is_user_alive(id))
		return FMRES_IGNORED;

	new Float:curTime = get_gametime();
	new buttons = get_uc(uc_handle, UC_Buttons);

	// 1. Human: track CT gunfire & handle C4 defuse (+use within 64u for 5.0s, CT only)
	if (!is_user_bot(id))
	{
		if (cs_get_user_team(id) != CS_TEAM_CT)
			return FMRES_IGNORED;

		if (buttons & IN_ATTACK)
		{
			pev(id, pev_origin, g_vLastGunfirePos);
			g_flLastGunfireTime = curTime;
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
				// Hold position while defusing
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

	// 2. T Bot: per-bot FM_CmdStart site-leash & smart rotation steering (yields on LOS or arrival)
	if (g_bBotSteerActive[id])
	{
		new Float:vBotPos[3];
		pev(id, pev_origin, vBotPos);

		if (BotHasLOSToHuman(id))
		{
			g_bBotSteerActive[id] = false;
			g_bBotReturning[id] = false;
			return FMRES_IGNORED;
		}

		// If returning from too far away, yield back to YaPB once comfortably back near site
		if (g_bBotReturning[id])
		{
			new Float:targetLeash = (g_iBotRole[id] == ROLE_ANCHOR) ? 340.0 : 500.0;
			if (get_distance_f(vBotPos, g_vBombWorldPos) <= targetLeash || get_distance_f(vBotPos, g_vBotGoal[id]) < 90.0)
			{
				g_bBotSteerActive[id] = false;
				g_bBotReturning[id] = false;
				return FMRES_IGNORED;
			}
		}
		else if (get_distance_f(vBotPos, g_vBotGoal[id]) < 88.0)
		{
			g_bBotSteerActive[id] = false;
			return FMRES_IGNORED;
		}

		SteerBotToward(id, uc_handle, g_vBotGoal[id], 240.0, curTime);
		return FMRES_HANDLED;
	}

	return FMRES_IGNORED;
}

stock UpdateBotSteering(Float:curTime)
{
	new maxp = get_maxplayers();

	// Pick at most ONE closest roamer to investigate recent gunfire (prevents whole team piling through one window)
	if (g_flLastGunfireTime > 0.0 && (curTime - g_flLastGunfireTime) <= 6.0)
	{
		if (g_iInvestigatorBot <= 0 || !is_user_alive(g_iInvestigatorBot))
		{
			new bestBot = 0;
			new Float:bestDist = 99999.0;
			for (new b = 1; b <= maxp; b++)
			{
				if (!is_user_alive(b) || !is_user_bot(b) || g_iBotRole[b] != ROLE_ROAMER)
					continue;
				new Float:vB[3];
				pev(b, pev_origin, vB);
				new Float:d = get_distance_f(vB, g_vLastGunfirePos);
				if (d < bestDist)
				{
					bestDist = d;
					bestBot = b;
				}
			}
			g_iInvestigatorBot = bestBot;
		}
	}
	else
	{
		g_iInvestigatorBot = 0;
	}

	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id) || !is_user_alive(id))
			continue;

		if (cs_get_user_team(id) == CS_TEAM_CT)
		{
			g_bBotSteerActive[id] = false;
			continue;
		}

		new Float:vPos[3];
		pev(id, pev_origin, vPos);

		// Yield immediately if bot has direct LOS to human CT
		if (BotHasLOSToHuman(id))
		{
			g_bBotSteerActive[id] = false;
			g_bBotReturning[id] = false;
			continue;
		}

		// Urgent: if CT is actively defusing the C4, rush back to contest bomb!
		if (g_bDefusing)
		{
			g_vBotGoal[id][0] = g_vBombWorldPos[0];
			g_vBotGoal[id][1] = g_vBombWorldPos[1];
			g_vBotGoal[id][2] = g_vBombWorldPos[2];
			g_bBotSteerActive[id] = true;
			g_bBotReturning[id] = true;
			continue;
		}

		// Site Leash: prevent YaPB bots from wandering far away from the planted site
		new Float:distToBomb = get_distance_f(vPos, g_vBombWorldPos);
		new Float:maxLeash = (g_iBotRole[id] == ROLE_ANCHOR) ? 460.0 : 680.0;
		if (distToBomb > maxLeash)
		{
			if (!g_bBotReturning[id])
			{
				PickBestReturnPoint(id, vPos);
				g_bBotReturning[id] = true;
				g_bBotSteerActive[id] = true;
			}
			continue;
		}

		// Rotate patrol goal periodically
		if (curTime >= g_flBotGoalSwitchTime[id])
		{
			AssignNewBotGoal(id, curTime, (id == g_iInvestigatorBot));
		}

		// Track movement displacement
		if (get_distance_f(vPos, g_vBotLastPos[id]) >= 24.0)
		{
			g_vBotLastPos[id][0] = vPos[0];
			g_vBotLastPos[id][1] = vPos[1];
			g_vBotLastPos[id][2] = vPos[2];
			g_flBotLastMoveTime[id] = curTime;
		}

		// Anti-AFK: if idle >= 2.2s without LOS, rotate smoothly to another site cover point
		if (curTime - g_flBotLastMoveTime[id] >= 2.2)
		{
			if (get_distance_f(vPos, g_vBotGoal[id]) < 96.0)
				AssignNewBotGoal(id, curTime, (id == g_iInvestigatorBot));
			g_bBotSteerActive[id] = true;
		}
	}
}

stock PickBestReturnPoint(bot, const Float:vBotPos[3])
{
	new site = g_iCurrentSite;
	new Float:bestScore = 999999.0;
	new Float:vBest[3];
	vBest[0] = g_vBombWorldPos[0];
	vBest[1] = g_vBombWorldPos[1];
	vBest[2] = g_vBombWorldPos[2];

	// Prefer a patrol/defense point near the site that has clean line-of-sight from the bot
	new Float:vEye[3];
	vEye[0] = vBotPos[0]; vEye[1] = vBotPos[1]; vEye[2] = vBotPos[2] + 32.0;

	for (new i = 0; i < g_iPatrolCount[site]; i++)
	{
		new Float:d = get_distance_f(vBotPos, g_vPatrolPts[site][i]);
		new Float:vPt[3];
		vPt[0] = g_vPatrolPts[site][i][0];
		vPt[1] = g_vPatrolPts[site][i][1];
		vPt[2] = g_vPatrolPts[site][i][2] + 32.0;
		engfunc(EngFunc_TraceLine, vEye, vPt, IGNORE_MONSTERS, bot, 0);
		new Float:frac;
		get_tr2(0, TR_flFraction, frac);
		new Float:score = d - ((frac >= 0.95) ? 450.0 : 0.0);
		if (score < bestScore)
		{
			bestScore = score;
			vBest[0] = g_vPatrolPts[site][i][0];
			vBest[1] = g_vPatrolPts[site][i][1];
			vBest[2] = g_vPatrolPts[site][i][2];
		}
	}

	g_vBotGoal[bot][0] = vBest[0];
	g_vBotGoal[bot][1] = vBest[1];
	g_vBotGoal[bot][2] = vBest[2];
}

stock AssignNewBotGoal(bot, Float:curTime, bool:allowInvestigate)
{
	g_flBotGoalSwitchTime[bot] = curTime + random_float(2.8, 4.5);
	new site = g_iCurrentSite;

	// If designated roamer investigates gunfire: route to the site patrol/doorway point closest to gunfire
	// (instead of beelining straight through walls or jumping through kitchen windows!)
	if (allowInvestigate && g_flLastGunfireTime > 0.0 && (curTime - g_flLastGunfireTime) <= 6.0)
	{
		new Float:bestD = 999999.0;
		new bool:foundPt = false;
		new Float:vPick[3];

		for (new i = 0; i < g_iPatrolCount[site]; i++)
		{
			new Float:d = get_distance_f(g_vPatrolPts[site][i], g_vLastGunfirePos);
			if (d < bestD)
			{
				bestD = d;
				vPick[0] = g_vPatrolPts[site][i][0];
				vPick[1] = g_vPatrolPts[site][i][1];
				vPick[2] = g_vPatrolPts[site][i][2];
				foundPt = true;
			}
		}
		for (new i = 0; i < g_iDefCount[site]; i++)
		{
			new Float:d = get_distance_f(g_vDefSpawns[site][i], g_vLastGunfirePos);
			if (d < bestD)
			{
				bestD = d;
				vPick[0] = g_vDefSpawns[site][i][0];
				vPick[1] = g_vDefSpawns[site][i][1];
				vPick[2] = g_vDefSpawns[site][i][2];
				foundPt = true;
			}
		}

		if (foundPt)
		{
			g_vBotGoal[bot][0] = vPick[0];
			g_vBotGoal[bot][1] = vPick[1];
			g_vBotGoal[bot][2] = vPick[2];
			return;
		}
	}

	if (g_iPatrolCount[site] > 0 && random_num(1, 100) <= 80)
	{
		new idx = random_num(0, g_iPatrolCount[site] - 1);
		g_vBotGoal[bot][0] = g_vPatrolPts[site][idx][0];
		g_vBotGoal[bot][1] = g_vPatrolPts[site][idx][1];
		g_vBotGoal[bot][2] = g_vPatrolPts[site][idx][2];
	}
	else if (g_iDefCount[site] > 0)
	{
		new idx = random_num(0, g_iDefCount[site] - 1);
		g_vBotGoal[bot][0] = g_vDefSpawns[site][idx][0];
		g_vBotGoal[bot][1] = g_vDefSpawns[site][idx][1];
		g_vBotGoal[bot][2] = g_vDefSpawns[site][idx][2];
	}
	else
	{
		g_vBotGoal[bot][0] = g_vBombWorldPos[0];
		g_vBotGoal[bot][1] = g_vBombWorldPos[1];
		g_vBotGoal[bot][2] = g_vBombWorldPos[2];
	}
}

stock bool:BotHasLOSToHuman(bot)
{
	new Float:vBotEye[3], Float:vView[3];
	pev(bot, pev_origin, vBotEye);
	pev(bot, pev_view_ofs, vView);
	vBotEye[0] += vView[0];
	vBotEye[1] += vView[1];
	vBotEye[2] += vView[2];

	new CsTeams:botTeam = cs_get_user_team(bot);
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || cs_get_user_team(i) == botTeam)
			continue;

		new Float:vHumEye[3], Float:vHView[3];
		pev(i, pev_origin, vHumEye);
		pev(i, pev_view_ofs, vHView);
		vHumEye[0] += vHView[0];
		vHumEye[1] += vHView[1];
		vHumEye[2] += vHView[2];

		engfunc(EngFunc_TraceLine, vBotEye, vHumEye, IGNORE_MONSTERS, bot, 0);
		new Float:frac;
		get_tr2(0, TR_flFraction, frac);
		if (frac >= 0.97)
			return true;
	}
	return false;
}

stock SteerBotToward(id, uc_handle, const Float:vGoal[3], Float:fwdSpeed, Float:curTime)
{
	new Float:vPos[3];
	pev(id, pev_origin, vPos);

	new Float:dx = vGoal[0] - vPos[0];
	new Float:dy = vGoal[1] - vPos[1];
	new Float:yaw = floatatan2(dy, dx, degrees);

	// Check forward hull obstacle
	new Float:rad = yaw * 3.14159265 / 180.0;
	new Float:vEnd[3];
	vEnd[0] = vPos[0] + floatcos(rad) * 44.0;
	vEnd[1] = vPos[1] + floatsin(rad) * 44.0;
	vEnd[2] = vPos[2] + 4.0;

	engfunc(EngFunc_TraceHull, vPos, vEnd, 0, HULL_HUMAN, id, 0);
	new Float:fracFwd;
	get_tr2(0, TR_flFraction, fracFwd);

	new Float:sideMove = 0.0;
	new buttons = get_uc(uc_handle, UC_Buttons);
	buttons = (buttons & ~IN_BACK) | IN_FORWARD;

	if (fracFwd < 0.92)
	{
		// Test left (+50 deg) and right (-50 deg)
		new Float:radL = (yaw + 50.0) * 3.14159265 / 180.0;
		new Float:radR = (yaw - 50.0) * 3.14159265 / 180.0;
		new Float:vL[3], Float:vR[3];
		vL[0] = vPos[0] + floatcos(radL) * 52.0;
		vL[1] = vPos[1] + floatsin(radL) * 52.0;
		vL[2] = vPos[2] + 4.0;
		vR[0] = vPos[0] + floatcos(radR) * 52.0;
		vR[1] = vPos[1] + floatsin(radR) * 52.0;
		vR[2] = vPos[2] + 4.0;

		engfunc(EngFunc_TraceHull, vPos, vL, 0, HULL_HUMAN, id, 0);
		new Float:fracL;
		get_tr2(0, TR_flFraction, fracL);

		engfunc(EngFunc_TraceHull, vPos, vR, 0, HULL_HUMAN, id, 0);
		new Float:fracR;
		get_tr2(0, TR_flFraction, fracR);

		if (fracL >= fracR)
		{
			yaw += 40.0;
			sideMove = -210.0; // strafe left around doorway/wall
		}
		else
		{
			yaw -= 40.0;
			sideMove = 210.0; // strafe right around doorway/wall
		}
	}

	#pragma unused curTime

	new Float:vNewAng[3];
	vNewAng[0] = 0.0;
	vNewAng[1] = yaw;
	vNewAng[2] = 0.0;
	set_uc(uc_handle, UC_ViewAngles, vNewAng);
	set_uc(uc_handle, UC_ForwardMove, fwdSpeed);
	set_uc(uc_handle, UC_SideMove, sideMove);
	set_uc(uc_handle, UC_Buttons, buttons);
}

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
	if (cvar_exists("yb_quota"))
		set_cvar_num("yb_quota", desiredBots);
	server_cmd("yb_quota %d", desiredBots);

	if (desiredBots == 0)
	{
		for (new i = 0; i < botCount; i++)
		{
			server_cmd("kick #%d", get_user_userid(botList[i]));
		}
	}
	else if (botCount > desiredBots)
	{
		for (new i = desiredBots; i < botCount; i++)
		{
			server_cmd("kick #%d", get_user_userid(botList[i]));
		}
	}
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

stock LoadRetakeConfig()
{
	for (new s = 0; s < 2; s++)
	{
		g_bSiteValid[s] = false;
		g_iDefCount[s] = 0;
		g_iAtkCount[s] = 0;
		g_iPatrolCount[s] = 0;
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
			new line[160], key[32], a1[24], a2[24], a3[24], a4[24];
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

				key[0] = 0; a1[0] = 0; a2[0] = 0; a3[0] = 0; a4[0] = 0;
				parse(line, key, charsmax(key), a1, charsmax(a1), a2, charsmax(a2), a3, charsmax(a3), a4, charsmax(a4));

				if (equali(key, "plant_pos"))
				{
					g_vPlantPos[curSite][0] = str_to_float(a1);
					g_vPlantPos[curSite][1] = str_to_float(a2);
					g_vPlantPos[curSite][2] = str_to_float(a3);
					g_bSiteValid[curSite] = true;
				}
				else if (equali(key, "def_spawn") && g_iDefCount[curSite] < MAX_DEF_SPAWNS)
				{
					new idx = g_iDefCount[curSite]++;
					g_vDefSpawns[curSite][idx][0] = str_to_float(a1);
					g_vDefSpawns[curSite][idx][1] = str_to_float(a2);
					g_vDefSpawns[curSite][idx][2] = str_to_float(a3);
					g_flDefYaws[curSite][idx] = str_to_float(a4);
				}
				else if (equali(key, "atk_spawn") && g_iAtkCount[curSite] < MAX_ATK_SPAWNS)
				{
					new idx = g_iAtkCount[curSite]++;
					g_vAtkSpawns[curSite][idx][0] = str_to_float(a1);
					g_vAtkSpawns[curSite][idx][1] = str_to_float(a2);
					g_vAtkSpawns[curSite][idx][2] = str_to_float(a3);
					g_flAtkYaws[curSite][idx] = str_to_float(a4);
				}
				else if (equali(key, "patrol_pt") && g_iPatrolCount[curSite] < MAX_PATROL_PTS)
				{
					new idx = g_iPatrolCount[curSite]++;
					g_vPatrolPts[curSite][idx][0] = str_to_float(a1);
					g_vPatrolPts[curSite][idx][1] = str_to_float(a2);
					g_vPatrolPts[curSite][idx][2] = str_to_float(a3);
				}
			}
			fclose(file);
			server_print("[Retake] Loaded config for %s (A valid=%d, B valid=%d)", szMap, g_bSiteValid[0], g_bSiteValid[1]);
		}
	}

	// Fallback for unlisted maps: discover func_bomb_target + CT/T spawns
	if (!g_bSiteValid[0] && !g_bSiteValid[1])
	{
		BuildFallbackRetakeSites();
	}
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

		// Populate fallback def/atk/patrol from CT & T spawns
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
		// Place def_spawns near plant_pos if clear
		g_vDefSpawns[s][0][0] = g_vPlantPos[s][0] + 64.0;
		g_vDefSpawns[s][0][1] = g_vPlantPos[s][1];
		g_vDefSpawns[s][0][2] = g_vPlantPos[s][2];
		g_flDefYaws[s][0] = 0.0;
		g_iDefCount[s] = 1;

		g_vPatrolPts[s][0][0] = g_vPlantPos[s][0];
		g_vPatrolPts[s][0][1] = g_vPlantPos[s][1];
		g_vPatrolPts[s][0][2] = g_vPlantPos[s][2];
		g_iPatrolCount[s] = 1;
		s++;
	}
}
