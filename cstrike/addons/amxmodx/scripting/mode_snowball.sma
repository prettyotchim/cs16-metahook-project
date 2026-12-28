#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>
#include <fun>

#define PLUGIN "Mode: Winter Snowball Fight"
#define VERSION "3.0"
#define AUTHOR "AI"

#define MODE_SNOWBALL 4

// Entity classnames
#define CLS_SNOWBALL  "snowball_proj"
#define CLS_CAMPFIRE  "snow_campfire"
#define CLS_GIFT      "snow_gift"
#define CLS_SNOWMAN   "snow_snowman"
#define CLS_FIREWORKS "snow_fireworks"

// Models (MIT assets from hedgefog/cs-snow-wars, models by rflmm)
#define MDL_V_SNOWBALL   "models/snowwars/v_snowball.mdl"
#define MDL_P_SNOWBALL   "models/snowwars/p_snowball.mdl"
#define MDL_W_SNOWBALL   "models/snowwars/w_snowball.mdl"

#define MDL_V_HOTDRINK   "models/snowwars/v_hotdrink.mdl"
#define MDL_P_HOTDRINK   "models/snowwars/p_hotdrink.mdl"
#define MDL_W_HOTDRINK   "models/snowwars/w_hotdrink.mdl"

#define MDL_V_FIREWORKS  "models/snowwars/v_fireworksbox.mdl"
#define MDL_P_FIREWORKS  "models/snowwars/p_fireworksbox.mdl"
#define MDL_W_FIREWORKS  "models/snowwars/w_fireworksbox.mdl"

#define MDL_V_SNOWMAN    "models/snowwars/v_snowman.mdl"
#define MDL_P_SNOWMAN    "models/snowwars/p_snowman.mdl"
#define MDL_W_SNOWMAN    "models/snowwars/w_snowman.mdl"
#define MDL_SNOWMAN      "models/snowwars/snowman.mdl"

#define MDL_CAMPFIRE     "models/snowwars/fireplace.mdl"

// Sounds
#define SND_THROW        "snowwars/snowthrow1.wav"
#define SND_HIT_WORLD    "snowwars/sbhit.wav"
#define SND_HIT_HUMAN1   "snowwars/snowhit_human1.wav"
#define SND_HIT_HUMAN2   "snowwars/snowhit_human2.wav"
#define SND_JINGLE       "snowwars/christmas_jingle.wav"
#define SND_DRINK        "snowwars/hotdrink_drink.wav"
#define SND_FW_WHISTLE   "snowwars/fireworks_rocket_whistle.wav"
#define SND_FW_EXPLODE   "snowwars/fireworks_explosion.wav"
#define SND_PICKUP       "snowwars/return.wav"
#define SND_PUSH         "snowwars/push.wav"
#define SND_HEADSHOT     "buttons/blip2.wav"
#define SND_CHARGED_RDY  "buttons/blip1.wav"

// Sprites
#define SPR_FIREWORK     "sprites/snowwars/firework.spr"
#define SPR_SNOW         "sprites/snow.spr"
#define SPR_BEAM         "sprites/laserbeam.spr"
#define SPR_FIRE         "sprites/fire.spr"
#define SPR_GLOW         "sprites/glow01.spr"

#if !defined DMG_SLOWFREEZE
#define DMG_SLOWFREEZE (1<<20)
#endif
#define DMG_SNOW_HIT DMG_SLOWFREEZE

// Weapon offsets (CS 1.6 HL25 Windows & ReHLDS Linux)
#define m_pPlayer                 41
#define m_flNextPrimaryAttack     46
#define m_flNextSecondaryAttack   47
#define m_flTimeWeaponIdle        48
#define m_flNextAttack            83
#define m_pActiveItem             373
#define XO_WEAPON                 4
#define XO_PLAYER                 5

// Viewmodel sequences (verified from MDL headers)
// v_snowball: 0=idle, 1=start, 2=throw, 3=deploy
#define ANIM_SB_IDLE   0
#define ANIM_SB_START  1
#define ANIM_SB_THROW  2
#define ANIM_SB_DEPLOY 3

// v_hotdrink: 0=idle, 1=draw, 2=drink, 3=drinklast
#define ANIM_HD_IDLE      0
#define ANIM_HD_DRAW      1
#define ANIM_HD_DRINK     2
#define ANIM_HD_DRINKLAST 3

// v_fireworksbox: 0=idle1, 1=draw, 2=drop
#define ANIM_FW_IDLE 0
#define ANIM_FW_DRAW 1
#define ANIM_FW_DROP 2

// v_snowman: 0=idle2, 1=draw2, 2=drop
#define ANIM_SM_IDLE 0
#define ANIM_SM_DRAW 1
#define ANIM_SM_DROP 2

// Gift types
enum {
	GIFT_BOMB = 0,
	GIFT_COCOA = 1,
	GIFT_FIREWORKS = 2,
	GIFT_SNOWMAN = 3
};

// Mini-event types
enum {
	EVENT_NONE = 0,
	EVENT_BLIZZARD = 1,     // Fast flat snowballs + festive snowfall (normal 800 gravity)
	EVENT_GIFT_RAIN = 2,    // 5 beamed gifts drop around the Hill!
	EVENT_BOMB_FEVER = 3,   // Infinite explosive snow-bombs on RMB!
	EVENT_FIREWORK_SHOW = 4,// Festive fireworks show over the map
	EVENT_SANTA = 5         // Random Santa boss (250 HP, speed, infinite bombs, +5 pts bounty!)
};

// Task IDs (isolated range 9100..9399)
#define TASK_SB_THINK       9100
#define TASK_SB_HUD         9101
#define TASK_SB_BOT_AI      9102
#define TASK_SB_GIFT_SPAWN  9103
#define TASK_SB_EVENT       9104
#define TASK_SB_CAMPFIRE    9105
#define TASK_SB_INIT_PROPS  9106
#define TASK_SB_HILL        9107
#define TASK_SB_ROUND_RESET 9108
#define TASK_SB_EQUIP_BASE  9120
#define TASK_SB_JOIN_BASE   9160
#define TASK_SB_RESP_BASE   9200
#define TASK_SB_PROT_BASE   9240
#define TASK_SB_REDEP_BASE  9280
#define TASK_SB_DRINK_BASE  9320
#define TASK_SB_SNOW_BASE   9360
#define TASK_SB_VM_RESTORE  9400

#define MAX_SPAWN_POOL      48
#define MAX_LANDMARKS       8
#define MAX_ACTIVE_GIFTS    7
#define MAX_ACTIVE_PROJS    64
#define RESPAWN_DELAY       1.10
#define SPAWN_PROT_TIME     1.20
#define SNOWMAN_MAX_HP      120.0
#define CAMPFIRE_RADIUS     145.0
#define CAMPFIRE_HEAL_AMT   6
#define HILL_RADIUS         175.0
#define HILL_ROTATE_SEC     50.0
#define HILL_SCORE_LIMIT    50
#define FFA_SCORE_LIMIT     25
#define BOMB_SPLASH_RADIUS  185.0
#define BOMB_RECHARGE_SEC   8.0
#define SNOWMAN_RECHARGE_SEC 25.0

// Limits
#define START_BOMBS         3
#define MAX_BOMBS           6
#define MAX_COCOA           2
#define MAX_FIREWORKS       2
#define MAX_SNOWMEN         2

// CVars (controlled via Master Menu -> Winter -> Snowballs)
new g_pCvarGameMode;
new g_pCvarCustomModels;

new g_pCvarFFA;
new g_pCvarOneshot;
new g_pCvarRmbMode;         // 0 = Explosive Snow-Bomb (AoE), 1 = Triple Fan Volley
new g_pCvarDamage;          // Base snowball damage (15..100)
new g_pCvarGravity;         // World gravity (300..800)
new g_pCvarBotCount;        // 0..12
new g_pCvarFrost;           // Slow + freeze on 3 hits
new g_pCvarBounce;          // 1 wall bounce
new g_pCvarGifts;           // Holiday gifts on map
new g_pCvarCampfires;       // Warm healing campfires
new g_pCvarTurrets;         // Snowmen shoot enemies
new g_pCvarEvents;          // Random holiday mini-events
new g_pCvarJingle;          // Christmas jingle on start/end
new g_pCvarAutoWinter;      // Hint flag stored for client Master Menu
new g_pCvarHill;            // King-of-the-Tree objective circle (1 = on)
new g_pCvarLegacyHud;       // 0 = sleek valorant_hud ImGui overlay, 1 = old ASCII SyncHud

// Saved original server/YaPB cvars (restored cleanly on exit)
new bool:g_bSavedOrigCvars = false;
new Float:g_flOrigGravity = 800.0;
new Float:g_flOrigAirAccel = 10.0;
new g_iOrigFallDamage = 1;
new g_iOrigFreeForAll = 1;
new g_iOrigFriendlyFire = 0;
new g_iOrigYbDifficulty = 3;
new g_iOrigYbBotBuy = 1;
new g_iOrigYbStab = 1;
new g_iOrigYbIgnoreObj = 0;
new g_iOrigYbTkPunish = 1;
new g_iOrigYbFreeze = 0;
new g_iOrigYbIgnoreEnemies = 0;

// Sprite indices
new g_sprFirework;
new g_sprSnow;
new g_sprBeam;
new g_sprFire;
new g_sprGlow;

// Spawn & landmark pools
new Float:g_vSpawns[MAX_SPAWN_POOL][3];
new Float:g_vAngles[MAX_SPAWN_POOL][3];
new Float:g_flSpawnUsed[MAX_SPAWN_POOL];
new g_iSpawnCount = 0;

new Float:g_vLandmarks[MAX_LANDMARKS][3];
new g_szLandmarkNames[MAX_LANDMARKS][32];
new g_iLandmarkCount = 0;
new bool:g_bIsDust2Full = false;
new bool:g_bIsDust2_2x2 = false;
new bool:g_bIsBhopOdyssey = false;

// Mode runtime state
new bool:g_bModeActive = false;
new bool:g_bAllowSnowDamage = false;
new bool:g_bRoundPause = false;
new g_iScoreCT = 0;
new g_iScoreT = 0;
new g_iActiveEvent = EVENT_NONE;
new Float:g_flEventEndTime = 0.0;
new Float:g_flNextEventTime = 0.0;
new Float:g_flNextBotReconcile = 0.0;
new Float:g_flNextGiftSpawn = 0.0;
new bool:g_bBotsKicked = false;
new g_iManualBotOverride = -1;
new bool:g_bEndShowFired = false;

// King of the Tree (Hill) state
new g_iHillIndex = 0;
new Float:g_flNextHillMove = 0.0;
new g_iHillOwner = 0;       // 0=neutral, 1=T, 2=CT, 3=contested
new Float:g_flCapturePct = 0.0; // -100.0 (full T) .. 0.0 (neutral) .. +100.0 (full CT)
new bool:g_bPlayerInZone[33];
new Float:g_flNextHillScore = 0.0;
new g_iHillTickCount = 0;

// Santa mini-event state
new g_iSantaId = 0;

// Per-player state
new g_iFrags[33];
new g_iCombo[33];
new Float:g_flComboExpire[33];
new bool:g_bProtected[33];

// Throw & charge state
new bool:g_bCharging[33];
new bool:g_bChargeNotified[33];
new Float:g_flChargeStart[33];
new Float:g_flNextThrow[33];
new Float:g_flNextRmb[33];
new bool:g_bPendingDeploy[33];
new Float:g_flNextCocoa[33];
new Float:g_flNextFireworks[33];
new Float:g_flNextSnowman[33];
new bool:g_bReloadLatch[33];
new g_iLastFov[33];

// Frost & buff state
new g_iFrostStacks[33];
new Float:g_flFrostExpire[33];
new Float:g_flSlowUntil[33];
new Float:g_flFreezeUntil[33];
new Float:g_flWarmBoostUntil[33];
new Float:g_flLastCampfireCocoa[33];

// Holiday gadgets inventory
new g_iBombCharges[33];
new Float:g_flNextBombRegen[33];
new g_iCocoaCount[33];
new g_iFireworksCount[33];
new g_iSnowmanCharges[33];
new g_iActiveSnowmanEnt[33];
new Float:g_flNextAutoSnowman[33];
new Float:g_flLastHintTime[33];

// Drinking state
new bool:g_bDrinking[33];
new bool:g_bCocoaVmActive[33];

// Bot AI state
new Float:g_flBotNextThrow[33];
new Float:g_flBotNextJump[33];
new Float:g_vBotLastPos[33][3];
new Float:g_flBotLastMoveTime[33];

// Messages
new g_msgScreenFade;
new g_msgScreenShake;
new g_msgSetFOV;
new g_syncHudTop;
new g_syncHudBot;
new g_syncHudPopup;
new g_syncHudHint;

// Pre-curated de_dust2 (full) & de_dust2_snow landmarks
new const Float:g_vDust2FullPts[][3] = {
	{  1078.0, 2420.0,  145.0 }, // A-плент
	{  -420.0,  520.0,   55.0 }, // Мид
	{ -1720.0, 2100.0,   65.0 }  // B-плент
};
new const g_szDust2FullNames[][] = { "A-ПЛЕНТ", "МИД", "B-ПЛЕНТ" };

// Pre-curated de_dust2_2x2_xmas landmarks (verified directly from BSP lump!)
new const Float:g_vDust2_2x2Pts[][3] = {
	{  1312.0, 1216.0,   40.0 }, // A-плент (func_bomb_target center)
	{   -87.0,   80.0,   40.0 }, // Мид (cam2t open area)
	{  1580.0,  580.0,   40.0 }  // Длина (под гирляндами)
};
new const g_szDust2_2x2Names[][] = { "A-ПЛЕНТ", "МИД", "ДЛИНА" };

// Pre-curated bhop_winter_odyssey v3 closed-loop 8-section landmarks
new const Float:g_vOdysseyPts[][3] = {
	{ -2400.0, -2624.0,  40.0 }, // Зимняя деревня (старт)
	{  1376.0, -2624.0, 156.0 }, // Храм джунглей (мост)
	{  1248.0,  -896.0,  52.0 }, // Венецианская лагуна
	{ -1152.0,  -896.0,  64.0 }, // Пустынный базар
	{  -544.0,   896.0, 192.0 }, // Индустр. крыши
	{  3136.0,   896.0, 200.0 }, // Ледяная цитадель
	{  1312.0,  2624.0, 204.0 }, // Ледяной акведук
	{ -1280.0,  2624.0,  96.0 }  // Северный лес
};
new const g_szOdysseyNames[][] = {
	"ЗИМА (СТАРТ)", "ДЖУНГЛИ", "ЛАГУНА", "БАЗАР", "КРЫШИ", "ЦИТАДЕЛЬ", "АКВЕДУК", "СЕВЕРНЫЙ ЛЕС"
};

public plugin_precache()
{
	precache_model(MDL_V_SNOWBALL);
	precache_model(MDL_P_SNOWBALL);
	precache_model(MDL_W_SNOWBALL);

	precache_model(MDL_V_HOTDRINK);
	precache_model(MDL_P_HOTDRINK);
	precache_model(MDL_W_HOTDRINK);

	precache_model(MDL_V_FIREWORKS);
	precache_model(MDL_P_FIREWORKS);
	precache_model(MDL_W_FIREWORKS);

	precache_model(MDL_V_SNOWMAN);
	precache_model(MDL_P_SNOWMAN);
	precache_model(MDL_W_SNOWMAN);
	precache_model(MDL_SNOWMAN);

	precache_model(MDL_CAMPFIRE);

	// Stock HL25 bot models (matching DM) + custom human models (matching DM)
	precache_model("models/player/gsg9/gsg9.mdl");
	precache_model("models/player/leet/leet.mdl");
	precache_model("models/player/asuka/asuka.mdl");
	precache_model("models/player/asuka_white/asuka_white.mdl");

	precache_sound(SND_THROW);
	precache_sound(SND_HIT_WORLD);
	precache_sound(SND_HIT_HUMAN1);
	precache_sound(SND_HIT_HUMAN2);
	precache_sound(SND_JINGLE);
	precache_sound(SND_DRINK);
	precache_sound(SND_FW_WHISTLE);
	precache_sound(SND_FW_EXPLODE);
	precache_sound(SND_PICKUP);
	precache_sound(SND_PUSH);
	precache_sound(SND_HEADSHOT);
	precache_sound(SND_CHARGED_RDY);

	g_sprFirework = precache_model(SPR_FIREWORK);
	g_sprSnow     = precache_model(SPR_SNOW);
	g_sprBeam     = precache_model(SPR_BEAM);
	g_sprFire     = precache_model(SPR_FIRE);
	g_sprGlow     = precache_model(SPR_GLOW);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarFFA         = register_cvar("snow_ffa", "0");
	g_pCvarOneshot     = register_cvar("snow_oneshot", "0");
	g_pCvarRmbMode     = register_cvar("snow_rmb_mode", "0");
	g_pCvarDamage      = register_cvar("snow_damage", "35");
	g_pCvarGravity     = register_cvar("snow_gravity", "800");
	g_pCvarBotCount    = register_cvar("snow_bot_count", "6");
	g_pCvarFrost       = register_cvar("snow_frost", "1");
	g_pCvarBounce      = register_cvar("snow_bounce", "1");
	g_pCvarGifts       = register_cvar("snow_gifts", "1");
	g_pCvarCampfires   = register_cvar("snow_campfires", "1");
	g_pCvarTurrets     = register_cvar("snow_snowman_turret", "1");
	g_pCvarEvents      = register_cvar("snow_events", "1");
	g_pCvarJingle      = register_cvar("snow_jingle", "1");
	g_pCvarAutoWinter  = register_cvar("snow_auto_winter", "1");
	g_pCvarHill        = register_cvar("snow_hill", "1");
	g_pCvarLegacyHud   = register_cvar("snow_legacy_hud", "0");

	// Master Menu & console commands
	register_clcmd("snowball_set_config", "Cmd_SetConfig");
	register_srvcmd("snowball_set_config", "Cmd_SrvSetConfig");
	register_clcmd("snowball_action", "Cmd_SnowAction");
	register_srvcmd("snowball_action", "Cmd_SrvSnowAction");
	register_clcmd("snow_use", "Cmd_SnowUse");

	register_clcmd("say /fireworks", "Cmd_SayFireworks");
	register_clcmd("say /salute", "Cmd_SayFireworks");
	register_clcmd("say /jingle", "Cmd_SayJingle");
	register_clcmd("say /gift", "Cmd_SayGifts");
	register_clcmd("say /gifts", "Cmd_SayGifts");

	// Direct gadget hotkeys: [G] = Fireworks, [Q] = Snowman, ([R] handled via IN_RELOAD)
	register_clcmd("drop", "Cmd_DropFireworks");
	register_clcmd("ability_phase", "Cmd_SnowmanKey");

	// Block buying while Snowball mode is active
	register_clcmd("buy", "Cmd_BlockInMode");
	register_clcmd("autobuy", "Cmd_BlockInMode");
	register_clcmd("rebuy", "Cmd_BlockInMode");
	register_clcmd("cl_autobuy", "Cmd_BlockInMode");
	register_clcmd("cl_rebuy", "Cmd_BlockInMode");
	register_clcmd("cl_setautobuy", "Cmd_BlockInMode");
	register_clcmd("cl_setrebuy", "Cmd_BlockInMode");

	// Bot controls synced with Master Menu
	register_concmd("csdm_bot_add", "Cmd_BotAdd");
	register_concmd("csdm_bot_kick", "Cmd_BotKick");
	register_concmd("csdm_bot_kickall", "Cmd_BotKickAll");

	// Team join convenience (hooks both humans & bots!)
	register_clcmd("chooseteam", "Cmd_ModeTeamJoin");
	register_clcmd("jointeam", "Cmd_ModeTeamJoin");
	register_clcmd("joinclass", "Cmd_ModeJoinClass");
	register_clcmd("menuselect", "Cmd_ModeJoinClass");
	register_message(get_user_msgid("TeamInfo"), "Message_TeamInfo");

	// Forward hooks
	register_forward(FM_CmdStart, "Fwd_CmdStart_Pre", 0);
	register_forward(FM_PlayerPreThink, "Fwd_PlayerPreThink_Pre", 0);
	register_forward(FM_Touch, "Fwd_EntityTouch", 0);
	register_forward(FM_Think, "Fwd_EntityThink", 0);

	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_Killed, "player", "OnPlayerKilled_Post", 1);
	RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);
	RegisterHam(Ham_CS_Player_ResetMaxSpeed, "player", "OnResetMaxSpeed_Post", 1);

	RegisterHam(Ham_Item_Deploy, "weapon_knife", "OnKnifeDeploy_Post", 1);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_knife", "OnBlockWeaponAttack", 0);
	RegisterHam(Ham_Weapon_SecondaryAttack, "weapon_knife", "OnBlockWeaponAttack", 0);

	RegisterHam(Ham_Item_Deploy, "weapon_smokegrenade", "OnCocoaDeploy_Post", 1);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_smokegrenade", "OnBlockWeaponAttack", 0);
	RegisterHam(Ham_Weapon_SecondaryAttack, "weapon_smokegrenade", "OnBlockWeaponAttack", 0);

	RegisterHam(Ham_Item_Deploy, "weapon_hegrenade", "OnFireworksDeploy_Post", 1);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_hegrenade", "OnBlockWeaponAttack", 0);
	RegisterHam(Ham_Weapon_SecondaryAttack, "weapon_hegrenade", "OnBlockWeaponAttack", 0);

	RegisterHam(Ham_Item_Deploy, "weapon_flashbang", "OnSnowmanDeploy_Post", 1);
	RegisterHam(Ham_Weapon_PrimaryAttack, "weapon_flashbang", "OnBlockWeaponAttack", 0);
	RegisterHam(Ham_Weapon_SecondaryAttack, "weapon_flashbang", "OnBlockWeaponAttack", 0);

	RegisterHam(Ham_Touch, "weaponbox", "OnWeaponPickupTouch", 0);
	RegisterHam(Ham_Touch, "armoury_entity", "OnWeaponPickupTouch", 0);

	g_msgScreenFade  = get_user_msgid("ScreenFade");
	g_msgScreenShake = get_user_msgid("ScreenShake");
	g_msgSetFOV      = get_user_msgid("SetFOV");
	g_syncHudTop     = CreateHudSyncObj();
	g_syncHudBot     = CreateHudSyncObj();
	g_syncHudPopup   = CreateHudSyncObj();
	g_syncHudHint    = CreateHudSyncObj();
}

