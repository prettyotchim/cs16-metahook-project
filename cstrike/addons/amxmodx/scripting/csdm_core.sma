#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <fun>
#include <cstrike>
#include <nvault>
#include <xs>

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

#define MAX_MAPS 64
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
new g_pCvarValKillSound;
new g_pCvarKillVolume;
new g_pCvarCs2CleanKill;
new g_pCvarBotDifficulty;
new g_pCvarGameMode;
new g_pCvarSmartSpawn;
new g_pCvarHsRefill;
new g_pCvarBotsPaused;
new g_pCvarEndScreen;
new g_pCvarEndScreenTime;
new g_pCvarEndScreenActive;
new g_pCvarMapVoteTime;
new g_pCvarInfiniteAmmo;

// --- CS2 End-of-Match Top-5 Lineup ---
#define TASK_ENDSCREEN_HOLD        777
#define TASK_ENDSCREEN_END         778
#define TASK_ENDSCREEN_CHANGELEVEL 779
#define TASK_ENDSCREEN_VOTE        780
#define TASK_ENDSCREEN_VOTE_FINISH 781
#define TASK_ENDSCREEN_VOTE_END    782
#define ENDSCREEN_MAX_SLOTS 5
#define ENDVOTE_MAX_MAPS    3

new bool:g_bEndVoteActive = false;
new bool:g_bEndVoteRevealing = false;
new bool:g_bEndVotePreview = false;
new g_iEndVoteCount = 0;
new g_szEndVoteMaps[ENDVOTE_MAX_MAPS][32];
new g_iEndVoteChoice[33];
new g_szTargetChangeMap[64];

new bool:g_bEndScreenActive = false;
new bool:g_bEndScreenPreview = false;
new g_iEndScreenCount = 0;
new g_iEndScreenSlots[ENDSCREEN_MAX_SLOTS];
new g_iEndScreenAnim[ENDSCREEN_MAX_SLOTS];
new Float:g_fEndScreenSlotPos[ENDSCREEN_MAX_SLOTS][3];
new Float:g_fEndScreenSlotYaw[ENDSCREEN_MAX_SLOTS];
new Float:g_fEndScreenCurPos[ENDSCREEN_MAX_SLOTS][3];
new Float:g_fEndScreenCurYaw[ENDSCREEN_MAX_SLOTS];
new bool:g_bEndScreenWasBotFreeze = false;
new Float:g_fEndScreenCam[3];
new Float:g_fEndScreenLook[3];
new Float:g_fEndScreenOrigPos[33][3];
new Float:g_fEndScreenOrigAng[33][3];
new bool:g_bEndScreenWasAlive[33];
new g_iEndScreenSavedEffects[33];
new g_iEndScreenSavedSolid[33];
new g_iEndScreenSavedMovetype[33];
new g_szEndScreenNextMap[64];

stock GetGameMode() {
    return g_pCvarGameMode ? get_pcvar_num(g_pCvarGameMode) : get_cvar_num("amx_gamemode");
}

public plugin_natives() {
    register_native("csdm_is_protected", "native_csdm_is_protected", 0);
    register_native("csdm_get_player_weapons", "native_csdm_get_player_weapons", 0);
}

public native_csdm_is_protected(plugin_id, num_params) {
    new id = get_param(1);
    if (1 <= id <= 32) {
        return g_bProtected[id] ? 1 : 0;
    }
    return 0;
}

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
    bool:AR_BOT_ALLOWED,
    bool:AR_IS_SNIPER
};

#define GG_MASK_PRIMARIES 0x07F
#define GG_MASK_PISTOLS   0x380
#define GG_MASK_KNIFE     0x400
#define GG_MASK_ALL       0x7FF

new const g_ArmsRaceWeapons[][ArmsRaceWeaponData] = {
    // Основные оружия (bits 0..6, кол-во фрагов задаётся ползунками 1..10: обычное / снайперки)
    { "M4A1",         "weapon_m4a1",    AR_TYPE_PRIMARY, 2, 15, true,  false },
    { "AK-47",        "weapon_ak47",    AR_TYPE_PRIMARY, 2, 15, true,  false },
    { "AWP",          "weapon_awp",     AR_TYPE_PRIMARY, 2, 12, false, true  },
    { "Scout",        "weapon_scout",   AR_TYPE_PRIMARY, 2, 12, false, true  },
    { "FAMAS",        "weapon_famas",   AR_TYPE_PRIMARY, 2, 12, false, false },
    { "MP5 Navy",     "weapon_mp5navy", AR_TYPE_PRIMARY, 2, 12, true,  false },
    // Дробовик (bits 0..6, повышенный шанс наравне с винтовками)
    { "M3 Super90",   "weapon_m3",      AR_TYPE_PRIMARY, 2, 12, false, false },
    // Режим только с пистолетом (bits 7..9 — порядок совпадает с g_szSecondaryEnts, ВСЕГДА 1 фраг)
    { "Desert Eagle", "weapon_deagle",  AR_TYPE_PISTOL,  1, 6,  false, false },
    { "USP .45",      "weapon_usp",     AR_TYPE_PISTOL,  1, 5,  false, false },
    { "Glock 18",     "weapon_glock18", AR_TYPE_PISTOL,  1, 5,  false, false },
    // Режим только с ножом (bit 10, ВСЕГДА 1 фраг)
    { "Knife",        "weapon_knife",   AR_TYPE_KNIFE,   1, 4,  false, false }
};

#define NUM_ARMS_RACE_WEAPONS sizeof(g_ArmsRaceWeapons)

// Строго персональные настройки и состояние гонки вооружений (НИКОГДА не влияют на других игроков или ботов)
new bool:g_bArmsRaceEnabled[33];
new g_iArmsRaceMask[33];
new g_iArmsRaceRifleKills[33];
new g_iArmsRaceSniperKills[33];

new g_iArmsRaceWeapon[33];
new g_iArmsRaceKills[33];
new g_iArmsRaceAssignedSec[33];
new g_iArmsRaceSecLast[33];
new g_iArmsRaceSecStreak[33];

new g_iFakeTeam[33];
#define OFFSET_TEAM 114
#define OFFSET_MENU 205
#define EXTRA_OFFSET 5
#define MENU_CHOOSETEAM 1
#define MENU_CHOOSEAPPEARANCE 3
#define VGUI_MENU_CLASS_T 26
#define VGUI_MENU_CLASS_CT 27

new bool:g_bPendingAutoClass[33];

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
new bool:g_bM4A1Silencer[33];

public native_csdm_get_player_weapons(plugin_id, num_params) {
    new id = get_param(1);
    if (1 <= id <= 32) {
        set_param_byref(2, g_iPrimarySelected[id]);
        set_param_byref(3, g_iSecondarySelected[id]);
        return g_bHasWeaponsSelected[id] ? 1 : 0;
    }
    set_param_byref(2, 0);
    set_param_byref(3, 0);
    return 0;
}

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
    
    // Precache custom player models (human T = asuka, human CT = asuka_white)
    precache_model("models/player/asuka/asuka.mdl");
    precache_model("models/player/asuka_white/asuka_white.mdl");

    // Create missing team spawn entities BEFORE ServerActivate so ReGameDLL indexes them
    // in its EntityHashTable and counts m_iSpawnPointCount_Terrorist / _CT properly.
    new bool:bHasT = false, bool:bHasCT = false;
    if (CheckMapBspSpawns(bHasT, bHasCT) && (!bHasT || !bHasCT)) {
        LoadCustomSpawnsData();
        CreateMissingSpawnEntities(bHasT, bHasCT, "precache");
    }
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
    register_cvar("csdm_armsrace", "0");
    g_pCvarGameMode = register_cvar("amx_gamemode", "0");
    g_pCvarSmartSpawn = register_cvar("csdm_smart_spawn", "1");
    g_pCvarHsRefill = register_cvar("dm_hs_refill", "0");
    g_pCvarBotsPaused = register_cvar("amx_bots_paused", "0");
    g_pCvarEndScreen = register_cvar("csdm_endscreen", "1");
    g_pCvarEndScreenTime = register_cvar("csdm_endscreen_time", "8.0");
    g_pCvarEndScreenActive = register_cvar("csdm_endscreen_active", "0");
    g_pCvarMapVoteTime = register_cvar("csdm_mapvote_time", "5.0");
    g_pCvarInfiniteAmmo = get_cvar_pointer("mp_infinite_ammo");
    set_pcvar_num(g_pCvarEndScreenActive, 0);
    g_pCvarVisualSpawns = register_cvar("csdm_visual_spawns", "1");
    g_pCvarSpawnGlow = register_cvar("csdm_spawn_glow", "0");
    g_pCvarDamageIndicator = register_cvar("csdm_damage_indicator", "1");
    g_pCvarDmgSize = register_cvar("amx_dmg_size", "1");
    g_pCvarDmgScatter = register_cvar("amx_dmg_scatter", "1");
    g_pCvarDmgOpaque = register_cvar("amx_dmg_opaque", "1");
    g_pCvarHeadshotSound = register_cvar("csdm_hs_sound", "1");
    g_pCvarValKillSound = register_cvar("csdm_val_kill_sound", "1");
    g_pCvarKillVolume = register_cvar("csdm_kill_volume", "100");
    g_pCvarCs2CleanKill = register_cvar("csdm_cs2_clean_kill", "0");
    g_pCvarBotDifficulty = register_cvar("csdm_bot_difficulty", "4");
    g_pCvarCustomModels = register_cvar("csdm_custom_models", "1");
    g_pCvarDeagleBuff = register_cvar("csdm_deagle_buff", "1");
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_deagle", "OnDeaglePrimaryAttack_Pre", 0);
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_deagle", "OnDeaglePrimaryAttack_Post", 1);
    
    g_pCvarShotgunBuff = register_cvar("csdm_shotgun_buff", "1");
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_m3", "OnM3PrimaryAttack_Pre", 0);
    RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_m3", "OnM3PrimaryAttack_Post", 1);

    RegisterHam(Ham_Item_AddToPlayer, "weapon_m4a1", "OnM4A1_AddToPlayer_Post", 1);
    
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
    register_message(get_user_msgid("VGUIMenu"), "Message_VGUIMenu");
    register_message(get_user_msgid("ShowMenu"), "Message_ShowMenu");
    register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");
    register_message(get_user_msgid("ClCorpse"), "Message_ClCorpse");
    register_message(get_user_msgid("RoundTime"), "Message_RoundTime");
    
    // Хук для снятия защиты при стрельбе
    register_forward(FM_CmdStart, "Fwd_CmdStart");
    register_forward(FM_PlayerPreThink, "Fwd_EndScreen_PreThink", 0);
    register_forward(FM_PlayerPostThink, "Fwd_EndScreen_PostThink", 1);
    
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
    register_clcmd("csdm_set_m4a1_silencer", "Cmd_SetM4A1Silencer_Ext");
    register_clcmd("csdm_toggle_gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("csdm_set_gungame", "Cmd_SetGunGame_Ext");
    register_clcmd("csdm_set_gungame_cfg", "Cmd_SetGunGameConfig_Ext");
    register_clcmd("csdm_set_visual_spawns", "Cmd_SetVisualSpawns_Ext");
    register_concmd("csdm_set_smart_spawn", "Cmd_SetSmartSpawn_Ext");
    register_concmd("dm_set_hs_refill", "Cmd_SetHsRefill_Ext");
    register_clcmd("csdm_reload_spawns", "Cmd_ReloadSpawns");
    register_clcmd("amx_csdm_gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say /gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say_team /gungame", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say /gg", "Cmd_ToggleGunGame_Ext");
    register_clcmd("say_team /gg", "Cmd_ToggleGunGame_Ext");
    register_concmd("csdm_bot_add", "Cmd_BotAdd_Ext");
    register_concmd("csdm_bot_kick", "Cmd_BotKick_Ext");
    register_concmd("csdm_bot_kickall", "Cmd_BotKickAll_Ext");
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
    register_clcmd("csdm_mapvote", "Cmd_EndMapVote");
    register_clcmd("csdm_mapvote_cancel", "Cmd_EndMapVoteCancel");
    register_clcmd("say /testvote", "Cmd_TestEndMapVote");
    register_clcmd("say_team /testvote", "Cmd_TestEndMapVote");
    register_clcmd("amx_csdm_test_vote", "Cmd_TestEndMapVote");
    
    // Фикс для бесконечной смены команды (Only 1 team change is allowed)
    register_clcmd("chooseteam", "Cmd_TeamChange");
    register_clcmd("jointeam", "Cmd_TeamChange");
    register_clcmd("joinclass", "Cmd_JoinClass");
    register_clcmd("menuselect", "Cmd_JoinClass");
    register_clcmd("play", "Cmd_Play");
    register_clcmd("spawn", "Cmd_Play");
    register_clcmd("say /play", "Cmd_Play");
    register_clcmd("say /spawn", "Cmd_Play");
    register_clcmd("say /endscreen", "Cmd_EndScreenPreview");
    register_clcmd("say_team /endscreen", "Cmd_EndScreenPreview");
    register_clcmd("endscreen", "Cmd_EndScreenPreview");
    register_clcmd("amx_endscreen", "Cmd_EndScreenPreview");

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
    
    // Настраиваем сервер для CSDM только в режиме Deathmatch (amx_gamemode == 0)
    if (GetGameMode() == 0) {
        new dmTL = GetDmTimelimit();
        set_cvar_num("mp_timelimit", dmTL);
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
        server_cmd("mp_timelimit %d", dmTL);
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
    }
    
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

stock bool:IsNoAutoBotMap()
{
    static bool:s_bChecked = false;
    static bool:s_bResult = false;
    if (!s_bChecked) {
        new szMap[32];
        get_mapname(szMap, charsmax(szMap));
        s_bResult = (containi(szMap, "bhop_winter_odyssey") != -1);
        s_bChecked = true;
    }
    return s_bResult;
}

stock bool:IsBhopOdysseyZeusActive()
{
    return (IsNoAutoBotMap() && GetGameMode() == 0);
}

stock DisableHostageEntity(ent) {
    if (!pev_valid(ent)) {
        return;
    }
    // Never call EngFunc_RemoveEntity on hostage_entity:
    // ReGameDLL's CHostageManager keeps raw CHostage* pointers in m_hostage[].
    // Removing the entity frees pvPrivateData while leaving dangling pointers
    // that crash mp.dll (CBotManager::OnEvent -> m_improv) on cs_* maps (e.g. cs_japansion).
    set_pev(ent, pev_solid, SOLID_NOT);
    set_pev(ent, pev_movetype, MOVETYPE_NONE);
    set_pev(ent, pev_takedamage, DAMAGE_NO);
    set_pev(ent, pev_deadflag, DEAD_DEAD);
    set_pev(ent, pev_health, 0.0);
    set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
    set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_DORMANT);
    set_pev(ent, pev_nextthink, 0.0);
    engfunc(EngFunc_SetSize, ent, Float:{0.0, 0.0, 0.0}, Float:{0.0, 0.0, 0.0});
    engfunc(EngFunc_SetOrigin, ent, Float:{0.0, 0.0, -4096.0});
}

public Task_CleanMap() {
    new gamemode = GetGameMode();
    new ent = -1;
    new const szRemoveEntities[][] = {
        "func_bomb_target", "info_bomb_target", "hostage_entity",
        "func_hostage_rescue", "info_hostage_rescue", "info_vip_start",
        "func_vip_safetyzone", "func_escapezone", "func_buyzone",
        "armoury_entity"
    };
    
    for (new i = 0; i < sizeof(szRemoveEntities); i++) {
        // В режиме Retake (amx_gamemode == 1) сохраняем пленты C4
        if (gamemode == 1 && (equal(szRemoveEntities[i], "func_bomb_target") || equal(szRemoveEntities[i], "info_bomb_target"))) {
            continue;
        }
        new bool:bIsHostage = (equal(szRemoveEntities[i], "hostage_entity") != 0);
        ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szRemoveEntities[i])) > 0) {
            if (bIsHostage) {
                DisableHostageEntity(ent);
            } else {
                engfunc(EngFunc_RemoveEntity, ent);
            }
        }
    }
    
    CleanMapBarriers();
    
    if (gamemode != 0) {
        return;
    }
    
    // Блокируем естественное завершение раунда движком (дефолтный лимит 9 минут в CS 1.6)
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTime", 99999);
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTimeSecs", 99999);
    server_cmd("mp_freezetime 0");
    if (IsNoAutoBotMap()) {
        server_cmd("yb_quota_mode normal");
        if (cvar_exists("yb_quota")) set_cvar_num("yb_quota", 0);
        server_cmd("yb_quota 0");
        server_cmd("yb kickall");
    } else if (g_pCvarBotsPaused && get_pcvar_num(g_pCvarBotsPaused) > 0) {
        server_cmd("yb_quota_mode normal");
        server_cmd("yb_quota 0");
    } else {
        new defBots = GetDmDefaultBots();
        server_cmd("yb_quota_mode normal");
        if (cvar_exists("yb_quota")) set_cvar_num("yb_quota", defBots);
        server_cmd("yb_quota %d", defBots);
    }
    
    // Гарантируем лимит карты из настройки dm_timelimit (5..10 мин), даже если конфиги перезаписали его
    new dmTL = GetDmTimelimit();
    if (get_cvar_num("mp_timelimit") != dmTL) {
        set_cvar_num("mp_timelimit", dmTL);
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
    if (GetGameMode() != 0) return;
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
    if (g_pCvarEndScreenActive) {
        set_pcvar_num(g_pCvarEndScreenActive, 0);
    }
    if (g_bEndScreenActive && cvar_exists("yb_freeze_bots")) {
        set_cvar_num("yb_freeze_bots", g_bEndScreenWasBotFreeze ? 1 : 0);
    }
    SaveSettings();
    if (g_hVaultCsdm != INVALID_HANDLE) {
        nvault_close(g_hVaultCsdm);
        g_hVaultCsdm = INVALID_HANDLE;
    }
}

