#include <metahook.h>
#include <cvardef.h>
#include "world_postfx.h"
#include "world_shader.h"
#include "world_mod.h"
#include "world_weather.h"
#include "gl_framework.h"
#include "plugins.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// Offscreen FBOs & Textures (all registered via WorldShader_RegisterInternalFBO)
// ============================================================================

// Effect 2: Half-res GTAO + 2-pass separable depth-aware bilateral blur
static GLuint g_uiGTAOFBO = 0;
static GLuint g_uiGTAOTex = 0;
static GLuint g_uiGTAOBlurFBO = 0;
static GLuint g_uiGTAOBlurTex = 0;
static int    g_iGTAOW = 0;
static int    g_iGTAOH = 0;

// Effect 3: Dual Kawase HDR Bloom mip chain (1/2, 1/4, 1/8, 1/16, 1/32)
#define BLOOM_MIP_COUNT 5
static GLuint g_uiBloomFBO[BLOOM_MIP_COUNT] = { 0 };
static GLuint g_uiBloomTex[BLOOM_MIP_COUNT] = { 0 };
static int    g_iBloomW[BLOOM_MIP_COUNT] = { 0 };
static int    g_iBloomH[BLOOM_MIP_COUNT] = { 0 };
static int    g_iBloomBaseW = 0;
static int    g_iBloomBaseH = 0;
static bool   g_bBloomHDR = false;

// Effect 4: Half-res Volumetric God Rays
static GLuint g_uiGodRaysFBO = 0;
static GLuint g_uiGodRaysTex = 0;
static int    g_iGodRaysW = 0;
static int    g_iGodRaysH = 0;
static bool   g_bGodRaysHDR = false;

// Lifecycle & per-frame execution state
static bool g_bPostFXInitialized = false;
static bool g_bGTAOActive = false;
static bool g_bBloomActive = false;
static bool g_bGodRaysActive = false;
static cvar_t* g_pCvarPostFX3KAutoscale = NULL;

static int GetPostFX3KAutoscaleMode(void)
{
    if (!g_pCvarPostFX3KAutoscale && gEngfuncs.pfnGetCvarPointer)
        g_pCvarPostFX3KAutoscale = gEngfuncs.pfnGetCvarPointer("wm_3k_autoscale");
    if (!g_pCvarPostFX3KAutoscale)
        return 2;
    int mode = (int)g_pCvarPostFX3KAutoscale->value;
    if (mode < 0) mode = 0;
    if (mode > 2) mode = 2;
    return mode;
}

// ============================================================================
// Shader Programs & Uniform Locations
// ============================================================================

static GLuint g_uiGTAOProgram = 0;
static GLint  u_gtao_depthTex = -1;
static GLint  u_gtao_skyMaskTex = -1;
static GLint  u_gtao_invViewProj = -1;
static GLint  u_gtao_viewProj = -1;
static GLint  u_gtao_camPos = -1;
static GLint  u_gtao_camRight = -1;
static GLint  u_gtao_sceneSize = -1;
static GLint  u_gtao_depthTexel = -1;
static GLint  u_gtao_radius = -1;
static GLint  u_gtao_aspect = -1;
static GLint  u_gtao_frameSeed = -1;

static GLuint g_uiGTAOBlurProgram = 0;
static GLint  u_gtaoBlur_aoTex = -1;
static GLint  u_gtaoBlur_depthTex = -1;
static GLint  u_gtaoBlur_skyMaskTex = -1;
static GLint  u_gtaoBlur_blurDir = -1;
static GLint  u_gtaoBlur_sceneSize = -1;
static GLint  u_gtaoBlur_depthTexel = -1;

static GLuint g_uiBloomPrefilterProgram = 0;
static GLint  u_bloomPre_tex = -1;
static GLint  u_bloomPre_srcTexel = -1;
static GLint  u_bloomPre_threshold = -1;

static GLuint g_uiBloomDownProgram = 0;
static GLint  u_bloomDown_tex = -1;
static GLint  u_bloomDown_halfPixel = -1;

static GLuint g_uiBloomUpProgram = 0;
static GLint  u_bloomUp_tex = -1;
static GLint  u_bloomUp_halfPixel = -1;

static GLuint g_uiGodRaysProgram = 0;
static GLint  u_gr_skyMaskTex = -1;
static GLint  u_gr_sunScreenUV = -1;
static GLint  u_gr_sunInFront = -1;
static GLint  u_gr_decay = -1;
static GLint  u_gr_sunTint = -1;
static GLint  u_gr_frameSeed = -1;

// ============================================================================
// GLSL #version 120 Shaders (OpenGL 4.6 Compatibility Profile Safe)
// ============================================================================

static const char* g_szPostFXVS =
    "#version 120\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

