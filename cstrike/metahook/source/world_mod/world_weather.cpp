#include <metahook.h>
#include <cvardef.h>
#include <event_api.h>
#include <pm_defs.h>
#include <pmtrace.h>
#include <const.h>
#include <windows.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "gl_framework.h"
#include "plugins.h"
#include "world_mod.h"
#include "world_shader.h"
#include "world_weather.h"
#include "world_weather_audio.h"

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_ARRAY_BUFFER_BINDING
#define GL_ARRAY_BUFFER_BINDING 0x8894
#endif
#ifndef GL_STATIC_DRAW
#define GL_STATIC_DRAW 0x88E4
#endif
#ifndef GL_RG32F
#define GL_RG32F 0x8230
#endif
#ifndef GL_TEXTURE_MAX_LEVEL
#define GL_TEXTURE_MAX_LEVEL 0x813D
#endif
#ifndef GL_CLIENT_VERTEX_ARRAY_BIT
#define GL_CLIENT_VERTEX_ARRAY_BIT 0x00000002
#endif

typedef void (APIENTRY *PFNGLGENBUFFERSPROC)(GLsizei n, GLuint *buffers);
typedef void (APIENTRY *PFNGLBINDBUFFERPROC)(GLenum target, GLuint buffer);
typedef void (APIENTRY *PFNGLBUFFERDATAPROC)(GLenum target, ptrdiff_t size, const void *data, GLenum usage);
typedef void (APIENTRY *PFNGLDELETEBUFFERSPROC)(GLsizei n, const GLuint *buffers);

static PFNGLGENBUFFERSPROC pglGenBuffers_w = NULL;
static PFNGLBINDBUFFERPROC pglBindBuffer_w = NULL;
static PFNGLBUFFERDATAPROC pglBufferData_w = NULL;
static PFNGLDELETEBUFFERSPROC pglDeleteBuffers_w = NULL;

// High-Resolution Top-Down Roof Height Map: 96x96 * 24u = 2304x2304 units around player (GL_NEAREST, zero bleed!)
static const int kRoofGridSize = 96;
static const float kRoofCellStep = 24.0f;
static const float kRoofWorldSize = 96.0f * 24.0f;
static const float kRoofInvWorldSize = 1.0f / (96.0f * 24.0f);

// Tapered 3D cylinder/capsule shell mesh (32 azimuth x 6 elevation rings = 384 triangles)
static const int kCylSegs = 32;
static const int kCylRings = 6;
static const int kCylVertCount = 32 * 6 * 6;

struct ShellVert
{
    float dirX, dirY, yNorm; // unit circle XY + vertical normalized [-1..+1]
    float uCyl, vCyl;        // continuous cylindrical UV [0..1] x [-1..+1]
};

// World-space 3D raindrop streak VBO (3 wrapping tiers, 3000 drops = 18000 verts)
static const int kRainTier0Count = 700;
static const int kRainTier1Count = 1100;
static const int kRainTier2Count = 1200;
static const int kRainDropCount = kRainTier0Count + kRainTier1Count + kRainTier2Count;
static const int kRainVertCount = kRainDropCount * 6;

struct RainVert
{
    float seedX, seedY, seedZ;                 // gl_Vertex.xyz
    float cornerU, cornerV, randInfo, tierIdx; // gl_MultiTexCoord0.xyzw
};

static bool s_bWeatherGLInit = false;
static GLuint s_uiRoofTex = 0;
static GLuint s_uiShellVBO = 0;
static GLuint s_uiRainDropVBO = 0;

static GLuint s_uiRainDropProg = 0;
static GLuint s_uiSnowShellProg = 0;
static GLuint s_uiLensProg = 0;

// Uniform locations: World-Space 3D Rain Drops
static GLint u_rd_viewProj = -1, u_rd_camPos = -1, u_rd_time = -1, u_rd_targetSize = -1;
static GLint u_rd_depthTex = -1, u_rd_skyMaskTex = -1, u_rd_roofTex = -1;
static GLint u_rd_roofOrigin = -1, u_rd_roofInvSize = -1, u_rd_roofClip = -1;
static GLint u_rd_density = -1, u_rd_alpha = -1, u_rd_lightning = -1, u_rd_dropScale = -1;
static GLint u_rd_windVel = -1, u_rd_tierBoxW = -1, u_rd_tierBoxH = -1;
static GLint u_rd_tierWidth = -1, u_rd_tierLength = -1, u_rd_tierFallSpeed = -1, u_rd_tierAlpha = -1;

// Uniform locations: Snow Shell
static GLint u_ss_viewProj = -1, u_ss_camPos = -1, u_ss_radius = -1, u_ss_halfH = -1;
static GLint u_ss_windTilt = -1, u_ss_time = -1, u_ss_targetSize = -1;
static GLint u_ss_depthTex = -1, u_ss_skyMaskTex = -1, u_ss_roofTex = -1;
static GLint u_ss_roofOrigin = -1, u_ss_roofInvSize = -1, u_ss_roofClip = -1;
static GLint u_ss_layerIdx = -1, u_ss_cols = -1, u_ss_speed = -1, u_ss_density = -1;
static GLint u_ss_alpha = -1, u_ss_flakeScale = -1, u_ss_blizzard = -1, u_ss_windStr = -1;

// Uniform locations: Post-Sky Edge Lens Drops
static GLint u_ld_colorTex = -1, u_ld_hasColorTex = -1, u_ld_screenSize = -1;
static GLint u_ld_time = -1, u_ld_strength = -1, u_ld_lightning = -1;

// Roof Height Map CPU mirror: [0] = physical topmost outdoor surfaceZ, [1] = column classification (0.0 indoor, 1.0 open ground/void, 2.0 overhang)
static float s_RoofData[96 * 96 * 2];
static bool s_bRoofGridInitialized = false;
static bool s_bRoofInitialSweepDone = false;
static int s_iRoofOriginCellX = 0;
static int s_iRoofOriginCellY = 0;
static int s_iRoofSweepRow = 0;
static char s_szLastMapName[128] = { 0 };

// Runtime weather state
static float s_flCamExposure = 1.0f;
static float s_flLastUpdateTime = -1.0f;
static float s_flCamPos[3] = { 0.0f, 0.0f, 0.0f };
static float s_flViewAngles[3] = { 0.0f, 0.0f, 0.0f };

// Lightning state machine
static float s_flNextLightningTime = 4.0f;
static float s_flLightningStartTime = -10.0f;
static float s_flLightningFlash = 0.0f;
static float s_flLightningDir[3] = { 0.5f, 0.4f, 0.76f };
static uint32_t s_WeatherRng = 0x91E10DA5u;

// Continuous Dynamic Weather Cycle (Clear Sun -> Golden Sunset -> Clouds -> Light Rain -> Heavy Storm -> Golden Sunbreak; NO snow!)
static const float kDynCycleBaseSec = 180.0f; // 3:00 full loop at 1.0x speed, 0:18 at 10.0x, 30:00 at 0.1x

struct DynWeatherKey
{
    float phase;
    float sunElev;
    float sunAzimOffset;
    float cloudCov;
    float stormMix;
    float rainAmount;
    float wetness;
    float wind;
    float windDirOffset;
    float lensDrops;
    float sunsetMix;
    float godraysMult;
};

static const DynWeatherKey kDynKeys[] = {
    // phase,  elev,  azimOff, cloud, storm, rain,  wet,   wind,  wdirOff, lens,  sunset, godrays
    { 0.00f,  30.0f,  -22.0f,  0.34f, 0.04f, 0.00f, 0.34f, 0.30f,  -6.0f,  0.00f, 0.04f,  0.58f }, // Morning (damp, puddles shrinking)
    { 0.14f,  48.0f,   -6.0f,  0.26f, 0.00f, 0.00f, 0.16f, 0.30f,  -3.0f,  0.00f, 0.00f,  0.52f }, // Peak Day (sun drying puddles!)
    { 0.24f,  44.0f,   +4.0f,  0.28f, 0.00f, 0.00f, 0.00f, 0.32f,  -1.0f,  0.00f, 0.00f,  0.56f }, // Midday (dry, comfortable light)
    { 0.36f,  13.0f,  +18.0f,  0.42f, 0.04f, 0.00f, 0.00f, 0.36f,  +2.0f,  0.00f, 0.22f,  0.70f }, // Soft Golden Sunset (subtle, playable)
    { 0.46f,  19.0f,  +30.0f,  0.76f, 0.32f, 0.00f, 0.00f, 0.68f,  +8.0f,  0.00f, 0.06f,  0.30f }, // Clouds Gathering
    { 0.56f,  25.0f,  +38.0f,  0.87f, 0.56f, 0.50f, 0.55f, 0.85f, +12.0f,  0.55f, 0.00f,  0.14f }, // Light Rain (puddles forming)
    { 0.69f,  30.0f,  +26.0f,  0.97f, 0.98f, 1.00f, 1.00f, 1.55f, +14.0f,  1.00f, 0.00f,  0.03f }, // Heavy Storm & Lightning
    { 0.80f,  22.0f,  +10.0f,  0.84f, 0.58f, 0.44f, 0.96f, 0.80f,  +4.0f,  0.45f, 0.02f,  0.14f }, // Storm Easing (still soaked!)
    { 0.90f,  16.0f,  -10.0f,  0.48f, 0.12f, 0.00f, 0.72f, 0.40f,  -4.0f,  0.04f, 0.14f,  0.65f }, // Sunbreak (calm reflective puddles)
    { 1.00f,  30.0f,  -22.0f,  0.34f, 0.04f, 0.00f, 0.34f, 0.30f,  -6.0f,  0.00f, 0.04f,  0.58f }  // Wrap cleanly to 0.00
};
static const int kDynKeyCount = (int)(sizeof(kDynKeys) / sizeof(kDynKeys[0]));

// Default canonical edges matching kDynKeys segments: [Day, Sunset, Clouds, Rain, Storm, Sunbreak]
static const float kDynDefaultEdges[7] = { 0.00f, 0.28f, 0.41f, 0.51f, 0.63f, 0.85f, 1.00f };
static const float kDynMinSeg = 0.04f;

static DynamicWeatherState s_DynState = { 0 };
static float s_flDynPhase = 0.0f;
static float s_flDynCloudTime = 0.0f;
static bool s_bCloudTimeInited = false;
static bool s_bWasDynamicActive = false;
static bool s_bPrevDynLightningAllow = false;
static float s_flLastTelemetryTime = -1.0f;
static float s_flLastDynEdges[7] = { 0.00f, 0.28f, 0.41f, 0.51f, 0.63f, 0.85f, 1.00f };
static bool s_bLastDynEdgesValid = false;

static void GetSanitizedDynEdges(const float rawB[5], float outU[7])
{
    outU[0] = 0.0f;
    outU[6] = 1.0f;
    for (int i = 0; i < 5; ++i)
    {
        float v = rawB[i];
        if (!(v >= 0.0f && v <= 1.0f)) // guards NaN as well
            v = kDynDefaultEdges[i + 1];
        float lo = (float)(i + 1) * kDynMinSeg;
        float hi = 1.0f - (float)(5 - i) * kDynMinSeg;
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        outU[i + 1] = v;
    }
    for (int i = 1; i <= 5; ++i)
    {
        if (outU[i] < outU[i - 1] + kDynMinSeg)
            outU[i] = outU[i - 1] + kDynMinSeg;
    }
    for (int i = 5; i >= 1; --i)
    {
        if (outU[i] > outU[i + 1] - kDynMinSeg)
            outU[i] = outU[i + 1] - kDynMinSeg;
    }
}

static float MapUserPhaseToCanonical(float userPhase, const float u[7])
{
    float p = userPhase - floorf(userPhase);
    if (p < 0.0f) p += 1.0f;
    for (int s = 0; s < 6; ++s)
    {
        if (p <= u[s + 1] || s == 5)
        {
            float spanU = u[s + 1] - u[s];
            float t = (spanU > 1e-6f) ? ((p - u[s]) / spanU) : 0.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            return kDynDefaultEdges[s] + t * (kDynDefaultEdges[s + 1] - kDynDefaultEdges[s]);
        }
    }
    return p;
}

