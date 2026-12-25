#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>
#include <fun>
#include <nvault>

native csdm_get_player_weapons(id, &prim, &sec);
native caster_pvs_set_esca_box(host, Float:until_time);

#define PLUGIN "Mode: Escalation"
#define VERSION "1.0"
#define AUTHOR "AI"

#define MODE_ESCALATION 2
#define MAX_ESCA_SPAWNS 128
#define MAX_WAVE_BOTS 5
#define WAVE_INTERMISSION_DELAY 1.0
#define DEATH_RESET_DELAY 1.5

enum {
	ESCA_IDLE = 0,
	ESCA_FIGHTING = 1,
	ESCA_INTERMISSION = 2
};

#define TASK_ESCA_THINK      8400
#define TASK_NEXT_WAVE       8401
#define TASK_DEATH_RESET     8402
#define TASK_FIX_HUMAN_ANGLE 8403

// CVars
new g_pCvarGameMode;
new g_pCvarAbilitiesEnable;
new g_pCvarCustomModels;
new g_pCvarEscaSpawnBox;
new g_pCvarEscaSpawnBoxDur;
new g_msgCurWeapon;
new bool:g_bHasCsdm = true;
new bool:g_bHasUnblocker = true;

// Vault for best_streak
new g_hVault = INVALID_HANDLE;

// Spawn pool (perimeter cover spawns only, never arena center)
new Float:g_vSpawns[MAX_ESCA_SPAWNS][3];
new Float:g_flSpawnYaws[MAX_ESCA_SPAWNS];
new g_iSpawnCount = 0;
new Float:g_vCenterAnchor[3];
new bool:g_bHasCenterAnchor = false;
new g_iLastHumanSpawnIdx = -1;
new Float:g_vPendingPlayerFace[33][3];
new bool:g_bHasPendingPlayerFace[33];

// Wave & streak state
new bool:g_bModeActive = false;
new g_iState = ESCA_IDLE;
new g_iWave = 1;
new g_iStreak = 0;
new g_iBestStreak[33];
new g_iWaveTargetBots = 1;
new g_iWaveSpawnedCount = 0;
new bool:g_bWaveSpawnsReady = false;
new Float:g_vWaveSpawns[MAX_WAVE_BOTS][3];
new Float:g_flWaveYaws[MAX_WAVE_BOTS];
new Float:g_flWaveStartTime = 0.0;
new Float:g_flNextBotReconcile = 0.0;
new bool:g_bAllowSpawn[33];
new bool:g_bDiedThisWave[33];
new bool:g_bBotUsedThisWave[33];
new bool:g_bBotAliveInWave[33];
new bool:g_bBotsKicked = false;
new g_iManualBotOverride = -1;

// Player preferred weapons (synced via csdm_core native & csdm_set_* commands)
new g_iPlayerPrimary[33];
new g_iPlayerSecondary[33];
new const g_szPrimaryEnts[][] = { "weapon_m4a1", "weapon_ak47", "weapon_awp", "weapon_scout", "weapon_famas", "weapon_mp5navy", "weapon_m3" };
new const g_szSecondaryEnts[][] = { "weapon_deagle", "weapon_usp", "weapon_glock18" };
new const g_iMaxClip[31] = {
	0, 13, 0, 10, 1, 7, 1, 30, 30, 1, 30, 20, 25, 30, 35, 25, 12, 20, 10, 30, 100, 8, 30, 30, 20, 2, 7, 30, 30, 0, 50
};

// Per-bot FM_CmdStart anti-stall push
new Float:g_vBotLastPos[33][3];
new Float:g_flBotLastMoveTime[33];
new Float:g_flBotJumpCooldown[33];
new bool:g_bBotSteerActive[33];

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (trap == 0)
	{
		if (equal(name, "csdm_get_player_weapons"))
		{
			g_bHasCsdm = false;
			return PLUGIN_HANDLED;
		}
		if (equal(name, "caster_pvs_set_esca_box"))
		{
			g_bHasUnblocker = false;
			return PLUGIN_HANDLED;
		}
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	precache_sound("buttons/blip2.wav");
	precache_model("models/player/asuka/asuka.mdl");
	precache_model("models/player/asuka_white/asuka_white.mdl");
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarEscaSpawnBox = register_cvar("esca_spawn_box", "0");
	g_pCvarEscaSpawnBoxDur = register_cvar("esca_spawn_box_dur", "1.2");

	register_clcmd("esca_set_spawn_box", "Cmd_SetSpawnBox");
	register_srvcmd("esca_set_spawn_box", "Cmd_SrvSetSpawnBox");

	register_clcmd("csdm_set_primary", "Cmd_HookPrimary");
	register_clcmd("csdm_set_secondary", "Cmd_HookSecondary");
	register_clcmd("csdm_set_weapons", "Cmd_HookWeapons");

	register_concmd("csdm_bot_add", "Cmd_EscaBotAdd");
	register_concmd("csdm_bot_kick", "Cmd_EscaBotKick");
	register_concmd("csdm_bot_kickall", "Cmd_EscaBotKickAll");
	register_clcmd("say /botadd", "Cmd_EscaBotAdd");
	register_clcmd("say /botkick", "Cmd_EscaBotKick");
	register_clcmd("say /botkickall", "Cmd_EscaBotKickAll");

	// Seamless late team-join support (mirrors csdm_core so human never gets stuck dead in spectator)
	register_clcmd("chooseteam", "Cmd_ModeTeamJoin");
	register_clcmd("jointeam", "Cmd_ModeTeamJoin");
	register_clcmd("joinclass", "Cmd_ModeJoinClass");
	register_clcmd("menuselect", "Cmd_ModeJoinClass");
	register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");

	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
	register_forward(FM_CmdStart, "Fwd_CmdStart");

	g_msgCurWeapon = get_user_msgid("CurWeapon");
}

public plugin_cfg()
{
	g_hVault = nvault_open("escalation_records");
	g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable");
	g_pCvarCustomModels = get_cvar_pointer("csdm_custom_models");

	LoadEscalationSpawns();
	set_task(0.2, "Task_EscalationThink", TASK_ESCALATION_THINK_ID(), _, _, "b");
}

stock TASK_ESCALATION_THINK_ID()
{
	return TASK_ESCA_THINK;
}

public plugin_end()
{
	if (g_hVault != INVALID_HANDLE)
	{
		nvault_close(g_hVault);
		g_hVault = INVALID_HANDLE;
	}
}

public client_putinserver(id)
{
	g_bAllowSpawn[id] = false;
	g_bDiedThisWave[id] = false;
	g_bBotUsedThisWave[id] = false;
	g_bBotAliveInWave[id] = false;
	g_bHasPendingPlayerFace[id] = false;
	g_bBotSteerActive[id] = false;
	g_flBotLastMoveTime[id] = get_gametime();
	g_flBotJumpCooldown[id] = 0.0;
	g_iBestStreak[id] = 0;
	g_iPlayerPrimary[id] = 0;
	g_iPlayerSecondary[id] = 0;

	if (!is_user_bot(id))
	{
		LoadPlayerRecord(id);
		SyncPlayerWeaponsFromCore(id);
		if (g_bModeActive)
			set_task(0.5, "Task_EnsureHumanCT", id + 8450);
	}
}

public client_disconnected(id)
{
	if (g_bModeActive && g_iState == ESCA_FIGHTING && is_user_bot(id) && g_bBotAliveInWave[id] && !g_bBotsKicked && g_iManualBotOverride > 0)
	{
		if (g_iWaveSpawnedCount > 0)
			g_iWaveSpawnedCount--;
	}
	g_bAllowSpawn[id] = false;
	g_bDiedThisWave[id] = false;
	g_bBotUsedThisWave[id] = false;
	g_bBotAliveInWave[id] = false;
	g_bHasPendingPlayerFace[id] = false;
	g_bBotSteerActive[id] = false;
	if (g_bHasUnblocker && 1 <= id <= 32)
		caster_pvs_set_esca_box(id, 0.0);
	remove_task(id + 8450);
}