stock GetPlayerAuthKey(id, szOut[], maxLen) {
    get_user_authid(id, szOut, maxLen);
    if (equal(szOut, "STEAM_ID_LAN") || equal(szOut, "VALVE_ID_LAN") || !szOut[0]) {
        copy(szOut, maxLen, "LOCAL_PLAYER");
    }
}

stock SaveCsdmSettings(id) {
    if (is_user_bot(id) || g_hVaultCsdm == INVALID_HANDLE) return;
    
    new szAuth[35], szKey[64], szVal[16];
    GetPlayerAuthKey(id, szAuth, charsmax(szAuth));
    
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

    formatex(szKey, charsmax(szKey), "%s_m4silen", szAuth);
    nvault_set(g_hVaultCsdm, szKey, g_bM4A1Silencer[id] ? "1" : "0");

    formatex(szKey, charsmax(szKey), "%s_gg_on", szAuth);
    nvault_set(g_hVaultCsdm, szKey, g_bArmsRaceEnabled[id] ? "1" : "0");

    formatex(szKey, charsmax(szKey), "%s_gg_mask", szAuth);
    num_to_str(g_iArmsRaceMask[id], szVal, charsmax(szVal));
    nvault_set(g_hVaultCsdm, szKey, szVal);

    formatex(szKey, charsmax(szKey), "%s_gg_rkills", szAuth);
    num_to_str(g_iArmsRaceRifleKills[id], szVal, charsmax(szVal));
    nvault_set(g_hVaultCsdm, szKey, szVal);

    formatex(szKey, charsmax(szKey), "%s_gg_skills", szAuth);
    num_to_str(g_iArmsRaceSniperKills[id], szVal, charsmax(szVal));
    nvault_set(g_hVaultCsdm, szKey, szVal);
}

public client_putinserver(id) {
    g_bProtected[id] = false;
    g_bAutoEquip[id] = false;
    g_bHasWeaponsSelected[id] = false;
    g_bM4A1Silencer[id] = false;
    g_iPrimarySelected[id] = 0;
    g_iSecondarySelected[id] = 0;
    g_iFakeTeam[id] = 0;
    g_KillCount[id] = 0;
    g_bArmsRaceEnabled[id] = false;
    g_iArmsRaceMask[id] = GG_MASK_ALL;
    g_iArmsRaceRifleKills[id] = 2;
    g_iArmsRaceSniperKills[id] = 2;
    g_iArmsRaceWeapon[id] = -1;
    g_iArmsRaceKills[id] = 0;
    g_iArmsRaceAssignedSec[id] = -1;
    g_iArmsRaceSecLast[id] = -1;
    g_iArmsRaceSecStreak[id] = 0;
    g_bPlayerVoted[id] = false;
    g_flVoteMenuOpenTime[id] = 0.0;
    g_flMapsMenuOpenTime[id] = 0.0;
    g_iEndVoteChoice[id] = -1;
    g_iM3SavedFlags[id] = 0;
    g_bPendingAutoClass[id] = false;
    
    if (!is_user_bot(id)) {
        // Enforce native fast weapon switch and allow custom player models (asuka / asuka_white)
        client_cmd(id, "hud_fastswitch 1");
        client_cmd(id, "cl_minmodels 0");
        
        // Load saved weapons and auto-equip setting from vault
        if (g_hVaultCsdm != INVALID_HANDLE) {
            new szAuth[35], szKey[64], szVal[16];
            GetPlayerAuthKey(id, szAuth, charsmax(szAuth));
            
            formatex(szKey, charsmax(szKey), "%s_prim", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                g_iPrimarySelected[id] = clamp(str_to_num(szVal), 0, sizeof(g_szPrimaryEnts) - 1);
            }
            
            formatex(szKey, charsmax(szKey), "%s_sec", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                g_iSecondarySelected[id] = clamp(str_to_num(szVal), 0, sizeof(g_szSecondaryEnts) - 1);
            }
            
            formatex(szKey, charsmax(szKey), "%s_has_wpns", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal)) && str_to_num(szVal)) {
                g_bHasWeaponsSelected[id] = true;
                
                formatex(szKey, charsmax(szKey), "%s_auto", szAuth);
                if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                    g_bAutoEquip[id] = bool:str_to_num(szVal);
                } else {
                    g_bAutoEquip[id] = true;
                }
            }

            formatex(szKey, charsmax(szKey), "%s_m4silen", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                g_bM4A1Silencer[id] = bool:str_to_num(szVal);
            }

            formatex(szKey, charsmax(szKey), "%s_gg_on", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                g_bArmsRaceEnabled[id] = bool:str_to_num(szVal);
            }

            formatex(szKey, charsmax(szKey), "%s_gg_mask", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                new m = str_to_num(szVal) & GG_MASK_ALL;
                g_iArmsRaceMask[id] = (m > 0) ? m : GG_MASK_ALL;
            }

            formatex(szKey, charsmax(szKey), "%s_gg_rkills", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                g_iArmsRaceRifleKills[id] = clamp(str_to_num(szVal), 1, 10);
            }

            formatex(szKey, charsmax(szKey), "%s_gg_skills", szAuth);
            if (nvault_get(g_hVaultCsdm, szKey, szVal, charsmax(szVal))) {
                g_iArmsRaceSniperKills[id] = clamp(str_to_num(szVal), 1, 10);
            }
        }
    } else {
        // Если подключился бот во время идущей игры (только в DM), запускаем проверку для респавна
        if (GetGameMode() == 0) {
            set_task(0.5, "Task_CheckBotSpawn", id + 200);
        }
    }
}

