#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>

#define PLUGIN "Mode Coordinator"
#define VERSION "1.1"
#define AUTHOR "AI"

enum {
	MODE_DM = 0,
	MODE_RETAKE = 1,
	MODE_ESCALATION = 2,
	MODE_SCOUTSMAN = 3,
	MODE_SNOWBALL = 4
};

#define MAX_MODE_MAPS 32
#define SNOWBALL_TIMELIMIT 60
#define TASK_WATCH_MODE      7101
#define TASK_POST_MAP_SYNC   7102
#define TASK_RESPAWN_DM      7103
#define TASK_MODE_ROTATION   7104
#define TASK_EXEC_CHANGELEVEL 7199
#define TASK_SYNC_TL_BASE    7200

new g_pCvarGameMode;
new g_pCvarAbilitiesEnable;
new g_pCvarAbilitiesRoundReset;
new g_pCvarDmTimelimit;
new g_pCvarRetakeTimelimit;
new g_pCvarEscaTimelimit;
new g_pCvarSmTimelimit;
new g_pCvarSnowTimelimit;
new g_pCvarDmDefaultBots;
new g_iAppliedMode = -1;
new bool:g_bInitialized = false;
new g_iTimelimitRev = 0;
new g_iDefaultBotsRev = 0;

// Mode-locked map rotation state (prevents timelimit / nextmap.amxx from jumping to DM/default maps)
new g_szRetakeMaps[MAX_MODE_MAPS][32];
new g_iRetakeMapCount = 0;
new g_szEscalationMaps[MAX_MODE_MAPS][32];
new g_iEscalationMapCount = 0;
new g_szScoutsmanMaps[MAX_MODE_MAPS][32];
new g_iScoutsmanMapCount = 0;

new Float:g_flMapStartTime = 0.0;
new g_szPlannedNextMap[32];
new g_szTargetChangeMap[32];
new bool:g_bModeMapChanging = false;
new bool:g_bManualMapChange = false;
new g_iRoundTimeSyncTick = 0;

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	// Authoritative mode cvar — preserved across changelevel if already set
	g_pCvarGameMode = register_cvar("amx_gamemode", "0");
	g_pCvarAbilitiesEnable = register_cvar("amx_abilities_enable", "1");
	g_pCvarAbilitiesRoundReset = register_cvar("amx_abilities_round_reset", "1");
	g_pCvarDmTimelimit = register_cvar("dm_timelimit", "10");
	g_pCvarRetakeTimelimit = register_cvar("retake_timelimit", "10");
	g_pCvarEscaTimelimit = register_cvar("esca_timelimit", "10");
	g_pCvarSmTimelimit = register_cvar("sm_timelimit", "10");
	g_pCvarSnowTimelimit = register_cvar("snow_timelimit", "60");
	g_pCvarDmDefaultBots = register_cvar("dm_default_bots", "10");

	LoadModeTimelimits();

	register_clcmd("amx_set_gamemode", "Cmd_SetGameMode");
	register_srvcmd("amx_set_gamemode", "Cmd_SrvSetGameMode");
	register_clcmd("amx_set_abilities_round_reset", "Cmd_SetRoundReset");
	register_srvcmd("amx_set_abilities_round_reset", "Cmd_SrvSetRoundReset");
	register_concmd("amx_set_mode_timelimit", "Cmd_SetModeTimelimit");
	register_clcmd("amx_req_mode_timelimits", "Cmd_ReqModeTimelimits");
	register_concmd("amx_set_default_bots", "Cmd_SetDefaultBots");
	register_clcmd("amx_req_default_bots", "Cmd_ReqDefaultBots");

	// Observe manual map changes from Master Menu / chat so we never override an explicit choice
	register_clcmd("amx_csdm_change_map", "Cmd_ObserveManualMapChange");
	register_clcmd("say /map", "Cmd_ObserveManualMapChange");
	register_clcmd("say_team /map", "Cmd_ObserveManualMapChange");

	// Reset all abilities on every new round when enabled
	register_event("HLTV", "Event_NewRound", "a", "1=0", "2=0");

	// Safety net: intercept SVC_INTERMISSION (event 30) in non-DM modes so nextmap.amxx never loads a DM map
	register_event("30", "Event_Intermission", "a");

	// Keep top HUD timer synced with map timelimit in non-DM modes
	register_message(get_user_msgid("RoundTime"), "Message_RoundTime");

	g_flMapStartTime = get_gametime();
	LoadModeMapPools();

	// Poll for direct RCON cvar changes (e.g. `amx_gamemode 2`)
	set_task(0.5, "Task_WatchGameMode", TASK_WATCH_MODE, _, _, "b");
	// Mode-locked timelimit & nextmap enforcement for Retake, Escalation, Scoutsman & Snowball
	set_task(1.0, "Task_ModeMapRotation", TASK_MODE_ROTATION, _, _, "b");
}

public Cmd_ObserveManualMapChange(id)
{
	new arg[64];
	read_argv(1, arg, charsmax(arg));
	remove_quotes(arg);
	trim(arg);
	if (equali(arg, "/map") || equali(arg, "!map"))
	{
		read_argv(2, arg, charsmax(arg));
		remove_quotes(arg);
		trim(arg);
	}
	new len = strlen(arg);
	if (len > 4 && equali(arg[len - 4], ".bsp"))
		arg[len - 4] = '^0';

	if (arg[0] && is_map_valid(arg))
	{
		g_bManualMapChange = true;
		if (cvar_exists("amx_nextmap"))
			set_cvar_string("amx_nextmap", arg);
	}
	return PLUGIN_CONTINUE;
}

public Event_NewRound()
{
	if (g_pCvarAbilitiesRoundReset && get_pcvar_num(g_pCvarAbilitiesRoundReset) > 0)
	{
		server_cmd("amx_reset_abilities_cd 0");
	}
}