static float MapCanonicalPhaseToUser(float canonPhase, const float u[7])
{
    float p = canonPhase - floorf(canonPhase);
    if (p < 0.0f) p += 1.0f;
    for (int s = 0; s < 6; ++s)
    {
        if (p <= kDynDefaultEdges[s + 1] || s == 5)
        {
            float spanD = kDynDefaultEdges[s + 1] - kDynDefaultEdges[s];
            float t = (spanD > 1e-6f) ? ((p - kDynDefaultEdges[s]) / spanD) : 0.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            return u[s] + t * (u[s + 1] - u[s]);
        }
    }
    return p;
}

static inline float LerpF(float a, float b, float t)
{
    return a + (b - a) * t;
}

static inline float SmoothStepF(float edge0, float edge1, float x)
{
    float span = edge1 - edge0;
    if (span <= 1e-6f) return (x >= edge1) ? 1.0f : 0.0f;
    float t = (x - edge0) / span;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

static void EvalDynamicWeatherState(float userPhase, float canonicalPhase, float cloudTime, DynamicWeatherState* out)
{
    userPhase = userPhase - floorf(userPhase);
    if (userPhase < 0.0f) userPhase += 1.0f;

    float phase = canonicalPhase - floorf(canonicalPhase);
    if (phase < 0.0f) phase += 1.0f;

    int seg = 0;
    for (int i = 0; i < kDynKeyCount - 1; i++)
    {
        if (phase >= kDynKeys[i].phase && phase <= kDynKeys[i + 1].phase)
        {
            seg = i;
            break;
        }
    }

    const DynWeatherKey& a = kDynKeys[seg];
    const DynWeatherKey& b = kDynKeys[seg + 1];
    float span = b.phase - a.phase;
    float u = (span > 1e-6f) ? ((phase - a.phase) / span) : 0.0f;
    if (u < 0.0f) u = 0.0f;
    if (u > 1.0f) u = 1.0f;
    float t = u * u * (3.0f - 2.0f * u); // Hermite smoothstep (C1 smooth across every keyframe)

    out->active = true;
    out->phase = userPhase;
    out->sunElev = LerpF(a.sunElev, b.sunElev, t);
    out->sunAzimOffset = LerpF(a.sunAzimOffset, b.sunAzimOffset, t);
    out->cloudCov = LerpF(a.cloudCov, b.cloudCov, t);
    out->cloudTime = cloudTime;
    out->stormMix = LerpF(a.stormMix, b.stormMix, t);
    out->rainAmount = LerpF(a.rainAmount, b.rainAmount, t);
    out->wetness = LerpF(a.wetness, b.wetness, t);
    out->wind = LerpF(a.wind, b.wind, t);
    out->windDirOffset = LerpF(a.windDirOffset, b.windDirOffset, t);
    out->lensDrops = LerpF(a.lensDrops, b.lensDrops, t);
    out->sunsetMix = LerpF(a.sunsetMix, b.sunsetMix, t);
    out->godraysMult = LerpF(a.godraysMult, b.godraysMult, t);
    out->allowLightning = (out->stormMix >= 0.60f);
    out->lightningStrength = SmoothStepF(0.60f, 0.88f, out->stormMix);
}

static void PublishDynamicTelemetry(bool force, float curTime)
{
    if (!gEngfuncs.Cvar_SetValue)
        return;
    if (!force && s_flLastTelemetryTime >= 0.0f && curTime >= s_flLastTelemetryTime && (curTime - s_flLastTelemetryTime) < 0.05f)
        return;
    s_flLastTelemetryTime = curTime;
    gEngfuncs.Cvar_SetValue("wm_weather_dyn_phase", s_DynState.phase);
    gEngfuncs.Cvar_SetValue("wm_weather_dyn_elev", s_DynState.sunElev);
    gEngfuncs.Cvar_SetValue("wm_weather_dyn_rain", s_DynState.rainAmount);
    gEngfuncs.Cvar_SetValue("wm_weather_dyn_wet", s_DynState.wetness);
}

static inline float WeatherRand01(void)
{
    s_WeatherRng = s_WeatherRng * 1664525u + 1013904223u;
    return (float)((s_WeatherRng >> 8) & 0xFFFFFFu) / 16777216.0f;
}

static float ClampFloat(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// =============================================================================
// GLSL Shaders v3 — World-Space 3D Rain Streaks, 4-Shell 3D Snow, Post-Sky Lens
// =============================================================================

static const char* g_szRainDropVS =
    "#version 120\n"
    "uniform mat4 u_viewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform float u_time;\n"
    "uniform float u_density;\n"
    "uniform float u_dropScale;\n"
    "uniform vec2 u_windVel;\n"
    "uniform vec3 u_tierBoxW;\n"
    "uniform vec3 u_tierBoxH;\n"
    "uniform vec3 u_tierWidth;\n"
    "uniform vec3 u_tierLength;\n"
    "uniform vec3 u_tierFallSpeed;\n"
    "uniform vec3 u_tierAlpha;\n"
    "\n"
    "varying vec3 v_worldPos;\n"
    "varying vec2 v_quadUV;\n"
    "varying float v_fade;\n"
    "varying float v_rand;\n"
    "\n"
    "void main() {\n"
    "    vec3 seed = gl_Vertex.xyz;\n"
    "    vec4 info = gl_MultiTexCoord0;\n"
    "    float randInfo = info.z;\n"
    "    if (randInfo > u_density) {\n"
    "        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
    "        v_worldPos = vec3(0.0);\n"
    "        v_quadUV = vec2(0.0);\n"
    "        v_fade = 0.0;\n"
    "        v_rand = 0.0;\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    int tier = int(info.w + 0.5);\n"
    "    float boxW = (tier == 0) ? u_tierBoxW.x : ((tier == 1) ? u_tierBoxW.y : u_tierBoxW.z);\n"
    "    float boxH = (tier == 0) ? u_tierBoxH.x : ((tier == 1) ? u_tierBoxH.y : u_tierBoxH.z);\n"
    "    float dropW = (tier == 0) ? u_tierWidth.x : ((tier == 1) ? u_tierWidth.y : u_tierWidth.z);\n"
    "    float dropL = (tier == 0) ? u_tierLength.x : ((tier == 1) ? u_tierLength.y : u_tierLength.z);\n"
    "    float fallSpeed = (tier == 0) ? u_tierFallSpeed.x : ((tier == 1) ? u_tierFallSpeed.y : u_tierFallSpeed.z);\n"
    "    float tierAlpha = (tier == 0) ? u_tierAlpha.x : ((tier == 1) ? u_tierAlpha.y : u_tierAlpha.z);\n"
    "\n"
    "    float speedMult = 0.80 + 0.45 * fract(randInfo * 17.3);\n"
    "    vec3 baseWorld = vec3(\n"
    "        seed.x * boxW + u_windVel.x * u_time,\n"
    "        seed.y * boxW + u_windVel.y * u_time,\n"
    "        seed.z * boxH - fallSpeed * speedMult * u_time\n"
    "    );\n"
    "    vec3 boxSize = vec3(boxW, boxW, boxH);\n"
    "    vec3 halfBox = boxSize * 0.5;\n"
    "    vec3 rel = mod(baseWorld - u_camPos + halfBox, boxSize) - halfBox;\n"
    "    vec3 centerPos = u_camPos + rel;\n"
    "\n"
    "    float camDist = length(rel);\n"
    "    float nearFade = smoothstep(14.0, 34.0, camDist);\n"
    "    vec2 edgeXY = smoothstep(0.98, 0.72, abs(rel.xy) / max(halfBox.xy, vec2(1.0)));\n"
    "    float edgeZ = smoothstep(0.98, 0.72, abs(rel.z) / max(halfBox.z, 1.0));\n"
    "    float boxEdgeFade = edgeXY.x * edgeXY.y * edgeZ;\n"
    "\n"
    "    vec3 vel = vec3(u_windVel.x, u_windVel.y, -fallSpeed * speedMult);\n"
    "    vec3 velDir = normalize(vel);\n"
    "    vec3 viewDir = (camDist > 0.001) ? (rel / camDist) : vec3(1.0, 0.0, 0.0);\n"
    "    vec3 rawSide = cross(velDir, rel);\n"
    "    float sideLen = length(rawSide);\n"
    "    vec3 sideDir;\n"
    "    if (sideLen < 0.001) {\n"
    "        vec3 refAxis = (abs(velDir.z) < 0.99) ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);\n"
    "        sideDir = normalize(cross(velDir, refAxis));\n"
    "    } else {\n"
    "        sideDir = rawSide / sideLen;\n"
    "    }\n"
    "\n"
    "    float viewAlign = abs(dot(velDir, viewDir));\n"
    "    float foreshortenFade = smoothstep(0.995, 0.84, viewAlign);\n"
    "    float scale = clamp(u_dropScale, 0.5, 2.0);\n"
    "    float effWidth = dropW * scale * (0.75 + 0.45 * fract(randInfo * 13.7));\n"
    "    float effLen = dropL * scale * (0.65 + 0.55 * fract(randInfo * 29.1));\n"
    "    effLen = mix(effWidth * 2.2, effLen, smoothstep(0.995, 0.85, viewAlign));\n"
    "\n"
    "    vec3 worldPos = centerPos + sideDir * (info.x * effWidth * 0.5) + velDir * (info.y * effLen * 0.5);\n"
    "    v_worldPos = worldPos;\n"
    "    v_quadUV = info.xy;\n"
    "    v_fade = nearFade * boxEdgeFade * tierAlpha * (0.35 + 0.65 * foreshortenFade);\n"
    "    v_rand = randInfo;\n"
    "    gl_Position = u_viewProj * vec4(worldPos, 1.0);\n"
    "}\n";

static const char* g_szRainDropFS =
    "#version 120\n"
    "uniform vec2 u_targetSize;\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform sampler2D u_roofMapTex;\n"
    "uniform vec2 u_roofOriginXY;\n"
    "uniform float u_roofInvSize;\n"
    "uniform int u_roofClip;\n"
    "uniform float u_alpha;\n"
    "uniform float u_lightning;\n"
    "\n"
    "varying vec3 v_worldPos;\n"
    "varying vec2 v_quadUV;\n"
    "varying float v_fade;\n"
    "varying float v_rand;\n"
    "\n"
    "void main() {\n"
    "    if (v_fade <= 0.002) discard;\n"
    "    vec2 screenUV = gl_FragCoord.xy / max(u_targetSize, vec2(1.0));\n"
    "    if (texture2D(u_skyMaskTex, screenUV).b > 0.5) discard;\n"
    "\n"
    "    float sceneDepth = texture2D(u_depthTex, screenUV).r;\n"
    "    if (gl_FragCoord.z > sceneDepth + 0.000015) discard;\n"
    "\n"
    "    if (u_roofClip != 0) {\n"
    "        vec2 ruv = (v_worldPos.xy - u_roofOriginXY) * u_roofInvSize;\n"
    "        if (ruv.x >= 0.005 && ruv.x <= 0.995 && ruv.y >= 0.005 && ruv.y <= 0.995) {\n"
    "            vec2 roof = texture2D(u_roofMapTex, ruv).rg;\n"
    "            if (roof.g < 0.5) discard;\n"
    "            if (roof.g >= 1.5 && v_worldPos.z < roof.r + 2.0) discard;\n"
    "            if (roof.g >= 0.5 && roof.g < 1.5 && v_worldPos.z < roof.r - 18.0) discard;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    float dx = v_quadUV.x;\n"
    "    float core = exp(-dx * dx * 4.2);\n"
    "    float t = v_quadUV.y * 0.5 + 0.5;\n"
    "    float vProfile = smoothstep(0.0, 0.72, t) * smoothstep(1.0, 0.86, t);\n"
    "    float tipGlint = smoothstep(0.68, 0.90, t) * smoothstep(1.0, 0.90, t) * 0.45;\n"
    "    float streak = core * (vProfile + tipGlint * core);\n"
    "    float totalA = streak * v_fade * u_alpha * (0.65 + 0.35 * fract(v_rand * 23.7));\n"
    "    if (totalA < 0.004) discard;\n"
    "\n"
    "    vec3 rainCol = mix(vec3(0.60, 0.70, 0.82), vec3(0.88, 0.93, 1.00), clamp(streak * 0.85, 0.0, 1.0));\n"
    "    rainCol += vec3(0.55, 0.68, 0.95) * (u_lightning * 0.95);\n"
    "    gl_FragColor = vec4(rainCol, clamp(totalA, 0.0, 0.78));\n"
    "}\n";

static const char* g_szSnowShellVS =
    "#version 120\n"
    "uniform mat4 u_viewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform float u_radius;\n"
    "uniform float u_halfH;\n"
    "uniform vec2 u_windTilt;\n"
    "\n"
    "varying vec3 v_worldPos;\n"
    "varying vec2 v_cylUV;\n"
    "varying float v_yNorm;\n"
    "\n"
    "void main() {\n"
    "    vec3 local = gl_Vertex.xyz;\n"
    "    vec2 uv = gl_MultiTexCoord0.xy;\n"
    "    float h = local.z * u_halfH;\n"
    "    vec3 worldPos;\n"
    "    worldPos.x = u_camPos.x + local.x * u_radius - u_windTilt.x * h;\n"
    "    worldPos.y = u_camPos.y + local.y * u_radius - u_windTilt.y * h;\n"
    "    worldPos.z = u_camPos.z + h;\n"
    "    v_worldPos = worldPos;\n"
    "    v_cylUV = vec2(uv.x, worldPos.z / max(u_radius * 2.1, 64.0));\n"
    "    v_yNorm = local.z;\n"
    "    gl_Position = u_viewProj * vec4(worldPos, 1.0);\n"
    "}\n";

static const char* g_szSnowShellFS =
    "#version 120\n"
    "uniform vec2 u_targetSize;\n"
    "uniform float u_time;\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform sampler2D u_roofMapTex;\n"
    "uniform vec2 u_roofOriginXY;\n"
    "uniform float u_roofInvSize;\n"
    "uniform int u_roofClip;\n"
    "uniform float u_layerIdx;\n"
    "uniform float u_cols;\n"
    "uniform float u_speed;\n"
    "uniform float u_density;\n"
    "uniform float u_alpha;\n"
    "uniform float u_flakeScale;\n"
    "uniform float u_blizzard;\n"
    "uniform float u_windStr;\n"
    "\n"
    "varying vec3 v_worldPos;\n"
    "varying vec2 v_cylUV;\n"
    "varying float v_yNorm;\n"
    "\n"
    "vec2 hash22(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.xx + p3.yz) * p3.zy);\n"
    "}\n"
    "\n"
    "float EvalSnowLayer(vec2 cylUV, float cols, float speed, float flakeR, float seedOff, float density, float bokeh) {\n"
    "    // Domain-warped swirling wind gusts so snowflakes drift & dance organically in 3D\n"
    "    float swirl = sin(cylUV.y * 4.5 + u_time * (0.9 + u_blizzard * 0.8) + seedOff) * (0.014 + 0.022 * u_windStr)\n"
    "                + cos(cylUV.x * 12.566 + u_time * 0.65 - cylUV.y * 2.5) * (0.008 + 0.014 * u_windStr);\n"
    "    float windSlide = u_time * (0.025 + 0.085 * u_windStr * (0.5 + u_blizzard)) * (0.8 + 0.35 * fract(seedOff * 0.37));\n"
    "    vec2 uvp = vec2(fract(cylUV.x + swirl + windSlide), cylUV.y);\n"
    "\n"
    "    // Square cells in aspect-matched cylindrical space so flakes are round, never stretched\n"
    "    float rows = cols * 0.34;\n"
    "    vec2 st = vec2(uvp.x * cols, uvp.y * rows + u_time * speed);\n"
    "    vec2 cell = floor(st);\n"
    "    vec2 gv = fract(st) - 0.5;\n"
    "    vec2 rnd = hash22(vec2(mod(cell.x, cols), cell.y) + vec2(seedOff * 9.7, seedOff * 3.1));\n"
    "\n"
    "    // Organic gust density pockets\n"
    "    float gust = 0.60 + 0.40 * sin(cylUV.x * 12.566 + u_time * 0.7 + seedOff) * cos(cylUV.y * 2.2 - u_time * 0.5);\n"
    "    if (rnd.x > clamp(density * gust, 0.12, 0.92)) return 0.0;\n"
    "\n"
    "    // Individual flake flutter inside its cell\n"
    "    float ph = rnd.y * 6.2831853;\n"
    "    vec2 pos = vec2(\n"
    "        (rnd.x - 0.5) * 0.42 + sin(u_time * (1.4 + rnd.y) + ph) * 0.14,\n"
    "        (rnd.y - 0.5) * 0.42 + cos(u_time * (1.1 + rnd.x) + ph) * 0.10\n"
    "    );\n"
    "    vec2 d = gv - pos;\n"
    "    // Slight wind streak elongation in heavy blizzard\n"
    "    d.x /= (1.0 + u_blizzard * 0.45);\n"
    "    float dist = length(d);\n"
    "    float rad = flakeR * (0.55 + 0.85 * fract(rnd.x * 17.3));\n"
    "    if (dist > rad) return 0.0;\n"
    "\n"
    "    float normR = dist / max(rad, 0.001);\n"
    "    // Soft volumetric snow puff + gentle bokeh blur for near foreground flakes\n"
    "    float softDisc = exp(-normR * normR * mix(3.2, 1.8, bokeh));\n"
    "    float crisp = smoothstep(1.0, 0.25, normR);\n"
    "    float shape = mix(crisp * 0.55 + softDisc * 0.45, softDisc * 0.78, bokeh);\n"
    "    return shape * (0.50 + 0.50 * fract(rnd.y * 23.7));\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec2 screenUV = gl_FragCoord.xy / max(u_targetSize, vec2(1.0));\n"
    "    if (texture2D(u_skyMaskTex, screenUV).b > 0.5) discard;\n"
    "\n"
    "    float sceneDepth = texture2D(u_depthTex, screenUV).r;\n"
    "    if (gl_FragCoord.z > sceneDepth + 0.000015) discard;\n"
    "\n"
    "    if (u_roofClip != 0) {\n"
    "        vec2 ruv = (v_worldPos.xy - u_roofOriginXY) * u_roofInvSize;\n"
    "        if (ruv.x >= 0.005 && ruv.x <= 0.995 && ruv.y >= 0.005 && ruv.y <= 0.995) {\n"
    "            vec2 roof = texture2D(u_roofMapTex, ruv).rg;\n"
    "            if (roof.g < 0.5 || v_worldPos.z < roof.r + 2.0) discard;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    float poleFade = smoothstep(0.99, 0.70, abs(v_yNorm));\n"
    "    if (poleFade <= 0.004) discard;\n"
    "\n"
    "    float bokeh = clamp(1.0 - u_layerIdx * 0.65, 0.0, 1.0);\n"
    "    float baseR = mix(0.24, 0.17, u_layerIdx / 3.0) * clamp(u_flakeScale, 0.55, 1.6);\n"
    "    float s1 = EvalSnowLayer(v_cylUV, u_cols, u_speed, baseR, u_layerIdx * 13.7 + 2.3, u_density, bokeh);\n"
    "    float s2 = EvalSnowLayer(v_cylUV + vec2(0.11, 0.31), u_cols * 1.48, u_speed * 0.76, baseR * 0.78, u_layerIdx * 23.1 + 9.1, u_density * 0.85, bokeh * 0.5);\n"
    "    float snow = clamp(s1 + s2 * 0.72, 0.0, 1.2);\n"
    "\n"
    "    // Sweeping windblown blizzard snow-drift veil on far shells\n"
    "    float driftVeil = 0.0;\n"
    "    if (u_layerIdx >= 1.5) {\n"
    "        float g1 = 0.5 + 0.5 * sin(v_cylUV.x * 18.8495 + u_time * (1.2 + u_blizzard * 1.5) + v_cylUV.y * 2.5);\n"
    "        float g2 = 0.5 + 0.5 * cos(v_cylUV.x * 37.6991 - u_time * 0.9 + v_cylUV.y * 4.0);\n"
    "        driftVeil = (0.04 + 0.11 * g1 * g2) * (0.28 + 0.72 * u_blizzard) * smoothstep(1.0, 3.0, u_layerIdx);\n"
    "    }\n"
    "\n"
    "    float totalA = (snow * u_alpha + driftVeil) * poleFade;\n"
    "    if (totalA < 0.006) discard;\n"
    "\n"
    "    vec3 col = mix(vec3(0.84, 0.90, 0.97), vec3(0.97, 0.99, 1.00), clamp(snow, 0.0, 1.0));\n"
    "    gl_FragColor = vec4(col, clamp(totalA, 0.0, 0.85));\n"
    "}\n";

// Post-Sky Crisp Screen-Edge Lens Droplets (reads FINAL graded/sky-replaced image when u_hasColorTex != 0!)
static const char* g_szLensDropsVS =
    "#version 120\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* g_szLensDropsFS =
    "#version 120\n"
    "uniform sampler2D u_colorTex;\n"
    "uniform int u_hasColorTex;\n"
    "uniform vec2 u_screenSize;\n"
    "uniform float u_time;\n"
    "uniform float u_strength;\n"
    "uniform float u_lightning;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "vec2 hash22(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.xx + p3.yz) * p3.zy);\n"
    "}\n"
    "\n"
    "// Returns vec3(offsetX, offsetY, dropMask) for crisp tiny glass droplets\n"
    "vec3 EvalDropLayer(vec2 uv, float cols, float rows, float speed, float seedOff) {\n"
    "    vec2 st = uv * vec2(cols, rows);\n"
    "    float colId = floor(st.x);\n"
    "    vec2 colR = hash22(vec2(colId + seedOff, seedOff * 2.7));\n"
    "    float t = u_time * speed * (0.65 + colR.x * 0.70) + colR.y * 17.0;\n"
    "    // Gravity-slide with brief stick-slip pauses like real water on glass\n"
    "    float slide = t + 0.22 * sin(t * 2.0);\n"
    "    st.y += slide;\n"
    "    vec2 id = floor(st);\n"
    "    vec2 gv = fract(st) - 0.5;\n"
    "    vec2 rnd = hash22(id + vec2(seedOff * 11.3, seedOff * 4.1));\n"
    "    if (rnd.x > 0.58) return vec3(0.0);\n"
    "    float wobble = sin(st.y * 3.1 + rnd.y * 6.283) * 0.10;\n"
    "    vec2 center = vec2((rnd.x - 0.3) * 0.65 + wobble, (rnd.y - 0.5) * 0.40);\n"
    "    vec2 diff = gv - center;\n"
    "    // Subtle vertical teardrop elongation\n"
    "    vec2 q = vec2(diff.x * 1.15, diff.y * 0.85);\n"
    "    float d = length(q);\n"
    "    float rad = 0.14 + 0.08 * fract(rnd.y * 13.1);\n"
    "    float mask = smoothstep(rad, rad * 0.45, d);\n"
    "    // Tiny static trail beads left behind sliding drop\n"
    "    vec2 trailGV = vec2(gv.x - center.x, fract(gv.y * 3.0) - 0.5);\n"
    "    float trailMask = smoothstep(0.055, 0.02, length(trailGV)) * smoothstep(center.y, center.y + 0.35, gv.y) * 0.55;\n"
    "    float totalM = clamp(mask + trailMask, 0.0, 1.0);\n"
    "    vec2 normal2 = (d > 0.001) ? (q / max(rad, 0.01)) : vec2(0.0);\n"
    "    return vec3(normal2 * mask + trailGV * 4.0 * trailMask, totalM);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    float aspect = u_screenSize.x / max(u_screenSize.y, 1.0);\n"
    "    vec2 centered = (v_uv - vec2(0.5)) * vec2(aspect, 1.0);\n"
    "    // Guaranteed 100% clear center around crosshair for crisp aiming\n"
    "    float edgeMask = smoothstep(0.46, 0.84, length(centered));\n"
    "\n"
    "    vec3 baseCol = (u_hasColorTex != 0) ? texture2D(u_colorTex, v_uv).rgb : vec3(0.0);\n"
    "    if (edgeMask <= 0.002 || u_strength <= 0.005) {\n"
    "        if (u_hasColorTex != 0) gl_FragColor = vec4(baseCol, 1.0);\n"
    "        else discard;\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    vec3 l1 = EvalDropLayer(v_uv, 20.0 * aspect, 11.0, 0.32, 1.3);\n"
    "    vec3 l2 = EvalDropLayer(v_uv + vec2(0.17, 0.41), 34.0 * aspect, 19.0, 0.16, 7.9);\n"
    "    vec2 nOff = (l1.xy * 0.0065 + l2.xy * 0.0032) * edgeMask * u_strength;\n"
    "    float dropM = clamp((l1.z + l2.z * 0.7) * edgeMask * clamp(u_strength, 0.0, 1.25), 0.0, 1.0);\n"
    "\n"
    "    // Pinpoint glass specular highlight at top-left of each bead + subtle refracted bottom shadow\n"
    "    float rimSpec = pow(clamp(dot(normalize(l1.xy + l2.xy + vec2(0.0001)), vec2(-0.45, 0.89)), 0.0, 1.0), 5.0) * dropM;\n"
    "    float bottomShade = clamp(dot(l1.xy + l2.xy, vec2(0.0, -1.0)), 0.0, 1.0) * dropM * 0.16;\n"
    "    vec3 specCol = vec3(0.76, 0.84, 0.94) * (rimSpec * (0.28 + u_lightning * 0.45));\n"
    "\n"
    "    if (u_hasColorTex != 0) {\n"
    "        if (dropM > 0.01) {\n"
    "            vec3 refr = texture2D(u_colorTex, clamp(v_uv - nOff, vec2(0.002), vec2(0.998))).rgb;\n"
    "            vec3 bead = refr * (1.03 - bottomShade) + specCol;\n"
    "            baseCol = mix(baseCol, bead, dropM * 0.85);\n"
    "        }\n"
    "        gl_FragColor = vec4(clamp(baseCol, 0.0, 1.0), 1.0);\n"
    "    } else {\n"
    "        if (dropM < 0.02) discard;\n"
    "        vec3 glassCol = mix(vec3(0.12, 0.16, 0.22), vec3(0.82, 0.90, 0.98), clamp(rimSpec * 2.2, 0.0, 1.0));\n"
    "        gl_FragColor = vec4(glassCol + specCol, clamp(dropM * 0.28 + rimSpec * 0.32, 0.0, 0.50));\n"
    "    }\n"
    "}\n";

// =============================================================================
// Shader & VBO Helpers
// =============================================================================

static GLuint CompileWeatherShader(GLenum type, const char* src)
{
    GLuint sh = pglCreateShader(type);
    if (!sh) return 0;
    pglShaderSource(sh, 1, &src, NULL);
    pglCompileShader(sh);
    GLint ok = 0;
    pglGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        pglDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint LinkWeatherProgram(const char* vsSrc, const char* fsSrc)
{
    GLuint vs = CompileWeatherShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = CompileWeatherShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs)
    {
        if (vs) pglDeleteShader(vs);
        if (fs) pglDeleteShader(fs);
        return 0;
    }
    GLuint prog = pglCreateProgram();
    pglAttachShader(prog, vs);
    pglAttachShader(prog, fs);
    pglLinkProgram(prog);
    pglDeleteShader(vs);
    pglDeleteShader(fs);
    GLint ok = 0;
    pglGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        pglDeleteProgram(prog);
        return 0;
    }
    return prog;
}

