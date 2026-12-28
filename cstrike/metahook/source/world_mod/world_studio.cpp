#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <com_model.h>
#include <studio.h>
#include <r_studioint.h>
#include <ref_params.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <algorithm>
#include "plugins.h"
#include "gl_framework.h"
#include "world_mod.h"
#include "world_shader.h"
#include "world_studio.h"

#ifndef GL_SHADER_TYPE
#define GL_SHADER_TYPE 0x8B4F
#endif

struct StudioDrawState
{
    bool inStudioDraw;
    bool needChrome;
    bool needSkinLight;
    bool isViewModel;
    bool isPlayer;
    bool isWeapon;
    bool isProp;
};

static bool s_bHooksInstalled = false;
static hook_t* s_pHook_R_DrawViewModel = NULL;
static hook_t* s_pHook_R_GLStudioDrawPoints = NULL;
static hook_t* s_pHook_wglGetProcAddress = NULL;
static hook_t* s_pHook_glBegin = NULL;
static hook_t* s_pHook_glVertex3f = NULL;
static hook_t* s_pHook_glVertex3fv = NULL;
static hook_t* s_pHook_glShaderSource = NULL;
static hook_t* s_pHook_glDeleteShader = NULL;
static hook_t* s_pHook_glLinkProgram = NULL;
static hook_t* s_pHook_glUseProgram = NULL;

static void (*g_pfnOrig_R_DrawViewModel)(void) = NULL;
static void (*g_pfnOrig_R_GLStudioDrawPoints)(void) = NULL;
static PROC (APIENTRY *g_pfnOrig_wglGetProcAddress)(LPCSTR) = NULL;
static void (APIENTRY *g_pfnOrig_glBegin)(GLenum) = NULL;
static void (APIENTRY *g_pfnOrig_glVertex3f)(GLfloat, GLfloat, GLfloat) = NULL;
static void (APIENTRY *g_pfnOrig_glVertex3fv)(const GLfloat*) = NULL;
static PFNGLSHADERSOURCEPROC g_pfnOrig_glShaderSource = NULL;
static PFNGLDELETESHADERPROC g_pfnOrig_glDeleteShader = NULL;
static PFNGLLINKPROGRAMPROC g_pfnOrig_glLinkProgram = NULL;
static PFNGLUSEPROGRAMPROC g_pfnOrig_glUseProgram = NULL;

// Local GL procs resolved via original wglGetProcAddress so csldr hooks work
// even before WorldShader's GL_InitExtensions() runs.
typedef void (APIENTRY *PFNGLGETATTACHEDSHADERSPROC)(GLuint program, GLsizei maxCount, GLsizei *count, GLuint *shaders);
static PFNGLGETSHADERIVPROC s_pfnGetShaderiv = NULL;
static PFNGLGETPROGRAMIVPROC s_pfnGetProgramiv = NULL;
static PFNGLGETATTACHEDSHADERSPROC s_pfnGetAttachedShaders = NULL;
static PFNGLGETUNIFORMLOCATIONPROC s_pfnGetUniformLocation = NULL;
static PFNGLUNIFORM1IPROC s_pfnUniform1i = NULL;
static PFNGLUNIFORM1FPROC s_pfnUniform1f = NULL;
static PFNGLUNIFORM3FPROC s_pfnUniform3f = NULL;

static engine_studio_api_t* s_pEngineStudio = NULL;
static engine_studio_api_t* s_pHookedStudioAPI = NULL;
static void (*s_pfnOrig_StudioSetupModel)(int bodypart, void** ppbodypart, void** ppsubmodel) = NULL;
static mstudiomodel_t* s_pCurSubmodel = NULL;
static studiohdr_t* s_pCurStudioHdr = NULL;

// Direct hw.dll pointers extracted from R_GLStudioDrawPoints
static studiohdr_t** s_ppStudioHdr = NULL;
static mstudiomodel_t** s_ppSubModel = NULL;
static float** s_ppvTransVerts = NULL;

static bool s_bDrawingViewModel = false;
static StudioDrawState s_CurState = { false, false, false, false, false, false, false };

// csldr fastpath shader augmentation state
struct CSLDRProgramInfo
{
    GLuint program;
    bool isAugmented;
    GLint loc_sunDirView;
    GLint loc_skinLightEnable;
    GLint loc_rimIntensity;
    GLint loc_specIntensity;
    GLint loc_chromeEnable;
    GLint loc_chromeIntensity;
    GLint loc_chromeFresnel;
    GLint loc_chromeStyle;
    GLint loc_chromeTint;
};

static std::vector<CSLDRProgramInfo> s_CSLDRPrograms;
static std::vector<GLuint> s_AugmentedShaders;
static bool s_bWglSawShaderSource = false;
static bool s_bCSLDRAugmentedReady = false;
static bool s_bCSLDRAugmentFailed = false;
static bool s_bFlushedCSLDR = false;
static GLuint s_uiCurrentProgram = 0;

// Unified Studio Surface Program (Fallback path for studio_fastpath == 0 or <100 polys)
static GLuint g_uiStudioSurfaceProgram = 0;
static GLint u_loc_diffuseTex = -1;
static GLint u_loc_sunDirView = -1;
static GLint u_loc_skinLightEnable = -1;
static GLint u_loc_rimIntensity = -1;
static GLint u_loc_specIntensity = -1;
static GLint u_loc_chromeEnable = -1;
static GLint u_loc_chromeIntensity = -1;
static GLint u_loc_chromeFresnel = -1;
static GLint u_loc_chromeStyle = -1;
static GLint u_loc_chromeTint = -1;

// Position-welded smooth bone-local normal cache per (studiohdr_t*, mstudiomodel_t*)
struct Vec3Data
{
    float x, y, z;
};

struct SmoothSubmodelCache
{
    studiohdr_t* pHdr;
    mstudiomodel_t* pSub;
    int numVerts;
    std::vector<Vec3Data> weldedNormals;
    std::vector<uint8_t> vertBones;
};

static std::vector<SmoothSubmodelCache> s_SmoothNormalCache;

// Active per-draw smooth world-space normal state during R_GLStudioDrawPoints
static bool s_bInShadedDrawPoints = false;
static bool s_bHasCurNormals = false;
static bool s_bVertHashBuilt = false;
static int s_iCurNumVerts = 0;
static std::vector<Vec3Data> s_CurWorldNormals;

struct VertHashSlot
{
    uint32_t gen;
    uint32_t kx, ky, kz;
    int vertIdx;
};

static const int VERT_HASH_SIZE = 16384;
static const int VERT_HASH_MASK = VERT_HASH_SIZE - 1;
static VertHashSlot s_VertHash[VERT_HASH_SIZE];
static uint32_t s_uVertHashGen = 0;

static const char* g_szStudioSurfaceVS =
    "#version 120\n"
    "varying vec3 v_viewPos;\n"
    "varying vec3 v_viewNorm;\n"
    "varying vec2 v_texCoord;\n"
    "varying vec4 v_color;\n"
    "void main()\n"
    "{\n"
    "    vec4 vp = gl_ModelViewMatrix * gl_Vertex;\n"
    "    v_viewPos = vp.xyz;\n"
    "    vec3 vn = gl_NormalMatrix * gl_Normal;\n"
    "    float vnLen = length(vn);\n"
    "    v_viewNorm = (vnLen > 1e-5) ? (vn / vnLen) : vec3(0.0, 0.0, 1.0);\n"
    "    v_texCoord = gl_MultiTexCoord0.xy;\n"
    "    v_color = gl_Color;\n"
    "    gl_FrontColor = gl_Color;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* g_szStudioSurfaceFS =
    "#version 120\n"
    "uniform sampler2D u_diffuseTex;\n"
    "uniform vec3 u_sunDirView;\n"
    "uniform int u_skinLightEnable;\n"
    "uniform float u_rimIntensity;\n"
    "uniform float u_specIntensity;\n"
    "uniform int u_chromeEnable;\n"
    "uniform float u_chromeIntensity;\n"
    "uniform float u_chromeFresnel;\n"
    "uniform int u_chromeStyle;\n"
    "uniform vec3 u_chromeTint;\n"
    "\n"
    "varying vec3 v_viewPos;\n"
    "varying vec3 v_viewNorm;\n"
    "varying vec2 v_texCoord;\n"
    "varying vec4 v_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    vec4 texColor = texture2D(u_diffuseTex, v_texCoord);\n"
    "    vec3 finalRGB = texColor.rgb * v_color.rgb;\n"
    "\n"
    "    vec3 V = normalize(-v_viewPos + vec3(0.0, 0.0, 0.0001));\n"
    "    float nLen = length(v_viewNorm);\n"
    "    vec3 nSmoothed = (nLen > 1e-5) ? (v_viewNorm / nLen) : V;\n"
    "    if (dot(nSmoothed, V) < 0.0)\n"
    "        nSmoothed = -nSmoothed;\n"
    "\n"
    "    vec3 sunDir = normalize(u_sunDirView);\n"
    "    vec3 fillDir = normalize(vec3(-0.42, 0.58, 0.70));\n"
    "\n"
    "    if (u_chromeEnable != 0)\n"
    "    {\n"
    "        vec3 N_chrome = normalize(mix(nSmoothed, V, 0.08));\n"
    "        vec3 R = reflect(-V, N_chrome);\n"
    "\n"
    "        float skyGrad = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);\n"
    "        float horizonBand = pow(clamp(1.0 - abs(R.y), 0.0, 1.0), 4.5);\n"
    "        float sunEnvSpec = pow(clamp(dot(R, sunDir), 0.0, 1.0), 24.0);\n"
    "        float fillEnvSpec = pow(clamp(dot(R, fillDir), 0.0, 1.0), 12.0);\n"
    "\n"
    "        vec3 envCol = mix(vec3(0.14, 0.16, 0.20), vec3(0.76, 0.86, 0.98), skyGrad);\n"
    "        envCol += vec3(0.95, 0.98, 1.00) * horizonBand * 0.85;\n"
    "        envCol += vec3(1.25, 1.18, 1.05) * sunEnvSpec * 1.65;\n"
    "        envCol += vec3(0.55, 0.65, 0.80) * fillEnvSpec * 0.75;\n"
    "\n"
    "        float fresnelC = pow(1.0 - clamp(dot(N_chrome, V), 0.0, 1.0), clamp(u_chromeFresnel, 1.0, 5.0));\n"
    "        float styleBoost = (u_chromeStyle == 4) ? 1.18 : ((u_chromeStyle == 1) ? 1.08 : 1.0);\n"
    "        float vtxLum = clamp(dot(v_color.rgb, vec3(0.299, 0.587, 0.114)) * 1.35, 0.25, 1.15);\n"
    "        vec3 chromeRGB = envCol * u_chromeTint * (0.42 + 0.58 * vtxLum) * styleBoost + u_chromeTint * (fresnelC * 0.65);\n"
    "\n"
    "        vec3 litDiffuse = texColor.rgb * clamp(v_color.rgb * 1.35, 0.20, 1.15);\n"
    "        float reflectAmt = clamp(u_chromeIntensity * (0.45 + 0.55 * fresnelC), 0.0, 0.96);\n"
    "        finalRGB = mix(litDiffuse, chromeRGB, reflectAmt);\n"
    "    }\n"
    "\n"
    "    if (u_skinLightEnable != 0)\n"
    "    {\n"
    "        vec3 N_skin = normalize(mix(nSmoothed, V, 0.14));\n"
    "        float lumAtten = clamp(dot(v_color.rgb, vec3(0.299, 0.587, 0.114)) * 1.2 + 0.25, 0.25, 1.0);\n"
    "\n"
    "        // Soft Fresnel Rim-Light (fixed rim_power = 2.6)\n"
    "        float fresnelRim = pow(1.0 - clamp(dot(N_skin, V), 0.0, 1.0), 2.6);\n"
    "        float rimDirWrap = 0.45 + 0.55 * clamp(dot(N_skin, sunDir) * 0.5 + 0.5, 0.0, 1.0);\n"
    "        vec3 rimColor = mix(vec3(0.68, 0.82, 1.0), vec3(1.0, 0.93, 0.82), clamp(sunDir.y * 0.5 + 0.5, 0.0, 1.0));\n"
    "        vec3 rimContrib = rimColor * (fresnelRim * rimDirWrap * lumAtten * u_rimIntensity * 0.65);\n"
    "\n"
    "        // Blinn-Phong / GGX-weighted Specular aligned to unified sunDir + fill light (fixed spec_power = 32.0)\n"
    "        vec3 H_sun = normalize(sunDir + V);\n"
    "        vec3 H_fill = normalize(fillDir + V);\n"
    "        float texLuma = dot(texColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        float glossWeight = mix(0.45, 1.0, smoothstep(0.15, 0.75, texLuma));\n"
    "        float specSun = pow(clamp(dot(N_skin, H_sun), 0.0, 1.0), 32.0);\n"
    "        float specFill = pow(clamp(dot(N_skin, H_fill), 0.0, 1.0), 32.0) * 0.45;\n"
    "        vec3 specContrib = (vec3(1.0, 0.96, 0.90) * specSun + vec3(0.75, 0.85, 1.0) * specFill) * (u_specIntensity * glossWeight * lumAtten * 0.85);\n"
    "\n"
    "        finalRGB += rimContrib + specContrib;\n"
    "    }\n"
    "\n"
    "    gl_FragColor = vec4(max(finalRGB, vec3(0.0)), texColor.a * v_color.a);\n"
    "}\n";