public client_disconnected(id) {
    g_bProtected[id] = false;
    g_KillCount[id] = 0;
    g_bArmsRaceEnabled[id] = false;
    g_iArmsRaceMask[id] = GG_MASK_ALL;
    g_iArmsRaceRifleKills[id] = 2;
    g_iArmsRaceSniperKills[id] = 2;
    g_iArmsRaceWeapon[id] = -1;
    g_iArmsRaceKills[id] = 0;
    g_iArmsRaceAssignedSec[id] = -1;
    g_iArmsRaceSecLast[id] = -1;
    g_iArmsRaceSecStreak[id] = 0;
    g_bLastKillWasHeadshot[id] = false;
    g_bPlayerVoted[id] = false;
    g_flVoteMenuOpenTime[id] = 0.0;
    g_flMapsMenuOpenTime[id] = 0.0;
    g_iEndVoteChoice[id] = -1;
    if (g_bEndVoteActive && !g_bEndVoteRevealing) {
        BroadcastEndMapVoteState();
    }
    g_iM3SavedFlags[id] = 0;
    g_bPendingAutoClass[id] = false;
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
    if (GetGameMode() != 0) return;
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
    if (GetGameMode() != 0) return PLUGIN_CONTINUE;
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
    g_bProtected[victim] = false;
    if (GetGameMode() != 0) return;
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
    if (g_bMapChanging || g_bEndScreenActive || GetGameMode() != 0) return;
    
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
// МОДУЛЬ: Гонка вооружений (Arms Race) — СТРОГО ПЕРСОНАЛЬНО
// ----------------------------------------------------
stock bool:IsPlayerArmsRace(id) {
    return (1 <= id <= 32 && !is_user_bot(id) && g_bArmsRaceEnabled[id]);
}

stock GetArmsRaceMask(id) {
    new m = g_iArmsRaceMask[id] & GG_MASK_ALL;
    return (m > 0) ? m : GG_MASK_ALL;
}

stock GetArmsRaceReqKills(id, wIdx) {
    if (wIdx < 0 || wIdx >= NUM_ARMS_RACE_WEAPONS) return 1;
    if (g_ArmsRaceWeapons[wIdx][AR_TYPE] == AR_TYPE_PRIMARY) {
        if (g_ArmsRaceWeapons[wIdx][AR_IS_SNIPER]) {
            return clamp(g_iArmsRaceSniperKills[id], 1, 10);
        }
        return clamp(g_iArmsRaceRifleKills[id], 1, 10);
    }
    // Пистолеты и нож ВСЕГДА требуют 1 фраг
    return 1;
}

stock RestoreNormalLoadout(id, bool:preserveArmor = true) {
    if (!is_user_alive(id)) return;
    new curArmor = get_user_armor(id);
    new CsArmorType:armorType;
    cs_get_user_armor(id, armorType);

    strip_user_weapons(id);
    give_item(id, "weapon_knife");
    give_item(id, "item_assaultsuit");
    if (preserveArmor && curArmor > 0) {
        cs_set_user_armor(id, curArmor, armorType);
    }

    EquipPlayer(id);
    new pIdx = clamp(g_iPrimarySelected[id], 0, sizeof(g_szPrimaryEnts) - 1);
    engclient_cmd(id, g_szPrimaryEnts[pIdx]);
}

public Cmd_Drop(id) {
    if (IsPlayerArmsRace(id)) {
        return PLUGIN_HANDLED;
    }
    return PLUGIN_CONTINUE;
}

stock RollArmsRaceWeapon(id, prevIndex = -1) {
    new mask = GetArmsRaceMask(id);
    new totalWeight = 0;

    for (new i = 0; i < NUM_ARMS_RACE_WEAPONS; i++) {
        if (!(mask & (1 << i)))
            continue;
        if (i == prevIndex)
            continue;

        totalWeight += g_ArmsRaceWeapons[i][AR_WEIGHT_HUMAN];
    }

    // Фоллбэк: если в пуле выбрано только 1 оружие (совпало с prevIndex)
    if (totalWeight <= 0) {
        for (new i = 0; i < NUM_ARMS_RACE_WEAPONS; i++) {
            if (mask & (1 << i))
                return i;
        }
        return 0;
    }

    new randWeight = random_num(1, totalWeight);
    new currentWeight = 0;

    for (new i = 0; i < NUM_ARMS_RACE_WEAPONS; i++) {
        if (!(mask & (1 << i)))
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
    new mask = GetArmsRaceMask(id);
    new enabled[3], enabledCount = 0;

    // Биты пистолетов: 7=Deagle, 8=USP, 9=Glock18 (совпадает с g_szSecondaryEnts[0..2])
    for (new i = 0; i < numSec; i++) {
        if (mask & (1 << (7 + i))) {
            enabled[enabledCount++] = i;
        }
    }

    // Если все пистолеты отключены в пуле — выдаём выбранный игроком обычный пистолет в пару к винтовке
    if (enabledCount == 0) {
        new fallback = clamp(g_iSecondarySelected[id], 0, numSec - 1);
        g_iArmsRaceAssignedSec[id] = fallback;
        g_iArmsRaceSecLast[id] = fallback;
        g_iArmsRaceSecStreak[id] = 1;
        return fallback;
    }

    new candidate;
    if (enabledCount == 1) {
        candidate = enabled[0];
    } else if (g_iArmsRaceSecStreak[id] >= 2 && g_iArmsRaceSecLast[id] >= 0 && g_iArmsRaceSecLast[id] < numSec) {
        // Если один и тот же пистолет выпал уже 2 раза подряд, исключаем его
        new available[3], availCount = 0;
        for (new i = 0; i < enabledCount; i++) {
            if (enabled[i] != g_iArmsRaceSecLast[id]) {
                available[availCount++] = enabled[i];
            }
        }
        candidate = (availCount > 0) ? available[random_num(0, availCount - 1)] : enabled[random_num(0, enabledCount - 1)];
    } else {
        candidate = enabled[random_num(0, enabledCount - 1)];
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

    new reqKills = GetArmsRaceReqKills(id, wIdx);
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
    new mask = GetArmsRaceMask(id);
    if (wpnIdx < 0 || wpnIdx >= NUM_ARMS_RACE_WEAPONS || !(mask & (1 << wpnIdx))) {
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
        
        engclient_cmd(id, szEnt);
    }
    else if (type == AR_TYPE_PISTOL) {
        give_item(id, szEnt);
        new wpnId = get_weaponid(szEnt);
        if (wpnId) cs_set_user_bpammo(id, wpnId, 200);
        
        engclient_cmd(id, szEnt);
    }
    else if (type == AR_TYPE_KNIFE) {
        engclient_cmd(id, "weapon_knife");
    }
}

public OnPlayerSpawn_Post(id) {
    if (!is_user_alive(id)) return;
    if (g_bEndScreenActive) return;
    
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
    
    // В режимах Retake / Escalation (amx_gamemode != 0) CSDM уступает спавн, защиту и выдачу оружия
    if (GetGameMode() != 0) {
        g_bProtected[id] = false;
        return;
    }

    // На bhop_winter_odyssey в свободном режиме экипировкой и защитой управляет bhop_zeus_tag.amxx
    if (IsBhopOdysseyZeusActive()) {
        g_bProtected[id] = false;
        DoCustomSpawn(id);
        strip_user_weapons(id);
        give_item(id, "weapon_knife");
        if (is_user_bot(id)) {
            cs_set_user_model(id, (cs_get_user_team(id) == CS_TEAM_CT) ? "gsg9" : "leet");
        } else {
            ApplyHumanCustomModel(id, cs_get_user_team(id));
        }
        return;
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
    
    // 4. Ограничение моделей: боты получают фиксированные легкие модели (gsg9/leet), люди — T: asuka, CT: asuka_white
    if (is_user_bot(id)) {
        cs_set_user_model(id, (cs_get_user_team(id) == CS_TEAM_CT) ? "gsg9" : "leet");
    } else {
        ApplyHumanCustomModel(id, cs_get_user_team(id));
    }
    
    // Логика выдачи оружия (гонка вооружений — строго для конкретного игрока)
    if (IsPlayerArmsRace(id)) {
        new mask = GetArmsRaceMask(id);
        if (g_iArmsRaceWeapon[id] < 0 || g_iArmsRaceWeapon[id] >= NUM_ARMS_RACE_WEAPONS || !(mask & (1 << g_iArmsRaceWeapon[id]))) {
            g_iArmsRaceWeapon[id] = RollArmsRaceWeapon(id, -1);
            g_iArmsRaceKills[id] = 0;
            if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[id]][AR_TYPE] == AR_TYPE_PRIMARY) {
                RollArmsRaceSecondary(id);
            }
        }
        EquipArmsRaceWeapon(id, false);
        ShowArmsRaceStatus(id, false);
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
    if (IsBhopOdysseyZeusActive()) return;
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
    if (!is_user_alive(id) || GetGameMode() != 0 || IsBhopOdysseyZeusActive()) return;
    if (!g_pCvarInfiniteAmmo)
        g_pCvarInfiniteAmmo = get_cvar_pointer("mp_infinite_ammo");
    if (g_pCvarInfiniteAmmo && get_pcvar_num(g_pCvarInfiniteAmmo) >= 2)
        return; // ReGameDLL handles infinite bpammo natively without per-shot AMXX calls
    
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
    if (g_bEndScreenActive) {
        return HAM_SUPERCEDE;
    }
    if (GetGameMode() == 0) {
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
    if (GetGameMode() == 0 && get_pcvar_num(g_pCvarShotgunBuff) && is_user_alive(attacker) && is_user_alive(victim) && victim != attacker) {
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
    
    if (GetGameMode() == 0) {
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
    if (g_bEndScreenActive && is_user_connected(id)) {
        // Completely suppress movement, jumping, crouching, shooting, reloading
        set_uc(uc_handle, UC_Buttons, 0);
        set_uc(uc_handle, UC_ForwardMove, 0.0);
        set_uc(uc_handle, UC_SideMove, 0.0);
        set_uc(uc_handle, UC_UpMove, 0.0);
        set_uc(uc_handle, UC_Impulse, 0);

        for (new s = 0; s < g_iEndScreenCount; s++) {
            if (g_iEndScreenSlots[s] == id) {
                new Float:ang[3];
                ang[0] = 0.0;
                ang[1] = g_fEndScreenCurYaw[s];
                ang[2] = 0.0;
                set_uc(uc_handle, UC_ViewAngles, ang);
                break;
            }
        }
        return FMRES_HANDLED;
    }

    if (!is_user_alive(id) || !g_bProtected[id]) return FMRES_IGNORED;
    
    new button = get_uc(uc_handle, UC_Buttons);
    if (button & IN_ATTACK || button & IN_ATTACK2) {
        // Снимаем защиту, если игрок начал стрелять
        RemoveProtection(id);
    }
    
    return FMRES_IGNORED;
}

stock GetEndScreenSlotIndex(id) {
    for (new s = 0; s < g_iEndScreenCount; s++) {
        if (g_iEndScreenSlots[s] == id)
            return s;
    }
    return -1;
}

public Fwd_EndScreen_PreThink(id) {
    if (!g_bEndScreenActive || !is_user_connected(id)) return FMRES_IGNORED;

    // Clear all inputs & duck state so no bot can jump, crouch-float, or fire
    set_pev(id, pev_button, 0);
    set_pev(id, pev_oldbuttons, 0);
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
    set_pev(id, pev_flags, (pev(id, pev_flags) | FL_FROZEN) & ~FL_DUCKING);
    set_pev(id, pev_takedamage, DAMAGE_NO);
    if (is_user_alive(id)) {
        set_pdata_float(id, 83, 9999.0, EXTRA_OFFSET); // m_flNextAttack
    }

    new s = GetEndScreenSlotIndex(id);
    if (s >= 0) {
        new Float:ang[3];
        ang[0] = 0.0;
        ang[1] = g_fEndScreenCurYaw[s];
        ang[2] = 0.0;
        set_pev(id, pev_origin, g_fEndScreenCurPos[s]);
        set_pev(id, pev_angles, ang);
        set_pev(id, pev_v_angle, ang);
    }
    return FMRES_IGNORED;
}

public Fwd_EndScreen_PostThink(id) {
    if (!g_bEndScreenActive || !is_user_connected(id)) return FMRES_IGNORED;

    // Keep player frozen without spamming position/angle snaps every frame
    set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
    set_pev(id, pev_flags, (pev(id, pev_flags) | FL_FROZEN) & ~FL_DUCKING);
    return FMRES_IGNORED;
}

// ----------------------------------------------------
// МОДУЛЬ: Смена команды и модели игроков (только люди)
// ----------------------------------------------------
stock ApplyHumanCustomModel(id, CsTeams:team) {
    if (!is_user_connected(id) || is_user_bot(id)) return;
    if (get_pcvar_num(g_pCvarCustomModels)) {
        if (team == CS_TEAM_T) {
            cs_set_user_model(id, "asuka");
        } else if (team == CS_TEAM_CT) {
            cs_set_user_model(id, "asuka_white");
        }
    } else {
        cs_reset_user_model(id);
    }
}

public Message_VGUIMenu(msg_id, msg_dest, msg_entity) {
    new id = msg_entity;
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) {
        return PLUGIN_CONTINUE;
    }
    new menuId = get_msg_arg_int(1);
    if (menuId == VGUI_MENU_CLASS_T || menuId == VGUI_MENU_CLASS_CT) {
        // Пропускаем меню выбора скина/класса: оставляем только дефолтное меню выбора команды
        if (!g_bPendingAutoClass[id]) {
            g_bPendingAutoClass[id] = true;
            RequestFrame("Frame_AutoJoinClass", id);
        }
        return PLUGIN_HANDLED;
    }
    return PLUGIN_CONTINUE;
}

public Message_ShowMenu(msg_id, msg_dest, msg_entity) {
    new id = msg_entity;
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) {
        return PLUGIN_CONTINUE;
    }
    new szMenu[64];
    get_msg_arg_string(4, szMenu, charsmax(szMenu));
    if (contain(szMenu, "#Terrorist_Select") != -1 || contain(szMenu, "#CT_Select") != -1) {
        // Пропускаем текстовое меню выбора скина/класса (vgui_menus 0)
        if (!g_bPendingAutoClass[id]) {
            g_bPendingAutoClass[id] = true;
            RequestFrame("Frame_AutoJoinClass", id);
        }
        return PLUGIN_HANDLED;
    }
    return PLUGIN_CONTINUE;
}

public Frame_AutoJoinClass(id) {
    if (id < 1 || id > 32) return;
    g_bPendingAutoClass[id] = false;
    if (!is_user_connected(id) || is_user_bot(id)) return;

    new CsTeams:team = cs_get_user_team(id);
    if (team != CS_TEAM_T && team != CS_TEAM_CT) return;

    if (get_pdata_int(id, OFFSET_MENU, EXTRA_OFFSET) == MENU_CHOOSEAPPEARANCE) {
        engclient_cmd(id, "joinclass", "5");
    }

    ApplyHumanCustomModel(id, team);

    if (GetGameMode() == 0 && !g_bMapChanging && !g_bEndScreenActive && !is_user_alive(id)) {
        remove_task(id);
        set_task(0.2, "Task_Respawn", id);
    }
}

public Cmd_TeamChange(id) {
    if (GetGameMode() != 0) return PLUGIN_CONTINUE;
    if (is_user_connected(id)) {
        // Снимаем ограничение одной смены команды за раунд, позволяя движку штатно обработать jointeam / chooseteam
        set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
    }
    return PLUGIN_CONTINUE;
}

public Cmd_Play(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    if (GetGameMode() != 0) return PLUGIN_HANDLED;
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
    if (is_user_bot(id)) {
        cs_set_user_model(id, (team == CS_TEAM_T) ? "leet" : "gsg9");
    } else {
        ApplyHumanCustomModel(id, team);
    }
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
    if (GetGameMode() != 0) return PLUGIN_CONTINUE;
    if (!is_user_connected(id)) return PLUGIN_CONTINUE;
    if (get_pdata_int(id, OFFSET_MENU, EXTRA_OFFSET) == MENU_CHOOSETEAM) {
        set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
    }
    if (!is_user_alive(id)) {
        new CsTeams:team = cs_get_user_team(id);
        if (team == CS_TEAM_T || team == CS_TEAM_CT) {
            // Запускаем респавн с небольшой задержкой, чтобы движок успел перевести игрока в команду
            set_task(0.5, "Task_Respawn", id);
        }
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
    new menu = menu_create("\yCSDM: Гонка вооружений (только для вас)", "ArmsRaceMenu_Handler");
    
    new szItem[128];
    new wIdx = g_iArmsRaceWeapon[id];
    if (wIdx >= 0 && wIdx < NUM_ARMS_RACE_WEAPONS) {
        new reqKills = GetArmsRaceReqKills(id, wIdx);
        new type = g_ArmsRaceWeapons[wIdx][AR_TYPE];
        if (type == AR_TYPE_PRIMARY && g_iArmsRaceAssignedSec[id] >= 0 && g_iArmsRaceAssignedSec[id] < sizeof(g_szSecondaryNames)) {
            new sIdx = g_iArmsRaceAssignedSec[id];
            formatex(szItem, charsmax(szItem), "Оружие: \y%s + %s \d[%d/%d]\w",
                g_ArmsRaceWeapons[wIdx][AR_NAME],
                g_szSecondaryNames[sIdx],
                g_iArmsRaceKills[id],
                reqKills);
        } else {
            formatex(szItem, charsmax(szItem), "Оружие: \y%s \d[%d/%d]\w",
                g_ArmsRaceWeapons[wIdx][AR_NAME],
                g_iArmsRaceKills[id],
                reqKills);
        }
    } else {
        copy(szItem, charsmax(szItem), "Режим: \yГонка вооружений активна\w");
    }
    menu_additem(menu, szItem, "1");
    menu_additem(menu, "\rВыключить гонку вооружений \d(только для себя)\w", "2");
    menu_additem(menu, "Настройки сервера", "3");
    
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
        client_print(id, print_chat, "[CSDM] В режиме 'Гонка вооружений' оружие меняется автоматически за фраги!");
        ShowArmsRaceStatus(id, false);
    } else if (key == 2) {
        SetPlayerArmsRace(id, false, false);
    } else if (key == 3) {
        menu_destroy(menu);
        ShowSettingsMenu(id);
        return PLUGIN_HANDLED;
    }
    
    menu_destroy(menu);
    return PLUGIN_HANDLED;
}

public Cmd_Guns(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    if (GetGameMode() != 0) return PLUGIN_HANDLED;
    
    if (IsPlayerArmsRace(id)) {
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
    new gm = GetGameMode();
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new p = str_to_num(arg);
    if (arg[0] && p >= 0 && p < sizeof(g_szPrimaryEnts)) {
        g_iPrimarySelected[id] = p;
        g_bHasWeaponsSelected[id] = true;
        g_bAutoEquip[id] = true;
        SaveCsdmSettings(id);
        if (gm == 0 && !IsPlayerArmsRace(id)) {
            if (is_user_alive(id)) {
                EquipPlayerAfterSelect(id, true, false);
            }
            client_print(id, print_chat, "[CSDM] Выбрано основное оружие: %s", g_szPrimaryNames[p]);
        }
    }
    return PLUGIN_CONTINUE;
}

public Cmd_SetSecondary_Ext(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    new gm = GetGameMode();
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new s = str_to_num(arg);
    if (arg[0] && s >= 0 && s < sizeof(g_szSecondaryEnts)) {
        g_iSecondarySelected[id] = s;
        g_bHasWeaponsSelected[id] = true;
        g_bAutoEquip[id] = true;
        SaveCsdmSettings(id);
        if (gm == 0 && !IsPlayerArmsRace(id)) {
            if (is_user_alive(id)) {
                EquipPlayerAfterSelect(id, false, true);
            }
            client_print(id, print_chat, "[CSDM] Выбран пистолет: %s", g_szSecondaryNames[s]);
        }
    }
    return PLUGIN_CONTINUE;
}

public OnM4A1_AddToPlayer_Post(ent, id) {
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) return HAM_IGNORED;
    if (!pev_valid(ent)) return HAM_IGNORED;
    if (g_bM4A1Silencer[id]) {
        cs_set_weapon_silen(ent, 1, 0);
    }
    return HAM_IGNORED;
}

public Cmd_SetM4A1Silencer_Ext(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new bool:bEnable = (str_to_num(arg) != 0);
    g_bM4A1Silencer[id] = bEnable;
    SaveCsdmSettings(id);

    if (is_user_alive(id)) {
        new ent = find_ent_by_owner(-1, "weapon_m4a1", id);
        if (pev_valid(ent)) {
            cs_set_weapon_silen(ent, bEnable ? 1 : 0, 0);
            if (get_user_weapon(id) == CSW_M4A1) {
                ExecuteHamB(Ham_Item_Deploy, ent);
            }
        }
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetWeapons_Ext(id) {
    if (!is_user_connected(id)) return PLUGIN_HANDLED;
    new gm = GetGameMode();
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
        if (gm == 0 && !IsPlayerArmsRace(id)) {
            if (is_user_alive(id)) {
                EquipPlayerAfterSelect(id, true, false);
            }
            client_print(id, print_chat, "[CSDM] Оружие выбрано: %s + %s", g_szPrimaryNames[g_iPrimarySelected[id]], g_szSecondaryNames[g_iSecondarySelected[id]]);
        }
    }
    return PLUGIN_CONTINUE;
}

stock SetPlayerArmsRaceConfig(id, bool:bEnable, mask, rifleKills, sniperKills, bool:bSilent = false) {
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) {
        return;
    }

    mask &= GG_MASK_ALL;
    if (mask == 0) mask = GG_MASK_ALL;
    rifleKills = clamp(rifleKills, 1, 10);
    sniperKills = clamp(sniperKills, 1, 10);

    new bool:wasEnabled = g_bArmsRaceEnabled[id];
    new oldMask = g_iArmsRaceMask[id];
    new oldRifleKills = g_iArmsRaceRifleKills[id];
    new oldSniperKills = g_iArmsRaceSniperKills[id];

    g_bArmsRaceEnabled[id] = bEnable;
    g_iArmsRaceMask[id] = mask;
    g_iArmsRaceRifleKills[id] = rifleKills;
    g_iArmsRaceSniperKills[id] = sniperKills;

    if (wasEnabled != bEnable || oldMask != mask || oldRifleKills != rifleKills || oldSniperKills != sniperKills) {
        SaveCsdmSettings(id);
    }

    if (GetGameMode() != 0) {
        return;
    }

    if (bEnable != wasEnabled && !bSilent) {
        client_print(id, print_chat, "[CSDM] Персональная гонка вооружений %s!", bEnable ? "ВКЛЮЧЕНА" : "ВЫКЛЮЧЕНА");
    }

    if (!is_user_alive(id)) {
        if (bEnable && !wasEnabled) {
            g_iArmsRaceWeapon[id] = RollArmsRaceWeapon(id, -1);
            g_iArmsRaceKills[id] = 0;
            if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[id]][AR_TYPE] == AR_TYPE_PRIMARY) {
                RollArmsRaceSecondary(id);
            }
        }
        return;
    }

    if (bEnable && !wasEnabled) {
        g_iArmsRaceWeapon[id] = RollArmsRaceWeapon(id, -1);
        g_iArmsRaceKills[id] = 0;
        if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[id]][AR_TYPE] == AR_TYPE_PRIMARY) {
            RollArmsRaceSecondary(id);
        }
        EquipArmsRaceWeapon(id, true);
        if (!bSilent) ShowArmsRaceStatus(id, true);
    } else if (!bEnable && wasEnabled) {
        RestoreNormalLoadout(id, true);
    } else if (bEnable) {
        new curWpn = g_iArmsRaceWeapon[id];
        if (curWpn < 0 || curWpn >= NUM_ARMS_RACE_WEAPONS || !(mask & (1 << curWpn))) {
            new nextWpn = RollArmsRaceWeapon(id, curWpn);
            g_iArmsRaceWeapon[id] = nextWpn;
            g_iArmsRaceKills[id] = 0;
            if (g_ArmsRaceWeapons[nextWpn][AR_TYPE] == AR_TYPE_PRIMARY) {
                RollArmsRaceSecondary(id);
            }
            EquipArmsRaceWeapon(id, true);
            if (!bSilent) ShowArmsRaceStatus(id, true);
        } else if (g_ArmsRaceWeapons[curWpn][AR_TYPE] == AR_TYPE_PRIMARY) {
            new bool:reEquipped = false;
            new reqKills = GetArmsRaceReqKills(id, curWpn);
            if (g_iArmsRaceKills[id] >= reqKills) {
                new nextWpn = RollArmsRaceWeapon(id, curWpn);
                g_iArmsRaceWeapon[id] = nextWpn;
                g_iArmsRaceKills[id] = 0;
                if (g_ArmsRaceWeapons[nextWpn][AR_TYPE] == AR_TYPE_PRIMARY) {
                    RollArmsRaceSecondary(id);
                }
                EquipArmsRaceWeapon(id, true);
                if (!bSilent) ShowArmsRaceStatus(id, true);
                reEquipped = true;
            } else if ((mask & GG_MASK_PISTOLS) && (g_iArmsRaceAssignedSec[id] < 0 || !(mask & (1 << (7 + g_iArmsRaceAssignedSec[id]))))) {
                RollArmsRaceSecondary(id);
                EquipArmsRaceWeapon(id, true);
                reEquipped = true;
            }

            new bool:reqChanged = g_ArmsRaceWeapons[curWpn][AR_IS_SNIPER]
                ? (oldSniperKills != sniperKills)
                : (oldRifleKills != rifleKills);
            if (!reEquipped && reqChanged && !bSilent) {
                ShowArmsRaceStatus(id, false);
            }
        }
    }
}