static GLuint BuildCylinderShellVBO(void)
{
    if (!pglGenBuffers_w || !pglBindBuffer_w || !pglBufferData_w)
        return 0;

    ShellVert* verts = (ShellVert*)malloc((size_t)kCylVertCount * sizeof(ShellVert));
    if (!verts)
        return 0;

    // 6 elevation bands from -1.0 to +1.0, gently tapering inward at the extreme top/bottom
    // so looking straight up at the sky has continuous seamless precipitation with no circular gap
    static const float kRingY[7] = { -1.00f, -0.78f, -0.40f, 0.00f, 0.40f, 0.78f, 1.00f };
    static const float kRingRad[7] = { 0.35f, 0.92f, 1.00f, 1.00f, 1.00f, 0.92f, 0.35f };

    int idx = 0;
    for (int r = 0; r < kCylRings; r++)
    {
        float y0 = kRingY[r];
        float y1 = kRingY[r + 1];
        float rScale0 = kRingRad[r];
        float rScale1 = kRingRad[r + 1];

        for (int s = 0; s < kCylSegs; s++)
        {
            float u0 = (float)s / (float)kCylSegs;
            float u1 = (float)(s + 1) / (float)kCylSegs;
            float a0 = u0 * 6.283185307f;
            float a1 = u1 * 6.283185307f;
            float c0 = cosf(a0), s0 = sinf(a0);
            float c1 = cosf(a1), s1 = sinf(a1);

            ShellVert v00 = { c0 * rScale0, s0 * rScale0, y0, u0, y0 };
            ShellVert v10 = { c1 * rScale0, s1 * rScale0, y0, u1, y0 };
            ShellVert v11 = { c1 * rScale1, s1 * rScale1, y1, u1, y1 };
            ShellVert v01 = { c0 * rScale1, s0 * rScale1, y1, u0, y1 };

            verts[idx++] = v00;
            verts[idx++] = v10;
            verts[idx++] = v11;
            verts[idx++] = v00;
            verts[idx++] = v11;
            verts[idx++] = v01;
        }
    }

    GLint prevVBO = 0;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevVBO);

    GLuint vbo = 0;
    pglGenBuffers_w(1, &vbo);
    pglBindBuffer_w(GL_ARRAY_BUFFER, vbo);
    pglBufferData_w(GL_ARRAY_BUFFER, (ptrdiff_t)((size_t)kCylVertCount * sizeof(ShellVert)), verts, GL_STATIC_DRAW);
    pglBindBuffer_w(GL_ARRAY_BUFFER, (GLuint)prevVBO);

    free(verts);
    return vbo;
}