static void EnsureCSLDRGLProcs(void)
{
    if (s_pfnGetShaderiv && s_pfnGetProgramiv && s_pfnGetAttachedShaders &&
        s_pfnGetUniformLocation && s_pfnUniform1i && s_pfnUniform1f && s_pfnUniform3f)
        return;

    auto resolveRaw = [](const char* name) -> PROC
    {
        PROC p = NULL;
        if (g_pfnOrig_wglGetProcAddress)
            p = g_pfnOrig_wglGetProcAddress(name);
        else
            p = wglGetProcAddress(name);
        if (!p)
        {
            HMODULE hGL = GetModuleHandleA("opengl32.dll");
            if (hGL)
                p = GetProcAddress(hGL, name);
        }
        return p;
    };

    if (!s_pfnGetShaderiv)
        s_pfnGetShaderiv = (PFNGLGETSHADERIVPROC)resolveRaw("glGetShaderiv");
    if (!s_pfnGetProgramiv)
        s_pfnGetProgramiv = (PFNGLGETPROGRAMIVPROC)resolveRaw("glGetProgramiv");
    if (!s_pfnGetAttachedShaders)
        s_pfnGetAttachedShaders = (PFNGLGETATTACHEDSHADERSPROC)resolveRaw("glGetAttachedShaders");
    if (!s_pfnGetUniformLocation)
        s_pfnGetUniformLocation = (PFNGLGETUNIFORMLOCATIONPROC)resolveRaw("glGetUniformLocation");
    if (!s_pfnUniform1i)
        s_pfnUniform1i = (PFNGLUNIFORM1IPROC)resolveRaw("glUniform1i");
    if (!s_pfnUniform1f)
        s_pfnUniform1f = (PFNGLUNIFORM1FPROC)resolveRaw("glUniform1f");
    if (!s_pfnUniform3f)
        s_pfnUniform3f = (PFNGLUNIFORM3FPROC)resolveRaw("glUniform3f");
}

static bool IsAugmentedShader(GLuint shader)
{
    for (size_t i = 0; i < s_AugmentedShaders.size(); ++i)
    {
        if (s_AugmentedShaders[i] == shader)
            return true;
    }
    return false;
}

static void MarkAugmentedShader(GLuint shader, bool augmented)
{
    for (size_t i = 0; i < s_AugmentedShaders.size(); ++i)
    {
        if (s_AugmentedShaders[i] == shader)
        {
            if (!augmented)
                s_AugmentedShaders.erase(s_AugmentedShaders.begin() + i);
            return;
        }
    }
    if (augmented && shader != 0)
        s_AugmentedShaders.push_back(shader);
}

static bool ProgramHasAugmentedShader(GLuint program)
{
    if (!s_pfnGetAttachedShaders || program == 0)
        return false;

    GLuint attached[8] = { 0 };
    GLsizei attachedCount = 0;
    s_pfnGetAttachedShaders(program, 8, &attachedCount, attached);
    for (GLsizei i = 0; i < attachedCount; ++i)
    {
        if (IsAugmentedShader(attached[i]))
            return true;
    }
    return false;
}

static void ComputeSunDirView(float outSunView[3])
{
    float sunWorld[3] = { 0.6f, 0.55f, 0.58f };
    WorldShader_GetSunDirection(sunWorld);

    float viewMat[16];
    WorldShader_GetViewMatrix(viewMat);

    // Transform world-space sun direction into view space using upper 3x3 of column-major view matrix
    float sunViewX = viewMat[0] * sunWorld[0] + viewMat[4] * sunWorld[1] + viewMat[8]  * sunWorld[2];
    float sunViewY = viewMat[1] * sunWorld[0] + viewMat[5] * sunWorld[1] + viewMat[9]  * sunWorld[2];
    float sunViewZ = viewMat[2] * sunWorld[0] + viewMat[6] * sunWorld[1] + viewMat[10] * sunWorld[2];
    float sunLen = sqrtf(sunViewX * sunViewX + sunViewY * sunViewY + sunViewZ * sunViewZ);
    if (sunLen > 1e-5f)
    {
        outSunView[0] = sunViewX / sunLen;
        outSunView[1] = sunViewY / sunLen;
        outSunView[2] = sunViewZ / sunLen;
    }
    else
    {
        outSunView[0] = 0.45f;
        outSunView[1] = 0.70f;
        outSunView[2] = 0.55f;
    }
}

static CSLDRProgramInfo* FindCSLDRProgram(GLuint program)
{
    for (size_t i = 0; i < s_CSLDRPrograms.size(); ++i)
    {
        if (s_CSLDRPrograms[i].program == program)
            return &s_CSLDRPrograms[i];
    }
    return NULL;
}

static void UpdateCSLDRProgramUniforms(const CSLDRProgramInfo* info)
{
    if (!info || !info->isAugmented)
        return;

    // GLOWSHELL / ADDITIVE csldr shader variants intentionally strip our FS uniforms
    if (info->loc_chromeEnable < 0 && info->loc_skinLightEnable < 0)
        return;

    EnsureCSLDRGLProcs();
    if (!s_pfnUniform1i || !s_pfnUniform1f || !s_pfnUniform3f)
        return;

    bool chromeEn = false;
    bool skinEn = false;

    if (g_Settings.master_enable && s_CurState.inStudioDraw)
    {
        chromeEn = s_CurState.needChrome;
        skinEn = s_CurState.needSkinLight;

        if (chromeEn || skinEn)
        {
            GLint envMode = 0;
            glGetTexEnviv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, &envMode);
            if (envMode == GL_COMBINE)
            {
                chromeEn = false;
                skinEn = false;
            }
        }
    }

    if (info->loc_chromeEnable >= 0) s_pfnUniform1i(info->loc_chromeEnable, chromeEn ? 1 : 0);
    if (info->loc_skinLightEnable >= 0) s_pfnUniform1i(info->loc_skinLightEnable, skinEn ? 1 : 0);

    if (!chromeEn && !skinEn)
        return;

    float sunView[3];
    ComputeSunDirView(sunView);
    if (info->loc_sunDirView >= 0) s_pfnUniform3f(info->loc_sunDirView, sunView[0], sunView[1], sunView[2]);

    if (skinEn)
    {
        if (info->loc_rimIntensity >= 0) s_pfnUniform1f(info->loc_rimIntensity, g_Settings.skin_rim_intensity);
        if (info->loc_specIntensity >= 0) s_pfnUniform1f(info->loc_specIntensity, g_Settings.skin_spec_intensity);
    }

    if (chromeEn)
    {
        if (info->loc_chromeIntensity >= 0) s_pfnUniform1f(info->loc_chromeIntensity, g_Settings.chrome_reflectivity);
        if (info->loc_chromeFresnel >= 0) s_pfnUniform1f(info->loc_chromeFresnel, g_Settings.chrome_fresnel);
        if (info->loc_chromeStyle >= 0) s_pfnUniform1i(info->loc_chromeStyle, g_Settings.chrome_style);
        if (info->loc_chromeTint >= 0) s_pfnUniform3f(info->loc_chromeTint, g_Settings.chrome_tint[0], g_Settings.chrome_tint[1], g_Settings.chrome_tint[2]);
    }
}

