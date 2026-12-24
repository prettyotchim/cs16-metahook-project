#pragma once

#include <stdbool.h>

struct metahook_api_s;

bool WorldWater_Init(void);
void WorldWater_Shutdown(void);
void WorldWater_VidInit(void);
void WorldWater_InstallHooks(struct metahook_api_s* pAPI);
void WorldWater_UpdateRipples(float curTime);
bool WorldWater_HasDrawnThisFrame(void);