static GLuint BuildRainDropVBO(void)
{
    if (!pglGenBuffers_w || !pglBindBuffer_w || !pglBufferData_w)
        return 0;

    RainVert* verts = (RainVert*)malloc((size_t)kRainVertCount * sizeof(RainVert));
    if (!verts)
        return 0;

    uint32_t rng = 0x51A7F329u;
    auto NextRand = [&rng]() -> float {
        rng = rng * 1664525u + 1013904223u;
        return (float)((rng >> 8) & 0xFFFFFFu) / 16777216.0f;
    };

    static const float kCorners[4][2] = {
        { -1.0f, -1.0f },
        {  1.0f, -1.0f },
        {  1.0f,  1.0f },
        { -1.0f,  1.0f }
    };

    int vIdx = 0;
    for (int i = 0; i < kRainDropCount; i++)
    {
        float tierIdx = 2.0f;
        if (i < kRainTier0Count)
            tierIdx = 0.0f;
        else if (i < kRainTier0Count + kRainTier1Count)
            tierIdx = 1.0f;

        float sx = NextRand();
        float sy = NextRand();
        float sz = NextRand();
        float rInfo = NextRand();

        RainVert q[4];
        for (int c = 0; c < 4; c++)
        {
            q[c].seedX = sx;
            q[c].seedY = sy;
            q[c].seedZ = sz;
            q[c].cornerU = kCorners[c][0];
            q[c].cornerV = kCorners[c][1];
            q[c].randInfo = rInfo;
            q[c].tierIdx = tierIdx;
        }

        verts[vIdx++] = q[0];
        verts[vIdx++] = q[1];
        verts[vIdx++] = q[2];
        verts[vIdx++] = q[0];
        verts[vIdx++] = q[2];
        verts[vIdx++] = q[3];
    }

    GLint prevVBO = 0;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevVBO);

    GLuint vbo = 0;
    pglGenBuffers_w(1, &vbo);
    pglBindBuffer_w(GL_ARRAY_BUFFER, vbo);
    pglBufferData_w(GL_ARRAY_BUFFER, (ptrdiff_t)((size_t)kRainVertCount * sizeof(RainVert)), verts, GL_STATIC_DRAW);
    pglBindBuffer_w(GL_ARRAY_BUFFER, (GLuint)prevVBO);

    free(verts);
    return vbo;
}

