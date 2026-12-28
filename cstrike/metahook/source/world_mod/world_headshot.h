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
void WorldHeadshot_OnResetHUD(void);

// Per-frame lifecycle
void WorldHeadshot_Update(const struct ref_params_s* pparams);
void WorldHeadshot_ApplyCameraPunch(struct ref_params_s* pparams);

// Post-process shader contract (u_hsImpact = {intensity, chroma, tintMix, contrastPop})
void WorldHeadshot_GetScreenImpact(float outVec4[4]);
bool WorldHeadshot_IsScreenImpactActive(void);

// 3D world-space VFX rendered inside g_uiSceneFBO (before Motion Blur & Viewmodel)
void WorldHeadshot_Render3D(void);

// Crisp 2D crosshair hit confirm tick (rendered in HUD_Redraw)
void WorldHeadshot_Render2D(int screenW, int screenH);

// Direct trigger (used by server packets, DeathMsg fallback, and live test commands)
void WorldHeadshot_Trigger(const float pos[3], const float dir[3], bool isKill, bool hasHelmet,
                           int victim, int weaponId, int damage, bool isTest);
