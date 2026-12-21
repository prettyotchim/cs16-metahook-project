#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <fun>
#include <cstrike>
#include <nvault>

#define PLUGIN "CSDM Core"
#define VERSION "1.0"
#define AUTHOR "AI"

// --- Vault & Persistence ---
new g_hVaultCsdm = INVALID_HANDLE;

// --- Конфигурация ---
#define RESPAWN_DELAY 2.0        // Задержка перед воскрешением (секунды)
#define PROTECTION_TIME 3.0      // Время защиты при респавне (секунды)
#define MAX_SPAWNS 128           // Максимальное количество кастомных спавнов

// --- Глобальные переменные ---
new Float:g_fSpawns[MAX_SPAWNS][3];
new Float:g_fSpawnAngles[MAX_SPAWNS][3];
new g_iSpawnCount = 0;
new bool:g_bProtected[33];
new bool:g_bHasCustomSpawns = false;

#define MAX_MAPS 32
new g_szVoteMaps[MAX_MAPS][32];
new g_iVoteMapsCount = 0;
new bool:g_bMapChanging = false;

#define MAX_VOTE_CANDIDATES 10
#define TASK_VOTE_REOPEN 300
new g_szVoteCandidates[MAX_VOTE_CANDIDATES][32];
new g_iCandidateVotes[MAX_VOTE_CANDIDATES];
new g_iVoteCandidateCount = 0;
new bool:g_bVoteActive = false;
new bool:g_bVoteFinished = false;
new bool:g_bPlayerVoted[33];
new Float:g_flVoteMenuOpenTime[33];
new Float:g_flMapsMenuOpenTime[33];
new g_szWinningMap[32];
new Float:g_flMapStartTime = 0.0;

#define MAX_KILLS 5
#define NUM_SERIES 3
new g_KillCount[33];
new g_PlayerSeries[33];

new g_pCvarFFA;
new g_pCvarVisualSpawns;
new g_pCvarDamageIndicator;
new g_pCvarDmgSize;
new g_pCvarDmgScatter;
new g_pCvarDmgOpaque;
new g_pCvarHeadshotSound;
new g_pCvarKillVolume;
new g_pCvarBotDifficulty;
new g_pCvarArmsRace;

new g_iDamageDealtLife[33][33];
new g_iHitsDealtLife[33][33];
new Float:g_flPreDamageHealth[33];

enum {
    AR_TYPE_PRIMARY = 0,
    AR_TYPE_PISTOL,
    AR_TYPE_KNIFE
};

enum _:ArmsRaceWeaponData {
    AR_NAME[32],
    AR_ENT[32],
    AR_TYPE,
    AR_REQ_KILLS,
    AR_WEIGHT_HUMAN,
    bool:AR_BOT_ALLOWED
};

new const g_ArmsRaceWeapons[][ArmsRaceWeaponData] = {
    // Основные оружия (2 фрага, разрешены ботам: M4A1, AK-47, MP5)
    { "M4A1",         "weapon_m4a1",    AR_TYPE_PRIMARY, 2, 15, true  },
    { "AK-47",        "weapon_ak47",    AR_TYPE_PRIMARY, 2, 15, true  },
    { "AWP",          "weapon_awp",     AR_TYPE_PRIMARY, 2, 12, false },
    { "Scout",        "weapon_scout",   AR_TYPE_PRIMARY, 2, 12, false },
    { "FAMAS",        "weapon_famas",   AR_TYPE_PRIMARY, 2, 12, false },
    { "MP5 Navy",     "weapon_mp5navy", AR_TYPE_PRIMARY, 2, 12, true  },
    // Дробовик (повышенный шанс наравне с винтовками, 2 фрага, ботам запрещен)
    { "M3 Super90",   "weapon_m3",      AR_TYPE_PRIMARY, 2, 12, false },
    // Режим только с пистолетом (2 фрага, ботам запрещены)
    { "USP .45",      "weapon_usp",     AR_TYPE_PISTOL,  2, 5,  false },
    { "Desert Eagle", "weapon_deagle",  AR_TYPE_PISTOL,  2, 6,  false },
    { "Glock 18",     "weapon_glock18", AR_TYPE_PISTOL,  2, 5,  false },
    // Режим только с ножом (1 фраг, ботам запрещен)
    { "Knife",        "weapon_knife",   AR_TYPE_KNIFE,   1, 4,  false }
};

#define NUM_ARMS_RACE_WEAPONS sizeof(g_ArmsRaceWeapons)

new g_iArmsRaceWeapon[33];
new g_iArmsRaceKills[33];
new g_iArmsRaceAssignedSec[33];
new g_iArmsRaceSecLast[33];
new g_iArmsRaceSecStreak[33];

new g_iFakeTeam[33];
#define OFFSET_TEAM 114
#define EXTRA_OFFSET 5

new g_pCvarCustomModels;
new g_pCvarSpawnGlow;

new g_pCvarDeagleBuff;
new g_pCvarShotgunBuff;
new g_iM3SavedFlags[33];
#define m_flAccuracy 62
#define OFFSET_LINUX_WEAPONS 4

new g_msgScreenFade;
new g_pCvarCorpsePush;
new g_pCvarCorpseForce;
new bool:g_bLastKillWasHeadshot[33];

// Выбор оружия
new g_iPrimarySelected[33];
new g_iSecondarySelected[33];
new bool:g_bAutoEquip[33];
new bool:g_bHasWeaponsSelected[33];

// Оружия для меню
new const g_szPrimaryNames[][] = { "M4A1", "AK-47", "AWP", "Scout", "FAMAS", "MP5", "M3 Super90" };
new const g_szPrimaryEnts[][] = { "weapon_m4a1", "weapon_ak47", "weapon_awp", "weapon_scout", "weapon_famas", "weapon_mp5navy", "weapon_m3" };

new const g_szSecondaryNames[][] = { "Desert Eagle", "USP", "Glock 18" };
new const g_szSecondaryEnts[][] = { "weapon_deagle", "weapon_usp", "weapon_glock18" };

new const g_iMaxClip[31] = {
    0, 13, 0, 10, 1, 7, 1, 30, 30, 1, 30, 20, 25, 30, 35, 25, 12, 20, 10, 30, 100, 8, 30, 30, 20, 2, 7, 30, 30, 0, 50
};


public plugin_precache() {
    new sound_path[64];
    for(new s = 1; s <= NUM_SERIES; s++) {
        for(new k = 1; k <= MAX_KILLS; k++) {
            formatex(sound_path, charsmax(sound_path), "valorant/%d/kill%d.wav", s, k);
            precache_sound(sound_path);
        }
    }
    precache_sound("valorant/headshot.wav");
    precache_sound("events/tutor_msg.wav");
    
    // Precache custom player models
    precache_model("models/player/asuka/asuka.mdl");
}

public plugin_init() {
    register_plugin(PLUGIN, VERSION, AUTHOR);
    
    g_hVaultCsdm = nvault_open("csdm_settings");
    
    CleanMapBarriers();
    LoadCsdmMaps();
    LoadCustomSpawns();
    
    // Хуки событий
    RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Pre", 0);
    RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
    RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
    RegisterHam(Ham_CS_Player_ResetMaxSpeed, "player", "OnResetMaxSpeed_Post", 1);
    
    RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);
    RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Post", 1);
    
    RegisterHam(Ham_TraceAttack, "player", "OnPlayerTraceAttack_Pre", 0);
    RegisterHam(Ham_TraceAttack, "player", "OnPlayerTraceAttack_Post", 1);
    
    register_event("DeathMsg", "Event_DeathMsg", "a");
    
    g_pCvarFFA = register_cvar("csdm_ffa", "0");
    g_pCvarArmsRace = register_cvar("csdm_armsrace", "0");
    g_pCvarVisualSpawns = register_cvar("csdm_visual_spawns", "1");
    g_pCvarSpawnGlow = register_cvar("csdm_spawn_glow", "0");
    g_pCvarDamageIndicator = register_cvar("csdm_damage_indicator", "1");
    g_pCvarDmgSize = register_cvar("amx_dmg_size", "1");
    g_pCvarDmgScatter = register_cvar("amx_dmg_scatter", "1");
    g_pCvarDmgOpaque = register_cvar("amx_dmg_opaque", "1");
    g_pCvarHeadshotSound = register_cvar("csdm_hs_sound", "1");
    g_pCvarKillVolume = register_cvar("csdm_kill_volume", "100");
    g_pCvarBotDifficulty = register_cvar("csdm_bot_difficulty", "4");
    g_pCvarCustomModels = register_cvar("csdm_custom_models", "1");
    g_pCvarDeagleBuff = register_cvar("csdm_deagle_buff", "1");
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_deagle", "OnDeaglePrimaryAttack_Pre", 0);
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_deagle", "OnDeaglePrimaryAttack_Post", 1);
    
    g_pCvarShotgunBuff = register_cvar("csdm_shotgun_buff", "1");
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_m3", "OnM3PrimaryAttack_Pre", 0);
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_m3", "OnM3PrimaryAttack_Post", 1);
    
    register_clcmd("amx_csdm_dmg_set_scatter", "cmd_csdm_set_scatter");
    register_clcmd("amx_csdm_set_volume", "cmd_csdm_set_volume");
    register_clcmd("amx_csdm_add_map", "cmd_add_map");
    register_clcmd("amx_csdm_change_map", "cmd_change_map");
    register_clcmd("say /map", "cmd_change_map");
    register_clcmd("say_team /map", "cmd_change_map");
    register_clcmd("amx_csdm_reload_maps", "cmd_reload_maps");
    register_clcmd("say /csdm_reload_maps", "cmd_reload_maps");
    register_clcmd("say_team /csdm_reload_maps", "cmd_reload_maps");
    
    g_pCvarCorpsePush = register_cvar("csdm_corpse_push", "1");
    g_pCvarCorpseForce = register_cvar("csdm_corpse_force", "450");
    
    g_msgScreenFade = get_user_msgid("ScreenFade");
    register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");
    register_message(get_user_msgid("ClCorpse"), "Message_ClCorpse");
    register_message(get_user_msgid("RoundTime"), "Message_RoundTime");
    
    // Хук для снятия защиты при стрельбе
    register_forward(FM_CmdStart, "Fwd_CmdStart");
    
    // Хук для моментального удаления выброшенного оружия
    register_forward(FM_SetModel, "Fwd_SetModel_Pre", 0);
    
    // Событие для бесконечных патронов (в запасе)
    register_event("CurWeapon", "Event_CurWeapon", "be", "1=1");
    
    // Меню оружия
    register_clcmd("say /guns", "Cmd_Guns");
    register_clcmd("say_team /guns", "Cmd_Guns");
    register_clcmd("guns", "Cmd_Guns");
    register_clcmd("drop", "Cmd_Drop");
    register_clcmd("csdm_set_primary", "Cmd_SetPrimary_Ext");
    register_clcmd("csdm_set_secondary", "Cmd_SetSecondary_Ext");
    register_clcmd("csdm_set_weapons", "Cmd_SetWeapons_Ext");
    register_clcmd("csdm_toggle_gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("csdm_set_gungame", "Cmd_SetGunGame_Ext");
    register_clcmd("csdm_set_visual_spawns", "Cmd_SetVisualSpawns_Ext");
    register_clcmd("csdm_reload_spawns", "Cmd_ReloadSpawns");
    register_clcmd("amx_csdm_gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say /gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say_team /gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say /gg", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say_team /gg", "Cmd_ToggleGunGame_Ext");
    register_clcmd("csdm_bot_add", "Cmd_BotAdd_Ext");
    register_clcmd("csdm_bot_kick", "Cmd_BotKick_Ext");
    register_clcmd("csdm_bot_kickall", "Cmd_BotKickAll_Ext");
    register_clcmd("say /botadd", "Cmd_BotAdd_Ext");
    register_clcmd("say /botkick", "Cmd_BotKick_Ext");
    register_clcmd("say /botkickall", "Cmd_BotKickAll_Ext");
    
    // Настройки сервера
    register_clcmd("say /settings", "Cmd_Settings");
    register_clcmd("say_team /settings", "Cmd_Settings");
    register_clcmd("say /csdm", "Cmd_Settings");
    register_clcmd("say_team /csdm", "Cmd_Settings");
    register_clcmd("csdm_menu", "Cmd_Settings");
    register_clcmd("csdm_settings", "Cmd_Settings");
    register_clcmd("settings", "Cmd_Settings");
    
    // Команды голосования за карту
    register_clcmd("say /vote", "Cmd_SayVote");
    register_clcmd("say_team /vote", "Cmd_SayVote");
    register_clcmd("say vote", "Cmd_SayVote");
    register_clcmd("say_team vote", "Cmd_SayVote");
    register_clcmd("vote", "Cmd_SayVote");
    
    // Фикс для бесконечной смены команды (Only 1 team change is allowed)
    register_clcmd("chooseteam", "Cmd_TeamChange");
    register_clcmd("jointeam", "Cmd_TeamChange");
    register_clcmd("joinclass", "Cmd_JoinClass");
    register_clcmd("menuselect", "Cmd_JoinClass");
    register_clcmd("play", "Cmd_Play");
    register_clcmd("spawn", "Cmd_Play");
    register_clcmd("say /play", "Cmd_Play");
    register_clcmd("say /spawn", "Cmd_Play");

    // Удаление целей карты для бесконечного раунда
    set_task(1.0, "Task_CleanMap");
    
    // Запоминаем время старта карты
    g_flMapStartTime = get_gametime();
    
    // Проверка времени до конца карты для голосования
    set_task(1.0, "Task_CheckTimeleft", 999, _, _, "b");
}

public LoadSettings() {
    new szCfgDir[64], szFile[128];
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    formatex(szFile, charsmax(szFile), "%s/csdm/settings.cfg", szCfgDir);
    
    if (!file_exists(szFile)) return;
    
    new file = fopen(szFile, "rt");
    if (!file) return;
    
    new line[128], cvar[64], val[32];
    while (!feof(file)) {
        line[0] = 0;
        fgets(file, line, charsmax(line));
        trim(line);
        if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/') continue;
        
        cvar[0] = 0; val[0] = 0;
        parse(line, cvar, charsmax(cvar), val, charsmax(val));
        if (cvar[0] && val[0]) {
            set_cvar_string(cvar, val);
        }
    }
    fclose(file);
}

public plugin_cfg() {
    // Прямая загрузка сохраненных настроек
    LoadSettings();
    
    new szCfgDir[64], szFile[128];
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    formatex(szFile, charsmax(szFile), "%s/csdm/settings.cfg", szCfgDir);
    
    if (file_exists(szFile)) {
        server_cmd("exec %s", szFile);
        server_exec();
    }
    
    // Настраиваем сервер для CSDM (бесконечный раунд, FFA, отключение авто-казней)
    set_cvar_num("mp_timelimit", 10);
    set_cvar_num("mp_roundtime", 9);
    set_cvar_num("mp_freezetime", 0);
    set_cvar_num("mp_buytime", 0);
    set_cvar_num("mp_freeforall", 1);
    set_cvar_num("mp_tkpunish", 0);
    set_cvar_num("mp_autokick", 0);
    set_cvar_num("mp_autoteambalance", 0);
    set_cvar_num("mp_limitteams", 0);
    set_cvar_num("mp_round_infinite", 1);
    set_cvar_num("mp_kill_filled_spawn", 0);
    if (cvar_exists("mp_weapondrop")) set_cvar_num("mp_weapondrop", 0);
    if (cvar_exists("mp_ammodrop")) set_cvar_num("mp_ammodrop", 0);
    
    server_cmd("mp_roundtime 9");
    server_cmd("mp_timelimit 10");
    server_cmd("mp_freezetime 0");
    server_cmd("mp_buytime 0");
    server_cmd("mp_freeforall 1");
    server_cmd("mp_tkpunish 0");
    server_cmd("mp_autokick 0");
    server_cmd("mp_autoteambalance 0");
    server_cmd("mp_limitteams 0");
    server_cmd("mp_round_infinite 1");
    server_cmd("mp_kill_filled_spawn 0");
    server_cmd("mp_weapondrop 0");
    server_cmd("mp_ammodrop 0");
    server_cmd("yb_csdm_mode %d", get_pcvar_num(g_pCvarFFA) ? 2 : 1);
    server_cmd("yb_difficulty %d", get_pcvar_num(g_pCvarBotDifficulty));
    server_cmd("mp_freezetime 0");
    
    // Загрузка кастомных спавнов
    if (!g_bHasCustomSpawns) {
        LoadCustomSpawns();
    }
}

// ----------------------------------------------------
// МОДУЛЬ: Подготовка карты (Map Cleanup)
// ----------------------------------------------------
public CleanMapBarriers() {
    new szMap[32];
    get_mapname(szMap, charsmax(szMap));
    
    new bool:bIsValorant = (containi(szMap, "pearl") != -1 || containi(szMap, "breeze") != -1 || 
                           containi(szMap, "sunset") != -1 || containi(szMap, "lotus") != -1 || 
                           containi(szMap, "ascent") != -1 || containi(szMap, "fracture") != -1);
    if (!bIsValorant) return;
    
    new ent = -1;
    new countRemoved = 0;
    
    // 1. Удаляем все барьеры по targetname и target ("maviduvar", "maviduvar_4", "maviduvar_7")
    new const szTargetNames[][] = { "maviduvar", "maviduvar_4", "maviduvar_7" };
    for (new i = 0; i < sizeof(szTargetNames); i++) {
        ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "targetname", szTargetNames[i])) > 0) {
            set_pev(ent, pev_solid, SOLID_NOT);
            set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
            engfunc(EngFunc_RemoveEntity, ent);
            countRemoved++;
        }
        ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "target", szTargetNames[i])) > 0) {
            set_pev(ent, pev_solid, SOLID_NOT);
            engfunc(EngFunc_RemoveEntity, ent);
            countRemoved++;
        }
    }
    
    // 2. Удаляем синие стекла/барьеры func_breakable с rendermode 2
    ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "func_breakable")) > 0) {
        new mode = pev(ent, pev_rendermode);
        if (mode == 2) {
            set_pev(ent, pev_solid, SOLID_NOT);
            set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
            engfunc(EngFunc_RemoveEntity, ent);
            countRemoved++;
        }
    }
    
    // 3. Удаляем гигантские невидимые DRM-ловушки func_wall (размером более 1500x1500x200), в которых застревают игроки
    ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "func_wall")) > 0) {
        new Float:vSize[3];
        pev(ent, pev_size, vSize);
        if (vSize[0] == 0.0 && vSize[1] == 0.0) {
            new Float:vMins[3], Float:vMaxs[3];
            pev(ent, pev_mins, vMins);
            pev(ent, pev_maxs, vMaxs);
            vSize[0] = vMaxs[0] - vMins[0];
            vSize[1] = vMaxs[1] - vMins[1];
            vSize[2] = vMaxs[2] - vMins[2];
        }
        
        // Удаляем исключительно гигантские блоки размером на всю карту, не трогая тонкие клип-стены и полы
        if (vSize[0] > 1500.0 && vSize[1] > 1500.0 && vSize[2] > 200.0) {
            set_pev(ent, pev_solid, SOLID_NOT);
            set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
            engfunc(EngFunc_RemoveEntity, ent);
            countRemoved++;
        }
    }
    
    // 4. Специфично для de_ascent_v1: удаляем 37 невидимых trigger_push барьеров на спавнах (speed 500)
    if (containi(szMap, "ascent") != -1) {
        ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "trigger_push")) > 0) {
            new Float:speed;
            pev(ent, pev_speed, speed);
            if (speed == 500.0) {
                set_pev(ent, pev_solid, SOLID_NOT);
                engfunc(EngFunc_RemoveEntity, ent);
                countRemoved++;
            }
        }
    }
    
    server_print("[CSDM] CleanMapBarriers: Removed %d barrier/wall entities on %s!", countRemoved, szMap);
}

