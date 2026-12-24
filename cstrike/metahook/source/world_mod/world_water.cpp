#include <metahook.h>
#include <cvardef.h>
#include <cl_entity.h>
#include <com_model.h>
#include "plugins.h"
#include "gl_framework.h"
#include "world_mod.h"
#include "world_shader.h"
#include "world_water.h"
#include "world_weather.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef GL_TEXTURE_BINDING_2D
#define GL_TEXTURE_BINDING_2D 0x8069
#endif
#ifndef GL_DEPTH_WRITEMASK
#define GL_DEPTH_WRITEMASK 0x0B72
#endif
#ifndef GL_STENCIL_FUNC
#define GL_STENCIL_FUNC 0x0B92
#endif
#ifndef GL_STENCIL_VALUE_MASK
#define GL_STENCIL_VALUE_MASK 0x0B93
#endif
#ifndef GL_STENCIL_FAIL
#define GL_STENCIL_FAIL 0x0B94
#endif
#ifndef GL_STENCIL_PASS_DEPTH_FAIL
#define GL_STENCIL_PASS_DEPTH_FAIL 0x0B95
#endif
#ifndef GL_STENCIL_PASS_DEPTH_PASS
#define GL_STENCIL_PASS_DEPTH_PASS 0x0B96
#endif
#ifndef GL_STENCIL_REF
#define GL_STENCIL_REF 0x0B97
#endif
#ifndef GL_STENCIL_WRITEMASK
#define GL_STENCIL_WRITEMASK 0x0B98
#endif

// ============================================================================
// HL25 hw.dll Hook & Palette Globals
// ============================================================================
typedef void (__cdecl *PFN_EmitWaterPolys)(void* fa, int direction);
static PFN_EmitWaterPolys g_pfnOrig_EmitWaterPolys = NULL;
typedef void (__cdecl *PFN_R_DrawWorld)(void);
static PFN_R_DrawWorld g_pfnOrig_R_DrawWorld = NULL;
static BYTE* g_pHwBase = NULL;

// ============================================================================
// Underwater Snapshot FBO & Shaders
// ============================================================================
static GLuint g_uiWaterSnapshotFBO = 0;
static GLuint g_uiWaterRefractColorTex = 0;
static GLuint g_uiWaterRefractDepthTex = 0;
static int g_iSnapshotW = 0;
static int g_iSnapshotH = 0;
static bool g_bSnapshotHDR = false;
static bool g_bSnapshotDepthStencil = false;

static GLuint g_uiWaterProgram = 0;
static GLuint g_uiRefreshProgram = 0;
static bool g_bWaterInitAttempted = false;

// Uniform locations for g_uiWaterProgram
static GLint u_loc_water_refractColorTex = -1;
static GLint u_loc_water_refractDepthTex = -1;
static GLint u_loc_water_baseWaterTex = -1;
static GLint u_loc_water_invView = -1;
static GLint u_loc_water_viewProj = -1;
static GLint u_loc_water_invViewProj = -1;
static GLint u_loc_water_camPos = -1;
static GLint u_loc_water_sunDir = -1;
static GLint u_loc_water_screenSize = -1;
static GLint u_loc_water_time = -1;
static GLint u_loc_water_waveScale = -1;
static GLint u_loc_water_clarity = -1;
static GLint u_loc_water_refractStrength = -1;
static GLint u_loc_water_foamStrength = -1;
static GLint u_loc_water_isUnderwater = -1;
static GLint u_loc_water_hasSky = -1;
static GLint u_loc_water_nightEnable = -1;
static GLint u_loc_water_nightDarkness = -1;
static GLint u_loc_water_nightTint = -1;
static GLint u_loc_water_sunsetEnable = -1;
static GLint u_loc_water_sunsetWarmth = -1;
static GLint u_loc_water_sunsetGolden = -1;
static GLint u_loc_water_sunsetDusk = -1;
static GLint u_loc_water_rippleCount = -1;
static GLint u_loc_water_ripples[16];
static GLint u_loc_water_rippleParams[16];

// Uniform locations for g_uiRefreshProgram
static GLint u_loc_refresh_colorTex = -1;
static GLint u_loc_refresh_depthTex = -1;

// Per-frame water snapshot & draw tracking
static unsigned int s_uSnapshotFrame = 0;
static unsigned int s_uDrawnFrame = 0;
static unsigned int s_uRippleUpdateFrame = 0;
static unsigned int s_uWaterUniformFrame = 0;
static int s_iLastUploadedUnderwater = -1;
static bool s_bInitialSnapshotTaken = false;
static bool s_bWorldWaterDrawn = false;
static bool s_bEntityRefreshDone = false;
static bool s_bInDrawWorld = false;
static bool s_bWorldFinishedThisFrame = false;

// ============================================================================
// Interactive Footstep / Splash Ripples
// ============================================================================
#define MAX_WATER_RIPPLES 16
#define MAX_TRACKED_ENTITIES 33
#define WATER_Z_CACHE_SIZE 64
#define GOLDSRC_CONTENTS_WATER -3

struct WaterRipple
{
    float x, y, z;
    float startTime;
    float duration;
    float amp;
    float freq;
};

struct EntWaterTrack
{
    bool valid;
    bool wasInWater;
    bool hasSurfZ;
    float prevOrigin[3];
    float prevTime;
    float lastEmitTime;
    float lastSurfZ;
};

struct WaterZCellCache
{
    bool valid;
    int cellX;
    int cellY;
    float footZ;
    float surfZ;
    float cacheTime;
};

static WaterRipple s_Ripples[MAX_WATER_RIPPLES];
static int s_iActiveRippleCount = 0;
static EntWaterTrack s_EntTrack[MAX_TRACKED_ENTITIES];
static WaterZCellCache s_WaterZCache[WATER_Z_CACHE_SIZE];
static float s_flLastRippleTime = 0.0f;
static bool s_bHasUpdatedRipplesOnce = false;
static unsigned int s_uRippleScanTick = 0;

static double GetWaterTimeSec(void)
{
    static LARGE_INTEGER s_freq;
    static BOOL s_hasFreq = FALSE;
    static LARGE_INTEGER s_start;
    if (!s_hasFreq)
    {
        QueryPerformanceFrequency(&s_freq);
        QueryPerformanceCounter(&s_start);
        s_hasFreq = TRUE;
    }
    LARGE_INTEGER cur;
    QueryPerformanceCounter(&cur);
    return (double)(cur.QuadPart - s_start.QuadPart) / (double)s_freq.QuadPart;
}

static void ClearRipples(void)
{
    memset(s_Ripples, 0, sizeof(s_Ripples));
    s_iActiveRippleCount = 0;
    memset(s_EntTrack, 0, sizeof(s_EntTrack));
    memset(s_WaterZCache, 0, sizeof(s_WaterZCache));
    s_flLastRippleTime = 0.0f;
    s_bHasUpdatedRipplesOnce = false;
}

static void PushRipple(float x, float y, float z, float startTime, float duration, float amp, float freq)
{
    int targetIdx = -1;
    if (s_iActiveRippleCount < MAX_WATER_RIPPLES)
    {
        targetIdx = s_iActiveRippleCount++;
    }
    else
    {
        float oldestAge = -1.0f;
        for (int i = 0; i < MAX_WATER_RIPPLES; ++i)
        {
            float age = startTime - s_Ripples[i].startTime;
            if (age > oldestAge)
            {
                oldestAge = age;
                targetIdx = i;
            }
        }
    }

    if (targetIdx >= 0)
    {
        s_Ripples[targetIdx].x = x;
        s_Ripples[targetIdx].y = y;
        s_Ripples[targetIdx].z = z;
        s_Ripples[targetIdx].startTime = startTime;
        s_Ripples[targetIdx].duration = duration;
        s_Ripples[targetIdx].amp = amp;
        s_Ripples[targetIdx].freq = freq;
    }
}

static float EstimateWaterSurfaceZ(float x, float y, float footZ, float curTime)
{
    if (!gEngfuncs.PM_PointContents)
        return footZ + 16.0f;

    int cellX = (int)floorf(x * (1.0f / 64.0f));
    int cellY = (int)floorf(y * (1.0f / 64.0f));
    unsigned int idx = ((unsigned int)(cellX * 73856093) ^ (unsigned int)(cellY * 19349663)) & (WATER_Z_CACHE_SIZE - 1);
    WaterZCellCache& cell = s_WaterZCache[idx];
    if (cell.valid && cell.cellX == cellX && cell.cellY == cellY &&
        fabsf(cell.footZ - footZ) < 24.0f && curTime >= cell.cacheTime && (curTime - cell.cacheTime) < 5.0f)
    {
        return cell.surfZ;
    }

    float lo = footZ;
    float hi = footZ + 80.0f;
    float probe[3] = { x, y, hi };
    float result;

    if (gEngfuncs.PM_PointContents(probe, NULL) == GOLDSRC_CONTENTS_WATER)
    {
        result = footZ + 32.0f;
    }
    else
    {
        for (int iter = 0; iter < 5; ++iter)
        {
            float mid = 0.5f * (lo + hi);
            probe[2] = mid;
            if (gEngfuncs.PM_PointContents(probe, NULL) == GOLDSRC_CONTENTS_WATER)
                lo = mid;
            else
                hi = mid;
        }
        result = 0.5f * (lo + hi);
    }

    cell.valid = true;
    cell.cellX = cellX;
    cell.cellY = cellY;
    cell.footZ = footZ;
    cell.surfZ = result;
    cell.cacheTime = curTime;
    return result;
}

