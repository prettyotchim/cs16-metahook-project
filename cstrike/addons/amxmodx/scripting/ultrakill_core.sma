#include <amxmodx>
#include <amxmisc>
#include <cstrike>
#include <engine>
#include <fakemeta>
#include <fun>
#include <hamsandwich>
#include <xs>

#define PLUGIN_NAME     "ULTRAKILL Core"
#define PLUGIN_VERSION  "1.0.0"
#define PLUGIN_AUTHOR   "ULTRAKILL Mod"

/* Shared input & server bridge flags (must match ultrakill_protocol.h) */
#define UK_BTN_DASH                 (1 << 14)
#define UK_BTN_SLIDE                (1 << 6)
#define UK_BTN_WHIPLASH_PULL        (1 << 7)

#define UK_SRV_IFRAME               (1 << 0)
#define UK_SRV_SLIDING              (1 << 1)
#define UK_SRV_SLAMMING             (1 << 2)
#define UK_SRV_WHIPLASH_PULLING     (1 << 3)

#define UK_MAX_COINS                4
#define UK_MAX_STYLE_PTS            3000
#define UK_WHIP_PULL_SPEED          1050.0

/* AMXX 1.10 Windows gamedata offsets */
#define XO_WEAPON                   4
#define XO_PLAYER                   5
#define m_pPlayer                   41
#define m_flNextPrimaryAttack       46
#define m_iClip                     51
#define m_flNextAttack              83
#define m_pActiveItem               373

#define TASK_POST_CFG               2100
#define TASK_UK_TICK                2101
#define TASK_SPAWN_GIVE             2200

enum
{
    UK_WHIP_NONE = 0,
    UK_WHIP_PULL_SELF = 1,
    UK_WHIP_PULL_ENEMY = 2
};

enum
{
    UK_EVT_NONE = 0,
    UK_EVT_DASH = 1,
    UK_EVT_DASH_JUMP = 2,
    UK_EVT_SLIDE = 3,
    UK_EVT_SLIDE_HOP = 4,
    UK_EVT_SLAM = 5,
    UK_EVT_SLAM_STORAGE = 6,
    UK_EVT_WALLJUMP = 7,
    UK_EVT_PARRY = 8,
    UK_EVT_HITSTOP = 9,
    UK_EVT_RICOSHOT = 10,
    UK_EVT_ULTRARICOSHOT = 11,
    UK_EVT_FISTFUL_OF_DOLLAR = 12,
    UK_EVT_PROJ_BOOST = 13,
    UK_EVT_BLOOD_HEAL = 14,
    UK_EVT_RAILCANNON = 15,
    UK_EVT_ROCKET_AIRSHOT = 16
};

enum
{
    UK_FX_BEAM = 1,
    UK_FX_SLAM_RING = 2,
    UK_FX_PARRY_FLASH = 3,
    UK_FX_COIN_GLINT = 4,
    UK_FX_EXPLOSION_RING = 5
};

enum
{
    UK_WPN_NONE = 0,
    UK_WPN_MARKSMAN = 1,
    UK_WPN_SHOTGUN = 2,
    UK_WPN_RAILCANNON = 3,
    UK_WPN_ROCKET = 4,
    UK_WPN_FEEDBACKER = 5
};

enum
{
    UK_STYLE_NONE = 0,
    UK_STYLE_D = 1,
    UK_STYLE_C = 2,
    UK_STYLE_B = 3,
    UK_STYLE_A = 4,
    UK_STYLE_S = 5,
    UK_STYLE_SS = 6,
    UK_STYLE_SSS = 7,
    UK_STYLE_ULTRAKILL = 8
};

enum
{
    STYLE_SRC_NONE = 0,
    STYLE_SRC_PARRY,
    STYLE_SRC_RICOSHOT,
    STYLE_SRC_ULTRARICOSHOT,
    STYLE_SRC_FISTFUL,
    STYLE_SRC_PROJ_BOOST,
    STYLE_SRC_RAILCANNON,
    STYLE_SRC_ROCKET,
    STYLE_SRC_AIRSHOT,
    STYLE_SRC_SLAM,
    STYLE_SRC_WEAPON,
    STYLE_SRC_MELEE
};

new const g_szStyleRankNames[][] =
{
    "-",
    "D - DESTRUCTIVE",
    "C - CHAOTIC",
    "B - BRUTAL",
    "A - ANARCHIC",
    "S - SUPREME",
    "SS - SADISTIC",
    "SSS - SHITSTORM",
    "ULTRAKILL"
};

new const g_iStyleThresholds[] = { 0, 100, 250, 450, 700, 1000, 1400, 1900, 2500 };

new const g_szFirearms[][] =
{
    "weapon_ak47",
    "weapon_m4a1",
    "weapon_awp",
    "weapon_scout",
    "weapon_famas",
    "weapon_galil",
    "weapon_aug",
    "weapon_sg552",
    "weapon_mp5navy",
    "weapon_p90",
    "weapon_ump45",
    "weapon_mac10",
    "weapon_tmp",
    "weapon_m3",
    "weapon_xm1014",
    "weapon_deagle",
    "weapon_usp",
    "weapon_glock18",
    "weapon_p228",
    "weapon_elite",
    "weapon_fiveseven",
    "weapon_m249"
};

new const g_szConflictPlugins[][] =
{
    "custom_fog.amxx",
    "ability_push.amxx",
    "ability_recall.amxx",
    "ability_teleport.amxx",
    "ability_phase.amxx",
    "valorant_kills.amxx"
};

new bool:g_bPausedByUk[sizeof(g_szConflictPlugins)];

/* CVar pointers */
new g_pCvarUkEnable;
new g_pCvarWpnRebalance;
new g_pCvarRecoilScale;
new g_pCvarBloodRange;
new g_pCvarBloodPct;
new g_pCvarRailCd;
new g_pCvarWhipCd;
new g_pCvarWhipRange;
new g_pCvarParryCd;
new g_pCvarRocketCd;
new g_pCvarProjBoostCd;
new g_pCvarCoinRegen;
new g_pCvarFallbackHud;
new g_pCvarAllowClientToggle;
new g_pCvarCustomModels;
new g_pCvarMpFfa;
new g_pCvarCsdmFfa;

/* Mode state */
new bool:g_bPostCfgDone = false;
new bool:g_bUkEnabled = false;
new bool:g_bOrigCustomModelsSaved = false;
new g_iOrigCustomModels = 1;

/* UserMsg IDs & Sprites */
new g_msgSetFOV;
new g_msgScreenFade;
new g_msgUKEvent;
new g_msgUKFx;
new g_sprBeam;
new g_sprShockwave;
new g_sprBloodSpray;
new g_sprBlood;
new g_sprExplosion;

/* Guards */
new bool:g_bInCustomDamage = false;
new bool:g_bInBloodHeal = false;

/* Per-player combat & bridge state */
new g_iLastImpactSeq[33];
new g_iLastStorageSeq[33];
new bool:g_bNeedSeqInit[33];
new bool:g_bPrevWhipPulling[33];

new g_iWhipMode[33];
new g_iWhipTargetEnt[33];
new Float:g_vWhipTarget[33][3];
new Float:g_flWhipStartTime[33];
new Float:g_flWhipNextBeam[33];
new Float:g_flWhipReady[33];

new g_iCoins[33];
new Float:g_flCoinRegenTimer[33];
new Float:g_flRailReady[33];
new Float:g_flRocketReady[33];
new Float:g_flParryReady[33];
new Float:g_flProjBoostReady[33];
new Float:g_flProjBoostWindow[33];
new Float:g_flLastBloodEvt[33];

new g_iActiveUkWeapon[33];
new g_iStylePts[33];
new g_iStyleRank[33];
new Float:g_flLastStyleGain[33];
new g_iLastStyleSrc[33];
new g_iStyleRepeat[33];
new bool:g_bFallbackHud[33];
new g_iHudSync;

/* Weapon primary attack state preservation */
new bool:g_bAddedOnGround[33];
new bool:g_bModifiedAttackVel[33];
new Float:g_vSavedAttackVel[33][3];
new g_iPreAttackClip[33];

public plugin_precache()
{
    g_sprBeam       = precache_model("sprites/laserbeam.spr");
    g_sprShockwave  = precache_model("sprites/shockwave.spr");
    g_sprBloodSpray = precache_model("sprites/bloodspray.spr");
    g_sprBlood      = precache_model("sprites/blood.spr");
    g_sprExplosion  = precache_model("sprites/fexplo.spr");

    precache_model("models/rpgrocket.mdl");
    precache_model("models/pshell.mdl");
    precache_model("models/shell.mdl");

    precache_sound("weapons/ric1.wav");
    precache_sound("weapons/ric4.wav");
    precache_sound("weapons/ric_metal-1.wav");
    precache_sound("weapons/gauss2.wav");
    precache_sound("weapons/rocketfire1.wav");
    precache_sound("weapons/explode3.wav");
    precache_sound("weapons/xbow_fire1.wav");
    precache_sound("weapons/xbow_hit1.wav");
    precache_sound("weapons/xbow_hitbod1.wav");
    precache_sound("weapons/knife_slash1.wav");
    precache_sound("items/smallmedkit1.wav");
    precache_sound("buttons/bell1.wav");
    precache_sound("buttons/blip2.wav");
    precache_sound("fvox/activated.wav");
    precache_sound("fvox/deactivated.wav");
}

public plugin_init()
{
    register_plugin(PLUGIN_NAME, PLUGIN_VERSION, PLUGIN_AUTHOR);

    g_pCvarWpnRebalance      = register_cvar("uk_weapon_rebalance", "1");
    g_pCvarRecoilScale       = register_cvar("uk_recoil_scale", "0.78");
    g_pCvarBloodRange        = register_cvar("uk_blood_heal_range", "280");
    g_pCvarBloodPct          = register_cvar("uk_blood_heal_pct", "0.40");
    g_pCvarRailCd            = register_cvar("uk_rail_cd", "8.0");
    g_pCvarWhipCd            = register_cvar("uk_whiplash_cd", "1.5");
    g_pCvarWhipRange         = register_cvar("uk_whiplash_range", "1800");
    g_pCvarParryCd           = register_cvar("uk_parry_cd", "0.55");
    g_pCvarRocketCd          = register_cvar("uk_rocket_cd", "1.15");
    g_pCvarProjBoostCd       = register_cvar("uk_projboost_cd", "0.60");
    g_pCvarCoinRegen         = register_cvar("uk_coin_regen", "1.8");
    g_pCvarFallbackHud       = register_cvar("uk_fallback_hud", "0");
    g_pCvarAllowClientToggle = register_cvar("uk_allow_client_toggle", "1");

    g_pCvarUkEnable     = get_cvar_pointer("uk_enable");
    g_pCvarMpFfa        = get_cvar_pointer("mp_freeforall");

    g_msgSetFOV     = get_user_msgid("SetFOV");
    g_msgScreenFade = get_user_msgid("ScreenFade");
    g_msgUKEvent    = get_user_msgid("UKEvent");
    g_msgUKFx       = get_user_msgid("UKFx");
    g_iHudSync      = CreateHudSyncObj();

    /* Ability & arsenal client commands */
    register_clcmd("+uk_whiplash", "Cmd_WhiplashStart");
    register_clcmd("-uk_whiplash", "Cmd_WhiplashStop");
    register_clcmd("uk_whiplash",  "Cmd_WhiplashToggle");
    register_clcmd("uk_parry",     "Cmd_Parry");
    register_clcmd("uk_coin",      "Cmd_Coin");
    register_clcmd("uk_railcannon","Cmd_Railcannon");
    register_clcmd("uk_rocket",    "Cmd_Rocket");
    register_clcmd("uk_marksman",  "Cmd_Marksman");
    register_clcmd("uk_shotgun",   "Cmd_Shotgun");

    /* Mode toggle, menu & HUD commands */
    register_clcmd("uk_toggle",        "Cmd_ClientToggle");
    register_clcmd("amx_uk_menu",      "Cmd_UkMenu");
    register_clcmd("uk_menu",          "Cmd_UkMenu");
    register_clcmd("say /ultrakill",   "Cmd_SayToggle");
    register_clcmd("say /uk",          "Cmd_SayToggle");
    register_clcmd("say_team /ultrakill", "Cmd_SayToggle");
    register_clcmd("say_team /uk",     "Cmd_SayToggle");
    register_clcmd("say /ukmenu",      "Cmd_UkMenu");
    register_clcmd("say /ukhud",       "Cmd_ToggleFallbackHud");
    register_clcmd("uk_apply_binds",   "Cmd_ApplyBinds");
    register_clcmd("uk_restore_binds", "Cmd_RestoreBinds");

    /* Engine & Ham hooks */
    register_forward(FM_StartFrame, "Fwd_StartFrame");
    register_forward(FM_PlayerPreThink, "Fwd_PlayerPreThink");
    register_forward(FM_PlayerPostThink, "Fwd_PlayerPostThink");

    RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
    RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
    RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);
    RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Post", 1);
    RegisterHam(Ham_TraceAttack, "info_target", "OnInfoTarget_TraceAttack_Pre", 0);

    for (new i = 0; i < sizeof(g_szFirearms); i++)
    {
        RegisterHam(Ham_Weapon_PrimaryAttack, g_szFirearms[i], "OnFirearmPrimaryAttack_Pre", 0);
        RegisterHam(Ham_Weapon_PrimaryAttack, g_szFirearms[i], "OnFirearmPrimaryAttack_Post", 1);
    }

    register_event("CurWeapon", "Event_CurWeapon", "be", "1=1");

    register_think("uk_coin", "OnCoinThink");
    register_touch("uk_coin", "*", "OnCoinTouch");
    register_think("uk_rocket", "OnRocketThink");
    register_touch("uk_rocket", "*", "OnRocketTouch");
    register_think("uk_proj_boost", "OnProjBoostThink");
    register_touch("uk_proj_boost", "*", "OnProjBoostTouch");
}