// Effect 2A: Half-Res GTAO / Horizon Contact Shadows
// Uses exact full-res texel-center snapping, viewmodel depth/mask rejection,
// valid-direction normalization, and smooth border/near-plane handling.
static const char* g_szGTAOFS =
    "#version 120\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform mat4 u_viewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform vec3 u_camRight;\n"
    "uniform vec2 u_sceneSize;\n"
    "uniform vec2 u_depthTexel;\n"
    "uniform float u_radius;\n"
    "uniform float u_aspect;\n"
    "uniform float u_frameSeed;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "float InterleavedGradientNoise(vec2 pixelPos) {\n"
    "    vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);\n"
    "    return fract(magic.z * fract(dot(pixelPos, magic.xy)));\n"
    "}\n"
    "\n"
    "vec2 SnapTexelUV(vec2 uv) {\n"
    "    return (floor(clamp(uv, vec2(0.0), vec2(0.99999)) * u_sceneSize) + 0.5) * u_depthTexel;\n"
    "}\n"
    "\n"
    "vec3 ReconstructWorldPos(vec2 uv, float d) {\n"
    "    vec4 ndc = vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);\n"
    "    vec4 wp = u_invViewProj * ndc;\n"
    "    float invW = (abs(wp.w) > 1e-5) ? (1.0 / wp.w) : 1.0;\n"
    "    return wp.xyz * invW;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec2 uvC = SnapTexelUV(v_uv);\n"
    "    vec4 skyMaskC = texture2D(u_skyMaskTex, uvC);\n"
    "    float depthC = texture2D(u_depthTex, uvC).r;\n"
    "    if (skyMaskC.r > 0.5 || skyMaskC.b > 0.5 || depthC >= 0.9995 || depthC <= 0.35) {\n"
    "        gl_FragColor = vec4(1.0, 1.0, 1.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    vec3 worldPos = ReconstructWorldPos(uvC, depthC);\n"
    "    vec3 toCam = u_camPos - worldPos;\n"
    "    float camDist = length(toCam);\n"
    "    if (camDist > 2200.0 || camDist < 1.0) {\n"
    "        gl_FragColor = vec4(1.0, 1.0, 1.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    vec3 V = toCam / camDist;\n"
    "\n"
    "    // Edge-safe normal reconstruction on exact texel centers with viewmodel/sky neighbor rejection\n"
    "    vec2 uvL = SnapTexelUV(uvC - vec2(u_depthTexel.x, 0.0));\n"
    "    vec2 uvR = SnapTexelUV(uvC + vec2(u_depthTexel.x, 0.0));\n"
    "    vec2 uvD = SnapTexelUV(uvC - vec2(0.0, u_depthTexel.y));\n"
    "    vec2 uvU = SnapTexelUV(uvC + vec2(0.0, u_depthTexel.y));\n"
    "\n"
    "    float dL = texture2D(u_depthTex, uvL).r;\n"
    "    float dR = texture2D(u_depthTex, uvR).r;\n"
    "    float dD = texture2D(u_depthTex, uvD).r;\n"
    "    float dU = texture2D(u_depthTex, uvU).r;\n"
    "\n"
    "    vec4 smL = texture2D(u_skyMaskTex, uvL);\n"
    "    vec4 smR = texture2D(u_skyMaskTex, uvR);\n"
    "    vec4 smD = texture2D(u_skyMaskTex, uvD);\n"
    "    vec4 smU = texture2D(u_skyMaskTex, uvU);\n"
    "\n"
    "    bool validL = (uvC.x > u_depthTexel.x) && (smL.r <= 0.5) && (smL.b <= 0.5) && (dL < 0.9995) && (dL > 0.35);\n"
    "    bool validR = (uvC.x < 1.0 - u_depthTexel.x) && (smR.r <= 0.5) && (smR.b <= 0.5) && (dR < 0.9995) && (dR > 0.35);\n"
    "    bool validD = (uvC.y > u_depthTexel.y) && (smD.r <= 0.5) && (smD.b <= 0.5) && (dD < 0.9995) && (dD > 0.35);\n"
    "    bool validU = (uvC.y < 1.0 - u_depthTexel.y) && (smU.r <= 0.5) && (smU.b <= 0.5) && (dU < 0.9995) && (dU > 0.35);\n"
    "\n"
    "    vec3 posL = validL ? ReconstructWorldPos(uvL, dL) : worldPos;\n"
    "    vec3 posR = validR ? ReconstructWorldPos(uvR, dR) : worldPos;\n"
    "    vec3 posD = validD ? ReconstructWorldPos(uvD, dD) : worldPos;\n"
    "    vec3 posU = validU ? ReconstructWorldPos(uvU, dU) : worldPos;\n"
    "\n"
    "    vec3 dPdx = vec3(0.0);\n"
    "    if (validR && validL)\n"
    "        dPdx = (abs(dR - depthC) < abs(depthC - dL)) ? (posR - worldPos) : (worldPos - posL);\n"
    "    else if (validR)\n"
    "        dPdx = posR - worldPos;\n"
    "    else if (validL)\n"
    "        dPdx = worldPos - posL;\n"
    "\n"
    "    vec3 dPdy = vec3(0.0);\n"
    "    if (validU && validD)\n"
    "        dPdy = (abs(dU - depthC) < abs(depthC - dD)) ? (posU - worldPos) : (worldPos - posD);\n"
    "    else if (validU)\n"
    "        dPdy = posU - worldPos;\n"
    "    else if (validD)\n"
    "        dPdy = worldPos - posD;\n"
    "\n"
    "    vec3 N = cross(dPdx, dPdy);\n"
    "    float nLen = length(N);\n"
    "    N = (nLen > 1e-6) ? (N / nLen) : V;\n"
    "    if (dot(N, V) < 0.0)\n"
    "        N = -N;\n"
    "\n"
    "    // Project world-space radius along view right axis with near-plane guard\n"
    "    vec3 worldRight = normalize(u_camRight);\n"
    "    vec4 offClip = u_viewProj * vec4(worldPos + worldRight * u_radius, 1.0);\n"
    "    float uvRadiusX;\n"
    "    if (offClip.w > 0.1) {\n"
    "        vec2 offUV = (offClip.xy / offClip.w) * 0.5 + 0.5;\n"
    "        uvRadiusX = clamp(length(offUV - uvC), 0.004, 0.14);\n"
    "    } else {\n"
    "        uvRadiusX = clamp(u_radius / max(camDist, 16.0), 0.004, 0.14);\n"
    "    }\n"
    "    vec2 uvRadVec = vec2(uvRadiusX, uvRadiusX * u_aspect);\n"
    "\n"
    "    float noise0 = InterleavedGradientNoise(gl_FragCoord.xy + vec2(u_frameSeed * 13.0, u_frameSeed * 29.0));\n"
    "    float noise1 = InterleavedGradientNoise(gl_FragCoord.xy + vec2(u_frameSeed * 37.0 + 19.0, u_frameSeed * 7.0 + 43.0));\n"
    "    float baseAngle = noise0 * 6.2831853;\n"
    "    float stepJitter = noise1 * 0.65;\n"
    "    float bias = 0.06 + camDist * 0.0004;\n"
    "\n"
    "    float totalOcc = 0.0;\n"
    "    float validDirs = 0.0;\n"
    "    // 6 horizon azimuth directions x 4 distance steps\n"
    "    for (int d = 0; d < 6; ++d) {\n"
    "        float angle = baseAngle + float(d) * 1.04719755;\n"
    "        vec2 dir = vec2(cos(angle), sin(angle));\n"
    "        float maxDirOcc = 0.0;\n"
    "        bool dirHadValid = false;\n"
    "\n"
    "        for (int s = 1; s <= 4; ++s) {\n"
    "            float frac = (float(s) - 0.35 + stepJitter * 0.35) * 0.25;\n"
    "            vec2 rawSUV = uvC + dir * uvRadVec * frac;\n"
    "            if (rawSUV.x <= 0.001 || rawSUV.x >= 0.999 || rawSUV.y <= 0.001 || rawSUV.y >= 0.999)\n"
    "                continue;\n"
    "\n"
    "            vec2 sUV = SnapTexelUV(rawSUV);\n"
    "            vec4 sSkyMask = texture2D(u_skyMaskTex, sUV);\n"
    "            float sDepth = texture2D(u_depthTex, sUV).r;\n"
    "            if (sSkyMask.r > 0.5 || sSkyMask.b > 0.5 || sDepth >= 0.9995 || sDepth <= 0.35)\n"
    "                continue;\n"
    "\n"
    "            dirHadValid = true;\n"
    "            vec3 sPos = ReconstructWorldPos(sUV, sDepth);\n"
    "            vec3 diff = sPos - worldPos;\n"
    "            float dist = length(diff);\n"
    "            if (dist < 0.25 || dist > u_radius * 1.25)\n"
    "                continue;\n"
    "\n"
    "            float ndotd = clamp(dot(N, diff / dist), -1.0, 1.0);\n"
    "            float horizon = max(0.0, ndotd - bias);\n"
    "            float rangeFalloff = smoothstep(u_radius * 1.25, u_radius * 0.15, dist);\n"
    "            maxDirOcc = max(maxDirOcc, horizon * rangeFalloff);\n"
    "        }\n"
    "        if (dirHadValid) {\n"
    "            totalOcc += maxDirOcc;\n"
    "            validDirs += 1.0;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    float avgOcc = (validDirs > 0.0) ? clamp((totalOcc / validDirs) * 1.25, 0.0, 1.0) : 0.0;\n"
    "    float distFade = 1.0 - smoothstep(1400.0, 2200.0, camDist);\n"
    "    vec2 bd = min(v_uv, 1.0 - v_uv);\n"
    "    float borderFade = smoothstep(0.0, 0.04, min(bd.x, bd.y));\n"
    "    float ao = clamp(1.0 - avgOcc * distFade * borderFade, 0.0, 1.0);\n"
    "    gl_FragColor = vec4(ao, ao, ao, 1.0);\n"
    "}\n";

// Effect 2B: Depth-Aware Separable Bilateral Blur (with texel-center snapping & viewmodel rejection)
static const char* g_szGTAOBlurFS =
    "#version 120\n"
    "uniform sampler2D u_aoTex;\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform vec2 u_blurDir;\n"
    "uniform vec2 u_sceneSize;\n"
    "uniform vec2 u_depthTexel;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "vec2 SnapTexelUV(vec2 uv) {\n"
    "    return (floor(clamp(uv, vec2(0.0), vec2(0.99999)) * u_sceneSize) + 0.5) * u_depthTexel;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec2 uvC = SnapTexelUV(v_uv);\n"
    "    vec4 skyMaskC = texture2D(u_skyMaskTex, uvC);\n"
    "    float depthC = texture2D(u_depthTex, uvC).r;\n"
    "    if (skyMaskC.r > 0.5 || skyMaskC.b > 0.5 || depthC >= 0.9995 || depthC <= 0.35) {\n"
    "        gl_FragColor = vec4(1.0, 1.0, 1.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    float centerAO = texture2D(u_aoTex, v_uv).r;\n"
    "    float linC = 1.0 / max(1.0 - depthC, 0.0005);\n"
    "\n"
    "    float accum = 0.0;\n"
    "    float totalW = 0.0;\n"
    "    for (int i = -3; i <= 3; ++i) {\n"
    "        float fi = float(i);\n"
    "        vec2 aoUV = clamp(v_uv + u_blurDir * fi, vec2(0.0005), vec2(0.9995));\n"
    "        vec2 depthUV = SnapTexelUV(aoUV);\n"
    "        float sAO = texture2D(u_aoTex, aoUV).r;\n"
    "        float sDepth = texture2D(u_depthTex, depthUV).r;\n"
    "        vec4 sSkyMask = texture2D(u_skyMaskTex, depthUV);\n"
    "\n"
    "        float linS = 1.0 / max(1.0 - sDepth, 0.0005);\n"
    "        float relDiff = abs(linS - linC) / max(linC, 1.0);\n"
    "        float spatialW = exp(-(fi * fi) * 0.14);\n"
    "        float depthW = exp(-(relDiff * relDiff) * 85.0);\n"
    "        float validW = (sSkyMask.r > 0.5 || sSkyMask.b > 0.5 || sDepth >= 0.9995 || sDepth <= 0.35) ? 0.0 : 1.0;\n"
    "        float w = spatialW * depthW * validW;\n"
    "\n"
    "        accum += sAO * w;\n"
    "        totalW += w;\n"
    "    }\n"
    "\n"
    "    float finalAO = (totalW > 1e-5) ? (accum / totalW) : centerAO;\n"
    "    gl_FragColor = vec4(finalAO, finalAO, finalAO, 1.0);\n"
    "}\n";

// Effect 3A: Bright-Pass Prefilter + Soft-Knee Threshold + Karis Average Clamp
static const char* g_szBloomPrefilterFS =
    "#version 120\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec2 u_srcTexel;\n"
    "uniform float u_threshold;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "vec3 SoftThreshold(vec3 col, float threshold) {\n"
    "    col = clamp(col, vec3(0.0), vec3(12.0));\n"
    "    float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));\n"
    "    float maxC = max(col.r, max(col.g, col.b));\n"
    "    float br = mix(luma, maxC, 0.65);\n"
    "    float knee = max(threshold * 0.5, 0.001);\n"
    "    float soft = br - threshold + knee;\n"
    "    soft = clamp(soft, 0.0, 2.0 * knee);\n"
    "    soft = (soft * soft) / (4.0 * knee);\n"
    "    float contrib = max(soft, br - threshold) / max(br, 0.0001);\n"
    "    return col * max(contrib, 0.0);\n"
    "}\n"
    "\n"
    "float KarisWeight(vec3 col) {\n"
    "    return 1.0 / (1.0 + dot(col, vec3(0.2126, 0.7152, 0.0722)));\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec2 d = u_srcTexel * 0.75;\n"
    "    vec3 c0 = SoftThreshold(texture2D(u_tex, v_uv).rgb, u_threshold);\n"
    "    vec3 c1 = SoftThreshold(texture2D(u_tex, v_uv + vec2(-d.x, -d.y)).rgb, u_threshold);\n"
    "    vec3 c2 = SoftThreshold(texture2D(u_tex, v_uv + vec2( d.x, -d.y)).rgb, u_threshold);\n"
    "    vec3 c3 = SoftThreshold(texture2D(u_tex, v_uv + vec2(-d.x,  d.y)).rgb, u_threshold);\n"
    "    vec3 c4 = SoftThreshold(texture2D(u_tex, v_uv + vec2( d.x,  d.y)).rgb, u_threshold);\n"
    "\n"
    "    float w0 = KarisWeight(c0) * 1.5;\n"
    "    float w1 = KarisWeight(c1);\n"
    "    float w2 = KarisWeight(c2);\n"
    "    float w3 = KarisWeight(c3);\n"
    "    float w4 = KarisWeight(c4);\n"
    "\n"
    "    float wSum = max(w0 + w1 + w2 + w3 + w4, 0.0001);\n"
    "    vec3 result = (c0 * w0 + c1 * w1 + c2 * w2 + c3 * w3 + c4 * w4) / wSum;\n"
    "    gl_FragColor = vec4(result, 1.0);\n"
    "}\n";

// Effect 3B: Dual Kawase 5-Tap Downsample
static const char* g_szBloomDownFS =
    "#version 120\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec2 u_halfPixel;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "void main() {\n"
    "    vec3 sum = texture2D(u_tex, v_uv).rgb * 4.0;\n"
    "    sum += texture2D(u_tex, v_uv - u_halfPixel).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + u_halfPixel).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + vec2( u_halfPixel.x, -u_halfPixel.y)).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(-u_halfPixel.x,  u_halfPixel.y)).rgb;\n"
    "    gl_FragColor = vec4(sum * 0.125, 1.0);\n"
    "}\n";

// Effect 3C: Dual Kawase 8-Tap Weighted Tent Upsample
static const char* g_szBloomUpFS =
    "#version 120\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec2 u_halfPixel;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "void main() {\n"
    "    vec2 d = u_halfPixel;\n"
    "    vec3 sum = vec3(0.0);\n"
    "    sum += texture2D(u_tex, v_uv + vec2(-d.x * 2.0, 0.0)).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(-d.x, d.y)).rgb * 2.0;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(0.0, d.y * 2.0)).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(d.x, d.y)).rgb * 2.0;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(d.x * 2.0, 0.0)).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(d.x, -d.y)).rgb * 2.0;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(0.0, -d.y * 2.0)).rgb;\n"
    "    sum += texture2D(u_tex, v_uv + vec2(-d.x, -d.y)).rgb * 2.0;\n"
    "    gl_FragColor = vec4(sum * (1.0 / 12.0), 0.65);\n"
    "}\n";

// Effect 4: Half-Res Volumetric God Rays (36-step IGN-dithered radial march)
static const char* g_szGodRaysFS =
    "#version 120\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform vec2 u_sunScreenUV;\n"
    "uniform float u_sunInFront;\n"
    "uniform float u_decay;\n"
    "uniform vec3 u_sunTint;\n"
    "uniform float u_frameSeed;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "float InterleavedGradientNoise(vec2 pixelPos) {\n"
    "    vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);\n"
    "    return fract(magic.z * fract(dot(pixelPos, magic.xy)));\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    float facingFade = smoothstep(-0.08, 0.28, u_sunInFront);\n"
    "    if (facingFade <= 0.001) {\n"
    "        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    vec2 toSun = u_sunScreenUV - v_uv;\n"
    "    float sunDist = length(toSun);\n"
    "    float offscreenFade = 1.0 - smoothstep(0.95, 2.35, sunDist);\n"
    "    if (offscreenFade <= 0.001) {\n"
    "        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    vec2 stepVec = (sunDist > 0.0001) ? ((toSun / sunDist) * (min(sunDist, 0.90) / 36.0)) : vec2(0.0);\n"
    "    float ign = InterleavedGradientNoise(gl_FragCoord.xy + vec2(u_frameSeed * 17.0, u_frameSeed * 31.0));\n"
    "    vec2 coord = v_uv + stepVec * ign;\n"
    "\n"
    "    float illumDecay = 1.0;\n"
    "    float accum = 0.0;\n"
    "    for (int i = 0; i < 36; ++i) {\n"
    "        if (coord.x >= 0.0 && coord.x <= 1.0 && coord.y >= 0.0 && coord.y <= 1.0) {\n"
    "            accum += texture2D(u_skyMaskTex, coord).r * illumDecay;\n"
    "        }\n"
    "        coord += stepVec;\n"
    "        illumDecay *= u_decay;\n"
    "    }\n"
    "\n"
    "    float sunProx = pow(clamp(1.0 - sunDist * 0.50, 0.0, 1.0), 1.35);\n"
    "    float shafts = (accum / 22.0) * facingFade * offscreenFade * (0.35 + 0.65 * sunProx);\n"
    "    gl_FragColor = vec4(u_sunTint * shafts, 1.0);\n"
    "}\n";

// ============================================================================
// Helpers: Shader Build, FBO Allocation/Registration, Fullscreen Quad
// ============================================================================

static GLuint CompilePostFXShader(GLenum type, const char* source)
{
    if (!pglCreateShader || !pglShaderSource || !pglCompileShader || !pglGetShaderiv || !pglDeleteShader)
        return 0;

    GLuint shader = pglCreateShader(type);
    if (!shader)
        return 0;

    pglShaderSource(shader, 1, &source, NULL);
    pglCompileShader(shader);

    GLint status = 0;
    pglGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (!status)
    {
        pglDeleteShader(shader);
        return 0;
    }
    return shader;
}

static GLuint LinkPostFXProgram(GLuint vs, const char* fsSource)
{
    if (!vs || !pglCreateProgram || !pglAttachShader || !pglLinkProgram || !pglGetProgramiv || !pglDeleteProgram)
        return 0;

    GLuint fs = CompilePostFXShader(GL_FRAGMENT_SHADER, fsSource);
    if (!fs)
        return 0;

    GLuint prog = pglCreateProgram();
    if (!prog)
    {
        pglDeleteShader(fs);
        return 0;
    }

    pglAttachShader(prog, vs);
    pglAttachShader(prog, fs);
    pglLinkProgram(prog);
    pglDeleteShader(fs);

    GLint linked = 0;
    pglGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        pglDeleteProgram(prog);
        return 0;
    }
    return prog;
}

static void DestroyColorFBO(GLuint& fbo, GLuint& tex)
{
    if (fbo)
    {
        WorldShader_UnregisterInternalFBO(fbo);
        if (pglDeleteFramebuffers)
            pglDeleteFramebuffers(1, &fbo);
        fbo = 0;
    }
    if (tex)
    {
        glDeleteTextures(1, &tex);
        tex = 0;
    }
}

static bool CreateColorFBO(int width, int height, GLenum preferredInternalFmt, GLenum preferredFormat, GLenum preferredType, GLuint& outFBO, GLuint& outTex)
{
    DestroyColorFBO(outFBO, outTex);

    if (width < 1) width = 1;
    if (height < 1) height = 1;
    if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
        return false;

    glGenTextures(1, &outTex);
    glBindTexture(GL_TEXTURE_2D, outTex);
    glTexImage2D(GL_TEXTURE_2D, 0, preferredInternalFmt, width, height, 0, preferredFormat, preferredType, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    pglGenFramebuffers(1, &outFBO);
    pglBindFramebuffer(GL_FRAMEBUFFER, outFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outTex, 0);

    GLenum status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE && preferredInternalFmt != GL_RGBA8)
    {
        glBindTexture(GL_TEXTURE_2D, outTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outTex, 0);
        status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        if (pglDeleteFramebuffers && outFBO)
            pglDeleteFramebuffers(1, &outFBO);
        outFBO = 0;
        if (outTex)
            glDeleteTextures(1, &outTex);
        outTex = 0;
        return false;
    }

    WorldShader_RegisterInternalFBO(outFBO);
    return true;
}

static void DestroyGTAOResources(void)
{
    DestroyColorFBO(g_uiGTAOFBO, g_uiGTAOTex);
    DestroyColorFBO(g_uiGTAOBlurFBO, g_uiGTAOBlurTex);
    g_iGTAOW = 0;
    g_iGTAOH = 0;
    g_bGTAOActive = false;
}

static void DestroyBloomResources(void)
{
    for (int i = 0; i < BLOOM_MIP_COUNT; ++i)
    {
        DestroyColorFBO(g_uiBloomFBO[i], g_uiBloomTex[i]);
        g_iBloomW[i] = 0;
        g_iBloomH[i] = 0;
    }
    g_iBloomBaseW = 0;
    g_iBloomBaseH = 0;
    g_bBloomHDR = false;
    g_bBloomActive = false;
}

static void DestroyGodRaysResources(void)
{
    DestroyColorFBO(g_uiGodRaysFBO, g_uiGodRaysTex);
    g_iGodRaysW = 0;
    g_iGodRaysH = 0;
    g_bGodRaysHDR = false;
    g_bGodRaysActive = false;
}

static bool EnsureGTAOFBOs(int halfW, int halfH)
{
    if (g_uiGTAOFBO && g_uiGTAOTex && g_uiGTAOBlurFBO && g_uiGTAOBlurTex && g_iGTAOW == halfW && g_iGTAOH == halfH)
        return true;

    DestroyGTAOResources();

    if (!CreateColorFBO(halfW, halfH, GL_R8, GL_RED, GL_UNSIGNED_BYTE, g_uiGTAOFBO, g_uiGTAOTex))
        return false;

    if (!CreateColorFBO(halfW, halfH, GL_R8, GL_RED, GL_UNSIGNED_BYTE, g_uiGTAOBlurFBO, g_uiGTAOBlurTex))
    {
        DestroyGTAOResources();
        return false;
    }

    g_iGTAOW = halfW;
    g_iGTAOH = halfH;
    return true;
}

static bool EnsureBloomFBOs(int screenW, int screenH, bool wantHDR)
{
    bool allValid = (g_iBloomBaseW == screenW && g_iBloomBaseH == screenH && g_bBloomHDR == wantHDR);
    if (allValid)
    {
        for (int i = 0; i < BLOOM_MIP_COUNT; ++i)
        {
            if (!g_uiBloomFBO[i] || !g_uiBloomTex[i])
            {
                allValid = false;
                break;
            }
        }
    }
    if (allValid)
        return true;

    DestroyBloomResources();

    GLenum intFmt = wantHDR ? GL_RGBA16F : GL_RGBA8;
    GLenum pixType = wantHDR ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;

    int w = screenW / 2;
    int h = screenH / 2;
    for (int i = 0; i < BLOOM_MIP_COUNT; ++i)
    {
        if (w < 1) w = 1;
        if (h < 1) h = 1;

        if (!CreateColorFBO(w, h, intFmt, GL_RGBA, pixType, g_uiBloomFBO[i], g_uiBloomTex[i]))
        {
            DestroyBloomResources();
            return false;
        }
        g_iBloomW[i] = w;
        g_iBloomH[i] = h;
        w /= 2;
        h /= 2;
    }

    g_iBloomBaseW = screenW;
    g_iBloomBaseH = screenH;
    g_bBloomHDR = wantHDR;
    return true;
}

static bool EnsureGodRaysFBO(int halfW, int halfH, bool wantHDR)
{
    if (g_uiGodRaysFBO && g_uiGodRaysTex && g_iGodRaysW == halfW && g_iGodRaysH == halfH && g_bGodRaysHDR == wantHDR)
        return true;

    DestroyGodRaysResources();

    GLenum intFmt = wantHDR ? GL_RGBA16F : GL_RGBA8;
    GLenum pixType = wantHDR ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;

    if (!CreateColorFBO(halfW, halfH, intFmt, GL_RGBA, pixType, g_uiGodRaysFBO, g_uiGodRaysTex))
        return false;

    g_iGodRaysW = halfW;
    g_iGodRaysH = halfH;
    g_bGodRaysHDR = wantHDR;
    return true;
}

static void DrawFullscreenQuad(void)
{
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();
}

static void BindTexUnit(GLenum unit, GLuint texId)
{
    if (pglActiveTexture)
        pglActiveTexture(unit);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texId);
}

static void UnbindTexUnit(GLenum unit)
{
    if (pglActiveTexture)
        pglActiveTexture(unit);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

// ============================================================================
// Public API
// ============================================================================

bool WorldPostFX_Init(void)
{
    if (g_bPostFXInitialized)
        return true;

    if (!GL_InitExtensions())
        return false;

    if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D ||
        !pglCheckFramebufferStatus || !pglDeleteFramebuffers || !pglUseProgram || !pglActiveTexture)
    {
        return false;
    }

    GLuint vs = CompilePostFXShader(GL_VERTEX_SHADER, g_szPostFXVS);
    if (!vs)
        return false;

    // 1. GTAO + Bilateral Blur programs
    g_uiGTAOProgram = LinkPostFXProgram(vs, g_szGTAOFS);
    if (g_uiGTAOProgram)
    {
        u_gtao_depthTex    = pglGetUniformLocation(g_uiGTAOProgram, "u_depthTex");
        u_gtao_skyMaskTex  = pglGetUniformLocation(g_uiGTAOProgram, "u_skyMaskTex");
        u_gtao_invViewProj = pglGetUniformLocation(g_uiGTAOProgram, "u_invViewProj");
        u_gtao_viewProj    = pglGetUniformLocation(g_uiGTAOProgram, "u_viewProj");
        u_gtao_camPos      = pglGetUniformLocation(g_uiGTAOProgram, "u_camPos");
        u_gtao_camRight    = pglGetUniformLocation(g_uiGTAOProgram, "u_camRight");
        u_gtao_sceneSize   = pglGetUniformLocation(g_uiGTAOProgram, "u_sceneSize");
        u_gtao_depthTexel  = pglGetUniformLocation(g_uiGTAOProgram, "u_depthTexel");
        u_gtao_radius      = pglGetUniformLocation(g_uiGTAOProgram, "u_radius");
        u_gtao_aspect      = pglGetUniformLocation(g_uiGTAOProgram, "u_aspect");
        u_gtao_frameSeed   = pglGetUniformLocation(g_uiGTAOProgram, "u_frameSeed");
    }

    g_uiGTAOBlurProgram = LinkPostFXProgram(vs, g_szGTAOBlurFS);
    if (g_uiGTAOBlurProgram)
    {
        u_gtaoBlur_aoTex      = pglGetUniformLocation(g_uiGTAOBlurProgram, "u_aoTex");
        u_gtaoBlur_depthTex   = pglGetUniformLocation(g_uiGTAOBlurProgram, "u_depthTex");
        u_gtaoBlur_skyMaskTex = pglGetUniformLocation(g_uiGTAOBlurProgram, "u_skyMaskTex");
        u_gtaoBlur_blurDir    = pglGetUniformLocation(g_uiGTAOBlurProgram, "u_blurDir");
        u_gtaoBlur_sceneSize  = pglGetUniformLocation(g_uiGTAOBlurProgram, "u_sceneSize");
        u_gtaoBlur_depthTexel = pglGetUniformLocation(g_uiGTAOBlurProgram, "u_depthTexel");
    }

    // 2. Dual Kawase HDR Bloom programs
    g_uiBloomPrefilterProgram = LinkPostFXProgram(vs, g_szBloomPrefilterFS);
    if (g_uiBloomPrefilterProgram)
    {
        u_bloomPre_tex       = pglGetUniformLocation(g_uiBloomPrefilterProgram, "u_tex");
        u_bloomPre_srcTexel  = pglGetUniformLocation(g_uiBloomPrefilterProgram, "u_srcTexel");
        u_bloomPre_threshold = pglGetUniformLocation(g_uiBloomPrefilterProgram, "u_threshold");
    }

    g_uiBloomDownProgram = LinkPostFXProgram(vs, g_szBloomDownFS);
    if (g_uiBloomDownProgram)
    {
        u_bloomDown_tex       = pglGetUniformLocation(g_uiBloomDownProgram, "u_tex");
        u_bloomDown_halfPixel = pglGetUniformLocation(g_uiBloomDownProgram, "u_halfPixel");
    }

    g_uiBloomUpProgram = LinkPostFXProgram(vs, g_szBloomUpFS);
    if (g_uiBloomUpProgram)
    {
        u_bloomUp_tex       = pglGetUniformLocation(g_uiBloomUpProgram, "u_tex");
        u_bloomUp_halfPixel = pglGetUniformLocation(g_uiBloomUpProgram, "u_halfPixel");
    }

    // 3. Volumetric God Rays program
    g_uiGodRaysProgram = LinkPostFXProgram(vs, g_szGodRaysFS);
    if (g_uiGodRaysProgram)
    {
        u_gr_skyMaskTex  = pglGetUniformLocation(g_uiGodRaysProgram, "u_skyMaskTex");
        u_gr_sunScreenUV = pglGetUniformLocation(g_uiGodRaysProgram, "u_sunScreenUV");
        u_gr_sunInFront  = pglGetUniformLocation(g_uiGodRaysProgram, "u_sunInFront");
        u_gr_decay       = pglGetUniformLocation(g_uiGodRaysProgram, "u_decay");
        u_gr_sunTint     = pglGetUniformLocation(g_uiGodRaysProgram, "u_sunTint");
        u_gr_frameSeed   = pglGetUniformLocation(g_uiGodRaysProgram, "u_frameSeed");
    }

    pglDeleteShader(vs);

    g_bPostFXInitialized = true;
    return true;
}

void WorldPostFX_Shutdown(void)
{
    DestroyGTAOResources();
    DestroyBloomResources();
    DestroyGodRaysResources();

    if (pglDeleteProgram)
    {
        if (g_uiGTAOProgram)           { pglDeleteProgram(g_uiGTAOProgram);           g_uiGTAOProgram = 0; }
        if (g_uiGTAOBlurProgram)       { pglDeleteProgram(g_uiGTAOBlurProgram);       g_uiGTAOBlurProgram = 0; }
        if (g_uiBloomPrefilterProgram) { pglDeleteProgram(g_uiBloomPrefilterProgram); g_uiBloomPrefilterProgram = 0; }
        if (g_uiBloomDownProgram)      { pglDeleteProgram(g_uiBloomDownProgram);      g_uiBloomDownProgram = 0; }
        if (g_uiBloomUpProgram)        { pglDeleteProgram(g_uiBloomUpProgram);        g_uiBloomUpProgram = 0; }
        if (g_uiGodRaysProgram)        { pglDeleteProgram(g_uiGodRaysProgram);        g_uiGodRaysProgram = 0; }
    }
    else
    {
        g_uiGTAOProgram = 0;
        g_uiGTAOBlurProgram = 0;
        g_uiBloomPrefilterProgram = 0;
        g_uiBloomDownProgram = 0;
        g_uiBloomUpProgram = 0;
        g_uiGodRaysProgram = 0;
    }

    g_bPostFXInitialized = false;
    g_bGTAOActive = false;
    g_bBloomActive = false;
    g_bGodRaysActive = false;
}

void WorldPostFX_VidInit(void)
{
    WorldPostFX_Shutdown();
    WorldPostFX_Init();
}

void WorldPostFX_Execute(
    int screenW,
    int screenH,
    GLuint sceneColorTex,
    GLuint sceneDepthTex,
    GLuint skyMaskTex,
    const float invViewProj[16],
    const float viewProj[16],
    const float camPos[3],
    const float sunDir[3])
{
    g_bGTAOActive = false;
    g_bBloomActive = false;
    g_bGodRaysActive = false;

    if (!g_Settings.master_enable || screenW <= 0 || screenH <= 0)
        return;

    bool wantGTAO    = g_Settings.gtao && (g_Settings.gtao_intensity > 0.001f) && (sceneDepthTex != 0) && (skyMaskTex != 0) && (invViewProj != NULL) && (viewProj != NULL) && (camPos != NULL);
    bool wantBloom   = g_Settings.bloom && (g_Settings.bloom_intensity > 0.001f) && (sceneColorTex != 0);
    bool wantGodRays = g_Settings.godrays && (g_Settings.godrays_intensity > 0.001f) && (skyMaskTex != 0) && (invViewProj != NULL) && (viewProj != NULL) && (camPos != NULL) && (sunDir != NULL);

    if (!wantGTAO && !wantBloom && !wantGodRays)
        return;

    if (!WorldPostFX_Init())
        return;

    if (wantGTAO && (!g_uiGTAOProgram || !g_uiGTAOBlurProgram))
        wantGTAO = false;
    if (wantBloom && (!g_uiBloomPrefilterProgram || !g_uiBloomDownProgram || !g_uiBloomUpProgram))
        wantBloom = false;
    if (wantGodRays && !g_uiGodRaysProgram)
        wantGodRays = false;

    if (!wantGTAO && !wantBloom && !wantGodRays)
        return;

    // Save caller GL state completely
    GLint prevDrawFBO = 0;
    GLint prevReadFBO = 0;
    GLint prevViewport[4] = { 0, 0, screenW, screenH };
    GLint prevActiveTex = GL_TEXTURE0;
    GLint prevProgram = 0;

    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDrawFBO);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevReadFBO);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_VIEWPORT_BIT | GL_TEXTURE_BIT);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    // Scene texture dimensions (always use sceneW/sceneH for sceneDepthTex, skyMaskTex, sceneColorTex!)
    int sceneW = WorldShader_GetSceneWidth();
    int sceneH = WorldShader_GetSceneHeight();
    if (sceneW <= 0 || sceneH <= 0)
    {
        sceneW = screenW;
        sceneH = screenH;
    }

    int nativeW = screenW;
    int nativeH = screenH;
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

    const int autoScale = GetPostFX3KAutoscaleMode();
    const bool is3KDisplay = (nativeW >= 2560 || nativeH >= 1600 || screenW >= 2560 || screenH >= 1600 || sceneW >= 2560 || sceneH >= 1600);

    // Cap PostFX base resolution to <= 1280x800 preserving aspect ratio on 3K+ when wm_3k_autoscale >= 1,
    // so half-res GTAO, GodRays, and Bloom[0] run at <= 640x400..720x450 instead of 1440x900+.
    int fxBaseW = sceneW;
    int fxBaseH = sceneH;
    if (autoScale >= 1 && is3KDisplay)
    {
        const float maxBaseW = 1280.0f;
        const float maxBaseH = 800.0f;
        if ((float)fxBaseW > maxBaseW || (float)fxBaseH > maxBaseH)
        {
            float scaleW = maxBaseW / (float)fxBaseW;
            float scaleH = maxBaseH / (float)fxBaseH;
            float scale = (scaleW < scaleH) ? scaleW : scaleH;
            fxBaseW = (int)((float)fxBaseW * scale + 0.5f);
            fxBaseH = (int)((float)fxBaseH * scale + 0.5f);
        }
    }
    if (fxBaseW < 2) fxBaseW = 2;
    if (fxBaseH < 2) fxBaseH = 2;
    fxBaseW = (fxBaseW + 1) & ~1;
    fxBaseH = (fxBaseH + 1) & ~1;

    const int halfW = (fxBaseW > 1) ? (fxBaseW / 2) : 1;
    const int halfH = (fxBaseH > 1) ? (fxBaseH / 2) : 1;
    const float frameSeed = (float)(WorldShader_GetRenderFrameIndex() & 63u);
    const bool wantHDR = WorldShader_IsSceneHDR();

    float viewMat[16] = { 0 };
    WorldShader_GetViewMatrix(viewMat);
    float camRight[3] = { viewMat[0], viewMat[4], viewMat[8] };
    float crLen = sqrtf(camRight[0] * camRight[0] + camRight[1] * camRight[1] + camRight[2] * camRight[2]);
    if (crLen > 1e-5f)
    {
        camRight[0] /= crLen;
        camRight[1] /= crLen;
        camRight[2] /= crLen;
    }
    else
    {
        camRight[0] = 1.0f;
        camRight[1] = 0.0f;
        camRight[2] = 0.0f;
    }

    // ========================================================================
    // Effect 2: GTAO / SSAO Contact Shadows + 2-Pass Bilateral Blur (H -> V)
    // ========================================================================
    if (wantGTAO && EnsureGTAOFBOs(halfW, halfH))
    {
        float radius = g_Settings.gtao_radius;
        if (radius < 4.0f) radius = 4.0f;
        if (radius > 128.0f) radius = 128.0f;

        float aspect = (float)sceneW / (float)sceneH;
        float depthTexelX = 1.0f / (float)sceneW;
        float depthTexelY = 1.0f / (float)sceneH;

        // Pass 2.1: Half-res GTAO -> g_uiGTAOBlurFBO (g_uiGTAOBlurTex)
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiGTAOBlurFBO);
        glViewport(0, 0, halfW, halfH);

        pglUseProgram(g_uiGTAOProgram);
        BindTexUnit(GL_TEXTURE0, sceneDepthTex);
        BindTexUnit(GL_TEXTURE1, skyMaskTex);

        pglUniform1i(u_gtao_depthTex, 0);
        pglUniform1i(u_gtao_skyMaskTex, 1);
        pglUniformMatrix4fv(u_gtao_invViewProj, 1, GL_FALSE, invViewProj);
        pglUniformMatrix4fv(u_gtao_viewProj, 1, GL_FALSE, viewProj);
        pglUniform3f(u_gtao_camPos, camPos[0], camPos[1], camPos[2]);
        pglUniform3f(u_gtao_camRight, camRight[0], camRight[1], camRight[2]);
        pglUniform2f(u_gtao_sceneSize, (float)sceneW, (float)sceneH);
        pglUniform2f(u_gtao_depthTexel, depthTexelX, depthTexelY);
        pglUniform1f(u_gtao_radius, radius);
        pglUniform1f(u_gtao_aspect, aspect);
        pglUniform1f(u_gtao_frameSeed, frameSeed);

        DrawFullscreenQuad();

        // Pass 2.2: Bilateral Blur Horizontal (g_uiGTAOBlurTex -> g_uiGTAOFBO)
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiGTAOFBO);
        glViewport(0, 0, halfW, halfH);

        pglUseProgram(g_uiGTAOBlurProgram);
        BindTexUnit(GL_TEXTURE0, g_uiGTAOBlurTex);
        BindTexUnit(GL_TEXTURE1, sceneDepthTex);
        BindTexUnit(GL_TEXTURE2, skyMaskTex);

        pglUniform1i(u_gtaoBlur_aoTex, 0);
        pglUniform1i(u_gtaoBlur_depthTex, 1);
        pglUniform1i(u_gtaoBlur_skyMaskTex, 2);
        pglUniform2f(u_gtaoBlur_blurDir, 1.0f / (float)halfW, 0.0f);
        pglUniform2f(u_gtaoBlur_sceneSize, (float)sceneW, (float)sceneH);
        pglUniform2f(u_gtaoBlur_depthTexel, depthTexelX, depthTexelY);

        DrawFullscreenQuad();

        // Pass 2.3: Bilateral Blur Vertical (g_uiGTAOTex -> g_uiGTAOBlurFBO / g_uiGTAOBlurTex)
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiGTAOBlurFBO);
        glViewport(0, 0, halfW, halfH);

        BindTexUnit(GL_TEXTURE0, g_uiGTAOTex);
        pglUniform2f(u_gtaoBlur_blurDir, 0.0f, 1.0f / (float)halfH);

        DrawFullscreenQuad();

        UnbindTexUnit(GL_TEXTURE2);
        UnbindTexUnit(GL_TEXTURE1);
        UnbindTexUnit(GL_TEXTURE0);

        g_bGTAOActive = (g_uiGTAOBlurTex != 0);
    }

    // ========================================================================
    // Effect 3: Dual Kawase HDR Bloom (Prefilter + 4 Down + 4 Up)
    // ========================================================================
    if (wantBloom && EnsureBloomFBOs(fxBaseW, fxBaseH, wantHDR))
    {
        float threshold = g_Settings.bloom_threshold;
        if (threshold < 0.05f) threshold = 0.05f;
        if (threshold > 4.0f) threshold = 4.0f;

        float spread = g_Settings.bloom_spread;
        if (spread < 0.2f) spread = 0.2f;
        if (spread > 3.0f) spread = 3.0f;

        // Pass 0: Bright-Pass Prefilter + Karis Average (sceneColorTex -> mip[0])
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiBloomFBO[0]);
        glViewport(0, 0, g_iBloomW[0], g_iBloomH[0]);

        pglUseProgram(g_uiBloomPrefilterProgram);
        BindTexUnit(GL_TEXTURE0, sceneColorTex);
        pglUniform1i(u_bloomPre_tex, 0);
        pglUniform2f(u_bloomPre_srcTexel, 1.0f / (float)sceneW, 1.0f / (float)sceneH);
        pglUniform1f(u_bloomPre_threshold, threshold);

        DrawFullscreenQuad();

        // 4 Downsample passes: mip[0]->mip[1]->mip[2]->mip[3]->mip[4]
        pglUseProgram(g_uiBloomDownProgram);
        pglUniform1i(u_bloomDown_tex, 0);
        for (int i = 0; i < BLOOM_MIP_COUNT - 1; ++i)
        {
            pglBindFramebuffer(GL_FRAMEBUFFER, g_uiBloomFBO[i + 1]);
            glViewport(0, 0, g_iBloomW[i + 1], g_iBloomH[i + 1]);

            BindTexUnit(GL_TEXTURE0, g_uiBloomTex[i]);
            pglUniform2f(u_bloomDown_halfPixel, 1.0f / (float)g_iBloomW[i], 1.0f / (float)g_iBloomH[i]);

            DrawFullscreenQuad();
        }

        // 4 Upsample passes: mip[4]->mip[3]->mip[2]->mip[1]->mip[0] (8-tap tent + energy-conserving blend)
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        pglUseProgram(g_uiBloomUpProgram);
        pglUniform1i(u_bloomUp_tex, 0);
        for (int i = BLOOM_MIP_COUNT - 2; i >= 0; --i)
        {
            pglBindFramebuffer(GL_FRAMEBUFFER, g_uiBloomFBO[i]);
            glViewport(0, 0, g_iBloomW[i], g_iBloomH[i]);

            BindTexUnit(GL_TEXTURE0, g_uiBloomTex[i + 1]);
            pglUniform2f(u_bloomUp_halfPixel,
                (0.75f / (float)g_iBloomW[i + 1]) * spread,
                (0.75f / (float)g_iBloomH[i + 1]) * spread);

            DrawFullscreenQuad();
        }

        glDisable(GL_BLEND);
        UnbindTexUnit(GL_TEXTURE0);

        g_bBloomActive = (g_uiBloomTex[0] != 0);
    }

    // ========================================================================
    // Effect 4: Half-Res Volumetric God Rays
    // ========================================================================
    if (wantGodRays && EnsureGodRaysFBO(halfW, halfH, wantHDR))
    {
        float sdx = sunDir[0];
        float sdy = sunDir[1];
        float sdz = sunDir[2];
        float sLen = sqrtf(sdx * sdx + sdy * sdy + sdz * sdz);
        if (sLen > 1e-5f)
        {
            sdx /= sLen;
            sdy /= sLen;
            sdz /= sLen;
        }
        else
        {
            sdx = 0.629f;
            sdy = 0.567f;
            sdz = 0.530f;
        }

        // Extract camera forward from invViewProj * (0, 0, 1, 1) - camPos
        float fx = 0.0f, fy = 0.0f, fz = 0.0f;
        float farX = invViewProj[8]  + invViewProj[12];
        float farY = invViewProj[9]  + invViewProj[13];
        float farZ = invViewProj[10] + invViewProj[14];
        float farW = invViewProj[11] + invViewProj[15];
        if (fabsf(farW) > 1e-5f)
        {
            fx = (farX / farW) - camPos[0];
            fy = (farY / farW) - camPos[1];
            fz = (farZ / farW) - camPos[2];
        }
        else
        {
            fx = viewProj[3];
            fy = viewProj[7];
            fz = viewProj[11];
        }
        float fLen = sqrtf(fx * fx + fy * fy + fz * fz);
        if (fLen > 1e-5f)
        {
            fx /= fLen;
            fy /= fLen;
            fz /= fLen;
        }
        float sunInFront = fx * sdx + fy * sdy + fz * sdz;

        // Project camPos + sunDir * 4096.0 via viewProj
        float swx = camPos[0] + sdx * 4096.0f;
        float swy = camPos[1] + sdy * 4096.0f;
        float swz = camPos[2] + sdz * 4096.0f;

        float clipX = viewProj[0] * swx + viewProj[4] * swy + viewProj[8]  * swz + viewProj[12];
        float clipY = viewProj[1] * swx + viewProj[5] * swy + viewProj[9]  * swz + viewProj[13];
        float clipW = viewProj[3] * swx + viewProj[7] * swy + viewProj[11] * swz + viewProj[15];

        float safeW = (clipW > 0.05f) ? clipW : 0.05f;
        float sunU = (clipX / safeW) * 0.5f + 0.5f;
        float sunV = (clipY / safeW) * 0.5f + 0.5f;

        float decay = g_Settings.godrays_decay;
        if (decay < 0.80f) decay = 0.80f;
        if (decay > 0.995f) decay = 0.995f;

        // Warm sun tint modulated subtly by sun elevation & sunset/night atmosphere
        float elevT = (sdz - 0.08f) / 0.50f;
        if (elevT < 0.0f) elevT = 0.0f;
        if (elevT > 1.0f) elevT = 1.0f;
        bool isDynW = WorldWeather_IsDynamicActive();
        float tintR = isDynW ? 0.96f : 1.00f;
        float tintG = isDynW ? (0.72f + 0.20f * elevT) : (0.62f + 0.28f * elevT);
        float tintB = isDynW ? (0.46f + 0.34f * elevT) : (0.28f + 0.44f * elevT);
        bool effSunset = g_Settings.sunset_enable;
        float effSunsetWarmth = g_Settings.sunset_warmth;
        WorldWeather_GetEffectiveSunset(&effSunset, &effSunsetWarmth);
        if (effSunset)
        {
            float w = (effSunsetWarmth < 0.0f) ? 0.0f : ((effSunsetWarmth > 1.0f) ? 1.0f : effSunsetWarmth);
            if (isDynW && !g_Settings.sunset_enable)
            {
                tintR *= (1.0f + 0.03f * w);
                tintG *= (1.0f - 0.05f * w);
                tintB *= (1.0f - 0.12f * w);
            }
            else
            {
                tintR *= (1.0f + 0.06f * w);
                tintG *= (1.0f - 0.10f * w);
                tintB *= (1.0f - 0.28f * w);
            }
        }
        else if (g_Settings.night_enable)
        {
            tintR = 0.52f;
            tintG = 0.68f;
            tintB = 1.00f;
        }

        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiGodRaysFBO);
        glViewport(0, 0, halfW, halfH);

        pglUseProgram(g_uiGodRaysProgram);
        BindTexUnit(GL_TEXTURE0, skyMaskTex);
        pglUniform1i(u_gr_skyMaskTex, 0);
        pglUniform2f(u_gr_sunScreenUV, sunU, sunV);
        pglUniform1f(u_gr_sunInFront, sunInFront);
        pglUniform1f(u_gr_decay, decay);
        pglUniform3f(u_gr_sunTint, tintR, tintG, tintB);
        pglUniform1f(u_gr_frameSeed, frameSeed);

        DrawFullscreenQuad();

        UnbindTexUnit(GL_TEXTURE0);

        g_bGodRaysActive = (g_uiGodRaysTex != 0);
    }

    // Restore caller GL state completely
    pglUseProgram((GLuint)prevProgram);
    if (pglActiveTexture)
        pglActiveTexture((GLenum)prevActiveTex);

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glPopAttrib();

    if (prevDrawFBO == prevReadFBO)
    {
        pglBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevDrawFBO);
    }
    else
    {
        pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDrawFBO);
        pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevReadFBO);
    }
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
}

GLuint WorldPostFX_GetGTAOTex(void)
{
    return WorldPostFX_IsGTAOActive() ? g_uiGTAOBlurTex : 0;
}

GLuint WorldPostFX_GetBloomTex(void)
{
    return WorldPostFX_IsBloomActive() ? g_uiBloomTex[0] : 0;
}

GLuint WorldPostFX_GetGodRaysTex(void)
{
    return WorldPostFX_IsGodRaysActive() ? g_uiGodRaysTex : 0;
}

bool WorldPostFX_IsGTAOActive(void)
{
    return g_bPostFXInitialized && g_Settings.master_enable && g_Settings.gtao && g_bGTAOActive && (g_uiGTAOBlurTex != 0);
}

bool WorldPostFX_IsBloomActive(void)
{
    return g_bPostFXInitialized && g_Settings.master_enable && g_Settings.bloom && g_bBloomActive && (g_uiBloomTex[0] != 0);
}

bool WorldPostFX_IsGodRaysActive(void)
{
    return g_bPostFXInitialized && g_Settings.master_enable && g_Settings.godrays && g_bGodRaysActive && (g_uiGodRaysTex != 0);
}
