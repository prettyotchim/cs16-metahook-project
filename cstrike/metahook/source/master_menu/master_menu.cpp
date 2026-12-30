#include "master_menu.h"
#include "master_menu_gui.h"
#include "master_demos.h"
#include "player_preview.h"
#include "master_theme.h"
#include "plugins.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <cvardef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <string>
#include <algorithm>
#include <in_buttons.h>
#include <com_model.h>
#include <event_api.h>
#include <usercmd.h>
#include <pm_defs.h>
#include <pm_movevars.h>
#include <r_studioint.h>
#include <math.h>
#include <vector>
#include "model_renderer.h"
#include "HLSDK/engine/studio.h"
#include <GL/gl.h>

struct MasterMenuSettings g_MasterSettings = {
    MASTER_MENU_DEFAULT_KEY, // 0x4C ('L')
    0,                       // No modifier keys
    false,                   // Milky Beige Luxury default
    0,                       // Tab 0 default (Crosshair)
    0,                       // language = 0 (RU default, 1 = EN)
    false,                   // auto_deploy_skins
    false,                   // auto_kill_skins
    7,                       // skin_rot_deploy_slots (Rifles|Pistols|Knives)
    7,                       // skin_rot_kill_slots (Rifles|Pistols|Knives)
    0,                       // skin_rot_kill_any (0 = Kill weapon only, 1 = Any kill)
    0,                       // skin_rot_order (0 = Sequential, 1 = Random)
    0,                       // selected_skin_cat
    0,                       // selected_skin_idx
    0,                       // selected_skin_collection (0 = Valorant, 1 = CS 2, 2 = CS 1.6)
    "f",                     // inspect_key (default "f")
    1,                       // righthand (1 = right default, 0 = left)
    true,                    // block_vac (true by default)
    true,                    // vac_block_sound (true by default)
    true                     // vac_emergency_disconnect (true by default)
};

struct ServerAbility g_ServerAbilities[NUM_SERVER_ABILITIES] = {
    {
        "phase",
        "Рывок",
        "Dash",
        "ability_phase",
        "q",
        "q",
        "", "", "", "", "", "", "⚡"
    },
    {
        "push",
        "Высокий прыжок",
        "High Jump",
        "ability_push",
        "shift",
        "shift",
        "", "", "", "", "", "", "▲"
    },
    {
        "teleport",
        "Телепорт",
        "Teleport",
        "ability_teleport",
        "v",
        "v",
        "", "", "", "", "", "", "✦"
    },
    {
        "wall",
        "Стенка",
        "Wall",
        "ability_wall",
        "z",
        "z",
        "", "", "", "", "", "", "█"
    },
    {
        "recall",
        "Назад во времени",
        "Recall",
        "ability_recall",
        "c",
        "c",
        "", "", "", "", "", "", "↺"
    },
    {
        "thirdperson",
        "3-е лицо",
        "3rd Person",
        "spec_tp_toggle",
        "e",
        "e",
        "", "", "", "", "", "", "👁"
    }
};

static bool s_bMenuOpen = false;
static DWORD s_dwLastToggleTime = 0;
static DWORD s_dwLastClickSfxTime = 0;
static bool s_bPostConfigSynced = false;
static bool s_bTpBindMigratedDirty = false;

// Auto-save debounce state
static bool s_bConfigDirty = false;
static DWORD s_dwDirtyTime = 0;
#define MASTER_MENU_AUTOSAVE_DEBOUNCE_MS 150

// Skin mapping per weapon
struct EquippedSkinEntry {
    char weaponId[32];
    char skinId[64];
};
static EquippedSkinEntry s_EquippedSkins[16];
static int s_NumEquippedSkins = 0;

// Dynamic rotation skin pools per weapon
struct SkinPoolEntry {
    char weaponId[32];
    bool configured;
    int  count;
    char skinIds[160][64];
};
static SkinPoolEntry s_SkinPools[16];
static int s_NumSkinPools = 0;

// Server-synced active skins (updated by SK: director messages from custom_fog.sma)
static EquippedSkinEntry s_ServerSyncedSkins[16];
static int s_NumServerSyncedSkins = 0;

// Server-authoritative Match Duration (MTIM:) & Bot AI (BTAI:) state
static bool  s_bHasServerTimelimits = false;
static int   s_ServerModeTimelimits[4] = { 10, 10, 10, 10 };
static int   s_iServerTimelimitRev = -1;
static DWORD s_dwLastTimelimitLocalEditTick[4] = { 0, 0, 0, 0 };
static bool  s_bLastTimelimitLocalEditValid[4] = { false, false, false, false };

static bool  s_bHasServerDefaultBots = false;
static int   s_ServerDefaultBots = 10;
static int   s_iServerDefaultBotsRev = -1;
static DWORD s_dwLastDefaultBotsLocalEditTick = 0;
static bool  s_bLastDefaultBotsLocalEditValid = false;

static bool  s_bHasServerBotAI = false;
static int   s_ServerBotSkill = 50;
static int   s_ServerBotAntiCamp = 1;
static int   s_ServerBotPersonality = 2;
static int   s_iServerBotAiRev = -1;
static DWORD s_dwLastBotAiLocalEditTick = 0;
static bool  s_bLastBotAiLocalEditValid = false;

static void ResetServerSyncedMatchAndBotState(void)
{
    s_bHasServerTimelimits = false;
    s_iServerTimelimitRev = -1;
    for (int i = 0; i < 4; i++)
    {
        s_dwLastTimelimitLocalEditTick[i] = 0;
        s_bLastTimelimitLocalEditValid[i] = false;
    }

    s_bHasServerDefaultBots = false;
    s_iServerDefaultBotsRev = -1;
    s_dwLastDefaultBotsLocalEditTick = 0;
    s_bLastDefaultBotsLocalEditValid = false;

    s_bHasServerBotAI = false;
    s_iServerBotAiRev = -1;
    s_dwLastBotAiLocalEditTick = 0;
    s_bLastBotAiLocalEditValid = false;
}

bool MasterMenu_HasServerTimelimits(void)
{
    return s_bHasServerTimelimits;
}

int MasterMenu_GetModeTimelimit(int modeIdx, const char* fallbackCvar, int defVal)
{
    if (s_bHasServerTimelimits && modeIdx >= 0 && modeIdx < 4)
        return s_ServerModeTimelimits[modeIdx];

    if (fallbackCvar && gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(fallbackCvar);
        if (cv) return (int)(cv->value + 0.5f);
    }
    return defVal;
}

void MasterMenu_SetModeTimelimitLocal(int modeIdx, int mins)
{
    if (modeIdx < 0 || modeIdx >= 4) return;
    if (mins < 5) mins = 5;
    if (mins > 10) mins = 10;
    s_ServerModeTimelimits[modeIdx] = mins;
    s_dwLastTimelimitLocalEditTick[modeIdx] = GetTickCount();
    s_bLastTimelimitLocalEditValid[modeIdx] = true;
}

bool MasterMenu_HasServerDefaultBots(void)
{
    return s_bHasServerDefaultBots;
}

int MasterMenu_GetDefaultBots(int defVal)
{
    if (s_bHasServerDefaultBots)
        return s_ServerDefaultBots;

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("dm_default_bots");
        if (cv) return (int)(cv->value + 0.5f);
    }
    return defVal;
}

void MasterMenu_SetDefaultBotsLocal(int count)
{
    if (count < 0) count = 0;
    if (count > 20) count = 20;
    s_ServerDefaultBots = count;
    s_dwLastDefaultBotsLocalEditTick = GetTickCount();
    s_bLastDefaultBotsLocalEditValid = true;
}

bool MasterMenu_HasServerBotAI(void)
{
    return s_bHasServerBotAI;
}

int MasterMenu_GetBotSkill(int defVal)
{
    if (s_bHasServerBotAI)
        return s_ServerBotSkill;

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("bot_skill");
        if (cv) return (int)(cv->value + 0.5f);
    }
    return defVal;
}

bool MasterMenu_GetBotAntiCamp(bool defVal)
{
    if (s_bHasServerBotAI)
        return (s_ServerBotAntiCamp != 0);

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("bot_anticamp");
        if (cv) return (cv->value > 0.0f);
    }
    return defVal;
}

int MasterMenu_GetBotPersonality(int defVal)
{
    if (s_bHasServerBotAI)
        return s_ServerBotPersonality;

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("bot_personality");
        if (cv) return (int)(cv->value + 0.5f);
    }
    return defVal;
}

void MasterMenu_SetBotAILocal(int skill, int antiCamp, int personality)
{
    if (skill < 1) skill = 1;
    if (skill > 100) skill = 100;
    antiCamp = antiCamp ? 1 : 0;
    if (personality < 0) personality = 0;
    if (personality > 2) personality = 2;

    s_ServerBotSkill = skill;
    s_ServerBotAntiCamp = antiCamp;
    s_ServerBotPersonality = personality;
    s_dwLastBotAiLocalEditTick = GetTickCount();
    s_bLastBotAiLocalEditValid = true;
}

// Viewmodel live BMP paint override via direct mstudiotexture_t::index swap
// (bypasses glBindTexture vs glBindTextureEXT, hw.dll currenttexture cache, and csldr GL pointers)
static bool              s_bVmPaintOverrideActive = false;
static mstudiotexture_t* s_pVmOverrideTexTable = NULL;
static int               s_VmOverrideSlots[16] = { 0 };
static int               s_VmOverrideOrigIndices[16] = { 0 };
static int               s_iVmOverrideSlotCount = 0;

// Temporary lightweight state-change log for live paint/sound verification
static int s_iPaintDebugLines = 0;
static std::vector<std::string> s_LoggedDebugKeys;