static void TrackEntityWater(int slot, cl_entity_t* ent, float curTime, bool isLocal)
{
    if (slot < 0 || slot >= MAX_TRACKED_ENTITIES || !ent)
        return;

    EntWaterTrack& track = s_EntTrack[slot];
    if (!isLocal && track.valid && !track.wasInWater)
    {
        float dx = ent->origin[0] - track.prevOrigin[0];
        float dy = ent->origin[1] - track.prevOrigin[1];
        float dz = ent->origin[2] - track.prevOrigin[2];
        if ((dx * dx + dy * dy + dz * dz) < 4.0f)
        {
            track.prevTime = curTime;
            return;
        }
    }

    float foot[3] = { ent->origin[0], ent->origin[1], ent->origin[2] - 34.0f };
    bool inWater = (gEngfuncs.PM_PointContents(foot, NULL) == GOLDSRC_CONTENTS_WATER);

    if (track.valid)
    {
        float dt = curTime - track.prevTime;
        if (dt > 0.001f && dt < 0.6f)
        {
            float vx = (ent->origin[0] - track.prevOrigin[0]) / dt;
            float vy = (ent->origin[1] - track.prevOrigin[1]) / dt;
            float vz = (ent->origin[2] - track.prevOrigin[2]) / dt;
            float horizSpeed = sqrtf(vx * vx + vy * vy);
            bool zImpact = (!track.wasInWater && inWater) || (inWater && vz < -120.0f);

            if (inWater && (horizSpeed > 40.0f || zImpact))
            {
                float cooldown = zImpact ? 0.08f : 0.22f;
                if (curTime - track.lastEmitTime >= cooldown)
                {
                    float surfZ;
                    if (track.wasInWater && track.hasSurfZ && fabsf(ent->origin[2] - track.prevOrigin[2]) < 4.0f)
                    {
                        surfZ = track.lastSurfZ;
                    }
                    else
                    {
                        surfZ = EstimateWaterSurfaceZ(ent->origin[0], ent->origin[1], foot[2], curTime);
                        track.lastSurfZ = surfZ;
                        track.hasSurfZ = true;
                    }
                    float amp = zImpact ? 1.35f : (horizSpeed / 220.0f);
                    if (amp < 0.35f) amp = 0.35f;
                    if (amp > 1.35f) amp = 1.35f;
                    float freq = zImpact ? 0.22f : 0.28f;
                    PushRipple(ent->origin[0], ent->origin[1], surfZ, curTime, 1.75f, amp, freq);
                    track.lastEmitTime = curTime;
                }
            }
        }
    }

    if (!inWater)
        track.hasSurfZ = false;

    track.prevOrigin[0] = ent->origin[0];
    track.prevOrigin[1] = ent->origin[1];
    track.prevOrigin[2] = ent->origin[2];
    track.prevTime = curTime;
    track.wasInWater = inWater;
    track.valid = true;
}

void WorldWater_UpdateRipples(float curTime)
{
    if (!g_Settings.master_enable || !g_Settings.water || g_Settings.water_foam <= 0.001f)
    {
        s_iActiveRippleCount = 0;
        s_uRippleUpdateFrame = WorldShader_GetRenderFrameIndex();
        return;
    }

    s_uRippleUpdateFrame = WorldShader_GetRenderFrameIndex();

    if (curTime <= 0.0f && gEngfuncs.GetClientTime)
        curTime = gEngfuncs.GetClientTime();

    if (s_bHasUpdatedRipplesOnce && curTime >= s_flLastRippleTime - 1e-5f && curTime <= s_flLastRippleTime + 1e-5f)
        return;

    if (curTime < s_flLastRippleTime - 0.1f)
    {
        ClearRipples();
    }
    s_flLastRippleTime = curTime;
    s_bHasUpdatedRipplesOnce = true;

    int i = 0;
    while (i < s_iActiveRippleCount)
    {
        float age = curTime - s_Ripples[i].startTime;
        if (age < 0.0f || age > s_Ripples[i].duration)
        {
            --s_iActiveRippleCount;
            if (i < s_iActiveRippleCount)
                s_Ripples[i] = s_Ripples[s_iActiveRippleCount];
        }
        else
        {
            ++i;
        }
    }

    if (!gEngfuncs.PM_PointContents)
        return;

    cl_entity_t* localEnt = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
    int localIndex = localEnt ? localEnt->index : -1;

    float refPos[3] = { 0.0f, 0.0f, 0.0f };
    if (localEnt)
    {
        refPos[0] = localEnt->origin[0];
        refPos[1] = localEnt->origin[1];
        refPos[2] = localEnt->origin[2];
        int slot = (localIndex >= 1 && localIndex <= 32) ? localIndex : 0;
        TrackEntityWater(slot, localEnt, curTime, true);
    }
    else
    {
        WorldShader_GetCameraPos(refPos);
    }

    ++s_uRippleScanTick;
    if (gEngfuncs.GetEntityByIndex)
    {
        const float maxDistSq = 1800.0f * 1800.0f;
        for (int idx = 1; idx <= 32; ++idx)
        {
            if (idx == localIndex)
                continue;

            if (((unsigned int)idx + s_uRippleScanTick) % 3u != 0u)
                continue;

            cl_entity_t* ent = gEngfuncs.GetEntityByIndex(idx);
            if (!ent || !ent->model || !ent->player)
            {
                s_EntTrack[idx].valid = false;
                continue;
            }
            if (ent->curstate.effects & 128 /* EF_NODRAW */)
            {
                s_EntTrack[idx].valid = false;
                continue;
            }
            if (localEnt && abs(ent->curstate.messagenum - localEnt->curstate.messagenum) > 2)
            {
                s_EntTrack[idx].valid = false;
                continue;
            }
            if (ent->curstate.solid == 0 && ent->curstate.movetype == 8 /* MOVETYPE_NOCLIP */)
            {
                s_EntTrack[idx].valid = false;
                continue;
            }

            float dx = ent->origin[0] - refPos[0];
            float dy = ent->origin[1] - refPos[1];
            float dz = ent->origin[2] - refPos[2];
            if ((dx * dx + dy * dy + dz * dz) > maxDistSq)
            {
                s_EntTrack[idx].valid = false;
                continue;
            }

            TrackEntityWater(idx, ent, curTime, false);
        }
    }
}

bool WorldWater_HasDrawnThisFrame(void)
{
    unsigned int cur = WorldShader_GetRenderFrameIndex();
    return (cur != 0 && s_uDrawnFrame == cur);
}

// ============================================================================
// GLSL #version 120 Water & Snapshot Refresh Shaders
// ============================================================================
static const char* g_szWaterVS =
    "#version 120\n"
    "uniform mat4 u_invView;\n"
    "varying vec3 v_worldPos;\n"
    "varying vec2 v_texCoord;\n"
    "varying vec4 v_clipPos;\n"
    "\n"
    "void main() {\n"
    "    vec4 viewPos = gl_ModelViewMatrix * gl_Vertex;\n"
    "    v_worldPos = (u_invView * viewPos).xyz;\n"
    "    v_texCoord = gl_MultiTexCoord0.xy;\n"
    "    v_clipPos = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "    gl_Position = v_clipPos;\n"
    "}\n";

