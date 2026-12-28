#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <engine>
#include <cstrike>

#define PLUGIN  "Bot AI Controller (1-100)"
#define VERSION "1.0"
#define AUTHOR  "AI"

// Game modes (matching mode_coordinator.sma)
#define MODE_DM         0
#define MODE_RETAKE     1
#define MODE_ESCALATION 2
#define MODE_SCOUTSMAN  3
#define MODE_SNOWBALL   4

// Weapon / Player offsets (verified for CS 1.6 Windows HL25 ReGameDLL & Linux ReHLDS)
#define m_pPlayer             41
#define m_flNextPrimaryAttack 46
#define m_iClip               51
#define m_fInReload           54
#define m_flNextAttack        83
#define XO_WEAPON             4
#define XO_PLAYER             5

// Task IDs (isolated range 9100..9110)
#define TASK_POST_CFG_SYNC  9101
#define TASK_MODE_REAPPLY   9102
#define TASK_BOT_VISION     9103
#define TASK_BOT_SUPERVISOR 9104
#define TASK_SYNC_AI_BASE   9120

// Baseline captured from pre-change project state:
//   DM (csdm/settings.cfg): csdm_bot_difficulty = 2 (Normal: react 0.40-0.60s, HS 50%, wall 30/40%, recoil 26, err 5,5,10)
//   yapb.cfg default:       yb_difficulty = 3 (Hard: react 0.20-0.40s, HS 75%, wall 60/70%, recoil 23, err 0,0,0)
//   skill = 50 reproduces DM Normal baseline identically (0 extra combat handicap, 1.00x dmg).
#define DEFAULT_BOT_SKILL       50
#define DEFAULT_BOT_ANTICAMP    1
#define DEFAULT_BOT_PERSONALITY 2 // 0=normal, 1=none (mixed/vanilla), 2=rusher

// CVars
new g_pCvarSkill;       // 1..100
new g_pCvarAntiCamp;    // 0/1
new g_pCvarPersonality; // 0=normal, 1=none, 2=rusher
new g_pCvarGameMode;
new g_pCvarDeagleBuff;
new g_pCvarShotgunBuff;

// Cached profile derived from (bot_skill, bot_anticamp, bot_personality)
new g_iCurSkill       = DEFAULT_BOT_SKILL;
new g_iBotAiRev       = 0;
new g_iYbDifficulty   = 2;
new g_iYbWallbang     = 2;
new Float:g_flReactMin = 0.0;
new Float:g_flReactMax = 0.0;
new bool:g_bUseReactGate = false;
new Float:g_flHsKeepProb = 1.0; // probability to keep HIT_HEAD (vs redirect to HIT_CHEST)
new Float:g_flWobbleDeg  = 0.0;
new Float:g_flBurstDelay = 0.0; // rifle/SMG extra delay in seconds
new Float:g_flDmgMult    = 1.0; // vs humans only, never > 1.0

// Mode tracking
new g_iLastMode = -1;
new bool:g_bMapHasVoid = false;

// Per-bot vision / reaction memory vs enemies
new Float:g_flBotSawTime[33][33];
new Float:g_flBotLastSeen[33][33];
new Float:g_flBotReqReact[33][33];
new Float:g_flBotLastEnemySee[33];

// Per-bot anti-camp & smooth steering state
new Float:g_vBotAnchorPos[33][3];
new Float:g_flBotAnchorTime[33];
new bool:g_bBotPushActive[33];
new Float:g_flBotPushUntil[33];
new Float:g_vBotPushDir[33][2];
new Float:g_flBotDuckSince[33];

// Per-bot PrimaryAttack wobble state
new bool:g_bWobbleActive[33];
new Float:g_vAddedPunch[33][3];
new Float:g_flWobbleUndoScale[33];

// All CS 1.6 bullet weapons (excludes knife, grenades, c4)
new const g_szBulletWeapons[][] = {
	"weapon_p228", "weapon_scout", "weapon_xm1014", "weapon_mac10",
	"weapon_aug", "weapon_elite", "weapon_fiveseven", "weapon_ump45",
	"weapon_sg550", "weapon_galil", "weapon_famas", "weapon_usp",
	"weapon_glock18", "weapon_awp", "weapon_mp5navy", "weapon_m249",
	"weapon_m3", "weapon_m4a1", "weapon_tmp", "weapon_g3sg1",
	"weapon_deagle", "weapon_sg552", "weapon_ak47", "weapon_p90"
};

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_pCvarSkill       = register_cvar("bot_skill", "50");
	g_pCvarAntiCamp    = register_cvar("bot_anticamp", "1");
	g_pCvarPersonality = register_cvar("bot_personality", "2");

	register_clcmd("amx_set_bot_ai", "Cmd_SetBotAI");
	register_srvcmd("amx_set_bot_ai", "Cmd_SrvSetBotAI");
	register_clcmd("amx_req_bot_ai", "Cmd_ReqBotAI");
	register_clcmd("amx_bot_ai_status", "Cmd_BotAIStatus");
	register_srvcmd("amx_bot_ai_status", "Cmd_SrvBotAIStatus");

	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawn_Post", 1);
	RegisterHam(Ham_TraceAttack, "player", "OnPlayerTraceAttack_Pre", 0);
	RegisterHam(Ham_TakeDamage, "player", "OnPlayerTakeDamage_Pre", 0);

	for (new i = 0; i < sizeof(g_szBulletWeapons); i++)
	{
		RegisterHam(Ham_Weapon_PrimaryAttack, g_szBulletWeapons[i], "OnWeaponPrimaryAttack_Pre", 0);
		RegisterHam(Ham_Weapon_PrimaryAttack, g_szBulletWeapons[i], "OnWeaponPrimaryAttack_Post", 1);
	}

	register_forward(FM_CmdStart, "Fwd_CmdStart_Pre", 0);
}