public plugin_cfg()
{
	g_pCvarGameMode     = get_cvar_pointer("amx_gamemode");
	g_pCvarCustomModels = get_cvar_pointer("csdm_custom_models");

	LoadSpawnsAndLandmarks();

	set_task(0.25, "Task_SnowballThink", TASK_SB_THINK, _, _, "b");
	set_task(0.15, "Task_HudUpdate", TASK_SB_HUD, _, _, "b");
	set_task(0.15, "Task_BotSnowAI", TASK_SB_BOT_AI, _, _, "b");
	set_task(1.00, "Task_CampfireTick", TASK_SB_CAMPFIRE, _, _, "b");
	set_task(0.50, "Task_HillTick", TASK_SB_HILL, _, _, "b");
}

public plugin_end()
{
	if (g_bModeActive)
	{
		CleanupSnowEntities();
		RestoreOriginalCvars();
	}
}

public client_putinserver(id)
{
	ResetPlayerState(id);
	if (g_bModeActive)
	{
		remove_task(TASK_SB_JOIN_BASE + id);
		set_task(is_user_bot(id) ? 0.5 : 0.6, "Task_EnsurePlayerReady", TASK_SB_JOIN_BASE + id);
	}
}

public client_disconnected(id)
{
	if (g_iSantaId == id)
		g_iSantaId = 0;
	RemovePlayerSnowman(id);
	ResetPlayerState(id);
	remove_task(TASK_SB_EQUIP_BASE + id);
	remove_task(TASK_SB_JOIN_BASE + id);
	remove_task(TASK_SB_RESP_BASE + id);
	remove_task(TASK_SB_PROT_BASE + id);
	remove_task(TASK_SB_REDEP_BASE + id);
	remove_task(TASK_SB_DRINK_BASE + id);
	remove_task(TASK_SB_SNOW_BASE + id);
	remove_task(TASK_SB_VM_RESTORE + id);
}

stock ResetPlayerState(id)
{
	g_iFrags[id] = 0;
	g_iCombo[id] = 0;
	g_flComboExpire[id] = 0.0;
	g_bProtected[id] = false;

	g_bCharging[id] = false;
	g_bChargeNotified[id] = false;
	g_flChargeStart[id] = 0.0;
	g_flNextThrow[id] = 0.0;
	g_flNextRmb[id] = 0.0;
	g_bPendingDeploy[id] = false;
	g_flNextCocoa[id] = 0.0;
	g_flNextFireworks[id] = 0.0;
	g_flNextSnowman[id] = 0.0;
	g_bReloadLatch[id] = false;
	g_iLastFov[id] = GetPlayerBaseFOV(id);
	g_bPlayerInZone[id] = false;

	g_iFrostStacks[id] = 0;
	g_flFrostExpire[id] = 0.0;
	g_flSlowUntil[id] = 0.0;
	g_flFreezeUntil[id] = 0.0;
	g_flWarmBoostUntil[id] = 0.0;
	g_flLastCampfireCocoa[id] = 0.0;

	g_iBombCharges[id] = START_BOMBS;
	g_flNextBombRegen[id] = 0.0;
	g_iCocoaCount[id] = 1;
	g_iFireworksCount[id] = 1;
	g_iSnowmanCharges[id] = 1;
	g_iActiveSnowmanEnt[id] = 0;
	g_flNextAutoSnowman[id] = 0.0;
	g_flLastHintTime[id] = 0.0;

	g_bDrinking[id] = false;
	g_bCocoaVmActive[id] = false;

	g_flBotNextThrow[id] = get_gametime() + random_float(0.8, 1.8);
	g_flBotNextJump[id] = get_gametime() + random_float(1.2, 3.0);
	g_vBotLastPos[id][0] = 0.0;
	g_vBotLastPos[id][1] = 0.0;
	g_vBotLastPos[id][2] = 0.0;
	g_flBotLastMoveTime[id] = get_gametime();
}

stock bool:IsModeDesired()
{
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	return (g_pCvarGameMode && get_pcvar_num(g_pCvarGameMode) == MODE_SNOWBALL);
}

stock bool:IsFFA()
{
	return (get_pcvar_num(g_pCvarFFA) > 0);
}

stock bool:IsHillEnabled()
{
	return (get_pcvar_num(g_pCvarHill) > 0 && g_iLandmarkCount > 0 && !IsFFA());
}

stock bool:IsEndScreenActive()
{
	return (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0);
}

stock bool:AreHostile(attacker, victim)
{
	if (attacker == victim || attacker < 1 || attacker > 32 || victim < 1 || victim > 32)
		return false;
	if (!is_user_connected(attacker) || !is_user_connected(victim))
		return false;
	if (IsFFA())
		return true;
	return (cs_get_user_team(attacker) != cs_get_user_team(victim));
}

// -----------------------------------------------------------------------------
// Config saving / restoring
// -----------------------------------------------------------------------------
stock SaveOriginalCvars()
{
	if (g_bSavedOrigCvars)
		return;
	g_bSavedOrigCvars = true;

	g_flOrigGravity        = get_cvar_float("sv_gravity");
	g_flOrigAirAccel       = get_cvar_float("sv_airaccelerate");
	g_iOrigFallDamage      = get_cvar_num("mp_falldamage");
	g_iOrigFreeForAll      = get_cvar_num("mp_freeforall");
	g_iOrigFriendlyFire    = cvar_exists("mp_friendlyfire") ? get_cvar_num("mp_friendlyfire") : 0;
	g_iOrigYbDifficulty    = cvar_exists("yb_difficulty") ? get_cvar_num("yb_difficulty") : 3;
	g_iOrigYbBotBuy        = cvar_exists("yb_botbuy") ? get_cvar_num("yb_botbuy") : 1;
	g_iOrigYbStab          = cvar_exists("yb_stab_close_enemies") ? get_cvar_num("yb_stab_close_enemies") : 1;
	g_iOrigYbIgnoreObj     = cvar_exists("yb_ignore_objectives") ? get_cvar_num("yb_ignore_objectives") : 0;
	g_iOrigYbTkPunish      = cvar_exists("yb_tkpunish") ? get_cvar_num("yb_tkpunish") : 1;
	g_iOrigYbFreeze        = cvar_exists("yb_freeze_bots") ? get_cvar_num("yb_freeze_bots") : 0;
	g_iOrigYbIgnoreEnemies = cvar_exists("yb_ignore_enemies") ? get_cvar_num("yb_ignore_enemies") : 0;
}

stock RestoreOriginalCvars()
{
	if (!g_bSavedOrigCvars)
		return;
	g_bSavedOrigCvars = false;

	set_cvar_float("sv_gravity", g_flOrigGravity > 100.0 ? g_flOrigGravity : 800.0);
	set_cvar_float("sv_airaccelerate", g_flOrigAirAccel > 1.0 ? g_flOrigAirAccel : 10.0);
	set_cvar_num("mp_falldamage", g_iOrigFallDamage);
	set_cvar_num("mp_freeforall", g_iOrigFreeForAll);
	if (cvar_exists("mp_friendlyfire"))
		set_cvar_num("mp_friendlyfire", g_iOrigFriendlyFire);
	if (cvar_exists("yb_difficulty"))
		set_cvar_num("yb_difficulty", g_iOrigYbDifficulty);
	if (cvar_exists("yb_botbuy"))
		set_cvar_num("yb_botbuy", g_iOrigYbBotBuy);
	if (cvar_exists("yb_stab_close_enemies"))
		set_cvar_num("yb_stab_close_enemies", g_iOrigYbStab);
	if (cvar_exists("yb_ignore_objectives"))
		set_cvar_num("yb_ignore_objectives", g_iOrigYbIgnoreObj);
	if (cvar_exists("yb_tkpunish"))
		set_cvar_num("yb_tkpunish", g_iOrigYbTkPunish);
	if (cvar_exists("yb_freeze_bots"))
		set_cvar_num("yb_freeze_bots", g_iOrigYbFreeze);
	if (cvar_exists("yb_ignore_enemies"))
		set_cvar_num("yb_ignore_enemies", g_iOrigYbIgnoreEnemies);
}

stock ApplySnowballCvars()
{
	// Always keep normal CS 1.6 gravity (800) — no low-gravity override
	set_cvar_float("sv_gravity", 800.0);
	set_cvar_float("sv_airaccelerate", 100.0);
	set_cvar_num("mp_falldamage", 0);
	set_cvar_num("mp_freeforall", IsFFA() ? 1 : 0);
	if (cvar_exists("mp_friendlyfire"))
		set_cvar_num("mp_friendlyfire", 0);
	set_cvar_num("mp_round_infinite", 1);
	set_cvar_num("mp_freezetime", 0);
	set_cvar_num("mp_autoteambalance", 0);
	set_cvar_num("mp_limitteams", 0);
	set_cvar_num("mp_buytime", 0);

	server_cmd("yb_csdm_mode %d", IsFFA() ? 2 : 1);
	server_cmd("yb_tkpunish 0");
	server_cmd("yb_ignore_objectives 1");
	server_cmd("yb_botbuy 0");
	server_cmd("yb_stab_close_enemies 0");
	server_cmd("yb_camping_allowed 0");
	server_cmd("yb_walking_allowed 0");
	server_cmd("yb_preferred_personality ^"rusher^"");
	server_cmd("yb_autovacate 0");
	server_cmd("yb_join_team any");
	server_cmd("yb_join_delay 0");
	server_cmd("yb_join_after_player 0");
	server_cmd("yb_freeze_bots 0");
	server_cmd("yb_ignore_enemies 0");
}

stock SetPlayerModelMatchingDM(id)
{
	new CsTeams:t = cs_get_user_team(id);
	if (t != CS_TEAM_T && t != CS_TEAM_CT)
		return;
	if (is_user_bot(id))
	{
		// Match DM bot models exactly (stock HL25 gsg9 / leet)
		cs_set_user_model(id, (t == CS_TEAM_CT) ? "gsg9" : "leet");
	}
	else if (!g_pCvarCustomModels || get_pcvar_num(g_pCvarCustomModels) > 0)
	{
		cs_set_user_model(id, (t == CS_TEAM_CT) ? "asuka_white" : "asuka");
	}
}

stock GetPlayerBaseFOV(id)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return 90;
	static iPluginFog = -2;
	if (iPluginFog == -2)
		iPluginFog = find_plugin_byfile("custom_fog.amxx");
	if (iPluginFog >= 0 && callfunc_begin("GetPlayerEffectiveFOV", "custom_fog.amxx") == 1)
	{
		callfunc_push_int(id);
		new ret = callfunc_end();
		if (ret >= 40 && ret <= 150)
			return ret;
	}
	return 90;
}

stock SendPlayerFOV(id, fov, bool:force = false)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return;
	if (!force && g_iLastFov[id] == fov)
		return;
	g_iLastFov[id] = fov;
	// Use reliable MSG_ONE when forcing/resetting FOV so camera never gets stuck zoomed!
	new dest = force ? MSG_ONE : MSG_ONE_UNRELIABLE;
	emessage_begin(dest, g_msgSetFOV, _, id);
	ewrite_byte(fov);
	emessage_end();
}

stock ResetPlayerFOV(id, bool:force = true)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return;
	SendPlayerFOV(id, GetPlayerBaseFOV(id), force);
}

// -----------------------------------------------------------------------------
// Activation / deactivation / main loop
// -----------------------------------------------------------------------------
public Task_SnowballThink()
{
	new bool:desired = IsModeDesired();
	if (desired && !g_bModeActive)
	{
		ActivateMode();
	}
	else if (!desired && g_bModeActive)
	{
		DeactivateMode();
		return;
	}

	if (!g_bModeActive)
		return;

	if (IsEndScreenActive())
	{
		if (!g_bEndShowFired)
		{
			g_bEndShowFired = true;
			TriggerFireworkShow(true);
			if (get_pcvar_num(g_pCvarJingle) > 0)
				PlayJingleAll();
		}
		return;
	}
	g_bEndShowFired = false;

	new Float:now = get_gametime();

	// Keep engine round infinite
	set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTime", 99999);
	set_gamerules_int("CHalfLifeMultiplay", "m_iRoundTimeSecs", 99999);

	// Update active mini-event
	if (g_iActiveEvent != EVENT_NONE && now >= g_flEventEndTime)
	{
		new ended = g_iActiveEvent;
		g_iActiveEvent = EVENT_NONE;
		if (ended == EVENT_SANTA && g_iSantaId >= 1 && g_iSantaId <= 32)
		{
			new oldSanta = g_iSantaId;
			g_iSantaId = 0;
			if (is_user_alive(oldSanta))
			{
				UpdatePlayerGlow(oldSanta);
				UpdatePlayerMaxSpeed(oldSanta);
			}
		}
		ApplySnowballCvars();
		ShowPopupAll("Праздничное событие завершилось!", 130, 220, 255, 2.2);
	}

	if (!g_bRoundPause && get_pcvar_num(g_pCvarEvents) > 0 && g_iActiveEvent == EVENT_NONE && now >= g_flNextEventTime)
	{
		g_flNextEventTime = now + random_float(48.0, 62.0);
		StartRandomMiniEvent();
	}

	// Ensure all players/bots are properly assigned, alive, balanced & geared
	new maxp = get_maxplayers();
	new ctCnt = 0, tCnt = 0;
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_hltv(i))
			continue;

		new CsTeams:t = cs_get_user_team(i);
		if (t == CS_TEAM_CT) ctCnt++;
		else if (t == CS_TEAM_T) tCnt++;
		else if (is_user_bot(i))
		{
			// Late-joining bot stuck in unassigned/spectator -> place on smaller team & respawn!
			new CsTeams:assign = (tCnt <= ctCnt) ? CS_TEAM_T : CS_TEAM_CT;
			cs_set_user_team(i, assign);
			SetPlayerModelMatchingDM(i);
			if (assign == CS_TEAM_CT) ctCnt++;
			else tCnt++;
			ForceRespawnPlayer(i);
			continue;
		}
		else continue;

		if (!is_user_alive(i))
		{
			if (!task_exists(TASK_SB_RESP_BASE + i))
				set_task(RESPAWN_DELAY, "Task_RespawnPlayer", TASK_SB_RESP_BASE + i);
			continue;
		}

		// Safety watchdog: keep camera synced to player's configured Master Menu FOV when not charging!
		if (!is_user_bot(i) && !g_bCharging[i])
		{
			new baseFov = GetPlayerBaseFOV(i);
			if (g_iLastFov[i] != baseFov)
				SendPlayerFOV(i, baseFov, true);
		}

		// Auto-recharge snow-bomb up to START_BOMBS (3) on a clear visible timer
		if (g_iBombCharges[i] < START_BOMBS)
		{
			if (g_flNextBombRegen[i] <= 0.0)
				g_flNextBombRegen[i] = now + BOMB_RECHARGE_SEC;
			else if (now >= g_flNextBombRegen[i])
			{
				g_iBombCharges[i]++;
				g_flNextBombRegen[i] = (g_iBombCharges[i] < START_BOMBS) ? (now + BOMB_RECHARGE_SEC) : 0.0;
				if (!is_user_bot(i))
					emit_sound(i, CHAN_ITEM, SND_CHARGED_RDY, 0.45, ATTN_NORM, 0, 120);
			}
		}
		else
		{
			g_flNextBombRegen[i] = 0.0;
		}

		// Auto-recharge snowman charge over time if empty
		if (g_iSnowmanCharges[i] <= 0 && g_flNextAutoSnowman[i] > 0.0 && now >= g_flNextAutoSnowman[i])
		{
			g_iSnowmanCharges[i] = 1;
			g_flNextAutoSnowman[i] = 0.0;
			GiveSnowWeaponIfMissing(i, "weapon_flashbang", CSW_FLASHBANG);
			if (!is_user_bot(i))
				ShowPopupOne(i, "Снеговик-турель готов! [Q]", 130, 230, 255, 1.8);
		}

		if (g_iFrostStacks[i] > 0 && now >= g_flFrostExpire[i])
			g_iFrostStacks[i] = 0;

		if (g_flFreezeUntil[i] > 0.0 && now >= g_flFreezeUntil[i])
		{
			g_flFreezeUntil[i] = 0.0;
			UpdatePlayerGlow(i);
			UpdatePlayerMaxSpeed(i);
		}
		else if (g_flSlowUntil[i] > 0.0 && now >= g_flSlowUntil[i])
		{
			g_flSlowUntil[i] = 0.0;
			UpdatePlayerGlow(i);
			UpdatePlayerMaxSpeed(i);
		}

		if (g_flWarmBoostUntil[i] > 0.0 && now >= g_flWarmBoostUntil[i])
		{
			g_flWarmBoostUntil[i] = 0.0;
			UpdatePlayerGlow(i);
			UpdatePlayerMaxSpeed(i);
		}

		if (g_iCombo[i] > 0 && now >= g_flComboExpire[i])
			g_iCombo[i] = 0;

		// Notify player once when ice shot finishes charging!
		if (!is_user_bot(i) && g_bCharging[i] && !g_bChargeNotified[i] && (now - g_flChargeStart[i] >= 0.65))
		{
			g_bChargeNotified[i] = true;
			client_cmd(i, "spk %s", SND_CHARGED_RDY);
		}

		// Strip any stray guns bots might spawn with
		if (is_user_bot(i))
		{
			new w = get_user_weapon(i);
			if (w != CSW_KNIFE && w != 0)
			{
				strip_user_weapons(i);
				give_item(i, "weapon_knife");
			}
		}

		// Sync deploy animation after throw (unless drinking hot cocoa!)
		if (g_bPendingDeploy[i] && now >= g_flNextThrow[i] - 0.10)
		{
			g_bPendingDeploy[i] = false;
			if (!g_bCocoaVmActive[i] && get_user_weapon(i) == CSW_KNIFE)
				SendWeaponAnim(i, ANIM_SB_DEPLOY);
		}
	}

	// Actively keep TDM teams balanced so you never end up with 4 allies & 1 enemy bot!
	if (!IsFFA() && abs(ctCnt - tCnt) >= 2)
	{
		new CsTeams:fromTeam = (ctCnt > tCnt) ? CS_TEAM_CT : CS_TEAM_T;
		new CsTeams:toTeam   = (ctCnt > tCnt) ? CS_TEAM_T : CS_TEAM_CT;
		new swapBot = 0;
		for (new i = 1; i <= maxp; i++)
		{
			if (is_user_connected(i) && is_user_bot(i) && cs_get_user_team(i) == fromTeam)
			{
				swapBot = i;
				if (!is_user_alive(i))
					break;
			}
		}
		if (swapBot > 0)
		{
			cs_set_user_team(swapBot, toTeam);
			SetPlayerModelMatchingDM(swapBot);
			if (is_user_alive(swapBot))
			{
				UpdatePlayerGlow(swapBot);
				if (abs(ctCnt - tCnt) >= 3)
					ForceRespawnPlayer(swapBot);
			}
		}
	}

	// Periodic gift spawning
	if (get_pcvar_num(g_pCvarGifts) > 0 && now >= g_flNextGiftSpawn)
	{
		g_flNextGiftSpawn = now + random_float(9.0, 13.0);
		if (CountEntities(CLS_GIFT) < MAX_ACTIVE_GIFTS)
			SpawnRandomGift(false);
	}

	// Reconcile bot quota cleanly (without spamming yb_quota when already matched!)
	if (now >= g_flNextBotReconcile)
	{
		g_flNextBotReconcile = now + 2.0;
		ReconcileBots();
	}
}

stock ActivateMode()
{
	g_bModeActive = true;
	g_bRoundPause = false;
	g_bBotsKicked = false;
	g_iManualBotOverride = -1;
	g_iScoreCT = 0;
	g_iScoreT = 0;
	g_iActiveEvent = EVENT_NONE;
	g_iSantaId = 0;
	g_bEndShowFired = false;

	SaveOriginalCvars();
	ApplySnowballCvars();
	LoadSpawnsAndLandmarks();

	new Float:now = get_gametime();
	g_iHillIndex = 0;
	g_iHillOwner = 0;
	g_flCapturePct = 0.0;
	g_flNextHillMove = now + HILL_ROTATE_SEC;
	g_flNextHillScore = now + 1.5;
	g_flNextEventTime = now + 38.0;
	g_flNextGiftSpawn = now + 3.0;
	g_flNextBotReconcile = now + 0.6;

	remove_task(TASK_SB_INIT_PROPS);
	remove_task(TASK_SB_ROUND_RESET);
	set_task(0.6, "Task_SpawnInitialProps", TASK_SB_INIT_PROPS);

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i))
			continue;
		ResetPlayerState(i);
		new CsTeams:t = cs_get_user_team(i);
		if (t == CS_TEAM_T || t == CS_TEAM_CT)
		{
			ForceRespawnPlayer(i);
		}
		else
		{
			remove_task(TASK_SB_JOIN_BASE + i);
			set_task(0.4, "Task_EnsurePlayerReady", TASK_SB_JOIN_BASE + i);
		}
	}

	if (get_pcvar_num(g_pCvarJingle) > 0)
		PlayJingleAll();

	client_print(0, print_chat, "[СНЕЖКИ] ЦАРЬ ЁЛКИ! Захватывайте светящийся круг (до %d очков)! [ПКМ] Бомба • [R] Какао • [G] Салют • [Q] Снеговик", HILL_SCORE_LIMIT);
	if (IsHillEnabled())
		ShowPopupAll("ЦАРЬ ЁЛКИ!^nЗахватывайте светящийся круг!^nПервая команда до 50 очков побеждает!", 160, 235, 255, 4.5);
	else
		ShowPopupAll("СНЕЖКИ!^nЛКМ — бросок / ледяной заряд • ПКМ — бомба!", 160, 235, 255, 4.0);
}