static bool AugmentCSLDRShaderSource(GLuint shader, std::string& fullSrc)
{
    if (fullSrc.find("v_wm_viewNorm") != std::string::npos ||
        fullSrc.find("u_wm_chromeEnable") != std::string::npos)
        return false;

    EnsureCSLDRGLProcs();

    GLint shaderType = 0;
    if (s_pfnGetShaderiv)
        s_pfnGetShaderiv(shader, GL_SHADER_TYPE, &shaderType);

    if (shaderType == 0)
    {
        if (fullSrc.find("#define VERTEX_SHADER") != std::string::npos)
            shaderType = GL_VERTEX_SHADER;
        else if (fullSrc.find("#define FRAGMENT_SHADER") != std::string::npos)
            shaderType = GL_FRAGMENT_SHADER;
    }

    if (shaderType == GL_VERTEX_SHADER)
    {
        if (fullSrc.find("normal_anim") == std::string::npos ||
            fullSrc.find("u_bones") == std::string::npos)
            return false;

        size_t vsSection = fullSrc.find("#if defined(VERTEX_SHADER)");
        if (vsSection == std::string::npos)
            vsSection = 0;

        size_t vsMain = fullSrc.find("void main()", vsSection);
        if (vsMain == std::string::npos)
            return false;

        static const char* kVSDecls =
            "\nvarying vec3 v_wm_viewPos;\n"
            "varying vec3 v_wm_viewNorm;\n\n";

        size_t glPosAnchor = fullSrc.find("gl_Position = gl_ModelViewProjectionMatrix * vec4(pos_anim, 1.0);", vsMain);
        if (glPosAnchor == std::string::npos)
            return false;

        static const char* kVSBody =
            "\tv_wm_viewPos = (gl_ModelViewMatrix * vec4(pos_anim, 1.0)).xyz;\n"
            "\t{\n"
            "\t\tvec3 wm_vn = gl_NormalMatrix * normal_anim;\n"
            "\t\tfloat wm_vnLen = length(wm_vn);\n"
            "\t\tv_wm_viewNorm = (wm_vnLen > 1e-5) ? (wm_vn / wm_vnLen) : vec3(0.0, 0.0, 1.0);\n"
            "\t}\n\t";

        // Insert from back to front so earlier indices stay valid
        fullSrc.insert(glPosAnchor, kVSBody);
        fullSrc.insert(vsMain, kVSDecls);
        return true;
    }

    if (shaderType == GL_FRAGMENT_SHADER)
    {
        if (fullSrc.find("f_texcoord") == std::string::npos ||
            fullSrc.find("u_tex_masked") == std::string::npos)
            return false;

        size_t fsSection = fullSrc.find("#if defined(FRAGMENT_SHADER)");
        if (fsSection == std::string::npos)
            fsSection = 0;

        size_t fsMain = fullSrc.find("void main()", fsSection);
        if (fsMain == std::string::npos)
            return false;

        static const char* kFSDecls =
            "\nvarying vec3 v_wm_viewPos;\n"
            "varying vec3 v_wm_viewNorm;\n"
            "uniform vec3 u_wm_sunDirView;\n"
            "uniform int u_wm_skinLightEnable;\n"
            "uniform float u_wm_rimIntensity;\n"
            "uniform float u_wm_specIntensity;\n"
            "uniform int u_wm_chromeEnable;\n"
            "uniform float u_wm_chromeIntensity;\n"
            "uniform float u_wm_chromeFresnel;\n"
            "uniform int u_wm_chromeStyle;\n"
            "uniform vec3 u_wm_chromeTint;\n"
            "#ifndef LIGHTING_MODE_ADDITIVE\n"
            "#define LIGHTING_MODE_ADDITIVE 1\n"
            "#endif\n"
            "#ifndef LIGHTING_MODE_GLOWSHELL\n"
            "#define LIGHTING_MODE_GLOWSHELL 2\n"
            "#endif\n\n";

        size_t injectPos = std::string::npos;
        const char* kResultAnchor = "vec4 result = tex * f_color;";
        size_t resPos = fullSrc.find(kResultAnchor, fsMain);
        if (resPos != std::string::npos)
        {
            injectPos = resPos + strlen(kResultAnchor);
        }
        else
        {
            size_t fragColorPos = fullSrc.find("gl_FragColor = result;", fsMain);
            if (fragColorPos != std::string::npos)
                injectPos = fragColorPos;
        }

        if (injectPos == std::string::npos)
            return false;

        static const char* kFSBody =
            "\n#if !defined(LIGHTING_MODE) || ((LIGHTING_MODE != LIGHTING_MODE_GLOWSHELL) && (LIGHTING_MODE != LIGHTING_MODE_ADDITIVE))\n"
            "\tif (u_wm_chromeEnable != 0 || u_wm_skinLightEnable != 0)\n"
            "\t{\n"
            "\t\tvec3 finalRGB = result.rgb;\n"
            "\t\tvec3 V = normalize(-v_wm_viewPos + vec3(0.0, 0.0, 0.0001));\n"
            "\t\tfloat nLen = length(v_wm_viewNorm);\n"
            "\t\tvec3 nSmooth = (nLen > 1e-5) ? (v_wm_viewNorm / nLen) : V;\n"
            "\t\tif (dot(nSmooth, V) < 0.0)\n"
            "\t\t\tnSmooth = -nSmooth;\n"
            "\n"
            "\t\tvec3 sunDir = normalize(u_wm_sunDirView);\n"
            "\t\tvec3 fillDir = normalize(vec3(-0.42, 0.58, 0.70));\n"
            "\n"
            "\t\tif (u_wm_chromeEnable != 0)\n"
            "\t\t{\n"
            "\t\t\tvec3 N_chrome = normalize(mix(nSmooth, V, 0.08));\n"
            "\t\t\tvec3 R = reflect(-V, N_chrome);\n"
            "\n"
            "\t\t\tfloat skyGrad = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);\n"
            "\t\t\tfloat horizonBand = pow(clamp(1.0 - abs(R.y), 0.0, 1.0), 4.5);\n"
            "\t\t\tfloat sunEnvSpec = pow(clamp(dot(R, sunDir), 0.0, 1.0), 24.0);\n"
            "\t\t\tfloat fillEnvSpec = pow(clamp(dot(R, fillDir), 0.0, 1.0), 12.0);\n"
            "\n"
            "\t\t\tvec3 envCol = mix(vec3(0.14, 0.16, 0.20), vec3(0.76, 0.86, 0.98), skyGrad);\n"
            "\t\t\tenvCol += vec3(0.95, 0.98, 1.00) * horizonBand * 0.85;\n"
            "\t\t\tenvCol += vec3(1.25, 1.18, 1.05) * sunEnvSpec * 1.65;\n"
            "\t\t\tenvCol += vec3(0.55, 0.65, 0.80) * fillEnvSpec * 0.75;\n"
            "\n"
            "\t\t\tfloat fresnelC = pow(1.0 - clamp(dot(N_chrome, V), 0.0, 1.0), clamp(u_wm_chromeFresnel, 1.0, 5.0));\n"
            "\t\t\tfloat styleBoost = (u_wm_chromeStyle == 4) ? 1.18 : ((u_wm_chromeStyle == 1) ? 1.08 : 1.0);\n"
            "\t\t\tfloat vtxLum = clamp(dot(f_color.rgb, vec3(0.299, 0.587, 0.114)) * 1.35, 0.25, 1.15);\n"
            "\t\t\tvec3 chromeRGB = envCol * u_wm_chromeTint * (0.42 + 0.58 * vtxLum) * styleBoost + u_wm_chromeTint * (fresnelC * 0.65);\n"
            "\n"
            "\t\t\tvec3 litDiffuse = tex.rgb * clamp(f_color.rgb * 1.35, 0.20, 1.15);\n"
            "\t\t\tfloat reflectAmt = clamp(u_wm_chromeIntensity * (0.45 + 0.55 * fresnelC), 0.0, 0.96);\n"
            "\t\t\tfinalRGB = mix(litDiffuse, chromeRGB, reflectAmt);\n"
            "\t\t}\n"
            "\n"
            "\t\tif (u_wm_skinLightEnable != 0)\n"
            "\t\t{\n"
            "\t\t\tvec3 N_skin = normalize(mix(nSmooth, V, 0.14));\n"
            "\t\t\tfloat lumAtten = clamp(dot(f_color.rgb, vec3(0.299, 0.587, 0.114)) * 1.2 + 0.25, 0.25, 1.0);\n"
            "\n"
            "\t\t\tfloat fresnelRim = pow(1.0 - clamp(dot(N_skin, V), 0.0, 1.0), 2.6);\n"
            "\t\t\tfloat rimDirWrap = 0.45 + 0.55 * clamp(dot(N_skin, sunDir) * 0.5 + 0.5, 0.0, 1.0);\n"
            "\t\t\tvec3 rimColor = mix(vec3(0.68, 0.82, 1.0), vec3(1.0, 0.93, 0.82), clamp(sunDir.y * 0.5 + 0.5, 0.0, 1.0));\n"
            "\t\t\tvec3 rimContrib = rimColor * (fresnelRim * rimDirWrap * lumAtten * u_wm_rimIntensity * 0.65);\n"
            "\n"
            "\t\t\tvec3 H_sun = normalize(sunDir + V);\n"
            "\t\t\tvec3 H_fill = normalize(fillDir + V);\n"
            "\t\t\tfloat texLuma = dot(tex.rgb, vec3(0.299, 0.587, 0.114));\n"
            "\t\t\tfloat glossWeight = mix(0.45, 1.0, smoothstep(0.15, 0.75, texLuma));\n"
            "\t\t\tfloat specSun = pow(clamp(dot(N_skin, H_sun), 0.0, 1.0), 32.0);\n"
            "\t\t\tfloat specFill = pow(clamp(dot(N_skin, H_fill), 0.0, 1.0), 32.0) * 0.45;\n"
            "\t\t\tvec3 specContrib = (vec3(1.0, 0.96, 0.90) * specSun + vec3(0.75, 0.85, 1.0) * specFill) * (u_wm_specIntensity * glossWeight * lumAtten * 0.85);\n"
            "\n"
            "\t\t\tfinalRGB += rimContrib + specContrib;\n"
            "\t\t}\n"
            "\n"
            "\t\tresult.rgb = max(finalRGB, vec3(0.0));\n"
            "\t}\n"
            "#endif\n";

        fullSrc.insert(injectPos, kFSBody);
        fullSrc.insert(fsMain, kFSDecls);
        return true;
    }

    return false;
}

static void APIENTRY Hook_glShaderSource(GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length)
{
    if (!g_pfnOrig_glShaderSource)
        return;

    if (count > 0 && string)
    {
        std::string fullSrc;
        fullSrc.reserve(8192);
        for (GLsizei i = 0; i < count; ++i)
        {
            if (!string[i])
                continue;
            if (length && length[i] >= 0)
                fullSrc.append(string[i], (size_t)length[i]);
            else
                fullSrc.append(string[i]);
        }

        if (!fullSrc.empty() && AugmentCSLDRShaderSource(shader, fullSrc))
        {
            MarkAugmentedShader(shader, true);
            const GLchar* pMod = fullSrc.c_str();
            GLint lenMod = (GLint)fullSrc.size();
            g_pfnOrig_glShaderSource(shader, 1, &pMod, &lenMod);
            return;
        }
        else if (fullSrc.find("v_wm_viewNorm") != std::string::npos ||
                 fullSrc.find("u_wm_chromeEnable") != std::string::npos)
        {
            MarkAugmentedShader(shader, true);
        }
        else
        {
            MarkAugmentedShader(shader, false);
        }
    }

    g_pfnOrig_glShaderSource(shader, count, string, length);
}

static void APIENTRY Hook_glDeleteShader(GLuint shader)
{
    MarkAugmentedShader(shader, false);
    if (g_pfnOrig_glDeleteShader)
        g_pfnOrig_glDeleteShader(shader);
}