public Event_Intermission()
{
	if (g_bModeMapChanging || g_bManualMapChange)
		return;
	if (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0)
		return;

	new mode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	if (mode != MODE_RETAKE && mode != MODE_ESCALATION && mode != MODE_SCOUTSMAN && mode != MODE_SNOWBALL)
		return;

	new szNext[32];
	if (!PickNextModeMap(mode, szNext, charsmax(szNext)))
		return;

	g_bModeMapChanging = true;
	copy(g_szTargetChangeMap, charsmax(g_szTargetChangeMap), szNext);
	if (cvar_exists("amx_nextmap"))
		set_cvar_string("amx_nextmap", szNext);

	remove_task(TASK_EXEC_CHANGELEVEL);
	set_task(2.0, "Task_ExecuteModeChangelevel", TASK_EXEC_CHANGELEVEL);
}

public Message_RoundTime(msg_id, msg_dest, msg_entity)
{
	new mode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	if (mode != MODE_RETAKE && mode != MODE_ESCALATION && mode != MODE_SCOUTSMAN && mode != MODE_SNOWBALL)
		return PLUGIN_CONTINUE;

	if (get_cvar_float("mp_timelimit") > 0.0)
	{
		new tl = GetModeTimeRemaining();
		if (tl > 0)
			set_msg_arg_int(1, ARG_SHORT, tl);
	}
	return PLUGIN_CONTINUE;
}

public Cmd_SetRoundReset(id)
{
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (arg[0])
		set_pcvar_num(g_pCvarAbilitiesRoundReset, str_to_num(arg) > 0 ? 1 : 0);
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetRoundReset()
{
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (arg[0])
		set_pcvar_num(g_pCvarAbilitiesRoundReset, str_to_num(arg) > 0 ? 1 : 0);
	return PLUGIN_HANDLED;
}

public plugin_cfg()
{
	new mode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	set_pcvar_num(g_pCvarGameMode, mode);
	if (mode == MODE_DM && cvar_exists("amx_bots_paused"))
		set_cvar_num("amx_bots_paused", 0);
	ApplyModeSettings(mode, false);

	// Re-apply after yapb.cfg / server.cfg / nextmap.amxx / csdm_core Task_CleanMap (1.0s)
	set_task(1.2, "Task_PostMapSync", TASK_POST_MAP_SYNC);
}

stock bool:IsNoAutoBotMap()
{
	static bool:s_bChecked = false;
	static bool:s_bResult = false;
	if (!s_bChecked)
	{
		new szMap[32];
		get_mapname(szMap, charsmax(szMap));
		s_bResult = (containi(szMap, "bhop_winter_odyssey") != -1);
		s_bChecked = true;
	}
	return s_bResult;
}

public Task_PostMapSync()
{
	g_bInitialized = true;
	new mode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	ApplyModeSettings(mode, false);
	SendModeTimelimits(0, 0);
	SendDefaultBots(0, 0);
}

public client_putinserver(id)
{
	if (!is_user_bot(id))
	{
		remove_task(id + TASK_SYNC_TL_BASE);
		set_task(1.0, "Task_SyncTimelimitsToPlayer", id + TASK_SYNC_TL_BASE);
	}
}

public client_disconnected(id)
{
	remove_task(id + TASK_SYNC_TL_BASE);
}

public Task_SyncTimelimitsToPlayer(taskId)
{
	new id = taskId - TASK_SYNC_TL_BASE;
	if (id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id))
	{
		SendModeTimelimits(id, 0);
		SendDefaultBots(id, 0);
	}
}

public Cmd_ReqModeTimelimits(id)
{
	if (id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id))
	{
		SendModeTimelimits(id, 0);
	}
	return PLUGIN_HANDLED;
}

public Cmd_ReqDefaultBots(id)
{
	if (id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id))
	{
		SendDefaultBots(id, 0);
	}
	return PLUGIN_HANDLED;
}

stock SendDefaultBots(target, senderId)
{
	new packet[64];
	new defBots = GetDmDefaultBots();
	if (target > 0)
	{
		if (!is_user_connected(target) || is_user_bot(target))
			return;
		formatex(packet, charsmax(packet), "DBOT:%d:%d:%d",
			defBots, g_iDefaultBotsRev, (senderId > 0 && target == senderId) ? 1 : 0);
		SendDirectorPacketTo(target, packet);
		return;
	}

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;
		formatex(packet, charsmax(packet), "DBOT:%d:%d:%d",
			defBots, g_iDefaultBotsRev, (senderId > 0 && i == senderId) ? 1 : 0);
		SendDirectorPacketTo(i, packet);
	}
}

stock SendModeTimelimits(target, senderId)
{
	new packet[64];
	if (target > 0)
	{
		if (!is_user_connected(target) || is_user_bot(target))
			return;
		formatex(packet, charsmax(packet), "MTIM:%d:%d:%d:%d:%d:%d",
			GetModeTimelimit(MODE_DM), GetModeTimelimit(MODE_RETAKE),
			GetModeTimelimit(MODE_ESCALATION), GetModeTimelimit(MODE_SCOUTSMAN),
			g_iTimelimitRev, (senderId > 0 && target == senderId) ? 1 : 0);
		SendDirectorPacketTo(target, packet);
		return;
	}

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;
		formatex(packet, charsmax(packet), "MTIM:%d:%d:%d:%d:%d:%d",
			GetModeTimelimit(MODE_DM), GetModeTimelimit(MODE_RETAKE),
			GetModeTimelimit(MODE_ESCALATION), GetModeTimelimit(MODE_SCOUTSMAN),
			g_iTimelimitRev, (senderId > 0 && i == senderId) ? 1 : 0);
		SendDirectorPacketTo(i, packet);
	}
}