public Task_EnsureHumanCT(taskid)
{
	new id = taskid - 8450;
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
		if (!is_user_alive(id) && !task_exists(TASK_DEATH_RESET))
		{
			ResetToWaveOne();
		}
	}
	else if (!is_user_alive(id) && !task_exists(TASK_DEATH_RESET))
	{
		if (g_iState == ESCA_IDLE)
		{
			ResetToWaveOne();
		}
		else if (g_iState == ESCA_FIGHTING && !g_bDiedThisWave[id])
		{
			// Newly joined 2nd+ human spawns immediately into a clear perimeter spot
			g_bAllowSpawn[id] = true;
			set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
			set_pev(id, pev_flags, pev(id, pev_flags) & ~(FL_DUCKING | FL_FROZEN));
			ExecuteHamB(Ham_CS_RoundRespawn, id);
			g_bAllowSpawn[id] = false;

			if (is_user_alive(id))
			{
				new Float:vSpawn[3];
				if (PickHumanPerimeterSpawn(vSpawn, t))
				{
					set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
					engfunc(EngFunc_SetOrigin, id, vSpawn);
				}
				EquipEscalationLoadout(id, false);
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
	// Solo human: 1=T, 2=CT, 5=Auto -> force human straight into CT and launch Wave 1 (ignore 6=Spectator)
	if (teamNum == 1 || teamNum == 2 || teamNum == 5 ||
	    equali(arg, "t") || equali(arg, "terrorist") || equali(arg, "ct") || equali(arg, "auto"))
	{
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		cs_set_user_team(id, CS_TEAM_CT);
		set_pdata_int(id, 121, 0, 5);
		if (!is_user_alive(id))
		{
			remove_task(id + 8450);
			set_task(0.25, "Task_EnsureHumanCT", id + 8450);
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
		remove_task(id + 8450);
		set_task(0.3, "Task_EnsureHumanCT", id + 8450);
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
	if ((szTeam[0] == 'T' || szTeam[0] == 'C') && !task_exists(id + 8450) && !task_exists(TASK_DEATH_RESET))
	{
		set_task(0.35, "Task_EnsureHumanCT", id + 8450);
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

stock CsTeams:GetEscalationBotTeam()
{
	if (CountHumanPlayers() >= 2 && CountHumanTeam(CS_TEAM_CT) == 0 && CountHumanTeam(CS_TEAM_T) > 0)
		return CS_TEAM_CT;
	return CS_TEAM_T;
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

stock GetDesiredPoolBots()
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
		return clamp(g_iManualBotOverride, 0, MAX_WAVE_BOTS);
	return MAX_WAVE_BOTS;
}

stock GetWaveSpawnReferencePos(Float:vOut[3], CsTeams:botTeam)
{
	new refHuman = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_alive(i) && !is_user_bot(i) && !is_user_hltv(i) && cs_get_user_team(i) != botTeam)
		{
			refHuman = i;
			break;
		}
	}
	if (refHuman <= 0)
		refHuman = FindHumanPlayer();

	if (refHuman > 0)
		pev(refHuman, pev_origin, vOut);
	else if (g_iSpawnCount > 0)
		vOut = g_vSpawns[0];
	else if (g_bHasCenterAnchor)
		vOut = g_vCenterAnchor;
	else
	{
		vOut[0] = 0.0;
		vOut[1] = 0.0;
		vOut[2] = 0.0;
	}
}

public Cmd_EscaBotAdd(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;

	g_bBotsKicked = false;
	if (cvar_exists("amx_bots_paused"))
		set_cvar_num("amx_bots_paused", 0);

	new cur = (g_iManualBotOverride >= 0) ? g_iManualBotOverride : CountConnectedBots();
	g_iManualBotOverride = min(MAX_WAVE_BOTS, cur + 1);
	if (g_iState == ESCA_FIGHTING)
	{
		new wantWave = min(GetWaveTargetBots(g_iWave), g_iManualBotOverride);
		if (g_iWaveTargetBots < wantWave)
			g_iWaveTargetBots = wantWave;
		if (!g_bWaveSpawnsReady)
		{
			new CsTeams:botTeam = GetEscalationBotTeam();
			new Float:vRef[3];
			GetWaveSpawnReferencePos(vRef, botTeam);
			ComputeWaveSectorSpawns(vRef, MAX_WAVE_BOTS, botTeam);
		}
	}
	ReconcileEscalationBots();
	g_flNextBotReconcile = get_gametime() + 0.5;
	if (id > 0 && is_user_connected(id))
		client_print(id, print_chat, "[Escalation] Добавлен бот (пул: %d)", g_iManualBotOverride);
	else
		server_print("[Escalation] Добавлен бот (пул: %d)", g_iManualBotOverride);
	return PLUGIN_HANDLED;
}

public Cmd_EscaBotKick(id)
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
		ClearAllEscaSpawnBoxes();
		if (g_iState == ESCA_FIGHTING)
		{
			g_iWaveTargetBots = 0;
			g_iWaveSpawnedCount = 0;
		}
	}
	else if (g_iState == ESCA_FIGHTING)
	{
		if (g_iWaveTargetBots > g_iManualBotOverride)
			g_iWaveTargetBots = g_iManualBotOverride;
		if (g_iWaveSpawnedCount > g_iWaveTargetBots)
			g_iWaveSpawnedCount = max(0, g_iWaveTargetBots - 1);
	}
	g_flNextBotReconcile = get_gametime() + 0.5;
	if (id > 0 && is_user_connected(id))
		client_print(id, print_chat, "[Escalation] Убран бот (осталось: %d)", g_iManualBotOverride);
	else
		server_print("[Escalation] Убран бот (осталось: %d)", g_iManualBotOverride);
	return PLUGIN_HANDLED;
}

public Cmd_EscaBotKickAll(id)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;

	g_bBotsKicked = true;
	g_iManualBotOverride = 0;
	if (cvar_exists("amx_bots_paused"))
		set_cvar_num("amx_bots_paused", 1);
	g_iWaveTargetBots = 0;
	g_iWaveSpawnedCount = 0;
	ClearAllEscaSpawnBoxes();
	ReconcileEscalationBots();
	if (id > 0 && is_user_connected(id))
		client_print(id, print_chat, "[Escalation] Все боты убраны");
	else
		server_print("[Escalation] Все боты убраны");
	return PLUGIN_HANDLED;
}

public Cmd_SetSpawnBox(id)
{
	ApplySpawnBoxCommand();
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetSpawnBox()
{
	ApplySpawnBoxCommand();
	return PLUGIN_HANDLED;
}

stock ApplySpawnBoxCommand()
{
	new arg1[16], arg2[16];
	read_argv(1, arg1, charsmax(arg1));
	read_argv(2, arg2, charsmax(arg2));

	if (arg1[0] && g_pCvarEscaSpawnBox)
	{
		new en = clamp(str_to_num(arg1), 0, 1);
		set_pcvar_num(g_pCvarEscaSpawnBox, en);
		if (en == 0)
			ClearAllEscaSpawnBoxes();
	}
	if (arg2[0] && g_pCvarEscaSpawnBoxDur)
	{
		new Float:dur = floatclamp(str_to_float(arg2), 0.5, 2.0);
		set_pcvar_float(g_pCvarEscaSpawnBoxDur, dur);
	}
}

stock SendDirectorPacketTo(id, const packet[], msgType = MSG_ONE)
{
	new len = strlen(packet) + 31;
	message_begin(msgType, 51, _, id);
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

stock ClearAllEscaSpawnBoxes()
{
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (g_bHasUnblocker)
			caster_pvs_set_esca_box(i, 0.0);
		if (is_user_connected(i) && !is_user_bot(i))
			SendDirectorPacketTo(i, "ESCB:0:0", MSG_ONE);
	}
}

stock TriggerEscaSpawnBoxes(CsTeams:botTeam)
{
	if (!g_pCvarEscaSpawnBox || get_pcvar_num(g_pCvarEscaSpawnBox) <= 0)
		return;

	new Float:dur = g_pCvarEscaSpawnBoxDur ? floatclamp(get_pcvar_float(g_pCvarEscaSpawnBoxDur), 0.5, 2.0) : 1.2;
	new Float:untilTime = get_gametime() + dur + 0.15;
	new teamInt = (botTeam == CS_TEAM_CT) ? 2 : 1;

	new packet[32];
	formatex(packet, charsmax(packet), "ESCB:%.2f:%d", dur, teamInt);

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i) || is_user_hltv(i))
			continue;
		new CsTeams:t = cs_get_user_team(i);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
			continue;
		if (t == botTeam)
		{
			if (g_bHasUnblocker)
				caster_pvs_set_esca_box(i, 0.0);
			continue;
		}
		if (g_bHasUnblocker)
			caster_pvs_set_esca_box(i, untilTime);
		SendDirectorPacketTo(i, packet, MSG_ONE);
	}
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

