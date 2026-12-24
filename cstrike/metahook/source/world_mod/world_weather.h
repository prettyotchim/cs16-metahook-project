#pragma once

#include <windows.h>
#include <GL/gl.h>
#include <stdbool.h>

bool WorldWeather_Init(void);
void WorldWeather_Shutdown(void);
void WorldWeather_VidInit(void);

// Per-frame CPU update: amortized 96x96 top-down Roof Height Map, lightning state machine, audio update
void WorldWeather_Update(float curTime, const float camPos[3], const float viewAngles[3], bool isInGame);

// Post-sky 4-layer volumetric 3D Rain / Snow overlay (renders AFTER EvalProceduralSky & fog,
// depth-tested against g_uiSceneDepthTex so precipitation is visible over skybox and clipped by walls/roofs/viewmodel)
void WorldWeather_RenderOverlay(int targetW, int targetH, float curTime, GLuint depthTex, GLuint skyMaskTex);

// Post-sky crisp screen-edge rain droplets (when finalColorTex != 0, performs full-screen present with refraction;
// when finalColorTex == 0, blends subtle specular glass beads directly on current FBO)
bool WorldWeather_ShouldRenderLensDrops(void);
void WorldWeather_RenderLensDrops(int screenW, int screenH, float curTime, GLuint finalColorTex);

struct DynamicWeatherState
{
    bool active;
    float phase;              // 0.0 .. 1.0
    float sunElev;            // degrees (11 .. 52, never night)
    float sunAzimOffset;      // degrees drift around base wm_sky_sun_azim
    float cloudCov;           // 0.0 .. 1.0
    float cloudTime;          // smoothly integrated cloud scroll phase
    float stormMix;           // 0.0 .. 1.0 continuous clear -> overcast -> storm
    float rainAmount;         // 0.0 .. 1.0 continuous rain density/alpha/audio factor
    float wetness;            // 0.0 .. 1.0 continuous wet sheen (lags rain, dries slowly)
    float wind;               // wind strength multiplier
    float windDirOffset;      // subtle wind direction sway (degrees)
    float lensDrops;          // 0.0 .. 1.0 continuous edge droplets factor
    float sunsetMix;          // 0.0 .. 1.0 subtle golden world lighting
    float godraysMult;        // multiplier on wm_godrays_intensity
    bool allowLightning;      // true during peak storm
    float lightningStrength;  // 0.0 .. 1.0 smooth ramp at storm peak
};

// GPU Roof Height Map & runtime state consumed by post-process shaders
GLuint WorldWeather_GetRoofMapTex(void);
void WorldWeather_GetRoofMapBounds(float outOriginXY[2], float* outInvWorldSize);
float WorldWeather_GetCamExposure(void);       // 0.0 (indoors) .. 1.0 (outdoors)
float WorldWeather_GetLightningFlash(void);    // 0.0 .. 1.0 transient flash
void WorldWeather_GetLightningDir(float outDir[3]);
bool WorldWeather_IsActive(void);
bool WorldWeather_IsDynamicActive(void);
void WorldWeather_GetDynamicState(DynamicWeatherState* outState);
void WorldWeather_GetEffectiveSun(float* outElevDeg, float* outAzimDeg);
void WorldWeather_GetEffectiveSunset(bool* outEnable, float* outWarmth);
void WorldWeather_JumpNextPhase(void);
void WorldWeather_SeekPhase(float phase);