static void APIENTRY Hook_glLinkProgram(GLuint program)
{
    if (!g_pfnOrig_glLinkProgram)
        return;

    g_pfnOrig_glLinkProgram(program);

    EnsureCSLDRGLProcs();
    if (!s_pfnGetProgramiv || !s_pfnGetUniformLocation)
        return;

    GLint linked = 0;
    s_pfnGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        CSLDRProgramInfo* existing = FindCSLDRProgram(program);
        if (existing)
            existing->isAugmented = false;
        return;
    }

    bool hasAugmentedShader = ProgramHasAugmentedShader(program);
    GLint locChrome = s_pfnGetUniformLocation(program, "u_wm_chromeEnable");
    GLint locSkin = s_pfnGetUniformLocation(program, "u_wm_skinLightEnable");
    if (hasAugmentedShader || locChrome >= 0 || locSkin >= 0)
    {
        CSLDRProgramInfo info;
        info.program = program;
        info.isAugmented = true;
        info.loc_sunDirView = s_pfnGetUniformLocation(program, "u_wm_sunDirView");
        info.loc_skinLightEnable = locSkin;
        info.loc_rimIntensity = s_pfnGetUniformLocation(program, "u_wm_rimIntensity");
        info.loc_specIntensity = s_pfnGetUniformLocation(program, "u_wm_specIntensity");
        info.loc_chromeEnable = locChrome;
        info.loc_chromeIntensity = s_pfnGetUniformLocation(program, "u_wm_chromeIntensity");
        info.loc_chromeFresnel = s_pfnGetUniformLocation(program, "u_wm_chromeFresnel");
        info.loc_chromeStyle = s_pfnGetUniformLocation(program, "u_wm_chromeStyle");
        info.loc_chromeTint = s_pfnGetUniformLocation(program, "u_wm_chromeTint");

        CSLDRProgramInfo* existing = FindCSLDRProgram(program);
        if (existing)
            *existing = info;
        else
            s_CSLDRPrograms.push_back(info);

        s_bCSLDRAugmentedReady = true;
        s_bCSLDRAugmentFailed = false;
    }
    else if (s_pfnGetUniformLocation(program, "u_bones") >= 0)
    {
        // A csldr studio program linked without our augmented shaders!
        CSLDRProgramInfo* existing = FindCSLDRProgram(program);
        if (existing)
            existing->isAugmented = false;
        else
        {
            CSLDRProgramInfo info = {};
            info.program = program;
            info.isAugmented = false;
            s_CSLDRPrograms.push_back(info);
        }
    }
}

static void APIENTRY Hook_glUseProgram(GLuint program)
{
    s_uiCurrentProgram = program;
    if (g_pfnOrig_glUseProgram)
        g_pfnOrig_glUseProgram(program);

    if (program == 0 || program == g_uiStudioSurfaceProgram)
        return;

    CSLDRProgramInfo* info = FindCSLDRProgram(program);
    if (info)
    {
        if (info->isAugmented)
        {
            UpdateCSLDRProgramUniforms(info);
        }
        else if (s_CurState.inStudioDraw && (s_CurState.needChrome || s_CurState.needSkinLight))
        {
            s_bCSLDRAugmentFailed = true;
        }
        return;
    }

    if (s_CurState.inStudioDraw && (s_CurState.needChrome || s_CurState.needSkinLight))
    {
        EnsureCSLDRGLProcs();
        if (s_pfnGetUniformLocation)
        {
            bool hasAugmentedShader = ProgramHasAugmentedShader(program);
            GLint locChrome = s_pfnGetUniformLocation(program, "u_wm_chromeEnable");
            GLint locSkin = s_pfnGetUniformLocation(program, "u_wm_skinLightEnable");
            if (hasAugmentedShader || locChrome >= 0 || locSkin >= 0)
            {
                CSLDRProgramInfo newInfo;
                newInfo.program = program;
                newInfo.isAugmented = true;
                newInfo.loc_sunDirView = s_pfnGetUniformLocation(program, "u_wm_sunDirView");
                newInfo.loc_skinLightEnable = locSkin;
                newInfo.loc_rimIntensity = s_pfnGetUniformLocation(program, "u_wm_rimIntensity");
                newInfo.loc_specIntensity = s_pfnGetUniformLocation(program, "u_wm_specIntensity");
                newInfo.loc_chromeEnable = locChrome;
                newInfo.loc_chromeIntensity = s_pfnGetUniformLocation(program, "u_wm_chromeIntensity");
                newInfo.loc_chromeFresnel = s_pfnGetUniformLocation(program, "u_wm_chromeFresnel");
                newInfo.loc_chromeStyle = s_pfnGetUniformLocation(program, "u_wm_chromeStyle");
                newInfo.loc_chromeTint = s_pfnGetUniformLocation(program, "u_wm_chromeTint");
                s_CSLDRPrograms.push_back(newInfo);
                s_bCSLDRAugmentedReady = true;
                s_bCSLDRAugmentFailed = false;
                UpdateCSLDRProgramUniforms(&s_CSLDRPrograms.back());
            }
            else if (s_pfnGetUniformLocation(program, "u_bones") >= 0)
            {
                CSLDRProgramInfo unaug = {};
                unaug.program = program;
                unaug.isAugmented = false;
                s_CSLDRPrograms.push_back(unaug);
                s_bCSLDRAugmentFailed = true;
            }
        }
    }
}

static PROC APIENTRY Hook_wglGetProcAddress(LPCSTR lpszProc)
{
    if (!g_pfnOrig_wglGetProcAddress)
        return NULL;

    PROC pReal = g_pfnOrig_wglGetProcAddress(lpszProc);
    if (!pReal || !lpszProc)
        return pReal;

    if (strcmp(lpszProc, "glShaderSource") == 0)
    {
        if (!g_pfnOrig_glShaderSource && pReal != (PROC)Hook_glShaderSource)
            g_pfnOrig_glShaderSource = (PFNGLSHADERSOURCEPROC)pReal;
        s_bWglSawShaderSource = true;
        return (PROC)Hook_glShaderSource;
    }
    if (strcmp(lpszProc, "glDeleteShader") == 0)
    {
        if (!g_pfnOrig_glDeleteShader && pReal != (PROC)Hook_glDeleteShader)
            g_pfnOrig_glDeleteShader = (PFNGLDELETESHADERPROC)pReal;
        return (PROC)Hook_glDeleteShader;
    }
    if (strcmp(lpszProc, "glLinkProgram") == 0)
    {
        if (!g_pfnOrig_glLinkProgram && pReal != (PROC)Hook_glLinkProgram)
            g_pfnOrig_glLinkProgram = (PFNGLLINKPROGRAMPROC)pReal;
        return (PROC)Hook_glLinkProgram;
    }
    if (strcmp(lpszProc, "glUseProgram") == 0)
    {
        if (!g_pfnOrig_glUseProgram && pReal != (PROC)Hook_glUseProgram)
            g_pfnOrig_glUseProgram = (PFNGLUSEPROGRAMPROC)pReal;
        return (PROC)Hook_glUseProgram;
    }

    return pReal;
}

static GLuint CompileStudioShader(GLenum type, const char* source)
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

static void DestroyStudioShaders(void)
{
    if (g_uiStudioSurfaceProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiStudioSurfaceProgram);
    }
    g_uiStudioSurfaceProgram = 0;
    u_loc_diffuseTex = -1;
    u_loc_sunDirView = -1;
    u_loc_skinLightEnable = -1;
    u_loc_rimIntensity = -1;
    u_loc_specIntensity = -1;
    u_loc_chromeEnable = -1;
    u_loc_chromeIntensity = -1;
    u_loc_chromeFresnel = -1;
    u_loc_chromeStyle = -1;
    u_loc_chromeTint = -1;
}

static bool CreateStudioShaders(void)
{
    if (g_uiStudioSurfaceProgram != 0)
        return true;

    if (!GL_InitExtensions())
        return false;

    if (!pglCreateProgram || !pglAttachShader || !pglLinkProgram || !pglGetProgramiv || !pglGetUniformLocation)
        return false;

    GLuint vs = CompileStudioShader(GL_VERTEX_SHADER, g_szStudioSurfaceVS);
    GLuint fs = CompileStudioShader(GL_FRAGMENT_SHADER, g_szStudioSurfaceFS);
    if (!vs || !fs)
    {
        if (vs && pglDeleteShader) pglDeleteShader(vs);
        if (fs && pglDeleteShader) pglDeleteShader(fs);
        return false;
    }

    GLuint prog = pglCreateProgram();
    if (!prog)
    {
        if (pglDeleteShader)
        {
            pglDeleteShader(vs);
            pglDeleteShader(fs);
        }
        return false;
    }

    pglAttachShader(prog, vs);
    pglAttachShader(prog, fs);
    pglLinkProgram(prog);

    if (pglDeleteShader)
    {
        pglDeleteShader(vs);
        pglDeleteShader(fs);
    }

    GLint linked = 0;
    pglGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        if (pglDeleteProgram)
            pglDeleteProgram(prog);
        return false;
    }

    g_uiStudioSurfaceProgram = prog;
    u_loc_diffuseTex = pglGetUniformLocation(prog, "u_diffuseTex");
    u_loc_sunDirView = pglGetUniformLocation(prog, "u_sunDirView");
    u_loc_skinLightEnable = pglGetUniformLocation(prog, "u_skinLightEnable");
    u_loc_rimIntensity = pglGetUniformLocation(prog, "u_rimIntensity");
    u_loc_specIntensity = pglGetUniformLocation(prog, "u_specIntensity");
    u_loc_chromeEnable = pglGetUniformLocation(prog, "u_chromeEnable");
    u_loc_chromeIntensity = pglGetUniformLocation(prog, "u_chromeIntensity");
    u_loc_chromeFresnel = pglGetUniformLocation(prog, "u_chromeFresnel");
    u_loc_chromeStyle = pglGetUniformLocation(prog, "u_chromeStyle");
    u_loc_chromeTint = pglGetUniformLocation(prog, "u_chromeTint");
    return true;
}

static void* FindPatternMask(const BYTE* pBase, DWORD dwSize, const BYTE* pattern, const char* mask, DWORD patLen)
{
    if (!pBase || dwSize < patLen || patLen == 0)
        return NULL;

    for (DWORD i = 0; i <= dwSize - patLen; ++i)
    {
        bool match = true;
        for (DWORD j = 0; j < patLen; ++j)
        {
            if (mask[j] == 'x' && pBase[i + j] != pattern[j])
            {
                match = false;
                break;
            }
        }
        if (match)
            return (void*)(pBase + i);
    }
    return NULL;
}

static inline uint32_t FloatBits(float f)
{
    uint32_t u = 0;
    memcpy(&u, &f, sizeof(u));
    if (u == 0x80000000u)
        u = 0u;
    return u;
}

static inline uint32_t HashVertKey(uint32_t kx, uint32_t ky, uint32_t kz)
{
    uint32_t h = kx * 0x9E3779B1u ^ ky * 0x85EBCA77u ^ kz * 0xC2B2AE3Du;
    h ^= h >> 16;
    return h;
}