static void PaintDebugLog(const char* fmt, ...)
{
    if (s_iPaintDebugLines >= 120)
        return;
    FILE* f = fopen("cstrike/metahook/paint_debug.log", (s_iPaintDebugLines == 0) ? "w" : "a");
    if (!f) f = fopen("metahook/paint_debug.log", (s_iPaintDebugLines == 0) ? "w" : "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
    s_iPaintDebugLines++;
}

static bool ShouldLogDebugKey(const std::string& key)
{
    for (size_t i = 0; i < s_LoggedDebugKeys.size(); ++i)
    {
        if (s_LoggedDebugKeys[i] == key)
            return false;
    }
    if (s_LoggedDebugKeys.size() < 80)
        s_LoggedDebugKeys.push_back(key);
    return true;
}

// Client-side EV_PlaySound redirection for CS:GO/CS2 custom skin firing sounds
typedef void (*PFN_EV_PlaySound_t)(int ent, float* origin, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch);
static PFN_EV_PlaySound_t s_pfnOrig_EV_PlaySound = NULL;
static event_api_t*       s_pHookedEventAPI = NULL;

static bool PathContainsICase(const char* hay, const char* needle)
{
    if (!hay || !needle) return false;
    size_t nlen = strlen(needle);
    for (const char* p = hay; *p; ++p)
    {
        size_t i = 0;
        while (i < nlen && p[i])
        {
            char ca = (p[i] == '\\') ? '/' : (char)tolower((unsigned char)p[i]);
            char cb = (needle[i] == '\\') ? '/' : (char)tolower((unsigned char)needle[i]);
            if (ca != cb) break;
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

static void Hook_EV_PlaySound(int ent, float* origin, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch)
{
    const char* outSample = sample;
    if (sample && sample[0] && gEngfuncs.GetLocalPlayer && gEngfuncs.GetViewModel)
    {
        cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
        if (pLocal && ent == pLocal->index)
        {
            cl_entity_t* vm = gEngfuncs.GetViewModel();
            const char* mname = (vm && vm->model) ? vm->model->name : NULL;
            if (mname && PathContainsICase(mname, "custom_skins/"))
            {
                if (PathContainsICase(mname, "deagle/csgo_") &&
                    (_stricmp(sample, "weapons/deagle-1.wav") == 0 || _stricmp(sample, "weapons/deagle-2.wav") == 0))
                {
                    outSample = "weapons/csgo_fire/deagle_fire.wav";
                }
                else if (PathContainsICase(mname, "ak47/csgo_") &&
                         (_stricmp(sample, "weapons/ak47-1.wav") == 0 || _stricmp(sample, "weapons/ak47-2.wav") == 0))
                {
                    outSample = "weapons/csgo_fire/ak_fire.wav";
                }
                else if (PathContainsICase(mname, "awp/csgo_") &&
                         _stricmp(sample, "weapons/awp1.wav") == 0)
                {
                    outSample = "weapons/csgo_fire/awp_fire.wav";
                }
                else if (PathContainsICase(mname, "glock18/csgo_") &&
                         (_stricmp(sample, "weapons/glock18-1.wav") == 0 || _stricmp(sample, "weapons/glock18-2.wav") == 0))
                {
                    outSample = "weapons/csgo_fire/glock18_fire.wav";
                }
                else if (PathContainsICase(mname, "usp/csgo_"))
                {
                    if (_stricmp(sample, "weapons/usp1.wav") == 0 || _stricmp(sample, "weapons/usp2.wav") == 0)
                        outSample = "weapons/csgo_fire/usp_fire_silencer.wav";
                    else if (_stricmp(sample, "weapons/usp_unsil-1.wav") == 0 || _stricmp(sample, "weapons/usp_unsil-2.wav") == 0)
                        outSample = "weapons/csgo_fire/usp_fire.wav";
                }

                if (outSample != sample)
                {
                    std::string skey = std::string("snd|") + mname + "|" + sample + "->" + outSample;
                    if (ShouldLogDebugKey(skey))
                        PaintDebugLog("[SND] ent=%d %s", ent, skey.c_str());
                }
            }
        }
    }
    if (s_pfnOrig_EV_PlaySound)
        s_pfnOrig_EV_PlaySound(ent, origin, channel, outSample, volume, attenuation, fFlags, pitch);
}

static void SetServerSyncedSkin(const char* weaponId, const char* skinId)
{
    if (!weaponId || !weaponId[0]) return;
    const char* val = (skinId && skinId[0]) ? skinId : "default";
    for (int i = 0; i < s_NumServerSyncedSkins; i++)
    {
        if (!_stricmp(s_ServerSyncedSkins[i].weaponId, weaponId))
        {
            strncpy(s_ServerSyncedSkins[i].skinId, val, sizeof(s_ServerSyncedSkins[i].skinId) - 1);
            s_ServerSyncedSkins[i].skinId[sizeof(s_ServerSyncedSkins[i].skinId) - 1] = '\0';
            return;
        }
    }
    if (s_NumServerSyncedSkins < 16)
    {
        strncpy(s_ServerSyncedSkins[s_NumServerSyncedSkins].weaponId, weaponId, sizeof(s_ServerSyncedSkins[s_NumServerSyncedSkins].weaponId) - 1);
        s_ServerSyncedSkins[s_NumServerSyncedSkins].weaponId[sizeof(s_ServerSyncedSkins[s_NumServerSyncedSkins].weaponId) - 1] = '\0';
        strncpy(s_ServerSyncedSkins[s_NumServerSyncedSkins].skinId, val, sizeof(s_ServerSyncedSkins[s_NumServerSyncedSkins].skinId) - 1);
        s_ServerSyncedSkins[s_NumServerSyncedSkins].skinId[sizeof(s_ServerSyncedSkins[s_NumServerSyncedSkins].skinId) - 1] = '\0';
        s_NumServerSyncedSkins++;
    }
}

static const char* GetActiveSkinForWeapon(const char* weaponId)
{
    if (!weaponId || !weaponId[0]) return "default";
    for (int i = 0; i < s_NumServerSyncedSkins; i++)
    {
        if (!_stricmp(s_ServerSyncedSkins[i].weaponId, weaponId))
            return s_ServerSyncedSkins[i].skinId;
    }
    return MasterMenu_GetEquippedSkin(weaponId);
}

static bool PathsEqualNormalized(const char* a, const char* b)
{
    if (!a || !b) return false;
    while (*a && *b)
    {
        char ca = (*a == '\\') ? '/' : (char)tolower((unsigned char)*a);
        char cb = (*b == '\\') ? '/' : (char)tolower((unsigned char)*b);
        if (ca != cb) return false;
        ++a; ++b;
    }
    return (*a == '\0' && *b == '\0');
}

void MasterMenu_DirectorMessage(int iSize, void* pbuf)
{
    if (!pbuf || iSize < 6)
        return;
    const unsigned char* data = (const unsigned char*)pbuf;
    if (data[0] != 6) // DRC_CMD_MESSAGE
        return;

    for (int i = 1; i <= iSize - 4; i++)
    {
        if (i <= iSize - 5 && memcmp(data + i, "MTIM:", 5) == 0)
        {
            char payload[96];
            int rem = iSize - (i + 5);
            int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
            if (copyLen > 0)
                memcpy(payload, data + i + 5, copyLen);
            payload[copyLen] = '\0';
            for (int k = 0; payload[k]; k++)
            {
                if (payload[k] == '\r' || payload[k] == '\n')
                {
                    payload[k] = '\0';
                    break;
                }
            }
            int dm = 10, rt = 10, es = 10, sm = 10, rev = 0, isSelf = 0;
            int n = sscanf(payload, "%d:%d:%d:%d:%d:%d", &dm, &rt, &es, &sm, &rev, &isSelf);
            if (n >= 4)
            {
                bool hasRev = (n >= 5);
                if (hasRev && s_bHasServerTimelimits && rev < s_iServerTimelimitRev)
                    return;
                int vals[4] = { dm, rt, es, sm };
                DWORD nowTick = GetTickCount();
                for (int m = 0; m < 4; m++)
                {
                    if (vals[m] < 5) vals[m] = 5;
                    if (vals[m] > 10) vals[m] = 10;
                    bool recentSelfEdit = (s_bHasServerTimelimits && isSelf != 0 &&
                        s_bLastTimelimitLocalEditValid[m] && (nowTick - s_dwLastTimelimitLocalEditTick[m] < 500));
                    if (!recentSelfEdit)
                        s_ServerModeTimelimits[m] = vals[m];
                }
                if (hasRev && rev > s_iServerTimelimitRev)
                    s_iServerTimelimitRev = rev;
                s_bHasServerTimelimits = true;
            }
            return;
        }
        if (i <= iSize - 5 && memcmp(data + i, "DBOT:", 5) == 0)
        {
            char payload[64];
            int rem = iSize - (i + 5);
            int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
            if (copyLen > 0)
                memcpy(payload, data + i + 5, copyLen);
            payload[copyLen] = '\0';
            for (int k = 0; payload[k]; k++)
            {
                if (payload[k] == '\r' || payload[k] == '\n')
                {
                    payload[k] = '\0';
                    break;
                }
            }
            int count = 10, rev = 0, isSelf = 0;
            int n = sscanf(payload, "%d:%d:%d", &count, &rev, &isSelf);
            if (n >= 1)
            {
                bool hasRev = (n >= 2);
                if (hasRev && s_bHasServerDefaultBots && rev < s_iServerDefaultBotsRev)
                    return;
                if (count < 0) count = 0;
                if (count > 20) count = 20;
                DWORD nowTick = GetTickCount();
                bool recentSelfEdit = (s_bHasServerDefaultBots && isSelf != 0 &&
                    s_bLastDefaultBotsLocalEditValid && (nowTick - s_dwLastDefaultBotsLocalEditTick < 500));
                if (!recentSelfEdit)
                    s_ServerDefaultBots = count;
                if (hasRev && rev > s_iServerDefaultBotsRev)
                    s_iServerDefaultBotsRev = rev;
                s_bHasServerDefaultBots = true;
            }
            return;
        }
        if (i <= iSize - 5 && memcmp(data + i, "BTAI:", 5) == 0)
        {
            char payload[96];
            int rem = iSize - (i + 5);
            int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
            if (copyLen > 0)
                memcpy(payload, data + i + 5, copyLen);
            payload[copyLen] = '\0';
            for (int k = 0; payload[k]; k++)
            {
                if (payload[k] == '\r' || payload[k] == '\n')
                {
                    payload[k] = '\0';
                    break;
                }
            }
            int skill = 50, anti = 1, pers = 2, rev = 0, isSelf = 0;
            int n = sscanf(payload, "%d:%d:%d:%d:%d", &skill, &anti, &pers, &rev, &isSelf);
            if (n >= 3)
            {
                bool hasRev = (n >= 4);
                if (hasRev && s_bHasServerBotAI && rev < s_iServerBotAiRev)
                    return;
                if (skill < 1) skill = 1;
                if (skill > 100) skill = 100;
                anti = anti ? 1 : 0;
                if (pers < 0) pers = 0;
                if (pers > 2) pers = 2;

                DWORD nowTick = GetTickCount();
                bool recentSelfEdit = (s_bHasServerBotAI && isSelf != 0 &&
                    s_bLastBotAiLocalEditValid && (nowTick - s_dwLastBotAiLocalEditTick < 500));
                if (!recentSelfEdit)
                {
                    s_ServerBotSkill = skill;
                    s_ServerBotAntiCamp = anti;
                    s_ServerBotPersonality = pers;
                }
                if (hasRev && rev > s_iServerBotAiRev)
                    s_iServerBotAiRev = rev;
                s_bHasServerBotAI = true;
            }
            return;
        }
        if (data[i] == 'S' && data[i + 1] == 'K' && data[i + 2] == ':')
        {
            char payload[128];
            int rem = iSize - (i + 3);
            int copyLen = (rem < (int)sizeof(payload) - 1) ? rem : (int)sizeof(payload) - 1;
            if (copyLen > 0)
                memcpy(payload, data + i + 3, copyLen);
            payload[copyLen] = '\0';
            for (int k = 0; payload[k]; k++)
            {
                if (payload[k] == '\r' || payload[k] == '\n')
                {
                    payload[k] = '\0';
                    break;
                }
            }
            char* colon = strchr(payload, ':');
            if (colon)
            {
                *colon = '\0';
                const char* wpn = payload;
                const char* sid = colon + 1;
                if (wpn[0])
                {
                    std::string skk = std::string("sk|") + wpn + "|" + (sid[0] ? sid : "default");
                    if (ShouldLogDebugKey(skk))
                        PaintDebugLog("[SK] wpn=%s sid=%s", wpn, sid[0] ? sid : "default");
                    SetServerSyncedSkin(wpn, sid[0] ? sid : "default");
                }
            }
            return;
        }
    }
}

bool MasterMenu_BeginViewModelPaintOverride(struct cl_entity_s* entity)
{
    if (s_bVmPaintOverrideActive)
        return false;
    if (!entity || !entity->model || !entity->model->name || !entity->model->cache.data)
        return false;

    const char* mname = entity->model->name;
    // Fast-path: only viewmodels inside models/custom_skins/<weapon>/... can have BMP paint overrides
    const char* pSub = strstr(mname, "custom_skins/");
    if (!pSub) pSub = strstr(mname, "custom_skins\\");
    if (!pSub) return false;

    cl_entity_t* pVm = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
    bool isVmPtrEq = (pVm != NULL && entity == pVm);
    if (!isVmPtrEq && !strstr(mname, "/v_") && !strstr(mname, "\\v_"))
        return false;

    pSub += 13; // skip "custom_skins/"

    char wpnId[32];
    int wi = 0;
    while (pSub[wi] && pSub[wi] != '/' && pSub[wi] != '\\' && wi < (int)sizeof(wpnId) - 1)
    {
        wpnId[wi] = (char)tolower((unsigned char)pSub[wi]);
        wi++;
    }
    wpnId[wi] = '\0';
    if (!wpnId[0]) return false;

    const char* activeSkin = GetActiveSkinForWeapon(wpnId);
    const char* expectedMdl = NULL;
    const char* paintPath = NULL;
    unsigned int slotMask = 0u;
    if (!MasterMenu_GetSkinPaintInfo(wpnId, activeSkin, &expectedMdl, &paintPath, &slotMask))
    {
        std::string dk = std::string("nopaint|") + mname + "|" + (activeSkin ? activeSkin : "null");
        if (ShouldLogDebugKey(dk)) PaintDebugLog("[PAINT] miss=no_paint_info %s", dk.c_str());
        return false;
    }
    if (!expectedMdl || !paintPath || slotMask == 0u)
        return false;
    if (!PathsEqualNormalized(expectedMdl, mname))
    {
        std::string dk = std::string("mismatch|") + mname + "|" + expectedMdl + "|" + activeSkin;
        if (ShouldLogDebugKey(dk)) PaintDebugLog("[PAINT] miss=mdl_mismatch %s", dk.c_str());
        return false;
    }

    studiohdr_t* hdr = (studiohdr_t*)entity->model->cache.data;
    // csldr (cstrike/cl_dlls/client.dll) overwrites hdr->id/version with 'csldrmdl' (0x646c7363, 0x6c646d72)
    // and hdr->length with its internal model table index, leaving numtextures/textureindex/ptex intact.
    bool isStdHdr = (hdr->id == 0x54534449 && hdr->version == 10);
    bool isCsldrHdr = (hdr->id == 0x646c7363 && hdr->version == 0x6c646d72);
    if ((!isStdHdr && !isCsldrHdr) || hdr->numtextures <= 0 || hdr->numtextures > 256 || hdr->textureindex < (int)sizeof(studiohdr_t))
    {
        std::string dk = std::string("badhdr|") + mname;
        if (ShouldLogDebugKey(dk)) PaintDebugLog("[PAINT] miss=bad_hdr id=%x ver=%d numtex=%d texidx=%d", hdr->id, hdr->version, hdr->numtextures, hdr->textureindex);
        return false;
    }

    GLuint customTex = ModelRenderer_GetOrLoadPaintTexture(paintPath);
    if (customTex == 0)
    {
        std::string dk = std::string("bmpfail|") + paintPath;
        if (ShouldLogDebugKey(dk)) PaintDebugLog("[PAINT] miss=bmp_fail path=%s", paintPath);
        return false;
    }

    mstudiotexture_t* ptex = (mstudiotexture_t*)((unsigned char*)hdr + hdr->textureindex);
    int swapped = 0;
    for (int s = 0; s < hdr->numtextures && s < 32 && swapped < 16; ++s)
    {
        if ((slotMask & (1u << s)) != 0u && ptex[s].index > 0)
        {
            s_VmOverrideSlots[swapped] = s;
            s_VmOverrideOrigIndices[swapped] = ptex[s].index;
            ptex[s].index = (int)customTex;
            swapped++;
        }
    }
    if (swapped == 0)
    {
        std::string dk = std::string("noslot|") + mname + "|" + activeSkin;
        if (ShouldLogDebugKey(dk)) PaintDebugLog("[PAINT] miss=no_slot numtex=%d mask=0x%x", hdr->numtextures, slotMask);
        return false;
    }

    std::string dk = std::string("ok|") + mname + "|" + activeSkin;
    if (ShouldLogDebugKey(dk))
    {
        PaintDebugLog("[PAINT] OK hdr=%s vmEq=%d m=%s skin=%s paint=%s mask=0x%x swapped=%d slot0=%d orig0=%d -> new=%u",
                      isCsldrHdr ? "csldr" : "std", isVmPtrEq ? 1 : 0, mname, activeSkin, paintPath, slotMask, swapped,
                      s_VmOverrideSlots[0], s_VmOverrideOrigIndices[0], customTex);
    }

    s_pVmOverrideTexTable = ptex;
    s_iVmOverrideSlotCount = swapped;
    s_bVmPaintOverrideActive = true;
    return true;
}

void MasterMenu_EndViewModelPaintOverride(void)
{
    if (s_bVmPaintOverrideActive && s_pVmOverrideTexTable)
    {
        for (int i = 0; i < s_iVmOverrideSlotCount; ++i)
        {
            s_pVmOverrideTexTable[s_VmOverrideSlots[i]].index = s_VmOverrideOrigIndices[i];
        }
    }
    s_bVmPaintOverrideActive = false;
    s_pVmOverrideTexTable = NULL;
    s_iVmOverrideSlotCount = 0;
}

// CVar configuration definition table
struct CVarConfigDef {
    const char* section;
    const char* key;
    const char* cvarName;
    const char* defValue;
};

static const CVarConfigDef s_CVarConfigTable[] = {
    // [Crosshair]
    { "Crosshair", "enable", "ch_enable", "1" },
    { "Crosshair", "hide_default", "ch_hide_default", "1" },
    { "Crosshair", "size", "ch_size", "8" },
    { "Crosshair", "gap", "ch_gap", "2" },
    { "Crosshair", "thickness", "ch_thickness", "2" },
    { "Crosshair", "dot", "ch_dot", "0" },
    { "Crosshair", "dot_size", "ch_dot_size", "2" },
    { "Crosshair", "t_style", "ch_t", "0" },
    { "Crosshair", "color", "ch_color", "0 255 128" },
    { "Crosshair", "color_r", "ch_color_r", "0" },
    { "Crosshair", "color_g", "ch_color_g", "255" },
    { "Crosshair", "color_b", "ch_color_b", "128" },
    { "Crosshair", "alpha", "ch_alpha", "255" },
    { "Crosshair", "outline", "ch_outline", "1" },
    { "Crosshair", "outline_thickness", "ch_outline_thickness", "1" },
    { "Crosshair", "rainbow", "ch_rainbow", "0" },
    { "Crosshair", "rainbow_speed", "ch_rainbow_speed", "20" },
    { "Crosshair", "render_mode", "ch_render_mode", "2" },
    { "Crosshair", "sniper_crosshair", "ch_sniper_crosshair", "0" },
    { "Crosshair", "spectator", "ch_spectator", "1" },
    { "Crosshair", "sniper", "ch_sniper", "0" },
    { "Crosshair", "menu_key", "ch_menu_key", "0" },
    { "Crosshair", "menu_key_mods", "ch_menu_key_mods", "0" },

    // [Recoil]
    { "Recoil", "enable", "ch_recoil", "1" },
    { "Recoil", "style", "ch_recoil_style", "0" },
    { "Recoil", "size", "ch_recoil_size", "5" },
    { "Recoil", "gap", "ch_recoil_gap", "3" },
    { "Recoil", "thickness", "ch_recoil_thickness", "1" },
    { "Recoil", "dot", "ch_recoil_dot", "1" },
    { "Recoil", "dot_size", "ch_recoil_dot_size", "3" },
    { "Recoil", "color", "ch_recoil_color", "255 75 75" },
    { "Recoil", "color_r", "ch_recoil_color_r", "255" },
    { "Recoil", "color_g", "ch_recoil_color_g", "75" },
    { "Recoil", "color_b", "ch_recoil_color_b", "75" },
    { "Recoil", "alpha", "ch_recoil_alpha", "240" },
    { "Recoil", "outline", "ch_recoil_outline", "1" },
    { "Recoil", "outline_thickness", "ch_recoil_outline_thickness", "1" },
    { "Recoil", "t_style", "ch_recoil_t", "0" },
    { "Recoil", "hide_idle", "ch_recoil_hide_idle", "0" },
    { "Recoil", "smooth", "ch_recoil_smooth", "1" },
    { "Recoil", "smooth_speed", "ch_recoil_smooth_speed", "38" },

    // [Damage]
    { "Damage", "enable", "ch_dmg_enable", "1" },
    { "Damage", "font", "ch_dmg_font", "0" },
    { "Damage", "size", "ch_dmg_size", "22" },
    { "Damage", "duration", "ch_dmg_duration", "12" },
    { "Damage", "anim", "ch_dmg_anim", "1" },
    { "Damage", "pos", "ch_dmg_pos", "0" },
    { "Damage", "color_mode", "ch_dmg_color_mode", "0" },
    { "Damage", "custom_r", "ch_dmg_custom_r", "255" },
    { "Damage", "custom_g", "ch_dmg_custom_g", "215" },
    { "Damage", "custom_b", "ch_dmg_custom_b", "0" },
    { "Damage", "show_hs", "ch_dmg_show_hs", "1" },
    { "Damage", "outline", "ch_dmg_outline", "2" },
    { "Damage", "sound", "ch_dmg_sound", "1" },
    { "Damage", "dist", "ch_dmg_dist", "12" },
    { "Damage", "anime_hit", "ch_anime_hit", "1" },

    // [Visuals]
    { "Visuals", "xray", "spec_xray", "1" },
    { "Visuals", "unblock_pvs", "spec_xray_unblock_pvs", "1" },
    { "Visuals", "humans_only", "spec_xray_humans_only", "0" },
    { "Visuals", "custom_fov", "spec_custom_fov", "0" },
    { "Visuals", "fov_value", "spec_custom_fov_value", "90" },
    { "Visuals", "fov_lock_vm", "spec_custom_fov_lock_vm", "0" },
    { "Visuals", "bhop", "spec_bhop", "1" },
    { "Visuals", "ddrun", "spec_ddrun", "0" },
    { "Visuals", "ddrun_mode", "mm_ddrun_mode", "0" },
    { "Visuals", "ddrun_hybrid", "mm_ddrun_hybrid", "1" },
    { "Visuals", "ddrun_key", "mm_ddrun_key", "mouse5" },
    { "Visuals", "ddrun_autostrafe", "mm_ddrun_autostrafe", "0" },
    { "Visuals", "box", "spec_xray_box", "1" },
    { "Visuals", "box_style", "spec_xray_box_style", "1" },
    { "Visuals", "corner_len", "spec_xray_corner_len", "28" },
    { "Visuals", "thickness", "spec_xray_thickness", "1.6" },
    { "Visuals", "fill", "spec_xray_fill", "15" },
    { "Visuals", "skeleton", "spec_xray_skeleton", "1" },
    { "Visuals", "skeleton_thick", "spec_xray_skeleton_thick", "1.2" },
    { "Visuals", "skeleton_alpha", "spec_xray_skeleton_alpha", "220" },
    { "Visuals", "head", "spec_xray_head", "1" },
    { "Visuals", "head_custom_color", "spec_xray_head_custom_color", "0" },
    { "Visuals", "head_color", "spec_xray_head_color", "255 0 0" },
    { "Visuals", "name", "spec_xray_name", "1" },
    { "Visuals", "avatar", "spec_xray_avatar", "1" },
    { "Visuals", "health", "spec_xray_health", "1" },
    { "Visuals", "health_num", "spec_xray_health_num", "1" },
    { "Visuals", "hp_fill_alpha", "spec_xray_hp_fill_alpha", "25" },
    { "Visuals", "distance", "spec_xray_distance", "1" },
    { "Visuals", "snaplines", "spec_xray_snaplines", "0" },
    { "Visuals", "rays", "spec_xray_rays", "1" },
    { "Visuals", "team_rays", "spec_xray_team_rays", "0" },
    { "Visuals", "rays_human_pink", "spec_xray_rays_human_pink", "0" },
    { "Visuals", "sight_line", "spec_xray_sight_line", "1" },
    { "Visuals", "glow", "spec_xray_glow", "1" },
    { "Visuals", "glow_wall", "spec_xray_glow_wall", "0" },
    { "Visuals", "glow_style", "spec_xray_glow_style", "1" },
    { "Visuals", "glow_power", "spec_xray_glow_power", "2.5" },
    { "Visuals", "glow_vis_only", "spec_xray_glow_vis_only", "0" },
    { "Visuals", "glow_team_col", "spec_xray_glow_team_col", "1" },
    { "Visuals", "glow_team", "spec_xray_glow_team", "1" },
    { "Visuals", "glow_color", "spec_xray_glow_color", "255 45 45" },
    { "Visuals", "common_color", "spec_xray_common_color", "0" },
    { "Visuals", "color", "spec_xray_color", "255 255 255" },
    { "Visuals", "t_color", "spec_xray_t_color", "235 125 35" },
    { "Visuals", "ct_color", "spec_xray_ct_color", "45 155 245" },
    { "Visuals", "alpha", "spec_xray_alpha", "200" },
    { "Visuals", "fade_dist", "spec_xray_fade_dist", "180" },
    { "Visuals", "toggle_key", "spec_xray_key", "x" },
    { "Visuals", "badge_style", "spec_xray_badge_style", "0" },
    { "Visuals", "menu_key", "spec_xray_menu_key", "0" },
    { "Visuals", "menu_key_mods", "spec_xray_menu_key_mods", "0" },

    // [ThirdPerson]
    { "ThirdPerson", "enable", "spec_tp", "0" },
    { "ThirdPerson", "dist", "spec_tp_dist", "70" },
    { "ThirdPerson", "right", "spec_tp_right", "14" },
    { "ThirdPerson", "up", "spec_tp_up", "10" },
    { "ThirdPerson", "shoulder", "spec_tp_shoulder", "0" },
    { "ThirdPerson", "smooth", "spec_tp_smooth", "1" },
    { "ThirdPerson", "collision", "spec_tp_collision", "1" },
    { "ThirdPerson", "aim_converge", "spec_tp_aim_converge", "1" },
    { "ThirdPerson", "auto_scope", "spec_tp_auto_scope", "1" },
    { "ThirdPerson", "laser", "spec_tp_laser", "0" },
    { "ThirdPerson", "laser_color", "spec_tp_laser_color", "0 255 128" },
    { "ThirdPerson", "pitch_anim", "spec_tp_pitch_anim", "1" },
    { "ThirdPerson", "model_alpha", "spec_tp_model_alpha", "255" },
    { "ThirdPerson", "key", "spec_tp_key", "69" },
    { "ThirdPerson", "key_mods", "spec_tp_key_mods", "0" },
    { "ThirdPerson", "swap_key", "spec_tp_swap_key", "72" },
    { "ThirdPerson", "swap_key_mods", "spec_tp_swap_key_mods", "0" },
    { "ThirdPerson", "smooth_speed", "spec_tp_smooth_speed", "18" },
    { "ThirdPerson", "close_fade", "spec_tp_close_fade", "1" },

    // [World]
    { "World", "enable", "wm_enable", "1" },
    { "World", "winter_dust", "wm_winter_dust", "1" },
    { "World", "last_stand", "wm_last_stand", "0" },
    { "World", "last_stand_hp", "wm_last_stand_hp", "30" },
    { "World", "last_stand_strength", "wm_last_stand_strength", "0.62" },
    { "World", "grading", "wm_grading", "1" },
    { "World", "sky_exclude_grading", "wm_sky_exclude_grading", "1" },
    { "World", "saturation", "wm_saturation", "1.25" },
    { "World", "contrast", "wm_contrast", "1.15" },
    { "World", "brightness", "wm_brightness", "1.05" },
    { "World", "temperature", "wm_temperature", "0.0" },
    { "World", "sharpen", "wm_sharpen", "0.2" },
    { "World", "night", "wm_night", "0" },
    { "World", "night_darkness", "wm_night_darkness", "0.65" },
    { "World", "sunset", "wm_sunset", "0" },
    { "World", "sunset_warmth", "wm_sunset_warmth", "0.75" },
    { "World", "asphalt", "wm_asphalt", "0" },
    { "World", "asphalt_darkness", "wm_asphalt_darkness", "0.50" },
    { "World", "neon_grid", "wm_neon_grid", "0" },
    { "World", "neon_grid_spacing", "wm_neon_grid_spacing", "64.0" },
    { "World", "neon_grid_width", "wm_neon_grid_width", "1.2" },
    { "World", "neon_intensity", "wm_neon_intensity", "1.2" },
    { "World", "neon_exclude_sky", "wm_neon_exclude_sky", "1" },
    { "World", "chrome", "wm_chrome", "0" },
    { "World", "chrome_style", "wm_chrome_style", "0" },
    { "World", "chrome_reflectivity", "wm_chrome_reflectivity", "0.75" },
    { "World", "chrome_fresnel", "wm_chrome_fresnel", "2.5" },
    { "World", "custom_sky_enable", "wm_custom_sky_enable", "0" },
    { "World", "custom_sky_path", "wm_custom_sky_path", "" },
    { "World", "custom_sky_mode", "wm_custom_sky_mode", "0" },
    { "World", "custom_sky_brightness", "wm_custom_sky_brightness", "1.0" },
    { "World", "custom_sky_rotation_speed", "wm_custom_sky_rotation_speed", "0.0" },
    { "World", "custom_sky_horizon", "wm_custom_sky_horizon", "0.0" },
    { "World", "custom_sky_anim_speed", "wm_custom_sky_anim_speed", "1.0" },
    { "World", "fog", "wm_fog", "0" },
    { "World", "fog_preset", "wm_fog_preset", "0" },
    { "World", "fog_density", "wm_fog_density", "0.60" },
    { "World", "fog_start", "wm_fog_start", "256.0" },
    { "World", "fog_end", "wm_fog_end", "2500.0" },
    { "World", "fog_color_r", "wm_fog_color_r", "0.65" },
    { "World", "fog_color_g", "wm_fog_color_g", "0.72" },
    { "World", "fog_color_b", "wm_fog_color_b", "0.82" },
    { "World", "fog_curve", "wm_fog_curve", "0" },
    { "World", "fog_exclude_world", "wm_fog_exclude_world", "1" },
    { "World", "fog_exclude_sky", "wm_fog_exclude_sky", "0" },
    { "World", "fog_height_enable", "wm_fog_height_enable", "0" },
    { "World", "fog_height_start", "wm_fog_height_start", "-200.0" },
    { "World", "fog_height_end", "wm_fog_height_end", "400.0" },
    { "World", "render_scale", "wm_render_scale", "0" },
    { "World", "auto_3k_scale", "wm_3k_autoscale", "2" },
    { "World", "fast_sharpen", "wm_fast_sharpen", "1" },

    // [World - Viewmodel, Chrome Targets & Skin Lighting]
    { "World", "viewmodel_exclude", "wm_viewmodel_exclude", "1" },
    { "World", "chrome_viewmodel", "wm_chrome_viewmodel", "0" },
    { "World", "chrome_players", "wm_chrome_players", "0" },
    { "World", "chrome_weapons", "wm_chrome_weapons", "1" },
    { "World", "chrome_props", "wm_chrome_props", "1" },
    { "World", "chrome_brushes", "wm_chrome_brushes", "1" },
    { "World", "chrome_world", "wm_chrome_world", "1" },
    { "World", "skin_light", "wm_skin_light", "1" },
    { "World", "skin_light_players", "wm_skin_light_players", "0" },
    { "World", "skin_rim_intensity", "wm_skin_rim_intensity", "0.65" },
    { "World", "skin_spec_intensity", "wm_skin_spec_intensity", "0.70" },

    // [World - Procedural Sky & Volumetric God Rays]
    { "World", "proc_sky", "wm_proc_sky", "1" },
    { "World", "sky_cloud_cov", "wm_sky_cloud_cov", "0.48" },
    { "World", "sky_cloud_speed", "wm_sky_cloud_speed", "1.0" },
    { "World", "sky_sun_elev", "wm_sky_sun_elev", "32.0" },
    { "World", "sky_sun_azim", "wm_sky_sun_azim", "42.0" },
    { "World", "godrays", "wm_godrays", "1" },
    { "World", "godrays_intensity", "wm_godrays_intensity", "0.45" },
    { "World", "godrays_decay", "wm_godrays_decay", "0.95" },

    // [World - Realistic Water & Wet Puddles SSR]
    { "World", "water", "wm_water", "1" },
    { "World", "water_wave_scale", "wm_water_wave_scale", "1.0" },
    { "World", "water_clarity", "wm_water_clarity", "1.0" },
    { "World", "water_refract", "wm_water_refract", "1.0" },
    { "World", "water_foam", "wm_water_foam", "1.0" },
    { "World", "puddles", "wm_puddles", "0" },
    { "World", "puddle_coverage", "wm_puddle_coverage", "0.45" },
    { "World", "puddle_reflect", "wm_puddle_reflect", "0.75" },
    { "World", "puddle_rain", "wm_puddle_rain", "0.60" },

    // [World - GTAO Contact Shadows & Dual Kawase Bloom]
    { "World", "gtao", "wm_gtao", "1" },
    { "World", "gtao_intensity", "wm_gtao_intensity", "0.75" },
    { "World", "gtao_radius", "wm_gtao_radius", "28.0" },
    { "World", "bloom", "wm_bloom", "1" },
    { "World", "bloom_intensity", "wm_bloom_intensity", "0.55" },
    { "World", "bloom_threshold", "wm_bloom_threshold", "0.78" },
    { "World", "bloom_spread", "wm_bloom_spread", "1.0" },

    // [Particles]
    { "Particles", "enable", "wm_part_enable", "0" },
    { "Particles", "preset", "wm_part_preset", "1" },
    { "Particles", "shape", "wm_part_shape", "0" },
    { "Particles", "count", "wm_part_count", "1200" },
    { "Particles", "size", "wm_part_size", "14.0" },
    { "Particles", "speed", "wm_part_speed", "1.0" },
    { "Particles", "wind_x", "wm_part_wind_x", "15.0" },
    { "Particles", "wind_y", "wm_part_wind_y", "8.0" },
    { "Particles", "wind_z", "wm_part_wind_z", "-5.0" },
    { "Particles", "turbulence", "wm_part_turbulence", "0.8" },
    { "Particles", "color_r", "wm_part_color_r", "1.0" },
    { "Particles", "color_g", "wm_part_color_g", "0.85" },
    { "Particles", "color_b", "wm_part_color_b", "0.45" },
    { "Particles", "color_a", "wm_part_color_a", "0.80" },
    { "Particles", "glow", "wm_part_glow", "1.3" },
    { "Particles", "custom_path", "wm_part_custom_path", "" },

    // [Weather - GPU Atmospheric Rain, Storm & Ambient Audio]
    { "Weather", "weather_mode", "wm_weather_mode", "0" },
    { "Weather", "weather_intensity", "wm_weather_intensity", "1.0" },
    { "Weather", "weather_wind", "wm_weather_wind", "0.65" },
    { "Weather", "weather_wind_dir", "wm_weather_wind_dir", "35.0" },
    { "Weather", "weather_size", "wm_weather_size", "1.0" },
    { "Weather", "weather_roof_clip", "wm_weather_roof_clip", "1" },
    { "Weather", "weather_lens_drops", "wm_weather_lens_drops", "1" },
    { "Weather", "weather_lens_strength", "wm_weather_lens_strength", "0.75" },
    { "Weather", "weather_lightning", "wm_weather_lightning", "1" },
    { "Weather", "weather_lightning_freq", "wm_weather_lightning_freq", "1.0" },
    { "Weather", "weather_atmosphere", "wm_weather_atmosphere", "1.0" },
    { "Weather", "weather_sound", "wm_weather_sound", "1" },
    { "Weather", "weather_sound_vol", "wm_weather_sound_vol", "0.35" },
    { "Weather", "weather_sound_muffle", "wm_weather_sound_muffle", "1" },
    { "Weather", "weather_dynamic", "wm_weather_dynamic", "0" },
    { "Weather", "weather_dyn_speed", "wm_weather_dyn_speed", "1.0" },
    { "Weather", "weather_dyn_b0", "wm_weather_dyn_b0", "0.28" },
    { "Weather", "weather_dyn_b1", "wm_weather_dyn_b1", "0.41" },
    { "Weather", "weather_dyn_b2", "wm_weather_dyn_b2", "0.51" },
    { "Weather", "weather_dyn_b3", "wm_weather_dyn_b3", "0.63" },
    { "Weather", "weather_dyn_b4", "wm_weather_dyn_b4", "0.85" },

    // [MotionBlur]
    { "MotionBlur", "enable", "ch_mb_enable", "1" },
    { "MotionBlur", "strength", "ch_mb_strength", "100" },
    { "MotionBlur", "center_focus", "ch_mb_center_focus", "30" },
    { "MotionBlur", "deadzone", "ch_mb_deadzone", "6" },
    { "MotionBlur", "samples", "ch_mb_samples", "8" },
    { "MotionBlur", "half_res", "ch_mb_half_res", "1" },
    { "MotionBlur", "keep_weapon", "ch_mb_keep_weapon", "1" },
    { "MotionBlur", "movement", "ch_mb_movement", "0" },

    // [Interface]
    { "Interface", "enable", "vh_enable", "1" },
    { "Interface", "hide_default", "vh_hide_default", "1" },
    { "Interface", "menu_override", "vh_menu_override", "1" },
    { "Interface", "scale", "vh_scale", "1.0" },
    { "Interface", "ammo_offset_x", "vh_ammo_offset_x", "0" },
    { "Interface", "radar_enable", "vh_radar_enable", "1" },
    { "Interface", "radar_style", "vh_radar_style", "0" },
    { "Interface", "radar_enemies", "vh_radar_enemies", "0" },
    { "Interface", "radar_rotate", "vh_radar_rotate", "1" },
    { "Interface", "radar_alpha", "vh_radar_alpha", "0.85" },
    { "Interface", "radar_size", "vh_radar_size", "120" },
    { "Interface", "radar_zoom", "vh_radar_zoom", "1.15" },
    { "Interface", "pink_r", "vh_pink_r", "255" },
    { "Interface", "pink_g", "vh_pink_g", "174" },
    { "Interface", "pink_b", "vh_pink_b", "201" },
    { "Interface", "killfeed", "vh_killfeed", "1" },
    { "Interface", "killfeed_avatars", "vh_killfeed_avatars", "1" },
    { "Interface", "killfeed_streaks", "vh_killfeed_streaks", "1" },
    { "Interface", "killfeed_me_name", "vh_killfeed_me_name", "1" },
    { "Interface", "killfeed_pvp_highlight", "vh_killfeed_pvp_highlight", "1" },
    { "Interface", "killfeed_time", "vh_killfeed_time", "5.0" },
    { "Interface", "combatreport", "vh_combatreport", "1" },
    { "Interface", "combatreport_show_enemy_hp", "vh_combatreport_show_enemy_hp", "1" },
    { "Interface", "combatreport_time", "vh_combatreport_time", "6.0" },
    { "Interface", "combatreport_pos_y", "vh_combatreport_pos_y", "0" },
    { "Interface", "accent_r", "vh_accent_r", "0" },
    { "Interface", "accent_g", "vh_accent_g", "245" },
    { "Interface", "accent_b", "vh_accent_b", "212" },
    { "Interface", "killfeed_alpha", "vh_killfeed_alpha", "210" },
    { "Interface", "killfeed_max", "vh_killfeed_max", "5" },
    { "Interface", "scoreboard", "vh_scoreboard", "1" },
    { "Interface", "dm_topbar", "vh_dm_topbar", "1" },
    { "Interface", "dm_topbar_alpha", "vh_dm_topbar_alpha", "0.85" },
    { "Interface", "dm_timer", "vh_dm_timer", "1" },
    { "Interface", "menu_key", "vh_menu_key", "0" },
    { "Interface", "holo_enable", "vh_holo_enable", "1" },
    { "Interface", "holo_hide_bottom", "vh_holo_hide_bottom", "1" },
    { "Interface", "holo_depth_test", "vh_holo_depth_test", "1" },
    { "Interface", "holo_follow_mode", "vh_holo_follow_mode", "0" },
    { "Interface", "holo_knife_mode", "vh_holo_knife_mode", "3" },
    { "Interface", "holo_scale", "vh_holo_scale", "1.0" },
    { "Interface", "holo_alpha", "vh_holo_alpha", "0.96" },
    { "Interface", "holo_offset_x", "vh_holo_offset_x", "0.0" },
    { "Interface", "holo_offset_y", "vh_holo_offset_y", "0.0" },
    { "Interface", "holo_offset_z", "vh_holo_offset_z", "0.0" },
    { "Interface", "holo_tilt_yaw", "vh_holo_tilt_yaw", "18.0" },
    { "Interface", "holo_tilt_pitch", "vh_holo_tilt_pitch", "-4.0" },
    { "Interface", "holo_show_ammo", "vh_holo_show_ammo", "1" },
    { "Interface", "holo_show_hp", "vh_holo_show_hp", "1" },
    { "Interface", "holo_show_armor", "vh_holo_show_armor", "1" },
    { "Interface", "holo_show_wasd", "vh_holo_show_wasd", "1" },
    { "Interface", "holo_show_spd", "vh_holo_show_spd", "1" },
    { "Interface", "holo_low_alert", "vh_holo_low_alert", "1" },

    // [Frametime]
    { "Frametime", "enable", "ft_enable", "1" },
    { "Frametime", "mode", "ft_mode", "0" },
    { "Frametime", "color_mode", "ft_color_mode", "0" },
    { "Frametime", "width", "ft_width", "320" },
    { "Frametime", "height", "ft_height", "85" },
    { "Frametime", "bg_alpha", "ft_bg_alpha", "120" },
    { "Frametime", "show_text", "ft_show_text", "1" },
    { "Frametime", "margin_x", "ft_margin_x", "16" },
    { "Frametime", "margin_y", "ft_margin_y", "16" },
    { "Frametime", "max_fps", "ft_max_fps", "0" },
    { "Frametime", "min_fps", "ft_min_fps", "0" },
    { "Frametime", "line_thick", "ft_line_thick", "1.8" },
    { "Frametime", "show_target_lines", "ft_show_target_lines", "1" },

    // [CSDM]
    { "CSDM", "primary_idx", "csdm_primary_idx", "0" },
    { "CSDM", "secondary_idx", "csdm_secondary_idx", "0" },
    { "CSDM", "m4a1_silencer", "csdm_m4a1_silencer", "0" },
    { "CSDM", "gungame", "csdm_gungame", "0" },
    { "CSDM", "gg_mask", "csdm_gg_mask", "2047" },
    { "CSDM", "gg_rifle_kills", "csdm_gg_rifle_kills", "2" },
    { "CSDM", "gg_sniper_kills", "csdm_gg_sniper_kills", "2" },
    { "CSDM", "visual_spawns", "csdm_visual_spawns", "1" },
    { "CSDM", "smart_spawn", "csdm_smart_spawn", "1" },
    { "CSDM", "dm_killpulse", "dm_killpulse", "0" },
    { "CSDM", "dm_killpulse_dur", "dm_killpulse_dur", "2.5" },
    { "CSDM", "dm_bounty", "dm_bounty", "0" },
    { "CSDM", "dm_bounty_weapon_mode", "dm_bounty_weapon_mode", "1" },
    { "CSDM", "dm_hs_refill", "dm_hs_refill", "0" },
    { "CSDM", "retake_abilities", "retake_abilities", "0" },
    { "CSDM", "retake_bots", "retake_bots", "4" },
    { "CSDM", "retake_c4_time", "retake_c4_time", "25" },
    { "CSDM", "esca_spawn_box", "esca_spawn_box", "0" },
    { "CSDM", "esca_spawn_box_dur", "esca_spawn_box_dur", "1.2" },
    { "CSDM", "sm_gravity", "sm_gravity", "230" },
    { "CSDM", "sm_airaccel", "sm_airaccel", "477" },
    { "CSDM", "sm_air_accuracy", "sm_air_accuracy", "1" },
    { "CSDM", "sm_bot_count", "sm_bot_count", "6" },
    { "CSDM", "sm_bot_fairness", "sm_bot_fairness", "1" },
    { "CSDM", "sm_ffa", "sm_ffa", "1" },
    { "CSDM", "bot_skill", "bot_skill", "50" },
    { "CSDM", "bot_anticamp", "bot_anticamp", "1" },
    { "CSDM", "bot_personality", "bot_personality", "2" },
    { "CSDM", "snow_ffa", "snow_ffa", "0" },
    { "CSDM", "snow_oneshot", "snow_oneshot", "0" },
    { "CSDM", "snow_rmb_mode", "snow_rmb_mode", "0" },
    { "CSDM", "snow_damage", "snow_damage", "35" },
    { "CSDM", "snow_gravity", "snow_gravity", "800" },
    { "CSDM", "snow_bot_count", "snow_bot_count", "6" },
    { "CSDM", "snow_frost", "snow_frost", "1" },
    { "CSDM", "snow_bounce", "snow_bounce", "1" },
    { "CSDM", "snow_gifts", "snow_gifts", "1" },
    { "CSDM", "snow_campfires", "snow_campfires", "1" },
    { "CSDM", "snow_snowman_turret", "snow_snowman_turret", "1" },
    { "CSDM", "snow_events", "snow_events", "1" },
    { "CSDM", "snow_jingle", "snow_jingle", "1" },
    { "CSDM", "snow_auto_winter", "snow_auto_winter", "1" },
    { "CSDM", "snow_hill", "snow_hill", "1" },
    { "CSDM", "dm_timelimit", "dm_timelimit", "10" },
    { "CSDM", "retake_timelimit", "retake_timelimit", "10" },
    { "CSDM", "esca_timelimit", "esca_timelimit", "10" },
    { "CSDM", "sm_timelimit", "sm_timelimit", "10" },
    { "CSDM", "dm_default_bots", "dm_default_bots", "10" },
    { "CSDM", "abilities_round_reset", "amx_abilities_round_reset", "1" },

    // [Security]
    { "Security", "block_vac", "mm_block_vac", "1" },
    { "Security", "vac_sound", "mm_vac_sound", "1" },
    { "Security", "vac_emergency", "mm_vac_emergency", "1" },

    // [Network]
    { "Network", "bhop_predict", "mm_bhop_predict", "1" },
    { "Network", "opt_weapon_switch", "mm_opt_weapon_switch", "1" },

    // [Headshot]
    { "Headshot", "enable", "wm_hs_enable", "1" },
    { "Headshot", "sound", "wm_hs_sound", "1" },
    { "Headshot", "val_kill_snd", "wm_hs_val_kill_snd", "0" },
    { "Headshot", "val_hs_snd", "wm_hs_val_hs_snd", "0" },
    { "Headshot", "volume", "wm_hs_volume", "115" },
    { "Headshot", "sparks", "wm_hs_sparks", "1" },
    { "Headshot", "blood", "wm_hs_blood", "1" },
    { "Headshot", "wall_decal", "wm_hs_wall_decal", "1" },

    // [Demos]
    { "Demos", "autorecord", "mm_demo_autorecord", "1" },
    { "Demos", "dir", "mm_demo_dir", "" },
    { "Demos", "retention_days", "mm_demo_retention_days", "14" },
    { "Demos", "max_gb", "mm_demo_max_gb", "5.0" },
    { "Demos", "min_duration_sec", "mm_demo_min_duration_sec", "15" },
    { "Demos", "save_snapshot", "mm_demo_save_snapshot", "1" },
    { "Demos", "restore_snapshot", "mm_demo_restore_snapshot", "1" },
    { "Demos", "playback_hud", "mm_demo_playback_hud", "1" },
    { "Demos", "default_player", "mm_demo_default_player", "0" },
    { "Demos", "return_server", "mm_demo_return_server", "1" },
    { "Demos", "mark_key", "mm_demo_mark_key", "" },
    { "Demos", "ctrl_key", "mm_demo_ctrl_key", "f3" },
    { "Demos", "hide_hud_key", "mm_demo_hide_hud_key", "j" }
};
static const int s_NumCVarConfigs = sizeof(s_CVarConfigTable) / sizeof(s_CVarConfigTable[0]);

int MasterMenu_GetSnapshotCVarCount(void)
{
    return s_NumCVarConfigs;
}

const char* MasterMenu_GetSnapshotCVarName(int idx)
{
    if (idx < 0 || idx >= s_NumCVarConfigs) return "";
    return s_CVarConfigTable[idx].cvarName;
}

const char* MasterMenu_GetSnapshotCVarDefault(int idx)
{
    if (idx < 0 || idx >= s_NumCVarConfigs) return "";
    return s_CVarConfigTable[idx].defValue;
}

const char* MasterMenu_GetEquippedSkin(const char* weaponId)
{
    if (!weaponId) return "default";
    for (int i = 0; i < s_NumEquippedSkins; i++)
    {
        if (!strcmp(s_EquippedSkins[i].weaponId, weaponId))
            return s_EquippedSkins[i].skinId;
    }
    return "default";
}

void MasterMenu_SetEquippedSkin(const char* weaponId, const char* skinId)
{
    if (!weaponId) return;
    const char* val = (skinId && skinId[0]) ? skinId : "default";
    SetServerSyncedSkin(weaponId, val);

    for (int i = 0; i < s_NumEquippedSkins; i++)
    {
        if (!strcmp(s_EquippedSkins[i].weaponId, weaponId))
        {
            strncpy(s_EquippedSkins[i].skinId, val, sizeof(s_EquippedSkins[i].skinId) - 1);
            s_EquippedSkins[i].skinId[sizeof(s_EquippedSkins[i].skinId) - 1] = '\0';
            return;
        }
    }

    if (s_NumEquippedSkins < 16)
    {
        strncpy(s_EquippedSkins[s_NumEquippedSkins].weaponId, weaponId, sizeof(s_EquippedSkins[s_NumEquippedSkins].weaponId) - 1);
        s_EquippedSkins[s_NumEquippedSkins].weaponId[sizeof(s_EquippedSkins[s_NumEquippedSkins].weaponId) - 1] = '\0';
        strncpy(s_EquippedSkins[s_NumEquippedSkins].skinId, val, sizeof(s_EquippedSkins[s_NumEquippedSkins].skinId) - 1);
        s_EquippedSkins[s_NumEquippedSkins].skinId[sizeof(s_EquippedSkins[s_NumEquippedSkins].skinId) - 1] = '\0';
        s_NumEquippedSkins++;
    }
}

void MasterMenu_ApplyEquippedSkins(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    for (int i = 0; i < s_NumEquippedSkins; i++)
    {
        if (strcmp(s_EquippedSkins[i].skinId, "default") != 0 && s_EquippedSkins[i].skinId[0] != '\0')
        {
            char cmd[256];
            snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"\n", s_EquippedSkins[i].weaponId, s_EquippedSkins[i].skinId);
            gEngfuncs.pfnClientCmd(cmd);
        }
    }
}

static SkinPoolEntry* FindOrCreateSkinPool(const char* weaponId, bool create)
{
    if (!weaponId || !weaponId[0]) return NULL;
    for (int i = 0; i < s_NumSkinPools; i++)
    {
        if (!strcmp(s_SkinPools[i].weaponId, weaponId))
            return &s_SkinPools[i];
    }
    if (!create || s_NumSkinPools >= 16)
        return NULL;
    SkinPoolEntry* entry = &s_SkinPools[s_NumSkinPools++];
    memset(entry, 0, sizeof(*entry));
    strncpy(entry->weaponId, weaponId, sizeof(entry->weaponId) - 1);
    entry->weaponId[sizeof(entry->weaponId) - 1] = '\0';
    return entry;
}

bool MasterMenu_IsSkinPoolConfigured(const char* weaponId)
{
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, false);
    return (entry && entry->configured);
}

static void AddSkinToEntryUnique(SkinPoolEntry* entry, const char* skinId)
{
    if (!entry || !skinId || !skinId[0]) return;
    for (int i = 0; i < entry->count; i++)
    {
        if (!strcmp(entry->skinIds[i], skinId))
            return;
    }
    if (entry->count < 160)
    {
        strncpy(entry->skinIds[entry->count], skinId, sizeof(entry->skinIds[0]) - 1);
        entry->skinIds[entry->count][sizeof(entry->skinIds[0]) - 1] = '\0';
        entry->count++;
    }
}

static void RemoveSkinFromEntry(SkinPoolEntry* entry, const char* skinId)
{
    if (!entry || !skinId || !skinId[0]) return;
    for (int i = 0; i < entry->count; i++)
    {
        if (!strcmp(entry->skinIds[i], skinId))
        {
            for (int j = i; j < entry->count - 1; j++)
            {
                strncpy(entry->skinIds[j], entry->skinIds[j + 1], sizeof(entry->skinIds[0]));
            }
            entry->count--;
            entry->skinIds[entry->count][0] = '\0';
            return;
        }
    }
}

void MasterMenu_InitSkinPool(const char* weaponId, const char* const* skinIds, int count)
{
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, true);
    if (!entry || entry->configured)
        return;
    entry->configured = true;
    entry->count = 0;
    for (int i = 0; i < count; i++)
    {
        if (skinIds[i] && skinIds[i][0])
            AddSkinToEntryUnique(entry, skinIds[i]);
    }
}

bool MasterMenu_IsSkinInPool(const char* weaponId, const char* skinId)
{
    if (!skinId || !skinId[0]) return false;
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, false);
    if (!entry || !entry->configured)
        return (strcmp(skinId, "default") != 0);
    for (int i = 0; i < entry->count; i++)
    {
        if (!strcmp(entry->skinIds[i], skinId))
            return true;
    }
    return false;
}