static bool EnsureWeatherGLInit(void)
{
    if (s_bWeatherGLInit)
        return (s_uiRainDropProg != 0 && s_uiSnowShellProg != 0 && s_uiRoofTex != 0);

    if (!GL_InitExtensions())
        return false;

    pglGenBuffers_w = (PFNGLGENBUFFERSPROC)wglGetProcAddress("glGenBuffers");
    if (!pglGenBuffers_w) pglGenBuffers_w = (PFNGLGENBUFFERSPROC)wglGetProcAddress("glGenBuffersARB");
    pglBindBuffer_w = (PFNGLBINDBUFFERPROC)wglGetProcAddress("glBindBuffer");
    if (!pglBindBuffer_w) pglBindBuffer_w = (PFNGLBINDBUFFERPROC)wglGetProcAddress("glBindBufferARB");
    pglBufferData_w = (PFNGLBUFFERDATAPROC)wglGetProcAddress("glBufferData");
    if (!pglBufferData_w) pglBufferData_w = (PFNGLBUFFERDATAPROC)wglGetProcAddress("glBufferDataARB");
    pglDeleteBuffers_w = (PFNGLDELETEBUFFERSPROC)wglGetProcAddress("glDeleteBuffers");
    if (!pglDeleteBuffers_w) pglDeleteBuffers_w = (PFNGLDELETEBUFFERSPROC)wglGetProcAddress("glDeleteBuffersARB");

    if (!pglGenBuffers_w || !pglBindBuffer_w || !pglBufferData_w)
        return false;

    s_bWeatherGLInit = true;

    // 1. Create 96x96 RG32F Top-Down Roof Height Map with GL_NEAREST (ZERO interpolation bleed into rooms!)
    for (int i = 0; i < kRoofGridSize * kRoofGridSize; i++)
    {
        s_RoofData[i * 2 + 0] = -4096.0f;
        s_RoofData[i * 2 + 1] = 1.0f;
    }

    glPushAttrib(GL_TEXTURE_BIT);
    glGenTextures(1, &s_uiRoofTex);
    glBindTexture(GL_TEXTURE_2D, s_uiRoofTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, kRoofGridSize, kRoofGridSize, 0, GL_RG, GL_FLOAT, s_RoofData);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPopAttrib();

    // 2. Build static 3D cylinder shell VBO & world-space 3D raindrop VBO in VRAM
    s_uiShellVBO = BuildCylinderShellVBO();
    s_uiRainDropVBO = BuildRainDropVBO();

    // 3. Compile & link GPU weather programs
    s_uiRainDropProg = LinkWeatherProgram(g_szRainDropVS, g_szRainDropFS);
    if (s_uiRainDropProg)
    {
        u_rd_viewProj = pglGetUniformLocation(s_uiRainDropProg, "u_viewProj");
        u_rd_camPos = pglGetUniformLocation(s_uiRainDropProg, "u_camPos");
        u_rd_time = pglGetUniformLocation(s_uiRainDropProg, "u_time");
        u_rd_targetSize = pglGetUniformLocation(s_uiRainDropProg, "u_targetSize");
        u_rd_depthTex = pglGetUniformLocation(s_uiRainDropProg, "u_depthTex");
        u_rd_skyMaskTex = pglGetUniformLocation(s_uiRainDropProg, "u_skyMaskTex");
        u_rd_roofTex = pglGetUniformLocation(s_uiRainDropProg, "u_roofMapTex");
        u_rd_roofOrigin = pglGetUniformLocation(s_uiRainDropProg, "u_roofOriginXY");
        u_rd_roofInvSize = pglGetUniformLocation(s_uiRainDropProg, "u_roofInvSize");
        u_rd_roofClip = pglGetUniformLocation(s_uiRainDropProg, "u_roofClip");
        u_rd_density = pglGetUniformLocation(s_uiRainDropProg, "u_density");
        u_rd_alpha = pglGetUniformLocation(s_uiRainDropProg, "u_alpha");
        u_rd_lightning = pglGetUniformLocation(s_uiRainDropProg, "u_lightning");
        u_rd_dropScale = pglGetUniformLocation(s_uiRainDropProg, "u_dropScale");
        u_rd_windVel = pglGetUniformLocation(s_uiRainDropProg, "u_windVel");
        u_rd_tierBoxW = pglGetUniformLocation(s_uiRainDropProg, "u_tierBoxW");
        u_rd_tierBoxH = pglGetUniformLocation(s_uiRainDropProg, "u_tierBoxH");
        u_rd_tierWidth = pglGetUniformLocation(s_uiRainDropProg, "u_tierWidth");
        u_rd_tierLength = pglGetUniformLocation(s_uiRainDropProg, "u_tierLength");
        u_rd_tierFallSpeed = pglGetUniformLocation(s_uiRainDropProg, "u_tierFallSpeed");
        u_rd_tierAlpha = pglGetUniformLocation(s_uiRainDropProg, "u_tierAlpha");
    }

    s_uiSnowShellProg = LinkWeatherProgram(g_szSnowShellVS, g_szSnowShellFS);
    if (s_uiSnowShellProg)
    {
        u_ss_viewProj = pglGetUniformLocation(s_uiSnowShellProg, "u_viewProj");
        u_ss_camPos = pglGetUniformLocation(s_uiSnowShellProg, "u_camPos");
        u_ss_radius = pglGetUniformLocation(s_uiSnowShellProg, "u_radius");
        u_ss_halfH = pglGetUniformLocation(s_uiSnowShellProg, "u_halfH");
        u_ss_windTilt = pglGetUniformLocation(s_uiSnowShellProg, "u_windTilt");
        u_ss_time = pglGetUniformLocation(s_uiSnowShellProg, "u_time");
        u_ss_targetSize = pglGetUniformLocation(s_uiSnowShellProg, "u_targetSize");
        u_ss_depthTex = pglGetUniformLocation(s_uiSnowShellProg, "u_depthTex");
        u_ss_skyMaskTex = pglGetUniformLocation(s_uiSnowShellProg, "u_skyMaskTex");
        u_ss_roofTex = pglGetUniformLocation(s_uiSnowShellProg, "u_roofMapTex");
        u_ss_roofOrigin = pglGetUniformLocation(s_uiSnowShellProg, "u_roofOriginXY");
        u_ss_roofInvSize = pglGetUniformLocation(s_uiSnowShellProg, "u_roofInvSize");
        u_ss_roofClip = pglGetUniformLocation(s_uiSnowShellProg, "u_roofClip");
        u_ss_layerIdx = pglGetUniformLocation(s_uiSnowShellProg, "u_layerIdx");
        u_ss_cols = pglGetUniformLocation(s_uiSnowShellProg, "u_cols");
        u_ss_speed = pglGetUniformLocation(s_uiSnowShellProg, "u_speed");
        u_ss_density = pglGetUniformLocation(s_uiSnowShellProg, "u_density");
        u_ss_alpha = pglGetUniformLocation(s_uiSnowShellProg, "u_alpha");
        u_ss_flakeScale = pglGetUniformLocation(s_uiSnowShellProg, "u_flakeScale");
        u_ss_blizzard = pglGetUniformLocation(s_uiSnowShellProg, "u_blizzard");
        u_ss_windStr = pglGetUniformLocation(s_uiSnowShellProg, "u_windStr");
    }

    s_uiLensProg = LinkWeatherProgram(g_szLensDropsVS, g_szLensDropsFS);
    if (s_uiLensProg)
    {
        u_ld_colorTex = pglGetUniformLocation(s_uiLensProg, "u_colorTex");
        u_ld_hasColorTex = pglGetUniformLocation(s_uiLensProg, "u_hasColorTex");
        u_ld_screenSize = pglGetUniformLocation(s_uiLensProg, "u_screenSize");
        u_ld_time = pglGetUniformLocation(s_uiLensProg, "u_time");
        u_ld_strength = pglGetUniformLocation(s_uiLensProg, "u_strength");
        u_ld_lightning = pglGetUniformLocation(s_uiLensProg, "u_lightning");
    }

    return (s_uiRainDropProg != 0 && s_uiSnowShellProg != 0 && s_uiRoofTex != 0);
}

// =============================================================================
// Top-Down 96x96 Roof Height Map (PM_STUDIO_IGNORE — catches worldspawn & func_wall roofs!)
// =============================================================================

static bool IsTraceHitSky(const pmtrace_t& tr, float start[3], float end[3])
{
    if (tr.fraction >= 0.999f)
        return true;

    if (gEngfuncs.PM_PointContents)
    {
        float probe[3] = { tr.endpos[0], tr.endpos[1], tr.endpos[2] + 4.0f };
        if (gEngfuncs.PM_PointContents(probe, NULL) == CONTENTS_SKY)
            return true;
        probe[2] = tr.endpos[2] + 1.0f;
        if (gEngfuncs.PM_PointContents(probe, NULL) == CONTENTS_SKY)
            return true;
    }

    if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_TraceTexture)
    {
        const char* tex = gEngfuncs.pEventAPI->EV_TraceTexture(0, start, end);
        if (tex && (strstr(tex, "sky") || strstr(tex, "SKY") || strstr(tex, "Sky")))
            return true;
    }
    return false;
}

// Finds the EXACT highest solid surface exposed to open sky at column (wx, wy).
// Independent of player elevation (camZ) — eliminates leaks in tunnels, rooms, & under bridges!
static void TraceColumnTopDownSurface(float wx, float wy, float camZ, float* outSurfaceZ, float* outSkyOpen)
{
    // Step 1: Fast BSP leaf scan top-down (PM_PointContents ~10ns) to locate highest open air under sky.
    // Snap Z bounds to fixed 24u world multiples so vertical probe phase never shifts with player camZ/viewbob.
    float topZ = ceilf((camZ + 2048.0f) / 24.0f) * 24.0f;
    float botZ = floorf((camZ - 640.0f) / 24.0f) * 24.0f;
    if (topZ > 3912.0f) topZ = 3912.0f;
    if (botZ < -3912.0f) botZ = -3912.0f;

    bool anyEmpty = false;
    bool seenSky = false;
    bool hasSkyBottom = false;
    float skyBottomZ = 0.0f;
    bool foundSkyAir = false;
    float airZ = 0.0f;

    for (float z = topZ; z >= botZ; z -= 24.0f)
    {
        float p[3] = { wx, wy, z };
        int c = gEngfuncs.PM_PointContents(p, NULL);
        if (c == CONTENTS_SKY)
        {
            seenSky = true;
            continue;
        }
        if (c == CONTENTS_SOLID)
        {
            if (seenSky && !hasSkyBottom)
            {
                float sb = z;
                for (float rz = z + 4.0f; rz <= z + 24.0f && rz <= topZ; rz += 4.0f)
                {
                    float rp[3] = { wx, wy, rz };
                    if (gEngfuncs.PM_PointContents(rp, NULL) == CONTENTS_SKY)
                    {
                        sb = rz;
                        break;
                    }
                    sb = rz;
                }
                skyBottomZ = sb;
                hasSkyBottom = true;
            }
            continue;
        }

        anyEmpty = true;
        airZ = z;
        for (float rz = z + 4.0f; rz <= z + 20.0f && rz <= topZ; rz += 4.0f)
        {
            float rp[3] = { wx, wy, rz };
            int rc = gEngfuncs.PM_PointContents(rp, NULL);
            if (rc != CONTENTS_SOLID && rc != CONTENTS_SKY)
                airZ = rz;
            else
                break;
        }
        foundSkyAir = true;
        break;
    }

    if (!foundSkyAir)
    {
        if (anyEmpty)
        {
            *outSurfaceZ = 8192.0f;
            *outSkyOpen = 0.0f;
        }
        else
        {
            // 100% solid outer map void outside skybox: keep sky-high rain above perimeter walls continuous
            *outSurfaceZ = -4096.0f;
            *outSkyOpen = 1.0f;
        }
        return;
    }

    // Step 2: Confirm open sky above highest air point using PM_STUDIO_IGNORE (includes func_wall roofs!)
    float startUp[3] = { wx, wy, airZ };
    float endUp[3] = { wx, wy, airZ + 2048.0f };
    pmtrace_t trUp;
    memset(&trUp, 0, sizeof(trUp));
    gEngfuncs.pEventAPI->EV_PlayerTrace(startUp, endUp, PM_STUDIO_IGNORE, -1, &trUp);

    if (!IsTraceHitSky(trUp, startUp, endUp))
    {
        if (hasSkyBottom)
        {
            // Solid roof/tunnel ceiling sitting directly beneath CONTENTS_SKY (e.g. CT spawn roof, dust2 tunnels)
            *outSurfaceZ = skyBottomZ;
            *outSkyOpen = 2.0f;
        }
        else
        {
            // Enclosed indoor pocket with solid ceiling and no sky above
            *outSurfaceZ = 8192.0f;
            *outSkyOpen = 0.0f;
        }
        return;
    }

    // Step 3: Trace STRAIGHT DOWN from right underneath the sky brush to find the exact physical roof/ground surface
    float dropStartZ = (trUp.fraction < 0.999f) ? (trUp.endpos[2] - 4.0f) : (airZ + 256.0f);
    if (dropStartZ < airZ) dropStartZ = airZ;
    float startDown[3] = { wx, wy, dropStartZ };
    float endDown[3] = { wx, wy, dropStartZ - 4096.0f };
    pmtrace_t trDown;
    memset(&trDown, 0, sizeof(trDown));
    gEngfuncs.pEventAPI->EV_PlayerTrace(startDown, endDown, PM_STUDIO_IGNORE, -1, &trDown);

    if (trDown.startsolid)
    {
        startDown[2] = airZ;
        endDown[2] = airZ - 4096.0f;
        memset(&trDown, 0, sizeof(trDown));
        gEngfuncs.pEventAPI->EV_PlayerTrace(startDown, endDown, PM_STUDIO_IGNORE, -1, &trDown);
    }

    if (trDown.fraction < 0.999f)
    {
        float topSurfZ = trDown.endpos[2];
        bool hasOverhang = false;
        for (float pz = topSurfZ - 10.0f; pz >= botZ; pz -= 24.0f)
        {
            float pp[3] = { wx, wy, pz };
            int pc = gEngfuncs.PM_PointContents(pp, NULL);
            if (pc == CONTENTS_SOLID || pc == CONTENTS_SKY)
                continue;
            if (trDown.ent != 0)
            {
                // Verify real open air underneath brush entities (ignores solid interior of grounded func_wall crates)
                pmtrace_t trProbe;
                memset(&trProbe, 0, sizeof(trProbe));
                gEngfuncs.pEventAPI->EV_PlayerTrace(pp, pp, PM_STUDIO_IGNORE, -1, &trProbe);
                if (trProbe.startsolid || trProbe.allsolid)
                    continue;
            }
            hasOverhang = true;
            break;
        }
        *outSurfaceZ = topSurfZ;
        *outSkyOpen = hasOverhang ? 2.0f : 1.0f;
    }
    else
    {
        *outSurfaceZ = -4096.0f;
        *outSkyOpen = 1.0f;
    }
}