stock SetPlayerArmsRace(id, bool:bEnable, bool:bSilent = false) {
    SetPlayerArmsRaceConfig(id, bEnable, GetArmsRaceMask(id), g_iArmsRaceRifleKills[id], g_iArmsRaceSniperKills[id], bSilent);
}

public Cmd_ToggleGunGame_Ext(id) {
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) return PLUGIN_HANDLED;
    SetPlayerArmsRace(id, !g_bArmsRaceEnabled[id], false);
    return PLUGIN_HANDLED;
}

public Cmd_SetGunGameConfig_Ext(id) {
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) return PLUGIN_HANDLED;
    if (read_argc() < 2) return PLUGIN_HANDLED;

    new argEn[8], argMask[16], argRKills[8], argSKills[8], argSilent[8];
    read_argv(1, argEn, charsmax(argEn));
    new bool:bEnable = (str_to_num(argEn) != 0);

    new mask = GetArmsRaceMask(id);
    if (read_argc() >= 3) {
        read_argv(2, argMask, charsmax(argMask));
        if (argMask[0]) {
            mask = str_to_num(argMask) & GG_MASK_ALL;
            if (mask == 0) mask = GG_MASK_ALL;
        }
    }

    new rifleKills = clamp(g_iArmsRaceRifleKills[id], 1, 10);
    if (read_argc() >= 4) {
        read_argv(3, argRKills, charsmax(argRKills));
        if (argRKills[0]) {
            rifleKills = clamp(str_to_num(argRKills), 1, 10);
        }
    }

    new sniperKills = clamp(g_iArmsRaceSniperKills[id], 1, 10);
    if (read_argc() >= 5) {
        read_argv(4, argSKills, charsmax(argSKills));
        if (argSKills[0]) {
            sniperKills = clamp(str_to_num(argSKills), 1, 10);
        }
    }

    new bool:bSilent = false;
    if (read_argc() >= 6) {
        read_argv(5, argSilent, charsmax(argSilent));
        bSilent = (str_to_num(argSilent) != 0);
    }

    SetPlayerArmsRaceConfig(id, bEnable, mask, rifleKills, sniperKills, bSilent);
    return PLUGIN_HANDLED;
}

public Cmd_SetVisualSpawns_Ext(id) {
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new val = str_to_num(arg);
    set_pcvar_num(g_pCvarVisualSpawns, val);
    return PLUGIN_HANDLED;
}

public Cmd_SetSmartSpawn_Ext(id) {
    if (read_argc() >= 2) {
        new arg[8];
        read_argv(1, arg, charsmax(arg));
        set_pcvar_num(g_pCvarSmartSpawn, clamp(str_to_num(arg), 0, 1));
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetHsRefill_Ext(id) {
    if (read_argc() >= 2) {
        new arg[8];
        read_argv(1, arg, charsmax(arg));
        set_pcvar_num(g_pCvarHsRefill, clamp(str_to_num(arg), 0, 1));
    }
    return PLUGIN_HANDLED;
}

public Cmd_SetGunGame_Ext(id) {
    if (id < 1 || id > 32 || !is_user_connected(id) || is_user_bot(id)) return PLUGIN_HANDLED;
    new arg[8];
    read_argv(1, arg, charsmax(arg));
    new bool:bAR = (str_to_num(arg) != 0);
    SetPlayerArmsRace(id, bAR, false);
    return PLUGIN_HANDLED;
}

public Cmd_BotAdd_Ext(id) {
    set_pcvar_num(g_pCvarBotsPaused, 0);
    if (GetGameMode() != 0) {
        return PLUGIN_CONTINUE;
    }
    new humanCount = 0, botCount = 0, maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (!is_user_connected(i)) continue;
        if (is_user_bot(i)) botCount++;
        else if (!is_user_hltv(i)) humanCount++;
    }
    new maxBots = max(0, maxp - humanCount);
    if (cvar_exists("yb_quota")) {
        new curQuota = get_cvar_num("yb_quota");
        new nextQ = min(maxBots, max(0, curQuota) + 1);
        set_cvar_num("yb_quota", nextQ);
        server_cmd("yb_quota_mode normal^n");
        server_cmd("yb_quota %d^n", nextQ);
    } else {
        server_cmd("yb add^n");
        server_cmd("bot_add^n");
    }
    if (id > 0 && is_user_connected(id)) {
        client_print(id, print_chat, "[CSDM] Добавлен бот");
    } else {
        server_print("[CSDM] Добавлен бот");
    }
    return PLUGIN_HANDLED;
}

public Cmd_BotKick_Ext(id) {
    new botTarget = 0;
    new botCount = 0;
    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (is_user_connected(i) && is_user_bot(i)) {
            botCount++;
            botTarget = i;
        }
    }
    new curQuota = cvar_exists("yb_quota") ? get_cvar_num("yb_quota") : botCount;
    new newQuota = max(0, curQuota - 1);
    if (cvar_exists("yb_quota")) {
        set_cvar_num("yb_quota", newQuota);
        server_cmd("yb_quota_mode normal^n");
        server_cmd("yb_quota %d^n", newQuota);
    }
    if (botTarget > 0) {
        server_cmd("kick #%d^n", get_user_userid(botTarget));
    } else {
        server_cmd("yb kick^n");
        server_cmd("bot_kick^n");
    }
    if (GetGameMode() != 0) {
        return PLUGIN_CONTINUE;
    }
    if (newQuota == 0 || botCount <= 1) {
        set_pcvar_num(g_pCvarBotsPaused, 1);
    }
    if (id > 0 && is_user_connected(id)) {
        client_print(id, print_chat, "[CSDM] Убран бот");
    } else {
        server_print("[CSDM] Убран бот");
    }
    return PLUGIN_HANDLED;
}

public Cmd_BotKickAll_Ext(id) {
    set_pcvar_num(g_pCvarBotsPaused, 1);
    server_cmd("yb_quota_mode normal^n");
    if (cvar_exists("yb_quota")) {
        set_cvar_num("yb_quota", 0);
    }
    server_cmd("yb_quota 0^n");
    server_cmd("yb kickall^n");
    server_cmd("bot_kickall^n");
    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (is_user_connected(i) && is_user_bot(i)) {
            server_cmd("kick #%d^n", get_user_userid(i));
        }
    }
    if (GetGameMode() != 0) {
        return PLUGIN_CONTINUE;
    }
    if (id > 0 && is_user_connected(id)) {
        client_print(id, print_chat, "[CSDM] Все боты убраны");
    } else {
        server_print("[CSDM] Все боты убраны");
    }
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
    
    if (IsPlayerArmsRace(id)) {
        menu_additem(menu, "Arms Race (You): \yON", "2");
    } else {
        menu_additem(menu, "Arms Race (You): \rOFF", "2");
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
        SetPlayerArmsRace(id, !g_bArmsRaceEnabled[id], false);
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
                } else {
                    ApplyHumanCustomModel(i, cs_get_user_team(i));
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
        fprintf(file, "csdm_armsrace 0^n");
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
    if (IsPlayerArmsRace(id)) {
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
}


// ----------------------------------------------------
// МОДУЛЬ: Кастомные Спавны (Custom Spawns)
// ----------------------------------------------------
stock bool:CheckMapBspSpawns(&bool:bHasT, &bool:bHasCT) {
    bHasT = false;
    bHasCT = false;

    new szMapName[32], szBsp[64];
    get_mapname(szMapName, charsmax(szMapName));
    formatex(szBsp, charsmax(szBsp), "maps/%s.bsp", szMapName);

    new fp = fopen(szBsp, "rb", true);
    if (!fp) {
        fp = fopen(szBsp, "rb");
    }
    if (!fp) {
        return false;
    }

    new ver = 0, entOff = 0, entLen = 0;
    if (!fread(fp, ver, BLOCK_INT) || !fread(fp, entOff, BLOCK_INT) || !fread(fp, entLen, BLOCK_INT)) {
        fclose(fp);
        server_print("[CSDM] CheckMapBspSpawns: failed reading header of %s", szBsp);
        return false;
    }

    if (ver != 30 || entOff < 12 || entLen <= 0 || entLen > 4 * 1024 * 1024) {
        fclose(fp);
        server_print("[CSDM] CheckMapBspSpawns: unexpected BSP header in %s (ver=%d off=%d len=%d)", szBsp, ver, entOff, entLen);
        return false;
    }

    if (fseek(fp, entOff, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }

    new const CHUNK_SIZE = 512;
    new const OVERLAP = 31;
    new szBuf[512 + 31 + 1];
    new overlapLen = 0;
    new remaining = entLen;

    while (remaining > 0 && !(bHasT && bHasCT)) {
        new toRead = (remaining < CHUNK_SIZE) ? remaining : CHUNK_SIZE;
        new nRead = fread_blocks(fp, szBuf[overlapLen], toRead, BLOCK_BYTE);
        if (nRead <= 0) {
            break;
        }
        remaining -= nRead;

        new total = overlapLen + nRead;
        for (new i = overlapLen; i < total; i++) {
            if (szBuf[i] == 0) {
                szBuf[i] = ' ';
            } else if (szBuf[i] >= 'A' && szBuf[i] <= 'Z') {
                szBuf[i] += ('a' - 'A');
            }
        }
        szBuf[total] = 0;

        if (!bHasT && contain(szBuf, "^"info_player_deathmatch^"") != -1) {
            bHasT = true;
        }
        if (!bHasCT && contain(szBuf, "^"info_player_start^"") != -1) {
            bHasCT = true;
        }

        if (remaining > 0 && !(bHasT && bHasCT)) {
            if (total > OVERLAP) {
                new startIdx = total - OVERLAP;
                for (new j = 0; j < OVERLAP; j++) {
                    szBuf[j] = szBuf[startIdx + j];
                }
                overlapLen = OVERLAP;
            } else {
                overlapLen = total;
            }
        }
    }

    fclose(fp);
    return true;
}

stock CreateEngineSpawnEntity(const szClass[], const Float:vRawOrigin[3], const Float:vAngles[3]) {
    new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, szClass));
    if (!pev_valid(ent)) {
        return 0;
    }
    set_pev(ent, pev_classname, szClass);
    new Float:vOrigin[3];
    vOrigin[0] = vRawOrigin[0];
    vOrigin[1] = vRawOrigin[1];
    vOrigin[2] = vRawOrigin[2] + 25.0;
    engfunc(EngFunc_SetOrigin, ent, vOrigin);
    set_pev(ent, pev_angles, vAngles);
    dllfunc(DLLFunc_Spawn, ent);
    return ent;
}

