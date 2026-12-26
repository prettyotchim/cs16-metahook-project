#include <amxmodx>
#include <engine>
#include <fakemeta>

#define PLUGIN "Ability: Phase Shift"
#define VERSION "1.0"
#define AUTHOR "Agent"

#define COOLDOWN 15.0
#define DURATION 5.0
#define SPEED_BOOST 750.0 // Огромная скорость (базовая 250)

new Float:g_fLastPhase[33]
new bool:g_bInPhase[33]
new g_iPhaseEndTask = 1000
new g_iTrailSprite
new g_pCvarAbilitiesEnable

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR)
    
    if (cvar_exists("amx_abilities_enable"))
        g_pCvarAbilitiesEnable = get_cvar_pointer("amx_abilities_enable")
    else
        g_pCvarAbilitiesEnable = register_cvar("amx_abilities_enable", "1")
    
    // Команда для активации
    register_clcmd("ability_phase", "cmd_Phase")
    register_srvcmd("amx_reset_abilities_cd", "srvcmd_ResetCooldowns")
    
    // Хук для поддержания скорости и блокировки атак
    register_forward(FM_PlayerPreThink, "fw_PlayerPreThink")
    
    // Сброс кулдауна при убийстве
    register_event("DeathMsg", "Event_DeathMsg", "a")
}

public Event_DeathMsg()
{
    new attacker = read_data(1)
    new victim = read_data(2)
    
    if (attacker >= 1 && attacker <= 32 && attacker != victim)
    {
        g_fLastPhase[attacker] = 0.0
    }
}

public plugin_precache()
{
    // Загружаем спрайт для следа при беге
    g_iTrailSprite = engfunc(EngFunc_PrecacheModel, "sprites/laserbeam.spr")
}

public cmd_Phase(id)
{
    if (cvar_exists("amx_gamemode") && get_cvar_num("amx_gamemode") == 4)
        return PLUGIN_CONTINUE

    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
        return PLUGIN_HANDLED

    if (!is_user_alive(id))
        return PLUGIN_HANDLED
        
    new Float:time = get_gametime()
    if (time - g_fLastPhase[id] < COOLDOWN)
    {
        client_print(id, print_center, "Уход в тень перезаряжается!")
        return PLUGIN_HANDLED
    }
    
    if (g_bInPhase[id])
        return PLUGIN_HANDLED
        
    g_bInPhase[id] = true
    g_fLastPhase[id] = time
    
    // Полупрозрачность (Рендер)
    set_pev(id, pev_rendermode, kRenderTransAlpha)
    set_pev(id, pev_renderamt, 70.0) // 0 - невидимый, 255 - видимый
    
    // Неуязвимость (0.0 = нет урона, 2.0 = нормальный урон)
    set_pev(id, pev_takedamage, 0.0)
    
    // Визуальный эффект экрана (Синеватый оттенок, держится всё время)
    message_begin(MSG_ONE, get_user_msgid("ScreenFade"), {0,0,0}, id)
    write_short(1<<10) // Время появления (Fade In)
    write_short(0) // Время удержания (0, так как используем STAYOUT)
    write_short(0x0004) // Флаг FFADE_STAYOUT (Оставить цвет на экране)
    write_byte(50)  // R
    write_byte(100) // G
    write_byte(255) // B
    write_byte(80)  // Alpha
    message_end()
    
    // Создаем красивый след (Trail) за игроком
    message_begin(MSG_BROADCAST, SVC_TEMPENTITY)
    write_byte(TE_BEAMFOLLOW)
    write_short(id)
    write_short(g_iTrailSprite)
    write_byte(50) // Время жизни следа (5.0 секунды)
    write_byte(8)  // Ширина
    write_byte(50) // R
    write_byte(100)// G
    write_byte(255)// B
    write_byte(200)// Яркость
    message_end()
    
    // Звук активации
    client_cmd(id, "spk weapons/c4_disarm")
    
    // Таймер окончания способности
    set_task(DURATION, "EndPhase", id + g_iPhaseEndTask)
    
    client_print(id, print_center, "Уход в тень! Беги!")
    
    return PLUGIN_HANDLED
}

public EndPhase(taskid)
{
    new id = taskid - g_iPhaseEndTask
    if (!is_user_connected(id))
        return
        
    if (!g_bInPhase[id])
        return
        
    g_bInPhase[id] = false
    remove_task(taskid)
    
    if (!is_user_alive(id))
        return
        
    // Возвращаем нормальный вид
    set_pev(id, pev_rendermode, kRenderNormal)
    set_pev(id, pev_renderamt, 255.0)
    
    // Возвращаем получение урона
    set_pev(id, pev_takedamage, 2.0)
    
    // Убираем цвет экрана
    message_begin(MSG_ONE, get_user_msgid("ScreenFade"), {0,0,0}, id)
    write_short(1<<10)
    write_short(0)
    write_short(0x0000)
    write_byte(0)
    write_byte(0)
    write_byte(0)
    write_byte(0)
    message_end()
    
    // Убираем trail
    message_begin(MSG_BROADCAST, SVC_TEMPENTITY)
    write_byte(TE_KILLBEAM)
    write_short(id)
    message_end()
    
    // Возвращаем нормальную скорость
    engfunc(EngFunc_SetClientMaxspeed, id, 250.0)
    set_pev(id, pev_maxspeed, 250.0)
    
    // Звук деактивации
    client_cmd(id, "spk weapons/c4_click")
    client_print(id, print_center, "Тень рассеялась!")
}

public fw_PlayerPreThink(id)
{
    if (!is_user_alive(id) || !g_bInPhase[id])
        return FMRES_IGNORED
        
    if (get_pcvar_num(g_pCvarAbilitiesEnable) <= 0)
    {
        EndPhase(id + g_iPhaseEndTask)
        return FMRES_IGNORED
    }
        
    // Поддерживаем скорость только при реальном сбросе (не спамим SetClientMaxspeed каждый тик)
    new Float:curMaxSpeed
    pev(id, pev_maxspeed, curMaxSpeed)
    if (floatabs(curMaxSpeed - SPEED_BOOST) > 0.1)
    {
        engfunc(EngFunc_SetClientMaxspeed, id, SPEED_BOOST)
        set_pev(id, pev_maxspeed, SPEED_BOOST)
    }
    
    // Проверяем, нажал ли игрок кнопку атаки
    new buttons = pev(id, pev_button)
    new oldbuttons = pev(id, pev_oldbuttons)
    
    if ((buttons & IN_ATTACK && !(oldbuttons & IN_ATTACK)) || (buttons & IN_ATTACK2 && !(oldbuttons & IN_ATTACK2)))
    {
        // Игрок атаковал - прерываем тень!
        EndPhase(id + g_iPhaseEndTask)
    }
        
    return FMRES_IGNORED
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
        g_fLastPhase[target] = 0.0
        if (bDisabled && g_bInPhase[target])
            EndPhase(target + g_iPhaseEndTask)
    }
    else
    {
        // target == 0: full round / mode reset -> clear cooldowns AND end active phase cleanly
        for (new i = 1; i <= 32; i++)
        {
            g_fLastPhase[i] = 0.0
            if (g_bInPhase[i])
                EndPhase(i + g_iPhaseEndTask)
        }
    }
    return PLUGIN_CONTINUE
}

public client_disconnected(id)
{
    g_bInPhase[id] = false
    g_fLastPhase[id] = 0.0
    remove_task(id + g_iPhaseEndTask)
}
