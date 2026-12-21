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
    int  selected_skin_cat;
    int  selected_skin_idx;
    char inspect_key[32]; // Default "f"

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

// Custom FOV API
void MasterMenu_ApplyCustomFOV(void);

// Bunnyhop API
void MasterMenu_ApplyBhop(void);