stock CreateMissingSpawnEntities(bool:bHasT, bool:bHasCT, const szContext[]) {
    if (g_iSpawnCount <= 0 || (bHasT && bHasCT)) {
        return;
    }

    new szMapName[32];
    get_mapname(szMapName, charsmax(szMapName));
    new createdT = 0, createdCT = 0;

    if (!bHasT && !bHasCT) {
        if (g_iSpawnCount == 1) {
            if (CreateEngineSpawnEntity("info_player_deathmatch", g_fSpawns[0], g_fSpawnAngles[0])) createdT++;
            if (CreateEngineSpawnEntity("info_player_start", g_fSpawns[0], g_fSpawnAngles[0])) createdCT++;
        } else {
            for (new i = 0; i < g_iSpawnCount; i++) {
                if (i % 2 == 0) {
                    if (CreateEngineSpawnEntity("info_player_deathmatch", g_fSpawns[i], g_fSpawnAngles[i])) createdT++;
                } else {
                    if (CreateEngineSpawnEntity("info_player_start", g_fSpawns[i], g_fSpawnAngles[i])) createdCT++;
                }
            }
        }
    } else if (!bHasT) {
        for (new i = 0; i < g_iSpawnCount; i++) {
            if (CreateEngineSpawnEntity("info_player_deathmatch", g_fSpawns[i], g_fSpawnAngles[i])) createdT++;
        }
    } else if (!bHasCT) {
        for (new i = 0; i < g_iSpawnCount; i++) {
            if (CreateEngineSpawnEntity("info_player_start", g_fSpawns[i], g_fSpawnAngles[i])) createdCT++;
        }
    }

    server_print("[CSDM] Created %d T + %d CT engine spawn entities (%s) for %s", createdT, createdCT, szContext, szMapName);
}

stock LoadCustomSpawnsData() {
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
    }
}

public LoadCustomSpawns() {
    LoadCustomSpawnsData();
    if (g_iSpawnCount > 0) {
        new bool:bHasT = (engfunc(EngFunc_FindEntityByString, -1, "classname", "info_player_deathmatch") > 0);
        new bool:bHasCT = (engfunc(EngFunc_FindEntityByString, -1, "classname", "info_player_start") > 0);
        if (!bHasT || !bHasCT) {
            CreateMissingSpawnEntities(bHasT, bHasCT, "init_fallback");
        }
    }
}

