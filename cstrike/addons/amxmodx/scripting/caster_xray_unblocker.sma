#include <amxmodx>
#include <fakemeta>
#include <cstrike>

#define PLUGIN "Caster X-Ray PVS Unblocker"
#define VERSION "2.3"
#define AUTHOR "Antigravity"

new g_pCvarEnabled;
new g_pCvarGameMode;
new Float:g_flHostPulseUntil[33];
new g_iHostBountyTarget[33];
new Float:g_flHostEscaBoxUntil[33];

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
	}
}

public client_disconnected(id)
{
	if (1 <= id <= 32)
	{
		g_flHostPulseUntil[id] = 0.0;
		g_iHostBountyTarget[id] = 0;
		g_flHostEscaBoxUntil[id] = 0.0;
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