public Task_CleanMap() {
    new ent = -1;
    new const szRemoveEntities[][] = {
        "func_bomb_target", "info_bomb_target", "hostage_entity",
        "func_hostage_rescue", "info_hostage_rescue", "info_vip_start",
        "func_vip_safetyzone", "func_escapezone", "func_buyzone",
        "armoury_entity"
    };
    
    for (new i = 0; i < sizeof(szRemoveEntities); i++) {
        ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szRemoveEntities[i])) > 0) {
            engfunc(EngFunc_RemoveEntity, ent);
        }
    }
    
    CleanMapBarriers();
    
    // Блокируем естественное завершение раунда движком (дефолтный лимит 9 минут в CS 1.6)
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTime", 99999);
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTimeSecs", 99999);
    server_cmd("mp_freezetime 0");
    server_cmd("yb_quota_mode fill");
    server_cmd("yb_quota 9");
    
    // Гарантируем 10 минут лимита на карте даже если серверные конфиги пытались перезаписать его
    if (get_cvar_num("mp_timelimit") != 10) {
        set_cvar_num("mp_timelimit", 10);
    }

    // Принудительно выставляем игрокам таймер раунда на оставшееся время карты (10:00)
    if (get_cvar_num("mp_timelimit") > 0) {
        new timeleft = GetTimeRemaining();
        if (timeleft > 0) {
            message_begin(MSG_ALL, get_user_msgid("RoundTime"));
            write_short(timeleft);
            message_end();
        }
    }
}

// Хук сетевого сообщения RoundTime: синхронизирует HUD-таймер раунда с временем карты (10:00 -> 0:00)
public Message_RoundTime(msg_id, msg_dest, msg_entity) {
    if (get_cvar_num("mp_timelimit") > 0) {
        new timeleft = GetTimeRemaining();
        if (timeleft > 0) {
            set_msg_arg_int(1, ARG_SHORT, timeleft);
        }
    }
}

// ----------------------------------------------------
// МОДУЛЬ: Удаление выброшенного оружия
// ----------------------------------------------------
public Fwd_SetModel_Pre(ent, const model[]) {
    if (!pev_valid(ent)) return FMRES_IGNORED;
    if (!model[0]) return FMRES_IGNORED;

    if (equal(model, "models/w_weaponbox.mdl")) {
        return FMRES_IGNORED;
    }

    new classname[32];
    pev(ent, pev_classname, classname, charsmax(classname));

    if (equal(classname, "weaponbox") || equal(classname, "weapon_shield")) {
        if (containi(model, "w_backpack") == -1) {
            set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
            return FMRES_IGNORED;
        }
    }
    return FMRES_IGNORED;
}

// ----------------------------------------------------
// МОДУЛЬ: Респавн (Respawn)
// ----------------------------------------------------
public plugin_end() {
    SaveSettings();
    if (g_hVaultCsdm != INVALID_HANDLE) {
        nvault_close(g_hVaultCsdm);
        g_hVaultCsdm = INVALID_HANDLE;
    }
}

stock SaveCsdmSettings(id) {
    if (is_user_bot(id) || g_hVaultCsdm == INVALID_HANDLE) return;
    
    new szAuth[35], szKey[64], szVal[16];
    get_user_authid(id, szAuth, charsmax(szAuth));
    
    formatex(szKey, charsmax(szKey), "%s_has_wpns", szAuth);
    nvault_set(g_hVaultCsdm, szKey, g_bHasWeaponsSelected[id] ? "1" : "0");
    
    formatex(szKey, charsmax(szKey), "%s_prim", szAuth);
    num_to_str(g_iPrimarySelected[id], szVal, charsmax(szVal));
    nvault_set(g_hVaultCsdm, szKey, szVal);
    
    formatex(szKey, charsmax(szKey), "%s_sec", szAuth);
    num_to_str(g_iSecondarySelected[id], szVal, charsmax(szVal));
    nvault_set(g_hVaultCsdm, szKey, szVal);
    
    formatex(szKey, charsmax(szKey), "%s_auto", szAuth);
    nvault_set(g_hVaultCsdm, szKey, g_bAutoEquip[id] ? "1" : "0");
}

public client_putinserver(id) {
    g_bAutoEquip[id] = false;
    g_bHasWeaponsSelected[id] = false;
    g_iPrimarySelected[id] = 0;
    g_iSecondarySelected[id] = 0;
    g_iFakeTeam[id] = 0;
    g_KillCount[id] = 0;
    g_iArmsRaceWeapon[id] = -1;
    g_iArmsRaceKills[id] = 0;
    g_iArmsRaceAssignedSec[id] = -1;
    g_iArmsRaceSecLast[id] = -1;
    g_iArmsRaceSecStreak[id] = 0;
    g_bPlayerVoted[id] = false;
    g_flVoteMenuOpenTime[id] = 0.0;
    g_flMapsMenuOpenTime[id] = 0.0;
    g_iM3SavedFlags[id] = 0;
    
    if (!is_user_bot(id)) {
        // Enforce native fast weapon switch and allow custom player models (asuka)
        client_cmd(id, "hud_fastswitch 1");
        client_cmd(id, "cl_minmodels 0");
        
        // Load saved weapons and auto-equip setting from vault
        if (g_hVaultCsdm != INVALID_HANDLE) {
            new szAuth[35], szKey[64], szVal[16];
            get_user_authid(id, szAuth, charsmax(szAuth));
            
            formatex(szKey, charsmax(szKey), "%s_has_wpns", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal)) && str_to_num(szVal)) {
                g_bHasWeaponsSelected[id] = true;
                
                formatex(szKey, charsmax(szKey), "%s_prim", szAuth);
                if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                    g_iPrimarySelected[id] = clamp(str_to_num(szVal), 0, sizeof(g_szPrimaryEnts) - 1);
                }
                
                formatex(szKey, charsmax(szKey), "%s_sec", szAuth);
                if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                    g_iSecondarySelected[id] = clamp(str_to_num(szVal), 0, sizeof(g_szSecondaryEnts) - 1);
                }
                
                formatex(szKey, charsmax(szKey), "%s_auto", szAuth);
                if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                    g_bAutoEquip[id] = bool:str_to_num(szVal);
                } else {
                    g_bAutoEquip[id] = true;
                }
            }
        }
    } else {
        // Если подключился бот во время идущей игры, запускаем проверку для респавна
        set_task(0.5, "Task_CheckBotSpawn", id + 200);
    }
}

public client_disconnected(id) {
    g_KillCount[id] = 0;
    g_iArmsRaceWeapon[id] = -1;
    g_iArmsRaceKills[id] = 0;
    g_iArmsRaceAssignedSec[id] = -1;
    g_iArmsRaceSecLast[id] = -1;
    g_iArmsRaceSecStreak[id] = 0;
    g_bLastKillWasHeadshot[id] = false;
    g_bPlayerVoted[id] = false;
    g_flVoteMenuOpenTime[id] = 0.0;
    g_flMapsMenuOpenTime[id] = 0.0;
    g_iM3SavedFlags[id] = 0;
    for (new i = 1; i <= 32; i++) {
        g_iDamageDealtLife[id][i] = 0;
        g_iHitsDealtLife[id][i] = 0;
        g_iDamageDealtLife[i][id] = 0;
        g_iHitsDealtLife[i][id] = 0;
    }
    g_flPreDamageHealth[id] = 0.0;
    remove_task(id);
    remove_task(id + 100);
    remove_task(id + 200);
    remove_task(id + TASK_VOTE_REOPEN);
}

public Message_ClCorpse(msg_id, msg_dest, msg_entity) {
    // Полностью блокируем создание статичных клиентских трупов движка (ClCorpse).
    // На CSDM они вызывают критический баг стоячих "призрачных" моделей на точках спавна,
    // застревающих ногами в полу, и загромождают карту при бесконечном респавне.
    return PLUGIN_HANDLED;
}

public Task_CheckBotSpawn(taskid) {
    new id = taskid - 200;
    if (!is_user_connected(id) || is_user_alive(id)) return;
    
    new CsTeams:team = cs_get_user_team(id);
    if (team != CS_TEAM_T && team != CS_TEAM_CT) {
        // Бот застрял в наблюдателях или не определился — принудительно распределяем в команду
        new tCount = 0, ctCount = 0;
        for (new i = 1; i <= get_maxplayers(); i++) {
            if (is_user_connected(i) && i != id) {
                new CsTeams:t = cs_get_user_team(i);
                if (t == CS_TEAM_T) tCount++;
                else if (t == CS_TEAM_CT) ctCount++;
            }
        }
        team = (tCount <= ctCount) ? CS_TEAM_T : CS_TEAM_CT;
        cs_set_user_team(id, team);
        cs_set_user_model(id, (team == CS_TEAM_T) ? "leet" : "gsg9");
    }
    
    // Снимаем блокировку команды и сбрасываем стейт присоединения
    set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
    set_pdata_int(id, 121, 0, EXTRA_OFFSET);
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
    
    ExecuteHamB(Ham_CS_RoundRespawn, id);
    DoCustomSpawn(id);
}

public Message_TeamInfo(msg_id, msg_dest, msg_entity) {
    new id = get_msg_arg_int(1);
    if (!is_user_connected(id) || is_user_alive(id)) return PLUGIN_CONTINUE;
    
    new szTeam[16];
    get_msg_arg_string(2, szTeam, charsmax(szTeam));
    
    if ((szTeam[0] == 'T' || szTeam[0] == 'C') && !task_exists(id)) {
        if (is_user_bot(id) || get_pdata_int(id, 121, EXTRA_OFFSET) == 0) {
            set_task(0.6, "Task_Respawn", id);
        }
    }
    return PLUGIN_CONTINUE;
}

public OnPlayerKilled_Pre(victim, attacker, shouldgib) {
    if (g_iFakeTeam[victim]) {
        set_pdata_int(victim, OFFSET_TEAM, g_iFakeTeam[victim], EXTRA_OFFSET);
        g_iFakeTeam[victim] = 0;
    }
}