public Cmd_ReloadSpawns(id) {
    // Do not remove engine spawn entities: ReGameDLL tracks them in EntityHashTable
    // built during ServerActivate, and DoCustomSpawn() reads g_fSpawns[] directly.
    LoadCustomSpawnsData();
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
    
    // Smart Spawn Density (Tier 1 -> Tier 2 -> Tier 3 fallback) для ботов в DM
    if (GetGameMode() == 0 && get_pcvar_num(g_pCvarSmartSpawn) && is_user_bot(id)) {
        new humans[32], numHumans = 0;
        new Float:vHOrg[32][3], Float:vHEye[32][3], Float:vHFwd[32][3];
        new maxPlr = get_maxplayers();
        for (new h = 1; h <= maxPlr; h++) {
            if (is_user_alive(h) && h != id && !is_user_bot(h)) {
                humans[numHumans] = h;
                pev(h, pev_origin, vHOrg[numHumans]);
                new Float:vViewOfs[3], Float:vHAng[3];
                pev(h, pev_view_ofs, vViewOfs);
                xs_vec_add(vHOrg[numHumans], vViewOfs, vHEye[numHumans]);
                pev(h, pev_v_angle, vHAng);
                engfunc(EngFunc_MakeVectors, vHAng);
                global_get(glb_v_forward, vHFwd[numHumans]);
                numHumans++;
            }
        }
        
        if (numHumans > 0) {
            new tier1[MAX_SPAWNS], t1 = 0;
            new tier2[MAX_SPAWNS], t2 = 0;
            
            for (new idx = 0; idx < g_iSpawnCount; idx++) {
                new Float:vTest[3];
                vTest[0] = g_fSpawns[idx][0];
                vTest[1] = g_fSpawns[idx][1];
                vTest[2] = g_fSpawns[idx][2] + 15.0;
                
                if (!IsSpawnPointClear(id, vTest)) {
                    continue;
                }
                
                new Float:vChest[3];
                vChest[0] = vTest[0];
                vChest[1] = vTest[1];
                vChest[2] = vTest[2] + 24.0;
                
                new bool:bTooClose = false;
                new bool:bInRange = false;
                new bool:bOutsideFOV = true;
                new bool:bBlockedLOS = true;
                
                for (new k = 0; k < numHumans; k++) {
                    new Float:dist = get_distance_f(vTest, vHOrg[k]);
                    if (dist < 500.0) {
                        bTooClose = true;
                        break;
                    }
                    if (dist <= 1400.0) {
                        bInRange = true;
                    }
                    
                    new Float:vDir[3];
                    xs_vec_sub(vChest, vHEye[k], vDir);
                    if (xs_vec_len(vDir) > 1.0) {
                        xs_vec_normalize(vDir, vDir);
                        if (xs_vec_dot(vHFwd[k], vDir) >= 0.45) {
                            bOutsideFOV = false;
                        }
                    }
                    
                    engfunc(EngFunc_TraceLine, vHEye[k], vChest, IGNORE_MONSTERS, humans[k], 0);
                    new Float:frac;
                    get_tr2(0, TR_flFraction, frac);
                    if (frac >= 0.98) {
                        bBlockedLOS = false;
                    }
                }
                
                if (bTooClose || !bInRange || !bBlockedLOS) {
                    continue;
                }
                
                if (bOutsideFOV) {
                    tier1[t1++] = idx;
                } else {
                    tier2[t2++] = idx;
                }
            }
            
            if (t1 > 0) {
                chosenIndex = tier1[random_num(0, t1 - 1)];
            } else if (t2 > 0) {
                chosenIndex = tier2[random_num(0, t2 - 1)];
            }
        }
    }
    
    // Tier 3 (Классический fallback): физически свободный + дальше 600 юнитов от врагов
    if (chosenIndex == -1) {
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
    
    new gamemode = GetGameMode();
    new bool:bFFA = (gamemode == 0 && get_pcvar_num(g_pCvarFFA) != 0);
    new bool:isTeamKill = (!bFFA && cs_get_user_team(killer) == cs_get_user_team(victim));
    
    if (gamemode == 0) {
        if (IsPlayerArmsRace(killer) && !isTeamKill && is_user_alive(killer)) {
            new mask = GetArmsRaceMask(killer);
            if (g_iArmsRaceWeapon[killer] < 0 || g_iArmsRaceWeapon[killer] >= NUM_ARMS_RACE_WEAPONS || !(mask & (1 << g_iArmsRaceWeapon[killer]))) {
                g_iArmsRaceWeapon[killer] = RollArmsRaceWeapon(killer, -1);
                g_iArmsRaceKills[killer] = 0;
                if (g_ArmsRaceWeapons[g_iArmsRaceWeapon[killer]][AR_TYPE] == AR_TYPE_PRIMARY) {
                    RollArmsRaceSecondary(killer);
                }
            }
            
            g_iArmsRaceKills[killer]++;
            new curWpn = g_iArmsRaceWeapon[killer];
            new reqKills = GetArmsRaceReqKills(killer, curWpn);
            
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
        
        if (!isTeamKill && is_user_alive(killer) && !is_user_bot(killer)) {
            if (headshot && get_pcvar_num(g_pCvarHsRefill)) {
                // Headshot Refill: мгновенное пополнение магазинов основного и вторичного оружия + +25 HP (до 100)
                new hp = get_user_health(killer);
                set_user_health(killer, min(hp + 25, 100));
                
                new weapons[32], num;
                get_user_weapons(killer, weapons, num);
                for (new i = 0; i < num; i++) {
                    new wpn_id = weapons[i];
                    if (wpn_id == CSW_KNIFE || wpn_id == CSW_HEGRENADE || wpn_id == CSW_FLASHBANG || wpn_id == CSW_SMOKEGRENADE || wpn_id == CSW_C4) {
                        continue;
                    }
                    new wpn_name[32];
                    get_weaponname(wpn_id, wpn_name, charsmax(wpn_name));
                    new wpn_ent = fm_find_ent_by_owner(-1, wpn_name, killer);
                    if (wpn_ent > 0 && 1 <= wpn_id < sizeof(g_iMaxClip) && g_iMaxClip[wpn_id] > 0) {
                        cs_set_weapon_ammo(wpn_ent, g_iMaxClip[wpn_id]);
                    }
                }
            } else {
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
    
    new Float:vol = float(get_pcvar_num(g_pCvarKillVolume)) / 100.0;

    if (get_pcvar_num(g_pCvarValKillSound)) {
        new sound_path[64];
        formatex(sound_path, charsmax(sound_path), "valorant/%d/kill%d.wav", g_PlayerSeries[killer], kill_number);
        emit_sound(killer, CHAN_AUTO, sound_path, vol, ATTN_NORM, 0, PITCH_NORM);
    }
    
    if (headshot && get_pcvar_num(g_pCvarHeadshotSound)) {
        emit_sound(killer, CHAN_STATIC, "valorant/headshot.wav", vol, ATTN_NORM, 0, PITCH_NORM);
    }
    
    if (!get_pcvar_num(g_pCvarCs2CleanKill) && !is_user_bot(killer)) {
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
    if (GetGameMode() != 0 || !get_pcvar_num(g_pCvarDeagleBuff)) return HAM_IGNORED;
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
    if (GetGameMode() != 0 || !get_pcvar_num(g_pCvarDeagleBuff)) return;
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
    if (GetGameMode() != 0 || !get_pcvar_num(g_pCvarShotgunBuff)) return HAM_IGNORED;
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
    if (GetGameMode() != 0 || !get_pcvar_num(g_pCvarShotgunBuff)) return;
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

stock GetDmTimelimit() {
    if (cvar_exists("dm_timelimit")) {
        return clamp(get_cvar_num("dm_timelimit"), 5, 10);
    }
    return 10;
}

stock GetDmDefaultBots() {
    if (cvar_exists("dm_default_bots")) {
        return clamp(get_cvar_num("dm_default_bots"), 0, 20);
    }
    return 10;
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
    if (GetGameMode() != 0) {
        return;
    }
    
    // Поддерживаем серверный таймер раунда бесконечным, чтобы движок CS 1.6 не перезапускал раунд
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTime", 99999);
    set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTimeSecs", 99999);

    // Автоматическое воскрешение зависших мертвых ботов/игроков в командах на CSDM
    if (!g_bMapChanging && !g_bEndScreenActive) {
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
        
        // За 3 секунды до конца карты перехватываем смену ДО движкового mp_timelimit/nextmap.amxx,
        // чтобы гарантированно запустить Top-5 EndScreen и затем голосование за 3 карты!
        // ВАЖНО: НЕ выставляем g_bMapChanging = true до вызова SafeChangeLevel(), иначе SafeChangeLevel() выйдет сразу!
        if (timeleft <= 3 && !g_bMapChanging) {
            Ext_TriggerDmMapEnd();
        }
    }
}

public Ext_TriggerDmMapEnd() {
    if (g_bMapChanging)
        return 1;

    // Не даем движковому mp_timelimit выстрелить SVC_INTERMISSION во время показа Top-5 EndScreen и голосования
    set_cvar_num("mp_timelimit", 0);
    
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
    
    client_print(0, print_chat, "[CSDM] Время карты вышло! После итогов матча откроется голосование за следующую карту.");
    SafeChangeLevel(nextMap, true, true);
    return 1;
}

// ----------------------------------------------------
// МОДУЛЬ: Голосование за следующую карту (Legacy text menu disabled)
// ----------------------------------------------------
public StartMapVote() {
    return;
}

public ShowVoteConfirmMenu(id) {
    return;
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
    return;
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

    new timeleft = GetTimeRemaining();
    if (g_bEndVoteActive) {
        client_print(id, print_chat, "[CSDM] Голосование уже открыто на экране!");
    } else if (timeleft > 0) {
        client_print(id, print_chat, "[CSDM] Голосование за 3 карты откроется в конце матча (осталось: %d:%02d).", timeleft / 60, timeleft % 60);
    } else {
        client_print(id, print_chat, "[CSDM] Голосование за 3 карты откроется после итогов матча.");
    }
    return PLUGIN_HANDLED;
}

// ----------------------------------------------------
// МОДУЛЬ: Post-EndScreen 3-Map Vote Overlay (MetaHook MVOT)
// ----------------------------------------------------
stock BroadcastEndMapVoteStop() {
    for (new i = 1; i <= get_maxplayers(); i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            SendEndScreenDirector(i, "MVOT:0");
        }
    }
}

stock BroadcastEndMapVoteStart(Float:dur, bool:isPreview) {
    new pkt[180];
    new pos = formatex(pkt, charsmax(pkt), "MVOT:1:%.1f:%d", dur, isPreview ? 1 : 0);
    for (new m = 0; m < g_iEndVoteCount; m++) {
        if (pos + 2 < charsmax(pkt)) {
            pos += formatex(pkt[pos], charsmax(pkt) - pos, ":%s", g_szEndVoteMaps[m]);
        }
    }
    for (new i = 1; i <= get_maxplayers(); i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            SendEndScreenDirector(i, pkt);
        }
    }
}

stock BroadcastEndMapVoteState() {
    new pkt[190];
    new pos = formatex(pkt, charsmax(pkt), "MVOT:2:");
    new bool:first = true;
    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (!is_user_connected(i) || is_user_bot(i))
            continue;
        new choice = g_iEndVoteChoice[i];
        if (choice < 0 || choice >= g_iEndVoteCount)
            continue;
        if (pos + 8 >= charsmax(pkt))
            break;
        if (!first) {
            pkt[pos++] = ';';
            pkt[pos] = 0;
        }
        pos += formatex(pkt[pos], charsmax(pkt) - pos, "%d=%d", i, choice);
        first = false;
    }
    for (new i = 1; i <= maxp; i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            SendEndScreenDirector(i, pkt);
        }
    }
}

stock BroadcastEndMapVoteWinner(winnerIdx, const mapName[]) {
    new pkt[128];
    formatex(pkt, charsmax(pkt), "MVOT:3:%d:%s", winnerIdx, mapName);
    for (new i = 1; i <= get_maxplayers(); i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            SendEndScreenDirector(i, pkt);
        }
    }
}

#define MAP_TYPE_NONE      0
#define MAP_TYPE_CLASSIC   (1 << 0)
#define MAP_TYPE_CSS       (1 << 1)
#define MAP_TYPE_SMALL     (1 << 2)
#define MAP_TYPE_VALORANT  (1 << 3)
#define MAP_TYPE_SNOW      (1 << 4)

// Per-map vote weights (integer scale): slightly lower Valorant frequency while
// strictly keeping at most 1 map per category (incl. hybrid css_*_winter & cs_mansion).
// With current 28-map pool: P(Valorant in 3-map vote) drops from ~45.9% to ~42.5%,
// and P(2+ Valorant) drops from ~7.3% to 0%.
#define ENDVOTE_NORMAL_WEIGHT   100
#define ENDVOTE_VALORANT_WEIGHT 45

stock GetMapVoteTypeMask(const mapName[]) {
    new mask = MAP_TYPE_NONE;

    // 1. Classic
    if (equali(mapName, "de_dust2") ||
        equali(mapName, "de_mirage") ||
        equali(mapName, "de_inferno") ||
        equali(mapName, "de_tuscan") ||
        equali(mapName, "de_aztec") ||
        equali(mapName, "de_westwood") ||
        equali(mapName, "cs_mansion")) {
        mask |= MAP_TYPE_CLASSIC;
    }

    // 2. Counter-Strike: Source (CS:S / CS:GO ports)
    new len = strlen(mapName);
    if (equali(mapName, "de_ancient_csgo") ||
        equali(mapName, "de_bank_csgo") ||
        equali(mapName, "css_", 4) ||
        (len >= 5 && equali(mapName[len - 5], "_csgo"))) {
        mask |= MAP_TYPE_CSS;
    }

    // 3. Small
    if (equali(mapName, "cs_mansion") ||
        equali(mapName, "aim_training_outside") ||
        equali(mapName, "cs_japansion") ||
        equali(mapName, "gg_death-arena_cs16")) {
        mask |= MAP_TYPE_SMALL;
    }

    // 4. Valorant
    if (containi(mapName, "valorant") != -1) {
        mask |= MAP_TYPE_VALORANT;
    }

    // 5. Snow / Winter
    if (containi(mapName, "winter") != -1 ||
        containi(mapName, "xmas") != -1 ||
        containi(mapName, "snow") != -1 ||
        containi(mapName, "frost") != -1 ||
        containi(mapName, "ice") != -1 ||
        containi(mapName, "christmas") != -1) {
        mask |= MAP_TYPE_SNOW;
    }

    return mask;
}

stock PickRandomVoteMaps(outMaps[ENDVOTE_MAX_MAPS][32]) {
    new currentMap[32];
    get_mapname(currentMap, charsmax(currentMap));

    new candidates[MAX_MAPS];
    new candMasks[MAX_MAPS];
    new bool:candUsed[MAX_MAPS];
    new candCount = 0;

    // 1. Gather unique valid maps from rotation pool, excluding current map first
    for (new i = 0; i < g_iVoteMapsCount; i++) {
        if (!is_map_valid(g_szVoteMaps[i]))
            continue;
        if (equali(g_szVoteMaps[i], currentMap))
            continue;

        new bool:dup = false;
        for (new k = 0; k < candCount; k++) {
            if (equali(g_szVoteMaps[candidates[k]], g_szVoteMaps[i])) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            candidates[candCount] = i;
            candMasks[candCount] = GetMapVoteTypeMask(g_szVoteMaps[i]);
            candUsed[candCount] = false;
            candCount++;
        }
    }

    // 2. If fewer than 3 alternatives exist, also allow current map if valid
    if (candCount < ENDVOTE_MAX_MAPS && is_map_valid(currentMap)) {
        for (new i = 0; i < g_iVoteMapsCount; i++) {
            if (equali(g_szVoteMaps[i], currentMap)) {
                candidates[candCount] = i;
                candMasks[candCount] = GetMapVoteTypeMask(g_szVoteMaps[i]);
                candUsed[candCount] = false;
                candCount++;
                break;
            }
        }
    }

    // 3. Weighted pick without replacement of map types (max 1 per type, max 1 Valorant)
    new pick = (candCount < ENDVOTE_MAX_MAPS) ? candCount : ENDVOTE_MAX_MAPS;
    new pickedIdx[ENDVOTE_MAX_MAPS];
    new pickedCount = 0;
    new usedTypeMask = MAP_TYPE_NONE;
    new bool:pickedValorant = false;

    for (new slot = 0; slot < pick; slot++) {
        new eligIdx[MAX_MAPS];
        new eligWeight[MAX_MAPS];
        new eligCount = 0;
        new totalWeight = 0;

        // Primary pass: respect type bitmask (guarantees max 1 per type & max 1 Valorant)
        for (new k = 0; k < candCount; k++) {
            if (candUsed[k])
                continue;
            if ((candMasks[k] & usedTypeMask) != 0)
                continue;
            if (pickedValorant && (candMasks[k] & MAP_TYPE_VALORANT))
                continue;

            new w = (candMasks[k] & MAP_TYPE_VALORANT) ? ENDVOTE_VALORANT_WEIGHT : ENDVOTE_NORMAL_WEIGHT;
            eligIdx[eligCount] = k;
            eligWeight[eligCount] = w;
            totalWeight += w;
            eligCount++;
        }

        // Fallback pass 1 (only for custom maps.ini with < 3 distinct types):
        // keep max 1 Valorant if non-Valorant alternatives exist
        if (eligCount == 0) {
            for (new k = 0; k < candCount; k++) {
                if (candUsed[k])
                    continue;
                if (pickedValorant && (candMasks[k] & MAP_TYPE_VALORANT))
                    continue;

                new w = (candMasks[k] & MAP_TYPE_VALORANT) ? ENDVOTE_VALORANT_WEIGHT : ENDVOTE_NORMAL_WEIGHT;
                eligIdx[eligCount] = k;
                eligWeight[eligCount] = w;
                totalWeight += w;
                eligCount++;
            }
        }

        // Fallback pass 2: any remaining unused valid map
        if (eligCount == 0) {
            for (new k = 0; k < candCount; k++) {
                if (candUsed[k])
                    continue;
                new w = (candMasks[k] & MAP_TYPE_VALORANT) ? ENDVOTE_VALORANT_WEIGHT : ENDVOTE_NORMAL_WEIGHT;
                eligIdx[eligCount] = k;
                eligWeight[eligCount] = w;
                totalWeight += w;
                eligCount++;
            }
        }

        if (eligCount == 0 || totalWeight <= 0)
            break;

        new r = random_num(0, totalWeight - 1);
        new acc = 0;
        new chosen = eligIdx[eligCount - 1];
        for (new e = 0; e < eligCount; e++) {
            acc += eligWeight[e];
            if (r < acc) {
                chosen = eligIdx[e];
                break;
            }
        }

        candUsed[chosen] = true;
        usedTypeMask |= candMasks[chosen];
        if (candMasks[chosen] & MAP_TYPE_VALORANT)
            pickedValorant = true;
        pickedIdx[pickedCount++] = candidates[chosen];
    }

    // 4. Shuffle display order so Valorant / other types appear in unbiased card slots
    for (new i = pickedCount - 1; i > 0; i--) {
        new j = random_num(0, i);
        new tmp = pickedIdx[i];
        pickedIdx[i] = pickedIdx[j];
        pickedIdx[j] = tmp;
    }

    for (new m = 0; m < pickedCount; m++) {
        copy(outMaps[m], 31, g_szVoteMaps[pickedIdx[m]]);
    }

    if (pickedCount == 0) {
        copy(outMaps[0], 31, is_map_valid(currentMap) ? currentMap : "de_dust2");
        pickedCount = 1;
    }
    return pickedCount;
}

public StartEndMapVote(bool:isPreview) {
    if (g_bEndVoteActive)
        return;

    g_iEndVoteCount = PickRandomVoteMaps(g_szEndVoteMaps);
    g_bEndVoteActive = true;
    g_bEndVoteRevealing = false;
    g_bEndVotePreview = isPreview;

    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        g_iEndVoteChoice[i] = -1;
        if (is_user_connected(i) && !is_user_bot(i)) {
            show_menu(i, 0, "^n", 1);
            client_cmd(i, "spk events/tutor_msg.wav");
        }
    }

    new Float:voteDur = g_pCvarMapVoteTime ? get_pcvar_float(g_pCvarMapVoteTime) : 5.0;
    if (voteDur < 2.0) voteDur = 5.0;

    BroadcastEndMapVoteStart(voteDur, isPreview);

    remove_task(TASK_ENDSCREEN_VOTE_FINISH);
    remove_task(TASK_ENDSCREEN_VOTE_END);
    set_task(voteDur, "Task_FinishEndMapVote", TASK_ENDSCREEN_VOTE_FINISH);
}

public Task_StartEndMapVote() {
    StartEndMapVote(false);
}

public Cmd_EndMapVote(id) {
    if (!g_bEndVoteActive || g_bEndVoteRevealing)
        return PLUGIN_HANDLED;
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED;

    new arg[8];
    read_argv(1, arg, charsmax(arg));
    trim(arg);
    if (!arg[0])
        return PLUGIN_HANDLED;

    new slot = str_to_num(arg);
    if (slot < 0 || slot >= g_iEndVoteCount)
        return PLUGIN_HANDLED;

    if (g_iEndVoteChoice[id] != slot) {
        g_iEndVoteChoice[id] = slot;
        client_cmd(id, "spk buttons/blip1.wav");
        BroadcastEndMapVoteState();
    }
    return PLUGIN_HANDLED;
}

public Cmd_EndMapVoteCancel(id) {
    if (!g_bEndVoteActive || !g_bEndVotePreview)
        return PLUGIN_HANDLED;
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED;

    remove_task(TASK_ENDSCREEN_VOTE_FINISH);
    remove_task(TASK_ENDSCREEN_VOTE_END);
    g_bEndVoteActive = false;
    g_bEndVoteRevealing = false;
    g_bEndVotePreview = false;
    BroadcastEndMapVoteStop();
    return PLUGIN_HANDLED;
}

public Task_FinishEndMapVote() {
    if (!g_bEndVoteActive || g_bEndVoteRevealing)
        return;

    new votes[ENDVOTE_MAX_MAPS];
    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (!is_user_connected(i) || is_user_bot(i))
            continue;
        new choice = g_iEndVoteChoice[i];
        if (choice >= 0 && choice < g_iEndVoteCount) {
            votes[choice]++;
        }
    }

    new maxVotes = 0;
    for (new m = 0; m < g_iEndVoteCount; m++) {
        if (votes[m] > maxVotes) {
            maxVotes = votes[m];
        }
    }

    new tied[ENDVOTE_MAX_MAPS];
    new tiedCount = 0;
    for (new m = 0; m < g_iEndVoteCount; m++) {
        if (votes[m] == maxVotes) {
            tied[tiedCount++] = m;
        }
    }

    new winnerIdx = (tiedCount > 0) ? tied[random_num(0, tiedCount - 1)] : 0;
    g_bEndVoteRevealing = true;

    new winnerMap[32];
    copy(winnerMap, charsmax(winnerMap), g_szEndVoteMaps[winnerIdx]);
    BroadcastEndMapVoteWinner(winnerIdx, winnerMap);
    client_cmd(0, "spk events/tutor_msg.wav");

    if (maxVotes > 0) {
        if (tiedCount > 1) {
            client_print(0, print_chat, "[CSDM] Ничья (%d) — случайно выбрана карта: %s", maxVotes, winnerMap);
        } else {
            client_print(0, print_chat, "[CSDM] По итогам голосования выбрана карта: %s (голосов: %d)", winnerMap, maxVotes);
        }
    } else {
        client_print(0, print_chat, "[CSDM] Голосов нет — случайно выбрана карта: %s", winnerMap);
    }

    if (g_bEndVotePreview) {
        remove_task(TASK_ENDSCREEN_VOTE_END);
        set_task(2.0, "Task_StopEndMapVotePreview", TASK_ENDSCREEN_VOTE_END);
    } else {
        copy(g_szTargetChangeMap, charsmax(g_szTargetChangeMap), winnerMap);
        remove_task(TASK_ENDSCREEN_CHANGELEVEL);
        set_task(1.5, "Task_ExecuteChangelevel", TASK_ENDSCREEN_CHANGELEVEL);
    }
}