public Task_WatchGameMode()
{
	if (!g_bInitialized)
		return;

	new mode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	if (mode != get_pcvar_num(g_pCvarGameMode))
		set_pcvar_num(g_pCvarGameMode, mode);

	if (mode != g_iAppliedMode)
	{
		ApplyModeSettings(mode, true);
	}
}

stock GetModeTimelimitCvar(mode)
{
	switch (mode)
	{
		case MODE_DM: return g_pCvarDmTimelimit;
		case MODE_RETAKE: return g_pCvarRetakeTimelimit;
		case MODE_ESCALATION: return g_pCvarEscaTimelimit;
		case MODE_SCOUTSMAN: return g_pCvarSmTimelimit;
		case MODE_SNOWBALL: return g_pCvarSnowTimelimit;
	}
	return g_pCvarDmTimelimit;
}

stock GetModeTimelimit(mode)
{
	if (mode == MODE_SNOWBALL)
		return SNOWBALL_TIMELIMIT;
	new pcvar = GetModeTimelimitCvar(mode);
	return pcvar ? clamp(get_pcvar_num(pcvar), 5, 10) : 10;
}

stock GetDmDefaultBots()
{
	return g_pCvarDmDefaultBots ? clamp(get_pcvar_num(g_pCvarDmDefaultBots), 0, 20) : 10;
}

stock LoadModeTimelimits()
{
	new szCfgDir[64], szFile[128];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szFile, charsmax(szFile), "%s/mode_timelimits.cfg", szCfgDir);
	if (!file_exists(szFile))
		return;

	new fp = fopen(szFile, "rt");
	if (!fp)
		return;

	new line[128], key[32], val[16];
	while (!feof(fp))
	{
		line[0] = 0;
		fgets(fp, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue;

		key[0] = 0;
		val[0] = 0;
		parse(line, key, charsmax(key), val, charsmax(val));
		if (!key[0] || !val[0])
			continue;

		if (equali(key, "dm_default_bots"))
		{
			set_pcvar_num(g_pCvarDmDefaultBots, clamp(str_to_num(val), 0, 20));
			continue;
		}

		new mins = clamp(str_to_num(val), 5, 10);
		if (equali(key, "dm_timelimit")) set_pcvar_num(g_pCvarDmTimelimit, mins);
		else if (equali(key, "retake_timelimit")) set_pcvar_num(g_pCvarRetakeTimelimit, mins);
		else if (equali(key, "esca_timelimit")) set_pcvar_num(g_pCvarEscaTimelimit, mins);
		else if (equali(key, "sm_timelimit")) set_pcvar_num(g_pCvarSmTimelimit, mins);
	}
	fclose(fp);
}

stock SaveModeTimelimits()
{
	new szCfgDir[64], szFile[128];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szFile, charsmax(szFile), "%s/mode_timelimits.cfg", szCfgDir);

	new fp = fopen(szFile, "wt");
	if (!fp)
		return;

	fprintf(fp, "dm_timelimit %d^n", GetModeTimelimit(MODE_DM));
	fprintf(fp, "retake_timelimit %d^n", GetModeTimelimit(MODE_RETAKE));
	fprintf(fp, "esca_timelimit %d^n", GetModeTimelimit(MODE_ESCALATION));
	fprintf(fp, "sm_timelimit %d^n", GetModeTimelimit(MODE_SCOUTSMAN));
	fprintf(fp, "dm_default_bots %d^n", GetDmDefaultBots());
	fclose(fp);
}

public Cmd_SetDefaultBots(id)
{
	new argBots[16];
	read_argv(1, argBots, charsmax(argBots));
	trim(argBots);

	if (!argBots[0])
	{
		if (id > 0)
			console_print(id, "[Mode] dm_default_bots = %d (0..20)", GetDmDefaultBots());
		else
			server_print("[Mode] dm_default_bots = %d (0..20)", GetDmDefaultBots());
		return PLUGIN_HANDLED;
	}

	new count = clamp(str_to_num(argBots), 0, 20);
	new oldCount = GetDmDefaultBots();

	set_pcvar_num(g_pCvarDmDefaultBots, count);
	g_iDefaultBotsRev++;
	SaveModeTimelimits();
	SendDefaultBots(0, id);

	new curMode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	if (curMode == MODE_DM && !IsNoAutoBotMap() && !(cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0))
	{
		new humanCount = 0, maxp = get_maxplayers();
		for (new i = 1; i <= maxp; i++)
		{
			if (is_user_connected(i) && !is_user_bot(i) && !is_user_hltv(i))
				humanCount++;
		}
		new liveQuota = min(count, max(0, maxp - humanCount));
		if (cvar_exists("amx_bots_paused"))
			set_cvar_num("amx_bots_paused", (liveQuota <= 0) ? 1 : 0);
		server_cmd("yb_quota_mode normal");
		if (cvar_exists("yb_quota"))
			set_cvar_num("yb_quota", liveQuota);
		server_cmd("yb_quota %d", liveQuota);
	}

	if (count != oldCount)
	{
		if (id > 0 && is_user_connected(id))
		{
			new szName[32];
			get_user_name(id, szName, charsmax(szName));
			client_print(0, print_chat, "[MODE] %s изменил кол-во ботов по умолчанию (DM): %d", szName, count);
		}
		else
		{
			client_print(0, print_chat, "[MODE] Кол-во ботов по умолчанию (DM): %d", count);
		}
	}

	return PLUGIN_HANDLED;
}

