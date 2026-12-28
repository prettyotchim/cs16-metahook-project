#pragma once

#include <metahook.h>
#include <cvardef.h>

// Dedicated high-res condensed fonts built inside valorant_render.cpp's shared ImGui atlas
struct ImFont;
extern ImFont* g_pFontHoloClip;
extern ImFont* g_pFontHoloReserve;
extern ImFont* g_pFontHoloStat;
extern ImFont* g_pFontHoloLabel;

// CVars (registered in both valorant_hud and master_menu)
extern cvar_t *vh_holo_enable;
extern cvar_t *vh_holo_hide_bottom;
extern cvar_t *vh_holo_depth_test;
extern cvar_t *vh_holo_follow_mode;
extern cvar_t *vh_holo_scale;
extern cvar_t *vh_holo_alpha;
extern cvar_t *vh_holo_offset_x;
extern cvar_t *vh_holo_offset_y;
extern cvar_t *vh_holo_offset_z;
extern cvar_t *vh_holo_tilt_yaw;
extern cvar_t *vh_holo_tilt_pitch;
extern cvar_t *vh_holo_show_ammo;
extern cvar_t *vh_holo_show_hp;
extern cvar_t *vh_holo_show_armor;
extern cvar_t *vh_holo_show_wasd;
extern cvar_t *vh_holo_show_spd;
extern cvar_t *vh_holo_low_alert;

// Lifecycle
void ValorantHolo_Init(void);
void ValorantHolo_VidInit(void);
void ValorantHolo_Shutdown(void);
void ValorantHolo_RegisterCVars(cvar_t* (*pfnReg)(const char*, const char*, int));

// Called inside HUD_Redraw (after main ImGui draw) to refresh the 640x320 transparent FBO texture
void ValorantHolo_UpdateTexture(float curTime);

// Called inside VH_Hook_StudioDrawPoints (vtable[18]) while csldr projection & bones are live
void ValorantHolo_CaptureFromStudioDrawPoints(void* pStudioRenderer, struct engine_studio_api_s* pEngineStudio);

// Returns true when bottom-left HP & bottom-right Ammo plates should be hidden to avoid duplication
bool ValorantHolo_ShouldHideBottomHUD(void);

// Exported for world_mod.dll Hook_R_DrawViewModel() so the hologram draws against the live viewmodel depth buffer
extern "C" __declspec(dllexport) void ValorantHolo_Render3D(void);