public OnPlayerKilled_Post(victim, attacker, shouldgib) {
    if (is_user_connected(victim)) {
        // Запускаем таймер респавна
        set_task(RESPAWN_DELAY, "Task_Respawn", victim);
    }
    
    // Примечание: физический отлёт PushCorpse вызывается в Event_DeathMsg с точным определением headshot
    
    // Примечание: В ReHLDS / ReGameDLL (с mp_freeforall 1) и благодаря переключению fake_team в OnPlayerTakeDamage_Pre,
    // движок уже корректно начисляет ровно +1 фраг за каждое убийство (включая тиммейтов в FFA).
    // Старый костыль CSDM 'set_user_frags(+2)' удален, так как он ошибочно превращал 1 килл в 3 килла.
}

public Task_Respawn(id) {
    if (g_bMapChanging) return;
    
    if (is_user_connected(id) && !is_user_alive(id)) {
        new CsTeams:team = cs_get_user_team(id);
        if (team == CS_TEAM_T || team == CS_TEAM_CT) {
            // Очищаем флаг блокировки смены команды и устанавливаем состояние JOINED
            set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
            set_pdata_int(id, 121, 0, EXTRA_OFFSET);
            
            // Сбрасываем скорость, чтобы игрок не скользил от предыдущей физики отлёта трупа
            set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
            
            ExecuteHamB(Ham_CS_RoundRespawn, id);
        }
    }
}

// ----------------------------------------------------
// МОДУЛЬ: Гонка вооружений (Arms Race)
// ----------------------------------------------------
public Cmd_Drop(id) {
    if (get_pcvar_num(g_pCvarArmsRace)) {
        return PLUGIN_HANDLED;
    }
    return PLUGIN_CONTINUE;
}

stock RollArmsRaceWeapon(id, prevIndex = -1) {
    new bool:isBot = bool:is_user_bot(id);
    new totalWeight = 0;
    
    for (new i = 0; i < NUM_ARMS_RACE_WEAPONS; i++) {
        if (isBot && !g_ArmsRaceWeapons[i][AR_BOT_ALLOWED])
            continue;
        if (i == prevIndex)
            continue;
        
        totalWeight += g_ArmsRaceWeapons[i][AR_WEIGHT_HUMAN];
    }
    
    if (totalWeight <= 0) {
        for (new i = 0; i < NUM_ARMS_RACE_WEAPONS; i++) {
            if (isBot && !g_ArmsRaceWeapons[i][AR_BOT_ALLOWED])
                continue;
            return i;
        }
        return 0;
    }
    
    new randWeight = random_num(1, totalWeight);
    new currentWeight = 0;
    
    for (new i = 0; i < NUM_ARMS_RACE_WEAPONS; i++) {
        if (isBot && !g_ArmsRaceWeapons[i][AR_BOT_ALLOWED])
            continue;
        if (i == prevIndex)
            continue;
        
        currentWeight += g_ArmsRaceWeapons[i][AR_WEIGHT_HUMAN];
        if (randWeight <= currentWeight) {
            return i;
        }
    }
    
    return 0;
}

stock RollArmsRaceSecondary(id) {
    new numSec = sizeof(g_szSecondaryEnts);
    new candidate;
    
    // Если один и тот же пистолет выпал уже 2 раза подряд, исключаем его (повтор максимум 2 раза подряд)
    if (g_iArmsRaceSecStreak[id] >= 2 && g_iArmsRaceSecLast[id] >= 0 && g_iArmsRaceSecLast[id] < numSec) {
        new available[3], count = 0;
        for (new i = 0; i < numSec; i++) {
            if (i != g_iArmsRaceSecLast[id]) {
                available[count++] = i;
            }
        }
        candidate = available[random_num(0, count - 1)];
    } else {
        candidate = random_num(0, numSec - 1);
    }
    
    if (candidate == g_iArmsRaceSecLast[id]) {
        g_iArmsRaceSecStreak[id]++;
    } else {
        g_iArmsRaceSecLast[id] = candidate;
        g_iArmsRaceSecStreak[id] = 1;
    }
    
    g_iArmsRaceAssignedSec[id] = candidate;
    return candidate;
}

stock ShowArmsRaceStatus(id, bool:isNewWeapon = false) {
    if (!is_user_alive(id) || is_user_bot(id)) return;
    
    new wIdx = g_iArmsRaceWeapon[id];
    if (wIdx < 0 || wIdx >= NUM_ARMS_RACE_WEAPONS) return;
    
    new reqKills = g_ArmsRaceWeapons[wIdx][AR_REQ_KILLS];
    new kills = g_iArmsRaceKills[id];
    new type = g_ArmsRaceWeapons[wIdx][AR_TYPE];
    
    if (isNewWeapon) {
        if (type == AR_TYPE_PRIMARY && g_iArmsRaceAssignedSec[id] >= 0 && g_iArmsRaceAssignedSec[id] < sizeof(g_szSecondaryNames)) {
            new sIdx = g_iArmsRaceAssignedSec[id];
            set_hudmessage(0, 255, 120, -1.0, 0.80, 1, 0.05, 3.0, 0.1, 0.2, -1);
            show_hudmessage(id, "[ARMS RACE]^nNew Weapon: %s + %s^nRequired Kills: %d", g_ArmsRaceWeapons[wIdx][AR_NAME], g_szSecondaryNames[sIdx], reqKills);
            client_print(id, print_chat, "[CSDM] Новое оружие: %s + %s! Нужно убийств: %d", g_ArmsRaceWeapons[wIdx][AR_NAME], g_szSecondaryNames[sIdx], reqKills);
        } else {
            set_hudmessage(0, 255, 120, -1.0, 0.80, 1, 0.05, 3.0, 0.1, 0.2, -1);
            show_hudmessage(id, "[ARMS RACE]^nNew Weapon: %s^nRequired Kills: %d", g_ArmsRaceWeapons[wIdx][AR_NAME], reqKills);
            client_print(id, print_chat, "[CSDM] Новое оружие: %s! Нужно убийств: %d", g_ArmsRaceWeapons[wIdx][AR_NAME], reqKills);
        }
        client_cmd(id, "spk events/tutor_msg.wav");
    } else {
        if (type == AR_TYPE_PRIMARY && g_iArmsRaceAssignedSec[id] >= 0 && g_iArmsRaceAssignedSec[id] < sizeof(g_szSecondaryNames)) {
            new sIdx = g_iArmsRaceAssignedSec[id];
            set_hudmessage(0, 200, 255, -1.0, 0.80, 0, 0.0, 2.5, 0.1, 0.2, -1);
            show_hudmessage(id, "[ARMS RACE]^n%s + %s [%d/%d]", g_ArmsRaceWeapons[wIdx][AR_NAME], g_szSecondaryNames[sIdx], kills, reqKills);
        } else {
            set_hudmessage(0, 200, 255, -1.0, 0.80, 0, 0.0, 2.5, 0.1, 0.2, -1);
            show_hudmessage(id, "[ARMS RACE]^n%s [%d/%d]", g_ArmsRaceWeapons[wIdx][AR_NAME], kills, reqKills);
        }
    }
}

stock EquipArmsRaceWeapon(id, bool:preserveArmor = false) {
    if (!is_user_alive(id)) return;
    
    new wpnIdx = g_iArmsRaceWeapon[id];
    if (wpnIdx < 0 || wpnIdx >= NUM_ARMS_RACE_WEAPONS) {
        wpnIdx = RollArmsRaceWeapon(id, -1);
        g_iArmsRaceWeapon[id] = wpnIdx;
        g_iArmsRaceKills[id] = 0;
        if (g_ArmsRaceWeapons[wpnIdx][AR_TYPE] == AR_TYPE_PRIMARY) {
            RollArmsRaceSecondary(id);
        }
    }
    
    new curArmor = get_user_armor(id);
    new CsArmorType:armorType;
    cs_get_user_armor(id, armorType);
    
    strip_user_weapons(id);
    give_item(id, "weapon_knife");
    give_item(id, "item_assaultsuit");
    
    if (preserveArmor && curArmor > 0) {
        cs_set_user_armor(id, curArmor, armorType);
    }
    
    new type = g_ArmsRaceWeapons[wpnIdx][AR_TYPE];
    new szEnt[32];
    copy(szEnt, charsmax(szEnt), g_ArmsRaceWeapons[wpnIdx][AR_ENT]);
    
    if (type == AR_TYPE_PRIMARY) {
        give_item(id, szEnt);
        new wpnId = get_weaponid(szEnt);
        if (wpnId) cs_set_user_bpammo(id, wpnId, 200);
        
        new sIdx = g_iArmsRaceAssignedSec[id];
        if (sIdx < 0 || sIdx >= sizeof(g_szSecondaryEnts)) {
            sIdx = RollArmsRaceSecondary(id);
        }
        give_item(id, g_szSecondaryEnts[sIdx]);
        new secId = get_weaponid(g_szSecondaryEnts[sIdx]);
        if (secId) cs_set_user_bpammo(id, secId, 200);
        
        if (!is_user_bot(id)) {
            client_cmd(id, "%s", szEnt);
        }
        engclient_cmd(id, szEnt);
    }
    else if (type == AR_TYPE_PISTOL) {
        give_item(id, szEnt);
        new wpnId = get_weaponid(szEnt);
        if (wpnId) cs_set_user_bpammo(id, wpnId, 200);
        
        if (!is_user_bot(id)) {
            client_cmd(id, "%s", szEnt);
        }
        engclient_cmd(id, szEnt);
    }
    else if (type == AR_TYPE_KNIFE) {
        if (!is_user_bot(id)) {
            client_cmd(id, "weapon_knife");
        }
        engclient_cmd(id, "weapon_knife");
    }
}

public OnPlayerSpawn_Post(id) {
    if (!is_user_alive(id)) return;
    
    // Снимаем блокировку передвижения ReGameDLL даже при отсутствии ботов в раунде
    set_pev(id, pev_maxspeed, 250.0);
    if (pev(id, pev_flags) & FL_FROZEN) {
        set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FROZEN);
    }
    
    // Reset combat damage stats for this life
    for (new i = 1; i <= 32; i++) {
        g_iDamageDealtLife[id][i] = 0;
        g_iHitsDealtLife[id][i] = 0;
        g_iDamageDealtLife[i][id] = 0;
        g_iHitsDealtLife[i][id] = 0;
    }
    g_flPreDamageHealth[id] = 100.0;
    
    // Pick series for valorant kill sound (cycle sequentially)
    g_PlayerSeries[id]++;
    if (g_PlayerSeries[id] > NUM_SERIES) {
        g_PlayerSeries[id] = 1;
    }
    
    // Синхронизация HUD-таймера раунда с временем карты при спавне
    if (!is_user_bot(id) && get_cvar_num("mp_timelimit") > 0) {
        new timeleft = GetTimeRemaining();
        if (timeleft > 0) {
            message_begin(MSG_ONE_UNRELIABLE, get_user_msgid("RoundTime"), _, id);
            write_short(timeleft);
            message_end();
        }
    }
    
    // 1. Телепортация на кастомный спавн
    DoCustomSpawn(id);
    
    // 2. Защита при спавне
    GiveProtection(id);
    
    // 3. Выдача оружия
    strip_user_weapons(id);
    give_item(id, "weapon_knife");
    give_item(id, "item_assaultsuit"); // Броня и шлем
    
    // 4. Ограничение моделей: боты получают фиксированные легкие модели (gsg9/leet), игроки — asuka
    if (is_user_bot(id)) {
        cs_set_user_model(id, (cs_get_user_team(id) == CS_TEAM_CT) ? "gsg9" : "leet");
    } else if (get_pcvar_num(g_pCvarCustomModels)) {
        cs_set_user_model(id, "asuka");
    } else {
        cs_reset_user_model(id);
    }
    
    // Логика выдачи оружия
    if (get_pcvar_num(g_pCvarArmsRace)) {
        if (g_iArmsRaceWeapon[id] < 0 || g_iArmsRaceWeapon[id] >= NUM_ARMS_RACE_WEAPONS) {
            g_iArmsRaceWeapon[id] = RollArmsRaceWeapon(id, -1);
            g_iArmsRaceKills[id] = 0;
            if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[id]][AR_TYPE] == AR_TYPE_PRIMARY) {
                RollArmsRaceSecondary(id);
            }
        }
        EquipArmsRaceWeapon(id, false);
        ShowArmsRaceStatus(id, false);
        
        if (g_bVoteActive && !g_bPlayerVoted[id] && !is_user_bot(id)) {
            remove_task(id + TASK_VOTE_REOPEN);
            set_task(0.8, "Task_ShowVoteToPlayer", id + TASK_VOTE_REOPEN);
        }
    } else {
        if (is_user_bot(id)) {
            // Ботам выдаем случайное оружие без снайперок и дробовика (AWP=2, Scout=3, M3=6)
            new pIdx;
            do {
                pIdx = random_num(0, sizeof(g_szPrimaryEnts) - 1);
            } while (pIdx == 2 || pIdx == 3 || pIdx == 6);
            
            g_iPrimarySelected[id] = pIdx;
            g_iSecondarySelected[id] = random_num(0, sizeof(g_szSecondaryEnts) - 1);
            EquipPlayer(id);
        } else if (g_bAutoEquip[id]) {
            EquipPlayer(id);
        } else if (g_bHasWeaponsSelected[id]) {
            EquipPlayer(id);
            ShowEquipMenu(id);
        } else {
            ShowPrimaryMenu(id);
        }
    }
}

public OnResetMaxSpeed_Post(id) {
    if (is_user_alive(id)) {
        if (pev(id, pev_maxspeed) <= 1.0) {
            set_pev(id, pev_maxspeed, 250.0);
        }
        if (pev(id, pev_flags) & FL_FROZEN) {
            set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FROZEN);
        }
    }
}

// Событие обновления оружия у игрока (стрельба, смена оружия)
public Event_CurWeapon(id) {
    if (!is_user_alive(id)) return;
    
    new weapon = read_data(2);
    // Игнорируем гранаты, нож и бомбу
    if (weapon != CSW_KNIFE && weapon != CSW_HEGRENADE && weapon != CSW_FLASHBANG && weapon != CSW_SMOKEGRENADE && weapon != CSW_C4) {
        // Устанавливаем 200 патронов в запас (этого хватит для бесконечной перезарядки)
        cs_set_user_bpammo(id, weapon, 200);
    }
}

// ----------------------------------------------------
// МОДУЛЬ: Защита при спавне (Spawn Protection)
// ----------------------------------------------------
public GiveProtection(id) {
    g_bProtected[id] = true;
    set_pev(id, pev_takedamage, DAMAGE_NO);
    
    // Свечение взависимости от команды (по умолчанию выключено через csdm_spawn_glow 0 во избежание 2-проходного рендера GlowShell)
    if (get_pcvar_num(g_pCvarSpawnGlow) > 0) {
        new CsTeams:team = cs_get_user_team(id);
        if (team == CS_TEAM_CT) {
            set_user_rendering(id, kRenderFxGlowShell, 0, 0, 255, kRenderNormal, 20); // Синий
        } else {
            set_user_rendering(id, kRenderFxGlowShell, 255, 0, 0, kRenderNormal, 20); // Красный
        }
    }
    
    remove_task(id + 100);
    set_task(PROTECTION_TIME, "Task_RemoveProtection", id + 100);
}