static const char* g_szWaterFS =
    "#version 120\n"
    "uniform sampler2D u_refractColorTex;\n"
    "uniform sampler2D u_refractDepthTex;\n"
    "uniform sampler2D u_baseWaterTex;\n"
    "uniform mat4 u_viewProj;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform vec3 u_sunDir;\n"
    "uniform vec2 u_screenSize;\n"
    "uniform float u_time;\n"
    "uniform float u_waveScale;\n"
    "uniform float u_clarity;\n"
    "uniform float u_refractStrength;\n"
    "uniform float u_foamStrength;\n"
    "uniform int u_isUnderwater;\n"
    "uniform int u_hasSky;\n"
    "uniform int u_nightEnable;\n"
    "uniform float u_nightDarkness;\n"
    "uniform vec3 u_nightTint;\n"
    "uniform int u_sunsetEnable;\n"
    "uniform float u_sunsetWarmth;\n"
    "uniform vec3 u_sunsetGolden;\n"
    "uniform vec3 u_sunsetDusk;\n"
    "uniform int u_rippleCount;\n"
    "uniform vec4 u_ripples[16];\n"
    "uniform vec4 u_rippleParams[16];\n"
    "\n"
    "varying vec3 v_worldPos;\n"
    "varying vec2 v_texCoord;\n"
    "varying vec4 v_clipPos;\n"
    "\n"
    "vec2 Hash22(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.xx + p3.yz) * p3.zy);\n"
    "}\n"
    "\n"
    "float ValueNoise(vec2 p) {\n"
    "    vec2 i = floor(p);\n"
    "    vec2 f = fract(p);\n"
    "    vec2 u = f * f * (3.0 - 2.0 * f);\n"
    "    float a = Hash22(i).x;\n"
    "    float b = Hash22(i + vec2(1.0, 0.0)).x;\n"
    "    float c = Hash22(i + vec2(0.0, 1.0)).x;\n"
    "    float d = Hash22(i + vec2(1.0, 1.0)).x;\n"
    "    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);\n"
    "}\n"
    "\n"
    "float VoronoiDist(vec2 p) {\n"
    "    vec2 n = floor(p);\n"
    "    vec2 f = fract(p);\n"
    "    float md = 8.0;\n"
    "    for (int j = -1; j <= 1; ++j) {\n"
    "        for (int i = -1; i <= 1; ++i) {\n"
    "            vec2 g = vec2(float(i), float(j));\n"
    "            vec2 o = Hash22(n + g);\n"
    "            vec2 r = g + o - f;\n"
    "            float d = dot(r, r);\n"
    "            md = min(md, d);\n"
    "        }\n"
    "    }\n"
    "    return sqrt(md);\n"
    "}\n"
    "\n"
    "vec3 ReconstructWorldPos(vec2 uv, float depth) {\n"
    "    vec4 ndc = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);\n"
    "    vec4 worldH = u_invViewProj * ndc;\n"
    "    float invW = (abs(worldH.w) > 1e-5) ? (1.0 / worldH.w) : 1.0;\n"
    "    return worldH.xyz * invW;\n"
    "}\n"
    "\n"
    "vec3 SampleSkyDir(vec3 dir, vec3 sunDir) {\n"
    "    float up = clamp(dir.z, -0.2, 1.0);\n"
    "    float horiz = pow(1.0 - max(up, 0.0), 3.0);\n"
    "    vec3 zenith = vec3(0.14, 0.36, 0.72);\n"
    "    vec3 horizon = vec3(0.55, 0.74, 0.90);\n"
    "    vec3 sky = mix(zenith, horizon, horiz);\n"
    "    float sunDot = max(dot(normalize(dir), sunDir), 0.0);\n"
    "    sky += vec3(1.0, 0.88, 0.65) * pow(sunDot, 24.0) * 0.45;\n"
    "    sky += vec3(1.0, 0.95, 0.82) * smoothstep(0.997, 0.9995, sunDot) * 1.4;\n"
    "    if (u_sunsetEnable != 0) {\n"
    "        vec3 sunsetSky = mix(u_sunsetDusk, u_sunsetGolden, horiz * 0.8 + pow(sunDot, 4.0) * 0.35);\n"
    "        sky = mix(sky, sunsetSky, u_sunsetWarmth * 0.85);\n"
    "    }\n"
    "    if (u_nightEnable != 0) {\n"
    "        vec3 nightSky = u_nightTint * (0.28 + 0.32 * horiz) + vec3(0.55, 0.68, 0.90) * pow(sunDot, 36.0) * 0.25;\n"
    "        sky = mix(sky, nightSky, clamp(u_nightDarkness * 1.15, 0.0, 0.95));\n"
    "    }\n"
    "    return sky;\n"
    "}\n"
    "\n"
    "void EvalWaveOctave(vec2 p, vec2 dir, float freq, float speed, float amp, inout float h, inout vec2 grad) {\n"
    "    float phase = dot(p, dir) * freq + u_time * speed;\n"
    "    float s = sin(phase);\n"
    "    float c = cos(phase);\n"
    "    h += s * amp;\n"
    "    grad += dir * (c * freq * amp);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    // Guard coplanar double-sided func_water passes (e.g. de_aztec): never shade underside from above or topside from below\n"
    "    if (u_isUnderwater != 0 && u_camPos.z > v_worldPos.z + 0.25) {\n"
    "        discard;\n"
    "    }\n"
    "    if (u_isUnderwater == 0 && u_camPos.z < v_worldPos.z - 0.25) {\n"
    "        discard;\n"
    "    }\n"
    "    vec2 screenUV = clamp((v_clipPos.xy / max(v_clipPos.w, 1e-5)) * 0.5 + 0.5, vec2(0.001), vec2(0.999));\n"
    "    vec3 sunDir = normalize(u_sunDir);\n"
    "    vec3 V = normalize(u_camPos - v_worldPos);\n"
    "\n"
    "    // 1. 4-layer directional Gerstner/FBM wave normals + micro-detail + footstep ripples\n"
    "    float waveH = 0.0;\n"
    "    vec2 grad = vec2(0.0);\n"
    "    EvalWaveOctave(v_worldPos.xy, normalize(vec2(0.82, 0.57)),  0.075, 2.05, 1.00, waveH, grad);\n"
    "    EvalWaveOctave(v_worldPos.xy, normalize(vec2(-0.61, 0.79)), 0.135, 2.65, 0.55, waveH, grad);\n"
    "    EvalWaveOctave(v_worldPos.xy, normalize(vec2(0.35, -0.94)), 0.245, 3.35, 0.30, waveH, grad);\n"
    "    EvalWaveOctave(v_worldPos.xy, normalize(vec2(-0.91, -0.41)),0.430, 4.25, 0.16, waveH, grad);\n"
    "\n"
    "    // Subtle animated FBM micro-ripples for crisp close-up surface detail\n"
    "    vec2 nUV1 = v_worldPos.xy * 0.09 + vec2(u_time * 0.35, -u_time * 0.22);\n"
    "    vec2 nUV2 = v_worldPos.xy * 0.19 - vec2(u_time * 0.27, u_time * 0.41);\n"
    "    float fbmC = ValueNoise(nUV1) * 0.6 + ValueNoise(nUV2) * 0.4;\n"
    "    float fbmX = ValueNoise(nUV1 + vec2(0.15, 0.0)) * 0.6 + ValueNoise(nUV2 + vec2(0.15, 0.0)) * 0.4;\n"
    "    float fbmY = ValueNoise(nUV1 + vec2(0.0, 0.15)) * 0.6 + ValueNoise(nUV2 + vec2(0.0, 0.15)) * 0.4;\n"
    "    grad += vec2((fbmX - fbmC), (fbmY - fbmC)) * 1.4;\n"
    "\n"
    "    grad *= (u_waveScale * 0.24);\n"
    "\n"
    "    float rippleFoam = 0.0;\n"
    "    for (int i = 0; i < 16; ++i) {\n"
    "        if (i >= u_rippleCount)\n"
    "            break;\n"
    "        float rAmp = u_rippleParams[i].x;\n"
    "        float rAge = u_ripples[i].w;\n"
    "        if (rAmp > 0.001 && rAge >= 0.0 && rAge < 1.8 && abs(v_worldPos.z - u_ripples[i].z) < 96.0) {\n"
    "            vec2 d = v_worldPos.xy - u_ripples[i].xy;\n"
    "            float dist = length(d);\n"
    "            float radius = 14.0 + rAge * 110.0;\n"
    "            float ringDist = dist - radius;\n"
    "            float env = exp(-ringDist * ringDist * 0.0022) * exp(-rAge * 1.45) * smoothstep(0.0, 0.05, rAge);\n"
    "            if (env > 0.002) {\n"
    "                float freq = u_rippleParams[i].y;\n"
    "                float phase = ringDist * freq;\n"
    "                float dR = cos(phase) * env * rAmp * u_foamStrength * 0.42;\n"
    "                grad += (d / max(dist, 0.001)) * dR;\n"
    "                rippleFoam += max(0.0, sin(phase)) * env * rAmp;\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    float gradLen = length(grad);\n"
    "    if (gradLen > 0.62) {\n"
    "        grad *= (0.62 / gradLen);\n"
    "    }\n"
    "    vec3 N = normalize(vec3(-grad.x, -grad.y, 1.0));\n"
    "    if (u_isUnderwater != 0) {\n"
    "        N = normalize(vec3(-grad.x, -grad.y, -1.0));\n"
    "    }\n"
    "\n"
    "    // 2. Z-buffer depth physics & Beer-Lambert absorption\n"
    "    float rawDepthCenter = texture2D(u_refractDepthTex, screenUV).r;\n"
    "    vec3 bedPosCenter = ReconstructWorldPos(screenUV, rawDepthCenter);\n"
    "    float hCenter = (u_isUnderwater == 0) ? max(0.0, v_worldPos.z - bedPosCenter.z) : length(bedPosCenter - v_worldPos);\n"
    "    if (rawDepthCenter >= 0.9998) hCenter = 220.0;\n"
    "\n"
    "    // 3. Depth-gated screen-space refraction\n"
    "    vec2 refractOffset = N.xy * clamp(hCenter * 0.02, 0.0, 1.0) * u_refractStrength * 0.04;\n"
    "    vec2 refractUV = clamp(screenUV + refractOffset, vec2(0.002), vec2(0.998));\n"
    "    float refrDepth = texture2D(u_refractDepthTex, refractUV).r;\n"
    "    vec3 bedPosRefr = ReconstructWorldPos(refractUV, refrDepth);\n"
    "\n"
    "    vec2 finalUV = refractUV;\n"
    "    vec3 bedWorldPos = bedPosRefr;\n"
    "    float h = hCenter;\n"
    "    if (u_isUnderwater == 0) {\n"
    "        if (bedPosRefr.z > v_worldPos.z + 1.5 && refrDepth < 0.9998) {\n"
    "            finalUV = screenUV;\n"
    "            bedWorldPos = bedPosCenter;\n"
    "            h = hCenter;\n"
    "        } else {\n"
    "            h = (refrDepth >= 0.9998) ? 220.0 : max(0.0, v_worldPos.z - bedPosRefr.z);\n"
    "        }\n"
    "    } else {\n"
    "        float refrDist = length(bedPosRefr - v_worldPos);\n"
    "        if (refrDist < 2.0 && refrDepth < 0.9998) {\n"
    "            finalUV = screenUV;\n"
    "            bedWorldPos = bedPosCenter;\n"
    "            h = hCenter;\n"
    "        } else {\n"
    "            h = (refrDepth >= 0.9998) ? 220.0 : refrDist;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    vec3 refractedCol = texture2D(u_refractColorTex, finalUV).rgb;\n"
    "    float bedLum = dot(refractedCol, vec3(0.299, 0.587, 0.114));\n"
    "    vec3 mapWaterSample = texture2D(u_baseWaterTex, v_texCoord * 0.25 + vec2(u_time * 0.02, -u_time * 0.015)).rgb;\n"
    "    vec3 waterTint = mix(vec3(0.04, 0.22, 0.28), mapWaterSample * vec3(0.45, 0.65, 0.72), 0.35);\n"
    "    if (u_sunsetEnable != 0) {\n"
    "        waterTint = mix(waterTint, waterTint * mix(vec3(1.0), u_sunsetGolden, 0.45), u_sunsetWarmth * 0.6);\n"
    "    }\n"
    "    if (u_nightEnable != 0) {\n"
    "        waterTint = mix(waterTint, waterTint * u_nightTint * 1.4, clamp(u_nightDarkness, 0.0, 0.92));\n"
    "    }\n"
    "\n"
    "    float rayThick = min(length(bedWorldPos - v_worldPos), h * 2.5 + 8.0);\n"
    "    float optH = mix(h, rayThick, 0.35);\n"
    "    vec3 transmittance = exp(-vec3(0.45, 0.14, 0.08) * (optH * 0.028 * u_clarity));\n"
    "\n"
    "    // 4. Projected dual-Voronoi underwater caustics on bedWorldPos.xy\n"
    "    if (u_isUnderwater == 0 && refrDepth < 0.9995 && h > 0.5) {\n"
    "        float v1 = VoronoiDist(bedWorldPos.xy * 0.038 + vec2(u_time * 0.18, -u_time * 0.13));\n"
    "        float v2 = VoronoiDist(bedWorldPos.xy * 0.052 + vec2(-u_time * 0.15, u_time * 0.21));\n"
    "        float causticPattern = pow(clamp(v1 * v2 * 2.1, 0.0, 1.0), 3.6);\n"
    "        float causticDepthMask = smoothstep(0.5, 8.0, h) * exp(-h * 0.011 * u_clarity);\n"
    "        float sunAtten = clamp(sunDir.z * 1.2 + 0.25, 0.2, 1.0);\n"
    "        float nightAtten = (u_nightEnable != 0) ? mix(1.0, 0.22, u_nightDarkness) : 1.0;\n"
    "        vec3 causticColor = vec3(0.75, 0.95, 1.0) * causticPattern * causticDepthMask * sunAtten * nightAtten * 0.85;\n"
    "        refractedCol += causticColor;\n"
    "    }\n"
    "\n"
    "    vec3 underwaterCol = mix(waterTint, refractedCol, transmittance);\n"
    "\n"
    "    // 5. Hybrid 24-step SSR + indoor-aware ambient/sky fallback with Schlick Fresnel\n"
    "    vec3 R = reflect(-V, N);\n"
    "    float NoV = clamp(dot(N, V), 0.0, 1.0);\n"
    "    float F = 0.02 + 0.98 * pow(1.0 - NoV, 5.0);\n"
    "    vec3 skyRefl = SampleSkyDir(R, sunDir);\n"
    "\n"
    "    vec3 ssrColor = vec3(0.0);\n"
    "    float ssrAlpha = 0.0;\n"
    "    bool ssrSawSky = false;\n"
    "    if (u_isUnderwater == 0) {\n"
    "        vec4 clipStart = u_viewProj * vec4(v_worldPos, 1.0);\n"
    "        vec4 clipEnd = u_viewProj * vec4(v_worldPos + R * 420.0, 1.0);\n"
    "        if (clipStart.w > 1e-3 && clipEnd.w > 1e-3) {\n"
    "            vec3 ndcStart = clipStart.xyz / clipStart.w;\n"
    "            vec3 ndcEnd = clipEnd.xyz / clipEnd.w;\n"
    "            vec3 uvDepthStart = vec3(ndcStart.xy * 0.5 + 0.5, ndcStart.z * 0.5 + 0.5);\n"
    "            vec3 uvDepthEnd = vec3(ndcEnd.xy * 0.5 + 0.5, ndcEnd.z * 0.5 + 0.5);\n"
    "            vec3 stepVec = (uvDepthEnd - uvDepthStart) / 24.0;\n"
    "            float jitter = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);\n"
    "            vec3 curSample = uvDepthStart + stepVec * (0.35 + 0.65 * jitter);\n"
    "            for (int s = 0; s < 24; ++s) {\n"
    "                if (curSample.x <= 0.005 || curSample.x >= 0.995 || curSample.y <= 0.005 || curSample.y >= 0.995 || curSample.z <= 0.0 || curSample.z >= 1.0)\n"
    "                    break;\n"
    "                float sceneD = texture2D(u_refractDepthTex, curSample.xy).r;\n"
    "                if (sceneD >= 0.9985) {\n"
    "                    ssrSawSky = true;\n"
    "                } else if (curSample.z > sceneD) {\n"
    "                    float diff = curSample.z - sceneD;\n"
    "                    if (diff < 0.025) {\n"
    "                        vec3 hitWorld = ReconstructWorldPos(curSample.xy, sceneD);\n"
    "                        if (hitWorld.z >= v_worldPos.z - 6.0 && length(hitWorld - v_worldPos) > 4.0) {\n"
    "                            vec2 edgeDist = min(curSample.xy, 1.0 - curSample.xy);\n"
    "                            float edgeFade = smoothstep(0.01, 0.10, min(edgeDist.x, edgeDist.y));\n"
    "                            ssrColor = texture2D(u_refractColorTex, curSample.xy).rgb;\n"
    "                            ssrAlpha = edgeFade * 0.88;\n"
    "                            break;\n"
    "                        }\n"
    "                    }\n"
    "                }\n"
    "                curSample += stepVec;\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    float skyVis = 0.0;\n"
    "    if (u_hasSky != 0) {\n"
    "        skyVis = ssrSawSky ? 1.0 : (smoothstep(0.24, 0.58, bedLum) * 0.55);\n"
    "    }\n"
    "    vec3 indoorFallback = mix(waterTint * 0.85, refractedCol * 0.45 + waterTint * 0.40, 0.55);\n"
    "    vec3 envFallback = mix(indoorFallback, skyRefl, skyVis);\n"
    "    vec3 reflColor = mix(envFallback, ssrColor, ssrAlpha);\n"
    "    float reflMix = clamp(F * mix(0.45, 1.0, max(ssrAlpha, skyVis)), 0.02, 0.92);\n"
    "    vec3 waterColor = mix(underwaterCol, reflColor, reflMix);\n"
    "\n"
    "    // 6. Unified u_sunDir GGX specular glints (attenuated indoors)\n"
    "    vec3 halfRaw = sunDir + V;\n"
    "    float halfLen = length(halfRaw);\n"
    "    vec3 H = (halfLen > 1e-4) ? (halfRaw / halfLen) : N;\n"
    "    float NoH = max(dot(N, H), 0.0);\n"
    "    float NoL = max(dot(N, sunDir), 0.0);\n"
    "    float roughness = 0.055;\n"
    "    float a2 = roughness * roughness;\n"
    "    float denom = NoH * NoH * (a2 - 1.0) + 1.0;\n"
    "    float D = a2 / (3.14159265 * denom * denom + 1e-5);\n"
    "    vec3 glintColor = vec3(1.0, 0.96, 0.86);\n"
    "    if (u_sunsetEnable != 0)\n"
    "        glintColor = mix(glintColor, u_sunsetGolden, u_sunsetWarmth * 0.75);\n"
    "    if (u_nightEnable != 0)\n"
    "        glintColor = mix(glintColor, u_nightTint * 1.6, clamp(u_nightDarkness, 0.0, 0.95));\n"
    "    float glintScale = (u_nightEnable != 0) ? mix(0.28, 0.08, u_nightDarkness) : 0.28;\n"
    "    glintScale *= mix(0.18, 1.0, skyVis);\n"
    "    waterColor += glintColor * min(D * NoL * glintScale, 2.2);\n"
    "\n"
    "    // 7. Animated shoreline foam (h < wm_water_foam * 9.0) + scrolling dual cellular foam (lit by local ambient)\n"
    "    if (u_foamStrength > 0.001 && u_isUnderwater == 0) {\n"
    "        float foamLimit = u_foamStrength * 9.0;\n"
    "        float crestFoam = smoothstep(1.05, 1.85, waveH) * 0.18 * u_foamStrength;\n"
    "        if (h < foamLimit || rippleFoam > 0.001 || crestFoam > 0.001) {\n"
    "            float shoreFoam = 0.0;\n"
    "            float cellFoam = 0.0;\n"
    "            if (h < foamLimit || rippleFoam > 0.001) {\n"
    "                float c1 = VoronoiDist(v_worldPos.xy * 0.14 + vec2(u_time * 0.32, u_time * 0.21));\n"
    "                float c2 = VoronoiDist(v_worldPos.xy * 0.24 - vec2(u_time * 0.25, -u_time * 0.29));\n"
    "                cellFoam = smoothstep(0.24, 0.74, (1.0 - c1 * 0.65) * (1.0 - c2 * 0.55));\n"
    "                if (h < foamLimit) {\n"
    "                    float edgeSoft = smoothstep(0.0, 1.2, h);\n"
    "                    float shoreMask = (1.0 - smoothstep(0.5, foamLimit, h)) * mix(0.35, 1.0, edgeSoft);\n"
    "                    float lap = 0.65 + 0.35 * sin(h * 0.75 - u_time * 3.1 + waveH * 1.8);\n"
    "                    shoreFoam = shoreMask * lap * (0.25 + 0.85 * cellFoam) * 0.75;\n"
    "                }\n"
    "            }\n"
    "            float foamAmount = clamp((shoreFoam + crestFoam + rippleFoam * 0.25 * cellFoam) * clamp(u_foamStrength, 0.0, 1.5), 0.0, 0.85);\n"
    "            if (foamAmount > 0.001) {\n"
    "                float localLight = clamp(bedLum * 2.2 + 0.24, 0.24, 1.0);\n"
    "                vec3 foamLit = vec3(0.88, 0.94, 0.98) * localLight;\n"
    "                if (u_sunsetEnable != 0)\n"
    "                    foamLit = mix(foamLit, foamLit * mix(vec3(1.0), u_sunsetGolden, 0.45), u_sunsetWarmth * 0.7);\n"
    "                if (u_nightEnable != 0)\n"
    "                    foamLit = mix(foamLit, foamLit * u_nightTint * 0.85, clamp(u_nightDarkness, 0.0, 0.92));\n"
    "                waterColor = mix(waterColor, foamLit, foamAmount);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    gl_FragColor = vec4(waterColor, 1.0);\n"
    "}\n";