public plugin_cfg()
{
    new szCfgDir[128], szFile[192], szLoaded[4], szAuto[4];
    get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
    formatex(szFile, charsmax(szFile), "%s/ultrakill.cfg", szCfgDir);
    get_localinfo("uk_cfg_loaded", szLoaded, charsmax(szLoaded));
    get_localinfo("uk_autostart", szAuto, charsmax(szAuto));

    if (!g_pCvarUkEnable) g_pCvarUkEnable = get_cvar_pointer("uk_enable");
    new bool:bPreserveEnable = (szLoaded[0] == '1' && g_pCvarUkEnable != 0);
    new iPrevEnable = bPreserveEnable ? get_pcvar_num(g_pCvarUkEnable) : 0;

    if (file_exists(szFile))
    {
        server_cmd("exec %s", szFile);
        server_exec();
    }

    if (!g_pCvarUkEnable) g_pCvarUkEnable = get_cvar_pointer("uk_enable");
    if (bPreserveEnable && g_pCvarUkEnable)
    {
        set_pcvar_num(g_pCvarUkEnable, iPrevEnable);
    }
    else if (szAuto[0] == '1' && g_pCvarUkEnable)
    {
        set_pcvar_num(g_pCvarUkEnable, 1);
        set_localinfo("uk_autostart", "0");
    }
    set_localinfo("uk_cfg_loaded", "1");

    if (!g_pCvarCustomModels) g_pCvarCustomModels = get_cvar_pointer("csdm_custom_models");
    if (!g_pCvarCsdmFfa) g_pCvarCsdmFfa = get_cvar_pointer("csdm_ffa");

    g_msgUKEvent = get_user_msgid("UKEvent");
    g_msgUKFx    = get_user_msgid("UKFx");

    remove_task(TASK_POST_CFG);
    remove_task(TASK_UK_TICK);
    set_task(0.25, "Task_PostCfgInit", TASK_POST_CFG);
    set_task(0.1, "Task_UkTick", TASK_UK_TICK, "", 0, "b");
}

public Task_PostCfgInit()
{
    if (!g_pCvarCustomModels) g_pCvarCustomModels = get_cvar_pointer("csdm_custom_models");
    if (!g_pCvarCsdmFfa) g_pCvarCsdmFfa = get_cvar_pointer("csdm_ffa");
    if (!g_pCvarUkEnable) g_pCvarUkEnable = get_cvar_pointer("uk_enable");

    if (g_pCvarCustomModels && !g_bOrigCustomModelsSaved)
    {
        new szSaved[8];
        get_localinfo("uk_orig_custom_models", szSaved, charsmax(szSaved));
        if (szSaved[0] != 0)
        {
            g_iOrigCustomModels = str_to_num(szSaved);
        }
        else
        {
            g_iOrigCustomModels = get_pcvar_num(g_pCvarCustomModels);
            num_to_str(g_iOrigCustomModels, szSaved, charsmax(szSaved));
            set_localinfo("uk_orig_custom_models", szSaved);
        }
        g_bOrigCustomModelsSaved = true;
    }

    g_bPostCfgDone = true;
    g_bUkEnabled = IsUkCvarEnabled();
    if (g_bUkEnabled)
    {
        ApplyAmxxMode(true, false);
    }
}

public plugin_pause()
{
    if (g_bUkEnabled || IsUkCvarEnabled())
    {
        SetUkMode(false, true);
    }
}

public plugin_unpause()
{
    g_bUkEnabled = IsUkCvarEnabled();
}

public client_putinserver(id)
{
    ResetPlayerUkData(id);
}

public client_disconnected(id)
{
    if (g_iWhipMode[id] != UK_WHIP_NONE)
    {
        ReleaseWhiplash(id, false);
    }
    ResetPlayerUkData(id);
}

/* =========================================================================
 * Mode Arbitration & Runtime Toggle (ON <-> OFF)
 * ========================================================================= */

public Fwd_StartFrame()
{
    if (!g_bPostCfgDone)
    {
        return FMRES_IGNORED;
    }

    SyncModeFromCvar(true);
    return FMRES_IGNORED;
}

SyncModeFromCvar(bool:bAnnounce)
{
    new bool:bCur = IsUkCvarEnabled();
    if (bCur != g_bUkEnabled)
    {
        g_bUkEnabled = bCur;
        ApplyAmxxMode(bCur, bAnnounce);
    }
}

SetUkMode(bool:bNext, bool:bAnnounce)
{
    if (!g_pCvarUkEnable)
    {
        g_pCvarUkEnable = get_cvar_pointer("uk_enable");
    }
    if (g_pCvarUkEnable)
    {
        set_pcvar_num(g_pCvarUkEnable, bNext ? 1 : 0);
    }
    server_cmd("uk_toggle %d", bNext ? 1 : 0);
    server_exec();

    new bool:bChanged = (bNext != g_bUkEnabled);
    g_bUkEnabled = bNext;
    if (bChanged || !bNext)
    {
        ApplyAmxxMode(bNext, bAnnounce && bChanged);
    }
}

public Cmd_ClientToggle(id)
{
    if (!CanClientToggle(id))
    {
        client_print(id, print_console, "[ULTRAKILL] Only admins or local hosts may toggle ULTRAKILL mode.");
        return PLUGIN_HANDLED;
    }

    new bool:bNext = !IsUkCvarEnabled();
    if (read_argc() >= 2)
    {
        new szArg[8];
        read_argv(1, szArg, charsmax(szArg));
        if (szArg[0] != 0)
        {
            bNext = (str_to_num(szArg) != 0);
        }
    }
    SetUkMode(bNext, true);
    return PLUGIN_HANDLED;
}

public Cmd_SayToggle(id)
{
    if (!CanClientToggle(id))
    {
        client_print(id, print_chat, "[ULTRAKILL] Mode toggle requires admin access on this server.");
        return PLUGIN_HANDLED;
    }

    SetUkMode(!IsUkCvarEnabled(), true);
    return PLUGIN_HANDLED;
}

public Cmd_ToggleFallbackHud(id)
{
    g_bFallbackHud[id] = !g_bFallbackHud[id];
    client_print(id, print_chat, "[ULTRAKILL] AMXX Fallback HUD: %s", g_bFallbackHud[id] ? "ON" : "OFF");
    return PLUGIN_HANDLED;
}

public Cmd_ApplyBinds(id)
{
    client_cmd(id, "exec ultrakill_user.cfg");
    client_print(id, print_chat, "[ULTRAKILL] Executed ultrakill_user.cfg (SHIFT=Dash, C=Slide, F=Parry, V=Whiplash, Q=Coin, X=Rail, Z=Rocket).");
    return PLUGIN_HANDLED;
}

public Cmd_RestoreBinds(id)
{
    client_cmd(id, "exec csdm_user.cfg");
    client_print(id, print_chat, "[ULTRAKILL] Executed csdm_user.cfg (restored Normal CSDM binds).");
    return PLUGIN_HANDLED;
}

public Cmd_UkMenu(id)
{
    ShowUkMenu(id);
    return PLUGIN_HANDLED;
}

ShowUkMenu(id)
{
    if (!is_user_connected(id))
    {
        return;
    }

    new szTitle[96];
    formatex(szTitle, charsmax(szTitle), "\yULTRAKILL Mode Menu \w[%s\w]", g_bUkEnabled ? "\gON - ULTRAKILL" : "\rOFF - Normal CSDM");
    new menu = menu_create(szTitle, "MenuHandler_Uk");

    new szItem[96];
    formatex(szItem, charsmax(szItem), "Switch Mode: %s", g_bUkEnabled ? "Disable -> Normal CSDM" : "Enable -> ULTRAKILL");
    menu_additem(menu, szItem, "1");
    menu_additem(menu, "Apply ULTRAKILL Binds (exec ultrakill_user.cfg)", "2");
    menu_additem(menu, "Restore Normal CSDM Binds (exec csdm_user.cfg)", "3");

    formatex(szItem, charsmax(szItem), "Toggle AMXX Fallback HUD [%s]", g_bFallbackHud[id] ? "ON" : "OFF");
    menu_additem(menu, szItem, "4");

    menu_additem(menu, "Give Marksman + Shotgun (ULTRAKILL Arsenal)", "5");
    menu_additem(menu, "Print Commands & Binds to Console", "6");

    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL);
    menu_display(id, menu, 0);
}

public MenuHandler_Uk(id, menu, item)
{
    if (item == MENU_EXIT)
    {
        menu_destroy(menu);
        return PLUGIN_HANDLED;
    }

    new szData[8], szName[32], iAccess, iCallback;
    menu_item_getinfo(menu, item, iAccess, szData, charsmax(szData), szName, charsmax(szName), iCallback);
    menu_destroy(menu);

    switch (str_to_num(szData))
    {
        case 1:
        {
            if (CanClientToggle(id))
            {
                SetUkMode(!IsUkCvarEnabled(), true);
            }
            else
            {
                client_print(id, print_chat, "[ULTRAKILL] Mode toggle requires admin access.");
            }
            ShowUkMenu(id);
        }
        case 2:
        {
            Cmd_ApplyBinds(id);
            ShowUkMenu(id);
        }
        case 3:
        {
            Cmd_RestoreBinds(id);
            ShowUkMenu(id);
        }
        case 4:
        {
            Cmd_ToggleFallbackHud(id);
            ShowUkMenu(id);
        }
        case 5:
        {
            if (g_bUkEnabled && is_user_alive(id))
            {
                if (!user_has_weapon(id, CSW_DEAGLE)) give_item(id, "weapon_deagle");
                if (!user_has_weapon(id, CSW_M3)) give_item(id, "weapon_m3");
                cs_set_user_bpammo(id, CSW_DEAGLE, 200);
                cs_set_user_bpammo(id, CSW_M3, 200);
                engclient_cmd(id, "weapon_deagle");
                g_iActiveUkWeapon[id] = UK_WPN_MARKSMAN;
                SyncPlayerState(id);
            }
            else
            {
                client_print(id, print_chat, "[ULTRAKILL] Must be alive with ULTRAKILL mode enabled.");
            }
        }
        case 6:
        {
            client_print(id, print_console, "=== ULTRAKILL Mod Controls ===");
            client_print(id, print_console, "  +uk_dash (SHIFT)     : Directional Dash + i-frames");
            client_print(id, print_console, "  +uk_slide (C)        : Slide (ground) / Slam (air)");
            client_print(id, print_console, "  +uk_whiplash (V)     : Whiplash Hook (enemy / anchor / wall)");
            client_print(id, print_console, "  uk_parry (F)         : Feedbacker Parry / Projectile Boost");
            client_print(id, print_console, "  uk_coin (Q)          : Marksman Coin Toss (RICOSHOT)");
            client_print(id, print_console, "  uk_railcannon (X)    : Piercing Railcannon (ULTRARICOSHOT)");
            client_print(id, print_console, "  uk_rocket (Z)        : Rocket Launcher (Rocket Jump / Airshot)");
            client_print(id, print_console, "  uk_marksman (F4)     : Equip Marksman (Deagle)");
            client_print(id, print_console, "  uk_toggle (F9)       : Switch Normal CSDM <-> ULTRAKILL");
            client_print(id, print_console, "  amx_uk_menu (F8)     : Open ULTRAKILL Mode Menu");
            client_print(id, print_chat, "[ULTRAKILL] Controls printed to your console (~).");
        }
    }
    return PLUGIN_HANDLED;
}

ApplyAmxxMode(bool:bEnabled, bool:bAnnounce)
{
    if (bEnabled)
    {
        if (g_pCvarCustomModels)
        {
            if (!g_bOrigCustomModelsSaved)
            {
                g_iOrigCustomModels = get_pcvar_num(g_pCvarCustomModels);
                g_bOrigCustomModelsSaved = true;
            }
            set_pcvar_num(g_pCvarCustomModels, 0);
        }

        PauseConflictingPlugins();
        CleanupConflictEntitiesAndEffects();

        for (new i = 1; i <= MaxClients; i++)
        {
            if (!is_user_connected(i))
            {
                continue;
            }
            ResetPlayerUkData(i);
            if (!is_user_bot(i))
            {
                client_cmd(i, "default_fov 90");
                SendSetFOV(i, 90);
                if (is_user_alive(i))
                {
                    cs_reset_user_model(i);
                }
            }
            if (is_user_alive(i))
            {
                remove_task(i + TASK_SPAWN_GIVE);
                set_task(0.1, "Task_PostSpawnGiveUK", i + TASK_SPAWN_GIVE);
            }
            SyncPlayerState(i);
        }

        server_cmd("uk_bots_sync");
        server_exec();

        if (bAnnounce)
        {
            client_print(0, print_chat, "[ULTRAKILL] Mode ENABLED! Type /ukmenu or press F8 for controls.");
            client_cmd(0, "spk fvox/activated");
        }
    }
    else
    {
        RemoveEntitiesByClass("uk_coin");
        RemoveEntitiesByClass("uk_rocket");
        RemoveEntitiesByClass("uk_proj_boost");

        for (new i = 1; i <= MaxClients; i++)
        {
            remove_task(i + TASK_SPAWN_GIVE);
            g_bAddedOnGround[i] = false;
            g_bModifiedAttackVel[i] = false;

            if (!is_user_connected(i))
            {
                continue;
            }
            if (g_iWhipMode[i] != UK_WHIP_NONE)
            {
                ReleaseWhiplash(i, false);
            }
            set_pev(i, pev_euser2, 0);
            set_pev(i, pev_fuser4, 0.0);
            set_pev(i, pev_vuser1, Float:{0.0, 0.0, 0.0});
            ResetPlayerUkData(i);

            if (!is_user_bot(i))
            {
                ClearSyncHud(i, g_iHudSync);
                client_cmd(i, "default_fov 90");
                SendSetFOV(i, 90);
            }

            if (is_user_alive(i))
            {
                ExecuteHamB(Ham_CS_Player_ResetMaxSpeed, i);
                if (!is_user_bot(i))
                {
                    if (get_user_health(i) > 100)
                    {
                        set_user_health(i, 100);
                    }
                    if (!user_has_weapon(i, CSW_KNIFE))
                    {
                        give_item(i, "weapon_knife");
                    }
                    if (!HasAnyCsPistol(i))
                    {
                        give_item(i, "weapon_usp");
                        cs_set_user_bpammo(i, CSW_USP, 200);
                    }
                }
            }
        }

        if (g_pCvarCustomModels && g_bOrigCustomModelsSaved)
        {
            set_pcvar_num(g_pCvarCustomModels, g_iOrigCustomModels);
            if (g_iOrigCustomModels > 0)
            {
                for (new i = 1; i <= MaxClients; i++)
                {
                    if (is_user_alive(i) && !is_user_bot(i))
                    {
                        cs_set_user_model(i, "asuka");
                    }
                }
            }
        }

        /* Unpause custom_fog/abilities/valorant_kills AFTER resetting base FOV 90 so custom_fog::plugin_unpause() restores player FOV, skins, sounds & fog */
        UnpauseConflictingPlugins();

        server_cmd("uk_bots_sync");
        server_exec();

        if (bAnnounce)
        {
            client_print(0, print_chat, "[ULTRAKILL] Mode DISABLED! Normal CSDM restored.");
            client_cmd(0, "spk fvox/deactivated");
        }
    }
}

