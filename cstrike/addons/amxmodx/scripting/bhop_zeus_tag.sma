#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <engine>
#include <hamsandwich>
#include <fun>
#include <cstrike>

#define PLUGIN  "Bhop Zeus Tag"
#define VERSION "1.0"
#define AUTHOR  "AI"

// CS 1.6 weapon entity offsets (Windows HL25 / Linux ReHLDS)
#define XO_WEAPON             4
#define m_pPlayer             41
#define m_flNextPrimaryAttack 46
#define m_flNextSecondaryAttack 47
#define m_flTimeWeaponIdle    48
#define m_iClip               51
#define m_fInReload           54

#define TASK_SYNC_STATE       8401
#define TASK_BOT_AI           8402
#define TASK_READY_CHIME      8403

#define SND_FIRE_PRIMARY      "weapons/electro5.wav"
#define SND_FIRE_ZAP          "debris/zap1.wav"
#define SND_HIT_STUN          "debris/zap4.wav"
#define SND_HIT_SPARK         "buttons/spark6.wav"
#define SND_READY             "debris/zap2.wav"

new const g_szCrackles[][] = {
	"buttons/spark1.wav",
	"buttons/spark2.wav",
	"buttons/spark3.wav",
	"buttons/spark4.wav"
};

new g_pCvarGameMode;
new g_pCvarRange;
new g_pCvarCooldown;
new g_pCvarStun;
new g_pCvarHitRadius;

new bool:g_bIsOdysseyMap = false;
new bool:g_bWasActive = false;

new g_iTagger = 0;
new g_iLastSentTagger = -1;
new g_iStunnedVictim = 0; // Active stunned player for HUD sync (also equals g_iTagger after a hit)
new Float:g_flStunEnd[33];
new Float:g_flStunDur[33];
new Float:g_flZeusReadyAt[33];
new Float:g_flNextCrackle[33];
new bool:g_bChimePlayed[33];

new g_msgScreenFade;

public plugin_precache()
{
	new szMap[32];
	get_mapname(szMap, charsmax(szMap));
	if (containi(szMap, "bhop_winter_odyssey") == -1)
		return;

	precache_sound(SND_FIRE_PRIMARY);
	precache_sound(SND_FIRE_ZAP);
	precache_sound(SND_HIT_STUN);
	precache_sound(SND_HIT_SPARK);
	precache_sound(SND_READY);
	for (new i = 0; i < sizeof(g_szCrackles); i++)
		precache_sound(g_szCrackles[i]);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarRange     = register_cvar("zeus_range", "240.0");
	g_pCvarCooldown  = register_cvar("zeus_cooldown", "3.0");
	g_pCvarStun      = register_cvar("zeus_stun", "6.0");
	g_pCvarHitRadius = register_cvar("zeus_hit_radius", "28.0");

	new szMap[32];
	get_mapname(szMap, charsmax(szMap));
	g_bIsOdysseyMap = (containi(szMap, "bhop_winter_odyssey") != -1);

	g_msgScreenFade = get_user_msgid("ScreenFade");

	register_clcmd("drop", "Cmd_BlockDrop");
	register_concmd("zeus_status", "Cmd_ZeusStatus");

	if (!g_bIsOdysseyMap)
		return;

	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_glock18", "OnGlockPrimaryAttack_Pre", 0);
	RegisterHam(Ham_Weapon_SecondaryAttack, "weapon_glock18", "OnGlockSecondaryAttack_Pre", 0);
	RegisterHam(Ham_Weapon_Reload, "weapon_glock18", "OnGlockReload_Pre", 0);
	RegisterHam(Ham_Item_Deploy, "weapon_glock18", "OnGlockDeploy_Post", 1);

	register_forward(FM_CmdStart, "Fwd_CmdStart_Pre", 0);
	register_forward(FM_PlayerPreThink, "Fwd_PlayerPreThink", 0);

	set_task(0.15, "Task_SyncState", TASK_SYNC_STATE, _, _, "b");
	set_task(0.25, "Task_BotZeusAI", TASK_BOT_AI, _, _, "b");
}