void MasterMenu_SetSkinInPool(const char* weaponId, const char* skinId, bool inPool)
{
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, true);
    if (!entry || !skinId || !skinId[0]) return;
    entry->configured = true;
    if (inPool)
        AddSkinToEntryUnique(entry, skinId);
    else
        RemoveSkinFromEntry(entry, skinId);
}

void MasterMenu_SetSkinPoolBulk(const char* weaponId, const char* const* skinIds, int count, bool inPool)
{
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, true);
    if (!entry) return;
    entry->configured = true;
    for (int i = 0; i < count; i++)
    {
        if (!skinIds[i] || !skinIds[i][0]) continue;
        if (inPool)
            AddSkinToEntryUnique(entry, skinIds[i]);
        else
            RemoveSkinFromEntry(entry, skinIds[i]);
    }
}

int MasterMenu_GetSkinPoolCount(const char* weaponId)
{
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, false);
    if (!entry || !entry->configured) return 0;
    return entry->count;
}

static void MasterMenu_SetSkinPoolFromCSV(const char* weaponId, const char* csv)
{
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, true);
    if (!entry) return;
    entry->configured = true;
    entry->count = 0;
    if (!csv || !csv[0])
        return;

    const char* p = csv;
    while (*p)
    {
        while (*p == ' ' || *p == '\t' || *p == ',') p++;
        if (!*p) break;
        const char* start = p;
        while (*p && *p != ',') p++;
        const char* end = p;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) end--;
        size_t len = (size_t)(end - start);
        if (len > 0)
        {
            char token[64];
            if (len >= sizeof(token)) len = sizeof(token) - 1;
            memcpy(token, start, len);
            token[len] = '\0';
            AddSkinToEntryUnique(entry, token);
        }
    }
}

void MasterMenu_SendSkinRotationConfig(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "amx_skin_autodeploy %d\n", g_MasterSettings.auto_deploy_skins ? 1 : 0);
    gEngfuncs.pfnClientCmd(cmd);
    snprintf(cmd, sizeof(cmd), "amx_skin_autokill %d\n", g_MasterSettings.auto_kill_skins ? 1 : 0);
    gEngfuncs.pfnClientCmd(cmd);
    snprintf(cmd, sizeof(cmd), "amx_skin_rot_config %d %d %d %d\n",
             g_MasterSettings.skin_rot_deploy_slots & 7,
             g_MasterSettings.skin_rot_kill_slots & 7,
             g_MasterSettings.skin_rot_order ? 1 : 0,
             g_MasterSettings.skin_rot_kill_any ? 1 : 0);
    gEngfuncs.pfnClientCmd(cmd);
}

void MasterMenu_SendSkinPool(const char* weaponId)
{
    if (!gEngfuncs.pfnClientCmd || !weaponId || !weaponId[0])
        return;
    SkinPoolEntry* entry = FindOrCreateSkinPool(weaponId, false);
    if (!entry || !entry->configured)
        return;

    char cmd[240];
    snprintf(cmd, sizeof(cmd), "amx_skin_pool_clear %s\n", weaponId);
    gEngfuncs.pfnClientCmd(cmd);

    char chunk[160];
    chunk[0] = '\0';
    size_t chunkLen = 0;

    for (int i = 0; i < entry->count; i++)
    {
        const char* sid = entry->skinIds[i];
        size_t sLen = strlen(sid);
        if (sLen == 0) continue;

        size_t needed = (chunkLen > 0 ? 1 : 0) + sLen;
        if (chunkLen > 0 && chunkLen + needed > 120)
        {
            snprintf(cmd, sizeof(cmd), "amx_skin_pool_add %s \"%s\"\n", weaponId, chunk);
            gEngfuncs.pfnClientCmd(cmd);
            chunk[0] = '\0';
            chunkLen = 0;
        }
        if (chunkLen + sLen + 2 < sizeof(chunk))
        {
            if (chunkLen > 0)
                chunk[chunkLen++] = ',';
            memcpy(chunk + chunkLen, sid, sLen);
            chunkLen += sLen;
            chunk[chunkLen] = '\0';
        }
    }

    if (chunkLen > 0)
    {
        snprintf(cmd, sizeof(cmd), "amx_skin_pool_add %s \"%s\"\n", weaponId, chunk);
        gEngfuncs.pfnClientCmd(cmd);
    }
}

void MasterMenu_SendAllSkinPools(void)
{
    for (int i = 0; i < s_NumSkinPools; i++)
    {
        if (s_SkinPools[i].configured)
            MasterMenu_SendSkinPool(s_SkinPools[i].weaponId);
    }
}

void MasterMenu_MarkDirty(bool bImmediate)
{
    s_bConfigDirty = true;
    s_dwDirtyTime = GetTickCount();
    if (bImmediate)
    {
        MasterMenu_SaveConfig();
        s_bConfigDirty = false;
    }
}

void MasterMenu_CheckAutoSave(void)
{
    if (s_bConfigDirty)
    {
        DWORD dwNow = GetTickCount();
        if (dwNow - s_dwDirtyTime >= MASTER_MENU_AUTOSAVE_DEBOUNCE_MS)
        {
            MasterMenu_SaveConfig();
            s_bConfigDirty = false;
        }
    }
}

// =============================================================================
// Standalone Weapon Inspection System (csldr lookat port for MetaHook)
// =============================================================================
enum WeaponIdType {
    WEAPON_NONE = 0,
    WEAPON_P228 = 1,
    WEAPON_GLOCK = 2,
    WEAPON_SCOUT = 3,
    WEAPON_HEGRENADE = 4,
    WEAPON_XM1014 = 5,
    WEAPON_C4 = 6,
    WEAPON_MAC10 = 7,
    WEAPON_AUG = 8,
    WEAPON_SMOKEGRENADE = 9,
    WEAPON_ELITE = 10,
    WEAPON_FIVESEVEN = 11,
    WEAPON_UMP45 = 12,
    WEAPON_SG550 = 13,
    WEAPON_GALIL = 14,
    WEAPON_FAMAS = 15,
    WEAPON_USP = 16,
    WEAPON_GLOCK18 = 17,
    WEAPON_AWP = 18,
    WEAPON_MP5N = 19,
    WEAPON_M249 = 20,
    WEAPON_M3 = 21,
    WEAPON_M4A1 = 22,
    WEAPON_TMP = 23,
    WEAPON_G3SG1 = 24,
    WEAPON_FLASHBANG = 25,
    WEAPON_DEAGLE = 26,
    WEAPON_SG552 = 27,
    WEAPON_AK47 = 28,
    WEAPON_KNIFE = 29,
    WEAPON_P90 = 30
};

#define GLOCK18_IDLE2 1
#define GLOCK18_IDLE3 2
#define USP_ATTACH_SILENCER 7
#define USP_UNSIL_IDLE 8
#define USP_DETACH_SILENCER 15
#define ELITE_IDLE_LEFTEMPTY 1
#define M4A1_ATTACH_SILENCER 6
#define M4A1_UNSIL_IDLE 7
#define M4A1_DETACH_SILENCER 13

// Standard CS inspect animation index fallback table (matching csldr / inspect_raw.c)
static const int s_inspectAnims[] =
{
    0,  /* 0: none */
    7,  /* 1: p228 */
    13, /* 2: glock */
    5,  /* 3: scout */
    4,  /* 4: hegrenade */
    7,  /* 5: xm1014 */
    4,  /* 6: c4 */
    6,  /* 7: mac10 */
    6,  /* 8: aug */
    4,  /* 9: smokegrenade */
    16, /* 10: elite */
    6,  /* 11: fiveseven */
    6,  /* 12: ump45 */
    5,  /* 13: sg550 */
    6,  /* 14: galil */
    6,  /* 15: famas */
    16, /* 16: usp */
    13, /* 17: glock18 */
    6,  /* 18: awp */
    6,  /* 19: mp5n */
    5,  /* 20: m249 */
    7,  /* 21: m3 */
    14, /* 22: m4a1 */
    6,  /* 23: tmp */
    5,  /* 24: g3sg1 */
    4,  /* 25: flashbang */
    6,  /* 26: deagle */
    6,  /* 27: sg552 */
    6,  /* 28: ak47 */
    8,  /* 29: knife */
    6   /* 30: p90 */
};

static float s_flInspectEndTime = 0.0f;
static float s_flOldViewAnimTime = 0.0f;
static int s_iOldViewSequence = -1;
static int s_iInspectSequence = -1;

static int s_currentWeaponId = 0;
static weapon_data_t s_currentWeapon = { 0 };
static int s_iSpectatorUser1 = 0;
static int s_iOwnedWeaponsMask = 0;
static pfnUserMsgHook s_pfnOrigCurWeapon = NULL;

// Optimistic Weapon Switch state
static int s_iOptTargetWeaponId = 0;
static struct model_s* s_pOptTargetModel = NULL;
static struct model_s* s_pOptOrigModel = NULL;
static float s_flOptSwitchUntil = 0.0f;
static int s_iOptDrawSequence = -1;
static float s_flOptAnimTime = 0.0f;

// Standard CS viewmodel draw sequence fallback table
static const int s_drawAnims[] =
{
    0,  /* 0: none */
    6,  /* 1: p228 */
    8,  /* 2: glock */
    4,  /* 3: scout */
    3,  /* 4: hegrenade */
    6,  /* 5: xm1014 */
    3,  /* 6: c4 */
    5,  /* 7: mac10 */
    5,  /* 8: aug */
    3,  /* 9: smokegrenade */
    15, /* 10: elite */
    5,  /* 11: fiveseven */
    5,  /* 12: ump45 */
    4,  /* 13: sg550 */
    5,  /* 14: galil */
    5,  /* 15: famas */
    6,  /* 16: usp */
    8,  /* 17: glock18 */
    5,  /* 18: awp */
    5,  /* 19: mp5n */
    4,  /* 20: m249 */
    6,  /* 21: m3 */
    5,  /* 22: m4a1 */
    5,  /* 23: tmp */
    4,  /* 24: g3sg1 */
    3,  /* 25: flashbang */
    5,  /* 26: deagle */
    5,  /* 27: sg552 */
    5,  /* 28: ak47 */
    3,  /* 29: knife */
    5   /* 30: p90 */
};

static int MasterMenu_GetWeaponIdFromModelName(const char* modelName)
{
    if (!modelName || !modelName[0]) return WEAPON_NONE;
    std::string s = modelName;
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    if (s.find("p228") != std::string::npos) return WEAPON_P228;
    if (s.find("scout") != std::string::npos) return WEAPON_SCOUT;
    if (s.find("hegrenade") != std::string::npos) return WEAPON_HEGRENADE;
    if (s.find("xm1014") != std::string::npos) return WEAPON_XM1014;
    if (s.find("c4") != std::string::npos) return WEAPON_C4;
    if (s.find("mac10") != std::string::npos) return WEAPON_MAC10;
    if (s.find("aug") != std::string::npos) return WEAPON_AUG;
    if (s.find("smokegrenade") != std::string::npos) return WEAPON_SMOKEGRENADE;
    if (s.find("elite") != std::string::npos) return WEAPON_ELITE;
    if (s.find("fiveseven") != std::string::npos) return WEAPON_FIVESEVEN;
    if (s.find("ump45") != std::string::npos) return WEAPON_UMP45;
    if (s.find("sg550") != std::string::npos) return WEAPON_SG550;
    if (s.find("galil") != std::string::npos) return WEAPON_GALIL;
    if (s.find("famas") != std::string::npos) return WEAPON_FAMAS;
    if (s.find("usp") != std::string::npos) return WEAPON_USP;
    if (s.find("glock18") != std::string::npos || s.find("glock") != std::string::npos) return WEAPON_GLOCK18;
    if (s.find("awp") != std::string::npos) return WEAPON_AWP;
    if (s.find("mp5n") != std::string::npos || s.find("mp5") != std::string::npos) return WEAPON_MP5N;
    if (s.find("m249") != std::string::npos) return WEAPON_M249;
    if (s.find("m3") != std::string::npos) return WEAPON_M3;
    if (s.find("m4a1") != std::string::npos) return WEAPON_M4A1;
    if (s.find("tmp") != std::string::npos) return WEAPON_TMP;
    if (s.find("g3sg1") != std::string::npos) return WEAPON_G3SG1;
    if (s.find("flashbang") != std::string::npos) return WEAPON_FLASHBANG;
    if (s.find("deagle") != std::string::npos) return WEAPON_DEAGLE;
    if (s.find("sg552") != std::string::npos) return WEAPON_SG552;
    if (s.find("ak47") != std::string::npos) return WEAPON_AK47;
    if (s.find("knife") != std::string::npos) return WEAPON_KNIFE;
    if (s.find("p90") != std::string::npos) return WEAPON_P90;
    return WEAPON_NONE;
}

static bool IsIdleSequence(int seq, int weaponID)
{
    if (seq == 0)
        return true;

    switch (weaponID)
    {
    case WEAPON_ELITE:
        return (seq == ELITE_IDLE_LEFTEMPTY);
    case WEAPON_USP:
        return (seq == USP_UNSIL_IDLE);
    case WEAPON_GLOCK:
    case WEAPON_GLOCK18:
        return (seq == GLOCK18_IDLE2 || seq == GLOCK18_IDLE3);
    case WEAPON_M4A1:
        return (seq == M4A1_UNSIL_IDLE);
    default:
        break;
    }
    return false;
}

static int LookupInspectSequence(studiohdr_t* hdr, int curSequence, int weaponID)
{
    if (!hdr || hdr->numseq <= 0 || hdr->seqindex <= 0)
        return -1;

    mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)((unsigned char*)hdr + hdr->seqindex);

    // 1. Check for labeled inspect sequences first
    bool bIsUnsilenced = false;
    if (weaponID == WEAPON_USP && curSequence >= USP_UNSIL_IDLE && curSequence != 16)
        bIsUnsilenced = true;
    else if (weaponID == WEAPON_M4A1 && curSequence >= M4A1_UNSIL_IDLE && curSequence != 14)
        bIsUnsilenced = true;

    if (bIsUnsilenced)
    {
        for (int s = 0; s < hdr->numseq; s++)
        {
            std::string lbl = pseqs[s].label;
            std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);
            if (lbl.find("unsil") != std::string::npos &&
                (lbl.find("look") != std::string::npos || lbl.find("inspect") != std::string::npos))
            {
                return s;
            }
        }
    }

    for (int s = 0; s < hdr->numseq; s++)
    {
        std::string lbl = pseqs[s].label;
        std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);
        if (lbl.find("lookat") != std::string::npos ||
            lbl.find("inspect") != std::string::npos ||
            lbl.find("look_at") != std::string::npos ||
            (lbl.find("look") != std::string::npos && lbl.find("idle") == std::string::npos))
        {
            if (bIsUnsilenced && (s + 1 < hdr->numseq))
            {
                std::string nextLbl = pseqs[s + 1].label;
                std::transform(nextLbl.begin(), nextLbl.end(), nextLbl.begin(), ::tolower);
                if (nextLbl.find("unsil") != std::string::npos || nextLbl.find("look") != std::string::npos)
                    return s + 1;
            }
            return s;
        }
    }

    // 2. Fallback to standard CS sequence table
    if (weaponID > WEAPON_NONE && weaponID < (int)(sizeof(s_inspectAnims) / sizeof(s_inspectAnims[0])))
    {
        int target = s_inspectAnims[weaponID];
        if (bIsUnsilenced && target > 0)
        {
            target += 1;
        }

        if (target >= 0 && target < hdr->numseq)
            return target;
    }

    return -1;
}

static int __MsgFunc_CurWeapon(const char *pszName, int iSize, void *pbuf)
{
    if (pbuf && iSize >= 3)
    {
        unsigned char* b = (unsigned char*)pbuf;
        int iState = (int)b[0];
        int iId = (int)b[1];
        int iClip = (int)b[2];

        if (iState)
        {
            if (s_currentWeaponId != iId)
            {
                s_flInspectEndTime = 0.0f;
            }
            if (s_iOptTargetWeaponId != 0)
            {
                if (iId == s_iOptTargetWeaponId)
                {
                    s_iOptTargetWeaponId = 0;
                    s_pOptTargetModel = NULL;
                    s_pOptOrigModel = NULL;
                    s_flOptSwitchUntil = 0.0f;
                    s_iOptDrawSequence = -1;
                }
            }
            s_currentWeaponId = iId;
            s_currentWeapon.m_iId = iId;
            s_currentWeapon.m_iClip = iClip;
        }
    }

    if (s_pfnOrigCurWeapon)
        return s_pfnOrigCurWeapon(pszName, iSize, pbuf);
    return 0;
}

void MasterMenu_TriggerInspect(void)
{
    if (s_iSpectatorUser1 != 0)
        return;

    if (s_currentWeapon.m_fInReload || s_currentWeapon.m_fInSpecialReload)
        return;

    cl_entity_t *vm = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
    if (!vm || !vm->model)
        return;

    int weaponID = s_currentWeaponId;
    if (weaponID <= 0 && vm->model->name)
    {
        weaponID = MasterMenu_GetWeaponIdFromModelName(vm->model->name);
    }
    if (weaponID <= 0)
        return;

    if (weaponID == WEAPON_USP)
    {
        if (vm->curstate.sequence == USP_ATTACH_SILENCER || vm->curstate.sequence == USP_DETACH_SILENCER)
            return;
    }
    else if (weaponID == WEAPON_M4A1)
    {
        if (vm->curstate.sequence == M4A1_ATTACH_SILENCER || vm->curstate.sequence == M4A1_DETACH_SILENCER)
            return;
    }

    studiohdr_t *hdr = (studiohdr_t *)vm->model->cache.data;
    if (!hdr)
        return;

    int sequence = LookupInspectSequence(hdr, vm->curstate.sequence, weaponID);
    if (sequence < 0 || sequence >= hdr->numseq)
        return;

    mstudioseqdesc_t *pseqs = (mstudioseqdesc_t *)((unsigned char *)hdr + hdr->seqindex);
    float fps = (pseqs[sequence].fps > 0.0f) ? pseqs[sequence].fps : 30.0f;
    float duration = (float)pseqs[sequence].numframes / fps;
    float clientTime = (float)(gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0);

    s_flInspectEndTime = clientTime + duration;
    s_iInspectSequence = sequence;
    s_iOldViewSequence = sequence;
    s_flOldViewAnimTime = vm->curstate.animtime;

    if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_WeaponAnimation)
    {
        gEngfuncs.pEventAPI->EV_WeaponAnimation(sequence, vm->curstate.body);
    }
    else if (gEngfuncs.pfnWeaponAnim)
    {
        gEngfuncs.pfnWeaponAnim(sequence, vm->curstate.body);
    }

    vm->curstate.sequence = sequence;
    vm->curstate.animtime = clientTime;
    s_flOldViewAnimTime = vm->curstate.animtime;
}

void MasterMenu_InspectThink(void)
{
    float clientTime = (float)(gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0);

    // Maintain optimistic weapon switch visual until server confirms CurWeapon or timeout expires
    if (s_iOptTargetWeaponId != 0)
    {
        cl_entity_t *vm = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
        if (s_flOptSwitchUntil <= clientTime || s_iSpectatorUser1 != 0)
        {
            if (vm && s_pOptOrigModel && s_currentWeaponId != s_iOptTargetWeaponId)
                vm->model = s_pOptOrigModel;
            s_iOptTargetWeaponId = 0;
            s_pOptTargetModel = NULL;
            s_pOptOrigModel = NULL;
            s_flOptSwitchUntil = 0.0f;
            s_iOptDrawSequence = -1;
        }
        else if (vm && s_pOptTargetModel)
        {
            vm->model = s_pOptTargetModel;
            if (s_iOptDrawSequence >= 0)
            {
                vm->curstate.sequence = s_iOptDrawSequence;
                vm->curstate.animtime = s_flOptAnimTime;
            }
            return;
        }
    }

    if (s_flInspectEndTime > clientTime)
    {
        cl_entity_t *vm = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
        if (!vm)
            return;

        int weaponID = s_currentWeaponId;
        if (weaponID <= 0 && vm->model && vm->model->name)
        {
            weaponID = MasterMenu_GetWeaponIdFromModelName(vm->model->name);
        }

        // If player triggered an active action (attack, reload, deploy), cancel inspect
        if (!IsIdleSequence(vm->curstate.sequence, weaponID) && vm->curstate.sequence != s_iInspectSequence)
        {
            s_flInspectEndTime = 0.0f;
            return;
        }

        // If engine/prediction switched viewmodel to idle, restore inspect animation and original start time
        if (IsIdleSequence(vm->curstate.sequence, weaponID))
        {
            vm->curstate.sequence = s_iInspectSequence;
            vm->curstate.animtime = s_flOldViewAnimTime;
        }
        else
        {
            // Inspect sequence is active, track its start time
            s_flOldViewAnimTime = vm->curstate.animtime;
        }

        s_iOldViewSequence = vm->curstate.sequence;
    }
}

void MasterMenu_PlayClickSFX(void)
{
    if (!gEngfuncs.pfnPlaySoundByName)
        return;

    DWORD dwNow = GetTickCount();
    if (dwNow - s_dwLastClickSfxTime < 40)
        return;
    s_dwLastClickSfxTime = dwNow;

    gEngfuncs.pfnPlaySoundByName("buttons/blip1.wav", 0.22f);
}

void MasterMenu_SendWeaponsSync(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    int prim = 0;
    int sec = 0;
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cvP = gEngfuncs.pfnGetCvarPointer("csdm_primary_idx");
        cvar_t* cvS = gEngfuncs.pfnGetCvarPointer("csdm_secondary_idx");
        if (cvP) prim = (int)(cvP->value + 0.5f);
        if (cvS) sec = (int)(cvS->value + 0.5f);
    }
    if (prim < 0) prim = 0;
    if (prim > 6) prim = 6;
    if (sec < 0) sec = 0;
    if (sec > 2) sec = 2;

    char cmd[64];
    snprintf(cmd, sizeof(cmd), "csdm_set_weapons %d %d\n", prim, sec);
    gEngfuncs.pfnClientCmd(cmd);

    int m4Silen = 0;
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cvSil = gEngfuncs.pfnGetCvarPointer("csdm_m4a1_silencer");
        if (cvSil && cvSil->value != 0.0f) m4Silen = 1;
    }
    snprintf(cmd, sizeof(cmd), "csdm_set_m4a1_silencer %d\n", m4Silen);
    gEngfuncs.pfnClientCmd(cmd);
}

void MasterMenu_PostInitSync(void)
{
    if (!s_bPostConfigSynced)
    {
        s_bPostConfigSynced = true;
        MasterMenu_LoadConfig();
        if (s_bTpBindMigratedDirty)
        {
            s_bTpBindMigratedDirty = false;
            MasterMenu_MarkDirty(false);
        }
    }
}

void MasterMenu_UpdateMenuOpenCVar(bool waitingForBind)
{
    static int s_iLastMenuOpenState = -1;
    int nextState = (s_bMenuOpen || waitingForBind) ? 1 : 0;
    if (nextState == s_iLastMenuOpenState)
        return;
    s_iLastMenuOpenState = nextState;

    const char* valStr = nextState ? "1" : "0";
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("mm_menu_open");
        if (cv) cv->value = (float)nextState;
    }
    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue("mm_menu_open", (float)nextState);
    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set("mm_menu_open", (char*)valStr);
}

static bool s_bPendingServerSync = false;
static std::vector<std::string> s_ServerSyncQueue;

static void QueueServerCmd(const char* cmd)
{
    if (cmd && cmd[0])
        s_ServerSyncQueue.push_back(cmd);
}

static void FlushServerSyncQueue(int maxPerFrame)
{
    if (!gEngfuncs.pfnClientCmd || s_ServerSyncQueue.empty())
        return;

    int sent = 0;
    while (sent < maxPerFrame && !s_ServerSyncQueue.empty())
    {
        gEngfuncs.pfnClientCmd((char*)s_ServerSyncQueue.front().c_str());
        s_ServerSyncQueue.erase(s_ServerSyncQueue.begin());
        sent++;
    }
}

