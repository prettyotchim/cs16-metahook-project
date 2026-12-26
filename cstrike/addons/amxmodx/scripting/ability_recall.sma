#include <amxmodx>
#include <engine>
#include <fakemeta>
#include <fun>
#include <hamsandwich>

#define PLUGIN "Ability: Recall"
#define VERSION "1.0"
#define AUTHOR "Agent"

#define RECALL_TIME 4.0
#define SNAPSHOT_INTERVAL 0.1
#define MAX_SNAPSHOTS 40 // 4.0 / 0.1

new Float:g_vOrigin[33][MAX_SNAPSHOTS][3]
new Float:g_vAngles[33][MAX_SNAPSHOTS][3]
new g_iHealth[33][MAX_SNAPSHOTS]
new g_iArmor[33][MAX_SNAPSHOTS]
new g_iFlags[33][MAX_SNAPSHOTS]
new g_iSnapshotCount[33]
new g_iCurrentIndex[33]

new Float:g_fLastRecallTime[33]
#define COOLDOWN 15.0

new g_msgScreenFade
new g_pCvarAbilitiesEnable

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR)
    
    if (cvar_exists("amx_abilities_enable"))
        g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable")
    else
        g_pCvarAbilitiesEnable = register_cvar("amx_abilities_enable", "1")
    
    register_clcmd("ability_recall", "cmd_Recall")
    register_srvcmd("amx_reset_abilities_cd", "srvcmd_ResetCooldowns")
    set_task(SNAPSHOT_INTERVAL, "Task_SaveSnapshot", 0, "", 0, "b")
    
    RegisterHam(Ham_Spawn, "player", "fw_PlayerSpawn_Post", 1)
    register_event("DeathMsg", "Event_DeathMsg", "a")
    
    g_msgScreenFade = get_user_msgid("ScreenFade")
}

public fw_PlayerSpawn_Post(id)
{
    if (is_user_alive(id))
    {
        g_iSnapshotCount[id] = 0
        g_iCurrentIndex[id] = 0
        // reset cooldown on spawn too
        g_fLastRecallTime[id] = 0.0
    }
}

public client_disconnected(id)
{
    g_iSnapshotCount[id] = 0
    g_iCurrentIndex[id] = 0
    g_fLastRecallTime[id] = 0.0
}

public client_putinserver(id)
{
    g_iSnapshotCount[id] = 0
    g_iCurrentIndex[id] = 0
    g_fLastRecallTime[id] = 0.0
}

public Event_DeathMsg()
{
    new attacker = read_data(1)
    new victim = read_data(2)
    
    if (attacker >= 1 && attacker <= 32 && attacker != victim)
    {
        // kill resets cooldown
        g_fLastRecallTime[attacker] = 0.0
    }
    
    g_iSnapshotCount[victim] = 0
}

public Task_SaveSnapshot()
{
    for (new id = 1; id <= 32; id++)
    {
        if (!is_user_alive(id) || is_user_bot(id))
            continue;
            
        new idx = g_iCurrentIndex[id]
        pev(id, pev_origin, g_vOrigin[id][idx])
        pev(id, pev_angles, g_vAngles[id][idx])
        g_iHealth[id][idx] = get_user_health(id)
        g_iArmor[id][idx] = get_user_armor(id)
        g_iFlags[id][idx] = pev(id, pev_flags)
        
        idx = (idx + 1) % MAX_SNAPSHOTS
        g_iCurrentIndex[id] = idx
        
        if (g_iSnapshotCount[id] < MAX_SNAPSHOTS)
        {
            g_iSnapshotCount[id]++
        }
    }
}

public cmd_Recall(id)
{
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
        return PLUGIN_HANDLED

    if (!is_user_alive(id))
        return PLUGIN_HANDLED
        
    new Float:time = get_gametime()
    if (time - g_fLastRecallTime[id] < COOLDOWN)
    {
        client_print(id, print_center, "Возврат во времени перезаряжается!")
        return PLUGIN_HANDLED
    }
    
    if (g_iSnapshotCount[id] == 0)
    {
        client_print(id, print_center, "Недостаточно данных для возврата!")
        return PLUGIN_HANDLED
    }
    
    new oldest_idx
    if (g_iSnapshotCount[id] < MAX_SNAPSHOTS)
        oldest_idx = 0
    else
        oldest_idx = g_iCurrentIndex[id]
        
    new Float:vOldOrigin[3]
    vOldOrigin[0] = g_vOrigin[id][oldest_idx][0]
    vOldOrigin[1] = g_vOrigin[id][oldest_idx][1]
    vOldOrigin[2] = g_vOrigin[id][oldest_idx][2]
    
    // Фикс застревания из-за приседания
    new bool:bWasDucking = (g_iFlags[id][oldest_idx] & FL_DUCKING) ? true : false
    new bool:bIsDucking = (pev(id, pev_flags) & FL_DUCKING) ? true : false
    
    if (bWasDucking && !bIsDucking)
    {
        // Если в прошлом приседали, а сейчас стоим, нужно поднять точку спавна на 18 юнитов,
        // чтобы ноги стоячей модельки не провалились в пол
        vOldOrigin[2] += 18.0
    }
    
    // Бронебойный фикс застревания (если пол неровный или приехала платформа)
    new hull = bIsDucking ? HULL_HEAD : HULL_HUMAN
    engfunc(EngFunc_TraceHull, vOldOrigin, vOldOrigin, 0, hull, id, 0)
    if (get_tr2(0, TR_StartSolid) || get_tr2(0, TR_AllSolid))
    {
        new Float:vTest[3]
        vTest = vOldOrigin
        // Пытаемся вытолкнуть игрока наверх (до 36 юнитов высоты)
        for (new i = 1; i <= 36; i+=2)
        {
            vTest[2] = vOldOrigin[2] + float(i)
            engfunc(EngFunc_TraceHull, vTest, vTest, 0, hull, id, 0)
            if (!get_tr2(0, TR_StartSolid) && !get_tr2(0, TR_AllSolid))
            {
                vOldOrigin = vTest
                break
            }
        }
    }
    
    engfunc(EngFunc_SetOrigin, id, vOldOrigin)
    set_pev(id, pev_angles, g_vAngles[id][oldest_idx])
    set_pev(id, pev_fixangle, 1)
    
    set_user_health(id, g_iHealth[id][oldest_idx])
    set_user_armor(id, g_iArmor[id][oldest_idx])
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0})
    
    g_fLastRecallTime[id] = time
    
    // Screen Fade Effect (Blue-ish flash)
    message_begin(MSG_ONE_UNRELIABLE, g_msgScreenFade, _, id)
    write_short(1<<10) // Duration
    write_short(1<<10) // Hold time
    write_short(0x0000) // IN
    write_byte(0)   // R
    write_byte(200) // G
    write_byte(255) // B
    write_byte(120) // Alpha
    message_end()
    
    // Play sound
    client_cmd(id, "spk debris/beamstart1")
    
    client_print(id, print_center, "Вы вернулись на 4 секунды назад!")
    return PLUGIN_HANDLED
}

public srvcmd_ResetCooldowns()
{
    new target = 0
    if (read_argc() >= 2)
    {
        new arg[8]
        read_argv(1, arg, charsmax(arg))
        target = str_to_num(arg)
    }
    if (1 <= target <= 32)
    {
        g_fLastRecallTime[target] = 0.0
    }
    else
    {
        for (new i = 1; i <= 32; i++)
        {
            g_fLastRecallTime[i] = 0.0
            g_iSnapshotCount[i] = 0
            g_iCurrentIndex[i] = 0
        }
    }
    return PLUGIN_CONTINUE
}