static void BuildVertHash(void)
{
    s_bVertHashBuilt = true;
    if (!s_bHasCurNormals || !s_ppvTransVerts || !*s_ppvTransVerts || s_iCurNumVerts <= 0)
        return;

    ++s_uVertHashGen;
    if (s_uVertHashGen == 0)
    {
        memset(s_VertHash, 0, sizeof(s_VertHash));
        s_uVertHashGen = 1;
    }

    const float* pv = *s_ppvTransVerts;
    const int n = s_iCurNumVerts;
    for (int i = 0; i < n; ++i)
    {
        const uint32_t kx = FloatBits(pv[i * 3 + 0]);
        const uint32_t ky = FloatBits(pv[i * 3 + 1]);
        const uint32_t kz = FloatBits(pv[i * 3 + 2]);
        uint32_t slot = HashVertKey(kx, ky, kz) & VERT_HASH_MASK;

        for (int probe = 0; probe < VERT_HASH_SIZE; ++probe)
        {
            VertHashSlot& s = s_VertHash[slot];
            if (s.gen != s_uVertHashGen)
            {
                s.gen = s_uVertHashGen;
                s.kx = kx;
                s.ky = ky;
                s.kz = kz;
                s.vertIdx = i;
                break;
            }
            if (s.kx == kx && s.ky == ky && s.kz == kz)
                break;
            slot = (slot + 1) & VERT_HASH_MASK;
        }
    }
}

static int LookupVertByPos(float x, float y, float z)
{
    if (!s_bVertHashBuilt)
        BuildVertHash();
    if (!s_bHasCurNormals || s_iCurNumVerts <= 0)
        return -1;

    const uint32_t kx = FloatBits(x);
    const uint32_t ky = FloatBits(y);
    const uint32_t kz = FloatBits(z);
    uint32_t slot = HashVertKey(kx, ky, kz) & VERT_HASH_MASK;

    for (int probe = 0; probe < 32; ++probe)
    {
        const VertHashSlot& s = s_VertHash[slot];
        if (s.gen != s_uVertHashGen)
            return -1;
        if (s.kx == kx && s.ky == ky && s.kz == kz)
            return s.vertIdx;
        slot = (slot + 1) & VERT_HASH_MASK;
    }
    return -1;
}

static const SmoothSubmodelCache* GetOrBuildSmoothNormals(studiohdr_t* pHdr, mstudiomodel_t* pSub)
{
    if (!pHdr || !pSub)
        return NULL;
    if (pSub->numverts <= 0 || pSub->numverts > 8192 || pSub->numnorms <= 0 || pSub->nummesh <= 0)
        return NULL;

    for (size_t i = 0; i < s_SmoothNormalCache.size(); ++i)
    {
        if (s_SmoothNormalCache[i].pHdr == pHdr && s_SmoothNormalCache[i].pSub == pSub)
            return &s_SmoothNormalCache[i];
    }

    const int numVerts = pSub->numverts;
    const int numNorms = pSub->numnorms;
    const vec3_t* pVerts = (const vec3_t*)((const BYTE*)pHdr + pSub->vertindex);
    const vec3_t* pNorms = (const vec3_t*)((const BYTE*)pHdr + pSub->normindex);
    const BYTE* pVertBone = (const BYTE*)((const BYTE*)pHdr + pSub->vertinfoindex);
    const mstudiomesh_t* pMeshes = (const mstudiomesh_t*)((const BYTE*)pHdr + pSub->meshindex);

    std::vector<Vec3Data> baseNorm(numVerts);
    std::vector<Vec3Data> accumNorm(numVerts);
    std::vector<uint8_t> hasVertNorm(numVerts, 0);
    memset(baseNorm.data(), 0, sizeof(Vec3Data) * numVerts);
    memset(accumNorm.data(), 0, sizeof(Vec3Data) * numVerts);

    // Collect bone-local vertex normals from tricmds
    for (int m = 0; m < pSub->nummesh; ++m)
    {
        const short* ptricmds = (const short*)((const BYTE*)pHdr + pMeshes[m].triindex);
        while (true)
        {
            int count = *ptricmds++;
            if (count == 0)
                break;
            if (count < 0)
                count = -count;

            for (int k = 0; k < count; ++k, ptricmds += 4)
            {
                int vIdx = ptricmds[0];
                int nIdx = ptricmds[1];
                if (vIdx >= 0 && vIdx < numVerts && nIdx >= 0 && nIdx < numNorms)
                {
                    float nx = pNorms[nIdx][0];
                    float ny = pNorms[nIdx][1];
                    float nz = pNorms[nIdx][2];
                    if (!hasVertNorm[vIdx])
                    {
                        baseNorm[vIdx].x = nx;
                        baseNorm[vIdx].y = ny;
                        baseNorm[vIdx].z = nz;
                        accumNorm[vIdx].x = nx;
                        accumNorm[vIdx].y = ny;
                        accumNorm[vIdx].z = nz;
                        hasVertNorm[vIdx] = 1;
                    }
                    else
                    {
                        float dotN = baseNorm[vIdx].x * nx + baseNorm[vIdx].y * ny + baseNorm[vIdx].z * nz;
                        if (dotN >= 0.35f)
                        {
                            accumNorm[vIdx].x += nx;
                            accumNorm[vIdx].y += ny;
                            accumNorm[vIdx].z += nz;
                        }
                    }
                }
            }
        }
    }

    for (int i = 0; i < numVerts; ++i)
    {
        if (!hasVertNorm[i])
        {
            int fallbackIdx = (i < numNorms) ? i : 0;
            accumNorm[i].x = pNorms[fallbackIdx][0];
            accumNorm[i].y = pNorms[fallbackIdx][1];
            accumNorm[i].z = pNorms[fallbackIdx][2];
        }
        float len = sqrtf(accumNorm[i].x * accumNorm[i].x +
                          accumNorm[i].y * accumNorm[i].y +
                          accumNorm[i].z * accumNorm[i].z);
        if (len > 1e-5f)
        {
            accumNorm[i].x /= len;
            accumNorm[i].y /= len;
            accumNorm[i].z /= len;
        }
        else
        {
            accumNorm[i].x = 0.0f;
            accumNorm[i].y = 0.0f;
            accumNorm[i].z = 1.0f;
        }
    }

    // Sort vertex indices along X to weld matching 3D positions within 1e-3f in O(N log N)
    std::vector<int> order(numVerts);
    for (int i = 0; i < numVerts; ++i)
        order[i] = i;

    std::sort(order.begin(), order.end(), [pVerts](int a, int b) {
        return pVerts[a][0] < pVerts[b][0];
    });

    SmoothSubmodelCache entry;
    entry.pHdr = pHdr;
    entry.pSub = pSub;
    entry.numVerts = numVerts;
    entry.weldedNormals.resize(numVerts);
    entry.vertBones.resize(numVerts);
    for (int i = 0; i < numVerts; ++i)
        entry.vertBones[i] = pVertBone[i];

    const float kWeldEps = 1e-3f;
    const float kWeldEpsSq = kWeldEps * kWeldEps;

    for (int a = 0; a < numVerts; ++a)
    {
        int i = order[a];
        float px = pVerts[i][0];
        float py = pVerts[i][1];
        float pz = pVerts[i][2];
        BYTE boneI = pVertBone[i];
        Vec3Data ni = accumNorm[i];
        Vec3Data sum = ni;

        for (int b = a - 1; b >= 0; --b)
        {
            int j = order[b];
            if (px - pVerts[j][0] > kWeldEps)
                break;
            if (pVertBone[j] != boneI)
                continue;
            float dy = pVerts[j][1] - py;
            if (fabsf(dy) > kWeldEps)
                continue;
            float dz = pVerts[j][2] - pz;
            if (fabsf(dz) > kWeldEps)
                continue;
            float dx = pVerts[j][0] - px;
            if (dx * dx + dy * dy + dz * dz <= kWeldEpsSq)
            {
                const Vec3Data& nj = accumNorm[j];
                if (ni.x * nj.x + ni.y * nj.y + ni.z * nj.z >= 0.35f)
                {
                    sum.x += nj.x;
                    sum.y += nj.y;
                    sum.z += nj.z;
                }
            }
        }

        for (int b = a + 1; b < numVerts; ++b)
        {
            int j = order[b];
            if (pVerts[j][0] - px > kWeldEps)
                break;
            if (pVertBone[j] != boneI)
                continue;
            float dy = pVerts[j][1] - py;
            if (fabsf(dy) > kWeldEps)
                continue;
            float dz = pVerts[j][2] - pz;
            if (fabsf(dz) > kWeldEps)
                continue;
            float dx = pVerts[j][0] - px;
            if (dx * dx + dy * dy + dz * dz <= kWeldEpsSq)
            {
                const Vec3Data& nj = accumNorm[j];
                if (ni.x * nj.x + ni.y * nj.y + ni.z * nj.z >= 0.35f)
                {
                    sum.x += nj.x;
                    sum.y += nj.y;
                    sum.z += nj.z;
                }
            }
        }

        float len = sqrtf(sum.x * sum.x + sum.y * sum.y + sum.z * sum.z);
        if (len > 1e-5f)
        {
            entry.weldedNormals[i].x = sum.x / len;
            entry.weldedNormals[i].y = sum.y / len;
            entry.weldedNormals[i].z = sum.z / len;
        }
        else
        {
            entry.weldedNormals[i] = ni;
        }
    }

    s_SmoothNormalCache.push_back(entry);
    return &s_SmoothNormalCache.back();
}

static void PrepareShadedDrawNormals(void)
{
    s_bHasCurNormals = false;
    s_bVertHashBuilt = false;
    s_iCurNumVerts = 0;

    if (!s_ppvTransVerts)
        return;

    studiohdr_t* pHdr = (s_ppStudioHdr && *s_ppStudioHdr) ? *s_ppStudioHdr : s_pCurStudioHdr;
    if (!pHdr && s_pEngineStudio && s_pEngineStudio->GetCurrentEntity && s_pEngineStudio->Mod_Extradata)
    {
        cl_entity_t* ent = s_pEngineStudio->GetCurrentEntity();
        if (ent && ent->model)
            pHdr = (studiohdr_t*)s_pEngineStudio->Mod_Extradata(ent->model);
    }

    mstudiomodel_t* pSub = (s_ppSubModel && *s_ppSubModel) ? *s_ppSubModel : s_pCurSubmodel;
    const SmoothSubmodelCache* pCache = GetOrBuildSmoothNormals(pHdr, pSub);
    if (!pCache)
        return;

    typedef float BoneMatrix3x4_t[3][4];
    const BoneMatrix3x4_t* bonetransform = (s_pEngineStudio && s_pEngineStudio->StudioGetBoneTransform)
        ? (const BoneMatrix3x4_t*)s_pEngineStudio->StudioGetBoneTransform()
        : NULL;
    if (!bonetransform)
        return;

    const int numVerts = pCache->numVerts;
    if ((int)s_CurWorldNormals.size() < numVerts)
        s_CurWorldNormals.resize(numVerts);

    for (int i = 0; i < numVerts; ++i)
    {
        int bone = pCache->vertBones[i];
        if (bone >= MAXSTUDIOBONES)
            bone = 0;

        const Vec3Data& n = pCache->weldedNormals[i];
        const float (*m)[4] = bonetransform[bone];
        float wx = m[0][0] * n.x + m[0][1] * n.y + m[0][2] * n.z;
        float wy = m[1][0] * n.x + m[1][1] * n.y + m[1][2] * n.z;
        float wz = m[2][0] * n.x + m[2][1] * n.y + m[2][2] * n.z;
        float len = sqrtf(wx * wx + wy * wy + wz * wz);
        if (len > 1e-5f)
        {
            s_CurWorldNormals[i].x = wx / len;
            s_CurWorldNormals[i].y = wy / len;
            s_CurWorldNormals[i].z = wz / len;
        }
        else
        {
            s_CurWorldNormals[i].x = 0.0f;
            s_CurWorldNormals[i].y = 0.0f;
            s_CurWorldNormals[i].z = 1.0f;
        }
    }

    s_iCurNumVerts = numVerts;
    s_bHasCurNormals = true;
}