static void MasterMenu_SyncServerSettings(void)
{
    if (Demos_IsPlayingback())
        return;

    if (s_bPendingServerSync)
    {
        if (!gEngfuncs.GetLocalPlayer || !gEngfuncs.pfnClientCmd)
            return;

        cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
        if (!pLocal || pLocal->index < 1 || pLocal->index > 32)
            return;

        s_bPendingServerSync = false;
        s_ServerSyncQueue.clear();

        auto GetCVF = [](const char* name, float defVal) -> float {
            if (gEngfuncs.pfnGetCvarPointer)
            {
                cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
                if (cv) return cv->value;
            }
            return defVal;
        };

        int kp = (GetCVF("dm_killpulse", 0.0f) > 0.0f) ? 1 : 0;
        float kpDur = GetCVF("dm_killpulse_dur", 2.5f);
        if (kpDur < 2.0f) kpDur = 2.0f;
        if (kpDur > 3.0f) kpDur = 3.0f;

        int bounty = (GetCVF("dm_bounty", 0.0f) > 0.0f) ? 1 : 0;
        int bountyWpn = (int)(GetCVF("dm_bounty_weapon_mode", 1.0f) + 0.5f);
        if (bountyWpn < 0) bountyWpn = 0;
        if (bountyWpn > 2) bountyWpn = 2;

        int smartSpawn = (GetCVF("csdm_smart_spawn", 1.0f) > 0.0f) ? 1 : 0;
        int hsRefill = (GetCVF("dm_hs_refill", 0.0f) > 0.0f) ? 1 : 0;

        int retakeAbil = (GetCVF("retake_abilities", 0.0f) > 0.0f) ? 1 : 0;
        int retakeBots = (int)(GetCVF("retake_bots", 4.0f) + 0.5f);
        if (retakeBots < 3) retakeBots = 3;
        if (retakeBots > 5) retakeBots = 5;
        int retakeC4 = (int)(GetCVF("retake_c4_time", 25.0f) + 0.5f);
        if (retakeC4 < 15) retakeC4 = 15;
        if (retakeC4 > 40) retakeC4 = 40;
        int roundResetAbil = (GetCVF("amx_abilities_round_reset", 1.0f) > 0.0f) ? 1 : 0;

        int csdmPrim = (int)(GetCVF("csdm_primary_idx", 0.0f) + 0.5f);
        if (csdmPrim < 0) csdmPrim = 0;
        if (csdmPrim > 6) csdmPrim = 6;
        int csdmSec = (int)(GetCVF("csdm_secondary_idx", 0.0f) + 0.5f);
        if (csdmSec < 0) csdmSec = 0;
        if (csdmSec > 2) csdmSec = 2;

        int escaBox = (GetCVF("esca_spawn_box", 0.0f) > 0.0f) ? 1 : 0;
        float escaBoxDur = GetCVF("esca_spawn_box_dur", 1.2f);
        if (escaBoxDur < 0.5f) escaBoxDur = 0.5f;
        if (escaBoxDur > 2.0f) escaBoxDur = 2.0f;

        char cmd[256];
        // Pull authoritative server-side match durations, default bots and bot AI (last changer wins)
        QueueServerCmd("amx_req_mode_timelimits\n");
        QueueServerCmd("amx_req_default_bots\n");
        QueueServerCmd("amx_req_bot_ai\n");
        snprintf(cmd, sizeof(cmd), "csdm_set_weapons %d %d\n", csdmPrim, csdmSec);
        QueueServerCmd(cmd);
        int m4Silen = (GetCVF("csdm_m4a1_silencer", 0.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "csdm_set_m4a1_silencer %d\n", m4Silen);
        QueueServerCmd(cmd);
        int ggOn = (GetCVF("csdm_gungame", 0.0f) > 0.0f) ? 1 : 0;
        int ggMask = (int)(GetCVF("csdm_gg_mask", 2047.0f) + 0.5f) & 0x7FF;
        if (ggMask == 0) ggMask = 0x7FF;
        int ggRifleKills = (int)(GetCVF("csdm_gg_rifle_kills", 2.0f) + 0.5f);
        if (ggRifleKills < 1) ggRifleKills = 1;
        if (ggRifleKills > 10) ggRifleKills = 10;
        int ggSniperKills = (int)(GetCVF("csdm_gg_sniper_kills", 2.0f) + 0.5f);
        if (ggSniperKills < 1) ggSniperKills = 1;
        if (ggSniperKills > 10) ggSniperKills = 10;
        snprintf(cmd, sizeof(cmd), "csdm_set_gungame_cfg %d %d %d %d 1\n", ggOn, ggMask, ggRifleKills, ggSniperKills);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "esca_set_spawn_box %d %.2f\n", escaBox, escaBoxDur);
        QueueServerCmd(cmd);
        int smGrav = (int)(GetCVF("sm_gravity", 230.0f) + 0.5f);
        if (smGrav < 100) smGrav = 100;
        if (smGrav > 800) smGrav = 800;
        int smAir = (int)(GetCVF("sm_airaccel", 477.0f) + 0.5f);
        if (smAir < 10) smAir = 10;
        if (smAir > 2000) smAir = 2000;
        int smAirAcc = (GetCVF("sm_air_accuracy", 1.0f) > 0.0f) ? 1 : 0;
        int smBots = (int)(GetCVF("sm_bot_count", 6.0f) + 0.5f);
        if (smBots < 0) smBots = 0;
        if (smBots > 12) smBots = 12;
        int smFair = (int)(GetCVF("sm_bot_fairness", 1.0f) + 0.5f);
        if (smFair < 0) smFair = 0;
        if (smFair > 4) smFair = 4;
        int smFFA = (GetCVF("sm_ffa", 1.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "scoutsman_set_config %d %d %d %d %d %d\n", smGrav, smAir, smAirAcc, smBots, smFair, smFFA);
        QueueServerCmd(cmd);
        int snFFA = (GetCVF("snow_ffa", 0.0f) > 0.0f) ? 1 : 0;
        int snOne = (GetCVF("snow_oneshot", 0.0f) > 0.0f) ? 1 : 0;
        int snRmb = (int)(GetCVF("snow_rmb_mode", 0.0f) + 0.5f);
        if (snRmb < 0) snRmb = 0;
        if (snRmb > 1) snRmb = 1;
        int snDmg = (int)(GetCVF("snow_damage", 35.0f) + 0.5f);
        if (snDmg < 15) snDmg = 15;
        if (snDmg > 100) snDmg = 100;
        int snGrav = (int)(GetCVF("snow_gravity", 800.0f) + 0.5f);
        if (snGrav < 300) snGrav = 300;
        if (snGrav > 800) snGrav = 800;
        int snBots = (int)(GetCVF("snow_bot_count", 6.0f) + 0.5f);
        if (snBots < 0) snBots = 0;
        if (snBots > 12) snBots = 12;
        int snFrost = (GetCVF("snow_frost", 1.0f) > 0.0f) ? 1 : 0;
        int snBounce = (GetCVF("snow_bounce", 1.0f) > 0.0f) ? 1 : 0;
        int snGifts = (GetCVF("snow_gifts", 1.0f) > 0.0f) ? 1 : 0;
        int snFire = (GetCVF("snow_campfires", 1.0f) > 0.0f) ? 1 : 0;
        int snTurr = (GetCVF("snow_snowman_turret", 1.0f) > 0.0f) ? 1 : 0;
        int snEvents = (GetCVF("snow_events", 1.0f) > 0.0f) ? 1 : 0;
        int snJingle = (GetCVF("snow_jingle", 1.0f) > 0.0f) ? 1 : 0;
        int snAutoWin = (GetCVF("snow_auto_winter", 1.0f) > 0.0f) ? 1 : 0;
        int snHill = (GetCVF("snow_hill", 1.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "snowball_set_config %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
                 snFFA, snOne, snRmb, snDmg, snGrav, snBots, snFrost, snBounce, snGifts, snFire, snTurr, snEvents, snJingle, snAutoWin, snHill);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "dm_set_killpulse %d %.2f\n", kp, kpDur);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "dm_set_bounty %d %d\n", bounty, bountyWpn);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "csdm_set_smart_spawn %d\n", smartSpawn);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "dm_set_hs_refill %d\n", hsRefill);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "retake_set_config %d %d %d\n", retakeAbil, retakeBots, retakeC4);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "amx_set_abilities_round_reset %d\n", roundResetAbil);
        QueueServerCmd(cmd);
        int animeHit = (GetCVF("ch_anime_hit", 1.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "amx_anime_hit_enable %d\n", animeHit);
        QueueServerCmd(cmd);
        int hsEn = (GetCVF("wm_hs_enable", 1.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "cs2_hs_set_enable %d\n", hsEn);
        QueueServerCmd(cmd);
        int hsDecal = (GetCVF("wm_hs_wall_decal", 1.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "cs2_hs_set_decal %d\n", hsDecal);
        QueueServerCmd(cmd);
        int valKillSnd = (GetCVF("wm_hs_val_kill_snd", 0.0f) > 0.0f) ? 1 : 0;
        int valHsSnd   = (GetCVF("wm_hs_val_hs_snd", 0.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "cs2_hs_set_sounds %d %d\n", valKillSnd, valHsSnd);
        QueueServerCmd(cmd);
        int bhopOn = (GetCVF("spec_bhop", 1.0f) > 0.0f) ? 1 : 0;
        snprintf(cmd, sizeof(cmd), "amx_bhop_enable %d\n", bhopOn);
        QueueServerCmd(cmd);

        // Equipped skins
        for (int i = 0; i < s_NumEquippedSkins; i++)
        {
            if (strcmp(s_EquippedSkins[i].skinId, "default") != 0 && s_EquippedSkins[i].skinId[0] != '\0')
            {
                snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"\n", s_EquippedSkins[i].weaponId, s_EquippedSkins[i].skinId);
                QueueServerCmd(cmd);
            }
        }

        // Skin rotation config
        snprintf(cmd, sizeof(cmd), "amx_skin_autodeploy %d\n", g_MasterSettings.auto_deploy_skins ? 1 : 0);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "amx_skin_autokill %d\n", g_MasterSettings.auto_kill_skins ? 1 : 0);
        QueueServerCmd(cmd);
        snprintf(cmd, sizeof(cmd), "amx_skin_rot_config %d %d %d %d\n",
                 g_MasterSettings.skin_rot_deploy_slots & 7,
                 g_MasterSettings.skin_rot_kill_slots & 7,
                 g_MasterSettings.skin_rot_order ? 1 : 0,
                 g_MasterSettings.skin_rot_kill_any ? 1 : 0);
        QueueServerCmd(cmd);

        // Skin pools (chunked identically to MasterMenu_SendSkinPool)
        for (int p = 0; p < s_NumSkinPools; p++)
        {
            SkinPoolEntry* entry = &s_SkinPools[p];
            if (!entry->configured) continue;
            snprintf(cmd, sizeof(cmd), "amx_skin_pool_clear %s\n", entry->weaponId);
            QueueServerCmd(cmd);

            char chunk[160];
            chunk[0] = '\0';
            size_t chunkLen = 0;
            for (int i = 0; i < entry->count; i++)
            {
                const char* sid = entry->skinIds[i];
                size_t sLen = strlen(sid);
                if (sLen == 0) continue;
                size_t needed = (chunkLen > 0 ? 1 : 0) + sLen;
                if (chunkLen > 0 && chunkLen + needed > 120)
                {
                    snprintf(cmd, sizeof(cmd), "amx_skin_pool_add %s \"%s\"\n", entry->weaponId, chunk);
                    QueueServerCmd(cmd);
                    chunk[0] = '\0';
                    chunkLen = 0;
                }
                if (chunkLen + sLen + 2 < sizeof(chunk))
                {
                    if (chunkLen > 0) chunk[chunkLen++] = ',';
                    memcpy(chunk + chunkLen, sid, sLen);
                    chunkLen += sLen;
                    chunk[chunkLen] = '\0';
                }
            }
            if (chunkLen > 0)
            {
                snprintf(cmd, sizeof(cmd), "amx_skin_pool_add %s \"%s\"\n", entry->weaponId, chunk);
                QueueServerCmd(cmd);
            }
        }
    }

    // Pace queued commands across frames (2 per frame) to avoid stringcmd flood bursts
    FlushServerSyncQueue(2);
}

void MasterMenu_ResetInspect(void)
{
    s_NumServerSyncedSkins = 0;
    s_bPendingServerSync = true;
    s_ServerSyncQueue.clear();
    s_flInspectEndTime = 0.0f;
    s_iInspectSequence = -1;
    s_iOldViewSequence = -1;
    s_flOldViewAnimTime = 0.0f;
    s_iOptTargetWeaponId = 0;
    s_pOptTargetModel = NULL;
    s_pOptOrigModel = NULL;
    s_flOptSwitchUntil = 0.0f;
    s_iOptDrawSequence = -1;
}

void MasterMenu_PostRunCmd(struct local_state_s *from, struct local_state_s *to, struct usercmd_s *cmd, int runfuncs, double time, unsigned int random_seed)
{
    if (from)
    {
        s_iSpectatorUser1 = from->playerstate.iuser1;
        s_iOwnedWeaponsMask = from->client.weapons;
        if (from->client.m_iId > 0 && from->client.m_iId < 64)
        {
            s_currentWeaponId = from->client.m_iId;
            s_currentWeapon = from->weapondata[from->client.m_iId];
        }
    }

    if (cmd)
    {
        if (cmd->buttons & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD))
        {
            s_flInspectEndTime = 0.0f;
        }
    }

    if (s_currentWeapon.m_fInReload || s_currentWeapon.m_fInSpecialReload)
    {
        s_flInspectEndTime = 0.0f;
    }

    if (s_flInspectEndTime > 0.0f)
    {
        MasterMenu_InspectThink();
    }
}

void MasterMenu_SetInspectKey(const char* key)
{
    char cmd[128];
    if (g_MasterSettings.inspect_key[0])
    {
        snprintf(cmd, sizeof(cmd), "unbind \"%s\"\n", g_MasterSettings.inspect_key);
        if (gEngfuncs.pfnClientCmd)
            gEngfuncs.pfnClientCmd(cmd);
    }

    if (key && key[0])
    {
        strncpy(g_MasterSettings.inspect_key, key, sizeof(g_MasterSettings.inspect_key) - 1);
        g_MasterSettings.inspect_key[sizeof(g_MasterSettings.inspect_key) - 1] = '\0';

        snprintf(cmd, sizeof(cmd), "bind \"%s\" \"lookat\"\n", g_MasterSettings.inspect_key);
        if (gEngfuncs.pfnClientCmd)
            gEngfuncs.pfnClientCmd(cmd);
    }
    else
    {
        g_MasterSettings.inspect_key[0] = '\0';
    }

    MasterMenu_MarkDirty(true);
}

void MasterMenu_ApplyInspectKey(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    if (g_MasterSettings.inspect_key[0])
    {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "bind \"%s\" \"lookat\"\n", g_MasterSettings.inspect_key);
        gEngfuncs.pfnClientCmd(cmd);
    }
}

void MasterMenu_ApplyCustomFOV(void)
{
    bool bEnable = false;
    cvar_t *cvEnable = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_custom_fov") : NULL;
    if (cvEnable)
        bEnable = (cvEnable->value != 0.0f);

    int fovVal = 90;
    cvar_t *cvVal = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_custom_fov_value") : NULL;
    if (cvVal)
        fovVal = (int)(cvVal->value + 0.5f);

    fovVal = 70 + ((fovVal - 70 + 2) / 5) * 5;
    if (fovVal < 70) fovVal = 70;
    if (fovVal > 150) fovVal = 150;

    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("default_fov", bEnable ? (float)fovVal : 90.0f);
    }

    if (gEngfuncs.pfnClientCmd)
    {
        char cmd[128];
        if (bEnable)
        {
            snprintf(cmd, sizeof(cmd), "amx_fov_enable 1; amx_fov_set %d; default_fov %d\n", fovVal, fovVal);
        }
        else
        {
            snprintf(cmd, sizeof(cmd), "amx_fov_enable 0; default_fov 90\n");
        }
        gEngfuncs.pfnClientCmd(cmd);
    }
}

void MasterMenu_ApplyRightHand(void)
{
    int val = g_MasterSettings.righthand ? 1 : 0;
    const char* valStr = val ? "1" : "0";
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("cl_righthand");
        if (cv) cv->value = (float)val;
    }
    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue("cl_righthand", (float)val);
    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set("cl_righthand", (char*)valStr);
    if (gEngfuncs.pfnClientCmd)
    {
        char cmd[32];
        snprintf(cmd, sizeof(cmd), "cl_righthand %d\n", val);
        gEngfuncs.pfnClientCmd(cmd);
    }
}

void MasterMenu_SetRightHand(bool rightHand, bool saveConfig)
{
    g_MasterSettings.righthand = rightHand ? 1 : 0;
    MasterMenu_ApplyRightHand();
    if (saveConfig)
        MasterMenu_MarkDirty(true);
}

void MasterMenu_ApplyBhop(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    bool bEnable = false;
    cvar_t *cvEnable = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_bhop") : NULL;
    if (cvEnable)
        bEnable = (cvEnable->value != 0.0f);

    char cmd[64];
    snprintf(cmd, sizeof(cmd), "amx_bhop_enable %d\n", bEnable ? 1 : 0);
    gEngfuncs.pfnClientCmd(cmd);
}

#ifndef MOVETYPE_FLY
#define MOVETYPE_FLY 5
#endif
#ifndef MOVETYPE_NOCLIP
#define MOVETYPE_NOCLIP 8
#endif
#ifndef FL_DUCKING
#define FL_DUCKING (1 << 14)
#endif
#ifndef IN_MOVELEFT
#define IN_MOVELEFT (1 << 9)
#endif
#ifndef IN_MOVERIGHT
#define IN_MOVERIGHT (1 << 10)
#endif

static bool  s_bBhopPreJump = false;
static float s_vBhopOrigVel[2] = { 0.0f, 0.0f };
static float s_flBhopOrigMaxSpeed = 250.0f;

// =============================================================================
// Auto Double-Duck / Ground Strafe (GS / SGS)
// Exploits GoldSrc PM_UnDuck() (+18u origin pop when bInDuck && !FL_DUCKING
// on ground under mp_unduck_method 0) purely via usercmd_t IN_DUCK pulses so
// client prediction and server physics stay 100% synchronized.
// =============================================================================
struct DDRunPMoveSnapshot
{
    bool  valid;
    DWORD updateTick;
    int   onground;
    int   flags;
    int   oldbuttons;
    int   bInDuck;
    int   usehull;
    int   dead;
    int   spectator;
    int   waterlevel;
    int   movetype;
    float waterjumptime;
    float maxspeed;
    float airaccelerate;
    float velocity[3];
    bool  canPopUp18;
};

static DDRunPMoveSnapshot s_LastPMove = { 0 };
static bool s_bDDRunKeyDown = false;
static bool s_bDDRunKeySwallowed = false;
static bool s_bDDRunRmbDown = false;
static bool s_bDDRunRmbSwallowed = false;
static bool s_bDDRunCmdDown = false;
static int  s_iDDRunStrafeSign = 1;

static int GetDDRunActiveWeaponId(void)
{
    int weaponId = s_currentWeaponId;
    if (weaponId <= 0 && gEngfuncs.GetViewModel)
    {
        cl_entity_t* vm = gEngfuncs.GetViewModel();
        if (vm && vm->model && vm->model->name)
            weaponId = MasterMenu_GetWeaponIdFromModelName(vm->model->name);
    }
    return weaponId;
}

static bool WeaponHasAltFire(int weaponId)
{
    // Unknown weapon: fail safe and keep RMB untouched until CurWeapon is known
    if (weaponId <= 0)
        return true;

    switch (weaponId)
    {
    case WEAPON_AWP:
    case WEAPON_SCOUT:
    case WEAPON_G3SG1:
    case WEAPON_SG550:
    case WEAPON_AUG:
    case WEAPON_SG552:
    case WEAPON_USP:
    case WEAPON_GLOCK:
    case WEAPON_GLOCK18:
    case WEAPON_FAMAS:
    case WEAPON_KNIFE:
        return true;
    default:
        return false;
    }
}

static void Cmd_DDRunDown(void) { s_bDDRunCmdDown = true; }
static void Cmd_DDRunUp(void)   { s_bDDRunCmdDown = false; }

void MasterMenu_ResetDDRun(void)
{
    s_bDDRunKeyDown = false;
    s_bDDRunKeySwallowed = false;
    s_bDDRunRmbDown = false;
    s_bDDRunRmbSwallowed = false;
    s_bDDRunCmdDown = false;
    s_iDDRunStrafeSign = 1;
    s_LastPMove.valid = false;
}

void MasterMenu_PrePlayerMove(struct playermove_s *ppmove, int server)
{
    s_bBhopPreJump = false;
    if (Demos_IsPlayingback())
        return;
    if (server || !ppmove || ppmove->dead || ppmove->spectator)
        return;
    if (ppmove->waterlevel >= 2 || ppmove->movetype == MOVETYPE_FLY || ppmove->movetype == MOVETYPE_NOCLIP || ppmove->waterjumptime != 0.0f)
        return;
    if (!(ppmove->cmd.buttons & IN_JUMP) || ppmove->onground == -1)
        return;

    cvar_t* cvBhop = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_bhop") : NULL;
    cvar_t* cvPred = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_bhop_predict") : NULL;
    if (!cvBhop || cvBhop->value == 0.0f || (cvPred && cvPred->value == 0.0f))
        return;

    s_bBhopPreJump = true;
    s_vBhopOrigVel[0] = ppmove->velocity[0];
    s_vBhopOrigVel[1] = ppmove->velocity[1];
    s_flBhopOrigMaxSpeed = (ppmove->maxspeed > 0.0f) ? ppmove->maxspeed : 250.0f;

    ppmove->oldbuttons &= ~IN_JUMP;
    ppmove->fuser2 = 0.0f;
}

void MasterMenu_PostPlayerMove(struct playermove_s *ppmove, int server)
{
    if (!server && ppmove)
    {
        s_LastPMove.valid         = true;
        s_LastPMove.updateTick    = GetTickCount();
        s_LastPMove.onground      = ppmove->onground;
        s_LastPMove.flags         = ppmove->flags;
        s_LastPMove.oldbuttons    = ppmove->oldbuttons;
        s_LastPMove.bInDuck       = (int)ppmove->bInDuck;
        s_LastPMove.usehull       = ppmove->usehull;
        s_LastPMove.dead          = (int)ppmove->dead;
        s_LastPMove.spectator     = ppmove->spectator;
        s_LastPMove.waterlevel    = ppmove->waterlevel;
        s_LastPMove.movetype      = ppmove->movetype;
        s_LastPMove.waterjumptime = ppmove->waterjumptime;
        s_LastPMove.maxspeed      = ppmove->maxspeed;
        s_LastPMove.airaccelerate = (ppmove->movevars && ppmove->movevars->airaccelerate > 0.0f) ? ppmove->movevars->airaccelerate : 10.0f;
        s_LastPMove.velocity[0]   = ppmove->velocity[0];
        s_LastPMove.velocity[1]   = ppmove->velocity[1];
        s_LastPMove.velocity[2]   = ppmove->velocity[2];
        s_LastPMove.canPopUp18    = true;

        cvar_t* cvDDRun = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_ddrun") : NULL;
        if (cvDDRun && cvDDRun->value != 0.0f &&
            !ppmove->dead && !ppmove->spectator &&
            ppmove->onground != -1 && ppmove->usehull == 0 &&
            !ppmove->bInDuck && !(ppmove->flags & FL_DUCKING) &&
            ppmove->PM_PlayerTrace)
        {
            float dz = ppmove->player_mins[1][2] - ppmove->player_mins[0][2];
            if (dz <= 0.0f) dz = 18.0f;
            vec3_t testOrg = { ppmove->origin[0], ppmove->origin[1], ppmove->origin[2] + dz };
            pmtrace_t tr = ppmove->PM_PlayerTrace(testOrg, testOrg, PM_NORMAL, -1);
            s_LastPMove.canPopUp18 = (tr.startsolid == 0);
        }
    }

    if (!s_bBhopPreJump || server || !ppmove)
    {
        s_bBhopPreJump = false;
        return;
    }
    s_bBhopPreJump = false;

    if (ppmove->onground == -1 && ppmove->velocity[2] > 0.0f)
    {
        // client_orig.dll writes fuser2 = 1315.7894f after jump; clear it again to avoid landing slowdown
        ppmove->fuser2 = 0.0f;

        // client_orig.dll caps speed above 1.2 * maxspeed with * 0.65; restore horizontal speed for sv_enablebunnyhopping 1
        float maxScaled = s_flBhopOrigMaxSpeed * 1.2f;
        float origSpd = sqrtf(s_vBhopOrigVel[0] * s_vBhopOrigVel[0] + s_vBhopOrigVel[1] * s_vBhopOrigVel[1]);
        float newSpd  = sqrtf(ppmove->velocity[0] * ppmove->velocity[0] + ppmove->velocity[1] * ppmove->velocity[1]);
        if (origSpd > maxScaled && newSpd < origSpd * 0.72f)
        {
            ppmove->velocity[0] = s_vBhopOrigVel[0];
            ppmove->velocity[1] = s_vBhopOrigVel[1];
        }
    }
}

static float NormalizeAngleRad(float a)
{
    const float kPi = 3.14159265358979323846f;
    while (a > kPi)  a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

void MasterMenu_CreateMoveDDRun(float frametime, struct usercmd_s *cmd, int active)
{
    if (!cmd || !active || Demos_IsPlayingback())
        return;

    cvar_t* cvDDRun = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_ddrun") : NULL;
    if (!cvDDRun || cvDDRun->value == 0.0f)
        return;

    // Self-heal if Alt+Tab / focus loss swallowed the key-up event
    if (s_bDDRunKeyDown)
    {
        cvar_t* cvKey = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_ddrun_key") : NULL;
        if (cvKey && cvKey->string && cvKey->string[0])
        {
            int vk = GoldSrcKeyToVirtualKey(cvKey->string);
            if (vk > 0 && vk != VK_LBUTTON && vk != VK_RBUTTON)
            {
                if ((GetAsyncKeyState(vk) & 0x8000) == 0)
                {
                    s_bDDRunKeyDown = false;
                    s_bDDRunKeySwallowed = false;
                }
            }
        }
        else
        {
            s_bDDRunKeyDown = false;
            s_bDDRunKeySwallowed = false;
        }
    }

    if (s_bDDRunRmbDown)
    {
        if ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) == 0)
        {
            s_bDDRunRmbDown = false;
            s_bDDRunRmbSwallowed = false;
        }
    }

    // In hybrid mode, drop active DDRun hold immediately if player switched across alt-fire boundary
    cvar_t* cvHybrid = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_ddrun_hybrid") : NULL;
    bool bHybrid = (cvHybrid == NULL || cvHybrid->value != 0.0f);
    int activeWpn = GetDDRunActiveWeaponId();
    if (bHybrid)
    {
        // M4A1 uses RMB for double-duck in hybrid mode; block +attack2 so silencer cannot be attached or detached
        if (activeWpn == WEAPON_M4A1)
            cmd->buttons &= ~IN_ATTACK2;

        bool hasAlt = WeaponHasAltFire(activeWpn);
        if (hasAlt && s_bDDRunRmbDown)
            s_bDDRunRmbDown = false;
        if (!hasAlt && s_bDDRunKeyDown)
            s_bDDRunKeyDown = false;
    }
    else if (s_bDDRunRmbDown)
    {
        s_bDDRunRmbDown = false;
    }

    if (!s_bDDRunKeyDown && !s_bDDRunRmbDown && !s_bDDRunCmdDown)
        return;

    if (s_bDDRunRmbDown)
        cmd->buttons &= ~IN_ATTACK2;

    if (!s_LastPMove.valid || (GetTickCount() - s_LastPMove.updateTick) > 250)
        return;

    if (s_LastPMove.dead || s_LastPMove.spectator ||
        s_LastPMove.waterlevel >= 2 ||
        s_LastPMove.movetype == MOVETYPE_FLY ||
        s_LastPMove.movetype == MOVETYPE_NOCLIP ||
        s_LastPMove.waterjumptime != 0.0f)
        return;

    // Do not fight an active jump input
    if (cmd->buttons & IN_JUMP)
        return;

    cvar_t* cvMode = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_ddrun_mode") : NULL;
    bool bSGS = (cvMode != NULL && cvMode->value >= 0.5f); // Default: GS / DDRun (0)

    bool onGround  = (s_LastPMove.onground != -1);
    bool isDucking = ((s_LastPMove.flags & FL_DUCKING) != 0);
    bool inDuck    = (s_LastPMove.bInDuck != 0);
    bool oldDuck   = ((s_LastPMove.oldbuttons & IN_DUCK) != 0);

    if (onGround)
    {
        if (isDucking)
        {
            // SGS landing (or walked out crouched): stand up cleanly first
            cmd->buttons &= ~IN_DUCK;
        }
        else if (inDuck)
        {
            // Frame 2 of double-duck: releasing IN_DUCK triggers PM_UnDuck() (+18u pop into air)
            cmd->buttons &= ~IN_DUCK;
        }
        else if (oldDuck)
        {
            // Guarantee a 0 -> 1 edge so PM_Duck() registers duckpressed on the next tick
            cmd->buttons &= ~IN_DUCK;
        }
        else if (s_LastPMove.canPopUp18)
        {
            // Frame 1 of double-duck: initiate bInDuck on standing hull (only if +18u headroom is clear)
            cmd->buttons |= IN_DUCK;
        }
        else
        {
            // Low ceiling / doorway (< 90u): stay standing at full speed
            cmd->buttons &= ~IN_DUCK;
        }
    }
    else
    {
        if (bSGS)
        {
            // SGS: tuck legs in mid-air (+18u more clearance -> 36u total, longer air time for strafe speed)
            cmd->buttons |= IN_DUCK;
        }
        else
        {
            // Classic GS / DDRun: stay standing in air for low bounce & 2-FOG silent rhythm
            cmd->buttons &= ~IN_DUCK;
        }

        // Optional camera-free GoldSrc air-strafe while moving forward/back without manual A/D
        cvar_t* cvAutoStrafe = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_ddrun_autostrafe") : NULL;
        bool manualStrafe = ((cmd->buttons & (IN_MOVELEFT | IN_MOVERIGHT)) != 0) || (fabsf(cmd->sidemove) > 1.0f);
        if (cvAutoStrafe && cvAutoStrafe->value != 0.0f && !manualStrafe && fabsf(cmd->forwardmove) > 1.0f)
        {
            float vx = s_LastPMove.velocity[0];
            float vy = s_LastPMove.velocity[1];
            float speed = sqrtf(vx * vx + vy * vy);
            if (speed >= 15.0f)
            {
                const float kDegToRad = 3.14159265358979323846f / 180.0f;
                const float kPi       = 3.14159265358979323846f;
                float yawRad = cmd->viewangles[1] * kDegToRad;
                float fx = cosf(yawRad);
                float fy = sinf(yawRad);
                float rx = sinf(yawRad);
                float ry = -cosf(yawRad);

                float wishDirAngle = yawRad + ((cmd->forwardmove < 0.0f) ? kPi : 0.0f);
                float velAngle = atan2f(vy, vx);
                float delta = NormalizeAngleRad(velAngle - wishDirAngle);

                float side;
                if (delta > 0.025f)
                    side = -1.0f;
                else if (delta < -0.025f)
                    side = 1.0f;
                else
                {
                    s_iDDRunStrafeSign = -s_iDDRunStrafeSign;
                    side = (float)s_iDDRunStrafeSign;
                }

                float dt = (frametime > 0.0001f && frametime < 0.1f) ? frametime : (1.0f / 144.0f);
                float airAccel = (s_LastPMove.airaccelerate > 0.0f) ? s_LastPMove.airaccelerate : 10.0f;
                const float wishSpeedCap = 30.0f;
                float accelSpeed = airAccel * wishSpeedCap * dt;
                float cosTheta = (wishSpeedCap - accelSpeed) / speed;
                if (cosTheta > 1.0f) cosTheta = 1.0f;
                if (cosTheta < -1.0f) cosTheta = -1.0f;
                float targetAngle = velAngle + side * acosf(cosTheta);

                float wx = cosf(targetAngle);
                float wy = sinf(targetAngle);
                float dotFwd   = wx * fx + wy * fy;
                float dotRight = wx * rx + wy * ry;
                float moveSpeed = (s_LastPMove.maxspeed > 250.0f) ? s_LastPMove.maxspeed : 400.0f;
                if (moveSpeed > 450.0f) moveSpeed = 450.0f;
                cmd->forwardmove = dotFwd * moveSpeed;
                cmd->sidemove    = dotRight * moveSpeed;
            }
        }
    }
}

struct SmartWeaponDef {
    int id;
    const char* cmdName;
    const char* skinKey;
    const char* vanillaModel;
};

static const SmartWeaponDef s_SmartPrimary[] = {
    { WEAPON_AK47,   "weapon_ak47",    "ak47",    "models/v_ak47.mdl" },
    { WEAPON_M4A1,   "weapon_m4a1",    "m4a1",    "models/v_m4a1.mdl" },
    { WEAPON_AWP,    "weapon_awp",     "awp",     "models/v_awp.mdl" },
    { WEAPON_SCOUT,  "weapon_scout",   "scout",   "models/v_scout.mdl" },
    { WEAPON_FAMAS,  "weapon_famas",   "famas",   "models/v_famas.mdl" },
    { WEAPON_GALIL,  "weapon_galil",   NULL,      "models/v_galil.mdl" },
    { WEAPON_AUG,    "weapon_aug",     NULL,      "models/v_aug.mdl" },
    { WEAPON_SG552,  "weapon_sg552",   NULL,      "models/v_sg552.mdl" },
    { WEAPON_MP5N,   "weapon_mp5navy", NULL,      "models/v_mp5.mdl" },
    { WEAPON_M3,     "weapon_m3",      "m3",      "models/v_m3.mdl" },
    { WEAPON_XM1014, "weapon_xm1014",  NULL,      "models/v_xm1014.mdl" },
    { WEAPON_M249,   "weapon_m249",    NULL,      "models/v_m249.mdl" },
    { WEAPON_TMP,    "weapon_tmp",     NULL,      "models/v_tmp.mdl" },
    { WEAPON_MAC10,  "weapon_mac10",   NULL,      "models/v_mac10.mdl" },
    { WEAPON_UMP45,  "weapon_ump45",   NULL,      "models/v_ump45.mdl" },
    { WEAPON_P90,    "weapon_p90",     NULL,      "models/v_p90.mdl" },
    { WEAPON_G3SG1,  "weapon_g3sg1",   NULL,      "models/v_g3sg1.mdl" },
    { WEAPON_SG550,  "weapon_sg550",   NULL,      "models/v_sg550.mdl" }
};

static const SmartWeaponDef s_SmartSecondary[] = {
    { WEAPON_DEAGLE,    "weapon_deagle",    "deagle",  "models/v_deagle.mdl" },
    { WEAPON_USP,       "weapon_usp",       "usp",     "models/v_usp.mdl" },
    { WEAPON_GLOCK18,   "weapon_glock18",   "glock18", "models/v_glock18.mdl" },
    { WEAPON_P228,      "weapon_p228",      NULL,      "models/v_p228.mdl" },
    { WEAPON_ELITE,     "weapon_elite",     NULL,      "models/v_elite.mdl" },
    { WEAPON_FIVESEVEN, "weapon_fiveseven", NULL,      "models/v_fiveseven.mdl" }
};

static const SmartWeaponDef s_SmartKnife[] = {
    { WEAPON_KNIFE, "weapon_knife", "knife", "models/v_knife.mdl" }
};

static struct model_s* FindPrecachedModel(const char* path)
{
    if (!path || !path[0] || !g_pEngineStudio || !g_pEngineStudio->GetModelByIndex)
        return NULL;

    for (int i = 1; i < 512; ++i)
    {
        struct model_s* m = g_pEngineStudio->GetModelByIndex(i);
        if (!m) break;
        if (m->name && _stricmp(m->name, path) == 0)
            return m;
    }
    return NULL;
}

static int LookupDrawSequence(studiohdr_t* hdr, int weaponID)
{
    if (hdr && hdr->numseq > 0 && hdr->seqindex > 0)
    {
        mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)((unsigned char*)hdr + hdr->seqindex);
        for (int s = 0; s < hdr->numseq; ++s)
        {
            std::string lbl = pseqs[s].label;
            std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);
            if (lbl.find("draw") != std::string::npos || lbl.find("deploy") != std::string::npos)
                return s;
        }
    }
    if (weaponID > WEAPON_NONE && weaponID < (int)(sizeof(s_drawAnims) / sizeof(s_drawAnims[0])))
    {
        int seq = s_drawAnims[weaponID];
        if (!hdr || seq < hdr->numseq)
            return seq;
    }
    return -1;
}

