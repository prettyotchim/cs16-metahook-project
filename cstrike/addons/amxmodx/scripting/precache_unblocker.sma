#include <amxmodx>
#include <cstrike>
#include <fakemeta>

#define PLUGIN  "Precache Unblocker"
#define VERSION "1.0"
#define AUTHOR  "MetaHook Project"

new Trie:g_triePrecached;
new Array:g_aPrecachedList;
new g_iBlockedCount;
new bool:g_bTrackPrecache;
new g_iForwardSpawn;

public plugin_precache()
{
    g_triePrecached = TrieCreate();
    g_aPrecachedList = ArrayCreate(128);
    g_iBlockedCount = 0;
    g_bTrackPrecache = true;

    // Keep FM_PrecacheModel active for the entire map because ReGameDLL's weapon
    // Spawn()/Precache() functions call PRECACHE_MODEL("models/shield/...") when
    // giving knives, pistols, or grenades to players/bots.
    register_forward(FM_PrecacheModel, "fw_PrecacheModel_Pre");
    g_iForwardSpawn = register_forward(FM_Spawn, "fw_Spawn_Pre");
}

public plugin_init()
{
    register_plugin(PLUGIN, VERSION, AUTHOR);

    // Never allow buying tactical shield because its models are unprecached.
    register_clcmd("shield", "Cmd_BlockShield");
    register_srvcmd("amx_precache_list", "Cmd_PrecacheList");
}

public plugin_cfg()
{
    g_bTrackPrecache = false;

    if (g_iForwardSpawn)
    {
        unregister_forward(FM_Spawn, g_iForwardSpawn);
        g_iForwardSpawn = 0;
    }

    // Apply after yapb.cfg finishes executing on map load.
    set_task(2.0, "Task_RestrictShield");

    server_print("[PrecacheUnblocker] pfnPrecacheModel unique=%d, blocked=%d",
        g_aPrecachedList ? ArraySize(g_aPrecachedList) : 0, g_iBlockedCount);
}

public Task_RestrictShield()
{
    if (!cvar_exists("yb_restricted_weapons"))
        return;

    new szRestrict[128];
    get_cvar_string("yb_restricted_weapons", szRestrict, charsmax(szRestrict));
    if (containi(szRestrict, "shield") == -1)
    {
        if (szRestrict[0])
            format(szRestrict, charsmax(szRestrict), "%s;shield", szRestrict);
        else
            copy(szRestrict, charsmax(szRestrict), "shield");
        set_cvar_string("yb_restricted_weapons", szRestrict);
    }
}

public plugin_end()
{
    if (g_triePrecached != Invalid_Trie)
    {
        TrieDestroy(g_triePrecached);
        g_triePrecached = Invalid_Trie;
    }
    if (g_aPrecachedList != Invalid_Array)
    {
        ArrayDestroy(g_aPrecachedList);
        g_aPrecachedList = Invalid_Array;
    }
}

stock bool:ShouldUnprecacheModel(const szModel[])
{
    if (containi(szModel, "shield") == -1)
        return false;

    // Normalize backslashes for comparison
    new szNorm[128];
    copy(szNorm, charsmax(szNorm), szModel);
    strtolower(szNorm);
    replace_all(szNorm, charsmax(szNorm), "\", "/");

    // Tactical shield is unused across all server modes (saves 20 model precache slots).
    if (contain(szNorm, "models/shield/") == 0
        || equal(szNorm, "models/p_shield.mdl")
        || equal(szNorm, "models/w_shield.mdl"))
    {
        return true;
    }

    return false;
}

public fw_PrecacheModel_Pre(const szModel[])
{
    if (!szModel[0])
        return FMRES_IGNORED;

    if (ShouldUnprecacheModel(szModel))
    {
        if (g_bTrackPrecache)
            g_iBlockedCount++;
        forward_return(FMV_CELL, 0);
        return FMRES_SUPERCEDE;
    }

    if (!g_bTrackPrecache)
        return FMRES_IGNORED;

    new szKey[128];
    copy(szKey, charsmax(szKey), szModel);
    strtolower(szKey);
    replace_all(szKey, charsmax(szKey), "\", "/");

    if (g_triePrecached != Invalid_Trie && !TrieKeyExists(g_triePrecached, szKey))
    {
        TrieSetCell(g_triePrecached, szKey, 1);
        if (g_aPrecachedList != Invalid_Array)
            ArrayPushString(g_aPrecachedList, szKey);
    }

    return FMRES_IGNORED;
}

public fw_Spawn_Pre(ent)
{
    if (!pev_valid(ent))
        return FMRES_IGNORED;

    new szClass[32];
    pev(ent, pev_classname, szClass, charsmax(szClass));
    if (equal(szClass, "weapon_shield"))
    {
        set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
        return FMRES_SUPERCEDE;
    }

    return FMRES_IGNORED;
}

public Cmd_BlockShield(id)
{
    return PLUGIN_HANDLED;
}

public CS_OnBuyAttempt(id, item)
{
    if (item == CSI_SHIELD || item == CSI_SHIELDGUN)
        return PLUGIN_HANDLED;

    return PLUGIN_CONTINUE;
}

public Cmd_PrecacheList()
{
    if (g_aPrecachedList == Invalid_Array)
        return PLUGIN_HANDLED;

    new count = ArraySize(g_aPrecachedList);
    new szItem[128];
    server_print("[PrecacheUnblocker] === Unique pfnPrecacheModel entries: %d (blocked: %d) ===", count, g_iBlockedCount);
    for (new i = 0; i < count; i++)
    {
        ArrayGetString(g_aPrecachedList, i, szItem, charsmax(szItem));
        server_print("  [%03d] %s", i + 1, szItem);
    }
    return PLUGIN_HANDLED;
}
