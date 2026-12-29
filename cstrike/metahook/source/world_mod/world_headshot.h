#pragma once

#include <stdbool.h>

struct ref_params_s;

void WorldHeadshot_Init(void);
void WorldHeadshot_VidInit(void);
void WorldHeadshot_Shutdown(void);
void WorldHeadshot_Reset(void);

// Network event handlers (called by world_mod hooks)
void WorldHeadshot_DirectorMessage(int iSize, void* pbuf);
void WorldHeadshot_OnDeathMsg(int killer, int victim, int headshot);

// Per-frame lifecycle
void WorldHeadshot_Update(const struct ref_params_s* pparams);

// 3D world-space VFX rendered inside g_uiSceneFBO
void WorldHeadshot_Render3D(void);

// Direct trigger (used by server packets, DeathMsg fallback, and live test commands)
void WorldHeadshot_Trigger(const float pos[3], const float dir[3], bool isKill, bool hasHelmet,
                           int victim, int weaponId, int damage, bool isTest);