static void TriggerOptimisticSwitch(const SmartWeaponDef& def)
{
    if (Demos_IsPlayingback())
        return;
    cvar_t* cvOpt = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_opt_weapon_switch") : NULL;
    if (cvOpt && cvOpt->value == 0.0f)
        return;
    if (s_iSpectatorUser1 != 0 || def.id == s_currentWeaponId)
        return;

    cl_entity_t* vm = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
    if (!vm)
        return;

    // Avoid flashing wrong knife while server-side auto_kill rotation may pick a new knife on Deploy
    bool skipSwap = (def.id == WEAPON_KNIFE && g_MasterSettings.auto_kill_skins && (g_MasterSettings.skin_rot_kill_slots & 4));
    struct model_s* targetModel = NULL;
    if (!skipSwap && def.skinKey)
    {
        const char* skinId = MasterMenu_GetEquippedSkin(def.skinKey);
        const char* skinPath = MasterMenu_GetSkinViewModelPath(def.skinKey, skinId);
        if (skinPath)
            targetModel = FindPrecachedModel(skinPath);
    }
    if (!skipSwap && !targetModel && def.vanillaModel)
    {
        targetModel = FindPrecachedModel(def.vanillaModel);
    }
    if (!targetModel)
        return;

    float clientTime = (float)(gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0);
    s_flInspectEndTime = 0.0f;
    s_pOptOrigModel = vm->model;
    s_pOptTargetModel = targetModel;
    s_iOptTargetWeaponId = def.id;
    s_flOptSwitchUntil = clientTime + 0.35f;

    vm->model = targetModel;
    studiohdr_t* hdr = (studiohdr_t*)targetModel->cache.data;
    int drawSeq = LookupDrawSequence(hdr, def.id);
    s_iOptDrawSequence = drawSeq;
    s_flOptAnimTime = clientTime;

    if (drawSeq >= 0)
    {
        if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_WeaponAnimation)
            gEngfuncs.pEventAPI->EV_WeaponAnimation(drawSeq, vm->curstate.body);
        else if (gEngfuncs.pfnWeaponAnim)
            gEngfuncs.pfnWeaponAnim(drawSeq, vm->curstate.body);
        vm->curstate.sequence = drawSeq;
        vm->curstate.animtime = clientTime;
    }
}

static void ExecuteSmartWeaponSlot(const SmartWeaponDef* list, int count, const char* fallbackSlot)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    for (int i = 0; i < count; ++i)
    {
        if ((s_iOwnedWeaponsMask & (1 << list[i].id)) != 0)
        {
            TriggerOptimisticSwitch(list[i]);
            char cmd[64];
            snprintf(cmd, sizeof(cmd), "%s\n", list[i].cmdName);
            gEngfuncs.pfnClientCmd(cmd);
            return;
        }
    }

    if (fallbackSlot && fallbackSlot[0])
    {
        char cmd[32];
        snprintf(cmd, sizeof(cmd), "%s\n", fallbackSlot);
        gEngfuncs.pfnClientCmd(cmd);
    }
}

static void Cmd_SmartPrimary(void)
{
    ExecuteSmartWeaponSlot(s_SmartPrimary, (int)(sizeof(s_SmartPrimary) / sizeof(s_SmartPrimary[0])), "slot1");
}

static void Cmd_SmartSecondary(void)
{
    ExecuteSmartWeaponSlot(s_SmartSecondary, (int)(sizeof(s_SmartSecondary) / sizeof(s_SmartSecondary[0])), "slot2");
}

static void Cmd_SmartKnife(void)
{
    ExecuteSmartWeaponSlot(s_SmartKnife, (int)(sizeof(s_SmartKnife) / sizeof(s_SmartKnife[0])), "slot3");
}

static void Cmd_Lookat(void)
{
    MasterMenu_TriggerInspect();
}

static void Cmd_LookatEmpty(void)
{
}

static void Cmd_MasterMenuToggle(void)
{
    MasterMenu_Toggle();
}

static void Cmd_MasterMenuEmpty(void)
{
}

static void Cmd_WMPreset(void)
{
    if (!gEngfuncs.Cmd_Argc || gEngfuncs.Cmd_Argc() < 2)
        return;

    const char* arg = gEngfuncs.Cmd_Argv(1);
    int preset = atoi(arg);

    if (!gEngfuncs.Cvar_SetValue)
        return;

    gEngfuncs.Cvar_SetValue("wm_enable", 1.0f);

    switch (preset)
    {
    case 1: // CS2 Clean
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.12f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 1.28f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 1.05f);
        gEngfuncs.Cvar_SetValue("wm_temperature", 0.05f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.25f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        break;

    case 2: // Cyberpunk 2077
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.25f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 1.45f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 1.06f);
        gEngfuncs.Cvar_SetValue("wm_temperature", -0.15f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.15f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        break;

    case 3: // Noir (B&W)
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.40f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 0.00f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 0.96f);
        gEngfuncs.Cvar_SetValue("wm_temperature", 0.00f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.20f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        break;

    case 4: // Sunset / Golden
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.18f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 1.30f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 1.02f);
        gEngfuncs.Cvar_SetValue("wm_temperature", 0.40f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.00f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset_warmth", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        break;

    case 5: // Deep Night
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.20f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 0.72f);
        gEngfuncs.Cvar_SetValue("wm_temperature", -0.45f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.10f);
        gEngfuncs.Cvar_SetValue("wm_night", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_night_darkness", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        break;

    case 6: // Asphalt Dark
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.18f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 0.35f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 0.80f);
        gEngfuncs.Cvar_SetValue("wm_temperature", -0.10f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.15f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt_darkness", 0.50f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        break;

    case 7: // Synthwave 80s
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.30f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 1.50f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 1.05f);
        gEngfuncs.Cvar_SetValue("wm_temperature", -0.20f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.15f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 1.0f);
        break;

    default:
        break;
    }

    MasterMenu_MarkDirty(true);
}

static void Cmd_WMReset(void)
{
    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("wm_enable", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_winter_dust", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_last_stand", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_last_stand_hp", 30.0f);
        gEngfuncs.Cvar_SetValue("wm_last_stand_strength", 0.62f);
        gEngfuncs.Cvar_SetValue("wm_viewmodel_exclude", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_exclude_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 1.25f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.15f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 1.05f);
        gEngfuncs.Cvar_SetValue("wm_temperature", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.2f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_night_darkness", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset_warmth", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt_darkness", 0.50f);

        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid_spacing", 64.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid_width", 1.2f);
        gEngfuncs.Cvar_SetValue("wm_neon_intensity", 1.2f);
        gEngfuncs.Cvar_SetValue("wm_neon_exclude_sky", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_chrome", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_style", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_reflectivity", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_chrome_fresnel", 2.5f);
        gEngfuncs.Cvar_SetValue("wm_chrome_viewmodel", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_players", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_weapons", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_props", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_brushes", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_world", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_skin_light", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_skin_light_players", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_skin_rim_intensity", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_skin_spec_intensity", 0.70f);

        gEngfuncs.Cvar_SetValue("wm_custom_sky_enable", 0.0f);
        if (gEngfuncs.Cvar_Set)
            gEngfuncs.Cvar_Set("wm_custom_sky_path", "");
        gEngfuncs.Cvar_SetValue("wm_custom_sky_mode", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_brightness", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_rotation_speed", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_horizon", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_anim_speed", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_proc_sky", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_cloud_cov", 0.48f);
        gEngfuncs.Cvar_SetValue("wm_sky_cloud_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_sun_elev", 32.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_sun_azim", 42.0f);

        gEngfuncs.Cvar_SetValue("wm_godrays", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_godrays_intensity", 0.45f);
        gEngfuncs.Cvar_SetValue("wm_godrays_decay", 0.95f);

        gEngfuncs.Cvar_SetValue("wm_water", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_wave_scale", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_clarity", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_refract", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_foam", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_puddles", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_puddle_coverage", 0.45f);
        gEngfuncs.Cvar_SetValue("wm_puddle_reflect", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_puddle_rain", 0.60f);

        gEngfuncs.Cvar_SetValue("wm_gtao", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_gtao_intensity", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_gtao_radius", 28.0f);

        gEngfuncs.Cvar_SetValue("wm_bloom", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_bloom_intensity", 0.55f);
        gEngfuncs.Cvar_SetValue("wm_bloom_threshold", 0.78f);
        gEngfuncs.Cvar_SetValue("wm_bloom_spread", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_fog", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_preset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_density", 0.60f);
        gEngfuncs.Cvar_SetValue("wm_fog_start", 256.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_end", 2500.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_color_r", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_fog_color_g", 0.72f);
        gEngfuncs.Cvar_SetValue("wm_fog_color_b", 0.82f);
        gEngfuncs.Cvar_SetValue("wm_fog_curve", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_exclude_world", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_exclude_sky", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_height_enable", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_height_start", -200.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_height_end", 400.0f);

        gEngfuncs.Cvar_SetValue("wm_render_scale", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_3k_autoscale", 2.0f);
        gEngfuncs.Cvar_SetValue("wm_fast_sharpen", 1.0f);

        gEngfuncs.Cvar_SetValue("wm_weather_mode", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_intensity", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_wind", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_weather_wind_dir", 35.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_size", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_roof_clip", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_lens_drops", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_lens_strength", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_weather_lightning", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_lightning_freq", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_atmosphere", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_sound", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_sound_vol", 0.35f);
        gEngfuncs.Cvar_SetValue("wm_weather_sound_muffle", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_dynamic", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b0", 0.28f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b1", 0.41f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b2", 0.51f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b3", 0.63f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b4", 0.85f);

        gEngfuncs.Cvar_SetValue("wm_part_enable", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_part_preset", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_part_shape", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_part_count", 1200.0f);
        gEngfuncs.Cvar_SetValue("wm_part_size", 14.0f);
        gEngfuncs.Cvar_SetValue("wm_part_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_part_wind_x", 15.0f);
        gEngfuncs.Cvar_SetValue("wm_part_wind_y", 8.0f);
        gEngfuncs.Cvar_SetValue("wm_part_wind_z", -5.0f);
        gEngfuncs.Cvar_SetValue("wm_part_turbulence", 0.8f);
        gEngfuncs.Cvar_SetValue("wm_part_color_r", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_part_color_g", 0.85f);
        gEngfuncs.Cvar_SetValue("wm_part_color_b", 0.45f);
        gEngfuncs.Cvar_SetValue("wm_part_color_a", 0.80f);
        gEngfuncs.Cvar_SetValue("wm_part_glow", 1.3f);
        if (gEngfuncs.Cvar_Set)
            gEngfuncs.Cvar_Set("wm_part_custom_path", "");
    }
    MasterMenu_MarkDirty(true);
}

// =============================================================================
// VAC Shield (Valve Anti-Cheat Guard & Pre-connect Blocker)
// =============================================================================

#define VENGINE_GAMEUIFUNCS_VERSION "VENGINE_GAMEUIFUNCS_VERSION001"

typedef bool (__fastcall *pfnIsConnectedToVACSecureServer_t)(void *pThis, void *edx);
static void *s_pGameUIFuncs = NULL;
static pfnIsConnectedToVACSecureServer_t s_pfnIsVACSecureServer = NULL;

static bool s_bWSAInitialized = false;

static cmd_function_t **s_ppCmdFunctions = NULL;
static xcommand_t s_pfnOrigConnect = NULL;
static cmd_function_t *s_pCmdConnect = NULL;

static float s_flVacBlockedTime = -100.0f;
static char  s_szVacBlockedServer[128] = { 0 };
static char  s_szVacBlockedName[128] = { 0 };
static int   s_nVacBlocksTotal = 0;

static void MasterMenu_OnVACServerBlocked(const char *arg, const char *serverName)
{
    s_flVacBlockedTime = (float)ImGui::GetTime();
    strncpy(s_szVacBlockedServer, (arg && arg[0]) ? arg : "Unknown", sizeof(s_szVacBlockedServer) - 1);
    s_szVacBlockedServer[sizeof(s_szVacBlockedServer) - 1] = '\0';

    if (serverName && serverName[0] != '\0')
    {
        strncpy(s_szVacBlockedName, serverName, sizeof(s_szVacBlockedName) - 1);
        s_szVacBlockedName[sizeof(s_szVacBlockedName) - 1] = '\0';
    }
    else
    {
        strncpy(s_szVacBlockedName, "VAC-Secured Server", sizeof(s_szVacBlockedName) - 1);
        s_szVacBlockedName[sizeof(s_szVacBlockedName) - 1] = '\0';
    }

    s_nVacBlocksTotal++;

    // Print notice to console
    if (gEngfuncs.Con_Printf)
    {
        gEngfuncs.Con_Printf("\n===================================================================\n");
        gEngfuncs.Con_Printf(Loc("[MasterMenu] [VAC SHIELD] ПОДКЛЮЧЕНИЕ ЗАБЛОКИРОВАНО!\n",
                                 "[MasterMenu] [VAC SHIELD] CONNECTION BLOCKED!\n"));
        gEngfuncs.Con_Printf(Loc("[MasterMenu] Сервер: \"%s\" (%s)\n",
                                 "[MasterMenu] Server: \"%s\" (%s)\n"), s_szVacBlockedName, s_szVacBlockedServer);
        gEngfuncs.Con_Printf(Loc("[MasterMenu] Причина: На сервере активирован VAC (Valve Anti-Cheat).\n",
                                 "[MasterMenu] Reason: Server is secured by VAC (Valve Anti-Cheat).\n"));
        gEngfuncs.Con_Printf(Loc("[MasterMenu] Вход отклонён для защиты вашего Steam аккаунта от бана!\n",
                                 "[MasterMenu] Connection aborted to protect your Steam account from VAC ban!\n"));
        gEngfuncs.Con_Printf(Loc("[MasterMenu] Управление: Master Menu -> Настройки -> Безопасность\n",
                                 "[MasterMenu] Settings: Master Menu -> Settings -> Security\n"));
        gEngfuncs.Con_Printf("===================================================================\n\n");
    }

    // Audio warning
    cvar_t *cvSound = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_vac_sound") : NULL;
    bool bSound = cvSound ? (cvSound->value != 0.0f) : g_MasterSettings.vac_block_sound;
    if (bSound)
    {
        if (gEngfuncs.pfnPlaySoundByName)
            gEngfuncs.pfnPlaySoundByName("buttons/button10.wav", 1.0f);
        MessageBeep(MB_ICONWARNING);
    }

    // On-screen center banner
    if (gEngfuncs.pfnCenterPrint)
    {
        char msg[256];
        snprintf(msg, sizeof(msg), Loc("ВХОД ЗАБЛОКИРОВАН: СЕРВЕР ЗАЩИЩЕН VAC!\n\"%s\" (%s)",
                                       "CONNECTION BLOCKED: SERVER IS VAC SECURED!\n\"%s\" (%s)"),
                 s_szVacBlockedName, s_szVacBlockedServer);
        gEngfuncs.pfnCenterPrint(msg);
    }
}

bool MasterMenu_CheckServerVAC(const char* address, bool& outHasVAC, char* outServerName, size_t maxNameLen)
{
    outHasVAC = false;
    if (outServerName && maxNameLen > 0)
        outServerName[0] = '\0';

    if (!address || address[0] == '\0')
        return false;

    if (address[0] == '#')
        return false; // Server browser index

    if (!s_bWSAInitialized)
    {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0)
            s_bWSAInitialized = true;
        else
            return false;
    }

    // Strip quotes and spaces
    const char *start = address;
    while (*start && (isspace((unsigned char)*start) || *start == '\"' || *start == '\''))
        start++;

    char cleanAddr[128];
    strncpy(cleanAddr, start, sizeof(cleanAddr) - 1);
    cleanAddr[sizeof(cleanAddr) - 1] = '\0';

    char *pEnd = cleanAddr + strlen(cleanAddr) - 1;
    while (pEnd >= cleanAddr && (isspace((unsigned char)*pEnd) || *pEnd == ';' || *pEnd == '\"' || *pEnd == '\''))
    {
        *pEnd = '\0';
        pEnd--;
    }

    char host[128] = { 0 };
    int port = 27015;

    const char *colon = strchr(cleanAddr, ':');
    if (colon)
    {
        size_t hLen = colon - cleanAddr;
        if (hLen >= sizeof(host)) hLen = sizeof(host) - 1;
        strncpy(host, cleanAddr, hLen);
        host[hLen] = '\0';
        port = atoi(colon + 1);
        if (port <= 0 || port > 65535) port = 27015;
    }
    else
    {
        strncpy(host, cleanAddr, sizeof(host) - 1);
        host[sizeof(host) - 1] = '\0';
    }

    struct sockaddr_in srvAddr;
    memset(&srvAddr, 0, sizeof(srvAddr));
    srvAddr.sin_family = AF_INET;
    srvAddr.sin_port = htons((unsigned short)port);

    unsigned long ip = inet_addr(host);
    if (ip != INADDR_NONE)
    {
        srvAddr.sin_addr.s_addr = ip;
    }
    else
    {
        struct hostent *he = gethostbyname(host);
        if (!he || !he->h_addr_list[0])
            return false;
        memcpy(&srvAddr.sin_addr, he->h_addr_list[0], sizeof(struct in_addr));
    }

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET)
        return false;

    DWORD dwTimeout = 350; // 350 ms timeout
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&dwTimeout, sizeof(dwTimeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&dwTimeout, sizeof(dwTimeout));

    const unsigned char reqQuery[25] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0x54,
        'S', 'o', 'u', 'r', 'c', 'e', ' ',
        'E', 'n', 'g', 'i', 'n', 'e', ' ',
        'Q', 'u', 'e', 'r', 'y', 0x00
    };
    sendto(sock, (const char*)reqQuery, sizeof(reqQuery), 0, (struct sockaddr*)&srvAddr, sizeof(srvAddr));

    char recvBuf[1400];
    int addrLen = sizeof(srvAddr);
    int nRecv = recvfrom(sock, recvBuf, sizeof(recvBuf), 0, (struct sockaddr*)&srvAddr, &addrLen);

    // If challenge received \xFF\xFF\xFF\xFF\x41:
    if (nRecv >= 9 && (unsigned char)recvBuf[0] == 0xFF && (unsigned char)recvBuf[1] == 0xFF &&
        (unsigned char)recvBuf[2] == 0xFF && (unsigned char)recvBuf[3] == 0xFF && (unsigned char)recvBuf[4] == 0x41)
    {
        char reqChallenge[29];
        memcpy(reqChallenge, reqQuery, sizeof(reqQuery));
        memcpy(reqChallenge + sizeof(reqQuery), recvBuf + 5, 4);
        sendto(sock, reqChallenge, sizeof(reqChallenge), 0, (struct sockaddr*)&srvAddr, sizeof(srvAddr));

        nRecv = recvfrom(sock, recvBuf, sizeof(recvBuf), 0, (struct sockaddr*)&srvAddr, &addrLen);
    }

    closesocket(sock);

    if (nRecv < 6)
        return false;

    if ((unsigned char)recvBuf[0] != 0xFF || (unsigned char)recvBuf[1] != 0xFF ||
        (unsigned char)recvBuf[2] != 0xFF || (unsigned char)recvBuf[3] != 0xFF)
        return false;

    // Standard A2S_INFO (0x49 'I')
    if ((unsigned char)recvBuf[4] == 0x49)
    {
        int pos = 5;
        pos++; // protocol byte

        auto ReadStr = [&](char *out, size_t maxLen) -> bool
        {
            if (pos >= nRecv) return false;
            int startIdx = pos;
            while (pos < nRecv && recvBuf[pos] != '\0') pos++;
            if (pos >= nRecv) return false;
            int len = pos - startIdx;
            if (out && maxLen > 0)
            {
                if ((size_t)len >= maxLen) len = (int)maxLen - 1;
                memcpy(out, recvBuf + startIdx, len);
                out[len] = '\0';
            }
            pos++; // skip null
            return true;
        };

        if (!ReadStr(outServerName, maxNameLen)) return false;
        if (!ReadStr(NULL, 0)) return false; // Map
        if (!ReadStr(NULL, 0)) return false; // Folder
        if (!ReadStr(NULL, 0)) return false; // Game

        // ID(2) + Players(1) + MaxPlayers(1) + Bots(1) + Type(1) + Env(1) + Visibility(1) = 8 bytes
        pos += 8;
        if (pos >= nRecv) return false;

        unsigned char vac = (unsigned char)recvBuf[pos];
        outHasVAC = (vac == 1);
        return true;
    }
    // Legacy GoldSrc format (0x6D 'm')
    else if ((unsigned char)recvBuf[4] == 0x6D)
    {
        int pos = 5;
        auto ReadStr = [&](char *out, size_t maxLen) -> bool
        {
            if (pos >= nRecv) return false;
            int startIdx = pos;
            while (pos < nRecv && recvBuf[pos] != '\0') pos++;
            if (pos >= nRecv) return false;
            int len = pos - startIdx;
            if (out && maxLen > 0)
            {
                if ((size_t)len >= maxLen) len = (int)maxLen - 1;
                memcpy(out, recvBuf + startIdx, len);
                out[len] = '\0';
            }
            pos++; // skip null
            return true;
        };

        if (!ReadStr(NULL, 0)) return false;                  // Address
        if (!ReadStr(outServerName, maxNameLen)) return false; // Name
        if (!ReadStr(NULL, 0)) return false;                  // Map
        if (!ReadStr(NULL, 0)) return false;                  // Folder
        if (!ReadStr(NULL, 0)) return false;                  // Game
        pos += 6; // players, max_players, protocol, type, env, password
        if (pos >= nRecv) return false;
        unsigned char modByte = (unsigned char)recvBuf[pos++];
        if (modByte == 1)
        {
            ReadStr(NULL, 0); // mod url
            ReadStr(NULL, 0); // download url
            ReadStr(NULL, 0); // empty
            pos += 10;        // version(4) + size(4) + svonly(1) + cldll(1)
        }
        if (pos >= nRecv) return false;
        unsigned char secureByte = (unsigned char)recvBuf[pos];
        outHasVAC = (secureByte == 1);
        return true;
    }

    return false;
}

static void Hooked_Connect(void)
{
    cvar_t *cvBlock = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_block_vac") : NULL;
    bool bBlockVAC = cvBlock ? (cvBlock->value != 0.0f) : g_MasterSettings.block_vac;

    if (!bBlockVAC || !s_pfnOrigConnect)
    {
        if (s_pfnOrigConnect)
            s_pfnOrigConnect();
        return;
    }

    int argc = gEngfuncs.Cmd_Argc();
    if (argc < 2)
    {
        s_pfnOrigConnect();
        return;
    }

    const char *arg = gEngfuncs.Cmd_Argv(1);
    if (!arg || arg[0] == '\0')
    {
        s_pfnOrigConnect();
        return;
    }

    // Strip leading quotes and spaces
    const char *start = arg;
    while (*start && (isspace((unsigned char)*start) || *start == '\"' || *start == '\''))
        start++;

    char cleanAddr[128];
    strncpy(cleanAddr, start, sizeof(cleanAddr) - 1);
    cleanAddr[sizeof(cleanAddr) - 1] = '\0';

    char *pEnd = cleanAddr + strlen(cleanAddr) - 1;
    while (pEnd >= cleanAddr && (isspace((unsigned char)*pEnd) || *pEnd == ';' || *pEnd == '\"' || *pEnd == '\''))
    {
        *pEnd = '\0';
        pEnd--;
    }

    // Skip local loopback games and private LAN IP ranges (no VAC risk)
    if (cleanAddr[0] == '\0' ||
        !stricmp(cleanAddr, "loopback") || !stricmp(cleanAddr, "localhost") ||
        !strncmp(cleanAddr, "127.", 4) || !strncmp(cleanAddr, "10.", 3) ||
        !strncmp(cleanAddr, "192.168.", 8) || !strncmp(cleanAddr, "172.16.", 7))
    {
        s_pfnOrigConnect();
        return;
    }

    // Fast check via UDP A2S_INFO
    bool bHasVAC = false;
    char szServerName[128] = { 0 };
    bool bQueried = MasterMenu_CheckServerVAC(cleanAddr, bHasVAC, szServerName, sizeof(szServerName));

    if (bQueried && bHasVAC)
    {
        // VAC DETECTED! BLOCK AND ABORT CONNECTION!
        MasterMenu_OnVACServerBlocked(cleanAddr, szServerName);
        return;
    }

    if (bQueried && !bHasVAC)
    {
        if (gEngfuncs.Con_Printf)
            gEngfuncs.Con_Printf(Loc("[MasterMenu] [VAC Shield] Сервер '%s' проверен: VAC отключен (безопасно).\n",
                                     "[MasterMenu] [VAC Shield] Server '%s' verified: VAC disabled (safe).\n"),
                                 szServerName[0] ? szServerName : cleanAddr);
    }

    // Proceed with connection
    s_pfnOrigConnect();
}

void MasterMenu_InitVACShield(void)
{
    s_NumServerSyncedSkins = 0;
    ResetServerSyncedMatchAndBotState();
    s_bPendingServerSync = true;
    if (!s_bWSAInitialized)
    {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0)
            s_bWSAInitialized = true;
    }

    if (!s_pfnIsVACSecureServer && g_pMetaHookAPI && g_pMetaHookAPI->GetEngineFactory)
    {
        CreateInterfaceFn engineFactory = g_pMetaHookAPI->GetEngineFactory();
        if (engineFactory)
        {
            s_pGameUIFuncs = (void*)engineFactory(VENGINE_GAMEUIFUNCS_VERSION, NULL);
            if (s_pGameUIFuncs)
            {
                void **vtable = *(void***)s_pGameUIFuncs;
                if (vtable)
                {
                    // In hw.dll (MSVC vtable), slot 8 is CGameUIFuncs::IsConnectedToVACSecureServer
                    s_pfnIsVACSecureServer = (pfnIsConnectedToVACSecureServer_t)vtable[8];
                }
            }
        }
    }

    void *pEngineBase = g_pMetaHookAPI ? g_pMetaHookAPI->GetEngineBase() : NULL;
    DWORD dwEngineSize = g_pMetaHookAPI ? g_pMetaHookAPI->GetEngineSize() : 0;

    if (pEngineBase && dwEngineSize)
    {
        // Locate cmd_functions via pattern in Cmd_AddCommand
        if (!s_ppCmdFunctions)
        {
            const char sigCmd[] = "\x83\xC4\x08\x5F\x8B\xE5\x5D\xC3\x56\x8B\x35";
            void *pMatch = g_pMetaHookAPI->SearchPattern(pEngineBase, dwEngineSize, sigCmd, sizeof(sigCmd) - 1);
            if (pMatch)
            {
                s_ppCmdFunctions = *(cmd_function_t***)((char*)pMatch + 11);
            }
        }
    }

    // Hook 'connect' command if cmd_functions resolved
    if (s_ppCmdFunctions && *s_ppCmdFunctions && !s_pCmdConnect)
    {
        for (cmd_function_t *cmd = *s_ppCmdFunctions; cmd; cmd = cmd->next)
        {
            if (cmd->name && !strcmp(cmd->name, "connect"))
            {
                s_pCmdConnect = cmd;
                s_pfnOrigConnect = cmd->function;
                cmd->function = Hooked_Connect;
                break;
            }
        }
    }
}

void MasterMenu_ShutdownVACShield(void)
{
    if (s_pCmdConnect && s_pfnOrigConnect)
    {
        s_pCmdConnect->function = s_pfnOrigConnect;
        s_pCmdConnect = NULL;
        s_pfnOrigConnect = NULL;
    }

    if (s_bWSAInitialized)
    {
        WSACleanup();
        s_bWSAInitialized = false;
    }
}

void MasterMenu_CheckInGameVAC(void)
{
    if (Demos_IsPlayingback())
        return;

    MasterMenu_PostInitSync();
    MasterMenu_SyncServerSettings();

    cvar_t *cvBlock = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_block_vac") : NULL;
    bool bBlockVAC = cvBlock ? (cvBlock->value != 0.0f) : g_MasterSettings.block_vac;
    if (!bBlockVAC)
        return;

    cvar_t *cvEmerg = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_vac_emergency") : NULL;
    bool bEmergency = cvEmerg ? (cvEmerg->value != 0.0f) : g_MasterSettings.vac_emergency_disconnect;
    if (!bEmergency)
        return;

    // Rate limit check to once every 2 seconds
    static DWORD s_dwLastCheck = 0;
    DWORD dwNow = GetTickCount();
    if (dwNow - s_dwLastCheck < 2000)
        return;
    s_dwLastCheck = dwNow;

    bool bInGameVAC = false;

    if (s_pfnIsVACSecureServer && s_pGameUIFuncs)
    {
        bInGameVAC = s_pfnIsVACSecureServer(s_pGameUIFuncs, NULL);
    }

    if (bInGameVAC)
    {
        // Emergency abort: instantly disconnect
        if (gEngfuncs.pfnClientCmd)
            gEngfuncs.pfnClientCmd("disconnect\n");

        static DWORD s_dwLastAlert = 0;
        if (dwNow - s_dwLastAlert > 5000)
        {
            s_dwLastAlert = dwNow;
            MasterMenu_OnVACServerBlocked(Loc("Текущий сервер", "Current Server"),
                                          Loc("VAC Сервер", "VAC Server"));
        }
    }
}

bool MasterMenu_IsVACBlockedRecently(void)
{
    return ((float)ImGui::GetTime() - s_flVacBlockedTime < 6.0f);
}

const char* MasterMenu_GetLastBlockedServer(void)
{
    return s_szVacBlockedServer;
}

const char* MasterMenu_GetLastBlockedName(void)
{
    return s_szVacBlockedName;
}

float MasterMenu_GetLastBlockedTime(void)
{
    return s_flVacBlockedTime;
}

int MasterMenu_GetTotalVACBlocks(void)
{
    return s_nVacBlocksTotal;
}

bool MasterMenu_IsCurrentServerVAC(void)
{
    if (s_pfnIsVACSecureServer && s_pGameUIFuncs)
        return s_pfnIsVACSecureServer(s_pGameUIFuncs, NULL);
    return false;
}

static void MasterMenu_RegisterCVar(const char *name, const char *defaultValue, int flags = FCVAR_ARCHIVE)
{
    if (gEngfuncs.pfnGetCvarPointer && gEngfuncs.pfnRegisterVariable)
    {
        if (!gEngfuncs.pfnGetCvarPointer(name))
        {
            gEngfuncs.pfnRegisterVariable((char*)name, (char*)defaultValue, flags);
        }
    }
}

static void MasterMenu_RegisterAllCVars(void)
{
    // Register all persisted CVars from all tabs (wm_winter_dust is INI-authoritative, non-archived)
    for (int i = 0; i < s_NumCVarConfigs; i++)
    {
        bool isWinterDust = (strcmp(s_CVarConfigTable[i].cvarName, "wm_winter_dust") == 0);
        int flags = isWinterDust ? 0 : FCVAR_ARCHIVE;
        MasterMenu_RegisterCVar(s_CVarConfigTable[i].cvarName, s_CVarConfigTable[i].defValue, flags);
        if (isWinterDust && gEngfuncs.pfnGetCvarPointer)
        {
            cvar_t* cv = gEngfuncs.pfnGetCvarPointer("wm_winter_dust");
            if (cv) cv->flags &= ~FCVAR_ARCHIVE;
        }
    }

    // Authoritative active game mode & runtime menu/language flags (never archived)
    MasterMenu_RegisterCVar("amx_gamemode", "0", 0);
    MasterMenu_RegisterCVar("mm_menu_open", "0", 0);
    MasterMenu_RegisterCVar("mm_lang", "0", 0);

    // Non-archived runtime telemetry CVars published by world_mod for the live dynamic weather bar
    MasterMenu_RegisterCVar("wm_weather_dyn_phase", "0.0", 0);
    MasterMenu_RegisterCVar("wm_weather_dyn_elev", "32.0", 0);
    MasterMenu_RegisterCVar("wm_weather_dyn_rain", "0.0", 0);
    MasterMenu_RegisterCVar("wm_weather_dyn_wet", "0.0", 0);
    MasterMenu_RegisterCVar("wm_hs_cs2_wav_mask", "0", 0);
}

static void Cmd_DemoRec(void) { Demos_StartRecording(); }
static void Cmd_DemoStop(void) { Demos_StopRecording(); }
static void Cmd_DemoOpenDir(void) { Demos_OpenFolderInExplorer(); }
static void Cmd_DemoMark(void)
{
    char label[128] = "";
    if (gEngfuncs.Cmd_Argc && gEngfuncs.Cmd_Argv)
    {
        int argc = gEngfuncs.Cmd_Argc();
        for (int i = 1; i < argc; i++)
        {
            const char* a = gEngfuncs.Cmd_Argv(i);
            if (!a || !a[0]) continue;
            if (label[0])
                strncat(label, " ", sizeof(label) - strlen(label) - 1);
            strncat(label, a, sizeof(label) - strlen(label) - 1);
        }
    }
    Demos_AddBookmark(label);
}

void MasterMenu_RegisterCommands(void)
{
    static bool s_bRegistered = false;
    if (s_bRegistered)
        return;

    MasterMenu_RegisterAllCVars();

    if (gEngfuncs.pfnAddCommand)
    {
        gEngfuncs.pfnAddCommand("master_menu", Cmd_MasterMenuToggle);
        gEngfuncs.pfnAddCommand("+master_menu", Cmd_MasterMenuToggle);
        gEngfuncs.pfnAddCommand("-master_menu", Cmd_MasterMenuEmpty);
        gEngfuncs.pfnAddCommand("mm_menu", Cmd_MasterMenuToggle);
        gEngfuncs.pfnAddCommand("+mm_menu", Cmd_MasterMenuToggle);
        gEngfuncs.pfnAddCommand("-mm_menu", Cmd_MasterMenuEmpty);

        gEngfuncs.pfnAddCommand("lookat", Cmd_Lookat);
        gEngfuncs.pfnAddCommand("+lookat", Cmd_Lookat);
        gEngfuncs.pfnAddCommand("-lookat", Cmd_LookatEmpty);

        gEngfuncs.pfnAddCommand("wm_preset", Cmd_WMPreset);
        gEngfuncs.pfnAddCommand("wm_reset", Cmd_WMReset);

        gEngfuncs.pfnAddCommand("mm_smart_primary", Cmd_SmartPrimary);
        gEngfuncs.pfnAddCommand("mm_smart_secondary", Cmd_SmartSecondary);
        gEngfuncs.pfnAddCommand("mm_smart_knife", Cmd_SmartKnife);

        gEngfuncs.pfnAddCommand("mm_demo_rec", Cmd_DemoRec);
        gEngfuncs.pfnAddCommand("mm_demo_stop", Cmd_DemoStop);
        gEngfuncs.pfnAddCommand("mm_demo_mark", Cmd_DemoMark);
        gEngfuncs.pfnAddCommand("mm_demo_open_dir", Cmd_DemoOpenDir);

        gEngfuncs.pfnAddCommand("+ddrun", Cmd_DDRunDown);
        gEngfuncs.pfnAddCommand("-ddrun", Cmd_DDRunUp);
        s_bRegistered = true;
    }
}

static bool IsStringConfigCVar(const char* name)
{
    if (!name || !name[0]) return false;
    return (!strcmp(name, "mm_demo_dir") ||
            !strcmp(name, "mm_demo_mark_key") ||
            !strcmp(name, "mm_demo_ctrl_key") ||
            !strcmp(name, "mm_demo_hide_hud_key") ||
            !strcmp(name, "wm_custom_sky_path") ||
            !strcmp(name, "wm_part_custom_path") ||
            !strcmp(name, "spec_xray_key") ||
            !strcmp(name, "mm_ddrun_key"));
}

static bool IsEmptyDefaultStringCVar(const char* name)
{
    if (!name || !name[0]) return false;
    return (!strcmp(name, "mm_demo_dir") ||
            !strcmp(name, "mm_demo_mark_key") ||
            !strcmp(name, "wm_custom_sky_path") ||
            !strcmp(name, "wm_part_custom_path"));
}

static const char* GetCVarValueSafe(const char* name, const char* defVal)
{
    if (Demos_IsSnapshotActive())
    {
        const char* live = Demos_GetLiveBackupValue(name);
        if (live)
            return live;
    }

    static char s_bufs[8][128];
    static int s_bufIdx = 0;
    char* s_buf = s_bufs[s_bufIdx++ & 7];

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv)
        {
            // Never serialize empty string CVars (e.g. mm_demo_dir="") as "0"
            if (IsStringConfigCVar(name))
                return (cv->string) ? cv->string : (defVal ? defVal : "");

            if (cv->string && cv->string[0] != '\0')
            {
                char* end = NULL;
                double num = strtod(cv->string, &end);
                if (end && *end == '\0')
                {
                    if (fabsf((float)num - cv->value) > 0.001f)
                    {
                        snprintf(s_buf, 128, "%g", cv->value);
                        return s_buf;
                    }
                }
                return cv->string;
            }
            snprintf(s_buf, 128, "%g", cv->value);
            return s_buf;
        }
    }
    return defVal;
}

static void GetMasterMenuConfigPath(char *outPath, size_t maxLen, const char *filename)
{
    // Check if relative path "cstrike/metahook/configs" is accessible
    snprintf(outPath, maxLen, "cstrike/metahook/configs/%s", filename);
    FILE *fp = fopen(outPath, "r");
    if (fp)
    {
        fclose(fp);
        return;
    }

    DWORD dwAttrib = GetFileAttributesA("cstrike/metahook/configs");
    if (dwAttrib != INVALID_FILE_ATTRIBUTES && (dwAttrib & FILE_ATTRIBUTE_DIRECTORY))
    {
        return;
    }

    // Fallback: resolve from DLL / module path
    HMODULE hMod = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)&MasterMenu_SaveConfig, &hMod);
    if (hMod)
    {
        char modPath[MAX_PATH];
        if (GetModuleFileNameA(hMod, modPath, sizeof(modPath)))
        {
            for (char *c = modPath; *c; c++) { if (*c == '/') *c = '\\'; }
            char *pMeta = strstr(modPath, "\\metahook\\");
            if (pMeta)
            {
                pMeta[9] = '\0'; // Truncate right after \metahook
                snprintf(outPath, maxLen, "%s\\configs\\%s", modPath, filename);
                return;
            }
        }
    }

    snprintf(outPath, maxLen, "cstrike/metahook/configs/%s", filename);
}

static void GetCStrikeFilePath(char *outPath, size_t maxLen, const char *filename)
{
    snprintf(outPath, maxLen, "cstrike/%s", filename);
    FILE *fp = fopen(outPath, "r");
    if (fp)
    {
        fclose(fp);
        return;
    }

    DWORD dwAttrib = GetFileAttributesA("cstrike");
    if (dwAttrib != INVALID_FILE_ATTRIBUTES && (dwAttrib & FILE_ATTRIBUTE_DIRECTORY))
    {
        return;
    }

    HMODULE hMod = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)&MasterMenu_SaveConfig, &hMod);
    if (hMod)
    {
        char modPath[MAX_PATH];
        if (GetModuleFileNameA(hMod, modPath, sizeof(modPath)))
        {
            for (char *c = modPath; *c; c++) { if (*c == '/') *c = '\\'; }
            char *pCstrike = strstr(modPath, "\\cstrike\\");
            if (pCstrike)
            {
                pCstrike[8] = '\0';
                snprintf(outPath, maxLen, "%s\\%s", modPath, filename);
                return;
            }
        }
    }

    snprintf(outPath, maxLen, "cstrike/%s", filename);
}