PauseConflictingPlugins()
{
    new szStatus[24];
    for (new i = 0; i < sizeof(g_szConflictPlugins); i++)
    {
        new pid = find_plugin_byfile(g_szConflictPlugins[i], 1);
        if (pid < 0)
        {
            g_bPausedByUk[i] = false;
            continue;
        }
        szStatus[0] = 0;
        get_plugin(pid, "", 0, "", 0, "", 0, "", 0, szStatus, charsmax(szStatus));
        if (equali(szStatus, "running") || equali(szStatus, "debug"))
        {
            if (pause("ac", g_szConflictPlugins[i]))
            {
                g_bPausedByUk[i] = true;
            }
        }
    }
}

UnpauseConflictingPlugins()
{
    for (new i = 0; i < sizeof(g_szConflictPlugins); i++)
    {
        if (g_bPausedByUk[i])
        {
            unpause("ac", g_szConflictPlugins[i]);
            g_bPausedByUk[i] = false;
        }
    }
}

CleanupConflictEntitiesAndEffects()
{
    RemoveEntitiesByClass("ability_wall_ent");

    for (new i = 1; i <= MaxClients; i++)
    {
        if (!is_user_connected(i))
        {
            continue;
        }
        set_pev(i, pev_rendermode, kRenderNormal);
        set_pev(i, pev_renderamt, 255.0);
        set_pev(i, pev_takedamage, DAMAGE_AIM);

        if (!is_user_bot(i))
        {
            SendScreenFade(i, 1<<10, 0, 0, 0, 0, 0, 0);
        }

        message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
        write_byte(TE_KILLBEAM);
        write_short(i);
        message_end();

        if (is_user_alive(i))
        {
            ExecuteHamB(Ham_CS_Player_ResetMaxSpeed, i);
        }
    }
}

/* =========================================================================
 * Spawn / Death / Weapon Tracking
 * ========================================================================= */

public OnPlayerSpawn_Post(id)
{
    if (!is_user_alive(id))
    {
        return;
    }

    ResetPlayerUkData(id);
    g_bNeedSeqInit[id] = true;

    if (!g_bUkEnabled)
    {
        return;
    }

    if (!is_user_bot(id))
    {
        cs_reset_user_model(id);
    }

    remove_task(id + TASK_SPAWN_GIVE);
    set_task(0.1, "Task_PostSpawnGiveUK", id + TASK_SPAWN_GIVE);
    SyncPlayerState(id);
}

public Task_PostSpawnGiveUK(taskid)
{
    new id = taskid - TASK_SPAWN_GIVE;
    if (!g_bUkEnabled || !is_user_alive(id) || is_user_bot(id))
    {
        return;
    }

    if (!user_has_weapon(id, CSW_DEAGLE))
    {
        give_item(id, "weapon_deagle");
    }
    cs_set_user_bpammo(id, CSW_DEAGLE, 200);
    g_iActiveUkWeapon[id] = UK_WPN_NONE;
    SyncPlayerState(id);
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
    if (!(1 <= victim <= MaxClients))
    {
        return;
    }

    if (g_iWhipMode[victim] != UK_WHIP_NONE)
    {
        ReleaseWhiplash(victim, false);
    }

    /* Release any player currently whiplash-pulling this victim */
    for (new i = 1; i <= MaxClients; i++)
    {
        if (g_iWhipMode[i] == UK_WHIP_PULL_ENEMY && g_iWhipTargetEnt[i] == victim)
        {
            ReleaseWhiplash(i, false);
        }
    }

    g_iStylePts[victim] = 0;
    g_iStyleRank[victim] = UK_STYLE_NONE;
    g_iLastStyleSrc[victim] = STYLE_SRC_NONE;
    g_iStyleRepeat[victim] = 0;

    if (g_bUkEnabled && is_user_connected(victim))
    {
        SyncPlayerState(victim);
    }
}

public Event_CurWeapon(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return;
    }

    new iWpn = read_data(2);
    if (iWpn == CSW_DEAGLE)
    {
        if (g_iActiveUkWeapon[id] != UK_WPN_MARKSMAN)
        {
            g_iActiveUkWeapon[id] = UK_WPN_MARKSMAN;
            SyncPlayerState(id);
        }
    }
    else if (iWpn == CSW_M3 || iWpn == CSW_XM1014)
    {
        if (g_iActiveUkWeapon[id] != UK_WPN_SHOTGUN)
        {
            g_iActiveUkWeapon[id] = UK_WPN_SHOTGUN;
            SyncPlayerState(id);
        }
    }
    else if (g_iActiveUkWeapon[id] == UK_WPN_MARKSMAN || g_iActiveUkWeapon[id] == UK_WPN_SHOTGUN)
    {
        g_iActiveUkWeapon[id] = UK_WPN_NONE;
        SyncPlayerState(id);
    }
}

/* =========================================================================
 * Think Loops (M1 Bridge Decoding, Slam Shockwaves, Whiplash, Cooldowns)
 * ========================================================================= */

public Fwd_PlayerPreThink(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return FMRES_IGNORED;
    }

    if (g_iWhipMode[id] != UK_WHIP_NONE)
    {
        ProcessActiveWhiplash(id);
    }

    return FMRES_IGNORED;
}

public Fwd_PlayerPostThink(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return FMRES_IGNORED;
    }

    new Float:flBridge;
    pev(id, pev_fuser4, flBridge);
    new bits = floatround(flBridge, floatround_tozero);

    new iImpactSeq = (bits >> 4) & 0xF;
    new iStorageSeq = (bits >> 8) & 0xF;

    if (g_bNeedSeqInit[id])
    {
        g_bNeedSeqInit[id] = false;
        g_iLastImpactSeq[id] = iImpactSeq;
        g_iLastStorageSeq[id] = iStorageSeq;
    }
    else
    {
        if (iImpactSeq != g_iLastImpactSeq[id])
        {
            g_iLastImpactSeq[id] = iImpactSeq;
            TriggerSlamImpact(id);
        }
        if (iStorageSeq != g_iLastStorageSeq[id])
        {
            g_iLastStorageSeq[id] = iStorageSeq;
            TriggerSlamStorage(id);
        }
    }

    new bool:bCurWhipPulling = bool:(bits & UK_SRV_WHIPLASH_PULLING);
    if (g_iWhipMode[id] == UK_WHIP_PULL_SELF)
    {
        if ((g_bPrevWhipPulling[id] && !bCurWhipPulling) || (pev(id, pev_button) & (IN_JUMP | UK_BTN_DASH)))
        {
            ReleaseWhiplash(id, true);
        }
    }
    g_bPrevWhipPulling[id] = bCurWhipPulling;

    return FMRES_IGNORED;
}

public Task_UkTick()
{
    if (!g_bUkEnabled)
    {
        return;
    }

    new Float:flNow = get_gametime();
    new Float:flCoinRegen = floatmax(0.2, get_pcvar_float(g_pCvarCoinRegen));
    new bool:bGlobalFallbackHud = (get_pcvar_num(g_pCvarFallbackHud) != 0);

    for (new i = 1; i <= MaxClients; i++)
    {
        if (!is_user_connected(i))
        {
            continue;
        }

        /* Coin charge regeneration */
        if (g_iCoins[i] < UK_MAX_COINS)
        {
            if (g_flCoinRegenTimer[i] <= 0.0)
            {
                g_flCoinRegenTimer[i] = flNow + flCoinRegen;
            }
            else if (flNow >= g_flCoinRegenTimer[i])
            {
                g_iCoins[i]++;
                g_flCoinRegenTimer[i] = (g_iCoins[i] < UK_MAX_COINS) ? (flNow + flCoinRegen) : 0.0;
                if (is_user_alive(i) && !is_user_bot(i))
                {
                    client_cmd(i, "spk buttons/blip2");
                }
            }
        }

        /* Style decay after 1.2s grace */
        new bool:bStateDirty = false;
        if (g_iStylePts[i] > 0 && (flNow - g_flLastStyleGain[i]) >= 1.2)
        {
            new Float:flDecayPerSec = 45.0 + 15.0 * float(g_iStyleRank[i]);
            new iLoss = floatround(flDecayPerSec * 0.1);
            g_iStylePts[i] = max(0, g_iStylePts[i] - max(1, iLoss));
            new iNewRank = ComputeStyleRank(g_iStylePts[i]);
            g_iStyleRank[i] = iNewRank;
            bStateDirty = true;
        }

        if (g_flRailReady[i] > flNow || g_flWhipReady[i] > flNow || bStateDirty)
        {
            SyncPlayerState(i);
        }

        if (!is_user_bot(i) && is_user_alive(i) && (bGlobalFallbackHud || g_bFallbackHud[i]))
        {
            DrawFallbackHud(i, flNow);
        }
    }
}

/* =========================================================================
 * Slam Shockwave & Slam Storage
 * ========================================================================= */

TriggerSlamImpact(id)
{
    new Float:vOrigin[3];
    pev(id, pev_origin, vOrigin);

    /* Radial shockwave AoE (240u) */
    for (new target = 1; target <= MaxClients; target++)
    {
        if (target == id || !is_user_alive(target) || !IsEnemy(id, target))
        {
            continue;
        }
        new Float:vTarget[3];
        pev(target, pev_origin, vTarget);
        new Float:flDist = get_distance_f(vOrigin, vTarget);
        if (flDist <= 240.0)
        {
            new Float:flScale = 1.0 - (flDist / 260.0);
            new Float:flDmg = 45.0 * floatmax(0.35, flScale);
            DealUkDamage(target, id, id, flDmg, DMG_CRUSH);

            new Float:vDir[3], Float:vVel[3];
            xs_vec_sub(vTarget, vOrigin, vDir);
            vDir[2] = 0.0;
            if (xs_vec_len(vDir) > 1.0)
            {
                xs_vec_normalize(vDir, vDir);
            }
            pev(target, pev_velocity, vVel);
            vVel[0] += vDir[0] * 320.0;
            vVel[1] += vDir[1] * 320.0;
            vVel[2] = 420.0;
            set_pev(target, pev_flags, pev(target, pev_flags) & ~FL_ONGROUND);
            set_pev(target, pev_velocity, vVel);
        }
    }

    SendUKFx(UK_FX_SLAM_RING, vOrigin[0], vOrigin[1], vOrigin[2] - 28.0, 240.0, 0.0, 0.0, 255, 190, 60);
    DrawShockwaveCylinder(vOrigin, 240, 255, 190, 60);
    emit_sound(id, CHAN_BODY, "weapons/explode3.wav", 0.75, ATTN_NORM, 0, 115);

    AddStylePoints(id, 65, STYLE_SRC_SLAM);
    SendUKEvent(id, UK_EVT_SLAM, 0, 65, "+SLAM");
    SyncPlayerState(id);
}

TriggerSlamStorage(id)
{
    AddStylePoints(id, 90, STYLE_SRC_SLAM);
    SendUKEvent(id, UK_EVT_SLAM_STORAGE, 0, 90, "+SLAM STORAGE");
    SyncPlayerState(id);
}

/* =========================================================================
 * Whiplash Hook (+uk_whiplash / -uk_whiplash / uk_whiplash)
 * ========================================================================= */

public Cmd_WhiplashStart(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    if (g_iWhipMode[id] == UK_WHIP_NONE)
    {
        FireWhiplash(id);
    }
    return PLUGIN_HANDLED;
}

public Cmd_WhiplashStop(id)
{
    if (g_iWhipMode[id] != UK_WHIP_NONE)
    {
        ReleaseWhiplash(id, true);
    }
    return PLUGIN_HANDLED;
}

public Cmd_WhiplashToggle(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    if (g_iWhipMode[id] != UK_WHIP_NONE)
    {
        ReleaseWhiplash(id, true);
    }
    else
    {
        FireWhiplash(id);
    }
    return PLUGIN_HANDLED;
}