stock GetWaveTargetBots(wave)
{
	// First 2 waves are 1v1, then 1v2, 1v3, 1v4, 1v5...
	if (wave <= 2)
		return 1;
	return clamp(wave - 1, 1, MAX_WAVE_BOTS);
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

stock bool:IsModeActive()
{
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	return (g_pCvarGameMode && get_pcvar_num(g_pCvarGameMode) == MODE_ESCALATION);
}

stock ActivateEscalationMode()
{
	if (g_iSpawnCount <= 0)
		LoadEscalationSpawns();

	g_bModeActive = true;
	g_iWave = 1;
	g_iStreak = 0;
	g_iState = ESCA_IDLE;

	if (g_pCvarAbilitiesEnable)
		set_pcvar_num(g_pCvarAbilitiesEnable, 0);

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

	ReconcileEscalationBots();
	if (HasHumanInTeam())
	{
		ResetToWaveOne();
	}
}

stock DeactivateEscalationMode()
{
	g_bModeActive = false;
	g_iState = ESCA_IDLE;
	remove_task(TASK_NEXT_WAVE);
	remove_task(TASK_DEATH_RESET);
	remove_task(TASK_FIX_HUMAN_ANGLE);

	for (new i = 1; i <= 32; i++)
	{
		g_bAllowSpawn[i] = false;
		g_bDiedThisWave[i] = false;
		g_bHasPendingPlayerFace[i] = false;
		g_bBotSteerActive[i] = false;
	}

	ClearAllEscaSpawnBoxes();
	SendEscalationHUD(0);
}

public Task_EscalationThink()
{
	new bool:shouldBeActive = IsModeActive();
	if (shouldBeActive && !g_bModeActive)
	{
		if (get_gametime() < 1.35)
			return;
		ActivateEscalationMode();
		return;
	}
	else if (!shouldBeActive && g_bModeActive)
	{
		DeactivateEscalationMode();
		return;
	}

	if (!g_bModeActive)
		return;

	new Float:curTime = get_gametime();

	if (g_pCvarAbilitiesEnable && get_pcvar_num(g_pCvarAbilitiesEnable) != 0)
		set_pcvar_num(g_pCvarAbilitiesEnable, 0);

	if (curTime >= g_flNextBotReconcile)
	{
		g_flNextBotReconcile = curTime + 1.0;
		ReconcileEscalationBots();
	}

	if (g_iState == ESCA_IDLE)
	{
		if (HasHumanInTeam() && !task_exists(TASK_DEATH_RESET))
		{
			ResetToWaveOne();
			return;
		}
	}
	else if (g_iState == ESCA_FIGHTING)
	{
		UpdateBotAntiStall(curTime);

		// Refill missing wave slot if an active wave bot was kicked while pool still has bots
		if (!g_bBotsKicked && g_iWaveSpawnedCount < g_iWaveTargetBots && CountAliveBots() < g_iWaveTargetBots)
		{
			new CsTeams:botTeam = GetEscalationBotTeam();
			if (!g_bWaveSpawnsReady)
			{
				new Float:vRef[3];
				GetWaveSpawnReferencePos(vRef, botTeam);
				ComputeWaveSectorSpawns(vRef, MAX_WAVE_BOTS, botTeam);
			}
			new maxp = get_maxplayers();
			for (new pass = 0; pass < 2 && g_iWaveSpawnedCount < g_iWaveTargetBots; pass++)
			{
				for (new b = 1; b <= maxp && g_iWaveSpawnedCount < g_iWaveTargetBots; b++)
				{
					if (!is_user_connected(b) || !is_user_bot(b) || is_user_alive(b))
						continue;
					if (pass == 0 && g_bBotUsedThisWave[b])
						continue;
					SpawnBotAtWaveSlot(b, g_iWaveSpawnedCount, botTeam);
					g_iWaveSpawnedCount++;
				}
			}
		}

		// Safety check if all bots disappeared/died without OnPlayerKilled_Post catching last one
		if (curTime - g_flWaveStartTime > 1.2)
		{
			new bool:bMixedHumans = (CountHumanTeam(CS_TEAM_T) > 0 && CountHumanTeam(CS_TEAM_CT) > 0);
			if (bMixedHumans)
			{
				if (CountAliveTeam(CS_TEAM_CT) == 0)
				{
					g_iState = ESCA_INTERMISSION;
					g_iStreak = 0;
					g_iWave = 1;
					ClearAllEscaSpawnBoxes();
					client_print(0, print_center, "TERRORISTS WIN! Resetting...");
					SendEscalationHUD(1);
					remove_task(TASK_NEXT_WAVE);
					remove_task(TASK_DEATH_RESET);
					set_task(DEATH_RESET_DELAY, "Task_DeathReset", TASK_DEATH_RESET);
					return;
				}
				else if (CountAliveTeam(CS_TEAM_T) == 0)
				{
					if (!g_bBotsKicked && g_iWaveTargetBots > 0)
					{
						HandleWaveCleared();
					}
					else
					{
						g_iState = ESCA_INTERMISSION;
						ClearAllEscaSpawnBoxes();
						client_print(0, print_center, "COUNTER-TERRORISTS WIN! Next round...");
						SendEscalationHUD(1);
						remove_task(TASK_NEXT_WAVE);
						remove_task(TASK_DEATH_RESET);
						set_task(DEATH_RESET_DELAY, "Task_DeathReset", TASK_DEATH_RESET);
					}
					return;
				}
			}
			else if (!g_bBotsKicked && g_iWaveTargetBots > 0 && CountAliveBots() == 0 && g_iWaveSpawnedCount >= g_iWaveTargetBots)
			{
				HandleWaveCleared();
				return;
			}
		}
	}

	SendEscalationHUD(1);
}

stock ResetToWaveOne()
{
	if (!g_bModeActive || !IsModeActive())
		return;

	remove_task(TASK_NEXT_WAVE);
	remove_task(TASK_DEATH_RESET);
	remove_task(TASK_FIX_HUMAN_ANGLE);

	g_iWave = 1;
	g_iStreak = 0;

	for (new i = 1; i <= 32; i++)
	{
		g_bDiedThisWave[i] = false;
		g_bHasPendingPlayerFace[i] = false;
	}

	new bool:bSoloHuman = (CountHumanPlayers() <= 1);
	new maxp = get_maxplayers();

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

		g_bAllowSpawn[id] = true;
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		set_pdata_int(id, 121, 0, 5);
		set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
		set_pev(id, pev_flags, pev(id, pev_flags) & ~(FL_DUCKING | FL_FROZEN));
		ExecuteHamB(Ham_CS_RoundRespawn, id);
		g_bAllowSpawn[id] = false;

		if (is_user_alive(id))
		{
			new Float:vHumanSpawn[3];
			if (PickHumanPerimeterSpawn(vHumanSpawn, t))
			{
				set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
				engfunc(EngFunc_SetOrigin, id, vHumanSpawn);
			}
			EquipEscalationLoadout(id, false);
		}
	}

	StartEscalationWave();

	// Orient each alive human toward the first wave bot (or opposing human / arena center)
	new bool:bAnyFace = false;
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_alive(id) || is_user_bot(id) || is_user_hltv(id))
			continue;

		new Float:vLookTarget[3];
		if (!g_bBotsKicked && g_iWaveTargetBots > 0 && g_iSpawnCount > 0)
		{
			vLookTarget = g_vWaveSpawns[0];
		}
		else
		{
			new opp = FindNearestOpposingAlivePlayer(id);
			if (opp > 0)
				pev(opp, pev_origin, vLookTarget);
			else
			{
				vLookTarget[0] = g_bHasCenterAnchor ? g_vCenterAnchor[0] : 0.0;
				vLookTarget[1] = g_bHasCenterAnchor ? g_vCenterAnchor[1] : 0.0;
				vLookTarget[2] = g_bHasCenterAnchor ? g_vCenterAnchor[2] : 32.0;
			}
		}

		FacePlayerTowardPos(id, vLookTarget);
		g_vPendingPlayerFace[id] = vLookTarget;
		g_bHasPendingPlayerFace[id] = true;
		bAnyFace = true;
	}

	if (bAnyFace)
	{
		set_task(0.06, "Task_FixHumanAngle", TASK_FIX_HUMAN_ANGLE);
	}
}

