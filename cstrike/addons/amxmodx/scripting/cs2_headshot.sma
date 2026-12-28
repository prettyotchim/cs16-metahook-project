#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <cstrike>

#define PLUGIN  "CS2 Headshot Impact"
#define VERSION "1.0"
#define AUTHOR  "Antigravity"

// Per-victim pending headshot hit captured during Ham_TraceAttack_Post
new g_iPendAttacker[33];
new Float:g_flPendTime[33];
new Float:g_vPendPos[33][3];
new Float:g_vPendDir[33][3];
new bool:g_bPendHelmet[33];
new g_iPendWeapon[33];
new Float:g_flPendRawDmg[33];

// Pre-damage snapshot captured in Ham_TakeDamage_Pre (before armor/HP drop)
new Float:g_flPreHp[33];
new CsArmorType:g_iPreArmorType[33];
new bool:g_bHasPreSnap[33];

// Last kill headshot direction saved for Event_DeathMsg knockback boost
new Float:g_flKillDirTime[33];
new Float:g_vKillDir[33][3];
new g_iKillWeapon[33];
new g_iKillAttacker[33];
new bool:g_bKillSentHsh[33];
new Float:g_flLastSentHshTime[33];
new g_iLastSentHshAttacker[33];

// Blood decal pool (built-in GoldSrc CS 1.6 decals, zero precache slots used)
new g_iBloodDecals[6];
new g_iNumBloodDecals = 0;

// CVars
new g_pCvarEnable;
new g_pCvarMode;
new g_pCvarKnockback;
new g_pCvarKbForce;
new g_pCvarKbUp;
new g_pCvarWallDecal;
new g_pCvarSuppressValHs;

// Optional csdm_core pointers (clean CS2 mode toggles Valorant sounds + ScreenFade cleanly)
new g_pCvarCsdmHsSound;
new g_pCvarCsdmCleanKill;

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR);

    g_pCvarEnable        = register_cvar("cs2_hs_enable", "1");
    g_pCvarMode          = register_cvar("cs2_hs_mode", "0");
    g_pCvarKnockback     = register_cvar("cs2_hs_knockback", "1");
    g_pCvarKbForce       = register_cvar("cs2_hs_kb_force", "580");
    g_pCvarKbUp          = register_cvar("cs2_hs_kb_up", "235");
    g_pCvarWallDecal     = register_cvar("cs2_hs_wall_decal", "1");
    g_pCvarSuppressValHs = register_cvar("cs2_hs_suppress_val_sound", "0");

    // Client-callable control commands (no admin kick/errors for local/listen/ReHLDS hosts)
    register_concmd("cs2_hs_set_mode", "Cmd_SetMode");
    register_concmd("cs2_hs_set_kb", "Cmd_SetKb");
    register_concmd("cs2_hs_set_decal", "Cmd_SetDecal");
    register_concmd("cs2_hs_set_val_snd", "Cmd_SetValSound");

    RegisterHam(Ham_TraceAttack, "player", "OnPlayerTraceAttack_Post", 1);
    RegisterHam(Ham_TakeDamage,  "player", "OnPlayerTakeDamage_Pre",   0);
    RegisterHam(Ham_TakeDamage,  "player", "OnPlayerTakeDamage_Post",  1);
    RegisterHam(Ham_Killed,      "player", "OnPlayerKilled_Post",      1);
    register_event("DeathMsg",   "Event_DeathMsg", "a");

    CacheBloodDecals();
}

public plugin_cfg()
{
    g_pCvarCsdmHsSound = get_cvar_pointer("csdm_hs_sound");
    g_pCvarCsdmCleanKill = get_cvar_pointer("csdm_cs2_clean_kill");
    if (get_pcvar_num(g_pCvarSuppressValHs) && g_pCvarCsdmHsSound)
    {
        set_pcvar_num(g_pCvarCsdmHsSound, 0);
    }
    if (g_pCvarCsdmCleanKill)
    {
        set_pcvar_num(g_pCvarCsdmCleanKill, get_pcvar_num(g_pCvarMode) ? 1 : 0);
    }
}

public client_disconnected(id)
{
    g_iPendAttacker[id] = 0;
    g_flPendTime[id] = 0.0;
    g_bHasPreSnap[id] = false;
    g_flKillDirTime[id] = 0.0;
    g_bKillSentHsh[id] = false;
    g_flLastSentHshTime[id] = 0.0;
    g_iLastSentHshAttacker[id] = 0;
}