stock DeactivateMode()
{
	g_bModeActive = false;
	g_bRoundPause = false;
	g_iActiveEvent = EVENT_NONE;
	g_iSantaId = 0;
	remove_task(TASK_SB_INIT_PROPS);
	remove_task(TASK_SB_ROUND_RESET);

	CleanupSnowEntities();
	RestoreOriginalCvars();
	SendSnowHudPacket(false);

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i))
		{
			ResetPlayerFOV(i, true);
			if (is_user_alive(i))
			{
				set_user_rendering(i);
				set_user_maxspeed(i, 250.0);
			}
		}
		g_iActiveSnowmanEnt[i] = 0;
	}
}

public Task_SpawnInitialProps()
{
	if (!g_bModeActive)
		return;
	CleanupSnowEntities();
	if (get_pcvar_num(g_pCvarCampfires) > 0)
		SpawnCampfires();
	if (get_pcvar_num(g_pCvarGifts) > 0)
	{
		SpawnRandomGift(true);
		SpawnRandomGift(true);
		SpawnRandomGift(false);
	}
}

stock CleanupSnowEntities()
{
	static const szClasses[][] = { CLS_SNOWBALL, CLS_CAMPFIRE, CLS_GIFT, CLS_SNOWMAN, CLS_FIREWORKS };
	for (new c = 0; c < sizeof(szClasses); c++)
	{
		new ent = -1;
		while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szClasses[c])) > 0)
		{
			if (pev_valid(ent))
				set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		}
	}
	for (new i = 1; i <= 32; i++)
		g_iActiveSnowmanEnt[i] = 0;
}

// -----------------------------------------------------------------------------
// Spawn & Landmark Discovery (supports de_dust2_2x2_xmas, de_dust2, and ANY map)
// -----------------------------------------------------------------------------
stock LoadSpawnsAndLandmarks()
{
	g_iSpawnCount = 0;
	g_iLandmarkCount = 0;
	g_bIsDust2Full = false;
	g_bIsDust2_2x2 = false;
	g_bIsBhopOdyssey = false;

	new szMap[32];
	get_mapname(szMap, charsmax(szMap));
	if (containi(szMap, "bhop_winter_odyssey") != -1)
	{
		g_bIsBhopOdyssey = true;
		g_iManualBotOverride = 0;
	}
	else if (containi(szMap, "dust2") != -1)
	{
		if (containi(szMap, "2x2") != -1)
			g_bIsDust2_2x2 = true;
		else
			g_bIsDust2Full = true;
	}

	// 1. Load CSDM spawn config ONLY for exact map (or de_dust2 fallback for de_dust2_snow — NOT 2x2!)
	new szCfgDir[64], szPath[128];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szPath, charsmax(szPath), "%s/csdm/spawns/%s.spawns.cfg", szCfgDir, szMap);
	if (!file_exists(szPath) && g_bIsDust2Full)
		formatex(szPath, charsmax(szPath), "%s/csdm/spawns/de_dust2.spawns.cfg", szCfgDir);

	if (file_exists(szPath))
	{
		new fp = fopen(szPath, "rt");
		if (fp)
		{
			new line[160], s[6][20];
			while (!feof(fp) && g_iSpawnCount < MAX_SPAWN_POOL)
			{
				line[0] = 0;
				fgets(fp, line, charsmax(line));
				trim(line);
				if (!line[0] || line[0] == ';' || line[0] == '#')
					continue;
				if (parse(line, s[0], 19, s[1], 19, s[2], 19, s[3], 19, s[4], 19, s[5], 19) >= 3)
				{
					g_vSpawns[g_iSpawnCount][0] = str_to_float(s[0]);
					g_vSpawns[g_iSpawnCount][1] = str_to_float(s[1]);
					g_vSpawns[g_iSpawnCount][2] = str_to_float(s[2]);
					g_vAngles[g_iSpawnCount][0] = str_to_float(s[3]);
					g_vAngles[g_iSpawnCount][1] = str_to_float(s[4]);
					g_vAngles[g_iSpawnCount][2] = str_to_float(s[5]);
					g_flSpawnUsed[g_iSpawnCount] = -10.0;
					g_iSpawnCount++;
				}
			}
			fclose(fp);
		}
	}

	// Fallback to map info_player_* entities
	if (g_iSpawnCount == 0)
	{
		static const szSpawnCls[][] = { "info_player_start", "info_player_deathmatch" };
		for (new k = 0; k < 2; k++)
		{
			new ent = -1;
			while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szSpawnCls[k])) > 0 && g_iSpawnCount < MAX_SPAWN_POOL)
			{
				pev(ent, pev_origin, g_vSpawns[g_iSpawnCount]);
				pev(ent, pev_angles, g_vAngles[g_iSpawnCount]);
				g_flSpawnUsed[g_iSpawnCount] = -10.0;
				g_iSpawnCount++;
			}
		}
	}

	// 2. Discover King-of-the-Tree & campfire landmarks
	if (g_bIsDust2_2x2)
	{
		for (new i = 0; i < sizeof(g_vDust2_2x2Pts) && g_iLandmarkCount < MAX_LANDMARKS; i++)
		{
			new Float:vOut[3];
			TraceToFloor(g_vDust2_2x2Pts[i], vOut);
			g_vLandmarks[g_iLandmarkCount] = vOut;
			copy(g_szLandmarkNames[g_iLandmarkCount], 31, g_szDust2_2x2Names[i]);
			g_iLandmarkCount++;
		}
	}
	else if (g_bIsBhopOdyssey)
	{
		for (new i = 0; i < sizeof(g_vOdysseyPts) && g_iLandmarkCount < MAX_LANDMARKS; i++)
		{
			new Float:vOut[3];
			TraceToFloor(g_vOdysseyPts[i], vOut);
			g_vLandmarks[g_iLandmarkCount] = vOut;
			copy(g_szLandmarkNames[g_iLandmarkCount], 31, g_szOdysseyNames[i]);
			g_iLandmarkCount++;
		}
	}
	else if (g_bIsDust2Full)
	{
		for (new i = 0; i < sizeof(g_vDust2FullPts) && g_iLandmarkCount < MAX_LANDMARKS; i++)
		{
			new Float:vOut[3];
			TraceToFloor(g_vDust2FullPts[i], vOut);
			g_vLandmarks[g_iLandmarkCount] = vOut;
			copy(g_szLandmarkNames[g_iLandmarkCount], 31, g_szDust2FullNames[i]);
			g_iLandmarkCount++;
		}
	}
	else
	{
		// Auto-discover bomb sites on any map!
		new ent = -1, siteNum = 0;
		while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "func_bomb_target")) > 0 && g_iLandmarkCount < MAX_LANDMARKS)
		{
			new Float:vMin[3], Float:vMax[3], Float:vMid[3], Float:vOut[3];
			pev(ent, pev_absmin, vMin);
			pev(ent, pev_absmax, vMax);
			vMid[0] = (vMin[0] + vMax[0]) * 0.5;
			vMid[1] = (vMin[1] + vMax[1]) * 0.5;
			vMid[2] = (vMin[2] + vMax[2]) * 0.5 + 32.0;
			TraceToFloor(vMid, vOut);
			g_vLandmarks[g_iLandmarkCount] = vOut;
			siteNum++;
			formatex(g_szLandmarkNames[g_iLandmarkCount], 31, (siteNum == 1) ? "ТОЧКА A" : ((siteNum == 2) ? "ТОЧКА B" : "ТОЧКА %d"), siteNum);
			g_iLandmarkCount++;
		}

		// Add spawn-area fallback points if fewer than 2 landmarks
		if (g_iLandmarkCount < 2 && g_iSpawnCount > 0)
		{
			new step = max(1, g_iSpawnCount / 3);
			for (new i = 0; i < g_iSpawnCount && g_iLandmarkCount < 3; i += step)
			{
				new Float:vOut[3];
				TraceToFloor(g_vSpawns[i], vOut);
				g_vLandmarks[g_iLandmarkCount] = vOut;
				formatex(g_szLandmarkNames[g_iLandmarkCount], 31, "ЦЕНТР %d", g_iLandmarkCount + 1);
				g_iLandmarkCount++;
			}
		}
	}
}

stock TraceToFloor(const Float:vStart[3], Float:vOut[3])
{
	new Float:vHi[3], Float:vLo[3];
	vHi[0] = vStart[0]; vHi[1] = vStart[1]; vHi[2] = vStart[2] + 64.0;
	vLo[0] = vStart[0]; vLo[1] = vStart[1]; vLo[2] = vStart[2] - 320.0;

	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, vHi, vLo, IGNORE_MONSTERS, 0, tr);
	get_tr2(tr, TR_vecEndPos, vOut);
	free_tr2(tr);
}

// -----------------------------------------------------------------------------
// King of the Tree (Hill Objective)
// -----------------------------------------------------------------------------
public Task_HillTick()
{
	if (!g_bModeActive || g_bRoundPause || !IsHillEnabled() || IsEndScreenActive())
		return;

	new Float:now = get_gametime();
	if (g_iHillIndex < 0 || g_iHillIndex >= g_iLandmarkCount)
		g_iHillIndex = 0;

	// Rotate the Hill periodically for fresh fights across A-site / Mid / Long!
	if (now >= g_flNextHillMove && g_iLandmarkCount > 1)
	{
		g_iHillIndex = (g_iHillIndex + 1) % g_iLandmarkCount;
		g_flNextHillMove = now + HILL_ROTATE_SEC;
		g_iHillOwner = 0;
		g_flCapturePct = 0.0;

		new Float:vNew[3];
		vNew = g_vLandmarks[g_iHillIndex];
		CreateFireworksEntity(0, vNew, 3);

		new szMsg[96];
		formatex(szMsg, charsmax(szMsg), "НОВАЯ ТОЧКА: %s!^nБегите в светящийся круг!", g_szLandmarkNames[g_iHillIndex]);
		ShowPopupAll(szMsg, 255, 225, 95, 3.2);
		client_print(0, print_chat, "[СНЕЖКИ] Новая праздничная точка: %s! Захватывайте круг!", g_szLandmarkNames[g_iHillIndex]);
	}

	new Float:vHill[3];
	vHill = g_vLandmarks[g_iHillIndex];

	// Count players inside the Hill circle
	new ctIn = 0, tIn = 0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		g_bPlayerInZone[i] = false;
		if (!is_user_alive(i))
			continue;
		new Float:vP[3];
		pev(i, pev_origin, vP);
		if (vector_distance(vP, vHill) <= HILL_RADIUS)
		{
			g_bPlayerInZone[i] = true;
			new CsTeams:t = cs_get_user_team(i);
			if (t == CS_TEAM_CT) ctIn++;
			else if (t == CS_TEAM_T) tIn++;
		}
	}

	// Real smooth capture bar: -100% (T) .. 0% (Neutral) .. +100% (CT)!
	new prevOwner = g_iHillOwner;
	if (ctIn > 0 && tIn == 0)
	{
		new Float:rate = 17.0 * floatmin(float(ctIn), 2.0); // ~3s solo, ~1.5s with ally
		g_flCapturePct = floatmin(100.0, g_flCapturePct + rate);
		if (g_flCapturePct >= 100.0)
		{
			g_iHillOwner = 2; // CT owns!
			if (prevOwner != 2)
			{
				new szCap[64];
				formatex(szCap, charsmax(szCap), "CT ЗАХВАТИЛИ ТОЧКУ: %s!", g_szLandmarkNames[g_iHillIndex]);
				ShowPopupAll(szCap, 80, 205, 255, 2.2);
				client_cmd(0, "spk %s", SND_PICKUP);
			}
		}
		else if (g_flCapturePct <= -100.0)
			g_iHillOwner = 1;
		else
			g_iHillOwner = 0;
	}
	else if (tIn > 0 && ctIn == 0)
	{
		new Float:rate = 17.0 * floatmin(float(tIn), 2.0);
		g_flCapturePct = floatmax(-100.0, g_flCapturePct - rate);
		if (g_flCapturePct <= -100.0)
		{
			g_iHillOwner = 1; // T owns!
			if (prevOwner != 1)
			{
				new szCap[64];
				formatex(szCap, charsmax(szCap), "T ЗАХВАТИЛИ ТОЧКУ: %s!", g_szLandmarkNames[g_iHillIndex]);
				ShowPopupAll(szCap, 255, 110, 85, 2.2);
				client_cmd(0, "spk %s", SND_PICKUP);
			}
		}
		else if (g_flCapturePct >= 100.0)
			g_iHillOwner = 2;
		else
			g_iHillOwner = 0;
	}
	else if (ctIn > 0 && tIn > 0)
	{
		g_iHillOwner = 3; // Contested — capture paused!
	}
	else
	{
		// Empty: keep owned zone at +/-100%, gently decay partial capture back to 0%
		if (g_flCapturePct >= 100.0)      g_iHillOwner = 2;
		else if (g_flCapturePct <= -100.0) g_iHillOwner = 1;
		else
		{
			g_iHillOwner = 0;
			if (g_flCapturePct > 0.0)      g_flCapturePct = floatmax(0.0, g_flCapturePct - 5.0);
			else if (g_flCapturePct < 0.0) g_flCapturePct = floatmin(0.0, g_flCapturePct + 5.0);
		}
	}

	// Ring color based on ownership / capture progress
	new r = 255, g = 215, b = 70;
	if (g_iHillOwner == 2 || (g_iHillOwner == 0 && g_flCapturePct > 15.0))      { r = 80;  g = 195; b = 255; }
	else if (g_iHillOwner == 1 || (g_iHillOwner == 0 && g_flCapturePct < -15.0)) { r = 255; g = 90;  b = 70;  }
	else if (g_iHillOwner == 3)                                                   { r = 255; g = 115; b = 255; }

	// Visible ground capture ring (TE_BEAMCYLINDER)
	SendBeamCylinder(vHill, HILL_RADIUS, g_sprBeam, 7, 16, r, g, b, 210);

	// Tall light beacon pillar every 1.0s so you spot the Hill from ANYWHERE
	if ((++g_iHillTickCount % 2) == 0)
	{
		new Float:vTop[3];
		vTop[0] = vHill[0];
		vTop[1] = vHill[1];
		vTop[2] = vHill[2] + 340.0;
		SendBeamPoints(vHill, vTop, g_sprBeam, 11, 20, r, g, b, 150);
		SendDLight(vHill, 24, r, g, b, 12, 4);
	}

	// Award points & warm heal to controlling team
	if ((g_iHillOwner == 1 || g_iHillOwner == 2) && now >= g_flNextHillScore)
	{
		g_flNextHillScore = now + 1.5;
		if (g_iHillOwner == 2) g_iScoreCT++;
		else                   g_iScoreT++;

		for (new i = 1; i <= maxp; i++)
		{
			if (!is_user_alive(i))
				continue;
			new Float:vP[3];
			pev(i, pev_origin, vP);
			if (vector_distance(vP, vHill) <= HILL_RADIUS)
			{
				new hp = get_user_health(i);
				if (hp < 100)
					set_user_health(i, min(hp + 4, 100));
				if (!is_user_bot(i) && g_iBombCharges[i] < MAX_BOMBS && random(4) == 0)
				{
					g_iBombCharges[i]++;
					ShowPopupOne(i, "+1 Снежная бомба за точку! [ПКМ]", 255, 235, 70, 1.5);
				}
			}
		}

		CheckVictoryCondition();
	}
}

stock CheckVictoryCondition()
{
	if (g_bRoundPause || IsEndScreenActive())
		return;

	if (!IsFFA())
	{
		if (g_iScoreCT >= HILL_SCORE_LIMIT || g_iScoreT >= HILL_SCORE_LIMIT)
		{
			new bool:ctWon = (g_iScoreCT >= HILL_SCORE_LIMIT);
			g_bRoundPause = true;
			TriggerFireworkShow(true);
			if (get_pcvar_num(g_pCvarJingle) > 0)
				PlayJingleAll();
			ShowPopupAll(ctWon ? "ПОБЕДА CT!^nС Наступающим! Новый раунд через 6 сек!" : "ПОБЕДА T!^nС Наступающим! Новый раунд через 6 сек!",
			             ctWon ? 100 : 255, ctWon ? 215 : 135, ctWon ? 255 : 95, 5.5);
			client_print(0, print_chat, "[СНЕЖКИ] Победа команды %s (%d : %d)! Новый раунд через 6 секунд!", ctWon ? "CT" : "T", g_iScoreCT, g_iScoreT);
			remove_task(TASK_SB_ROUND_RESET);
			set_task(6.0, "Task_ResetSnowRound", TASK_SB_ROUND_RESET);
		}
	}
}

public Task_ResetSnowRound()
{
	if (!g_bModeActive)
		return;
	g_bRoundPause = false;
	g_iScoreCT = 0;
	g_iScoreT = 0;
	g_iSantaId = 0;
	g_iActiveEvent = EVENT_NONE;
	if (g_iLandmarkCount > 1)
		g_iHillIndex = (g_iHillIndex + 1) % g_iLandmarkCount;
	g_iHillOwner = 0;
	g_flCapturePct = 0.0;
	g_flNextHillMove = get_gametime() + HILL_ROTATE_SEC;
	g_flNextEventTime = get_gametime() + 35.0;

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (is_user_connected(i))
		{
			g_iFrags[i] = 0;
			g_iBombCharges[i] = START_BOMBS;
			g_flNextBombRegen[i] = 0.0;
			g_iCocoaCount[i] = 1;
			g_iFireworksCount[i] = 1;
			g_iSnowmanCharges[i] = 1;
			g_flNextAutoSnowman[i] = 0.0;
			if (cs_get_user_team(i) == CS_TEAM_CT || cs_get_user_team(i) == CS_TEAM_T)
				ForceRespawnPlayer(i);
		}
	}
	if (IsHillEnabled() && g_iHillIndex >= 0 && g_iHillIndex < g_iLandmarkCount)
	{
		new szRst[96];
		formatex(szRst, charsmax(szRst), "НОВЫЙ РАУНД (0 : 0)!^nНовая точка: %s!", g_szLandmarkNames[g_iHillIndex]);
		ShowPopupAll(szRst, 160, 235, 255, 3.2);
	}
}

// -----------------------------------------------------------------------------
// Player Spawn / Equip / Models / Glow / Speed
// -----------------------------------------------------------------------------
stock ForceRespawnPlayer(id)
{
	if (!is_user_connected(id))
		return;
	set_pdata_int(id, 125, get_pdata_int(id, 125, 5) & ~(1 << 8), 5);
	set_pdata_int(id, 121, 0, 5);
	set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
	ExecuteHamB(Ham_CS_RoundRespawn, id);
}

public OnPlayerSpawn_Post(id)
{
	if (!g_bModeActive || !is_user_alive(id))
		return;

	remove_task(TASK_SB_RESP_BASE + id);
	remove_task(TASK_SB_EQUIP_BASE + id);
	remove_task(TASK_SB_PROT_BASE + id);
	remove_task(TASK_SB_DRINK_BASE + id);
	remove_task(TASK_SB_VM_RESTORE + id);

	g_bCharging[id] = false;
	g_bChargeNotified[id] = false;
	g_bDrinking[id] = false;
	g_bCocoaVmActive[id] = false;
	g_iFrostStacks[id] = 0;
	g_flSlowUntil[id] = 0.0;
	g_flFreezeUntil[id] = 0.0;
	g_flWarmBoostUntil[id] = 0.0;
	g_iCombo[id] = 0;
	g_iBombCharges[id] = max(g_iBombCharges[id], START_BOMBS);
	g_flNextBombRegen[id] = 0.0;
	g_iCocoaCount[id] = max(g_iCocoaCount[id], 1);
	g_iFireworksCount[id] = max(g_iFireworksCount[id], 1);
	g_iSnowmanCharges[id] = max(g_iSnowmanCharges[id], 1);
	ResetPlayerFOV(id, true);

	if (g_iSpawnCount > 0 && IsFFA())
	{
		new best = PickBestSpawn(id);
		if (best >= 0)
		{
			set_pev(id, pev_origin, g_vSpawns[best]);
			set_pev(id, pev_angles, g_vAngles[best]);
			set_pev(id, pev_fixangle, 1);
			set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
			g_flSpawnUsed[best] = get_gametime();
		}
	}

	SetPlayerModelMatchingDM(id);

	new maxHp = (id == g_iSantaId && g_iActiveEvent == EVENT_SANTA) ? 250 : 100;
	set_user_health(id, maxHp);
	cs_set_user_armor(id, 0, CS_ARMOR_NONE);

	g_bProtected[id] = true;
	UpdatePlayerGlow(id);
	set_task(SPAWN_PROT_TIME, "Task_EndProtection", TASK_SB_PROT_BASE + id);

	// Reset bot unstuck tracker on fresh spawn
	pev(id, pev_origin, g_vBotLastPos[id]);
	g_flBotLastMoveTime[id] = get_gametime();

	set_task(0.08, "Task_EquipSnowGear", TASK_SB_EQUIP_BASE + id);
}