public Task_FixHumanAngle()
{
	if (!g_bModeActive)
		return;

	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp; id++)
	{
		if (!g_bHasPendingPlayerFace[id])
			continue;
		g_bHasPendingPlayerFace[id] = false;
		if (is_user_alive(id))
		{
			FacePlayerTowardPos(id, g_vPendingPlayerFace[id]);
		}
	}
}

stock FacePlayerTowardPos(id, const Float:vTarget[3])
{
	if (!is_user_alive(id))
		return;

	new Float:vPos[3];
	pev(id, pev_origin, vPos);

	new Float:vAng[3];
	vAng[0] = 0.0;
	vAng[1] = floatatan2(vTarget[1] - vPos[1], vTarget[0] - vPos[0], degrees);
	vAng[2] = 0.0;

	set_pev(id, pev_angles, vAng);
	set_pev(id, pev_v_angle, vAng);
	set_pev(id, pev_fixangle, 1);
}

stock bool:PickHumanPerimeterSpawn(Float:vOutPos[3], CsTeams:playerTeam = CS_TEAM_UNASSIGNED)
{
	if (g_iSpawnCount <= 0)
		return false;

	new clearIdx[MAX_ESCA_SPAWNS];
	new clearCount = 0;
	new safeIdx[MAX_ESCA_SPAWNS];
	new safeCount = 0;
	new maxp = get_maxplayers();

	for (new i = 0; i < g_iSpawnCount; i++)
	{
		new Float:vTest[3];
		if (!ResolveSafeSpawnPos(g_vSpawns[i], vTest))
			continue;

		clearIdx[clearCount++] = i;

		if (playerTeam == CS_TEAM_T || playerTeam == CS_TEAM_CT)
		{
			new bool:bFarFromEnemies = true;
			for (new p = 1; p <= maxp; p++)
			{
				if (!is_user_alive(p) || cs_get_user_team(p) == playerTeam)
					continue;
				new Float:vP[3];
				pev(p, pev_origin, vP);
				if (get_distance_f(vTest, vP) < 350.0)
				{
					bFarFromEnemies = false;
					break;
				}
			}
			if (bFarFromEnemies)
				safeIdx[safeCount++] = i;
		}
	}

	new chosen = -1;
	if (safeCount > 0)
	{
		if (safeCount > 1 && g_iLastHumanSpawnIdx >= 0)
		{
			for (new tries = 0; tries < 8; tries++)
			{
				new idx = safeIdx[random_num(0, safeCount - 1)];
				if (idx != g_iLastHumanSpawnIdx)
				{
					chosen = idx;
					break;
				}
			}
		}
		if (chosen < 0)
			chosen = safeIdx[random_num(0, safeCount - 1)];
	}
	else if (clearCount > 1 && g_iLastHumanSpawnIdx >= 0)
	{
		// Avoid repeating the exact same perimeter spot twice in a row
		for (new tries = 0; tries < 8; tries++)
		{
			new idx = clearIdx[random_num(0, clearCount - 1)];
			if (idx != g_iLastHumanSpawnIdx)
			{
				chosen = idx;
				break;
			}
		}
	}
	if (chosen < 0)
	{
		chosen = (clearCount > 0) ? clearIdx[random_num(0, clearCount - 1)] : random_num(0, g_iSpawnCount - 1);
	}

	g_iLastHumanSpawnIdx = chosen;
	ResolveSafeSpawnPos(g_vSpawns[chosen], vOutPos);
	return true;
}

stock bool:IsEndScreenActive()
{
	return (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0);
}

public Task_StartNextWave()
{
	if (!g_bModeActive || !IsModeActive() || IsEndScreenActive())
		return;
	g_iWave++;
	StartEscalationWave();
}

public Task_DeathReset()
{
	if (!g_bModeActive || !IsModeActive() || IsEndScreenActive())
		return;
	ResetToWaveOne();
}

stock StartEscalationWave()
{
	if (IsEndScreenActive())
		return;

	g_iState = ESCA_FIGHTING;
	g_flWaveStartTime = get_gametime();
	g_bWaveSpawnsReady = false;

	for (new i = 1; i <= 32; i++)
	{
		g_bDiedThisWave[i] = false;
		g_bBotUsedThisWave[i] = false;
		g_bBotAliveInWave[i] = false;
	}

	new poolCap = GetDesiredPoolBots();
	g_iWaveTargetBots = (poolCap <= 0) ? 0 : min(GetWaveTargetBots(g_iWave), poolCap);
	g_iWaveSpawnedCount = 0;

	new maxp = get_maxplayers();
	// Respawn any dead connected humans (e.g. opposing-team human eliminated in previous wave)
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id) || is_user_alive(id))
			continue;

		new CsTeams:t = cs_get_user_team(id);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
			continue;

		g_bAllowSpawn[id] = true;
		set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1<<8), 5);
		set_pdata_int(id, 121, 0, 5);
		set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
		set_pev(id, pev_flags, pev(id, pev_flags) & ~(FL_DUCKING | FL_FROZEN));
		ExecuteHamB(Ham_CS_RoundRespawn, id);
		g_bAllowSpawn[id] = false;

		if (is_user_alive(id))
		{
			new Float:vHumanSpawn[3];
			if (PickHumanPerimeterSpawn(vHumanSpawn, t))
			{
				set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
				engfunc(EngFunc_SetOrigin, id, vHumanSpawn);
			}
			EquipEscalationLoadout(id, false);
		}
	}

	// Guarantee full HP, armor, and full ammo at the start of every wave (especially waves 2+)
	if (g_iWave > 1)
	{
		RestoreAllHumansVitals();
	}

	new CsTeams:botTeam = GetEscalationBotTeam();
	new Float:vHumanPos[3];
	GetWaveSpawnReferencePos(vHumanPos, botTeam);

	if (g_iWaveTargetBots > 0)
	{
		ComputeWaveSectorSpawns(vHumanPos, g_iWaveTargetBots, botTeam);
	}
	ReconcileEscalationBots();

	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id))
			continue;

		g_bBotSteerActive[id] = false;
		if (g_iWaveSpawnedCount < g_iWaveTargetBots)
		{
			SpawnBotAtWaveSlot(id, g_iWaveSpawnedCount, botTeam);
			g_iWaveSpawnedCount++;
		}
		else if (is_user_alive(id))
		{
			user_silentkill(id);
		}
	}

	if (g_iWaveTargetBots > 0)
	{
		TriggerEscaSpawnBoxes(botTeam);
		client_print(0, print_center, "ESCALATION WAVE %d (%dv%d)", g_iWave, max(1, CountAliveTeam(botTeam == CS_TEAM_T ? CS_TEAM_CT : CS_TEAM_T)), g_iWaveTargetBots);
	}
	else
	{
		ClearAllEscaSpawnBoxes();
		client_print(0, print_center, "ESCALATION WAVE %d (NO BOTS)", g_iWave);
	}
	SendEscalationHUD(1);
}