public Cmd_SetModeTimelimit(id)
{
	new argMode[16], argMins[16];
	read_argv(1, argMode, charsmax(argMode));
	read_argv(2, argMins, charsmax(argMins));
	trim(argMode);
	trim(argMins);

	if (!argMode[0] || !argMins[0])
	{
		if (id > 0)
		{
			console_print(id, "[Mode] Timelimits: DM=%d, Retake=%d, Escalation=%d, Scoutsman=%d (5..10 min)",
				GetModeTimelimit(MODE_DM), GetModeTimelimit(MODE_RETAKE),
				GetModeTimelimit(MODE_ESCALATION), GetModeTimelimit(MODE_SCOUTSMAN));
		}
		else
		{
			server_print("[Mode] Timelimits: DM=%d, Retake=%d, Escalation=%d, Scoutsman=%d (5..10 min)",
				GetModeTimelimit(MODE_DM), GetModeTimelimit(MODE_RETAKE),
				GetModeTimelimit(MODE_ESCALATION), GetModeTimelimit(MODE_SCOUTSMAN));
		}
		return PLUGIN_HANDLED;
	}

	new mode = clamp(str_to_num(argMode), MODE_DM, MODE_SNOWBALL);
	if (mode == MODE_SNOWBALL)
	{
		if (id > 0)
			console_print(id, "[Mode] Snowball uses a fixed %d-minute timer on the current map.", SNOWBALL_TIMELIMIT);
		else
			server_print("[Mode] Snowball uses a fixed %d-minute timer on the current map.", SNOWBALL_TIMELIMIT);
		return PLUGIN_HANDLED;
	}
	new mins = clamp(str_to_num(argMins), 5, 10);
	new pcvar = GetModeTimelimitCvar(mode);
	new oldMins = GetModeTimelimit(mode);

	set_pcvar_num(pcvar, mins);
	g_iTimelimitRev++;
	SaveModeTimelimits();
	SendModeTimelimits(0, id);

	new curMode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	if (mode == curMode && !(cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0))
	{
		new Float:flElapsed = get_gametime() - g_flMapStartTime;
		new tlNew = floatround((float(mins) * 60.0) - flElapsed, floatround_floor);
		if (tlNew <= 3)
		{
			// Prevent engine mp_timelimit from firing SVC_INTERMISSION immediately before our EndScreen starts
			set_cvar_num("mp_timelimit", 0);
			if (mode == MODE_DM)
			{
				if (callfunc_begin("Ext_TriggerDmMapEnd", "csdm_core.amxx") == 1)
				{
					callfunc_end();
				}
			}
			else
			{
				if (!g_szPlannedNextMap[0] || !IsMapInModePool(mode, g_szPlannedNextMap))
					PickNextModeMap(mode, g_szPlannedNextMap, charsmax(g_szPlannedNextMap));
				if (g_szPlannedNextMap[0])
					SafeModeChangeLevel(mode, g_szPlannedNextMap);
			}
		}
		else
		{
			set_cvar_num("mp_timelimit", mins);
			new tl = GetModeTimeRemaining();
			if (tl > 0)
			{
				message_begin(MSG_ALL, get_user_msgid("RoundTime"));
				write_short(tl);
				message_end();
			}
		}
	}

	if (mins != oldMins)
	{
		new const modeNames[][] = { "DM", "Retake", "Escalation", "Scoutsman", "Snowball" };
		if (id > 0 && is_user_connected(id))
		{
			new szName[32];
			get_user_name(id, szName, charsmax(szName));
			client_print(0, print_chat, "[MODE] %s изменил длительность %s на %d мин.", szName, modeNames[mode], mins);
		}
		else
		{
			client_print(0, print_chat, "[MODE] Длительность %s изменена на %d мин.", modeNames[mode], mins);
		}
	}

	return PLUGIN_HANDLED;
}

public Task_ModeMapRotation()
{
	if (g_bModeMapChanging || g_bManualMapChange)
		return;
	if (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0)
		return;

	new mode = clamp(get_pcvar_num(g_pCvarGameMode), MODE_DM, MODE_SNOWBALL);
	if (mode != MODE_RETAKE && mode != MODE_ESCALATION && mode != MODE_SCOUTSMAN && mode != MODE_SNOWBALL)
		return;

	// Keep GoldSrc's 9-minute round limit from prematurely ending mode rounds
	set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTime", 99999);
	set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTimeSecs", 99999);
	if (get_cvar_num("mp_autoteambalance") != 0)
		set_cvar_num("mp_autoteambalance", 0);
	if (get_cvar_num("mp_limitteams") != 0)
		set_cvar_num("mp_limitteams", 0);
	if (mode == MODE_SNOWBALL && get_cvar_num("mp_timelimit") != SNOWBALL_TIMELIMIT)
		set_cvar_num("mp_timelimit", SNOWBALL_TIMELIMIT);

	// Continuously lock amx_nextmap to a valid map from this mode's pool
	if (!g_szPlannedNextMap[0] || !IsMapInModePool(mode, g_szPlannedNextMap))
	{
		PickNextModeMap(mode, g_szPlannedNextMap, charsmax(g_szPlannedNextMap));
	}
	if (g_szPlannedNextMap[0] && cvar_exists("amx_nextmap"))
	{
		new curNext[32];
		get_cvar_string("amx_nextmap", curNext, charsmax(curNext));
		if (!equali(curNext, g_szPlannedNextMap))
		{
			set_cvar_string("amx_nextmap", g_szPlannedNextMap);
		}
	}

	if (get_cvar_float("mp_timelimit") <= 0.0)
		return;

	new timeleft = GetModeTimeRemaining();

	// Periodically sync top HUD clock to remaining map timelimit
	if (++g_iRoundTimeSyncTick >= 10)
	{
		g_iRoundTimeSyncTick = 0;
		if (timeleft > 0)
		{
			message_begin(MSG_ALL, get_user_msgid("RoundTime"));
			write_short(timeleft);
			message_end();
		}
	}

	// Pre-emptively switch at <= 3s BEFORE engine/nextmap.amxx can fall back to mapcycle.txt
	if (timeleft <= 3 && g_szPlannedNextMap[0])
	{
		SafeModeChangeLevel(mode, g_szPlannedNextMap);
	}
}