public Task_EquipSnowGear(taskid)
{
	new id = taskid - TASK_SB_EQUIP_BASE;
	if (!g_bModeActive || !is_user_alive(id))
		return;

	strip_user_weapons(id);
	give_item(id, "weapon_knife");

	if (!is_user_bot(id))
	{
		if (g_iCocoaCount[id] > 0)
			GiveSnowWeaponIfMissing(id, "weapon_smokegrenade", CSW_SMOKEGRENADE);
		if (g_iFireworksCount[id] > 0)
			GiveSnowWeaponIfMissing(id, "weapon_hegrenade", CSW_HEGRENADE);
		if (g_iSnowmanCharges[id] > 0)
			GiveSnowWeaponIfMissing(id, "weapon_flashbang", CSW_FLASHBANG);
	}

	engclient_cmd(id, "weapon_knife");
	ApplySnowballViewmodel(id);
	UpdatePlayerMaxSpeed(id);
}

public Task_EndProtection(taskid)
{
	new id = taskid - TASK_SB_PROT_BASE;
	if (id < 1 || id > 32)
		return;
	g_bProtected[id] = false;
	if (is_user_alive(id))
		UpdatePlayerGlow(id);
}

stock GiveSnowWeaponIfMissing(id, const szClass[], cswId)
{
	if (!is_user_alive(id) || is_user_bot(id))
		return;
	if (!user_has_weapon(id, cswId))
		give_item(id, szClass);
	cs_set_user_bpammo(id, cswId, 1);
}

stock PickBestSpawn(id)
{
	new Float:now = get_gametime();
	new bestIdx = random(g_iSpawnCount);
	new Float:bestScore = -999999.0;
	new maxp = get_maxplayers();

	for (new i = 0; i < g_iSpawnCount; i++)
	{
		new Float:minDist = 9999.0;
		for (new p = 1; p <= maxp; p++)
		{
			if (p == id || !is_user_alive(p))
				continue;
			new Float:vP[3];
			pev(p, pev_origin, vP);
			new Float:d = vector_distance(g_vSpawns[i], vP);
			if (d < minDist)
				minDist = d;
		}
		new Float:score = floatmin(minDist, 1400.0) - (now - g_flSpawnUsed[i] < 4.0 ? 500.0 : 0.0) + random_float(0.0, 220.0);
		if (score > bestScore)
		{
			bestScore = score;
			bestIdx = i;
		}
	}
	return bestIdx;
}

public OnPlayerKilled_Post(victim, attacker, shouldgib)
{
	if (!g_bModeActive)
		return;

	g_bCharging[victim] = false;
	g_bChargeNotified[victim] = false;
	g_bDrinking[victim] = false;
	g_bCocoaVmActive[victim] = false;
	remove_task(TASK_SB_VM_RESTORE + victim);
	g_bProtected[victim] = false;
	g_iFrostStacks[victim] = 0;
	g_flSlowUntil[victim] = 0.0;
	g_flFreezeUntil[victim] = 0.0;
	g_flWarmBoostUntil[victim] = 0.0;
	ResetPlayerFOV(victim, true);

	// Big bonus if someone knocked out Santa!
	if (victim == g_iSantaId && g_iActiveEvent == EVENT_SANTA)
	{
		g_iSantaId = 0;
		g_iActiveEvent = EVENT_NONE;
		new Float:vS[3];
		pev(victim, pev_origin, vS);
		CreateFireworksEntity(0, vS, 4);
		if (attacker >= 1 && attacker <= 32 && attacker != victim && is_user_connected(attacker))
		{
			if (cs_get_user_team(attacker) == CS_TEAM_CT) g_iScoreCT += 5;
			else if (cs_get_user_team(attacker) == CS_TEAM_T) g_iScoreT += 5;
			g_iBombCharges[attacker] = min(g_iBombCharges[attacker] + 2, MAX_BOMBS);
			new szName[32], szMsg[96];
			get_user_name(attacker, szName, charsmax(szName));
			formatex(szMsg, charsmax(szMsg), "%s ПОВЕРГ САНТУ! +5 ОЧКОВ!", szName);
			ShowPopupAll(szMsg, 255, 220, 60, 3.2);
			client_print(0, print_chat, "[СНЕЖКИ] %s победил Главного Санту! +5 очков команде и +2 бомбы!", szName);
		}
	}

	if (attacker >= 1 && attacker <= 32 && attacker != victim && is_user_connected(attacker))
	{
		g_iFrags[attacker]++;
		if (cs_get_user_team(attacker) == CS_TEAM_CT)      g_iScoreCT++;
		else if (cs_get_user_team(attacker) == CS_TEAM_T) g_iScoreT++;

		// Streak reward every 2 kills so players get fun gadgets constantly!
		if (!is_user_bot(attacker) && (g_iFrags[attacker] % 2 == 0))
		{
			new r = random(3);
			if (r == 0 && g_iFireworksCount[attacker] < MAX_FIREWORKS)
			{
				g_iFireworksCount[attacker]++;
				GiveSnowWeaponIfMissing(attacker, "weapon_hegrenade", CSW_HEGRENADE);
				ShowPopupOne(attacker, "СЕРИЯ! +1 Салют [G]", 255, 195, 95, 2.0);
			}
			else if (r == 1 && g_iCocoaCount[attacker] < MAX_COCOA)
			{
				g_iCocoaCount[attacker]++;
				GiveSnowWeaponIfMissing(attacker, "weapon_smokegrenade", CSW_SMOKEGRENADE);
				ShowPopupOne(attacker, "СЕРИЯ! +1 Какао [R]", 255, 165, 95, 2.0);
			}
			else
			{
				g_iBombCharges[attacker] = min(g_iBombCharges[attacker] + 1, MAX_BOMBS);
				ShowPopupOne(attacker, "СЕРИЯ! +1 Снежная бомба [ПКМ]", 255, 235, 75, 2.0);
			}
		}
		CheckVictoryCondition();
	}

	if (!IsEndScreenActive())
	{
		remove_task(TASK_SB_RESP_BASE + victim);
		set_task(RESPAWN_DELAY, "Task_RespawnPlayer", TASK_SB_RESP_BASE + victim);
	}
}

public Task_RespawnPlayer(taskid)
{
	new id = taskid - TASK_SB_RESP_BASE;
	if (!g_bModeActive || IsEndScreenActive() || !is_user_connected(id) || is_user_alive(id))
		return;
	new CsTeams:t = cs_get_user_team(id);
	if (t != CS_TEAM_T && t != CS_TEAM_CT)
		return;
	ForceRespawnPlayer(id);
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
	if (!g_bModeActive)
		return HAM_IGNORED;
	if (g_bAllowSnowDamage)
		return HAM_IGNORED;
	if (damagebits & DMG_FALL)
		return HAM_SUPERCEDE;
	if (g_bProtected[victim])
		return HAM_SUPERCEDE;
	return HAM_SUPERCEDE;
}

public OnWeaponPickupTouch(ent, id)
{
	if (g_bModeActive && id >= 1 && id <= 32)
		return HAM_SUPERCEDE;
	return HAM_IGNORED;
}

public OnResetMaxSpeed_Post(id)
{
	if (g_bModeActive && is_user_alive(id))
		UpdatePlayerMaxSpeed(id);
}

stock UpdatePlayerMaxSpeed(id)
{
	if (!is_user_alive(id))
		return;
	new Float:now = get_gametime();
	if (now < g_flFreezeUntil[id])
	{
		set_user_maxspeed(id, 1.0);
		return;
	}
	new Float:spd = (id == g_iSantaId && g_iActiveEvent == EVENT_SANTA) ? 315.0 : 265.0;
	if (now < g_flSlowUntil[id])
		spd = 145.0;
	else if (now < g_flWarmBoostUntil[id])
		spd = 310.0;
	set_user_maxspeed(id, spd);
}

stock UpdatePlayerGlow(id)
{
	if (!is_user_alive(id))
		return;
	new Float:now = get_gametime();
	if (id == g_iSantaId && g_iActiveEvent == EVENT_SANTA)
	{
		set_user_rendering(id, kRenderFxGlowShell, 255, 215, 50, kRenderNormal, 28);
	}
	else if (g_bProtected[id])
	{
		set_user_rendering(id, kRenderFxGlowShell, 185, 240, 255, kRenderNormal, 18);
	}
	else if (now < g_flFreezeUntil[id])
	{
		set_user_rendering(id, kRenderFxGlowShell, 90, 200, 255, kRenderNormal, 32);
	}
	else if (now < g_flSlowUntil[id])
	{
		set_user_rendering(id, kRenderFxGlowShell, 140, 225, 255, kRenderNormal, 16);
	}
	else if (now < g_flWarmBoostUntil[id])
	{
		set_user_rendering(id, kRenderFxGlowShell, 255, 165, 65, kRenderNormal, 16);
	}
	else
	{
		// Subtle festive team rim light so players are clearly visible on dark night maps!
		new CsTeams:t = cs_get_user_team(id);
		if (t == CS_TEAM_CT)
			set_user_rendering(id, kRenderFxGlowShell, 70, 175, 255, kRenderNormal, 8);
		else if (t == CS_TEAM_T)
			set_user_rendering(id, kRenderFxGlowShell, 255, 85, 70, kRenderNormal, 8);
		else
			set_user_rendering(id);
	}
}

// -----------------------------------------------------------------------------
// Weapon Viewmodels & Attack Blocking
// -----------------------------------------------------------------------------
stock ApplySnowballViewmodel(id)
{
	set_pev(id, pev_viewmodel2, MDL_V_SNOWBALL);
	set_pev(id, pev_weaponmodel2, MDL_P_SNOWBALL);
}

public OnKnifeDeploy_Post(ent)
{
	if (!g_bModeActive || pev_valid(ent) != 2)
		return;
	new id = get_pdata_cbase(ent, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return;

	g_bDrinking[id] = false;
	g_bCocoaVmActive[id] = false;
	remove_task(TASK_SB_VM_RESTORE + id);
	g_bCharging[id] = false;
	g_bChargeNotified[id] = false;
	ResetPlayerFOV(id, true);
	ApplySnowballViewmodel(id);
	set_pdata_float(ent, m_flTimeWeaponIdle, get_gametime() + 0.7, XO_WEAPON);
	SendWeaponAnim(id, ANIM_SB_DEPLOY);
}

public OnCocoaDeploy_Post(ent)
{
	if (!g_bModeActive || pev_valid(ent) != 2)
		return;
	new id = get_pdata_cbase(ent, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return;

	g_bCharging[id] = false;
	g_bCocoaVmActive[id] = false;
	remove_task(TASK_SB_VM_RESTORE + id);
	ResetPlayerFOV(id, true);
	set_pev(id, pev_viewmodel2, MDL_V_HOTDRINK);
	set_pev(id, pev_weaponmodel2, MDL_P_HOTDRINK);
	set_pdata_float(ent, m_flTimeWeaponIdle, get_gametime() + 0.8, XO_WEAPON);
	SendWeaponAnim(id, ANIM_HD_DRAW);
}

public OnFireworksDeploy_Post(ent)
{
	if (!g_bModeActive || pev_valid(ent) != 2)
		return;
	new id = get_pdata_cbase(ent, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return;

	g_bCharging[id] = false;
	g_bCocoaVmActive[id] = false;
	remove_task(TASK_SB_VM_RESTORE + id);
	ResetPlayerFOV(id, true);
	set_pev(id, pev_viewmodel2, MDL_V_FIREWORKS);
	set_pev(id, pev_weaponmodel2, MDL_P_FIREWORKS);
	set_pdata_float(ent, m_flTimeWeaponIdle, get_gametime() + 0.8, XO_WEAPON);
	SendWeaponAnim(id, ANIM_FW_DRAW);
}

public OnSnowmanDeploy_Post(ent)
{
	if (!g_bModeActive || pev_valid(ent) != 2)
		return;
	new id = get_pdata_cbase(ent, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id))
		return;

	g_bCharging[id] = false;
	g_bCocoaVmActive[id] = false;
	remove_task(TASK_SB_VM_RESTORE + id);
	ResetPlayerFOV(id, true);
	set_pev(id, pev_viewmodel2, MDL_V_SNOWMAN);
	set_pev(id, pev_weaponmodel2, MDL_P_SNOWMAN);
	set_pdata_float(ent, m_flTimeWeaponIdle, get_gametime() + 0.8, XO_WEAPON);
	SendWeaponAnim(id, ANIM_SM_DRAW);
}

public OnBlockWeaponAttack(ent)
{
	if (!g_bModeActive)
		return HAM_IGNORED;
	return HAM_SUPERCEDE;
}

stock SendWeaponAnim(id, anim)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return;
	set_pev(id, pev_weaponanim, anim);
	message_begin(MSG_ONE_UNRELIABLE, SVC_WEAPONANIM, _, id);
	write_byte(anim);
	write_byte(0);
	message_end();
}

// -----------------------------------------------------------------------------
// Human Input Handling:
//   LMB tap   = fast lobbed snowball (900 u/s, arc)
//   LMB hold  = ICE LASER SHOT (zoom FOV -14 from Master Menu FOV, 1850 u/s flat laser, 1.8x dmg!)
//   RMB       = Explosive Snow-Bomb (AoE splash!) or Triple Fan Volley
//   [R]       = Drink Hot Cocoa (+50 HP, unfreeze, speed!)
//   [G]       = Place Fireworks Box
//   [Q]       = Place Snowman Turret
//   [4]       = Still works as grenade slot too!
// -----------------------------------------------------------------------------
public Fwd_CmdStart_Pre(id, uc_handle, seed)
{
	if (!g_bModeActive || !is_user_alive(id) || is_user_bot(id))
		return FMRES_IGNORED;

	new Float:now = get_gametime();
	new buttons = get_uc(uc_handle, UC_Buttons);
	new wpn = get_user_weapon(id);

	// Direct [R] hotkey for Hot Cocoa! (independent cooldown + visible mug swap!)
	if (buttons & IN_RELOAD)
	{
		if (!g_bReloadLatch[id] && now >= g_flNextCocoa[id])
		{
			g_bReloadLatch[id] = true;
			TryUseCocoa(id);
		}
		buttons &= ~IN_RELOAD;
		set_uc(uc_handle, UC_Buttons, buttons);
	}
	else
	{
		g_bReloadLatch[id] = false;
	}

	// Cancel zoom if switched away from knife or currently drinking cocoa
	if (wpn != CSW_KNIFE && g_bCharging[id])
	{
		g_bCharging[id] = false;
		g_bChargeNotified[id] = false;
		ResetPlayerFOV(id, true);
	}

	// 1. Snowball (weapon_knife slot)
	if (wpn == CSW_KNIFE)
	{
		if (!g_bCocoaVmActive[id])
		{
			if (buttons & IN_ATTACK)
			{
				if (!g_bCharging[id] && now >= g_flNextThrow[id])
				{
					g_bCharging[id] = true;
					g_bChargeNotified[id] = false;
					g_flChargeStart[id] = now;
					SendWeaponAnim(id, ANIM_SB_START);
				}
				else if (g_bCharging[id])
				{
					new Float:held = now - g_flChargeStart[id];
					// Tangible camera zoom relative to player's Master Menu FOV!
					if (held >= 0.18)
					{
						new Float:frac = floatmin((held - 0.18) / 0.55, 1.0);
						new baseFov = GetPlayerBaseFOV(id);
						new zoomFov = max(55, baseFov - 14);
						new fov = baseFov - floatround(frac * float(baseFov - zoomFov));
						SendPlayerFOV(id, fov, false);
					}
					// Auto-release after 1.35s hold so it stays snappy
					if (held >= 1.35)
					{
						ReleaseChargedSnowball(id);
					}
				}
			}
			else if (g_bCharging[id])
			{
				ReleaseChargedSnowball(id);
			}
			else if ((buttons & IN_ATTACK2) && now >= g_flNextThrow[id] && now >= g_flNextRmb[id])
			{
				PerformSecondarySnowball(id);
			}
		}

		buttons &= ~(IN_ATTACK | IN_ATTACK2);
		set_uc(uc_handle, UC_Buttons, buttons);
		return FMRES_HANDLED;
	}

	// 2. Hot Cocoa (weapon_smokegrenade)
	if (wpn == CSW_SMOKEGRENADE)
	{
		if ((buttons & IN_ATTACK) && now >= g_flNextCocoa[id])
			TryUseCocoa(id);
		buttons &= ~(IN_ATTACK | IN_ATTACK2);
		set_uc(uc_handle, UC_Buttons, buttons);
		return FMRES_HANDLED;
	}

	// 3. Fireworks Box (weapon_hegrenade)
	if (wpn == CSW_HEGRENADE)
	{
		if ((buttons & IN_ATTACK) && now >= g_flNextFireworks[id])
			TryPlaceFireworks(id);
		buttons &= ~(IN_ATTACK | IN_ATTACK2);
		set_uc(uc_handle, UC_Buttons, buttons);
		return FMRES_HANDLED;
	}

	// 4. Snowman (weapon_flashbang)
	if (wpn == CSW_FLASHBANG)
	{
		if ((buttons & IN_ATTACK) && now >= g_flNextSnowman[id])
			TryPlaceSnowman(id);
		buttons &= ~(IN_ATTACK | IN_ATTACK2);
		set_uc(uc_handle, UC_Buttons, buttons);
		return FMRES_HANDLED;
	}

	return FMRES_IGNORED;
}

public Cmd_DropFireworks(id)
{
	if (!g_bModeActive || !is_user_alive(id))
		return PLUGIN_CONTINUE;
	TryPlaceFireworks(id);
	return PLUGIN_HANDLED;
}

public Cmd_SnowmanKey(id)
{
	if (!g_bModeActive || !is_user_alive(id))
		return PLUGIN_CONTINUE;
	TryPlaceSnowman(id);
	return PLUGIN_HANDLED;
}

public Cmd_SnowUse(id)
{
	if (!g_bModeActive || !is_user_alive(id))
		return PLUGIN_HANDLED;
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "cocoa"))          TryUseCocoa(id);
	else if (equali(arg, "fireworks")) TryPlaceFireworks(id);
	else if (equali(arg, "snowman"))   TryPlaceSnowman(id);
	return PLUGIN_HANDLED;
}

public Fwd_PlayerPreThink_Pre(id)
{
	if (!g_bModeActive || !is_user_alive(id))
		return FMRES_IGNORED;

	new Float:now = get_gametime();
	if (now < g_flFreezeUntil[id])
	{
		new Float:vel[3];
		pev(id, pev_velocity, vel);
		vel[0] = 0.0;
		vel[1] = 0.0;
		set_pev(id, pev_velocity, vel);
	}
	return FMRES_IGNORED;
}

stock ReleaseChargedSnowball(id)
{
	new Float:now = get_gametime();
	new Float:held = now - g_flChargeStart[id];
	g_bCharging[id] = false;
	g_bChargeNotified[id] = false;
	ResetPlayerFOV(id, true);

	new bool:isInfiniteBomb = (g_iActiveEvent == EVENT_BOMB_FEVER || (g_iActiveEvent == EVENT_SANTA && id == g_iSantaId));
	new isBomb = isInfiniteBomb ? 1 : 0;

	// Dramatic, unmistakable difference between quick lob and charged Ice Laser!
	new Float:speed = 900.0;
	new isCharged = 0;
	if (held >= 0.25)
	{
		new Float:frac = floatmin((held - 0.25) / 0.50, 1.0); // full power at 0.75s!
		speed = 1150.0 + frac * 700.0; // 1150..1850 u/s!
		if (frac >= 0.45)
			isCharged = 1;
	}

	g_flNextThrow[id] = now + (isInfiniteBomb ? 0.46 : (isCharged ? 0.68 : 0.62));
	g_bPendingDeploy[id] = true;

	SendWeaponAnim(id, ANIM_SB_THROW);
	emit_sound(id, CHAN_WEAPON, SND_THROW, 0.90, ATTN_NORM, 0, isBomb ? 112 : (isCharged ? 76 : random_num(98, 108)));

	// Slight punch kick on charged laser release!
	if (isCharged && !is_user_bot(id))
		set_pev(id, pev_punchangle, Float:{-2.0, 0.0, 0.0});

	SpawnSnowball(id, speed, isBomb, isCharged, 0.0);
}