static const char* g_szRefreshVS =
    "#version 120\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* g_szRefreshFS =
    "#version 120\n"
    "uniform sampler2D u_colorTex;\n"
    "uniform sampler2D u_depthTex;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    gl_FragColor = texture2D(u_colorTex, v_uv);\n"
    "    gl_FragDepth = texture2D(u_depthTex, v_uv).r;\n"
    "}\n";

// ============================================================================
// Shader & FBO Resource Management
// ============================================================================
static GLuint CompileWaterShader(GLenum type, const char* src)
{
    if (!pglCreateShader || !pglShaderSource || !pglCompileShader || !pglGetShaderiv)
        return 0;

    GLuint s = pglCreateShader(type);
    if (!s)
        return 0;

    pglShaderSource(s, 1, &src, NULL);
    pglCompileShader(s);

    GLint ok = 0;
    pglGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        if (pglDeleteShader)
            pglDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint LinkWaterProgram(const char* vsSrc, const char* fsSrc)
{
    if (!pglCreateProgram || !pglAttachShader || !pglLinkProgram || !pglGetProgramiv)
        return 0;

    GLuint vs = CompileWaterShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = CompileWaterShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs)
    {
        if (vs && pglDeleteShader) pglDeleteShader(vs);
        if (fs && pglDeleteShader) pglDeleteShader(fs);
        return 0;
    }

    GLuint prog = pglCreateProgram();
    if (!prog)
    {
        if (pglDeleteShader) { pglDeleteShader(vs); pglDeleteShader(fs); }
        return 0;
    }

    pglAttachShader(prog, vs);
    pglAttachShader(prog, fs);
    pglLinkProgram(prog);

    if (pglDeleteShader)
    {
        pglDeleteShader(vs);
        pglDeleteShader(fs);
    }

    GLint ok = 0;
    pglGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        if (pglDeleteProgram)
            pglDeleteProgram(prog);
        return 0;
    }
    return prog;
}