stock SafeModeChangeLevel(mode, const nextMap[])
{
	if (g_bModeMapChanging || g_bManualMapChange)
		return;

	if (!nextMap[0] || !is_map_valid(nextMap))
		return;

	g_bModeMapChanging = true;
	copy(g_szTargetChangeMap, charsmax(g_szTargetChangeMap), nextMap);
	if (cvar_exists("amx_nextmap"))
		set_cvar_string("amx_nextmap", nextMap);

	if (mode == MODE_ESCALATION)
		client_print(0, print_chat, "[Escalation] Время карты вышло! Следующая арена: %s", nextMap);
	else if (mode == MODE_SCOUTSMAN)
		client_print(0, print_chat, "[Scoutsman] Время карты вышло! Следующая карта: %s", nextMap);
	else if (mode == MODE_SNOWBALL)
		client_print(0, print_chat, "[Снежки] Время карты вышло! Перезапуск карты: %s", nextMap);
	else
		client_print(0, print_chat, "[Retake] Время карты вышло! Следующая карта: %s", nextMap);

	server_print("[ModeCoordinator] Mode %d timelimit expired -> rotating strictly to %s", mode, nextMap);

	// Prefer unified CS2 Top-5 EndScreen + changelevel handled by csdm_core.amxx
	if (callfunc_begin("Ext_StartEndScreenChangeLevel", "csdm_core.amxx") == 1)
	{
		callfunc_push_str(nextMap);
		if (callfunc_end() == 1)
		{
			return;
		}
	}

	message_begin(MSG_ALL, SVC_INTERMISSION);
	message_end();

	remove_task(TASK_EXEC_CHANGELEVEL);
	set_task(2.5, "Task_ExecuteModeChangelevel", TASK_EXEC_CHANGELEVEL);
}

public Task_ExecuteModeChangelevel()
{
	if (g_bManualMapChange)
		return;

	if (g_szTargetChangeMap[0] && is_map_valid(g_szTargetChangeMap))
	{
		engine_changelevel(g_szTargetChangeMap);
	}
}

