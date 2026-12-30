#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdbool.h>

struct usercmd_s;

#define MASTER_MENU_DEFAULT_KEY 0x4C // 'L' key
#define MASTER_MENU_DEBOUNCE_MS 150

struct MasterMenuSettings
{
    int  menu_key;
    int  menu_key_mods; // 1=Ctrl, 2=Shift, 4=Alt
    bool dark_theme;
    int  active_tab;
    int  language; // 0 = RU, 1 = EN

    // Skins persistence
    bool auto_deploy_skins;
    bool auto_kill_skins;
    int  skin_rot_deploy_slots; // bitmask: 1=Rifles, 2=Pistols, 4=Knives (default 7)
    int  skin_rot_kill_slots;   // bitmask: 1=Rifles, 2=Pistols, 4=Knives (default 7)
    int  skin_rot_kill_any;     // 0=Kill weapon only, 1=Any kill (default 0)
    int  skin_rot_order;        // 0=Sequential, 1=Random (default 0)
    int  selected_skin_cat;
    int  selected_skin_idx;
    int  selected_skin_collection; // 0 = Valorant, 1 = CS 2, 2 = CS 1.6
    char inspect_key[32]; // Default "f"
    int  righthand;       // 1 = right hand (default), 0 = left hand

    // VAC Shield Protection
    bool block_vac;
    bool vac_block_sound;
    bool vac_emergency_disconnect;
};

extern struct MasterMenuSettings g_MasterSettings;

inline const char* Loc(const char* ru, const char* en)
{
    return (g_MasterSettings.language == 1) ? en : ru;
}

void MasterMenu_Init(void);
void MasterMenu_Shutdown(void);
void MasterMenu_Toggle(void);
void MasterMenu_Open(void);
void MasterMenu_Close(void);
bool MasterMenu_IsOpen(void);
int  MasterMenu_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void MasterMenu_RegisterCommands(void);
void MasterMenu_SaveConfig(void);
void MasterMenu_LoadConfig(void);
void MasterMenu_MarkDirty(bool bImmediate = false);
void MasterMenu_CheckAutoSave(void);

const char* MasterMenu_GetEquippedSkin(const char* weaponId);
void MasterMenu_SetEquippedSkin(const char* weaponId, const char* skinId);
void MasterMenu_ApplyEquippedSkins(void);

// Skin rotation & pool API
bool MasterMenu_IsSkinPoolConfigured(const char* weaponId);
void MasterMenu_InitSkinPool(const char* weaponId, const char* const* skinIds, int count);
bool MasterMenu_IsSkinInPool(const char* weaponId, const char* skinId);
void MasterMenu_SetSkinInPool(const char* weaponId, const char* skinId, bool inPool);
void MasterMenu_SetSkinPoolBulk(const char* weaponId, const char* const* skinIds, int count, bool inPool);
int  MasterMenu_GetSkinPoolCount(const char* weaponId);
void MasterMenu_SendSkinRotationConfig(void);
void MasterMenu_SendSkinPool(const char* weaponId);
void MasterMenu_SendAllSkinPools(void);

// Weapon Inspection (csldr lookat) API
struct local_state_s;
void MasterMenu_SetInspectKey(const char* key);
void MasterMenu_ApplyInspectKey(void);
void MasterMenu_TriggerInspect(void);
void MasterMenu_InspectThink(void);
void MasterMenu_ResetInspect(void);
void MasterMenu_PostRunCmd(struct local_state_s *from, struct local_state_s *to, struct usercmd_s *cmd, int runfuncs, double time, unsigned int random_seed);

// VAC Shield API
void MasterMenu_InitVACShield(void);
void MasterMenu_ShutdownVACShield(void);
bool MasterMenu_CheckServerVAC(const char* address, bool& outHasVAC, char* outServerName, size_t maxNameLen);
void MasterMenu_CheckInGameVAC(void);
bool MasterMenu_IsVACBlockedRecently(void);
const char* MasterMenu_GetLastBlockedServer(void);
const char* MasterMenu_GetLastBlockedName(void);
float MasterMenu_GetLastBlockedTime(void);
bool  MasterMenu_IsCurrentServerVAC(void);
int   MasterMenu_GetTotalVACBlocks(void);