static void DestroySnapshotFBO(void)
{
    if (g_uiWaterSnapshotFBO)
    {
        WorldShader_UnregisterInternalFBO(g_uiWaterSnapshotFBO);
        if (pglDeleteFramebuffers)
            pglDeleteFramebuffers(1, &g_uiWaterSnapshotFBO);
        g_uiWaterSnapshotFBO = 0;
    }
    if (g_uiWaterRefractColorTex)
    {
        glDeleteTextures(1, &g_uiWaterRefractColorTex);
        g_uiWaterRefractColorTex = 0;
    }
    if (g_uiWaterRefractDepthTex)
    {
        glDeleteTextures(1, &g_uiWaterRefractDepthTex);
        g_uiWaterRefractDepthTex = 0;
    }
    g_iSnapshotW = 0;
    g_iSnapshotH = 0;
    g_bSnapshotHDR = false;
    g_bSnapshotDepthStencil = false;
}

static void DestroyShaders(void)
{
    if (g_uiWaterProgram)
    {
        if (pglDeleteProgram)
            pglDeleteProgram(g_uiWaterProgram);
        g_uiWaterProgram = 0;
    }
    if (g_uiRefreshProgram)
    {
        if (pglDeleteProgram)
            pglDeleteProgram(g_uiRefreshProgram);
        g_uiRefreshProgram = 0;
    }
    g_bWaterInitAttempted = false;
    s_uWaterUniformFrame = 0;
    s_iLastUploadedUnderwater = -1;
}

static bool EnsureWaterResources(void)
{
    if (g_uiWaterProgram != 0)
        return true;

    if (g_bWaterInitAttempted)
        return false;

    if (!pglCreateShader || !pglGenFramebuffers || !pglBindFramebuffer || !pglBlitFramebuffer)
    {
        if (!GL_InitExtensions())
            return false;
    }

    if (!pglCreateShader || !pglGenFramebuffers || !pglBindFramebuffer || !pglBlitFramebuffer || !pglGetUniformLocation)
    {
        g_bWaterInitAttempted = true;
        return false;
    }

    g_bWaterInitAttempted = true;

    g_uiWaterProgram = LinkWaterProgram(g_szWaterVS, g_szWaterFS);
    if (!g_uiWaterProgram)
        return false;

    u_loc_water_refractColorTex = pglGetUniformLocation(g_uiWaterProgram, "u_refractColorTex");
    u_loc_water_refractDepthTex = pglGetUniformLocation(g_uiWaterProgram, "u_refractDepthTex");
    u_loc_water_baseWaterTex    = pglGetUniformLocation(g_uiWaterProgram, "u_baseWaterTex");
    u_loc_water_invView         = pglGetUniformLocation(g_uiWaterProgram, "u_invView");
    u_loc_water_viewProj        = pglGetUniformLocation(g_uiWaterProgram, "u_viewProj");
    u_loc_water_invViewProj     = pglGetUniformLocation(g_uiWaterProgram, "u_invViewProj");
    u_loc_water_camPos          = pglGetUniformLocation(g_uiWaterProgram, "u_camPos");
    u_loc_water_sunDir          = pglGetUniformLocation(g_uiWaterProgram, "u_sunDir");
    u_loc_water_screenSize      = pglGetUniformLocation(g_uiWaterProgram, "u_screenSize");
    u_loc_water_time            = pglGetUniformLocation(g_uiWaterProgram, "u_time");
    u_loc_water_waveScale       = pglGetUniformLocation(g_uiWaterProgram, "u_waveScale");
    u_loc_water_clarity         = pglGetUniformLocation(g_uiWaterProgram, "u_clarity");
    u_loc_water_refractStrength = pglGetUniformLocation(g_uiWaterProgram, "u_refractStrength");
    u_loc_water_foamStrength    = pglGetUniformLocation(g_uiWaterProgram, "u_foamStrength");
    u_loc_water_isUnderwater    = pglGetUniformLocation(g_uiWaterProgram, "u_isUnderwater");
    u_loc_water_hasSky          = pglGetUniformLocation(g_uiWaterProgram, "u_hasSky");
    u_loc_water_nightEnable     = pglGetUniformLocation(g_uiWaterProgram, "u_nightEnable");
    u_loc_water_nightDarkness   = pglGetUniformLocation(g_uiWaterProgram, "u_nightDarkness");
    u_loc_water_nightTint       = pglGetUniformLocation(g_uiWaterProgram, "u_nightTint");
    u_loc_water_sunsetEnable    = pglGetUniformLocation(g_uiWaterProgram, "u_sunsetEnable");
    u_loc_water_sunsetWarmth    = pglGetUniformLocation(g_uiWaterProgram, "u_sunsetWarmth");
    u_loc_water_sunsetGolden    = pglGetUniformLocation(g_uiWaterProgram, "u_sunsetGolden");
    u_loc_water_sunsetDusk      = pglGetUniformLocation(g_uiWaterProgram, "u_sunsetDusk");
    u_loc_water_rippleCount     = pglGetUniformLocation(g_uiWaterProgram, "u_rippleCount");

    char uname[64];
    for (int i = 0; i < MAX_WATER_RIPPLES; ++i)
    {
        snprintf(uname, sizeof(uname), "u_ripples[%d]", i);
        u_loc_water_ripples[i] = pglGetUniformLocation(g_uiWaterProgram, uname);
        snprintf(uname, sizeof(uname), "u_rippleParams[%d]", i);
        u_loc_water_rippleParams[i] = pglGetUniformLocation(g_uiWaterProgram, uname);
    }

    GLint prevProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
    pglUseProgram(g_uiWaterProgram);
    if (u_loc_water_refractColorTex >= 0) pglUniform1i(u_loc_water_refractColorTex, 0);
    if (u_loc_water_refractDepthTex >= 0) pglUniform1i(u_loc_water_refractDepthTex, 1);
    if (u_loc_water_baseWaterTex >= 0)    pglUniform1i(u_loc_water_baseWaterTex, 2);

    g_uiRefreshProgram = LinkWaterProgram(g_szRefreshVS, g_szRefreshFS);
    if (g_uiRefreshProgram)
    {
        u_loc_refresh_colorTex = pglGetUniformLocation(g_uiRefreshProgram, "u_colorTex");
        u_loc_refresh_depthTex = pglGetUniformLocation(g_uiRefreshProgram, "u_depthTex");
        pglUseProgram(g_uiRefreshProgram);
        if (u_loc_refresh_colorTex >= 0) pglUniform1i(u_loc_refresh_colorTex, 0);
        if (u_loc_refresh_depthTex >= 0) pglUniform1i(u_loc_refresh_depthTex, 1);
    }
    pglUseProgram(prevProg);

    s_uWaterUniformFrame = 0;
    s_iLastUploadedUnderwater = -1;

    return true;
}