public Task_StopEndMapVotePreview() {
    g_bEndVoteActive = false;
    g_bEndVoteRevealing = false;
    g_bEndVotePreview = false;
    BroadcastEndMapVoteStop();
}

public Cmd_TestEndMapVote(id) {
    if (g_bMapChanging || g_bEndVoteActive)
        return PLUGIN_HANDLED;
    StartEndMapVote(true);
    return PLUGIN_HANDLED;
}

stock SendEndScreenDirector(id, const packet[]) {
    if (!is_user_connected(id) || is_user_bot(id))
        return;

    message_begin(MSG_ONE, 51, _, id); // SVC_DIRECTOR = 51
    write_byte(strlen(packet) + 31);
    write_byte(6);        // DRC_CMD_MESSAGE
    write_byte(0);        // effect
    write_long(0);        // color
    write_long(_:-2.0);   // off-screen x = -2.0
    write_long(_:-2.0);   // off-screen y = -2.0
    write_long(_:0.0);
    write_long(_:0.0);
    write_long(_:0.0);
    write_long(_:0.0);
    write_string(packet);
    message_end();
}

stock BroadcastEndScreenStop() {
    for (new i = 1; i <= get_maxplayers(); i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            SendEndScreenDirector(i, "ENDM:0");
        }
    }
}

stock bool:TraceSlotFloorAndClear(Float:sx, Float:sy, Float:refFloorZ, Float:outFloorZ[1], const Float:camPos[3]) {
    new Float:start[3], Float:end[3], Float:hit[3], Float:frac;
    new tr = create_tr2();

    // 1. Find floor Z below refFloorZ + 48
    start[0] = sx; start[1] = sy; start[2] = refFloorZ + 48.0;
    end[0]   = sx; end[1]   = sy; end[2]   = refFloorZ - 48.0;
    engfunc(EngFunc_TraceLine, start, end, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac >= 0.99 || get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid)) {
        free_tr2(tr);
        return false;
    }
    get_tr2(tr, TR_vecEndPos, hit);
    new Float:slotFloorZ = hit[2];
    if (floatabs(slotFloorZ - refFloorZ) > 24.0) {
        free_tr2(tr);
        return false;
    }

    // 2. Check standing human hull fits cleanly
    new Float:hullCenter[3];
    hullCenter[0] = sx;
    hullCenter[1] = sy;
    hullCenter[2] = slotFloorZ + 38.0;
    engfunc(EngFunc_TraceHull, hullCenter, hullCenter, IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
    if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid)) {
        free_tr2(tr);
        return false;
    }

    // 3. Ceiling clearance above head
    start[0] = sx; start[1] = sy; start[2] = slotFloorZ + 36.0;
    end[0]   = sx; end[1]   = sy; end[2]   = slotFloorZ + 92.0;
    engfunc(EngFunc_TraceLine, start, end, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac < 0.85) {
        free_tr2(tr);
        return false;
    }

    // 4. Line of sight from camera to chest and head
    new Float:chest[3], Float:head[3];
    chest[0] = sx; chest[1] = sy; chest[2] = slotFloorZ + 28.0;
    head[0]  = sx; head[1]  = sy; head[2]  = slotFloorZ + 56.0;

    engfunc(EngFunc_TraceLine, camPos, chest, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac < 0.99) {
        free_tr2(tr);
        return false;
    }

    engfunc(EngFunc_TraceLine, camPos, head, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac < 0.99) {
        free_tr2(tr);
        return false;
    }

    free_tr2(tr);
    outFloorZ[0] = slotFloorZ;
    return true;
}

stock bool:TryBuildLineupAt(const Float:anchor[3], Float:yawDeg, Float:camDist, Float:latStep, Float:fwdStep, Float:outCam[3], Float:outLook[3], Float:outSlots[ENDSCREEN_MAX_SLOTS][3]) {
    new Float:rad = yawDeg * 0.0174532925;
    new Float:fwdX = floatcos(rad);
    new Float:fwdY = floatsin(rad);
    new Float:rightX = fwdY;
    new Float:rightY = -fwdX;

    // CS2 V-shape formation relative to anchor (slot 0 = MVP front center)
    static const Float:s_latMul[ENDSCREEN_MAX_SLOTS] = { 0.0, -1.0,  1.0, -2.0,  2.0 };
    static const Float:s_fwdMul[ENDSCREEN_MAX_SLOTS] = { 0.0,  1.0,  1.0,  2.1,  2.1 };

    new tr = create_tr2();
    new Float:start[3], Float:end[3], Float:hit[3], Float:frac;

    // Find floor under anchor
    start[0] = anchor[0]; start[1] = anchor[1]; start[2] = anchor[2] + 32.0;
    end[0]   = anchor[0]; end[1]   = anchor[1]; end[2]   = anchor[2] - 160.0;
    engfunc(EngFunc_TraceLine, start, end, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac >= 0.99 || get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid)) {
        free_tr2(tr);
        return false;
    }
    get_tr2(tr, TR_vecEndPos, hit);
    new Float:floorZ = hit[2];

    // Camera position in front of the lineup looking toward +fwd (heroic slightly lower CS2 angle)
    outCam[0] = anchor[0] - fwdX * camDist;
    outCam[1] = anchor[1] - fwdY * camDist;
    outCam[2] = floorZ + 34.0;

    // Ensure camera is in open space and clear from anchor chest (including pullback room)
    engfunc(EngFunc_TraceHull, outCam, outCam, IGNORE_MONSTERS, HULL_POINT, 0, tr);
    if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid)) {
        free_tr2(tr);
        return false;
    }

    start[0] = anchor[0]; start[1] = anchor[1]; start[2] = floorZ + 36.0;
    engfunc(EngFunc_TraceLine, start, outCam, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac < 0.99) {
        free_tr2(tr);
        return false;
    }

    // Reserve pullback + subtle arc clearance so smooth camera drift never clips a wall
    new Float:camBack[3];
    camBack[0] = outCam[0] - fwdX * 30.0;
    camBack[1] = outCam[1] - fwdY * 30.0;
    camBack[2] = outCam[2] + 8.0;
    engfunc(EngFunc_TraceLine, outCam, camBack, IGNORE_MONSTERS, 0, tr);
    get_tr2(tr, TR_flFraction, frac);
    if (frac < 0.99) {
        free_tr2(tr);
        return false;
    }
    free_tr2(tr);

    // Check all 5 slots
    new Float:slotFloorZ[1];
    for (new s = 0; s < ENDSCREEN_MAX_SLOTS; s++) {
        new Float:sx = anchor[0] + rightX * (s_latMul[s] * latStep) + fwdX * (s_fwdMul[s] * fwdStep);
        new Float:sy = anchor[1] + rightY * (s_latMul[s] * latStep) + fwdY * (s_fwdMul[s] * fwdStep);
        if (!TraceSlotFloorAndClear(sx, sy, floorZ, slotFloorZ, outCam)) {
            return false;
        }
        outSlots[s][0] = sx;
        outSlots[s][1] = sy;
        outSlots[s][2] = slotFloorZ[0] + 36.0;
    }

    // Look point frames full bodies + cards with minimal empty floor/sky
    outLook[0] = anchor[0] + fwdX * (fwdStep * 0.7);
    outLook[1] = anchor[1] + fwdY * (fwdStep * 0.7);
    outLook[2] = floorZ + 32.0;
    return true;
}

stock FindEndScreenSpot(Float:outCam[3], Float:outLook[3], Float:outSlots[ENDSCREEN_MAX_SLOTS][3]) {
    new Float:candidates[64][3];
    new candCount = 0;

    // 1. Collect random spawn points from CSDM spawns
    if (g_iSpawnCount > 0) {
        new tries = (g_iSpawnCount < 48) ? g_iSpawnCount : 48;
        for (new i = 0; i < tries && candCount < 64; i++) {
            new idx = random_num(0, g_iSpawnCount - 1);
            candidates[candCount][0] = g_fSpawns[idx][0];
            candidates[candCount][1] = g_fSpawns[idx][1];
            candidates[candCount][2] = g_fSpawns[idx][2];
            candCount++;
        }
    }

    // 2. Supplement with map spawns if needed
    if (candCount < 16) {
        new ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_deathmatch")) > 0 && candCount < 64) {
            pev(ent, pev_origin, candidates[candCount]);
            candCount++;
        }
        ent = -1;
        while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "info_player_start")) > 0 && candCount < 64) {
            pev(ent, pev_origin, candidates[candCount]);
            candCount++;
        }
    }

    // 3. Try wide heroic CS2 spacing first, then tighter fallback spacing
    for (new pass = 0; pass < 2; pass++) {
        new Float:camDist = (pass == 0) ? 162.0 : 142.0;
        new Float:latStep = (pass == 0) ? 62.0  : 50.0;
        new Float:fwdStep = (pass == 0) ? 26.0  : 20.0;

        for (new c = 0; c < candCount; c++) {
            new Float:baseYaw = float(random_num(0, 359));
            for (new d = 0; d < 8; d++) {
                new Float:yaw = baseYaw + float(d) * 45.0;
                if (TryBuildLineupAt(candidates[c], yaw, camDist, latStep, fwdStep, outCam, outLook, outSlots)) {
                    return 1;
                }
            }
        }
    }

    // 4. Emergency fallback around first available spawn or alive player
    new Float:fb[3];
    if (candCount > 0) {
        fb[0] = candidates[0][0]; fb[1] = candidates[0][1]; fb[2] = candidates[0][2];
    } else {
        for (new i = 1; i <= get_maxplayers(); i++) {
            if (is_user_alive(i)) {
                pev(i, pev_origin, fb);
                break;
            }
        }
    }
    outCam[0] = fb[0] - 160.0; outCam[1] = fb[1]; outCam[2] = fb[2] + 12.0;
    outLook[0] = fb[0]; outLook[1] = fb[1]; outLook[2] = fb[2] - 4.0;
    static const Float:s_fbLat[ENDSCREEN_MAX_SLOTS] = { 0.0, -40.0, 40.0, -80.0, 80.0 };
    static const Float:s_fbFwd[ENDSCREEN_MAX_SLOTS] = { 0.0, 16.0, 16.0, 34.0, 34.0 };
    for (new s = 0; s < ENDSCREEN_MAX_SLOTS; s++) {
        outSlots[s][0] = fb[0] + s_fbFwd[s];
        outSlots[s][1] = fb[1] - s_fbLat[s];
        outSlots[s][2] = fb[2];
    }
    return 0;
}

stock RankTopPlayers(outIds[ENDSCREEN_MAX_SLOTS]) {
    new players[32], pCount = 0;
    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (!is_user_connected(i) || is_user_hltv(i)) continue;
        new CsTeams:tm = cs_get_user_team(i);
        if (tm != CS_TEAM_T && tm != CS_TEAM_CT) continue;
        players[pCount++] = i;
    }

    // Pass 1: Humans strictly take priority over bots!
    // Within humans (and within bots), sort by frags DESC, deaths ASC, id ASC.
    // -> <=5 humans: all humans guaranteed on podium + top bots fill remaining slots
    // -> >=6 humans: strictly the 5 best humans take all 5 slots (0 bots)
    for (new a = 0; a < pCount - 1; a++) {
        for (new b = a + 1; b < pCount; b++) {
            new idA = players[a], idB = players[b];
            new bool:botA = bool:is_user_bot(idA);
            new bool:botB = bool:is_user_bot(idB);
            new bool:swap = false;
            if (botA && !botB) {
                swap = true;
            } else if (botA == botB) {
                new frA = get_user_frags(idA), frB = get_user_frags(idB);
                new dtA = get_user_deaths(idA), dtB = get_user_deaths(idB);
                if (frB > frA) swap = true;
                else if (frB == frA && dtB < dtA) swap = true;
                else if (frB == frA && dtB == dtA && idB < idA) swap = true;
            }
            if (swap) {
                players[a] = idB;
                players[b] = idA;
            }
        }
    }

    new count = (pCount < ENDSCREEN_MAX_SLOTS) ? pCount : ENDSCREEN_MAX_SLOTS;
    for (new i = 0; i < count; i++) {
        outIds[i] = players[i];
    }

    // Pass 2: Order the selected Top-5 honestly by match score (frags DESC, deaths ASC, human tiebreaker)
    // so the real top fragger sits in the #1 MVP center slot.
    for (new a = 0; a < count - 1; a++) {
        for (new b = a + 1; b < count; b++) {
            new idA = outIds[a], idB = outIds[b];
            new frA = get_user_frags(idA), frB = get_user_frags(idB);
            new dtA = get_user_deaths(idA), dtB = get_user_deaths(idB);
            new bool:botA = bool:is_user_bot(idA);
            new bool:botB = bool:is_user_bot(idB);
            new bool:swap = false;
            if (frB > frA) swap = true;
            else if (frB == frA && dtB < dtA) swap = true;
            else if (frB == frA && dtB == dtA && botA && !botB) swap = true;
            else if (frB == frA && dtB == dtA && botA == botB && idB < idA) swap = true;
            if (swap) {
                outIds[a] = idB;
                outIds[b] = idA;
            }
        }
    }
    return count;
}

stock ApplyEndScreenHold() {
    for (new s = 0; s < g_iEndScreenCount; s++) {
        new id = g_iEndScreenSlots[s];
        if (!is_user_connected(id)) continue;

        new Float:ang[3];
        ang[0] = 0.0;
        ang[1] = g_fEndScreenSlotYaw[s];
        ang[2] = 0.0;

        set_pev(id, pev_origin, g_fEndScreenSlotPos[s]);
        set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
        set_pev(id, pev_angles, ang);
        set_pev(id, pev_v_angle, ang);
        set_pev(id, pev_movetype, MOVETYPE_NONE);
        set_pev(id, pev_solid, SOLID_NOT);
        set_pev(id, pev_flags, (pev(id, pev_flags) | FL_FROZEN) & ~FL_DUCKING);
        set_pev(id, pev_effects, pev(id, pev_effects) & ~EF_NODRAW);
        set_pev(id, pev_takedamage, DAMAGE_NO);
        set_pev(id, pev_gravity, 0.0);
        set_pev(id, pev_sequence, 1);
        set_pev(id, pev_gaitsequence, 1);
    }
}

public Task_EndScreenHold() {
    if (!g_bEndScreenActive) {
        remove_task(TASK_ENDSCREEN_HOLD);
        return;
    }
    ApplyEndScreenHold();
}

