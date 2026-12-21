#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <engine>

#define PLUGIN "CSDM Spawn Editor"
#define VERSION "1.1"
#define AUTHOR "AI"

#define MAX_SPAWNS 128
new Float:g_fSpawns[MAX_SPAWNS][3];
new Float:g_fSpawnAngles[MAX_SPAWNS][3];
new g_iSpawnCount = 0;

new g_spriteLaser;
new g_iClearStep[33];
new g_iClearTarget[33];

public client_disconnected(id) {
    g_iClearStep[id] = 0;
    g_iClearTarget[id] = 0;
}

public plugin_init() {
    register_plugin(PLUGIN, VERSION, AUTHOR);
    
    // Menu commands
    register_clcmd("say /spawns", "Cmd_SpawnMenu", ADMIN_ALL, "- Opens CSDM Spawn Editor");
    register_clcmd("spawns", "Cmd_SpawnMenu", ADMIN_ALL, "- Opens CSDM Spawn Editor");
    register_clcmd("spawn_menu", "Cmd_SpawnMenu", ADMIN_ALL, "- Opens CSDM Spawn Editor");
    
    // Direct console commands (no HUD / menu required)
    register_clcmd("spawn_add", "Cmd_SpawnAdd", ADMIN_ALL, "- Adds a spawn at your position");
    register_clcmd("spawns_add", "Cmd_SpawnAdd", ADMIN_ALL, "- Adds a spawn at your position");
    register_clcmd("say /spawn_add", "Cmd_SpawnAdd", ADMIN_ALL);
    register_clcmd("say /addspawn", "Cmd_SpawnAdd", ADMIN_ALL);
    
    register_clcmd("spawn_save", "Cmd_SpawnSave", ADMIN_ALL, "- Saves all spawns to cfg file");
    register_clcmd("spawns_save", "Cmd_SpawnSave", ADMIN_ALL, "- Saves all spawns to cfg file");
    register_clcmd("say /spawn_save", "Cmd_SpawnSave", ADMIN_ALL);
    register_clcmd("say /savespawns", "Cmd_SpawnSave", ADMIN_ALL);
    
    register_clcmd("spawn_delete", "Cmd_SpawnDelete", ADMIN_ALL, "- Deletes nearest spawn");
    register_clcmd("spawn_clear", "Cmd_SpawnClear", ADMIN_ALL, "- Clears all spawns from memory");
    register_clcmd("spawn_list", "Cmd_SpawnList", ADMIN_ALL, "- Prints spawn count and coords");
    register_clcmd("csdm_set_visual_spawns", "Cmd_SetVisualSpawns", ADMIN_ALL);
    register_clcmd("say /visual_spawns", "Cmd_SayVisualSpawns", ADMIN_ALL);
    
    // Load existing spawns
    set_task(1.0, "LoadSpawns");
    
    // Draw spawn lasers
    set_task(1.0, "DrawSpawns", 0, _, _, "b");
}

public plugin_precache() {
    g_spriteLaser = precache_model("sprites/laserbeam.spr");
}

public Cmd_SpawnAdd(id) {
    AddSpawn(id);
    return PLUGIN_HANDLED;
}

public Cmd_SpawnSave(id) {
    SaveSpawns(id);
    return PLUGIN_HANDLED;
}

public Cmd_SpawnDelete(id) {
    DeleteNearestSpawn(id);
    return PLUGIN_HANDLED;
}