static bool EnsureSnapshotFBO(int w, int h)
{
    if (w <= 0 || h <= 0 || !pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
        return false;

    bool wantHDR = WorldShader_IsSceneHDR();
    bool wantDepthStencil = WorldShader_IsSceneDepthStencil();

    if (g_uiWaterSnapshotFBO != 0 &&
        g_iSnapshotW == w && g_iSnapshotH == h &&
        g_bSnapshotHDR == wantHDR && g_bSnapshotDepthStencil == wantDepthStencil)
    {
        return true;
    }

    DestroySnapshotFBO();

    GLint prevDrawFBO = 0, prevReadFBO = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDrawFBO);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevReadFBO);

    GLint prevActiveTex = GL_TEXTURE0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
    pglActiveTexture(GL_TEXTURE0);
    GLint prevTex0 = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex0);
    pglActiveTexture(GL_TEXTURE1);
    GLint prevTex1 = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex1);
    GLboolean wasTex2D_1 = glIsEnabled(GL_TEXTURE_2D);

    pglActiveTexture(GL_TEXTURE0);

    pglGenFramebuffers(1, &g_uiWaterSnapshotFBO);
    glGenTextures(1, &g_uiWaterRefractColorTex);
    glGenTextures(1, &g_uiWaterRefractDepthTex);

    if (!g_uiWaterSnapshotFBO || !g_uiWaterRefractColorTex || !g_uiWaterRefractDepthTex)
    {
        DestroySnapshotFBO();
        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex1);
        if (wasTex2D_1) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
        pglActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex0);
        pglActiveTexture((GLenum)prevActiveTex);
        pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDrawFBO);
        pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevReadFBO);
        return false;
    }

    WorldShader_RegisterInternalFBO(g_uiWaterSnapshotFBO);

    glBindTexture(GL_TEXTURE_2D, g_uiWaterRefractColorTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0,
                 wantHDR ? GL_RGBA16F : GL_RGBA8,
                 w, h, 0, GL_RGBA,
                 wantHDR ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE,
                 NULL);

    glBindTexture(GL_TEXTURE_2D, g_uiWaterRefractDepthTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (wantDepthStencil)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, w, h, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    }
    else
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    }
    glBindTexture(GL_TEXTURE_2D, 0);

    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiWaterSnapshotFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiWaterRefractColorTex, 0);
    pglFramebufferTexture2D(GL_FRAMEBUFFER,
                            wantDepthStencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT,
                            GL_TEXTURE_2D, g_uiWaterRefractDepthTex, 0);

    GLenum status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
    pglActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex1);
    if (wasTex2D_1) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
    pglActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex0);
    pglActiveTexture((GLenum)prevActiveTex);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDrawFBO);
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevReadFBO);

    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        DestroySnapshotFBO();
        return false;
    }

    g_iSnapshotW = w;
    g_iSnapshotH = h;
    g_bSnapshotHDR = wantHDR;
    g_bSnapshotDepthStencil = wantDepthStencil;
    return true;
}

static void GetWaterSnapshotSize(int sceneW, int sceneH, int* outW, int* outH)
{
    int waterW = sceneW;
    int waterH = sceneH;

    static cvar_t* s_pCvarAuto3K = NULL;
    if (!s_pCvarAuto3K && gEngfuncs.pfnGetCvarPointer)
        s_pCvarAuto3K = gEngfuncs.pfnGetCvarPointer("wm_3k_autoscale");
    int auto3K = s_pCvarAuto3K ? (int)s_pCvarAuto3K->value : 2;

    if (auto3K >= 1)
    {
        int nativeW = sceneW;
        int nativeH = sceneH;
        if (gEngfuncs.pfnGetScreenInfo)
        {
            SCREENINFO scrinfo;
            memset(&scrinfo, 0, sizeof(scrinfo));
            scrinfo.iSize = sizeof(scrinfo);
            gEngfuncs.pfnGetScreenInfo(&scrinfo);
            if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
            {
                nativeW = scrinfo.iWidth;
                nativeH = scrinfo.iHeight;
            }
        }

        bool isLarge = (nativeW >= 2560 || nativeH >= 1600 || sceneW >= 2560 || sceneH >= 1600);
        if (isLarge && (sceneW > 1440 || sceneH > 900))
        {
            waterW = (sceneW / 2) & ~1;
            waterH = (sceneH / 2) & ~1;

            if (waterW > 1280)
            {
                waterW = 1280;
                waterH = (int)((float)sceneH * (1280.0f / (float)sceneW)) & ~1;
            }
            if (waterH > 800)
            {
                waterH = 800;
                waterW = (int)((float)sceneW * (800.0f / (float)sceneH)) & ~1;
            }

            if (waterW < 256) waterW = 256;
            if (waterH < 256) waterH = 256;
        }
    }

    *outW = waterW;
    *outH = waterH;
}

static void BlitSceneToWaterSnapshot(GLuint sceneFBO, int sceneW, int sceneH, int waterW, int waterH)
{
    glPushAttrib(GL_SCISSOR_BIT);
    glDisable(GL_SCISSOR_TEST);

    pglBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_uiWaterSnapshotFBO);
    if (sceneW == waterW && sceneH == waterH)
    {
        pglBlitFramebuffer(0, 0, sceneW, sceneH, 0, 0, waterW, waterH,
                           GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    }
    else
    {
        pglBlitFramebuffer(0, 0, sceneW, sceneH, 0, 0, waterW, waterH,
                           GL_COLOR_BUFFER_BIT, GL_LINEAR);
        pglBlitFramebuffer(0, 0, sceneW, sceneH, 0, 0, waterW, waterH,
                           GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    }
    pglBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

    glPopAttrib();
}

static void RefreshWaterSnapshotMasked(GLuint sceneFBO, int sceneW, int sceneH, int waterW, int waterH)
{
    if (!WorldShader_IsSceneDepthStencil() || !g_uiRefreshProgram)
        return;

    GLuint sceneColorTex = WorldShader_GetSceneColorTex();
    GLuint sceneDepthTex = WorldShader_GetSceneDepthTex();
    if (!sceneColorTex || !sceneDepthTex)
        return;

    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_VIEWPORT_BIT | GL_SCISSOR_BIT | GL_CURRENT_BIT);
    glDisable(GL_SCISSOR_TEST);

    // Copy Scene stencil into Snapshot FBO so we only refresh pixels where (stencil & 0x02) == 0
    pglBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
    pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_uiWaterSnapshotFBO);
    pglBlitFramebuffer(0, 0, sceneW, sceneH, 0, 0, waterW, waterH, GL_STENCIL_BUFFER_BIT, GL_NEAREST);

    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiWaterSnapshotFBO);
    glViewport(0, 0, waterW, waterH);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    glEnable(GL_STENCIL_TEST);
    glStencilMask(0x00);
    glStencilFunc(GL_EQUAL, 0x00, 0x02);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

    pglUseProgram(g_uiRefreshProgram);
    pglActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, sceneColorTex);

    pglActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, sceneDepthTex);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    pglActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    pglActiveTexture(GL_TEXTURE0);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    pglUseProgram(0);
    pglBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
    glPopAttrib();
}