public Task_RemoveProtection(taskid) {
    new id = taskid - 100;
    RemoveProtection(id);
}

public RemoveProtection(id) {
    if (is_user_connected(id) && g_bProtected[id]) {
        g_bProtected[id] = false;
        set_pev(id, pev_takedamage, DAMAGE_AIM);
        set_user_rendering(id, kRenderFxNone, 0, 0, 0, kRenderNormal, 0); // Снимаем свечение
    }
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits) {
    // Если жертва под защитой, блокируем урон
    if (g_bProtected[victim]) {
        return HAM_SUPERCEDE;
    }
    
    if (get_pcvar_num(g_pCvarFFA)) {
        if (is_user_connected(attacker) && victim != attacker) {
            if (cs_get_user_team(victim) == cs_get_user_team(attacker)) {
                g_iFakeTeam[victim] = get_pdata_int(victim, OFFSET_TEAM, EXTRA_OFFSET);
                new fake_team = (g_iFakeTeam[victim] == 1) ? 2 : 1;
                set_pdata_int(victim, OFFSET_TEAM, fake_team, EXTRA_OFFSET);
            }
        }
    } else {
        if (is_user_connected(attacker) && victim != attacker) {
            if (cs_get_user_team(victim) == cs_get_user_team(attacker)) {
                return HAM_SUPERCEDE;
            }
        }
    }
    
    if (1 <= victim <= 32 && is_user_alive(victim)) {
        pev(victim, pev_health, g_flPreDamageHealth[victim]);
    }
    
    return HAM_IGNORED;
}

public OnPlayerTakeDamage_Post(victim, inflictor, attacker, Float:damage, damagebits) {
    if (g_iFakeTeam[victim]) {
        set_pdata_int(victim, OFFSET_TEAM, g_iFakeTeam[victim], EXTRA_OFFSET);
        g_iFakeTeam[victim] = 0;
    }
    
    // Смертельный удар фиксируется сразу в Event_DeathMsg (до завершения TakeDamage).
    // Поэтому здесь обрабатываем только несмертельные попадания:
    if (!is_user_alive(victim)) {
        return;
    }
    
    if (1 <= attacker <= 32 && 1 <= victim <= 32 && attacker != victim && is_user_connected(attacker)) {
        new Float:flPostHealth;
        pev(victim, pev_health, flPostHealth);
        new Float:flHpLost = g_flPreDamageHealth[victim] - flPostHealth;
        new iDmg = floatround(flHpLost);
        if (iDmg > 0) {
            g_iDamageDealtLife[attacker][victim] += iDmg;
            g_iHitsDealtLife[attacker][victim]++;
        }
        g_flPreDamageHealth[victim] = flPostHealth;
    }
    
    if (get_pcvar_num(g_pCvarDamageIndicator)) {
        // Урон теперь отрисовывается внутри custom_fog.sma
        // через хук Ham_TakeDamage и чтение квара csdm_damage_indicator,
        // чтобы не конфликтовать с HUD-фреймами от WH.
    }
}

public OnPlayerTraceAttack_Pre(victim, attacker, Float:damage, Float:direction[3], tracehandle, damagebits) {
    if (get_pcvar_num(g_pCvarShotgunBuff) && is_user_alive(attacker) && is_user_alive(victim) && victim != attacker) {
        if ((damagebits & DMG_BULLET) && get_user_weapon(attacker) == CSW_M3) {
            new Float:vAttacker[3], Float:vVictim[3];
            pev(attacker, pev_origin, vAttacker);
            pev(victim, pev_origin, vVictim);
            new Float:dist = get_distance_f(vAttacker, vVictim);
            
            // На дистанции до 450 юнитов (~11 метров): +28% к базовому урону дробинки (20.0 -> 25.6),
            // что при 8 дробинках дает 102.4 урона по броне (надежный ваншот в упор в тело).
            // От 450 до 750 юнитов (11-18 метров): плавное снижение бонуса до стандартного урона.
            // Свыше 750 юнитов: чистый стандартный урон CS 1.6 (без бонуса).
            if (dist < 450.0) {
                damage *= 1.28;
                SetHamParamFloat(3, damage);
            } else if (dist < 750.0) {
                new Float:mult = 1.0 + 0.28 * ((750.0 - dist) / 300.0);
                damage *= mult;
                SetHamParamFloat(3, damage);
            }
        }
    }
    
    if (get_pcvar_num(g_pCvarFFA)) {
        if (is_user_connected(attacker) && victim != attacker) {
            if (cs_get_user_team(victim) == cs_get_user_team(attacker)) {
                g_iFakeTeam[victim] = get_pdata_int(victim, OFFSET_TEAM, EXTRA_OFFSET);
                new fake_team = (g_iFakeTeam[victim] == 1) ? 2 : 1;
                set_pdata_int(victim, OFFSET_TEAM, fake_team, EXTRA_OFFSET);
            }
        }
    } else {
        if (is_user_connected(attacker) && victim != attacker) {
            if (cs_get_user_team(victim) == cs_get_user_team(attacker)) {
                return HAM_SUPERCEDE;
            }
        }
    }
    return HAM_IGNORED;
}

public OnPlayerTraceAttack_Post(victim, attacker, Float:damage, Float:direction[3], tracehandle, damagebits) {
    if (g_iFakeTeam[victim]) {
        set_pdata_int(victim, OFFSET_TEAM, g_iFakeTeam[victim], EXTRA_OFFSET);
        g_iFakeTeam[victim] = 0;
    }
}

public Fwd_CmdStart(id, uc_handle, seed) {
    if (!is_user_alive(id) || !g_bProtected[id]) return FMRES_IGNORED;
    
    new button = get_uc(uc_handle, UC_Buttons);
    if (button & IN_ATTACK || button & IN_ATTACK2) {
        // Снимаем защиту, если игрок начал стрелять
        RemoveProtection(id);
    }
    
    return FMRES_IGNORED;
}

// ----------------------------------------------------
// МОДУЛЬ: Смена команды
// ----------------------------------------------------
public Cmd_TeamChange(id) {
    if (is_user_connected(id)) {
        new arg[16];
        read_argv(1, arg, charsmax(arg));
        new teamNum = str_to_num(arg);
        if (teamNum == 1 || equali(arg, "1") || equali(arg, "terrorist") || equali(arg, "t")) {
            set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
            cs_set_user_team(id, CS_TEAM_T);
            cs_set_user_model(id, is_user_bot(id) ? "leet" : "terror");
            teamNum = 1;
        } else if (teamNum == 2 || equali(arg, "2") || equali(arg, "ct")) {
            set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
            cs_set_user_team(id, CS_TEAM_CT);
            cs_set_user_model(id, is_user_bot(id) ? "gsg9" : "urban");
            teamNum = 2;
        } else if (teamNum == 5 || equali(arg, "5") || equali(arg, "auto")) {
            set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
            new CsTeams:t = (random_num(0, 1) == 0) ? CS_TEAM_T : CS_TEAM_CT;
            cs_set_user_team(id, t);
            cs_set_user_model(id, (t == CS_TEAM_T) ? (is_user_bot(id) ? "leet" : "terror") : (is_user_bot(id) ? "gsg9" : "urban"));
            teamNum = 5;
        }
        if (teamNum > 0 && !is_user_alive(id)) {
            set_task(0.2, "Task_Respawn", id);
        }
    }
    return PLUGIN_CONTINUE;
}

public Cmd_Play(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    new CsTeams:team = cs_get_user_team(id);
    if (team != CS_TEAM_T && team != CS_TEAM_CT) {
        new tCount = 0, ctCount = 0;
        for (new i = 1; i <= get_maxplayers(); i++) {
            if (is_user_connected(i)) {
                new CsTeams:t = cs_get_user_team(i);
                if (t == CS_TEAM_T) tCount++;
                else if (t == CS_TEAM_CT) ctCount++;
            }
        }
        team = (tCount <= ctCount) ? CS_TEAM_T : CS_TEAM_CT;
        cs_set_user_team(id, team);
    }
    cs_set_user_model(id, (team == CS_TEAM_T) ? "terror" : "urban");
    set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
    set_pdata_int(id, 121, 0, EXTRA_OFFSET);
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
    ExecuteHamB(Ham_CS_RoundRespawn, id);
    DoCustomSpawn(id);
    console_print(id, "[CSDM] Spawned in team %s!", (team == CS_TEAM_T) ? "Terrorist" : "Counter-Terrorist");
    client_print(id, print_chat, "[CSDM] Spawned in team %s!", (team == CS_TEAM_T) ? "Terrorist" : "Counter-Terrorist");
    return PLUGIN_HANDLED;
}

public Cmd_JoinClass(id) {
    if (is_user_connected(id) && !is_user_alive(id)) {
        // Запускаем респавн с небольшой задержкой, чтобы движок успел перевести игрока в команду
        set_task(0.5, "Task_Respawn", id);
    }
    return PLUGIN_CONTINUE;
}

// ----------------------------------------------------
// МОДУЛЬ: Меню Оружия (Weapon System)
// ----------------------------------------------------
public Cmd_Settings(id) {
    if (is_user_connected(id)) {
        ShowSettingsMenu(id);
    }
    return PLUGIN_HANDLED;
}

public ShowArmsRaceMenu(id) {
    new menu = menu_create("\yCSDM: Гонка вооружений", "ArmsRaceMenu_Handler");
    
    new szItem[128];
    new wIdx = g_iArmsRaceWeapon[id];
    if (wIdx >= 0 && wIdx < NUM_ARMS_RACE_WEAPONS) {
        new type = g_ArmsRaceWeapons[wIdx][AR_TYPE];
        if (type == AR_TYPE_PRIMARY && g_iArmsRaceAssignedSec[id] >= 0 && g_iArmsRaceAssignedSec[id] < sizeof(g_szSecondaryNames)) {
            new sIdx = g_iArmsRaceAssignedSec[id];
            formatex(szItem, charsmax(szItem), "Оружие: \y%s + %s \d[%d/%d]\w",
                g_ArmsRaceWeapons[wIdx][AR_NAME],
                g_szSecondaryNames[sIdx],
                g_iArmsRaceKills[id],
                g_ArmsRaceWeapons[wIdx][AR_REQ_KILLS]);
        } else {
            formatex(szItem, charsmax(szItem), "Оружие: \y%s \d[%d/%d]\w",
                g_ArmsRaceWeapons[wIdx][AR_NAME],
                g_iArmsRaceKills[id],
                g_ArmsRaceWeapons[wIdx][AR_REQ_KILLS]);
        }
    } else {
        copy(szItem, charsmax(szItem), "Режим: \yГонка вооружений активна\w");
    }
    menu_additem(menu, szItem, "1");
    menu_additem(menu, "\rНастройки сервера \d(отключить/настроить)\w", "2");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public ArmsRaceMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64], access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    
    if (key == 1) {
        client_print(id, print_chat, "[CSDM] В режиме 'Гонка вооружений' оружие повышается автоматически за фраги!");
        ShowArmsRaceStatus(id, false);
    } else if (key == 2) {
        menu_destroy(menu);
        ShowSettingsMenu(id);
        return PLUGIN_HANDLED;
    }
    
    menu_destroy(menu);
    return PLUGIN_HANDLED;
}

