#pragma once

void DrawTab_Maps(float scale, int* pMapLaunchMode, bool* pbWaitingDDRunKey);
void TabMaps_CancelDrag(void);
bool TabMaps_CancelRemoveConfirmIfOpen(void);
void TabMaps_SetView(bool othersTab, int othersSubTab, int launchMode, int dmSubTab, int* pMapLaunchMode);
