#include <amxmodx>
#include <fakemeta>
#include <cstrike>

#define PLUGIN "Caster X-Ray PVS Unblocker"
#define VERSION "2.4"
#define AUTHOR "Antigravity"

#define TASK_RADAR_TICK 6401
#define TASK_RADAR_JOIN_BASE 6500

new g_pCvarEnabled;
new g_pCvarGameMode;
new Float:g_flHostPulseUntil[33];
new g_iHostBountyTarget[33];
new Float:g_flHostEscaBoxUntil[33];

// Tactical Radar state (default mode 0 = PVS only -> zero RADR traffic)
new g_iHostRadarMode[33];
new g_iLastClip[33];
new g_iLastWeaponId[33];
new Float:g_flLastFireTime[33];
new g_iLastSentFFA = -1;
new g_iLastSentMode = -2;
new g_iRadarTickCounter = 0;

public plugin_natives()
{
	register_native("caster_pvs_set_pulse", "native_pvs_set_pulse", 0);
	register_native("caster_pvs_set_bounty", "native_pvs_set_bounty", 0);
	register_native("caster_pvs_set_esca_box", "native_pvs_set_esca_box", 0);
}

public native_pvs_set_pulse(plugin_id, num_params)
{
	new id = get_param(1);
	new Float:until_time = get_param_f(2);
	if (1 <= id <= 32)
	{
		g_flHostPulseUntil[id] = until_time;
	}
	return 1;
}

public native_pvs_set_bounty(plugin_id, num_params)
{
	new host = get_param(1);
	new target = get_param(2);
	if (1 <= host <= 32)
	{
		g_iHostBountyTarget[host] = (1 <= target <= 32) ? target : 0;
	}
	return 1;
}

public native_pvs_set_esca_box(plugin_id, num_params)
{
	new host = get_param(1);
	new Float:until_time = get_param_f(2);
	if (1 <= host <= 32)
	{
		g_flHostEscaBoxUntil[host] = (until_time > 0.0) ? until_time : 0.0;
	}
	return 1;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	// 1 = Spectators / Dead only (plus per-host Kill-Pulse / VIP Bounty exceptions)
	// 2 = Everyone (including alive players for testing/modes)
	g_pCvarEnabled = register_cvar("caster_pvs_unblock", "1");

	// Safe POST-hook for entity networking
	register_forward(FM_AddToFullPack, "fw_AddToFullPack_Post", 1);

	// Tactical Radar mode selector (0=PVS default, 1=CS2 style, 2=All enemies)
	register_clcmd("mm_radar_mode", "Cmd_RadarMode");
	register_clcmd("mm_radar_req", "Cmd_RadarReq");
	register_event("CurWeapon", "Event_CurWeapon_Radar", "be", "1=1");

	set_task(0.2, "Task_RadarTick", TASK_RADAR_TICK, _, _, "b");
}

stock bool:IsTrueFFA(&outMode)
{
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");

	if (g_pCvarGameMode)
	{
		new gm = get_pcvar_num(g_pCvarGameMode);
		outMode = gm;
		if (gm == 0)
			return (cvar_exists("csdm_ffa") && get_cvar_num("csdm_ffa") > 0);
		if (gm == 1 || gm == 2)
			return false;
		if (gm == 3)
			return (cvar_exists("sm_ffa") && get_cvar_num("sm_ffa") > 0);
		if (gm == 4)
			return (cvar_exists("snow_ffa") && get_cvar_num("snow_ffa") > 0);
		return false;
	}

	outMode = -1;
	return (cvar_exists("mp_freeforall") && get_cvar_num("mp_freeforall") > 0);
}

stock SendDirectorMsg(id, const packet[], bool:reliable)
{
	if (!is_user_connected(id) || is_user_bot(id))
		return;

	new len = strlen(packet);
	if (len <= 0 || len > 220)
		return;

	message_begin(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, 51, _, id); // SVC_DIRECTOR = 51
	write_byte(len + 31);
	write_byte(6);        // DRC_CMD_MESSAGE
	write_byte(0);        // effect
	write_long(0);        // color
	write_long(_:-2.0);   // off-screen x = -2.0
	write_long(_:-2.0);   // off-screen y = -2.0
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_string(packet);
	message_end();
}