public StartEndScreen(const nextMap[], Float:duration, bool:isPreview) {
    if (g_bEndScreenActive) return;

    g_bEndScreenActive = true;
    g_bEndScreenPreview = isPreview;
    if (g_pCvarEndScreenActive) {
        set_pcvar_num(g_pCvarEndScreenActive, 1);
    }
    // Disable engine mp_timelimit during real Top-5 EndScreen so ReGameDLL never fires SVC_INTERMISSION
    // (which opens the default VGUI2 scoreboard over our lineup). Next map restores mp_timelimit from config.
    if (!isPreview) {
        set_cvar_num("mp_timelimit", 0);
    }
    copy(g_szEndScreenNextMap, charsmax(g_szEndScreenNextMap), nextMap);

    // Freeze YaPB bot AI so bots stop aiming/shooting/crouching during the lineup
    g_bEndScreenWasBotFreeze = false;
    if (cvar_exists("yb_freeze_bots")) {
        g_bEndScreenWasBotFreeze = (get_cvar_num("yb_freeze_bots") != 0);
        set_cvar_num("yb_freeze_bots", 1);
    }

    // Save current states so preview can cleanly restore everyone
    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        remove_task(i);
        if (!is_user_connected(i)) continue;
        pev(i, pev_origin, g_fEndScreenOrigPos[i]);
        pev(i, pev_angles, g_fEndScreenOrigAng[i]);
        g_bEndScreenWasAlive[i] = bool:is_user_alive(i);
        g_iEndScreenSavedEffects[i] = pev(i, pev_effects);
        g_iEndScreenSavedSolid[i] = pev(i, pev_solid);
        g_iEndScreenSavedMovetype[i] = pev(i, pev_movetype);
    }

    // 1. Pick Top 5 players by DM rating (frags DESC, deaths ASC)
    g_iEndScreenCount = RankTopPlayers(g_iEndScreenSlots);

    // Assign 5 distinct shuffled Mixamo emotes (0..12):
    // 0:Hip Hop, 1:Shuffling, 2:Brooklyn Uprock, 3:Flair, 4:Breakdance Freeze, 5:Backflip,
    // 6:Silly Dance, 7:Taunt, 8:Situps, 9:Fist Fight, 10:Hit To The Legs, 11:Crouch Stand, 12:Praying
    new animPool[13] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    for (new i = 12; i > 0; i--) {
        new j = random_num(0, i);
        new tmp = animPool[i];
        animPool[i] = animPool[j];
        animPool[j] = tmp;
    }
    // Guarantee #1 MVP gets a standout dance or trick (0..5)
    if (animPool[0] > 5) {
        new swapIdx = -1;
        for (new i = 1; i < 13; i++) {
            if (animPool[i] <= 5) { swapIdx = i; break; }
        }
        if (swapIdx >= 0) {
            new tmp = animPool[0];
            animPool[0] = animPool[swapIdx];
            animPool[swapIdx] = tmp;
        }
    }
    for (new s = 0; s < ENDSCREEN_MAX_SLOTS; s++) {
        g_iEndScreenAnim[s] = animPool[s];
    }

    // 2. Find random open spot on the map with clear sightline for camera & all 5 slots
    FindEndScreenSpot(g_fEndScreenCam, g_fEndScreenLook, g_fEndScreenSlotPos);

    // 3. Respawn any dead Top-5 players & compute yaw facing the camera
    new bool:inTop[33];
    for (new s = 0; s < g_iEndScreenCount; s++) {
        new id = g_iEndScreenSlots[s];
        inTop[id] = true;
        if (!is_user_alive(id)) {
            set_pdata_int(id, 125, get_pdata_int(id, 125, EXTRA_OFFSET) & ~(1<<8), EXTRA_OFFSET);
            set_pdata_int(id, 121, 0, EXTRA_OFFSET);
            ExecuteHamB(Ham_CS_RoundRespawn, id);
        }
        new Float:dx = g_fEndScreenCam[0] - g_fEndScreenSlotPos[s][0];
        new Float:dy = g_fEndScreenCam[1] - g_fEndScreenSlotPos[s][1];
        g_fEndScreenSlotYaw[s] = floatatan2(dy, dx, degrees);
        g_fEndScreenCurPos[s][0] = g_fEndScreenSlotPos[s][0];
        g_fEndScreenCurPos[s][1] = g_fEndScreenSlotPos[s][1];
        g_fEndScreenCurPos[s][2] = g_fEndScreenSlotPos[s][2];
        g_fEndScreenCurYaw[s] = g_fEndScreenSlotYaw[s];
        set_pdata_float(id, 83, 9999.0, EXTRA_OFFSET);
    }

    // 4. Freeze & hide non-Top-5 players
    for (new i = 1; i <= maxp; i++) {
        if (!is_user_connected(i) || inTop[i]) continue;
        set_pev(i, pev_velocity, Float:{0.0, 0.0, 0.0});
        set_pev(i, pev_movetype, MOVETYPE_NONE);
        set_pev(i, pev_solid, SOLID_NOT);
        set_pev(i, pev_flags, (pev(i, pev_flags) | FL_FROZEN) & ~FL_DUCKING);
        set_pev(i, pev_effects, pev(i, pev_effects) | EF_NODRAW);
        set_pev(i, pev_takedamage, DAMAGE_NO);
        if (is_user_alive(i)) {
            set_pdata_float(i, 83, 9999.0, EXTRA_OFFSET);
        }
    }

    // 5. Place & freeze Top 5 ONCE cleanly (no repeating timer snapping — client-side valorant_hud locks & animates at full FPS!)
    ApplyEndScreenHold();
    remove_task(TASK_ENDSCREEN_HOLD);

    // 6. Send compact ENDM packet via SVC_DIRECTOR to all human clients
    // Format: ENDM:1:<dur>:<cx>:<cy>:<cz>:<lx>:<ly>:<lz>:<nextMap>:<cnt>:<id,x,y,z,k,d,anim;...>
    new pkt[220];
    new pos = formatex(pkt, charsmax(pkt), "ENDM:1:%.1f:%.0f:%.0f:%.0f:%.0f:%.0f:%.0f:%s:%d:",
        duration,
        g_fEndScreenCam[0], g_fEndScreenCam[1], g_fEndScreenCam[2],
        g_fEndScreenLook[0], g_fEndScreenLook[1], g_fEndScreenLook[2],
        nextMap, g_iEndScreenCount);

    for (new s = 0; s < g_iEndScreenCount; s++) {
        new id = g_iEndScreenSlots[s];
        new fr = get_user_frags(id);
        new dt = get_user_deaths(id);
        if (s > 0 && pos < charsmax(pkt) - 2) {
            pkt[pos++] = ';';
            pkt[pos] = 0;
        }
        pos += formatex(pkt[pos], charsmax(pkt) - pos, "%d,%.0f,%.0f,%.0f,%d,%d,%d",
            id,
            g_fEndScreenSlotPos[s][0], g_fEndScreenSlotPos[s][1], g_fEndScreenSlotPos[s][2] - 36.0,
            fr, dt, g_iEndScreenAnim[s]);
    }

    for (new i = 1; i <= maxp; i++) {
        if (is_user_connected(i) && !is_user_bot(i)) {
            if (!isPreview) {
                show_menu(i, 0, "^n", 1);
            }
            SendEndScreenDirector(i, pkt);
        }
    }

    remove_task(TASK_ENDSCREEN_END);
    if (isPreview) {
        set_task(duration, "Task_EndScreenPreviewEnd", TASK_ENDSCREEN_END);
    }
}

public StopEndScreenPreview() {
    if (!g_bEndScreenActive || !g_bEndScreenPreview) return;

    g_bEndScreenActive = false;
    g_bEndScreenPreview = false;
    if (g_pCvarEndScreenActive) {
        set_pcvar_num(g_pCvarEndScreenActive, 0);
    }
    remove_task(TASK_ENDSCREEN_HOLD);
    remove_task(TASK_ENDSCREEN_END);

    BroadcastEndScreenStop();

    if (cvar_exists("yb_freeze_bots")) {
        set_cvar_num("yb_freeze_bots", g_bEndScreenWasBotFreeze ? 1 : 0);
    }

    new maxp = get_maxplayers();
    for (new i = 1; i <= maxp; i++) {
        if (!is_user_connected(i)) continue;
        set_pev(i, pev_flags, (pev(i, pev_flags) & ~FL_FROZEN) & ~FL_DUCKING);
        set_pev(i, pev_velocity, Float:{0.0, 0.0, 0.0});
        set_pev(i, pev_framerate, 1.0);
        set_pev(i, pev_gravity, 1.0);

        if (is_user_alive(i)) {
            // Never restore saved SOLID_NOT/MOVETYPE_DEAD from a player who happened to be dead at preview start!
            set_pev(i, pev_solid, SOLID_SLIDEBOX);
            set_pev(i, pev_movetype, MOVETYPE_WALK);
            set_pev(i, pev_effects, 0);
            set_pev(i, pev_takedamage, DAMAGE_AIM);
            set_pev(i, pev_maxspeed, 250.0);
            set_pdata_float(i, 83, 0.0, EXTRA_OFFSET); // Restore m_flNextAttack
            engfunc(EngFunc_SetSize, i, Float:{-16.0, -16.0, -36.0}, Float:{16.0, 16.0, 36.0});

            new bool:canRestorePos = g_bEndScreenWasAlive[i];
            if (canRestorePos) {
                new tr = create_tr2();
                engfunc(EngFunc_TraceHull, g_fEndScreenOrigPos[i], g_fEndScreenOrigPos[i], IGNORE_MONSTERS, HULL_HUMAN, i, tr);
                if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid)) {
                    canRestorePos = false;
                }
                free_tr2(tr);
            }

            if (canRestorePos) {
                set_pev(i, pev_origin, g_fEndScreenOrigPos[i]);
                set_pev(i, pev_angles, g_fEndScreenOrigAng[i]);
                set_pev(i, pev_v_angle, g_fEndScreenOrigAng[i]);
                set_pev(i, pev_fixangle, 1);
            } else {
                // Player was dead, crouching, or inside floor/wall -> place cleanly on a valid CSDM spawn!
                DoCustomSpawn(i);
            }
        } else {
            set_pev(i, pev_solid, SOLID_NOT);
            set_pev(i, pev_movetype, g_iEndScreenSavedMovetype[i]);
            set_pev(i, pev_effects, g_iEndScreenSavedEffects[i]);
            set_pev(i, pev_takedamage, DAMAGE_NO);
        }
    }
}

public Task_EndScreenPreviewEnd() {
    StopEndScreenPreview();
}

public Cmd_EndScreenPreview(id) {
    if (g_bMapChanging) return PLUGIN_HANDLED;
    if (g_bEndScreenActive && g_bEndScreenPreview) {
        StopEndScreenPreview();
        client_print(id, print_chat, "[CSDM] Предпросмотр экрана конца матча закрыт.");
    } else if (!g_bEndScreenActive) {
        new Float:dur = get_pcvar_float(g_pCvarEndScreenTime);
        if (dur < 3.0) dur = 8.0;
        StartEndScreen("PREVIEW", dur, true);
        client_print(id, print_chat, "[CSDM] Предпросмотр CS2 Top-5 экрана (%.0f сек). Напишите /endscreen еще раз чтобы выйти.", dur);
    }
    return PLUGIN_HANDLED;
}

public Ext_StartEndScreenChangeLevel(const mapName[]) {
    if (g_bMapChanging) {
        return 1;
    }
    if (get_pcvar_num(g_pCvarEndScreen) <= 0 || g_bEndScreenActive) {
        return 0;
    }
    SafeChangeLevel(mapName, true, false);
    return 1;
}

stock SafeChangeLevel(const mapName[], bool:showEndScreen = true, bool:doMapVote = false) {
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

    if (doMapVote) {
        remove_task(TASK_ENDSCREEN_VOTE);
        remove_task(TASK_ENDSCREEN_VOTE_FINISH);
        remove_task(TASK_ENDSCREEN_VOTE_END);
        remove_task(TASK_ENDSCREEN_CHANGELEVEL);
        if (g_bEndVoteActive) {
            g_bEndVoteActive = false;
            g_bEndVoteRevealing = false;
            g_bEndVotePreview = false;
            BroadcastEndMapVoteStop();
        }

        if (showEndScreen && get_pcvar_num(g_pCvarEndScreen) > 0 && !g_bEndScreenActive) {
            new Float:dur = get_pcvar_float(g_pCvarEndScreenTime);
            if (dur < 3.0) dur = 8.0;
            StartEndScreen(g_szTargetChangeMap, dur, false);
            set_task(dur, "Task_StartEndMapVote", TASK_ENDSCREEN_VOTE);
            return;
        }

        if (g_bEndScreenActive) {
            remove_task(TASK_ENDSCREEN_END);
            remove_task(TASK_ENDSCREEN_HOLD);
            g_bEndScreenPreview = false;
            set_cvar_num("mp_timelimit", 0);
        }
        set_task(0.2, "Task_StartEndMapVote", TASK_ENDSCREEN_VOTE);
        return;
    }
    
    if (showEndScreen && get_pcvar_num(g_pCvarEndScreen) > 0 && !g_bEndScreenActive) {
        new Float:dur = get_pcvar_float(g_pCvarEndScreenTime);
        if (dur < 3.0) dur = 8.0;
        client_print(0, print_chat, "[CSDM] Конец матча! Смена карты на %s через %.0f сек...", g_szTargetChangeMap, dur);
        StartEndScreen(g_szTargetChangeMap, dur, false);
        remove_task(TASK_ENDSCREEN_CHANGELEVEL);
        set_task(dur, "Task_ExecuteChangelevel", TASK_ENDSCREEN_CHANGELEVEL);
        return;
    }
    
    // 3. Оповещаем в чат о смене карты
    client_print(0, print_chat, "[CSDM] Смена карты на %s через 3 секунды...", g_szTargetChangeMap);
    
    // 4. Отправляем интермиссию: замораживает стрельбу, движение всех ботов и игроков, показывает счет
    message_begin(MSG_ALL, SVC_INTERMISSION);
    message_end();
    
    // 5. Даем 3 секунды на плавное завершение сетевых пакетов и меняем карту через движковый engine_changelevel
    remove_task(TASK_ENDSCREEN_CHANGELEVEL);
    set_task(3.0, "Task_ExecuteChangelevel", TASK_ENDSCREEN_CHANGELEVEL);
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