public plugin_cfg()
{
	g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	if (g_bIsOdysseyMap)
	{
		// Defensive one-shot clear if loaded via map/changelevel directly
		server_cmd("yb_quota_mode normal");
		if (cvar_exists("yb_quota")) set_cvar_num("yb_quota", 0);
		server_cmd("yb_quota 0");
		server_cmd("yb kickall");
	}
}

stock bool:IsZeusActive()
{
	if (!g_bIsOdysseyMap)
		return false;
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	return (!g_pCvarGameMode || get_pcvar_num(g_pCvarGameMode) == 0);
}

stock Float:GetZeusRange()
{
	new Float:r = g_pCvarRange ? get_pcvar_float(g_pCvarRange) : 240.0;
	return floatclamp(r, 80.0, 600.0);
}

stock Float:GetZeusCooldown()
{
	new Float:c = g_pCvarCooldown ? get_pcvar_float(g_pCvarCooldown) : 3.0;
	return floatclamp(c, 0.5, 15.0);
}

stock Float:GetZeusStun()
{
	new Float:s = g_pCvarStun ? get_pcvar_float(g_pCvarStun) : 6.0;
	return floatclamp(s, 0.5, 15.0);
}

stock Float:GetZeusHitRadius()
{
	new Float:r = g_pCvarHitRadius ? get_pcvar_float(g_pCvarHitRadius) : 28.0;
	return floatclamp(r, 8.0, 64.0);
}

stock SendDirectorAll(const packet[], bool:reliable)
{
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;
		message_begin(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, 51, _, i); // SVC_DIRECTOR = 51
		write_byte(strlen(packet) + 2);
		write_byte(6); // DRC_CMD_MESSAGE
		write_string(packet);
		message_end();
	}
}

stock SendScreenFade(id, r, g, b, a, Float:durSec, Float:holdSec)
{
	if (!is_user_connected(id) || is_user_bot(id) || !g_msgScreenFade)
		return;
	new dur = clamp(floatround(durSec * 4096.0), 0, 65535);
	new hold = clamp(floatround(holdSec * 4096.0), 0, 65535);
	message_begin(MSG_ONE_UNRELIABLE, g_msgScreenFade, _, id);
	write_short(dur);
	write_short(hold);
	write_short(0x0000); // FFADE_IN
	write_byte(r);
	write_byte(g);
	write_byte(b);
	write_byte(a);
	message_end();
}

stock CountAlivePlayers(aliveList[], maxCount)
{
	new count = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp && count < maxCount; i++)
	{
		if (is_user_connected(i) && is_user_alive(i))
			aliveList[count++] = i;
	}
	return count;
}

stock ClearPlayerGlow(id)
{
	if (is_user_connected(id))
		set_user_rendering(id, kRenderFxNone, 0, 0, 0, kRenderNormal, 0);
}

stock ApplyTaggerGlow(id)
{
	if (is_user_connected(id))
		set_user_rendering(id, kRenderFxGlowShell, 35, 220, 255, kRenderNormal, 18);
}

stock GiveKnifeOnly(id)
{
	if (!is_user_alive(id))
		return;
	strip_user_weapons(id);
	give_item(id, "weapon_knife");
	engclient_cmd(id, "weapon_knife");
	ClearPlayerGlow(id);
	set_pev(id, pev_maxspeed, 250.0);
}

stock GiveZeusOnly(id, Float:lockTime)
{
	if (!is_user_alive(id))
		return;
	strip_user_weapons(id);
	give_item(id, "weapon_glock18");
	cs_set_user_bpammo(id, CSW_GLOCK18, 0);
	// Disable Glock burst mode cleanly and keep clip=1 so client prediction NEVER loops auto-reload!
	new wep = find_ent_by_owner(-1, "weapon_glock18", id);
	if (pev_valid(wep))
	{
		cs_set_weapon_burst(wep, 0);
		set_pdata_int(wep, m_iClip, 1, XO_WEAPON);
		set_pdata_int(wep, m_fInReload, 0, XO_WEAPON);
		set_pdata_float(wep, m_flNextPrimaryAttack, lockTime > 0.2 ? lockTime : 0.2, XO_WEAPON);
		set_pdata_float(wep, m_flNextSecondaryAttack, 999.0, XO_WEAPON);
		set_pdata_float(wep, m_flTimeWeaponIdle, lockTime > 0.5 ? lockTime + 0.5 : 0.5, XO_WEAPON);
	}
	engclient_cmd(id, "weapon_glock18");
	ApplyTaggerGlow(id);
}

