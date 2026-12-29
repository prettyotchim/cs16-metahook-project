#pragma once

#include <metahook.h>
#include <cvardef.h>
#include "imgui/imgui.h"

// Radar CVars (managed via Master Menu -> Interface tab)
extern cvar_t *vh_radar_enable;
extern cvar_t *vh_radar_style;    // 0 = Textured (lit), 1 = Tactical schematic
extern cvar_t *vh_radar_enemies;  // 0 = PVS only (default), 1 = CS2 style, 2 = All enemies
extern cvar_t *vh_radar_rotate;   // 1 = Rotate with camera (default), 0 = Fixed North-up
extern cvar_t *vh_radar_alpha;    // 0.25 .. 1.00 (default 0.85)
extern cvar_t *vh_radar_size;     // 80 .. 170 px base radius (default 120)
extern cvar_t *vh_radar_zoom;     // 0.5 .. 2.5x zoom (default 1.15)

// Lifecycle
void ValorantRadar_RegisterCVars(cvar_t* (*regFn)(const char*, const char*, int));
void ValorantRadar_Init(void);
void ValorantRadar_VidInit(void);
void ValorantRadar_Reset(void);
void ValorantRadar_OnRoundReset(void);
void ValorantRadar_Shutdown(void);

// Network & Game Events
void ValorantRadar_OnDirectorInfo(const char* payload);          // RINF:<ffa>:<gamemode>
void ValorantRadar_OnDirectorData(const char* payload);          // RADR:<chunk>:<id,x,y,flags;...>
void ValorantRadar_OnKillPulse(float duration, int ffa);         // DMKP:<dur>:<ffa>
void ValorantRadar_OnRadarUserMsg(int idx, float x, float y, float z); // gmsgRadar (decoded /8.0f)
void ValorantRadar_OnDeathMsg(int victim);
void ValorantRadar_OnFireSound(int ent, const float* origin, const char* sample);

// Queries
bool ValorantRadar_IsFFA(void);

// Rendering (called inside ImGui frame from ValorantRender_Draw)
void ValorantRadar_Draw(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime);