FireWhiplash(id)
{
    new Float:flNow = get_gametime();
    if (flNow < g_flWhipReady[id])
    {
        return;
    }

    ClearAttackerSpawnProtection(id);

    new Float:vEye[3], Float:vAim[3];
    GetPlayerEyeAndAim(id, vEye, vAim);
    new Float:flRange = floatmax(300.0, get_pcvar_float(g_pCvarWhipRange));

    /* Priority 1: uk_whiplash_anchor info_target */
    new iBestAnchor = 0;
    new Float:flBestAnchorScore = 999999.0;
    new Float:vBestAnchorPos[3];

    new ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "targetname", "uk_whiplash_anchor")) > 0)
    {
        if (!pev_valid(ent)) continue;
        new Float:vPos[3];
        pev(ent, pev_origin, vPos);
        new Float:flDist = get_distance_f(vEye, vPos);
        if (flDist > flRange || flDist < 48.0) continue;

        new Float:flDot, Float:flPerp;
        GetRayAlignment(vEye, vAim, vPos, flDot, flPerp);
        if ((flDot >= 0.94 || flPerp <= 64.0) && flDot > 0.5 && IsWorldLosClear(id, vEye, vPos))
        {
            if (flPerp < flBestAnchorScore)
            {
                flBestAnchorScore = flPerp;
                iBestAnchor = ent;
                xs_vec_copy(vPos, vBestAnchorPos);
            }
        }
    }

    if (iBestAnchor > 0)
    {
        AttachWhiplash(id, UK_WHIP_PULL_SELF, iBestAnchor, vBestAnchorPos);
        return;
    }

    /* Priority 2: Enemy player within cone (dot >= 0.94) */
    new iBestEnemy = 0;
    new Float:flBestEnemyDot = 0.94;
    new Float:vBestEnemyPos[3];

    for (new target = 1; target <= MaxClients; target++)
    {
        if (target == id || !is_user_alive(target) || !IsEnemy(id, target))
        {
            continue;
        }
        new Float:vPos[3];
        GetPlayerCenter(target, vPos);
        new Float:flDist = get_distance_f(vEye, vPos);
        if (flDist > flRange || flDist < 64.0) continue;

        new Float:flDot, Float:flPerp;
        GetRayAlignment(vEye, vAim, vPos, flDot, flPerp);
        if ((flDot >= flBestEnemyDot || (flPerp <= 38.0 && flDot >= 0.85)) && IsTargetLosClear(id, target, vEye, vPos))
        {
            flBestEnemyDot = flDot;
            iBestEnemy = target;
            xs_vec_copy(vPos, vBestEnemyPos);
        }
    }

    if (iBestEnemy > 0)
    {
        AttachWhiplash(id, UK_WHIP_PULL_ENEMY, iBestEnemy, vBestEnemyPos);
        return;
    }

    /* Priority 3: World / solid brush geometry (excluding CONTENTS_SKY) */
    new Float:vEnd[3];
    xs_vec_mul_scalar(vAim, flRange, vEnd);
    xs_vec_add(vEye, vEnd, vEnd);

    new tr = create_tr2();
    engfunc(EngFunc_TraceLine, vEye, vEnd, IGNORE_MONSTERS, id, tr);
    new Float:flFrac;
    get_tr2(tr, TR_flFraction, flFrac);
    new pHit = get_tr2(tr, TR_pHit);
    new Float:vHit[3];
    get_tr2(tr, TR_vecEndPos, vHit);
    free_tr2(tr);

    if (flFrac < 1.0 && !(1 <= pHit <= MaxClients))
    {
        new iContents = engfunc(EngFunc_PointContents, vHit);
        if (iContents != CONTENTS_SKY && get_distance_f(vEye, vHit) >= 72.0)
        {
            AttachWhiplash(id, UK_WHIP_PULL_SELF, 0, vHit);
            return;
        }
    }

    /* Miss: brief cooldown */
    g_flWhipReady[id] = flNow + 0.35;
    emit_sound(id, CHAN_WEAPON, "weapons/knife_slash1.wav", 0.55, ATTN_NORM, 0, 125);
    SyncPlayerState(id);
}

AttachWhiplash(id, iMode, iTargetEnt, const Float:vTarget[3])
{
    new Float:flNow = get_gametime();
    g_iWhipMode[id] = iMode;
    g_iWhipTargetEnt[id] = iTargetEnt;
    xs_vec_copy(vTarget, g_vWhipTarget[id]);
    g_flWhipStartTime[id] = flNow;
    g_flWhipNextBeam[id] = 0.0;
    g_bPrevWhipPulling[id] = false;
    g_flWhipReady[id] = flNow + get_pcvar_float(g_pCvarWhipCd);

    emit_sound(id, CHAN_WEAPON, "weapons/xbow_fire1.wav", 0.85, ATTN_NORM, 0, 110);
    if (iMode == UK_WHIP_PULL_ENEMY)
    {
        emit_sound(iTargetEnt, CHAN_BODY, "weapons/xbow_hitbod1.wav", 0.85, ATTN_NORM, 0, 100);
    }
    else
    {
        emit_sound(id, CHAN_ITEM, "weapons/xbow_hit1.wav", 0.75, ATTN_NORM, 0, 105);
    }

    server_cmd("uk_srv_whiplash %d 1 %d %d %.2f %.2f %.2f", id, iMode, iTargetEnt, vTarget[0], vTarget[1], vTarget[2]);
    server_exec();
    SyncPlayerState(id);
}

ProcessActiveWhiplash(id)
{
    new Float:flNow = get_gametime();
    new Float:vEye[3];
    pev(id, pev_origin, vEye);
    new Float:vViewOfs[3];
    pev(id, pev_view_ofs, vViewOfs);
    xs_vec_add(vEye, vViewOfs, vEye);

    if (g_iWhipMode[id] == UK_WHIP_PULL_SELF)
    {
        new Float:flDist = get_distance_f(vEye, g_vWhipTarget[id]);
        if (flDist < 72.0 || (flNow - g_flWhipStartTime[id]) > 2.5)
        {
            ReleaseWhiplash(id, true);
            return;
        }
    }
    else if (g_iWhipMode[id] == UK_WHIP_PULL_ENEMY)
    {
        new target = g_iWhipTargetEnt[id];
        if (!(1 <= target <= MaxClients) || !is_user_alive(target) || (flNow - g_flWhipStartTime[id]) > 1.8)
        {
            ReleaseWhiplash(id, true);
            return;
        }

        new Float:vTarget[3];
        GetPlayerCenter(target, vTarget);
        xs_vec_copy(vTarget, g_vWhipTarget[id]);

        new Float:flDist = get_distance_f(vEye, vTarget);
        if (flDist < 96.0 || flDist > 2100.0)
        {
            ReleaseWhiplash(id, true);
            return;
        }

        new Float:vDir[3];
        xs_vec_sub(vEye, vTarget, vDir);
        xs_vec_normalize(vDir, vDir);

        new Float:vPull[3];
        xs_vec_mul_scalar(vDir, UK_WHIP_PULL_SPEED, vPull);
        vPull[2] += 90.0;
        set_pev(target, pev_flags, pev(target, pev_flags) & ~FL_ONGROUND);
        set_pev(target, pev_velocity, vPull);
    }

    if (flNow >= g_flWhipNextBeam[id])
    {
        g_flWhipNextBeam[id] = flNow + 0.08;
        DrawFallbackBeam(vEye, g_vWhipTarget[id], 120, 230, 120, 2, 10);
    }
}

ReleaseWhiplash(id, bool:bApplyCd)
{
    g_iWhipMode[id] = UK_WHIP_NONE;
    g_iWhipTargetEnt[id] = 0;
    g_bPrevWhipPulling[id] = false;

    if (bApplyCd)
    {
        new Float:flCd = get_gametime() + get_pcvar_float(g_pCvarWhipCd);
        if (flCd > g_flWhipReady[id])
        {
            g_flWhipReady[id] = flCd;
        }
    }

    if (is_user_connected(id))
    {
        set_pev(id, pev_euser2, 0);
        server_cmd("uk_srv_whiplash %d 0 0 0 0 0 0", id);
        server_exec();
        SyncPlayerState(id);
    }
}

/* =========================================================================
 * Marksman Revolver & Coins (RICOSHOT / ULTRARICOSHOT / Fistful of Dollar)
 * ========================================================================= */

public Cmd_Marksman(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    ClearAttackerSpawnProtection(id);

    if (!user_has_weapon(id, CSW_DEAGLE))
    {
        give_item(id, "weapon_deagle");
    }
    cs_set_user_bpammo(id, CSW_DEAGLE, 200);
    engclient_cmd(id, "weapon_deagle");
    g_iActiveUkWeapon[id] = UK_WPN_MARKSMAN;
    SyncPlayerState(id);
    return PLUGIN_HANDLED;
}

public Cmd_Coin(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    if (g_iCoins[id] <= 0)
    {
        return PLUGIN_HANDLED;
    }

    ClearAttackerSpawnProtection(id);

    new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
    if (!pev_valid(ent))
    {
        return PLUGIN_HANDLED;
    }

    g_iCoins[id]--;
    if (g_flCoinRegenTimer[id] <= 0.0)
    {
        g_flCoinRegenTimer[id] = get_gametime() + floatmax(0.2, get_pcvar_float(g_pCvarCoinRegen));
    }

    new Float:vEye[3], Float:vAim[3], Float:vPlayerVel[3], Float:vSpawn[3], Float:vCoinVel[3];
    GetPlayerEyeAndAim(id, vEye, vAim);
    pev(id, pev_velocity, vPlayerVel);

    GetSafeSpawnPosInFront(id, vEye, vAim, 32.0, vSpawn);
    ClampToSafeWorldBounds(vSpawn);

    /* Inherit player horizontal momentum + positive Z so dashing players never collide with own coin */
    vCoinVel[0] = vPlayerVel[0] + vAim[0] * 360.0;
    vCoinVel[1] = vPlayerVel[1] + vAim[1] * 360.0;
    vCoinVel[2] = floatmax(0.0, vPlayerVel[2]) + vAim[2] * 360.0 + 260.0;
    ClampVelocityNetSafe(vCoinVel);

    set_pev(ent, pev_classname, "uk_coin");
    engfunc(EngFunc_SetModel, ent, "models/pshell.mdl");
    set_pev(ent, pev_scale, 2.5);
    set_pev(ent, pev_rendermode, kRenderNormal);
    set_pev(ent, pev_renderfx, kRenderFxGlowShell);
    set_pev(ent, pev_rendercolor, Float:{255.0, 210.0, 30.0});
    set_pev(ent, pev_renderamt, 20.0);

    set_pev(ent, pev_movetype, MOVETYPE_TOSS);
    set_pev(ent, pev_solid, SOLID_BBOX);
    engfunc(EngFunc_SetSize, ent, Float:{-10.0, -10.0, -10.0}, Float:{10.0, 10.0, 10.0});
    engfunc(EngFunc_SetOrigin, ent, vSpawn);
    set_pev(ent, pev_velocity, vCoinVel);
    set_pev(ent, pev_gravity, 0.85);

    /* CRITICAL: owner = 0 so FireBullets3 never skips thrower's coin; store thrower in iuser1, consumed in iuser2 */
    set_pev(ent, pev_owner, 0);
    set_pev(ent, pev_iuser1, id);
    set_pev(ent, pev_iuser2, 0);
    set_pev(ent, pev_takedamage, DAMAGE_YES);
    set_pev(ent, pev_health, 1000.0);
    set_pev(ent, pev_fuser1, get_gametime());
    set_pev(ent, pev_fuser2, get_gametime());
    set_pev(ent, pev_nextthink, get_gametime() + 0.08);

    emit_sound(id, CHAN_ITEM, "weapons/ric_metal-1.wav", 0.75, ATTN_NORM, 0, 135);
    client_cmd(id, "spk buttons/bell1");
    SendUKFx(UK_FX_COIN_GLINT, vSpawn[0], vSpawn[1], vSpawn[2], 0.0, 0.0, 0.0, 255, 215, 40);

    g_iActiveUkWeapon[id] = UK_WPN_MARKSMAN;
    SyncPlayerState(id);
    return PLUGIN_HANDLED;
}

public OnCoinThink(ent)
{
    if (!pev_valid(ent) || pev(ent, pev_iuser2))
    {
        return;
    }

    new Float:flNow = get_gametime();
    new Float:flSpawnTime;
    pev(ent, pev_fuser1, flSpawnTime);

    new Float:vPos[3];
    pev(ent, pev_origin, vPos);

    if ((flNow - flSpawnTime) >= 3.5 || engfunc(EngFunc_PointContents, vPos) == CONTENTS_WATER || IsOutOfSafeBounds(vPos))
    {
        RemoveCoinEntity(ent);
        return;
    }

    new Float:flNextGlint;
    pev(ent, pev_fuser2, flNextGlint);
    if (flNow >= flNextGlint)
    {
        set_pev(ent, pev_fuser2, flNow + 0.28);
        SendUKFx(UK_FX_COIN_GLINT, vPos[0], vPos[1], vPos[2], 0.0, 0.0, 0.0, 255, 215, 40);
    }

    set_pev(ent, pev_nextthink, flNow + 0.1);
}

public OnCoinTouch(ent, other)
{
    if (!pev_valid(ent) || pev(ent, pev_iuser2))
    {
        return;
    }

    new Float:flNow = get_gametime();
    new Float:flSpawnTime;
    pev(ent, pev_fuser1, flSpawnTime);

    if (other == pev(ent, pev_iuser1) && (flNow - flSpawnTime) < 0.20)
    {
        return;
    }

    if ((flNow - flSpawnTime) >= 0.15 && (other == 0 || other > MaxClients))
    {
        RemoveCoinEntity(ent);
    }
}

public OnInfoTarget_TraceAttack_Pre(ent, attacker, Float:damage, Float:dir[3], tracehandle, damagebits)
{
    if (!g_bUkEnabled || !pev_valid(ent) || pev(ent, pev_iuser2))
    {
        return HAM_IGNORED;
    }

    new szClass[24];
    pev(ent, pev_classname, szClass, charsmax(szClass));
    if (!equal(szClass, "uk_coin"))
    {
        return HAM_IGNORED;
    }

    if (1 <= attacker <= MaxClients && is_user_alive(attacker))
    {
        TriggerCoinRicoshot(ent, attacker, 60.0, false);
    }
    return HAM_SUPERCEDE;
}