stock PerformSecondarySnowball(id)
{
	new Float:now = get_gametime();
	new rmbMode = get_pcvar_num(g_pCvarRmbMode);
	new bool:isInfiniteBomb = (g_iActiveEvent == EVENT_BOMB_FEVER || (g_iActiveEvent == EVENT_SANTA && id == g_iSantaId));

	g_flNextThrow[id] = now + 0.62;
	g_bPendingDeploy[id] = true;
	SendWeaponAnim(id, ANIM_SB_THROW);

	if (rmbMode == 0 || isInfiniteBomb)
	{
		if (isInfiniteBomb)
		{
			g_flNextRmb[id] = now + 0.45;
		}
		else if (g_iBombCharges[id] > 0)
		{
			g_iBombCharges[id]--;
			if (g_iBombCharges[id] < START_BOMBS && g_flNextBombRegen[id] <= 0.0)
				g_flNextBombRegen[id] = now + BOMB_RECHARGE_SEC;
			g_flNextRmb[id] = now + 0.70;
		}
		else
		{
			// Honest ammo: NO hidden free bomb when empty!
			g_flNextThrow[id] = now + 0.15;
			g_flNextRmb[id] = now + 0.40;
			g_bPendingDeploy[id] = false;
			if (!is_user_bot(id))
			{
				client_cmd(id, "spk weapons/c4_click");
				new Float:cd = (g_flNextBombRegen[id] > now) ? (g_flNextBombRegen[id] - now) : BOMB_RECHARGE_SEC;
				new szEmpty[72];
				formatex(szEmpty, charsmax(szEmpty), "Нет бомб! Восстановление: %.1fs (или красный подарок)", cd);
				ShowPopupOne(id, szEmpty, 255, 130, 90, 1.4);
			}
			return;
		}
		emit_sound(id, CHAN_WEAPON, SND_THROW, 1.0, ATTN_NORM, 0, 78);
		SpawnSnowball(id, 1300.0, 1, 1, 0.0);
	}
	else
	{
		g_flNextRmb[id] = now + 3.5;
		emit_sound(id, CHAN_WEAPON, SND_THROW, 1.0, ATTN_NORM, 0, 112);
		SpawnSnowball(id, 1080.0, 0, 0, -7.5);
		SpawnSnowball(id, 1140.0, 0, 0, 0.0);
		SpawnSnowball(id, 1080.0, 0, 0, 7.5);
	}
}

// -----------------------------------------------------------------------------
// Snowball Projectile Creation, Trail & Physics
// -----------------------------------------------------------------------------
stock SpawnSnowball(owner, Float:speed, isBomb, isCharged, Float:yawOffsetDeg)
{
	new Float:vStart[3], Float:vEye[3], Float:vAng[3], Float:vFwd[3];
	pev(owner, pev_origin, vStart);
	pev(owner, pev_view_ofs, vEye);
	vStart[0] += vEye[0];
	vStart[1] += vEye[1];
	vStart[2] += vEye[2] - 4.0;

	pev(owner, pev_v_angle, vAng);
	vAng[1] += yawOffsetDeg;
	engfunc(EngFunc_MakeVectors, vAng);
	global_get(glb_v_forward, vFwd);

	vStart[0] += vFwd[0] * 18.0;
	vStart[1] += vFwd[1] * 18.0;
	vStart[2] += vFwd[2] * 18.0;

	return SpawnSnowballInternal(owner, speed, isBomb, isCharged, vStart, vFwd, false);
}

stock SpawnSnowballCustom(owner, Float:speed, isBomb, isCharged, const Float:vStart[3], const Float:vDir[3], bool:isTurret)
{
	return SpawnSnowballInternal(owner, speed, isBomb, isCharged, vStart, vDir, isTurret);
}

stock SpawnSnowballInternal(owner, Float:speed, isBomb, isCharged, const Float:vStart[3], const Float:vFwd[3], bool:isTurret)
{
	if (CountEntities(CLS_SNOWBALL) >= MAX_ACTIVE_PROJS)
		return 0;

	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
		return 0;

	new Float:vAng[3];
	engfunc(EngFunc_VecToAngles, vFwd, vAng);

	if (g_iActiveEvent == EVENT_BLIZZARD)
		speed *= 1.18;

	// Charged ice shot flies FLAT like a laser! Quick toss has a playful lob arc.
	new Float:arcLift = isCharged ? 12.0 : 62.0;
	new Float:grav    = isCharged ? 0.16 : 0.48;
	if (g_iActiveEvent == EVENT_BLIZZARD)
		grav *= 0.65;

	new Float:vVel[3];
	vVel[0] = vFwd[0] * speed;
	vVel[1] = vFwd[1] * speed;
	vVel[2] = vFwd[2] * speed + arcLift;

	set_pev(ent, pev_classname, CLS_SNOWBALL);
	engfunc(EngFunc_SetModel, ent, MDL_W_SNOWBALL);
	engfunc(EngFunc_SetSize, ent, Float:{-3.5, -3.5, -3.5}, Float:{3.5, 3.5, 3.5});
	engfunc(EngFunc_SetOrigin, ent, vStart);

	set_pev(ent, pev_angles, vAng);
	set_pev(ent, pev_solid, SOLID_BBOX);
	set_pev(ent, pev_movetype, MOVETYPE_TOSS);
	set_pev(ent, pev_gravity, grav);
	set_pev(ent, pev_owner, owner);
	set_pev(ent, pev_velocity, vVel);
	set_pev(ent, pev_avelocity, Float:{420.0, 260.0, 180.0});

	if (isBomb)
	{
		// Festive fiery crimson-orange Snow-Bomb (NO yellow lemon!)
		set_pev(ent, pev_renderfx, kRenderFxGlowShell);
		set_pev(ent, pev_renderamt, 36.0);
		set_pev(ent, pev_rendercolor, Float:{255.0, 88.0, 42.0});
	}
	else if (isCharged)
	{
		set_pev(ent, pev_renderfx, kRenderFxGlowShell);
		set_pev(ent, pev_renderamt, 24.0);
		set_pev(ent, pev_rendercolor, Float:{80.0, 225.0, 255.0});
	}

	set_pev(ent, pev_sequence, random_num(1, 2));
	set_pev(ent, pev_framerate, 1.5);
	set_pev(ent, pev_animtime, get_gametime());

	new ownerTeam = is_user_connected(owner) ? (_:cs_get_user_team(owner)) : 0;
	set_pev(ent, pev_iuser1, ownerTeam);
	set_pev(ent, pev_iuser2, isBomb ? 1 : (isTurret ? 2 : 0));
	set_pev(ent, pev_iuser3, get_pcvar_num(g_pCvarBounce) > 0 ? 1 : 0);
	set_pev(ent, pev_iuser4, isCharged);
	set_pev(ent, pev_fuser1, get_gametime() + 4.5);
	set_pev(ent, pev_nextthink, get_gametime() + 0.15);

	// Unmistakable glowing trail!
	message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
	write_byte(TE_BEAMFOLLOW);
	write_short(ent);
	write_short(g_sprBeam);
	write_byte(isBomb ? 10 : (isCharged ? 8 : 4));
	write_byte(isBomb ? 8 : (isCharged ? 6 : 3));
	if (isBomb)
	{
		write_byte(255); write_byte(92); write_byte(44); write_byte(240);
	}
	else if (isCharged)
	{
		write_byte(90); write_byte(230); write_byte(255); write_byte(230);
	}
	else
	{
		write_byte(225); write_byte(242); write_byte(255); write_byte(165);
	}
	message_end();

	return ent;
}

// -----------------------------------------------------------------------------
// Gadgets: Hot Cocoa [R], Fireworks Box [G], Snowman Turret [Q]
// -----------------------------------------------------------------------------
stock TryUseCocoa(id)
{
	new Float:now = get_gametime();
	if (g_bDrinking[id] || now < g_flNextCocoa[id])
		return;
	if (g_iCocoaCount[id] <= 0)
	{
		if (!is_user_bot(id))
			client_cmd(id, "spk weapons/c4_click");
		ShowPopupOne(id, "Нет какао! Возьми оранжевый подарок или встань у костра.", 255, 175, 110, 1.8);
		g_flNextCocoa[id] = now + 0.5;
		return;
	}
	g_flNextCocoa[id] = now + 1.15;
	StartDrinkCocoa(id);
}

stock StartDrinkCocoa(id)
{
	// Cancel any active LMB zoom cleanly
	if (g_bCharging[id])
	{
		g_bCharging[id] = false;
		g_bChargeNotified[id] = false;
		ResetPlayerFOV(id, true);
	}

	g_bDrinking[id] = true;
	g_bCocoaVmActive[id] = true;
	// Swap viewmodel straight to the hot cocoa mug so player VISIBLY drinks it on [R]!
	if (!is_user_bot(id))
	{
		set_pev(id, pev_viewmodel2, MDL_V_HOTDRINK);
		set_pev(id, pev_weaponmodel2, MDL_P_HOTDRINK);
		SendWeaponAnim(id, (g_iCocoaCount[id] == 1) ? ANIM_HD_DRINKLAST : ANIM_HD_DRINK);
	}
	emit_sound(id, CHAN_ITEM, SND_DRINK, 1.0, ATTN_NORM, 0, random_num(96, 104));

	remove_task(TASK_SB_DRINK_BASE + id);
	remove_task(TASK_SB_VM_RESTORE + id);
	set_task(0.65, "Task_FinishDrinkCocoa", TASK_SB_DRINK_BASE + id);
	set_task(0.95, "Task_RestoreSnowballVm", TASK_SB_VM_RESTORE + id);
}

public Task_RestoreSnowballVm(taskid)
{
	new id = taskid - TASK_SB_VM_RESTORE;
	if (!g_bModeActive || !is_user_alive(id))
		return;
	g_bCocoaVmActive[id] = false;
	if (get_user_weapon(id) == CSW_KNIFE)
	{
		ApplySnowballViewmodel(id);
		SendWeaponAnim(id, ANIM_SB_DEPLOY);
	}
}

public Task_FinishDrinkCocoa(taskid)
{
	new id = taskid - TASK_SB_DRINK_BASE;
	if (!g_bModeActive || !is_user_alive(id) || !g_bDrinking[id])
		return;

	g_bDrinking[id] = false;
	if (g_iCocoaCount[id] <= 0)
		return;

	g_iCocoaCount[id]--;
	new maxHp = (id == g_iSantaId && g_iActiveEvent == EVENT_SANTA) ? 250 : 100;
	set_user_health(id, min(get_user_health(id) + 50, maxHp));

	g_iFrostStacks[id] = 0;
	g_flSlowUntil[id] = 0.0;
	g_flFreezeUntil[id] = 0.0;
	g_flWarmBoostUntil[id] = get_gametime() + 4.5;
	UpdatePlayerGlow(id);
	UpdatePlayerMaxSpeed(id);
	SendScreenFade(id, 255, 175, 75, 95, 0.70);
	ShowPopupOne(id, "ГОРЯЧЕЕ КАКАО! +50 HP и скорость!", 255, 200, 110, 2.0);

	if (g_iCocoaCount[id] <= 0)
	{
		StripSpecificWeapon(id, "weapon_smokegrenade");
		if (get_user_weapon(id) == CSW_SMOKEGRENADE)
			engclient_cmd(id, "weapon_knife");
	}
}

stock TryPlaceFireworks(id)
{
	new Float:now = get_gametime();
	if (now < g_flNextFireworks[id])
		return;
	if (g_iFireworksCount[id] <= 0)
	{
		if (!is_user_bot(id))
			client_cmd(id, "spk weapons/c4_click");
		ShowPopupOne(id, "Нет салюта! Ищи розовый подарок или набей серию.", 255, 120, 195, 1.8);
		g_flNextFireworks[id] = now + 0.5;
		return;
	}
	g_flNextFireworks[id] = now + 0.85;
	PlaceFireworksBox(id);
}

stock PlaceFireworksBox(id)
{
	new Float:vPos[3];
	if (!FindFrontFloorPoint(id, 62.0, vPos))
		return;

	g_iFireworksCount[id]--;
	if (get_user_weapon(id) == CSW_HEGRENADE)
		SendWeaponAnim(id, ANIM_FW_DROP);
	emit_sound(id, CHAN_ITEM, SND_PUSH, 0.85, ATTN_NORM, 0, 105);

	CreateFireworksEntity(id, vPos, 5);
	ShowPopupOne(id, "САЛЮТ ЗАПУЩЕН! Отталкивает врагов!", 255, 130, 205, 1.8);

	if (g_iFireworksCount[id] <= 0)
	{
		StripSpecificWeapon(id, "weapon_hegrenade");
		if (get_user_weapon(id) == CSW_HEGRENADE)
			engclient_cmd(id, "weapon_knife");
	}
}

stock CreateFireworksEntity(owner, const Float:vPos[3], shots)
{
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
		return 0;

	new Float:vAngles[3];
	vAngles[1] = random_float(0.0, 360.0);

	set_pev(ent, pev_classname, CLS_FIREWORKS);
	engfunc(EngFunc_SetModel, ent, MDL_W_FIREWORKS);
	engfunc(EngFunc_SetSize, ent, Float:{-8.0, -8.0, 0.0}, Float:{8.0, 8.0, 14.0});
	engfunc(EngFunc_SetOrigin, ent, vPos);
	set_pev(ent, pev_angles, vAngles);
	set_pev(ent, pev_solid, SOLID_NOT);
	set_pev(ent, pev_movetype, MOVETYPE_TOSS);
	set_pev(ent, pev_owner, owner);
	set_pev(ent, pev_iuser1, shots);
	set_pev(ent, pev_nextthink, get_gametime() + 0.8);
	return ent;
}

stock TryPlaceSnowman(id)
{
	new Float:now = get_gametime();
	if (now < g_flNextSnowman[id])
		return;
	if (g_iSnowmanCharges[id] <= 0)
	{
		if (!is_user_bot(id))
			client_cmd(id, "spk weapons/c4_click");
		new Float:cd = (g_flNextAutoSnowman[id] > now) ? (g_flNextAutoSnowman[id] - now) : SNOWMAN_RECHARGE_SEC;
		new szSm[72];
		formatex(szSm, charsmax(szSm), "Снеговик перезаряжается: %.0fs (или голубой подарок)", cd);
		ShowPopupOne(id, szSm, 130, 225, 255, 1.8);
		g_flNextSnowman[id] = now + 0.5;
		return;
	}
	g_flNextSnowman[id] = now + 0.85;
	PlaceSnowman(id);
}

stock PlaceSnowman(id)
{
	new Float:vPos[3];
	if (!FindFrontFloorPoint(id, 72.0, vPos))
		return;

	RemovePlayerSnowman(id);

	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
		return;

	new Float:vAng[3];
	pev(id, pev_angles, vAng);
	vAng[0] = 0.0;
	vAng[2] = 0.0;

	set_pev(ent, pev_classname, CLS_SNOWMAN);
	engfunc(EngFunc_SetModel, ent, MDL_SNOWMAN);
	engfunc(EngFunc_SetSize, ent, Float:{-16.0, -16.0, 0.0}, Float:{16.0, 16.0, 62.0});
	engfunc(EngFunc_SetOrigin, ent, vPos);
	set_pev(ent, pev_angles, vAng);
	set_pev(ent, pev_solid, SOLID_BBOX);
	set_pev(ent, pev_movetype, MOVETYPE_TOSS);
	set_pev(ent, pev_owner, id);
	set_pev(ent, pev_iuser1, _:cs_get_user_team(id));
	set_pev(ent, pev_health, SNOWMAN_MAX_HP);
	set_pev(ent, pev_fuser1, get_gametime() + 75.0);
	set_pev(ent, pev_nextthink, get_gametime() + 1.0);
	set_pev(ent, pev_renderfx, kRenderFxGlowShell);
	set_pev(ent, pev_renderamt, 14.0);
	if (cs_get_user_team(id) == CS_TEAM_CT)
		set_pev(ent, pev_rendercolor, Float:{80.0, 195.0, 255.0});
	else
		set_pev(ent, pev_rendercolor, Float:{255.0, 110.0, 75.0});

	g_iActiveSnowmanEnt[id] = ent;
	g_iSnowmanCharges[id]--;
	g_flNextAutoSnowman[id] = get_gametime() + 25.0;

	if (get_user_weapon(id) == CSW_FLASHBANG)
		SendWeaponAnim(id, ANIM_SM_DROP);
	emit_sound(ent, CHAN_AUTO, SND_PICKUP, 0.9, ATTN_NORM, 0, 95);
	SpawnSnowBurst(vPos, 14);
	ShowPopupOne(id, "СНЕГОВИК-ТУРЕЛЬ ПОСТАВЛЕН!", 130, 230, 255, 1.8);

	if (g_iSnowmanCharges[id] <= 0)
	{
		StripSpecificWeapon(id, "weapon_flashbang");
		if (get_user_weapon(id) == CSW_FLASHBANG)
			engclient_cmd(id, "weapon_knife");
	}
}

stock RemovePlayerSnowman(id)
{
	new ent = g_iActiveSnowmanEnt[id];
	if (ent > 0 && pev_valid(ent) == 2)
	{
		new szCls[24];
		pev(ent, pev_classname, szCls, charsmax(szCls));
		if (equal(szCls, CLS_SNOWMAN))
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
	}
	g_iActiveSnowmanEnt[id] = 0;
}

stock bool:FindFrontFloorPoint(id, Float:dist, Float:vOut[3])
{
	new Float:vOrig[3], Float:vAng[3], Float:vFwd[3], Float:vTarget[3];
	pev(id, pev_origin, vOrig);
	pev(id, pev_v_angle, vAng);
	vAng[0] = 0.0;
	engfunc(EngFunc_MakeVectors, vAng);
	global_get(glb_v_forward, vFwd);

	vTarget[0] = vOrig[0] + vFwd[0] * dist;
	vTarget[1] = vOrig[1] + vFwd[1] * dist;
	vTarget[2] = vOrig[2] + 18.0;

	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, vOrig, vTarget, IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_vecEndPos, vTarget);
	free_tr2(tr);

	TraceToFloor(vTarget, vOut);
	vOut[2] += 1.0;
	return true;
}

// -----------------------------------------------------------------------------
// Campfires (1-2 cozy spots) & Beamed Holiday Gifts
// -----------------------------------------------------------------------------
stock SpawnCampfires()
{
	new count = min(g_iLandmarkCount, 2);
	for (new i = 0; i < count; i++)
	{
		// Place campfire slightly off-center of Hill circle so it stays cozy beside fights
		new Float:vPos[3];
		vPos[0] = g_vLandmarks[i][0] + 95.0;
		vPos[1] = g_vLandmarks[i][1] + 55.0;
		vPos[2] = g_vLandmarks[i][2] + 32.0;
		TraceToFloor(vPos, vPos);

		new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
		if (!pev_valid(ent))
			continue;

		set_pev(ent, pev_classname, CLS_CAMPFIRE);
		engfunc(EngFunc_SetModel, ent, MDL_CAMPFIRE);
		engfunc(EngFunc_SetSize, ent, Float:{-14.0, -14.0, 0.0}, Float:{14.0, 14.0, 18.0});
		engfunc(EngFunc_SetOrigin, ent, vPos);
		set_pev(ent, pev_solid, SOLID_NOT);
		set_pev(ent, pev_movetype, MOVETYPE_TOSS);
	}
}

public Task_CampfireTick()
{
	if (!g_bModeActive || get_pcvar_num(g_pCvarCampfires) <= 0)
		return;

	new Float:now = get_gametime();
	new maxp = get_maxplayers();
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", CLS_CAMPFIRE)) > 0)
	{
		if (pev_valid(ent) != 2)
			continue;
		new Float:vFire[3];
		pev(ent, pev_origin, vFire);

		SendDLight(vFire, 20, 255, 145, 45, 12, 5);

		new Float:vFlame[3];
		vFlame[0] = vFire[0] + random_float(-5.0, 5.0);
		vFlame[1] = vFire[1] + random_float(-5.0, 5.0);
		vFlame[2] = vFire[2] + 18.0;
		SendSprite(vFlame, g_sprFire, 6, 200);

		for (new i = 1; i <= maxp; i++)
		{
			if (!is_user_alive(i))
				continue;
			new Float:vP[3];
			pev(i, pev_origin, vP);
			if (vector_distance(vFire, vP) <= CAMPFIRE_RADIUS)
			{
				new maxHp = (i == g_iSantaId && g_iActiveEvent == EVENT_SANTA) ? 250 : 100;
				new hp = get_user_health(i);
				if (hp < maxHp)
					set_user_health(i, min(hp + CAMPFIRE_HEAL_AMT, maxHp));

				if (g_iFrostStacks[i] > 0 || now < g_flSlowUntil[i] || now < g_flFreezeUntil[i])
				{
					g_iFrostStacks[i] = 0;
					g_flSlowUntil[i] = 0.0;
					g_flFreezeUntil[i] = 0.0;
					UpdatePlayerGlow(i);
					UpdatePlayerMaxSpeed(i);
				}

				if (!is_user_bot(i) && g_iCocoaCount[i] < MAX_COCOA && now - g_flLastCampfireCocoa[i] >= 16.0)
				{
					g_flLastCampfireCocoa[i] = now;
					g_iCocoaCount[i]++;
					GiveSnowWeaponIfMissing(i, "weapon_smokegrenade", CSW_SMOKEGRENADE);
					emit_sound(i, CHAN_ITEM, SND_PICKUP, 0.7, ATTN_NORM, 0, 115);
					ShowPopupOne(i, "У КОСТРА: +1 Горячее какао! [R]", 255, 195, 100, 1.8);
				}
			}
		}
	}
}