stock SyncGlockCooldownLock(id, Float:lockTime)
{
	new wep = find_ent_by_owner(-1, "weapon_glock18", id);
	if (pev_valid(wep))
	{
		set_pdata_int(wep, m_iClip, 1, XO_WEAPON);
		set_pdata_int(wep, m_fInReload, 0, XO_WEAPON);
		cs_set_user_bpammo(id, CSW_GLOCK18, 0);
		set_pdata_float(wep, m_flNextPrimaryAttack, lockTime > 0.05 ? lockTime : 0.0, XO_WEAPON);
		set_pdata_float(wep, m_flNextSecondaryAttack, 999.0, XO_WEAPON);
		set_pdata_float(wep, m_flTimeWeaponIdle, lockTime > 0.5 ? lockTime + 0.5 : 0.5, XO_WEAPON);
	}
}

stock AssignTagger(newId, Float:stunDuration)
{
	new Float:now = get_gametime();
	new oldId = g_iTagger;

	if (oldId >= 1 && oldId <= 32 && oldId != newId && is_user_alive(oldId))
	{
		g_flStunEnd[oldId] = 0.0;
		g_flStunDur[oldId] = 0.0;
		g_flZeusReadyAt[oldId] = 0.0;
		g_bChimePlayed[oldId] = true;
		GiveKnifeOnly(oldId);
		SendScreenFade(oldId, 80, 255, 165, 55, 0.35, 0.08);
	}

	g_iTagger = newId;
	g_bChimePlayed[newId] = (stunDuration <= 0.0);

	if (stunDuration > 0.0)
	{
		g_iStunnedVictim = newId;
		g_flStunEnd[newId] = now + stunDuration;
		g_flStunDur[newId] = stunDuration;
		g_flZeusReadyAt[newId] = now + stunDuration;
		g_flNextCrackle[newId] = now + 0.85;
		GiveZeusOnly(newId, stunDuration + 0.1);
		set_pev(newId, pev_maxspeed, 1.0);

		new Float:vel[3];
		pev(newId, pev_velocity, vel);
		vel[0] = 0.0;
		vel[1] = 0.0;
		if (vel[2] > 0.0) vel[2] = 0.0;
		set_pev(newId, pev_velocity, vel);

		// Shock visual jolt
		new Float:punch[3];
		punch[0] = random_float(-4.5, 4.5);
		punch[1] = random_float(-4.5, 4.5);
		punch[2] = random_float(-2.5, 2.5);
		set_pev(newId, pev_punchangle, punch);
		SendScreenFade(newId, 60, 210, 255, 120, 0.45, 0.18);
	}
	else
	{
		g_iStunnedVictim = 0;
		g_flStunEnd[newId] = 0.0;
		g_flStunDur[newId] = 0.0;
		g_flZeusReadyAt[newId] = now + 0.25;
		GiveZeusOnly(newId, 0.25);
		set_pev(newId, pev_maxspeed, 250.0);
		SendScreenFade(newId, 255, 220, 80, 65, 0.35, 0.05);
	}

	BroadcastStatePacket(true);
}