TriggerCoinRicoshot(firstCoin, attacker, Float:flBaseDmg, bool:bIsRail)
{
    if (!pev_valid(firstCoin) || pev(firstCoin, pev_iuser2))
    {
        return;
    }

    new Float:vLastPos[3], Float:vEye[3];
    GetPlayerEyePos(attacker, vEye);
    pev(firstCoin, pev_origin, vLastPos);

    set_pev(firstCoin, pev_iuser2, 1);
    RemoveCoinEntity(firstCoin);

    new r = bIsRail ? 80 : 255;
    new g = bIsRail ? 230 : 215;
    new b = bIsRail ? 255 : 40;

    /* Beam from shooter to first coin */
    SendUKFx(UK_FX_BEAM, vEye[0], vEye[1], vEye[2] - 4.0, vLastPos[0], vLastPos[1], vLastPos[2], r, g, b);
    DrawFallbackBeam(vEye, vLastPos, r, g, b, 3, 2);

    new iChain = 1;
    while (iChain < UK_MAX_COINS)
    {
        new iNextCoin = FindNearestVisibleCoin(vLastPos, 1600.0);
        if (!iNextCoin)
        {
            break;
        }

        new Float:vNextPos[3];
        pev(iNextCoin, pev_origin, vNextPos);
        set_pev(iNextCoin, pev_iuser2, 1);
        RemoveCoinEntity(iNextCoin);

        SendUKFx(UK_FX_BEAM, vLastPos[0], vLastPos[1], vLastPos[2], vNextPos[0], vNextPos[1], vNextPos[2], r, g, b);
        DrawFallbackBeam(vLastPos, vNextPos, r, g, b, 3, 2);

        xs_vec_copy(vNextPos, vLastPos);
        iChain++;
    }

    new iMaxTargets = bIsRail ? 3 : 1;
    new bool:bHit[33];
    new Float:flTotalDmg = bIsRail ? (140.0 + 45.0 * float(iChain)) : (flBaseDmg * (1.0 + 0.55 * float(iChain - 1)));
    new iTargetsHit = 0;

    for (new t = 0; t < iMaxTargets; t++)
    {
        new enemy = FindNearestVisibleEnemy(attacker, vLastPos, 2000.0, bHit);
        if (!enemy)
        {
            break;
        }
        bHit[enemy] = true;
        iTargetsHit++;

        new Float:vTargetPos[3];
        GetPlayerHeadChestPos(enemy, vTargetPos);

        SendUKFx(UK_FX_BEAM, vLastPos[0], vLastPos[1], vLastPos[2], vTargetPos[0], vTargetPos[1], vTargetPos[2], r, g, b);
        DrawFallbackBeam(vLastPos, vTargetPos, r, g, b, 4, 3);

        DealUkDamage(enemy, attacker, attacker, flTotalDmg, bIsRail ? DMG_ENERGYBEAM : DMG_BULLET);
        if (bIsRail)
        {
            xs_vec_copy(vTargetPos, vLastPos);
        }
    }

    emit_sound(attacker, CHAN_WEAPON, "weapons/ric1.wav", 0.9, ATTN_NORM, 0, 100 + iChain * 8);

    new szLabel[32];
    if (bIsRail)
    {
        if (iChain > 1) formatex(szLabel, charsmax(szLabel), "+ULTRARICOSHOT x%d", iChain);
        else copy(szLabel, charsmax(szLabel), "+ULTRARICOSHOT");
        new iPts = 220 * iChain;
        AddStylePoints(attacker, iPts, STYLE_SRC_ULTRARICOSHOT);
        SendUKEvent(attacker, UK_EVT_ULTRARICOSHOT, iChain, floatround(flTotalDmg), szLabel);
    }
    else
    {
        if (iChain > 1) formatex(szLabel, charsmax(szLabel), "+RICOSHOT x%d", iChain);
        else copy(szLabel, charsmax(szLabel), "+RICOSHOT");
        new iPts = 110 * iChain + (iTargetsHit > 0 ? 40 : 0);
        AddStylePoints(attacker, iPts, STYLE_SRC_RICOSHOT);
        SendUKEvent(attacker, UK_EVT_RICOSHOT, iChain, floatround(flTotalDmg), szLabel);
    }
    SyncPlayerState(attacker);
}

/* =========================================================================
 * Shotgun + Projectile Boost & Feedbacker Parry + Hitstop
 * ========================================================================= */

public Cmd_Shotgun(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    ClearAttackerSpawnProtection(id);

    if (!user_has_weapon(id, CSW_M3))
    {
        give_item(id, "weapon_m3");
    }
    cs_set_user_bpammo(id, CSW_M3, 200);
    engclient_cmd(id, "weapon_m3");
    g_iActiveUkWeapon[id] = UK_WPN_SHOTGUN;
    SyncPlayerState(id);
    return PLUGIN_HANDLED;
}

public Cmd_Parry(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    new Float:flNow = get_gametime();
    ClearAttackerSpawnProtection(id);

    new Float:vEye[3], Float:vAim[3];
    GetPlayerEyeAndAim(id, vEye, vAim);

    /* 1. Shotgun Projectile Boost check (0.25s window after M3/XM1014 fire) */
    if (flNow <= g_flProjBoostWindow[id] && flNow >= g_flProjBoostReady[id])
    {
        g_flProjBoostWindow[id] = 0.0;
        g_flProjBoostReady[id] = flNow + get_pcvar_float(g_pCvarProjBoostCd);
        SpawnProjectileBoost(id, vEye, vAim);
        return PLUGIN_HANDLED;
    }

    if (flNow < g_flParryReady[id])
    {
        return PLUGIN_HANDLED;
    }
    g_flParryReady[id] = flNow + get_pcvar_float(g_pCvarParryCd);

    /* 2. Check parriable entities in forward cone (dist <= 125u, dot >= 0.45) */
    new ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityInSphere, ent, vEye, 125.0)) > 0)
    {
        if (!pev_valid(ent) || ent == id)
        {
            continue;
        }

        new szClass[24];
        pev(ent, pev_classname, szClass, charsmax(szClass));

        new Float:vEntPos[3];
        pev(ent, pev_origin, vEntPos);
        new Float:flDot, Float:flPerp;
        GetRayAlignment(vEye, vAim, vEntPos, flDot, flPerp);
        if (flDot < 0.45)
        {
            continue;
        }

        if (equal(szClass, "uk_rocket"))
        {
            new Float:flSpawnTime;
            pev(ent, pev_fuser1, flSpawnTime);
            if (pev(ent, pev_iuser1) == id && (flNow - flSpawnTime) < 0.12)
            {
                continue;
            }
            new Float:vNewVel[3], Float:vNewAngles[3];
            xs_vec_mul_scalar(vAim, 2400.0, vNewVel);
            vector_to_angle(vAim, vNewAngles);
            set_pev(ent, pev_velocity, vNewVel);
            set_pev(ent, pev_angles, vNewAngles);
            set_pev(ent, pev_iuser1, id);
            set_pev(ent, pev_fuser1, flNow);
            set_pev(ent, pev_fuser2, 160.0);
            OnParrySuccess(id, vEntPos, "+PARRY", UK_EVT_PARRY, 160);
            return PLUGIN_HANDLED;
        }
        else if (equal(szClass, "uk_proj_boost"))
        {
            new Float:vNewVel[3];
            xs_vec_mul_scalar(vAim, 2600.0, vNewVel);
            set_pev(ent, pev_velocity, vNewVel);
            set_pev(ent, pev_iuser1, id);
            set_pev(ent, pev_fuser1, flNow);
            OnParrySuccess(id, vEntPos, "+PARRY", UK_EVT_PARRY, 160);
            return PLUGIN_HANDLED;
        }
        else if (equal(szClass, "uk_coin") && !pev(ent, pev_iuser2))
        {
            /* Fistful of Dollar */
            set_pev(ent, pev_iuser2, 1);
            RemoveCoinEntity(ent);

            new bool:bHit[33];
            new enemy = FindNearestVisibleEnemy(id, vEntPos, 1800.0, bHit);
            if (enemy)
            {
                new Float:vTarget[3];
                GetPlayerHeadChestPos(enemy, vTarget);
                SendUKFx(UK_FX_BEAM, vEntPos[0], vEntPos[1], vEntPos[2], vTarget[0], vTarget[1], vTarget[2], 255, 220, 50);
                DrawFallbackBeam(vEntPos, vTarget, 255, 220, 50, 4, 3);
                DealUkDamage(enemy, id, id, 75.0, DMG_BULLET);
            }

            HealPlayerCapped(id, 20);
            SendScreenFade(id, 1<<9, 1<<8, 0, 255, 230, 120, 55);
            emit_sound(id, CHAN_WEAPON, "weapons/ric4.wav", 0.9, ATTN_NORM, 0, 115);
            AddStylePoints(id, 140, STYLE_SRC_FISTFUL);
            SendUKEvent(id, UK_EVT_FISTFUL_OF_DOLLAR, 0, 140, "+FISTFUL OF DOLLAR");
            SendUKEvent(id, UK_EVT_HITSTOP, 45, 0, "");
            SendUKFx(UK_FX_PARRY_FLASH, vEntPos[0], vEntPos[1], vEntPos[2], 0.0, 0.0, 0.0, 255, 220, 60);
            SyncPlayerState(id);
            return PLUGIN_HANDLED;
        }
    }

    /* 3. Close-range enemy melee punch (dist <= 115u, dot >= 0.45) */
    new iBestVictim = 0;
    new Float:flBestDist = 116.0;
    new Float:vBestPos[3];

    for (new target = 1; target <= MaxClients; target++)
    {
        if (target == id || !is_user_alive(target) || !IsEnemy(id, target))
        {
            continue;
        }
        new Float:vTarget[3];
        GetPlayerCenter(target, vTarget);
        new Float:flDist = get_distance_f(vEye, vTarget);
        if (flDist <= flBestDist)
        {
            new Float:flDot, Float:flPerp;
            GetRayAlignment(vEye, vAim, vTarget, flDot, flPerp);
            if (flDot >= 0.45 && IsTargetLosClear(id, target, vEye, vTarget))
            {
                flBestDist = flDist;
                iBestVictim = target;
                xs_vec_copy(vTarget, vBestPos);
            }
        }
    }

    if (iBestVictim > 0)
    {
        DealUkDamage(iBestVictim, id, id, 45.0, DMG_CLUB);
        new Float:vKnock[3];
        xs_vec_mul_scalar(vAim, 600.0, vKnock);
        vKnock[2] = floatmax(vKnock[2], 180.0);
        set_pev(iBestVictim, pev_flags, pev(iBestVictim, pev_flags) & ~FL_ONGROUND);
        set_pev(iBestVictim, pev_velocity, vKnock);

        OnParrySuccess(id, vBestPos, "+PARRY", UK_EVT_PARRY, 130);
        return PLUGIN_HANDLED;
    }

    /* Miss punch */
    emit_sound(id, CHAN_WEAPON, "weapons/knife_slash1.wav", 0.7, ATTN_NORM, 0, 105);
    return PLUGIN_HANDLED;
}

OnParrySuccess(id, const Float:vPos[3], const szLabel[], iEvtType, iStylePts)
{
    HealPlayerCapped(id, 35);
    SendScreenFade(id, 1<<9, 1<<8, 0, 255, 240, 180, 75);
    emit_sound(id, CHAN_WEAPON, "weapons/ric4.wav", 1.0, ATTN_NORM, 0, 110);

    AddStylePoints(id, iStylePts, STYLE_SRC_PARRY);
    SendUKEvent(id, iEvtType, 0, iStylePts, szLabel);
    SendUKEvent(id, UK_EVT_HITSTOP, 45, 0, "");
    SendUKFx(UK_FX_PARRY_FLASH, vPos[0], vPos[1], vPos[2], 0.0, 0.0, 0.0, 255, 235, 130);
    SyncPlayerState(id);
}

SpawnProjectileBoost(id, const Float:vEye[3], const Float:vAim[3])
{
    new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
    if (!pev_valid(ent))
    {
        return;
    }

    new Float:vSpawn[3], Float:vVel[3], Float:vAngles[3];
    GetSafeSpawnPosInFront(id, vEye, vAim, 28.0, vSpawn);
    ClampToSafeWorldBounds(vSpawn);

    xs_vec_mul_scalar(vAim, 2200.0, vVel);
    vector_to_angle(vAim, vAngles);

    set_pev(ent, pev_classname, "uk_proj_boost");
    engfunc(EngFunc_SetModel, ent, "models/shell.mdl");
    set_pev(ent, pev_scale, 2.2);
    set_pev(ent, pev_movetype, MOVETYPE_FLY);
    set_pev(ent, pev_solid, SOLID_BBOX);
    engfunc(EngFunc_SetSize, ent, Float:{-4.0, -4.0, -4.0}, Float:{4.0, 4.0, 4.0});
    engfunc(EngFunc_SetOrigin, ent, vSpawn);
    set_pev(ent, pev_angles, vAngles);
    set_pev(ent, pev_velocity, vVel);
    set_pev(ent, pev_owner, 0);
    set_pev(ent, pev_iuser1, id);
    set_pev(ent, pev_iuser2, 0);
    set_pev(ent, pev_fuser1, get_gametime());
    set_pev(ent, pev_nextthink, get_gametime() + 3.0);

    message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
    write_byte(TE_BEAMFOLLOW);
    write_short(ent);
    write_short(g_sprBeam);
    write_byte(5);
    write_byte(6);
    write_byte(255);
    write_byte(140);
    write_byte(30);
    write_byte(220);
    message_end();

    SendScreenFade(id, 1<<9, 1<<7, 0, 255, 180, 60, 45);
    emit_sound(id, CHAN_WEAPON, "weapons/ric4.wav", 0.9, ATTN_NORM, 0, 125);
    AddStylePoints(id, 140, STYLE_SRC_PROJ_BOOST);
    SendUKEvent(id, UK_EVT_PROJ_BOOST, 0, 140, "+PROJECTILE BOOST");
    SendUKEvent(id, UK_EVT_HITSTOP, 35, 0, "");
    SyncPlayerState(id);
}

public OnProjBoostThink(ent)
{
    if (pev_valid(ent))
    {
        engfunc(EngFunc_RemoveEntity, ent);
    }
}