stock SpawnRandomGift(bool:nearHill)
{
	new Float:vPos[3];
	if (nearHill && g_iLandmarkCount > 0)
	{
		new lm = (g_iHillIndex >= 0 && g_iHillIndex < g_iLandmarkCount) ? g_iHillIndex : 0;
		vPos[0] = g_vLandmarks[lm][0] + random_float(-160.0, 160.0);
		vPos[1] = g_vLandmarks[lm][1] + random_float(-160.0, 160.0);
		vPos[2] = g_vLandmarks[lm][2] + 32.0;
		TraceToFloor(vPos, vPos);
	}
	else if (g_iSpawnCount > 0)
	{
		new idx = random(g_iSpawnCount);
		TraceToFloor(g_vSpawns[idx], vPos);
	}
	else
	{
		return;
	}
	vPos[2] += 24.0;

	new type = random(4);
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
		return;

	set_pev(ent, pev_classname, CLS_GIFT);
	switch (type)
	{
		case GIFT_BOMB:
		{
			engfunc(EngFunc_SetModel, ent, MDL_W_SNOWBALL);
			set_pev(ent, pev_rendercolor, Float:{255.0, 88.0, 42.0});
		}
		case GIFT_COCOA:
		{
			engfunc(EngFunc_SetModel, ent, MDL_W_HOTDRINK);
			set_pev(ent, pev_rendercolor, Float:{255.0, 150.0, 55.0});
		}
		case GIFT_FIREWORKS:
		{
			engfunc(EngFunc_SetModel, ent, MDL_W_FIREWORKS);
			set_pev(ent, pev_rendercolor, Float:{255.0, 80.0, 175.0});
		}
		case GIFT_SNOWMAN:
		{
			engfunc(EngFunc_SetModel, ent, MDL_W_SNOWMAN);
			set_pev(ent, pev_rendercolor, Float:{100.0, 225.0, 255.0});
		}
	}

	engfunc(EngFunc_SetSize, ent, Float:{-20.0, -20.0, -20.0}, Float:{20.0, 20.0, 20.0});
	engfunc(EngFunc_SetOrigin, ent, vPos);
	set_pev(ent, pev_solid, SOLID_TRIGGER);
	set_pev(ent, pev_movetype, MOVETYPE_NOCLIP);
	set_pev(ent, pev_avelocity, Float:{0.0, 95.0, 0.0});
	set_pev(ent, pev_renderfx, kRenderFxGlowShell);
	set_pev(ent, pev_renderamt, 28.0);
	set_pev(ent, pev_iuser1, type);
	set_pev(ent, pev_fuser1, get_gametime() + 35.0);
	set_pev(ent, pev_nextthink, get_gametime() + 0.15);
}

// -----------------------------------------------------------------------------
// Entity Think & Touch Handlers
// -----------------------------------------------------------------------------
public Fwd_EntityThink(ent)
{
	if (!g_bModeActive || pev_valid(ent) != 2)
		return FMRES_IGNORED;

	new szCls[24];
	pev(ent, pev_classname, szCls, charsmax(szCls));
	new Float:now = get_gametime();

	if (equal(szCls, CLS_SNOWBALL))
	{
		new Float:expire;
		pev(ent, pev_fuser1, expire);
		if (now >= expire)
		{
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}
		set_pev(ent, pev_nextthink, now + 0.25);
		return FMRES_SUPERCEDE;
	}

	if (equal(szCls, CLS_GIFT))
	{
		new Float:expire;
		pev(ent, pev_fuser1, expire);
		if (now >= expire)
		{
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}
		new Float:vPos[3], Float:vTop[3];
		pev(ent, pev_origin, vPos);
		vTop[0] = vPos[0]; vTop[1] = vPos[1]; vTop[2] = vPos[2] + 135.0;

		new r = 255, g = 88, b = 42;
		switch (pev(ent, pev_iuser1))
		{
			case GIFT_BOMB:      { r = 255; g = 88;  b = 42;  }
			case GIFT_COCOA:     { r = 255; g = 150; b = 55;  }
			case GIFT_FIREWORKS: { r = 255; g = 80;  b = 175; }
			case GIFT_SNOWMAN:   { r = 100; g = 225; b = 255; }
		}
		// Bright vertical loot beam so players recognize gifts instantly from across the map!
		SendBeamPoints(vPos, vTop, g_sprBeam, 9, 8, r, g, b, 155);
		SendDLight(vPos, 11, r, g, b, 9, 4);
		set_pev(ent, pev_nextthink, now + 0.8);
		return FMRES_SUPERCEDE;
	}

	if (equal(szCls, CLS_SNOWMAN))
	{
		new Float:expire;
		pev(ent, pev_fuser1, expire);
		if (now >= expire)
		{
			new Float:vS[3];
			pev(ent, pev_origin, vS);
			SpawnSnowBurst(vS, 14);
			new own = pev(ent, pev_owner);
			if (own >= 1 && own <= 32 && g_iActiveSnowmanEnt[own] == ent)
				g_iActiveSnowmanEnt[own] = 0;
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}

		if (get_pcvar_num(g_pCvarTurrets) > 0)
		{
			new owner = pev(ent, pev_owner);
			if (owner >= 1 && owner <= 32 && is_user_connected(owner))
			{
				new target = FindClosestVisibleEnemy(ent, owner, 900.0);
				if (target > 0)
				{
					new Float:vS[3], Float:vT[3], Float:vDir[3], Float:vAng[3];
					pev(ent, pev_origin, vS);
					vS[2] += 44.0;
					pev(target, pev_origin, vT);
					vT[2] += 10.0;

					vDir[0] = vT[0] - vS[0];
					vDir[1] = vT[1] - vS[1];
					vDir[2] = vT[2] - vS[2];
					new Float:len = floatsqroot(vDir[0]*vDir[0] + vDir[1]*vDir[1] + vDir[2]*vDir[2]);
					if (len > 10.0)
					{
						vDir[0] /= len; vDir[1] /= len; vDir[2] = (vDir[2] / len) + (len / 1800.0) * 0.14;
						engfunc(EngFunc_VecToAngles, vDir, vAng);
						vAng[0] = 0.0; vAng[2] = 0.0;
						set_pev(ent, pev_angles, vAng);

						new Float:vLaunch[3];
						vLaunch[0] = vS[0] + vDir[0] * 24.0;
						vLaunch[1] = vS[1] + vDir[1] * 24.0;
						vLaunch[2] = vS[2];
						emit_sound(ent, CHAN_WEAPON, SND_THROW, 0.75, ATTN_NORM, 0, 125);
						SpawnSnowballCustom(owner, 980.0, 0, 0, vLaunch, vDir, true);
					}
				}
			}
		}
		set_pev(ent, pev_nextthink, now + 2.1);
		return FMRES_SUPERCEDE;
	}

	if (equal(szCls, CLS_FIREWORKS))
	{
		new shotsLeft = pev(ent, pev_iuser1);
		if (shotsLeft <= 0)
		{
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}
		new Float:vBox[3];
		pev(ent, pev_origin, vBox);
		new owner = pev(ent, pev_owner);
		LaunchFireworkBurst(owner, vBox);
		set_pev(ent, pev_iuser1, shotsLeft - 1);
		set_pev(ent, pev_nextthink, now + 0.45);
		return FMRES_SUPERCEDE;
	}

	return FMRES_IGNORED;
}

public Fwd_EntityTouch(ent, other)
{
	if (!g_bModeActive || pev_valid(ent) != 2)
		return FMRES_IGNORED;

	new szCls[24];
	pev(ent, pev_classname, szCls, charsmax(szCls));

	// Gift pickup (humans AND bots!)
	if (equal(szCls, CLS_GIFT))
	{
		if (other >= 1 && other <= 32 && is_user_alive(other))
		{
			new type = pev(ent, pev_iuser1);
			ApplyGiftPickup(other, type);
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		}
		return FMRES_SUPERCEDE;
	}

	if (!equal(szCls, CLS_SNOWBALL))
		return FMRES_IGNORED;

	new owner = pev(ent, pev_owner);
	if (other == owner)
		return FMRES_SUPERCEDE;

	new bool:isBomb    = (pev(ent, pev_iuser2) == 1);
	new bool:isCharged = (pev(ent, pev_iuser4) == 1);

	if (other > 0 && pev_valid(other) == 2)
	{
		new szOther[24];
		pev(other, pev_classname, szOther, charsmax(szOther));
		if (equal(szOther, CLS_SNOWBALL) || equal(szOther, CLS_GIFT) || equal(szOther, CLS_CAMPFIRE))
			return FMRES_SUPERCEDE;

		if (equal(szOther, CLS_SNOWMAN))
		{
			new Float:vHit[3];
			pev(ent, pev_origin, vHit);
			if (isBomb)
			{
				TriggerSnowBombBlast(ent, owner, vHit);
			}
			else
			{
				SpawnSnowBurst(vHit, 10);
				emit_sound(ent, CHAN_AUTO, SND_HIT_WORLD, 0.85, ATTN_NORM, 0, random_num(95, 112));
			}

			new sOwner = pev(other, pev_owner);
			if (owner != sOwner && AreHostile(owner, sOwner))
			{
				new Float:hp;
				pev(other, pev_health, hp);
				hp -= float(max(15, get_pcvar_num(g_pCvarDamage))) * (isBomb ? 2.0 : (isCharged ? 1.8 : 1.0));
				if (hp <= 0.0)
				{
					new Float:vS[3];
					pev(other, pev_origin, vS);
					SpawnSnowBurst(vS, 24);
					if (sOwner >= 1 && sOwner <= 32 && g_iActiveSnowmanEnt[sOwner] == other)
						g_iActiveSnowmanEnt[sOwner] = 0;
					set_pev(other, pev_flags, pev(other, pev_flags) | FL_KILLME);
					if (is_user_connected(owner) && !is_user_bot(owner))
						ShowPopupOne(owner, "Снеговик-турель разбит!", 160, 230, 255, 1.5);
				}
				else
				{
					set_pev(other, pev_health, hp);
				}
			}
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}
	}

	// Hit a player!
	if (other >= 1 && other <= 32 && is_user_alive(other))
	{
		new Float:vHit[3];
		pev(ent, pev_origin, vHit);

		if (isBomb)
		{
			TriggerSnowBombBlast(ent, owner, vHit);
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}

		if (g_bProtected[other] || (owner >= 1 && owner <= 32 && !AreHostile(owner, other)))
		{
			SpawnSnowBurst(vHit, 8);
			emit_sound(ent, CHAN_AUTO, SND_HIT_WORLD, 0.7, ATTN_NORM, 0, 105);
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
			return FMRES_SUPERCEDE;
		}

		HandleSnowballPlayerHit(ent, other, owner, vHit, false, isCharged);
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		return FMRES_SUPERCEDE;
	}

	// Explosive Snow-Bomb detonates IMMEDIATELY on world/wall impact with AoE ring!
	new Float:vOrigin[3];
	pev(ent, pev_origin, vOrigin);
	if (isBomb)
	{
		TriggerSnowBombBlast(ent, owner, vOrigin);
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		return FMRES_SUPERCEDE;
	}

	// Normal/charged snowball: optional 1 ricochet bounce
	new bouncesLeft = pev(ent, pev_iuser3);
	new Float:vVel[3];
	pev(ent, pev_velocity, vVel);
	if (bouncesLeft > 0)
	{
		new Float:vNext[3];
		vNext[0] = vOrigin[0] + vVel[0] * 0.04;
		vNext[1] = vOrigin[1] + vVel[1] * 0.04;
		vNext[2] = vOrigin[2] + vVel[2] * 0.04;

		new tr = create_tr2();
		engfunc(EngFunc_TraceLine, vOrigin, vNext, IGNORE_MONSTERS, ent, tr);
		new Float:flFrac, Float:vNorm[3];
		get_tr2(tr, TR_flFraction, flFrac);
		get_tr2(tr, TR_vecPlaneNormal, vNorm);
		free_tr2(tr);

		if (flFrac < 1.0 && (vNorm[0]*vNorm[0] + vNorm[1]*vNorm[1] + vNorm[2]*vNorm[2] > 0.5))
		{
			new Float:dot = vVel[0]*vNorm[0] + vVel[1]*vNorm[1] + vVel[2]*vNorm[2];
			vVel[0] = (vVel[0] - 2.0 * dot * vNorm[0]) * 0.78;
			vVel[1] = (vVel[1] - 2.0 * dot * vNorm[1]) * 0.78;
			vVel[2] = (vVel[2] - 2.0 * dot * vNorm[2]) * 0.78 + 30.0;
			set_pev(ent, pev_velocity, vVel);
			set_pev(ent, pev_iuser3, bouncesLeft - 1);
			SpawnSnowBurst(vOrigin, 6);
			emit_sound(ent, CHAN_AUTO, SND_HIT_WORLD, 0.55, ATTN_NORM, 0, random_num(108, 122));
			return FMRES_SUPERCEDE;
		}
	}

	SpawnSnowBurst(vOrigin, isCharged ? 16 : 10);
	emit_sound(ent, CHAN_AUTO, SND_HIT_WORLD, 0.75, ATTN_NORM, 0, random_num(92, 112));
	set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
	return FMRES_SUPERCEDE;
}

stock TriggerSnowBombBlast(proj, owner, const Float:vCenter[3])
{
	emit_sound(0, CHAN_AUTO, SND_FW_EXPLODE, 0.95, ATTN_NORM, 0, random_num(95, 118));

	// Unmistakable festive burst explosion sprite right at impact!
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vCenter, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, vCenter[0]);
	engfunc(EngFunc_WriteCoord, vCenter[1]);
	engfunc(EngFunc_WriteCoord, vCenter[2] + 8.0);
	write_short(g_sprFirework);
	write_byte(20);
	write_byte(18);
	write_byte(TE_EXPLFLAG_NODLIGHTS | TE_EXPLFLAG_NOSOUND | TE_EXPLFLAG_NOPARTICLES);
	message_end();

	SendBeamCylinder(vCenter, BOMB_SPLASH_RADIUS, g_sprBeam, 7, 28, 255, 105, 45, 240);
	SendDLight(vCenter, 32, 255, 115, 45, 10, 26);
	SpawnSnowBurst(vCenter, 24, true);

	if (owner >= 1 && owner <= 32 && is_user_connected(owner) && !is_user_bot(owner))
		SendScreenShake(owner, 4, 1, 5);

	new Float:baseDmg = float(clamp(get_pcvar_num(g_pCvarDamage), 15, 100));
	if (get_pcvar_num(g_pCvarOneshot) > 0)
		baseDmg = 200.0;

	new hits = 0;
	new maxp = get_maxplayers();
	new Float:now = get_gametime();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || i == owner || g_bProtected[i])
			continue;
		if (owner >= 1 && owner <= 32 && !AreHostile(owner, i))
			continue;
		new Float:vP[3];
		pev(i, pev_origin, vP);
		new Float:dist = vector_distance(vCenter, vP);
		if (dist <= BOMB_SPLASH_RADIUS)
		{
			hits++;
			new Float:falloff = 1.0 - (dist / (BOMB_SPLASH_RADIUS * 1.35));
			new Float:dmg = (get_pcvar_num(g_pCvarOneshot) > 0) ? 200.0 : floatmax(22.0, baseDmg * 1.65 * falloff);

			// Send enemies flying!
			new Float:vPush[3];
			vPush[0] = (vP[0] - vCenter[0]) * 2.4;
			vPush[1] = (vP[1] - vCenter[1]) * 2.4;
			vPush[2] = 260.0;
			set_pev(i, pev_velocity, vPush);

			SendScreenFade(i, 255, 235, 65, 145, 0.9);
			SendScreenShake(i, 8, 1, 5);

			if (get_pcvar_num(g_pCvarFrost) > 0)
			{
				g_flSlowUntil[i] = now + 2.4;
				UpdatePlayerGlow(i);
				UpdatePlayerMaxSpeed(i);
			}

			g_bAllowSnowDamage = true;
			if (owner >= 1 && owner <= 32 && is_user_connected(owner))
				ExecuteHamB(Ham_TakeDamage, i, proj, owner, dmg, DMG_SNOW_HIT);
			else
				ExecuteHamB(Ham_TakeDamage, i, proj, i, dmg, DMG_SNOW_HIT);
			g_bAllowSnowDamage = false;
		}
	}

	if (hits > 0 && owner >= 1 && owner <= 32 && is_user_connected(owner) && !is_user_bot(owner))
	{
		client_cmd(owner, "spk %s", SND_HEADSHOT);
		new szMsg[64];
		formatex(szMsg, charsmax(szMsg), "БОМБА! ЗАДЕТО ВРАГОВ: %d!", hits);
		ShowPopupOne(owner, szMsg, 255, 235, 65, 1.8);
	}
}

stock HandleSnowballPlayerHit(proj, victim, attacker, const Float:vHit[3], bool:isBomb, bool:isCharged)
{
	new Float:vVictim[3];
	pev(victim, pev_origin, vVictim);
	new bool:bDuck = (pev(victim, pev_flags) & FL_DUCKING) != 0;
	new Float:headZ = vVictim[2] + (bDuck ? 10.0 : 20.0);
	new bool:bHeadshot = (floatabs(vHit[2] - headZ) <= 14.0);

	new Float:flDmg = float(clamp(get_pcvar_num(g_pCvarDamage), 15, 100));
	if (get_pcvar_num(g_pCvarOneshot) > 0)
	{
		flDmg = 200.0;
	}
	else
	{
		if (isBomb)    flDmg *= 1.6;
		if (isCharged) flDmg *= 1.8; // 35 -> 63 HP!
		if (bHeadshot) flDmg *= 1.8; // Charged HS = 113 HP instant KO!
	}

	// Strong knockback for charged ice shots!
	new Float:vVel[3], Float:vPushed[3];
	pev(proj, pev_velocity, vVel);
	new Float:vLen = floatsqroot(vVel[0]*vVel[0] + vVel[1]*vVel[1]);
	if (vLen > 1.0)
	{
		new Float:kb = isCharged ? 310.0 : 140.0;
		pev(victim, pev_velocity, vPushed);
		vPushed[0] += (vVel[0] / vLen) * kb;
		vPushed[1] += (vVel[1] / vLen) * kb;
		vPushed[2] = floatmax(vPushed[2], isCharged ? 200.0 : 105.0);
		set_pev(victim, pev_velocity, vPushed);
	}

	SpawnSnowBurst(vHit, isCharged ? 20 : 12, isBomb);
	emit_sound(victim, CHAN_AUTO, random(2) ? SND_HIT_HUMAN1 : SND_HIT_HUMAN2, 1.0, ATTN_NORM, 0, bHeadshot ? 118 : random_num(92, 106));

	if (bHeadshot)
	{
		SendScreenFade(victim, 240, 250, 255, 195, 1.25);
		SendScreenShake(victim, 9, 1, 6);
	}
	else if (isCharged)
	{
		SendScreenFade(victim, 130, 225, 255, 140, 0.80);
		SendScreenShake(victim, 6, 1, 5);
	}
	else
	{
		SendScreenFade(victim, 190, 232, 255, 80, 0.45);
		SendScreenShake(victim, 3, 1, 3);
	}

	// Frost chill & 3-hit freeze!
	new Float:now = get_gametime();
	if (get_pcvar_num(g_pCvarFrost) > 0)
	{
		g_iFrostStacks[victim]++;
		g_flFrostExpire[victim] = now + 5.0;
		g_flSlowUntil[victim] = now + (isCharged ? 2.2 : 1.3);
		if (g_iFrostStacks[victim] >= 3)
		{
			g_iFrostStacks[victim] = 0;
			g_flFreezeUntil[victim] = now + 1.2;
			if (!is_user_bot(victim))
				ShowPopupOne(victim, "ЗАМОРОЗЕН! Жми [R] (какао)!", 100, 220, 255, 1.5);
		}
		UpdatePlayerGlow(victim);
		UpdatePlayerMaxSpeed(victim);
	}

	// Crisp damage feedback!
	if (attacker >= 1 && attacker <= 32 && is_user_connected(attacker) && !is_user_bot(attacker))
	{
		g_iCombo[attacker]++;
		g_flComboExpire[attacker] = now + 4.5;
		client_cmd(attacker, "spk %s", SND_HEADSHOT);

		new szMsg[64];
		new iDmg = floatround(flDmg);
		if (bHeadshot && isCharged)
			formatex(szMsg, charsmax(szMsg), "ЛЕДЯНОЙ ХЕДШОТ! -%d HP", iDmg);
		else if (bHeadshot)
			formatex(szMsg, charsmax(szMsg), "В ГОЛОВУ! -%d HP", iDmg);
		else if (isCharged)
			formatex(szMsg, charsmax(szMsg), "ЛЕДЯНОЙ ВЫСТРЕЛ! -%d HP", iDmg);
		else if (g_iCombo[attacker] >= 3)
			formatex(szMsg, charsmax(szMsg), "КОМБО x%d! -%d HP", g_iCombo[attacker], iDmg);
		else
			formatex(szMsg, charsmax(szMsg), "-%d HP", iDmg);
		ShowPopupOne(attacker, szMsg, isCharged ? 120 : 215, isCharged ? 235 : 248, 255, 1.3);
	}

	g_bAllowSnowDamage = true;
	if (attacker >= 1 && attacker <= 32 && is_user_connected(attacker))
		ExecuteHamB(Ham_TakeDamage, victim, proj, attacker, flDmg, DMG_SNOW_HIT);
	else
		ExecuteHamB(Ham_TakeDamage, victim, proj, victim, flDmg, DMG_SNOW_HIT);
	g_bAllowSnowDamage = false;
}