stock BroadcastStatePacket(bool:reliable)
{
	if (!IsZeusActive())
	{
		if (g_bWasActive)
		{
			g_bWasActive = false;
			g_iLastSentTagger = -1;
			SendDirectorAll("ZEUS:S:0:0:0:0:0.00:6.00:0.00:3.00:240", true);
		}
		return;
	}
	g_bWasActive = true;

	new aliveList[32];
	new aliveCount = CountAlivePlayers(aliveList, 32);
	new Float:now = get_gametime();

	new stunId = 0;
	new Float:stunLeft = 0.0;
	new Float:stunMax = GetZeusStun();
	if (g_iStunnedVictim >= 1 && g_iStunnedVictim <= 32 && is_user_alive(g_iStunnedVictim) && g_flStunEnd[g_iStunnedVictim] > now)
	{
		stunId = g_iStunnedVictim;
		stunLeft = g_flStunEnd[stunId] - now;
		stunMax = g_flStunDur[stunId];
	}
	else
	{
		g_iStunnedVictim = 0;
	}

	new Float:cdLeft = 0.0;
	new Float:cdMax = GetZeusCooldown();
	if (g_iTagger >= 1 && g_iTagger <= 32 && is_user_alive(g_iTagger) && g_flZeusReadyAt[g_iTagger] > now)
	{
		cdLeft = g_flZeusReadyAt[g_iTagger] - now;
		if (stunId == g_iTagger)
			cdMax = stunMax;
	}

	// Send tagger name packet whenever tagger changes
	if (g_iTagger != g_iLastSentTagger)
	{
		g_iLastSentTagger = g_iTagger;
		new szName[32];
		if (g_iTagger >= 1 && g_iTagger <= 32 && is_user_connected(g_iTagger))
			get_user_name(g_iTagger, szName, charsmax(szName));
		else
			szName[0] = 0;

		// Strip colons so client parser stays rock-solid
		for (new k = 0; szName[k]; k++)
			if (szName[k] == ':') szName[k] = ' ';

		new szNamePkt[64];
		formatex(szNamePkt, charsmax(szNamePkt), "ZEUS:N:%d:%s", g_iTagger, szName);
		SendDirectorAll(szNamePkt, true);
	}

	new szPkt[128];
	formatex(szPkt, charsmax(szPkt), "ZEUS:S:1:%d:%d:%d:%.2f:%.2f:%.2f:%.2f:%.0f",
		aliveCount, g_iTagger, stunId, stunLeft, stunMax, cdLeft, cdMax, GetZeusRange());
	SendDirectorAll(szPkt, reliable);
}

stock Float:DistPointToSegmentSq(const Float:p[3], const Float:a[3], const Float:b[3])
{
	new Float:ab[3], Float:ap[3];
	ab[0] = b[0] - a[0];
	ab[1] = b[1] - a[1];
	ab[2] = b[2] - a[2];
	ap[0] = p[0] - a[0];
	ap[1] = p[1] - a[1];
	ap[2] = p[2] - a[2];
	new Float:abLenSq = ab[0]*ab[0] + ab[1]*ab[1] + ab[2]*ab[2];
	if (abLenSq < 0.0001)
		return ap[0]*ap[0] + ap[1]*ap[1] + ap[2]*ap[2];
	new Float:t = (ap[0]*ab[0] + ap[1]*ab[1] + ap[2]*ab[2]) / abLenSq;
	if (t < 0.0) t = 0.0;
	if (t > 1.0) t = 1.0;
	new Float:dx = p[0] - (a[0] + ab[0] * t);
	new Float:dy = p[1] - (a[1] + ab[1] * t);
	new Float:dz = p[2] - (a[2] + ab[2] * t);
	return dx*dx + dy*dy + dz*dz;
}