static void UpdateRoofHeightMapAndExposure(const float camPos[3], float dt)
{
    if (!gEngfuncs.pEventAPI || !gEngfuncs.pEventAPI->EV_PlayerTrace || !gEngfuncs.PM_PointContents)
    {
        s_flCamExposure = 1.0f;
        return;
    }

    if (!g_Settings.weather_roof_clip)
    {
        float alpha = 1.0f - expf(-dt * 6.0f);
        s_flCamExposure += (1.0f - s_flCamExposure) * alpha;
        return;
    }

    const char* levelName = gEngfuncs.pfnGetLevelName ? gEngfuncs.pfnGetLevelName() : "";
    if (!levelName || levelName[0] == '\0')
        return;

    if (strcmp(levelName, s_szLastMapName) != 0)
    {
        strncpy(s_szLastMapName, levelName, sizeof(s_szLastMapName) - 1);
        s_szLastMapName[sizeof(s_szLastMapName) - 1] = '\0';
        s_bRoofGridInitialized = false;
        s_bRoofInitialSweepDone = false;
        s_iRoofSweepRow = 0;
    }

    int targetCellX = (int)floorf(camPos[0] / kRoofCellStep) - (kRoofGridSize / 2);
    int targetCellY = (int)floorf(camPos[1] / kRoofCellStep) - (kRoofGridSize / 2);

    gEngfuncs.pEventAPI->EV_PushPMStates();
    gEngfuncs.pEventAPI->EV_SetSolidPlayers(-1);
    gEngfuncs.pEventAPI->EV_SetTraceHull(2); // Point hull

    // 1. 5-ray camera sky exposure using PM_STUDIO_IGNORE (catches func_wall overhangs/doors too!)
    {
        static const float kOffsets[5][2] = {
            {   0.0f,   0.0f },
            {  40.0f,   0.0f },
            { -40.0f,   0.0f },
            {   0.0f,  40.0f },
            {   0.0f, -40.0f }
        };
        float skyHits = 0.0f;
        for (int i = 0; i < 5; i++)
        {
            float s[3] = { camPos[0] + kOffsets[i][0], camPos[1] + kOffsets[i][1], camPos[2] + 6.0f };
            if (i > 0 && gEngfuncs.PM_PointContents(s, NULL) == CONTENTS_SOLID)
                continue;
            float e[3] = { s[0], s[1], s[2] + 4096.0f };
            pmtrace_t tr;
            memset(&tr, 0, sizeof(tr));
            gEngfuncs.pEventAPI->EV_PlayerTrace(s, e, PM_STUDIO_IGNORE, -1, &tr);
            if (IsTraceHitSky(tr, s, e))
                skyHits += (i == 0) ? 2.0f : 1.0f;
        }
        float rawExp = ClampFloat(skyHits / 6.0f, 0.0f, 1.0f);
        float speed = (rawExp > s_flCamExposure) ? 3.8f : 2.4f;
        float alpha = 1.0f - expf(-dt * speed);
        s_flCamExposure += (rawExp - s_flCamExposure) * alpha;
    }

    // 2. Initialize, shift, or sweep 96x96 Top-Down Roof Height Map
    bool fullUpload = false;
    int dirtyRowStart = -1;
    int dirtyRowCount = 0;

    if (!s_bRoofGridInitialized ||
        abs(targetCellX - s_iRoofOriginCellX) >= kRoofGridSize / 2 ||
        abs(targetCellY - s_iRoofOriginCellY) >= kRoofGridSize / 2)
    {
        s_iRoofOriginCellX = targetCellX;
        s_iRoofOriginCellY = targetCellY;
        s_bRoofGridInitialized = true;
        s_bRoofInitialSweepDone = false;
        s_iRoofSweepRow = 0;

        for (int i = 0; i < kRoofGridSize * kRoofGridSize; i++)
        {
            s_RoofData[i * 2 + 0] = camPos[2] - 256.0f;
            s_RoofData[i * 2 + 1] = 1.0f;
        }
        // Immediately populate inner 48x48 (~1152x1152 units around camera) on first frame
        int half = kRoofGridSize / 2;
        for (int y = half - 24; y < half + 24; y++)
        {
            float wy = ((float)(s_iRoofOriginCellY + y) + 0.5f) * kRoofCellStep;
            for (int x = half - 24; x < half + 24; x++)
            {
                float wx = ((float)(s_iRoofOriginCellX + x) + 0.5f) * kRoofCellStep;
                float rz = -4096.0f, so = 1.0f;
                TraceColumnTopDownSurface(wx, wy, camPos[2], &rz, &so);
                s_RoofData[(y * kRoofGridSize + x) * 2 + 0] = rz;
                s_RoofData[(y * kRoofGridSize + x) * 2 + 1] = so;
            }
        }
        fullUpload = true;
    }
    else
    {
        int dx = targetCellX - s_iRoofOriginCellX;
        int dy = targetCellY - s_iRoofOriginCellY;
        if (dx != 0 || dy != 0)
        {
            static float s_TempBuf[96 * 96 * 2];
            for (int y = 0; y < kRoofGridSize; y++)
            {
                int srcY = y + dy;
                for (int x = 0; x < kRoofGridSize; x++)
                {
                    int srcX = x + dx;
                    int dstIdx = (y * kRoofGridSize + x) * 2;
                    if (srcX >= 0 && srcX < kRoofGridSize && srcY >= 0 && srcY < kRoofGridSize)
                    {
                        int srcIdx = (srcY * kRoofGridSize + srcX) * 2;
                        s_TempBuf[dstIdx + 0] = s_RoofData[srcIdx + 0];
                        s_TempBuf[dstIdx + 1] = s_RoofData[srcIdx + 1];
                    }
                    else
                    {
                        float wx = ((float)(targetCellX + x) + 0.5f) * kRoofCellStep;
                        float wy = ((float)(targetCellY + y) + 0.5f) * kRoofCellStep;
                        float rz = -4096.0f, so = 1.0f;
                        TraceColumnTopDownSurface(wx, wy, camPos[2], &rz, &so);
                        s_TempBuf[dstIdx + 0] = rz;
                        s_TempBuf[dstIdx + 1] = so;
                    }
                }
            }
            memcpy(s_RoofData, s_TempBuf, sizeof(s_RoofData));
            s_iRoofOriginCellX = targetCellX;
            s_iRoofOriginCellY = targetCellY;
            fullUpload = true;
        }

        // Amortized sweep continues even during dx/dy shifts (8 rows/frame initial pass, 3 rows/frame ongoing)
        int sweepCount = s_bRoofInitialSweepDone ? 3 : 8;
        int sweepStart = s_iRoofSweepRow;
        for (int r = 0; r < sweepCount; r++)
        {
            int y = (sweepStart + r) % kRoofGridSize;
            float wy = ((float)(s_iRoofOriginCellY + y) + 0.5f) * kRoofCellStep;
            for (int x = 0; x < kRoofGridSize; x++)
            {
                float wx = ((float)(s_iRoofOriginCellX + x) + 0.5f) * kRoofCellStep;
                float rz = -4096.0f, so = 1.0f;
                TraceColumnTopDownSurface(wx, wy, camPos[2], &rz, &so);
                s_RoofData[(y * kRoofGridSize + x) * 2 + 0] = rz;
                s_RoofData[(y * kRoofGridSize + x) * 2 + 1] = so;
            }
        }
        if (sweepStart + sweepCount >= kRoofGridSize)
            s_bRoofInitialSweepDone = true;
        s_iRoofSweepRow = (sweepStart + sweepCount) % kRoofGridSize;
        if (!fullUpload)
        {
            dirtyRowStart = sweepStart;
            dirtyRowCount = sweepCount;
        }
    }

    gEngfuncs.pEventAPI->EV_PopPMStates();

    if (s_uiRoofTex != 0)
    {
        glPushAttrib(GL_TEXTURE_BIT);
        glBindTexture(GL_TEXTURE_2D, s_uiRoofTex);
        if (fullUpload)
        {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kRoofGridSize, kRoofGridSize, GL_RG, GL_FLOAT, s_RoofData);
        }
        else if (dirtyRowStart >= 0 && dirtyRowCount > 0)
        {
            for (int r = 0; r < dirtyRowCount; r++)
            {
                int y = (dirtyRowStart + r) % kRoofGridSize;
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y, kRoofGridSize, 1, GL_RG, GL_FLOAT, &s_RoofData[y * kRoofGridSize * 2]);
            }
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        glPopAttrib();
    }
}

// =============================================================================
// Storm Lightning State Machine
// =============================================================================

static void UpdateLightning(float curTime)
{
    bool isDyn = s_DynState.active;
    bool lightningAllowed = g_Settings.master_enable && g_Settings.weather_lightning &&
                            (isDyn ? s_DynState.allowLightning
                                   : (g_Settings.weather_mode == WEATHER_LIGHT_RAIN || g_Settings.weather_mode == WEATHER_HEAVY_STORM));

    if (!lightningAllowed)
    {
        s_flLightningFlash = 0.0f;
        s_bPrevDynLightningAllow = false;
        return;
    }

    float dynSpeed = isDyn ? ClampFloat(g_Settings.weather_dyn_speed, 0.1f, 10.0f) : 1.0f;
    if (isDyn && !s_bPrevDynLightningAllow)
    {
        s_bPrevDynLightningAllow = true;
        s_flLightningStartTime = -10.0f;
        float firstWait = ClampFloat(1.8f / (dynSpeed > 1.0f ? dynSpeed * 0.65f : 1.0f), 0.30f, 2.2f);
        s_flNextLightningTime = curTime + firstWait;
    }

    if (curTime < s_flLightningStartTime)
    {
        s_flLightningStartTime = -10.0f;
        s_flNextLightningTime = curTime + 2.5f;
    }

    if (curTime >= s_flNextLightningTime)
    {
        s_flLightningStartTime = curTime;
        float freq = ClampFloat(g_Settings.weather_lightning_freq, 0.2f, 2.5f);
        bool isHeavy = isDyn ? (s_DynState.stormMix > 0.75f) : (g_Settings.weather_mode == WEATHER_HEAVY_STORM);
        float baseInterval = isHeavy ? 8.5f : 16.0f;
        float interval = (baseInterval * (0.50f + WeatherRand01() * 0.90f)) / freq;
        if (isDyn && dynSpeed > 1.5f)
        {
            interval *= ClampFloat(1.5f / dynSpeed, 0.20f, 1.0f);
            if (interval < 1.1f) interval = 1.1f;
        }
        else if (interval < 2.5f)
        {
            interval = 2.5f;
        }
        s_flNextLightningTime = curTime + interval;

        // Bias lightning slightly toward player's forward hemisphere so dramatic bolts are actually seen!
        float yawRad = s_flViewAngles[1] * (3.14159265f / 180.0f);
        float azOffset = (WeatherRand01() - 0.5f) * 3.8f; // +/- ~110 deg around view direction
        float az = yawRad + azOffset;
        float el = 0.28f + WeatherRand01() * 0.42f;
        float ce = cosf(el);
        s_flLightningDir[0] = cosf(az) * ce;
        s_flLightningDir[1] = sinf(az) * ce;
        s_flLightningDir[2] = sinf(el);

        float rightX = sinf(yawRad);
        float rightY = -cosf(yawRad);
        float pan = ClampFloat(s_flLightningDir[0] * rightX + s_flLightningDir[1] * rightY, -1.0f, 1.0f);

        float thunderDelay = 0.45f + WeatherRand01() * 1.35f;
        if (isDyn && dynSpeed > 3.0f)
            thunderDelay *= ClampFloat(3.0f / dynSpeed, 0.35f, 1.0f);
        float thunderStrength = isHeavy
            ? (0.85f + WeatherRand01() * 0.30f)
            : (0.55f + WeatherRand01() * 0.25f);
        if (isDyn)
            thunderStrength *= ClampFloat(s_DynState.lightningStrength, 0.25f, 1.0f);
        WorldWeatherAudio_TriggerThunder(thunderDelay, pan, thunderStrength);
    }

    float elapsed = curTime - s_flLightningStartTime;
    if (elapsed >= 0.0f && elapsed < 0.52f)
    {
        float pulse1 = expf(-powf((elapsed - 0.045f) / 0.025f, 2.0f)) * 0.78f;
        float pulse2 = expf(-powf((elapsed - 0.140f) / 0.044f, 2.0f)) * 1.00f;
        float tail = (elapsed > 0.140f) ? expf(-(elapsed - 0.140f) * 8.5f) * 0.48f : 0.0f;
        float flash = ClampFloat(pulse1 + pulse2 + tail, 0.0f, 1.0f);
        if (isDyn)
            flash *= s_DynState.lightningStrength;
        s_flLightningFlash = flash;
    }
    else
    {
        s_flLightningFlash = 0.0f;
    }
}

