#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include <com_model.h>
#include <r_studioint.h>
#include <ref_params.h>
#include <string.h>
#include "plugins.h"
#include "world_mod.h"
#include "world_shader.h"
#include "world_studio.h"
#include "world_water.h"
#include "world_postfx.h"
#include "world_dust.h"
#include "world_weather.h"
#include "world_headshot.h"

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t gEngfuncs = { 0 };
mh_interface_t* g_pInterface = NULL;
metahook_api_t* g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;

static r_studio_interface_t g_StudioInterfaceHook = { 0 };
static int (*g_pfnStudioDrawModel)(int flags) = NULL;
static int (*g_pfnStudioDrawPlayer)(int flags, struct entity_state_s *pplayer) = NULL;
static struct entity_state_s *s_pCurPlayerState = NULL;
static pfnUserMsgHook g_pfnOrigDeathMsg = NULL;
static pfnUserMsgHook g_pfnOrigResetHUD = NULL;

static int __MsgFunc_ResetHUD(const char *pszName, int iSize, void *pbuf)
{
    WorldHeadshot_OnResetHUD();
    if (g_pfnOrigResetHUD)
        return g_pfnOrigResetHUD(pszName, iSize, pbuf);
    return 0;
}

static int __MsgFunc_DeathMsg(const char *pszName, int iSize, void *pbuf)
{
    if (pbuf && iSize >= 3)
    {
        const unsigned char *data = (const unsigned char *)pbuf;
        int killer = (int)data[0];
        int victim = (int)data[1];
        int headshot = (int)data[2];
        WorldHeadshot_OnDeathMsg(killer, victim, headshot);
    }
    if (g_pfnOrigDeathMsg)
        return g_pfnOrigDeathMsg(pszName, iSize, pbuf);
    return 0;
}

static void HUD_DirectorMessage(int iSize, void *pbuf)
{
    WorldHeadshot_DirectorMessage(iSize, pbuf);
    if (gExportfuncs.HUD_DirectorMessage)
        gExportfuncs.HUD_DirectorMessage(iSize, pbuf);
}

static void Cmd_OpenMasterMenu(void)
{
    if (gEngfuncs.pfnClientCmd)
        gEngfuncs.pfnClientCmd("master_menu\n");
}

static void Cmd_MenuReleaseNoop(void)
{
}

static int Hook_StudioDrawModel(int flags)
{
    return WorldStudio_OnStudioDrawModel(flags, g_pfnStudioDrawModel);
}

static int CallOrigStudioDrawPlayer(int flags)
{
    if (g_pfnStudioDrawPlayer)
        return g_pfnStudioDrawPlayer(flags, s_pCurPlayerState);
    return 0;
}

static int Hook_StudioDrawPlayer(int flags, struct entity_state_s *pplayer)
{
    struct entity_state_s *prevPlayer = s_pCurPlayerState;
    s_pCurPlayerState = pplayer;
    int res = WorldStudio_OnStudioDrawPlayer(flags, CallOrigStudioDrawPlayer);
    s_pCurPlayerState = prevPlayer;
    return res;
}

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave)
{
    g_pInterface = pInterface;
    g_pMetaHookAPI = pAPI;
    g_pMetaSave = pSave;
    WorldMod_InitDefaults();
}

void IPluginsV4::Shutdown(void)
{
    WorldStudio_Shutdown();
    WorldWater_Shutdown();
    WorldPostFX_Shutdown();
    WorldWeather_Shutdown();
    WorldHeadshot_Shutdown();
    WorldShader_Shutdown();
}

void IPluginsV4::LoadEngine(cl_enginefunc_t *pEngfuncs)
{
    memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));
    WorldShader_InstallHooks(g_pMetaHookAPI);
    WorldStudio_InstallHooks(g_pMetaHookAPI);
    WorldWater_InstallHooks(g_pMetaHookAPI);
}

void IPluginsV4::LoadClient(cl_exportfuncs_t *pExportFunc)
{
    memcpy(&gExportfuncs, pExportFunc, sizeof(gExportfuncs));

    pExportFunc->HUD_Init = HUD_Init;
    pExportFunc->HUD_VidInit = HUD_VidInit;
    pExportFunc->HUD_Redraw = HUD_Redraw;
    pExportFunc->HUD_UpdateClientData = HUD_UpdateClientData;
    pExportFunc->HUD_Reset = HUD_Reset;
    pExportFunc->HUD_Key_Event = HUD_Key_Event;
    pExportFunc->IN_MouseEvent = HUD_IN_MouseEvent;
    pExportFunc->IN_Accumulate = HUD_IN_Accumulate;
    pExportFunc->CL_CreateMove = HUD_CL_CreateMove;
    pExportFunc->V_CalcRefdef = HUD_V_CalcRefdef;
    pExportFunc->HUD_DrawTransparentTriangles = HUD_DrawTransparentTriangles;
    pExportFunc->HUD_GetStudioModelInterface = HUD_GetStudioModelInterface;
    pExportFunc->HUD_DirectorMessage = HUD_DirectorMessage;
}