public plugin_cfg()
{
	g_pCvarGameMode    = get_cvar_pointer("amx_gamemode");
	g_pCvarDeagleBuff  = get_cvar_pointer("csdm_deagle_buff");
	g_pCvarShotgunBuff = get_cvar_pointer("csdm_shotgun_buff");

	DetectVoidHazard();
	LoadBotAIConfig();
	RecomputeSkillProfile();
	ApplyYaPBSettings(true);

	g_iLastMode = GetGameMode();

	// Re-apply cleanly after csdm_core Task_CleanMap (1.0s) and mode_coordinator Task_PostMapSync (1.2s)
	set_task(1.5, "Task_PostCfgSync", TASK_POST_CFG_SYNC);
	set_task(0.10, "Task_BotVision", TASK_BOT_VISION, _, _, "b");
	set_task(0.25, "Task_BotSupervisor", TASK_BOT_SUPERVISOR, _, _, "b");
}

public Task_PostCfgSync()
{
	g_pCvarGameMode    = get_cvar_pointer("amx_gamemode");
	g_pCvarDeagleBuff  = get_cvar_pointer("csdm_deagle_buff");
	g_pCvarShotgunBuff = get_cvar_pointer("csdm_shotgun_buff");
	g_iLastMode = GetGameMode();
	RecomputeSkillProfile();
	ApplyYaPBSettings(true);
	SendBotAI(0, 0);
}

public Task_ModeReapply()
{
	ApplyYaPBSettings(true);
}

public client_putinserver(id)
{
	ResetBotState(id);
	if (!is_user_bot(id))
	{
		remove_task(id + TASK_SYNC_AI_BASE);
		set_task(1.0, "Task_SyncBotAIToPlayer", id + TASK_SYNC_AI_BASE);
	}
}

public client_disconnected(id)
{
	remove_task(id + TASK_SYNC_AI_BASE);
	ResetBotState(id);
	for (new i = 1; i <= 32; i++)
	{
		g_flBotSawTime[i][id]  = 0.0;
		g_flBotLastSeen[i][id] = -10.0;
		g_flBotReqReact[i][id] = 0.0;
	}
}

public Task_SyncBotAIToPlayer(taskId)
{
	new id = taskId - TASK_SYNC_AI_BASE;
	if (id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id))
	{
		SendBotAI(id, 0);
	}
}

public Cmd_ReqBotAI(id)
{
	if (id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id))
	{
		SendBotAI(id, 0);
	}
	return PLUGIN_HANDLED;
}

stock SendDirectorPacketTo(target, const packet[])
{
	if (!is_user_connected(target) || is_user_bot(target))
		return;

	new len = strlen(packet) + 31;
	message_begin(MSG_ONE, 51, _, target); // SVC_DIRECTOR = 51
	write_byte(len);
	write_byte(6);        // DRC_CMD_MESSAGE
	write_byte(0);        // effect
	write_long(0);        // color
	write_long(_:-2.0);   // off-screen x
	write_long(_:-2.0);   // off-screen y
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_long(_:0.0);
	write_string(packet);
	message_end();
}

stock SendBotAI(target, senderId)
{
	new skill = clamp(get_pcvar_num(g_pCvarSkill), 1, 100);
	new anti  = get_pcvar_num(g_pCvarAntiCamp) > 0 ? 1 : 0;
	new pers  = clamp(get_pcvar_num(g_pCvarPersonality), 0, 2);
	new packet[64];

	if (target > 0)
	{
		if (!is_user_connected(target) || is_user_bot(target))
			return;
		formatex(packet, charsmax(packet), "BTAI:%d:%d:%d:%d:%d",
			skill, anti, pers, g_iBotAiRev, (senderId > 0 && target == senderId) ? 1 : 0);
		SendDirectorPacketTo(target, packet);
		return;
	}

	new maxp = get_maxplayers();
	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
			continue;
		formatex(packet, charsmax(packet), "BTAI:%d:%d:%d:%d:%d",
			skill, anti, pers, g_iBotAiRev, (senderId > 0 && i == senderId) ? 1 : 0);
		SendDirectorPacketTo(i, packet);
	}
}

public OnPlayerSpawn_Post(id)
{
	if (!is_user_alive(id) || !is_user_bot(id))
		return;

	ResetBotState(id);
	pev(id, pev_origin, g_vBotAnchorPos[id]);
	g_flBotAnchorTime[id] = get_gametime();

	// Clear enemies' stale sighting timers for this freshly spawned bot
	for (new j = 1; j <= 32; j++)
	{
		g_flBotSawTime[j][id]  = 0.0;
		g_flBotLastSeen[j][id] = -10.0;
		g_flBotReqReact[j][id] = 0.0;
	}
}

stock ResetBotState(id)
{
	g_bBotPushActive[id]  = false;
	g_flBotPushUntil[id]  = 0.0;
	g_flBotAnchorTime[id] = get_gametime();
	g_flBotLastEnemySee[id] = -10.0;
	g_flBotDuckSince[id]  = 0.0;
	g_bWobbleActive[id]   = false;
	g_vAddedPunch[id][0]  = 0.0;
	g_vAddedPunch[id][1]  = 0.0;
	g_vAddedPunch[id][2]  = 0.0;
	g_flWobbleUndoScale[id] = 1.0;

	for (new j = 1; j <= 32; j++)
	{
		g_flBotSawTime[id][j]  = 0.0;
		g_flBotLastSeen[id][j] = -10.0;
		g_flBotReqReact[id][j] = 0.0;
	}
}

stock GetGameMode()
{
	if (!g_pCvarGameMode)
		g_pCvarGameMode = get_cvar_pointer("amx_gamemode");
	return g_pCvarGameMode ? get_pcvar_num(g_pCvarGameMode) : MODE_DM;
}

stock bool:IsEndScreenActive()
{
	return (cvar_exists("csdm_endscreen_active") && get_cvar_num("csdm_endscreen_active") > 0);
}

stock bool:IsBotsFrozen()
{
	return (cvar_exists("yb_freeze_bots") && get_cvar_num("yb_freeze_bots") > 0);
}

stock bool:IsFreeForAll()
{
	return (cvar_exists("mp_freeforall") && get_cvar_num("mp_freeforall") > 0);
}

stock DetectVoidHazard()
{
	g_bMapHasVoid = false;
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "trigger_hurt")) > 0)
	{
		new Float:dmg;
		pev(ent, pev_dmg, dmg);
		if (dmg >= 100.0)
		{
			g_bMapHasVoid = true;
			break;
		}
	}
}

