#include <amxmodx>
#include <engine>
#include <fakemeta>
#include <cstrike>
#include <xs>

#define PLUGIN "Ability: Backstab Teleport"
#define VERSION "1.0"
#define AUTHOR "Agent"

#define COOLDOWN 5.0
new Float:g_fLastTeleport[33]
new Float:g_fSlowEndTime[33]
new g_pCvarAbilitiesEnable

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR)
    if (cvar_exists("amx_abilities_enable"))
        g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable")
    else
        g_pCvarAbilitiesEnable = register_cvar("amx_abilities_enable", "1")
    register_clcmd("ability_teleport", "cmd_Teleport")
    register_srvcmd("amx_reset_abilities_cd", "srvcmd_ResetCooldowns")
    register_event("DeathMsg", "Event_DeathMsg", "a")
    register_forward(FM_PlayerPreThink, "fw_PlayerPreThink")
}

public client_putinserver(id)
{
    g_fLastTeleport[id] = 0.0
    g_fSlowEndTime[id] = 0.0
}

public client_disconnected(id)
{
    g_fLastTeleport[id] = 0.0
    g_fSlowEndTime[id] = 0.0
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
        g_fLastTeleport[target] = 0.0
        g_fSlowEndTime[target] = 0.0
    }
    else
    {
        for (new i = 1; i <= 32; i++)
        {
            g_fLastTeleport[i] = 0.0
            g_fSlowEndTime[i] = 0.0
        }
    }
    return PLUGIN_CONTINUE
}

public Event_DeathMsg()
{
    new attacker = read_data(1)
    new victim = read_data(2)
    
    // Сброс кулдауна при убийстве
    if (attacker >= 1 && attacker <= 32 && attacker != victim)
    {
        g_fLastTeleport[attacker] = 0.0
    }
}