void IPluginsV4::ExitGame(int iResult)
{
    (void)iResult;
}

const char *IPluginsV4::GetVersion(void)
{
    return "2.2.0 [HL25 WorldMod + Studio + Water + PostFX] [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

// HUD Callbacks
void HUD_Init(void)
{
    if (gExportfuncs.HUD_Init)
        gExportfuncs.HUD_Init();

    WorldShader_InstallHooks(g_pMetaHookAPI);
    WorldStudio_InstallHooks(g_pMetaHookAPI);
    WorldWater_InstallHooks(g_pMetaHookAPI);

    if (gEngfuncs.pfnAddCommand)
    {
        gEngfuncs.pfnAddCommand("world_menu", Cmd_OpenMasterMenu);
        gEngfuncs.pfnAddCommand("+world_menu", Cmd_OpenMasterMenu);
        gEngfuncs.pfnAddCommand("-world_menu", Cmd_MenuReleaseNoop);
        gEngfuncs.pfnAddCommand("wm_menu", Cmd_OpenMasterMenu);
        gEngfuncs.pfnAddCommand("+wm_menu", Cmd_OpenMasterMenu);
        gEngfuncs.pfnAddCommand("-wm_menu", Cmd_MenuReleaseNoop);
    }

    WorldStudio_Init();
    WorldWater_Init();
    WorldPostFX_Init();
    WorldDust_Init();
    WorldWeather_Init();
    WorldHeadshot_Init();

    if (!g_pfnOrigDeathMsg && g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
    {
        g_pfnOrigDeathMsg = g_pMetaHookAPI->HookUserMsg("DeathMsg", __MsgFunc_DeathMsg);
    }
    if (!g_pfnOrigResetHUD && g_pMetaHookAPI && g_pMetaHookAPI->HookUserMsg)
    {
        g_pfnOrigResetHUD = g_pMetaHookAPI->HookUserMsg("ResetHUD", __MsgFunc_ResetHUD);
    }
}

int HUD_VidInit(void)
{
    int result = 1;
    if (gExportfuncs.HUD_VidInit)
        result = gExportfuncs.HUD_VidInit();

    WorldShader_ResetLastStand();
    WorldShader_VidInit();
    WorldStudio_VidInit();
    WorldWater_VidInit();
    WorldPostFX_VidInit();
    WorldDust_VidInit();
    WorldWeather_VidInit();
    WorldHeadshot_VidInit();
    return result;
}

int HUD_Redraw(float time, int intermission)
{
    // Check and apply winter dust toggle if changed
    WorldDust_Frame();

    // Safety check: ensure Scene FBO is presented to FBO 0 before HUD is drawn
    if (WorldShader_IsSceneActive())
    {
        SCREENINFO scrinfo;
        memset(&scrinfo, 0, sizeof(scrinfo));
        scrinfo.iSize = sizeof(scrinfo);
        if (gEngfuncs.pfnGetScreenInfo)
            gEngfuncs.pfnGetScreenInfo(&scrinfo);

        if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
        {
            WorldShader_ExecutePostProcess(scrinfo.iWidth, scrinfo.iHeight);
        }
    }

    int result = 1;
    if (gExportfuncs.HUD_Redraw)
        result = gExportfuncs.HUD_Redraw(time, intermission);

    if (!intermission)
    {
        SCREENINFO scrinfo;
        memset(&scrinfo, 0, sizeof(scrinfo));
        scrinfo.iSize = sizeof(scrinfo);
        if (gEngfuncs.pfnGetScreenInfo)
            gEngfuncs.pfnGetScreenInfo(&scrinfo);
        if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
            WorldHeadshot_Render2D(scrinfo.iWidth, scrinfo.iHeight);
    }

    return result;
}

int HUD_UpdateClientData(struct client_data_s *cdata, float flTime)
{
    if (gExportfuncs.HUD_UpdateClientData)
        return gExportfuncs.HUD_UpdateClientData(cdata, flTime);
    return 1;
}

void HUD_Reset(void)
{
    if (gExportfuncs.HUD_Reset)
        gExportfuncs.HUD_Reset();
    WorldShader_ResetLastStand();
    WorldHeadshot_Reset();
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
    if (gExportfuncs.HUD_Key_Event)
        return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

    return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
    if (gExportfuncs.IN_MouseEvent)
        gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
    if (gExportfuncs.IN_Accumulate)
        gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    if (gExportfuncs.CL_CreateMove)
        gExportfuncs.CL_CreateMove(frametime, cmd, active);
}

static bool s_bIsSpectatorOrDead = false;

void HUD_V_CalcRefdef(struct ref_params_s *pparams)
{
    if (gExportfuncs.V_CalcRefdef)
        gExportfuncs.V_CalcRefdef(pparams);

    if (pparams)
    {
        s_bIsSpectatorOrDead = (pparams->spectator != 0 || pparams->health <= 0 || pparams->intermission != 0);
        WorldShader_SetCameraPos(pparams->vieworg[0], pparams->vieworg[1], pparams->vieworg[2]);
        WorldShader_UpdateMotionBlur(pparams);
        if (pparams->nextView == 0)
        {
            WorldShader_UpdateLastStand(pparams);
            WorldHeadshot_Update(pparams);
            WorldHeadshot_ApplyCameraPunch(pparams);
        }
    }
    else
    {
        WorldShader_UpdateLastStand(NULL);
        WorldHeadshot_Update(NULL);
    }

    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    if (gEngfuncs.pfnGetScreenInfo)
        gEngfuncs.pfnGetScreenInfo(&scrinfo);

    if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
    {
        float curTime = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0f;
        WorldWater_UpdateRipples(curTime);
        WorldShader_BeginScene(scrinfo.iWidth, scrinfo.iHeight, pparams);
        if (pparams && pparams->nextView == 0)
        {
            const char* lvl = gEngfuncs.pfnGetLevelName ? gEngfuncs.pfnGetLevelName() : "";
            bool isInGame = (lvl && lvl[0] != '\0');
            WorldWeather_Update(curTime, pparams->vieworg, pparams->viewangles, isInGame);
        }
    }
}

void HUD_DrawTransparentTriangles(void)
{
    // Capture clean 3D scene camera matrices right before transparent triangles are drawn
    WorldShader_CaptureCameraMatrices();

    // Allow GoldSrc and other client plugins to render transparent 3D geometry
    // directly into g_uiSceneFBO with full depth test against g_uiSceneDepthTex
    if (gExportfuncs.HUD_DrawTransparentTriangles)
        gExportfuncs.HUD_DrawTransparentTriangles();

    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    if (gEngfuncs.pfnGetScreenInfo)
        gEngfuncs.pfnGetScreenInfo(&scrinfo);

    if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
    {
        int sceneW = scrinfo.iWidth;
        int sceneH = scrinfo.iHeight;
        if (WorldShader_IsSceneActive() && WorldShader_GetSceneWidth() > 0 && WorldShader_GetSceneHeight() > 0)
        {
            sceneW = WorldShader_GetSceneWidth();
            sceneH = WorldShader_GetSceneHeight();
        }

        // Render Atmospheric GPU Particles directly into Scene FBO before Motion Blur and ViewModel
        if (g_Settings.master_enable && g_Settings.particle_enable)
        {
            WorldShader_RenderParticles(sceneW, sceneH);
        }

        // Render CS2 Headshot 3D Sparks, Helmet Shards, Blood Mist & Shock Ring
        // inside Scene FBO so HDR Bloom illuminates sparks and walls occlude cleanly.
        WorldHeadshot_Render3D();

        // Execute Zero-Copy Motion Blur on 3D scene BEFORE R_DrawViewModel() renders the weapon!
        // Hands and gun remain 100% razor-sharp with ZERO blur and ZERO depth-rejection halos.
        WorldShader_ExecuteMotionBlur(sceneW, sceneH);
    }

    // In spectator mode / death camera (e.g. CSDM free look / respawn countdown):
    // There is no viewmodel, and CSDM/GoldSrc frequently skips HUD_Redraw or hides HUD.
    // Presenting immediately ensures continuous smooth 100 FPS with ZERO screen freeze!
    if (s_bIsSpectatorOrDead && WorldShader_IsSceneActive())
    {
        WorldShader_EnsurePresented();
    }
}

int HUD_GetStudioModelInterface(int version, struct r_studio_interface_s **ppinterface, struct engine_studio_api_s *pstudio)
{
    if (pstudio)
    {
        WorldStudio_SetEngineStudio(pstudio);
    }

    int result = 0;
    if (gExportfuncs.HUD_GetStudioModelInterface)
        result = gExportfuncs.HUD_GetStudioModelInterface(version, ppinterface, pstudio);

    if (ppinterface && *ppinterface)
    {
        memcpy(&g_StudioInterfaceHook, *ppinterface, sizeof(r_studio_interface_t));
        g_pfnStudioDrawModel = g_StudioInterfaceHook.StudioDrawModel;
        g_pfnStudioDrawPlayer = g_StudioInterfaceHook.StudioDrawPlayer;

        if (g_pfnStudioDrawModel)
            g_StudioInterfaceHook.StudioDrawModel = Hook_StudioDrawModel;
        if (g_pfnStudioDrawPlayer)
            g_StudioInterfaceHook.StudioDrawPlayer = Hook_StudioDrawPlayer;

        *ppinterface = &g_StudioInterfaceHook;
    }

    return result;
}