// =============================================================================
// CONFIG PERSISTENCE (addons/amxmodx/configs/bot_ai.cfg)
// =============================================================================
stock LoadBotAIConfig()
{
	new szCfgDir[64], szFile[128];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szFile, charsmax(szFile), "%s/bot_ai.cfg", szCfgDir);
	if (!file_exists(szFile))
		return;

	new fp = fopen(szFile, "rt");
	if (!fp)
		return;

	new line[128], key[32], val[16];
	while (!feof(fp))
	{
		line[0] = 0;
		fgets(fp, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '/')
			continue;

		key[0] = 0;
		val[0] = 0;
		parse(line, key, charsmax(key), val, charsmax(val));
		if (!key[0] || !val[0])
			continue;

		if (equali(key, "bot_skill"))
			set_pcvar_num(g_pCvarSkill, clamp(str_to_num(val), 1, 100));
		else if (equali(key, "bot_anticamp"))
			set_pcvar_num(g_pCvarAntiCamp, str_to_num(val) > 0 ? 1 : 0);
		else if (equali(key, "bot_personality"))
			set_pcvar_num(g_pCvarPersonality, clamp(str_to_num(val), 0, 2));
	}
	fclose(fp);
}

stock SaveBotAIConfig()
{
	new szCfgDir[64], szFile[128];
	get_localinfo("amxx_configsdir", szCfgDir, charsmax(szCfgDir));
	formatex(szFile, charsmax(szFile), "%s/bot_ai.cfg", szCfgDir);

	new fp = fopen(szFile, "wt");
	if (!fp)
		return;

	fprintf(fp, "; Custom Bot AI Controller (1-100)^n");
	fprintf(fp, "; Baseline captured before custom AI: csdm_bot_difficulty=2 (Normal), yapb.cfg yb_difficulty=3 (Hard)^n");
	fprintf(fp, "bot_skill %d^n", clamp(get_pcvar_num(g_pCvarSkill), 1, 100));
	fprintf(fp, "bot_anticamp %d^n", get_pcvar_num(g_pCvarAntiCamp) > 0 ? 1 : 0);
	fprintf(fp, "bot_personality %d^n", clamp(get_pcvar_num(g_pCvarPersonality), 0, 2));
	fclose(fp);
}

// =============================================================================
// COMMANDS
// =============================================================================
public Cmd_SetBotAI(id)
{
	HandleSetBotAI(id);
	return PLUGIN_HANDLED;
}

public Cmd_SrvSetBotAI()
{
	HandleSetBotAI(0);
	return PLUGIN_HANDLED;
}

stock HandleSetBotAI(senderId)
{
	new a1[16], a2[16], a3[16];
	read_argv(1, a1, charsmax(a1));
	read_argv(2, a2, charsmax(a2));
	read_argv(3, a3, charsmax(a3));

	new bool:changed = false;
	if (a1[0])
	{
		new v = clamp(str_to_num(a1), 1, 100);
		if (v != get_pcvar_num(g_pCvarSkill))
		{
			set_pcvar_num(g_pCvarSkill, v);
			changed = true;
		}
	}
	if (a2[0])
	{
		new v = str_to_num(a2) > 0 ? 1 : 0;
		if (v != get_pcvar_num(g_pCvarAntiCamp))
		{
			set_pcvar_num(g_pCvarAntiCamp, v);
			changed = true;
		}
	}
	if (a3[0])
	{
		new v = clamp(str_to_num(a3), 0, 2);
		if (v != get_pcvar_num(g_pCvarPersonality))
		{
			set_pcvar_num(g_pCvarPersonality, v);
			changed = true;
		}
	}

	RecomputeSkillProfile();
	ApplyYaPBSettings(false);
	if (changed)
	{
		g_iBotAiRev++;
		// Immediately refresh active reaction windows on skill change
		for (new i = 1; i <= 32; i++)
		{
			for (new j = 1; j <= 32; j++)
			{
				if (g_flBotReqReact[i][j] > g_flReactMax)
					g_flBotReqReact[i][j] = g_flReactMax;
			}
		}
		SaveBotAIConfig();
		SendBotAI(0, senderId);
	}
	else if (senderId > 0 && is_user_connected(senderId) && !is_user_bot(senderId))
	{
		SendBotAI(senderId, senderId);
	}
}

public Cmd_BotAIStatus(id)
{
	PrintBotAIStatus(id);
	return PLUGIN_HANDLED;
}

public Cmd_SrvBotAIStatus()
{
	PrintBotAIStatus(0);
	return PLUGIN_HANDLED;
}

stock PrintBotAIStatus(id)
{
	RecomputeSkillProfile();
	new anti = get_pcvar_num(g_pCvarAntiCamp) > 0 ? 1 : 0;
	new pers = clamp(get_pcvar_num(g_pCvarPersonality), 0, 2);
	new const persNames[][] = { "normal", "none", "rusher" };

	if (id > 0)
	{
		console_print(id, "[BotAI] skill=%d anticamp=%d pers=%s | yb_diff=%d wall=%d | reactGate=%d (%.2f-%.2fs) hsKeep=%.2f wobble=%.2fdeg burst=+%.2fs dmg=%.2fx",
			g_iCurSkill, anti, persNames[pers], g_iYbDifficulty, g_iYbWallbang,
			g_bUseReactGate ? 1 : 0, g_flReactMin, g_flReactMax,
			g_flHsKeepProb, g_flWobbleDeg, g_flBurstDelay, g_flDmgMult);
	}
	else
	{
		server_print("[BotAI] skill=%d anticamp=%d pers=%s | yb_diff=%d wall=%d | reactGate=%d (%.2f-%.2fs) hsKeep=%.2f wobble=%.2fdeg burst=+%.2fs dmg=%.2fx",
			g_iCurSkill, anti, persNames[pers], g_iYbDifficulty, g_iYbWallbang,
			g_bUseReactGate ? 1 : 0, g_flReactMin, g_flReactMax,
			g_flHsKeepProb, g_flWobbleDeg, g_flBurstDelay, g_flDmgMult);
	}
}

