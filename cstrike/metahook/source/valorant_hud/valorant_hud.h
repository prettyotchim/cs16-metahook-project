#pragma once

#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>

#define MAX_PLAYERS 33

struct ValorantPlayerInfo
{
	bool active;
	bool alive;
	int team;           // 1 = T, 2 = CT, 3 = Spectator
	int health;         // 0 - 100
	int frags;
	int deaths;
	bool hasC4;
	bool isVIP;
	char name[32];
	float origin[3];
	float angles[3];
	float lastUpdateTime;
};

struct ValorantKillNotice
{
	char killer[32];
	char victim[32];
	char weapon[32];
	int killerId;       // Player entity index (1..32), 0 if world/unknown
	int victimId;       // Player entity index (1..32)
	int killerTeam;
	int victimTeam;
	bool isHeadshot;
	bool isKillerLocal; // True if killer is the local player
	int streak;         // Kill streak count in the round (1..5+)
	float timestamp;
	bool isKillerBot;   // True if killer is an automated bot
	bool isVictimBot;   // True if victim is an automated bot
};

#define MAX_KILL_NOTICES 8

struct ValorantCombatReport
{
	bool active;
	int killerId;
	char killerName[32];
	int killerTeam;
	char killerWeapon[32];
	bool isHeadshot;
	int dmgDealt;          // Damage dealt to killer (e.g. 120)
	int hitsDealt;         // Hits dealt to killer (e.g. 4)
	int killerRemainingHp; // Killer HP remaining (e.g. 30)
	int killerArmor;       // Killer Armor remaining
	int dmgTaken;          // Damage taken from killer (e.g. 150)
	int hitsTaken;         // Hits taken from killer (e.g. 3)
	float showTime;        // Client time when shown
	float duration;        // Display duration
};

struct ValorantVipBountyState
{
	bool active;
	int targetEnt;
	float timeLeft;
	float maxTime;
	int streak;
	int mapRecord;
	float lastUpdateTime;
};

struct ValorantRetakeState
{
	bool active;
	char site[8];          // "A" or "B"
	int aliveBots;
	float bombLeft;
	int wins;
	int streak;
	int state;             // 0=idle, 1=live, 2=round_end
	float lastUpdateTime;
};

struct ValorantEscalationState
{
	bool active;
	int wave;              // 1..5
	int aliveBots;
	int streak;
	int bestStreak;
	int state;             // 0=idle, 1=fighting, 2=intermission
	float lastUpdateTime;
};

struct ValorantScoutsmanState
{
	bool active;
	bool ffa;
	int scoreCT;
	int scoreT;
	int myFrags;
	int gravity;
	int players;
	float lastUpdateTime;
};

#define SNOW_MAX_GIFTS 4

struct ValorantSnowGift
{
	int type; // 0=bomb, 1=cocoa, 2=fireworks, 3=snowman
	float origin[3];
};

struct ValorantSnowballState
{
	bool active;
	bool ffa;
	int scoreCT;
	int scoreT;
	int scoreLimit;
	int myFrags;
	bool hillEnabled;
	char zoneName[32];
	int hillOwner;       // 0=neutral, 1=T, 2=CT, 3=contested
	int capturePct;      // -100 (T) .. 0 .. +100 (CT)
	bool inZone;
	int rotateSec;
	float hillOrigin[3];
	int activeEvent;     // 0=none, 1=blizzard, 2=gift rain, 3=bomb fever, 4=fireworks, 5=santa
	int eventLeft;
	bool infBombs;
	bool isSanta;
	int bombs;
	int bombMax;
	float bombCd;        // seconds until next auto-recharge (0 if ready)
	int cocoa;
	int fireworks;
	int snowmen;
	float snowmanCd;     // seconds until auto-recharge (0 if ready)
	int chargePct;       // 0..100 LMB ice shot charge
	int giftCount;
	ValorantSnowGift gifts[SNOW_MAX_GIFTS];
	float lastUpdateTime;
};

#define ENDSCREEN_MAX_SLOTS 5
#define MAPVOTE_MAX_MAPS    3

struct ValorantMapVoteState
{
	bool active;
	bool revealing;
	bool preview;
	float startTime;
	float duration;
	int count;
	char maps[MAPVOTE_MAX_MAPS][64];
	int votes[MAX_PLAYERS]; // -1 = not voted, 0..2 = map slot
	int localChoice;        // -1 = not voted, 0..2 = map slot
	int winnerIdx;          // -1 = pending, 0..2 = winner slot
	char winnerMap[64];
};

struct ValorantEndScreenSlot
{
	int playerId;
	float origin[3]; // Floor point right under player's feet
	int frags;
	int deaths;
	int animId;      // Custom client-side bone emote (0..4)
};

struct ValorantEndScreenState
{
	bool active;
	float startTime;
	float duration;
	float camOrigin[3];
	float camLook[3];
	float camAngles[3];
	char nextMap[64];
	int count;
	ValorantEndScreenSlot slots[ENDSCREEN_MAX_SLOTS];
};

struct ValorantHUDState
{
	// Local player state
	int health;
	int armor;
	int clip;
	int ammoReserve;
	int ammoByIndex[32];
	float speed2D;
	int moveKeys;       // Bitmask: 1=W, 2=S, 4=A, 8=D
	int weaponId;
	char weaponName[32];
	int money;
	bool isAlive;
	bool isSpectating;
	int specMode;
	int specTarget;
	float fov;

	// Match state
	int scoreT;
	int scoreCT;
	int roundTimeSeconds;
	float roundTimeReceived;
	bool bombPlanted;
	float bombPlantTime;
	float bombDefuseProgress;

	// Players
	ValorantPlayerInfo players[MAX_PLAYERS];
	int playerRoundKills[MAX_PLAYERS];

