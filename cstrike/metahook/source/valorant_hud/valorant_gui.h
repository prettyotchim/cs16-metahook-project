#include <metahook.h>
#include <windows.h>

struct usercmd_s;

void ValorantGUI_Init(void);
void ValorantGUI_VidInit(void);
void ValorantGUI_Shutdown(void);
void ValorantGUI_Render(float time);

void ValorantGUI_Open(void);
void ValorantGUI_Close(void);
bool ValorantGUI_IsOpen(void);

int  ValorantGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void ValorantGUI_MouseEvent(int mstate);
void ValorantGUI_Accumulate(void);
void ValorantGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active);
HWND ValorantGUI_GetGameWindow(void);