// =============================================================================
// CONTINUOUS 1..100 PIECEWISE SKILL PROFILE
// Anchors:
//   skill =   1 -> yb_diff 2 (active!), react 1.10-1.50s, HS  0%, wobble 4.20deg, burst +0.22s, dmg 0.45x, wall 0
//   skill =  50 -> yb_diff 2 (Normal!),  NATIVE (0 handicap = exact pre-change DM baseline), dmg 1.00x, wall 2
//   skill =  75 -> yb_diff 3 (Hard!),    NATIVE (0 handicap = exact Hard), dmg 1.00x, wall 2
//   skill = 100 -> yb_diff 4 (Expert!),  NATIVE (0 handicap = exact Expert), dmg 1.00x, wall 2
// Between anchors, parameters interpolate smoothly with zero cliffs or jumps!
// =============================================================================
stock Float:LerpF(Float:a, Float:b, Float:t)
{
	return a + (b - a) * t;
}

stock RecomputeSkillProfile()
{
	new skill = clamp(get_pcvar_num(g_pCvarSkill), 1, 100);
	g_iCurSkill = skill;

	if (skill < 50)
	{
		// Keep YaPB at Normal (2) so movement & pathing NEVER turn timid/corner-hugging!
		new Float:t = float(skill - 1) / 49.0; // 0.0 (skill 1) -> ~0.98 (skill 49)
		g_iYbDifficulty = 2;
		g_iYbWallbang   = (skill >= 40) ? 1 : 0;

		g_bUseReactGate = true;
		g_flReactMin    = LerpF(1.10, 0.42, t);
		g_flReactMax    = LerpF(1.50, 0.62, t);

		// Target HS% goes 0% -> 49% (native Normal is 50%)
		new Float:targetHs = LerpF(0.0, 49.0, t);
		g_flHsKeepProb = floatmin(floatmax(targetHs / 50.0, 0.0), 1.0);

		g_flWobbleDeg  = LerpF(4.20, 0.12, (t > 0.0) ? floatpower(t, 0.85) : 0.0);
		g_flBurstDelay = LerpF(0.22, 0.00, t);
		g_flDmgMult    = LerpF(0.45, 1.00, t);
	}
	else if (skill == 50)
	{
		// Exact pre-change DM Normal baseline (zero overhead, zero artificial handicap)
		g_iYbDifficulty = 2;
		g_iYbWallbang   = 2;
		g_bUseReactGate = false;
		g_flReactMin    = 0.0;
		g_flReactMax    = 0.0;
		g_flHsKeepProb  = 1.0;
		g_flWobbleDeg   = 0.0;
		g_flBurstDelay  = 0.0;
		g_flDmgMult     = 1.0;
	}
	else if (skill < 75)
	{
		// Base Hard (3), smoothly bridged down toward Normal above 50
		new Float:t = float(skill - 51) / 24.0; // 0.0 (skill 51) -> ~0.96 (skill 74)
		g_iYbDifficulty = 3;
		g_iYbWallbang   = 2;

		g_bUseReactGate = true;
		g_flReactMin    = LerpF(0.40, 0.21, t);
		g_flReactMax    = LerpF(0.59, 0.41, t);

		// Target HS% goes 51% -> 74% (native Hard is 75%)
		new Float:targetHs = LerpF(51.0, 74.0, t);
		g_flHsKeepProb = floatmin(floatmax(targetHs / 75.0, 0.0), 1.0);

		// Normal has (5,5,10)u aimError (~0.8deg at 500u), Hard has 0
		g_flWobbleDeg  = LerpF(0.75, 0.03, t);
		g_flBurstDelay = 0.0;
		g_flDmgMult    = 1.0;
	}
	else if (skill == 75)
	{
		// Exact Hard tier
		g_iYbDifficulty = 3;
		g_iYbWallbang   = 2;
		g_bUseReactGate = false;
		g_flReactMin    = 0.0;
		g_flReactMax    = 0.0;
		g_flHsKeepProb  = 1.0;
		g_flWobbleDeg   = 0.0;
		g_flBurstDelay  = 0.0;
		g_flDmgMult     = 1.0;
	}
	else if (skill < 100)
	{
		// Base Expert (4), smoothly bridged down toward Hard above 75
		new Float:t = float(skill - 76) / 24.0; // 0.0 (skill 76) -> ~0.96 (skill 99)
		g_iYbDifficulty = 4;
		g_iYbWallbang   = 2;

		g_bUseReactGate = true;
		g_flReactMin    = LerpF(0.20, 0.11, t);
		g_flReactMax    = LerpF(0.39, 0.21, t);

		// Target HS% goes 76% -> 99% (native Expert is 100%)
		new Float:targetHs = LerpF(76.0, 99.0, t);
		g_flHsKeepProb = floatmin(floatmax(targetHs / 100.0, 0.0), 1.0);

		g_flWobbleDeg  = LerpF(0.25, 0.01, t);
		g_flBurstDelay = 0.0;
		g_flDmgMult    = 1.0;
	}
	else
	{
		// Exact Expert tier (100)
		g_iYbDifficulty = 4;
		g_iYbWallbang   = 2;
		g_bUseReactGate = false;
		g_flReactMin    = 0.0;
		g_flReactMax    = 0.0;
		g_flHsKeepProb  = 1.0;
		g_flWobbleDeg   = 0.0;
		g_flBurstDelay  = 0.0;
		g_flDmgMult     = 1.0;
	}
}