public cmd_Teleport(id)
{
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
        return PLUGIN_HANDLED

    if (!is_user_alive(id))
        return PLUGIN_HANDLED
        
    new Float:time = get_gametime()
    if (time - g_fLastTeleport[id] < COOLDOWN)
    {
        client_print(id, print_center, "Телепорт перезаряжается!")
        return PLUGIN_HANDLED
    }
    
    // 1. Ищем цель (ближайшую к прицелу)
    new target = 0
    new Float:best_dot = 0.85 // Угол захвата цели (чем меньше число, тем шире угол, 0.85 = примерно 30 градусов)
    
    new Float:vOrigin[3], Float:vAngles[3], Float:vForward[3]
    pev(id, pev_origin, vOrigin)
    pev(id, pev_v_angle, vAngles)
    engfunc(EngFunc_MakeVectors, vAngles)
    global_get(glb_v_forward, vForward)
    
    for (new i = 1; i <= 32; i++)
    {
        if (!is_user_alive(i) || i == id) continue

        
        new Float:vTargetOrigin[3]
        pev(i, pev_origin, vTargetOrigin)
        
        // Пропускаем слишком далекие цели (опционально, 2000 юнитов это почти вся карта)
        if (get_distance_f(vOrigin, vTargetOrigin) > 2000.0) continue
        
        new Float:vDir[3]
        xs_vec_sub(vTargetOrigin, vOrigin, vDir)
        xs_vec_normalize(vDir, vDir)
        
        new Float:dot = xs_vec_dot(vForward, vDir)
        if (dot > best_dot)
        {
            // Проверка на стены (Line of Sight)
            new Float:vEye[3]
            pev(id, pev_view_ofs, vEye)
            xs_vec_add(vOrigin, vEye, vEye)
            
            engfunc(EngFunc_TraceLine, vEye, vTargetOrigin, IGNORE_MONSTERS, id, 0)
            
            new Float:fraction
            get_tr2(0, TR_flFraction, fraction)
            
            if (fraction == 1.0) // Если луч не врезался в стену
            {
                best_dot = dot
                target = i
            }
        }
    }
    
    if (!target)
    {
        client_print(id, print_center, "Нет врага в прицеле!")
        return PLUGIN_HANDLED
    }
    
    // 2. Ищем свободное место вокруг врага
    new Float:vTargetOrigin[3], Float:vTargetAngles[3]
    pev(target, pev_origin, vTargetOrigin)
    pev(target, pev_angles, vTargetAngles)
    
    // Нам нужен только поворот по горизонтали (yaw)
    vTargetAngles[0] = 0.0 
    
    new Float:vTgtForward[3], Float:vTgtRight[3]
    engfunc(EngFunc_MakeVectors, vTargetAngles)
    global_get(glb_v_forward, vTgtForward)
    global_get(glb_v_right, vTgtRight)
    
    // Точки для проверки (множитель вперед, множитель вправо)
    new Float:spots[5][2] = {
        {-65.0, 0.0},     // Ровно за спиной
        {-45.0, -55.0},   // За спиной слева
        {-45.0, 55.0},    // За спиной справа
        {0.0, -65.0},     // Слева сбоку
        {0.0, 65.0}       // Справа сбоку
    }
    
    new Float:vBestSpot[3]
    new bool:bFound = false
    new flags = pev(target, pev_flags)
    
    for (new s = 0; s < 5; s++)
    {
        new Float:vTest[3]
        vTest[0] = vTargetOrigin[0] + vTgtForward[0] * spots[s][0] + vTgtRight[0] * spots[s][1]
        vTest[1] = vTargetOrigin[1] + vTgtForward[1] * spots[s][0] + vTgtRight[1] * spots[s][1]
        vTest[2] = vTargetOrigin[2]
        
        // Если враг сидит, его origin ниже. Поднимаем точку проверки, чтобы не врезаться в пол
        if (flags & FL_DUCKING)
            vTest[2] += 18.0
            
        // Проверка: не застрянем ли мы в этой точке?
        engfunc(EngFunc_TraceHull, vTest, vTest, 0, HULL_HUMAN, id, 0)
        
        if (!get_tr2(0, TR_StartSolid) && !get_tr2(0, TR_AllSolid))
        {
            vBestSpot = vTest
            bFound = true
            break // Нашли свободное место!
        }
    }
    
    if (!bFound)
    {
        client_print(id, print_center, "Нет места для телепортации!")
        return PLUGIN_HANDLED
    }
    
    // 3. Телепортируем
    engfunc(EngFunc_SetOrigin, id, vBestSpot)
    
    // 4. Поворачиваем камеру на врага
    new Float:vLookDir[3], Float:vNewAngles[3]
    xs_vec_sub(vTargetOrigin, vBestSpot, vLookDir)
    engfunc(EngFunc_VecToAngles, vLookDir, vNewAngles)
    vNewAngles[0] = 0.0 // Держим камеру ровно по горизонту
    
    set_pev(id, pev_angles, vNewAngles)
    set_pev(id, pev_fixangle, 1) // Заставляем движок обновить углы
    
    // Обнуляем скорость, чтобы не улететь по инерции
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0})
    
    // Визуальный эффект портала
    engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vBestSpot, 0)
    write_byte(TE_TELEPORT)
    engfunc(EngFunc_WriteCoord, vBestSpot[0])
    engfunc(EngFunc_WriteCoord, vBestSpot[1])
    engfunc(EngFunc_WriteCoord, vBestSpot[2])
    message_end()
    
    // Замедляем цель на 1.5 секунды
    g_fSlowEndTime[target] = time + 1.5
    
    // Берем в руки нож и сбрасываем задержку перед ударом
    engclient_cmd(id, "weapon_knife")
    set_pdata_float(id, 83, 0.0, 5) // m_flNextAttack
    new activeItem = get_pdata_int(id, 373, 5) // m_pActiveItem
    if (pev_valid(activeItem))
    {
        set_pdata_float(activeItem, 46, 0.0, 4) // m_flNextPrimaryAttack
        set_pdata_float(activeItem, 47, 0.0, 4) // m_flNextSecondaryAttack
        set_pdata_float(activeItem, 48, 0.0, 4) // m_flTimeWeaponIdle
    }
    
    g_fLastTeleport[id] = time
    
    return PLUGIN_HANDLED
}

public fw_PlayerPreThink(id)
{
    if (!is_user_alive(id))
        return FMRES_IGNORED
        
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
    {
        g_fSlowEndTime[id] = 0.0
        return FMRES_IGNORED
    }
        
    if (g_fSlowEndTime[id] > get_gametime())
    {
        new Float:curMaxSpeed
        pev(id, pev_maxspeed, curMaxSpeed)
        if (floatabs(curMaxSpeed - 150.0) > 0.1)
        {
            engfunc(EngFunc_SetClientMaxspeed, id, 150.0) // 150 - ощутимое замедление (базовая 250)
            set_pev(id, pev_maxspeed, 150.0)
        }
    }
    
    return FMRES_IGNORED
}