public Cmd_Guns(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    
    if (get_pcvar_num(g_pCvarArmsRace)) {
        ShowArmsRaceMenu(id);
        return PLUGIN_HANDLED;
    }
    
    g_bAutoEquip[id] = false;
    if (g_bHasWeaponsSelected[id]) {
        ShowEquipMenu(id);
    } else {
        ShowPrimaryMenu(id);
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetPrimary_Ext(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    if (get_pcvar_num(g_pCvarArmsRace)) {
        client_print(id, print_chat, "[CSDM] Выбор оружия недоступен в режиме 'Гонка вооружений'");
        return PLUGIN_HANDLED;
    }
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new p = str_to_num(arg);
    if (p >= 0 && p < sizeof(g_szPrimaryEnts)) {
        g_iPrimarySelected[id] = p;
        g_bHasWeaponsSelected[id] = true;
        g_bAutoEquip[id] = true;
        SaveCsdmSettings(id);
        if (is_user_alive(id)) {
            EquipPlayerAfterSelect(id, true, false);
        }
        client_print(id, print_chat, "[CSDM] Выбрано основное оружие: %s", g_szPrimaryNames[p]);
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetSecondary_Ext(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    if (get_pcvar_num(g_pCvarArmsRace)) {
        client_print(id, print_chat, "[CSDM] Выбор оружия недоступен в режиме 'Гонка вооружений'");
        return PLUGIN_HANDLED;
    }
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new s = str_to_num(arg);
    if (s >= 0 && s < sizeof(g_szSecondaryEnts)) {
        g_iSecondarySelected[id] = s;
        g_bHasWeaponsSelected[id] = true;
        g_bAutoEquip[id] = true;
        SaveCsdmSettings(id);
        if (is_user_alive(id)) {
            EquipPlayerAfterSelect(id, false, true);
        }
        client_print(id, print_chat, "[CSDM] Выбран пистолет: %s", g_szSecondaryNames[s]);
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetWeapons_Ext(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    if (get_pcvar_num(g_pCvarArmsRace)) {
        client_print(id, print_chat, "[CSDM] Выбор оружия недоступен в режиме 'Гонка вооружений'");
        return PLUGIN_HANDLED;
    }
    new arg1[8], arg2[8];
    read_argv(1, arg1, charsmax(arg1));
    read_argv(2, arg2, charsmax(arg2));
    new p = str_to_num(arg1);
    new s = str_to_num(arg2);
    new bool:valid = false;
    if (strlen(arg1) > 0 && p >= 0 && p < sizeof(g_szPrimaryEnts)) {
        g_iPrimarySelected[id] = p;
        valid = true;
    }
    if (strlen(arg2) > 0 && s >= 0 && s < sizeof(g_szSecondaryEnts)) {
        g_iSecondarySelected[id] = s;
        valid = true;
    }
    if (valid) {
        g_bHasWeaponsSelected[id] = true;
        g_bAutoEquip[id] = true;
        SaveCsdmSettings(id);
        if (is_user_alive(id)) {
            EquipPlayerAfterSelect(id, true, false);
        }
        client_print(id, print_chat, "[CSDM] Оружие выбрано: %s + %s", g_szPrimaryNames[g_iPrimarySelected[id]], g_szSecondaryNames[g_iSecondarySelected[id]]);
    }
    return PLUGIN_HANDLED;
}

stock SetArmsRaceMode(bAR, bool:bForce = false) {
    new curMode = get_pcvar_num(g_pCvarArmsRace);
    if (!bForce && bAR == curMode) {
        SaveSettings();
        return;
    }
    
    set_pcvar_num(g_pCvarArmsRace, bAR);
    SaveSettings();
    client_print(0, print_chat, "[CSDM] Режим Gun Game (Гонка вооружений) %s!", bAR ? "ВКЛЮЧЕН" : "ВЫКЛЮЧЕН");
    
    for (new i = 1; i <= get_maxplayers(); i++) {
        if (is_user_alive(i)) {
            if (bAR) {
                g_iArmsRaceWeapon[i] = RollArmsRaceWeapon(i, -1);
                g_iArmsRaceKills[i] = 0;
                if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[i]][AR_TYPE] == AR_TYPE_PRIMARY) {
                    RollArmsRaceSecondary(i);
                }
                EquipArmsRaceWeapon(i, true);
                ShowArmsRaceStatus(i, true);
            } else {
                if (is_user_bot(i)) {
                    new pIdx;
                    do {
                        pIdx = random_num(0, sizeof(g_szPrimaryEnts) - 1);
                    } while (pIdx == 2 || pIdx == 3 || pIdx == 6);
                    g_iPrimarySelected[i] = pIdx;
                    g_iSecondarySelected[i] = random_num(0, sizeof(g_szSecondaryEnts) - 1);
                    EquipPlayer(i);
                } else {
                    EquipPlayer(i);
                }
            }
        }
    }
}

public Cmd_ToggleGunGame_Ext(id) {
    new bAR = !get_pcvar_num(g_pCvarArmsRace);
    SetArmsRaceMode(bAR, true);
    return PLUGIN_HANDLED;
}

public Cmd_SetVisualSpawns_Ext(id) {
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new val = str_to_num(arg);
    set_pcvar_num(g_pCvarVisualSpawns, val);
    return PLUGIN_HANDLED;
}

public Cmd_SetGunGame_Ext(id) {
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new bAR = str_to_num(arg);
    SetArmsRaceMode(bAR, false);
    return PLUGIN_HANDLED;
}

public Cmd_BotAdd_Ext(id) {
    server_cmd("yb add^n");
    server_cmd("bot_add^n");
    client_print(id, print_chat, "[CSDM] Добавлен бот");
    return PLUGIN_HANDLED;
}

public Cmd_BotKick_Ext(id) {
    server_cmd("yb kick^n");
    server_cmd("bot_kick^n");
    client_print(id, print_chat, "[CSDM] Убран бот");
    return PLUGIN_HANDLED;
}

public Cmd_BotKickAll_Ext(id) {
    server_cmd("yb kickall^n");
    server_cmd("bot_kickall^n");
    client_print(id, print_chat, "[CSDM] Все боты убраны");
    return PLUGIN_HANDLED;
}

stock EquipPlayerAfterSelect(id, bool:switchPrimary, bool:switchSecondary) {
    if (!is_user_alive(id)) return;
    new curArmor = get_user_armor(id);
    new CsArmorType:armorType;
    cs_get_user_armor(id, armorType);
    
    strip_user_weapons(id);
    give_item(id, "weapon_knife");
    give_item(id, "item_assaultsuit");
    if (curArmor > 0) cs_set_user_armor(id, curArmor, armorType);
    
    EquipPlayer(id);
    if (switchPrimary) {
        engclient_cmd(id, g_szPrimaryEnts[g_iPrimarySelected[id]]);
    } else if (switchSecondary) {
        engclient_cmd(id, g_szSecondaryEnts[g_iSecondarySelected[id]]);
    }
}

public ShowEquipMenu(id) {
    new menu = menu_create("\yCSDM: Экипировка", "EquipMenu_Handler");
    
    menu_additem(menu, "Предыдущий выбор", "1");
    menu_additem(menu, "Больше не спрашивать \d(Авто)\w", "2");
    menu_additem(menu, "Новый выбор оружия", "3");
    
    menu_additem(menu, "\rНастройки сервера", "4");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0, 15);
}

public EquipMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT || item == MENU_TIMEOUT) {
        menu_destroy(menu);
        if (is_user_alive(id) && g_bVoteActive && !g_bPlayerVoted[id] && !is_user_bot(id)) {
            remove_task(id + TASK_VOTE_REOPEN);
            set_task(0.8, "Task_ShowVoteToPlayer", id + TASK_VOTE_REOPEN);
        }
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64];
    new access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    
    if (key == 1) {
        if (is_user_alive(id)) EquipPlayer(id);
        SaveCsdmSettings(id);
    } else if (key == 2) {
        g_bAutoEquip[id] = true;
        if (is_user_alive(id)) EquipPlayer(id);
        SaveCsdmSettings(id);
        client_print(id, print_chat, "[CSDM] Авто-экипировка сохранена. Напишите /guns для изменения.");
    } else if (key == 3) {
        ShowPrimaryMenu(id);
    } else if (key == 4) {
        ShowSettingsMenu(id);
    }
    
    menu_destroy(menu);
    return PLUGIN_HANDLED;
}

public ShowPrimaryMenu(id) {
    new menu = menu_create("\yCSDM: Основное оружие", "PrimaryMenu_Handler");
    
    for (new i = 0; i < sizeof(g_szPrimaryNames); i++) {
        new num[4]; num_to_str(i, num, charsmax(num));
        menu_additem(menu, g_szPrimaryNames[i], num);
    }
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0, 20);
}

public PrimaryMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT || item == MENU_TIMEOUT) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64];
    new access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    
    g_iPrimarySelected[id] = key;
    menu_destroy(menu);
    
    // Переход ко вторичному оружию
    ShowSecondaryMenu(id);
    
    return PLUGIN_HANDLED;
}

public ShowSettingsMenu(id) {
    new menu = menu_create("\yCSDM Server Settings", "SettingsMenu_Handler");
    
    if (get_pcvar_num(g_pCvarFFA)) {
        menu_additem(menu, "Mode: \rFree For All", "1");
    } else {
        menu_additem(menu, "Mode: \yTeam Deathmatch", "1");
    }
    
    if (get_pcvar_num(g_pCvarArmsRace)) {
        menu_additem(menu, "Arms Race: \yON", "2");
    } else {
        menu_additem(menu, "Arms Race: \rOFF", "2");
    }
    
    if (get_pcvar_num(g_pCvarVisualSpawns)) {
        menu_additem(menu, "Visual Spawns: \yON", "3");
    } else {
        menu_additem(menu, "Visual Spawns: \rOFF", "3");
    }
    
    menu_additem(menu, "Damage Counter Settings", "4");
    
    menu_additem(menu, "Kill Sounds Settings", "5");
    
    new szItem[64];
    new diffStr[16];
    new diff = get_pcvar_num(g_pCvarBotDifficulty);
    switch(diff) {
        case 0: diffStr = "Noob";
        case 1: diffStr = "Easy";
        case 2: diffStr = "Normal";
        case 3: diffStr = "Hard";
        case 4: diffStr = "Expert";
        default: diffStr = "Unknown";
    }
    formatex(szItem, charsmax(szItem), "Bot Difficulty: \y%s", diffStr);
    menu_additem(menu, szItem, "6");
    
    if (get_pcvar_num(g_pCvarCustomModels)) {
        menu_additem(menu, "Custom Player Models: \yON", "7");
    } else {
        menu_additem(menu, "Custom Player Models: \rOFF", "7");
    }
    
    if (get_pcvar_num(g_pCvarDeagleBuff)) {
        menu_additem(menu, "Deagle Buff: \yON", "8");
    } else {
        menu_additem(menu, "Deagle Buff: \rOFF", "8");
    }
    
    if (get_pcvar_num(g_pCvarShotgunBuff)) {
        menu_additem(menu, "Shotgun Buff: \yON", "9");
    } else {
        menu_additem(menu, "Shotgun Buff: \rOFF", "9");
    }
    
    menu_additem(menu, "Change Map \y(Now)", "10");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public SettingsMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        if (g_bHasWeaponsSelected[id]) {
            ShowEquipMenu(id);
        } else {
            ShowPrimaryMenu(id);
        }
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64];
    new access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    
    if (key == 1) {
        new bFFA = !get_pcvar_num(g_pCvarFFA);
        set_pcvar_num(g_pCvarFFA, bFFA);
        server_cmd("yb_csdm_mode %d", bFFA ? 2 : 1);
        client_print(0, print_chat, "[CSDM] Mode changed to %s!", bFFA ? "Free For All" : "Team Deathmatch");
    } else if (key == 2) {
        SetArmsRaceMode(!get_pcvar_num(g_pCvarArmsRace));
    } else if (key == 3) {
        set_pcvar_num(g_pCvarVisualSpawns, !get_pcvar_num(g_pCvarVisualSpawns));
        client_print(id, print_chat, "[CSDM] Visual Spawn Points are now %s.", get_pcvar_num(g_pCvarVisualSpawns) ? "ON" : "OFF");
    } else if (key == 4) {
        menu_destroy(menu);
        ShowDamageSettingsMenu(id);
        return PLUGIN_HANDLED;
    } else if (key == 5) {
        menu_destroy(menu);
        ShowSoundSettingsMenu(id);
        return PLUGIN_HANDLED;
    } else if (key == 6) {
        new diff = get_pcvar_num(g_pCvarBotDifficulty) + 1;
        if (diff > 4) diff = 0;
        set_pcvar_num(g_pCvarBotDifficulty, diff);
        server_cmd("yb_difficulty %d", diff);
    } else if (key == 7) {
        new bModels = !get_pcvar_num(g_pCvarCustomModels);
        set_pcvar_num(g_pCvarCustomModels, bModels);
        
        // Apply immediately
        for (new i = 1; i <= get_maxplayers(); i++) {
            if (is_user_alive(i)) {
                if (is_user_bot(i)) {
                    cs_set_user_model(i, (cs_get_user_team(i) == CS_TEAM_CT) ? "gsg9" : "leet");
                } else if (bModels) {
                    cs_set_user_model(i, "asuka");
                } else {
                    cs_reset_user_model(i);
                }
            }
        }
    } else if (key == 8) {
        set_pcvar_num(g_pCvarDeagleBuff, !get_pcvar_num(g_pCvarDeagleBuff));
    } else if (key == 9) {
        set_pcvar_num(g_pCvarShotgunBuff, !get_pcvar_num(g_pCvarShotgunBuff));
    } else if (key == 10) {
        menu_destroy(menu);
        ShowAdminMapMenu(id);
        return PLUGIN_HANDLED;
    }
    
    SaveSettings();
    
    menu_destroy(menu);
    ShowSettingsMenu(id);
    return PLUGIN_HANDLED;
}

public ShowDamageSettingsMenu(id) {
    new menu = menu_create("\yCSDM Damage Settings", "DamageSettingsMenu_Handler");
    
    if (get_pcvar_num(g_pCvarDamageIndicator)) {
        menu_additem(menu, "Damage Indicator: \yON", "1");
    } else {
        menu_additem(menu, "Damage Indicator: \rOFF", "1");
    }
    
    new szItem[64];
    formatex(szItem, charsmax(szItem), "Size: \y%s", get_pcvar_num(g_pCvarDmgSize) ? "Large" : "Small");
    menu_additem(menu, szItem, "2");
    
    formatex(szItem, charsmax(szItem), "Opaque: \y%s", get_pcvar_num(g_pCvarDmgOpaque) ? "ON" : "OFF");
    menu_additem(menu, szItem, "3");
    
    formatex(szItem, charsmax(szItem), "Set Scatter: \y%d", get_pcvar_num(g_pCvarDmgScatter));
    menu_additem(menu, szItem, "4");
    
    menu_additem(menu, "\dBack to Server Settings", "5");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public DamageSettingsMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64];
    new access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    
    if (key == 1) {
        set_pcvar_num(g_pCvarDamageIndicator, !get_pcvar_num(g_pCvarDamageIndicator));
        SaveSettings();
    } else if (key == 2) {
        set_pcvar_num(g_pCvarDmgSize, !get_pcvar_num(g_pCvarDmgSize));
        SaveSettings();
    } else if (key == 3) {
        set_pcvar_num(g_pCvarDmgOpaque, !get_pcvar_num(g_pCvarDmgOpaque));
        SaveSettings();
    } else if (key == 4) {
        client_cmd(id, "messagemode amx_csdm_dmg_set_scatter");
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    } else if (key == 5) {
        menu_destroy(menu);
        ShowSettingsMenu(id);
        return PLUGIN_HANDLED;
    }
    
    menu_destroy(menu);
    ShowDamageSettingsMenu(id);
    return PLUGIN_HANDLED;
}

public cmd_csdm_set_scatter(id) {
    new arg[32]; read_args(arg, charsmax(arg)); remove_quotes(arg); trim(arg);
    if (strlen(arg) > 0) {
        new scatter = str_to_num(arg);
        if (scatter < 0) scatter = 0;
        if (scatter > 50) scatter = 50;
        set_pcvar_num(g_pCvarDmgScatter, scatter);
        SaveSettings();
    }
    ShowDamageSettingsMenu(id);
    return PLUGIN_HANDLED;
}

public ShowSoundSettingsMenu(id) {
    new menu = menu_create("\yCSDM Kill Sounds Settings", "SoundSettingsMenu_Handler");
    
    if (get_pcvar_num(g_pCvarHeadshotSound)) {
        menu_additem(menu, "Headshot Sound: \yON", "1");
    } else {
        menu_additem(menu, "Headshot Sound: \rOFF", "1");
    }
    
    new szItem[64];
    formatex(szItem, charsmax(szItem), "Sounds Volume: \y%d%%", get_pcvar_num(g_pCvarKillVolume));
    menu_additem(menu, szItem, "2");
    
    menu_additem(menu, "\dBack to Server Settings", "3");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public SoundSettingsMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64];
    new access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    new key = str_to_num(data);
    
    if (key == 1) {
        set_pcvar_num(g_pCvarHeadshotSound, !get_pcvar_num(g_pCvarHeadshotSound));
        SaveSettings();
    } else if (key == 2) {
        client_cmd(id, "messagemode amx_csdm_set_volume");
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    } else if (key == 3) {
        menu_destroy(menu);
        ShowSettingsMenu(id);
        return PLUGIN_HANDLED;
    }
    
    menu_destroy(menu);
    ShowSoundSettingsMenu(id);
    return PLUGIN_HANDLED;
}

public cmd_csdm_set_volume(id) {
    new arg[32]; read_args(arg, charsmax(arg)); remove_quotes(arg); trim(arg);
    if (strlen(arg) > 0) {
        new vol = str_to_num(arg);
        if (vol < 0) vol = 0;
        if (vol > 100) vol = 100;
        set_pcvar_num(g_pCvarKillVolume, vol);
        SaveSettings();
    }
    ShowSoundSettingsMenu(id);
    return PLUGIN_HANDLED;
}