stock FireZeusShot(id)
{
	new Float:now = get_gametime();
	new Float:range = GetZeusRange();
	new Float:hitRadius = GetZeusHitRadius();

	new Float:eyePos[3], Float:viewOfs[3], Float:origin[3], Float:angles[3], Float:fwd[3], Float:endMax[3];
	pev(id, pev_origin, origin);
	pev(id, pev_view_ofs, viewOfs);
	pev(id, pev_v_angle, angles);
	eyePos[0] = origin[0] + viewOfs[0];
	eyePos[1] = origin[1] + viewOfs[1];
	eyePos[2] = origin[2] + viewOfs[2];

	engfunc(EngFunc_MakeVectors, angles);
	global_get(glb_v_forward, fwd);

	endMax[0] = eyePos[0] + fwd[0] * range;
	endMax[1] = eyePos[1] + fwd[1] * range;
	endMax[2] = eyePos[2] + fwd[2] * range;

	// 1. World trace (ignores players) to establish wall occlusion distance
	new trWorld = create_tr2();
	engfunc(EngFunc_TraceLine, eyePos, endMax, IGNORE_MONSTERS, id, trWorld);
	new Float:wallEnd[3];
	get_tr2(trWorld, TR_vecEndPos, wallEnd);
	new Float:wallFrac;
	get_tr2(trWorld, TR_flFraction, wallFrac);
	free_tr2(trWorld);

	// 2. Direct player ray trace
	new trHit = create_tr2();
	engfunc(EngFunc_TraceLine, eyePos, wallEnd, DONT_IGNORE_MONSTERS, id, trHit);
	new hitId = 0;
	new directEnt = get_tr2(trHit, TR_pHit);
	new Float:endPos[3];
	get_tr2(trHit, TR_vecEndPos, endPos);
	free_tr2(trHit);

	if (directEnt >= 1 && directEnt <= 32 && directEnt != id && is_user_alive(directEnt))
	{
		hitId = directEnt;
	}
	else
	{
		// 3. Generous fast-bhop capsule check along aim ray (up to wallEnd)
		new Float:bestDistSq = 9999999.0;
		new Float:radSq = hitRadius * hitRadius;
		new maxp = get_maxplayers();
		for (new i = 1; i <= maxp; i++)
		{
			if (i == id || !is_user_alive(i))
				continue;

			new Float:tOrg[3];
			pev(i, pev_origin, tOrg);
			// Check 3 vertical sample points along victim body (knees, chest, head)
			new Float:bestBodySq = 9999999.0;
			new Float:bestPt[3];
			for (new s = 0; s < 3; s++)
			{
				new Float:pt[3];
				pt[0] = tOrg[0];
				pt[1] = tOrg[1];
				pt[2] = tOrg[2] + (s == 0 ? -12.0 : (s == 1 ? 6.0 : 22.0));
				new Float:dSq = DistPointToSegmentSq(pt, eyePos, wallEnd);
				if (dSq < bestBodySq)
				{
					bestBodySq = dSq;
					bestPt[0] = pt[0];
					bestPt[1] = pt[1];
					bestPt[2] = pt[2];
				}
			}

			if (bestBodySq <= radSq)
			{
				// Verify target is in front of shooter & not blocked by a wall
				new Float:toX = bestPt[0] - eyePos[0];
				new Float:toY = bestPt[1] - eyePos[1];
				new Float:toZ = bestPt[2] - eyePos[2];
				if (toX*fwd[0] + toY*fwd[1] + toZ*fwd[2] <= 0.0)
					continue;

				new trLos = create_tr2();
				engfunc(EngFunc_TraceLine, eyePos, bestPt, IGNORE_MONSTERS, id, trLos);
				new Float:losFrac;
				get_tr2(trLos, TR_flFraction, losFrac);
				free_tr2(trLos);
				if (losFrac < 0.96)
					continue;

				new Float:dFromEye = toX*toX + toY*toY + toZ*toZ;
				if (dFromEye < bestDistSq)
				{
					bestDistSq = dFromEye;
					hitId = i;
					endPos[0] = bestPt[0];
					endPos[1] = bestPt[1];
					endPos[2] = bestPt[2];
				}
			}
		}
	}

	// Calculate muzzle world position slightly right & forward of eyes for crisp bolt origin
	new Float:right[3], Float:up[3];
	global_get(glb_v_right, right);
	global_get(glb_v_up, up);
	new Float:muzPos[3];
	muzPos[0] = eyePos[0] + fwd[0] * 18.0 + right[0] * 6.5 - up[0] * 5.0;
	muzPos[1] = eyePos[1] + fwd[1] * 18.0 + right[1] * 6.5 - up[1] * 5.0;
	muzPos[2] = eyePos[2] + fwd[2] * 18.0 + right[2] * 6.5 - up[2] * 5.0;

	// Audio & recoil animation
	emit_sound(id, CHAN_WEAPON, SND_FIRE_PRIMARY, 0.95, ATTN_NORM, 0, random_num(96, 108));
	emit_sound(id, CHAN_ITEM, SND_FIRE_ZAP, 0.85, ATTN_NORM, 0, random_num(100, 118));
	new Float:punch[3];
	punch[0] = -3.0;
	punch[1] = random_float(-0.6, 0.6);
	punch[2] = 0.0;
	set_pev(id, pev_punchangle, punch);
	if (!is_user_bot(id))
	{
		// Trigger Glock firing viewmodel animation cleanly (seq 5 = shoot1 in v_glock18.mdl)
		set_pev(id, pev_weaponanim, 5);
		message_begin(MSG_ONE_UNRELIABLE, SVC_WEAPONANIM, _, id);
		write_byte(5);
		write_byte(pev(id, pev_body));
		message_end();
	}

	// Broadcast 3D lightning bolt packet to ALL players!
	new szBolt[128];
	formatex(szBolt, charsmax(szBolt), "ZEUS:F:%.1f:%.1f:%.1f:%.1f:%.1f:%.1f:%d",
		muzPos[0], muzPos[1], muzPos[2], endPos[0], endPos[1], endPos[2], hitId);
	SendDirectorAll(szBolt, true);

	if (hitId > 0)
	{
		emit_sound(hitId, CHAN_BODY, SND_HIT_STUN, 1.0, ATTN_NORM, 0, random_num(96, 106));
		emit_sound(hitId, CHAN_STATIC, SND_HIT_SPARK, 0.9, ATTN_NORM, 0, 100);
		AssignTagger(hitId, GetZeusStun());
	}
	else
	{
		new Float:cd = GetZeusCooldown();
		g_flZeusReadyAt[id] = now + cd;
		g_bChimePlayed[id] = false;
		SyncGlockCooldownLock(id, cd);
		BroadcastStatePacket(true);
	}
}

