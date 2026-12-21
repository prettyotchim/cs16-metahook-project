#include <amxmodx>
#include <fakemeta>
#include <cstrike>

#define PLUGIN "Caster X-Ray PVS Unblocker"
#define VERSION "2.2"
#define AUTHOR "Antigravity"

new g_pCvarEnabled;

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	// 1 = Spectators / Dead only, 2 = Everyone (including alive players for testing/modes)
	g_pCvarEnabled = register_cvar("caster_pvs_unblock", "1");

	// Safe POST-hook for entity networking
	register_forward(FM_AddToFullPack, "fw_AddToFullPack_Post", 1);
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

	// Mode 1: only unblock hidden/culled players if host is dead or a spectator
	// Mode 2: unblock for everyone (spectators and alive players)
	if (mode == 1 && is_user_alive(host))
		return FMRES_IGNORED;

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
