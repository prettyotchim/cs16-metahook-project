#include <amxmodx>
#include <engine>
#include <fakemeta>
#include <hamsandwich>

#define PLUGIN "Ability: Push"
#define VERSION "1.0"
#define AUTHOR "Agent"

#define PUSH_FORCE 850.0    // Сила толчка (скорость) - немного уменьшена
#define HORIZONTAL_MULT 0.35 // Множитель горизонтальной скорости (0.35 = 35% от изначальной)
#define FALL_SPEED -75.0    // Скорость медленного падения
#define COOLDOWN 3.0        // Перезарядка способности в секундах

#define WALL_COOLDOWN 8.0   // Перезарядка стены
#define WALL_DURATION 4.0   // Время жизни стены
new const INVISIBLE_MODEL[] = "sprites/laserbeam.spr" // Используем спрайт, чтобы хитбокс блокировал пули
new const BEAM_SPRITE[] = "sprites/laserbeam.spr" // Спрайт для рисования прямоугольника

new bool:g_bIsUsingAbility[33]
new bool:g_bNoFallDamage[33]
new Float:g_fLastPushTime[33]
new Float:g_fLastWallTime[33]
new g_iSavedFlags[33]
new Float:g_vSavedVelocity[33][3]
new g_iBeamSprite
new g_pCvarAbilitiesEnable

new const WEAPONS[][] = {
    "weapon_p228", "weapon_scout", "weapon_hegrenade", "weapon_xm1014", "weapon_c4", 
    "weapon_mac10", "weapon_aug", "weapon_smokegrenade", "weapon_elite", "weapon_fiveseven", 
    "weapon_ump45", "weapon_sg550", "weapon_galil", "weapon_famas", "weapon_usp", 
    "weapon_glock18", "weapon_awp", "weapon_mp5navy", "weapon_m249", "weapon_m3", 
    "weapon_m4a1", "weapon_tmp", "weapon_g3sg1", "weapon_flashbang", "weapon_deagle", 
    "weapon_sg552", "weapon_ak47", "weapon_knife", "weapon_p90"
}

public plugin_precache()
{
    precache_model(INVISIBLE_MODEL)
    g_iBeamSprite = precache_model(BEAM_SPRITE)
}

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR)
    
    if (cvar_exists("amx_abilities_enable"))
        g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable")
    else
        g_pCvarAbilitiesEnable = register_cvar("amx_abilities_enable", "1")
    
    register_clcmd("ability_push", "cmd_Push")
    register_clcmd("ability_wall", "cmd_Wall")
    register_srvcmd("amx_reset_abilities_cd", "srvcmd_ResetCooldowns")
    register_think("ability_wall_ent", "fw_WallThink")
    
    register_event("DeathMsg", "Event_DeathMsg", "a")
    
    register_forward(FM_TraceLine, "fw_TraceLine_Post", 1)
    register_forward(FM_PlayerPreThink, "fw_PlayerPreThink")
    register_forward(FM_UpdateClientData, "fw_UpdateClientData_Post", 1)
    
    RegisterHam(Ham_TakeDamage, "player", "fw_TakeDamage")
    
    // Регистрируем хуки стрельбы для точности
    for (new i = 0; i < sizeof WEAPONS; i++)
    {
        RegisterHam(Ham_Weapon_PrimaryAttack, WEAPONS[i], "fw_PrimaryAttack_Pre", 0)
        RegisterHam(Ham_Weapon_PrimaryAttack, WEAPONS[i], "fw_PrimaryAttack_Post", 1)
    }
}