stock ApplyGiftPickup(id, type)
{
	emit_sound(id, CHAN_ITEM, SND_PICKUP, 1.0, ATTN_NORM, 0, 108);
	switch (type)
	{
		case GIFT_BOMB:
		{
			g_iBombCharges[id] = min(g_iBombCharges[id] + 2, MAX_BOMBS);
			if (g_iBombCharges[id] >= START_BOMBS) g_flNextBombRegen[id] = 0.0;
			if (!is_user_bot(id))
				ShowPopupOne(id, "ПОДАРОК: +2 Взрывные снежные бомбы! [ПКМ]", 255, 125, 70, 2.2);
		}
		case GIFT_COCOA:
		{
			g_iCocoaCount[id] = min(g_iCocoaCount[id] + 1, MAX_COCOA);
			GiveSnowWeaponIfMissing(id, "weapon_smokegrenade", CSW_SMOKEGRENADE);
			if (!is_user_bot(id))
				ShowPopupOne(id, "ПОДАРОК: Горячее какао (+50 HP)! [R]", 255, 175, 95, 2.2);
		}
		case GIFT_FIREWORKS:
		{
			g_iFireworksCount[id] = min(g_iFireworksCount[id] + 1, MAX_FIREWORKS);
			GiveSnowWeaponIfMissing(id, "weapon_hegrenade", CSW_HEGRENADE);
			if (!is_user_bot(id))
				ShowPopupOne(id, "ПОДАРОК: Коробка салюта! [G]", 255, 110, 195, 2.2);
		}
		case GIFT_SNOWMAN:
		{
			g_iSnowmanCharges[id] = min(g_iSnowmanCharges[id] + 1, MAX_SNOWMEN);
			GiveSnowWeaponIfMissing(id, "weapon_flashbang", CSW_FLASHBANG);
			if (!is_user_bot(id))
				ShowPopupOne(id, "ПОДАРОК: Снеговик-турель! [Q]", 120, 230, 255, 2.2);
		}
	}
}

// -----------------------------------------------------------------------------
// Fireworks Visual Show & Mini-Events
// -----------------------------------------------------------------------------
stock LaunchFireworkBurst(owner, const Float:vBox[3])
{
	new Float:vBurst[3];
	vBurst[0] = vBox[0] + random_float(-90.0, 90.0);
	vBurst[1] = vBox[1] + random_float(-90.0, 90.0);
	vBurst[2] = vBox[2] + random_float(170.0, 270.0);

	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, vBox, vBurst, IGNORE_MONSTERS, 0, tr);
	get_tr2(tr, TR_vecEndPos, vBurst);
	free_tr2(tr);
	vBurst[2] -= 18.0;

	emit_sound(0, CHAN_AUTO, SND_FW_WHISTLE, 0.45, ATTN_NORM, 0, random_num(95, 112));
	emit_sound(0, CHAN_AUTO, SND_FW_EXPLODE, 0.72, ATTN_NORM, 0, random_num(90, 115));

	SendBeamPoints(vBox, vBurst, g_sprBeam, 4, 12, 255, 210, 110, 220);

	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vBurst, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, vBurst[0]);
	engfunc(EngFunc_WriteCoord, vBurst[1]);
	engfunc(EngFunc_WriteCoord, vBurst[2]);
	write_short(g_sprFirework);
	write_byte(24);
	write_byte(15);
	write_byte(TE_EXPLFLAG_NODLIGHTS | TE_EXPLFLAG_NOSOUND | TE_EXPLFLAG_NOPARTICLES);
	message_end();

	new r = 255, g = 90, b = 120;
	switch (random(4))
	{
		case 0: { r = 255; g = 80;  b = 110; }
		case 1: { r = 80;  g = 215; b = 255; }
		case 2: { r = 255; g = 220; b = 75;  }
		case 3: { r = 135; g = 255; b = 130; }
	}
	SendDLight(vBurst, 34, r, g, b, 10, 28);
	SpawnSnowBurst(vBurst, 16, false);

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || i == owner || g_bProtected[i])
			continue;
		if (owner >= 1 && owner <= 32 && !AreHostile(owner, i))
			continue;
		new Float:vP[3];
		pev(i, pev_origin, vP);
		if (vector_distance(vBox, vP) <= 170.0)
		{
			new Float:vPush[3];
			vPush[0] = (vP[0] - vBox[0]) * 1.7;
			vPush[1] = (vP[1] - vBox[1]) * 1.7;
			vPush[2] = 240.0;
			set_pev(i, pev_velocity, vPush);
			if (owner >= 1 && owner <= 32 && is_user_connected(owner))
			{
				g_bAllowSnowDamage = true;
				ExecuteHamB(Ham_TakeDamage, i, owner, owner, 20.0, DMG_BLAST);
				g_bAllowSnowDamage = false;
			}
		}
	}
}

stock TriggerFireworkShow(bool:isBig = false)
{
	new count = min(g_iLandmarkCount, isBig ? 4 : 2);
	for (new i = 0; i < count; i++)
		CreateFireworksEntity(0, g_vLandmarks[i], isBig ? 5 : 3);
}

stock StartRandomMiniEvent()
{
	new ev = random_num(1, 5);
	g_iActiveEvent = ev;
	g_flEventEndTime = get_gametime() + ((ev == EVENT_SANTA) ? 22.0 : 16.0);

	switch (ev)
	{
		case EVENT_BLIZZARD:
		{
			ShowPopupAll("СОБЫТИЕ: БУРАН!^nСверхбыстрые снежки с плоской траекторией!", 130, 230, 255, 3.8);
			client_print(0, print_chat, "[СНЕЖКИ] БУРАН — сверхбыстрые снежки!");
		}
		case EVENT_GIFT_RAIN:
		{
			for (new i = 0; i < 5; i++)
				SpawnRandomGift(i < 3);
			ShowPopupAll("СОБЫТИЕ: ДОЖДЬ ПОДАРКОВ!^nБегите к светящимся лучам!", 255, 220, 85, 3.8);
			client_print(0, print_chat, "[СНЕЖКИ] ДОЖДЬ ПОДАРКОВ — 5 подарков со столбами света упали на карту!");
		}
		case EVENT_BOMB_FEVER:
		{
			ShowPopupAll("СОБЫТИЕ: БЕЗУМИЕ БОМБ!^nБесконечные взрывные снежки на [ПКМ]!", 255, 235, 65, 3.8);
			client_print(0, print_chat, "[СНЕЖКИ] БЕЗУМИЕ БОМБ — жмите [ПКМ], чтобы закидывать всех взрывными снежками!");
		}
		case EVENT_FIREWORK_SHOW:
		{
			TriggerFireworkShow(true);
			ShowPopupAll("СОБЫТИЕ: БОЛЬШОЙ САЛЮТ!^nС Новым Годом!", 255, 130, 195, 3.8);
			client_print(0, print_chat, "[СНЕЖКИ] БОЛЬШОЙ САЛЮТ над картой!");
		}
		case EVENT_SANTA:
		{
			new alive[32], cnt = 0, maxp = get_maxplayers();
			for (new i = 1; i <= maxp; i++)
				if (is_user_alive(i))
					alive[cnt++] = i;
			if (cnt > 0)
			{
				g_iSantaId = alive[random(cnt)];
				set_user_health(g_iSantaId, 250);
				UpdatePlayerGlow(g_iSantaId);
				UpdatePlayerMaxSpeed(g_iSantaId);
				new szName[32], szMsg[96];
				get_user_name(g_iSantaId, szName, charsmax(szName));
				formatex(szMsg, charsmax(szMsg), "ГЛАВНЫЙ САНТА: %s!^n250 HP и бесконечные бомбы • Награда: +5 очков!", szName);
				ShowPopupAll(szMsg, 255, 220, 60, 4.0);
				client_print(0, print_chat, "[СНЕЖКИ] %s стал ГЛАВНЫМ САНТОЙ (250 HP, золотая аура, бесконечные бомбы)! За него +5 очков!", szName);
			}
		}
	}
	client_cmd(0, "spk %s", SND_PICKUP);
}

stock PlayJingleAll()
{
	client_cmd(0, "spk %s", SND_JINGLE);
}

// -----------------------------------------------------------------------------
// Bot Snowball AI (active movement fallback + Hill chasing + real throws!)
// -----------------------------------------------------------------------------
public Task_BotSnowAI()
{
	if (!g_bModeActive || g_bRoundPause || IsEndScreenActive())
		return;

	new Float:now = get_gametime();
	new maxp = get_maxplayers();

	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_alive(id) || !is_user_bot(id))
			continue;

		new Float:vPos[3];
		pev(id, pev_origin, vPos);

		// Stuck / missing-graph active movement helper (so bots ALWAYS play on ANY map!)
		if (vector_distance(vPos, g_vBotLastPos[id]) > 28.0)
		{
			g_vBotLastPos[id] = vPos;
			g_flBotLastMoveTime[id] = now;
		}
		else if (now - g_flBotLastMoveTime[id] >= 2.2)
		{
			g_flBotLastMoveTime[id] = now;
			new Float:vGoal[3];
			new enemy = FindClosestEnemyAny(id);
			if (IsHillEnabled() && random(2) == 0)
			{
				vGoal = g_vLandmarks[g_iHillIndex];
			}
			else if (enemy > 0)
			{
				pev(enemy, pev_origin, vGoal);
			}
			else if (g_iLandmarkCount > 0)
			{
				vGoal = g_vLandmarks[random(g_iLandmarkCount)];
			}
			else
			{
				vGoal[0] = vPos[0] + random_float(-200.0, 200.0);
				vGoal[1] = vPos[1] + random_float(-200.0, 200.0);
				vGoal[2] = vPos[2];
			}

			new Float:vDir[3];
			vDir[0] = vGoal[0] - vPos[0];
			vDir[1] = vGoal[1] - vPos[1];
			vDir[2] = 0.0;
			new Float:len = floatsqroot(vDir[0]*vDir[0] + vDir[1]*vDir[1]);
			if (len > 10.0)
			{
				new Float:vPush[3];
				vPush[0] = (vDir[0] / len) * 235.0 + random_float(-55.0, 55.0);
				vPush[1] = (vDir[1] / len) * 235.0 + random_float(-55.0, 55.0);
				vPush[2] = (pev(id, pev_flags) & FL_ONGROUND) ? 210.0 : 40.0;
				set_pev(id, pev_velocity, vPush);
			}
		}

		// Keep bots grounded with normal gravity (no blizzard mega-jump spam)

		if (now < g_flBotNextThrow[id] || now < g_flFreezeUntil[id])
			continue;

		new target = FindClosestVisibleEnemy(id, id, 1250.0);
		if (target <= 0)
		{
			g_flBotNextThrow[id] = now + 0.30;
			continue;
		}

		new Float:vEye[3], Float:vOff[3], Float:vT[3], Float:vDir[3], Float:vAng[3];
		pev(id, pev_origin, vEye);
		pev(id, pev_view_ofs, vOff);
		vEye[0] += vOff[0]; vEye[1] += vOff[1]; vEye[2] += vOff[2] - 4.0;
		pev(target, pev_origin, vT);
		vT[2] += 12.0;

		new Float:dist = vector_distance(vEye, vT);
		vDir[0] = vT[0] - vEye[0];
		vDir[1] = vT[1] - vEye[1];
		vDir[2] = vT[2] - vEye[2];

		if (dist > 20.0)
		{
			new isBomb = (g_iActiveEvent == EVENT_BOMB_FEVER || (g_iActiveEvent == EVENT_SANTA && id == g_iSantaId) || random(10) == 0) ? 1 : 0;
			new isCharged = (!isBomb && random(4) == 0) ? 1 : 0;

			vDir[0] /= dist;
			vDir[1] /= dist;
			vDir[2] = (vDir[2] / dist) + (isCharged ? 0.02 : (dist / 1350.0) * 0.13);

			// Friendly human-like aim spread
			vDir[0] += random_float(-0.06, 0.06);
			vDir[1] += random_float(-0.06, 0.06);
			vDir[2] += random_float(-0.02, 0.04);

			engfunc(EngFunc_VecToAngles, vDir, vAng);
			set_pev(id, pev_angles, vAng);
			set_pev(id, pev_v_angle, vAng);

			new Float:vLaunch[3];
			vLaunch[0] = vEye[0] + vDir[0] * 20.0;
			vLaunch[1] = vEye[1] + vDir[1] * 20.0;
			vLaunch[2] = vEye[2];

			new Float:spd = isCharged ? 1600.0 : (940.0 + floatmin(dist * 0.25, 240.0));
			emit_sound(id, CHAN_WEAPON, SND_THROW, 0.72, ATTN_NORM, 0, isCharged ? 82 : random_num(92, 110));
			SpawnSnowballCustom(id, spd, isBomb, isCharged, vLaunch, vDir, true);

			g_flBotNextThrow[id] = now + random_float(0.95, 1.85);
		}
	}
}

stock FindClosestEnemyAny(id)
{
	new Float:vSrc[3];
	pev(id, pev_origin, vSrc);
	new best = 0, Float:bestDist = 99999.0;
	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || i == id || !AreHostile(id, i))
			continue;
		new Float:vD[3];
		pev(i, pev_origin, vD);
		new Float:d = vector_distance(vSrc, vD);
		if (d < bestDist)
		{
			bestDist = d;
			best = i;
		}
	}
	return best;
}

stock FindClosestVisibleEnemy(sourceEnt, ownerId, Float:maxRange)
{
	new Float:vSrc[3], Float:vOff[3];
	pev(sourceEnt, pev_origin, vSrc);
	if (sourceEnt >= 1 && sourceEnt <= 32)
	{
		pev(sourceEnt, pev_view_ofs, vOff);
		vSrc[2] += vOff[2];
	}
	else
	{
		vSrc[2] += 44.0;
	}

	new best = 0;
	new Float:bestDist = maxRange;
	new maxp = get_maxplayers();
	new tr = create_tr2();

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || i == ownerId || g_bProtected[i])
			continue;
		if (!AreHostile(ownerId, i))
			continue;

		new Float:vDst[3];
		pev(i, pev_origin, vDst);
		vDst[2] += 14.0;
		new Float:d = vector_distance(vSrc, vDst);
		if (d >= bestDist)
			continue;

		engfunc(EngFunc_TraceLine, vSrc, vDst, IGNORE_MONSTERS, sourceEnt, tr);
		new Float:flFrac;
		get_tr2(tr, TR_flFraction, flFrac);
		if (flFrac >= 0.96)
		{
			bestDist = d;
			best = i;
		}
	}

	free_tr2(tr);
	return best;
}

// -----------------------------------------------------------------------------
// HUD Display (Crystal-clear objective, hotkeys, charge gauge & gift hints!)
// -----------------------------------------------------------------------------
public Task_HudUpdate()
{
	if (!g_bModeActive || IsEndScreenActive())
		return;

	new Float:now = get_gametime();
	new maxp = get_maxplayers();
	new bool:bFFA = IsFFA();
	new bool:bHill = IsHillEnabled();

	new leaderFrags = 0;
	if (bFFA)
	{
		for (new i = 1; i <= maxp; i++)
			if (is_user_connected(i) && g_iFrags[i] > leaderFrags)
				leaderFrags = g_iFrags[i];
	}

	new szEvent[64];
	if (g_iActiveEvent != EVENT_NONE)
	{
		new left = max(0, floatround(g_flEventEndTime - now, floatround_ceil));
		switch (g_iActiveEvent)
		{
			case EVENT_BLIZZARD:      formatex(szEvent, charsmax(szEvent), "  |  БУРАН (%ds)", left);
			case EVENT_GIFT_RAIN:     formatex(szEvent, charsmax(szEvent), "  |  ПОДАРКИ (%ds)", left);
			case EVENT_BOMB_FEVER:    formatex(szEvent, charsmax(szEvent), "  |  БОМБЫ (%ds)", left);
			case EVENT_FIREWORK_SHOW: formatex(szEvent, charsmax(szEvent), "  |  САЛЮТ (%ds)", left);
			case EVENT_SANTA:         formatex(szEvent, charsmax(szEvent), "  |  САНТА (%ds)", left);
		}
	}
	else
	{
		szEvent[0] = 0;
	}

	new szHillState[64];
	if (bHill && g_iHillIndex >= 0 && g_iHillIndex < g_iLandmarkCount)
	{
		new szOwn[16];
		switch (g_iHillOwner)
		{
			case 1:  copy(szOwn, charsmax(szOwn), "T");
			case 2:  copy(szOwn, charsmax(szOwn), "CT");
			case 3:  copy(szOwn, charsmax(szOwn), "СПОР");
			default: copy(szOwn, charsmax(szOwn), "СВОБОДНА");
		}
		formatex(szHillState, charsmax(szHillState), "  •  ТОЧКА: %s (%s)", g_szLandmarkNames[g_iHillIndex], szOwn);
	}
	else
	{
		szHillState[0] = 0;
	}

	// Stream compact real-time state to valorant_hud.dll (CS2/Valorant-style ImGui HUD + 3D markers!)
	SendSnowHudPacket(true);

	// Legacy GoldSrc ASCII HUD only if explicitly enabled via snow_legacy_hud 1
	if (get_pcvar_num(g_pCvarLegacyHud) <= 0)
		return;

	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
			continue;

		// Top objective/score bar
		set_hudmessage(175, 232, 255, -1.0, 0.032, 0, 0.0, 0.25, 0.0, 0.0, -1);
		if (bFFA)
			ShowSyncHudMsg(id, g_syncHudTop, "[ СНЕЖКИ FFA ]  Попадания: %d • Лидер: %d%s", g_iFrags[id], leaderFrags, szEvent);
		else if (bHill)
			ShowSyncHudMsg(id, g_syncHudTop, "[ ЦАРЬ ЁЛКИ ]  CT %d : %d T  (до %d)%s%s", g_iScoreCT, g_iScoreT, HILL_SCORE_LIMIT, szHillState, szEvent);
		else
			ShowSyncHudMsg(id, g_syncHudTop, "[ СНЕЖКИ ]  CT %d : %d T%s", g_iScoreCT, g_iScoreT, szEvent);

		if (!is_user_alive(id))
			continue;

		// Proximity hint for nearby Gifts / Campfires / Hill so NOTHING is confusing!
		if (now - g_flLastHintTime[id] >= 0.25)
		{
			g_flLastHintTime[id] = now;
			ShowProximityHint(id);
		}

		// Bottom compact hotkey bar + charge gauge
		new szRmb[40];
		if (g_iActiveEvent == EVENT_BOMB_FEVER || (g_iActiveEvent == EVENT_SANTA && id == g_iSantaId))
			formatex(szRmb, charsmax(szRmb), "БОМБА: БЕЗЛИМИТ");
		else if (get_pcvar_num(g_pCvarRmbMode) == 0)
		{
			if (g_iBombCharges[id] > 0)
				formatex(szRmb, charsmax(szRmb), "БОМБА x%d", g_iBombCharges[id]);
			else if (now < g_flNextRmb[id])
				formatex(szRmb, charsmax(szRmb), "БОМБА %.1fs", g_flNextRmb[id] - now);
			else
				formatex(szRmb, charsmax(szRmb), "БОМБА ГОТОВА");
		}
		else
		{
			if (now < g_flNextRmb[id])
				formatex(szRmb, charsmax(szRmb), "ЗАЛП %.1fs", g_flNextRmb[id] - now);
			else
				formatex(szRmb, charsmax(szRmb), "ЗАЛП x3");
		}

		if (g_bCharging[id])
		{
			new Float:held = now - g_flChargeStart[id];
			new Float:frac = floatmin(floatmax((held - 0.10) / 0.65, 0.0), 1.0);
			new pct = clamp(floatround(frac * 10.0), 1, 10);
			new szBar[16];
			for (new b = 0; b < 10; b++)
				szBar[b] = (b < pct) ? '|' : '.';
			szBar[10] = 0;
			new bool:full = (frac >= 0.90);
			set_hudmessage(full ? 95 : 255, full ? 245 : 225, full ? 255 : 100, -1.0, 0.72, 0, 0.0, 0.25, 0.0, 0.0, -1);
			ShowSyncHudMsg(id, g_syncHudBot, "%s [%s]^n[ПКМ] %s  •  [R] Какао:%d  [G] Салют:%d  [Q] Снеговик:%d",
				full ? "ЛЕДЯНОЙ ВЫСТРЕЛ ГОТОВ!" : "ЗАРЯДКА БРОСКА", szBar, szRmb,
				g_iCocoaCount[id], g_iFireworksCount[id], g_iSnowmanCharges[id]);
		}
		else
		{
			set_hudmessage(215, 242, 255, -1.0, 0.80, 0, 0.0, 0.25, 0.0, 0.0, -1);
			ShowSyncHudMsg(id, g_syncHudBot, "[ЛКМ] Бросок/Заряд   [ПКМ] %s   [R] Какао:%d   [G] Салют:%d   [Q] Снеговик:%d",
				szRmb, g_iCocoaCount[id], g_iFireworksCount[id], g_iSnowmanCharges[id]);
		}
	}
}