static void APIENTRY Hook_glBegin(GLenum mode)
{
    if (s_bInShadedDrawPoints && s_bHasCurNormals && !s_bVertHashBuilt)
    {
        BuildVertHash();
    }
    if (g_pfnOrig_glBegin)
        g_pfnOrig_glBegin(mode);
}

static void APIENTRY Hook_glVertex3f(GLfloat x, GLfloat y, GLfloat z)
{
    if (s_bInShadedDrawPoints && s_bHasCurNormals)
    {
        int vertIdx = LookupVertByPos(x, y, z);
        if (vertIdx >= 0 && vertIdx < s_iCurNumVerts)
        {
            const Vec3Data& wn = s_CurWorldNormals[vertIdx];
            glNormal3f(wn.x, wn.y, wn.z);
        }
    }
    if (g_pfnOrig_glVertex3f)
        g_pfnOrig_glVertex3f(x, y, z);
}

static void APIENTRY Hook_glVertex3fv(const GLfloat* v)
{
    if (s_bInShadedDrawPoints && s_bHasCurNormals && v)
    {
        int vertIdx = -1;
        if (s_ppvTransVerts && *s_ppvTransVerts)
        {
            const float* base = *s_ppvTransVerts;
            if (v >= base && v < base + s_iCurNumVerts * 3)
            {
                ptrdiff_t diff = v - base;
                if ((diff % 3) == 0)
                    vertIdx = (int)(diff / 3);
            }
        }
        if (vertIdx < 0)
            vertIdx = LookupVertByPos(v[0], v[1], v[2]);

        if (vertIdx >= 0 && vertIdx < s_iCurNumVerts)
        {
            const Vec3Data& wn = s_CurWorldNormals[vertIdx];
            glNormal3f(wn.x, wn.y, wn.z);
        }
    }
    if (g_pfnOrig_glVertex3fv)
        g_pfnOrig_glVertex3fv(v);
}

static void Hook_StudioSetupModel(int bodypart, void** ppbodypart, void** ppsubmodel)
{
    if (s_pfnOrig_StudioSetupModel)
        s_pfnOrig_StudioSetupModel(bodypart, ppbodypart, ppsubmodel);

    if (ppsubmodel && *ppsubmodel)
        s_pCurSubmodel = (mstudiomodel_t*)(*ppsubmodel);

    if (s_pEngineStudio && s_pEngineStudio->GetCurrentEntity && s_pEngineStudio->Mod_Extradata)
    {
        cl_entity_t* ent = s_pEngineStudio->GetCurrentEntity();
        if (ent && ent->model)
            s_pCurStudioHdr = (studiohdr_t*)s_pEngineStudio->Mod_Extradata(ent->model);
    }
}

static bool ShouldShadeCurrentPoints(void)
{
    if (!g_Settings.master_enable)
        return false;
    if (!s_CurState.inStudioDraw)
        return false;
    if (!s_CurState.needChrome && !s_CurState.needSkinLight)
        return false;

    if (g_uiStudioSurfaceProgram == 0)
    {
        if (!CreateStudioShaders())
            return false;
    }

    return (g_uiStudioSurfaceProgram != 0 && pglUseProgram != NULL);
}

static void Hook_R_DrawViewModel(void)
{
    int nativeW = 0;
    int nativeH = 0;
    SCREENINFO scrinfo;
    memset(&scrinfo, 0, sizeof(scrinfo));
    scrinfo.iSize = sizeof(scrinfo);
    if (gEngfuncs.pfnGetScreenInfo && gEngfuncs.pfnGetScreenInfo(&scrinfo))
    {
        if (scrinfo.iWidth > 64 && scrinfo.iHeight > 64)
        {
            nativeW = scrinfo.iWidth;
            nativeH = scrinfo.iHeight;
        }
    }

    if (g_Settings.master_enable && g_Settings.viewmodel_exclude && WorldShader_IsSceneActive())
    {
        int w = (nativeW > 64) ? nativeW : WorldShader_GetSceneWidth();
        int h = (nativeH > 64) ? nativeH : WorldShader_GetSceneHeight();

        if (w > 64 && h > 64)
        {
            WorldShader_ExecutePostProcess(w, h, true);
            glViewport(0, 0, w, h);
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LEQUAL);
        }
    }

    bool bTagViewModelStencil = (g_Settings.master_enable && !g_Settings.viewmodel_exclude &&
                                 WorldShader_IsSceneActive() && WorldShader_IsSceneDepthStencil());
    if (bTagViewModelStencil)
    {
        glPushAttrib(GL_STENCIL_BUFFER_BIT);
        glEnable(GL_STENCIL_TEST);
        glStencilMask(0x08);
        glStencilFunc(GL_ALWAYS, 0x08, 0x08);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    }

    bool bLockVmFov = false;
    {
        static cvar_t* s_pCvarLockVmFov = NULL;
        if (!s_pCvarLockVmFov && gEngfuncs.pfnGetCvarPointer)
            s_pCvarLockVmFov = gEngfuncs.pfnGetCvarPointer("spec_custom_fov_lock_vm");
        if (s_pCvarLockVmFov && s_pCvarLockVmFov->value != 0.0f)
            bLockVmFov = true;
    }

    bool bPushedVmProj = false;
    bool bOverrodeVmFovCvar = false;
    cvar_t* pCvarVmFov = NULL;
    float savedVmFovVal = 90.0f;
    GLfloat savedProj[16];
    if (bLockVmFov)
    {
        glGetFloatv(GL_PROJECTION_MATRIX, savedProj);
        // Verify symmetric perspective matrix (leave ortho/2D untouched)
        if (fabsf(savedProj[11] + 1.0f) < 0.01f && fabsf(savedProj[15]) < 0.01f &&
            savedProj[0] > 0.01f && savedProj[5] > 0.01f)
        {
            static cvar_t* s_pCvarWideYfov = NULL;
            if (!s_pCvarWideYfov && gEngfuncs.pfnGetCvarPointer)
                s_pCvarWideYfov = gEngfuncs.pfnGetCvarPointer("gl_widescreen_yfov");
            bool wideYfov = (s_pCvarWideYfov && s_pCvarWideYfov->value != 0.0f);

            float aspect = savedProj[5] / savedProj[0];
            float targetSy = wideYfov ? (4.0f / 3.0f) : aspect;
            // Derive active camera FOV directly from live projection matrix
            float tanHalf = targetSy / savedProj[5];
            float curFovDeg = atanf(tanHalf) * (360.0f / 3.14159265358979323846f);

            // Lock to 90 deg across normal/custom FOV range (65..170); never fight sniper/scope zoom
            if (curFovDeg >= 65.0f && fabsf(curFovDeg - 90.0f) > 0.25f)
            {
                // 1) Vanilla/non-csldr path: replace GL_PROJECTION with 90 deg projection
                float k = targetSy / savedProj[5];
                GLfloat vmProj[16];
                memcpy(vmProj, savedProj, sizeof(vmProj));
                vmProj[0] *= k;
                vmProj[5] *= k;

                GLint prevMode = GL_MODELVIEW;
                glGetIntegerv(GL_MATRIX_MODE, &prevMode);
                glMatrixMode(GL_PROJECTION);
                glLoadMatrixf(vmProj);
                glMatrixMode(prevMode);
                bPushedVmProj = true;

                // 2) csldr (cl_dlls/client.dll) path: StudioDrawModel pushes its own GL_PROJECTION
                //    built from (weapon_scale * viewmodel_fov * (curFov / 90.0)).
                //    Temporarily compensate viewmodel_fov->value strictly for this draw call so
                //    config.cfg stays untouched and toggling works dynamically every frame.
                static cvar_t* s_pCvarVmFov = NULL;
                if (!s_pCvarVmFov && gEngfuncs.pfnGetCvarPointer)
                    s_pCvarVmFov = gEngfuncs.pfnGetCvarPointer("viewmodel_fov");
                if (s_pCvarVmFov && s_pCvarVmFov->value > 1.0f)
                {
                    pCvarVmFov = s_pCvarVmFov;
                    savedVmFovVal = s_pCvarVmFov->value;
                    float compVmFov = savedVmFovVal * (90.0f / curFovDeg);
                    if (compVmFov < 1.0f) compVmFov = 1.0f;
                    if (compVmFov > 179.0f) compVmFov = 179.0f;
                    s_pCvarVmFov->value = compVmFov;
                    bOverrodeVmFovCvar = true;
                }
            }
        }
    }

    bool prevDrawingVM = s_bDrawingViewModel;
    s_bDrawingViewModel = true;
    if (g_pfnOrig_R_DrawViewModel)
        g_pfnOrig_R_DrawViewModel();
    s_bDrawingViewModel = prevDrawingVM;

    // Option 2 diegetic 3D weapon hologram (rendered against live viewmodel depth & stencil mask 0x08)
    {
        typedef void (*VH_RenderHolo3D_t)(void);
        static VH_RenderHolo3D_t s_pfnRenderHolo3D = NULL;
        static int s_iLookupCooldown = 0;
        if (!s_pfnRenderHolo3D && s_iLookupCooldown <= 0)
        {
            HMODULE hVH = GetModuleHandleA("valorant_hud.dll");
            if (hVH)
                s_pfnRenderHolo3D = (VH_RenderHolo3D_t)GetProcAddress(hVH, "ValorantHolo_Render3D");
            if (!s_pfnRenderHolo3D)
                s_iLookupCooldown = 60;
        }
        else if (s_iLookupCooldown > 0)
        {
            s_iLookupCooldown--;
        }
        if (s_pfnRenderHolo3D)
            s_pfnRenderHolo3D();
    }

    if (bOverrodeVmFovCvar && pCvarVmFov)
    {
        pCvarVmFov->value = savedVmFovVal;
    }

    if (bPushedVmProj)
    {
        GLint curMode = GL_MODELVIEW;
        glGetIntegerv(GL_MATRIX_MODE, &curMode);
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(savedProj);
        glMatrixMode(curMode);
    }

    if (bTagViewModelStencil)
    {
        glPopAttrib();
    }
}