stock SpawnBotAtWaveSlot(bot, slot, CsTeams:botTeam = CS_TEAM_T)
{
	if (cs_get_user_team(bot) != botTeam)
		cs_set_user_team(bot, botTeam);

	g_bAllowSpawn[bot] = true;
	set_pdata_int(bot, 125, get_pdata_int(bot, 125, 5) & ~(1<<8), 5);
	set_pdata_int(bot, 121, 0, 5);
	set_pev(bot, pev_velocity, Float:{0.0, 0.0, 0.0});
	set_pev(bot, pev_flags, pev(bot, pev_flags) & ~(FL_DUCKING | FL_FROZEN));
	ExecuteHamB(Ham_CS_RoundRespawn, bot);
	g_bAllowSpawn[bot] = false;

	if (!is_user_alive(bot))
		return;

	g_bBotUsedThisWave[bot] = true;
	g_bBotAliveInWave[bot] = true;

	new safeSlot = clamp(slot, 0, MAX_WAVE_BOTS - 1);
	new Float:vSpawn[3], Float:vAng[3];
	ResolveSafeSpawnPos(g_vWaveSpawns[safeSlot], vSpawn);
	vAng[0] = 0.0;
	vAng[1] = g_flWaveYaws[safeSlot];
	vAng[2] = 0.0;

	set_pev(bot, pev_velocity, Float:{0.0, 0.0, 0.0});
	set_pev(bot, pev_maxspeed, 250.0);
	engfunc(EngFunc_SetOrigin, bot, vSpawn);
	set_pev(bot, pev_angles, vAng);
	set_pev(bot, pev_v_angle, vAng);
	set_pev(bot, pev_fixangle, 1);

	EquipEscalationLoadout(bot, true);
	pev(bot, pev_origin, g_vBotLastPos[bot]);
	g_flBotLastMoveTime[bot] = get_gametime();
}

stock ComputeWaveSectorSpawns(const Float:vPlayer[3], count, CsTeams:botTeam = CS_TEAM_T)
{
	if (g_iSpawnCount <= 0)
		return;

	g_bWaveSpawnsReady = true;

	// Build list of clear candidate spawns far from all alive opposing humans (opposite end of the arena)
	new candIdx[MAX_ESCA_SPAWNS];
	new Float:candDist[MAX_ESCA_SPAWNS];
	new candCount = 0;
	new Float:maxDist = 0.0;
	new maxp = get_maxplayers();

	for (new i = 0; i < g_iSpawnCount; i++)
	{
		new Float:vTest[3];
		if (!ResolveSafeSpawnPos(g_vSpawns[i], vTest))
			continue;

		new Float:d = get_distance_f(vTest, vPlayer);
		new bool:bTooCloseToAnyHuman = (d < 160.0);
		if (!bTooCloseToAnyHuman)
		{
			for (new p = 1; p <= maxp; p++)
			{
				if (!is_user_alive(p) || is_user_bot(p) || cs_get_user_team(p) == botTeam)
					continue;
				new Float:vP[3];
				pev(p, pev_origin, vP);
				new Float:dp = get_distance_f(vTest, vP);
				if (dp < 160.0)
				{
					bTooCloseToAnyHuman = true;
					break;
				}
				if (dp < d)
					d = dp;
			}
		}
		if (bTooCloseToAnyHuman)
			continue;

		candIdx[candCount] = i;
		candDist[candCount] = d;
		if (d > maxDist)
			maxDist = d;
		candCount++;
	}

	if (candCount == 0)
	{
		for (new s = 0; s < count; s++)
		{
			new idx = s % g_iSpawnCount;
			g_vWaveSpawns[s] = g_vSpawns[idx];
			g_flWaveYaws[s] = floatatan2(vPlayer[1] - g_vSpawns[idx][1], vPlayer[0] - g_vSpawns[idx][0], degrees);
		}
		return;
	}

	// Shuffle candidate order so opposite-end spawns vary across waves
	for (new i = candCount - 1; i > 0; i--)
	{
		new j = random_num(0, i);
		new ti = candIdx[i]; candIdx[i] = candIdx[j]; candIdx[j] = ti;
		new Float:td = candDist[i]; candDist[i] = candDist[j]; candDist[j] = td;
	}

	new bool:used[MAX_ESCA_SPAWNS];
	new chosenCount = 0;

	// Slot 0 (first bot): strictly opposite end of the map (>= 85% of maxDist)
	new Float:farThresh = maxDist * 0.85;
	for (new i = 0; i < candCount; i++)
	{
		if (candDist[i] >= farThresh)
		{
			used[i] = true;
			new sp = candIdx[i];
			g_vWaveSpawns[0] = g_vSpawns[sp];
			g_flWaveYaws[0] = floatatan2(vPlayer[1] - g_vSpawns[sp][1], vPlayer[0] - g_vSpawns[sp][0], degrees);
			chosenCount = 1;
			break;
		}
	}

	// Additional bots (slots 1..count-1): opposite half of arena, spaced apart so they don't stack
	for (new pass = 0; pass < 3 && chosenCount < count; pass++)
	{
		new Float:minPlayerDist = (pass == 0) ? (maxDist * 0.62) : ((pass == 1) ? (maxDist * 0.45) : 160.0);
		new Float:minBotSep = (pass == 0) ? 240.0 : ((pass == 1) ? 160.0 : 80.0);

		for (new i = 0; i < candCount && chosenCount < count; i++)
		{
			if (used[i] || candDist[i] < minPlayerDist)
				continue;

			new sp = candIdx[i];
			new bool:ok = true;
			for (new c = 0; c < chosenCount; c++)
			{
				if (get_distance_f(g_vSpawns[sp], g_vWaveSpawns[c]) < minBotSep)
				{
					ok = false;
					break;
				}
			}

			if (ok)
			{
				used[i] = true;
				g_vWaveSpawns[chosenCount] = g_vSpawns[sp];
				g_flWaveYaws[chosenCount] = floatatan2(vPlayer[1] - g_vSpawns[sp][1], vPlayer[0] - g_vSpawns[sp][0], degrees);
				chosenCount++;
			}
		}
	}

	// Final fallback: pick remaining unused spawns farthest from player
	while (chosenCount < count)
	{
		new bestI = -1;
		new Float:bestD = -1.0;
		for (new i = 0; i < candCount; i++)
		{
			if (!used[i] && candDist[i] > bestD)
			{
				bestD = candDist[i];
				bestI = i;
			}
		}
		if (bestI >= 0)
		{
			used[bestI] = true;
			new sp = candIdx[bestI];
			g_vWaveSpawns[chosenCount] = g_vSpawns[sp];
			g_flWaveYaws[chosenCount] = floatatan2(vPlayer[1] - g_vSpawns[sp][1], vPlayer[0] - g_vSpawns[sp][0], degrees);
		}
		else
		{
			g_vWaveSpawns[chosenCount] = g_vWaveSpawns[0];
			g_flWaveYaws[chosenCount] = g_flWaveYaws[0];
		}
		chosenCount++;
	}
}

stock Float:AngleDiffDeg(Float:a, Float:b)
{
	new Float:d = floatabs(a - b);
	while (d > 360.0) d -= 360.0;
	if (d > 180.0) d = 360.0 - d;
	return d;
}

