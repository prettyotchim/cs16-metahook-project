#include <winsock2.h>
#include <metahook.h>
#include <usercmd.h>
#include <cdll_export.h>
#include <r_studioint.h>
#include "plugins.h"
#include "master_menu.h"
#include "master_menu_gui.h"
#include "master_demos.h"

cl_exportfuncs_t gExportfuncs = { 0 };
cl_enginefunc_t  gEngfuncs = { 0 };
mh_interface_t*  g_pInterface = NULL;
metahook_api_t*  g_pMetaHookAPI = NULL;
mh_enginesave_t* g_pMetaSave = NULL;

void IPluginsV4::Init(metahook_api_t *pAPI, mh_interface_t *pInterface, mh_enginesave_t *pSave)
{
    g_pInterface = pInterface;
    g_pMetaHookAPI = pAPI;
    g_pMetaSave = pSave;
}

void IPluginsV4::Shutdown(void)
{
    MasterMenu_Shutdown();
}

void IPluginsV4::LoadEngine(cl_enginefunc_t *pEngfuncs)
{
    memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));
}

void IPluginsV4::LoadClient(cl_exportfuncs_t *pExportFunc)
{
    memcpy(&gExportfuncs, pExportFunc, sizeof(gExportfuncs));

    pExportFunc->HUD_Init = HUD_Init;
    pExportFunc->HUD_VidInit = HUD_VidInit;
    pExportFunc->HUD_Redraw = HUD_Redraw;
    pExportFunc->HUD_UpdateClientData = HUD_UpdateClientData;
    pExportFunc->HUD_Reset = HUD_Reset;
    pExportFunc->HUD_PlayerMove = HUD_PlayerMove;
    pExportFunc->HUD_Key_Event = HUD_Key_Event;
    pExportFunc->IN_MouseEvent = HUD_IN_MouseEvent;
    pExportFunc->IN_Accumulate = HUD_IN_Accumulate;
    pExportFunc->CL_CreateMove = HUD_CL_CreateMove;
    pExportFunc->HUD_PostRunCmd = HUD_PostRunCmd;
    pExportFunc->HUD_DirectorMessage = HUD_DirectorMessage;
    pExportFunc->HUD_Frame = HUD_Frame;
    pExportFunc->HUD_GetStudioModelInterface = HUD_GetStudioModelInterface;
}

void IPluginsV4::ExitGame(int iResult)
{
}

const char *IPluginsV4::GetVersion(void)
{
    return "1.0.0 [MasterMenu CS2 Luxury] [" __DATE__ " " __TIME__ "]";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

// HUD Callbacks
void HUD_Init(void)
{
    if (gExportfuncs.HUD_Init)
        gExportfuncs.HUD_Init();

    MasterMenu_Init();
}

int HUD_VidInit(void)
{
    int result = 1;
    if (gExportfuncs.HUD_VidInit)
        result = gExportfuncs.HUD_VidInit();

    MasterMenu_LoadConfig();
    MasterMenu_InitVACShield();
    Demos_OnVidInit();
    MasterMenuGUI_VidInit();
    return result;
}

int HUD_Redraw(float time, int intermission)
{
    int result = 1;
    if (gExportfuncs.HUD_Redraw)
        result = gExportfuncs.HUD_Redraw(time, intermission);

    // Continuous VAC guard in active match
    MasterMenu_CheckInGameVAC();

    // Weapon inspect animation guard & restore
    MasterMenu_InspectThink();

    // Auto-record check after map settles
    Demos_OnHudRedraw(time);

    // Render ImGui master menu on top of the screen
    MasterMenuGUI_Render(time);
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

    if (MasterMenu_IsOpen())
        MasterMenu_Close();

    MasterMenu_ResetInspect();
    MasterMenu_ResetDDRun();
    Demos_OnReset();
}

void HUD_PlayerMove(struct playermove_s *ppmove, qboolean server)
{
    MasterMenu_PrePlayerMove(ppmove, (int)server);

    if (gExportfuncs.HUD_PlayerMove)
        gExportfuncs.HUD_PlayerMove(ppmove, server);

    MasterMenu_PostPlayerMove(ppmove, (int)server);
}

int HUD_Key_Event(int down, int keynum, const char *pszCurrentBinding)
{
    int handled = MasterMenu_KeyEvent(down, keynum, pszCurrentBinding);
    if (handled)
        return 0; // Handled / swallowed

    if (gExportfuncs.HUD_Key_Event)
        return gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding);

    return 1;
}