static void Hook_R_GLStudioDrawPoints(void)
{
    if (!ShouldShadeCurrentPoints())
    {
        if (g_pfnOrig_R_GLStudioDrawPoints)
            g_pfnOrig_R_GLStudioDrawPoints();
        return;
    }

    GLint prevProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);

    GLint envMode = 0;
    glGetTexEnviv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, &envMode);

    if (prevProg != 0 || envMode == GL_COMBINE || !glIsEnabled(GL_TEXTURE_2D))
    {
        if (g_pfnOrig_R_GLStudioDrawPoints)
            g_pfnOrig_R_GLStudioDrawPoints();
        return;
    }

    GLint prevActiveTex = GL_TEXTURE0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);

    if (pglActiveTexture)
        pglActiveTexture(GL_TEXTURE0);

    float sunView[3];
    ComputeSunDirView(sunView);

    pglUseProgram(g_uiStudioSurfaceProgram);

    if (u_loc_diffuseTex >= 0) pglUniform1i(u_loc_diffuseTex, 0);
    if (u_loc_sunDirView >= 0) pglUniform3f(u_loc_sunDirView, sunView[0], sunView[1], sunView[2]);
    if (u_loc_skinLightEnable >= 0) pglUniform1i(u_loc_skinLightEnable, s_CurState.needSkinLight ? 1 : 0);
    if (u_loc_rimIntensity >= 0) pglUniform1f(u_loc_rimIntensity, g_Settings.skin_rim_intensity);
    if (u_loc_specIntensity >= 0) pglUniform1f(u_loc_specIntensity, g_Settings.skin_spec_intensity);
    if (u_loc_chromeEnable >= 0) pglUniform1i(u_loc_chromeEnable, s_CurState.needChrome ? 1 : 0);
    if (u_loc_chromeIntensity >= 0) pglUniform1f(u_loc_chromeIntensity, g_Settings.chrome_reflectivity);
    if (u_loc_chromeFresnel >= 0) pglUniform1f(u_loc_chromeFresnel, g_Settings.chrome_fresnel);
    if (u_loc_chromeStyle >= 0) pglUniform1i(u_loc_chromeStyle, g_Settings.chrome_style);
    if (u_loc_chromeTint >= 0) pglUniform3f(u_loc_chromeTint, g_Settings.chrome_tint[0], g_Settings.chrome_tint[1], g_Settings.chrome_tint[2]);

    PrepareShadedDrawNormals();
    s_bInShadedDrawPoints = true;
    s_bVertHashBuilt = false;

    if (g_pfnOrig_R_GLStudioDrawPoints)
        g_pfnOrig_R_GLStudioDrawPoints();

    s_bInShadedDrawPoints = false;
    s_bHasCurNormals = false;
    s_bVertHashBuilt = false;

    pglUseProgram(prevProg);
    if (pglActiveTexture)
        pglActiveTexture(prevActiveTex);
}

static int DispatchStudioDraw(int flags, int (*pfnOrig)(int), bool isPlayerHook)
{
    if (!pfnOrig)
        return 0;

    static cvar_t* s_pCvarSkinLightPlayers = NULL;
    if (!s_pCvarSkinLightPlayers && gEngfuncs.pfnGetCvarPointer)
        s_pCvarSkinLightPlayers = gEngfuncs.pfnGetCvarPointer("wm_skin_light_players");

    bool skinLightActive = (g_Settings.master_enable && g_Settings.skin_light);
    if (!g_Settings.master_enable || (!g_Settings.props_chrome_enable && !skinLightActive))
    {
        StudioDrawState prevState = s_CurState;
        s_CurState.inStudioDraw = false;
        s_CurState.needChrome = false;
        s_CurState.needSkinLight = false;
        if (s_uiCurrentProgram != 0)
        {
            CSLDRProgramInfo* curInfo = FindCSLDRProgram(s_uiCurrentProgram);
            if (curInfo && curInfo->isAugmented)
                UpdateCSLDRProgramUniforms(curInfo);
        }
        int res = pfnOrig(flags);
        s_CurState = prevState;
        return res;
    }

    StudioDrawState prevState = s_CurState;

    cl_entity_t* pEnt = (s_pEngineStudio && s_pEngineStudio->GetCurrentEntity) ? s_pEngineStudio->GetCurrentEntity() : NULL;
    cl_entity_t* pViewModel = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
    const char* name = (pEnt && pEnt->model && pEnt->model->name[0] != '\0') ? pEnt->model->name : NULL;

    bool isViewModel = s_bDrawingViewModel || (pEnt != NULL && pEnt == pViewModel) ||
        (name && (strstr(name, "/v_") || strstr(name, "\\v_") || strncmp(name, "v_", 2) == 0));

    bool isPlayer = !isViewModel && (isPlayerHook || (pEnt && pEnt->player) ||
        (name && (strstr(name, "models/player") || strstr(name, "player.mdl"))));

    bool isWeapon = !isViewModel && !isPlayer && name &&
        (strstr(name, "/w_") || strstr(name, "\\w_") || strncmp(name, "w_", 2) == 0 ||
         strstr(name, "/p_") || strstr(name, "\\p_") || strncmp(name, "p_", 2) == 0);

    bool isProp = !isViewModel && !isPlayer && !isWeapon;

    bool needChrome = false;
    if (g_Settings.props_chrome_enable)
    {
        if (isViewModel) needChrome = g_Settings.chrome_apply_viewmodel;
        else if (isPlayer) needChrome = g_Settings.chrome_apply_players;
        else if (isWeapon) needChrome = g_Settings.chrome_apply_weapons;
        else needChrome = g_Settings.chrome_apply_props;
    }

    bool skinLightPlayers = (s_pCvarSkinLightPlayers && s_pCvarSkinLightPlayers->value > 0.0f);
    bool needSkinLight = skinLightActive && (isViewModel || (skinLightPlayers && (isPlayer || isWeapon)));

    // Only check GL_TEXTURE_ENV_MODE when this entity actually wants Chrome or SkinLight
    if (needChrome || needSkinLight)
    {
        GLint envMode = 0;
        glGetTexEnviv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, &envMode);
        if (envMode == GL_COMBINE)
        {
            needChrome = false;
            needSkinLight = false;
        }
    }

    s_CurState.inStudioDraw = true;
    s_CurState.needChrome = needChrome;
    s_CurState.needSkinLight = needSkinLight;
    s_CurState.isViewModel = isViewModel;
    s_CurState.isPlayer = isPlayer;
    s_CurState.isWeapon = isWeapon;
    s_CurState.isProp = isProp;

    if (s_uiCurrentProgram != 0)
    {
        CSLDRProgramInfo* curInfo = FindCSLDRProgram(s_uiCurrentProgram);
        if (curInfo && curInfo->isAugmented)
            UpdateCSLDRProgramUniforms(curInfo);
    }

    int res = 0;
    bool csldrFastpathAvailable = (s_pHook_wglGetProcAddress != NULL || s_pHook_glShaderSource != NULL) && !s_bCSLDRAugmentFailed;
    if ((needChrome || needSkinLight) && !csldrFastpathAvailable)
    {
        static cvar_t* s_pFastPathCvar = NULL;
        if (!s_pFastPathCvar && gEngfuncs.pfnGetCvarPointer)
            s_pFastPathCvar = gEngfuncs.pfnGetCvarPointer("studio_fastpath");

        if (s_pFastPathCvar)
        {
            float oldVal = s_pFastPathCvar->value;
            s_pFastPathCvar->value = 0.0f;
            res = pfnOrig(flags);
            s_pFastPathCvar->value = oldVal;
        }
        else
        {
            res = pfnOrig(flags);
        }
    }
    else
    {
        res = pfnOrig(flags);
    }

    s_CurState = prevState;
    if (s_uiCurrentProgram != 0)
    {
        CSLDRProgramInfo* curInfo = FindCSLDRProgram(s_uiCurrentProgram);
        if (curInfo && curInfo->isAugmented)
            UpdateCSLDRProgramUniforms(curInfo);
    }

    return res;
}

static void EnsureDirectGLShaderHooks(void)
{
    if (s_bWglSawShaderSource || !g_pMetaHookAPI || !g_pMetaHookAPI->InlineHook)
        return;

    auto resolveRaw = [](const char* name) -> void*
    {
        if (g_pfnOrig_wglGetProcAddress)
            return (void*)g_pfnOrig_wglGetProcAddress(name);
        return (void*)wglGetProcAddress(name);
    };

    if (!s_pHook_glShaderSource)
    {
        void* pfn = resolveRaw("glShaderSource");
        if (pfn && pfn != (void*)Hook_glShaderSource)
            s_pHook_glShaderSource = g_pMetaHookAPI->InlineHook(pfn, (void*)Hook_glShaderSource, (void**)&g_pfnOrig_glShaderSource);
    }
    if (!s_pHook_glDeleteShader)
    {
        void* pfn = resolveRaw("glDeleteShader");
        if (pfn && pfn != (void*)Hook_glDeleteShader)
            s_pHook_glDeleteShader = g_pMetaHookAPI->InlineHook(pfn, (void*)Hook_glDeleteShader, (void**)&g_pfnOrig_glDeleteShader);
    }
    if (!s_pHook_glLinkProgram)
    {
        void* pfn = resolveRaw("glLinkProgram");
        if (pfn && pfn != (void*)Hook_glLinkProgram)
            s_pHook_glLinkProgram = g_pMetaHookAPI->InlineHook(pfn, (void*)Hook_glLinkProgram, (void**)&g_pfnOrig_glLinkProgram);
    }
    if (!s_pHook_glUseProgram)
    {
        void* pfn = resolveRaw("glUseProgram");
        if (pfn && pfn != (void*)Hook_glUseProgram)
            s_pHook_glUseProgram = g_pMetaHookAPI->InlineHook(pfn, (void*)Hook_glUseProgram, (void**)&g_pfnOrig_glUseProgram);
    }
}

bool WorldStudio_Init(void)
{
    bool ok = CreateStudioShaders();
    EnsureCSLDRGLProcs();
    EnsureDirectGLShaderHooks();

    if (!s_bFlushedCSLDR && g_pMetaHookAPI && g_pMetaHookAPI->FindCmd)
    {
        cmd_function_t* pFlushCmd = g_pMetaHookAPI->FindCmd("studio_config_flush");
        if (pFlushCmd && pFlushCmd->function)
        {
            s_bFlushedCSLDR = true;
            pFlushCmd->function();
        }
    }

    return ok;
}