public OnPlayerSpawn_Post(id)
{
	if (!g_bModeActive || IsEndScreenActive() || !is_user_alive(id))
		return;

	set_pev(id, pev_maxspeed, 250.0);
	if (pev(id, pev_flags) & FL_FROZEN)
		set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FROZEN);

	// If YaPB added a bot asynchronously during wave start, place it into its sector slot
	if (!g_bAllowSpawn[id] && is_user_bot(id))
	{
		new poolCap = GetDesiredPoolBots();
		if (poolCap <= 0)
		{
			user_silentkill(id);
			return;
		}
		new CsTeams:botTeam = GetEscalationBotTeam();
		if (cs_get_user_team(id) != botTeam)
			cs_set_user_team(id, botTeam);

		if (g_iState == ESCA_FIGHTING && g_iWaveSpawnedCount < g_iWaveTargetBots)
		{
			if (!g_bWaveSpawnsReady)
			{
				new Float:vRef[3];
				GetWaveSpawnReferencePos(vRef, botTeam);
				ComputeWaveSectorSpawns(vRef, MAX_WAVE_BOTS, botTeam);
			}
			new slot = clamp(g_iWaveSpawnedCount++, 0, MAX_WAVE_BOTS - 1);
			g_bBotUsedThisWave[id] = true;
			g_bBotAliveInWave[id] = true;
			new Float:vSpawn[3], Float:vAng[3];
			ResolveSafeSpawnPos(g_vWaveSpawns[slot], vSpawn);
			vAng[0] = 0.0;
			vAng[1] = g_flWaveYaws[slot];
			vAng[2] = 0.0;
			engfunc(EngFunc_SetOrigin, id, vSpawn);
			set_pev(id, pev_angles, vAng);
			set_pev(id, pev_fixangle, 1);
			EquipEscalationLoadout(id, true);
			pev(id, pev_origin, g_vBotLastPos[id]);
			g_flBotLastMoveTime[id] = get_gametime();
		}
		else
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

		new Float:vSpawn[3];
		if (PickHumanPerimeterSpawn(vSpawn, t))
		{
			set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
			engfunc(EngFunc_SetOrigin, id, vSpawn);

			if (g_iState == ESCA_FIGHTING)
			{
				new Float:vLook[3];
				if (!g_bBotsKicked && g_iWaveTargetBots > 0)
					vLook = g_vWaveSpawns[0];
				else
				{
					new opp = FindNearestOpposingAlivePlayer(id);
					if (opp > 0)
						pev(opp, pev_origin, vLook);
					else
					{
						vLook[0] = g_bHasCenterAnchor ? g_vCenterAnchor[0] : 0.0;
						vLook[1] = g_bHasCenterAnchor ? g_vCenterAnchor[1] : 0.0;
						vLook[2] = g_bHasCenterAnchor ? g_vCenterAnchor[2] : 32.0;
					}
				}
				FacePlayerTowardPos(id, vLook);
				g_vPendingPlayerFace[id] = vLook;
				g_bHasPendingPlayerFace[id] = true;
				remove_task(TASK_FIX_HUMAN_ANGLE);
				set_task(0.06, "Task_FixHumanAngle", TASK_FIX_HUMAN_ANGLE);
			}
			else
			{
				new Float:vCenter[3];
				vCenter[0] = g_bHasCenterAnchor ? g_vCenterAnchor[0] : 0.0;
				vCenter[1] = g_bHasCenterAnchor ? g_vCenterAnchor[1] : 0.0;
				vCenter[2] = g_bHasCenterAnchor ? g_vCenterAnchor[2] : 32.0;
				FacePlayerTowardPos(id, vCenter);
			}
		}
		EquipEscalationLoadout(id, false);
	}
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
	if (!g_bModeActive || g_iState != ESCA_FIGHTING)
		return;

	g_bBotSteerActive[victim] = false;
	g_bBotAliveInWave[victim] = false;
	g_bDiedThisWave[victim] = true;

	new bool:bMixedHumans = (CountHumanTeam(CS_TEAM_T) > 0 && CountHumanTeam(CS_TEAM_CT) > 0);
	if (bMixedHumans)
	{
		if (CountAliveTeam(CS_TEAM_CT) == 0)
		{
			g_iState = ESCA_INTERMISSION;
			g_iStreak = 0;
			g_iWave = 1;
			ClearAllEscaSpawnBoxes();
			client_print(0, print_center, "TERRORISTS WIN! Resetting...");
			SendEscalationHUD(1);

			remove_task(TASK_NEXT_WAVE);
			remove_task(TASK_DEATH_RESET);
			set_task(DEATH_RESET_DELAY, "Task_DeathReset", TASK_DEATH_RESET);
			return;
		}
		if (CountAliveTeam(CS_TEAM_T) == 0)
		{
			if (!g_bBotsKicked && g_iWaveTargetBots > 0)
			{
				HandleWaveCleared();
			}
			else
			{
				g_iState = ESCA_INTERMISSION;
				ClearAllEscaSpawnBoxes();
				client_print(0, print_center, "COUNTER-TERRORISTS WIN! Next round...");
				SendEscalationHUD(1);

				remove_task(TASK_NEXT_WAVE);
				remove_task(TASK_DEATH_RESET);
				set_task(DEATH_RESET_DELAY, "Task_DeathReset", TASK_DEATH_RESET);
			}
			return;
		}
		SendEscalationHUD(1);
		return;
	}

	new CsTeams:humTeam = (CountHumanTeam(CS_TEAM_CT) > 0) ? CS_TEAM_CT : CS_TEAM_T;

	if (!is_user_bot(victim))
	{
		if (CountAliveTeam(humTeam) == 0)
		{
			// All humans eliminated -> reset streak & wave 1 after 1.5s
			g_iState = ESCA_INTERMISSION;
			g_iStreak = 0;
			g_iWave = 1;
			ClearAllEscaSpawnBoxes();
			client_print(0, print_center, "ELIMINATED! Resetting to Wave 1...");
			SendEscalationHUD(1);

			remove_task(TASK_NEXT_WAVE);
			remove_task(TASK_DEATH_RESET);
			set_task(DEATH_RESET_DELAY, "Task_DeathReset", TASK_DEATH_RESET);
		}
		else
		{
			SendEscalationHUD(1);
		}
		return;
	}

	// Bot died -> check if wave cleared
	if (!g_bBotsKicked && g_iWaveTargetBots > 0 && CountAliveBots() == 0 && g_iWaveSpawnedCount >= g_iWaveTargetBots)
	{
		HandleWaveCleared();
	}
	else
	{
		SendEscalationHUD(1);
	}
}

stock HandleWaveCleared()
{
	if (g_iState != ESCA_FIGHTING)
		return;

	g_iState = ESCA_INTERMISSION;
	g_iStreak++;
	ClearAllEscaSpawnBoxes();

	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_alive(id) || is_user_bot(id) || is_user_hltv(id))
			continue;

		// Update & persist best_streak in nvault("escalation_records") for every surviving human
		if (g_iStreak > g_iBestStreak[id])
		{
			g_iBestStreak[id] = g_iStreak;
			SavePlayerRecord(id);
		}
		emit_sound(id, CHAN_STATIC, "buttons/blip2.wav", 0.45, ATTN_NORM, 0, PITCH_NORM);
	}

	// Instant 100 HP, 100 AP, full clip + reserve ammo refill (cancelling any active reload)
	RestoreAllHumansVitals();

	client_print(0, print_center, "WAVE %d CLEARED! Streak: %d", g_iWave, g_iStreak);
	SendEscalationHUD(1);

	remove_task(TASK_NEXT_WAVE);
	set_task(WAVE_INTERMISSION_DELAY, "Task_StartNextWave", TASK_NEXT_WAVE);
}

stock RestoreAllHumansVitals()
{
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_alive(id) || is_user_bot(id) || is_user_hltv(id))
			continue;

		set_user_health(id, 100);
		set_pev(id, pev_health, 100.0);
		cs_set_user_armor(id, 100, CS_ARMOR_VESTHELM);
		RefillAllWeaponsFull(id);
	}
}