public SaveSettings() {
    new szCfgDir[64], szFile[128];
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    formatex(szFile, charsmax(szFile), "%s/csdm/settings.cfg", szCfgDir);
    
    new file = fopen(szFile, "wt");
    if (file) {
        fprintf(file, "csdm_ffa %d^n", get_pcvar_num(g_pCvarFFA));
        fprintf(file, "csdm_armsrace %d^n", get_pcvar_num(g_pCvarArmsRace));
        fprintf(file, "csdm_visual_spawns %d^n", get_pcvar_num(g_pCvarVisualSpawns));
        fprintf(file, "csdm_damage_indicator %d^n", get_pcvar_num(g_pCvarDamageIndicator));
        fprintf(file, "csdm_hs_sound %d^n", get_pcvar_num(g_pCvarHeadshotSound));
        fprintf(file, "csdm_kill_volume %d^n", get_pcvar_num(g_pCvarKillVolume));
        fprintf(file, "csdm_bot_difficulty %d^n", get_pcvar_num(g_pCvarBotDifficulty));
        fprintf(file, "csdm_custom_models %d^n", get_pcvar_num(g_pCvarCustomModels));
        fprintf(file, "csdm_deagle_buff %d^n", get_pcvar_num(g_pCvarDeagleBuff));
        fprintf(file, "csdm_shotgun_buff %d^n", get_pcvar_num(g_pCvarShotgunBuff));
        
        fprintf(file, "amx_dmg_size %d^n", get_pcvar_num(g_pCvarDmgSize));
        fprintf(file, "amx_dmg_opaque %d^n", get_pcvar_num(g_pCvarDmgOpaque));
        fprintf(file, "amx_dmg_scatter %d^n", get_pcvar_num(g_pCvarDmgScatter));
        
        fclose(file);
    }
}

public ShowSecondaryMenu(id) {
    new menu = menu_create("\yCSDM: Вторичное оружие", "SecondaryMenu_Handler");
    
    for (new i = 0; i < sizeof(g_szSecondaryNames); i++) {
        new num[4]; num_to_str(i, num, charsmax(num));
        menu_additem(menu, g_szSecondaryNames[i], num);
    }
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0, 20);
}

public SecondaryMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT || item == MENU_TIMEOUT) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64];
    new access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    
    g_iSecondarySelected[id] = str_to_num(data);
    g_bHasWeaponsSelected[id] = true;
    g_bAutoEquip[id] = true;
    SaveCsdmSettings(id);
    menu_destroy(menu);
    
    // Выдаем оружие после того, как все выбрано
    if (is_user_alive(id)) {
        EquipPlayer(id);
    }
    client_print(id, print_chat, "[CSDM] Оружие выбрано и сохранено! Напишите /guns для изменения.");
    
    return PLUGIN_HANDLED;
}

public EquipPlayer(id) {
    if (!is_user_alive(id)) return;
    if (get_pcvar_num(g_pCvarArmsRace)) {
        EquipArmsRaceWeapon(id, false);
        return;
    }
    
    new pIdx = g_iPrimarySelected[id];
    new sIdx = g_iSecondarySelected[id];
    
    // Даем основное
    give_item(id, g_szPrimaryEnts[pIdx]);
    // Даем пистолет
    give_item(id, g_szSecondaryEnts[sIdx]);
    
    // Выдача патронов (90 primary, 100 secondary) - стандарт для CSDM
    new wpnid = get_weaponid(g_szPrimaryEnts[pIdx]);
    if (wpnid) cs_set_user_bpammo(id, wpnid, 90);
    
    wpnid = get_weaponid(g_szSecondaryEnts[sIdx]);
    if (wpnid) cs_set_user_bpammo(id, wpnid, 100);
    
    if (g_bVoteActive && !g_bPlayerVoted[id] && !is_user_bot(id)) {
        remove_task(id + TASK_VOTE_REOPEN);
        set_task(0.8, "Task_ShowVoteToPlayer", id + TASK_VOTE_REOPEN);
    }
}


// ----------------------------------------------------
// МОДУЛЬ: Кастомные Спавны (Custom Spawns)
// ----------------------------------------------------
public LoadCustomSpawns() {
    new szMapName[32], szCfgDir[64], szFile[128];
    get_mapname(szMapName, charsmax(szMapName));
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    
    formatex(szFile, charsmax(szFile), "%s/csdm/spawns/%s.spawns.cfg", szCfgDir, szMapName);
    
    g_iSpawnCount = 0;
    g_bHasCustomSpawns = false;
    
    if (!file_exists(szFile)) {
        server_print("[CSDM] Spawn file not found: %s", szFile);
        return;
    }
    
    new file = fopen(szFile, "rt");
    if (!file) return;
    
    new szLine[128], szX[16], szY[16], szZ[16], szAngX[16], szAngY[16], szAngZ[16];
    
    while (!feof(file) && g_iSpawnCount < MAX_SPAWNS) {
        fgets(file, szLine, charsmax(szLine));
        trim(szLine);
        
        // Пропускаем пустые строки и комментарии
        if (szLine[0] == 0 || szLine[0] == ';' || szLine[0] == '#') continue;
        
        // Ожидаемый формат: X Y Z AngX AngY AngZ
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
    
    if (g_iSpawnCount > 0) {
        g_bHasCustomSpawns = true;
        server_print("[CSDM] Loaded %d custom spawns for map %s", g_iSpawnCount, szMapName);
        new iT = engfunc(EngFunc_FindEntityByString, -1, "classname", "info_player_deathmatch");
        new iCT = engfunc(EngFunc_FindEntityByString, -1, "classname", "info_player_start");
        if (iT <= 0 || iCT <= 0) {
            for (new i = 0; i < g_iSpawnCount; i++) {
                new szClass[32]; copy(szClass, charsmax(szClass), (i % 2 == 0) ? "info_player_deathmatch" : "info_player_start");
                new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, szClass));
                if (pev_valid(ent)) {
                    set_pev(ent, pev_classname, szClass);
                    new Float:vOrigin[3];
                    vOrigin[0] = g_fSpawns[i][0];
                    vOrigin[1] = g_fSpawns[i][1];
                    vOrigin[2] = g_fSpawns[i][2] + 25.0;
                    engfunc(EngFunc_SetOrigin, ent, vOrigin);
                    set_pev(ent, pev_angles, g_fSpawnAngles[i]);
                    dllfunc(DLLFunc_Spawn, ent);
                }
            }
            server_print("[CSDM] Created dynamic engine spawn entities for ReGameDLL");
        }
    }
}

public Cmd_ReloadSpawns(id) {
    // Удаляем старые динамические энтити спавнов перед повторным созданием
    new ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_deathmatch")) > 0) {
        engfunc(EngFunc_RemoveEntity, ent);
    }
    ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_start")) > 0) {
        engfunc(EngFunc_RemoveEntity, ent);
    }
    
    LoadCustomSpawns();
    server_print("[CSDM] Reloaded custom spawns (%d spawns)!", g_iSpawnCount);
    if (id > 0 && is_user_connected(id)) {
        client_print(id, print_chat, "[CSDM] Точки спавна перезагружены в память (%d спавнов)!", g_iSpawnCount);
    }
    return PLUGIN_HANDLED;
}

stock bool:IsSpawnPointClear(id, const Float:vOrigin[3]) {
    engfunc(EngFunc_TraceHull, vOrigin, vOrigin, 0, HULL_HUMAN, id, 0);
    if (get_tr2(0, TR_StartSolid) || get_tr2(0, TR_AllSolid)) {
        return false;
    }
    return true;
}

public DoCustomSpawn(id) {
    if (!g_bHasCustomSpawns || g_iSpawnCount <= 0) return; // Используем дефолтные точки
    
    new chosenIndex = -1;
    new firstClearIndex = -1;
    new maxAttempts = 25;
    new bFFA = get_pcvar_num(g_pCvarFFA);
    new CsTeams:idTeam = cs_get_user_team(id);
    
    // 1. Попытка найти спавн: физически свободный + дальше 600 юнитов от врагов
    for (new attempt = 0; attempt < maxAttempts; attempt++) {
        new randIndex = random_num(0, g_iSpawnCount - 1);
        
        new Float:vTest[3];
        vTest[0] = g_fSpawns[randIndex][0];
        vTest[1] = g_fSpawns[randIndex][1];
        vTest[2] = g_fSpawns[randIndex][2] + 15.0; // Безопасный подъем над поверхностью
        
        // Проверка на физическую проходимость (не в стене / не в игроке)
        if (!IsSpawnPointClear(id, vTest)) {
            continue;
        }
        
        if (firstClearIndex == -1) {
            firstClearIndex = randIndex;
        }
        
        // Проверка дистанции до живых врагов
        new bool:bTooClose = false;
        for (new i = 1; i <= get_maxplayers(); i++) {
            if (!is_user_alive(i) || i == id)
                continue;
                
            if (!bFFA && cs_get_user_team(i) == idTeam)
                continue;
                
            new Float:fPlrOrigin[3];
            pev(i, pev_origin, fPlrOrigin);
            
            if (get_distance_f(g_fSpawns[randIndex], fPlrOrigin) < 600.0) {
                bTooClose = true;
                break;
            }
        }
        
        if (!bTooClose) {
            chosenIndex = randIndex;
            break;
        }
    }
    
    // 2. Если идеального спавна (>600 юнитов) нет, берем первый физически свободный спавн
    if (chosenIndex == -1 && firstClearIndex != -1) {
        chosenIndex = firstClearIndex;
    }
    
    // 3. Если случайные попытки не нашли свободного места, перебираем все спавны по порядку
    if (chosenIndex == -1) {
        new startOffset = random_num(0, g_iSpawnCount - 1);
        for (new i = 0; i < g_iSpawnCount; i++) {
            new idx = (startOffset + i) % g_iSpawnCount;
            new Float:vTest[3];
            vTest[0] = g_fSpawns[idx][0];
            vTest[1] = g_fSpawns[idx][1];
            vTest[2] = g_fSpawns[idx][2] + 15.0;
            if (IsSpawnPointClear(id, vTest)) {
                chosenIndex = idx;
                break;
            }
        }
    }
    
    // 4. Если вообще всё занято, берем случайный
    if (chosenIndex == -1) {
        chosenIndex = random_num(0, g_iSpawnCount - 1);
    }
    
    // Формируем координаты с безопасным подъемом по Z (+15.0)
    new Float:vSpawn[3];
    vSpawn[0] = g_fSpawns[chosenIndex][0];
    vSpawn[1] = g_fSpawns[chosenIndex][1];
    vSpawn[2] = g_fSpawns[chosenIndex][2] + 15.0;
    
    // Сбрасываем флаг приседания и скорость перед телепортацией
    set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_DUCKING);
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
    
    engfunc(EngFunc_SetOrigin, id, vSpawn);
    set_pev(id, pev_angles, g_fSpawnAngles[chosenIndex]);
    set_pev(id, pev_fixangle, 1);
}

// ----------------------------------------------------
// МОДУЛЬ: Отрисовка Звуков Убийств (Valorant Kill Sounds)
// ----------------------------------------------------
public Event_DeathMsg() {
    new killer = read_data(1);
    new victim = read_data(2);
    new headshot = read_data(3);
    new szWpn[32];
    read_data(4, szWpn, charsmax(szWpn));
    if (!szWpn[0]) {
        copy(szWpn, charsmax(szWpn), "weapon");
    } else {
        replace_all(szWpn, charsmax(szWpn), " ", "_");
        replace_all(szWpn, charsmax(szWpn), ":", "_");
    }
    
    if (1 <= victim <= 32) {
        g_bLastKillWasHeadshot[victim] = bool:headshot;
    }
    
    // Смертельный удар: добавляем урон от финального попадания, который еще не успел дойти до Ham_TakeDamage_Post
    if (1 <= victim <= 32 && 1 <= killer <= 32 && killer != victim) {
        new Float:flPreHp = g_flPreDamageHealth[victim];
        new fatalDmg = floatround(flPreHp);
        if (fatalDmg < 1) {
            new already = g_iDamageDealtLife[killer][victim];
            fatalDmg = (already < 100) ? (100 - already) : 100;
        }
        if (fatalDmg > 100) fatalDmg = 100;
        if (fatalDmg < 1) fatalDmg = 1;
        
        g_iDamageDealtLife[killer][victim] += fatalDmg;
        g_iHitsDealtLife[killer][victim]++;
        g_flPreDamageHealth[victim] = 0.0;
    }
    
    // Combat Report packet for Valorant HUD
    if (1 <= victim <= 32 && is_user_connected(victim) && !is_user_bot(victim) && 1 <= killer <= 32 && killer != victim) {
        new dmgToKiller = g_iDamageDealtLife[victim][killer];
        new hitsToKiller = g_iHitsDealtLife[victim][killer];
        new killerHp = is_user_alive(killer) ? get_user_health(killer) : 0;
        new killerArmor = is_user_alive(killer) ? get_user_armor(killer) : 0;
        new dmgFromKiller = g_iDamageDealtLife[killer][victim];
        new hitsFromKiller = g_iHitsDealtLife[killer][victim];

        new packet[128];
        formatex(packet, charsmax(packet), "VREP:%d:%d:%d:%d:%d:%d:%d:%d:%s",
            killer, dmgToKiller, hitsToKiller, killerHp, killerArmor, dmgFromKiller, hitsFromKiller, headshot, szWpn);

        message_begin(MSG_ONE, 51, _, victim); // SVC_DIRECTOR = 51
        write_byte(strlen(packet) + 31);
        write_byte(6); // DRC_CMD_MESSAGE
        write_byte(0); // effect
        write_long(0); // color
        write_long(_:-2.0); // off-screen x = -2.0
        write_long(_:-2.0); // off-screen y = -2.0
        write_long(_:0.0);
        write_long(_:0.0);
        write_long(_:0.0);
        write_long(_:0.0);
        write_string(packet);
        message_end();
    }
    
    // Физический импульс отлета трупа
    PushCorpse(victim, killer, bool:headshot);
    
    if(is_user_connected(victim)) {
        g_KillCount[victim] = 0;
    }
    
    if(!is_user_connected(killer) || killer == victim) {
        return PLUGIN_CONTINUE;
    }
    
    new bool:bFFA = bool:get_pcvar_num(g_pCvarFFA);
    new bool:isTeamKill = bool:(!bFFA && cs_get_user_team(killer) == cs_get_user_team(victim));
    
    if (get_pcvar_num(g_pCvarArmsRace) && !isTeamKill && is_user_alive(killer)) {
        if (g_iArmsRaceWeapon[killer] < 0 || g_iArmsRaceWeapon[killer] >= NUM_ARMS_RACE_WEAPONS) {
            g_iArmsRaceWeapon[killer] = RollArmsRaceWeapon(killer, -1);
            g_iArmsRaceKills[killer] = 0;
            if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[killer]][AR_TYPE] == AR_TYPE_PRIMARY) {
                RollArmsRaceSecondary(killer);
            }
        }
        
        g_iArmsRaceKills[killer]++;
        new curWpn = g_iArmsRaceWeapon[killer];
        new reqKills = g_ArmsRaceWeapons[curWpn][AR_REQ_KILLS];
        
        if (g_iArmsRaceKills[killer] >= reqKills) {
            new nextWpn = RollArmsRaceWeapon(killer, curWpn);
            g_iArmsRaceWeapon[killer] = nextWpn;
            g_iArmsRaceKills[killer] = 0;
            if (g_ArmsRaceWeapons[nextWpn][AR_TYPE] == AR_TYPE_PRIMARY) {
                RollArmsRaceSecondary(killer);
            }
            
            EquipArmsRaceWeapon(killer, true);
            ShowArmsRaceStatus(killer, true);
        } else {
            ShowArmsRaceStatus(killer, false);
        }
    }
    
    if(!is_user_bot(killer)) {
        new hp = get_user_health(killer);
        set_user_health(killer, min(hp + 30, 100));
        
        new weapons[32], num;
        get_user_weapons(killer, weapons, num);
        
        for(new i = 0; i < num; i++) {
            new wpn_id = weapons[i];
            if(wpn_id == CSW_KNIFE || wpn_id == CSW_HEGRENADE || wpn_id == CSW_FLASHBANG || wpn_id == CSW_SMOKEGRENADE || wpn_id == CSW_C4) {
                continue;
            }
            
            new wpn_name[32];
            get_weaponname(wpn_id, wpn_name, charsmax(wpn_name));
            new wpn_ent = fm_find_ent_by_owner(-1, wpn_name, killer);
            
            if(wpn_ent > 0) {
                new clip = cs_get_weapon_ammo(wpn_ent);
                new max_clip = g_iMaxClip[wpn_id];
                new add_ammo = 0;
                
                if(wpn_id == CSW_P228 || wpn_id == CSW_ELITE || wpn_id == CSW_FIVESEVEN || wpn_id == CSW_USP || wpn_id == CSW_GLOCK18 || wpn_id == CSW_DEAGLE) {
                    add_ammo = max_clip - clip;
                } else if(wpn_id == CSW_AWP || wpn_id == CSW_SCOUT || wpn_id == CSW_G3SG1 || wpn_id == CSW_SG550) {
                    add_ammo = 3;
                } else {
                    add_ammo = 10;
                }
                
                new new_clip = clip + add_ammo;
                if(new_clip > max_clip) {
                    new_clip = max_clip;
                }
                
                cs_set_weapon_ammo(wpn_ent, new_clip);
            }
        }
    }
    
    if(g_PlayerSeries[killer] == 0) {
        g_PlayerSeries[killer] = 1;
    }
    
    g_KillCount[killer]++;
    
    new kill_number = g_KillCount[killer];
    if(kill_number > MAX_KILLS) {
        kill_number = MAX_KILLS;
    }
    
    new sound_path[64];
    formatex(sound_path, charsmax(sound_path), "valorant/%d/kill%d.wav", g_PlayerSeries[killer], kill_number);
    
    new Float:vol = float(get_pcvar_num(g_pCvarKillVolume)) / 100.0;
    emit_sound(killer, CHAN_AUTO, sound_path, vol, ATTN_NORM, 0, PITCH_NORM);
    
    if(headshot && get_pcvar_num(g_pCvarHeadshotSound)) {
        emit_sound(killer, CHAN_STATIC, "valorant/headshot.wav", vol, ATTN_NORM, 0, PITCH_NORM);
    }
    
    if (!is_user_bot(killer)) {
        // Подсветка экрана (ScreenFade)
        message_begin(MSG_ONE_UNRELIABLE, g_msgScreenFade, _, killer);
        write_short(1<<11);  // ~0.5 секунды
        write_short(0);      // Без задержки (hold time)
        write_short(0x0000); // Эффект затухания (Fade In)
        if (headshot) {
            write_byte(255); // R (Золотисто-оранжевый)
            write_byte(170); // G
            write_byte(50);  // B
            write_byte(40);  // Alpha (ненавязчиво)
        } else {
            write_byte(150); // R (Голубоватый)
            write_byte(200); // G
            write_byte(255); // B
            write_byte(30);  // Alpha (чуть слабее)
        }
        message_end();
    }
    
    return PLUGIN_CONTINUE;
}

