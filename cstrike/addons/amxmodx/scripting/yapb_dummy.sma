#include <amxmodx>
#include <hamsandwich>
#include <fun>
#include <engine>

new bool:g_bDummyMode = false;

public plugin_init()
{
    register_plugin("YaPB Dummy Mode", "1.1", "AI");
    
    register_clcmd("say /bot1m", "cmd_dummy");
    register_clcmd("say /dummy", "cmd_dummy");
    register_clcmd("amx_dummy", "cmd_dummy", -1, "Toggle YaPB dummy mode (1M HP, frozen)");
    
    RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
}

public cmd_dummy(id)
{
    g_bDummyMode = !g_bDummyMode;
    
    if (g_bDummyMode)
    {
        // Execute YAPB specific commands to freeze bots and ignore enemies
        server_cmd("yb_freeze_bots 1");
        server_cmd("yb_ignore_enemies 1");
        
        for (new i = 1; i <= MaxClients; i++)
        {
            if (is_user_alive(i) && is_user_bot(i))
            {
                ApplyDummyState(i);
            }
        }
        client_print_color(id, print_team_default, "^4[YaPB] ^1Режим манекенов ^3ВКЛЮЧЕН^1. Ботам выдано 1млн HP.");
    }
    else
    {
        // Revert YAPB specific commands
        server_cmd("yb_freeze_bots 0");
        server_cmd("yb_ignore_enemies 0");
        
        for (new i = 1; i <= MaxClients; i++)
        {
            if (is_user_alive(i) && is_user_bot(i))
            {
                set_user_health(i, 100);
                entity_set_int(i, EV_INT_flags, entity_get_int(i, EV_INT_flags) & ~FL_FROZEN);
            }
        }
        client_print_color(id, print_team_default, "^4[YaPB] ^1Режим манекенов ^3ВЫКЛЮЧЕН^1.");
    }
    
    return PLUGIN_HANDLED;
}

public OnPlayerSpawn_Post(id)
{
    if (g_bDummyMode && is_user_alive(id) && is_user_bot(id))
    {
        ApplyDummyState(id);
    }
}

ApplyDummyState(id)
{
    set_user_health(id, 1000000);
    entity_set_int(id, EV_INT_flags, entity_get_int(id, EV_INT_flags) | FL_FROZEN);
    strip_user_weapons(id);
}