stock RefillAllWeaponsFull(id)
{
	new weapons[32], num;
	get_user_weapons(id, weapons, num);

	for (new i = 0; i < num; i++)
	{
		new wpnId = weapons[i];
		if (wpnId <= 0 || wpnId >= sizeof(g_iMaxClip))
			continue;
		if (wpnId == CSW_KNIFE || wpnId == CSW_HEGRENADE || wpnId == CSW_FLASHBANG || wpnId == CSW_SMOKEGRENADE || wpnId == CSW_C4)
			continue;

		new wpnName[32];
		get_weaponname(wpnId, wpnName, charsmax(wpnName));
		new wpnEnt = find_ent_by_owner(-1, wpnName, id);
		if (wpnEnt <= 0)
		{
			wpnEnt = -1;
			while ((wpnEnt = engfunc(EngFunc_FindEntityByString, wpnEnt, "classname", wpnName)) > 0)
			{
				if (pev(wpnEnt, pev_owner) == id)
					break;
			}
		}

		if (wpnEnt > 0 && g_iMaxClip[wpnId] > 0)
		{
			// Cancel in-progress reload so it cannot overwrite the refilled clip or stall firing
			if (get_pdata_int(wpnEnt, 54, 4) != 0)
			{
				set_pdata_int(wpnEnt, 54, 0, 4);
				set_pdata_float(id, 83, 0.0, 5);
			}
			cs_set_weapon_ammo(wpnEnt, g_iMaxClip[wpnId]);
		}
		cs_set_user_bpammo(id, wpnId, 200);
	}

	// Immediately sync active weapon clip to HUD
	new curWpn = get_user_weapon(id);
	if (g_msgCurWeapon && curWpn > 0 && curWpn < sizeof(g_iMaxClip) && g_iMaxClip[curWpn] > 0)
	{
		message_begin(MSG_ONE_UNRELIABLE, g_msgCurWeapon, _, id);
		write_byte(1);
		write_byte(curWpn);
		write_byte(g_iMaxClip[curWpn]);
		message_end();
	}
}

stock EquipEscalationLoadout(id, bool:isBot)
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
		new p = random_num(0, sizeof(botPrim) - 1);
		give_item(id, botPrim[p]);
		give_item(id, "weapon_glock18");
		new wid = get_weaponid(botPrim[p]);
		if (wid) cs_set_user_bpammo(id, wid, 90);
		cs_set_user_bpammo(id, CSW_GLOCK18, 40);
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
		if (wid) cs_set_user_bpammo(id, wid, 200);
		wid = get_weaponid(g_szSecondaryEnts[sIdx]);
		if (wid) cs_set_user_bpammo(id, wid, 200);
		client_cmd(id, "%s", g_szPrimaryEnts[pIdx]);
		engclient_cmd(id, g_szPrimaryEnts[pIdx]);
	}
}

stock UpdateBotAntiStall(Float:curTime)
{
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id) || !is_user_alive(id))
			continue;

		new Float:vPos[3];
		pev(id, pev_origin, vPos);

		if (get_distance_f(vPos, g_vBotLastPos[id]) >= 24.0)
		{
			g_vBotLastPos[id][0] = vPos[0];
			g_vBotLastPos[id][1] = vPos[1];
			g_vBotLastPos[id][2] = vPos[2];
			g_flBotLastMoveTime[id] = curTime;
		}

		if (BotHasLOSToHuman(id))
		{
			g_bBotSteerActive[id] = false;
			continue;
		}

		if (curTime - g_flBotLastMoveTime[id] >= 1.8)
		{
			g_bBotSteerActive[id] = true;
		}
	}
}

public Fwd_CmdStart(id, uc_handle, seed)
{
	if (!g_bModeActive || g_iState != ESCA_FIGHTING || !is_user_alive(id) || !is_user_bot(id))
		return FMRES_IGNORED;

	if (!g_bBotSteerActive[id])
		return FMRES_IGNORED;

	if (BotHasLOSToHuman(id))
	{
		g_bBotSteerActive[id] = false;
		return FMRES_IGNORED;
	}

	new targetId = FindNearestOpposingAlivePlayer(id);
	if (targetId <= 0 || !is_user_alive(targetId))
		return FMRES_IGNORED;

	new Float:vGoal[3];
	pev(targetId, pev_origin, vGoal);
	SteerBotToward(id, uc_handle, vGoal, 250.0, get_gametime());
	return FMRES_HANDLED;
}

stock FindNearestOpposingAlivePlayer(id)
{
	new Float:vMyPos[3];
	pev(id, pev_origin, vMyPos);
	new CsTeams:myTeam = cs_get_user_team(id);
	new maxp = get_maxplayers();
	new best = 0;
	new Float:bestDist = 999999.0;

	for (new i = 1; i <= maxp; i++)
	{
		if (i == id || !is_user_alive(i))
			continue;
		new CsTeams:t = cs_get_user_team(i);
		if ((t != CS_TEAM_T && t != CS_TEAM_CT) || t == myTeam)
			continue;
		new Float:vPos[3];
		pev(i, pev_origin, vPos);
		new Float:d = get_distance_f(vMyPos, vPos);
		if (d < bestDist)
		{
			bestDist = d;
			best = i;
		}
	}
	return best;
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
			yaw += 35.0;
			sideMove = -200.0;
		}
		else
		{
			yaw -= 35.0;
			sideMove = 200.0;
		}

		if ((pev(id, pev_flags) & FL_ONGROUND) && curTime >= g_flBotJumpCooldown[id])
		{
			new Float:vHighStart[3], Float:vHighEnd[3];
			vHighStart[0] = vPos[0]; vHighStart[1] = vPos[1]; vHighStart[2] = vPos[2] + 44.0;
			vHighEnd[0] = vEnd[0]; vHighEnd[1] = vEnd[1]; vHighEnd[2] = vPos[2] + 44.0;
			engfunc(EngFunc_TraceHull, vHighStart, vHighEnd, 0, HULL_HUMAN, id, 0);
			new Float:fracHigh;
			get_tr2(0, TR_flFraction, fracHigh);
			if (fracHigh > 0.85)
			{
				buttons |= IN_JUMP;
				g_flBotJumpCooldown[id] = curTime + 0.8;
			}
		}
	}

	new Float:vNewAng[3];
	vNewAng[0] = 0.0;
	vNewAng[1] = yaw;
	vNewAng[2] = 0.0;
	set_uc(uc_handle, UC_ViewAngles, vNewAng);
	set_uc(uc_handle, UC_ForwardMove, fwdSpeed);
	set_uc(uc_handle, UC_SideMove, sideMove);
	set_uc(uc_handle, UC_Buttons, buttons);
}

stock ReconcileEscalationBots()
{
	new desiredBots = GetDesiredPoolBots();
	new bool:bSoloHuman = (CountHumanPlayers() <= 1);
	new CsTeams:botTeam = GetEscalationBotTeam();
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
			server_cmd("kick #%d", get_user_userid(botList[i]));
	}
	else if (botCount > desiredBots)
	{
		for (new i = desiredBots; i < botCount; i++)
			server_cmd("kick #%d", get_user_userid(botList[i]));
	}
}

stock FindHumanPlayer()
{
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i))
			return i;
	}
	return 0;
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