// =============================================================================
// Public API
// =============================================================================

bool WorldWeather_Init(void)
{
    WorldWeatherAudio_Init();
    return true;
}

void WorldWeather_VidInit(void)
{
    s_bRoofGridInitialized = false;
    s_bRoofInitialSweepDone = false;
    s_iRoofSweepRow = 0;
    s_flLastUpdateTime = -1.0f;
    s_flLightningStartTime = -10.0f;
    s_flNextLightningTime = 3.0f;
    s_flLightningFlash = 0.0f;
    s_bPrevDynLightningAllow = false;
    s_bCloudTimeInited = false;
    s_flLastTelemetryTime = -1.0f;
}

void WorldWeather_Shutdown(void)
{
    WorldWeatherAudio_Shutdown();

    if (s_uiRoofTex) { glDeleteTextures(1, &s_uiRoofTex); s_uiRoofTex = 0; }
    if (pglDeleteBuffers_w)
    {
        if (s_uiShellVBO) { pglDeleteBuffers_w(1, &s_uiShellVBO); s_uiShellVBO = 0; }
        if (s_uiRainDropVBO) { pglDeleteBuffers_w(1, &s_uiRainDropVBO); s_uiRainDropVBO = 0; }
    }
    if (pglDeleteProgram)
    {
        if (s_uiRainDropProg) { pglDeleteProgram(s_uiRainDropProg); s_uiRainDropProg = 0; }
        if (s_uiSnowShellProg) { pglDeleteProgram(s_uiSnowShellProg); s_uiSnowShellProg = 0; }
        if (s_uiLensProg) { pglDeleteProgram(s_uiLensProg); s_uiLensProg = 0; }
    }
    s_bWeatherGLInit = false;
}

bool WorldWeather_IsActive(void)
{
    return (g_Settings.master_enable &&
            ((g_Settings.weather_mode > WEATHER_OFF && g_Settings.weather_mode < WEATHER_MODE_COUNT) ||
             g_Settings.weather_dynamic));
}

bool WorldWeather_IsDynamicActive(void)
{
    return s_DynState.active;
}

void WorldWeather_GetDynamicState(DynamicWeatherState* outState)
{
    if (outState)
        *outState = s_DynState;
}

void WorldWeather_GetEffectiveSun(float* outElevDeg, float* outAzimDeg)
{
    float elev = g_Settings.sky_sun_elev;
    float azim = g_Settings.sky_sun_azim;
    if (s_DynState.active)
    {
        elev = s_DynState.sunElev;
        azim = fmodf(g_Settings.sky_sun_azim + s_DynState.sunAzimOffset + 360.0f, 360.0f);
    }
    if (outElevDeg) *outElevDeg = elev;
    if (outAzimDeg) *outAzimDeg = azim;
}

void WorldWeather_GetEffectiveSunset(bool* outEnable, float* outWarmth)
{
    bool en = g_Settings.master_enable && g_Settings.sunset_enable;
    float warmth = g_Settings.sunset_warmth;
    if (s_DynState.active && g_Settings.master_enable)
    {
        if (s_DynState.sunsetMix > 0.005f)
        {
            if (!en)
            {
                en = true;
                warmth = s_DynState.sunsetMix;
            }
            else if (s_DynState.sunsetMix > warmth)
            {
                warmth = s_DynState.sunsetMix;
            }
        }
    }
    if (outEnable) *outEnable = en;
    if (outWarmth) *outWarmth = warmth;
}

void WorldWeather_JumpNextPhase(void)
{
    float curU[7];
    GetSanitizedDynEdges(g_Settings.weather_dyn_b, curU);
    float curCanon = MapUserPhaseToCanonical(s_flDynPhase, curU);

    // Jump cleanly to the next keyframe (skipping the duplicate wrap entry at 1.0)
    int nextIdx = 0;
    for (int i = 0; i < kDynKeyCount - 1; i++)
    {
        if (kDynKeys[i].phase > curCanon + 0.02f)
        {
            nextIdx = i;
            break;
        }
    }
    float nextCanon = kDynKeys[nextIdx].phase;
    s_flDynPhase = MapCanonicalPhaseToUser(nextCanon, curU);
    s_bPrevDynLightningAllow = false;
    s_flLightningFlash = 0.0f;
    if (g_Settings.master_enable && g_Settings.weather_dynamic)
    {
        EvalDynamicWeatherState(s_flDynPhase, nextCanon, s_flDynCloudTime, &s_DynState);
        PublishDynamicTelemetry(true, s_flLastUpdateTime >= 0.0f ? s_flLastUpdateTime : 0.0f);
    }
}

void WorldWeather_SeekPhase(float phase)
{
    if (!(phase >= -1000.0f && phase <= 1000.0f))
        return;
    phase = phase - floorf(phase);
    if (phase < 0.0f) phase += 1.0f;

    float curU[7];
    GetSanitizedDynEdges(g_Settings.weather_dyn_b, curU);
    float canon = MapUserPhaseToCanonical(phase, curU);

    s_flDynPhase = phase;
    s_bPrevDynLightningAllow = false;
    s_flLightningFlash = 0.0f;
    if (g_Settings.master_enable && g_Settings.weather_dynamic)
    {
        EvalDynamicWeatherState(s_flDynPhase, canon, s_flDynCloudTime, &s_DynState);
        PublishDynamicTelemetry(true, s_flLastUpdateTime >= 0.0f ? s_flLastUpdateTime : 0.0f);
    }
}

void WorldWeather_Update(float curTime, const float camPos[3], const float viewAngles[3], bool isInGame)
{
    if (camPos)
    {
        s_flCamPos[0] = camPos[0];
        s_flCamPos[1] = camPos[1];
        s_flCamPos[2] = camPos[2];
    }
    if (viewAngles)
    {
        s_flViewAngles[0] = viewAngles[0];
        s_flViewAngles[1] = viewAngles[1];
        s_flViewAngles[2] = viewAngles[2];
    }

    float dt = 0.016f;
    if (s_flLastUpdateTime >= 0.0f && curTime > s_flLastUpdateTime && (curTime - s_flLastUpdateTime) < 0.25f)
        dt = curTime - s_flLastUpdateTime;
    s_flLastUpdateTime = curTime;

    float engineVol = 0.8f;
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cvVol = gEngfuncs.pfnGetCvarPointer("volume");
        if (cvVol)
            engineVol = ClampFloat(cvVol->value, 0.0f, 1.5f);
    }

    bool wantDynamic = g_Settings.master_enable && g_Settings.weather_dynamic && isInGame;
    if (wantDynamic)
    {
        float curU[7];
        GetSanitizedDynEdges(g_Settings.weather_dyn_b, curU);

        if (!s_bWasDynamicActive)
        {
            s_bWasDynamicActive = true;
            s_bPrevDynLightningAllow = false;
            memcpy(s_flLastDynEdges, curU, sizeof(curU));
            s_bLastDynEdgesValid = true;
            if (!s_bCloudTimeInited)
            {
                s_flDynCloudTime = curTime * g_Settings.sky_cloud_speed;
                s_bCloudTimeInited = true;
            }
            float canon = MapUserPhaseToCanonical(s_flDynPhase, curU);
            EvalDynamicWeatherState(s_flDynPhase, canon, s_flDynCloudTime, &s_DynState);
            PublishDynamicTelemetry(true, curTime);
        }
        else
        {
            // Remap current playhead cleanly if the user resized phase boundaries live (zero visual pop!)
            bool boundsChanged = false;
            if (s_bLastDynEdgesValid)
            {
                for (int i = 1; i <= 5; ++i)
                {
                    if (fabsf(curU[i] - s_flLastDynEdges[i]) > 1e-4f)
                    {
                        boundsChanged = true;
                        break;
                    }
                }
            }
            if (boundsChanged)
            {
                float oldCanon = MapUserPhaseToCanonical(s_flDynPhase, s_flLastDynEdges);
                s_flDynPhase = MapCanonicalPhaseToUser(oldCanon, curU);
            }
            memcpy(s_flLastDynEdges, curU, sizeof(curU));
            s_bLastDynEdgesValid = true;

            float speed = ClampFloat(g_Settings.weather_dyn_speed, 0.1f, 10.0f);
            s_flDynPhase += (dt * speed) / kDynCycleBaseSec;
            s_flDynPhase = s_flDynPhase - floorf(s_flDynPhase);
            if (s_flDynPhase < 0.0f) s_flDynPhase += 1.0f;

            float stormCloudBoost = 1.0f + s_DynState.stormMix * 1.9f;
            s_flDynCloudTime += dt * g_Settings.sky_cloud_speed * stormCloudBoost;
            float canon = MapUserPhaseToCanonical(s_flDynPhase, curU);
            EvalDynamicWeatherState(s_flDynPhase, canon, s_flDynCloudTime, &s_DynState);
            PublishDynamicTelemetry(boundsChanged, curTime);
        }
    }
    else
    {
        s_DynState.active = false;
        s_bWasDynamicActive = false;
        s_bPrevDynLightningAllow = false;
    }

    if (!WorldWeather_IsActive() || !isInGame)
    {
        s_flLightningFlash = 0.0f;
        WorldWeatherAudio_Update(WEATHER_OFF, 0.0f, 0.0f, 1.0f, false, 0.0f, false, engineVol, false, 0.0f, 0.0f);
        return;
    }

    UpdateRoofHeightMapAndExposure(s_flCamPos, dt);
    UpdateLightning(curTime);

    if (s_DynState.active)
    {
        // Keep audioMode fixed at WEATHER_HEAVY_STORM whenever dynamic audio is audible,
        // and fade rainGainMult / windGainMult smoothly from 0.0 -> 1.0 -> 0.0 (zero step/pop!).
        bool audioNeeded = (s_DynState.rainAmount > 0.008f || s_DynState.stormMix > 0.20f);
        int audioMode = audioNeeded ? WEATHER_HEAVY_STORM : WEATHER_OFF;
        float userWindMult = ClampFloat(g_Settings.weather_wind / 0.65f, 0.0f, 2.5f);
        float effWind = ClampFloat(s_DynState.wind * userWindMult, 0.0f, 2.0f);
        float rainGainMult = (s_DynState.rainAmount > 0.008f) ? ClampFloat(s_DynState.rainAmount * 1.10f, 0.0f, 1.15f) : 0.0f;
        float windGainMult = ClampFloat((s_DynState.stormMix - 0.16f) / 0.84f, 0.0f, 1.05f);

        WorldWeatherAudio_Update(
            audioMode,
            g_Settings.weather_intensity,
            effWind,
            s_flCamExposure,
            g_Settings.weather_sound,
            g_Settings.weather_sound_vol,
            g_Settings.weather_sound_muffle,
            engineVol,
            isInGame,
            rainGainMult,
            windGainMult);
    }
    else
    {
        WorldWeatherAudio_Update(
            g_Settings.weather_mode,
            g_Settings.weather_intensity,
            g_Settings.weather_wind,
            s_flCamExposure,
            g_Settings.weather_sound,
            g_Settings.weather_sound_vol,
            g_Settings.weather_sound_muffle,
            engineVol,
            isInGame,
            1.0f,
            1.0f);
    }
}