public OnProjBoostTouch(ent, other)
{
    if (!pev_valid(ent) || pev(ent, pev_iuser2))
    {
        return;
    }

    new owner = pev(ent, pev_iuser1);
    new Float:flSpawnTime;
    pev(ent, pev_fuser1, flSpawnTime);
    if (other == owner && (get_gametime() - flSpawnTime) < 0.06)
    {
        return;
    }

    set_pev(ent, pev_iuser2, 1);
    set_pev(ent, pev_solid, SOLID_NOT);

    new Float:vPos[3];
    pev(ent, pev_origin, vPos);

    new iRealOwner = (1 <= owner <= MaxClients && is_user_connected(owner)) ? owner : 0;

    for (new target = 1; target <= MaxClients; target++)
    {
        if (target == owner || !is_user_alive(target))
        {
            continue;
        }
        if (iRealOwner && !IsEnemy(iRealOwner, target))
        {
            continue;
        }
        new Float:vTarget[3];
        GetPlayerCenter(target, vTarget);
        new Float:flDist = get_distance_f(vPos, vTarget);
        if (flDist <= 130.0)
        {
            new Float:flDmg = 95.0 * floatmax(0.35, 1.0 - (flDist / 150.0));
            DealUkDamage(target, ent, iRealOwner, flDmg, DMG_BLAST);

            new Float:vPush[3];
            xs_vec_sub(vTarget, vPos, vPush);
            if (xs_vec_len(vPush) > 1.0) xs_vec_normalize(vPush, vPush);
            xs_vec_mul_scalar(vPush, 480.0, vPush);
            vPush[2] += 180.0;
            set_pev(target, pev_flags, pev(target, pev_flags) & ~FL_ONGROUND);
            set_pev(target, pev_velocity, vPush);
        }
    }

    DrawExplosionEffect(vPos, 130.0, 255, 150, 40);
    emit_sound(ent, CHAN_BODY, "weapons/explode3.wav", 0.9, ATTN_NORM, 0, 115);
    engfunc(EngFunc_RemoveEntity, ent);
}

/* =========================================================================
 * Railcannon (+ ULTRARICOSHOT)
 * ========================================================================= */

public Cmd_Railcannon(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    new Float:flNow = get_gametime();
    if (flNow < g_flRailReady[id])
    {
        return PLUGIN_HANDLED;
    }

    ClearAttackerSpawnProtection(id);
    g_flRailReady[id] = flNow + get_pcvar_float(g_pCvarRailCd);
    g_iActiveUkWeapon[id] = UK_WPN_RAILCANNON;

    new Float:vEye[3], Float:vAim[3];
    GetPlayerEyeAndAim(id, vEye, vAim);

    /* Check coin hit first -> ULTRARICOSHOT */
    new iHitCoin = FindCoinAlongRay(id, vEye, vAim, 22.0);
    if (iHitCoin > 0)
    {
        emit_sound(id, CHAN_WEAPON, "weapons/gauss2.wav", 1.0, ATTN_NORM, 0, 105);
        TriggerCoinRicoshot(iHitCoin, id, 140.0, true);
        return PLUGIN_HANDLED;
    }

    /* Piercing TraceLine loop through multiple enemies */
    new Float:vStart[3], Float:vEnd[3], Float:vFinalHit[3];
    xs_vec_copy(vEye, vStart);
    xs_vec_mul_scalar(vAim, 4096.0, vEnd);
    xs_vec_add(vEye, vEnd, vEnd);
    xs_vec_copy(vEnd, vFinalHit);

    new bool:bHit[33];
    new iSkip = id;
    new iPierced = 0;

    for (new step = 0; step < 16; step++)
    {
        new tr = create_tr2();
        engfunc(EngFunc_TraceLine, vStart, vEnd, DONT_IGNORE_MONSTERS, iSkip, tr);
        new Float:flFrac;
        get_tr2(tr, TR_flFraction, flFrac);
        new pHit = get_tr2(tr, TR_pHit);
        new Float:vHit[3];
        get_tr2(tr, TR_vecEndPos, vHit);
        free_tr2(tr);

        xs_vec_copy(vHit, vFinalHit);

        if (flFrac >= 1.0)
        {
            break;
        }

        if (1 <= pHit <= MaxClients)
        {
            if (is_user_alive(pHit) && !bHit[pHit] && IsEnemy(id, pHit))
            {
                bHit[pHit] = true;
                iPierced++;
                DealUkDamage(pHit, id, id, 125.0, DMG_ENERGYBEAM);
            }
            iSkip = pHit;
            xs_vec_mul_scalar(vAim, 2.0, vStart);
            xs_vec_add(vHit, vStart, vStart);
            if (get_distance_f(vEye, vStart) >= 4090.0)
            {
                break;
            }
        }
        else
        {
            break;
        }
    }

    SendUKFx(UK_FX_BEAM, vEye[0], vEye[1], vEye[2] - 4.0, vFinalHit[0], vFinalHit[1], vFinalHit[2], 40, 200, 255);
    DrawFallbackBeam(vEye, vFinalHit, 40, 200, 255, 6, 4);
    emit_sound(id, CHAN_WEAPON, "weapons/gauss2.wav", 1.0, ATTN_NORM, 0, 100);

    if (iPierced > 0)
    {
        AddStylePoints(id, 130 * iPierced, STYLE_SRC_RAILCANNON);
    }
    SendUKEvent(id, UK_EVT_RAILCANNON, iPierced, 125, "+RAILCANNON");
    SyncPlayerState(id);
    return PLUGIN_HANDLED;
}

/* =========================================================================
 * Rocket Launcher (Rocket Jump + Airshot + Parriable)
 * ========================================================================= */

public Cmd_Rocket(id)
{
    if (!g_bUkEnabled || !is_user_alive(id))
    {
        return PLUGIN_HANDLED;
    }

    new Float:flNow = get_gametime();
    if (flNow < g_flRocketReady[id])
    {
        return PLUGIN_HANDLED;
    }

    ClearAttackerSpawnProtection(id);
    g_flRocketReady[id] = flNow + get_pcvar_float(g_pCvarRocketCd);
    g_iActiveUkWeapon[id] = UK_WPN_ROCKET;

    new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
    if (!pev_valid(ent))
    {
        return PLUGIN_HANDLED;
    }

    new Float:vEye[3], Float:vAim[3], Float:vSpawn[3], Float:vVel[3], Float:vAngles[3];
    GetPlayerEyeAndAim(id, vEye, vAim);
    GetSafeSpawnPosInFront(id, vEye, vAim, 28.0, vSpawn);
    ClampToSafeWorldBounds(vSpawn);

    xs_vec_mul_scalar(vAim, 1150.0, vVel);
    vector_to_angle(vAim, vAngles);

    set_pev(ent, pev_classname, "uk_rocket");
    engfunc(EngFunc_SetModel, ent, "models/rpgrocket.mdl");
    set_pev(ent, pev_movetype, MOVETYPE_FLY);
    set_pev(ent, pev_solid, SOLID_BBOX);
    engfunc(EngFunc_SetSize, ent, Float:{-4.0, -4.0, -4.0}, Float:{4.0, 4.0, 4.0});
    engfunc(EngFunc_SetOrigin, ent, vSpawn);
    set_pev(ent, pev_angles, vAngles);
    set_pev(ent, pev_velocity, vVel);
    set_pev(ent, pev_owner, 0);
    set_pev(ent, pev_iuser1, id);
    set_pev(ent, pev_iuser2, 0);
    set_pev(ent, pev_fuser1, flNow);
    set_pev(ent, pev_fuser2, 105.0);
    set_pev(ent, pev_nextthink, flNow + 4.0);

    message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
    write_byte(TE_BEAMFOLLOW);
    write_short(ent);
    write_short(g_sprBeam);
    write_byte(7);
    write_byte(5);
    write_byte(255);
    write_byte(110);
    write_byte(30);
    write_byte(200);
    message_end();

    emit_sound(id, CHAN_WEAPON, "weapons/rocketfire1.wav", 0.9, ATTN_NORM, 0, 105);
    SyncPlayerState(id);
    return PLUGIN_HANDLED;
}

public OnRocketThink(ent)
{
    if (pev_valid(ent))
    {
        engfunc(EngFunc_RemoveEntity, ent);
    }
}

public OnRocketTouch(ent, other)
{
    if (!pev_valid(ent) || pev(ent, pev_iuser2))
    {
        return;
    }

    new owner = pev(ent, pev_iuser1);
    new Float:flSpawnTime;
    pev(ent, pev_fuser1, flSpawnTime);
    if (other == owner && (get_gametime() - flSpawnTime) < 0.06)
    {
        return;
    }

    set_pev(ent, pev_iuser2, 1);
    set_pev(ent, pev_solid, SOLID_NOT);

    new Float:vPos[3];
    pev(ent, pev_origin, vPos);
    new Float:flBaseDmg;
    pev(ent, pev_fuser2, flBaseDmg);
    if (flBaseDmg <= 0.0) flBaseDmg = 105.0;

    new iRealOwner = (1 <= owner <= MaxClients && is_user_connected(owner)) ? owner : 0;

    for (new target = 1; target <= MaxClients; target++)
    {
        if (!is_user_alive(target))
        {
            continue;
        }

        new Float:vTarget[3];
        GetPlayerCenter(target, vTarget);
        new Float:flDist = get_distance_f(vPos, vTarget);
        if (flDist > 165.0)
        {
            continue;
        }

        if (target == owner)
        {
            /* Self Rocket Jump impulse (save FL_ONGROUND before clearing it!) */
            new bool:bWasOnGround = bool:(pev(target, pev_flags) & FL_ONGROUND);
            new Float:vJumpDir[3], Float:vCurVel[3];
            xs_vec_sub(vTarget, vPos, vJumpDir);
            if (xs_vec_len(vJumpDir) > 1.0)
            {
                xs_vec_normalize(vJumpDir, vJumpDir);
            }
            else
            {
                vJumpDir[0] = 0.0; vJumpDir[1] = 0.0; vJumpDir[2] = 1.0;
            }
            pev(target, pev_velocity, vCurVel);
            vCurVel[0] += vJumpDir[0] * 650.0;
            vCurVel[1] += vJumpDir[1] * 650.0;
            vCurVel[2] = floatmax(vCurVel[2] + vJumpDir[2] * 650.0, 420.0);
            ClampVelocityNetSafe(vCurVel);
            set_pev(target, pev_flags, pev(target, pev_flags) & ~FL_ONGROUND);
            set_pev(target, pev_velocity, vCurVel);

            if (bWasOnGround)
            {
                DealUkDamage(target, ent, iRealOwner, 12.0, DMG_BLAST);
            }
            continue;
        }

        if (iRealOwner && !IsEnemy(iRealOwner, target))
        {
            continue;
        }

        new bool:bAirborne = !(pev(target, pev_flags) & FL_ONGROUND);
        new Float:flFalloff = floatmax(0.30, 1.0 - (flDist / 185.0));
        new Float:flDmg = flBaseDmg * flFalloff + (bAirborne ? 35.0 : 0.0);

        DealUkDamage(target, ent, iRealOwner, flDmg, DMG_BLAST);

        new Float:vPush[3];
        xs_vec_sub(vTarget, vPos, vPush);
        if (xs_vec_len(vPush) > 1.0) xs_vec_normalize(vPush, vPush);
        xs_vec_mul_scalar(vPush, 450.0 * flFalloff, vPush);
        vPush[2] += 200.0;
        set_pev(target, pev_flags, pev(target, pev_flags) & ~FL_ONGROUND);
        set_pev(target, pev_velocity, vPush);

        if (bAirborne && iRealOwner)
        {
            AddStylePoints(iRealOwner, 160, STYLE_SRC_AIRSHOT);
            SendUKEvent(iRealOwner, UK_EVT_ROCKET_AIRSHOT, 0, 160, "+AIRSHOT");
            SyncPlayerState(iRealOwner);
        }
        else if (iRealOwner)
        {
            AddStylePoints(iRealOwner, 75, STYLE_SRC_ROCKET);
        }
    }

    DrawExplosionEffect(vPos, 165.0, 255, 110, 40);
    emit_sound(ent, CHAN_BODY, "weapons/explode3.wav", 1.0, ATTN_NORM, 0, 100);
    engfunc(EngFunc_RemoveEntity, ent);
}

/* =========================================================================
 * Classic CS 1.6 Weapon Rebalance, Dash I-Frames, Fall Damage, Blood Healing
 * ========================================================================= */

public OnFirearmPrimaryAttack_Pre(weaponEnt)
{
    if (!g_bUkEnabled || !pev_valid(weaponEnt))
    {
        return HAM_IGNORED;
    }

    new id = get_pdata_cbase(weaponEnt, m_pPlayer, XO_WEAPON);
    if (!(1 <= id <= MaxClients) || !is_user_alive(id))
    {
        return HAM_IGNORED;
    }

    g_iPreAttackClip[id] = get_pdata_int(weaponEnt, m_iClip, XO_WEAPON);
    g_bAddedOnGround[id] = false;
    g_bModifiedAttackVel[id] = false;

    if (!get_pcvar_num(g_pCvarWpnRebalance))
    {
        return HAM_IGNORED;
    }

    new iWpn = cs_get_weapon_id(weaponEnt);
    new iFlags = pev(id, pev_flags);

    /* Never set FL_ONGROUND on CSW_M3 because csdm_core::OnM3PrimaryAttack_Pre saves full pev_flags! */
    if (iWpn != CSW_M3 && !(iFlags & FL_ONGROUND))
    {
        g_bAddedOnGround[id] = true;
        set_pev(id, pev_flags, iFlags | FL_ONGROUND);
    }

    pev(id, pev_velocity, g_vSavedAttackVel[id]);
    g_bModifiedAttackVel[id] = true;

    new Float:flScale = IsSmgOrShotgun(iWpn) ? 0.12 : 0.15;
    if (iWpn == CSW_DEAGLE || iWpn == CSW_USP || iWpn == CSW_GLOCK18 || iWpn == CSW_P228 || iWpn == CSW_FIVESEVEN || iWpn == CSW_ELITE)
    {
        flScale = 0.12;
    }
    new Float:vTemp[3];
    xs_vec_mul_scalar(g_vSavedAttackVel[id], flScale, vTemp);
    set_pev(id, pev_velocity, vTemp);

    return HAM_IGNORED;
}

