#include <metahook.h>
#include <entity_state.h>
#include <usercmd.h>
#include <com_model.h>
#include <r_studioint.h>
#include "plugins.h"
#include "world_mod.h"
#include "world_shader.h"
#include "world_mod_gui.h"
#include "world_dust.h"

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t gEngfuncs = { 0 };
mh_interface_t* g_pInterface = NULL;
metahook_api_t* g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;

static r_studio_interface_t g_StudioInterfaceHook = { 0 };
static int (*g_pfnStudioDrawModel)(int flags) = NULL;
static engine_studio_api_t* g_pEngineStudio = NULL;

static bool ShouldApplyChromeToCurrentEntity(void)
{
    if (!g_Settings.master_enable || !g_Settings.props_chrome_enable)
        return false;

    cl_entity_t *pCurEnt = (g_pEngineStudio && g_pEngineStudio->GetCurrentEntity) ? g_pEngineStudio->GetCurrentEntity() : NULL;
    if (!pCurEnt)
        return g_Settings.chrome_apply_props;

    cl_entity_t *pViewModel = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
    if (pCurEnt == pViewModel)
        return g_Settings.chrome_apply_viewmodel;

    if (pCurEnt->model && pCurEnt->model->name)
    {
        const char *name = pCurEnt->model->name;
        // Viewmodel weapon in first-person
        if (strstr(name, "/v_") || strstr(name, "\\v_") || !strncmp(name, "v_", 2))
            return g_Settings.chrome_apply_viewmodel;

        // Player models
        if (pCurEnt->player || strstr(name, "models/player") || strstr(name, "player.mdl"))
            return g_Settings.chrome_apply_players;

        // Dropped / carried weapons
        if (strstr(name, "/p_") || strstr(name, "\\p_") || strstr(name, "/w_") || strstr(name, "\\w_"))
            return g_Settings.chrome_apply_weapons;
    }
    else
    {
        if (pCurEnt->player)
            return g_Settings.chrome_apply_players;
    }

    // World props: crates, barrels, doors, map props
    return g_Settings.chrome_apply_props;
}

static int Hook_StudioDrawModel(int flags)
{
    bool applyChrome = ShouldApplyChromeToCurrentEntity();
    if (applyChrome)
        WorldShader_BeginStudioProp(flags);

    int res = 0;
    if (g_pfnStudioDrawModel)
        res = g_pfnStudioDrawModel(flags);

    if (applyChrome)
        WorldShader_EndStudioProp(flags);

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
    WorldModGUI_Shutdown();
    WorldShader_Shutdown();
}

void IPluginsV4::LoadEngine(cl_enginefunc_t *pEngfuncs)
{
    memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));
    WorldShader_InstallHooks(g_pMetaHookAPI);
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
}

void IPluginsV4::ExitGame(int iResult)
{
}

const char *IPluginsV4::GetVersion(void)
{
    return "2.2.0 [Zero-Copy Scene FBO Architecture - 100 FPS on 3K] [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);


// HUD Callbacks
void HUD_Init(void)
{
    if (gExportfuncs.HUD_Init)
        gExportfuncs.HUD_Init();

    WorldShader_InstallHooks(g_pMetaHookAPI);
    WorldModGUI_Init();
    WorldDust_Init();
}

int HUD_VidInit(void)
{
    int result = 1;
    if (gExportfuncs.HUD_VidInit)
        result = gExportfuncs.HUD_VidInit();

    WorldShader_VidInit();
    WorldModGUI_VidInit();
    WorldDust_VidInit();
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

    // Render ImGui GUI window on top of game screen
    WorldModGUI_Render(time);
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
    WorldModGUI_Close();
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
    int handled = WorldModGUI_KeyEvent(down, keynum, pszCurrentBinding);
    if (handled)
        return 0;

    if (gExportfuncs.HUD_Key_Event)
        return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

    return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
    if (WorldModGUI_IsOpen())
    {
        WorldModGUI_MouseEvent(mstate);
        return;
    }

    if (gExportfuncs.IN_MouseEvent)
        gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
    if (WorldModGUI_IsOpen())
    {
        WorldModGUI_Accumulate();
        return;
    }

    if (gExportfuncs.IN_Accumulate)
        gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    if (WorldModGUI_IsOpen())
    {
        WorldModGUI_CreateMove(frametime, cmd, active);
        return;
    }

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
    }

    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    if (gEngfuncs.pfnGetScreenInfo)
        gEngfuncs.pfnGetScreenInfo(&scrinfo);

    if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
    {
        WorldShader_BeginScene(scrinfo.iWidth, scrinfo.iHeight, pparams);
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
        // Render Atmospheric GPU Particles directly into Scene FBO before Motion Blur and ViewModel
        if (g_Settings.master_enable && g_Settings.particle_enable)
        {
            WorldShader_RenderParticles(scrinfo.iWidth, scrinfo.iHeight);
        }

        // Execute Zero-Copy Motion Blur on 3D scene BEFORE R_DrawViewModel() renders the weapon!
        // Hands and gun remain 100% razor-sharp with ZERO blur and ZERO depth-rejection halos.
        WorldShader_ExecuteMotionBlur(scrinfo.iWidth, scrinfo.iHeight);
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
        g_pEngineStudio = pstudio;
    }

    int result = 0;
    if (gExportfuncs.HUD_GetStudioModelInterface)
        result = gExportfuncs.HUD_GetStudioModelInterface(version, ppinterface, pstudio);

    if (ppinterface && *ppinterface)
    {
        memcpy(&g_StudioInterfaceHook, *ppinterface, sizeof(r_studio_interface_t));
        g_pfnStudioDrawModel = g_StudioInterfaceHook.StudioDrawModel;
        if (g_pfnStudioDrawModel)
        {
            g_StudioInterfaceHook.StudioDrawModel = Hook_StudioDrawModel;
        }
        *ppinterface = &g_StudioInterfaceHook;
    }

    return result;
}