stock SendRadarInfo(id, bool:reliable)
{
	new gm = -1;
	new bool:bFFA = IsTrueFFA(gm);
	new pkt[48];
	formatex(pkt, charsmax(pkt), "RINF:%d:%d", bFFA ? 1 : 0, gm);
	SendDirectorMsg(id, pkt, reliable);
}

public Cmd_RadarMode(id)
{
	if (1 <= id <= 32 && read_argc() >= 2)
	{
		new arg[8];
		read_argv(1, arg, charsmax(arg));
		g_iHostRadarMode[id] = clamp(str_to_num(arg), 0, 2);
		SendRadarInfo(id, false);
	}
	return PLUGIN_HANDLED;
}

public Cmd_RadarReq(id)
{
	if (1 <= id <= 32)
	{
		SendRadarInfo(id, false);
	}
	return PLUGIN_HANDLED;
}

public Event_CurWeapon_Radar(id)
{
	if (id < 1 || id > 32 || !is_user_alive(id))
		return;

	new wpnId = read_data(2);
	new clip = read_data(3);

	if (wpnId == g_iLastWeaponId[id] && clip >= 0 && g_iLastClip[id] > clip)
	{
		if (wpnId != CSW_KNIFE && wpnId != CSW_HEGRENADE && wpnId != CSW_FLASHBANG && wpnId != CSW_SMOKEGRENADE && wpnId != CSW_C4)
		{
			g_flLastFireTime[id] = get_gametime();
		}
	}

	g_iLastWeaponId[id] = wpnId;
	g_iLastClip[id] = clip;
}

public Task_SendJoinRadarInfo(taskid)
{
	new id = taskid - TASK_RADAR_JOIN_BASE;
	if (1 <= id <= 32 && is_user_connected(id) && !is_user_bot(id))
	{
		SendRadarInfo(id, true);
	}
}