stock ApplyYaPBSettings(bool:forceAll)
{
	new mode = GetGameMode();
	new anti = get_pcvar_num(g_pCvarAntiCamp) > 0 ? 1 : 0;
	new pers = clamp(get_pcvar_num(g_pCvarPersonality), 0, 2);

	// Always prevent YaPB from silently overriding/randomizing bot difficulties
	if (cvar_exists("yb_difficulty_min") && get_cvar_num("yb_difficulty_min") != -1)
		server_cmd("yb_difficulty_min -1");
	if (cvar_exists("yb_difficulty_max") && get_cvar_num("yb_difficulty_max") != -1)
		server_cmd("yb_difficulty_max -1");
	if (cvar_exists("yb_difficulty_auto") && get_cvar_num("yb_difficulty_auto") != 0)
		server_cmd("yb_difficulty_auto 0");

	// In Scoutsman, let mode_scoutsman.sma own yb_difficulty / wallbang / think_fps unless fairness == 4 (Global 1-100)
	if (mode == MODE_SCOUTSMAN)
	{
		new smFair = cvar_exists("sm_bot_fairness") ? get_cvar_num("sm_bot_fairness") : 1;
		if (smFair == 4)
		{
			if (forceAll || !cvar_exists("yb_difficulty") || get_cvar_num("yb_difficulty") != g_iYbDifficulty)
				server_cmd("yb_difficulty %d", g_iYbDifficulty);
			server_cmd("yb_shoots_thru_walls 0");
		}
		return;
	}

	if (forceAll || !cvar_exists("yb_difficulty") || get_cvar_num("yb_difficulty") != g_iYbDifficulty)
		server_cmd("yb_difficulty %d", g_iYbDifficulty);
	if (forceAll || !cvar_exists("yb_shoots_thru_walls") || get_cvar_num("yb_shoots_thru_walls") != g_iYbWallbang)
		server_cmd("yb_shoots_thru_walls %d", g_iYbWallbang);

	if (anti)
	{
		// Higher think rate makes turning, peeking, and navigation way smoother than stock 26 FPS
		if (forceAll || !cvar_exists("yb_think_fps") || get_cvar_float("yb_think_fps") < 49.0)
			server_cmd("yb_think_fps 50.0");

		if (mode == MODE_RETAKE)
		{
			// Retake bots are directed by mode_retake.sma v2 Tactical Director (keep rifles out & allow site defense)
			if (forceAll)
			{
				server_cmd("yb_camping_allowed 1");
				server_cmd("yb_camping_time_min 8.0");
				server_cmd("yb_camping_time_max 18.0");
				server_cmd("yb_walking_allowed 0");
				server_cmd("yb_random_knife_attacks 0");
			}
		}
		else
		{
			server_cmd("yb_camping_allowed 0");
			server_cmd("yb_camping_time_min 5.0");
			server_cmd("yb_camping_time_max 8.0");
			server_cmd("yb_walking_allowed 0");
			if (forceAll)
				server_cmd("yb_random_knife_attacks 1");
		}
	}
	else
	{
		server_cmd("yb_camping_allowed 1");
		server_cmd("yb_camping_time_min 15.0");
		server_cmd("yb_camping_time_max 45.0");
		server_cmd("yb_walking_allowed 1");
		if (forceAll)
			server_cmd("yb_think_fps 26.0");
	}

	// Personality applies to newly created bots (don't kick live bots mid-match!)
	new const persStr[][] = { "normal", "none", "rusher" };
	if (mode == MODE_RETAKE && pers == 2)
		server_cmd("yb_preferred_personality ^"normal^"");
	else
		server_cmd("yb_preferred_personality ^"%s^"", persStr[pers]);
}