void HUD_IN_MouseEvent(int mstate)
{
    if (MasterMenu_IsOpen() || Demos_IsControlPanelOpen())
    {
        return; // Swallows mouse clicks from game engine without interfering with ImGui Win32 WndProc
    }

    if (gExportfuncs.IN_MouseEvent)
        gExportfuncs.IN_MouseEvent(mstate);
}

void HUD_IN_Accumulate(void)
{
    if (MasterMenu_IsOpen() || Demos_IsControlPanelOpen())
    {
        MasterMenuGUI_Accumulate();
        return;
    }

    if (gExportfuncs.IN_Accumulate)
        gExportfuncs.IN_Accumulate();
}

void HUD_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    if (MasterMenu_IsOpen() || Demos_IsControlPanelOpen())
    {
        MasterMenuGUI_CreateMove(frametime, cmd, active);
        return;
    }

    if (gExportfuncs.CL_CreateMove)
        gExportfuncs.CL_CreateMove(frametime, cmd, active);

    MasterMenu_CreateMoveDDRun(frametime, cmd, active);
}

void HUD_PostRunCmd(struct local_state_s *from, struct local_state_s *to, struct usercmd_s *cmd, int runfuncs, double time, unsigned int random_seed)
{
    if (gExportfuncs.HUD_PostRunCmd)
        gExportfuncs.HUD_PostRunCmd(from, to, cmd, runfuncs, time, random_seed);

    MasterMenu_PostRunCmd(from, to, cmd, runfuncs, time, random_seed);
}

void HUD_DirectorMessage(int iSize, void *pbuf)
{
    MasterMenu_DirectorMessage(iSize, pbuf);

    if (gExportfuncs.HUD_DirectorMessage)
        gExportfuncs.HUD_DirectorMessage(iSize, pbuf);
}

void HUD_Frame(double time)
{
    if (gExportfuncs.HUD_Frame)
        gExportfuncs.HUD_Frame(time);

    Demos_OnFrame();
}

static r_studio_interface_t g_StudioInterfaceHook = { 0 };
engine_studio_api_t* g_pEngineStudio = NULL;
static int (*g_pfnStudioDrawModel)(int flags) = NULL;

static int Hook_StudioDrawModel(int flags)
{
    cl_entity_t *entity = NULL;
    if (g_pEngineStudio && g_pEngineStudio->GetCurrentEntity && g_pEngineStudio->GetViewEntity)
    {
        entity = g_pEngineStudio->GetCurrentEntity();
        if (entity && entity == g_pEngineStudio->GetViewEntity())
        {
            MasterMenu_InspectThink();
        }
    }

    bool bDemoHandFix = MasterMenu_BeginDemoHandednessFix(entity);
    bool bPaintOverride = MasterMenu_BeginViewModelPaintOverride(entity);
    int ret = 0;
    if (g_pfnStudioDrawModel)
        ret = g_pfnStudioDrawModel(flags);
    if (bPaintOverride)
        MasterMenu_EndViewModelPaintOverride();
    if (bDemoHandFix)
        MasterMenu_EndDemoHandednessFix();

    return ret;
}

int HUD_GetStudioModelInterface(int version, struct r_studio_interface_s **ppinterface, struct engine_studio_api_s *pstudio)
{
    if (pstudio)
        g_pEngineStudio = pstudio;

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

