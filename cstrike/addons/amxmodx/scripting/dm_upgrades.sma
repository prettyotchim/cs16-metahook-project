#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <fun>
#include <cstrike>
#include <nvault>
#include <xs>

#define PLUGIN "DM Upgrades (Kill-Pulse & VIP Bounty)"
#define VERSION "1.0"
#define AUTHOR "Antigravity"

native caster_pvs_set_pulse(id, Float:until_time);
native caster_pvs_set_bounty(host, target);
native csdm_is_protected(id);

#define TASK_BOUNTY_TICK 4100

new bool:g_bHasUnblocker = false;
new bool:g_bHasCsdm = false;

new g_pCvarGameMode;
new g_pCvarKillPulse;
new g_pCvarKillPulseDur;
new g_pCvarBounty;
new g_pCvarBountyWpnMode;

new g_hVaultBounty = INVALID_HANDLE;
new g_szMapKey[48];
new g_iMapRecord = 0;

new g_iBountyTarget[33];
new g_iBountyStreak[33];
new Float:g_flBountyEnd[33];
new Float:g_flBountyMaxTime[33];
new Float:g_flNextBountyPick[33];
new bool:g_bBountyWasActive[33];
new g_iCycleWeaponIdx[33];

new const Float:g_flBountyTimers[4] = { 14.0, 12.0, 10.0, 9.0 };

new const g_iMaxClip[31] = {
	0, 13, 0, 10, 1, 7, 1, 30, 30, 1, 30, 20, 25, 30, 35, 25, 12, 20, 10, 30, 100, 8, 30, 30, 20, 2, 7, 30, 30, 0, 50
};

new const g_szPrimaryWeapons[][] = {
	"weapon_m4a1",
	"weapon_ak47",
	"weapon_awp",
	"weapon_scout",
	"weapon_famas",
	"weapon_mp5navy",
	"weapon_m3"
};

new const g_iPrimaryCswIds[] = {
	CSW_M4A1,
	CSW_AK47,
	CSW_AWP,
	CSW_SCOUT,
	CSW_FAMAS,
	CSW_MP5NAVY,
	CSW_M3
};

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (trap == 0 && (equal(name, "caster_pvs_set_pulse") || equal(name, "caster_pvs_set_bounty") || equal(name, "csdm_is_protected")))
	{
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	precache_sound("buttons/blip2.wav");
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarGameMode = register_cvar("amx_gamemode", "0");
	g_pCvarKillPulse = register_cvar("dm_killpulse", "0");
	g_pCvarKillPulseDur = register_cvar("dm_killpulse_dur", "2.5");
	g_pCvarBounty = register_cvar("dm_bounty", "0");
	g_pCvarBountyWpnMode = register_cvar("dm_bounty_weapon_mode", "1");

	register_concmd("dm_set_killpulse", "Cmd_SetKillPulse");
	register_concmd("dm_set_bounty", "Cmd_SetBounty");

	register_event("DeathMsg", "Event_DeathMsg", "a");
	RegisterHam(Ham_Spawn, "player", "fw_PlayerSpawn_Post", 1);

	new szMap[32];
	get_mapname(szMap, charsmax(szMap));
	strtolower(szMap);
	formatex(g_szMapKey, charsmax(g_szMapKey), "rec_%s", szMap);

	g_hVaultBounty = nvault_open("bounty_records");
	if (g_hVaultBounty != INVALID_HANDLE)
	{
		g_iMapRecord = nvault_get(g_hVaultBounty, g_szMapKey);
		if (g_iMapRecord < 0)
			g_iMapRecord = 0;
	}

	set_task(0.25, "Task_BountyTick", TASK_BOUNTY_TICK, "", 0, "b");
}

public plugin_cfg()
{
	g_bHasUnblocker = (find_plugin_byfile("caster_xray_unblocker.amxx") != INVALID_PLUGIN_ID);
	g_bHasCsdm = (find_plugin_byfile("csdm_core.amxx") != INVALID_PLUGIN_ID);
}

public plugin_end()
{
	remove_task(TASK_BOUNTY_TICK);
	if (g_hVaultBounty != INVALID_HANDLE)
	{
		nvault_close(g_hVaultBounty);
		g_hVaultBounty = INVALID_HANDLE;
	}
}