void WorldWeather_RenderOverlay(int targetW, int targetH, float curTime, GLuint depthTex, GLuint skyMaskTex)
{
    if (!WorldWeather_IsActive() || targetW < 32 || targetH < 32 || depthTex == 0)
        return;

    bool isDyn = s_DynState.active;
    if (isDyn && s_DynState.rainAmount <= 0.005f)
        return;

    if (!EnsureWeatherGLInit())
        return;

    int mode = isDyn ? WEATHER_LIGHT_RAIN : g_Settings.weather_mode;
    float intens = ClampFloat(g_Settings.weather_intensity, 0.1f, 2.0f);
    float windStr = ClampFloat(g_Settings.weather_wind, 0.0f, 2.0f);
    float windDirDeg = g_Settings.weather_wind_dir;
    if (isDyn)
    {
        float userWindMult = ClampFloat(g_Settings.weather_wind / 0.65f, 0.0f, 2.5f);
        windStr = ClampFloat(s_DynState.wind * userWindMult, 0.0f, 2.2f);
        windDirDeg += s_DynState.windDirOffset;
    }
    float windRad = windDirDeg * (3.14159265f / 180.0f);
    float windDirX = cosf(windRad);
    float windDirY = sinf(windRad);
    float sizeScale = ClampFloat(g_Settings.weather_size, 0.5f, 2.0f);

    float viewProj[16];
    WorldShader_GetViewProjMatrix(viewProj);

    float roofOrig[2];
    float roofInv = kRoofInvWorldSize;
    WorldWeather_GetRoofMapBounds(roofOrig, &roofInv);

    GLint prevProg = 0;
    GLint prevVBO = 0;
    GLint prevActiveTex = GL_TEXTURE0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevVBO);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_POLYGON_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);

    // Manual Z-test inside fragment shader so precipitation works even on FBOs without a depth attachment (g_uiDownscaleFBO)
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (pglActiveTexture)
    {
        pglActiveTexture(GL_TEXTURE0); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, depthTex);
        pglActiveTexture(GL_TEXTURE1); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, skyMaskTex);
        pglActiveTexture(GL_TEXTURE2); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, s_uiRoofTex);
    }

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);

    if (mode == WEATHER_LIGHT_RAIN || mode == WEATHER_HEAVY_STORM)
    {
        if (s_uiRainDropProg && s_uiRainDropVBO)
        {
            float windSpeed, effDensity, effAlpha;
            float fall0, fall1, fall2;
            if (isDyn)
            {
                float rainAmt = ClampFloat(s_DynState.rainAmount, 0.0f, 1.0f);
                float heavyMix = SmoothStepF(0.35f, 0.95f, rainAmt);
                windSpeed = windStr * LerpF(110.0f, 220.0f, heavyMix);
                float baseDensity = LerpF(0.48f, 0.72f, heavyMix);
                effDensity = ClampFloat(baseDensity * intens * rainAmt, 0.01f, 1.0f);
                effAlpha = ClampFloat((0.32f + 0.56f * rainAmt + 0.16f * heavyMix) * (0.65f + 0.35f * intens), 0.05f, 1.25f);
                fall0 = LerpF(540.0f, 720.0f, heavyMix);
                fall1 = LerpF(580.0f, 760.0f, heavyMix);
                fall2 = LerpF(620.0f, 810.0f, heavyMix);
            }
            else
            {
                bool isStorm = (mode == WEATHER_HEAVY_STORM);
                windSpeed = windStr * (isStorm ? 220.0f : 110.0f);
                float baseDensity = isStorm ? 0.72f : 0.48f;
                effDensity = ClampFloat(baseDensity * intens, 0.08f, 1.0f);
                effAlpha = isStorm
                    ? ClampFloat(0.75f + 0.28f * intens, 0.35f, 1.25f)
                    : ClampFloat(0.55f + 0.25f * intens, 0.28f, 1.05f);
                fall0 = isStorm ? 720.0f : 540.0f;
                fall1 = isStorm ? 760.0f : 580.0f;
                fall2 = isStorm ? 810.0f : 620.0f;
            }

            pglBindBuffer_w(GL_ARRAY_BUFFER, s_uiRainDropVBO);
            glVertexPointer(3, GL_FLOAT, sizeof(RainVert), (const void*)0);
            glTexCoordPointer(4, GL_FLOAT, sizeof(RainVert), (const void*)(3 * sizeof(float)));

            pglUseProgram(s_uiRainDropProg);
            pglUniformMatrix4fv(u_rd_viewProj, 1, GL_FALSE, viewProj);
            pglUniform3f(u_rd_camPos, s_flCamPos[0], s_flCamPos[1], s_flCamPos[2]);
            pglUniform1f(u_rd_time, curTime);
            pglUniform2f(u_rd_targetSize, (float)targetW, (float)targetH);
            pglUniform1i(u_rd_depthTex, 0);
            pglUniform1i(u_rd_skyMaskTex, 1);
            pglUniform1i(u_rd_roofTex, 2);
            pglUniform2f(u_rd_roofOrigin, roofOrig[0], roofOrig[1]);
            pglUniform1f(u_rd_roofInvSize, roofInv);
            pglUniform1i(u_rd_roofClip, g_Settings.weather_roof_clip ? 1 : 0);
            pglUniform1f(u_rd_density, effDensity);
            pglUniform1f(u_rd_alpha, effAlpha);
            pglUniform1f(u_rd_lightning, s_flLightningFlash);
            pglUniform1f(u_rd_dropScale, sizeScale);
            pglUniform2f(u_rd_windVel, windDirX * windSpeed, windDirY * windSpeed);
            pglUniform3f(u_rd_tierBoxW, 360.0f, 800.0f, 1560.0f);
            pglUniform3f(u_rd_tierBoxH, 260.0f, 440.0f, 680.0f);
            pglUniform3f(u_rd_tierWidth, 1.05f, 1.65f, 2.55f);
            pglUniform3f(u_rd_tierLength, 24.0f, 36.0f, 50.0f);
            pglUniform3f(u_rd_tierFallSpeed, fall0, fall1, fall2);
            pglUniform3f(u_rd_tierAlpha, 0.56f, 0.44f, 0.30f);

            glDrawArrays(GL_TRIANGLES, 0, kRainVertCount);
        }
    }
    else if (mode == WEATHER_SNOWFALL || mode == WEATHER_BLIZZARD)
    {
        if (s_uiSnowShellProg && s_uiShellVBO)
        {
            pglBindBuffer_w(GL_ARRAY_BUFFER, s_uiShellVBO);
            glVertexPointer(3, GL_FLOAT, sizeof(ShellVert), (const void*)0);
            glTexCoordPointer(2, GL_FLOAT, sizeof(ShellVert), (const void*)(3 * sizeof(float)));

            bool isBlizz = (mode == WEATHER_BLIZZARD);
            float blizzAmt = isBlizz ? 1.0f : 0.0f;
            float tiltAmt = windStr * (isBlizz ? 0.55f : 0.20f);

            pglUseProgram(s_uiSnowShellProg);
            pglUniformMatrix4fv(u_ss_viewProj, 1, GL_FALSE, viewProj);
            pglUniform3f(u_ss_camPos, s_flCamPos[0], s_flCamPos[1], s_flCamPos[2]);
            pglUniform2f(u_ss_windTilt, windDirX * tiltAmt, windDirY * tiltAmt);
            pglUniform1f(u_ss_time, curTime);
            pglUniform2f(u_ss_targetSize, (float)targetW, (float)targetH);
            pglUniform1i(u_ss_depthTex, 0);
            pglUniform1i(u_ss_skyMaskTex, 1);
            pglUniform1i(u_ss_roofTex, 2);
            pglUniform2f(u_ss_roofOrigin, roofOrig[0], roofOrig[1]);
            pglUniform1f(u_ss_roofInvSize, roofInv);
            pglUniform1i(u_ss_roofClip, g_Settings.weather_roof_clip ? 1 : 0);
            pglUniform1f(u_ss_flakeScale, sizeScale);
            pglUniform1f(u_ss_blizzard, blizzAmt);
            pglUniform1f(u_ss_windStr, windStr);

            // Render back-to-front: 4 concentric swirling 3D snow shells (520u -> 250u -> 115u -> 44u)
            static const float kRadii[4]   = { 520.0f, 245.0f, 112.0f, 44.0f };
            static const float kHalfH[4]   = { 460.0f, 320.0f, 210.0f, 130.0f };
            static const float kCols[4]    = { 112.0f,  96.0f,  68.0f, 42.0f };
            static const float kSpeeds[4]  = {   1.3f,   1.6f,   1.9f,  2.2f };
            static const float kBaseDen[4] = {  0.62f,  0.58f,  0.46f, 0.30f };
            static const float kBaseAlp[4] = {  0.52f,  0.72f,  0.68f, 0.44f };

            float blizzBoost = isBlizz ? 1.32f : 0.92f;
            for (int i = 0; i < 4; i++)
            {
                float layerIdx = (float)(3 - i);
                pglUniform1f(u_ss_radius, kRadii[i]);
                pglUniform1f(u_ss_halfH, kHalfH[i]);
                pglUniform1f(u_ss_layerIdx, layerIdx);
                pglUniform1f(u_ss_cols, kCols[i]);
                pglUniform1f(u_ss_speed, kSpeeds[i] * (isBlizz ? 1.55f : 0.95f));
                pglUniform1f(u_ss_density, ClampFloat(kBaseDen[i] * intens * blizzBoost, 0.12f, 0.92f));
                pglUniform1f(u_ss_alpha, kBaseAlp[i] * ClampFloat(0.72f + 0.28f * intens, 0.40f, 1.25f));
                glDrawArrays(GL_TRIANGLES, 0, kCylVertCount);
            }
        }
    }

    pglBindBuffer_w(GL_ARRAY_BUFFER, (GLuint)prevVBO);
    if (pglActiveTexture)
    {
        pglActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
        pglActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
        pglActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
        pglActiveTexture((GLenum)prevActiveTex);
    }
    pglUseProgram((GLuint)prevProg);

    glPopClientAttrib();
    glPopAttrib();
}

bool WorldWeather_ShouldRenderLensDrops(void)
{
    if (!WorldWeather_IsActive())
        return false;
    if (s_DynState.active)
    {
        if (s_DynState.lensDrops <= 0.01f)
            return false;
    }
    else if (g_Settings.weather_mode != WEATHER_LIGHT_RAIN && g_Settings.weather_mode != WEATHER_HEAVY_STORM)
    {
        return false;
    }
    if (!g_Settings.weather_lens_drops || g_Settings.weather_lens_strength <= 0.01f)
        return false;
    if (s_flCamExposure <= 0.02f)
        return false;
    return true;
}

void WorldWeather_RenderLensDrops(int screenW, int screenH, float curTime, GLuint finalColorTex)
{
    if (!EnsureWeatherGLInit() || !s_uiLensProg)
        return;

    float dynLens = s_DynState.active ? s_DynState.lensDrops : 1.0f;
    float lensStr = s_flCamExposure * g_Settings.weather_lens_strength * ClampFloat(g_Settings.weather_intensity, 0.35f, 1.5f) * dynLens;

    GLint prevProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);

    if (finalColorTex != 0)
    {
        glDisable(GL_BLEND);
        if (pglActiveTexture) pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, finalColorTex);
    }
    else
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    pglUseProgram(s_uiLensProg);
    pglUniform1i(u_ld_colorTex, 0);
    pglUniform1i(u_ld_hasColorTex, (finalColorTex != 0) ? 1 : 0);
    pglUniform2f(u_ld_screenSize, (float)screenW, (float)screenH);
    pglUniform1f(u_ld_time, curTime);
    pglUniform1f(u_ld_strength, lensStr);
    pglUniform1f(u_ld_lightning, s_flLightningFlash);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    if (finalColorTex != 0)
        glBindTexture(GL_TEXTURE_2D, 0);

    pglUseProgram((GLuint)prevProg);
    glPopAttrib();
}

GLuint WorldWeather_GetRoofMapTex(void)
{
    return s_uiRoofTex;
}

void WorldWeather_GetRoofMapBounds(float outOriginXY[2], float* outInvWorldSize)
{
    if (outOriginXY)
    {
        outOriginXY[0] = (float)s_iRoofOriginCellX * kRoofCellStep;
        outOriginXY[1] = (float)s_iRoofOriginCellY * kRoofCellStep;
    }
    if (outInvWorldSize)
    {
        *outInvWorldSize = kRoofInvWorldSize;
    }
}

float WorldWeather_GetCamExposure(void)
{
    return s_flCamExposure;
}

float WorldWeather_GetLightningFlash(void)
{
    return s_flLightningFlash;
}

void WorldWeather_GetLightningDir(float outDir[3])
{
    if (outDir)
    {
        outDir[0] = s_flLightningDir[0];
        outDir[1] = s_flLightningDir[1];
        outDir[2] = s_flLightningDir[2];
    }
}