	// Kill notices
	ValorantKillNotice killNotices[MAX_KILL_NOTICES];
	int killNoticeCount;

	// Radar positions from user messages
	float radarPos[MAX_PLAYERS][3];
	float radarUpdateTime[MAX_PLAYERS];

	// Combat report upon death
	ValorantCombatReport combatReport;

	// Mode & DM Upgrade HUD states (VIPB, RETK, ESCA, SCOT, SNOW)
	ValorantVipBountyState vipBounty;
	ValorantRetakeState retake;
	ValorantEscalationState escalation;
	ValorantScoutsmanState scoutsman;
	ValorantSnowballState snowball;

	// CS2 End-of-Match Top-5 lineup state (ENDM)
	ValorantEndScreenState endScreen;

	// Classic CS 1.6 Post-EndScreen 3-Map Vote overlay state (MVOT)
	ValorantMapVoteState mapVote;
};

extern ValorantHUDState g_HUDState;

// CVars
extern cvar_t *vh_enable;
extern cvar_t *vh_hide_default;
extern cvar_t *vh_scale;
extern cvar_t *vh_minimap;
extern cvar_t *vh_minimap_size;
extern cvar_t *vh_minimap_zoom;
extern cvar_t *vh_pink_r;
extern cvar_t *vh_pink_g;
extern cvar_t *vh_pink_b;
extern cvar_t *vh_accent_r;
extern cvar_t *vh_accent_g;
extern cvar_t *vh_accent_b;
extern cvar_t *vh_ammo_offset_x;
extern cvar_t *vh_menu_override;
extern cvar_t *vh_killfeed;
extern cvar_t *vh_killfeed_alpha;
extern cvar_t *vh_killfeed_avatars;
extern cvar_t *vh_killfeed_streaks;
extern cvar_t *vh_killfeed_me_name;
extern cvar_t *vh_killfeed_pvp_highlight;
extern cvar_t *vh_killfeed_time;
extern cvar_t *vh_killfeed_max;
extern cvar_t *vh_combatreport;
extern cvar_t *vh_combatreport_time;
extern cvar_t *vh_combatreport_pos_y;
extern cvar_t *vh_combatreport_show_enemy_hp;
extern cvar_t *vh_menu_key;
extern cvar_t *vh_debug;
extern cvar_t *vh_scoreboard;
extern cvar_t *vh_dm_topbar;
extern cvar_t *vh_dm_timer;
extern cvar_t *vh_endscreen;
extern cvar_t *mm_lang;

bool ValorantHUD_IsEnglish(void);
const char* VHLoc(const char* ru, const char* en);

extern bool g_bSideMenuOpen;
extern float g_flMenuExpireTime;
extern float g_flMenuCloseTime;

// Scoreboard states
extern bool g_bMatchScoreboardOpen;
extern bool g_bAllTimeScoreboardOpen;

bool ValorantHUD_IsMatchScoreboardOpen(void);
bool ValorantHUD_IsAllTimeScoreboardOpen(void);
bool ValorantHUD_IsScoreboardCursorActive(void);
void ValorantHUD_OpenAllTimeScoreboard(void);
void ValorantHUD_CloseAllTimeScoreboard(void);

// Lifecycle
void ValorantHUD_Init(void);
void ValorantHUD_VidInit(void);
void ValorantHUD_Reset(void);
void ValorantHUD_Shutdown(void);
void ValorantHUD_LoadClient(void);
void ValorantHUD_SaveConfig(void);
void ValorantHUD_LoadConfig(void);

void ValorantHUD_UpdateClientData(struct client_data_s *cdata, float flTime);
void ValorantHUD_TxferPredictionData(struct clientdata_s *pcd);
void ValorantHUD_UpdateSimVel(const float simvel[3]);
void ValorantHUD_UpdateMoveKeys(const struct usercmd_s *cmd);
void ValorantHUD_Redraw(float time, int intermission);

int  ValorantHUD_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void ValorantHUD_MouseEvent(int mstate);
void ValorantHUD_Accumulate(void);
void ValorantHUD_CreateMove(float frametime, struct usercmd_s *cmd, int active);
void ValorantHUD_DirectorMessage(int iSize, void *pbuf);

bool ValorantEndScreen_IsActive(void);
void ValorantEndScreen_CalcRefdef(struct ref_params_s *pparams);
bool ValorantEndScreen_GetLocalLookAngles(float out[3]);
int  ValorantEndScreen_FindSlotByPlayerId(int playerId);
void ValorantEndScreen_GetSlotFacingYaw(int slotIdx, float &outYaw);
void ValorantEndScreen_GetSlotFeetWorld(int slotIdx, float outFeet[3]);
void ValorantEndScreen_ApplyBoneEmote(int slotIdx, void *pHdrVoid, float (*boneMat)[3][4]);
void ValorantEndScreen_ResetDebugLog(void);

bool ValorantMapVote_IsActive(void);
bool ValorantMapVote_IsCursorActive(void);
bool ValorantMapVote_IsPreview(void);
void ValorantMapVote_CastVote(int slot);
void ValorantMapVote_CancelPreview(void);
void ValorantMapVote_Close(void);

bool ValorantHUD_IsPlayerBot(int playerIndex);
void ValorantHUD_AddKillNotice(const char* killer, const char* victim, const char* weapon, int killerId, int victimId, int kTeam, int vTeam, bool isHs, bool isLocal, int streak, int isKillerBot = -1, int isVictimBot = -1);
unsigned int ValorantHUD_GetPlayerAvatar(int playerIndex, bool* pIsBot);
unsigned int ValorantHUD_GetAvatarBySteamID(uint64 steamId);


