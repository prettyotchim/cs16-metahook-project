#pragma once

#include <stdbool.h>

struct metahook_api_s;
struct engine_studio_api_s;

bool WorldStudio_Init(void);
void WorldStudio_Shutdown(void);
void WorldStudio_VidInit(void);
void WorldStudio_InstallHooks(struct metahook_api_s* pAPI);
void WorldStudio_SetEngineStudio(struct engine_studio_api_s* pStudio);
int  WorldStudio_OnStudioDrawModel(int flags, int (*pfnOrig)(int));
int  WorldStudio_OnStudioDrawPlayer(int flags, int (*pfnOrig)(int));
bool WorldStudio_IsDrawingViewModel(void);
bool WorldStudio_IsCSLDRFastpathActive(void);