public OnFirearmPrimaryAttack_Post(weaponEnt)
{
    if (!g_bUkEnabled || !pev_valid(weaponEnt))
    {
        return;
    }

    new id = get_pdata_cbase(weaponEnt, m_pPlayer, XO_WEAPON);
    if (!(1 <= id <= MaxClients) || !is_user_alive(id))
    {
        return;
    }

    if (g_bModifiedAttackVel[id])
    {
        set_pev(id, pev_velocity, g_vSavedAttackVel[id]);
        g_bModifiedAttackVel[id] = false;
    }

    if (g_bAddedOnGround[id])
    {
        set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_ONGROUND);
        g_bAddedOnGround[id] = false;
    }

    if (get_pcvar_num(g_pCvarWpnRebalance))
    {
        new Float:flRecoil = floatclamp(get_pcvar_float(g_pCvarRecoilScale), 0.1, 1.5);
        new Float:vPunch[3];
        pev(id, pev_punchangle, vPunch);
        xs_vec_mul_scalar(vPunch, flRecoil, vPunch);
        set_pev(id, pev_punchangle, vPunch);
    }

    new iPostClip = get_pdata_int(weaponEnt, m_iClip, XO_WEAPON);
    if (g_iPreAttackClip[id] <= 0 || iPostClip >= g_iPreAttackClip[id])
    {
        return;
    }

    new iWpn = cs_get_weapon_id(weaponEnt);
    if (iWpn == CSW_M3 || iWpn == CSW_XM1014)
    {
        g_flProjBoostWindow[id] = get_gametime() + 0.25;
    }
    else if (IsCoinHitscanWeapon(iWpn))
    {
        new Float:vEye[3], Float:vAim[3];
        GetPlayerEyeAndAim(id, vEye, vAim);
        new iCoin = FindCoinAlongRay(id, vEye, vAim, 18.0);
        if (iCoin > 0)
        {
            TriggerCoinRicoshot(iCoin, id, 60.0, false);
        }
    }
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
    if (!g_bUkEnabled)
    {
        return HAM_IGNORED;
    }

    /* Suppress fall damage during ULTRAKILL mode (Slam / high falls) */
    if (damagebits & DMG_FALL)
    {
        return HAM_SUPERCEDE;
    }

    /* Dash i-frames */
    if (1 <= victim <= MaxClients && is_user_alive(victim) && attacker != victim)
    {
        new Float:flBridge;
        pev(victim, pev_fuser4, flBridge);
        new bits = floatround(flBridge, floatround_tozero);
        if (bits & UK_SRV_IFRAME)
        {
            return HAM_SUPERCEDE;
        }
    }

    /* Classic CS 1.6 firearm & knife damage tuning */
    if (!g_bInCustomDamage && get_pcvar_num(g_pCvarWpnRebalance) && 1 <= attacker <= MaxClients && is_user_alive(attacker) && attacker != victim)
    {
        new iWpn = get_user_weapon(attacker);
        if (damagebits & DMG_BULLET)
        {
            new Float:flMult = GetFirearmDamageMultiplier(iWpn);
            if (flMult != 1.0)
            {
                SetHamParamFloat(4, damage * flMult);
                return HAM_HANDLED;
            }
        }
        else if (iWpn == CSW_KNIFE && (damagebits & (DMG_SLASH | DMG_NEVERGIB)))
        {
            SetHamParamFloat(4, damage * 1.50);
            return HAM_HANDLED;
        }
    }

    return HAM_IGNORED;
}

public OnPlayerTakeDamage_Post(victim, inflictor, attacker, Float:damage, damagebits)
{
    if (!g_bUkEnabled || g_bInBloodHeal)
    {
        return;
    }

    if (GetHamReturnStatus() == HAM_SUPERCEDE)
    {
        return;
    }

    if (!(1 <= attacker <= MaxClients) || !(1 <= victim <= MaxClients) || attacker == victim)
    {
        return;
    }

    if (!is_user_alive(attacker) || !IsEnemy(attacker, victim) || damage <= 0.0)
    {
        return;
    }

    if (is_user_alive(victim) && pev(victim, pev_takedamage) == DAMAGE_NO)
    {
        return;
    }

    /* Style penalty on victim taking damage */
    if (is_user_alive(victim) && g_iStylePts[victim] > 0)
    {
        g_iStylePts[victim] = max(0, g_iStylePts[victim] - 120);
        g_iStyleRank[victim] = ComputeStyleRank(g_iStylePts[victim]);
        SyncPlayerState(victim);
    }

    if (!g_bInCustomDamage)
    {
        AddStylePoints(attacker, clamp(floatround(damage * 0.6), 10, 60), STYLE_SRC_WEAPON);
    }

    /* Close-range Blood Healing */
    new Float:vAttacker[3], Float:vVictim[3];
    pev(attacker, pev_origin, vAttacker);
    pev(victim, pev_origin, vVictim);

    new Float:flMaxRange = get_pcvar_float(g_pCvarBloodRange);
    if (get_distance_f(vAttacker, vVictim) <= flMaxRange)
    {
        g_bInBloodHeal = true;
        new iCurHp = get_user_health(attacker);
        if (iCurHp < 100)
        {
            new iHeal = clamp(floatround(damage * get_pcvar_float(g_pCvarBloodPct)), 5, 45);
            set_user_health(attacker, min(100, iCurHp + iHeal));
        }

        message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
        write_byte(TE_BLOODSPRITE);
        engfunc(EngFunc_WriteCoord, vVictim[0]);
        engfunc(EngFunc_WriteCoord, vVictim[1]);
        engfunc(EngFunc_WriteCoord, vVictim[2] + 18.0);
        write_short(g_sprBloodSpray);
        write_short(g_sprBlood);
        write_byte(247);
        write_byte(10);
        message_end();

        new Float:flNow = get_gametime();
        if ((flNow - g_flLastBloodEvt[attacker]) >= 0.15)
        {
            g_flLastBloodEvt[attacker] = flNow;
            emit_sound(attacker, CHAN_ITEM, "items/smallmedkit1.wav", 0.55, ATTN_NORM, 0, 115);
            SendUKEvent(attacker, UK_EVT_BLOOD_HEAL, 0, 0, "+BLOOD HEAL");
        }
        g_bInBloodHeal = false;
    }

    SyncPlayerState(attacker);
}

/* =========================================================================
 * Helper Functions, Style Meter, UserMsgs & Fallback FX
 * ========================================================================= */

ResetPlayerUkData(id)
{
    g_iLastImpactSeq[id] = 0;
    g_iLastStorageSeq[id] = 0;
    g_bNeedSeqInit[id] = true;
    g_bPrevWhipPulling[id] = false;

    g_iWhipMode[id] = UK_WHIP_NONE;
    g_iWhipTargetEnt[id] = 0;
    g_flWhipStartTime[id] = 0.0;
    g_flWhipNextBeam[id] = 0.0;
    g_flWhipReady[id] = 0.0;

    g_iCoins[id] = UK_MAX_COINS;
    g_flCoinRegenTimer[id] = 0.0;
    g_flRailReady[id] = 0.0;
    g_flRocketReady[id] = 0.0;
    g_flParryReady[id] = 0.0;
    g_flProjBoostReady[id] = 0.0;
    g_flProjBoostWindow[id] = 0.0;
    g_flLastBloodEvt[id] = 0.0;

    g_iActiveUkWeapon[id] = UK_WPN_NONE;
    g_iStylePts[id] = 0;
    g_iStyleRank[id] = UK_STYLE_NONE;
    g_flLastStyleGain[id] = 0.0;
    g_iLastStyleSrc[id] = STYLE_SRC_NONE;
    g_iStyleRepeat[id] = 0;

    g_bAddedOnGround[id] = false;
    g_bModifiedAttackVel[id] = false;
    g_iPreAttackClip[id] = 0;
}

SyncPlayerState(id)
{
    if (!g_bUkEnabled || !is_user_connected(id) || is_user_bot(id))
    {
        return;
    }

    new Float:flNow = get_gametime();
    new iRailX10 = (g_flRailReady[id] > flNow) ? floatround((g_flRailReady[id] - flNow) * 10.0, floatround_ceil) : 0;
    new iWhipX10 = (g_flWhipReady[id] > flNow) ? floatround((g_flWhipReady[id] - flNow) * 10.0, floatround_ceil) : 0;

    server_cmd("uk_srv_state %d %d %d %d %d %d",
        id, iRailX10, iWhipX10, g_iStyleRank[id], g_iStylePts[id], g_iActiveUkWeapon[id]);
}

AddStylePoints(id, iBasePts, iSrc)
{
    if (!(1 <= id <= MaxClients) || !is_user_connected(id))
    {
        return;
    }

    if (iSrc == g_iLastStyleSrc[id])
    {
        g_iStyleRepeat[id]++;
    }
    else
    {
        g_iLastStyleSrc[id] = iSrc;
        g_iStyleRepeat[id] = 0;
    }

    new Float:flMult = 1.5;
    switch (g_iStyleRepeat[id])
    {
        case 0: flMult = 1.5;
        case 1: flMult = 1.2;
        case 2: flMult = 1.0;
        case 3: flMult = 0.7;
        default: flMult = 0.5;
    }

    new iAdd = max(5, floatround(float(iBasePts) * flMult));
    g_iStylePts[id] = clamp(g_iStylePts[id] + iAdd, 0, UK_MAX_STYLE_PTS);
    g_iStyleRank[id] = ComputeStyleRank(g_iStylePts[id]);
    g_flLastStyleGain[id] = get_gametime();
}

ComputeStyleRank(iPts)
{
    for (new r = UK_STYLE_ULTRAKILL; r >= UK_STYLE_D; r--)
    {
        if (iPts >= g_iStyleThresholds[r])
        {
            return r;
        }
    }
    return UK_STYLE_NONE;
}

DrawFallbackHud(id, Float:flNow)
{
    new Float:flBridge;
    pev(id, pev_fuser4, flBridge);
    new bits = floatround(flBridge, floatround_tozero);
    new iStamina = (bits >> 14) & 0x1FF;
    new iCharges = iStamina / 100;

    new Float:flRailLeft = floatmax(0.0, g_flRailReady[id] - flNow);
    new Float:flWhipLeft = floatmax(0.0, g_flWhipReady[id] - flNow);

    set_hudmessage(255, 200, 60, 0.73, 0.22, 0, 0.0, 0.2, 0.0, 0.0, 4);
    ShowSyncHudMsg(id, g_iHudSync,
        "[STYLE: %s]^nScore: %d^nDash: %d/3 | Coins: %d/4^nRail: %.1fs | Whip: %.1fs",
        g_szStyleRankNames[g_iStyleRank[id]],
        g_iStylePts[id],
        iCharges,
        g_iCoins[id],
        flRailLeft,
        flWhipLeft);
}

DealUkDamage(victim, inflictor, attacker, Float:flDamage, iDmgBits)
{
    if (!is_user_alive(victim))
    {
        return;
    }
    g_bInCustomDamage = true;
    ExecuteHamB(Ham_TakeDamage, victim, inflictor, attacker, flDamage, iDmgBits);
    g_bInCustomDamage = false;
}

ClearAttackerSpawnProtection(id)
{
    if (is_user_alive(id) && pev(id, pev_takedamage) == DAMAGE_NO)
    {
        set_pev(id, pev_takedamage, DAMAGE_AIM);
        set_user_rendering(id, kRenderFxNone, 0, 0, 0, kRenderNormal, 0);
    }
}

HealPlayerCapped(id, iAmount)
{
    if (!is_user_alive(id))
    {
        return;
    }
    new iHp = get_user_health(id);
    if (iHp < 100)
    {
        set_user_health(id, min(100, iHp + iAmount));
    }
}

SendUKEvent(id, iEvtType, iParam1, iParam2, const szLabel[])
{
    if (!g_bUkEnabled || !is_user_connected(id) || is_user_bot(id))
    {
        return;
    }
    if (!g_msgUKEvent)
    {
        g_msgUKEvent = get_user_msgid("UKEvent");
    }
    if (g_msgUKEvent > 0)
    {
        message_begin(MSG_ONE, g_msgUKEvent, _, id);
        write_byte(iEvtType);
        write_byte(iParam1);
        write_short(iParam2);
        write_string(szLabel);
        message_end();
    }
    else
    {
        server_cmd("uk_srv_event %d %d %d %d ^"%s^"", id, iEvtType, iParam1, iParam2, szLabel);
    }
}

SendUKFx(iFxType, Float:x1, Float:y1, Float:z1, Float:x2, Float:y2, Float:z2, r, g, b)
{
    if (!g_bUkEnabled)
    {
        return;
    }
    if (!g_msgUKFx)
    {
        g_msgUKFx = get_user_msgid("UKFx");
    }
    if (g_msgUKFx > 0)
    {
        for (new i = 1; i <= MaxClients; i++)
        {
            if (!is_user_connected(i) || is_user_bot(i))
            {
                continue;
            }
            message_begin(MSG_ONE_UNRELIABLE, g_msgUKFx, _, i);
            write_byte(iFxType);
            engfunc(EngFunc_WriteCoord, x1);
            engfunc(EngFunc_WriteCoord, y1);
            engfunc(EngFunc_WriteCoord, z1);
            engfunc(EngFunc_WriteCoord, x2);
            engfunc(EngFunc_WriteCoord, y2);
            engfunc(EngFunc_WriteCoord, z2);
            write_byte(r);
            write_byte(g);
            write_byte(b);
            message_end();
        }
    }
    else
    {
        server_cmd("uk_srv_fx %d %.1f %.1f %.1f %.1f %.1f %.1f %d %d %d",
            iFxType, x1, y1, z1, x2, y2, z2, r, g, b);
    }
}