// ============================================================================
// Hooked EmitWaterPolys
// ============================================================================
static void UpdateWaterPaletteTint(void* fa)
{
    if (!fa || !g_pHwBase)
        return;

    BYTE* texinfo = *(BYTE**)((BYTE*)fa + 0x2c);
    if (!texinfo)
        return;

    BYTE* texture = *(BYTE**)(texinfo + 0x24);
    if (!texture)
        return;

    BYTE* pPal = *(BYTE**)(texture + 0x44);
    if (!pPal)
        return;

    int r = (int)pPal[9];
    int g = (int)pPal[10];
    int b = (int)pPal[11];
    int a = (int)pPal[12];

    volatile int* pWaterColor = (volatile int*)(g_pHwBase + 0x9b3bf0);
    volatile int* pCshiftWater = (volatile int*)(g_pHwBase + 0x9b3c00);

    pWaterColor[0] = r;
    pWaterColor[1] = g;
    pWaterColor[2] = b;

    pCshiftWater[0] = r;
    pCshiftWater[1] = g;
    pCshiftWater[2] = b;
    pCshiftWater[3] = a;
}

static void __cdecl Hook_R_DrawWorld(void)
{
    s_bInDrawWorld = true;
    s_bWorldFinishedThisFrame = false;
    if (g_pfnOrig_R_DrawWorld)
        g_pfnOrig_R_DrawWorld();
    s_bInDrawWorld = false;
    s_bWorldFinishedThisFrame = true;
}

static void __cdecl Hook_EmitWaterPolys(void* fa, int direction)
{
    if (!g_Settings.master_enable || !g_Settings.water || !WorldShader_IsSceneActive() || !EnsureWaterResources())
    {
        if (g_pfnOrig_EmitWaterPolys)
            g_pfnOrig_EmitWaterPolys(fa, direction);
        return;
    }

    if (!fa)
        return;

    // Preserve HL25 gWaterColor / cshift_water underwater tint
    UpdateWaterPaletteTint(fa);

    void* polys = *(void**)((BYTE*)fa + 0x24);
    if (!polys)
        return;

    // Filter out vertical func_water box walls/internal seams & opposite-side coplanar duplicates
    // (fixes Z-fighting blue triangles on de_aztec func_water and eliminates ~50% hidden overdraw)
    msurface_t* surf = (msurface_t*)fa;
    float surfNZ = 1.0f;
    bool hasPlane = false;
    if (surf->plane)
    {
        surfNZ = surf->plane->normal[2];
        if (surf->flags & 0x02 /* SURF_PLANEBACK */)
            surfNZ = -surfNZ;
        hasPlane = true;
    }
    if (hasPlane && fabsf(surfNZ) < 0.5f)
    {
        return; // Vertical side wall of func_water brush (hidden bank edge / internal brush seam)
    }

    int firstVerts = *(int*)((BYTE*)polys + 0x08);
    if (firstVerts >= 3)
    {
        float polyZ = *((float*)((BYTE*)polys + 0x10) + 2);
        float camPosCheck[3];
        WorldShader_GetCameraPos(camPosCheck);
        bool camAbove = (camPosCheck[2] >= polyZ);
        if (camAbove && (direction != 0 || (hasPlane && surfNZ < -0.5f)))
            return;
        if (!camAbove && direction == 0 && hasPlane && surfNZ > 0.5f)
            return;
    }

    GLuint sceneFBO = WorldShader_GetSceneFBO();
    int sceneW = WorldShader_GetSceneWidth();
    int sceneH = WorldShader_GetSceneHeight();
    if (!sceneFBO || sceneW <= 0 || sceneH <= 0)
    {
        if (g_pfnOrig_EmitWaterPolys)
            g_pfnOrig_EmitWaterPolys(fa, direction);
        return;
    }

    // Save OpenGL state cleanly via attribute stack (eliminates per-surface glGet*/glIsEnabled stalls)
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);

    // Capture GL_TEXTURE0 base HL water texture binding for this surface
    pglActiveTexture(GL_TEXTURE0);
    GLint prevTex0 = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex0);

    int waterW = sceneW, waterH = sceneH;
    GetWaterSnapshotSize(sceneW, sceneH, &waterW, &waterH);

    if (!EnsureSnapshotFBO(waterW, waterH))
    {
        glPopAttrib();
        if (g_pfnOrig_EmitWaterPolys)
            g_pfnOrig_EmitWaterPolys(fa, direction);
        return;
    }

    // Ensure camera matrices are captured even if EmitWaterPolys runs before R_DrawSkyChain
    if (!WorldShader_IsCameraMatrixCaptured())
        WorldShader_EnsureCameraMatricesFromCurrentProj();

    unsigned int curFrame = WorldShader_GetRenderFrameIndex();
    if (s_uSnapshotFrame != curFrame)
    {
        s_uSnapshotFrame = curFrame;
        s_bInitialSnapshotTaken = false;
        s_bWorldWaterDrawn = false;
        s_bEntityRefreshDone = false;
    }

    if (s_uRippleUpdateFrame != curFrame)
    {
        float ct = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : (float)GetWaterTimeSec();
        WorldWater_UpdateRipples(ct);
    }

    bool isEntityPass = false;
    if (g_pfnOrig_R_DrawWorld != NULL)
    {
        isEntityPass = (s_bWorldFinishedThisFrame && !s_bInDrawWorld);
    }
    else
    {
        float curModelView[16];
        float baseView[16];
        glGetFloatv(GL_MODELVIEW_MATRIX, curModelView);
        WorldShader_GetViewMatrix(baseView);

        bool mvDiffers = false;
        for (int k = 0; k < 16; ++k)
        {
            if (fabsf(curModelView[k] - baseView[k]) > 1e-3f)
            {
                mvDiffers = true;
                break;
            }
        }
        isEntityPass = mvDiffers;
    }

    if (!s_bInitialSnapshotTaken)
    {
        BlitSceneToWaterSnapshot(sceneFBO, sceneW, sceneH, waterW, waterH);
        s_bInitialSnapshotTaken = true;
        if (isEntityPass)
            s_bEntityRefreshDone = true;
    }
    else if (isEntityPass && s_bWorldWaterDrawn && !s_bEntityRefreshDone)
    {
        RefreshWaterSnapshotMasked(sceneFBO, sceneW, sceneH, waterW, waterH);
        s_bEntityRefreshDone = true;
    }

    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDepthMask(GL_TRUE);

    // Tag drawn water pixels in Scene FBO with stencil bit 0x02 (preserving bit 0x01 for sky)
    if (WorldShader_IsSceneDepthStencil())
    {
        glEnable(GL_STENCIL_TEST);
        glStencilMask(0x02);
        glStencilFunc(GL_ALWAYS, 0x02, 0x02);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    }

    pglUseProgram(g_uiWaterProgram);

    // Bind textures: Unit 0 = Refract Color, Unit 1 = Refract Depth, Unit 2 = Base HL Water Texture
    pglActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_uiWaterRefractColorTex);

    pglActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_uiWaterRefractDepthTex);

    pglActiveTexture(GL_TEXTURE2);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex0);

    // Upload per-frame uniforms ONCE per frame across all water surfaces
    if (s_uWaterUniformFrame != curFrame)
    {
        s_uWaterUniformFrame = curFrame;

        float invView[16], viewProj[16], invViewProj[16], camPos[3], sunDir[3];
        WorldShader_GetInvViewMatrix(invView);
        WorldShader_GetViewProjMatrix(viewProj);
        WorldShader_GetInvViewProjMatrix(invViewProj);
        WorldShader_GetCameraPos(camPos);
        WorldShader_GetSunDirection(sunDir);

        if (u_loc_water_invView >= 0)     pglUniformMatrix4fv(u_loc_water_invView, 1, GL_FALSE, invView);
        if (u_loc_water_viewProj >= 0)    pglUniformMatrix4fv(u_loc_water_viewProj, 1, GL_FALSE, viewProj);
        if (u_loc_water_invViewProj >= 0) pglUniformMatrix4fv(u_loc_water_invViewProj, 1, GL_FALSE, invViewProj);
        if (u_loc_water_camPos >= 0)      pglUniform3f(u_loc_water_camPos, camPos[0], camPos[1], camPos[2]);
        if (u_loc_water_sunDir >= 0)      pglUniform3f(u_loc_water_sunDir, sunDir[0], sunDir[1], sunDir[2]);
        if (u_loc_water_screenSize >= 0)  pglUniform2f(u_loc_water_screenSize, (float)sceneW, (float)sceneH);

        float flTime = (float)GetWaterTimeSec();
        float curClientTime = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : flTime;
        if (u_loc_water_time >= 0)            pglUniform1f(u_loc_water_time, flTime);
        if (u_loc_water_waveScale >= 0)       pglUniform1f(u_loc_water_waveScale, g_Settings.water_wave_scale);
        if (u_loc_water_clarity >= 0)         pglUniform1f(u_loc_water_clarity, g_Settings.water_clarity);
        if (u_loc_water_refractStrength >= 0) pglUniform1f(u_loc_water_refractStrength, g_Settings.water_refract);
        if (u_loc_water_foamStrength >= 0)    pglUniform1f(u_loc_water_foamStrength, g_Settings.water_foam);
        if (u_loc_water_hasSky >= 0)          pglUniform1i(u_loc_water_hasSky, WorldShader_HasSkyDrawnThisFrame() ? 1 : 0);

        if (u_loc_water_nightEnable >= 0)     pglUniform1i(u_loc_water_nightEnable, (g_Settings.master_enable && g_Settings.night_enable) ? 1 : 0);
        if (u_loc_water_nightDarkness >= 0)   pglUniform1f(u_loc_water_nightDarkness, g_Settings.night_darkness);
        if (u_loc_water_nightTint >= 0)       pglUniform3f(u_loc_water_nightTint, g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
        bool effSunsetEnable = false;
        float effSunsetWarmth = g_Settings.sunset_warmth;
        WorldWeather_GetEffectiveSunset(&effSunsetEnable, &effSunsetWarmth);
        if (u_loc_water_sunsetEnable >= 0)    pglUniform1i(u_loc_water_sunsetEnable, effSunsetEnable ? 1 : 0);
        if (u_loc_water_sunsetWarmth >= 0)    pglUniform1f(u_loc_water_sunsetWarmth, effSunsetWarmth);
        if (u_loc_water_sunsetGolden >= 0)    pglUniform3f(u_loc_water_sunsetGolden, g_Settings.sunset_golden[0], g_Settings.sunset_golden[1], g_Settings.sunset_golden[2]);
        if (u_loc_water_sunsetDusk >= 0)      pglUniform3f(u_loc_water_sunsetDusk, g_Settings.sunset_dusk[0], g_Settings.sunset_dusk[1], g_Settings.sunset_dusk[2]);

        int rippleCount = s_iActiveRippleCount;
        if (rippleCount < 0) rippleCount = 0;
        if (rippleCount > MAX_WATER_RIPPLES) rippleCount = MAX_WATER_RIPPLES;
        if (u_loc_water_rippleCount >= 0)
            pglUniform1i(u_loc_water_rippleCount, rippleCount);

        for (int i = 0; i < rippleCount; ++i)
        {
            float age = curClientTime - s_Ripples[i].startTime;
            if (u_loc_water_ripples[i] >= 0)
                pglUniform4f(u_loc_water_ripples[i], s_Ripples[i].x, s_Ripples[i].y, s_Ripples[i].z, age);
            if (u_loc_water_rippleParams[i] >= 0)
                pglUniform4f(u_loc_water_rippleParams[i], s_Ripples[i].amp, s_Ripples[i].freq, 0.0f, 0.0f);
        }
    }

    int isUnderwater = (direction != 0) ? 1 : 0;
    if (isUnderwater != s_iLastUploadedUnderwater)
    {
        s_iLastUploadedUnderwater = isUnderwater;
        if (u_loc_water_isUnderwater >= 0)
            pglUniform1i(u_loc_water_isUnderwater, isUnderwater);
    }

    // Emit full fa->polys linked list with proper winding order for direction == 0 vs != 0
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    for (void* p = polys; p != NULL; p = *(void**)p)
    {
        int numverts = *(int*)((BYTE*)p + 0x08);
        if (numverts < 3)
            continue;

        float* verts = (float*)((BYTE*)p + 0x10);
        glBegin(GL_POLYGON);
        if (direction == 0)
        {
            for (int i = 0; i < numverts; ++i)
            {
                float* v = verts + i * 7;
                glTexCoord2f(v[3], v[4]);
                glVertex3fv(v);
            }
        }
        else
        {
            for (int i = numverts - 1; i >= 0; --i)
            {
                float* v = verts + i * 7;
                glTexCoord2f(v[3], v[4]);
                glVertex3fv(v);
            }
        }
        glEnd();
    }

    if (!isEntityPass)
        s_bWorldWaterDrawn = true;
    s_uDrawnFrame = curFrame;

    // Clean up texture units, shader program & restore OpenGL state
    pglActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);

    pglActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);

    pglUseProgram(0);
    glPopAttrib();
}

