#include "world_mod_gui.h"

void WorldModGUI_RegisterCommands(void)
{
}

void WorldModGUI_Init(void)
{
}

void WorldModGUI_VidInit(void)
{
}

void WorldModGUI_Shutdown(void)
{
}

void WorldModGUI_Render(float flTime)
{
    (void)flTime;
}

void WorldModGUI_Toggle(void)
{
}

void WorldModGUI_Open(void)
{
}

void WorldModGUI_Close(void)
{
}

bool WorldModGUI_IsOpen(void)
{
    return false;
}

int WorldModGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
    (void)down;
    (void)keynum;
    (void)pszCurrentBinding;
    return 0;
}

void WorldModGUI_MouseEvent(int mstate)
{
    (void)mstate;
}

void WorldModGUI_Accumulate(void)
{
}

void WorldModGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
    (void)frametime;
    (void)cmd;
    (void)active;
}