public cmd_Push(id)
{
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
    {
        g_bIsUsingAbility[id] = false
        g_bNoFallDamage[id] = false
        return PLUGIN_HANDLED
    }

    if (!is_user_alive(id))
        return PLUGIN_HANDLED
        
    if (g_bIsUsingAbility[id])
    {
        // Отменяем парение при повторном нажатии
        g_bIsUsingAbility[id] = false
        return PLUGIN_HANDLED
    }
        
    new Float:time = get_gametime()
    if (time - g_fLastPushTime[id] < COOLDOWN) 
    {
        client_print(id, print_center, "Способность перезаряжается!")
        return PLUGIN_HANDLED
    }
    
    g_fLastPushTime[id] = time
    g_bIsUsingAbility[id] = true
    g_bNoFallDamage[id] = true
    
    // Получаем вектор направления взгляда
    new Float:vel[3]
    velocity_by_aim(id, floatround(PUSH_FORCE), vel)
    
    // Отталкиваемся в противоположную сторону, сильно урезая горизонтальную часть
    vel[0] = -vel[0] * HORIZONTAL_MULT
    vel[1] = -vel[1] * HORIZONTAL_MULT
    vel[2] = -vel[2]
    
    set_pev(id, pev_velocity, vel)
    
    // Снимаем флаг нахождения на земле, чтобы игрок сразу взлетел
    new flags = pev(id, pev_flags)
    if (flags & FL_ONGROUND)
    {
        set_pev(id, pev_flags, flags & ~FL_ONGROUND)
    }
    
    return PLUGIN_HANDLED
}

public cmd_Wall(id)
{
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
        return PLUGIN_HANDLED

    if (!is_user_alive(id))
        return PLUGIN_HANDLED
        
    new Float:time = get_gametime()
    if (time - g_fLastWallTime[id] < WALL_COOLDOWN) 
    {
        client_print(id, print_center, "Стена перезаряжается!")
        return PLUGIN_HANDLED
    }
    
    g_fLastWallTime[id] = time
    
    new Float:vOrigin[3], Float:vAngles[3], Float:vForward[3], Float:vRight[3]
    pev(id, pev_origin, vOrigin)
    pev(id, pev_angles, vAngles)
    
    // Выравниваем углы, чтобы стена стояла ровно
    vAngles[0] = 0.0
    
    engfunc(EngFunc_MakeVectors, vAngles)
    global_get(glb_v_forward, vForward)
    global_get(glb_v_right, vRight)
    
    // Ищем точку в 100 юнитах перед игроком
    new Float:vTraceEnd[3], Float:vHit[3]
    vTraceEnd[0] = vOrigin[0] + vForward[0] * 100.0
    vTraceEnd[1] = vOrigin[1] + vForward[1] * 100.0
    vTraceEnd[2] = vOrigin[2]
    
    engfunc(EngFunc_TraceLine, vOrigin, vTraceEnd, IGNORE_MONSTERS, id, 0)
    get_tr2(0, TR_vecEndPos, vHit)
    
    // Чуть отодвинем назад, если уперлись в стену карты
    vHit[0] -= vForward[0] * 10.0
    vHit[1] -= vForward[1] * 10.0
    
    // Создаем 3 тонких невидимых блока для физики (сужаем стену в 1.5 раза)
    for (new i = -1; i <= 1; i++)
    {
        new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"))
        if (!ent) continue
        
        set_pev(ent, pev_classname, "ability_wall_ent")
        engfunc(EngFunc_SetModel, ent, INVISIBLE_MODEL)
        
        // Физический размер блока 32x32 (тонкая стена) и высота 96
        engfunc(EngFunc_SetSize, ent, Float:{-16.0, -16.0, -48.0}, Float:{16.0, 16.0, 48.0})
        set_pev(ent, pev_solid, SOLID_BBOX)
        
        // Делаем блоки непростреливаемыми
        set_pev(ent, pev_takedamage, DAMAGE_YES)
        set_pev(ent, pev_health, 99999.0)
        
        // Запоминаем создателя в pev_owner, чтобы движок полностью игнорировал 
        // стену для создателя (пули наносят 100% урона, и он может сквозь нее ходить)
        set_pev(ent, pev_owner, id)
        
        // Смещаем блоки вправо/влево
        new Float:vPos[3]
        vPos[0] = vHit[0] + vRight[0] * (32.0 * i)
        vPos[1] = vHit[1] + vRight[1] * (32.0 * i)
        vPos[2] = vOrigin[2] // Высота модельки игрока
        engfunc(EngFunc_SetOrigin, ent, vPos)
        
        // Делаем физический блок полностью невидимым
        set_pev(ent, pev_rendermode, kRenderTransTexture)
        set_pev(ent, pev_renderamt, 0.0)
        
        // Удалить через 4 секунды
        set_pev(ent, pev_nextthink, time + WALL_DURATION)
    }
    
    // Теперь рисуем визуальную стену (тонкий сплошной прямоугольник из лучей)
    new Float:vStart[3], Float:vEnd[3]
    vStart[0] = vHit[0] + vRight[0] * 48.0
    vStart[1] = vHit[1] + vRight[1] * 48.0
    vStart[2] = vOrigin[2]
    
    vEnd[0] = vHit[0] - vRight[0] * 48.0
    vEnd[1] = vHit[1] - vRight[1] * 48.0
    vEnd[2] = vOrigin[2]
    
    // Рисуем горизонтальные полосы, которые сольются в один прямоугольник
    for (new i = 0; i <= 5; i++)
    {
        new Float:z_offset = -48.0 + (19.2 * i)
        
        message_begin(MSG_BROADCAST, SVC_TEMPENTITY)
        write_byte(TE_BEAMPOINTS)
        engfunc(EngFunc_WriteCoord, vStart[0])
        engfunc(EngFunc_WriteCoord, vStart[1])
        engfunc(EngFunc_WriteCoord, vStart[2] + z_offset)
        engfunc(EngFunc_WriteCoord, vEnd[0])
        engfunc(EngFunc_WriteCoord, vEnd[1])
        engfunc(EngFunc_WriteCoord, vEnd[2] + z_offset)
        write_short(g_iBeamSprite)
        write_byte(0)   // start frame
        write_byte(0)   // framerate
        write_byte(floatround(WALL_DURATION * 10.0)) // life (в 0.1 сек)
        write_byte(250) // width (максимальная ширина)
        write_byte(0)   // noise
        write_byte(0)   // r
        write_byte(200) // g
        write_byte(255) // b
        write_byte(255) // brightness
        write_byte(0)   // speed
        message_end()
    }
    
    return PLUGIN_HANDLED
}