public Cmd_SpawnClear(id) {
    new arg[16];
    read_argv(1, arg, charsmax(arg));
    if (equali(arg, "force") || equali(arg, "confirm") || equali(arg, "yes") || equali(arg, "1")) {
        new oldCount = g_iSpawnCount;
        g_iSpawnCount = 0;
        console_print(id, "[CSDM] All %d spawns cleared from memory.", oldCount);
        client_print(id, print_chat, "[CSDM] Все точки спавна (%d шт) удалены из памяти!", oldCount);
    } else {
        console_print(id, "[CSDM] To prevent accidental deletion, use: spawn_clear force");
        client_print(id, print_chat, "[CSDM] Для подтверждения очистки введите: spawn_clear force");
        if (id > 0 && is_user_connected(id)) {
            StartClearConfirmation(id);
        }
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetVisualSpawns(id) {
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new val = str_to_num(arg);
    set_cvar_num("csdm_visual_spawns", val);
    console_print(id, "[CSDM] Visual spawns set to %d", val);
    return PLUGIN_HANDLED;
}

public Cmd_SayVisualSpawns(id) {
    new arg[8];
    read_argv(2, arg, charsmax(arg));
    new val = str_to_num(arg);
    set_cvar_num("csdm_visual_spawns", val);
    client_print(id, print_chat, "[CSDM] Visual spawns set to %d", val);
    return PLUGIN_HANDLED;
}

public Cmd_SpawnList(id) {
    console_print(id, "=== CSDM Spawns in Memory: %d ===", g_iSpawnCount);
    for (new i = 0; i < g_iSpawnCount; i++) {
        console_print(id, "#%d: (%.1f, %.1f, %.1f)", i + 1, g_fSpawns[i][0], g_fSpawns[i][1], g_fSpawns[i][2]);
    }
    return PLUGIN_HANDLED;
}

public Cmd_SpawnMenu(id, level, cid) {
    console_print(id, "---------------------------------------------");
    console_print(id, "[CSDM Spawn Editor]");
    console_print(id, "Commands you can type directly in console:");
    console_print(id, "  spawn_add    - Add spawn point at current position");
    console_print(id, "  spawn_save   - Save spawns to config file");
    console_print(id, "  spawn_delete - Delete nearest spawn point");
    console_print(id, "  spawn_clear  - Clear all spawns from memory");
    console_print(id, "  spawn_list   - List all spawn points");
    console_print(id, "Total spawns currently in memory: %d", g_iSpawnCount);
    console_print(id, "---------------------------------------------");
    
    ShowSpawnMenu(id);
    return PLUGIN_HANDLED;
}

public ShowSpawnMenu(id) {
    new menu = menu_create("\yCSDM Spawn Editor", "MenuHandler");
    new szItem[64];
    
    menu_additem(menu, "Add Spawn Here", "1");
    
    formatex(szItem, charsmax(szItem), "Delete Nearest Spawn \r(Total: %d)", g_iSpawnCount);
    menu_additem(menu, szItem, "2");
    
    formatex(szItem, charsmax(szItem), "Clear All Spawns \r[Anti-Missclick]", g_iSpawnCount);
    menu_additem(menu, szItem, "3");
    
    menu_additem(menu, "\ySave Spawns to File", "4");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public MenuHandler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64], access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    menu_destroy(menu);
    
    switch (key) {
        case 1: {
            AddSpawn(id);
            ShowSpawnMenu(id);
        }
        case 2: {
            DeleteNearestSpawn(id);
            ShowSpawnMenu(id);
        }
        case 3: {
            if (g_iSpawnCount == 0) {
                client_print(id, print_chat, "[CSDM] Список спавнов уже пуст.");
                ShowSpawnMenu(id);
                return PLUGIN_HANDLED;
            }
            StartClearConfirmation(id);
        }
        case 4: {
            SaveSpawns(id);
        }
    }
    
    return PLUGIN_HANDLED;
}

public StartClearConfirmation(id) {
    g_iClearStep[id] = 1;
    g_iClearTarget[id] = random_num(1, 5);
    ShowClearConfirmMenu(id);
}

public ShowClearConfirmMenu(id) {
    new szTitle[128];
    formatex(szTitle, charsmax(szTitle), 
        "\rУДАЛЕНИЕ ВСЕХ ТОЧЕК СПАВНА (%d шт)!^n\wЗащита от миссклика. \yШаг [%d/3]^n\wДля подтверждения нажмите \r[%d]\w:", 
        g_iSpawnCount, g_iClearStep[id], g_iClearTarget[id]);
    
    new menu = menu_create(szTitle, "ClearConfirmMenu_Handler");
    
    for (new i = 1; i <= 5; i++) {
        new szItem[64], szKey[4];
        num_to_str(i, szKey, charsmax(szKey));
        if (i == g_iClearTarget[id]) {
            formatex(szItem, charsmax(szItem), "\r-> ПОДТВЕРДИТЬ [%d] <-", i);
        } else {
            formatex(szItem, charsmax(szItem), "\dОтмена [%d]", i);
        }
        menu_additem(menu, szItem, szKey);
    }
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_setprop(menu, MPROP_EXITNAME, "Назад в главное меню");
    menu_display(id, menu, 0);
}

public ClearConfirmMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        g_iClearStep[id] = 0;
        client_print(id, print_chat, "[CSDM] Очистка спавнов отменена.");
        ShowSpawnMenu(id);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64], access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new chosenDigit = str_to_num(data);
    menu_destroy(menu);
    
    if (chosenDigit != g_iClearTarget[id]) {
        g_iClearStep[id] = 0;
        client_print(id, print_chat, "[CSDM] Очистка отменена (нажата цифра %d вместо %d).", chosenDigit, g_iClearTarget[id]);
        console_print(id, "[CSDM] Clear spawns cancelled (wrong key %d pressed).", chosenDigit);
        ShowSpawnMenu(id);
        return PLUGIN_HANDLED;
    }
    
    // Правильная цифра нажата
    if (g_iClearStep[id] < 3) {
        g_iClearStep[id]++;
        new newTarget = random_num(1, 5);
        while (newTarget == chosenDigit) {
            newTarget = random_num(1, 5);
        }
        g_iClearTarget[id] = newTarget;
        client_print(id, print_chat, "[CSDM] Шаг %d/3 подтвержден! Нажмите следующую цифру.", g_iClearStep[id] - 1);
        ShowClearConfirmMenu(id);
    } else {
        // Все 3 шага успешно пройдены!
        new oldCount = g_iSpawnCount;
        g_iClearStep[id] = 0;
        g_iSpawnCount = 0;
        console_print(id, "[CSDM] All %d spawns cleared from memory.", oldCount);
        client_print(id, print_chat, "[CSDM] Все точки спавна (%d шт) успешно удалены из памяти!", oldCount);
        ShowSpawnMenu(id);
    }
    
    return PLUGIN_HANDLED;
}

