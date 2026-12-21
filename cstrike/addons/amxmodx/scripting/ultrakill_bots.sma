#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <fun>

#define PLUGIN_NAME     "ULTRAKILL Bots (YaPB)"
#define PLUGIN_VERSION  "1.0.0"
#define PLUGIN_AUTHOR   "ULTRAKILL Mod"

#define TASK_BOT_INIT   1100
#define TASK_BOT_SYNC   1101
#define TASK_SPAWN_HP   1200

new g_pCvarUkEnable;
new g_pCvarBotHp;
new g_pCvarBotDmgMult;
new g_pCvarBotThinkFps;
new g_pCvarBotDifficulty;
new g_pCvarBotRusher;

new bool:g_bSnapshotted = false;
new bool:g_bLastEnabled = false;
new bool:g_bPostInitDone = false;

new Float:g_flOrigThinkFps = 26.0;
new g_szOrigPersonality[32] = "none";
new g_iOrigCamping = 1;
new g_iOrigWalking = 1;
new g_iOrigDifficulty = 3;

public plugin_init()
{
    register_plugin(PLUGIN_NAME, PLUGIN_VERSION, PLUGIN_AUTHOR);

    g_pCvarBotHp         = register_cvar("uk_bot_hp", "180");
    g_pCvarBotDmgMult    = register_cvar("uk_bot_damage_mult", "0.70");
    g_pCvarBotThinkFps   = register_cvar("uk_bot_think_fps", "60.0");
    g_pCvarBotDifficulty = register_cvar("uk_bot_difficulty", "-1");
    g_pCvarBotRusher     = register_cvar("uk_bot_rusher", "1");

    g_pCvarUkEnable = get_cvar_pointer("uk_enable");

    register_srvcmd("uk_bots_sync", "SrvCmd_BotsSync");

    RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
    RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);
}

public plugin_cfg()
{
    /* Wait 0.5s so csdm_core::plugin_cfg() and server.cfg finish setting YaPB baseline CVars */
    remove_task(TASK_BOT_INIT);
    remove_task(TASK_BOT_SYNC);
    set_task(0.5, "Task_InitBotControl", TASK_BOT_INIT);
    set_task(0.2, "Task_CheckBotSync", TASK_BOT_SYNC, "", 0, "b");
}

public Task_InitBotControl()
{
    SnapshotOriginalYAPB();
    g_bPostInitDone = true;

    new bool:bEnabled = IsUkEnabled();
    g_bLastEnabled = bEnabled;
    ApplyBotMode(bEnabled);
}

public SrvCmd_BotsSync()
{
    if (!g_bSnapshotted)
    {
        SnapshotOriginalYAPB();
    }
    g_bPostInitDone = true;

    new bool:bEnabled = IsUkEnabled();
    g_bLastEnabled = bEnabled;
    ApplyBotMode(bEnabled);
    return PLUGIN_HANDLED;
}

public Task_CheckBotSync()
{
    if (!g_bPostInitDone)
    {
        return;
    }

    new bool:bEnabled = IsUkEnabled();
    if (bEnabled != g_bLastEnabled)
    {
        g_bLastEnabled = bEnabled;
        ApplyBotMode(bEnabled);
    }
}

public OnPlayerSpawn_Post(id)
{
    if (!is_user_alive(id) || !is_user_bot(id))
    {
        return;
    }

    if (!IsUkEnabled() || IsDummyBot(id))
    {
        return;
    }

    ApplyBotSpawnHealth(id);
    remove_task(id + TASK_SPAWN_HP);
    set_task(0.05, "Task_ApplySpawnHp", id + TASK_SPAWN_HP);
}

public Task_ApplySpawnHp(taskid)
{
    new id = taskid - TASK_SPAWN_HP;
    if (!is_user_alive(id) || !is_user_bot(id))
    {
        return;
    }

    if (!IsUkEnabled() || IsDummyBot(id))
    {
        return;
    }

    ApplyBotSpawnHealth(id);
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
    if (!IsUkEnabled())
    {
        return HAM_IGNORED;
    }

    if (!(1 <= attacker <= MaxClients) || attacker == victim)
    {
        return HAM_IGNORED;
    }

    if (!is_user_connected(attacker) || !is_user_bot(attacker) || IsDummyBot(attacker))
    {
        return HAM_IGNORED;
    }

    new Float:flMult = get_pcvar_float(g_pCvarBotDmgMult);
    if (flMult > 0.0 && flMult != 1.0)
    {
        SetHamParamFloat(4, damage * flMult);
        return HAM_HANDLED;
    }

    return HAM_IGNORED;
}