public Cmd_SetGameMode(id)
{
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	trim(arg);
	if (!arg[0])
	{
		console_print(id, "[Mode] Current amx_gamemode = %d (0=DM, 1=Retake, 2=Escalation, 3=Scoutsman, 4=Snowball)", get_pcvar_num(g_pCvarGameMode));
		return PLUGIN_HANDLED;
	}

	new newMode = clamp(str_to_num(arg), MODE_DM, MODE_SNOWBALL);
	ApplyModeSettings(newMode, true);
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetGameMode()
{
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	trim(arg);
	if (!arg[0])
	{
		server_print("[Mode] Current amx_gamemode = %d (0=DM, 1=Retake, 2=Escalation, 3=Scoutsman, 4=Snowball)", get_pcvar_num(g_pCvarGameMode));
		return PLUGIN_HANDLED;
	}

	new newMode = clamp(str_to_num(arg), MODE_DM, MODE_SNOWBALL);
	ApplyModeSettings(newMode, true);
	return PLUGIN_HANDLED;
}

stock ApplyModeSettings(newMode, bool:bIsSwitch)
{
	new oldMode = g_iAppliedMode;
	g_iAppliedMode = newMode;
	set_pcvar_num(g_pCvarGameMode, newMode);

	// 1. Enforce server ability gate per mode
	new abilitiesOn = 1;
	switch (newMode)
	{
		case MODE_DM: abilitiesOn = 1;
		case MODE_RETAKE: abilitiesOn = (cvar_exists("retake_abilities") && get_cvar_num("retake_abilities") > 0) ? 1 : 0;
		case MODE_ESCALATION: abilitiesOn = 0;
		case MODE_SCOUTSMAN: abilitiesOn = 0;
		case MODE_SNOWBALL: abilitiesOn = 0;
	}
	set_pcvar_num(g_pCvarAbilitiesEnable, abilitiesOn);

	// 2. Clean transient mode HUD packets & cooldowns on mode transition
	if (bIsSwitch)
	{
		if (oldMode != -1 && newMode != oldMode)
			g_szPlannedNextMap[0] = 0;

		if (newMode != MODE_RETAKE)
			BroadcastDirectorPacket("RETK:0:A:0:0.0:0:0:0:0.0:0.0:0.0");
		if (newMode != MODE_ESCALATION)
		{
			BroadcastDirectorPacket("ESCA:0:0:0:0:0:0");
			BroadcastDirectorPacket("ESCB:0:0");
		}
		if (newMode != MODE_SCOUTSMAN)
		{
			BroadcastDirectorPacket("SCOT:0:0:0:0:0:800:0");
		}

		BroadcastDirectorPacket("DMKP:0.00:0");
		BroadcastDirectorPacket("VIPB:0:0:0.0:0:0:0.0");

		server_cmd("amx_reset_abilities_cd 0");
	}

	// 3. Synchronize engine & YaPB cvars so modes never fight each other
	switch (newMode)
	{
		case MODE_DM:
		{
			new bFFA = cvar_exists("csdm_ffa") ? ((get_cvar_num("csdm_ffa") > 0) ? 1 : 0) : 1;
			set_cvar_num("mp_freeforall", bFFA);
			set_cvar_num("mp_round_infinite", 1);
			set_cvar_num("mp_freezetime", 0);
			set_cvar_num("mp_autoteambalance", 0);
			set_cvar_num("mp_limitteams", 0);
			set_cvar_num("mp_timelimit", GetModeTimelimit(MODE_DM));

			server_cmd("yb_csdm_mode %d", bFFA ? 2 : 1);
			server_cmd("yb_tkpunish 1");
			server_cmd("yb_ignore_objectives 1");
			server_cmd("yb_autovacate 1");
			server_cmd("yb_join_team any");
			server_cmd("yb_camping_allowed 1");
			server_cmd("yb_walking_allowed 1");
			server_cmd("yb_preferred_personality ^"none^"");
			if (bIsSwitch && oldMode != MODE_DM && oldMode != -1 && cvar_exists("amx_bots_paused"))
				set_cvar_num("amx_bots_paused", 0);

			if (IsNoAutoBotMap() && !bIsSwitch)
			{
				server_cmd("yb_quota_mode normal");
				server_cmd("yb_quota 0");
				server_cmd("yb kickall");
			}
			else if (cvar_exists("amx_bots_paused") && get_cvar_num("amx_bots_paused") > 0)
			{
				server_cmd("yb_quota_mode normal");
				server_cmd("yb_quota 0");
			}
			else
			{
				new defBots = GetDmDefaultBots();
				server_cmd("yb_quota_mode normal");
				if (cvar_exists("yb_quota"))
					set_cvar_num("yb_quota", defBots);
				server_cmd("yb_quota %d", defBots);
			}

			if (bIsSwitch && oldMode != MODE_DM && oldMode != -1)
			{
				remove_task(TASK_RESPAWN_DM);
				set_task(0.35, "Task_RespawnForDM", TASK_RESPAWN_DM);
			}
		}
		case MODE_RETAKE:
		{
			set_cvar_num("mp_freeforall", 0);
			set_cvar_num("mp_round_infinite", 1);
			set_cvar_num("mp_freezetime", 0);
			set_cvar_num("mp_autoteambalance", 0);
			set_cvar_num("mp_limitteams", 0);
			server_cmd("mp_autoteambalance 0");
			server_cmd("mp_limitteams 0");
			set_cvar_num("mp_timelimit", GetModeTimelimit(MODE_RETAKE));

			server_cmd("yb_csdm_mode 1");
			server_cmd("yb_tkpunish 1");
			server_cmd("yb_ignore_objectives 1");
			server_cmd("yb_quota_mode normal");
			server_cmd("yb_autovacate 0");
			server_cmd("yb_join_team t");
			server_cmd("yb_camping_allowed 1");
			server_cmd("yb_walking_allowed 1");
			server_cmd("yb_preferred_personality ^"normal^"");

			SyncModeNextMap(MODE_RETAKE);
		}
		case MODE_ESCALATION:
		{
			set_cvar_num("mp_freeforall", 0);
			set_cvar_num("mp_round_infinite", 1);
			set_cvar_num("mp_freezetime", 0);
			set_cvar_num("mp_autoteambalance", 0);
			set_cvar_num("mp_limitteams", 0);
			server_cmd("mp_autoteambalance 0");
			server_cmd("mp_limitteams 0");
			set_cvar_num("mp_timelimit", GetModeTimelimit(MODE_ESCALATION));

			server_cmd("yb_csdm_mode 1");
			server_cmd("yb_tkpunish 1");
			server_cmd("yb_ignore_objectives 1");
			server_cmd("yb_quota_mode normal");
			server_cmd("yb_autovacate 0");
			server_cmd("yb_join_team t");
			server_cmd("yb_camping_allowed 0");
			server_cmd("yb_walking_allowed 0");
			server_cmd("yb_preferred_personality ^"rusher^"");

			SyncModeNextMap(MODE_ESCALATION);
		}
		case MODE_SCOUTSMAN:
		{
			new bScoutFFA = cvar_exists("sm_ffa") ? ((get_cvar_num("sm_ffa") > 0) ? 1 : 0) : 1;
			set_cvar_num("mp_freeforall", bScoutFFA);
			if (cvar_exists("mp_friendlyfire"))
				set_cvar_num("mp_friendlyfire", 0);
			set_cvar_num("mp_round_infinite", 1);
			set_cvar_num("mp_freezetime", 0);
			set_cvar_num("mp_autoteambalance", 0);
			set_cvar_num("mp_limitteams", 0);
			server_cmd("mp_autoteambalance 0");
			server_cmd("mp_limitteams 0");
			set_cvar_num("mp_timelimit", GetModeTimelimit(MODE_SCOUTSMAN));

			if (cvar_exists("yb_csdm_mode"))
				set_cvar_num("yb_csdm_mode", bScoutFFA ? 2 : 1);
			if (cvar_exists("yb_tkpunish"))
				set_cvar_num("yb_tkpunish", 0);
			server_cmd("yb_csdm_mode %d", bScoutFFA ? 2 : 1);
			server_cmd("yb_tkpunish 0");
			server_cmd("yb_ignore_objectives 1");
			server_cmd("yb_quota_mode normal");
			server_cmd("yb_autovacate 0");
			server_cmd("yb_join_team any");
			server_cmd("yb_camping_allowed 0");
			server_cmd("yb_walking_allowed 0");
			server_cmd("yb_preferred_personality ^"rusher^"");

			SyncModeNextMap(MODE_SCOUTSMAN);
		}
		case MODE_SNOWBALL:
		{
			new bSnowFFA = cvar_exists("snow_ffa") ? ((get_cvar_num("snow_ffa") > 0) ? 1 : 0) : 0;
			set_cvar_num("mp_freeforall", bSnowFFA);
			if (cvar_exists("mp_friendlyfire"))
				set_cvar_num("mp_friendlyfire", 0);
			set_cvar_num("mp_round_infinite", 1);
			set_cvar_num("mp_freezetime", 0);
			set_cvar_num("mp_autoteambalance", 0);
			set_cvar_num("mp_limitteams", 0);
			server_cmd("mp_autoteambalance 0");
			server_cmd("mp_limitteams 0");
			set_pcvar_num(g_pCvarSnowTimelimit, SNOWBALL_TIMELIMIT);
			set_cvar_num("mp_timelimit", GetModeTimelimit(MODE_SNOWBALL));
			server_cmd("yb_csdm_mode %d", bSnowFFA ? 2 : 1);
			server_cmd("yb_tkpunish 0");
			server_cmd("yb_botbuy 0");
			server_cmd("yb_stab_close_enemies 0");
			server_cmd("yb_ignore_objectives 1");
			server_cmd("yb_quota_mode normal");
			server_cmd("yb_autovacate 0");
			server_cmd("yb_join_team any");
			server_cmd("yb_camping_allowed 0");
			server_cmd("yb_walking_allowed 0");
			server_cmd("yb_preferred_personality ^"rusher^"");

			SyncModeNextMap(MODE_SNOWBALL);
		}
	}

	if (bIsSwitch)
	{
		new const modeNames[][] = { "Deathmatch", "Solo Fast Retake", "Escalation", "Flying Scoutsman", "Winter Snowball Fight" };
		server_print("[ModeCoordinator] Switched to %s (amx_gamemode=%d, abilities=%d)", modeNames[newMode], newMode, abilitiesOn);
		client_print(0, print_chat, "[MODE] Active mode: %s", modeNames[newMode]);
	}
}

stock SyncModeNextMap(mode)
{
	if (PickNextModeMap(mode, g_szPlannedNextMap, charsmax(g_szPlannedNextMap)))
	{
		if (cvar_exists("amx_nextmap"))
			set_cvar_string("amx_nextmap", g_szPlannedNextMap);
		server_print("[ModeCoordinator] Locked next map for mode %d -> %s", mode, g_szPlannedNextMap);
	}
}

stock GetModeTimeRemaining()
{
	new Float:timelimit = get_cvar_float("mp_timelimit");
	if (timelimit <= 0.0)
		return -1;

	new tlEngine = get_timeleft();
	new Float:flElapsed = get_gametime() - g_flMapStartTime;
	new tlFallback = floatround((timelimit * 60.0) - flElapsed, floatround_floor);
	if (tlFallback < 0)
		tlFallback = 0;

	if (tlEngine > 0 && tlEngine <= (floatround(timelimit * 60.0) + 5))
		return min(tlEngine, tlFallback);

	return tlFallback;
}

stock SortMapPool(pool[][32], count)
{
	for (new i = 0; i < count - 1; i++)
	{
		for (new j = i + 1; j < count; j++)
		{
			if (strcmp(pool[i], pool[j], true) > 0)
			{
				new tmp[32];
				copy(tmp, charsmax(tmp), pool[i]);
				copy(pool[i], 31, pool[j]);
				copy(pool[j], 31, tmp);
			}
		}
	}
}

stock LoadModeMapPools()
{
	g_iRetakeMapCount = 0;
	g_iEscalationMapCount = 0;
	g_iScoutsmanMapCount = 0;

	// 1. Dynamically discover all configured Retake maps from addons/amxmodx/configs/retake/*.cfg
	new szCfgDir[64], szRetakeDir[128], szFile[64];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szRetakeDir, charsmax(szRetakeDir), "%s/retake", szCfgDir);

	new dirH = open_dir(szRetakeDir, szFile, charsmax(szFile));
	if (dirH)
	{
		do
		{
			new len = strlen(szFile);
			if (len > 4 && equali(szFile[len - 4], ".cfg"))
			{
				new szMap[32];
				copy(szMap, min(charsmax(szMap), len - 4), szFile);
				if (is_map_valid(szMap) && g_iRetakeMapCount < MAX_MODE_MAPS)
				{
					copy(g_szRetakeMaps[g_iRetakeMapCount++], 31, szMap);
				}
			}
		}
		while (next_file(dirH, szFile, charsmax(szFile)));
		close_dir(dirH);
	}
	SortMapPool(g_szRetakeMaps, g_iRetakeMapCount);

	// 2. Dynamically discover all Escalation arenas from maps/gauntlet_*.bsp
	//    and curated configs/escalation/*.spawns.cfg
	dirH = open_dir("maps", szFile, charsmax(szFile));
	if (dirH)
	{
		do
		{
			new len = strlen(szFile);
			if (len > 13 && equali(szFile[len - 4], ".bsp") && equali(szFile, "gauntlet_", 9))
			{
				new szMap[32];
				copy(szMap, min(charsmax(szMap), len - 4), szFile);
				if (is_map_valid(szMap) && !IsMapInModePool(MODE_ESCALATION, szMap) && g_iEscalationMapCount < MAX_MODE_MAPS)
				{
					copy(g_szEscalationMaps[g_iEscalationMapCount++], 31, szMap);
				}
			}
		}
		while (next_file(dirH, szFile, charsmax(szFile)));
		close_dir(dirH);
	}

	new szEscaDir[128];
	formatex(szEscaDir, charsmax(szEscaDir), "%s/escalation", szCfgDir);
	dirH = open_dir(szEscaDir, szFile, charsmax(szFile));
	if (dirH)
	{
		do
		{
			new len = strlen(szFile);
			if (len > 11 && equali(szFile[len - 11], ".spawns.cfg"))
			{
				new szMap[32];
				copy(szMap, min(charsmax(szMap), len - 11), szFile);
				if (is_map_valid(szMap) && !IsMapInModePool(MODE_ESCALATION, szMap) && g_iEscalationMapCount < MAX_MODE_MAPS)
				{
					copy(g_szEscalationMaps[g_iEscalationMapCount++], 31, szMap);
				}
			}
		}
		while (next_file(dirH, szFile, charsmax(szFile)));
		close_dir(dirH);
	}
	SortMapPool(g_szEscalationMaps, g_iEscalationMapCount);

	// 3. Dynamically discover all Flying Scoutsman maps from addons/amxmodx/configs/scoutsman/*.cfg
	new szScoutDir[128];
	formatex(szScoutDir, charsmax(szScoutDir), "%s/scoutsman", szCfgDir);
	dirH = open_dir(szScoutDir, szFile, charsmax(szFile));
	if (dirH)
	{
		do
		{
			new len = strlen(szFile);
			if (len > 4 && equali(szFile[len - 4], ".cfg"))
			{
				new szMap[32];
				copy(szMap, min(charsmax(szMap), len - 4), szFile);
				if (is_map_valid(szMap) && !IsMapInModePool(MODE_SCOUTSMAN, szMap) && g_iScoutsmanMapCount < MAX_MODE_MAPS)
				{
					copy(g_szScoutsmanMaps[g_iScoutsmanMapCount++], 31, szMap);
				}
			}
		}
		while (next_file(dirH, szFile, charsmax(szFile)));
		close_dir(dirH);
	}
	SortMapPool(g_szScoutsmanMaps, g_iScoutsmanMapCount);

	server_print("[ModeCoordinator] Loaded mode pools: Retake=%d maps, Escalation=%d arenas, Scoutsman=%d maps", g_iRetakeMapCount, g_iEscalationMapCount, g_iScoutsmanMapCount);
}