// ============================================================================
// Pattern Scanner & Lifecycle
// ============================================================================
static void* FindPatternMask(const BYTE* base, DWORD size, const BYTE* pat, const char* mask, DWORD patLen)
{
    if (!base || size < patLen || patLen == 0)
        return NULL;

    DWORD limit = size - patLen;
    for (DWORD i = 0; i <= limit; ++i)
    {
        bool match = true;
        for (DWORD j = 0; j < patLen; ++j)
        {
            if (mask[j] == 'x' && base[i + j] != pat[j])
            {
                match = false;
                break;
            }
        }
        if (match)
            return (void*)(base + i);
    }
    return NULL;
}

void WorldWater_InstallHooks(struct metahook_api_s* pAPI)
{
    static bool s_bHooksInstalled = false;
    if (s_bHooksInstalled || !pAPI || !pAPI->InlineHook)
        return;

    HMODULE hEngine = (HMODULE)(pAPI->GetEngineModule ? pAPI->GetEngineModule() : NULL);
    if (!hEngine) hEngine = GetModuleHandleA("hw.dll");

    void* pBase = pAPI->GetEngineBase ? pAPI->GetEngineBase() : (void*)hEngine;
    DWORD dwSize = pAPI->GetEngineSize ? pAPI->GetEngineSize() : 0;

    if (!dwSize && hEngine)
    {
        IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)hEngine;
        if (dos->e_magic == IMAGE_DOS_SIGNATURE)
        {
            IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((BYTE*)hEngine + dos->e_lfanew);
            if (nt->Signature == IMAGE_NT_SIGNATURE)
                dwSize = nt->OptionalHeader.SizeOfImage;
        }
    }

    if (!pBase || !dwSize)
        return;

    g_pHwBase = (BYTE*)pBase;

    // EmitWaterPolys(void* fa, int direction) at hw.dll RVA 0x2505f0
    static const BYTE kEmitWaterPolysPat[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x2C,
        0xA1, 0x00, 0x00, 0x00, 0x00,
        0x33, 0xC5, 0x89, 0x45, 0xFC,
        0x56,
        0xF3, 0x0F, 0x10, 0x15, 0x00, 0x00, 0x00, 0x00,
        0xF3, 0x0F, 0x10, 0x1D, 0x00, 0x00, 0x00, 0x00,
        0x57, 0x8B, 0x7D, 0x08
    };
    static const char kEmitWaterPolysMask[] = "xxxxxxx????xxxxxxxxxx????xxxx????xxxx";

    // R_DrawWorld(void) at hw.dll RVA 0x24AC90
    static const BYTE kRDrawWorldPat[] = {
        0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xC0, 0x0B, 0x00, 0x00,
        0xA1, 0x00, 0x00, 0x00, 0x00,
        0x33, 0xC5, 0x89, 0x45, 0xFC,
        0x68, 0xB8, 0x0B, 0x00, 0x00
    };
    static const char kRDrawWorldMask[] = "xxxxxxxxxx????xxxxxxxxxx";

    void* pfnEmitWaterPolys = FindPatternMask((const BYTE*)pBase, dwSize, kEmitWaterPolysPat, kEmitWaterPolysMask, (DWORD)sizeof(kEmitWaterPolysPat));
    if (pfnEmitWaterPolys)
    {
        void* pfnRDrawWorld = FindPatternMask((const BYTE*)pBase, dwSize, kRDrawWorldPat, kRDrawWorldMask, (DWORD)sizeof(kRDrawWorldPat));
        if (pfnRDrawWorld)
        {
            pAPI->InlineHook(pfnRDrawWorld, (void*)Hook_R_DrawWorld, (void**)&g_pfnOrig_R_DrawWorld);
        }
        pAPI->InlineHook(pfnEmitWaterPolys, (void*)Hook_EmitWaterPolys, (void**)&g_pfnOrig_EmitWaterPolys);
        s_bHooksInstalled = true;
    }
}

bool WorldWater_Init(void)
{
    return EnsureWaterResources();
}

void WorldWater_VidInit(void)
{
    DestroySnapshotFBO();
    DestroyShaders();
    ClearRipples();
    s_uSnapshotFrame = 0;
    s_uDrawnFrame = 0;
    s_uRippleUpdateFrame = 0;
    s_uWaterUniformFrame = 0;
    s_iLastUploadedUnderwater = -1;
    s_bInitialSnapshotTaken = false;
    s_bWorldWaterDrawn = false;
    s_bEntityRefreshDone = false;
    s_bInDrawWorld = false;
    s_bWorldFinishedThisFrame = false;
}

void WorldWater_Shutdown(void)
{
    DestroySnapshotFBO();
    DestroyShaders();
    ClearRipples();
    s_uSnapshotFrame = 0;
    s_uDrawnFrame = 0;
    s_uRippleUpdateFrame = 0;
    s_uWaterUniformFrame = 0;
    s_iLastUploadedUnderwater = -1;
    s_bInitialSnapshotTaken = false;
    s_bWorldWaterDrawn = false;
    s_bEntityRefreshDone = false;
    s_bInDrawWorld = false;
    s_bWorldFinishedThisFrame = false;
}