public AddSpawn(id) {
    if (g_iSpawnCount >= MAX_SPAWNS) {
        console_print(id, "[CSDM] Spawn limit reached (%d).", MAX_SPAWNS);
        client_print(id, print_chat, "[CSDM] Spawn limit reached (%d).", MAX_SPAWNS);
        return;
    }
    
    new Float:origin[3], Float:angles[3];
    pev(id, pev_origin, origin);
    pev(id, pev_v_angle, angles);
    
    if (is_user_alive(id)) {
        if (pev(id, pev_flags) & FL_DUCKING) {
            origin[2] += 18.0;
        }
        origin[2] += 5.0;
    } else {
        if (origin[0] == 0.0 && origin[1] == 0.0 && origin[2] == 0.0) {
            console_print(id, "[CSDM] Position is (0, 0, 0). Move your spectator camera first!");
            client_print(id, print_chat, "[CSDM] Position is (0, 0, 0). Move your spectator camera first!");
            return;
        }
    }
    
    g_fSpawns[g_iSpawnCount][0] = origin[0];
    g_fSpawns[g_iSpawnCount][1] = origin[1];
    g_fSpawns[g_iSpawnCount][2] = origin[2];
    
    g_fSpawnAngles[g_iSpawnCount][0] = 0.0;
    g_fSpawnAngles[g_iSpawnCount][1] = angles[1];
    g_fSpawnAngles[g_iSpawnCount][2] = 0.0;
    
    g_iSpawnCount++;
    console_print(id, "[CSDM] Spawn #%d added at (%.1f, %.1f, %.1f)!", g_iSpawnCount, origin[0], origin[1], origin[2]);
    client_print(id, print_chat, "[CSDM] Spawn #%d added at (%.1f, %.1f, %.1f)!", g_iSpawnCount, origin[0], origin[1], origin[2]);
}

public DeleteNearestSpawn(id) {
    if (g_iSpawnCount == 0) {
        console_print(id, "[CSDM] No spawns in memory to delete.");
        return;
    }
    
    new Float:origin[3];
    pev(id, pev_origin, origin);
    
    new nearest_idx = -1;
    new Float:nearest_dist = 99999.0;
    
    for (new i = 0; i < g_iSpawnCount; i++) {
        new Float:dist = vector_distance(origin, g_fSpawns[i]);
        if (dist < nearest_dist) {
            nearest_dist = dist;
            nearest_idx = i;
        }
    }
    
    if (nearest_idx != -1 && nearest_dist < 250.0) {
        for (new i = nearest_idx; i < g_iSpawnCount - 1; i++) {
            g_fSpawns[i][0] = g_fSpawns[i+1][0];
            g_fSpawns[i][1] = g_fSpawns[i+1][1];
            g_fSpawns[i][2] = g_fSpawns[i+1][2];
            g_fSpawnAngles[i][0] = g_fSpawnAngles[i+1][0];
            g_fSpawnAngles[i][1] = g_fSpawnAngles[i+1][1];
            g_fSpawnAngles[i][2] = g_fSpawnAngles[i+1][2];
        }
        g_iSpawnCount--;
        console_print(id, "[CSDM] Nearest spawn #%d deleted. Remaining: %d", nearest_idx + 1, g_iSpawnCount);
        client_print(id, print_chat, "[CSDM] Nearest spawn deleted. Remaining: %d", g_iSpawnCount);
    } else {
        console_print(id, "[CSDM] No spawn found nearby (within 250 units).");
        client_print(id, print_chat, "[CSDM] No spawn found nearby.");
    }
}