SnapshotOriginalYAPB()
{
    if (g_bSnapshotted)
    {
        return;
    }

    g_bSnapshotted = true;

    if (cvar_exists("yb_think_fps"))
    {
        g_flOrigThinkFps = get_cvar_float("yb_think_fps");
    }
    if (cvar_exists("yb_preferred_personality"))
    {
        get_cvar_string("yb_preferred_personality", g_szOrigPersonality, charsmax(g_szOrigPersonality));
    }
    if (cvar_exists("yb_camping_allowed"))
    {
        g_iOrigCamping = get_cvar_num("yb_camping_allowed");
    }
    if (cvar_exists("yb_walking_allowed"))
    {
        g_iOrigWalking = get_cvar_num("yb_walking_allowed");
    }
    if (cvar_exists("yb_difficulty"))
    {
        g_iOrigDifficulty = get_cvar_num("yb_difficulty");
    }
}

ApplyBotMode(bool:bEnabled)
{
    if (!g_bSnapshotted)
    {
        SnapshotOriginalYAPB();
    }

    if (bEnabled)
    {
        new Float:flFps = floatclamp(get_pcvar_float(g_pCvarBotThinkFps), 24.0, 90.0);
        if (cvar_exists("yb_think_fps"))
        {
            set_cvar_float("yb_think_fps", flFps);
        }

        if (get_pcvar_num(g_pCvarBotRusher))
        {
            if (cvar_exists("yb_preferred_personality"))
            {
                set_cvar_string("yb_preferred_personality", "rusher");
            }
            if (cvar_exists("yb_camping_allowed"))
            {
                set_cvar_num("yb_camping_allowed", 0);
            }
            if (cvar_exists("yb_walking_allowed"))
            {
                set_cvar_num("yb_walking_allowed", 0);
            }
        }

        new iDiff = get_pcvar_num(g_pCvarBotDifficulty);
        if (iDiff >= 0 && cvar_exists("yb_difficulty"))
        {
            set_cvar_num("yb_difficulty", clamp(iDiff, 0, 4));
        }

        for (new i = 1; i <= MaxClients; i++)
        {
            if (is_user_alive(i) && is_user_bot(i) && !IsDummyBot(i))
            {
                ApplyBotSpawnHealth(i);
            }
        }
    }
    else
    {
        if (cvar_exists("yb_think_fps"))
        {
            set_cvar_float("yb_think_fps", g_flOrigThinkFps);
        }
        if (cvar_exists("yb_preferred_personality"))
        {
            set_cvar_string("yb_preferred_personality", g_szOrigPersonality);
        }
        if (cvar_exists("yb_camping_allowed"))
        {
            set_cvar_num("yb_camping_allowed", g_iOrigCamping);
        }
        if (cvar_exists("yb_walking_allowed"))
        {
            set_cvar_num("yb_walking_allowed", g_iOrigWalking);
        }
        if (cvar_exists("yb_difficulty"))
        {
            set_cvar_num("yb_difficulty", g_iOrigDifficulty);
        }

        for (new i = 1; i <= MaxClients; i++)
        {
            if (is_user_alive(i) && is_user_bot(i) && !IsDummyBot(i))
            {
                if (get_user_health(i) > 100)
                {
                    set_user_health(i, 100);
                }
                set_pev(i, pev_max_health, 100.0);
            }
        }
    }
}

ApplyBotSpawnHealth(id)
{
    new iTargetHp = max(1, get_pcvar_num(g_pCvarBotHp));
    set_user_health(id, iTargetHp);
    set_pev(id, pev_max_health, float(iTargetHp));
}

stock bool:IsUkEnabled()
{
    if (!g_pCvarUkEnable)
    {
        g_pCvarUkEnable = get_cvar_pointer("uk_enable");
    }
    return (g_pCvarUkEnable && get_pcvar_num(g_pCvarUkEnable) != 0);
}

stock bool:IsDummyBot(id)
{
    if (get_cvar_num("yb_freeze_bots") != 0 && get_cvar_num("yb_ignore_enemies") != 0)
    {
        return true;
    }
    if (pev(id, pev_flags) & FL_FROZEN)
    {
        return true;
    }
    if (get_user_health(id) >= 10000)
    {
        return true;
    }
    return false;
}