void WorldStudio_VidInit(void)
{
    s_SmoothNormalCache.clear();
    s_bInShadedDrawPoints = false;
    s_bHasCurNormals = false;
    s_bVertHashBuilt = false;

    DestroyStudioShaders();
    CreateStudioShaders();

    if (!s_bFlushedCSLDR && g_pMetaHookAPI && g_pMetaHookAPI->FindCmd)
    {
        cmd_function_t* pFlushCmd = g_pMetaHookAPI->FindCmd("studio_config_flush");
        if (pFlushCmd && pFlushCmd->function)
        {
            s_bFlushedCSLDR = true;
            pFlushCmd->function();
        }
    }
}

void WorldStudio_Shutdown(void)
{
    DestroyStudioShaders();
    s_SmoothNormalCache.clear();
    s_CSLDRPrograms.clear();
    s_AugmentedShaders.clear();
    s_CurWorldNormals.clear();

    if (s_pHookedStudioAPI && s_pfnOrig_StudioSetupModel)
    {
        s_pHookedStudioAPI->StudioSetupModel = s_pfnOrig_StudioSetupModel;
    }
    s_pHookedStudioAPI = NULL;
    s_pfnOrig_StudioSetupModel = NULL;
    s_pCurSubmodel = NULL;
    s_pCurStudioHdr = NULL;

    if (g_pMetaHookAPI && g_pMetaHookAPI->UnHook)
    {
        if (s_pHook_R_DrawViewModel)
        {
            g_pMetaHookAPI->UnHook(s_pHook_R_DrawViewModel);
            s_pHook_R_DrawViewModel = NULL;
            g_pfnOrig_R_DrawViewModel = NULL;
        }
        if (s_pHook_R_GLStudioDrawPoints)
        {
            g_pMetaHookAPI->UnHook(s_pHook_R_GLStudioDrawPoints);
            s_pHook_R_GLStudioDrawPoints = NULL;
            g_pfnOrig_R_GLStudioDrawPoints = NULL;
        }
        if (s_pHook_wglGetProcAddress)
        {
            g_pMetaHookAPI->UnHook(s_pHook_wglGetProcAddress);
            s_pHook_wglGetProcAddress = NULL;
            g_pfnOrig_wglGetProcAddress = NULL;
        }
        if (s_pHook_glBegin)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glBegin);
            s_pHook_glBegin = NULL;
            g_pfnOrig_glBegin = NULL;
        }
        if (s_pHook_glVertex3f)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glVertex3f);
            s_pHook_glVertex3f = NULL;
            g_pfnOrig_glVertex3f = NULL;
        }
        if (s_pHook_glVertex3fv)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glVertex3fv);
            s_pHook_glVertex3fv = NULL;
            g_pfnOrig_glVertex3fv = NULL;
        }
        if (s_pHook_glShaderSource)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glShaderSource);
            s_pHook_glShaderSource = NULL;
            g_pfnOrig_glShaderSource = NULL;
        }
        if (s_pHook_glDeleteShader)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glDeleteShader);
            s_pHook_glDeleteShader = NULL;
            g_pfnOrig_glDeleteShader = NULL;
        }
        if (s_pHook_glLinkProgram)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glLinkProgram);
            s_pHook_glLinkProgram = NULL;
            g_pfnOrig_glLinkProgram = NULL;
        }
        if (s_pHook_glUseProgram)
        {
            g_pMetaHookAPI->UnHook(s_pHook_glUseProgram);
            s_pHook_glUseProgram = NULL;
            g_pfnOrig_glUseProgram = NULL;
        }
    }

    s_bHooksInstalled = false;
    s_bDrawingViewModel = false;
    s_bInShadedDrawPoints = false;
    s_bHasCurNormals = false;
    s_bVertHashBuilt = false;
    s_bWglSawShaderSource = false;
    s_bCSLDRAugmentedReady = false;
    s_bCSLDRAugmentFailed = false;
    s_bFlushedCSLDR = false;
    s_uiCurrentProgram = 0;
    s_ppStudioHdr = NULL;
    s_ppSubModel = NULL;
    s_ppvTransVerts = NULL;
    memset(&s_CurState, 0, sizeof(s_CurState));
}

void WorldStudio_InstallHooks(metahook_api_t* pAPI)
{
    if (s_bHooksInstalled || !pAPI || !pAPI->InlineHook)
        return;

    HMODULE hOpengl = GetModuleHandleA("opengl32.dll");
    if (hOpengl)
    {
        if (!s_pHook_wglGetProcAddress)
        {
            void* pfnWgl = (void*)GetProcAddress(hOpengl, "wglGetProcAddress");
            if (pfnWgl)
                s_pHook_wglGetProcAddress = pAPI->InlineHook(pfnWgl, (void*)Hook_wglGetProcAddress, (void**)&g_pfnOrig_wglGetProcAddress);
        }
        if (!s_pHook_glBegin)
        {
            void* pfnBegin = (void*)GetProcAddress(hOpengl, "glBegin");
            if (pfnBegin)
                s_pHook_glBegin = pAPI->InlineHook(pfnBegin, (void*)Hook_glBegin, (void**)&g_pfnOrig_glBegin);
        }
        if (!s_pHook_glVertex3f)
        {
            void* pfnV3f = (void*)GetProcAddress(hOpengl, "glVertex3f");
            if (pfnV3f)
                s_pHook_glVertex3f = pAPI->InlineHook(pfnV3f, (void*)Hook_glVertex3f, (void**)&g_pfnOrig_glVertex3f);
        }
        if (!s_pHook_glVertex3fv)
        {
            void* pfnV3fv = (void*)GetProcAddress(hOpengl, "glVertex3fv");
            if (pfnV3fv)
                s_pHook_glVertex3fv = pAPI->InlineHook(pfnV3fv, (void*)Hook_glVertex3fv, (void**)&g_pfnOrig_glVertex3fv);
        }
    }

    HMODULE hEngine = GetModuleHandleA("hw.dll");
    if (!hEngine && pAPI->GetEngineModule)
        hEngine = (HMODULE)pAPI->GetEngineModule();
    if (!hEngine)
        return;

    BYTE* pBase = (BYTE*)(pAPI->GetEngineBase ? pAPI->GetEngineBase() : (void*)hEngine);
    DWORD dwSize = pAPI->GetEngineSize ? pAPI->GetEngineSize() : 0;
    if (!dwSize && hEngine)
    {
        IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)hEngine;
        if (dos->e_magic == IMAGE_DOS_SIGNATURE)
        {
            IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((BYTE*)hEngine + dos->e_lfanew);
            dwSize = nt->OptionalHeader.SizeOfImage;
        }
    }

    if (!pBase || dwSize < 64)
        return;

    // R_DrawViewModel (0x243150):
    // 55 8b ec 83 ec 30 a1 ?? ?? ?? ?? 33 c5 89 45 fc f3 0f 10 05 ?? ?? ?? ?? 0f 57 c9 0f 2e c1 b9
    static const BYTE kDrawVMPat[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x30, 0xA1,
        0x00, 0x00, 0x00, 0x00,
        0x33, 0xC5, 0x89, 0x45, 0xFC, 0xF3, 0x0F, 0x10, 0x05,
        0x00, 0x00, 0x00, 0x00,
        0x0F, 0x57, 0xC9, 0x0F, 0x2E, 0xC1, 0xB9
    };
    static const char kDrawVMMask[] = "xxxxxxx????xxxxxxxxx????xxxxxxx";

    void* pfnDrawVM = FindPatternMask(pBase, dwSize, kDrawVMPat, kDrawVMMask, (DWORD)sizeof(kDrawVMPat));
    if (pfnDrawVM)
    {
        s_pHook_R_DrawViewModel = pAPI->InlineHook(pfnDrawVM, (void*)Hook_R_DrawViewModel, (void**)&g_pfnOrig_R_DrawViewModel);
    }

    // R_GLStudioDrawPoints (0x1f4b60):
    // 55 8b ec 81 ec 5c 01 00 00 a1 ?? ?? ?? ?? 33 c5 89 45 fc 8b 0d ?? ?? ?? ?? 56 8b 35 ?? ?? ?? ?? 57
    static const BYTE kDrawPointsPat[] = {
        0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x5C, 0x01, 0x00, 0x00, 0xA1,
        0x00, 0x00, 0x00, 0x00,
        0x33, 0xC5, 0x89, 0x45, 0xFC, 0x8B, 0x0D,
        0x00, 0x00, 0x00, 0x00,
        0x56, 0x8B, 0x35,
        0x00, 0x00, 0x00, 0x00,
        0x57
    };
    static const char kDrawPointsMask[] = "xxxxxxxxxx????xxxxxxx????xxx????x";

    BYTE* pfnDrawPoints = (BYTE*)FindPatternMask(pBase, dwSize, kDrawPointsPat, kDrawPointsMask, (DWORD)sizeof(kDrawPointsPat));
    if (pfnDrawPoints)
    {
        // Extract relocated global pointers BEFORE InlineHook overwrites the prologue
        if (pfnDrawPoints[0x13] == 0x8B && pfnDrawPoints[0x14] == 0x0D)
            s_ppStudioHdr = *(studiohdr_t***)(pfnDrawPoints + 0x15);
        if (pfnDrawPoints[0x21] == 0x8B && pfnDrawPoints[0x22] == 0x3D)
            s_ppSubModel = *(mstudiomodel_t***)(pfnDrawPoints + 0x23);
        if (pfnDrawPoints[0x274] == 0x8B && pfnDrawPoints[0x275] == 0x3D)
            s_ppvTransVerts = *(float***)(pfnDrawPoints + 0x276);
        else if (dwSize > 0x121C074)
            s_ppvTransVerts = (float**)(pBase + 0x121C070);

        s_pHook_R_GLStudioDrawPoints = pAPI->InlineHook(pfnDrawPoints, (void*)Hook_R_GLStudioDrawPoints, (void**)&g_pfnOrig_R_GLStudioDrawPoints);
    }

    s_bHooksInstalled = true;
}

void WorldStudio_SetEngineStudio(engine_studio_api_t* pStudio)
{
    s_pEngineStudio = pStudio;
    if (pStudio && pStudio->StudioSetupModel && pStudio->StudioSetupModel != Hook_StudioSetupModel)
    {
        s_pHookedStudioAPI = pStudio;
        s_pfnOrig_StudioSetupModel = pStudio->StudioSetupModel;
        pStudio->StudioSetupModel = Hook_StudioSetupModel;
    }
}

int WorldStudio_OnStudioDrawModel(int flags, int (*pfnOrig)(int))
{
    return DispatchStudioDraw(flags, pfnOrig, false);
}

int WorldStudio_OnStudioDrawPlayer(int flags, int (*pfnOrig)(int))
{
    return DispatchStudioDraw(flags, pfnOrig, true);
}

bool WorldStudio_IsDrawingViewModel(void)
{
    return s_bDrawingViewModel;
}

bool WorldStudio_IsCSLDRFastpathActive(void)
{
    return s_bCSLDRAugmentedReady && !s_bCSLDRAugmentFailed;
}