public fw_WallThink(ent)
{
    if (pev_valid(ent))
    {
        set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME)
    }
}

public fw_PlayerPreThink(id)
{
    if (!is_user_alive(id))
        return FMRES_IGNORED
        
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
    {
        g_bIsUsingAbility[id] = false
        g_bNoFallDamage[id] = false
        return FMRES_IGNORED
    }
        
    new flags = pev(id, pev_flags)
    
    // Если коснулся земли или воды - способность завершается и сбрасываем защиту
    if (flags & FL_ONGROUND || pev(id, pev_waterlevel) >= 1)
    {
        g_bIsUsingAbility[id] = false
        g_bNoFallDamage[id] = false
        return FMRES_IGNORED
    }
    
    if (!g_bIsUsingAbility[id])
        return FMRES_IGNORED
        
    // Плавное падение (как у Джетт)
    new Float:vel[3]
    pev(id, pev_velocity, vel)
    
    // Если летит вниз быстрее, чем наша заданная скорость плавного падения
    if (vel[2] < FALL_SPEED)
    {
        vel[2] = FALL_SPEED
        set_pev(id, pev_velocity, vel)
    }
    
    return FMRES_IGNORED
}

public fw_TakeDamage(id, inflictor, attacker, Float:damage, damagebits)
{
    if (damagebits & (1<<5)) // DMG_FALL
    {
        if (g_bNoFallDamage[id])
        {
            g_bNoFallDamage[id] = false // Защитили 1 раз, сбрасываем
            return HAM_SUPERCEDE
        }
    }
    return HAM_IGNORED
}