// Server Abilities API
#define NUM_SERVER_ABILITIES 6

struct ServerAbility
{
    const char* id;
    const char* name;
    const char* name_en;
    const char* cmd;
    const char* defaultKey;
    char boundKey[32];
    const char* desc;
    const char* desc_en;
    const char* cooldown;
    const char* cooldown_en;
    const char* mechanics;
    const char* mechanics_en;
    const char* icon;
};

extern struct ServerAbility g_ServerAbilities[NUM_SERVER_ABILITIES];
void MasterMenu_InitAbilities(void);
void MasterMenu_ApplyAbilities(void);
void MasterMenu_SetAbilityBind(int idx, const char* key);
void MasterMenu_ResetAbilityBinds(void);
void MasterMenu_SyncThirdPersonFromAbility(const char* keyName);
void MasterMenu_SyncThirdPersonFromVK(int vk);
int  GoldSrcKeyToVirtualKey(const char* keyName);

// Click SFX & Post-init / Mode Sync helpers
void MasterMenu_PlayClickSFX(void);
void MasterMenu_SendWeaponsSync(void);
void MasterMenu_PostInitSync(void);
void MasterMenu_UpdateMenuOpenCVar(bool waitingForBind);

// Server-authoritative Match Duration & Bot AI sync API
bool MasterMenu_HasServerTimelimits(void);
int  MasterMenu_GetModeTimelimit(int modeIdx, const char* fallbackCvar, int defVal);
void MasterMenu_SetModeTimelimitLocal(int modeIdx, int mins);

bool MasterMenu_HasServerDefaultBots(void);
int  MasterMenu_GetDefaultBots(int defVal);
void MasterMenu_SetDefaultBotsLocal(int count);

bool MasterMenu_HasServerBotAI(void);
int  MasterMenu_GetBotSkill(int defVal);
bool MasterMenu_GetBotAntiCamp(bool defVal);
int  MasterMenu_GetBotPersonality(int defVal);
void MasterMenu_SetBotAILocal(int skill, int antiCamp, int personality);

// Weapon handedness (cl_righthand, default right = 1)
void MasterMenu_SetRightHand(bool rightHand, bool saveConfig = true);
void MasterMenu_ApplyRightHand(void);

// Custom FOV API
void MasterMenu_ApplyCustomFOV(void);

// Bunnyhop API
void MasterMenu_ApplyBhop(void);

// High-Ping Prediction & Smart Weapon Switch API
struct playermove_s;
void MasterMenu_PrePlayerMove(struct playermove_s *ppmove, int server);
void MasterMenu_PostPlayerMove(struct playermove_s *ppmove, int server);

// Auto Double-Duck / Ground Strafe (GS / SGS) API
void MasterMenu_CreateMoveDDRun(float frametime, struct usercmd_s *cmd, int active);
void MasterMenu_ResetDDRun(void);
const char* MasterMenu_GetSkinViewModelPath(const char* weaponId, const char* skinId);
bool MasterMenu_GetSkinPaintInfo(const char* weaponId, const char* skinId, const char** outMdlPath, const char** outPaintPath, unsigned int* outSlotMask);
void MasterMenu_DirectorMessage(int iSize, void* pbuf);
struct cl_entity_s;
bool MasterMenu_BeginViewModelPaintOverride(struct cl_entity_s* entity);
void MasterMenu_EndViewModelPaintOverride(void);

// Snapshot CVar iteration helpers (used by master_demos.cpp)
int         MasterMenu_GetSnapshotCVarCount(void);
const char* MasterMenu_GetSnapshotCVarName(int idx);
const char* MasterMenu_GetSnapshotCVarDefault(int idx);
const char* GoldSrcKeyToName(int keynum, char *buf, size_t bufSize);

// Demo playback viewmodel handedness fix (fixes stuck g_bWeaponIsKnife byte in client_orig.dll during playdemo)
bool MasterMenu_BeginDemoHandednessFix(struct cl_entity_s* entity);
void MasterMenu_EndDemoHandednessFix(void);