stock bool:IsMapInModePool(mode, const szMap[])
{
	if (mode == MODE_RETAKE)
	{
		for (new i = 0; i < g_iRetakeMapCount; i++)
		{
			if (equali(g_szRetakeMaps[i], szMap))
				return true;
		}
	}
	else if (mode == MODE_ESCALATION)
	{
		for (new i = 0; i < g_iEscalationMapCount; i++)
		{
			if (equali(g_szEscalationMaps[i], szMap))
				return true;
		}
	}
	else if (mode == MODE_SCOUTSMAN)
	{
		for (new i = 0; i < g_iScoutsmanMapCount; i++)
		{
			if (equali(g_szScoutsmanMaps[i], szMap))
				return true;
		}
	}
	else if (mode == MODE_SNOWBALL)
	{
		new curMap[32];
		get_mapname(curMap, charsmax(curMap));
		return equali(curMap, szMap) != 0;
	}
	return false;
}

stock bool:PickNextModeMap(mode, szOut[], maxLen)
{
	szOut[0] = 0;
	new curMap[32];
	get_mapname(curMap, charsmax(curMap));

	if (mode == MODE_RETAKE)
	{
		if (g_iRetakeMapCount <= 0)
			return false;

		new nextIdx = 0;
		for (new i = 0; i < g_iRetakeMapCount; i++)
		{
			if (equali(g_szRetakeMaps[i], curMap))
			{
				nextIdx = (i + 1) % g_iRetakeMapCount;
				break;
			}
		}
		copy(szOut, maxLen, g_szRetakeMaps[nextIdx]);
		return true;
	}
	else if (mode == MODE_ESCALATION)
	{
		if (g_iEscalationMapCount <= 0)
			return false;

		new nextIdx = 0;
		for (new i = 0; i < g_iEscalationMapCount; i++)
		{
			if (equali(g_szEscalationMaps[i], curMap))
			{
				nextIdx = (i + 1) % g_iEscalationMapCount;
				break;
			}
		}
		copy(szOut, maxLen, g_szEscalationMaps[nextIdx]);
		return true;
	}
	else if (mode == MODE_SCOUTSMAN)
	{
		if (g_iScoutsmanMapCount <= 0)
			return false;

		new nextIdx = 0;
		for (new i = 0; i < g_iScoutsmanMapCount; i++)
		{
			if (equali(g_szScoutsmanMaps[i], curMap))
			{
				nextIdx = (i + 1) % g_iScoutsmanMapCount;
				break;
			}
		}
		copy(szOut, maxLen, g_szScoutsmanMaps[nextIdx]);
		return true;
	}
	else if (mode == MODE_SNOWBALL)
	{
		copy(szOut, maxLen, curMap);
		return (szOut[0] != 0 && is_map_valid(szOut));
	}

	return false;
}