public OnPlayerSpawn_Post(id)
{
	if (!IsZeusActive() || !is_user_alive(id))
		return;

	g_flStunEnd[id] = 0.0;
	g_flStunDur[id] = 0.0;

	if (id == g_iTagger)
	{
		new Float:rem = g_flZeusReadyAt[id] - get_gametime();
		GiveZeusOnly(id, rem > 0.2 ? rem : 0.2);
	}
	else
	{
		GiveKnifeOnly(id);
	}

	EnsureValidTagger();
	BroadcastStatePacket(true);
}

public client_disconnected(id)
{
	g_flStunEnd[id] = 0.0;
	g_flStunDur[id] = 0.0;
	g_flZeusReadyAt[id] = 0.0;
	g_bChimePlayed[id] = true;

	if (id == g_iTagger)
	{
		g_iTagger = 0;
		g_iStunnedVictim = 0;
	}
	if (IsZeusActive())
	{
		EnsureValidTagger();
		BroadcastStatePacket(true);
	}
}

stock EnsureValidTagger()
{
	new aliveList[32];
	new aliveCount = CountAlivePlayers(aliveList, 32);
	if (aliveCount < 2)
	{
		if (g_iTagger != 0)
		{
			new oldT = g_iTagger;
			g_iTagger = 0;
			g_iStunnedVictim = 0;
			g_flStunEnd[oldT] = 0.0;
			g_flZeusReadyAt[oldT] = 0.0;
			if (is_user_alive(oldT))
				GiveKnifeOnly(oldT);
		}
		return;
	}

	if (g_iTagger >= 1 && g_iTagger <= 32 && is_user_alive(g_iTagger))
		return;

	new chosen = aliveList[random_num(0, aliveCount - 1)];
	AssignTagger(chosen, 0.0);
}

public Task_SyncState()
{
	if (!IsZeusActive())
	{
		if (g_bWasActive)
			BroadcastStatePacket(true);
		return;
	}

	EnsureValidTagger();

	new Float:now = get_gametime();
	if (g_iTagger >= 1 && g_iTagger <= 32 && is_user_alive(g_iTagger))
	{
		// Re-enforce Zeus clip & ready chime
		if (now >= g_flZeusReadyAt[g_iTagger])
		{
			if (!g_bChimePlayed[g_iTagger])
			{
				g_bChimePlayed[g_iTagger] = true;
				SyncGlockCooldownLock(g_iTagger, 0.0);
				emit_sound(g_iTagger, CHAN_ITEM, SND_READY, 0.55, ATTN_STATIC, 0, 125);
			}
		}
		// Keep Zeus in tagger's hand
		if (get_user_weapon(g_iTagger) != CSW_GLOCK18)
		{
			if (!user_has_weapon(g_iTagger, CSW_GLOCK18))
			{
				new Float:rem = g_flZeusReadyAt[g_iTagger] - now;
				GiveZeusOnly(g_iTagger, rem > 0.2 ? rem : 0.2);
			}
			else
				engclient_cmd(g_iTagger, "weapon_glock18");
		}
	}

	BroadcastStatePacket(false);
}