// ----------------------------------------------------
// МОДУЛЬ: Физический отлёт тела жертвы (Corpse Kickback)
// ----------------------------------------------------
stock PushCorpse(victim, killer, bool:headshot) {
    if (!get_pcvar_num(g_pCvarCorpsePush)) return;
    if (!is_user_connected(victim) || !is_user_connected(killer) || victim == killer) return;
    
    new Float:vAttacker[3], Float:vVictim[3], Float:vVelocity[3];
    pev(killer, pev_origin, vAttacker);
    pev(victim, pev_origin, vVictim);
    
    vVelocity[0] = vVictim[0] - vAttacker[0];
    vVelocity[1] = vVictim[1] - vAttacker[1];
    vVelocity[2] = 0.0;
    
    new Float:len = floatsqroot(vVelocity[0] * vVelocity[0] + vVelocity[1] * vVelocity[1]);
    if (len > 0.0) {
        vVelocity[0] /= len;
        vVelocity[1] /= len;
        
        new Float:baseForce = get_pcvar_float(g_pCvarCorpseForce);
        if (baseForce <= 0.0) baseForce = 450.0;
        
        new Float:force = baseForce;
        new wpn = get_user_weapon(killer);
        
        // Тяжелое оружие отбрасывает тело заметно сильнее
        if (wpn == CSW_AWP || wpn == CSW_M3 || wpn == CSW_XM1014) {
            force *= 1.5;
        } else if (wpn == CSW_SCOUT || wpn == CSW_DEAGLE) {
            force *= 1.2;
        }
        
        // Хедшот дает дополнительный импульс
        if (headshot) {
            force *= 1.25;
        }
        
        vVelocity[0] *= force;
        vVelocity[1] *= force;
        vVelocity[2] = 220.0; // Легкий подброс вверх для красивой баллистической дуги
        
        // Снимаем флаг земли, чтобы движок не гасил скорость трением пола в первый же кадр
        set_pev(victim, pev_flags, pev(victim, pev_flags) & ~FL_ONGROUND);
        set_pev(victim, pev_velocity, vVelocity);
    }
}

stock fm_find_ent_by_owner(index, const classname[], owner, jghgtype = 0) {
    new strtype[11] = "classname", ent = index;
    switch (jghgtype) {
        case 1: strtype = "target";
        case 2: strtype = "targetname";
    }
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, strtype, classname)) && pev(ent, pev_owner) != owner) {}
    return ent;
}

public OnDeaglePrimaryAttack_Pre(weapon) {
    if (!get_pcvar_num(g_pCvarDeagleBuff)) return HAM_IGNORED;
    if (!pev_valid(weapon)) return HAM_IGNORED;
    
    new id = pev(weapon, pev_owner);
    if (!is_user_alive(id)) return HAM_IGNORED;
    
    new Float:velocity[3];
    pev(id, pev_velocity, velocity);
    new Float:speed = vector_length(velocity);
    
    if (speed < 120.0) {
        set_pdata_float(weapon, m_flAccuracy, 0.95, OFFSET_LINUX_WEAPONS);
    }
    
    return HAM_IGNORED;
}

public OnDeaglePrimaryAttack_Post(weapon) {
    if (!get_pcvar_num(g_pCvarDeagleBuff)) return;
    if (!pev_valid(weapon)) return;
    
    new id = pev(weapon, pev_owner);
    if (!is_user_alive(id)) return;
    
    new Float:velocity[3];
    pev(id, pev_velocity, velocity);
    new Float:speed = vector_length(velocity);
    
    if (speed < 120.0) {
        new Float:punch[3];
        pev(id, pev_punchangle, punch);
        punch[0] *= 0.3;
        punch[1] *= 0.3;
        punch[2] *= 0.3;
        set_pev(id, pev_punchangle, punch);
    }
}

public OnM3PrimaryAttack_Pre(weapon) {
    if (!get_pcvar_num(g_pCvarShotgunBuff)) return HAM_IGNORED;
    if (!pev_valid(weapon)) return HAM_IGNORED;
    
    new id = pev(weapon, pev_owner);
    if (!is_user_alive(id)) return HAM_IGNORED;
    
    // Сохраняем исходные флаги и временно выставляем FL_DUCKING.
    // В движке CS 1.6 при стрельбе сидя конус разброса M3 переключается на VECTOR_CONE_DM_SHOTGUN (0.08716 x 0.04362),
    // что сокращает вертикальный разлет дроби ровно в 2 раза (дробинки летят плотным пучком в силуэт).
    g_iM3SavedFlags[id] = pev(id, pev_flags);
    set_pev(id, pev_flags, g_iM3SavedFlags[id] | FL_DUCKING);
    
    return HAM_IGNORED;
}

public OnM3PrimaryAttack_Post(weapon) {
    if (!get_pcvar_num(g_pCvarShotgunBuff)) return;
    if (!pev_valid(weapon)) return;
    
    new id = pev(weapon, pev_owner);
    if (!is_user_alive(id)) return;
    
    // Возвращаем исходные флаги игрока
    set_pev(id, pev_flags, g_iM3SavedFlags[id]);
    
    // Снижаем подброс прицела (отдачу) на 40% (оставляем 60%), облегчая контроль при втором выстреле
    new Float:punch[3];
    pev(id, pev_punchangle, punch);
    punch[0] *= 0.6;
    punch[1] *= 0.6;
    punch[2] *= 0.6;
    set_pev(id, pev_punchangle, punch);
}

stock GetTimeRemaining() {
    new timelimit = get_cvar_num("mp_timelimit");
    if (timelimit <= 0) return -1;
    
    new tlEngine = get_timeleft();
    
    // Fallback расчет на основе времени работы карты
    new Float:flElapsed = get_gametime() - g_flMapStartTime;
    new tlFallback = floatround((float(timelimit) * 60.0) - flElapsed, floatround_floor);
    if (tlFallback < 0) tlFallback = 0;
    
    // Если engine get_timeleft() вернул адекватное значение (<= timelimit*60), берем его,
    // но если get_timeleft() завис или превышает лимит из-за сбоя roundtime, берем fallback
    if (tlEngine > 0 && tlEngine <= (timelimit * 60 + 5)) {
        return min(tlEngine, tlFallback);
    }
    
    return tlFallback;
}

// ----------------------------------------------------
// МОДУЛЬ: Голосование за Карту (Map Voting)
// ----------------------------------------------------
public Task_CheckTimeleft() {
    // Поддерживаем серверный таймер раунда бесконечным, чтобы движок CS 1.6 не перезапускал раунд
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTime", 99999);
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTimeSecs", 99999);

    // Автоматическое воскрешение зависших мертвых ботов/игроков в командах на CSDM
    if (!g_bMapChanging) {
        for (new i = 1; i <= get_maxplayers(); i++) {
            if (is_user_connected(i) && !is_user_alive(i)) {
                new CsTeams:team = cs_get_user_team(i);
                if (team == CS_TEAM_T || team == CS_TEAM_CT) {
                    if (!task_exists(i)) {
                        if (is_user_bot(i) || get_pdata_int(i, 121, EXTRA_OFFSET) == 0) {
                            set_task(0.5, "Task_Respawn", i);
                        }
                    }
                } else if (is_user_bot(i)) {
                    // Если бот завис в наблюдателях / UNASSIGNED, форсируем ввод в игру!
                    if (!task_exists(i + 200)) {
                        set_task(0.2, "Task_CheckBotSpawn", i + 200);
                    }
                }
            }
        }
    }
    
    if (get_cvar_num("mp_timelimit") > 0) {
        new timeleft = GetTimeRemaining();
        
        // Периодическая синхронизация таймера раунда для HUD клиентов
        static roundtime_sync = 0;
        if (++roundtime_sync >= 10) {
            roundtime_sync = 0;
            if (timeleft > 0) {
                message_begin(MSG_ALL, get_user_msgid("RoundTime"));
                write_short(timeleft);
                message_end();
            }
        }
        
        // За 60 секунд до конца карты запускаем голосование
        if (timeleft <= 60 && !g_bVoteActive && !g_bVoteFinished) {
            StartMapVote();
        }
        
        // Если голосование активно и до конца осталось 20 секунд - подводим итоги
        if (g_bVoteActive && timeleft <= 20) {
            FinishMapVote();
        }
        
        if (timeleft <= 0 && !g_bMapChanging) {
            g_bMapChanging = true;
            
            if (!g_bVoteFinished) {
                FinishMapVote();
            }
            
            new nextMap[32];
            if (strlen(g_szWinningMap) > 0 && is_map_valid(g_szWinningMap)) {
                copy(nextMap, charsmax(nextMap), g_szWinningMap);
            } else {
                new currentMap[32];
                get_mapname(currentMap, charsmax(currentMap));
                
                new nextIndex = 0;
                for (new i = 0; i < g_iVoteMapsCount; i++) {
                    if (equal(currentMap, g_szVoteMaps[i])) {
                        nextIndex = (i + 1) % g_iVoteMapsCount;
                        break;
                    }
                }
                
                // Проверяем валидность карты из списка
                if (g_iVoteMapsCount > 0 && is_map_valid(g_szVoteMaps[nextIndex])) {
                    copy(nextMap, charsmax(nextMap), g_szVoteMaps[nextIndex]);
                } else {
                    // Fallback на любую валидную карту из списка
                    for (new i = 0; i < g_iVoteMapsCount; i++) {
                        if (is_map_valid(g_szVoteMaps[i])) {
                            copy(nextMap, charsmax(nextMap), g_szVoteMaps[i]);
                            break;
                        }
                    }
                    if (strlen(nextMap) == 0) {
                        copy(nextMap, charsmax(nextMap), "de_dust2");
                    }
                }
            }
            
            client_print(0, print_chat, "[CSDM] Время карты вышло! Следующая карта: %s", nextMap);
            SafeChangeLevel(nextMap);
        }
    }
}

// ----------------------------------------------------
// МОДУЛЬ: Голосование за следующую карту (Map Vote)
// ----------------------------------------------------
public StartMapVote() {
    if (g_bVoteActive || g_bVoteFinished || g_iVoteMapsCount <= 0) return;
    
    g_bVoteActive = true;
    g_bVoteFinished = false;
    
    new currentMap[32];
    get_mapname(currentMap, charsmax(currentMap));
    
    new currentIdx = -1;
    for (new i = 0; i < g_iVoteMapsCount; i++) {
        if (equal(currentMap, g_szVoteMaps[i])) {
            currentIdx = i;
            break;
        }
    }
    if (currentIdx == -1) currentIdx = 0;
    
    // Предлагаем следующие 10 карт по кругу
    g_iVoteCandidateCount = 0;
    new maxCandidates = min(MAX_VOTE_CANDIDATES, g_iVoteMapsCount - 1);
    if (maxCandidates <= 0) maxCandidates = g_iVoteMapsCount;
    
    for (new i = 1; i <= maxCandidates; i++) {
        new idx = (currentIdx + i) % g_iVoteMapsCount;
        copy(g_szVoteCandidates[g_iVoteCandidateCount], 31, g_szVoteMaps[idx]);
        g_iCandidateVotes[g_iVoteCandidateCount] = 0;
        g_iVoteCandidateCount++;
    }
    
    // Оповещаем игроков и открываем стартовое меню-подтверждение
    for (new id = 1; id <= get_maxplayers(); id++) {
        g_bPlayerVoted[id] = false;
        g_flVoteMenuOpenTime[id] = 0.0;
        g_flMapsMenuOpenTime[id] = 0.0;
        
        if (is_user_connected(id) && !is_user_bot(id)) {
            client_cmd(id, "spk events/tutor_msg.wav");
            client_print(id, print_chat, "[CSDM] Внимание! До смены карты 1 минута. Началось голосование за следующую карту!");
            client_print(id, print_chat, "[CSDM] Нажмите [1] в меню подтверждения или напишите /vote в чат.");
            ShowVoteConfirmMenu(id);
        }
    }
}