public Task_RespawnForDM()
{
	if (get_pcvar_num(g_pCvarGameMode) != MODE_DM)
		return;

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i))
			continue;
		new CsTeams:t = cs_get_user_team(i);
		if (t != CS_TEAM_T && t != CS_TEAM_CT)
		{
			if (!is_user_bot(i))
				continue;
			cs_set_user_team(i, CS_TEAM_T);
		}
		set_pdata_int(i, 125, get_pdata_int(i, 125, 5) & ~(1<<8), 5);
		set_pdata_int(i, 121, 0, 5);
		set_pev(i, pev_velocity, Float:{0.0, 0.0, 0.0});
		ExecuteHamB(Ham_CS_RoundRespawn, i);
	}
}

stock SendDirectorPacketTo(target, const packet[])
{
	if (!is_user_connected(target) || is_user_bot(target))
		return;

	new len = strlen(packet) + 31;
	message_begin(MSG_ONE, 51, _, target); // SVC_DIRECTOR = 51
	write_byte(len);
	write_byte(6);        // DRC_CMD_MESSAGE
	write_byte(0);        // effect
	write_long(0);        // color
	write_long(_:-2.0);   // off-screen x
	write_long(_:-2.0);   // off-screen y
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_string(packet);
	message_end();
}

stock BroadcastDirectorPacket(const packet[])
{
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;

		SendDirectorPacketTo(i, packet);
	}
}