public SaveSpawns(id) {
    new szMapName[32], szCfgDir[64], szDir[128], szFile[128];
    get_mapname(szMapName, charsmax(szMapName));
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    
    formatex(szDir, charsmax(szDir), "%s/csdm", szCfgDir);
    if (!dir_exists(szDir)) mkdir(szDir);
    
    formatex(szDir, charsmax(szDir), "%s/csdm/spawns", szCfgDir);
    if (!dir_exists(szDir)) mkdir(szDir);
    
    formatex(szFile, charsmax(szFile), "%s/%s.spawns.cfg", szDir, szMapName);
    
    if (file_exists(szFile)) delete_file(szFile);
    
    if (g_iSpawnCount == 0) {
        console_print(id, "[CSDM] Spawn file deleted (no spawns to save).");
        client_print(id, print_chat, "[CSDM] Spawn file deleted (no spawns to save).");
        return;
    }
    
    new file = fopen(szFile, "wt");
    if (!file) {
        console_print(id, "[CSDM] Error opening file for saving: %s", szFile);
        client_print(id, print_chat, "[CSDM] Error saving spawns!");
        return;
    }
    
    for (new i = 0; i < g_iSpawnCount; i++) {
        fprintf(file, "%.1f %.1f %.1f %.1f %.1f %.1f^n", 
            g_fSpawns[i][0], g_fSpawns[i][1], g_fSpawns[i][2],
            g_fSpawnAngles[i][0], g_fSpawnAngles[i][1], g_fSpawnAngles[i][2]);
    }
    
    fclose(file);
    server_cmd("csdm_reload_spawns");
    console_print(id, "[CSDM] Successfully saved %d spawns to %s.spawns.cfg", g_iSpawnCount, szMapName);
    client_print(id, print_chat, "[CSDM] Successfully saved %d spawns to %s.spawns.cfg", g_iSpawnCount, szMapName);
}

public LoadSpawns() {
    new szMapName[32], szCfgDir[64], szFile[128];
    get_mapname(szMapName, charsmax(szMapName));
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    
    formatex(szFile, charsmax(szFile), "%s/csdm/spawns/%s.spawns.cfg", szCfgDir, szMapName);
    
    g_iSpawnCount = 0;
    if (!file_exists(szFile)) return;
    
    new file = fopen(szFile, "rt");
    if (!file) return;
    
    new szLine[128], szX[16], szY[16], szZ[16], szAngX[16], szAngY[16], szAngZ[16];
    
    while (!feof(file) && g_iSpawnCount < MAX_SPAWNS) {
        fgets(file, szLine, charsmax(szLine));
        trim(szLine);
        
        if (szLine[0] == 0 || szLine[0] == ';' || szLine[0] == '#') continue;
        
        parse(szLine, szX, 15, szY, 15, szZ, 15, szAngX, 15, szAngY, 15, szAngZ, 15);
        
        g_fSpawns[g_iSpawnCount][0] = str_to_float(szX);
        g_fSpawns[g_iSpawnCount][1] = str_to_float(szY);
        g_fSpawns[g_iSpawnCount][2] = str_to_float(szZ);
        
        g_fSpawnAngles[g_iSpawnCount][0] = str_to_float(szAngX);
        g_fSpawnAngles[g_iSpawnCount][1] = str_to_float(szAngY);
        g_fSpawnAngles[g_iSpawnCount][2] = str_to_float(szAngZ);
        
        g_iSpawnCount++;
    }
    fclose(file);
    server_print("[CSDM] Spawn Editor loaded %d spawns for %s", g_iSpawnCount, szMapName);
}

public DrawSpawns() {
    if (g_iSpawnCount == 0) return;
    
    new pCvarVisualSpawns = get_cvar_pointer("csdm_visual_spawns");
    if (pCvarVisualSpawns && !get_pcvar_num(pCvarVisualSpawns)) {
        return;
    }
    
    for (new id = 1; id <= get_maxplayers(); id++) {
        if (!is_user_connected(id)) continue;
        
        for (new i = 0; i < g_iSpawnCount; i++) {
            new vecStart[3], vecEnd[3];
            vecStart[0] = floatround(g_fSpawns[i][0]);
            vecStart[1] = floatround(g_fSpawns[i][1]);
            vecStart[2] = floatround(g_fSpawns[i][2]);
            
            vecEnd[0] = vecStart[0];
            vecEnd[1] = vecStart[1];
            vecEnd[2] = vecStart[2] + 40;
            
            message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, id);
            write_byte(TE_BEAMPOINTS);
            write_coord(vecStart[0]);
            write_coord(vecStart[1]);
            write_coord(vecStart[2]);
            write_coord(vecEnd[0]);
            write_coord(vecEnd[1]);
            write_coord(vecEnd[2]);
            write_short(g_spriteLaser);
            write_byte(0);
            write_byte(0);
            write_byte(10);
            write_byte(10);
            write_byte(0);
            write_byte(0);
            write_byte(255);
            write_byte(0);
            write_byte(255);
            write_byte(0);
            message_end();
        }
    }
}