public fw_PrimaryAttack_Pre(weapon)
{
    if (weapon <= 0) return HAM_IGNORED
    
    new id = get_pdata_cbase(weapon, 41, 4) // m_pPlayer
    if (1 <= id <= 32 && g_bIsUsingAbility[id])
    {
        // Сохраняем реальные данные
        g_iSavedFlags[id] = pev(id, pev_flags)
        pev(id, pev_velocity, g_vSavedVelocity[id])
        
        // Фейкуем нахождение на земле с нулевой скоростью для идеального разброса
        set_pev(id, pev_flags, g_iSavedFlags[id] | FL_ONGROUND)
        set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0})
    }
    return HAM_IGNORED
}

public fw_PrimaryAttack_Post(weapon)
{
    if (weapon <= 0) return HAM_IGNORED
    
    new id = get_pdata_cbase(weapon, 41, 4)
    if (1 <= id <= 32 && g_bIsUsingAbility[id])
    {
        // Возвращаем реальные данные
        set_pev(id, pev_flags, g_iSavedFlags[id])
        set_pev(id, pev_velocity, g_vSavedVelocity[id])
    }
    return HAM_IGNORED
}

public fw_UpdateClientData_Post(id, sendweapons, cd_handle)
{
    if (!is_user_alive(id) || !g_bIsUsingAbility[id])
        return FMRES_IGNORED
        
    // Синхронизируем клиентские визуальные эффекты (разброс прицела и следы от пуль)
    // обманывая клиент, что он стоит на земле
    set_cd(cd_handle, CD_Flags, get_cd(cd_handle, CD_Flags) | FL_ONGROUND)
    set_cd(cd_handle, CD_Velocity, Float:{0.0, 0.0, 0.0})
    
    return FMRES_HANDLED
}

public fw_TraceLine_Post(Float:v1[3], Float:v2[3], fNoMonsters, id, ptr)
{
    if (id < 1 || id > 32) return FMRES_IGNORED;
    
    // Проверяем, что это именно выстрел (у пуль длина трассировки всегда 8192 юнита)
    if (get_distance_f(v1, v2) < 4096.0) return FMRES_IGNORED;
    
    new ent = get_tr2(ptr, TR_pHit);
    if (ent > 0 && pev_valid(ent))
    {
        new classname[32];
        pev(ent, pev_classname, classname, 31);
        if (equal(classname, "ability_wall_ent"))
        {
            new creator = pev(ent, pev_owner);
            // Если пуля не от создателя стены - полностью блокируем прострел
            if (id != creator) 
            {
                set_tr2(ptr, TR_AllSolid, 1);
            }
        }
    }
    return FMRES_IGNORED;
}

public Event_DeathMsg()
{
    new attacker = read_data(1)
    new victim = read_data(2)
    
    // Сбрасываем кулдаун способностей при убийстве противника
    if (attacker >= 1 && attacker <= 32 && attacker != victim)
    {
        g_fLastPushTime[attacker] = 0.0
        g_fLastWallTime[attacker] = 0.0
    }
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
    new bool:bDisabled = (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
    if (1 <= target <= 32)
    {
        g_fLastPushTime[target] = 0.0
        g_fLastWallTime[target] = 0.0
        if (bDisabled)
        {
            g_bIsUsingAbility[target] = false
            g_bNoFallDamage[target] = false
        }
    }
    else
    {
        // target == 0: full round / mode reset -> clear cooldowns AND active hover state
        for (new i = 1; i <= 32; i++)
        {
            g_fLastPushTime[i] = 0.0
            g_fLastWallTime[i] = 0.0
            g_bIsUsingAbility[i] = false
            g_bNoFallDamage[i] = false
        }
    }
    return PLUGIN_CONTINUE
}

public client_disconnected(id)
{
    g_bIsUsingAbility[id] = false
    g_bNoFallDamage[id] = false
    g_fLastPushTime[id] = 0.0
    g_fLastWallTime[id] = 0.0
}