public Task_RadarTick()
{
	new gm = -1;
	new bool:bFFA = IsTrueFFA(gm);
	new iFFA = bFFA ? 1 : 0;

	g_iRadarTickCounter++;
	if (iFFA != g_iLastSentFFA || gm != g_iLastSentMode)
	{
		g_iLastSentFFA = iFFA;
		g_iLastSentMode = gm;
		new pkt[48];
		formatex(pkt, charsmax(pkt), "RINF:%d:%d", iFFA, gm);
		for (new h = 1; h <= 32; h++)
		{
			if (is_user_connected(h) && !is_user_bot(h))
				SendDirectorMsg(h, pkt, true);
		}
	}
	else if (g_iRadarTickCounter % 20 == 0)
	{
		// Periodic unreliable refresh (~4s) in case a client missed state during map load
		new pkt[48];
		formatex(pkt, charsmax(pkt), "RINF:%d:%d", iFFA, gm);
		for (new h = 1; h <= 32; h++)
		{
			if (is_user_connected(h) && !is_user_bot(h))
				SendDirectorMsg(h, pkt, false);
		}
	}

	// Only send RADR: packets to hosts that explicitly opted into Mode 1 (CS2) or Mode 2 (All)
	new bool:anyOptIn = false;
	for (new h = 1; h <= 32; h++)
	{
		if (g_iHostRadarMode[h] > 0 && is_user_connected(h) && !is_user_bot(h))
		{
			anyOptIn = true;
			break;
		}
	}
	if (!anyOptIn)
		return;

	new Float:now = get_gametime();
	new maxPlr = get_maxplayers();
	new bool:pAlive[33];
	new CsTeams:pTeam[33];
	new pX[33], pY[33], pFlags[33];
	new Float:pOrig[33][3];

	for (new i = 1; i <= maxPlr && i <= 32; i++)
	{
		if (is_user_alive(i))
		{
			pAlive[i] = true;
			pTeam[i] = cs_get_user_team(i);
			pev(i, pev_origin, pOrig[i]);
			pX[i] = floatround(pOrig[i][0]);
			pY[i] = floatround(pOrig[i][1]);
			new fl = 0;
			if (now - g_flLastFireTime[i] <= 2.2) fl |= 1;
			if (pev(i, pev_weapons) & (1 << CSW_C4)) fl |= 2;
			pFlags[i] = fl;
		}
		else
		{
			pAlive[i] = false;
		}
	}

	new pkt[208], entry[28];
	for (new h = 1; h <= maxPlr && h <= 32; h++)
	{
		new rmode = g_iHostRadarMode[h];
		if (rmode <= 0 || !is_user_connected(h) || is_user_bot(h))
			continue;

		new CsTeams:hostTeam = cs_get_user_team(h);
		new Float:hx = pOrig[h][0], Float:hy = pOrig[h][1];
		new chunk = 0;
		new len = formatex(pkt, charsmax(pkt), "RADR:%d:", chunk);
		new entriesInChunk = 0;

		for (new i = 1; i <= maxPlr && i <= 32; i++)
		{
			if (i == h || !pAlive[i])
				continue;

			new bool:include = false;
			if (rmode == 2)
			{
				include = true;
			}
			else if (rmode == 1)
			{
				new bool:isMate = (!bFFA && (hostTeam == CS_TEAM_T || hostTeam == CS_TEAM_CT) && pTeam[i] == hostTeam);
				if (isMate || (pFlags[i] & 1))
				{
					include = true;
				}
				else if (pAlive[h])
				{
					new Float:dx = pOrig[i][0] - hx;
					new Float:dy = pOrig[i][1] - hy;
					if (dx * dx + dy * dy <= 480.0 * 480.0)
						include = true;
				}
			}

			if (!include)
				continue;

			new elen = formatex(entry, charsmax(entry), "%d,%d,%d,%d;", i, pX[i], pY[i], pFlags[i]);
			if (entriesInChunk >= 10 || len + elen > 180)
			{
				SendDirectorMsg(h, pkt, false);
				chunk++;
				len = formatex(pkt, charsmax(pkt), "RADR:%d:", chunk);
				entriesInChunk = 0;
			}
			len += formatex(pkt[len], charsmax(pkt) - len, "%s", entry);
			entriesInChunk++;
		}

		if (entriesInChunk > 0)
		{
			SendDirectorMsg(h, pkt, false);
		}
	}
}

public plugin_cfg()
{
	g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
}

public client_putinserver(id)
{
	if (1 <= id <= 32)
	{
		g_flHostPulseUntil[id] = 0.0;
		g_iHostBountyTarget[id] = 0;
		g_flHostEscaBoxUntil[id] = 0.0;
		g_iHostRadarMode[id] = 0;
		g_iLastClip[id] = -1;
		g_iLastWeaponId[id] = 0;
		g_flLastFireTime[id] = -100.0;
		remove_task(TASK_RADAR_JOIN_BASE + id);
		if (!is_user_bot(id))
			set_task(0.7, "Task_SendJoinRadarInfo", TASK_RADAR_JOIN_BASE + id);
	}
}

public client_disconnected(id)
{
	if (1 <= id <= 32)
	{
		remove_task(TASK_RADAR_JOIN_BASE + id);
		g_flHostPulseUntil[id] = 0.0;
		g_iHostBountyTarget[id] = 0;
		g_flHostEscaBoxUntil[id] = 0.0;
		g_iHostRadarMode[id] = 0;
		g_iLastClip[id] = -1;
		g_iLastWeaponId[id] = 0;
		g_flLastFireTime[id] = -100.0;
	}
	for (new i = 1; i <= 32; i++)
	{
		if (g_iHostBountyTarget[i] == id)
		{
			g_iHostBountyTarget[i] = 0;
		}
	}
}

