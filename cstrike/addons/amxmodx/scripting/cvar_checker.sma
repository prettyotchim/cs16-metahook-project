#include <amxmodx>

public plugin_init() {
    register_plugin("Cvar Checker", "1.0", "Test");
    register_clcmd("say /checkcvar", "cmd_check");
    // Also check automatically after 2 seconds
    set_task(2.0, "Task_CheckAll");
}

public Task_CheckAll() {
    for (new i = 1; i <= 32; i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            query_client_cvar(i, "hud_fastswitch", "cvar_result");
        }
    }
}

public cmd_check(id) {
    query_client_cvar(id, "hud_fastswitch", "cvar_result");
    return PLUGIN_HANDLED;
}

public cvar_result(id, const cvar[], const value[]) {
    log_amx("[CVAR_CHECK] Player %d has %s = '%s'", id, cvar, value);
}
