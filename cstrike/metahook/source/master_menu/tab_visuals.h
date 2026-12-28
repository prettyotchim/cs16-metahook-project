#pragma once

#include <winsock2.h>
#include <windows.h>
#include <stdbool.h>

void DrawTab_Visuals(float scale, HWND hGameWnd, bool* pbWaitingTPKey, bool* pbWaitingSwapKey);
void TabVisuals_SetSubTab(int idx);