SendSetFOV(id, iFov)
{
    if (!is_user_connected(id) || is_user_bot(id) || !g_msgSetFOV)
    {
        return;
    }
    message_begin(MSG_ONE, g_msgSetFOV, _, id);
    write_byte(iFov);
    message_end();
}

SendScreenFade(id, iDuration, iHoldTime, iFlags, r, g, b, a)
{
    if (!is_user_connected(id) || is_user_bot(id) || !g_msgScreenFade)
    {
        return;
    }
    message_begin(MSG_ONE_UNRELIABLE, g_msgScreenFade, _, id);
    write_short(iDuration);
    write_short(iHoldTime);
    write_short(iFlags);
    write_byte(r);
    write_byte(g);
    write_byte(b);
    write_byte(a);
    message_end();
}

DrawFallbackBeam(const Float:vStart[3], const Float:vEnd[3], r, g, b, iLife, iWidth)
{
    message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
    write_byte(TE_BEAMPOINTS);
    engfunc(EngFunc_WriteCoord, vStart[0]);
    engfunc(EngFunc_WriteCoord, vStart[1]);
    engfunc(EngFunc_WriteCoord, vStart[2]);
    engfunc(EngFunc_WriteCoord, vEnd[0]);
    engfunc(EngFunc_WriteCoord, vEnd[1]);
    engfunc(EngFunc_WriteCoord, vEnd[2]);
    write_short(g_sprBeam);
    write_byte(0);
    write_byte(0);
    write_byte(iLife);
    write_byte(iWidth);
    write_byte(0);
    write_byte(r);
    write_byte(g);
    write_byte(b);
    write_byte(220);
    write_byte(0);
    message_end();
}

DrawShockwaveCylinder(const Float:vOrigin[3], iRadius, r, g, b)
{
    message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
    write_byte(TE_BEAMCYLINDER);
    engfunc(EngFunc_WriteCoord, vOrigin[0]);
    engfunc(EngFunc_WriteCoord, vOrigin[1]);
    engfunc(EngFunc_WriteCoord, vOrigin[2] - 28.0);
    engfunc(EngFunc_WriteCoord, vOrigin[0]);
    engfunc(EngFunc_WriteCoord, vOrigin[1]);
    engfunc(EngFunc_WriteCoord, vOrigin[2] - 28.0 + float(iRadius));
    write_short(g_sprShockwave);
    write_byte(0);
    write_byte(0);
    write_byte(4);
    write_byte(16);
    write_byte(0);
    write_byte(r);
    write_byte(g);
    write_byte(b);
    write_byte(210);
    write_byte(0);
    message_end();
}

DrawExplosionEffect(const Float:vPos[3], Float:flRadius, r, g, b)
{
    SendUKFx(UK_FX_EXPLOSION_RING, vPos[0], vPos[1], vPos[2], flRadius, 0.0, 0.0, r, g, b);

    message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
    write_byte(TE_EXPLOSION);
    engfunc(EngFunc_WriteCoord, vPos[0]);
    engfunc(EngFunc_WriteCoord, vPos[1]);
    engfunc(EngFunc_WriteCoord, vPos[2]);
    write_short(g_sprExplosion);
    write_byte(25);
    write_byte(24);
    write_byte(TE_EXPLFLAG_NONE);
    message_end();
}

FindCoinAlongRay(id, const Float:vEye[3], const Float:vAim[3], Float:flMaxPerp)
{
    new ent = -1;
    new iBest = 0;
    new Float:flBestDist = 999999.0;

    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "uk_coin")) > 0)
    {
        if (!pev_valid(ent) || pev(ent, pev_iuser2))
        {
            continue;
        }
        new Float:vPos[3];
        pev(ent, pev_origin, vPos);
        new Float:flDot, Float:flPerp;
        GetRayAlignment(vEye, vAim, vPos, flDot, flPerp);
        new Float:flDist = get_distance_f(vEye, vPos);
        if (flDot > 0.0 && flPerp <= flMaxPerp && flDist <= 2200.0 && flDist < flBestDist && IsWorldLosClear(id, vEye, vPos))
        {
            flBestDist = flDist;
            iBest = ent;
        }
    }
    return iBest;
}

FindNearestVisibleCoin(const Float:vFrom[3], Float:flMaxDist)
{
    new ent = -1;
    new iBest = 0;
    new Float:flBestDist = flMaxDist;

    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "uk_coin")) > 0)
    {
        if (!pev_valid(ent) || pev(ent, pev_iuser2))
        {
            continue;
        }
        new Float:vPos[3];
        pev(ent, pev_origin, vPos);
        new Float:flDist = get_distance_f(vFrom, vPos);
        if (flDist <= flBestDist && IsWorldLosClear(0, vFrom, vPos))
        {
            flBestDist = flDist;
            iBest = ent;
        }
    }
    return iBest;
}

FindNearestVisibleEnemy(attacker, const Float:vFrom[3], Float:flMaxDist, const bool:bIgnore[33])
{
    new iBest = 0;
    new Float:flBestDist = flMaxDist;

    for (new target = 1; target <= MaxClients; target++)
    {
        if (target == attacker || bIgnore[target] || !is_user_alive(target) || !IsEnemy(attacker, target))
        {
            continue;
        }
        new Float:vTarget[3];
        GetPlayerHeadChestPos(target, vTarget);
        new Float:flDist = get_distance_f(vFrom, vTarget);
        if (flDist <= flBestDist && IsTargetLosClear(attacker, target, vFrom, vTarget))
        {
            flBestDist = flDist;
            iBest = target;
        }
    }
    return iBest;
}

RemoveCoinEntity(ent)
{
    if (pev_valid(ent))
    {
        set_pev(ent, pev_solid, SOLID_NOT);
        set_pev(ent, pev_takedamage, DAMAGE_NO);
        engfunc(EngFunc_RemoveEntity, ent);
    }
}

RemoveEntitiesByClass(const szClass[])
{
    new ent = -1;
    while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szClass)) > 0)
    {
        if (pev_valid(ent))
        {
            engfunc(EngFunc_RemoveEntity, ent);
        }
    }
}

stock bool:IsUkCvarEnabled()
{
    if (!g_pCvarUkEnable)
    {
        g_pCvarUkEnable = get_cvar_pointer("uk_enable");
    }
    return (g_pCvarUkEnable && get_pcvar_num(g_pCvarUkEnable) != 0);
}

stock bool:CanClientToggle(id)
{
    if (id == 0)
    {
        return true;
    }
    if (get_pcvar_num(g_pCvarAllowClientToggle) != 0)
    {
        return true;
    }
    if (get_user_flags(id) & ADMIN_CVAR)
    {
        return true;
    }
    return !is_dedicated_server() && (id == 1);
}

stock bool:IsEnemy(attacker, victim)
{
    if (attacker == victim)
    {
        return false;
    }
    if (!(1 <= attacker <= MaxClients) || !(1 <= victim <= MaxClients))
    {
        return false;
    }
    if (!is_user_connected(attacker) || !is_user_connected(victim))
    {
        return false;
    }
    if (!g_pCvarCsdmFfa)
    {
        g_pCvarCsdmFfa = get_cvar_pointer("csdm_ffa");
    }
    if (g_pCvarCsdmFfa)
    {
        if (get_pcvar_num(g_pCvarCsdmFfa) != 0)
        {
            return true;
        }
    }
    else if (g_pCvarMpFfa && get_pcvar_num(g_pCvarMpFfa) != 0)
    {
        return true;
    }
    return (cs_get_user_team(attacker) != cs_get_user_team(victim));
}

stock GetPlayerEyePos(id, Float:vEye[3])
{
    new Float:vOrigin[3], Float:vOfs[3];
    pev(id, pev_origin, vOrigin);
    pev(id, pev_view_ofs, vOfs);
    xs_vec_add(vOrigin, vOfs, vEye);
}

stock GetPlayerEyeAndAim(id, Float:vEye[3], Float:vAim[3])
{
    GetPlayerEyePos(id, vEye);
    new Float:vAngles[3];
    pev(id, pev_v_angle, vAngles);
    engfunc(EngFunc_MakeVectors, vAngles);
    global_get(glb_v_forward, vAim);
}

stock GetPlayerCenter(id, Float:vCenter[3])
{
    pev(id, pev_origin, vCenter);
    vCenter[2] += 10.0;
}

stock GetPlayerHeadChestPos(id, Float:vTarget[3])
{
    new Float:vOrigin[3], Float:vOfs[3];
    pev(id, pev_origin, vOrigin);
    pev(id, pev_view_ofs, vOfs);
    vTarget[0] = vOrigin[0];
    vTarget[1] = vOrigin[1];
    vTarget[2] = vOrigin[2] + vOfs[2] * 0.85;
}

stock GetRayAlignment(const Float:vRayOrigin[3], const Float:vRayDir[3], const Float:vPoint[3], &Float:flOutDot, &Float:flOutPerpDist)
{
    new Float:vToPoint[3];
    xs_vec_sub(vPoint, vRayOrigin, vToPoint);
    new Float:flProj = xs_vec_dot(vToPoint, vRayDir);
    new Float:flLen = xs_vec_len(vToPoint);
    flOutDot = (flLen > 0.001) ? (flProj / flLen) : 1.0;

    if (flProj <= 0.0)
    {
        flOutPerpDist = flLen;
        return;
    }

    new Float:vClosest[3];
    xs_vec_mul_scalar(vRayDir, flProj, vClosest);
    xs_vec_add(vRayOrigin, vClosest, vClosest);
    flOutPerpDist = get_distance_f(vPoint, vClosest);
}

stock bool:IsWorldLosClear(iSkipEnt, const Float:vStart[3], const Float:vEnd[3])
{
    new tr = create_tr2();
    engfunc(EngFunc_TraceLine, vStart, vEnd, IGNORE_MONSTERS, iSkipEnt, tr);
    new Float:flFrac;
    get_tr2(tr, TR_flFraction, flFrac);
    free_tr2(tr);
    return (flFrac >= 0.99);
}

stock bool:IsTargetLosClear(iSkipEnt, iTarget, const Float:vStart[3], const Float:vEnd[3])
{
    new tr = create_tr2();
    engfunc(EngFunc_TraceLine, vStart, vEnd, DONT_IGNORE_MONSTERS, iSkipEnt, tr);
    new Float:flFrac;
    get_tr2(tr, TR_flFraction, flFrac);
    new pHit = get_tr2(tr, TR_pHit);
    free_tr2(tr);
    return (flFrac >= 0.99 || pHit == iTarget);
}

stock ClampToSafeWorldBounds(Float:vPos[3])
{
    vPos[0] = floatclamp(vPos[0], -3800.0, 3800.0);
    vPos[1] = floatclamp(vPos[1], -3800.0, 3800.0);
    vPos[2] = floatclamp(vPos[2], -980.0, 3800.0);
}

stock bool:IsOutOfSafeBounds(const Float:vPos[3])
{
    return (vPos[0] < -3840.0 || vPos[0] > 3840.0 ||
            vPos[1] < -3840.0 || vPos[1] > 3840.0 ||
            vPos[2] < -1024.0 || vPos[2] > 3840.0);
}

stock ClampVelocityNetSafe(Float:vVel[3])
{
    new Float:flLen = xs_vec_len(vVel);
    if (flLen > 3500.0)
    {
        xs_vec_mul_scalar(vVel, 3500.0 / flLen, vVel);
    }
}

stock bool:IsSmgOrShotgun(iWpn)
{
    switch (iWpn)
    {
        case CSW_M3, CSW_XM1014, CSW_MP5NAVY, CSW_P90, CSW_UMP45, CSW_MAC10, CSW_TMP:
            return true;
    }
    return false;
}

stock bool:IsCoinHitscanWeapon(iWpn)
{
    switch (iWpn)
    {
        case CSW_DEAGLE, CSW_USP, CSW_GLOCK18, CSW_P228, CSW_FIVESEVEN, CSW_ELITE,
             CSW_AK47, CSW_M4A1, CSW_SCOUT, CSW_AWP, CSW_FAMAS, CSW_GALIL, CSW_AUG, CSW_SG552:
            return true;
    }
    return false;
}

stock Float:GetFirearmDamageMultiplier(iWpn)
{
    switch (iWpn)
    {
        case CSW_AWP:
            return 1.45;
        case CSW_SCOUT:
            return 1.35;
        case CSW_MP5NAVY, CSW_P90, CSW_UMP45, CSW_MAC10, CSW_TMP,
             CSW_USP, CSW_GLOCK18, CSW_P228, CSW_ELITE, CSW_FIVESEVEN, CSW_XM1014:
            return 1.25;
        case CSW_DEAGLE:
            return 1.20;
        case CSW_M3, CSW_AK47, CSW_M4A1, CSW_FAMAS, CSW_GALIL, CSW_AUG, CSW_SG552, CSW_M249:
            return 1.15;
    }
    return 1.0;
}

stock bool:HasAnyCsPistol(id)
{
    return (user_has_weapon(id, CSW_USP) ||
            user_has_weapon(id, CSW_GLOCK18) ||
            user_has_weapon(id, CSW_DEAGLE) ||
            user_has_weapon(id, CSW_P228) ||
            user_has_weapon(id, CSW_FIVESEVEN) ||
            user_has_weapon(id, CSW_ELITE));
}

stock GetSafeSpawnPosInFront(id, const Float:vEye[3], const Float:vAim[3], Float:flDist, Float:vOut[3])
{
    new Float:vTarget[3];
    xs_vec_mul_scalar(vAim, flDist, vTarget);
    xs_vec_add(vEye, vTarget, vTarget);

    new tr = create_tr2();
    engfunc(EngFunc_TraceLine, vEye, vTarget, IGNORE_MONSTERS, id, tr);
    new Float:flFrac;
    get_tr2(tr, TR_flFraction, flFrac);
    get_tr2(tr, TR_vecEndPos, vOut);
    free_tr2(tr);

    if (flFrac < 1.0)
    {
        new Float:vBack[3];
        xs_vec_mul_scalar(vAim, 4.0, vBack);
        xs_vec_sub(vOut, vBack, vOut);
    }
}