stock SendEscalationHUD(active)
{
	new maxp = get_maxplayers();
	new msgType = active ? MSG_ONE_UNRELIABLE : MSG_ONE;
	new aliveBots = active ? CountAliveBots() : 0;

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;

		new best = g_iBestStreak[i];
		if (g_iStreak > best) best = g_iStreak;

		new packet[128];
		formatex(packet, charsmax(packet), "ESCA:%d:%d:%d:%d:%d:%d",
			active,
			active ? g_iWave : 0,
			aliveBots,
			active ? g_iStreak : 0,
			active ? best : 0,
			active ? g_iState : 0);

		new len = strlen(packet) + 31;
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

stock bool:ResolveSafeSpawnPos(const Float:vBase[3], Float:vOut[3])
{
	static const Float:flOffsets[] = { 10.0, 6.0, 2.0, 0.0 };
	for (new i = 0; i < sizeof(flOffsets); i++)
	{
		new Float:vTest[3];
		vTest[0] = vBase[0];
		vTest[1] = vBase[1];
		vTest[2] = vBase[2] + flOffsets[i];
		engfunc(EngFunc_TraceHull, vTest, vTest, 0, HULL_HUMAN, 0, 0);
		if (!get_tr2(0, TR_StartSolid) && !get_tr2(0, TR_AllSolid))
		{
			vOut = vTest;
			return true;
		}
	}
	vOut[0] = vBase[0];
	vOut[1] = vBase[1];
	vOut[2] = vBase[2] + 2.0;
	return false;
}

stock bool:IsDuplicateSpawn(const Float:vPos[3], Float:minDist)
{
	for (new i = 0; i < g_iSpawnCount; i++)
	{
		if (get_distance_f(vPos, g_vSpawns[i]) < minDist)
			return true;
	}
	return false;
}

stock LoadEscalationSpawns()
{
	g_iSpawnCount = 0;
	g_bHasCenterAnchor = false;
	g_iLastHumanSpawnIdx = -1;

	new szMap[32], szCfgDir[64], szEscaFile[128], szFile[128];
	get_mapname(szMap, charsmax(szMap));
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));

	// 0. Prefer curated Escalation spawn config (configs/escalation/<map>.spawns.cfg)
	//    so 2-base aim maps aren't polluted by T-only spawns or fake center anchors.
	formatex(szEscaFile, charsmax(szEscaFile), "%s/escalation/%s.spawns.cfg", szCfgDir, szMap);
	if (file_exists(szEscaFile))
	{
		new file = fopen(szEscaFile, "rt");
		if (file)
		{
			new line[160], sx[16], sy[16], sz[16], ax[16], ay[16], az[16];
			new Float:sumX = 0.0, Float:sumY = 0.0, Float:sumZ = 0.0;
			while (!feof(file) && g_iSpawnCount < MAX_ESCA_SPAWNS)
			{
				line[0] = 0;
				fgets(file, line, charsmax(line));
				for (new k = 0; line[k]; k++)
				{
					if (line[k] == ';' || line[k] == '#')
					{
						line[k] = 0;
						break;
					}
				}
				trim(line);
				if (!line[0]) continue;
				if (parse(line, sx, 15, sy, 15, sz, 15, ax, 15, ay, 15, az, 15) < 3) continue;
				new Float:vPos[3];
				vPos[0] = str_to_float(sx);
				vPos[1] = str_to_float(sy);
				vPos[2] = str_to_float(sz);
				if (IsDuplicateSpawn(vPos, 32.0))
					continue;
				g_vSpawns[g_iSpawnCount] = vPos;
				g_flSpawnYaws[g_iSpawnCount] = str_to_float(ay);
				sumX += vPos[0];
				sumY += vPos[1];
				sumZ += vPos[2];
				g_iSpawnCount++;
			}
			fclose(file);
			if (g_iSpawnCount >= 2)
			{
				g_vCenterAnchor[0] = sumX / float(g_iSpawnCount);
				g_vCenterAnchor[1] = sumY / float(g_iSpawnCount);
				g_vCenterAnchor[2] = sumZ / float(g_iSpawnCount);
				g_bHasCenterAnchor = true;
				server_print("[Escalation] Loaded %d curated spawns for %s (center %.0f %.0f %.0f)",
					g_iSpawnCount, szMap, g_vCenterAnchor[0], g_vCenterAnchor[1], g_vCenterAnchor[2]);
				return;
			}
			g_iSpawnCount = 0;
		}
	}

	// 1. Record info_player_start only as center reference so we explicitly exclude the exposed center
	new ent = engfunc(EngFunc_FindEntityByString, -1, "classname", "info_player_start");
	if (ent > 0)
	{
		pev(ent, pev_origin, g_vCenterAnchor);
		g_bHasCenterAnchor = true;
	}

	// 2. Prefer perimeter info_player_deathmatch entities (behind cover boxes on gauntlet_arena)
	ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_deathmatch")) > 0 && g_iSpawnCount < MAX_ESCA_SPAWNS)
	{
		new Float:vPos[3], Float:vAng[3];
		pev(ent, pev_origin, vPos);
		pev(ent, pev_angles, vAng);
		if (IsDuplicateSpawn(vPos, 32.0))
			continue;
		g_vSpawns[g_iSpawnCount] = vPos;
		g_flSpawnYaws[g_iSpawnCount] = vAng[1];
		g_iSpawnCount++;
	}

	new bool:hasPerimeterEnts = (g_iSpawnCount >= 4);

	// 3. Also load csdm/spawns/<map>.spawns.cfg (deduplicated & excluding exposed center anchor)
	formatex(szFile, charsmax(szFile), "%s/csdm/spawns/%s.spawns.cfg", szCfgDir, szMap);

	if (file_exists(szFile))
	{
		new file = fopen(szFile, "rt");
		if (file)
		{
			new line[128], sx[16], sy[16], sz[16], ax[16], ay[16], az[16];
			while (!feof(file) && g_iSpawnCount < MAX_ESCA_SPAWNS)
			{
				line[0] = 0;
				fgets(file, line, charsmax(line));
				trim(line);
				if (!line[0] || line[0] == ';' || line[0] == '#') continue;
				parse(line, sx, 15, sy, 15, sz, 15, ax, 15, ay, 15, az, 15);
				new Float:vPos[3];
				vPos[0] = str_to_float(sx);
				vPos[1] = str_to_float(sy);
				vPos[2] = str_to_float(sz);

				if (hasPerimeterEnts && g_bHasCenterAnchor && get_distance_f(vPos, g_vCenterAnchor) < 260.0)
					continue;
				if (IsDuplicateSpawn(vPos, 48.0))
					continue;

				g_vSpawns[g_iSpawnCount] = vPos;
				g_flSpawnYaws[g_iSpawnCount] = str_to_float(ay);
				g_iSpawnCount++;
			}
			fclose(file);
		}
	}

	// 4. Ring fallback if map has no spawns at all
	if (g_iSpawnCount == 0)
	{
		new Float:cx = g_bHasCenterAnchor ? g_vCenterAnchor[0] : 0.0;
		new Float:cy = g_bHasCenterAnchor ? g_vCenterAnchor[1] : 0.0;
		new Float:cz = g_bHasCenterAnchor ? g_vCenterAnchor[2] : 32.0;

		for (new i = 0; i < 8; i++)
		{
			new Float:rad = float(i) * (3.14159265 / 4.0);
			g_vSpawns[g_iSpawnCount][0] = cx + floatcos(rad) * 600.0;
			g_vSpawns[g_iSpawnCount][1] = cy + floatsin(rad) * 600.0;
			g_vSpawns[g_iSpawnCount][2] = cz;
			g_flSpawnYaws[g_iSpawnCount] = float(i) * 45.0 + 180.0;
			g_iSpawnCount++;
		}
	}

	server_print("[Escalation] Loaded %d perimeter spawns for %s", g_iSpawnCount, szMap);
}

stock GetPlayerAuthKey(id, szOut[], maxLen)
{
	get_user_authid(id, szOut, maxLen);
	if (equal(szOut, "STEAM_ID_LAN") || equal(szOut, "VALVE_ID_LAN") || !szOut[0])
		copy(szOut, maxLen, "LOCAL_PLAYER");
}

stock LoadPlayerRecord(id)
{
	if (g_hVault == INVALID_HANDLE)
		return;

	new szAuth[36], szKey[64], szVal[16];
	GetPlayerAuthKey(id, szAuth, charsmax(szAuth));
	formatex(szKey, charsmax(szKey), "%s_best", szAuth);

	if (nvault_get(g_hVault, szKey, szVal, charsmax(szVal)))
		g_iBestStreak[id] = max(0, str_to_num(szVal));
}

stock SavePlayerRecord(id)
{
	if (g_hVault == INVALID_HANDLE)
		return;

	new szAuth[36], szKey[64], szVal[16];
	GetPlayerAuthKey(id, szAuth, charsmax(szAuth));
	formatex(szKey, charsmax(szKey), "%s_best", szAuth);
	num_to_str(g_iBestStreak[id], szVal, charsmax(szVal));
	nvault_set(g_hVault, szKey, szVal);
}