public Task_BotZeusAI()
{
	if (!IsZeusActive())
		return;
	new id = g_iTagger;
	if (id < 1 || id > 32 || !is_user_alive(id) || !is_user_bot(id))
		return;

	new Float:now = get_gametime();
	if (now < g_flStunEnd[id] || now < g_flZeusReadyAt[id])
		return;

	new Float:range = GetZeusRange() * 0.92;
	new Float:eye[3], Float:org[3], Float:ofs[3];
	pev(id, pev_origin, org);
	pev(id, pev_view_ofs, ofs);
	eye[0] = org[0] + ofs[0];
	eye[1] = org[1] + ofs[1];
	eye[2] = org[2] + ofs[2];

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (i == id || !is_user_alive(i))
			continue;
		new Float:tOrg[3];
		pev(i, pev_origin, tOrg);
		tOrg[2] += 8.0;
		new Float:dx = tOrg[0] - eye[0];
		new Float:dy = tOrg[1] - eye[1];
		new Float:dz = tOrg[2] - eye[2];
		if (dx*dx + dy*dy + dz*dz > range * range)
			continue;

		new tr = create_tr2();
		engfunc(EngFunc_TraceLine, eye, tOrg, IGNORE_MONSTERS, id, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		free_tr2(tr);
		if (frac < 0.96)
			continue;

		// Aim bot cleanly at victim & fire Zeus
		new Float:dir[3], Float:ang[3];
		dir[0] = dx; dir[1] = dy; dir[2] = dz;
		engfunc(EngFunc_VecToAngles, dir, ang);
		ang[0] = -ang[0];
		set_pev(id, pev_v_angle, ang);
		set_pev(id, pev_angles, ang);
		FireZeusShot(id);
		break;
	}
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
	if (!IsZeusActive())
		return HAM_IGNORED;
	// Completely immortal on bhop_winter_odyssey Zeus Tag (no fall dmg, no knife kills)
	return HAM_SUPERCEDE;
}