// =============================================================================
// VISION & REACTION TRACKING (0.10s)
// =============================================================================
stock bool:BotCanSeeTarget(bot, target, bool:checkCone)
{
	new Float:bEye[3], Float:tEye[3], Float:bOff[3], Float:tOff[3];
	pev(bot, pev_origin, bEye);
	pev(bot, pev_view_ofs, bOff);
	pev(target, pev_origin, tEye);
	pev(target, pev_view_ofs, tOff);

	bEye[0] += bOff[0]; bEye[1] += bOff[1]; bEye[2] += bOff[2];
	tEye[0] += tOff[0]; tEye[1] += tOff[1]; tEye[2] += tOff[2];

	new Float:dx = tEye[0] - bEye[0];
	new Float:dy = tEye[1] - bEye[1];
	new Float:dz = tEye[2] - bEye[2];
	new Float:dist = floatsqroot(dx*dx + dy*dy + dz*dz);
	if (dist < 1.0 || dist > 4096.0)
		return false;

	if (checkCone)
	{
		new Float:ang[3], Float:fwd[3];
		pev(bot, pev_v_angle, ang);
		angle_vector(ang, ANGLEVECTOR_FORWARD, fwd);
		new Float:dot = (dx*fwd[0] + dy*fwd[1] + dz*fwd[2]) / dist;
		if (dot < -0.10)
			return false;
	}

	new tr = 0;
	engfunc(EngFunc_TraceLine, bEye, tEye, IGNORE_MONSTERS, bot, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	return (frac >= 0.985);
}

public Task_BotVision()
{
	new mode = GetGameMode();
	if (mode == MODE_SCOUTSMAN || IsEndScreenActive() || IsBotsFrozen())
		return;

	new bool:needReact = g_bUseReactGate;
	new bool:needAntiCamp = (get_pcvar_num(g_pCvarAntiCamp) > 0 && mode != MODE_RETAKE);
	if (!needReact && !needAntiCamp)
		return;

	new Float:now = get_gametime();
	new maxp = get_maxplayers();
	new bool:ffa = IsFreeForAll();

	for (new b = 1; b <= maxp; b++)
	{
		if (!is_user_alive(b) || !is_user_bot(b))
			continue;

		new CsTeams:bTeam = cs_get_user_team(b);
		for (new e = 1; e <= maxp; e++)
		{
			if (e == b || !is_user_alive(e))
				continue;
			if (!ffa && cs_get_user_team(e) == bTeam)
				continue;

			if (BotCanSeeTarget(b, e, true))
			{
				g_flBotLastEnemySee[b] = now;
				if (needReact)
				{
					if (now - g_flBotLastSeen[b][e] > 0.55)
					{
						g_flBotSawTime[b][e] = now;
						if (!is_user_bot(e))
						{
							new Float:airBonus = (pev(e, pev_flags) & FL_ONGROUND) ? 0.0 : 0.10;
							g_flBotReqReact[b][e] = random_float(g_flReactMin, g_flReactMax) + airBonus;
						}
						else
						{
							g_flBotReqReact[b][e] = random_float(g_flReactMin * 0.45, g_flReactMax * 0.55);
						}
					}
					g_flBotLastSeen[b][e] = now;
				}
			}
		}
	}
}

// =============================================================================
// ANTI-CAMP & ANTI-CROUCH SUPERVISOR (0.25s)
// Also monitors amx_gamemode switches so YaPB settings stay authoritative!
// =============================================================================
stock bool:CanBotStand(id, const Float:org[3], flags)
{
	new Float:standOrg[3];
	standOrg[0] = org[0];
	standOrg[1] = org[1];
	standOrg[2] = org[2] + ((flags & FL_DUCKING) ? 18.0 : 0.0);

	new tr = 0;
	engfunc(EngFunc_TraceHull, standOrg, standOrg, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
	{
		if (flags & FL_DUCKING)
		{
			standOrg[2] = org[2] + 20.0;
			engfunc(EngFunc_TraceHull, standOrg, standOrg, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
			if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
				return false;
		}
		else
		{
			return false;
		}
	}
	return true;
}

stock bool:PickBestEscapeDir(id, const Float:org[3], flags, Float:outDir[2])
{
	new Float:start[3];
	start[0] = org[0];
	start[1] = org[1];
	start[2] = org[2] + ((flags & FL_DUCKING) ? 18.0 : 0.0);

	new Float:bestScore = 0.22; // ignore tightly blocked directions (< ~48u)
	new bool:found = false;
	new startAngle = random(8);

	for (new k = 0; k < 8; k++)
	{
		new idx = (startAngle + k) % 8;
		new Float:rad = float(idx) * 0.78539816; // 45 deg steps
		new Float:dx = floatcos(rad, radian);
		new Float:dy = floatsin(rad, radian);

		new Float:endPt[3];
		endPt[0] = start[0] + dx * 220.0;
		endPt[1] = start[1] + dy * 220.0;
		endPt[2] = start[2];

		new tr = 0;
		engfunc(EngFunc_TraceHull, start, endPt, IGNORE_MONSTERS, HULL_HUMAN, id, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac <= bestScore)
			continue;

		// Avoid walking into void pits on maps with deadly trigger_hurt
		if (g_bMapHasVoid && frac >= 0.45)
		{
			new Float:probe[3], Float:down[3];
			probe[0] = start[0] + dx * 100.0;
			probe[1] = start[1] + dy * 100.0;
			probe[2] = start[2] + 8.0;
			down[0]  = probe[0];
			down[1]  = probe[1];
			down[2]  = probe[2] - 420.0;
			engfunc(EngFunc_TraceLine, probe, down, IGNORE_MONSTERS, id, tr);
			new Float:dFrac;
			get_tr2(tr, TR_flFraction, dFrac);
			if (dFrac >= 0.95)
				continue;
		}

		bestScore = frac;
		outDir[0] = dx;
		outDir[1] = dy;
		found = true;
	}
	return found;
}

stock bool:IsBhopOdysseyZeusActive()
{
	static bool:s_bChecked = false;
	static bool:s_bIsMap = false;
	if (!s_bChecked)
	{
		new szMap[32];
		get_mapname(szMap, charsmax(szMap));
		s_bIsMap = (containi(szMap, "bhop_winter_odyssey") != -1);
		s_bChecked = true;
	}
	return (s_bIsMap && GetGameMode() == MODE_DM);
}

public Task_BotSupervisor()
{
	new mode = GetGameMode();
	if (mode != g_iLastMode)
	{
		g_iLastMode = mode;
		remove_task(TASK_MODE_REAPPLY);
		// Wait briefly so mode_coordinator finishes applying mode cvars, then enforce ours
		set_task(0.20, "Task_ModeReapply", TASK_MODE_REAPPLY);
	}

	if (mode == MODE_SCOUTSMAN || IsEndScreenActive() || IsBotsFrozen() || IsBhopOdysseyZeusActive())
		return;

	new bool:antiCamp = (get_pcvar_num(g_pCvarAntiCamp) > 0 && mode != MODE_RETAKE);
	if (!antiCamp)
	{
		for (new i = 1; i <= 32; i++)
			g_bBotPushActive[i] = false;
		return;
	}

	new Float:now = get_gametime();
	new maxp = get_maxplayers();

	for (new i = 1; i <= maxp; i++)
	{
		if (!is_user_alive(i) || !is_user_bot(i))
		{
			g_bBotPushActive[i] = false;
			continue;
		}

		new Float:pos[3];
		pev(i, pev_origin, pos);
		new Float:moved = vector_distance(pos, g_vBotAnchorPos[i]);

		if (moved > 68.0)
		{
			g_vBotAnchorPos[i]  = pos;
			g_flBotAnchorTime[i] = now;
			g_bBotPushActive[i] = false;
			continue;
		}

		if (g_bBotPushActive[i])
		{
			if (now >= g_flBotPushUntil[i])
			{
				g_bBotPushActive[i]  = false;
				g_flBotAnchorTime[i] = now;
			}
			continue;
		}

		new bool:inFight = (now - g_flBotLastEnemySee[i] < 0.65);
		new Float:maxIdle = inFight ? 3.6 : 2.0;

		if (now - g_flBotAnchorTime[i] >= maxIdle)
		{
			new flags = pev(i, pev_flags);
			new Float:dir[2];
			if (PickBestEscapeDir(i, pos, flags, dir))
			{
				g_vBotPushDir[i][0] = dir[0];
				g_vBotPushDir[i][1] = dir[1];
				g_bBotPushActive[i] = true;
				g_flBotPushUntil[i] = now + 1.25;
			}
			else
			{
				g_flBotAnchorTime[i] = now;
			}
		}
	}
}

// =============================================================================
// FM_CmdStart: REACTION GATE + ANTI-CAMP STEERING + ANTI-CORNER-CROUCH
// =============================================================================
stock FindBotCrosshairHuman(bot)
{
	new Float:bEye[3], Float:bOff[3], Float:vAng[3], Float:fwd[3];
	pev(bot, pev_origin, bEye);
	pev(bot, pev_view_ofs, bOff);
	bEye[0] += bOff[0]; bEye[1] += bOff[1]; bEye[2] += bOff[2];
	pev(bot, pev_v_angle, vAng);
	angle_vector(vAng, ANGLEVECTOR_FORWARD, fwd);

	new CsTeams:bTeam = cs_get_user_team(bot);
	new bool:ffa = IsFreeForAll();
	new maxp = get_maxplayers();
	new best = 0;
	new Float:bestDot = 0.94; // ~20 deg cone

	for (new h = 1; h <= maxp; h++)
	{
		if (h == bot || !is_user_alive(h) || is_user_bot(h))
			continue;
		if (!ffa && cs_get_user_team(h) == bTeam)
			continue;

		new Float:hEye[3], Float:hOff[3];
		pev(h, pev_origin, hEye);
		pev(h, pev_view_ofs, hOff);
		hEye[0] += hOff[0]; hEye[1] += hOff[1]; hEye[2] += hOff[2];

		new Float:dx = hEye[0] - bEye[0];
		new Float:dy = hEye[1] - bEye[1];
		new Float:dz = hEye[2] - bEye[2];
		new Float:d  = floatsqroot(dx*dx + dy*dy + dz*dz);
		if (d < 1.0)
			continue;

		new Float:dot = (dx*fwd[0] + dy*fwd[1] + dz*fwd[2]) / d;
		if (dot > bestDot)
		{
			bestDot = dot;
			best = h;
		}
	}
	return best;
}

public Fwd_CmdStart_Pre(id, uc_handle, seed)
{
	new mode = GetGameMode();
	if (mode == MODE_SCOUTSMAN || IsEndScreenActive() || IsBotsFrozen() || IsBhopOdysseyZeusActive())
		return FMRES_IGNORED;
	if (!is_user_alive(id) || !is_user_bot(id))
		return FMRES_IGNORED;

	new Float:now = get_gametime();
	new buttons = get_uc(uc_handle, UC_Buttons);
	new bool:modified = false;

	// 1. Human-like reaction delay gate (never freezes movement or turning!)
	if (g_bUseReactGate && (buttons & IN_ATTACK))
	{
		new human = FindBotCrosshairHuman(id);
		if (human > 0 && BotCanSeeTarget(id, human, true))
		{
			if (now - g_flBotLastSeen[id][human] > 0.55)
			{
				g_flBotSawTime[id][human] = now;
				new Float:airBonus = (pev(human, pev_flags) & FL_ONGROUND) ? 0.0 : 0.10;
				g_flBotReqReact[id][human] = random_float(g_flReactMin, g_flReactMax) + airBonus;
				g_flBotLastSeen[id][human] = now;
			}
			if (now - g_flBotSawTime[id][human] < g_flBotReqReact[id][human])
			{
				buttons &= ~IN_ATTACK;
				modified = true;
			}
		}
	}

	// 2. Anti-camp steering & anti-corner-crouch (DM / Escalation / Snowball)
	new bool:antiCamp = (get_pcvar_num(g_pCvarAntiCamp) > 0 && mode != MODE_RETAKE);
	if (antiCamp)
	{
		new flags = pev(id, pev_flags);
		new bool:isDuck = bool:((buttons & IN_DUCK) || (flags & FL_DUCKING));
		if (isDuck)
		{
			if (g_flBotDuckSince[id] <= 0.0)
				g_flBotDuckSince[id] = now;

			new bool:inFight = (now - g_flBotLastEnemySee[id] < 0.60);
			// Stand up immediately if not fighting, crouching > 0.9s, pushed out of corner, or skill < 65
			if ((!inFight || g_bBotPushActive[id] || (now - g_flBotDuckSince[id] > 0.90) || g_iCurSkill < 65))
			{
				new Float:org[3];
				pev(id, pev_origin, org);
				if (CanBotStand(id, org, flags))
				{
					buttons &= ~IN_DUCK;
					if (flags & FL_DUCKING)
					{
						set_pev(id, pev_bInDuck, 0);
						set_pev(id, pev_oldbuttons, pev(id, pev_oldbuttons) & ~IN_DUCK);
					}
					g_flBotDuckSince[id] = 0.0;
					modified = true;
				}
			}
		}
		else
		{
			g_flBotDuckSince[id] = 0.0;
		}

		if (g_bBotPushActive[id] && now < g_flBotPushUntil[id])
		{
			new Float:vAng[3], Float:fwd[3], Float:right[3];
			pev(id, pev_v_angle, vAng);
			vAng[0] = 0.0;
			angle_vector(vAng, ANGLEVECTOR_FORWARD, fwd);
			angle_vector(vAng, ANGLEVECTOR_RIGHT, right);

			new Float:dx = g_vBotPushDir[id][0];
			new Float:dy = g_vBotPushDir[id][1];
			new Float:fDot = dx * fwd[0] + dy * fwd[1];
			new Float:rDot = dx * right[0] + dy * right[1];

			set_uc(uc_handle, UC_ForwardMove, fDot * 250.0);
			set_uc(uc_handle, UC_SideMove, rDot * 250.0);
			buttons &= ~IN_DUCK;
			modified = true;
		}
	}

	if (modified)
	{
		set_uc(uc_handle, UC_Buttons, buttons);
		return FMRES_HANDLED;
	}
	return FMRES_IGNORED;
}

// =============================================================================
// WEAPON PRIMARY ATTACK: PHYSICAL AIM WOBBLE & BURST PACING (ALL 24 GUNS)
// =============================================================================
stock Float:GetWeaponDelayFactor(weaponId)
{
	switch (weaponId)
	{
		case CSW_AWP, CSW_SCOUT, CSW_M3, CSW_XM1014, CSW_G3SG1, CSW_SG550:
			return 1.55;
		case CSW_DEAGLE, CSW_USP, CSW_GLOCK18, CSW_P228, CSW_FIVESEVEN, CSW_ELITE:
			return 1.20;
	}
	return 1.00;
}

public OnWeaponPrimaryAttack_Pre(weapon)
{
	new mode = GetGameMode();
	if (mode == MODE_SCOUTSMAN || mode == MODE_SNOWBALL || IsEndScreenActive() || IsBotsFrozen())
		return HAM_IGNORED;
	if (!pev_valid(weapon))
		return HAM_IGNORED;

	new id = get_pdata_cbase(weapon, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id) || !is_user_bot(id))
		return HAM_IGNORED;

	g_bWobbleActive[id] = false;

	if (g_flWobbleDeg <= 0.005)
		return HAM_IGNORED;

	if (get_pdata_int(weapon, m_fInReload, XO_WEAPON))
		return HAM_IGNORED;
	if (get_pdata_int(weapon, m_iClip, XO_WEAPON) <= 0)
		return HAM_IGNORED;
	if (get_pdata_float(id, m_flNextAttack, XO_PLAYER) > 0.0)
		return HAM_IGNORED;
	if (get_pdata_float(weapon, m_flNextPrimaryAttack, XO_WEAPON) > 0.0)
		return HAM_IGNORED;

	new Float:theta = random_float(0.0, 6.2831853);
	new Float:mag   = floatsqroot(random_float(0.10, 1.0)) * g_flWobbleDeg;

	new Float:curPunch[3];
	pev(id, pev_punchangle, curPunch);

	g_vAddedPunch[id][0] = floatsin(theta, radian) * mag;
	g_vAddedPunch[id][1] = floatcos(theta, radian) * mag;
	g_vAddedPunch[id][2] = 0.0;

	// Account for csdm_core.sma DM Deagle (0.3x) / M3 (0.6x) post-shot punchangle multipliers
	g_flWobbleUndoScale[id] = 1.0;
	if (mode == MODE_DM)
	{
		new wid = cs_get_weapon_id(weapon);
		if (wid == CSW_DEAGLE && g_pCvarDeagleBuff && get_pcvar_num(g_pCvarDeagleBuff) > 0)
		{
			new Float:vel[3];
			pev(id, pev_velocity, vel);
			if (vector_length(vel) < 120.0)
				g_flWobbleUndoScale[id] = 0.3;
		}
		else if (wid == CSW_M3 && g_pCvarShotgunBuff && get_pcvar_num(g_pCvarShotgunBuff) > 0)
		{
			g_flWobbleUndoScale[id] = 0.6;
		}
	}

	curPunch[0] += g_vAddedPunch[id][0];
	curPunch[1] += g_vAddedPunch[id][1];
	set_pev(id, pev_punchangle, curPunch);
	g_bWobbleActive[id] = true;
	return HAM_IGNORED;
}

public OnWeaponPrimaryAttack_Post(weapon)
{
	new mode = GetGameMode();
	if (mode == MODE_SCOUTSMAN || mode == MODE_SNOWBALL || !pev_valid(weapon))
		return;

	new id = get_pdata_cbase(weapon, m_pPlayer, XO_WEAPON);
	if (id < 1 || id > 32 || !is_user_alive(id) || !is_user_bot(id))
		return;

	// Remove ONLY our temporary wobble offset so native weapon recoil stays intact!
	if (g_bWobbleActive[id])
	{
		g_bWobbleActive[id] = false;
		new Float:curPunch[3];
		pev(id, pev_punchangle, curPunch);
		new Float:sc = g_flWobbleUndoScale[id];
		curPunch[0] -= g_vAddedPunch[id][0] * sc;
		curPunch[1] -= g_vAddedPunch[id][1] * sc;
		set_pev(id, pev_punchangle, curPunch);
	}

	// Smooth burst / fire-rate pacing below baseline 50
	if (g_flBurstDelay > 0.005)
	{
		new Float:nextAtk = get_pdata_float(weapon, m_flNextPrimaryAttack, XO_WEAPON);
		if (nextAtk > 0.03)
		{
			new wid = cs_get_weapon_id(weapon);
			new Float:addDelay = g_flBurstDelay * GetWeaponDelayFactor(wid);
			set_pdata_float(weapon, m_flNextPrimaryAttack, floatmin(nextAtk + addDelay, 2.5), XO_WEAPON);
		}
	}
}

// =============================================================================
// TRACE ATTACK & DAMAGE: HS PROBABILITY CAP, REACTION SAFETY NET, DMG SCALING
// =============================================================================
public OnPlayerTraceAttack_Pre(victim, attacker, Float:damage, Float:direction[3], tracehandle, damagebits)
{
	new mode = GetGameMode();
	if (mode == MODE_SCOUTSMAN || mode == MODE_SNOWBALL || IsEndScreenActive() || IsBotsFrozen())
		return HAM_IGNORED;
	if (!(damagebits & DMG_BULLET))
		return HAM_IGNORED;
	if (attacker < 1 || attacker > 32 || victim < 1 || victim > 32 || attacker == victim)
		return HAM_IGNORED;
	if (!is_user_connected(attacker) || !is_user_connected(victim))
		return HAM_IGNORED;
	if (!is_user_bot(attacker))
		return HAM_IGNORED;

	// Safety net: block instant 0ms shot against a human if still inside reaction window
	if (g_bUseReactGate && !is_user_bot(victim))
	{
		new Float:now = get_gametime();
		if (now - g_flBotLastSeen[attacker][victim] <= 0.55 &&
			now - g_flBotSawTime[attacker][victim] < g_flBotReqReact[attacker][victim])
		{
			return HAM_SUPERCEDE;
		}
	}

	// Cap headshot rate smoothly BEFORE CS 1.6 applies 4x headshot multiplier
	if (g_flHsKeepProb < 0.999 && get_tr2(tracehandle, TR_iHitgroup) == HIT_HEAD)
	{
		if (random_float(0.0, 1.0) >= g_flHsKeepProb)
		{
			set_tr2(tracehandle, TR_iHitgroup, HIT_CHEST);
		}
	}
	return HAM_IGNORED;
}

public OnPlayerTakeDamage_Pre(victim, inflictor, attacker, Float:damage, damagebits)
{
	new mode = GetGameMode();
	if (mode == MODE_SCOUTSMAN || mode == MODE_SNOWBALL || IsEndScreenActive() || IsBotsFrozen())
		return HAM_IGNORED;
	if (g_flDmgMult >= 0.999)
		return HAM_IGNORED;
	if (!(damagebits & DMG_BULLET))
		return HAM_IGNORED;
	if (attacker < 1 || attacker > 32 || victim < 1 || victim > 32 || attacker == victim)
		return HAM_IGNORED;
	if (!is_user_connected(attacker) || !is_user_connected(victim))
		return HAM_IGNORED;

	// Gentle forgiving damage scaling strictly vs human players (never > 1.0x!)
	if (is_user_bot(attacker) && !is_user_bot(victim) && damage > 0.0)
	{
		SetHamParamFloat(4, floatmax(1.0, damage * g_flDmgMult));
	}
	return HAM_IGNORED;
}