int GoldSrcKeyToVirtualKey(const char* keyName)
{
    if (!keyName || !keyName[0])
        return 0;

    if (keyName[1] == '\0')
    {
        unsigned char ch = (unsigned char)keyName[0];
        if (ch >= 'a' && ch <= 'z') return (int)(ch - 32);
        if (ch >= 'A' && ch <= 'Z') return (int)ch;
        if (ch >= '0' && ch <= '9') return (int)ch;
        switch (ch)
        {
        case '`': case '~': return VK_OEM_3;
        case '-': case '_': return VK_OEM_MINUS;
        case '=': case '+': return VK_OEM_PLUS;
        case '[': case '{': return VK_OEM_4;
        case ']': case '}': return VK_OEM_6;
        case ';': case ':': return VK_OEM_1;
        case '\'': case '\"': return VK_OEM_7;
        case ',': case '<': return VK_OEM_COMMA;
        case '.': case '>': return VK_OEM_PERIOD;
        case '/': case '?': return VK_OEM_2;
        case '\\': case '|': return VK_OEM_5;
        default: break;
        }
    }

    if ((keyName[0] == 'f' || keyName[0] == 'F') && keyName[1] >= '1' && keyName[1] <= '9')
    {
        int fn = atoi(keyName + 1);
        if (fn >= 1 && fn <= 12)
            return VK_F1 + fn - 1;
    }

    if (!strnicmp(keyName, "kp_", 3) && keyName[3] >= '0' && keyName[3] <= '9' && keyName[4] == '\0')
        return VK_NUMPAD0 + (keyName[3] - '0');

    if (!stricmp(keyName, "mouse3"))    return VK_MBUTTON;
    if (!stricmp(keyName, "mouse4"))    return VK_XBUTTON1;
    if (!stricmp(keyName, "mouse5"))    return VK_XBUTTON2;
    if (!stricmp(keyName, "shift"))     return VK_SHIFT;
    if (!stricmp(keyName, "ctrl"))      return VK_CONTROL;
    if (!stricmp(keyName, "alt"))       return VK_MENU;
    if (!stricmp(keyName, "space"))     return VK_SPACE;
    if (!stricmp(keyName, "tab"))       return VK_TAB;
    if (!stricmp(keyName, "capslock"))  return VK_CAPITAL;
    if (!stricmp(keyName, "enter"))     return VK_RETURN;
    if (!stricmp(keyName, "backspace")) return VK_BACK;
    if (!stricmp(keyName, "escape"))    return VK_ESCAPE;
    if (!stricmp(keyName, "uparrow"))   return VK_UP;
    if (!stricmp(keyName, "downarrow")) return VK_DOWN;
    if (!stricmp(keyName, "leftarrow")) return VK_LEFT;
    if (!stricmp(keyName, "rightarrow"))return VK_RIGHT;
    if (!stricmp(keyName, "ins"))       return VK_INSERT;
    if (!stricmp(keyName, "del"))       return VK_DELETE;
    if (!stricmp(keyName, "home"))      return VK_HOME;
    if (!stricmp(keyName, "end"))       return VK_END;
    if (!stricmp(keyName, "pgup"))      return VK_PRIOR;
    if (!stricmp(keyName, "pgdn"))      return VK_NEXT;
    if (!strnicmp(keyName, "key", 3))   return atoi(keyName + 3);

    return 0;
}

static void UnbindIfCommand(const char* keyName, const char* expectedCmd)
{
    if (!keyName || !keyName[0] || !expectedCmd || !expectedCmd[0])
        return;
    if (!gEngfuncs.Key_LookupBinding || !gEngfuncs.pfnClientCmd)
        return;

    const char* boundKey = gEngfuncs.Key_LookupBinding(expectedCmd);
    if (boundKey && boundKey[0] && stricmp(boundKey, keyName) == 0)
    {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "unbind \"%s\"\n", keyName);
        gEngfuncs.pfnClientCmd(cmd);
    }
}

static void SetTPKeyCVarsSync(int vk)
{
    char vkBuf[32];
    snprintf(vkBuf, sizeof(vkBuf), "%d", vk);

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cvKey = gEngfuncs.pfnGetCvarPointer("spec_tp_key");
        if (cvKey) cvKey->value = (float)vk;
        cvar_t* cvMods = gEngfuncs.pfnGetCvarPointer("spec_tp_key_mods");
        if (cvMods) cvMods->value = 0.0f;
    }
    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("spec_tp_key", (float)vk);
        gEngfuncs.Cvar_SetValue("spec_tp_key_mods", 0.0f);
    }
    if (gEngfuncs.Cvar_Set)
    {
        gEngfuncs.Cvar_Set("spec_tp_key", vkBuf);
        gEngfuncs.Cvar_Set("spec_tp_key_mods", "0");
    }
    if (gEngfuncs.pfnClientCmd)
    {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "spec_tp_key %d\n", vk);
        gEngfuncs.pfnClientCmd(cmd);
    }
}

void MasterMenu_SyncThirdPersonFromAbility(const char* keyName)
{
    UnbindIfCommand(g_ServerAbilities[5].boundKey, "spec_tp_toggle");

    if (keyName && keyName[0])
    {
        strncpy(g_ServerAbilities[5].boundKey, keyName, sizeof(g_ServerAbilities[5].boundKey) - 1);
        g_ServerAbilities[5].boundKey[sizeof(g_ServerAbilities[5].boundKey) - 1] = '\0';

        int vk = GoldSrcKeyToVirtualKey(keyName);
        SetTPKeyCVarsSync(vk);

        // Only bind via GoldSrc engine command if no Win32 VK handles it (e.g. mwheelup/mwheeldown),
        // so +use on 'E' or other existing bindings are never overwritten.
        if (vk == 0 && gEngfuncs.pfnClientCmd)
        {
            char cmd[128];
            snprintf(cmd, sizeof(cmd), "bind \"%s\" \"spec_tp_toggle\"\n", keyName);
            gEngfuncs.pfnClientCmd(cmd);
        }
    }
    else
    {
        g_ServerAbilities[5].boundKey[0] = '\0';
        SetTPKeyCVarsSync(0);
    }

    MasterMenu_MarkDirty(true);
}

void MasterMenu_SyncThirdPersonFromVK(int vk)
{
    UnbindIfCommand(g_ServerAbilities[5].boundKey, "spec_tp_toggle");

    if (vk > 0)
    {
        SetTPKeyCVarsSync(vk);
        char keyBuf[32] = { 0 };
        const char* gsKey = VirtualKeyToGoldSrcKey(vk, keyBuf, sizeof(keyBuf));
        if (gsKey && gsKey[0])
        {
            strncpy(g_ServerAbilities[5].boundKey, gsKey, sizeof(g_ServerAbilities[5].boundKey) - 1);
            g_ServerAbilities[5].boundKey[sizeof(g_ServerAbilities[5].boundKey) - 1] = '\0';
        }
        else
        {
            g_ServerAbilities[5].boundKey[0] = '\0';
        }
    }
    else
    {
        SetTPKeyCVarsSync(0);
        g_ServerAbilities[5].boundKey[0] = '\0';
    }

    MasterMenu_MarkDirty(true);
}

static bool ConfigHasKeyBoundToCommand(const char* keyName, const char* expectedCmd)
{
    if (!keyName || !keyName[0] || !expectedCmd || !expectedCmd[0])
        return false;

    char cfgPath[MAX_PATH];
    GetCStrikeFilePath(cfgPath, sizeof(cfgPath), "config.cfg");
    FILE* fp = fopen(cfgPath, "r");
    if (!fp)
        return false;

    char line[512];
    bool found = false;
    while (fgets(line, sizeof(line), fp))
    {
        char cmd[16], k[64], target[128];
        if (sscanf(line, " %15s \"%63[^\"]\" \"%127[^\"]\"", cmd, k, target) == 3 ||
            sscanf(line, " %15s %63s \"%127[^\"]\"", cmd, k, target) == 3 ||
            sscanf(line, " %15s %63s %127s", cmd, k, target) == 3)
        {
            if (!stricmp(cmd, "bind") && !stricmp(k, keyName) && !stricmp(target, expectedCmd))
            {
                found = true;
                break;
            }
        }
    }
    fclose(fp);
    return found;
}

static void RestoreDuckIfCtrlBoundToWall(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    bool ctrlHasWall = ConfigHasKeyBoundToCommand("ctrl", "ability_wall");
    if (!ctrlHasWall && gEngfuncs.Key_LookupBinding)
    {
        const char* boundKey = gEngfuncs.Key_LookupBinding("ability_wall");
        if (boundKey && stricmp(boundKey, "ctrl") == 0)
            ctrlHasWall = true;
    }

    if (ctrlHasWall)
    {
        gEngfuncs.pfnClientCmd("bind \"ctrl\" \"+duck\"\n");
    }
}

void MasterMenu_ApplyAbilities(void)
{
    if (!gEngfuncs.pfnClientCmd)
        return;

    for (int a = 0; a < NUM_SERVER_ABILITIES; a++)
    {
        if (a == 3 && stricmp(g_ServerAbilities[a].boundKey, "ctrl") != 0)
        {
            // Clean up legacy dual-bind where Ctrl remained bound to ability_wall after moving default to Z
            RestoreDuckIfCtrlBoundToWall();
        }

        if (g_ServerAbilities[a].boundKey[0])
        {
            if (a == 5 && GoldSrcKeyToVirtualKey(g_ServerAbilities[a].boundKey) > 0)
            {
                // Handled directly by spec_xray via spec_tp_key; never overwrite +use on E
                continue;
            }
            char cmd[128];
            snprintf(cmd, sizeof(cmd), "bind \"%s\" \"%s\"\n", g_ServerAbilities[a].boundKey, g_ServerAbilities[a].cmd);
            gEngfuncs.pfnClientCmd(cmd);
        }
    }
}

void MasterMenu_InitAbilities(void)
{
}

void MasterMenu_SetAbilityBind(int idx, const char* key)
{
    if (idx < 0 || idx >= NUM_SERVER_ABILITIES)
        return;

    if (idx == 5)
    {
        MasterMenu_SyncThirdPersonFromAbility(key);
        return;
    }

    char cmd[128];
    if (g_ServerAbilities[idx].boundKey[0])
    {
        if (idx == 3 && stricmp(g_ServerAbilities[idx].boundKey, "ctrl") == 0 && (!key || stricmp(key, "ctrl") != 0))
            snprintf(cmd, sizeof(cmd), "bind \"ctrl\" \"+duck\"\n");
        else
            snprintf(cmd, sizeof(cmd), "unbind \"%s\"\n", g_ServerAbilities[idx].boundKey);
        if (gEngfuncs.pfnClientCmd)
            gEngfuncs.pfnClientCmd(cmd);
    }

    if (idx == 3 && (!key || stricmp(key, "ctrl") != 0))
    {
        RestoreDuckIfCtrlBoundToWall();
    }

    if (key && key[0])
    {
        strncpy(g_ServerAbilities[idx].boundKey, key, sizeof(g_ServerAbilities[idx].boundKey) - 1);
        g_ServerAbilities[idx].boundKey[sizeof(g_ServerAbilities[idx].boundKey) - 1] = '\0';

        snprintf(cmd, sizeof(cmd), "bind \"%s\" \"%s\"\n", key, g_ServerAbilities[idx].cmd);
        if (gEngfuncs.pfnClientCmd)
            gEngfuncs.pfnClientCmd(cmd);
    }
    else
    {
        g_ServerAbilities[idx].boundKey[0] = '\0';
    }

    MasterMenu_MarkDirty(true);
}

void MasterMenu_ResetAbilityBinds(void)
{
    for (int i = 0; i < NUM_SERVER_ABILITIES; i++)
    {
        MasterMenu_SetAbilityBind(i, g_ServerAbilities[i].defaultKey);
    }
}

static void SyncWorldModIni(void)
{
    char szWorldIni[MAX_PATH];
    GetMasterMenuConfigPath(szWorldIni, sizeof(szWorldIni), "world_mod.ini");
    FILE *fp = fopen(szWorldIni, "w");
    if (!fp)
        return;

    fprintf(fp, "[General]\n");
    fprintf(fp, "master_enable=%s\n", GetCVarValueSafe("wm_enable", "1"));
    fprintf(fp, "winter_dust=%s\n", GetCVarValueSafe("wm_winter_dust", "1"));
    fprintf(fp, "viewmodel_exclude=%s\n", GetCVarValueSafe("wm_viewmodel_exclude", "1"));
    fprintf(fp, "menu_key=0\n\n");

    fprintf(fp, "[Lighting]\n");
    fprintf(fp, "night_enable=%s\n", GetCVarValueSafe("wm_night", "0"));
    fprintf(fp, "night_darkness=%s\n", GetCVarValueSafe("wm_night_darkness", "0.650"));
    fprintf(fp, "night_tint=0.220,0.320,0.580\n");
    fprintf(fp, "night_glow_boost=1.400\n");
    fprintf(fp, "sunset_enable=%s\n", GetCVarValueSafe("wm_sunset", "0"));
    fprintf(fp, "sunset_warmth=%s\n", GetCVarValueSafe("wm_sunset_warmth", "0.750"));
    fprintf(fp, "sunset_golden=1.150,0.750,0.350\n");
    fprintf(fp, "sunset_dusk=0.380,0.200,0.450\n");
    fprintf(fp, "asphalt_enable=%s\n", GetCVarValueSafe("wm_asphalt", "0"));
    fprintf(fp, "asphalt_darkness=%s\n", GetCVarValueSafe("wm_asphalt_darkness", "0.500"));
    fprintf(fp, "asphalt_desat=0.850\n\n");

    fprintf(fp, "[Materials]\n");
    fprintf(fp, "neon_grid_enable=%s\n", GetCVarValueSafe("wm_neon_grid", "0"));
    fprintf(fp, "neon_grid_color=0.000,0.950,1.000,1.000\n");
    fprintf(fp, "neon_grid_spacing=%s\n", GetCVarValueSafe("wm_neon_grid_spacing", "64.00"));
    fprintf(fp, "neon_grid_width=%s\n", GetCVarValueSafe("wm_neon_grid_width", "1.20"));
    fprintf(fp, "neon_intensity=%s\n", GetCVarValueSafe("wm_neon_intensity", "1.20"));
    fprintf(fp, "neon_exclude_sky=%s\n", GetCVarValueSafe("wm_neon_exclude_sky", "1"));
    fprintf(fp, "props_chrome_enable=%s\n", GetCVarValueSafe("wm_chrome", "0"));
    fprintf(fp, "chrome_apply_props=%s\n", GetCVarValueSafe("wm_chrome_props", "1"));
    fprintf(fp, "chrome_apply_viewmodel=%s\n", GetCVarValueSafe("wm_chrome_viewmodel", "0"));
    fprintf(fp, "chrome_apply_weapons=%s\n", GetCVarValueSafe("wm_chrome_weapons", "1"));
    fprintf(fp, "chrome_apply_players=%s\n", GetCVarValueSafe("wm_chrome_players", "0"));
    fprintf(fp, "chrome_apply_brushes=%s\n", GetCVarValueSafe("wm_chrome_brushes", "1"));
    fprintf(fp, "chrome_apply_world=%s\n", GetCVarValueSafe("wm_chrome_world", "1"));
    fprintf(fp, "chrome_style=%s\n", GetCVarValueSafe("wm_chrome_style", "0"));
    fprintf(fp, "chrome_reflectivity=%s\n", GetCVarValueSafe("wm_chrome_reflectivity", "0.750"));
    fprintf(fp, "chrome_fresnel=%s\n", GetCVarValueSafe("wm_chrome_fresnel", "2.500"));
    int chromeStyle = atoi(GetCVarValueSafe("wm_chrome_style", "0"));
    const char* chromeTint = "0.880,0.930,1.000";
    switch (chromeStyle)
    {
    case 0: chromeTint = "0.880,0.930,1.000"; break;
    case 1: chromeTint = "1.000,0.820,0.350"; break;
    case 2: chromeTint = "0.950,0.520,0.280"; break;
    case 3: chromeTint = "0.250,0.680,1.000"; break;
    case 4: chromeTint = "0.920,0.920,0.960"; break;
    case 5: chromeTint = "0.250,0.980,0.580"; break;
    default: chromeTint = "0.880,0.930,1.000"; break;
    }
    fprintf(fp, "chrome_tint=%s\n", chromeTint);
    fprintf(fp, "skin_light=%s\n", GetCVarValueSafe("wm_skin_light", "1"));
    fprintf(fp, "skin_light_players=%s\n", GetCVarValueSafe("wm_skin_light_players", "0"));
    fprintf(fp, "skin_rim_intensity=%s\n", GetCVarValueSafe("wm_skin_rim_intensity", "0.65"));
    fprintf(fp, "skin_spec_intensity=%s\n\n", GetCVarValueSafe("wm_skin_spec_intensity", "0.70"));

    fprintf(fp, "[ColorGrading]\n");
    fprintf(fp, "grading_enable=%s\n", GetCVarValueSafe("wm_grading", "1"));
    fprintf(fp, "grading_preset=0\n");
    fprintf(fp, "saturation=%s\n", GetCVarValueSafe("wm_saturation", "1.250"));
    fprintf(fp, "contrast=%s\n", GetCVarValueSafe("wm_contrast", "1.150"));
    fprintf(fp, "brightness=%s\n", GetCVarValueSafe("wm_brightness", "1.050"));
    fprintf(fp, "temperature=%s\n", GetCVarValueSafe("wm_temperature", "0.000"));
    fprintf(fp, "tint=0.000\n");
    fprintf(fp, "sharpen=%s\n\n", GetCVarValueSafe("wm_sharpen", "0.200"));

    fprintf(fp, "[Performance]\n");
    fprintf(fp, "backend_mode=0\n");
    fprintf(fp, "render_scale=%s\n", GetCVarValueSafe("wm_render_scale", "0"));
    fprintf(fp, "auto_3k_scale=%s\n", GetCVarValueSafe("wm_3k_autoscale", "2"));
    fprintf(fp, "fast_sharpen=%s\n\n", GetCVarValueSafe("wm_fast_sharpen", "1"));

    fprintf(fp, "[MotionBlur]\n");
    fprintf(fp, "motion_blur_enable=%s\n", GetCVarValueSafe("ch_mb_enable", "1"));
    fprintf(fp, "motion_blur_strength=%s\n", GetCVarValueSafe("ch_mb_strength", "100.00"));
    fprintf(fp, "motion_blur_center_focus=%s\n", GetCVarValueSafe("ch_mb_center_focus", "30.00"));
    fprintf(fp, "motion_blur_deadzone=%s\n", GetCVarValueSafe("ch_mb_deadzone", "6.00"));
    fprintf(fp, "motion_blur_samples=%s\n\n", GetCVarValueSafe("ch_mb_samples", "8"));

    fprintf(fp, "[Skybox]\n");
    fprintf(fp, "sky_exclude_grading=%s\n", GetCVarValueSafe("wm_sky_exclude_grading", "1"));
    fprintf(fp, "custom_sky_enable=%s\n", GetCVarValueSafe("wm_custom_sky_enable", "0"));
    fprintf(fp, "custom_sky_path=%s\n", GetCVarValueSafe("wm_custom_sky_path", ""));
    fprintf(fp, "custom_sky_mode=%s\n", GetCVarValueSafe("wm_custom_sky_mode", "0"));
    fprintf(fp, "custom_sky_brightness=%s\n", GetCVarValueSafe("wm_custom_sky_brightness", "1.00"));
    fprintf(fp, "custom_sky_rotation_speed=%s\n", GetCVarValueSafe("wm_custom_sky_rotation_speed", "0.00"));
    fprintf(fp, "custom_sky_horizon=%s\n", GetCVarValueSafe("wm_custom_sky_horizon", "0.00"));
    fprintf(fp, "custom_sky_anim_speed=%s\n", GetCVarValueSafe("wm_custom_sky_anim_speed", "1.00"));
    fprintf(fp, "proc_sky=%s\n", GetCVarValueSafe("wm_proc_sky", "1"));
    fprintf(fp, "sky_cloud_cov=%s\n", GetCVarValueSafe("wm_sky_cloud_cov", "0.48"));
    fprintf(fp, "sky_cloud_speed=%s\n", GetCVarValueSafe("wm_sky_cloud_speed", "1.00"));
    fprintf(fp, "sky_sun_elev=%s\n", GetCVarValueSafe("wm_sky_sun_elev", "32.0"));
    fprintf(fp, "sky_sun_azim=%s\n", GetCVarValueSafe("wm_sky_sun_azim", "42.0"));
    fprintf(fp, "godrays=%s\n", GetCVarValueSafe("wm_godrays", "1"));
    fprintf(fp, "godrays_intensity=%s\n", GetCVarValueSafe("wm_godrays_intensity", "0.45"));
    fprintf(fp, "godrays_decay=%s\n\n", GetCVarValueSafe("wm_godrays_decay", "0.95"));

    fprintf(fp, "[Water]\n");
    fprintf(fp, "water=%s\n", GetCVarValueSafe("wm_water", "1"));
    fprintf(fp, "water_wave_scale=%s\n", GetCVarValueSafe("wm_water_wave_scale", "1.0"));
    fprintf(fp, "water_clarity=%s\n", GetCVarValueSafe("wm_water_clarity", "1.0"));
    fprintf(fp, "water_refract=%s\n", GetCVarValueSafe("wm_water_refract", "1.0"));
    fprintf(fp, "water_foam=%s\n", GetCVarValueSafe("wm_water_foam", "1.0"));
    fprintf(fp, "puddles=%s\n", GetCVarValueSafe("wm_puddles", "0"));
    fprintf(fp, "puddle_coverage=%s\n", GetCVarValueSafe("wm_puddle_coverage", "0.45"));
    fprintf(fp, "puddle_reflect=%s\n", GetCVarValueSafe("wm_puddle_reflect", "0.75"));
    fprintf(fp, "puddle_rain=%s\n\n", GetCVarValueSafe("wm_puddle_rain", "0.60"));

    fprintf(fp, "[PostFX]\n");
    fprintf(fp, "gtao=%s\n", GetCVarValueSafe("wm_gtao", "1"));
    fprintf(fp, "gtao_intensity=%s\n", GetCVarValueSafe("wm_gtao_intensity", "0.75"));
    fprintf(fp, "gtao_radius=%s\n", GetCVarValueSafe("wm_gtao_radius", "28.0"));
    fprintf(fp, "bloom=%s\n", GetCVarValueSafe("wm_bloom", "1"));
    fprintf(fp, "bloom_intensity=%s\n", GetCVarValueSafe("wm_bloom_intensity", "0.55"));
    fprintf(fp, "bloom_threshold=%s\n", GetCVarValueSafe("wm_bloom_threshold", "0.78"));
    fprintf(fp, "bloom_spread=%s\n\n", GetCVarValueSafe("wm_bloom_spread", "1.0"));

    fprintf(fp, "[Fog]\n");
    fprintf(fp, "fog_enable=%s\n", GetCVarValueSafe("wm_fog", "0"));
    fprintf(fp, "fog_preset=%s\n", GetCVarValueSafe("wm_fog_preset", "0"));
    fprintf(fp, "fog_density=%s\n", GetCVarValueSafe("wm_fog_density", "0.60"));
    fprintf(fp, "fog_start=%s\n", GetCVarValueSafe("wm_fog_start", "256.0"));
    fprintf(fp, "fog_end=%s\n", GetCVarValueSafe("wm_fog_end", "2500.0"));
    fprintf(fp, "fog_color=%s,%s,%s\n",
            GetCVarValueSafe("wm_fog_color_r", "0.65"),
            GetCVarValueSafe("wm_fog_color_g", "0.72"),
            GetCVarValueSafe("wm_fog_color_b", "0.82"));
    fprintf(fp, "fog_curve=%s\n", GetCVarValueSafe("wm_fog_curve", "0"));
    fprintf(fp, "fog_exclude_world=%s\n", GetCVarValueSafe("wm_fog_exclude_world", "1"));
    fprintf(fp, "fog_exclude_sky=%s\n", GetCVarValueSafe("wm_fog_exclude_sky", "0"));
    fprintf(fp, "fog_height_enable=%s\n", GetCVarValueSafe("wm_fog_height_enable", "0"));
    fprintf(fp, "fog_height_start=%s\n", GetCVarValueSafe("wm_fog_height_start", "-200.0"));
    fprintf(fp, "fog_height_end=%s\n\n", GetCVarValueSafe("wm_fog_height_end", "400.0"));

    fprintf(fp, "[Particles]\n");
    fprintf(fp, "particle_enable=%s\n", GetCVarValueSafe("wm_part_enable", "0"));
    fprintf(fp, "particle_preset=%s\n", GetCVarValueSafe("wm_part_preset", "1"));
    fprintf(fp, "particle_shape=%s\n", GetCVarValueSafe("wm_part_shape", "0"));
    fprintf(fp, "particle_count=%s\n", GetCVarValueSafe("wm_part_count", "1200"));
    fprintf(fp, "particle_size=%s\n", GetCVarValueSafe("wm_part_size", "14.0"));
    fprintf(fp, "particle_speed=%s\n", GetCVarValueSafe("wm_part_speed", "1.00"));
    fprintf(fp, "particle_wind=%s,%s,%s\n",
            GetCVarValueSafe("wm_part_wind_x", "15.0"),
            GetCVarValueSafe("wm_part_wind_y", "8.0"),
            GetCVarValueSafe("wm_part_wind_z", "-5.0"));
    fprintf(fp, "particle_turbulence=%s\n", GetCVarValueSafe("wm_part_turbulence", "0.80"));
    fprintf(fp, "particle_color=%s,%s,%s,%s\n",
            GetCVarValueSafe("wm_part_color_r", "1.000"),
            GetCVarValueSafe("wm_part_color_g", "0.850"),
            GetCVarValueSafe("wm_part_color_b", "0.450"),
            GetCVarValueSafe("wm_part_color_a", "0.800"));
    fprintf(fp, "particle_glow=%s\n", GetCVarValueSafe("wm_part_glow", "1.30"));
    fprintf(fp, "particle_custom_path=%s\n\n", GetCVarValueSafe("wm_part_custom_path", ""));

    fprintf(fp, "[Weather]\n");
    fprintf(fp, "weather_mode=%s\n", GetCVarValueSafe("wm_weather_mode", "0"));
    fprintf(fp, "weather_intensity=%s\n", GetCVarValueSafe("wm_weather_intensity", "1.00"));
    fprintf(fp, "weather_wind=%s\n", GetCVarValueSafe("wm_weather_wind", "0.65"));
    fprintf(fp, "weather_wind_dir=%s\n", GetCVarValueSafe("wm_weather_wind_dir", "35.0"));
    fprintf(fp, "weather_size=%s\n", GetCVarValueSafe("wm_weather_size", "1.00"));
    fprintf(fp, "weather_roof_clip=%s\n", GetCVarValueSafe("wm_weather_roof_clip", "1"));
    fprintf(fp, "weather_lens_drops=%s\n", GetCVarValueSafe("wm_weather_lens_drops", "1"));
    fprintf(fp, "weather_lens_strength=%s\n", GetCVarValueSafe("wm_weather_lens_strength", "0.75"));
    fprintf(fp, "weather_lightning=%s\n", GetCVarValueSafe("wm_weather_lightning", "1"));
    fprintf(fp, "weather_lightning_freq=%s\n", GetCVarValueSafe("wm_weather_lightning_freq", "1.00"));
    fprintf(fp, "weather_atmosphere=%s\n", GetCVarValueSafe("wm_weather_atmosphere", "1.00"));
    fprintf(fp, "weather_sound=%s\n", GetCVarValueSafe("wm_weather_sound", "1"));
    fprintf(fp, "weather_sound_vol=%s\n", GetCVarValueSafe("wm_weather_sound_vol", "0.35"));
    fprintf(fp, "weather_sound_muffle=%s\n", GetCVarValueSafe("wm_weather_sound_muffle", "1"));

    fclose(fp);
}

