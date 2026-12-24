#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <cstrike>

#define PLUGIN "Anime Hit Effect"
#define VERSION "1.0"
#define AUTHOR "Antigravity"

new const SPRITE_PATH[] = "sprites/anime_hit.spr"
new g_sHitSprite

new g_pCvarMode
new g_pCvarScaleBody
new g_pCvarScaleHead
new g_pCvarFps
new g_pCvarTeam

new Float:g_fLastHitTime[33]
new bool:g_bPlayerEnabled[33] = { true, ... }

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR)

    // CVARs
    // 0 = отключен, 1 = виден только стрелку (рекомендуется), 2 = виден всем игрокам в зоне видимости
    g_pCvarMode      = register_cvar("amx_anime_hit_mode", "1")
    g_pCvarScaleBody = register_cvar("amx_anime_hit_scale", "4")       // масштаб для тела (4 = 0.4)
    g_pCvarScaleHead = register_cvar("amx_anime_hit_head_scale", "6")  // масштаб для хедшота (6 = 0.6)
    g_pCvarFps       = register_cvar("amx_anime_hit_fps", "30")        // кадров в секунду
    g_pCvarTeam      = register_cvar("amx_anime_hit_team", "0")       // 0 = только по врагам, 1 = и по своим

    register_clcmd("amx_anime_hit_enable", "cmd_anime_hit_enable", 0, "- toggles custom hit sprite")

    // Хук прямого попадания (пули, нож) с получением точной 3D-точки попадания
    RegisterHam(Ham_TraceAttack, "player", "fw_TraceAttack_Post", 1)

    // Хук урона (для гранат и прочего урона без прямого TraceAttack)
    RegisterHam(Ham_TakeDamage, "player", "fw_TakeDamage_Post", 1)
}

public plugin_precache()
{
    if (file_exists(SPRITE_PATH))
        g_sHitSprite = precache_model(SPRITE_PATH)
}

public client_putinserver(id)
{
    g_bPlayerEnabled[id] = true
    g_fLastHitTime[id] = 0.0
}

public client_disconnected(id)
{
    g_bPlayerEnabled[id] = true
    g_fLastHitTime[id] = 0.0
}

public cmd_anime_hit_enable(id)
{
    if (id < 1 || id > 32 || !is_user_connected(id))
        return PLUGIN_HANDLED

    if (read_argc() >= 2)
    {
        new arg[8]
        read_argv(1, arg, charsmax(arg))
        g_bPlayerEnabled[id] = (str_to_num(arg) != 0)
    }
    else
    {
        g_bPlayerEnabled[id] = !g_bPlayerEnabled[id]
    }

    return PLUGIN_HANDLED
}

public fw_TraceAttack_Post(victim, attacker, Float:damage, Float:direction[3], tr, damagebits)
{
    if (damage <= 0.0)
        return HAM_IGNORED

    if (!IsValidHit(victim, attacker))
        return HAM_IGNORED

    new Float:vHitPos[3]
    get_tr2(tr, TR_vecEndPos, vHitPos)

    new hitgroup = get_tr2(tr, TR_iHitgroup)
    new bool:is_headshot = (hitgroup == HIT_HEAD)

    new scale = is_headshot ? get_pcvar_num(g_pCvarScaleHead) : get_pcvar_num(g_pCvarScaleBody)
    if (scale <= 0) scale = 4

    SpawnAnimeEffect(attacker, vHitPos, scale)

    // Запоминаем время, чтобы TakeDamage не дублировал этот же хит
    g_fLastHitTime[victim] = get_gametime()

    return HAM_IGNORED
}

public fw_TakeDamage_Post(victim, inflictor, attacker, Float:damage, damage_type)
{
    if (damage <= 0.0)
        return HAM_IGNORED

    // Если этот урон уже обработан в TraceAttack на этом же кадре (например, пуля), пропускаем
    if (g_fLastHitTime[victim] == get_gametime())
        return HAM_IGNORED

    if (!IsValidHit(victim, attacker))
        return HAM_IGNORED

    new Float:vHitPos[3]
    pev(victim, pev_origin, vHitPos)
    vHitPos[2] += 15.0 // Смещение к центру тела

    new scale = get_pcvar_num(g_pCvarScaleBody)
    if (scale <= 0) scale = 4

    SpawnAnimeEffect(attacker, vHitPos, scale)

    return HAM_IGNORED
}

bool:IsValidHit(victim, attacker)
{
    if (!g_sHitSprite)
        return false

    new mode = get_pcvar_num(g_pCvarMode)
    if (mode <= 0)
        return false

    if (attacker < 1 || attacker > 32 || !is_user_connected(attacker) || !is_user_alive(attacker))
        return false

    if (!g_bPlayerEnabled[attacker])
        return false

    if (!is_user_connected(victim) || !is_user_alive(victim) || attacker == victim)
        return false

    // Проверка команд
    if (cs_get_user_team(attacker) == cs_get_user_team(victim))
    {
        if (!get_pcvar_num(g_pCvarTeam))
        {
            // Если огонь по своим отключен, проверяем cvar mp_friendlyfire
            if (!get_cvar_num("mp_friendlyfire"))
                return false
        }
    }

    return true
}

SpawnAnimeEffect(attacker, Float:origin[3], scale)
{
    new mode = get_pcvar_num(g_pCvarMode)
    new fps = get_pcvar_num(g_pCvarFps)
    if (fps <= 0) fps = 30

    // Флаги TE_EXPLOSION:
    // TE_EXPLFLAG_NODLIGHTS (2) | TE_EXPLFLAG_NOSOUND (4) | TE_EXPLFLAG_NOPARTICLES (8) = 14
    // Без взрывных звуков и стандартных частиц HL — чистая и плавная анимация нашего спрайта!
    new flags = 14

    if (mode == 1)
    {
        // Только стрелок видит свой хитмаркер/эффект в мире
        message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, attacker)
    }
    else
    {
        // Видят все игроки поблизости в PVS
        message_begin_f(MSG_PVS, SVC_TEMPENTITY, origin)
    }

    write_byte(TE_EXPLOSION)
    engfunc(EngFunc_WriteCoord, origin[0])
    engfunc(EngFunc_WriteCoord, origin[1])
    engfunc(EngFunc_WriteCoord, origin[2])
    write_short(g_sHitSprite)
    write_byte(scale)
    write_byte(fps)
    write_byte(flags)
    message_end()
}
