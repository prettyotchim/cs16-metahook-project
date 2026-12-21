#pragma once

#include <winsock2.h>
#include <windows.h>
#include <stdbool.h>

struct usercmd_s;

void MasterMenuGUI_Init(void);
void MasterMenuGUI_VidInit(void);
void MasterMenuGUI_Shutdown(void);
void MasterMenuGUI_Render(float flTime);

void MasterMenuGUI_OnOpen(void);
void MasterMenuGUI_OnClose(void);

void MasterMenuGUI_MouseEvent(int mstate);
void MasterMenuGUI_Accumulate(void);
void MasterMenuGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active);

HWND MasterMenuGUI_GetGameWindow(void);
float MasterMenuGUI_GetScale(void);

const char* VirtualKeyToGoldSrcKey(int vk, char* outBuf, size_t bufSize);
const char* GoldSrcKeyToName(int keynum, char* outBuf, size_t bufSize);
void FormatKeyDisplay(const char* key, char* outBuf, size_t bufSize);