stock SendSnowHudPacket(bool:active)
{
	new maxp = get_maxplayers();
	new Float:now = get_gametime();

	if (!active)
	{
		for (new id = 1; id <= maxp; id++)
		{
			if (!is_user_connected(id) || is_user_bot(id))
				continue;
			SendDirectorMsg(id, "SNOW:0");
		}
		return;
	}

	new bFFA = IsFFA() ? 1 : 0;
	new bHill = IsHillEnabled() ? 1 : 0;
	new szZone[24];
	new hx = 0, hy = 0, hz = 0;
	new rotSec = 0;
	if (bHill && g_iHillIndex >= 0 && g_iHillIndex < g_iLandmarkCount)
	{
		copy(szZone, charsmax(szZone), g_szLandmarkNames[g_iHillIndex]);
		hx = floatround(g_vLandmarks[g_iHillIndex][0]);
		hy = floatround(g_vLandmarks[g_iHillIndex][1]);
		hz = floatround(g_vLandmarks[g_iHillIndex][2]);
		rotSec = max(0, floatround(g_flNextHillMove - now, floatround_ceil));
	}
	else
	{
		szZone[0] = '-';
		szZone[1] = 0;
	}

	new capPct = clamp(floatround(g_flCapturePct), -100, 100);
	new evtLeft = (g_iActiveEvent != EVENT_NONE) ? max(0, floatround(g_flEventEndTime - now, floatround_ceil)) : 0;

	// Cache active gift positions once per tick
	new giftType[MAX_ACTIVE_GIFTS], Float:giftPos[MAX_ACTIVE_GIFTS][3], giftTotal = 0;
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", CLS_GIFT)) > 0 && giftTotal < MAX_ACTIVE_GIFTS)
	{
		if (pev_valid(ent) != 2) continue;
		giftType[giftTotal] = pev(ent, pev_iuser1);
		pev(ent, pev_origin, giftPos[giftTotal]);
		giftTotal++;
	}

	for (new id = 1; id <= maxp; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
			continue;

		new infBomb = (g_iActiveEvent == EVENT_BOMB_FEVER || (g_iActiveEvent == EVENT_SANTA && id == g_iSantaId)) ? 1 : 0;
		new isSanta = (g_iActiveEvent == EVENT_SANTA && id == g_iSantaId) ? 1 : 0;
		new inZone = g_bPlayerInZone[id] ? 1 : 0;
		new bombCd10 = 0;
		if (!infBomb && g_iBombCharges[id] < START_BOMBS && g_flNextBombRegen[id] > now)
			bombCd10 = clamp(floatround((g_flNextBombRegen[id] - now) * 10.0), 1, 999);
		new smCd10 = 0;
		if (g_iSnowmanCharges[id] <= 0 && g_flNextAutoSnowman[id] > now)
			smCd10 = clamp(floatround((g_flNextAutoSnowman[id] - now) * 10.0), 1, 999);
		new chgPct = 0;
		if (g_bCharging[id])
		{
			new Float:held = now - g_flChargeStart[id];
			chgPct = clamp(floatround(floatmin(floatmax((held - 0.10) / 0.65, 0.0), 1.0) * 100.0), 1, 100);
		}

		// Pick up to 4 nearest gifts within 1100u for floating 3D markers
		new Float:vP[3];
		pev(id, pev_origin, vP);
		new chosen[4] = {-1, -1, -1, -1};
		new Float:chosenDist[4] = {1100.0, 1100.0, 1100.0, 1100.0};
		new gCnt = 0;
		for (new g = 0; g < giftTotal; g++)
		{
			new Float:d = vector_distance(vP, giftPos[g]);
			if (d >= 1100.0) continue;
			for (new s = 0; s < 4; s++)
			{
				if (d < chosenDist[s])
				{
					for (new k = 3; k > s; k--)
					{
						chosen[k] = chosen[k - 1];
						chosenDist[k] = chosenDist[k - 1];
					}
					chosen[s] = g;
					chosenDist[s] = d;
					if (gCnt < 4) gCnt++;
					break;
				}
			}
		}

		new szGifts[96];
		szGifts[0] = 0;
		new pos = 0, packed = 0;
		for (new s = 0; s < gCnt && chosen[s] >= 0; s++)
		{
			new idx = chosen[s];
			new seg[28];
			formatex(seg, charsmax(seg), "%s%d,%d,%d,%d",
				(packed > 0) ? ";" : "",
				giftType[idx],
				floatround(giftPos[idx][0]),
				floatround(giftPos[idx][1]),
				floatround(giftPos[idx][2]));
			if (pos + strlen(seg) < charsmax(szGifts))
			{
				pos += copy(szGifts[pos], charsmax(szGifts) - pos, seg);
				packed++;
			}
		}

		// SNOW:1:<ffa>:<scCT>:<scT>:<limit>:<frags>:<hill>:<zone>:<owner>:<capPct>:<inZone>:<rotSec>:<hx,hy,hz>:<evt>:<evtLeft>:<infBomb>:<isSanta>:<bombs>:<bombMax>:<bombCd10>:<cocoa>:<fw>:<sm>:<smCd10>:<chgPct>:<gCnt>:<gifts>
		new packet[216];
		formatex(packet, charsmax(packet),
			"SNOW:1:%d:%d:%d:%d:%d:%d:%s:%d:%d:%d:%d:%d,%d,%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%s",
			bFFA, g_iScoreCT, g_iScoreT, HILL_SCORE_LIMIT, g_iFrags[id],
			bHill, szZone, g_iHillOwner, capPct, inZone, rotSec, hx, hy, hz,
			g_iActiveEvent, evtLeft, infBomb, isSanta,
			g_iBombCharges[id], MAX_BOMBS, bombCd10,
			g_iCocoaCount[id], g_iFireworksCount[id], g_iSnowmanCharges[id], smCd10,
			chgPct, packed, szGifts);

		packet[charsmax(packet)] = 0;
		SendDirectorMsg(id, packet);
	}
}

stock SendDirectorMsg(id, const packet[])
{
	new len = strlen(packet) + 31;
	if (len > 250)
		return;
	message_begin(MSG_ONE_UNRELIABLE, 51, _, id); // SVC_DIRECTOR = 51
	write_byte(len);
	write_byte(6); // DRC_CMD_MESSAGE
	write_byte(0);
	write_long(0);
	write_long(_:-2.0);
	write_long(_:-2.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_string(packet);
	message_end();
}

stock ShowProximityHint(id)
{
	new Float:vP[3];
	pev(id, pev_origin, vP);

	// 1. Check closest gift within 210u
	new ent = -1, bestGift = 0, Float:bestD = 210.0;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", CLS_GIFT)) > 0)
	{
		if (pev_valid(ent) != 2) continue;
		new Float:vG[3];
		pev(ent, pev_origin, vG);
		new Float:d = vector_distance(vP, vG);
		if (d < bestD) { bestD = d; bestGift = ent; }
	}
	if (bestGift > 0)
	{
		set_hudmessage(255, 235, 110, -1.0, 0.62, 0, 0.0, 0.35, 0.0, 0.0, -1);
		switch (pev(bestGift, pev_iuser1))
		{
			case GIFT_BOMB:      ShowSyncHudMsg(id, g_syncHudHint, "[ПОДАРОК] +2 ВЗРЫВНЫЕ БОМБЫ (ПКМ)");
			case GIFT_COCOA:     ShowSyncHudMsg(id, g_syncHudHint, "[ПОДАРОК] +1 ГОРЯЧЕЕ КАКАО: +50 HP (R)");
			case GIFT_FIREWORKS: ShowSyncHudMsg(id, g_syncHudHint, "[ПОДАРОК] +1 КОРОБКА САЛЮТА (G)");
			case GIFT_SNOWMAN:   ShowSyncHudMsg(id, g_syncHudHint, "[ПОДАРОК] +1 СНЕГОВИК-ТУРЕЛЬ (Q)");
		}
		return;
	}

	// 2. Check campfire within 170u
	ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", CLS_CAMPFIRE)) > 0)
	{
		if (pev_valid(ent) != 2) continue;
		new Float:vF[3];
		pev(ent, pev_origin, vF);
		if (vector_distance(vP, vF) <= 170.0)
		{
			set_hudmessage(255, 190, 95, -1.0, 0.62, 0, 0.0, 0.35, 0.0, 0.0, -1);
			ShowSyncHudMsg(id, g_syncHudHint, "[КОСТЁР] ГРЕЕТ: +6 HP/с и пополняет Какао [R]");
			return;
		}
	}

	// 3. Inside Hill capture ring
	if (IsHillEnabled() && g_iHillIndex >= 0 && g_iHillIndex < g_iLandmarkCount)
	{
		if (vector_distance(vP, g_vLandmarks[g_iHillIndex]) <= HILL_RADIUS)
		{
			set_hudmessage(135, 240, 255, -1.0, 0.62, 0, 0.0, 0.35, 0.0, 0.0, -1);
			ShowSyncHudMsg(id, g_syncHudHint, (g_iHillOwner == 3)
				? "КРУГ ОСПАРИВАЕТСЯ! Выбейте врагов!"
				: "ВЫ В КРУГЕ! Идут очки и лечение +4 HP/с!");
		}
	}
}

// -----------------------------------------------------------------------------
// Bot Quota Management (only sends yb_quota when needed!)
// -----------------------------------------------------------------------------
stock ReconcileBots()
{
	if (g_bBotsKicked)
		return;
	new target = (g_iManualBotOverride >= 0) ? g_iManualBotOverride : clamp(get_pcvar_num(g_pCvarBotCount), 0, 12);
	if (cvar_exists("amx_bots_paused") && get_cvar_num("amx_bots_paused") > 0)
		target = 0;
	if (CountBots() != target)
	{
		server_cmd("yb_quota_mode normal");
		server_cmd("yb_join_delay 0");
		server_cmd("yb_join_team any");
		server_cmd("yb_quota %d", target);
	}
}

public Cmd_BotAdd(id)
{
	if (!g_bModeActive) return PLUGIN_CONTINUE;
	g_bBotsKicked = false;
	g_iManualBotOverride = clamp(CountBots() + 1, 0, 12);
	server_cmd("yb_quota %d", g_iManualBotOverride);
	return PLUGIN_HANDLED;
}

public Cmd_BotKick(id)
{
	if (!g_bModeActive) return PLUGIN_CONTINUE;
	g_iManualBotOverride = max(0, CountBots() - 1);
	server_cmd("yb_quota %d", g_iManualBotOverride);
	return PLUGIN_HANDLED;
}

public Cmd_BotKickAll(id)
{
	if (!g_bModeActive) return PLUGIN_CONTINUE;
	g_bBotsKicked = true;
	g_iManualBotOverride = 0;
	server_cmd("yb_quota 0");
	return PLUGIN_HANDLED;
}

stock CountBots()
{
	new c = 0, maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
		if (is_user_connected(i) && is_user_bot(i))
			c++;
	return c;
}

// -----------------------------------------------------------------------------
// Team Join / Commands
// -----------------------------------------------------------------------------
public Message_TeamInfo(msg_id, msg_dest, msg_entity)
{
	if (!g_bModeActive)
		return PLUGIN_CONTINUE;
	new id = get_msg_arg_int(1);
	if (id < 1 || id > 32 || !is_user_connected(id) || is_user_alive(id))
		return PLUGIN_CONTINUE;
	new szTeam[16];
	get_msg_arg_string(2, szTeam, charsmax(szTeam));
	if ((szTeam[0] == 'T' || szTeam[0] == 'C') && !task_exists(TASK_SB_RESP_BASE + id))
		set_task(0.35, "Task_RespawnPlayer", TASK_SB_RESP_BASE + id);
	return PLUGIN_CONTINUE;
}

public Task_EnsurePlayerReady(taskid)
{
	new id = taskid - TASK_SB_JOIN_BASE;
	if (!g_bModeActive || !is_user_connected(id))
		return;
	new CsTeams:t = cs_get_user_team(id);
	if (t != CS_TEAM_T && t != CS_TEAM_CT)
	{
		new ctCnt = 0, tCnt = 0, maxp = get_maxplayers();
		for (new i = 1; i <= maxp; i++)
		{
			if (i == id || !is_user_connected(i)) continue;
			new CsTeams:ot = cs_get_user_team(i);
			if (ot == CS_TEAM_CT) ctCnt++;
			else if (ot == CS_TEAM_T) tCnt++;
		}
		cs_set_user_team(id, (tCnt <= ctCnt) ? CS_TEAM_T : CS_TEAM_CT);
		SetPlayerModelMatchingDM(id);
		ForceRespawnPlayer(id);
	}
	else if (!is_user_alive(id))
	{
		ForceRespawnPlayer(id);
	}
}

public Cmd_ModeTeamJoin(id)
{
	if (!g_bModeActive || is_user_bot(id))
		return PLUGIN_CONTINUE;
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	new choice = str_to_num(arg);
	if (choice == 1) cs_set_user_team(id, CS_TEAM_T);
	else if (choice == 2) cs_set_user_team(id, CS_TEAM_CT);
	else return PLUGIN_CONTINUE;

	SetPlayerModelMatchingDM(id);
	ForceRespawnPlayer(id);
	return PLUGIN_HANDLED;
}

public Cmd_ModeJoinClass(id)
{
	return PLUGIN_CONTINUE;
}

public Cmd_BlockInMode(id)
{
	return g_bModeActive ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

public Cmd_SetConfig(id)
{
	ApplyConfigFromArgs();
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetConfig()
{
	ApplyConfigFromArgs();
	return PLUGIN_HANDLED;
}

stock ApplyConfigFromArgs()
{
	// snowball_set_config <ffa> <oneshot> <rmb> <dmg> <grav> <bots> <frost> <bounce> <gifts> <campfires> <turrets> <events> <jingle> <auto_winter> [hill]
	new a[16];
	if (read_argc() < 2)
		return;

	read_argv(1, a, 15);  set_pcvar_num(g_pCvarFFA,       str_to_num(a) > 0 ? 1 : 0);
	if (read_argc() > 2)  { read_argv(2, a, 15);  set_pcvar_num(g_pCvarOneshot,   str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 3)  { read_argv(3, a, 15);  set_pcvar_num(g_pCvarRmbMode,   clamp(str_to_num(a), 0, 1)); }
	if (read_argc() > 4)  { read_argv(4, a, 15);  set_pcvar_num(g_pCvarDamage,    clamp(str_to_num(a), 15, 100)); }
	if (read_argc() > 5)  { set_pcvar_num(g_pCvarGravity, 800); }
	if (read_argc() > 6)  { read_argv(6, a, 15);  set_pcvar_num(g_pCvarBotCount,  clamp(str_to_num(a), 0, 12)); g_iManualBotOverride = -1; g_bBotsKicked = false; }
	if (read_argc() > 7)  { read_argv(7, a, 15);  set_pcvar_num(g_pCvarFrost,     str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 8)  { read_argv(8, a, 15);  set_pcvar_num(g_pCvarBounce,    str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 9)  { read_argv(9, a, 15);  set_pcvar_num(g_pCvarGifts,     str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 10) { read_argv(10, a, 15); set_pcvar_num(g_pCvarCampfires, str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 11) { read_argv(11, a, 15); set_pcvar_num(g_pCvarTurrets,   str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 12) { read_argv(12, a, 15); set_pcvar_num(g_pCvarEvents,    str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 13) { read_argv(13, a, 15); set_pcvar_num(g_pCvarJingle,    str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 14) { read_argv(14, a, 15); set_pcvar_num(g_pCvarAutoWinter,str_to_num(a) > 0 ? 1 : 0); }
	if (read_argc() > 15) { read_argv(15, a, 15); set_pcvar_num(g_pCvarHill,      str_to_num(a) > 0 ? 1 : 0); }

	if (g_bModeActive)
	{
		ApplySnowballCvars();
		ReconcileBots();

		new cfCount = CountEntities(CLS_CAMPFIRE);
		if (get_pcvar_num(g_pCvarCampfires) > 0 && cfCount == 0)
			SpawnCampfires();
		else if (get_pcvar_num(g_pCvarCampfires) <= 0 && cfCount > 0)
		{
			new ent = -1;
			while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", CLS_CAMPFIRE)) > 0)
				if (pev_valid(ent)) set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		}
	}
}

public Cmd_SnowAction(id)
{
	new act[24];
	read_argv(1, act, charsmax(act));
	ExecuteSnowAction(id, act);
	return PLUGIN_HANDLED;
}

public Cmd_SrvSnowAction()
{
	new act[24];
	read_argv(1, act, charsmax(act));
	ExecuteSnowAction(0, act);
	return PLUGIN_HANDLED;
}

stock ExecuteSnowAction(id, const act[])
{
	if (!g_bModeActive)
	{
		if (id > 0)
			client_print(id, print_chat, "[СНЕЖКИ] Сначала запустите режим снежков!");
		return;
	}

	if (equali(act, "fireworks"))
	{
		TriggerFireworkShow(true);
		ShowPopupAll("ПРАЗДНИЧНЫЙ САЛЮТ!", 255, 165, 210, 2.5);
	}
	else if (equali(act, "gifts"))
	{
		for (new i = 0; i < 4; i++)
			SpawnRandomGift(i < 2);
		ShowPopupAll("СБРОШЕНЫ ПОДАРКИ! Ищите светящиеся лучи!", 255, 225, 90, 2.5);
	}
	else if (equali(act, "jingle"))
	{
		PlayJingleAll();
		ShowPopupAll("С Новым Годом!", 160, 235, 255, 2.8);
	}
	else if (equali(act, "event"))
	{
		StartRandomMiniEvent();
	}
}

public Cmd_SayFireworks(id) { if (!g_bModeActive) return PLUGIN_CONTINUE; ExecuteSnowAction(id, "fireworks"); return PLUGIN_HANDLED; }
public Cmd_SayJingle(id)    { if (!g_bModeActive) return PLUGIN_CONTINUE; ExecuteSnowAction(id, "jingle");    return PLUGIN_HANDLED; }
public Cmd_SayGifts(id)     { if (!g_bModeActive) return PLUGIN_CONTINUE; ExecuteSnowAction(id, "gifts");     return PLUGIN_HANDLED; }

// -----------------------------------------------------------------------------
// FX & Utility Helpers
// -----------------------------------------------------------------------------
stock SpawnSnowBurst(const Float:vPos[3], count, bool:isBomb = false)
{
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_SPRITETRAIL);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2]);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2] + 20.0);
	write_short(isBomb ? g_sprGlow : g_sprSnow);
	write_byte(clamp(count, 4, 24));
	write_byte(2);
	write_byte(1);
	write_byte(26);
	write_byte(18);
	message_end();
}

stock SendBeamPoints(const Float:vA[3], const Float:vB[3], sprIdx, life, width, r, g, b, brightness)
{
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vA, 0);
	write_byte(TE_BEAMPOINTS);
	engfunc(EngFunc_WriteCoord, vA[0]);
	engfunc(EngFunc_WriteCoord, vA[1]);
	engfunc(EngFunc_WriteCoord, vA[2]);
	engfunc(EngFunc_WriteCoord, vB[0]);
	engfunc(EngFunc_WriteCoord, vB[1]);
	engfunc(EngFunc_WriteCoord, vB[2]);
	write_short(sprIdx);
	write_byte(0); write_byte(0);
	write_byte(life);
	write_byte(width);
	write_byte(1);
	write_byte(r); write_byte(g); write_byte(b);
	write_byte(brightness);
	write_byte(0);
	message_end();
}

stock SendBeamCylinder(const Float:vCenter[3], Float:radius, sprIdx, life, width, r, g, b, brightness)
{
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vCenter, 0);
	write_byte(TE_BEAMCYLINDER);
	engfunc(EngFunc_WriteCoord, vCenter[0]);
	engfunc(EngFunc_WriteCoord, vCenter[1]);
	engfunc(EngFunc_WriteCoord, vCenter[2] + 6.0);
	engfunc(EngFunc_WriteCoord, vCenter[0]);
	engfunc(EngFunc_WriteCoord, vCenter[1]);
	engfunc(EngFunc_WriteCoord, vCenter[2] + 6.0 + radius);
	write_short(sprIdx);
	write_byte(0); write_byte(0);
	write_byte(life);
	write_byte(width);
	write_byte(0);
	write_byte(r); write_byte(g); write_byte(b);
	write_byte(brightness);
	write_byte(0);
	message_end();
}

stock SendSprite(const Float:vPos[3], sprIdx, scale, brightness)
{
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_SPRITE);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2]);
	write_short(sprIdx);
	write_byte(scale);
	write_byte(brightness);
	message_end();
}

stock SendDLight(const Float:vPos[3], radius, r, g, b, life, decay)
{
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, vPos, 0);
	write_byte(TE_DLIGHT);
	engfunc(EngFunc_WriteCoord, vPos[0]);
	engfunc(EngFunc_WriteCoord, vPos[1]);
	engfunc(EngFunc_WriteCoord, vPos[2] + 10.0);
	write_byte(radius);
	write_byte(r);
	write_byte(g);
	write_byte(b);
	write_byte(life);
	write_byte(decay);
	message_end();
}

stock SendScreenFade(id, r, g, b, alpha, Float:dur)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return;
	new ticks = clamp(floatround(dur * 4096.0), 512, 32767);
	message_begin(MSG_ONE_UNRELIABLE, g_msgScreenFade, _, id);
	write_short(ticks);
	write_short(ticks / 4);
	write_short(0x0000);
	write_byte(r);
	write_byte(g);
	write_byte(b);
	write_byte(alpha);
	message_end();
}

stock SendScreenShake(id, amp, dur, freq)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return;
	message_begin(MSG_ONE_UNRELIABLE, g_msgScreenShake, _, id);
	write_short(clamp(amp, 1, 16) << 12);
	write_short(clamp(dur, 1, 4) << 12);
	write_short(clamp(freq, 1, 16) << 12);
	message_end();
}

stock ShowPopupOne(id, const msg[], r, g, b, Float:hold)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return;
	set_hudmessage(r, g, b, -1.0, 0.27, 0, 0.05, hold, 0.08, 0.25, -1);
	ShowSyncHudMsg(id, g_syncHudPopup, "%s", msg);
}

stock ShowPopupAll(const msg[], r, g, b, Float:hold)
{
	set_hudmessage(r, g, b, -1.0, 0.20, 1, 0.05, hold, 0.1, 0.4, -1);
	ShowSyncHudMsg(0, g_syncHudPopup, "%s", msg);
}

stock StripSpecificWeapon(id, const szClass[])
{
	new ent = find_ent_by_owner(-1, szClass, id);
	if (pev_valid(ent))
	{
		ExecuteHamB(Ham_Weapon_RetireWeapon, ent);
		if (ExecuteHamB(Ham_RemovePlayerItem, id, ent))
		{
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		}
	}
}

stock CountEntities(const szClass[])
{
	new c = 0, ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", szClass)) > 0)
		c++;
	return c;
}