static void SyncSpecXRayCfg(void)
{
    char szPath[MAX_PATH];
    GetCStrikeFilePath(szPath, sizeof(szPath), "spec_xray.cfg");
    FILE *fp = fopen(szPath, "w");
    if (!fp)
        return;

    fprintf(fp, "// =========================================================\n");
    fprintf(fp, "// MetaHook Caster X-Ray & Third-Person Configuration\n");
    fprintf(fp, "// Synchronized automatically by Master Menu\n");
    fprintf(fp, "// =========================================================\n\n");

    fprintf(fp, "spec_xray %s\n", GetCVarValueSafe("spec_xray", "1"));
    fprintf(fp, "spec_xray_unblock_pvs %s\n", GetCVarValueSafe("spec_xray_unblock_pvs", "1"));
    fprintf(fp, "spec_xray_humans_only %s\n", GetCVarValueSafe("spec_xray_humans_only", "0"));
    fprintf(fp, "spec_xray_box %s\n", GetCVarValueSafe("spec_xray_box", "1"));
    fprintf(fp, "spec_xray_box_style %s\n", GetCVarValueSafe("spec_xray_box_style", "0"));
    fprintf(fp, "spec_xray_corner_len %s\n", GetCVarValueSafe("spec_xray_corner_len", "28"));
    fprintf(fp, "spec_xray_thickness %s\n", GetCVarValueSafe("spec_xray_thickness", "1.6"));
    fprintf(fp, "spec_xray_fill %s\n", GetCVarValueSafe("spec_xray_fill", "15"));
    fprintf(fp, "spec_xray_sight_line %s\n", GetCVarValueSafe("spec_xray_sight_line", "1"));
    fprintf(fp, "spec_xray_name %s\n", GetCVarValueSafe("spec_xray_name", "1"));
    fprintf(fp, "spec_xray_health %s\n", GetCVarValueSafe("spec_xray_health", "1"));
    fprintf(fp, "spec_xray_hp_fill_alpha %s\n", GetCVarValueSafe("spec_xray_hp_fill_alpha", "25"));
    fprintf(fp, "spec_xray_health_num %s\n", GetCVarValueSafe("spec_xray_health_num", "1"));
    fprintf(fp, "spec_xray_avatar %s\n", GetCVarValueSafe("spec_xray_avatar", "1"));
    fprintf(fp, "spec_xray_distance %s\n", GetCVarValueSafe("spec_xray_distance", "1"));
    fprintf(fp, "spec_xray_snaplines %s\n", GetCVarValueSafe("spec_xray_snaplines", "0"));
    fprintf(fp, "spec_xray_rays %s\n", GetCVarValueSafe("spec_xray_rays", "1"));
    fprintf(fp, "spec_xray_team_rays %s\n", GetCVarValueSafe("spec_xray_team_rays", "0"));
    fprintf(fp, "spec_xray_rays_human_pink %s\n", GetCVarValueSafe("spec_xray_rays_human_pink", "0"));
    fprintf(fp, "spec_xray_head %s\n", GetCVarValueSafe("spec_xray_head", "1"));
    fprintf(fp, "spec_xray_head_custom_color %s\n", GetCVarValueSafe("spec_xray_head_custom_color", "0"));
    fprintf(fp, "spec_xray_head_color \"%s\"\n", GetCVarValueSafe("spec_xray_head_color", "255 0 0"));
    fprintf(fp, "spec_xray_skeleton %s\n", GetCVarValueSafe("spec_xray_skeleton", "1"));
    fprintf(fp, "spec_xray_skeleton_thick %s\n", GetCVarValueSafe("spec_xray_skeleton_thick", "1.2"));
    fprintf(fp, "spec_xray_skeleton_alpha %s\n", GetCVarValueSafe("spec_xray_skeleton_alpha", "220"));
    fprintf(fp, "spec_xray_common_color %s\n", GetCVarValueSafe("spec_xray_common_color", "0"));
    fprintf(fp, "spec_xray_alpha %s\n", GetCVarValueSafe("spec_xray_alpha", "200"));
    fprintf(fp, "spec_xray_fade_dist %s\n", GetCVarValueSafe("spec_xray_fade_dist", "180"));
    fprintf(fp, "spec_xray_key \"%s\"\n", GetCVarValueSafe("spec_xray_key", "x"));
    fprintf(fp, "spec_xray_badge_style %s\n", GetCVarValueSafe("spec_xray_badge_style", "0"));
    fprintf(fp, "spec_xray_menu_key %s\n", GetCVarValueSafe("spec_xray_menu_key", "0"));
    fprintf(fp, "spec_xray_menu_key_mods %s\n", GetCVarValueSafe("spec_xray_menu_key_mods", "0"));
    fprintf(fp, "spec_xray_glow %s\n", GetCVarValueSafe("spec_xray_glow", "1"));
    fprintf(fp, "spec_xray_glow_wall %s\n", GetCVarValueSafe("spec_xray_glow_wall", "0"));
    fprintf(fp, "spec_xray_glow_vis_only %s\n", GetCVarValueSafe("spec_xray_glow_vis_only", "0"));
    fprintf(fp, "spec_xray_glow_style %s\n", GetCVarValueSafe("spec_xray_glow_style", "0"));
    fprintf(fp, "spec_xray_glow_power %s\n", GetCVarValueSafe("spec_xray_glow_power", "2.2"));
    fprintf(fp, "spec_xray_glow_team_col %s\n", GetCVarValueSafe("spec_xray_glow_team_col", "1"));
    fprintf(fp, "spec_xray_glow_team %s\n", GetCVarValueSafe("spec_xray_glow_team_col", "1"));
    fprintf(fp, "spec_xray_glow_color \"%s\"\n", GetCVarValueSafe("spec_xray_glow_color", "255 45 45"));
    fprintf(fp, "spec_xray_color \"%s\"\n", GetCVarValueSafe("spec_xray_color", "255 255 255"));
    fprintf(fp, "spec_xray_t_color \"%s\"\n", GetCVarValueSafe("spec_xray_t_color", "235 125 35"));
    fprintf(fp, "spec_xray_ct_color \"%s\"\n", GetCVarValueSafe("spec_xray_ct_color", "45 155 245"));
    fprintf(fp, "spec_xray_preview_model %d\n", g_iPreviewModelChoice);
    fprintf(fp, "spec_xray_preview_zoom %.1f\n", g_flPreviewCamDist);
    fprintf(fp, "spec_xray_preview_anim %d\n", g_iPreviewAnimMode);
    fprintf(fp, "spec_xray_preview_custom_path \"%s\"\n\n", g_szCustomModelPath);

    fprintf(fp, "// Third-Person Mode Settings\n");
    fprintf(fp, "spec_tp %s\n", GetCVarValueSafe("spec_tp", "0"));
    fprintf(fp, "spec_tp_dist %s\n", GetCVarValueSafe("spec_tp_dist", "70"));
    fprintf(fp, "spec_tp_right %s\n", GetCVarValueSafe("spec_tp_right", "14"));
    fprintf(fp, "spec_tp_up %s\n", GetCVarValueSafe("spec_tp_up", "10"));
    fprintf(fp, "spec_tp_shoulder %s\n", GetCVarValueSafe("spec_tp_shoulder", "0"));
    fprintf(fp, "spec_tp_aim_converge %s\n", GetCVarValueSafe("spec_tp_aim_converge", "1"));
    fprintf(fp, "spec_tp_collision %s\n", GetCVarValueSafe("spec_tp_collision", "1"));
    fprintf(fp, "spec_tp_smooth %s\n", GetCVarValueSafe("spec_tp_smooth", "1"));
    fprintf(fp, "spec_tp_smooth_speed %s\n", GetCVarValueSafe("spec_tp_smooth_speed", "18"));
    fprintf(fp, "spec_tp_auto_scope %s\n", GetCVarValueSafe("spec_tp_auto_scope", "1"));
    fprintf(fp, "spec_tp_model_alpha %s\n", GetCVarValueSafe("spec_tp_model_alpha", "255"));
    fprintf(fp, "spec_tp_close_fade %s\n", GetCVarValueSafe("spec_tp_close_fade", "1"));
    fprintf(fp, "spec_tp_pitch_anim %s\n", GetCVarValueSafe("spec_tp_pitch_anim", "1"));
    fprintf(fp, "spec_tp_laser %s\n", GetCVarValueSafe("spec_tp_laser", "0"));
    fprintf(fp, "spec_tp_laser_color \"%s\"\n", GetCVarValueSafe("spec_tp_laser_color", "0 255 128"));
    fprintf(fp, "spec_tp_key %s\n", GetCVarValueSafe("spec_tp_key", "69"));
    fprintf(fp, "spec_tp_key_mods %s\n", GetCVarValueSafe("spec_tp_key_mods", "0"));
    fprintf(fp, "spec_tp_swap_key %s\n", GetCVarValueSafe("spec_tp_swap_key", "72"));
    fprintf(fp, "spec_tp_swap_key_mods %s\n", GetCVarValueSafe("spec_tp_swap_key_mods", "0"));

    fclose(fp);
}

static void SyncCrosshairCfg(void)
{
    char szPath[MAX_PATH];
    GetCStrikeFilePath(szPath, sizeof(szPath), "crosshair.cfg");
    FILE *fp = fopen(szPath, "w");
    if (!fp)
        return;

    fprintf(fp, "// =========================================================\n");
    fprintf(fp, "// MetaHook Custom Crosshair & Damage Counter Configuration\n");
    fprintf(fp, "// Synchronized automatically by Master Menu\n");
    fprintf(fp, "// =========================================================\n\n");

    fprintf(fp, "ch_enable %s\n", GetCVarValueSafe("ch_enable", "1"));
    fprintf(fp, "ch_hide_default %s\n", GetCVarValueSafe("ch_hide_default", "1"));
    fprintf(fp, "ch_size %s\n", GetCVarValueSafe("ch_size", "8"));
    fprintf(fp, "ch_gap %s\n", GetCVarValueSafe("ch_gap", "2"));
    fprintf(fp, "ch_thickness %s\n", GetCVarValueSafe("ch_thickness", "2"));
    fprintf(fp, "ch_dot %s\n", GetCVarValueSafe("ch_dot", "0"));
    fprintf(fp, "ch_dot_size %s\n", GetCVarValueSafe("ch_dot_size", "2"));
    fprintf(fp, "ch_outline %s\n", GetCVarValueSafe("ch_outline", "1"));
    fprintf(fp, "ch_outline_thickness %s\n", GetCVarValueSafe("ch_outline_thickness", "1"));
    fprintf(fp, "ch_t %s\n", GetCVarValueSafe("ch_t", "0"));
    fprintf(fp, "ch_sniper %s\n", GetCVarValueSafe("ch_sniper", "0"));
    fprintf(fp, "ch_sniper_crosshair %s\n", GetCVarValueSafe("ch_sniper_crosshair", "0"));
    fprintf(fp, "ch_spectator %s\n", GetCVarValueSafe("ch_spectator", "1"));
    fprintf(fp, "ch_rainbow %s\n", GetCVarValueSafe("ch_rainbow", "0"));
    fprintf(fp, "ch_rainbow_speed %s\n", GetCVarValueSafe("ch_rainbow_speed", "20"));
    fprintf(fp, "ch_menu_key %s\n", GetCVarValueSafe("ch_menu_key", "0"));
    fprintf(fp, "ch_menu_key_mods %s\n", GetCVarValueSafe("ch_menu_key_mods", "0"));
    fprintf(fp, "ch_color \"%s\"\n", GetCVarValueSafe("ch_color", "0 255 128"));
    fprintf(fp, "ch_color_r %s\n", GetCVarValueSafe("ch_color_r", "0"));
    fprintf(fp, "ch_color_g %s\n", GetCVarValueSafe("ch_color_g", "255"));
    fprintf(fp, "ch_color_b %s\n", GetCVarValueSafe("ch_color_b", "128"));
    fprintf(fp, "ch_alpha %s\n", GetCVarValueSafe("ch_alpha", "255"));
    fprintf(fp, "ch_render_mode %s\n", GetCVarValueSafe("ch_render_mode", "2"));

    // Damage Counter
    fprintf(fp, "ch_dmg_enable %s\n", GetCVarValueSafe("ch_dmg_enable", "1"));
    fprintf(fp, "ch_dmg_font %s\n", GetCVarValueSafe("ch_dmg_font", "0"));
    fprintf(fp, "ch_dmg_size %s\n", GetCVarValueSafe("ch_dmg_size", "22"));
    fprintf(fp, "ch_dmg_duration %s\n", GetCVarValueSafe("ch_dmg_duration", "12"));
    fprintf(fp, "ch_dmg_anim %s\n", GetCVarValueSafe("ch_dmg_anim", "1"));
    fprintf(fp, "ch_dmg_pos %s\n", GetCVarValueSafe("ch_dmg_pos", "0"));
    fprintf(fp, "ch_dmg_color_mode %s\n", GetCVarValueSafe("ch_dmg_color_mode", "0"));
    fprintf(fp, "ch_dmg_custom_r %s\n", GetCVarValueSafe("ch_dmg_custom_r", "255"));
    fprintf(fp, "ch_dmg_custom_g %s\n", GetCVarValueSafe("ch_dmg_custom_g", "215"));
    fprintf(fp, "ch_dmg_custom_b %s\n", GetCVarValueSafe("ch_dmg_custom_b", "0"));
    fprintf(fp, "ch_dmg_show_hs %s\n", GetCVarValueSafe("ch_dmg_show_hs", "1"));
    fprintf(fp, "ch_dmg_outline %s\n", GetCVarValueSafe("ch_dmg_outline", "2"));
    fprintf(fp, "ch_dmg_sound %s\n", GetCVarValueSafe("ch_dmg_sound", "1"));
    fprintf(fp, "ch_dmg_dist %s\n", GetCVarValueSafe("ch_dmg_dist", "12"));

    // Recoil Crosshair
    fprintf(fp, "ch_recoil %s\n", GetCVarValueSafe("ch_recoil", "1"));
    fprintf(fp, "ch_recoil_style %s\n", GetCVarValueSafe("ch_recoil_style", "0"));
    fprintf(fp, "ch_recoil_size %s\n", GetCVarValueSafe("ch_recoil_size", "5"));
    fprintf(fp, "ch_recoil_gap %s\n", GetCVarValueSafe("ch_recoil_gap", "3"));
    fprintf(fp, "ch_recoil_thickness %s\n", GetCVarValueSafe("ch_recoil_thickness", "1"));
    fprintf(fp, "ch_recoil_dot %s\n", GetCVarValueSafe("ch_recoil_dot", "1"));
    fprintf(fp, "ch_recoil_dot_size %s\n", GetCVarValueSafe("ch_recoil_dot_size", "3"));
    fprintf(fp, "ch_recoil_outline %s\n", GetCVarValueSafe("ch_recoil_outline", "1"));
    fprintf(fp, "ch_recoil_outline_thickness %s\n", GetCVarValueSafe("ch_recoil_outline_thickness", "1"));
    fprintf(fp, "ch_recoil_t %s\n", GetCVarValueSafe("ch_recoil_t", "0"));
    fprintf(fp, "ch_recoil_hide_idle %s\n", GetCVarValueSafe("ch_recoil_hide_idle", "0"));
    fprintf(fp, "ch_recoil_smooth %s\n", GetCVarValueSafe("ch_recoil_smooth", "1"));
    fprintf(fp, "ch_recoil_smooth_speed %s\n", GetCVarValueSafe("ch_recoil_smooth_speed", "38"));
    fprintf(fp, "ch_recoil_color \"%s\"\n", GetCVarValueSafe("ch_recoil_color", "255 75 75"));
    fprintf(fp, "ch_recoil_color_r %s\n", GetCVarValueSafe("ch_recoil_color_r", "255"));
    fprintf(fp, "ch_recoil_color_g %s\n", GetCVarValueSafe("ch_recoil_color_g", "75"));
    fprintf(fp, "ch_recoil_color_b %s\n", GetCVarValueSafe("ch_recoil_color_b", "75"));
    fprintf(fp, "ch_recoil_alpha %s\n", GetCVarValueSafe("ch_recoil_alpha", "240"));

    // GPU Motion Blur
    fprintf(fp, "ch_mb_enable %s\n", GetCVarValueSafe("ch_mb_enable", "1"));
    fprintf(fp, "ch_mb_strength %s\n", GetCVarValueSafe("ch_mb_strength", "100"));
    fprintf(fp, "ch_mb_center_focus %s\n", GetCVarValueSafe("ch_mb_center_focus", "30"));
    fprintf(fp, "ch_mb_deadzone %s\n", GetCVarValueSafe("ch_mb_deadzone", "6"));
    fprintf(fp, "ch_mb_samples %s\n", GetCVarValueSafe("ch_mb_samples", "8"));
    fprintf(fp, "ch_mb_half_res %s\n", GetCVarValueSafe("ch_mb_half_res", "1"));
    fprintf(fp, "ch_mb_keep_weapon %s\n", GetCVarValueSafe("ch_mb_keep_weapon", "1"));
    fprintf(fp, "ch_mb_movement %s\n", GetCVarValueSafe("ch_mb_movement", "0"));

    // Valorant HUD & Interface
    fprintf(fp, "\n// Valorant HUD & Interface\n");
    fprintf(fp, "vh_enable %s\n", GetCVarValueSafe("vh_enable", "1"));
    fprintf(fp, "vh_menu_key %s\n", GetCVarValueSafe("vh_menu_key", "0"));
    fprintf(fp, "vh_hide_default %s\n", GetCVarValueSafe("vh_hide_default", "1"));
    fprintf(fp, "vh_menu_override %s\n", GetCVarValueSafe("vh_menu_override", "1"));
    fprintf(fp, "vh_ammo_offset_x %s\n", GetCVarValueSafe("vh_ammo_offset_x", "0"));
    fprintf(fp, "vh_scale %s\n", GetCVarValueSafe("vh_scale", "1.0"));
    fprintf(fp, "vh_scoreboard %s\n", GetCVarValueSafe("vh_scoreboard", "1"));
    fprintf(fp, "vh_dm_topbar %s\n", GetCVarValueSafe("vh_dm_topbar", "1"));
    fprintf(fp, "vh_dm_topbar_alpha %s\n", GetCVarValueSafe("vh_dm_topbar_alpha", "0.85"));
    fprintf(fp, "vh_dm_timer %s\n", GetCVarValueSafe("vh_dm_timer", "1"));
    fprintf(fp, "vh_accent_r %s\n", GetCVarValueSafe("vh_accent_r", "0"));
    fprintf(fp, "vh_accent_g %s\n", GetCVarValueSafe("vh_accent_g", "245"));
    fprintf(fp, "vh_accent_b %s\n", GetCVarValueSafe("vh_accent_b", "212"));
    fprintf(fp, "vh_killfeed %s\n", GetCVarValueSafe("vh_killfeed", "1"));
    fprintf(fp, "vh_killfeed_avatars %s\n", GetCVarValueSafe("vh_killfeed_avatars", "1"));
    fprintf(fp, "vh_killfeed_streaks %s\n", GetCVarValueSafe("vh_killfeed_streaks", "1"));
    fprintf(fp, "vh_killfeed_me_name %s\n", GetCVarValueSafe("vh_killfeed_me_name", "1"));
    fprintf(fp, "vh_killfeed_pvp_highlight %s\n", GetCVarValueSafe("vh_killfeed_pvp_highlight", "1"));
    fprintf(fp, "vh_killfeed_time %s\n", GetCVarValueSafe("vh_killfeed_time", "5.0"));
    fprintf(fp, "vh_killfeed_alpha %s\n", GetCVarValueSafe("vh_killfeed_alpha", "210"));
    fprintf(fp, "vh_killfeed_max %s\n", GetCVarValueSafe("vh_killfeed_max", "5"));
    fprintf(fp, "vh_combatreport %s\n", GetCVarValueSafe("vh_combatreport", "1"));
    fprintf(fp, "vh_combatreport_show_enemy_hp %s\n", GetCVarValueSafe("vh_combatreport_show_enemy_hp", "1"));
    fprintf(fp, "vh_combatreport_time %s\n", GetCVarValueSafe("vh_combatreport_time", "6.0"));
    fprintf(fp, "vh_combatreport_pos_y %s\n", GetCVarValueSafe("vh_combatreport_pos_y", "0"));
    fprintf(fp, "vh_holo_enable %s\n", GetCVarValueSafe("vh_holo_enable", "1"));
    fprintf(fp, "vh_holo_hide_bottom %s\n", GetCVarValueSafe("vh_holo_hide_bottom", "1"));
    fprintf(fp, "vh_holo_depth_test %s\n", GetCVarValueSafe("vh_holo_depth_test", "1"));
    fprintf(fp, "vh_holo_follow_mode %s\n", GetCVarValueSafe("vh_holo_follow_mode", "0"));
    fprintf(fp, "vh_holo_knife_mode %s\n", GetCVarValueSafe("vh_holo_knife_mode", "3"));
    fprintf(fp, "vh_holo_scale %s\n", GetCVarValueSafe("vh_holo_scale", "1.0"));
    fprintf(fp, "vh_holo_alpha %s\n", GetCVarValueSafe("vh_holo_alpha", "0.96"));
    fprintf(fp, "vh_holo_offset_x %s\n", GetCVarValueSafe("vh_holo_offset_x", "0.0"));
    fprintf(fp, "vh_holo_offset_y %s\n", GetCVarValueSafe("vh_holo_offset_y", "0.0"));
    fprintf(fp, "vh_holo_offset_z %s\n", GetCVarValueSafe("vh_holo_offset_z", "0.0"));
    fprintf(fp, "vh_holo_tilt_yaw %s\n", GetCVarValueSafe("vh_holo_tilt_yaw", "18.0"));
    fprintf(fp, "vh_holo_tilt_pitch %s\n", GetCVarValueSafe("vh_holo_tilt_pitch", "-4.0"));
    fprintf(fp, "vh_holo_show_ammo %s\n", GetCVarValueSafe("vh_holo_show_ammo", "1"));
    fprintf(fp, "vh_holo_show_hp %s\n", GetCVarValueSafe("vh_holo_show_hp", "1"));
    fprintf(fp, "vh_holo_show_armor %s\n", GetCVarValueSafe("vh_holo_show_armor", "1"));
    fprintf(fp, "vh_holo_show_wasd %s\n", GetCVarValueSafe("vh_holo_show_wasd", "1"));
    fprintf(fp, "vh_holo_show_spd %s\n", GetCVarValueSafe("vh_holo_show_spd", "1"));
    fprintf(fp, "vh_holo_low_alert %s\n", GetCVarValueSafe("vh_holo_low_alert", "1"));

    fclose(fp);
}

static void SyncMapMenuIni(void)
{
    char szPath[MAX_PATH];
    GetMasterMenuConfigPath(szPath, sizeof(szPath), "map_menu.ini");

    char bindKey[64] = "p";
    FILE *fpRead = fopen(szPath, "r");
    if (fpRead)
    {
        char line[128];
        while (fgets(line, sizeof(line), fpRead))
        {
            char k[64], v[64];
            if (sscanf(line, "%63[^=]=%63s", k, v) == 2)
            {
                if (!strcmp(k, "bind_key") && v[0])
                {
                    strncpy(bindKey, (strcmp(v, "none") == 0) ? "" : v, sizeof(bindKey) - 1);
                    bindKey[sizeof(bindKey) - 1] = '\0';
                    break;
                }
            }
        }
        fclose(fpRead);
    }

    if (gEngfuncs.Key_LookupBinding)
    {
        const char *b = gEngfuncs.Key_LookupBinding("mapmenu");
        if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("mapsmenu");
        if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("map_menu");
        if (b && b[0])
        {
            strncpy(bindKey, b, sizeof(bindKey) - 1);
            bindKey[sizeof(bindKey) - 1] = '\0';
        }
    }

    FILE *fp = fopen(szPath, "w");
    if (!fp)
        return;

    fprintf(fp, "bind_key=%s\n", bindKey);
    fprintf(fp, "primary=%s\n", GetCVarValueSafe("csdm_primary_idx", "0"));
    fprintf(fp, "secondary=%s\n", GetCVarValueSafe("csdm_secondary_idx", "0"));
    fprintf(fp, "gungame=%s\n", GetCVarValueSafe("csdm_gungame", "0"));
    for (int s = 0; s < s_NumEquippedSkins; s++)
    {
        fprintf(fp, "skin_%s=%s\n", s_EquippedSkins[s].weaponId, s_EquippedSkins[s].skinId);
    }
    fprintf(fp, "skin_autodeploy=%d\n", g_MasterSettings.auto_deploy_skins ? 1 : 0);
    fprintf(fp, "skin_autokill=%d\n", g_MasterSettings.auto_kill_skins ? 1 : 0);
    fclose(fp);
}