public ShowVoteConfirmMenu(id) {
    if (!is_user_connected(id) || is_user_bot(id) || !g_bVoteActive || g_bPlayerVoted[id])
        return;
        
    g_flVoteMenuOpenTime[id] = get_gametime();
    
    new menu = menu_create("\y[CSDM] Голосование за следующую карту!^n\wПодтвердите участие (защита от мисклика):", "VoteConfirmMenu_Handler");
    
    menu_additem(menu, "\y[ Открыть список карт ]", "1");
    menu_additem(menu, "\dСкрыть (открыть позже: /vote)", "0");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_setprop(menu, MPROP_EXITNAME, "Выход");
    menu_display(id, menu, 0);
}

public VoteConfirmMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT || !is_user_connected(id) || !g_bVoteActive || g_bPlayerVoted[id]) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64], access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    menu_destroy(menu);
    
    // Защита от мисклика: если клик произошел быстрее чем через 0.8 сек после появления
    if (get_gametime() - g_flVoteMenuOpenTime[id] < 0.8) {
        client_print(id, print_chat, "[CSDM] Защита от мисклика: подтвердите вход в меню ещё раз.");
        remove_task(id + TASK_VOTE_REOPEN);
        set_task(0.3, "Task_ShowVoteToPlayer", id + TASK_VOTE_REOPEN);
        return PLUGIN_HANDLED;
    }
    
    if (equal(data, "1")) {
        ShowVoteMapsMenu(id);
    }
    
    return PLUGIN_HANDLED;
}

public ShowVoteMapsMenu(id) {
    if (!is_user_connected(id) || is_user_bot(id) || !g_bVoteActive || g_bPlayerVoted[id])
        return;
        
    g_flMapsMenuOpenTime[id] = get_gametime();
    
    new szTitle[128];
    formatex(szTitle, charsmax(szTitle), "\y[CSDM] Выберите карту (%d вариантов):^n\d(Голос нельзя изменить)", g_iVoteCandidateCount);
    new menu = menu_create(szTitle, "VoteMapsMenu_Handler");
    
    for (new i = 0; i < g_iVoteCandidateCount; i++) {
        new szItem[64], szData[4];
        num_to_str(i, szData, charsmax(szData));
        
        if (g_iCandidateVotes[i] > 0) {
            formatex(szItem, charsmax(szItem), "%s \y[%d %s]", g_szVoteCandidates[i], g_iCandidateVotes[i], 
                (g_iCandidateVotes[i] == 1) ? "голос" : ((g_iCandidateVotes[i] < 5) ? "голоса" : "голосов"));
        } else {
            formatex(szItem, charsmax(szItem), "%s", g_szVoteCandidates[i]);
        }
        
        menu_additem(menu, szItem, szData);
    }
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_setprop(menu, MPROP_BACKNAME, "Назад");
    menu_setprop(menu, MPROP_NEXTNAME, "Далее");
    menu_setprop(menu, MPROP_EXITNAME, "Выход");
    
    menu_display(id, menu, 0);
}

public VoteMapsMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT || !is_user_connected(id) || !g_bVoteActive || g_bPlayerVoted[id]) {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    // Защита от мисклика на странице со списком карт
    if (get_gametime() - g_flMapsMenuOpenTime[id] < 0.5) {
        menu_destroy(menu);
        client_print(id, print_chat, "[CSDM] Защита от мисклика: выберите карту ещё раз.");
        remove_task(id + TASK_VOTE_REOPEN);
        set_task(0.3, "Task_ReopenMapsMenu", id);
        return PLUGIN_HANDLED;
    }
    
    new data[6], iName[64], access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    menu_destroy(menu);
    
    new candidateIdx = str_to_num(data);
    if (candidateIdx >= 0 && candidateIdx < g_iVoteCandidateCount) {
        g_iCandidateVotes[candidateIdx]++;
        g_bPlayerVoted[id] = true;
        
        new szName[32];
        get_user_name(id, szName, charsmax(szName));
        client_print(0, print_chat, "[CSDM] %s проголосовал за карту: %s", szName, g_szVoteCandidates[candidateIdx]);
        client_cmd(id, "spk buttons/blip1.wav");
        
        CheckAllPlayersVoted();
    }
    
    return PLUGIN_HANDLED;
}

public Task_ReopenMapsMenu(id) {
    if (is_user_connected(id) && !is_user_bot(id) && g_bVoteActive && !g_bPlayerVoted[id]) {
        ShowVoteMapsMenu(id);
    }
}

public Task_ShowVoteToPlayer(taskid) {
    new id = taskid - TASK_VOTE_REOPEN;
    if (is_user_connected(id) && !is_user_bot(id) && g_bVoteActive && !g_bPlayerVoted[id]) {
        ShowVoteConfirmMenu(id);
    }
}

public CheckAllPlayersVoted() {
    if (!g_bVoteActive || g_bVoteFinished) return;
    
    new totalHumans = 0, votedHumans = 0;
    for (new i = 1; i <= get_maxplayers(); i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            totalHumans++;
            if (g_bPlayerVoted[i]) votedHumans++;
        }
    }
    
    if (totalHumans > 0 && votedHumans >= totalHumans) {
        FinishMapVote();
    }
}

public FinishMapVote() {
    if (!g_bVoteActive || g_bVoteFinished) return;
    
    g_bVoteActive = false;
    g_bVoteFinished = true;
    
    // Закрываем меню у всех игроков
    for (new id = 1; id <= get_maxplayers(); id++) {
        if (is_user_connected(id) && !is_user_bot(id)) {
            show_menu(id, 0, "^n", 1);
        }
    }
    
    // Находим победителя с максимальным количеством голосов
    new bestIdx = 0;
    new maxVotes = (g_iVoteCandidateCount > 0) ? g_iCandidateVotes[0] : 0;
    
    for (new i = 1; i < g_iVoteCandidateCount; i++) {
        if (g_iCandidateVotes[i] > maxVotes) {
            maxVotes = g_iCandidateVotes[i];
            bestIdx = i;
        }
    }
    
    if (g_iVoteCandidateCount > 0) {
        copy(g_szWinningMap, charsmax(g_szWinningMap), g_szVoteCandidates[bestIdx]);
    } else {
        copy(g_szWinningMap, charsmax(g_szWinningMap), g_szVoteMaps[0]);
    }
    
    // Оповещаем всех игроков
    set_hudmessage(0, 255, 120, -1.0, 0.25, 2, 0.05, 5.0, 0.1, 0.2, -1);
    if (maxVotes > 0) {
        show_hudmessage(0, "[CSDM] Голосование окончено!^nПобедила карта: %s (Голосов: %d)", g_szWinningMap, maxVotes);
        client_print(0, print_chat, "[CSDM] Голосование окончено! Победила карта: %s (Голосов: %d)", g_szWinningMap, maxVotes);
    } else {
        show_hudmessage(0, "[CSDM] Голосование окончено!^nГолосов нет. Следующая карта по очереди: %s", g_szWinningMap);
        client_print(0, print_chat, "[CSDM] Голосование окончено! Голосов не поступило, следующая карта: %s", g_szWinningMap);
    }
    
    client_cmd(0, "spk events/tutor_msg.wav");
}

public Cmd_SayVote(id) {
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED;
        
    if (!g_bVoteActive) {
        if (g_bVoteFinished) {
            client_print(id, print_chat, "[CSDM] Голосование уже завершено! Следующая карта: %s", g_szWinningMap);
        } else {
            new timeleft = GetTimeRemaining();
            if (timeleft > 60) {
                client_print(id, print_chat, "[CSDM] Голосование начнётся за 1 минуту до конца карты (осталось: %d:%02d).", timeleft / 60, timeleft % 60);
            } else {
                client_print(id, print_chat, "[CSDM] Голосование скоро начнётся.");
            }
        }
        return PLUGIN_HANDLED;
    }
    
    if (g_bPlayerVoted[id]) {
        client_print(id, print_chat, "[CSDM] Вы уже отдали свой голос!");
        return PLUGIN_HANDLED;
    }
    
    ShowVoteMapsMenu(id);
    return PLUGIN_HANDLED;
}

new g_szTargetChangeMap[64];

stock SafeChangeLevel(const mapName[]) {
    if (g_bMapChanging) return;
    g_bMapChanging = true;
    
    // Валидация целевой карты
    if (strlen(mapName) > 0 && is_map_valid(mapName)) {
        copy(g_szTargetChangeMap, charsmax(g_szTargetChangeMap), mapName);
    } else {
        copy(g_szTargetChangeMap, charsmax(g_szTargetChangeMap), "de_dust2");
    }
    
    // 1. Снимаем циклический таймер проверки времени, чтобы исключить повторный вызов
    remove_task(999);
    
    // 2. Отменяем все активные таски воскрешения игроков и ботов
    for (new i = 1; i <= get_maxplayers(); i++) {
        remove_task(i);
    }
    
    // 3. Оповещаем в чат о смене карты
    client_print(0, print_chat, "[CSDM] Смена карты на %s через 3 секунды...", g_szTargetChangeMap);
    
    // 4. Отправляем интермиссию: замораживает стрельбу, движение всех ботов и игроков, показывает счет
    message_begin(MSG_ALL, SVC_INTERMISSION);
    message_end();
    
    // 5. Даем 3 секунды на плавное завершение сетевых пакетов и меняем карту через движковый engine_changelevel
    set_task(3.0, "Task_ExecuteChangelevel");
}

public Task_ExecuteChangelevel() {
    if (strlen(g_szTargetChangeMap) > 0 && is_map_valid(g_szTargetChangeMap)) {
        engine_changelevel(g_szTargetChangeMap);
    } else {
        engine_changelevel("de_dust2");
    }
}

public ShowAdminMapMenu(id) {
    new menu = menu_create("\yCSDM: Сменить карту", "AdminMapMenu_Handler");
    for (new i = 0; i < g_iVoteMapsCount; i++) {
        new numStr[4];
        num_to_str(i + 1, numStr, charsmax(numStr));
        menu_additem(menu, g_szVoteMaps[i], numStr);
    }
    
    menu_additem(menu, "\y[Добавить карту]", "add_map");
    
    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public AdminMapMenu_Handler(id, menu, item) {
    if (item == MENU_EXIT) {
        menu_destroy(menu);
        ShowSettingsMenu(id);
        return PLUGIN_HANDLED;
    }
    
    new data[16], iName[64], access, callback;
    menu_item_getinfo(menu, item, access, data, charsmax(data), iName, charsmax(iName), callback);
    
    if (equal(data, "add_map")) {
        client_cmd(id, "messagemode amx_csdm_add_map");
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }
    
    new key = str_to_num(data) - 1;
    if (key >= 0 && key < g_iVoteMapsCount && !g_bMapChanging) {
        SafeChangeLevel(g_szVoteMaps[key]);
    }
    
    menu_destroy(menu);
    return PLUGIN_HANDLED;
}

public cmd_add_map(id) {
    new arg[32]; 
    read_args(arg, charsmax(arg)); 
    remove_quotes(arg); 
    trim(arg);
    
    if (strlen(arg) > 0) {
        if (g_iVoteMapsCount < MAX_MAPS) {
            copy(g_szVoteMaps[g_iVoteMapsCount], 31, arg);
            g_iVoteMapsCount++;
            client_print(id, print_chat, "[CSDM] Карта %s добавлена в очередь.", arg);
            
            // Сохраняем в configs/csdm/maps.ini
            new szCfgDir[64], szFile[128];
            get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
            formatex(szFile, charsmax(szFile), "%s/csdm/maps.ini", szCfgDir);
            new file = fopen(szFile, "at");
            if (file) {
                fprintf(file, "%s^n", arg);
                fclose(file);
            }
        } else {
            client_print(id, print_chat, "[CSDM] Очередь карт переполнена!");
        }
    }
    ShowAdminMapMenu(id);
    return PLUGIN_HANDLED;
}

public cmd_change_map(id) {
    if (g_bMapChanging) {
        return PLUGIN_HANDLED;
    }

    new arg[64]; 
    read_argv(1, arg, charsmax(arg)); 
    remove_quotes(arg); 
    trim(arg);
    
    if (equali(arg, "/map") || equali(arg, "!map")) {
        read_argv(2, arg, charsmax(arg));
        remove_quotes(arg);
        trim(arg);
    }
    
    if (strlen(arg) == 0) {
        read_args(arg, charsmax(arg)); 
        remove_quotes(arg); 
        trim(arg);
        if (containi(arg, "/map") != -1) {
            replace(arg, charsmax(arg), "/map", "");
            trim(arg);
        }
    }
    
    new len = strlen(arg);
    if (len > 4 && equali(arg[len - 4], ".bsp")) {
        arg[len - 4] = '^0';
    }
    
    if (strlen(arg) > 0) {
        SafeChangeLevel(arg);
    }
    return PLUGIN_HANDLED;
}

public cmd_reload_maps(id) {
    LoadCsdmMaps();
    return PLUGIN_HANDLED;
}

public LoadCsdmMaps() {
    g_iVoteMapsCount = 0;
    new szCfgDir[64], szFile[128];
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    formatex(szFile, charsmax(szFile), "%s/csdm/maps.ini", szCfgDir);
    
    if (file_exists(szFile)) {
        new file = fopen(szFile, "rt");
        if (file) {
            new line[64];
            while (!feof(file) && g_iVoteMapsCount < MAX_MAPS) {
                fgets(file, line, charsmax(line));
                trim(line);
                if (line[0] == ';' || line[0] == '#' || line[0] == '/' || strlen(line) == 0)
                    continue;
                copy(g_szVoteMaps[g_iVoteMapsCount++], 31, line);
            }
            fclose(file);
        }
    }
    
    // Fallback если файл не найден или пуст
    if (g_iVoteMapsCount == 0) {
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_dust2night_go");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_mirage_go");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_overpass");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "de_inferno");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "de_ancient_csgo");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "de_dust2");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_nuke_winter");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "de_mirage");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_inferno");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_cbble");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_trainwinter_go");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "de_bank_csgo");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "css_miragewinter_go");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "cs_mansion");
        copy(g_szVoteMaps[g_iVoteMapsCount++], 31, "de_westwood");
    }
}