public OnGlockPrimaryAttack_Pre(wep)
{
	if (!IsZeusActive() || !pev_valid(wep))
		return HAM_IGNORED;

	new id = get_pdata_cbase(wep, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return HAM_SUPERCEDE;

	new Float:now = get_gametime();
	set_pdata_float(wep, m_flNextSecondaryAttack, 999.0, XO_WEAPON);

	if (id != g_iTagger || now < g_flStunEnd[id] || now < g_flZeusReadyAt[id])
	{
		new Float:rem = g_flZeusReadyAt[id] - now;
		set_pdata_float(wep, m_flNextPrimaryAttack, rem > 0.2 ? rem : 0.25, XO_WEAPON);
		return HAM_SUPERCEDE;
	}

	FireZeusShot(id);
	return HAM_SUPERCEDE;
}

public OnGlockSecondaryAttack_Pre(wep)
{
	if (!IsZeusActive())
		return HAM_IGNORED;
	return HAM_SUPERCEDE; // Block Glock burst toggle
}

public OnGlockReload_Pre(wep)
{
	if (!IsZeusActive())
		return HAM_IGNORED;
	return HAM_SUPERCEDE;
}

public OnGlockDeploy_Post(wep)
{
	if (!IsZeusActive() || !pev_valid(wep))
		return;
	new id = get_pdata_cbase(wep, m_pPlayer, XO_WEAPON);
	if (id >= 1 && id <= 32)
	{
		new Float:rem = g_flZeusReadyAt[id] - get_gametime();
		cs_set_weapon_burst(wep, 0);
		set_pdata_int(wep, m_iClip, 1, XO_WEAPON);
		set_pdata_int(wep, m_fInReload, 0, XO_WEAPON);
		set_pdata_float(wep, m_flNextPrimaryAttack, rem > 0.2 ? rem : 0.2, XO_WEAPON);
		set_pdata_float(wep, m_flNextSecondaryAttack, 999.0, XO_WEAPON);
		set_pdata_float(wep, m_flTimeWeaponIdle, rem > 0.5 ? rem + 0.5 : 0.5, XO_WEAPON);
	}
}

public Cmd_BlockDrop(id)
{
	if (IsZeusActive())
		return PLUGIN_HANDLED;
	return PLUGIN_CONTINUE;
}

public Fwd_CmdStart_Pre(id, uc_handle, seed)
{
	if (!IsZeusActive() || !is_user_alive(id))
		return FMRES_IGNORED;

	new Float:now = get_gametime();
	new buttons = get_uc(uc_handle, UC_Buttons);
	// Block reload & burst-toggle inputs cleanly so client prediction never jitters Glock hands
	if (buttons & (IN_RELOAD | IN_ATTACK2))
	{
		buttons &= ~(IN_RELOAD | IN_ATTACK2);
		set_uc(uc_handle, UC_Buttons, buttons);
	}
	// Block firing input during Zeus cooldown so client prediction doesn't twitch hands
	if (id == g_iTagger && now < g_flZeusReadyAt[id] && (buttons & IN_ATTACK))
	{
		buttons &= ~IN_ATTACK;
		set_uc(uc_handle, UC_Buttons, buttons);
	}
	if (now >= g_flStunEnd[id])
		return FMRES_IGNORED;

	set_uc(uc_handle, UC_ForwardMove, 0.0);
	set_uc(uc_handle, UC_SideMove, 0.0);
	set_uc(uc_handle, UC_UpMove, 0.0);
	buttons &= ~(IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_JUMP | IN_ATTACK | IN_ATTACK2 | IN_RELOAD);
	set_uc(uc_handle, UC_Buttons, buttons);
	return FMRES_IGNORED;
}

public Fwd_PlayerPreThink(id)
{
	if (!IsZeusActive() || !is_user_alive(id))
		return FMRES_IGNORED;

	new Float:now = get_gametime();
	if (now < g_flStunEnd[id])
	{
		set_pev(id, pev_maxspeed, 1.0);
		new Float:vel[3];
		pev(id, pev_velocity, vel);
		vel[0] = 0.0;
		vel[1] = 0.0;
		if (vel[2] > 0.0) vel[2] = 0.0;
		set_pev(id, pev_velocity, vel);

		if (now >= g_flNextCrackle[id])
		{
			g_flNextCrackle[id] = now + random_float(0.85, 1.35);
			emit_sound(id, CHAN_STATIC, g_szCrackles[random_num(0, sizeof(g_szCrackles) - 1)], 0.55, ATTN_NORM, 0, random_num(95, 118));
		}
	}
	else if (g_flStunEnd[id] > 0.0)
	{
		// Stun just finished!
		g_flStunEnd[id] = 0.0;
		g_flStunDur[id] = 0.0;
		set_pev(id, pev_maxspeed, 250.0);
		if (id == g_iTagger)
		{
			SyncGlockCooldownLock(id, 0.0);
			if (!g_bChimePlayed[id])
			{
				g_bChimePlayed[id] = true;
				emit_sound(id, CHAN_ITEM, SND_READY, 0.75, ATTN_STATIC, 0, 125);
			}
		}
	}
	return FMRES_IGNORED;
}

public Cmd_ZeusStatus(id)
{
	new aliveList[32];
	new ac = CountAlivePlayers(aliveList, 32);
	new szMsg[128];
	formatex(szMsg, charsmax(szMsg), "[ZeusTag] active=%d alive=%d tagger=%d stunned=%d range=%.0f cd=%.1f stun=%.1f",
		IsZeusActive() ? 1 : 0, ac, g_iTagger, g_iStunnedVictim, GetZeusRange(), GetZeusCooldown(), GetZeusStun());
	if (id == 0)
		server_print("%s", szMsg);
	else
		console_print(id, "%s", szMsg);
	return PLUGIN_HANDLED;
}
