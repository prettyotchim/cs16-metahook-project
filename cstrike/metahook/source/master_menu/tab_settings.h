#pragma once

#include <stdbool.h>

void DrawTab_Settings(float scale, float fps, bool* pbWaitingMenuBind, bool* pbWaitingTPKey, bool* pbWaitingXRayKey, bool* pbWaitingSwapKey, bool* pbWaitingInspectBind, int* piWaitingDemoBind);
void TabSettings_SetSubTab(int idx);