public fw_AddToFullPack_Post(es_handle, e, ent, host, hostflags, player, pSet)
{
	new mode = get_pcvar_num(g_pCvarEnabled);
	if (mode <= 0)
		return FMRES_IGNORED;

	// Only process valid alive player entities being sent to a connected client
	if (!player || !is_user_alive(ent) || !is_user_connected(host))
		return FMRES_IGNORED;

	// Do not process self
	if (host == ent)
		return FMRES_IGNORED;

	// Ensure host has joined the game (not unassigned / connecting)
	new CsTeams:team = cs_get_user_team(host);
	if (team != CS_TEAM_T && team != CS_TEAM_CT && team != CS_TEAM_SPECTATOR)
		return FMRES_IGNORED;

	// Real-time health transmission via 16-bit colormap delta (0xA500 | hp)
	new hp = get_user_health(ent);
	if (hp < 0) hp = 0;
	if (hp > 255) hp = 255;
	set_es(es_handle, ES_ColorMap, 0xA500 | (hp & 0xFF));

	// If engine/game already decided to send this entity, don't interfere
	if (get_orig_retval() != 0)
		return FMRES_HANDLED;

	// Mode 1: only unblock hidden/culled players if host is dead or a spectator,
	// OR if host has active Kill-Pulse OR ent is host's active VIP Bounty target.
	// Mode 2: unblock for everyone (spectators and alive players)
	if (mode == 1 && is_user_alive(host))
	{
		new Float:curTime = get_gametime();
		new bool:bAllowPulse = (curTime < g_flHostPulseUntil[host]);
		new bool:bAllowBounty = (g_iHostBountyTarget[host] > 0 && ent == g_iHostBountyTarget[host]);
		new bool:bAllowEscaBox = false;
		if (g_flHostEscaBoxUntil[host] > 0.0)
		{
			if (!g_pCvarGameMode)
				g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
			if (g_pCvarGameMode && get_pcvar_num(g_pCvarGameMode) == 2)
			{
				bAllowEscaBox = (curTime < g_flHostEscaBoxUntil[host]);
				if (!bAllowEscaBox)
					g_flHostEscaBoxUntil[host] = 0.0;
			}
			else
			{
				g_flHostEscaBoxUntil[host] = 0.0;
			}
		}
		if (!bAllowPulse && !bAllowBounty && !bAllowEscaBox)
			return FMRES_IGNORED;
	}

	// Entity was culled by engine/game PVS:
	// Safely fill all required entity_state_s fields from entity pev
	new Float:origin[3], Float:angles[3];
	pev(ent, pev_origin, origin);
	pev(ent, pev_angles, angles);

	set_es(es_handle, ES_EntityType, 1);
	set_es(es_handle, ES_Number, ent);
	set_es(es_handle, ES_Origin, origin);
	set_es(es_handle, ES_Angles, angles);
	set_es(es_handle, ES_ModelIndex, pev(ent, pev_modelindex));
	set_es(es_handle, ES_Solid, SOLID_SLIDEBOX);
	set_es(es_handle, ES_MoveType, MOVETYPE_WALK);
	set_es(es_handle, ES_Sequence, pev(ent, pev_sequence));
	set_es(es_handle, ES_GaitSequence, pev(ent, pev_gaitsequence));
	set_es(es_handle, ES_Frame, pev(ent, pev_frame));
	set_es(es_handle, ES_AnimTime, pev(ent, pev_animtime));
	set_es(es_handle, ES_Skin, pev(ent, pev_skin));
	set_es(es_handle, ES_Body, pev(ent, pev_body));
	set_es(es_handle, ES_Effects, pev(ent, pev_effects));
	set_es(es_handle, ES_UseHull, pev(ent, pev_bInDuck) ? 1 : 0);
	set_es(es_handle, ES_ColorMap, 0xA500 | (hp & 0xFF));

	// Force engine to include entity in network packet
	forward_return(FMV_CELL, 1);
	return FMRES_OVERRIDE;
}