stock CacheBloodDecals()
{
    static const szNames[][] = {
        "{blood1", "{blood2", "{blood3", "{blood4", "{blood5", "{blood6"
    };
    g_iNumBloodDecals = 0;
    for (new i = 0; i < sizeof(szNames); i++)
    {
        new idx = engfunc(EngFunc_DecalIndex, szNames[i]);
        if (idx > 0)
        {
            g_iBloodDecals[g_iNumBloodDecals++] = idx;
        }
    }
}

public Cmd_SetMode(id)
{
    if (read_argc() < 2)
        return PLUGIN_HANDLED;

    new szArg[8];
    read_argv(1, szArg, charsmax(szArg));
    new mode = clamp(str_to_num(szArg), 0, 1);
    set_pcvar_num(g_pCvarMode, mode);

    if (!g_pCvarCsdmCleanKill)
        g_pCvarCsdmCleanKill = get_cvar_pointer("csdm_cs2_clean_kill");
    if (g_pCvarCsdmCleanKill)
        set_pcvar_num(g_pCvarCsdmCleanKill, mode ? 1 : 0);

    return PLUGIN_HANDLED;
}

public Cmd_SetKb(id)
{
    if (read_argc() < 2)
        return PLUGIN_HANDLED;

    new szArg[16];
    read_argv(1, szArg, charsmax(szArg));
    new Float:val = floatclamp(str_to_float(szArg), 0.0, 1200.0);
    if (val <= 1.0)
    {
        set_pcvar_num(g_pCvarKnockback, 0);
    }
    else
    {
        set_pcvar_num(g_pCvarKnockback, 1);
        set_pcvar_float(g_pCvarKbForce, val);
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetDecal(id)
{
    if (read_argc() < 2)
        return PLUGIN_HANDLED;

    new szArg[8];
    read_argv(1, szArg, charsmax(szArg));
    set_pcvar_num(g_pCvarWallDecal, clamp(str_to_num(szArg), 0, 1));
    return PLUGIN_HANDLED;
}

public Cmd_SetValSound(id)
{
    if (read_argc() < 2)
        return PLUGIN_HANDLED;

    new szArg[8];
    read_argv(1, szArg, charsmax(szArg));
    new on = clamp(str_to_num(szArg), 0, 1);
    if (!g_pCvarCsdmHsSound)
        g_pCvarCsdmHsSound = get_cvar_pointer("csdm_hs_sound");
    if (g_pCvarCsdmHsSound)
        set_pcvar_num(g_pCvarCsdmHsSound, on);
    set_pcvar_num(g_pCvarSuppressValHs, on ? 0 : 1);
    return PLUGIN_HANDLED;
}

stock Float:GetWeaponKbMultiplier(wpn)
{
    switch (wpn)
    {
        case CSW_AWP:    return 1.55;
        case CSW_M3:     return 1.50;
        case CSW_XM1014: return 1.40;
        case CSW_SCOUT:  return 1.35;
        case CSW_DEAGLE: return 1.30;
        case CSW_AK47, CSW_SG552, CSW_G3SG1, CSW_SG550: return 1.15;
        case CSW_M4A1, CSW_AUG, CSW_FAMAS, CSW_GALIL, CSW_M249: return 1.05;
        case CSW_USP, CSW_GLOCK18, CSW_P228, CSW_FIVESEVEN, CSW_ELITE: return 0.92;
        case CSW_MP5NAVY, CSW_P90, CSW_MAC10, CSW_TMP, CSW_UMP45: return 0.88;
    }
    return 1.0;
}

stock SendHeadshotPacket(attacker, victim, bool:isKill, bool:hasHelmet, dmg, wpn, const Float:vPos[3], const Float:vDir[3])
{
    if (attacker < 1 || attacker > 32 || !is_user_connected(attacker) || is_user_bot(attacker))
        return;

    new szPacket[112];
    formatex(szPacket, charsmax(szPacket),
        "HSH:%d:%d:%d:%d:%d:%.1f:%.1f:%.1f:%.3f:%.3f:%.3f",
        victim,
        isKill ? 1 : 0,
        hasHelmet ? 1 : 0,
        dmg,
        wpn,
        vPos[0], vPos[1], vPos[2],
        vDir[0], vDir[1], vDir[2]);

    message_begin(MSG_ONE_UNRELIABLE, 51, _, attacker); // SVC_DIRECTOR = 51
    write_byte(strlen(szPacket) + 31);
    write_byte(6);        // DRC_CMD_MESSAGE
    write_byte(0);        // effect
    write_long(0);        // color
    write_long(_:-2.0);   // off-screen x
    write_long(_:-2.0);   // off-screen y
    write_long(_:0.0);
    write_long(_:0.0);
    write_long(_:0.0);
    write_long(_:0.0);
    write_string(szPacket);
    message_end();

    g_flLastSentHshTime[victim] = get_gametime();
    g_iLastSentHshAttacker[victim] = attacker;
}

stock SpawnWallExitBloodDecal(victim, const Float:vHitPos[3], const Float:vDir[3], bool:isKill)
{
    if (!get_pcvar_num(g_pCvarWallDecal) || g_iNumBloodDecals <= 0)
        return;

    new Float:vEnd[3];
    new Float:maxDist = isKill ? 185.0 : 120.0;
    vEnd[0] = vHitPos[0] + vDir[0] * maxDist;
    vEnd[1] = vHitPos[1] + vDir[1] * maxDist;
    vEnd[2] = vHitPos[2] + vDir[2] * maxDist - 8.0;

    new tr = create_tr2();
    engfunc(EngFunc_TraceLine, vHitPos, vEnd, IGNORE_MONSTERS, victim, tr);

    new Float:flFrac;
    get_tr2(tr, TR_flFraction, flFrac);
    if (flFrac < 1.0 && get_tr2(tr, TR_pHit) == 0)
    {
        new Float:vWallPos[3];
        get_tr2(tr, TR_vecEndPos, vWallPos);

        new decalIdx = g_iBloodDecals[random_num(0, g_iNumBloodDecals - 1)];
        message_begin_f(MSG_PVS, SVC_TEMPENTITY, vWallPos);
        if (decalIdx > 255)
        {
            write_byte(TE_WORLDDECALHIGH);
            engfunc(EngFunc_WriteCoord, vWallPos[0]);
            engfunc(EngFunc_WriteCoord, vWallPos[1]);
            engfunc(EngFunc_WriteCoord, vWallPos[2]);
            write_byte(decalIdx - 256);
        }
        else
        {
            write_byte(TE_WORLDDECAL);
            engfunc(EngFunc_WriteCoord, vWallPos[0]);
            engfunc(EngFunc_WriteCoord, vWallPos[1]);
            engfunc(EngFunc_WriteCoord, vWallPos[2]);
            write_byte(decalIdx);
        }
        message_end();
    }
    free_tr2(tr);
}

stock ApplyHeadshotKnockback(victim, attacker, const Float:vDir[3], wpn)
{
    new mode = get_pcvar_num(g_pCvarMode);
    if (mode == 0 && !get_pcvar_num(g_pCvarKnockback))
        return;
    if (victim < 1 || victim > 32 || !is_user_connected(victim))
        return;

    new Float:dx = vDir[0];
    new Float:dy = vDir[1];
    new Float:len = floatsqroot(dx * dx + dy * dy);
    if (len < 0.001 && attacker >= 1 && attacker <= 32 && is_user_connected(attacker))
    {
        new Float:vAtt[3], Float:vVic[3];
        pev(attacker, pev_origin, vAtt);
        pev(victim, pev_origin, vVic);
        dx = vVic[0] - vAtt[0];
        dy = vVic[1] - vAtt[1];
        len = floatsqroot(dx * dx + dy * dy);
    }
    if (len < 0.001)
        return;

    dx /= len;
    dy /= len;

    // Mode 1 (CS2 Authentic): suppress arcade upward launch from PushCorpse / legacy mode;
    // keep only a grounded, restrained impulse scaled by phys_headshotscale (1.3).
    if (mode == 1)
    {
        new Float:cs2Force = 120.0 * 1.3 * GetWeaponKbMultiplier(wpn);
        new Float:vVel2[3];
        vVel2[0] = dx * cs2Force;
        vVel2[1] = dy * cs2Force;
        vVel2[2] = 0.0;
        set_pev(victim, pev_velocity, vVel2);
        return;
    }

    new Float:baseForce = get_pcvar_float(g_pCvarKbForce);
    if (baseForce <= 0.0) baseForce = 580.0;
    new Float:force = baseForce * GetWeaponKbMultiplier(wpn);

    new Float:upVel = get_pcvar_float(g_pCvarKbUp);
    if (upVel < 0.0) upVel = 235.0;
    // Slight weapon-scaled upward lift so heavy shots launch more dramatically
    upVel *= floatclamp(GetWeaponKbMultiplier(wpn) * 0.90, 0.85, 1.35);

    new Float:vVel[3];
    vVel[0] = dx * force;
    vVel[1] = dy * force;
    vVel[2] = upVel;

    // Slight lift off ground + clear FL_ONGROUND so GoldSrc doesn't swallow the impulse in ground friction
    new flags = pev(victim, pev_flags);
    if (flags & FL_ONGROUND)
    {
        new Float:vOrg[3];
        pev(victim, pev_origin, vOrg);
        vOrg[2] += 2.0;
        engfunc(EngFunc_SetOrigin, victim, vOrg);
        set_pev(victim, pev_flags, flags & ~FL_ONGROUND);
    }
    set_pev(victim, pev_movetype, MOVETYPE_TOSS);
    set_pev(victim, pev_velocity, vVel);
}

public OnPlayerTraceAttack_Post(victim, attacker, Float:damage, Float:direction[3], tr, damagebits)
{
    if (!get_pcvar_num(g_pCvarEnable))
        return HAM_IGNORED;
    if (victim < 1 || victim > 32 || attacker < 1 || attacker > 32 || victim == attacker)
        return HAM_IGNORED;
    if (!is_user_connected(victim) || !is_user_alive(victim))
        return HAM_IGNORED;
    if (!is_user_connected(attacker))
        return HAM_IGNORED;

    new hitgroup = get_tr2(tr, TR_iHitgroup);
    if (hitgroup != HIT_HEAD)
        return HAM_IGNORED;

    // Snapshot armor helmet BEFORE TakeDamage reduces armor
    new CsArmorType:armorType = CS_ARMOR_NONE;
    new armor = cs_get_user_armor(victim, armorType);
    new bool:hasHelmet = (armor > 0 && armorType == CS_ARMOR_VESTHELM);

    new Float:vHitPos[3];
    get_tr2(tr, TR_vecEndPos, vHitPos);

    // Normalize bullet direction defensively
    new Float:vNormDir[3];
    vNormDir[0] = direction[0];
    vNormDir[1] = direction[1];
    vNormDir[2] = direction[2];
    new Float:dlen = floatsqroot(vNormDir[0] * vNormDir[0] + vNormDir[1] * vNormDir[1] + vNormDir[2] * vNormDir[2]);
    if (dlen > 0.001)
    {
        vNormDir[0] /= dlen;
        vNormDir[1] /= dlen;
        vNormDir[2] /= dlen;
    }

    g_iPendAttacker[victim] = attacker;
    g_flPendTime[victim] = get_gametime();
    g_vPendPos[victim][0] = vHitPos[0];
    g_vPendPos[victim][1] = vHitPos[1];
    g_vPendPos[victim][2] = vHitPos[2];
    g_vPendDir[victim][0] = vNormDir[0];
    g_vPendDir[victim][1] = vNormDir[1];
    g_vPendDir[victim][2] = vNormDir[2];
    g_bPendHelmet[victim] = hasHelmet;
    g_iPendWeapon[victim] = is_user_alive(attacker) ? get_user_weapon(attacker) : 0;
    g_flPendRawDmg[victim] = damage;

    return HAM_IGNORED;
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
    if (victim < 1 || victim > 32)
        return HAM_IGNORED;

    if (is_user_alive(victim))
    {
        pev(victim, pev_health, g_flPreHp[victim]);
        new CsArmorType:at = CS_ARMOR_NONE;
        new ar = cs_get_user_armor(victim, at);
        g_iPreArmorType[victim] = (ar > 0) ? at : CS_ARMOR_NONE;
        g_bHasPreSnap[victim] = true;
    }
    else
    {
        g_bHasPreSnap[victim] = false;
    }
    return HAM_IGNORED;
}

public OnPlayerTakeDamage_Post(victim, inflictor, attacker, Float:damage, damagebits)
{
    if (!get_pcvar_num(g_pCvarEnable))
        return HAM_IGNORED;
    if (victim < 1 || victim > 32 || !g_bHasPreSnap[victim])
        return HAM_IGNORED;

    new Float:now = get_gametime();
    g_bHasPreSnap[victim] = false;

    if (g_iPendAttacker[victim] != attacker || (now - g_flPendTime[victim]) > 0.01)
        return HAM_IGNORED;

    new Float:postHp = 0.0;
    pev(victim, pev_health, postHp);
    new iDmg = floatround(g_flPreHp[victim] - postHp);
    if (iDmg <= 0 && postHp > 0.0)
    {
        // Protected / friendly fire blocked / zero actual damage
        g_iPendAttacker[victim] = 0;
        return HAM_IGNORED;
    }
    if (iDmg <= 0)
        iDmg = max(1, floatround(g_flPreHp[victim]));

    new bool:isKill = (postHp <= 0.0 || !is_user_alive(victim));
    new bool:hasHelmet = g_bPendHelmet[victim] || (g_iPreArmorType[victim] == CS_ARMOR_VESTHELM);
    new wpn = g_iPendWeapon[victim];

    // Save kill info for knockback & DeathMsg guard
    if (isKill)
    {
        g_flKillDirTime[victim] = now;
        g_vKillDir[victim][0] = g_vPendDir[victim][0];
        g_vKillDir[victim][1] = g_vPendDir[victim][1];
        g_vKillDir[victim][2] = g_vPendDir[victim][2];
        g_iKillWeapon[victim] = wpn;
        g_iKillAttacker[victim] = attacker;
        g_bKillSentHsh[victim] = true;
    }

    SendHeadshotPacket(attacker, victim, isKill, hasHelmet, iDmg, wpn, g_vPendPos[victim], g_vPendDir[victim]);
    SpawnWallExitBloodDecal(victim, g_vPendPos[victim], g_vPendDir[victim], isKill);

    g_iPendAttacker[victim] = 0;
    return HAM_IGNORED;
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
    if (!get_pcvar_num(g_pCvarEnable))
        return HAM_IGNORED;
    if (victim < 1 || victim > 32)
        return HAM_IGNORED;

    new Float:now = get_gametime();
    if ((now - g_flKillDirTime[victim]) <= 0.05)
    {
        ApplyHeadshotKnockback(victim, g_iKillAttacker[victim], g_vKillDir[victim], g_iKillWeapon[victim]);
    }
    return HAM_IGNORED;
}

public Event_DeathMsg()
{
    if (!get_pcvar_num(g_pCvarEnable))
        return;

    new killer = read_data(1);
    new victim = read_data(2);
    new headshot = read_data(3);

    if (!headshot || victim < 1 || victim > 32)
        return;

    new Float:now = get_gametime();

    // Re-apply CS2 headshot knockback after csdm_core PushCorpse so bodies launch cleanly along bullet vector
    if ((now - g_flKillDirTime[victim]) <= 0.08)
    {
        ApplyHeadshotKnockback(victim, killer, g_vKillDir[victim], g_iKillWeapon[victim]);
    }
    else if (killer >= 1 && killer <= 32 && killer != victim && is_user_connected(killer))
    {
        new Float:vZero[3] = { 0.0, 0.0, 0.0 };
        new wpn = is_user_alive(killer) ? get_user_weapon(killer) : 0;
        ApplyHeadshotKnockback(victim, killer, vZero, wpn);
    }

    // Fallback HSH send if Ham_TakeDamage_Post didn't emit one for this lethal headshot
    if (killer >= 1 && killer <= 32 && killer != victim && !is_user_bot(killer))
    {
        if (g_iLastSentHshAttacker[victim] != killer || (now - g_flLastSentHshTime[victim]) > 0.10)
        {
            new Float:vOrg[3], Float:vDir[3] = { 0.0, 0.0, 0.0 };
            pev(victim, pev_origin, vOrg);
            new flags = pev(victim, pev_flags);
            vOrg[2] += (flags & FL_DUCKING) ? 14.0 : 22.0;

            new Float:vAtt[3];
            if (is_user_connected(killer))
            {
                pev(killer, pev_origin, vAtt);
                vDir[0] = vOrg[0] - vAtt[0];
                vDir[1] = vOrg[1] - vAtt[1];
                vDir[2] = vOrg[2] - (vAtt[2] + 18.0);
                new Float:dlen = floatsqroot(vDir[0]*vDir[0] + vDir[1]*vDir[1] + vDir[2]*vDir[2]);
                if (dlen > 0.001) { vDir[0]/=dlen; vDir[1]/=dlen; vDir[2]/=dlen; }
            }
            new CsArmorType:at = CS_ARMOR_NONE;
            new ar = cs_get_user_armor(victim, at);
            new bool:hasHelm = (ar > 0 && at == CS_ARMOR_VESTHELM) || (g_iPreArmorType[victim] == CS_ARMOR_VESTHELM);
            SendHeadshotPacket(killer, victim, true, hasHelm, 100, is_user_alive(killer) ? get_user_weapon(killer) : 0, vOrg, vDir);
        }
    }
    g_bKillSentHsh[victim] = false;
}