void MasterMenu_SaveConfig(void)
{
    char szConfigPath[MAX_PATH];
    GetMasterMenuConfigPath(szConfigPath, sizeof(szConfigPath), "master_menu.ini");
    FILE *fp = fopen(szConfigPath, "w");
    if (!fp)
        return;

    // Sync g_MasterSettings from CVars if present
    cvar_t *cvBlock = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_block_vac") : NULL;
    if (cvBlock) g_MasterSettings.block_vac = (cvBlock->value != 0.0f);
    cvar_t *cvSound = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_vac_sound") : NULL;
    if (cvSound) g_MasterSettings.vac_block_sound = (cvSound->value != 0.0f);
    cvar_t *cvEmerg = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_vac_emergency") : NULL;
    if (cvEmerg) g_MasterSettings.vac_emergency_disconnect = (cvEmerg->value != 0.0f);

    // 1. [MasterMenu]
    fprintf(fp, "[MasterMenu]\n");
    fprintf(fp, "menu_key=%d\n", g_MasterSettings.menu_key);
    fprintf(fp, "menu_key_mods=%d\n", g_MasterSettings.menu_key_mods);
    fprintf(fp, "dark_theme=%d\n", g_MasterSettings.dark_theme ? 1 : 0);
    fprintf(fp, "active_tab=%d\n", g_MasterSettings.active_tab);
    fprintf(fp, "language=%d\n\n", g_MasterSettings.language);

    // 2. [Skins]
    fprintf(fp, "[Skins]\n");
    fprintf(fp, "auto_deploy=%d\n", g_MasterSettings.auto_deploy_skins ? 1 : 0);
    fprintf(fp, "auto_kill=%d\n", g_MasterSettings.auto_kill_skins ? 1 : 0);
    fprintf(fp, "rot_deploy_slots=%d\n", g_MasterSettings.skin_rot_deploy_slots & 7);
    fprintf(fp, "rot_kill_slots=%d\n", g_MasterSettings.skin_rot_kill_slots & 7);
    fprintf(fp, "rot_kill_any=%d\n", g_MasterSettings.skin_rot_kill_any ? 1 : 0);
    fprintf(fp, "rot_order=%d\n", g_MasterSettings.skin_rot_order ? 1 : 0);
    fprintf(fp, "selected_category=%d\n", g_MasterSettings.selected_skin_cat);
    fprintf(fp, "selected_index=%d\n", g_MasterSettings.selected_skin_idx);
    fprintf(fp, "selected_collection=%d\n", g_MasterSettings.selected_skin_collection);
    fprintf(fp, "inspect_key=%s\n", g_MasterSettings.inspect_key[0] ? g_MasterSettings.inspect_key : "f");
    fprintf(fp, "righthand=%d\n", g_MasterSettings.righthand ? 1 : 0);
    for (int s = 0; s < s_NumEquippedSkins; s++)
    {
        fprintf(fp, "skin_%s=%s\n", s_EquippedSkins[s].weaponId, s_EquippedSkins[s].skinId);
    }
    for (int p = 0; p < s_NumSkinPools; p++)
    {
        if (!s_SkinPools[p].configured)
            continue;
        fprintf(fp, "pool_%s=", s_SkinPools[p].weaponId);
        for (int j = 0; j < s_SkinPools[p].count; j++)
        {
            if (j > 0) fputc(',', fp);
            fputs(s_SkinPools[p].skinIds[j], fp);
        }
        fputc('\n', fp);
    }
    fprintf(fp, "\n");

    // 3. [Preview] (3D Mannequin)
    fprintf(fp, "[Preview]\n");
    fprintf(fp, "preview_team=%d\n", g_iPreviewTeam);
    fprintf(fp, "preview_model=%d\n", g_iPreviewModelChoice);
    fprintf(fp, "preview_anim=%d\n", g_iPreviewAnimMode);
    fprintf(fp, "preview_bg=%d\n", g_iPreviewBgType);
    fprintf(fp, "preview_dist=%.1f\n", g_flPreviewCamDist);
    fprintf(fp, "preview_yaw=%.1f\n", g_flPreviewYaw);
    fprintf(fp, "preview_custom_path=%s\n\n", g_szCustomModelPath);

    // 4. [Abilities] (Server Ability Binds)
    fprintf(fp, "[Abilities]\n");
    fprintf(fp, "tp_bind_v2=1\n");
    for (int a = 0; a < NUM_SERVER_ABILITIES; a++)
    {
        fprintf(fp, "bind_%s=%s\n", g_ServerAbilities[a].id, g_ServerAbilities[a].boundKey);
    }
    fprintf(fp, "\n");

    // 5. CVars organized by sections
    const char* curSection = "";
    for (int i = 0; i < s_NumCVarConfigs; i++)
    {
        if (strcmp(curSection, s_CVarConfigTable[i].section) != 0)
        {
            curSection = s_CVarConfigTable[i].section;
            fprintf(fp, "[%s]\n", curSection);
        }

        const char* val = GetCVarValueSafe(s_CVarConfigTable[i].cvarName, s_CVarConfigTable[i].defValue);
        fprintf(fp, "%s=%s\n", s_CVarConfigTable[i].key, val);

        if (i == s_NumCVarConfigs - 1 || strcmp(curSection, s_CVarConfigTable[i + 1].section) != 0)
        {
            fprintf(fp, "\n");
        }
    }
    fclose(fp);

    // While replaying a demo with a visual snapshot active, never overwrite external plugin configs or engine config.cfg
    if (!Demos_IsSnapshotActive())
    {
        // Also sync all legacy configs so other plugins never revert settings upon map change / restart
        SyncWorldModIni();
        SyncSpecXRayCfg();
        SyncCrosshairCfg();
        SyncMapMenuIni();

        // Trigger engine writeconfig so config.cfg also stays in sync
        if (gEngfuncs.pfnClientCmd)
        {
            gEngfuncs.pfnClientCmd("host_writeconfig\n");
        }
    }
}

void MasterMenu_LoadConfig(void)
{
    char szConfigPath[MAX_PATH];
    GetMasterMenuConfigPath(szConfigPath, sizeof(szConfigPath), "master_menu.ini");
    FILE *fp = fopen(szConfigPath, "r");
    if (!fp)
        return;

    char currentSection[64] = "";
    char line[8192];
    bool bFoundTpBindV2 = false;

    while (fgets(line, sizeof(line), fp))
    {
        // Trim leading whitespace
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;

        // Comments or empty line
        if (*p == ';' || *p == '#' || *p == '\0' || *p == '\r' || *p == '\n')
            continue;

        // Section header [SectionName]
        if (*p == '[')
        {
            char *end = strchr(p, ']');
            if (end)
            {
                *end = '\0';
                strncpy(currentSection, p + 1, sizeof(currentSection) - 1);
                currentSection[sizeof(currentSection) - 1] = '\0';
            }
            continue;
        }

        // Key = Value
        char key[128], val[7936];
        val[0] = '\0';
        int numParsed = sscanf(p, "%127[^=]=%7935[^\r\n]", key, val);
        if (numParsed >= 1)
        {
            if (numParsed == 1) val[0] = '\0';
            // Trim trailing spaces in key
            char *endKey = key + strlen(key) - 1;
            while (endKey > key && isspace((unsigned char)*endKey)) { *endKey = '\0'; endKey--; }

            // Trim leading spaces in val
            char *startVal = val;
            while (*startVal && isspace((unsigned char)*startVal)) startVal++;

            if (!strcmp(currentSection, "MasterMenu"))
            {
                if (!strcmp(key, "menu_key"))
                    g_MasterSettings.menu_key = atoi(startVal);
                else if (!strcmp(key, "menu_key_mods"))
                    g_MasterSettings.menu_key_mods = atoi(startVal);
                else if (!strcmp(key, "dark_theme"))
                {
                    g_MasterSettings.dark_theme = (atoi(startVal) != 0);
                    MasterTheme_SetDark(g_MasterSettings.dark_theme);
                }
                else if (!strcmp(key, "active_tab"))
                    g_MasterSettings.active_tab = atoi(startVal);
                else if (!strcmp(key, "language"))
                    g_MasterSettings.language = atoi(startVal);
            }
            else if (!strcmp(currentSection, "Skins"))
            {
                if (!strcmp(key, "auto_deploy"))
                    g_MasterSettings.auto_deploy_skins = (atoi(startVal) != 0);
                else if (!strcmp(key, "auto_kill"))
                    g_MasterSettings.auto_kill_skins = (atoi(startVal) != 0);
                else if (!strcmp(key, "rot_deploy_slots"))
                    g_MasterSettings.skin_rot_deploy_slots = atoi(startVal) & 7;
                else if (!strcmp(key, "rot_kill_slots"))
                    g_MasterSettings.skin_rot_kill_slots = atoi(startVal) & 7;
                else if (!strcmp(key, "rot_kill_any"))
                    g_MasterSettings.skin_rot_kill_any = (atoi(startVal) != 0) ? 1 : 0;
                else if (!strcmp(key, "rot_order"))
                    g_MasterSettings.skin_rot_order = (atoi(startVal) != 0) ? 1 : 0;
                else if (!strcmp(key, "selected_category"))
                    g_MasterSettings.selected_skin_cat = atoi(startVal);
                else if (!strcmp(key, "selected_index"))
                    g_MasterSettings.selected_skin_idx = atoi(startVal);
                else if (!strcmp(key, "selected_collection"))
                    g_MasterSettings.selected_skin_collection = atoi(startVal);
                else if (!strcmp(key, "inspect_key"))
                {
                    strncpy(g_MasterSettings.inspect_key, startVal, sizeof(g_MasterSettings.inspect_key) - 1);
                    g_MasterSettings.inspect_key[sizeof(g_MasterSettings.inspect_key) - 1] = '\0';
                }
                else if (!strcmp(key, "righthand"))
                {
                    g_MasterSettings.righthand = (atoi(startVal) != 0) ? 1 : 0;
                }
                else if (!strncmp(key, "skin_", 5))
                {
                    const char *wpn = key + 5;
                    MasterMenu_SetEquippedSkin(wpn, startVal);
                }
                else if (!strncmp(key, "pool_", 5))
                {
                    const char *wpn = key + 5;
                    MasterMenu_SetSkinPoolFromCSV(wpn, startVal);
                }
            }
            else if (!strcmp(currentSection, "Preview"))
            {
                if (!strcmp(key, "preview_team"))
                    g_iPreviewTeam = atoi(startVal);
                else if (!strcmp(key, "preview_model"))
                    g_iPreviewModelChoice = atoi(startVal);
                else if (!strcmp(key, "preview_anim"))
                    g_iPreviewAnimMode = atoi(startVal);
                else if (!strcmp(key, "preview_bg"))
                    g_iPreviewBgType = atoi(startVal);
                else if (!strcmp(key, "preview_dist"))
                    g_flPreviewCamDist = (float)atof(startVal);
                else if (!strcmp(key, "preview_yaw"))
                    g_flPreviewYaw = (float)atof(startVal);
                else if (!strcmp(key, "preview_custom_path"))
                {
                    strncpy(g_szCustomModelPath, startVal, sizeof(g_szCustomModelPath) - 1);
                    g_szCustomModelPath[sizeof(g_szCustomModelPath) - 1] = '\0';
                }
            }
            else if (!strcmp(currentSection, "Security"))
            {
                if (!strcmp(key, "block_vac"))
                {
                    g_MasterSettings.block_vac = (atoi(startVal) != 0);
                    if (gEngfuncs.Cvar_SetValue)
                        gEngfuncs.Cvar_SetValue("mm_block_vac", g_MasterSettings.block_vac ? 1.0f : 0.0f);
                }
                else if (!strcmp(key, "vac_sound"))
                {
                    g_MasterSettings.vac_block_sound = (atoi(startVal) != 0);
                    if (gEngfuncs.Cvar_SetValue)
                        gEngfuncs.Cvar_SetValue("mm_vac_sound", g_MasterSettings.vac_block_sound ? 1.0f : 0.0f);
                }
                else if (!strcmp(key, "vac_emergency"))
                {
                    g_MasterSettings.vac_emergency_disconnect = (atoi(startVal) != 0);
                    if (gEngfuncs.Cvar_SetValue)
                        gEngfuncs.Cvar_SetValue("mm_vac_emergency", g_MasterSettings.vac_emergency_disconnect ? 1.0f : 0.0f);
                }
            }
            else if (!strcmp(currentSection, "Abilities"))
            {
                if (!strcmp(key, "tp_bind_v2"))
                {
                    bFoundTpBindV2 = (atoi(startVal) != 0);
                }
                else
                {
                    for (int a = 0; a < NUM_SERVER_ABILITIES; a++)
                    {
                        char bindKeyName[64];
                        snprintf(bindKeyName, sizeof(bindKeyName), "bind_%s", g_ServerAbilities[a].id);
                        if (!strcmp(key, bindKeyName))
                        {
                            strncpy(g_ServerAbilities[a].boundKey, startVal, sizeof(g_ServerAbilities[a].boundKey) - 1);
                            g_ServerAbilities[a].boundKey[sizeof(g_ServerAbilities[a].boundKey) - 1] = '\0';
                            break;
                        }
                    }
                }
            }
            else
            {
                // Match against CVar table
                for (int c = 0; c < s_NumCVarConfigs; c++)
                {
                    if (!strcmp(currentSection, s_CVarConfigTable[c].section) && !strcmp(key, s_CVarConfigTable[c].key))
                    {
                        cvar_t* cv = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer(s_CVarConfigTable[c].cvarName) : NULL;
                        if (cv && !strcmp(s_CVarConfigTable[c].cvarName, "wm_winter_dust"))
                            cv->flags &= ~FCVAR_ARCHIVE;

                        // Repair legacy empty-string CVars that were previously saved as "0"
                        if (IsEmptyDefaultStringCVar(s_CVarConfigTable[c].cvarName) && strcmp(startVal, "0") == 0)
                            startVal[0] = '\0';

                        if (!IsStringConfigCVar(s_CVarConfigTable[c].cvarName))
                        {
                            char* endPtr = NULL;
                            float f = (float)strtod(startVal, &endPtr);
                            if (endPtr && endPtr != startVal && *endPtr == '\0')
                            {
                                if (cv) cv->value = f;
                                if (gEngfuncs.Cvar_SetValue)
                                    gEngfuncs.Cvar_SetValue(s_CVarConfigTable[c].cvarName, f);
                            }
                        }
                        if (gEngfuncs.Cvar_Set)
                        {
                            gEngfuncs.Cvar_Set(s_CVarConfigTable[c].cvarName, startVal);
                        }
                        char cmd[512];
                        snprintf(cmd, sizeof(cmd), "%s \"%s\"\n", s_CVarConfigTable[c].cvarName, startVal);
                        if (gEngfuncs.pfnClientCmd)
                            gEngfuncs.pfnClientCmd(cmd);
                        break;
                    }
                }
            }
        }
    }
    fclose(fp);

    // Sync runtime mm_lang cvar from master_menu.ini (0 = RU, 1 = EN)
    if (g_MasterSettings.language != 0 && g_MasterSettings.language != 1)
        g_MasterSettings.language = 0;
    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue("mm_lang", (float)g_MasterSettings.language);
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cvLang = gEngfuncs.pfnGetCvarPointer("mm_lang");
        if (cvLang) cvLang->value = (float)g_MasterSettings.language;
    }

    // One-time migration of legacy third-person default bind ("f3" / 86 -> "e" / 69)
    if (!bFoundTpBindV2)
    {
        s_bTpBindMigratedDirty = true;
        UnbindIfCommand("f3", "spec_tp_toggle");
        int tpVk = 69;
        if (gEngfuncs.pfnGetCvarPointer)
        {
            cvar_t* cvTp = gEngfuncs.pfnGetCvarPointer("spec_tp_key");
            if (cvTp) tpVk = (int)(cvTp->value + 0.5f);
        }

        if (stricmp(g_ServerAbilities[5].boundKey, "f3") == 0)
        {
            if (tpVk == 69 || tpVk == 86 || tpVk == 0)
            {
                strncpy(g_ServerAbilities[5].boundKey, "e", sizeof(g_ServerAbilities[5].boundKey) - 1);
                SetTPKeyCVarsSync(69);
            }
            else
            {
                char keyBuf[32] = { 0 };
                const char* gsKey = VirtualKeyToGoldSrcKey(tpVk, keyBuf, sizeof(keyBuf));
                if (gsKey && gsKey[0])
                {
                    strncpy(g_ServerAbilities[5].boundKey, gsKey, sizeof(g_ServerAbilities[5].boundKey) - 1);
                    g_ServerAbilities[5].boundKey[sizeof(g_ServerAbilities[5].boundKey) - 1] = '\0';
                }
            }
        }
        else if (g_ServerAbilities[5].boundKey[0])
        {
            int vk = GoldSrcKeyToVirtualKey(g_ServerAbilities[5].boundKey);
            if (vk > 0)
                SetTPKeyCVarsSync(vk);
        }
    }

    MasterMenu_ApplyAbilities();
    MasterMenu_ApplyInspectKey();
    MasterMenu_ApplyRightHand();
    MasterMenu_ApplyCustomFOV();
    MasterMenu_ApplyBhop();
    s_NumServerSyncedSkins = 0;
    ResetServerSyncedMatchAndBotState();
    s_bPendingServerSync = true;
}

void MasterMenu_Init(void)
{
    MasterMenu_RegisterCommands();
    MasterMenu_InitAbilities();
    MasterMenu_LoadConfig();
    MasterMenu_InitVACShield();
    Demos_Init();

    if (g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
    {
        s_pfnOrigCurWeapon = g_pMetaHookAPI->HookUserMsg("CurWeapon", __MsgFunc_CurWeapon);
    }

    if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlaySound && gEngfuncs.pEventAPI->EV_PlaySound != Hook_EV_PlaySound)
    {
        DWORD oldProt = 0;
        if (VirtualProtect(gEngfuncs.pEventAPI, sizeof(event_api_t), PAGE_EXECUTE_READWRITE, &oldProt))
        {
            s_pHookedEventAPI = gEngfuncs.pEventAPI;
            s_pfnOrig_EV_PlaySound = gEngfuncs.pEventAPI->EV_PlaySound;
            gEngfuncs.pEventAPI->EV_PlaySound = Hook_EV_PlaySound;
            VirtualProtect(gEngfuncs.pEventAPI, sizeof(event_api_t), oldProt, &oldProt);
        }
    }

    s_iPaintDebugLines = 0;
    s_LoggedDebugKeys.clear();
    PaintDebugLog("[INIT] MasterMenu_Init evHook=%d", s_pfnOrig_EV_PlaySound ? 1 : 0);

    MasterMenuGUI_Init();
}

void MasterMenu_Shutdown(void)
{
    MasterMenu_EndViewModelPaintOverride();
    if (s_pHookedEventAPI && s_pfnOrig_EV_PlaySound)
    {
        DWORD oldProt = 0;
        if (VirtualProtect(s_pHookedEventAPI, sizeof(event_api_t), PAGE_EXECUTE_READWRITE, &oldProt))
        {
            s_pHookedEventAPI->EV_PlaySound = s_pfnOrig_EV_PlaySound;
            VirtualProtect(s_pHookedEventAPI, sizeof(event_api_t), oldProt, &oldProt);
        }
        s_pHookedEventAPI = NULL;
        s_pfnOrig_EV_PlaySound = NULL;
    }
    MasterMenu_UpdateMenuOpenCVar(false);
    if (s_bConfigDirty && s_bPostConfigSynced)
    {
        MasterMenu_SaveConfig();
        s_bConfigDirty = false;
    }
    Demos_Shutdown();
    MasterMenu_ShutdownVACShield();
    MasterMenuGUI_Shutdown();
}

void MasterMenu_Toggle(void)
{
    DWORD dwNow = GetTickCount();
    if (dwNow - s_dwLastToggleTime < MASTER_MENU_DEBOUNCE_MS)
        return;
    s_dwLastToggleTime = dwNow;

    if (s_bMenuOpen)
        MasterMenu_Close();
    else
        MasterMenu_Open();
}

void MasterMenu_Open(void)
{
    if (s_bMenuOpen)
        return;

    // Release any active game movement / attack buttons and dismiss console / pause menu
    MasterMenu_ResetDDRun();
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; -speed; -duck; -jump; -use; -reload; hideconsole; cancelselect; -commandmenu\n");
    }

    s_bMenuOpen = true;
    s_dwLastToggleTime = GetTickCount();
    MasterMenu_UpdateMenuOpenCVar(false);

    // Release engine mouse capture
    if (gEngfuncs.pfnSetMouseEnable)
    {
        gEngfuncs.pfnSetMouseEnable(1);
    }
    ClipCursor(NULL);

    MasterMenuGUI_OnOpen();

    if (gEngfuncs.Con_Printf)
    {
        gEngfuncs.Con_Printf("[MasterMenu] CS2 Luxury Master Menu opened (press 'L' or type 'master_menu' to close).\n");
    }
}

void MasterMenu_Close(void)
{
    if (!s_bMenuOpen)
        return;

    s_bMenuOpen = false;
    s_dwLastToggleTime = GetTickCount();
    MasterMenu_UpdateMenuOpenCVar(false);

    // Re-enable engine mouse control
    if (gEngfuncs.pfnSetMouseEnable)
    {
        gEngfuncs.pfnSetMouseEnable(0);
    }

    MasterMenuGUI_OnClose();
    MasterMenu_SaveConfig();

    // Unlatch movement commands to ensure no stuck inputs
    if (gEngfuncs.pfnClientCmd)
    {
        gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft; -speed; -duck; -jump; -use; -reload;\n");
    }

    if (gEngfuncs.Con_Printf)
    {
        gEngfuncs.Con_Printf("[MasterMenu] Menu closed. All settings saved to master_menu.ini.\n");
    }
}

bool MasterMenu_IsOpen(void)
{
    return s_bMenuOpen;
}

static unsigned char* s_pClientIsKnifeByte = NULL;
static bool           s_bDemoKnifeByteScanned = false;
static bool           s_bDemoKnifeFixActive = false;
static unsigned char  s_uDemoKnifeByteSaved = 0;

static unsigned char* ScanClientIsKnifeByte(HMODULE hMod)
{
    if (!hMod) return NULL;
    unsigned char* base = (unsigned char*)hMod;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return NULL;

    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    unsigned char* textStart = NULL;
    DWORD textSize = 0;
    unsigned char* dataStart = NULL;
    DWORD dataSize = 0;

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        char nm[9] = { 0 };
        memcpy(nm, sec[i].Name, 8);
        if (!strcmp(nm, ".text"))
        {
            textStart = base + sec[i].VirtualAddress;
            textSize = sec[i].Misc.VirtualSize;
        }
        else if (!strcmp(nm, ".data") || (sec[i].Characteristics & IMAGE_SCN_MEM_WRITE))
        {
            if (!strcmp(nm, ".data"))
            {
                dataStart = base + sec[i].VirtualAddress;
                dataSize = sec[i].Misc.VirtualSize;
            }
        }
    }
    if (!textStart || textSize < 32 || !dataStart || dataSize < 16)
        return NULL;

    // Exact unique pattern in client_orig.dll CStudioModelRenderer::StudioDrawModel:
    //   80 3D <VA of g_bWeaponIsKnife> 01   cmp byte [g_bWeaponIsKnife], 1
    //   75 ??                               jne ...
    //   3C 01                               cmp al, 1
    //   75 ??                               jne ...
    //   84 C8                               test al, cl
    //   74 ??                               je ...
    //   8B 15 ?? ?? ?? ??                   mov edx, [cl_righthand]
    for (DWORD i = 0; i + 20 <= textSize; i++)
    {
        const unsigned char* p = textStart + i;
        if (p[0] == 0x80 && p[1] == 0x3D &&
            p[6] == 0x01 && p[7] == 0x75 &&
            p[9] == 0x3C && p[10] == 0x01 &&
            p[11] == 0x75 &&
            p[13] == 0x84 && p[14] == 0xC8 &&
            p[15] == 0x74 &&
            p[17] == 0x8B && p[18] == 0x15)
        {
            uintptr_t va = 0;
            memcpy(&va, p + 2, sizeof(va));
            unsigned char* cand = (unsigned char*)va;
            if (cand >= dataStart && cand < dataStart + dataSize)
                return cand;
        }
    }
    return NULL;
}

bool MasterMenu_BeginDemoHandednessFix(struct cl_entity_s* entity)
{
    if (s_bDemoKnifeFixActive || !Demos_IsPlayingback())
        return false;
    if (!entity || !entity->model || !entity->model->name || !entity->model->name[0])
        return false;

    cl_entity_t* pViewEnt = (g_pEngineStudio && g_pEngineStudio->GetViewEntity) ? g_pEngineStudio->GetViewEntity() : NULL;
    cl_entity_t* pViewMdl = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
    bool isVm = ((pViewEnt && entity == pViewEnt) || (pViewMdl && entity == pViewMdl));
    if (!isVm)
        return false;

    if (!s_bDemoKnifeByteScanned)
    {
        s_bDemoKnifeByteScanned = true;
        HMODULE hCli = GetModuleHandleA("client_orig.dll");
        if (!hCli) hCli = GetModuleHandleA("client.dll");
        s_pClientIsKnifeByte = ScanClientIsKnifeByte(hCli);
        if (gEngfuncs.Con_Printf)
        {
            if (s_pClientIsKnifeByte)
                gEngfuncs.Con_Printf("[MasterMenu] Demo viewmodel handedness fix active (%p).\n", s_pClientIsKnifeByte);
            else
                gEngfuncs.Con_Printf("[MasterMenu] Demo viewmodel handedness pattern not found.\n");
        }
    }
    if (!s_pClientIsKnifeByte)
        return false;

    // CS 1.6 client_orig.dll inverts cl_righthand inside StudioDrawModel when g_bWeaponIsKnife == 1,
    // because v_knife.mdl is compiled right-handed while gun viewmodels are compiled left-handed.
    // During playdemo, HUD_WeaponsPostThink doesn't reliably update g_bWeaponIsKnife, leaving it stuck.
    bool isKnife = PathContainsICase(entity->model->name, "v_knife");
    s_uDemoKnifeByteSaved = *s_pClientIsKnifeByte;
    *s_pClientIsKnifeByte = isKnife ? 1 : 0;
    s_bDemoKnifeFixActive = true;
    return true;
}

void MasterMenu_EndDemoHandednessFix(void)
{
    if (s_bDemoKnifeFixActive && s_pClientIsKnifeByte)
        *s_pClientIsKnifeByte = s_uDemoKnifeByteSaved;
    s_bDemoKnifeFixActive = false;
}

int MasterMenu_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
    if (s_bMenuOpen)
    {
        ImGuiContext* ctx = ImGui::GetCurrentContext();
        if (ctx)
        {
            ImGuiIO& io = ImGui::GetIO();
            if (io.WantTextInput)
            {
                // In text input mode: ESC cancels input field focus instead of closing menu
                if (keynum == 27) // K_ESCAPE
                {
                    if (down)
                    {
                        ImGui::ClearActiveID();
                    }
                    return 1;
                }
                // Intercept key from game engine while typing so bindings don't fire
                return 1;
            }
        }
    }

    bool match = false;
    int boundKey = g_MasterSettings.menu_key;

    if (boundKey == 'l' || boundKey == 'L' || boundKey == 0x4C)
    {
        if (keynum == 'l' || keynum == 'L' || keynum == 0x4C)
            match = true;
    }
    else if (keynum == boundKey)
    {
        match = true;
    }
    else if (boundKey >= 'A' && boundKey <= 'Z' && keynum == (boundKey + 32))
    {
        match = true;
    }
    else if (boundKey >= 'a' && boundKey <= 'z' && keynum == (boundKey - 32))
    {
        match = true;
    }

    if (match)
    {
        if (down)
            MasterMenu_Toggle();
        return 1;
    }

    if (s_bMenuOpen)
    {
        // 27 = K_ESCAPE -> Close menu
        if (keynum == 27)
        {
            if (down)
                MasterMenu_Close();
            return 1;
        }
        return 1; // Intercept other game hotkeys while menu is open
    }

    if (!s_bMenuOpen)
    {
        cvar_t* cvDD = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("spec_ddrun") : NULL;
        cvar_t* cvHybrid = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_ddrun_hybrid") : NULL;
        cvar_t* cvDDKey = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("mm_ddrun_key") : NULL;
        bool bDDOn = (cvDD && cvDD->value != 0.0f);
        bool bHybrid = (cvHybrid == NULL || cvHybrid->value != 0.0f);

        char keyBuf[32];
        const char* keyName = GoldSrcKeyToName(keynum, keyBuf, sizeof(keyBuf));
        bool isRmb = (keyName && !stricmp(keyName, "mouse2"));
        bool isBoundKey = (keyName && cvDDKey && cvDDKey->string && cvDDKey->string[0] && !stricmp(keyName, cvDDKey->string));

        if (!down)
        {
            // Always release & consume matching key-up for any key-down we swallowed (prevents orphan -attack2 / -duck)
            if (isRmb && (s_bDDRunRmbDown || s_bDDRunRmbSwallowed))
            {
                bool eat = s_bDDRunRmbSwallowed;
                s_bDDRunRmbDown = false;
                s_bDDRunRmbSwallowed = false;
                if (eat)
                    return 1;
            }
            if (isBoundKey && (s_bDDRunKeyDown || s_bDDRunKeySwallowed))
            {
                bool eat = s_bDDRunKeySwallowed;
                s_bDDRunKeyDown = false;
                s_bDDRunKeySwallowed = false;
                if (eat)
                    return 1;
            }
            if (!bDDOn)
            {
                s_bDDRunKeyDown = false;
                s_bDDRunKeySwallowed = false;
                s_bDDRunRmbDown = false;
                s_bDDRunRmbSwallowed = false;
            }
        }
        else if (bDDOn && keyName)
        {
            bool hasAlt = WeaponHasAltFire(GetDDRunActiveWeaponId());
            if (bHybrid)
            {
                if (!hasAlt && isRmb)
                {
                    s_bDDRunRmbDown = true;
                    s_bDDRunRmbSwallowed = true;
                    return 1; // swallow RMB on weapons without +attack2
                }
                if (hasAlt && isBoundKey && !isRmb)
                {
                    s_bDDRunKeyDown = true;
                    s_bDDRunKeySwallowed = true;
                    return 1; // swallow fallback key (e.g. MOUSE5) on AWP/Scout/Knife
                }
            }
            else if (isBoundKey)
            {
                s_bDDRunKeyDown = true;
                s_bDDRunKeySwallowed = true;
                return 1; // swallow bound key across all weapons
            }
        }
    }

    if (!s_bMenuOpen && down)
    {
        if (pszCurrentBinding && (!strcmp(pszCurrentBinding, "lookat") || !strcmp(pszCurrentBinding, "+lookat")))
        {
            MasterMenu_TriggerInspect();
            return 1;
        }

        if (g_MasterSettings.inspect_key[0])
        {
            char keyBuf[32];
            const char* keyName = GoldSrcKeyToName(keynum, keyBuf, sizeof(keyBuf));
            if (keyName && !stricmp(keyName, g_MasterSettings.inspect_key))
            {
                MasterMenu_TriggerInspect();
                return 1;
            }
        }

        if (Demos_IsPlayingback())
        {
            char keyBuf[32];
            const char* keyName = GoldSrcKeyToName(keynum, keyBuf, sizeof(keyBuf));
            if (keyName && Demos_MatchesKeyName("mm_demo_ctrl_key", keyName))
            {
                Demos_ToggleControlPanel();
                return 1;
            }
            if (keyName && Demos_MatchesKeyName("mm_demo_hide_hud_key", keyName))
            {
                Demos_ToggleHudHidden();
                return 1;
            }
            if (Demos_IsControlPanelOpen())
            {
                if (keynum == 27) // K_ESCAPE closes demo controls first
                {
                    Demos_SetControlPanelOpen(false);
                    return 1;
                }
                if (keynum == 32) // K_SPACE toggles pause
                {
                    Demos_TogglePause();
                    return 1;
                }
                return 1;
            }
        }

        if (Demos_IsRecording() && gEngfuncs.pfnGetCvarPointer)
        {
            cvar_t* cvMark = gEngfuncs.pfnGetCvarPointer("mm_demo_mark_key");
            if (cvMark && cvMark->string && cvMark->string[0])
            {
                char keyBuf[32];
                const char* keyName = GoldSrcKeyToName(keynum, keyBuf, sizeof(keyBuf));
                if (keyName && !stricmp(keyName, cvMark->string))
                {
                    Demos_AddBookmark("");
                    return 1;
                }
            }
        }
    }

    return 0;
}