stock GetGameMode()
{
	return g_pCvarGameMode ? get_pcvar_num(g_pCvarGameMode) : get_cvar_num("amx_gamemode");
}

stock bool:IsFFAActive()
{
	return (get_cvar_num("csdm_ffa") > 0 || get_cvar_num("mp_freeforall") > 0);
}

stock SetPulse(id, Float:untilTime)
{
	if (g_bHasUnblocker)
	{
		caster_pvs_set_pulse(id, untilTime);
	}
}

stock SetBountyHost(host, target)
{
	if (g_bHasUnblocker)
	{
		caster_pvs_set_bounty(host, target);
	}
}

stock bool:IsCsdmProtected(id)
{
	if (g_bHasCsdm)
	{
		return (csdm_is_protected(id) != 0);
	}
	return false;
}

stock SendDirectorMsg(id, const packet[], bool:reliable = true)
{
	if (!is_user_connected(id) || is_user_bot(id))
		return;

	message_begin(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, 51, _, id); // SVC_DIRECTOR = 51
	write_byte(strlen(packet) + 31);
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

stock ClearKillPulse(id)
{
	if (!is_user_connected(id) || is_user_bot(id))
		return;

	SetPulse(id, 0.0);
	SendDirectorMsg(id, "DMKP:0.00:0", true);
}

stock ClearBountyForPlayer(id, bool:sendClear)
{
	g_iBountyTarget[id] = 0;
	g_iBountyStreak[id] = 0;
	g_flBountyEnd[id] = 0.0;
	g_flBountyMaxTime[id] = 14.0;
	g_flNextBountyPick[id] = 0.0;
	g_bBountyWasActive[id] = false;

	SetBountyHost(id, 0);

	if (sendClear && is_user_connected(id) && !is_user_bot(id))
	{
		new pkt[64];
		formatex(pkt, charsmax(pkt), "VIPB:0:0:0.00:0:%d:14.00", g_iMapRecord);
		SendDirectorMsg(id, pkt, true);
	}
}

stock SaveMapRecord(streak)
{
	if (streak <= g_iMapRecord)
		return;

	g_iMapRecord = streak;
	if (g_hVaultBounty != INVALID_HANDLE)
	{
		new szVal[16];
		num_to_str(g_iMapRecord, szVal, charsmax(szVal));
		nvault_set(g_hVaultBounty, g_szMapKey, szVal);
	}
}

public client_putinserver(id)
{
	g_iCycleWeaponIdx[id] = 0;
	ClearBountyForPlayer(id, false);
}

public client_disconnected(id)
{
	ClearKillPulse(id);
	ClearBountyForPlayer(id, false);

	new Float:now = get_gametime();
	for (new i = 1; i <= 32; i++)
	{
		if (g_iBountyTarget[i] == id)
		{
			g_iBountyTarget[i] = 0;
			SetBountyHost(i, 0);
			g_flNextBountyPick[i] = now + 1.5;
		}
	}
}

public fw_PlayerSpawn_Post(id)
{
	if (!is_user_alive(id) || is_user_bot(id))
		return;

	ClearKillPulse(id);

	if (GetGameMode() == 0 && get_pcvar_num(g_pCvarBounty))
	{
		if (g_iBountyTarget[id] == 0 && g_flNextBountyPick[id] <= 0.0)
		{
			g_flNextBountyPick[id] = get_gametime() + 1.5;
		}
	}
}

public Cmd_SetKillPulse(id)
{
	if (read_argc() < 2)
		return PLUGIN_HANDLED;

	new arg1[8];
	read_argv(1, arg1, charsmax(arg1));
	new enable = clamp(str_to_num(arg1), 0, 1);
	set_pcvar_num(g_pCvarKillPulse, enable);

	if (read_argc() >= 3)
	{
		new arg2[16];
		read_argv(2, arg2, charsmax(arg2));
		new Float:dur = floatclamp(str_to_float(arg2), 2.0, 3.0);
		set_pcvar_float(g_pCvarKillPulseDur, dur);
	}

	if (!enable)
	{
		for (new i = 1; i <= 32; i++)
		{
			if (is_user_connected(i) && !is_user_bot(i))
			{
				ClearKillPulse(i);
			}
		}
	}
	return PLUGIN_HANDLED;
}

public Cmd_SetBounty(id)
{
	if (read_argc() < 2)
		return PLUGIN_HANDLED;

	new arg1[8];
	read_argv(1, arg1, charsmax(arg1));
	new enable = clamp(str_to_num(arg1), 0, 1);
	set_pcvar_num(g_pCvarBounty, enable);

	if (read_argc() >= 3)
	{
		new arg2[8];
		read_argv(2, arg2, charsmax(arg2));
		new wmode = clamp(str_to_num(arg2), 0, 2);
		set_pcvar_num(g_pCvarBountyWpnMode, wmode);
	}

	if (!enable)
	{
		for (new i = 1; i <= 32; i++)
		{
			ClearBountyForPlayer(i, true);
		}
	}
	else if (GetGameMode() == 0)
	{
		new Float:now = get_gametime();
		for (new i = 1; i <= 32; i++)
		{
			if (is_user_alive(i) && !is_user_bot(i) && g_iBountyTarget[i] == 0)
			{
				g_flNextBountyPick[i] = now + 1.5;
			}
		}
	}
	return PLUGIN_HANDLED;
}

public Event_DeathMsg()
{
	new killer = read_data(1);
	new victim = read_data(2);

	if (1 <= victim <= 32 && is_user_connected(victim) && !is_user_bot(victim))
	{
		ClearKillPulse(victim);
	}

	if (GetGameMode() != 0)
		return;

	if (killer < 1 || killer > 32 || killer == victim || !is_user_alive(killer) || is_user_bot(killer))
		return;

	new bool:bFFA = IsFFAActive();
	new bool:isTK = (!bFFA && cs_get_user_team(killer) == cs_get_user_team(victim));
	if (isTK)
		return;

	new Float:now = get_gametime();

	// VIP Bounty kill takes priority and grants extended 4.5s Kill-Pulse + Full Reset
	if (get_pcvar_num(g_pCvarBounty) && g_iBountyTarget[killer] == victim)
	{
		HandleBountyKill(killer, now);
		return;
	}

	// Normal Kill-Pulse WH
	if (get_pcvar_num(g_pCvarKillPulse))
	{
		new Float:dur = floatclamp(get_pcvar_float(g_pCvarKillPulseDur), 2.0, 3.0);
		SetPulse(killer, now + dur);

		new pkt[32];
		formatex(pkt, charsmax(pkt), "DMKP:%.2f:%d", dur, bFFA ? 1 : 0);
		SendDirectorMsg(killer, pkt, true);
	}
}

stock HandleBountyKill(killer, Float:now)
{
	g_iBountyTarget[killer] = 0;
	SetBountyHost(killer, 0);

	g_iBountyStreak[killer]++;
	SaveMapRecord(g_iBountyStreak[killer]);

	// 1. Full Reset: 100 HP, 100 Armor, full clips on all carried weapons, reset ability cooldowns
	set_user_health(killer, 100);
	cs_set_user_armor(killer, 100, CS_ARMOR_VESTHELM);
	RefillAllCarriedClips(killer);
	server_cmd("amx_reset_abilities_cd %d", killer);

	// 2. Extended Kill-Pulse (4.50s)
	SetPulse(killer, now + 4.5);
	new kpPkt[32];
	formatex(kpPkt, charsmax(kpPkt), "DMKP:4.50:%d", IsFFAActive() ? 1 : 0);
	SendDirectorMsg(killer, kpPkt, true);

	// 3. Weapon switch per dm_bounty_weapon_mode (0=Keep, 1=Random, 2=Cycle)
	new wpnMode = clamp(get_pcvar_num(g_pCvarBountyWpnMode), 0, 2);
	if (wpnMode != 0)
	{
		SwitchBountyPrimaryWeapon(killer, wpnMode);
	}

	// 4. Subtle confirmation sound
	emit_sound(killer, CHAN_STATIC, "buttons/blip2.wav", 0.35, ATTN_NORM, 0, PITCH_NORM);

	// 5. Schedule next target pick in 1.5s & immediately update VIPB HUD
	g_flNextBountyPick[killer] = now + 1.5;

	new pkt[64];
	formatex(pkt, charsmax(pkt), "VIPB:1:0:0.00:%d:%d:14.00", g_iBountyStreak[killer], g_iMapRecord);
	SendDirectorMsg(killer, pkt, true);
}

stock RefillAllCarriedClips(id)
{
	new weapons[32], num;
	get_user_weapons(id, weapons, num);

	for (new i = 0; i < num; i++)
	{
		new wpn_id = weapons[i];
		if (wpn_id == CSW_KNIFE || wpn_id == CSW_HEGRENADE || wpn_id == CSW_FLASHBANG || wpn_id == CSW_SMOKEGRENADE || wpn_id == CSW_C4)
			continue;

		new wpn_name[32];
		get_weaponname(wpn_id, wpn_name, charsmax(wpn_name));
		new wpn_ent = find_ent_by_owner(-1, wpn_name, id);
		if (wpn_ent > 0 && 1 <= wpn_id < sizeof(g_iMaxClip) && g_iMaxClip[wpn_id] > 0)
		{
			cs_set_weapon_ammo(wpn_ent, g_iMaxClip[wpn_id]);
		}
		cs_set_user_bpammo(id, wpn_id, 200);
	}
}

stock SwitchBountyPrimaryWeapon(id, wpnMode)
{
	new weapons[32], num;
	get_user_weapons(id, weapons, num);

	new curPrimaryCsw = 0;
	new curSecondaryCsw = 0;

	for (new i = 0; i < num; i++)
	{
		new wid = weapons[i];
		if (wid == CSW_P228 || wid == CSW_ELITE || wid == CSW_FIVESEVEN || wid == CSW_USP || wid == CSW_GLOCK18 || wid == CSW_DEAGLE)
		{
			curSecondaryCsw = wid;
		}
		else if (wid != CSW_KNIFE && wid != CSW_HEGRENADE && wid != CSW_FLASHBANG && wid != CSW_SMOKEGRENADE && wid != CSW_C4)
		{
			curPrimaryCsw = wid;
		}
	}

	new curIdx = -1;
	for (new i = 0; i < sizeof(g_iPrimaryCswIds); i++)
	{
		if (g_iPrimaryCswIds[i] == curPrimaryCsw)
		{
			curIdx = i;
			break;
		}
	}

	new nextIdx = 0;
	new totalPrim = sizeof(g_szPrimaryWeapons);
	if (wpnMode == 1)
	{
		// Random (different from current if possible)
		if (totalPrim > 1 && curIdx >= 0)
		{
			do
			{
				nextIdx = random_num(0, totalPrim - 1);
			}
			while (nextIdx == curIdx);
		}
		else
		{
			nextIdx = random_num(0, totalPrim - 1);
		}
	}
	else
	{
		// Cycle
		if (curIdx >= 0)
		{
			nextIdx = (curIdx + 1) % totalPrim;
		}
		else
		{
			nextIdx = (g_iCycleWeaponIdx[id] + 1) % totalPrim;
		}
	}
	g_iCycleWeaponIdx[id] = nextIdx;

	new szSecName[32];
	if (curSecondaryCsw > 0)
	{
		get_weaponname(curSecondaryCsw, szSecName, charsmax(szSecName));
	}
	else
	{
		copy(szSecName, charsmax(szSecName), "weapon_deagle");
		curSecondaryCsw = CSW_DEAGLE;
	}

	strip_user_weapons(id);
	give_item(id, "weapon_knife");
	give_item(id, "item_assaultsuit");
	cs_set_user_armor(id, 100, CS_ARMOR_VESTHELM);

	give_item(id, szSecName);
	cs_set_user_bpammo(id, curSecondaryCsw, 200);

	give_item(id, g_szPrimaryWeapons[nextIdx]);
	cs_set_user_bpammo(id, g_iPrimaryCswIds[nextIdx], 200);

	RefillAllCarriedClips(id);

	client_cmd(id, "%s", g_szPrimaryWeapons[nextIdx]);
	engclient_cmd(id, g_szPrimaryWeapons[nextIdx]);
}

stock PickBountyTarget(host)
{
	new Float:vHostOrigin[3];
	pev(host, pev_origin, vHostOrigin);

	new bool:bFFA = IsFFAActive();
	new CsTeams:hostTeam = cs_get_user_team(host);

	new inRange[32], inRangeCount = 0;
	new fallbackTarget = 0;
	new Float:nearestDist = 999999.0;

	new maxPlr = get_maxplayers();
	for (new bot = 1; bot <= maxPlr; bot++)
	{
		if (bot == host || !is_user_alive(bot) || !is_user_bot(bot))
			continue;

		if (!bFFA && cs_get_user_team(bot) == hostTeam)
			continue;

		if (IsCsdmProtected(bot))
			continue;

		new Float:td;
		pev(bot, pev_takedamage, td);
		if (td == DAMAGE_NO)
			continue;

		new Float:vBotOrigin[3];
		pev(bot, pev_origin, vBotOrigin);
		new Float:dist = get_distance_f(vHostOrigin, vBotOrigin);

		if (dist >= 600.0 && dist <= 1500.0)
		{
			inRange[inRangeCount++] = bot;
		}

		if (dist < nearestDist)
		{
			nearestDist = dist;
			fallbackTarget = bot;
		}
	}

	if (inRangeCount > 0)
	{
		return inRange[random_num(0, inRangeCount - 1)];
	}
	return fallbackTarget;
}

public Task_BountyTick()
{
	new bool:bEnabled = (GetGameMode() == 0 && get_pcvar_num(g_pCvarBounty) == 1);
	new Float:now = get_gametime();

	if (!bEnabled)
	{
		for (new id = 1; id <= 32; id++)
		{
			if (g_bBountyWasActive[id] || g_iBountyTarget[id] != 0)
			{
				ClearBountyForPlayer(id, true);
			}
		}
		return;
	}

	for (new id = 1; id <= 32; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
			continue;

		if (!is_user_alive(id))
		{
			if (g_bBountyWasActive[id] || g_iBountyTarget[id] != 0)
			{
				ClearBountyForPlayer(id, true);
			}
			continue;
		}

		g_bBountyWasActive[id] = true;

		new target = g_iBountyTarget[id];
		if (target > 0)
		{
			if (!is_user_alive(target))
			{
				g_iBountyTarget[id] = 0;
				SetBountyHost(id, 0);
				g_flNextBountyPick[id] = now + 1.5;
			}
			else if (now >= g_flBountyEnd[id])
			{
				// Timer expired -> streak resets, re-pick after 1.5s
				g_iBountyTarget[id] = 0;
				SetBountyHost(id, 0);
				g_iBountyStreak[id] = 0;
				g_flNextBountyPick[id] = now + 1.5;
			}
		}

		if (g_iBountyTarget[id] == 0)
		{
			if (g_flNextBountyPick[id] <= 0.0)
			{
				g_flNextBountyPick[id] = now + 1.5;
			}

			if (now >= g_flNextBountyPick[id])
			{
				new newTarget = PickBountyTarget(id);
				if (newTarget > 0)
				{
					new timerIdx = min(g_iBountyStreak[id], 3);
					new Float:maxTime = g_flBountyTimers[timerIdx];
					g_iBountyTarget[id] = newTarget;
					g_flBountyMaxTime[id] = maxTime;
					g_flBountyEnd[id] = now + maxTime;
					SetBountyHost(id, newTarget);
				}
				else
				{
					g_flNextBountyPick[id] = now + 0.5;
				}
			}
		}

		new pkt[64];
		if (g_iBountyTarget[id] > 0)
		{
			new Float:timeLeft = g_flBountyEnd[id] - now;
			if (timeLeft < 0.0)
				timeLeft = 0.0;

			SetBountyHost(id, g_iBountyTarget[id]);
			formatex(pkt, charsmax(pkt), "VIPB:1:%d:%.2f:%d:%d:%.2f",
				g_iBountyTarget[id], timeLeft, g_iBountyStreak[id], g_iMapRecord, g_flBountyMaxTime[id]);
		}
		else
		{
			formatex(pkt, charsmax(pkt), "VIPB:1:0:0.00:%d:%d:14.00",
				g_iBountyStreak[id], g_iMapRecord);
		}
		SendDirectorMsg(id, pkt, false);
	}
}
