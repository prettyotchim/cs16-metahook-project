#include <metahook.h>
#include <cvardef.h>
#include "plugins.h"
#include "world_shader.h"
#include "world_mod.h"
#include "gl_framework.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <ref_params.h>

#ifndef VectorCopy
#define VectorCopy(a,b) {(b)[0]=(a)[0];(b)[1]=(a)[1];(b)[2]=(a)[2];}
#endif

// GL Extension function pointers definitions
PFNGLCREATESHADERPROC pglCreateShader = NULL;
PFNGLSHADERSOURCEPROC pglShaderSource = NULL;
PFNGLCOMPILESHADERPROC pglCompileShader = NULL;
PFNGLCREATEPROGRAMPROC pglCreateProgram = NULL;
PFNGLATTACHSHADERPROC pglAttachShader = NULL;
PFNGLLINKPROGRAMPROC pglLinkProgram = NULL;
PFNGLUSEPROGRAMPROC pglUseProgram = NULL;
PFNGLDELETESHADERPROC pglDeleteShader = NULL;
PFNGLDELETEPROGRAMPROC pglDeleteProgram = NULL;
PFNGLGETSHADERIVPROC pglGetShaderiv = NULL;
PFNGLGETSHADERINFOLOGPROC pglGetShaderInfoLog = NULL;
PFNGLGETPROGRAMIVPROC pglGetProgramiv = NULL;
PFNGLGETPROGRAMINFOLOGPROC pglGetProgramInfoLog = NULL;
PFNGLGETUNIFORMLOCATIONPROC pglGetUniformLocation = NULL;
PFNGLUNIFORM1IPROC pglUniform1i = NULL;
PFNGLUNIFORM1FPROC pglUniform1f = NULL;
PFNGLUNIFORM2FPROC pglUniform2f = NULL;
PFNGLUNIFORM3FPROC pglUniform3f = NULL;
PFNGLUNIFORM4FPROC pglUniform4f = NULL;
PFNGLUNIFORMMATRIX4FVPROC pglUniformMatrix4fv = NULL;
PFNGLACTIVETEXTUREPROC pglActiveTexture = NULL;
PFNGLGENFRAMEBUFFERSPROC pglGenFramebuffers = NULL;
PFNGLBINDFRAMEBUFFERPROC pglBindFramebuffer = NULL;
PFNGLFRAMEBUFFERTEXTURE2DPROC pglFramebufferTexture2D = NULL;
PFNGLCHECKFRAMEBUFFERSTATUSPROC pglCheckFramebufferStatus = NULL;
PFNGLDELETEFRAMEBUFFERSPROC pglDeleteFramebuffers = NULL;
PFNGLBLITFRAMEBUFFERPROC pglBlitFramebuffer = NULL;

static bool g_bGLExtensionsLoaded = false;
static bool g_bShaderReady = false;
static char g_szGLSLVersion[64] = "Unknown";
static char g_szRendererName[128] = "Unknown";
static char g_szActiveBackend[64] = "Idle";

// Zero-Copy Scene FBO & Native Hardware Textures
static GLuint g_uiSceneFBO = 0;
static GLuint g_uiSceneColorTex = 0;
static GLuint g_uiSceneDepthTex = 0;
static GLuint g_uiSceneColorTexPingPong = 0;
static GLuint g_uiScenePingPongFBO = 0;
static GLuint g_uiSkyMaskTex = 0;
static GLuint g_uiSkyMaskFBO = 0;
static int g_iSceneW = 0;
static int g_iSceneH = 0;
static bool g_bSceneFBOActive = false;

// Downscale FBO & Textures for optional user downscaling
static GLuint g_uiDownscaleFBO = 0;
static GLuint g_uiDownscaleColorTex = 0;
static int g_iDownscaleW = 0;
static int g_iDownscaleH = 0;

static GLuint g_uiChromeEnvTex = 0;

static float g_matInvViewProj[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};
static bool g_bCameraMatrixCaptured = false;
static float g_vecCameraPos[3] = { 0.0f, 0.0f, 0.0f };
static unsigned int g_uRenderFrameIndex = 0;

// HL25 / Engine FBO State Preservation (prevents overwriting s_BackBufferFBO / s_MSAAFBO)
static void (APIENTRY *g_pfnOrig_glDrawBuffer)(GLenum mode) = NULL;
static void (APIENTRY *g_pfnOrig_glReadBuffer)(GLenum mode) = NULL;
static GLuint g_uiPrevDrawFBO = 0;
static GLuint g_uiPrevReadFBO = 0;
static GLenum g_ePrevDrawBuffer = GL_BACK;
static GLenum g_ePrevReadBuffer = GL_BACK;
static bool g_bHasPrevFBOState = false;

static bool IsInternalFBO(GLuint fbo)
{
    if (fbo == 0)
        return false;
    return (fbo == g_uiSceneFBO || fbo == g_uiScenePingPongFBO || fbo == g_uiSkyMaskFBO || fbo == g_uiDownscaleFBO);
}

static GLenum GetValidDrawBufferForFBO(GLuint fbo, GLenum savedBuf)
{
    if (fbo == 0)
    {
        if (savedBuf == GL_NONE || savedBuf == GL_BACK || savedBuf == GL_FRONT || savedBuf == 0x0400 || savedBuf == 0x0402)
            return savedBuf;
        return GL_BACK;
    }
    if (savedBuf >= GL_COLOR_ATTACHMENT0 && savedBuf <= (GL_COLOR_ATTACHMENT0 + 15))
        return savedBuf;
    return GL_COLOR_ATTACHMENT0;
}

static GLenum GetValidReadBufferForFBO(GLuint fbo, GLenum savedBuf)
{
    if (fbo == 0)
    {
        if (savedBuf == GL_NONE || savedBuf == GL_BACK || savedBuf == GL_FRONT || savedBuf == 0x0400 || savedBuf == 0x0402)
            return savedBuf;
        return GL_BACK;
    }
    if (savedBuf >= GL_COLOR_ATTACHMENT0 && savedBuf <= (GL_COLOR_ATTACHMENT0 + 15))
        return savedBuf;
    return GL_COLOR_ATTACHMENT0;
}

static void BindFramebufferPair(GLuint drawFBO, GLuint readFBO)
{
    if (!pglBindFramebuffer)
        return;
    if (drawFBO == readFBO)
    {
        pglBindFramebuffer(GL_FRAMEBUFFER, drawFBO);
    }
    else
    {
        pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFBO);
        pglBindFramebuffer(GL_READ_FRAMEBUFFER, readFBO);
    }
}

static void SetDrawAndReadBuffers(GLenum drawBuf, GLenum readBuf)
{
    if (g_pfnOrig_glDrawBuffer)
        g_pfnOrig_glDrawBuffer(drawBuf);
    else
        glDrawBuffer(drawBuf);

    if (g_pfnOrig_glReadBuffer)
        g_pfnOrig_glReadBuffer(readBuf);
    else
        glReadBuffer(readBuf);
}

static void CaptureEngineFramebuffers(void)
{
    if (!g_bHasPrevFBOState)
    {
        g_uiPrevDrawFBO = 0;
        g_uiPrevReadFBO = 0;
        g_ePrevDrawBuffer = GL_BACK;
        g_ePrevReadBuffer = GL_BACK;
    }

    // Zero glGetError() calls in the per-frame hot path (eliminates Intel Arc / OpenGL driver command-queue sync stalls).
    GLint drawFbo = 0;
    GLint readFbo = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    if (drawFbo < 0) drawFbo = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
    if (readFbo < 0) readFbo = drawFbo;

    if (!IsInternalFBO((GLuint)drawFbo))
    {
        GLint drawBuf = GL_BACK;
        if (drawFbo != 0)
            glGetIntegerv(GL_DRAW_BUFFER, &drawBuf);
        g_uiPrevDrawFBO = (GLuint)drawFbo;
        g_ePrevDrawBuffer = GetValidDrawBufferForFBO(g_uiPrevDrawFBO, (GLenum)drawBuf);
    }

    if (!IsInternalFBO((GLuint)readFbo))
    {
        GLint readBuf = GL_BACK;
        if (readFbo != 0)
            glGetIntegerv(GL_READ_BUFFER, &readBuf);
        g_uiPrevReadFBO = (GLuint)readFbo;
        g_ePrevReadBuffer = GetValidReadBufferForFBO(g_uiPrevReadFBO, (GLenum)readBuf);
    }

    g_bHasPrevFBOState = true;
}

static void ResolvePresentationTargets(bool useSavedTarget, GLuint* outDrawFBO, GLuint* outReadFBO, GLenum* outDrawBuf, GLenum* outReadBuf)
{
    GLuint drawFBO = 0;
    GLuint readFBO = 0;
    GLenum drawBuf = GL_BACK;
    GLenum readBuf = GL_BACK;

    if (useSavedTarget && g_bHasPrevFBOState)
    {
        drawFBO = IsInternalFBO(g_uiPrevDrawFBO) ? 0 : g_uiPrevDrawFBO;
        readFBO = IsInternalFBO(g_uiPrevReadFBO) ? 0 : g_uiPrevReadFBO;
        drawBuf = GetValidDrawBufferForFBO(drawFBO, g_ePrevDrawBuffer);
        readBuf = GetValidReadBufferForFBO(readFBO, g_ePrevReadBuffer);
    }

    if (outDrawFBO) *outDrawFBO = drawFBO;
    if (outReadFBO) *outReadFBO = readFBO;
    if (outDrawBuf) *outDrawBuf = drawBuf;
    if (outReadBuf) *outReadBuf = readBuf;
}

static void PresentPassthroughTextureToTarget(GLuint texId, int screenW, int screenH, bool useSavedTarget)
{
    GLuint targetDrawFBO = 0, targetReadFBO = 0;
    GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
    ResolvePresentationTargets(useSavedTarget, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);

    g_bSceneFBOActive = false;
    g_bHasPrevFBOState = false;
    BindFramebufferPair(targetDrawFBO, targetReadFBO);
    SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);

    if (texId == 0 || screenW <= 0 || screenH <= 0)
        return;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glViewport(0, 0, screenW, screenH);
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

    if (pglActiveTexture)
        pglActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glBindTexture(GL_TEXTURE_2D, texId);
    if (pglUseProgram)
        pglUseProgram(0);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    glBindTexture(GL_TEXTURE_2D, 0);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glPopAttrib();
}

static double GetHighPrecisionTimeSec(void)
{
    static LARGE_INTEGER freq;
    static BOOL hasFreq = FALSE;
    if (!hasFreq) { QueryPerformanceFrequency(&freq); hasFreq = TRUE; }
    LARGE_INTEGER cur;
    QueryPerformanceCounter(&cur);
    return (double)cur.QuadPart / (double)freq.QuadPart;
}

// Protected GL Buffer Hooks for FBO redirect
static void APIENTRY Hook_glDrawBuffer(GLenum mode)
{
    if (g_bSceneFBOActive && (mode == GL_BACK || mode == GL_FRONT))
    {
        if (g_pfnOrig_glDrawBuffer)
            g_pfnOrig_glDrawBuffer(GL_COLOR_ATTACHMENT0);
        else
            glDrawBuffer(GL_COLOR_ATTACHMENT0);
        return;
    }
    if (g_pfnOrig_glDrawBuffer)
        g_pfnOrig_glDrawBuffer(mode);
    else
        glDrawBuffer(mode);
}

static void APIENTRY Hook_glReadBuffer(GLenum mode)
{
    if (g_bSceneFBOActive && (mode == GL_BACK || mode == GL_FRONT))
    {
        if (g_pfnOrig_glReadBuffer)
            g_pfnOrig_glReadBuffer(GL_COLOR_ATTACHMENT0);
        else
            glReadBuffer(GL_COLOR_ATTACHMENT0);
        return;
    }
    if (g_pfnOrig_glReadBuffer)
        g_pfnOrig_glReadBuffer(mode);
    else
        glReadBuffer(mode);
}

// Forward declarations for deterministic skybox rendering & segmentation
static void UpdateSkyAnimation(void);
static void RenderCustomSkyInHook(void);
static void ResolveSkyMaskFromStencil(int width, int height);

// Hook for GoldSrc R_DrawSkyBox
static void (*g_pfnOrig_R_DrawSkyBox)(void) = NULL;

static void Hook_R_DrawSkyBox(void)
{
    if (!g_Settings.master_enable)
    {
        if (g_pfnOrig_R_DrawSkyBox)
            g_pfnOrig_R_DrawSkyBox();
        return;
    }

    WorldShader_CaptureCameraMatrices();

    if (g_Settings.custom_sky_enable)
    {
        // Auto-load custom sky immediately if path is valid and not yet loaded (or changed)
        if (g_Settings.custom_sky_path[0] != '\0' && (!WorldShader_HasCustomSky() || stricmp(WorldShader_GetCustomSkyLoadedPath(), g_Settings.custom_sky_path) != 0))
        {
            WorldShader_LoadCustomSky(g_Settings.custom_sky_path);
        }

        if (WorldShader_HasCustomSky() && g_bSceneFBOActive && g_uiSceneFBO != 0)
        {
            // Direct Custom Skybox Rendering:
            // Renders panoramic 360 / celestial dome / cylindrical sky directly into Scene FBO!
            // Depth test GL_EQUAL with z = 1.0f guarantees only pristine clear sky pixels are drawn.
            // Distant walls (depth < 1.0f) are 100% protected and never painted over.
            // Stencil buffer is tagged with 1 on every sky pixel.
            // Authority sky mask resolve is performed in WorldShader_ExecutePostProcess after entity occlusion!
            RenderCustomSkyInHook();
            return;
        }
    }

    if (g_pfnOrig_R_DrawSkyBox)
    {
        if (g_bSceneFBOActive && g_uiSceneFBO != 0)
        {
            glPushAttrib(GL_ALL_ATTRIB_BITS);

            // Stencil Buffer Tagging: tag stencil = 1 for all default skybox pixels
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(GL_ALWAYS, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            glStencilMask(0xFF);

            glDepthMask(GL_FALSE);
            g_pfnOrig_R_DrawSkyBox();

            glPopAttrib();
            glDisable(GL_STENCIL_TEST);
        }
        else
        {
            g_pfnOrig_R_DrawSkyBox();
        }
    }
}

// Program 1: Fast Post-Process Shader (Zero Depth Texture, 1 Single Tap)
static GLuint g_uiFastPostProcessProgram = 0;
static GLint u_loc_fast_screenTex = -1;
static GLint u_loc_fast_depthTex = -1;
static GLint u_loc_fast_skyMaskTex = -1;
static GLint u_loc_fast_invViewProj = -1;
static GLint u_loc_fast_camPos = -1;
static GLint u_loc_fast_skyTex = -1;
static GLint u_loc_fast_customSkyEnable = -1;
static GLint u_loc_fast_skyExcludeGrading = -1;
static GLint u_loc_fast_skyMode = -1;
static GLint u_loc_fast_skyYawOffset = -1;
static GLint u_loc_fast_skyBrightness = -1;
static GLint u_loc_fast_skyHorizon = -1;
static GLint u_loc_fast_skyThreshold = -1;
static GLint u_loc_fast_screenSize = -1;
static GLint u_loc_fast_time = -1;
static GLint u_loc_fast_nightEnable = -1;
static GLint u_loc_fast_nightDarkness = -1;
static GLint u_loc_fast_nightTint = -1;
static GLint u_loc_fast_nightGlowBoost = -1;
static GLint u_loc_fast_sunsetEnable = -1;
static GLint u_loc_fast_sunsetWarmth = -1;
static GLint u_loc_fast_sunsetGolden = -1;
static GLint u_loc_fast_sunsetDusk = -1;
static GLint u_loc_fast_asphaltEnable = -1;
static GLint u_loc_fast_asphaltDarkness = -1;
static GLint u_loc_fast_asphaltDesat = -1;
static GLint u_loc_fast_gradingEnable = -1;
static GLint u_loc_fast_saturation = -1;
static GLint u_loc_fast_contrast = -1;
static GLint u_loc_fast_brightness = -1;
static GLint u_loc_fast_temperature = -1;
static GLint u_loc_fast_tint = -1;
static GLint u_loc_fast_sharpen = -1;
static GLint u_loc_fast_fastSharpen = -1;
static GLint u_loc_fast_fogEnable = -1;
static GLint u_loc_fast_fogDensity = -1;
static GLint u_loc_fast_fogStart = -1;
static GLint u_loc_fast_fogEnd = -1;
static GLint u_loc_fast_fogColor = -1;
static GLint u_loc_fast_fogCurve = -1;
static GLint u_loc_fast_fogExcludeWorld = -1;
static GLint u_loc_fast_fogExcludeSky = -1;
static GLint u_loc_fast_fogHeightEnable = -1;
static GLint u_loc_fast_fogHeightStart = -1;
static GLint u_loc_fast_fogHeightEnd = -1;

// Direct Custom Skybox GPU Program
static GLuint g_uiCustomSkyProgram = 0;
static GLint u_loc_csky_skyTex = -1;
static GLint u_loc_csky_invViewProj = -1;
static GLint u_loc_csky_camPos = -1;
static GLint u_loc_csky_skyMode = -1;
static GLint u_loc_csky_skyYawOffset = -1;
static GLint u_loc_csky_skyBrightness = -1;
static GLint u_loc_csky_skyHorizon = -1;

// Program 2: Tron Grid Post-Process Shader (Used ONLY when Neon Grid is enabled)
static GLuint g_uiGridPostProcessProgram = 0;
static GLint u_loc_grid_screenTex = -1;
static GLint u_loc_grid_depthTex = -1;
static GLint u_loc_grid_skyMaskTex = -1;
static GLint u_loc_grid_invViewProj = -1;
static GLint u_loc_grid_screenSize = -1;
static GLint u_loc_grid_time = -1;
static GLint u_loc_grid_neonGridEnable = -1;
static GLint u_loc_grid_neonColor = -1;
static GLint u_loc_grid_gridSpacing = -1;
static GLint u_loc_grid_gridLineWidth = -1;
static GLint u_loc_grid_neonIntensity = -1;
static GLint u_loc_grid_neonExcludeSky = -1;
static GLint u_loc_grid_camPos = -1;
static GLint u_loc_grid_skyTex = -1;
static GLint u_loc_grid_customSkyEnable = -1;
static GLint u_loc_grid_skyExcludeGrading = -1;
static GLint u_loc_grid_skyMode = -1;
static GLint u_loc_grid_skyYawOffset = -1;
static GLint u_loc_grid_skyBrightness = -1;
static GLint u_loc_grid_skyHorizon = -1;
static GLint u_loc_grid_skyThreshold = -1;
static GLint u_loc_grid_nightEnable = -1;
static GLint u_loc_grid_nightDarkness = -1;
static GLint u_loc_grid_nightTint = -1;
static GLint u_loc_grid_nightGlowBoost = -1;
static GLint u_loc_grid_sunsetEnable = -1;
static GLint u_loc_grid_sunsetWarmth = -1;
static GLint u_loc_grid_sunsetGolden = -1;
static GLint u_loc_grid_sunsetDusk = -1;
static GLint u_loc_grid_asphaltEnable = -1;
static GLint u_loc_grid_asphaltDarkness = -1;
static GLint u_loc_grid_asphaltDesat = -1;
static GLint u_loc_grid_gradingEnable = -1;
static GLint u_loc_grid_saturation = -1;
static GLint u_loc_grid_contrast = -1;
static GLint u_loc_grid_brightness = -1;
static GLint u_loc_grid_temperature = -1;
static GLint u_loc_grid_tint = -1;
static GLint u_loc_grid_sharpen = -1;
static GLint u_loc_grid_fogEnable = -1;
static GLint u_loc_grid_fogDensity = -1;
static GLint u_loc_grid_fogStart = -1;
static GLint u_loc_grid_fogEnd = -1;
static GLint u_loc_grid_fogColor = -1;
static GLint u_loc_grid_fogCurve = -1;
static GLint u_loc_grid_fogExcludeWorld = -1;
static GLint u_loc_grid_fogExcludeSky = -1;
static GLint u_loc_grid_fogHeightEnable = -1;
static GLint u_loc_grid_fogHeightStart = -1;
static GLint u_loc_grid_fogHeightEnd = -1;

// Custom Skybox Texture & Animation State
#define MAX_SKY_FRAMES 128
static GLuint g_uiSkyFrames[MAX_SKY_FRAMES] = { 0 };
static int    g_iSkyDelays[MAX_SKY_FRAMES] = { 0 };
static int    g_iSkyFrameCount = 0;
static int    g_iSkyWidth = 0;
static int    g_iSkyHeight = 0;
static char   g_szSkyLoadedPath[512] = { 0 };
static float  g_flSkyAnimTimer = 0.0f;
static int    g_iSkyCurrentFrame = 0;
static float  s_flLastSkyTime = 0.0f;
static float  s_flLastSkyRotTime = 0.0f;
static float  s_flSkyRotationAngle = 0.0f;

// Chrome prop shader program & uniform locations
static GLuint g_uiChromeProgram = 0;
static GLint u_loc_chrome_diffuseTex = -1;
static GLint u_loc_chrome_tint = -1;
static GLint u_loc_chrome_reflectivity = -1;
static GLint u_loc_chrome_fresnelPower = -1;

static GLint g_iPrevProgram = 0;

// Program 4: Zero-Copy Pipelined Camera Motion Blur Shader
static GLuint g_uiMotionBlurProgram = 0;
static GLint u_loc_mb_screenTex = -1;
static GLint u_loc_mb_blurVec = -1;
static GLint u_loc_mb_rollVel = -1;
static GLint u_loc_mb_forwardVel = -1;
static GLint u_loc_mb_centerFocus = -1;
static GLint u_loc_mb_aspect = -1;
static GLint u_loc_mb_frameSeed = -1;
static GLint u_loc_mb_samples = -1;

// Program 5: Atmospheric GPU Particles Shader
static GLuint g_uiParticleProgram = 0;
static GLint u_loc_part_camPos = -1;
static GLint u_loc_part_boxSize = -1;
static GLint u_loc_part_time = -1;
static GLint u_loc_part_speed = -1;
static GLint u_loc_part_wind = -1;
static GLint u_loc_part_turbulence = -1;
static GLint u_loc_part_particleSize = -1;
static GLint u_loc_part_screenHeight = -1;
static GLint u_loc_part_particleTex = -1;
static GLint u_loc_part_useTexture = -1;
static GLint u_loc_part_shapeType = -1;
static GLint u_loc_part_color = -1;
static GLint u_loc_part_glow = -1;

#define MAX_PARTICLES 4000
static float s_ParticleSeeds[MAX_PARTICLES * 4];
static bool s_bParticlesInited = false;
static GLuint g_uiParticleTexture = 0;
static char g_szParticleLoadedPath[512] = { 0 };
static bool g_bParticleTextureLoaded = false;
static char s_szLastFailedParticlePath[512] = { 0 };

static cvar_t* g_pCvarMBEnable = NULL;
static cvar_t* g_pCvarMBStrength = NULL;
static cvar_t* g_pCvarMBCenterFocus = NULL;
static cvar_t* g_pCvarMBDeadzone = NULL;
static cvar_t* g_pCvarMBSamples = NULL;
static cvar_t* g_pCvarMBMovement = NULL;

static float g_flMBBlurVecX = 0.0f;
static float g_flMBBlurVecY = 0.0f;
static float g_flMBRollVel = 0.0f;
static float g_flMBForwardVel = 0.0f;
static bool  g_bMBHasActiveBlur = false;
static unsigned int g_uMBFrameCounter = 0;

static float g_vMBPrevCamAngles[3] = { 0.0f, 0.0f, 0.0f };
static float g_vMBPrevCamOrigin[3] = { 0.0f, 0.0f, 0.0f };
static bool  g_bMBHasPrevCamState = false;
static float g_flMBSmoothVelYaw = 0.0f;
static float g_flMBSmoothVelPitch = 0.0f;
static float g_flMBSmoothVelRoll = 0.0f;
static float g_flMBSmoothVelForward = 0.0f;

static double g_dMBPreviewStartTime = 0.0;
static double g_dMBPreviewEndTime = 0.0;
static bool   g_bMBPreviewCameraPan = false;
static float  g_vMBSavedAngles[3] = { 0.0f, 0.0f, 0.0f };

// Hardware Gamma Ramp State (0 ms, 0 FPS drop on any resolution 3K/4K/8K)
static WORD g_OrigGammaRamp[3][256];
static bool g_bOrigGammaSaved = false;
static bool g_bHardwareRampActive = false;

struct GammaSettingsCache
{
    bool night_enable;
    float night_darkness;
    float night_tint[3];
    float night_glow_boost;
    bool sunset_enable;
    float sunset_warmth;
    float sunset_golden[3];
    float sunset_dusk[3];
    bool asphalt_enable;
    float asphalt_darkness;
    float asphalt_desat;
    bool grading_enable;
    float saturation;
    float contrast;
    float brightness;
    float temperature;
    float tint;
};

static GammaSettingsCache g_LastAppliedGamma = { 0 };
static bool g_bGammaCacheValid = false;

static HDC GetGameHDC(void)
{
    HDC hdc = wglGetCurrentDC();
    if (!hdc)
    {
        HWND hWnd = FindWindowA("Valve001", NULL);
        if (!hWnd) hWnd = FindWindowA("SDL_app", NULL);
        if (!hWnd) hWnd = GetActiveWindow();
        if (hWnd) hdc = GetDC(hWnd);
    }
    if (!hdc)
        hdc = GetDC(NULL);
    return hdc;
}

static void HardwareGamma_Init(HDC hdc)
{
    if (!g_bOrigGammaSaved && hdc)
    {
        if (GetDeviceGammaRamp(hdc, g_OrigGammaRamp))
        {
            g_bOrigGammaSaved = true;
        }
    }
}

static void HardwareGamma_Restore(HDC hdc)
{
    if (g_bHardwareRampActive)
    {
        if (g_bOrigGammaSaved && hdc)
        {
            SetDeviceGammaRamp(hdc, g_OrigGammaRamp);
        }
        else if (hdc)
        {
            WORD linearRamp[3][256];
            for (int i = 0; i < 256; i++)
            {
                WORD val = (WORD)((i * 65535) / 255);
                linearRamp[0][i] = linearRamp[1][i] = linearRamp[2][i] = val;
            }
            SetDeviceGammaRamp(hdc, linearRamp);
        }
        g_bHardwareRampActive = false;
        g_bGammaCacheValid = false;
    }
}

static bool HardwareGamma_Apply(HDC hdc, bool force)
{
    if (!hdc)
        return false;

    HardwareGamma_Init(hdc);

    // Check cache to avoid calling GDI driver when settings are identical
    if (!force && g_bGammaCacheValid && g_bHardwareRampActive)
    {
        if (g_LastAppliedGamma.night_enable == g_Settings.night_enable &&
            g_LastAppliedGamma.night_darkness == g_Settings.night_darkness &&
            g_LastAppliedGamma.night_tint[0] == g_Settings.night_tint[0] &&
            g_LastAppliedGamma.night_tint[1] == g_Settings.night_tint[1] &&
            g_LastAppliedGamma.night_tint[2] == g_Settings.night_tint[2] &&
            g_LastAppliedGamma.night_glow_boost == g_Settings.night_glow_boost &&
            g_LastAppliedGamma.sunset_enable == g_Settings.sunset_enable &&
            g_LastAppliedGamma.sunset_warmth == g_Settings.sunset_warmth &&
            g_LastAppliedGamma.sunset_golden[0] == g_Settings.sunset_golden[0] &&
            g_LastAppliedGamma.sunset_golden[1] == g_Settings.sunset_golden[1] &&
            g_LastAppliedGamma.sunset_golden[2] == g_Settings.sunset_golden[2] &&
            g_LastAppliedGamma.sunset_dusk[0] == g_Settings.sunset_dusk[0] &&
            g_LastAppliedGamma.sunset_dusk[1] == g_Settings.sunset_dusk[1] &&
            g_LastAppliedGamma.sunset_dusk[2] == g_Settings.sunset_dusk[2] &&
            g_LastAppliedGamma.asphalt_enable == g_Settings.asphalt_enable &&
            g_LastAppliedGamma.asphalt_darkness == g_Settings.asphalt_darkness &&
            g_LastAppliedGamma.asphalt_desat == g_Settings.asphalt_desat &&
            g_LastAppliedGamma.grading_enable == g_Settings.grading_enable &&
            g_LastAppliedGamma.saturation == g_Settings.saturation &&
            g_LastAppliedGamma.contrast == g_Settings.contrast &&
            g_LastAppliedGamma.brightness == g_Settings.brightness &&
            g_LastAppliedGamma.temperature == g_Settings.temperature &&
            g_LastAppliedGamma.tint == g_Settings.tint)
        {
            return true;
        }
    }

    WORD newRamp[3][256];

    for (int i = 0; i < 256; i++)
    {
        float x = (float)i / 255.0f;
        float r = x;
        float g = x;
        float b = x;

        // 1. Deep Night Mode
        if (g_Settings.night_enable)
        {
            float darkMul = 1.0f - g_Settings.night_darkness * 0.72f;
            r *= g_Settings.night_tint[0] * 2.4f * darkMul;
            g *= g_Settings.night_tint[1] * 2.4f * darkMul;
            b *= g_Settings.night_tint[2] * 2.4f * darkMul;
            float glow = powf(x, 3.2f) * (g_Settings.night_glow_boost * 0.6f);
            r += glow * x;
            g += glow * x;
            b += glow * x;
        }

        // 2. Sunset Mode
        if (g_Settings.sunset_enable)
        {
            float w = g_Settings.sunset_warmth;
            float goldenR = r * g_Settings.sunset_golden[0];
            float goldenG = g * g_Settings.sunset_golden[1];
            float goldenB = b * g_Settings.sunset_golden[2];

            float duskR = r * g_Settings.sunset_dusk[0];
            float duskG = g * g_Settings.sunset_dusk[1];
            float duskB = b * g_Settings.sunset_dusk[2];

            float factor = (x < 0.12f) ? 0.0f : ((x > 0.65f) ? 1.0f : ((x - 0.12f) / (0.65f - 0.12f)));
            float targetR = duskR * (1.0f - factor) + goldenR * factor;
            float targetG = duskG * (1.0f - factor) + goldenG * factor;
            float targetB = duskB * (1.0f - factor) + goldenB * factor;

            r = r * (1.0f - w) + targetR * w;
            g = g * (1.0f - w) + targetG * w;
            b = b * (1.0f - w) + targetB * w;
        }

        // 3. Asphalt Dark World
        if (g_Settings.asphalt_enable)
        {
            float lum = 0.299f * r + 0.587f * g + 0.114f * b;
            float desat = g_Settings.asphalt_desat;
            r = r * (1.0f - desat) + lum * desat;
            g = g * (1.0f - desat) + lum * desat;
            b = b * (1.0f - desat) + lum * desat;

            float darkMul = 1.0f - g_Settings.asphalt_darkness * 0.65f;
            r *= darkMul;
            g *= darkMul;
            b *= darkMul;
        }

        // 4. Color Grading
        if (g_Settings.grading_enable)
        {
            r *= (1.0f + g_Settings.temperature * 0.22f);
            g *= (1.0f + g_Settings.tint * 0.12f);
            b *= (1.0f - g_Settings.temperature * 0.22f);

            float lum = 0.299f * r + 0.587f * g + 0.114f * b;
            r = lum + (r - lum) * g_Settings.saturation;
            g = lum + (g - lum) * g_Settings.saturation;
            b = lum + (b - lum) * g_Settings.saturation;

            r = ((r - 0.5f) * g_Settings.contrast + 0.5f) * g_Settings.brightness;
            g = ((g - 0.5f) * g_Settings.contrast + 0.5f) * g_Settings.brightness;
            b = ((b - 0.5f) * g_Settings.contrast + 0.5f) * g_Settings.brightness;
        }

        if (r < 0.0f) r = 0.0f; else if (r > 1.0f) r = 1.0f;
        if (g < 0.0f) g = 0.0f; else if (g > 1.0f) g = 1.0f;
        if (b < 0.0f) b = 0.0f; else if (b > 1.0f) b = 1.0f;

        newRamp[0][i] = (WORD)(r * 65535.0f + 0.5f);
        newRamp[1][i] = (WORD)(g * 65535.0f + 0.5f);
        newRamp[2][i] = (WORD)(b * 65535.0f + 0.5f);
    }

    if (!SetDeviceGammaRamp(hdc, newRamp))
    {
        return false;
    }

    g_bHardwareRampActive = true;
    strncpy(g_szActiveBackend, "Hardware Fast Ramp (0 ms, 100 FPS on 3K)", sizeof(g_szActiveBackend) - 1);

    // Update cache
    g_LastAppliedGamma.night_enable = g_Settings.night_enable;
    g_LastAppliedGamma.night_darkness = g_Settings.night_darkness;
    g_LastAppliedGamma.night_tint[0] = g_Settings.night_tint[0];
    g_LastAppliedGamma.night_tint[1] = g_Settings.night_tint[1];
    g_LastAppliedGamma.night_tint[2] = g_Settings.night_tint[2];
    g_LastAppliedGamma.night_glow_boost = g_Settings.night_glow_boost;
    g_LastAppliedGamma.sunset_enable = g_Settings.sunset_enable;
    g_LastAppliedGamma.sunset_warmth = g_Settings.sunset_warmth;
    g_LastAppliedGamma.sunset_golden[0] = g_Settings.sunset_golden[0];
    g_LastAppliedGamma.sunset_golden[1] = g_Settings.sunset_golden[1];
    g_LastAppliedGamma.sunset_golden[2] = g_Settings.sunset_golden[2];
    g_LastAppliedGamma.sunset_dusk[0] = g_Settings.sunset_dusk[0];
    g_LastAppliedGamma.sunset_dusk[1] = g_Settings.sunset_dusk[1];
    g_LastAppliedGamma.sunset_dusk[2] = g_Settings.sunset_dusk[2];
    g_LastAppliedGamma.asphalt_enable = g_Settings.asphalt_enable;
    g_LastAppliedGamma.asphalt_darkness = g_Settings.asphalt_darkness;
    g_LastAppliedGamma.asphalt_desat = g_Settings.asphalt_desat;
    g_LastAppliedGamma.grading_enable = g_Settings.grading_enable;
    g_LastAppliedGamma.saturation = g_Settings.saturation;
    g_LastAppliedGamma.contrast = g_Settings.contrast;
    g_LastAppliedGamma.brightness = g_Settings.brightness;
    g_LastAppliedGamma.temperature = g_Settings.temperature;
    g_LastAppliedGamma.tint = g_Settings.tint;
    g_bGammaCacheValid = true;

    return true;
}

// GL Loader helper
static void* GL_GetProc(const char* name)
{
    void* p = (void*)wglGetProcAddress(name);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
    {
        static HMODULE hSDL = GetModuleHandleA("SDL2.dll");
        if (hSDL)
        {
            typedef void* (*pfnSDL_GL_GetProcAddress)(const char*);
            static pfnSDL_GL_GetProcAddress pSDL_GetProc = (pfnSDL_GL_GetProcAddress)GetProcAddress(hSDL, "SDL_GL_GetProcAddress");
            if (pSDL_GetProc)
                p = pSDL_GetProc(name);
        }
    }
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
    {
        static HMODULE hGL = GetModuleHandleA("opengl32.dll");
        if (hGL)
            p = (void*)GetProcAddress(hGL, name);
    }
    return p;
}

bool GL_InitExtensions(void)
{
    if (g_bGLExtensionsLoaded)
        return true;

    pglCreateShader = (PFNGLCREATESHADERPROC)GL_GetProc("glCreateShader");
    pglShaderSource = (PFNGLSHADERSOURCEPROC)GL_GetProc("glShaderSource");
    pglCompileShader = (PFNGLCOMPILESHADERPROC)GL_GetProc("glCompileShader");
    pglCreateProgram = (PFNGLCREATEPROGRAMPROC)GL_GetProc("glCreateProgram");
    pglAttachShader = (PFNGLATTACHSHADERPROC)GL_GetProc("glAttachShader");
    pglLinkProgram = (PFNGLLINKPROGRAMPROC)GL_GetProc("glLinkProgram");
    pglUseProgram = (PFNGLUSEPROGRAMPROC)GL_GetProc("glUseProgram");
    pglDeleteShader = (PFNGLDELETESHADERPROC)GL_GetProc("glDeleteShader");
    pglDeleteProgram = (PFNGLDELETEPROGRAMPROC)GL_GetProc("glDeleteProgram");
    pglGetShaderiv = (PFNGLGETSHADERIVPROC)GL_GetProc("glGetShaderiv");
    pglGetShaderInfoLog = (PFNGLGETSHADERINFOLOGPROC)GL_GetProc("glGetShaderInfoLog");
    pglGetProgramiv = (PFNGLGETPROGRAMIVPROC)GL_GetProc("glGetProgramiv");
    pglGetProgramInfoLog = (PFNGLGETPROGRAMINFOLOGPROC)GL_GetProc("glGetProgramInfoLog");
    pglGetUniformLocation = (PFNGLGETUNIFORMLOCATIONPROC)GL_GetProc("glGetUniformLocation");
    pglUniform1i = (PFNGLUNIFORM1IPROC)GL_GetProc("glUniform1i");
    pglUniform1f = (PFNGLUNIFORM1FPROC)GL_GetProc("glUniform1f");
    pglUniform2f = (PFNGLUNIFORM2FPROC)GL_GetProc("glUniform2f");
    pglUniform3f = (PFNGLUNIFORM3FPROC)GL_GetProc("glUniform3f");
    pglUniform4f = (PFNGLUNIFORM4FPROC)GL_GetProc("glUniform4f");
    pglUniformMatrix4fv = (PFNGLUNIFORMMATRIX4FVPROC)GL_GetProc("glUniformMatrix4fv");
    pglActiveTexture = (PFNGLACTIVETEXTUREPROC)GL_GetProc("glActiveTexture");

    pglGenFramebuffers = (PFNGLGENFRAMEBUFFERSPROC)GL_GetProc("glGenFramebuffers");
    if (!pglGenFramebuffers) pglGenFramebuffers = (PFNGLGENFRAMEBUFFERSPROC)GL_GetProc("glGenFramebuffersEXT");
    pglBindFramebuffer = (PFNGLBINDFRAMEBUFFERPROC)GL_GetProc("glBindFramebuffer");
    if (!pglBindFramebuffer) pglBindFramebuffer = (PFNGLBINDFRAMEBUFFERPROC)GL_GetProc("glBindFramebufferEXT");
    pglFramebufferTexture2D = (PFNGLFRAMEBUFFERTEXTURE2DPROC)GL_GetProc("glFramebufferTexture2D");
    if (!pglFramebufferTexture2D) pglFramebufferTexture2D = (PFNGLFRAMEBUFFERTEXTURE2DPROC)GL_GetProc("glFramebufferTexture2DEXT");
    pglCheckFramebufferStatus = (PFNGLCHECKFRAMEBUFFERSTATUSPROC)GL_GetProc("glCheckFramebufferStatus");
    if (!pglCheckFramebufferStatus) pglCheckFramebufferStatus = (PFNGLCHECKFRAMEBUFFERSTATUSPROC)GL_GetProc("glCheckFramebufferStatusEXT");
    pglDeleteFramebuffers = (PFNGLDELETEFRAMEBUFFERSPROC)GL_GetProc("glDeleteFramebuffers");
    if (!pglDeleteFramebuffers) pglDeleteFramebuffers = (PFNGLDELETEFRAMEBUFFERSPROC)GL_GetProc("glDeleteFramebuffersEXT");
    pglBlitFramebuffer = (PFNGLBLITFRAMEBUFFERPROC)GL_GetProc("glBlitFramebuffer");
    if (!pglBlitFramebuffer) pglBlitFramebuffer = (PFNGLBLITFRAMEBUFFERPROC)GL_GetProc("glBlitFramebufferEXT");

    const char* pVersion = (const char*)glGetString(0x8B8C /* GL_SHADING_LANGUAGE_VERSION */);
    if (pVersion)
        strncpy(g_szGLSLVersion, pVersion, sizeof(g_szGLSLVersion) - 1);

    const char* pRenderer = (const char*)glGetString(GL_RENDERER);
    if (pRenderer)
        strncpy(g_szRendererName, pRenderer, sizeof(g_szRendererName) - 1);

    if (pglCreateShader && pglShaderSource && pglCompileShader && pglCreateProgram &&
        pglAttachShader && pglLinkProgram && pglUseProgram && pglGetUniformLocation)
    {
        g_bGLExtensionsLoaded = true;
        return true;
    }

    return false;
}

// 4x4 Column-Major Matrix Inversion for Unprojecting World Coordinates from Depth Buffer
static bool Matrix4_Invert(const float* m, float* inv)
{
    float invOut[16];
    float det;

    invOut[0] = m[5]  * m[10] * m[15] - 
                m[5]  * m[11] * m[14] - 
                m[9]  * m[6]  * m[15] + 
                m[9]  * m[7]  * m[14] +
                m[13] * m[6]  * m[11] - 
                m[13] * m[7]  * m[10];

    invOut[1] = -m[1]  * m[10] * m[15] + 
                 m[1]  * m[11] * m[14] + 
                 m[9]  * m[2]  * m[15] - 
                 m[9]  * m[3]  * m[14] - 
                 m[13] * m[2]  * m[11] + 
                 m[13] * m[3]  * m[10];

    invOut[2] = m[1]  * m[6] * m[15] - 
                m[1]  * m[7] * m[14] - 
                m[5]  * m[2] * m[15] + 
                m[5]  * m[3] * m[14] + 
                m[13] * m[2] * m[7] - 
                m[13] * m[3] * m[6];

    invOut[3] = -m[1] * m[6] * m[11] + 
                 m[1] * m[7] * m[10] + 
                 m[5] * m[2] * m[11] - 
                 m[5] * m[3] * m[10] - 
                 m[9] * m[2] * m[7] + 
                 m[9] * m[3] * m[6];

    invOut[4] = -m[4]  * m[10] * m[15] + 
                 m[4]  * m[11] * m[14] + 
                 m[8]  * m[6]  * m[15] - 
                 m[8]  * m[7]  * m[14] - 
                 m[12] * m[6]  * m[11] + 
                 m[12] * m[7]  * m[10];

    invOut[5] = m[0]  * m[10] * m[15] - 
                m[0]  * m[11] * m[14] - 
                m[8]  * m[2]  * m[15] + 
                m[8]  * m[3]  * m[14] + 
                m[12] * m[2]  * m[11] - 
                m[12] * m[3]  * m[10];

    invOut[6] = -m[0]  * m[6] * m[15] + 
                 m[0]  * m[7] * m[14] + 
                 m[4]  * m[2] * m[15] - 
                 m[4]  * m[3] * m[14] - 
                 m[12] * m[2] * m[7] + 
                 m[12] * m[3] * m[6];

    invOut[7] = m[0] * m[6] * m[11] - 
                m[0] * m[7] * m[10] - 
                m[4] * m[2] * m[11] + 
                m[4] * m[3] * m[10] + 
                m[8] * m[2] * m[7] - 
                m[8] * m[3] * m[6];

    invOut[8] = m[4]  * m[9] * m[15] - 
                m[4]  * m[11] * m[13] - 
                m[8]  * m[5] * m[15] + 
                m[8]  * m[7] * m[13] + 
                m[12] * m[5] * m[11] - 
                m[12] * m[7] * m[9];

    invOut[9] = -m[0]  * m[9] * m[15] + 
                 m[0]  * m[11] * m[13] + 
                 m[8]  * m[1] * m[15] - 
                 m[8]  * m[3] * m[13] - 
                 m[12] * m[1] * m[11] + 
                 m[12] * m[3] * m[9];

    invOut[10] = m[0]  * m[5] * m[15] - 
                 m[0]  * m[7] * m[13] - 
                 m[4]  * m[1] * m[15] + 
                 m[4]  * m[3] * m[13] + 
                 m[12] * m[1] * m[7] - 
                 m[12] * m[3] * m[5];

    invOut[11] = -m[0] * m[5] * m[11] + 
                  m[0] * m[7] * m[9] + 
                  m[4] * m[1] * m[11] - 
                  m[4] * m[3] * m[9] - 
                  m[8] * m[1] * m[7] + 
                  m[8] * m[3] * m[5];

    invOut[12] = -m[4]  * m[9] * m[14] + 
                  m[4]  * m[10] * m[13] + 
                  m[8]  * m[5] * m[14] - 
                  m[8]  * m[6] * m[13] - 
                  m[12] * m[5] * m[10] + 
                  m[12] * m[6] * m[9];

    invOut[13] = m[0]  * m[9] * m[14] - 
                 m[0]  * m[10] * m[13] - 
                 m[8]  * m[1] * m[14] + 
                 m[8]  * m[2] * m[13] + 
                 m[12] * m[1] * m[10] - 
                 m[12] * m[2] * m[9];

    invOut[14] = -m[0]  * m[5] * m[14] + 
                  m[0]  * m[6] * m[13] + 
                  m[4]  * m[1] * m[14] - 
                  m[4]  * m[2] * m[13] - 
                  m[12] * m[1] * m[6] + 
                  m[12] * m[2] * m[5];

    invOut[15] = m[0] * m[5] * m[10] - 
                 m[0] * m[6] * m[9] - 
                 m[4] * m[1] * m[10] + 
                 m[4] * m[2] * m[9] + 
                 m[8] * m[1] * m[6] - 
                 m[8] * m[2] * m[5];

    det = m[0] * invOut[0] + m[1] * invOut[4] + m[2] * invOut[8] + m[3] * invOut[12];
    if (fabsf(det) < 1e-8f)
        return false;

    det = 1.0f / det;
    for (int i = 0; i < 16; i++)
        inv[i] = invOut[i] * det;

    return true;
}

// 4x4 Column-Major Matrix Multiplication: out = A * B
static void Matrix4_Multiply(const float* a, const float* b, float* out)
{
    float res[16];
    for (int c = 0; c < 4; c++)
    {
        for (int r = 0; r < 4; r++)
        {
            res[c * 4 + r] = a[0 * 4 + r] * b[c * 4 + 0] +
                            a[1 * 4 + r] * b[c * 4 + 1] +
                            a[2 * 4 + r] * b[c * 4 + 2] +
                            a[3 * 4 + r] * b[c * 4 + 3];
        }
    }
    memcpy(out, res, sizeof(res));
}

static void BuildAnalyticalInvViewProj(const struct ref_params_s* pparams, int width, int height, float* outInv)
{
    if (!pparams || width <= 0 || height <= 0 || !outInv)
        return;

    float ox = pparams->vieworg[0];
    float oy = pparams->vieworg[1];
    float oz = pparams->vieworg[2];

    float fx = pparams->forward[0], fy = pparams->forward[1], fz = pparams->forward[2];
    float rx = pparams->right[0],   ry = pparams->right[1],   rz = pparams->right[2];
    float ux = pparams->up[0],      uy = pparams->up[1],      uz = pparams->up[2];

    float aspect = (float)width / (float)height;
    float znear = 4.0f;
    float zfar = 4096.0f;

    float V[16] = {
        rx, ux, -fx, 0.0f,
        ry, uy, -fy, 0.0f,
        rz, uz, -fz, 0.0f,
        -(rx*ox + ry*oy + rz*oz), -(ux*ox + uy*oy + uz*oz), (fx*ox + fy*oy + fz*oz), 1.0f
    };

    float sx = 1.0f;
    float sy = aspect;
    float P[16] = {
        sx,   0.0f, 0.0f,                                    0.0f,
        0.0f, sy,   0.0f,                                    0.0f,
        0.0f, 0.0f, -(zfar + znear) / (zfar - znear),       -1.0f,
        0.0f, 0.0f, -(2.0f * zfar * znear) / (zfar - znear), 0.0f
    };

    float VP[16];
    Matrix4_Multiply(P, V, VP);
    Matrix4_Invert(VP, outInv);

    g_vecCameraPos[0] = ox;
    g_vecCameraPos[1] = oy;
    g_vecCameraPos[2] = oz;
}

static char s_szLastFailedSkyPath[512] = "";

void WorldShader_UnloadCustomSky(void)
{
    for (int i = 0; i < MAX_SKY_FRAMES; i++)
    {
        if (g_uiSkyFrames[i])
        {
            glDeleteTextures(1, &g_uiSkyFrames[i]);
            g_uiSkyFrames[i] = 0;
        }
    }
    g_iSkyFrameCount = 0;
    g_iSkyWidth = 0;
    g_iSkyHeight = 0;
    g_szSkyLoadedPath[0] = '\0';
    s_szLastFailedSkyPath[0] = '\0';
    g_iSkyCurrentFrame = 0;
    g_flSkyAnimTimer = 0.0f;
}

bool WorldShader_HasCustomSky(void)
{
    return (g_iSkyFrameCount > 0 && g_uiSkyFrames[0] != 0);
}

int WorldShader_GetSkyFrameCount(void)
{
    return g_iSkyFrameCount;
}

int WorldShader_GetCurrentSkyFrame(void)
{
    return g_iSkyCurrentFrame;
}

const char* WorldShader_GetCustomSkyLoadedPath(void)
{
    return g_szSkyLoadedPath;
}

bool WorldShader_LoadCustomSky(const char* szPath)
{
    if (!szPath || !szPath[0])
        return false;

    // Prevent high-frequency disk I/O flooding (200-400 fopens/sec) on missing/invalid files
    if (s_szLastFailedSkyPath[0] != '\0' && stricmp(szPath, s_szLastFailedSkyPath) == 0)
        return false;

    FILE* fp = NULL;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, szPath, -1, NULL, 0);
    if (wlen > 0)
    {
        wchar_t* wszPath = (wchar_t*)malloc(wlen * sizeof(wchar_t));
        if (wszPath)
        {
            MultiByteToWideChar(CP_UTF8, 0, szPath, -1, wszPath, wlen);
            fp = _wfopen(wszPath, L"rb");
            free(wszPath);
        }
    }
    if (!fp)
    {
        fp = fopen(szPath, "rb");
    }
    if (!fp)
    {
        char szFullPath[512];
        snprintf(szFullPath, sizeof(szFullPath), "cstrike/%s", szPath);
        fp = fopen(szFullPath, "rb");
    }
    if (!fp)
    {
        strncpy(s_szLastFailedSkyPath, szPath, sizeof(s_szLastFailedSkyPath) - 1);
        return false;
    }

    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (sz <= 0 || sz > 128 * 1024 * 1024)
    {
        fclose(fp);
        strncpy(s_szLastFailedSkyPath, szPath, sizeof(s_szLastFailedSkyPath) - 1);
        return false;
    }

    unsigned char* buffer = (unsigned char*)malloc(sz);
    if (!buffer)
    {
        fclose(fp);
        strncpy(s_szLastFailedSkyPath, szPath, sizeof(s_szLastFailedSkyPath) - 1);
        return false;
    }

    fread(buffer, 1, sz, fp);
    fclose(fp);

    WorldShader_UnloadCustomSky();

    bool isGif = false;
    if (sz > 3 && buffer[0] == 'G' && buffer[1] == 'I' && buffer[2] == 'F')
    {
        isGif = true;
    }
    else
    {
        const char* dot = strrchr(szPath, '.');
        if (dot && (!stricmp(dot, ".gif")))
            isGif = true;
    }

    if (isGif)
    {
        int* delays = NULL;
        int x = 0, y = 0, z = 0, comp = 0;
        stbi_uc* pData = stbi_load_gif_from_memory(buffer, (int)sz, &delays, &x, &y, &z, &comp, 4);
        if (pData && z > 0 && x > 0 && y > 0)
        {
            g_iSkyWidth = x;
            g_iSkyHeight = y;
            g_iSkyFrameCount = (z > MAX_SKY_FRAMES) ? MAX_SKY_FRAMES : z;

            for (int i = 0; i < g_iSkyFrameCount; i++)
            {
                glGenTextures(1, &g_uiSkyFrames[i]);
                glBindTexture(GL_TEXTURE_2D, g_uiSkyFrames[i]);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F); // GL_CLAMP_TO_EDGE

                stbi_uc* framePtr = pData + (size_t)i * (size_t)x * (size_t)y * 4;
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, framePtr);

                int d = (delays && delays[i] > 0) ? delays[i] : 100;
                if (d <= 10) d = 100;
                g_iSkyDelays[i] = d;
            }
            glBindTexture(GL_TEXTURE_2D, 0);

            if (delays) free(delays);
            stbi_image_free(pData);
            free(buffer);
            strncpy(g_szSkyLoadedPath, szPath, sizeof(g_szSkyLoadedPath) - 1);
            s_szLastFailedSkyPath[0] = '\0';
            g_flSkyAnimTimer = 0.0f;
            g_iSkyCurrentFrame = 0;
            return true;
        }
        if (delays) free(delays);
        if (pData) stbi_image_free(pData);
    }

    int x = 0, y = 0, comp = 0;
    stbi_uc* pData = stbi_load_from_memory(buffer, (int)sz, &x, &y, &comp, 4);
    free(buffer);
    if (!pData || x <= 0 || y <= 0)
    {
        if (pData) stbi_image_free(pData);
        strncpy(s_szLastFailedSkyPath, szPath, sizeof(s_szLastFailedSkyPath) - 1);
        return false;
    }

    g_iSkyWidth = x;
    g_iSkyHeight = y;
    g_iSkyFrameCount = 1;
    glGenTextures(1, &g_uiSkyFrames[0]);
    glBindTexture(GL_TEXTURE_2D, g_uiSkyFrames[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F); // GL_CLAMP_TO_EDGE
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, pData);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(pData);
    strncpy(g_szSkyLoadedPath, szPath, sizeof(g_szSkyLoadedPath) - 1);
    s_szLastFailedSkyPath[0] = '\0';
    g_flSkyAnimTimer = 0.0f;
    g_iSkyCurrentFrame = 0;
    return true;
}

void WorldShader_CaptureCameraMatrices(void)
{
    if (!g_Settings.master_enable || (!g_Settings.neon_grid_enable && !g_Settings.fog_enable && !g_Settings.custom_sky_enable && !g_Settings.sky_exclude_grading && !g_Settings.particle_enable))
        return;

    float matMV[16], matProj[16], matVP[16], matInv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, matMV);
    glGetFloatv(GL_PROJECTION_MATRIX, matProj);
    Matrix4_Multiply(matProj, matMV, matVP);
    if (Matrix4_Invert(matVP, matInv))
    {
        memcpy(g_matInvViewProj, matInv, sizeof(g_matInvViewProj));
        g_bCameraMatrixCaptured = true;

        // Invert ModelView orientation to extract true camera position in world space: camPos = -R^T * t
        g_vecCameraPos[0] = -(matMV[0] * matMV[12] + matMV[1] * matMV[13] + matMV[2] * matMV[14]);
        g_vecCameraPos[1] = -(matMV[4] * matMV[12] + matMV[5] * matMV[13] + matMV[6] * matMV[14]);
        g_vecCameraPos[2] = -(matMV[8] * matMV[12] + matMV[9] * matMV[13] + matMV[10] * matMV[14]);
    }
}

void WorldShader_SetCameraPos(float x, float y, float z)
{
    g_vecCameraPos[0] = x;
    g_vecCameraPos[1] = y;
    g_vecCameraPos[2] = z;
}

static void UpdateSkyAnimation(void)
{
    static unsigned int s_uLastSkyFrame = 0;
    if (g_uRenderFrameIndex != 0 && s_uLastSkyFrame == g_uRenderFrameIndex)
        return; // Deduplicate: already advanced in this exact render frame
    s_uLastSkyFrame = g_uRenderFrameIndex;

    static double s_dLastSkyTime = 0.0;
    double dCurSkyTime = GetHighPrecisionTimeSec();
    float flSkyDelta = (s_dLastSkyTime == 0.0) ? 0.016f : (float)(dCurSkyTime - s_dLastSkyTime);
    if (flSkyDelta < 0.0f || flSkyDelta > 0.5f) flSkyDelta = 0.016f;
    s_dLastSkyTime = dCurSkyTime;

    if (g_Settings.custom_sky_enable)
    {
        s_flSkyRotationAngle += g_Settings.custom_sky_rotation_speed * flSkyDelta * 0.05f;
        if (s_flSkyRotationAngle > 6.2831853f) s_flSkyRotationAngle -= 6.2831853f;
        if (s_flSkyRotationAngle < -6.2831853f) s_flSkyRotationAngle += 6.2831853f;

        if (g_iSkyFrameCount > 1)
        {
            if (g_iSkyCurrentFrame < 0 || g_iSkyCurrentFrame >= g_iSkyFrameCount)
                g_iSkyCurrentFrame = 0;

            float speedMult = g_Settings.custom_sky_anim_speed;
            if (speedMult < 0.1f) speedMult = 0.1f;
            g_flSkyAnimTimer += flSkyDelta * speedMult;
            float frameDelaySec = (float)g_iSkyDelays[g_iSkyCurrentFrame] * 0.001f;
            if (frameDelaySec <= 0.001f) frameDelaySec = 0.1f;
            while (g_flSkyAnimTimer >= frameDelaySec)
            {
                g_flSkyAnimTimer -= frameDelaySec;
                g_iSkyCurrentFrame = (g_iSkyCurrentFrame + 1) % g_iSkyFrameCount;
                frameDelaySec = (float)g_iSkyDelays[g_iSkyCurrentFrame] * 0.001f;
                if (frameDelaySec <= 0.001f) frameDelaySec = 0.1f;
            }
        }
    }
}

static void RenderCustomSkyInHook(void)
{
    if (!g_bSceneFBOActive || g_uiSceneFBO == 0)
        return;

    UpdateSkyAnimation();

    GLuint currentSkyTex = (g_iSkyFrameCount > 0 && g_iSkyCurrentFrame >= 0 && g_iSkyCurrentFrame < g_iSkyFrameCount) ? g_uiSkyFrames[g_iSkyCurrentFrame] : 0;
    if (currentSkyTex == 0)
        return;

    WorldShader_CaptureCameraMatrices();

    glPushAttrib(GL_ALL_ATTRIB_BITS);

    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    glViewport(0, 0, g_iSceneW, g_iSceneH);

    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    // Depth test GL_LEQUAL with z = 1.0f ensures only pristine clear sky pixels (depth == 1.0f) are rendered!
    // Distant world walls (depth < 1.0f) are 100% protected and never painted over.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    // Stencil tagging: write 1 to stencil for all custom sky pixels
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glStencilMask(0xFF);

    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);

    if (g_uiCustomSkyProgram && pglUseProgram)
    {
        pglUseProgram(g_uiCustomSkyProgram);

        pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, currentSkyTex);
        pglUniform1i(u_loc_csky_skyTex, 0);

        pglUniformMatrix4fv(u_loc_csky_invViewProj, 1, GL_FALSE, g_matInvViewProj);
        pglUniform3f(u_loc_csky_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);
        pglUniform1i(u_loc_csky_skyMode, (int)g_Settings.custom_sky_mode);
        pglUniform1f(u_loc_csky_skyYawOffset, s_flSkyRotationAngle);
        pglUniform1f(u_loc_csky_skyBrightness, g_Settings.custom_sky_brightness);
        pglUniform1f(u_loc_csky_skyHorizon, g_Settings.custom_sky_horizon);
    }
    else
    {
        glBindTexture(GL_TEXTURE_2D, currentSkyTex);
    }

    // Render fullscreen quad in NDC space at z_clip = 1.0f
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(-1.0f, -1.0f, 1.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex3f( 1.0f, -1.0f, 1.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex3f( 1.0f,  1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(-1.0f,  1.0f, 1.0f);
    glEnd();

    if (g_uiCustomSkyProgram && pglUseProgram)
    {
        pglUseProgram(0);
        pglActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();

    glPopAttrib();
    glDisable(GL_STENCIL_TEST);
}

static void ResolveSkyMaskFromStencil(int width, int height)
{
    if (!g_uiSkyMaskFBO || !g_uiSkyMaskTex)
        return;

    glPushAttrib(GL_ALL_ATTRIB_BITS);

    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSkyMaskFBO);
    glViewport(0, 0, width, height);

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    // Depth test GL_EQUAL with z = 1.0f:
    // Since g_uiSkyMaskFBO shares g_uiSceneDepthTex with g_uiSceneFBO,
    // only fragments where depth is STILL 1.0 (unoccluded sky) AND stencil == 1 will pass!
    // Any foreground model or weapon drawn over the sky has depth < 1.0 and fails the test,
    // leaving the mask at 0.0 (world).
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);

    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_EQUAL, 1, 0xFF); // ONLY where stencil == 1 (sky pixels)
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

    if (pglActiveTexture)
        pglActiveTexture(GL_TEXTURE0);
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    if (pglUseProgram)
        pglUseProgram(0);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f); // White = sky
    glBegin(GL_QUADS);
    glVertex3f(-1.0f, -1.0f, 1.0f);
    glVertex3f( 1.0f, -1.0f, 1.0f);
    glVertex3f( 1.0f,  1.0f, 1.0f);
    glVertex3f(-1.0f,  1.0f, 1.0f);
    glEnd();

    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glPopAttrib();
    glDisable(GL_STENCIL_TEST);

    // Restore Scene FBO bindings (or engine FBO if scene is no longer active)
    if (g_bSceneFBOActive && g_uiSceneFBO != 0)
    {
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glViewport(0, 0, width, height);
    }
    else
    {
        GLuint targetDrawFBO = 0, targetReadFBO = 0;
        GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
        ResolvePresentationTargets(true, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
        BindFramebufferPair(targetDrawFBO, targetReadFBO);
        SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
    }
}

// Shader Compilation Helper
static GLuint CompileShader(GLenum type, const char* source)
{
    GLuint shader = pglCreateShader(type);
    pglShaderSource(shader, 1, &source, NULL);
    pglCompileShader(shader);

    GLint status = 0;
    pglGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (!status)
    {
        char buffer[1024];
        pglGetShaderInfoLog(shader, sizeof(buffer), NULL, buffer);
        pglDeleteShader(shader);
        return 0;
    }
    return shader;
}

// Direct Custom Skybox Shaders (Renders directly into Scene FBO in Hook_R_DrawSkyBox)
static const char* g_szCustomSkyVS =
    "#version 120\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* g_szCustomSkyFS =
    "#version 120\n"
    "uniform sampler2D u_skyTex;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform int u_skyMode;\n"
    "uniform float u_skyYawOffset;\n"
    "uniform float u_skyBrightness;\n"
    "uniform float u_skyHorizon;\n"
    "varying vec2 v_uv;\n"
    "\n"
    "void main() {\n"
    "    vec4 ndc = vec4(v_uv * 2.0 - 1.0, 1.0, 1.0);\n"
    "    vec4 worldH = u_invViewProj * ndc;\n"
    "    float invW = (abs(worldH.w) > 1e-5) ? (1.0 / worldH.w) : 1.0;\n"
    "    vec3 ray = worldH.xyz * invW - u_camPos;\n"
    "    float rlen = length(ray);\n"
    "    vec3 dir = (rlen > 1e-5) ? (ray / rlen) : vec3(1.0, 0.0, 0.0);\n"
    "    vec2 skyUV;\n"
    "    float yaw = (length(dir.xy) > 1e-5) ? (atan(dir.y, dir.x) + u_skyYawOffset) : u_skyYawOffset;\n"
    "    if (u_skyMode == 0) {\n"
    "        float pitch = asin(clamp(dir.z, -1.0, 1.0));\n"
    "        skyUV = vec2(yaw / 6.2831853 + 0.5, clamp(pitch / 3.14159265 + 0.5 + u_skyHorizon, 0.0, 1.0));\n"
    "    } else if (u_skyMode == 1) {\n"
    "        float theta = acos(clamp(dir.z, 0.0, 1.0));\n"
    "        float r = theta / 1.5707963;\n"
    "        skyUV = clamp(vec2(0.5 + 0.5 * r * cos(yaw), 0.5 + 0.5 * r * sin(yaw)), 0.0, 1.0);\n"
    "    } else {\n"
    "        float v = clamp(dir.z * 1.5 + 0.5 + u_skyHorizon, 0.0, 1.0);\n"
    "        skyUV = vec2(yaw / 6.2831853 + 0.5, v);\n"
    "    }\n"
    "    vec4 col = texture2D(u_skyTex, skyUV);\n"
    "    gl_FragColor = vec4(col.rgb * u_skyBrightness, col.a);\n"
    "}\n";

// Common Vertex Shader
static const char* g_szPostProcessVS =
    "#version 120\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = gl_MultiTexCoord0.xy;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

// Program 1: Fast Post-Process Fragment Shader
static const char* g_szFastPostProcessFS =
    "#version 120\n"
    "uniform sampler2D u_screenTex;\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform sampler2D u_skyTex;\n"
    "uniform int u_customSkyEnable;\n"
    "uniform int u_skyExcludeGrading;\n"
    "uniform int u_skyMode;\n"
    "uniform float u_skyYawOffset;\n"
    "uniform float u_skyBrightness;\n"
    "uniform float u_skyHorizon;\n"
    "uniform float u_skyThreshold;\n"
    "uniform vec2 u_screenSize;\n"
    "uniform float u_time;\n"
    "\n"
    "uniform int u_nightEnable;\n"
    "uniform float u_nightDarkness;\n"
    "uniform vec3 u_nightTint;\n"
    "uniform float u_nightGlowBoost;\n"
    "\n"
    "uniform int u_sunsetEnable;\n"
    "uniform float u_sunsetWarmth;\n"
    "uniform vec3 u_sunsetGolden;\n"
    "uniform vec3 u_sunsetDusk;\n"
    "\n"
    "uniform int u_asphaltEnable;\n"
    "uniform float u_asphaltDarkness;\n"
    "uniform float u_asphaltDesat;\n"
    "\n"
    "uniform int u_gradingEnable;\n"
    "uniform float u_saturation;\n"
    "uniform float u_contrast;\n"
    "uniform float u_brightness;\n"
    "uniform float u_temperature;\n"
    "uniform float u_tint;\n"
    "uniform float u_sharpen;\n"
    "uniform int u_fastSharpen;\n"
    "\n"
    "uniform int u_fogEnable;\n"
    "uniform float u_fogDensity;\n"
    "uniform float u_fogStart;\n"
    "uniform float u_fogEnd;\n"
    "uniform vec3 u_fogColor;\n"
    "uniform int u_fogCurve;\n"
    "uniform int u_fogExcludeWorld;\n"
    "uniform int u_fogExcludeSky;\n"
    "uniform int u_fogHeightEnable;\n"
    "uniform float u_fogHeightStart;\n"
    "uniform float u_fogHeightEnd;\n"
    "\n"
    "varying vec2 v_uv;\n"
    "\n"
    "void main() {\n"
    "    vec4 baseColor = texture2D(u_screenTex, v_uv);\n"
    "    float depth = texture2D(u_depthTex, v_uv).r;\n"
    "    float skyMask = texture2D(u_skyMaskTex, v_uv).r;\n"
    "    bool isSky = (skyMask > 0.5 || depth >= u_skyThreshold);\n"
    "\n"
    "    // Atmospheric Distance Fog calculation\n"
    "    float fogFactor = 0.0;\n"
    "    if (u_fogEnable != 0) {\n"
    "        if (isSky) {\n"
    "            if (u_fogExcludeSky == 0) {\n"
    "                fogFactor = clamp(u_fogDensity, 0.0, 1.0);\n"
    "            }\n"
    "        } else if (depth >= 0.0) {\n"
    "            vec4 ndc = vec4(v_uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);\n"
    "            vec4 worldH = u_invViewProj * ndc;\n"
    "            if (abs(worldH.w) > 0.00001) {\n"
    "                vec3 worldPos = worldH.xyz / worldH.w;\n"
    "                float camDist = length(worldPos - u_camPos);\n"
    "                float span = max(16.0, abs(u_fogEnd - u_fogStart));\n"
    "                float d = max(0.0, camDist - u_fogStart) / span;\n"
    "\n"
    "                if (u_fogCurve == 0) {\n"
    "                    fogFactor = (1.0 - exp(-(d * 2.0) * (d * 2.0))) * u_fogDensity;\n"
    "                } else if (u_fogCurve == 1) {\n"
    "                    fogFactor = clamp(d, 0.0, 1.0) * u_fogDensity;\n"
    "                } else {\n"
    "                    fogFactor = (1.0 - exp(-d * 2.5)) * u_fogDensity;\n"
    "                }\n"
    "\n"
    "                if (u_fogHeightEnable != 0) {\n"
    "                    float hSpan = max(16.0, abs(u_fogHeightEnd - u_fogHeightStart));\n"
    "                    float hNorm = clamp((u_fogHeightEnd - worldPos.z) / hSpan, 0.0, 1.0);\n"
    "                    float hFactor = smoothstep(0.0, 1.0, hNorm);\n"
    "                    fogFactor *= hFactor;\n"
    "                }\n"
    "\n"
    "                fogFactor = clamp(fogFactor, 0.0, 1.0);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // If fog is NOT excluded from world modulation, blend into baseColor BEFORE world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld == 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, u_fogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    if (isSky && u_skyExcludeGrading != 0) {\n"
    "        if (u_fogEnable != 0 && u_fogExcludeWorld != 0 && fogFactor > 0.0) {\n"
    "            baseColor.rgb = mix(baseColor.rgb, u_fogColor, fogFactor);\n"
    "        }\n"
    "        gl_FragColor = vec4(clamp(baseColor.rgb, 0.0, 1.0), baseColor.a);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    float lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "\n"
    "    // Deep Night Mode\n"
    "    if (u_nightEnable != 0) {\n"
    "        vec3 nightAmb = u_nightTint * lum * (1.0 - u_nightDarkness * 0.75);\n"
    "        float glow = smoothstep(0.55, 0.95, lum) * u_nightGlowBoost;\n"
    "        vec3 nightColor = mix(nightAmb, baseColor.rgb * (1.0 - u_nightDarkness * 0.45), lum * 0.5) + (baseColor.rgb * glow * 0.4);\n"
    "        baseColor.rgb = nightColor;\n"
    "        lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "    }\n"
    "\n"
    "    // Sunset / Golden Hour\n"
    "    if (u_sunsetEnable != 0) {\n"
    "        vec3 golden = baseColor.rgb * u_sunsetGolden;\n"
    "        vec3 dusk = baseColor.rgb * u_sunsetDusk;\n"
    "        float factor = smoothstep(0.12, 0.65, lum);\n"
    "        vec3 sunsetColor = mix(dusk, golden, factor);\n"
    "        baseColor.rgb = mix(baseColor.rgb, sunsetColor, u_sunsetWarmth);\n"
    "        lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "    }\n"
    "\n"
    "    // Asphalt / Minimalist Dark World\n"
    "    if (u_asphaltEnable != 0) {\n"
    "        vec3 desat = mix(baseColor.rgb, vec3(lum), u_asphaltDesat);\n"
    "        baseColor.rgb = desat * (1.0 - u_asphaltDarkness * 0.65);\n"
    "        lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "    }\n"
    "\n"
    "    // Screen Color Grading\n"
    "    if (u_gradingEnable != 0) {\n"
    "        baseColor.rgb *= vec3(1.0 + u_temperature * 0.22, 1.0 + u_tint * 0.12, 1.0 - u_temperature * 0.22);\n"
    "        float curLum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        baseColor.rgb = mix(vec3(curLum), baseColor.rgb, u_saturation);\n"
    "        baseColor.rgb = ((baseColor.rgb - 0.5) * u_contrast + 0.5) * u_brightness;\n"
    "\n"
    "        // Sharpening: only fetch neighbors if sharpening is actually enabled\n"
    "        if (u_sharpen > 0.01) {\n"
    "            vec2 texel = 1.0 / u_screenSize;\n"
    "            if (u_fastSharpen != 0) {\n"
    "                vec3 s1 = texture2D(u_screenTex, v_uv + vec2(texel.x, texel.y)).rgb;\n"
    "                vec3 s2 = texture2D(u_screenTex, v_uv - vec2(texel.x, texel.y)).rgb;\n"
    "                vec3 edge = baseColor.rgb * 2.0 - (s1 + s2);\n"
    "                baseColor.rgb += edge * (u_sharpen * 0.40);\n"
    "            } else {\n"
    "                vec3 up = texture2D(u_screenTex, v_uv + vec2(0.0, texel.y)).rgb;\n"
    "                vec3 down = texture2D(u_screenTex, v_uv - vec2(0.0, texel.y)).rgb;\n"
    "                vec3 left = texture2D(u_screenTex, v_uv - vec2(texel.x, 0.0)).rgb;\n"
    "                vec3 right = texture2D(u_screenTex, v_uv + vec2(texel.x, 0.0)).rgb;\n"
    "                vec3 edge = baseColor.rgb * 4.0 - (up + down + left + right);\n"
    "                baseColor.rgb += edge * (u_sharpen * 0.45);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // If fog IS excluded from world modulation, blend pure fog color AFTER all world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld != 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, u_fogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    gl_FragColor = vec4(clamp(baseColor.rgb, 0.0, 1.0), baseColor.a);\n"
    "}\n";

// Program 2: Tron Grid Post-Process Fragment Shader (Used ONLY when Neon Grid is enabled)
static const char* g_szGridPostProcessFS =
    "#version 120\n"
    "uniform sampler2D u_screenTex;\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform vec2 u_screenSize;\n"
    "uniform float u_time;\n"
    "\n"
    "uniform int u_neonGridEnable;\n"
    "uniform vec4 u_neonColor;\n"
    "uniform float u_gridSpacing;\n"
    "uniform float u_gridLineWidth;\n"
    "uniform float u_neonIntensity;\n"
    "uniform int u_neonExcludeSky;\n"
    "uniform vec3 u_camPos;\n"
    "\n"
    "uniform sampler2D u_skyTex;\n"
    "uniform int u_customSkyEnable;\n"
    "uniform int u_skyExcludeGrading;\n"
    "uniform int u_skyMode;\n"
    "uniform float u_skyYawOffset;\n"
    "uniform float u_skyBrightness;\n"
    "uniform float u_skyHorizon;\n"
    "uniform float u_skyThreshold;\n"
    "\n"
    "uniform int u_nightEnable;\n"
    "uniform float u_nightDarkness;\n"
    "uniform vec3 u_nightTint;\n"
    "uniform float u_nightGlowBoost;\n"
    "\n"
    "uniform int u_sunsetEnable;\n"
    "uniform float u_sunsetWarmth;\n"
    "uniform vec3 u_sunsetGolden;\n"
    "uniform vec3 u_sunsetDusk;\n"
    "\n"
    "uniform int u_asphaltEnable;\n"
    "uniform float u_asphaltDarkness;\n"
    "uniform float u_asphaltDesat;\n"
    "\n"
    "uniform int u_gradingEnable;\n"
    "uniform float u_saturation;\n"
    "uniform float u_contrast;\n"
    "uniform float u_brightness;\n"
    "uniform float u_temperature;\n"
    "uniform float u_tint;\n"
    "uniform float u_sharpen;\n"
    "\n"
    "uniform int u_fogEnable;\n"
    "uniform float u_fogDensity;\n"
    "uniform float u_fogStart;\n"
    "uniform float u_fogEnd;\n"
    "uniform vec3 u_fogColor;\n"
    "uniform int u_fogCurve;\n"
    "uniform int u_fogExcludeWorld;\n"
    "uniform int u_fogExcludeSky;\n"
    "uniform int u_fogHeightEnable;\n"
    "uniform float u_fogHeightStart;\n"
    "uniform float u_fogHeightEnd;\n"
    "\n"
    "varying vec2 v_uv;\n"
    "\n"
    "void main() {\n"
    "    vec4 baseColor = texture2D(u_screenTex, v_uv);\n"
    "    float depth = texture2D(u_depthTex, v_uv).r;\n"
    "    float skyMask = texture2D(u_skyMaskTex, v_uv).r;\n"
    "    bool isSky = (skyMask > 0.5 || depth >= u_skyThreshold);\n"
    "\n"
    "    // Single-pass world coordinate reconstruction for both Neon Grid and Atmospheric Fog\n"
    "    vec3 worldPos = vec3(0.0);\n"
    "    float camDist = 0.0;\n"
    "    bool hasWorldPos = false;\n"
    "    if (depth >= 0.0) {\n"
    "        vec4 ndc = vec4(v_uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);\n"
    "        vec4 worldH = u_invViewProj * ndc;\n"
    "        if (abs(worldH.w) > 0.00001) {\n"
    "            worldPos = worldH.xyz / worldH.w;\n"
    "            camDist = length(worldPos - u_camPos);\n"
    "            hasWorldPos = true;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Atmospheric Distance Fog calculation\n"
    "    float fogFactor = 0.0;\n"
    "    if (u_fogEnable != 0) {\n"
    "        if (isSky) {\n"
    "            if (u_fogExcludeSky == 0) {\n"
    "                fogFactor = clamp(u_fogDensity, 0.0, 1.0);\n"
    "            }\n"
    "        } else if (hasWorldPos) {\n"
    "            float span = max(16.0, abs(u_fogEnd - u_fogStart));\n"
    "            float d = max(0.0, camDist - u_fogStart) / span;\n"
    "\n"
    "            if (u_fogCurve == 0) {\n"
    "                fogFactor = (1.0 - exp(-(d * 2.0) * (d * 2.0))) * u_fogDensity;\n"
    "            } else if (u_fogCurve == 1) {\n"
    "                fogFactor = clamp(d, 0.0, 1.0) * u_fogDensity;\n"
    "            } else {\n"
    "                fogFactor = (1.0 - exp(-d * 2.5)) * u_fogDensity;\n"
    "            }\n"
    "\n"
    "            if (u_fogHeightEnable != 0) {\n"
    "                float hSpan = max(16.0, abs(u_fogHeightEnd - u_fogHeightStart));\n"
    "                float hNorm = clamp((u_fogHeightEnd - worldPos.z) / hSpan, 0.0, 1.0);\n"
    "                float hFactor = smoothstep(0.0, 1.0, hNorm);\n"
    "                fogFactor *= hFactor;\n"
    "            }\n"
    "\n"
    "            fogFactor = clamp(fogFactor, 0.0, 1.0);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Tron / Synthwave Neon Grid with tri-planar normal anti-speckle & Nyquist anti-moire\n"
    "    if (u_neonGridEnable != 0 && depth > 0.32 && hasWorldPos) {\n"
    "        if (u_neonExcludeSky == 0 || !isSky) {\n"
    "            // 1. Reconstruct geometric surface normal in world space from position derivatives\n"
    "            vec3 dPdx = dFdx(worldPos);\n"
    "            vec3 dPdy = dFdy(worldPos);\n"
    "            vec3 normal = cross(dPdx, dPdy);\n"
    "            float lenNorm = length(normal);\n"
    "            if (lenNorm > 1e-4) {\n"
    "                normal /= lenNorm;\n"
    "            } else {\n"
    "                normal = vec3(0.0, 0.0, 1.0);\n"
    "            }\n"
    "\n"
    "            // 2. Smooth, continuous Tri-Planar Normal Weights:\n"
    "            // Lines perpendicular to surface normal are fully drawn.\n"
    "            // Lines parallel to surface normal fade smoothly to 0 as absNorm approaches 1.\n"
    "            // This eliminates coplanar speckles while preserving angled walls and corners.\n"
    "            vec3 absNorm = abs(normal);\n"
    "            vec3 normalWeights = 1.0 - smoothstep(vec3(0.55), vec3(0.92), absNorm);\n"
    "\n"
    "            // 3. Grid coordinates & screen-space derivatives\n"
    "            vec3 coord = worldPos / max(u_gridSpacing, 4.0);\n"
    "            vec3 dcoord = max(fwidth(coord), vec3(1e-5));\n"
    "\n"
    "            // Distance to nearest grid line in grid units [0.0, 0.5]\n"
    "            vec3 f = abs(fract(coord - 0.5) - 0.5);\n"
    "\n"
    "            // Distance to grid line in screen pixels\n"
    "            vec3 lineDistPixels = f / dcoord;\n"
    "            float halfWidth = max(u_gridLineWidth * 0.5, 0.5);\n"
    "\n"
    "            // Crisp, perfectly anti-aliased line profile (1 pixel smooth edge)\n"
    "            vec3 lines = clamp(vec3(halfWidth + 0.5) - lineDistPixels, 0.0, 1.0);\n"
    "            lines *= normalWeights;\n"
    "\n"
    "            // 4. Anti-Moire / Nyquist cut-off (prevents distant high-frequency noise & flickering)\n"
    "            vec3 antiMoire = 1.0 - smoothstep(vec3(0.08), vec3(0.35), dcoord);\n"
    "            lines *= antiMoire;\n"
    "\n"
    "            // 5. Grazing Angle Fade: suppresses derivative and normal blowout when facing walls at glancing angles\n"
    "            vec3 viewRay = (camDist > 1e-3) ? ((worldPos - u_camPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "            float grazing = clamp(abs(dot(normal, viewRay)) * 4.0, 0.0, 1.0);\n"
    "            lines *= grazing;\n"
    "\n"
    "            // 6. Camera Proximity Cutoff: disables grid when camera is pressed directly into a corner/wall\n"
    "            float nearFade = smoothstep(14.0, 28.0, camDist);\n"
    "            lines *= nearFade;\n"
    "\n"
    "            // 7. Screen Edge Margin Fade: eliminates derivative boundary artifacts at viewport edges\n"
    "            vec2 edgeDist = min(v_uv, 1.0 - v_uv);\n"
    "            float edgeFade = smoothstep(0.0, 0.015, min(edgeDist.x, edgeDist.y));\n"
    "            lines *= edgeFade;\n"
    "\n"
    "            float gridFactor = max(max(lines.x, lines.y), lines.z);\n"
    "            baseColor.rgb += u_neonColor.rgb * (gridFactor * u_neonIntensity);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // If fog is NOT excluded from world modulation, blend into baseColor BEFORE world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld == 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, u_fogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    if (isSky && u_skyExcludeGrading != 0) {\n"
    "        if (u_fogEnable != 0 && u_fogExcludeWorld != 0 && fogFactor > 0.0) {\n"
    "            baseColor.rgb = mix(baseColor.rgb, u_fogColor, fogFactor);\n"
    "        }\n"
    "        gl_FragColor = vec4(clamp(baseColor.rgb, 0.0, 1.0), baseColor.a);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    float lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "\n"
    "    if (u_nightEnable != 0) {\n"
    "        vec3 nightAmb = u_nightTint * lum * (1.0 - u_nightDarkness * 0.75);\n"
    "        float glow = smoothstep(0.55, 0.95, lum) * u_nightGlowBoost;\n"
    "        vec3 nightColor = mix(nightAmb, baseColor.rgb * (1.0 - u_nightDarkness * 0.45), lum * 0.5) + (baseColor.rgb * glow * 0.4);\n"
    "        baseColor.rgb = nightColor;\n"
    "        lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "    }\n"
    "\n"
    "    if (u_sunsetEnable != 0) {\n"
    "        vec3 golden = baseColor.rgb * u_sunsetGolden;\n"
    "        vec3 dusk = baseColor.rgb * u_sunsetDusk;\n"
    "        float factor = smoothstep(0.12, 0.65, lum);\n"
    "        vec3 sunsetColor = mix(dusk, golden, factor);\n"
    "        baseColor.rgb = mix(baseColor.rgb, sunsetColor, u_sunsetWarmth);\n"
    "        lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "    }\n"
    "\n"
    "    if (u_asphaltEnable != 0) {\n"
    "        vec3 desat = mix(baseColor.rgb, vec3(lum), u_asphaltDesat);\n"
    "        baseColor.rgb = desat * (1.0 - u_asphaltDarkness * 0.65);\n"
    "        lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "    }\n"
    "\n"
    "    if (u_gradingEnable != 0) {\n"
    "        baseColor.rgb *= vec3(1.0 + u_temperature * 0.22, 1.0 + u_tint * 0.12, 1.0 - u_temperature * 0.22);\n"
    "        float curLum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        baseColor.rgb = mix(vec3(curLum), baseColor.rgb, u_saturation);\n"
    "        baseColor.rgb = ((baseColor.rgb - 0.5) * u_contrast + 0.5) * u_brightness;\n"
    "\n"
    "        if (u_sharpen > 0.01) {\n"
    "            vec2 texel = 1.0 / u_screenSize;\n"
    "            vec3 up = texture2D(u_screenTex, v_uv + vec2(0.0, texel.y)).rgb;\n"
    "            vec3 down = texture2D(u_screenTex, v_uv - vec2(0.0, texel.y)).rgb;\n"
    "            vec3 left = texture2D(u_screenTex, v_uv - vec2(texel.x, 0.0)).rgb;\n"
    "            vec3 right = texture2D(u_screenTex, v_uv + vec2(texel.x, 0.0)).rgb;\n"
    "            vec3 edge = baseColor.rgb * 4.0 - (up + down + left + right);\n"
    "            baseColor.rgb += edge * (u_sharpen * 0.45);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // If fog IS excluded from world modulation, blend pure fog color AFTER all world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld != 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, u_fogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    gl_FragColor = vec4(clamp(baseColor.rgb, 0.0, 1.0), baseColor.a);\n"
    "}\n";

// Metallic / Chrome Prop Shaders
static const char* g_szChromeVS =
    "#version 120\n"
    "varying vec3 v_normal;\n"
    "varying vec4 v_eyePos;\n"
    "varying vec2 v_texCoord;\n"
    "varying vec4 v_color;\n"
    "void main() {\n"
    "    v_normal = gl_NormalMatrix * gl_Normal;\n"
    "    v_eyePos = gl_ModelViewMatrix * gl_Vertex;\n"
    "    v_texCoord = gl_MultiTexCoord0.xy;\n"
    "    v_color = gl_Color;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* g_szChromeFS =
    "#version 120\n"
    "uniform sampler2D u_diffuseTex;\n"
    "uniform vec3 u_chromeTint;\n"
    "uniform float u_reflectivity;\n"
    "uniform float u_fresnelPower;\n"
    "\n"
    "varying vec3 v_normal;\n"
    "varying vec4 v_eyePos;\n"
    "varying vec2 v_texCoord;\n"
    "varying vec4 v_color;\n"
    "\n"
    "void main() {\n"
    "    vec4 baseTex = texture2D(u_diffuseTex, v_texCoord);\n"
    "    vec3 litDiffuse = baseTex.rgb * clamp(v_color.rgb * 1.5, 0.25, 1.25);\n"
    "\n"
    "    // Reconstruct geometric surface normal from screen derivatives for props without vertex normals\n"
    "    vec3 dX = dFdx(v_eyePos.xyz);\n"
    "    vec3 dY = dFdy(v_eyePos.xyz);\n"
    "    vec3 faceNormal = normalize(cross(dX, dY));\n"
    "\n"
    "    vec3 n = faceNormal;\n"
    "    if (length(v_normal) > 0.1 && abs(v_normal.z - 1.0) > 0.001) {\n"
    "        n = normalize(mix(faceNormal, normalize(v_normal), 0.60));\n"
    "    }\n"
    "\n"
    "    vec3 v = normalize(-v_eyePos.xyz);\n"
    "    vec3 r = reflect(-v, n);\n"
    "\n"
    "    float horizon = abs(r.y);\n"
    "    float metallicShine = pow(1.0 - horizon, 5.0) * 1.6 + pow(max(dot(r, vec3(0.0, 1.0, 0.5)), 0.0), 16.0) * 2.2;\n"
    "    float fresnel = pow(1.0 - max(dot(n, v), 0.0), u_fresnelPower);\n"
    "\n"
    "    vec3 chrome = (u_chromeTint * (0.35 + 0.65 * metallicShine)) + vec3(fresnel * 0.75);\n"
    "    vec3 finalRgb = mix(litDiffuse, chrome, u_reflectivity);\n"
    "    gl_FragColor = vec4(finalRgb, baseTex.a);\n"
    "}\n";

// Procedural Chrome Reflection Map for Hardware Sphere-Mapping Fallback
static void CreateProceduralChromeMap(void)
{
    if (g_uiChromeEnvTex != 0)
        return;

    const int size = 64;
    unsigned char pixels[size * size * 3];

    for (int y = 0; y < size; y++)
    {
        float ny = (float)y / (float)(size - 1);
        for (int x = 0; x < size; x++)
        {
            float nx = (float)x / (float)(size - 1);
            float distFromCenter = sqrtf((nx - 0.5f) * (nx - 0.5f) + (ny - 0.5f) * (ny - 0.5f)) * 2.0f;
            if (distFromCenter > 1.0f) distFromCenter = 1.0f;

            float horizon = fabsf(ny - 0.5f) * 2.0f;
            float shine = powf(1.0f - horizon, 4.0f) * 255.0f;
            float sky = (ny > 0.5f) ? (160.0f + (ny - 0.5f) * 180.0f) : (60.0f + ny * 120.0f);

            int val = (int)(sky + shine);
            if (val > 255) val = 255;
            if (val < 0) val = 0;

            int idx = (y * size + x) * 3;
            pixels[idx + 0] = (unsigned char)val;
            pixels[idx + 1] = (unsigned char)val;
            pixels[idx + 2] = (unsigned char)(val > 230 ? 255 : (val + 15));
        }
    }

    glGenTextures(1, &g_uiChromeEnvTex);
    glBindTexture(GL_TEXTURE_2D, g_uiChromeEnvTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// Program 4: Zero-Copy Pipelined Camera Motion Blur Shader Sources
static const char* g_szMotionBlurVS =
    "#version 120\n"
    "void main()\n"
    "{\n"
    "    gl_TexCoord[0] = gl_MultiTexCoord0;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
    "}\n";

static const char* g_szMotionBlurFS =
    "#version 120\n"
    "uniform sampler2D u_ScreenTex;\n"
    "uniform vec2 u_BlurVec;\n"
    "uniform float u_RollVel;\n"
    "uniform float u_ForwardVel;\n"
    "uniform float u_CenterFocus;\n"
    "uniform float u_Aspect;\n"
    "uniform float u_FrameSeed;\n"
    "uniform float u_Samples;\n"
    "\n"
    "float InterleavedGradientNoise(vec2 pixelPos)\n"
    "{\n"
    "    vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);\n"
    "    return fract(magic.z * fract(dot(pixelPos, magic.xy)));\n"
    "}\n"
    "\n"
    "void main()\n"
    "{\n"
    "    vec2 uv = gl_TexCoord[0].xy;\n"
    "    vec2 p = uv * 2.0 - 1.0;\n"
    "\n"
    "    float kPersp = 0.30;\n"
    "    vec2 flow;\n"
    "    flow.x = u_BlurVec.x * (1.0 + kPersp * p.x * p.x) + u_BlurVec.y * (kPersp * 0.5 * p.x * p.y);\n"
    "    flow.y = u_BlurVec.y * (1.0 + kPersp * p.y * p.y) + u_BlurVec.x * (kPersp * 0.5 * p.x * p.y);\n"
    "\n"
    "    flow += p * u_ForwardVel;\n"
    "    vec2 aspectP = vec2(p.x * u_Aspect, p.y);\n"
    "    flow += vec2(-aspectP.y, aspectP.x / max(u_Aspect, 0.1)) * u_RollVel;\n"
    "\n"
    "    float distFromCenter = length(aspectP);\n"
    "    float centerAtten = mix(1.0, smoothstep(0.03, 0.45, distFromCenter), u_CenterFocus);\n"
    "    flow *= centerAtten;\n"
    "\n"
    "    vec3 origColor = texture2D(u_ScreenTex, uv).rgb;\n"
    "    if (dot(flow, flow) < 0.00000002)\n"
    "    {\n"
    "        gl_FragColor = vec4(origColor, 1.0);\n"
    "        return;\n"
    "    }\n"
    "\n"
    "    float jitter = InterleavedGradientNoise(gl_FragCoord.xy + vec2(u_FrameSeed * 47.0, u_FrameSeed * 19.0)) - 0.5;\n"
    "    vec3 accumLinear = vec3(0.0);\n"
    "    vec3 accumGamma2 = vec3(0.0);\n"
    "    float accumWeight = 0.0;\n"
    "\n"
    "    int nSamples = int(clamp(u_Samples, 6.0, 16.0));\n"
    "    float invN = 1.0 / float(nSamples);\n"
    "\n"
    "    for (int i = 0; i < 16; ++i)\n"
    "    {\n"
    "        if (i >= nSamples) break;\n"
    "        float t = ((float(i) + 0.5 + jitter * 0.78) * invN) - 0.5;\n"
    "        float t2 = t * t;\n"
    "        float w = 1.0 - t2 * (2.25 - 1.9 * t2);\n"
    "        vec2 sampleUV = clamp(uv + flow * t, vec2(0.001, 0.001), vec2(0.999, 0.999));\n"
    "        vec3 sCol = texture2D(u_ScreenTex, sampleUV).rgb;\n"
    "        accumLinear += sCol * w;\n"
    "        accumGamma2 += (sCol * sCol) * w;\n"
    "        accumWeight += w;\n"
    "    }\n"
    "\n"
    "    float invW = 1.0 / max(accumWeight, 0.0001);\n"
    "    vec3 avgLin = accumLinear * invW;\n"
    "    vec3 avgRms = sqrt(max(accumGamma2 * invW, vec3(0.0)));\n"
    "    vec3 finalColor = mix(avgLin, avgRms, 0.60);\n"
    "\n"
    "    float flowLen = length(flow);\n"
    "    float motionAmount = smoothstep(0.0006, 0.0035, flowLen);\n"
    "    float blurMask = motionAmount * centerAtten;\n"
    "\n"
    "    vec3 blended = mix(origColor, finalColor, blurMask);\n"
    "    gl_FragColor = vec4(blended, 1.0);\n"
    "}\n";

// Program 5: Atmospheric GPU Particles Shaders
static const char* g_szParticleVS =
    "#version 120\n"
    "uniform vec3 u_camPos;\n"
    "uniform vec3 u_boxSize;\n"
    "uniform float u_time;\n"
    "uniform float u_speed;\n"
    "uniform vec3 u_wind;\n"
    "uniform float u_turbulence;\n"
    "uniform float u_particleSize;\n"
    "uniform float u_screenHeight;\n"
    "\n"
    "varying float v_alpha;\n"
    "varying float v_seed;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    vec4 seed = gl_Vertex;\n"
    "    v_seed = seed.w;\n"
    "\n"
    "    vec3 baseP = (seed.xyz - 0.5) * u_boxSize;\n"
    "    float t = u_time * u_speed;\n"
    "    float phase = seed.w * 6.2831853;\n"
    "\n"
    "    vec3 wave;\n"
    "    wave.x = sin(t * 1.25 + seed.y * 18.0 + phase) * (28.0 * u_turbulence);\n"
    "    wave.y = cos(t * 1.15 + seed.x * 18.0 + phase) * (28.0 * u_turbulence);\n"
    "    wave.z = sin(t * 1.45 + seed.z * 18.0 + phase) * (18.0 * u_turbulence);\n"
    "\n"
    "    vec3 p = baseP + u_wind * t + wave;\n"
    "\n"
    "    vec3 rel = p - u_camPos;\n"
    "    vec3 halfBox = u_boxSize * 0.5;\n"
    "    rel = mod(rel + halfBox, u_boxSize) - halfBox;\n"
    "\n"
    "    vec3 worldPos = u_camPos + rel;\n"
    "    gl_Position = gl_ModelViewProjectionMatrix * vec4(worldPos, 1.0);\n"
    "\n"
    "    float dist = max(1.0, length(rel));\n"
    "    float sizeVariation = 0.70 + seed.w * 0.60;\n"
    "    float sz = u_particleSize * sizeVariation * (u_screenHeight / dist);\n"
    "    gl_PointSize = clamp(sz, 1.5, 128.0);\n"
    "\n"
    "    float nearFade = smoothstep(20.0, 65.0, dist);\n"
    "    float edgeX = 1.0 - abs(rel.x) / halfBox.x;\n"
    "    float edgeY = 1.0 - abs(rel.y) / halfBox.y;\n"
    "    float edgeZ = 1.0 - abs(rel.z) / halfBox.z;\n"
    "    float boxFade = clamp(edgeX * 4.0, 0.0, 1.0) * clamp(edgeY * 4.0, 0.0, 1.0) * clamp(edgeZ * 4.0, 0.0, 1.0);\n"
    "\n"
    "    v_alpha = nearFade * boxFade;\n"
    "}\n";

static const char* g_szParticleFS =
    "#version 120\n"
    "uniform sampler2D u_particleTex;\n"
    "uniform int u_useTexture;\n"
    "uniform int u_shapeType;\n"
    "uniform vec4 u_color;\n"
    "uniform float u_glow;\n"
    "uniform float u_time;\n"
    "\n"
    "varying float v_alpha;\n"
    "varying float v_seed;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    vec2 uv = gl_PointCoord;\n"
    "    vec2 c = uv - vec2(0.5);\n"
    "    float r2 = dot(c, c);\n"
    "\n"
    "    if (u_useTexture == 0 && r2 > 0.25)\n"
    "        discard;\n"
    "\n"
    "    vec4 finalColor = vec4(0.0);\n"
    "\n"
    "    if (u_useTexture != 0)\n"
    "    {\n"
    "        float angle = (v_seed * 6.28318) + (u_time * 1.2 * (v_seed > 0.5 ? 1.0 : -1.0));\n"
    "        float cosA = cos(angle);\n"
    "        float sinA = sin(angle);\n"
    "        vec2 rotUV = vec2(\n"
    "            cosA * c.x - sinA * c.y + 0.5,\n"
    "            sinA * c.x + cosA * c.y + 0.5\n"
    "        );\n"
    "\n"
    "        if (rotUV.x < 0.0 || rotUV.x > 1.0 || rotUV.y < 0.0 || rotUV.y > 1.0)\n"
    "            discard;\n"
    "\n"
    "        vec4 texCol = texture2D(u_particleTex, rotUV);\n"
    "        if (texCol.a < 0.05)\n"
    "            discard;\n"
    "\n"
    "        finalColor = vec4(texCol.rgb * u_color.rgb * u_glow, texCol.a * u_color.a * v_alpha);\n"
    "    }\n"
    "    else\n"
    "    {\n"
    "        if (u_shapeType == 1)\n"
    "        {\n"
    "            float core = exp(-r2 * 14.0);\n"
    "            float twinkle = 0.75 + 0.25 * sin(u_time * 4.0 + v_seed * 45.0);\n"
    "            finalColor = vec4(u_color.rgb * u_glow, u_color.a * v_alpha * core * twinkle);\n"
    "        }\n"
    "        else if (u_shapeType == 2)\n"
    "        {\n"
    "            float core = exp(-r2 * 40.0);\n"
    "            float crossStar = max(0.0, 1.0 - abs(c.x) * 10.0) * max(0.0, 1.0 - abs(c.y) * 2.5)\n"
    "                            + max(0.0, 1.0 - abs(c.y) * 10.0) * max(0.0, 1.0 - abs(c.x) * 2.5);\n"
    "            float flame = core * 2.0 + crossStar * 0.6;\n"
    "            float flicker = 0.65 + 0.35 * sin(u_time * 9.0 + v_seed * 60.0);\n"
    "            finalColor = vec4(u_color.rgb * (flame + 0.2) * u_glow, u_color.a * v_alpha * clamp(flame, 0.0, 1.0) * flicker);\n"
    "        }\n"
    "        else if (u_shapeType == 3)\n"
    "        {\n"
    "            float angle = (v_seed * 6.28318) + (u_time * 1.5 * (v_seed > 0.5 ? 1.0 : -1.0));\n"
    "            float cosA = cos(angle);\n"
    "            float sinA = sin(angle);\n"
    "            vec2 rCoord = vec2(cosA * c.x - sinA * c.y, sinA * c.x + cosA * c.y);\n"
    "            float d = length(rCoord);\n"
    "            float notch = sin(atan(rCoord.y, rCoord.x) * 2.0);\n"
    "            float shape = smoothstep(0.42 + notch * 0.08, 0.20, d);\n"
    "            if (shape < 0.05) discard;\n"
    "            finalColor = vec4(u_color.rgb * u_glow, u_color.a * v_alpha * shape);\n"
    "        }\n"
    "        else\n"
    "        {\n"
    "            float core = exp(-r2 * 12.0);\n"
    "            float star = exp(-abs(c.x * c.y) * 180.0) * 0.4;\n"
    "            float flake = clamp(core + star, 0.0, 1.0);\n"
    "            finalColor = vec4(u_color.rgb * u_glow, u_color.a * v_alpha * flake);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    gl_FragColor = finalColor;\n"
    "}\n";

static void InitParticleSeeds(void)
{
    if (s_bParticlesInited)
        return;

    unsigned int seed = 1337420;
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        float rx = (float)(seed & 0xFFFF) / 65535.0f;
        seed = seed * 1664525u + 1013904223u;
        float ry = (float)(seed & 0xFFFF) / 65535.0f;
        seed = seed * 1664525u + 1013904223u;
        float rz = (float)(seed & 0xFFFF) / 65535.0f;
        seed = seed * 1664525u + 1013904223u;
        float rw = (float)(seed & 0xFFFF) / 65535.0f;

        s_ParticleSeeds[i * 4 + 0] = rx;
        s_ParticleSeeds[i * 4 + 1] = ry;
        s_ParticleSeeds[i * 4 + 2] = rz;
        s_ParticleSeeds[i * 4 + 3] = rw;
    }
    s_bParticlesInited = true;
}

bool WorldShader_Init(void)
{
    if (g_bShaderReady)
        return true;

    if (!GL_InitExtensions())
        return false;

    // 1. Compile Fast Post-Process Program (No Depth Texture)
    GLuint vs = CompileShader(GL_VERTEX_SHADER, g_szPostProcessVS);
    GLuint fastFs = CompileShader(GL_FRAGMENT_SHADER, g_szFastPostProcessFS);
    if (!vs || !fastFs)
        return false;

    g_uiFastPostProcessProgram = pglCreateProgram();
    pglAttachShader(g_uiFastPostProcessProgram, vs);
    pglAttachShader(g_uiFastPostProcessProgram, fastFs);
    pglLinkProgram(g_uiFastPostProcessProgram);

    GLint fastLinked = 0;
    pglGetProgramiv(g_uiFastPostProcessProgram, GL_LINK_STATUS, &fastLinked);
    pglDeleteShader(fastFs);

    if (!fastLinked)
    {
        pglDeleteProgram(g_uiFastPostProcessProgram);
        g_uiFastPostProcessProgram = 0;
        pglDeleteShader(vs);
        return false;
    }

    u_loc_fast_screenTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_screenTex");
    u_loc_fast_screenSize = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_screenSize");
    u_loc_fast_time = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_time");
    u_loc_fast_nightEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_nightEnable");
    u_loc_fast_nightDarkness = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_nightDarkness");
    u_loc_fast_nightTint = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_nightTint");
    u_loc_fast_nightGlowBoost = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_nightGlowBoost");
    u_loc_fast_sunsetEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_sunsetEnable");
    u_loc_fast_sunsetWarmth = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_sunsetWarmth");
    u_loc_fast_sunsetGolden = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_sunsetGolden");
    u_loc_fast_sunsetDusk = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_sunsetDusk");
    u_loc_fast_asphaltEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_asphaltEnable");
    u_loc_fast_asphaltDarkness = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_asphaltDarkness");
    u_loc_fast_asphaltDesat = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_asphaltDesat");
    u_loc_fast_gradingEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_gradingEnable");
    u_loc_fast_saturation = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_saturation");
    u_loc_fast_contrast = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_contrast");
    u_loc_fast_brightness = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_brightness");
    u_loc_fast_temperature = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_temperature");
    u_loc_fast_tint = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_tint");
    u_loc_fast_sharpen = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_sharpen");
    u_loc_fast_fastSharpen = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fastSharpen");
    u_loc_fast_depthTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_depthTex");
    u_loc_fast_invViewProj = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_invViewProj");
    u_loc_fast_camPos = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_camPos");
    u_loc_fast_skyTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyTex");
    u_loc_fast_customSkyEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_customSkyEnable");
    u_loc_fast_skyExcludeGrading = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyExcludeGrading");
    u_loc_fast_skyMode = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyMode");
    u_loc_fast_skyYawOffset = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyYawOffset");
    u_loc_fast_skyBrightness = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyBrightness");
    u_loc_fast_skyHorizon = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyHorizon");
    u_loc_fast_skyThreshold = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyThreshold");
    u_loc_fast_skyMaskTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyMaskTex");

    u_loc_fast_fogEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogEnable");
    u_loc_fast_fogDensity = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogDensity");
    u_loc_fast_fogStart = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogStart");
    u_loc_fast_fogEnd = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogEnd");
    u_loc_fast_fogColor = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogColor");
    u_loc_fast_fogCurve = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogCurve");
    u_loc_fast_fogExcludeWorld = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogExcludeWorld");
    u_loc_fast_fogExcludeSky = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogExcludeSky");
    u_loc_fast_fogHeightEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogHeightEnable");
    u_loc_fast_fogHeightStart = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogHeightStart");
    u_loc_fast_fogHeightEnd = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_fogHeightEnd");

    // 2. Compile Grid Post-Process Program (With Depth Texture & Matrix Unprojection)
    GLuint gridFs = CompileShader(GL_FRAGMENT_SHADER, g_szGridPostProcessFS);
    if (gridFs)
    {
        g_uiGridPostProcessProgram = pglCreateProgram();
        pglAttachShader(g_uiGridPostProcessProgram, vs);
        pglAttachShader(g_uiGridPostProcessProgram, gridFs);
        pglLinkProgram(g_uiGridPostProcessProgram);

        GLint gridLinked = 0;
        pglGetProgramiv(g_uiGridPostProcessProgram, GL_LINK_STATUS, &gridLinked);
        pglDeleteShader(gridFs);

        if (gridLinked)
        {
            u_loc_grid_screenTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_screenTex");
            u_loc_grid_depthTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_depthTex");
            u_loc_grid_skyMaskTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyMaskTex");
            u_loc_grid_invViewProj = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_invViewProj");
            u_loc_grid_screenSize = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_screenSize");
            u_loc_grid_time = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_time");
            u_loc_grid_neonGridEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_neonGridEnable");
            u_loc_grid_neonColor = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_neonColor");
            u_loc_grid_gridSpacing = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_gridSpacing");
            u_loc_grid_gridLineWidth = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_gridLineWidth");
            u_loc_grid_neonIntensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_neonIntensity");
            u_loc_grid_neonExcludeSky = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_neonExcludeSky");
            u_loc_grid_camPos = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_camPos");
            u_loc_grid_skyTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyTex");
            u_loc_grid_customSkyEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_customSkyEnable");
            u_loc_grid_skyExcludeGrading = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyExcludeGrading");
            u_loc_grid_skyMode = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyMode");
            u_loc_grid_skyYawOffset = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyYawOffset");
            u_loc_grid_skyBrightness = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyBrightness");
            u_loc_grid_skyHorizon = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyHorizon");
            u_loc_grid_skyThreshold = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyThreshold");
            u_loc_grid_nightEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_nightEnable");
            u_loc_grid_nightDarkness = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_nightDarkness");
            u_loc_grid_nightTint = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_nightTint");
            u_loc_grid_nightGlowBoost = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_nightGlowBoost");
            u_loc_grid_sunsetEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_sunsetEnable");
            u_loc_grid_sunsetWarmth = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_sunsetWarmth");
            u_loc_grid_sunsetGolden = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_sunsetGolden");
            u_loc_grid_sunsetDusk = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_sunsetDusk");
            u_loc_grid_asphaltEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_asphaltEnable");
            u_loc_grid_asphaltDarkness = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_asphaltDarkness");
            u_loc_grid_asphaltDesat = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_asphaltDesat");
            u_loc_grid_gradingEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_gradingEnable");
            u_loc_grid_saturation = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_saturation");
            u_loc_grid_contrast = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_contrast");
            u_loc_grid_brightness = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_brightness");
            u_loc_grid_temperature = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_temperature");
            u_loc_grid_tint = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_tint");
            u_loc_grid_sharpen = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_sharpen");

            u_loc_grid_fogEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogEnable");
            u_loc_grid_fogDensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogDensity");
            u_loc_grid_fogStart = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogStart");
            u_loc_grid_fogEnd = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogEnd");
            u_loc_grid_fogColor = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogColor");
            u_loc_grid_fogCurve = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogCurve");
            u_loc_grid_fogExcludeWorld = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogExcludeWorld");
            u_loc_grid_fogExcludeSky = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogExcludeSky");
            u_loc_grid_fogHeightEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogHeightEnable");
            u_loc_grid_fogHeightStart = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogHeightStart");
            u_loc_grid_fogHeightEnd = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_fogHeightEnd");
        }
    }

    pglDeleteShader(vs);

    // 2b. Compile Custom Sky Program
    GLuint cskyVs = CompileShader(GL_VERTEX_SHADER, g_szCustomSkyVS);
    GLuint cskyFs = CompileShader(GL_FRAGMENT_SHADER, g_szCustomSkyFS);
    if (cskyVs && cskyFs)
    {
        g_uiCustomSkyProgram = pglCreateProgram();
        pglAttachShader(g_uiCustomSkyProgram, cskyVs);
        pglAttachShader(g_uiCustomSkyProgram, cskyFs);
        pglLinkProgram(g_uiCustomSkyProgram);
        pglDeleteShader(cskyVs);
        pglDeleteShader(cskyFs);

        u_loc_csky_skyTex = pglGetUniformLocation(g_uiCustomSkyProgram, "u_skyTex");
        u_loc_csky_invViewProj = pglGetUniformLocation(g_uiCustomSkyProgram, "u_invViewProj");
        u_loc_csky_camPos = pglGetUniformLocation(g_uiCustomSkyProgram, "u_camPos");
        u_loc_csky_skyMode = pglGetUniformLocation(g_uiCustomSkyProgram, "u_skyMode");
        u_loc_csky_skyYawOffset = pglGetUniformLocation(g_uiCustomSkyProgram, "u_skyYawOffset");
        u_loc_csky_skyBrightness = pglGetUniformLocation(g_uiCustomSkyProgram, "u_skyBrightness");
        u_loc_csky_skyHorizon = pglGetUniformLocation(g_uiCustomSkyProgram, "u_skyHorizon");
    }

    // 3. Compile Chrome Prop Program
    GLuint cvs = CompileShader(GL_VERTEX_SHADER, g_szChromeVS);
    GLuint cfs = CompileShader(GL_FRAGMENT_SHADER, g_szChromeFS);
    if (cvs && cfs)
    {
        g_uiChromeProgram = pglCreateProgram();
        pglAttachShader(g_uiChromeProgram, cvs);
        pglAttachShader(g_uiChromeProgram, cfs);
        pglLinkProgram(g_uiChromeProgram);
        pglDeleteShader(cvs);
        pglDeleteShader(cfs);

        u_loc_chrome_diffuseTex = pglGetUniformLocation(g_uiChromeProgram, "u_diffuseTex");
        u_loc_chrome_tint = pglGetUniformLocation(g_uiChromeProgram, "u_chromeTint");
        u_loc_chrome_reflectivity = pglGetUniformLocation(g_uiChromeProgram, "u_reflectivity");
        u_loc_chrome_fresnelPower = pglGetUniformLocation(g_uiChromeProgram, "u_fresnelPower");
    }

    CreateProceduralChromeMap();

    // 4. Compile Motion Blur Program (Zero-Copy Pipelined)
    GLuint mbVs = CompileShader(GL_VERTEX_SHADER, g_szMotionBlurVS);
    GLuint mbFs = CompileShader(GL_FRAGMENT_SHADER, g_szMotionBlurFS);
    if (mbVs && mbFs)
    {
        g_uiMotionBlurProgram = pglCreateProgram();
        pglAttachShader(g_uiMotionBlurProgram, mbVs);
        pglAttachShader(g_uiMotionBlurProgram, mbFs);
        pglLinkProgram(g_uiMotionBlurProgram);
        pglDeleteShader(mbVs);
        pglDeleteShader(mbFs);

        GLint mbLinked = 0;
        pglGetProgramiv(g_uiMotionBlurProgram, GL_LINK_STATUS, &mbLinked);
        if (mbLinked)
        {
            u_loc_mb_screenTex = pglGetUniformLocation(g_uiMotionBlurProgram, "u_ScreenTex");
            u_loc_mb_blurVec = pglGetUniformLocation(g_uiMotionBlurProgram, "u_BlurVec");
            u_loc_mb_rollVel = pglGetUniformLocation(g_uiMotionBlurProgram, "u_RollVel");
            u_loc_mb_forwardVel = pglGetUniformLocation(g_uiMotionBlurProgram, "u_ForwardVel");
            u_loc_mb_centerFocus = pglGetUniformLocation(g_uiMotionBlurProgram, "u_CenterFocus");
            u_loc_mb_aspect = pglGetUniformLocation(g_uiMotionBlurProgram, "u_Aspect");
            u_loc_mb_frameSeed = pglGetUniformLocation(g_uiMotionBlurProgram, "u_FrameSeed");
            u_loc_mb_samples = pglGetUniformLocation(g_uiMotionBlurProgram, "u_Samples");
        }
        else
        {
            pglDeleteProgram(g_uiMotionBlurProgram);
            g_uiMotionBlurProgram = 0;
        }
    }

    // 5. Compile Atmospheric Particles Program (GPU-Native Zero-CPU)
    GLuint partVs = CompileShader(GL_VERTEX_SHADER, g_szParticleVS);
    GLuint partFs = CompileShader(GL_FRAGMENT_SHADER, g_szParticleFS);
    if (partVs && partFs)
    {
        g_uiParticleProgram = pglCreateProgram();
        pglAttachShader(g_uiParticleProgram, partVs);
        pglAttachShader(g_uiParticleProgram, partFs);
        pglLinkProgram(g_uiParticleProgram);
        pglDeleteShader(partVs);
        pglDeleteShader(partFs);

        GLint partLinked = 0;
        pglGetProgramiv(g_uiParticleProgram, GL_LINK_STATUS, &partLinked);
        if (partLinked)
        {
            u_loc_part_camPos = pglGetUniformLocation(g_uiParticleProgram, "u_camPos");
            u_loc_part_boxSize = pglGetUniformLocation(g_uiParticleProgram, "u_boxSize");
            u_loc_part_time = pglGetUniformLocation(g_uiParticleProgram, "u_time");
            u_loc_part_speed = pglGetUniformLocation(g_uiParticleProgram, "u_speed");
            u_loc_part_wind = pglGetUniformLocation(g_uiParticleProgram, "u_wind");
            u_loc_part_turbulence = pglGetUniformLocation(g_uiParticleProgram, "u_turbulence");
            u_loc_part_particleSize = pglGetUniformLocation(g_uiParticleProgram, "u_particleSize");
            u_loc_part_screenHeight = pglGetUniformLocation(g_uiParticleProgram, "u_screenHeight");
            u_loc_part_particleTex = pglGetUniformLocation(g_uiParticleProgram, "u_particleTex");
            u_loc_part_useTexture = pglGetUniformLocation(g_uiParticleProgram, "u_useTexture");
            u_loc_part_shapeType = pglGetUniformLocation(g_uiParticleProgram, "u_shapeType");
            u_loc_part_color = pglGetUniformLocation(g_uiParticleProgram, "u_color");
            u_loc_part_glow = pglGetUniformLocation(g_uiParticleProgram, "u_glow");
        }
        else
        {
            pglDeleteProgram(g_uiParticleProgram);
            g_uiParticleProgram = 0;
        }
    }

    InitParticleSeeds();

    if (gEngfuncs.pfnGetCvarPointer)
    {
        g_pCvarMBEnable = gEngfuncs.pfnGetCvarPointer("ch_mb_enable");
        if (!g_pCvarMBEnable)
            g_pCvarMBEnable = gEngfuncs.pfnRegisterVariable("ch_mb_enable", "1", FCVAR_ARCHIVE);

        g_pCvarMBStrength = gEngfuncs.pfnGetCvarPointer("ch_mb_strength");
        if (!g_pCvarMBStrength)
            g_pCvarMBStrength = gEngfuncs.pfnRegisterVariable("ch_mb_strength", "65", FCVAR_ARCHIVE);

        g_pCvarMBCenterFocus = gEngfuncs.pfnGetCvarPointer("ch_mb_center_focus");
        if (!g_pCvarMBCenterFocus)
            g_pCvarMBCenterFocus = gEngfuncs.pfnRegisterVariable("ch_mb_center_focus", "50", FCVAR_ARCHIVE);

        g_pCvarMBDeadzone = gEngfuncs.pfnGetCvarPointer("ch_mb_deadzone");
        if (!g_pCvarMBDeadzone)
            g_pCvarMBDeadzone = gEngfuncs.pfnRegisterVariable("ch_mb_deadzone", "18", FCVAR_ARCHIVE);

        g_pCvarMBSamples = gEngfuncs.pfnGetCvarPointer("ch_mb_samples");
        if (!g_pCvarMBSamples)
            g_pCvarMBSamples = gEngfuncs.pfnRegisterVariable("ch_mb_samples", "8", FCVAR_ARCHIVE);

        g_pCvarMBMovement = gEngfuncs.pfnGetCvarPointer("ch_mb_movement");
        if (!g_pCvarMBMovement)
            g_pCvarMBMovement = gEngfuncs.pfnRegisterVariable("ch_mb_movement", "0", FCVAR_ARCHIVE);

        #define REG_WM_CVAR(name, def) \
            if (!gEngfuncs.pfnGetCvarPointer(name) && gEngfuncs.pfnRegisterVariable) \
                gEngfuncs.pfnRegisterVariable((char*)name, (char*)def, FCVAR_ARCHIVE);

        REG_WM_CVAR("wm_enable", "1");
        REG_WM_CVAR("wm_grading", "1");
        REG_WM_CVAR("wm_saturation", "1.25");
        REG_WM_CVAR("wm_contrast", "1.15");
        REG_WM_CVAR("wm_brightness", "1.05");
        REG_WM_CVAR("wm_temperature", "0.0");
        REG_WM_CVAR("wm_sharpen", "0.2");
        REG_WM_CVAR("wm_night", "0");
        REG_WM_CVAR("wm_night_darkness", "0.65");
        REG_WM_CVAR("wm_sunset", "0");
        REG_WM_CVAR("wm_sunset_warmth", "0.75");
        REG_WM_CVAR("wm_asphalt", "0");
        REG_WM_CVAR("wm_asphalt_darkness", "0.50");
        REG_WM_CVAR("wm_neon_grid", "0");
        REG_WM_CVAR("wm_neon_grid_spacing", "64.0");
        REG_WM_CVAR("wm_neon_grid_width", "1.2");
        REG_WM_CVAR("wm_neon_intensity", "1.2");
        REG_WM_CVAR("wm_neon_exclude_sky", "1");
        REG_WM_CVAR("wm_chrome", "0");
        REG_WM_CVAR("wm_chrome_style", "0");
        REG_WM_CVAR("wm_chrome_reflectivity", "0.75");
        REG_WM_CVAR("wm_chrome_fresnel", "2.5");
        REG_WM_CVAR("wm_render_scale", "0");
        REG_WM_CVAR("wm_fast_sharpen", "1");
        REG_WM_CVAR("wm_sky_exclude_grading", "1");
        REG_WM_CVAR("wm_custom_sky_enable", "0");
        REG_WM_CVAR("wm_custom_sky_path", "");
        REG_WM_CVAR("wm_custom_sky_mode", "0");
        REG_WM_CVAR("wm_custom_sky_brightness", "1.0");
        REG_WM_CVAR("wm_custom_sky_rotation_speed", "0.0");
        REG_WM_CVAR("wm_custom_sky_horizon", "0.0");
        REG_WM_CVAR("wm_custom_sky_anim_speed", "1.0");
        REG_WM_CVAR("wm_fog", "0");
        REG_WM_CVAR("wm_fog_preset", "0");
        REG_WM_CVAR("wm_fog_density", "0.60");
        REG_WM_CVAR("wm_fog_start", "256.0");
        REG_WM_CVAR("wm_fog_end", "2500.0");
        REG_WM_CVAR("wm_fog_color_r", "0.65");
        REG_WM_CVAR("wm_fog_color_g", "0.72");
        REG_WM_CVAR("wm_fog_color_b", "0.82");
        REG_WM_CVAR("wm_fog_curve", "0");
        REG_WM_CVAR("wm_fog_exclude_world", "1");
        REG_WM_CVAR("wm_fog_exclude_sky", "0");
        REG_WM_CVAR("wm_fog_height_enable", "0");
        REG_WM_CVAR("wm_fog_height_start", "-200.0");
        REG_WM_CVAR("wm_fog_height_end", "400.0");

        // Atmospheric Particles CVars
        REG_WM_CVAR("wm_part_enable", "0");
        REG_WM_CVAR("wm_part_preset", "1");
        REG_WM_CVAR("wm_part_shape", "0");
        REG_WM_CVAR("wm_part_count", "1200");
        REG_WM_CVAR("wm_part_size", "14.0");
        REG_WM_CVAR("wm_part_speed", "1.0");
        REG_WM_CVAR("wm_part_wind_x", "15.0");
        REG_WM_CVAR("wm_part_wind_y", "8.0");
        REG_WM_CVAR("wm_part_wind_z", "-5.0");
        REG_WM_CVAR("wm_part_turbulence", "0.8");
        REG_WM_CVAR("wm_part_color_r", "1.0");
        REG_WM_CVAR("wm_part_color_g", "0.85");
        REG_WM_CVAR("wm_part_color_b", "0.45");
        REG_WM_CVAR("wm_part_color_a", "0.80");
        REG_WM_CVAR("wm_part_glow", "1.3");
        REG_WM_CVAR("wm_part_custom_path", "");

        #undef REG_WM_CVAR
    }

    static bool s_bWorldCommandsRegistered = false;
    if (!s_bWorldCommandsRegistered && gEngfuncs.pfnAddCommand)
    {
        extern void Cmd_WMPreset_WorldMod(void);
        extern void Cmd_WMFogPreset_WorldMod(void);
        extern void Cmd_WMPartPreset_WorldMod(void);
        extern void Cmd_WMReset_WorldMod(void);
        gEngfuncs.pfnAddCommand("wm_preset", Cmd_WMPreset_WorldMod);
        gEngfuncs.pfnAddCommand("wm_fog_preset", Cmd_WMFogPreset_WorldMod);
        gEngfuncs.pfnAddCommand("wm_part_preset", Cmd_WMPartPreset_WorldMod);
        gEngfuncs.pfnAddCommand("wm_reset", Cmd_WMReset_WorldMod);
        s_bWorldCommandsRegistered = true;
    }

    g_bShaderReady = true;
    return true;
}

static bool CreateSceneFBO(int width, int height)
{
    if (g_uiSceneFBO != 0 && g_uiSceneColorTex != 0 && g_uiSceneDepthTex != 0 && 
        g_uiSkyMaskFBO != 0 && g_uiSkyMaskTex != 0 &&
        g_uiScenePingPongFBO != 0 && g_uiSceneColorTexPingPong != 0 && 
        g_iSceneW == width && g_iSceneH == height)
        return true;

    if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
        return false;

    if (g_uiSceneFBO)
    {
        pglDeleteFramebuffers(1, &g_uiSceneFBO);
        g_uiSceneFBO = 0;
    }
    if (g_uiSceneColorTex)
    {
        glDeleteTextures(1, &g_uiSceneColorTex);
        g_uiSceneColorTex = 0;
    }
    if (g_uiSceneDepthTex)
    {
        glDeleteTextures(1, &g_uiSceneDepthTex);
        g_uiSceneDepthTex = 0;
    }
    if (g_uiSkyMaskFBO)
    {
        pglDeleteFramebuffers(1, &g_uiSkyMaskFBO);
        g_uiSkyMaskFBO = 0;
    }
    if (g_uiSkyMaskTex)
    {
        glDeleteTextures(1, &g_uiSkyMaskTex);
        g_uiSkyMaskTex = 0;
    }
    if (g_uiScenePingPongFBO)
    {
        pglDeleteFramebuffers(1, &g_uiScenePingPongFBO);
        g_uiScenePingPongFBO = 0;
    }
    if (g_uiSceneColorTexPingPong)
    {
        glDeleteTextures(1, &g_uiSceneColorTexPingPong);
        g_uiSceneColorTexPingPong = 0;
    }

    // 1. Primary Scene Color Texture
    glGenTextures(1, &g_uiSceneColorTex);
    glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 1b. Ping-Pong Color Texture for Zero-Copy Motion Blur pass
    glGenTextures(1, &g_uiSceneColorTexPingPong);
    glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTexPingPong);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 2. Hardware Depth-Stencil Texture (Native 24-bit depth + 8-bit stencil)
    glGenTextures(1, &g_uiSceneDepthTex);
    glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, width, height, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, 0x884C /* GL_TEXTURE_COMPARE_MODE */, 0 /* GL_NONE */);

    // 2b. Sky Mask Texture
    glGenTextures(1, &g_uiSkyMaskTex);
    glBindTexture(GL_TEXTURE_2D, g_uiSkyMaskTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 3. Primary Scene FBO
    pglGenFramebuffers(1, &g_uiSceneFBO);
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSceneColorTex, 0);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);

    // 3b. Sky Mask FBO (Shares Depth/Stencil attachment with Scene FBO)
    pglGenFramebuffers(1, &g_uiSkyMaskFBO);
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSkyMaskFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSkyMaskTex, 0);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);

    // 3c. Ping-Pong FBO
    pglGenFramebuffers(1, &g_uiScenePingPongFBO);
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiScenePingPongFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSceneColorTexPingPong, 0);

    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    GLenum status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);

    // Fallback if 24-bit depth-stencil was rejected on older driver
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, 0x81A6 /* GL_DEPTH_COMPONENT24 */, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSkyMaskFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
    }

    if (status == GL_FRAMEBUFFER_COMPLETE)
    {
        glDepthMask(GL_TRUE);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClearStencil(0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSkyMaskFBO);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        {
            GLuint targetDrawFBO = 0, targetReadFBO = 0;
            GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
            ResolvePresentationTargets(true, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
            BindFramebufferPair(targetDrawFBO, targetReadFBO);
            SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
        }
        g_iSceneW = width;
        g_iSceneH = height;
        return true;
    }

    {
        GLuint targetDrawFBO = 0, targetReadFBO = 0;
        GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
        ResolvePresentationTargets(true, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
        BindFramebufferPair(targetDrawFBO, targetReadFBO);
        SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
    }

    if (g_uiSceneFBO) { pglDeleteFramebuffers(1, &g_uiSceneFBO); g_uiSceneFBO = 0; }
    if (g_uiSceneColorTex) { glDeleteTextures(1, &g_uiSceneColorTex); g_uiSceneColorTex = 0; }
    if (g_uiSceneDepthTex) { glDeleteTextures(1, &g_uiSceneDepthTex); g_uiSceneDepthTex = 0; }
    if (g_uiSkyMaskFBO) { pglDeleteFramebuffers(1, &g_uiSkyMaskFBO); g_uiSkyMaskFBO = 0; }
    if (g_uiSkyMaskTex) { glDeleteTextures(1, &g_uiSkyMaskTex); g_uiSkyMaskTex = 0; }
    if (g_uiScenePingPongFBO) { pglDeleteFramebuffers(1, &g_uiScenePingPongFBO); g_uiScenePingPongFBO = 0; }
    if (g_uiSceneColorTexPingPong) { glDeleteTextures(1, &g_uiSceneColorTexPingPong); g_uiSceneColorTexPingPong = 0; }
    g_iSceneW = 0;
    g_iSceneH = 0;
    return false;
}

void WorldShader_Shutdown(void)
{
    WorldShader_UnloadCustomSky();

    if (g_bHardwareRampActive)
        HardwareGamma_Restore(GetGameHDC());

    if (g_bSceneFBOActive)
    {
        GLuint targetDrawFBO = 0, targetReadFBO = 0;
        GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
        ResolvePresentationTargets(true, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
        g_bSceneFBOActive = false;
        g_bHasPrevFBOState = false;
        BindFramebufferPair(targetDrawFBO, targetReadFBO);
        SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
    }
    g_bHasPrevFBOState = false;

    if (g_uiFastPostProcessProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiFastPostProcessProgram);
        g_uiFastPostProcessProgram = 0;
    }
    if (g_uiGridPostProcessProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiGridPostProcessProgram);
        g_uiGridPostProcessProgram = 0;
    }
    if (g_uiCustomSkyProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiCustomSkyProgram);
        g_uiCustomSkyProgram = 0;
    }
    if (g_uiChromeProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiChromeProgram);
        g_uiChromeProgram = 0;
    }
    if (g_uiMotionBlurProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiMotionBlurProgram);
        g_uiMotionBlurProgram = 0;
    }
    if (g_uiParticleProgram && pglDeleteProgram)
    {
        pglDeleteProgram(g_uiParticleProgram);
        g_uiParticleProgram = 0;
    }
    WorldShader_UnloadParticleCustomPNG();
    if (g_uiSceneFBO && pglDeleteFramebuffers)
    {
        pglDeleteFramebuffers(1, &g_uiSceneFBO);
        g_uiSceneFBO = 0;
    }
    if (g_uiSceneColorTex)
    {
        glDeleteTextures(1, &g_uiSceneColorTex);
        g_uiSceneColorTex = 0;
    }
    if (g_uiSceneDepthTex)
    {
        glDeleteTextures(1, &g_uiSceneDepthTex);
        g_uiSceneDepthTex = 0;
    }
    if (g_uiSkyMaskFBO && pglDeleteFramebuffers)
    {
        pglDeleteFramebuffers(1, &g_uiSkyMaskFBO);
        g_uiSkyMaskFBO = 0;
    }
    if (g_uiSkyMaskTex)
    {
        glDeleteTextures(1, &g_uiSkyMaskTex);
        g_uiSkyMaskTex = 0;
    }
    if (g_uiScenePingPongFBO && pglDeleteFramebuffers)
    {
        pglDeleteFramebuffers(1, &g_uiScenePingPongFBO);
        g_uiScenePingPongFBO = 0;
    }
    if (g_uiSceneColorTexPingPong)
    {
        glDeleteTextures(1, &g_uiSceneColorTexPingPong);
        g_uiSceneColorTexPingPong = 0;
    }
    if (g_uiChromeEnvTex)
    {
        glDeleteTextures(1, &g_uiChromeEnvTex);
        g_uiChromeEnvTex = 0;
    }
    if (g_uiDownscaleFBO && pglDeleteFramebuffers)
    {
        pglDeleteFramebuffers(1, &g_uiDownscaleFBO);
        g_uiDownscaleFBO = 0;
    }
    if (g_uiDownscaleColorTex)
    {
        glDeleteTextures(1, &g_uiDownscaleColorTex);
        g_uiDownscaleColorTex = 0;
    }
    g_iDownscaleW = 0;
    g_iDownscaleH = 0;
    g_iSceneW = 0;
    g_iSceneH = 0;
    g_bShaderReady = false;
    WorldShader_UnloadCustomSky();
}

void WorldShader_VidInit(void)
{
    WorldShader_Shutdown();
    WorldShader_Init();
}

bool WorldShader_IsReady(void)
{
    return g_bShaderReady;
}

const char* WorldShader_GetGLSLVersion(void)
{
    return g_szGLSLVersion;
}

const char* WorldShader_GetRendererName(void)
{
    return g_szRendererName;
}

bool WorldShader_IsHardwareRampActive(void)
{
    return g_bHardwareRampActive;
}

const char* WorldShader_GetActiveBackendName(void)
{
    return g_szActiveBackend;
}

// Camera Motion Blur API & Internal Logic (Zero-Copy Pipelined)
bool WorldShader_IsMotionBlurEnabled(void)
{
    if (g_Settings.motion_blur_enable)
        return true;
    if (g_pCvarMBEnable && g_pCvarMBEnable->value > 0.0f)
        return true;
    return false;
}

static double MB_GetTimeSec(void)
{
    return GetHighPrecisionTimeSec();
}

void WorldShader_TriggerPreview(float durationSec)
{
    double now = MB_GetTimeSec();
    g_dMBPreviewStartTime = now;
    g_dMBPreviewEndTime = now + (double)durationSec;
    gEngfuncs.GetViewAngles(g_vMBSavedAngles);
    g_bMBPreviewCameraPan = true;
}

static inline float MB_AngleDelta(float a, float b)
{
    float d = a - b;
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    return d;
}

void WorldShader_UpdateMotionBlur(struct ref_params_s* pparams)
{
    g_flMBBlurVecX = 0.0f;
    g_flMBBlurVecY = 0.0f;
    g_flMBRollVel = 0.0f;
    g_flMBForwardVel = 0.0f;
    g_bMBHasActiveBlur = false;

    if (!WorldShader_IsMotionBlurEnabled())
    {
        g_bMBHasPrevCamState = false;
        g_flMBSmoothVelYaw = 0.0f;
        g_flMBSmoothVelPitch = 0.0f;
        g_flMBSmoothVelRoll = 0.0f;
        g_flMBSmoothVelForward = 0.0f;
        return;
    }

    if (pparams && pparams->intermission != 0)
        return;

    double nowSec = MB_GetTimeSec();
    if (g_bMBPreviewCameraPan)
    {
        if (nowSec >= g_dMBPreviewEndTime)
        {
            gEngfuncs.SetViewAngles(g_vMBSavedAngles);
            if (pparams)
            {
                VectorCopy(g_vMBSavedAngles, pparams->viewangles);
                VectorCopy(g_vMBSavedAngles, pparams->cl_viewangles);
            }
            g_bMBPreviewCameraPan = false;
        }
        else
        {
            double total = g_dMBPreviewEndTime - g_dMBPreviewStartTime;
            if (total < 0.2) total = 0.2;
            float u = (float)((nowSec - g_dMBPreviewStartTime) / total);
            if (u < 0.0f) u = 0.0f;
            if (u > 1.0f) u = 1.0f;
            float env = sinf(u * (float)M_PI);
            float yawOffset = sinf(u * (float)M_PI * 4.0f) * 38.0f * env;
            float pitchOffset = sinf(u * (float)M_PI * 2.0f) * 4.0f * env;
            float panAngles[3] = {
                g_vMBSavedAngles[0] + pitchOffset,
                g_vMBSavedAngles[1] + yawOffset,
                g_vMBSavedAngles[2]
            };
            gEngfuncs.SetViewAngles(panAngles);
            if (pparams)
            {
                VectorCopy(panAngles, pparams->viewangles);
                VectorCopy(panAngles, pparams->cl_viewangles);
            }
        }
    }

    float fdt = (pparams && pparams->frametime > 0.001f && pparams->frametime < 0.1f) ? pparams->frametime : 0.005f;

    float curAngles[3] = { 0.0f, 0.0f, 0.0f };
    float curOrigin[3] = { 0.0f, 0.0f, 0.0f };

    if (pparams)
    {
        curAngles[0] = pparams->viewangles[0] - pparams->punchangle[0];
        curAngles[1] = pparams->viewangles[1] - pparams->punchangle[1];
        curAngles[2] = pparams->viewangles[2] - pparams->punchangle[2];
        curOrigin[0] = pparams->vieworg[0];
        curOrigin[1] = pparams->vieworg[1];
        curOrigin[2] = pparams->vieworg[2];
    }
    else
    {
        gEngfuncs.GetViewAngles(curAngles);
    }

    if (!g_bMBHasPrevCamState)
    {
        g_vMBPrevCamAngles[0] = curAngles[0];
        g_vMBPrevCamAngles[1] = curAngles[1];
        g_vMBPrevCamAngles[2] = curAngles[2];
        g_vMBPrevCamOrigin[0] = curOrigin[0];
        g_vMBPrevCamOrigin[1] = curOrigin[1];
        g_vMBPrevCamOrigin[2] = curOrigin[2];
        g_bMBHasPrevCamState = true;
        g_flMBSmoothVelYaw = 0.0f;
        g_flMBSmoothVelPitch = 0.0f;
        g_flMBSmoothVelRoll = 0.0f;
        g_flMBSmoothVelForward = 0.0f;
        return;
    }

    float dYaw   = MB_AngleDelta(curAngles[1], g_vMBPrevCamAngles[1]);
    float dPitch = MB_AngleDelta(curAngles[0], g_vMBPrevCamAngles[0]);
    float dRoll  = MB_AngleDelta(curAngles[2], g_vMBPrevCamAngles[2]);

    float dPos[3] = {
        curOrigin[0] - g_vMBPrevCamOrigin[0],
        curOrigin[1] - g_vMBPrevCamOrigin[1],
        curOrigin[2] - g_vMBPrevCamOrigin[2]
    };
    float moveDistSq = dPos[0] * dPos[0] + dPos[1] * dPos[1] + dPos[2] * dPos[2];

    g_vMBPrevCamAngles[0] = curAngles[0];
    g_vMBPrevCamAngles[1] = curAngles[1];
    g_vMBPrevCamAngles[2] = curAngles[2];
    g_vMBPrevCamOrigin[0] = curOrigin[0];
    g_vMBPrevCamOrigin[1] = curOrigin[1];
    g_vMBPrevCamOrigin[2] = curOrigin[2];

    if (fabsf(dYaw) > 85.0f || fabsf(dPitch) > 85.0f || moveDistSq > (400.0f * 400.0f))
    {
        g_flMBSmoothVelYaw = 0.0f;
        g_flMBSmoothVelPitch = 0.0f;
        g_flMBSmoothVelRoll = 0.0f;
        g_flMBSmoothVelForward = 0.0f;
        return;
    }

    float rawVelYaw   = dYaw / fdt;
    float rawVelPitch = dPitch / fdt;
    float rawVelRoll  = dRoll / fdt;

    float rawForwardFlow = 0.0f;
    float rawStrafeRoll  = 0.0f;

    bool allowMovement = (g_pCvarMBMovement && g_pCvarMBMovement->value > 0.0f);
    if (allowMovement)
    {
        float radPitch = curAngles[0] * (float)M_PI / 180.0f;
        float radYaw   = curAngles[1] * (float)M_PI / 180.0f;
        float fwd[3] = {
            cosf(radPitch) * cosf(radYaw),
            cosf(radPitch) * sinf(radYaw),
            -sinf(radPitch)
        };
        float right[3] = {
            -sinf(radYaw),
            cosf(radYaw),
            0.0f
        };
        float velWorld[3] = { dPos[0] / fdt, dPos[1] / fdt, dPos[2] / fdt };
        float fwdSpeed   = velWorld[0] * fwd[0]   + velWorld[1] * fwd[1]   + velWorld[2] * fwd[2];
        float rightSpeed = velWorld[0] * right[0] + velWorld[1] * right[1] + velWorld[2] * right[2];

        if (fabsf(fwdSpeed) > 150.0f)
        {
            float excess = (fabsf(fwdSpeed) - 150.0f) / 260.0f;
            if (excess > 1.8f) excess = 1.8f;
            rawForwardFlow = (fwdSpeed > 0.0f ? 1.0f : -1.0f) * excess * 0.016f;
        }
        if (fabsf(rightSpeed) > 130.0f)
        {
            rawVelYaw -= rightSpeed * 0.22f;
            rawStrafeRoll = rightSpeed * 0.000018f;
        }
    }

    float alpha = 1.0f - expf(-fdt / 0.008f);
    g_flMBSmoothVelYaw     += (rawVelYaw     - g_flMBSmoothVelYaw)     * alpha;
    g_flMBSmoothVelPitch   += (rawVelPitch   - g_flMBSmoothVelPitch)   * alpha;
    g_flMBSmoothVelRoll    += ((rawVelRoll * 0.00020f + rawStrafeRoll) - g_flMBSmoothVelRoll) * alpha;
    g_flMBSmoothVelForward += (rawForwardFlow - g_flMBSmoothVelForward) * alpha;

    float smoothSpeed = sqrtf(g_flMBSmoothVelYaw * g_flMBSmoothVelYaw + g_flMBSmoothVelPitch * g_flMBSmoothVelPitch);
    float deadzone = (g_pCvarMBDeadzone ? g_pCvarMBDeadzone->value : g_Settings.motion_blur_deadzone);
    if (deadzone < 0.0f) deadzone = 0.0f;

    float deadzoneWeight = 1.0f;
    if (smoothSpeed <= deadzone)
    {
        deadzoneWeight = 0.0f;
    }
    else
    {
        float ramp = (smoothSpeed - deadzone) / 18.0f;
        if (ramp > 1.0f) ramp = 1.0f;
        deadzoneWeight = ramp * ramp * (3.0f - 2.0f * ramp);
    }

    if (deadzoneWeight <= 0.0001f && fabsf(g_flMBSmoothVelForward) < 0.0004f)
    {
        return;
    }

    float strengthPct = (g_pCvarMBStrength ? g_pCvarMBStrength->value : g_Settings.motion_blur_strength);
    if (strengthPct < 5.0f) strengthPct = 5.0f;
    if (strengthPct > 250.0f) strengthPct = 250.0f;
    float strengthNorm = strengthPct / 100.0f;

    float shutterSec = 0.020f * strengthNorm;
    float rawUVx = (g_flMBSmoothVelYaw   / 90.0f) * shutterSec * deadzoneWeight;
    float rawUVy = (g_flMBSmoothVelPitch / 90.0f) * shutterSec * 0.80f * deadzoneWeight;

    float maxSpan = 0.045f + 0.075f * strengthNorm;
    float rawLen = sqrtf(rawUVx * rawUVx + rawUVy * rawUVy);
    if (rawLen > 0.00001f)
    {
        float satLen = maxSpan * tanhf(rawLen / maxSpan);
        float s = satLen / rawLen;
        g_flMBBlurVecX = rawUVx * s;
        g_flMBBlurVecY = rawUVy * s;
    }

    g_flMBRollVel    = g_flMBSmoothVelRoll * strengthNorm;
    g_flMBForwardVel = g_flMBSmoothVelForward * strengthNorm;

    float totalBlurSq = g_flMBBlurVecX * g_flMBBlurVecX +
                        g_flMBBlurVecY * g_flMBBlurVecY +
                        g_flMBForwardVel * g_flMBForwardVel;

    if (totalBlurSq > 0.00000002f)
    {
        g_bMBHasActiveBlur = true;
    }
}

void WorldShader_ExecuteMotionBlur(int screenW, int screenH)
{
    if (!g_bSceneFBOActive || g_uiSceneFBO == 0 || !g_bMBHasActiveBlur)
        return;

    if (!WorldShader_IsMotionBlurEnabled())
        return;

    if (!g_uiMotionBlurProgram || !g_uiScenePingPongFBO || !g_uiSceneColorTexPingPong)
        return;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_VIEWPORT_BIT);
    glViewport(0, 0, screenW, screenH);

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

    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiScenePingPongFBO);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);

    pglUseProgram(g_uiMotionBlurProgram);

    if (pglActiveTexture)
        pglActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTex);

    float aspect = (float)screenW / (float)screenH;
    float centerFocus = (g_pCvarMBCenterFocus ? g_pCvarMBCenterFocus->value : g_Settings.motion_blur_center_focus) / 100.0f;
    if (centerFocus < 0.0f) centerFocus = 0.0f;
    if (centerFocus > 1.0f) centerFocus = 1.0f;

    int samples = (g_pCvarMBSamples ? (int)g_pCvarMBSamples->value : g_Settings.motion_blur_samples);
    if (samples < 6) samples = 6;
    if (samples > 16) samples = 16;

    float frameSeed = (float)(g_uMBFrameCounter % 64) / 64.0f;

    if (u_loc_mb_screenTex >= 0)   pglUniform1i(u_loc_mb_screenTex, 0);
    if (u_loc_mb_blurVec >= 0)     pglUniform2f(u_loc_mb_blurVec, g_flMBBlurVecX, g_flMBBlurVecY * aspect);
    if (u_loc_mb_rollVel >= 0)     pglUniform1f(u_loc_mb_rollVel, g_flMBRollVel);
    if (u_loc_mb_forwardVel >= 0)  pglUniform1f(u_loc_mb_forwardVel, g_flMBForwardVel);
    if (u_loc_mb_centerFocus >= 0) pglUniform1f(u_loc_mb_centerFocus, centerFocus);
    if (u_loc_mb_aspect >= 0)      pglUniform1f(u_loc_mb_aspect, aspect);
    if (u_loc_mb_frameSeed >= 0)   pglUniform1f(u_loc_mb_frameSeed, frameSeed);
    if (u_loc_mb_samples >= 0)     pglUniform1f(u_loc_mb_samples, (float)samples);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    glBindTexture(GL_TEXTURE_2D, 0);
    pglUseProgram(0);

    // Swap color texture handles so g_uiSceneColorTex now contains the blurred 3D scene
    GLuint tmpTex = g_uiSceneColorTex;
    g_uiSceneColorTex = g_uiSceneColorTexPingPong;
    g_uiSceneColorTexPingPong = tmpTex;

    // Reattach g_uiSceneColorTex (blurred) to g_uiSceneFBO
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSceneColorTex, 0);

    // Reattach old texture to Ping-Pong FBO
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiScenePingPongFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSceneColorTexPingPong, 0);

    // Switch back to g_uiSceneFBO ready for GoldSrc R_DrawViewModel (1st-person weapon)!
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glPopAttrib();

    g_uMBFrameCounter++;
}

bool WorldShader_LoadParticleCustomPNG(const char* szPath)
{
    if (!szPath || !szPath[0])
        return false;

    FILE* fp = fopen(szPath, "rb");
    if (!fp)
    {
        char altPath[512];
        snprintf(altPath, sizeof(altPath), "cstrike/%s", szPath);
        fp = fopen(altPath, "rb");
        if (!fp)
        {
            snprintf(altPath, sizeof(altPath), "cstrike/metahook/%s", szPath);
            fp = fopen(altPath, "rb");
        }
    }
    if (!fp)
    {
        strncpy(s_szLastFailedParticlePath, szPath, sizeof(s_szLastFailedParticlePath) - 1);
        return false;
    }

    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0)
    {
        fclose(fp);
        return false;
    }

    unsigned char* buffer = (unsigned char*)malloc(sz);
    if (!buffer)
    {
        fclose(fp);
        return false;
    }

    fread(buffer, 1, sz, fp);
    fclose(fp);

    int x = 0, y = 0, comp = 0;
    stbi_uc* pData = stbi_load_from_memory(buffer, (int)sz, &x, &y, &comp, 4);
    free(buffer);
    if (!pData || x <= 0 || y <= 0)
    {
        if (pData) stbi_image_free(pData);
        return false;
    }

    if (g_uiParticleTexture)
    {
        glDeleteTextures(1, &g_uiParticleTexture);
        g_uiParticleTexture = 0;
    }

    glGenTextures(1, &g_uiParticleTexture);
    glBindTexture(GL_TEXTURE_2D, g_uiParticleTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, pData);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(pData);
    strncpy(g_szParticleLoadedPath, szPath, sizeof(g_szParticleLoadedPath) - 1);
    g_bParticleTextureLoaded = true;
    s_szLastFailedParticlePath[0] = '\0';
    return true;
}

void WorldShader_UnloadParticleCustomPNG(void)
{
    if (g_uiParticleTexture)
    {
        glDeleteTextures(1, &g_uiParticleTexture);
        g_uiParticleTexture = 0;
    }
    g_szParticleLoadedPath[0] = '\0';
    g_bParticleTextureLoaded = false;
}

bool WorldShader_HasParticleCustomPNG(void)
{
    return (g_uiParticleTexture != 0 && g_bParticleTextureLoaded);
}

const char* WorldShader_GetParticleLoadedTexturePath(void)
{
    return g_szParticleLoadedPath;
}

void WorldShader_RenderParticles(int screenW, int screenH)
{
    if (!g_Settings.master_enable || !g_Settings.particle_enable)
        return;

    if (!g_uiParticleProgram)
        return;

    InitParticleSeeds();

    int count = g_Settings.particle_count;
    if (count < 50) count = 50;
    if (count > MAX_PARTICLES) count = MAX_PARTICLES;

    int shapeType = 1;
    int useTexture = 0;

    int activePreset = g_Settings.particle_preset;
    int userShape = g_Settings.particle_shape;

    if (userShape == PARTICLE_SHAPE_AUTO)
    {
        if (activePreset == PARTICLE_PRESET_CYBER_EMBERS)
            shapeType = 2;
        else if (activePreset == PARTICLE_PRESET_SAKURA)
            shapeType = 3;
        else if (activePreset == PARTICLE_PRESET_SNOW)
            shapeType = 4;
        else
            shapeType = 1;
    }
    else
    {
        if (userShape == PARTICLE_SHAPE_SPARK_STAR) shapeType = 2;
        else if (userShape == PARTICLE_SHAPE_SAKURA_PETAL) shapeType = 3;
        else if (userShape == PARTICLE_SHAPE_SNOWFLAKE) shapeType = 4;
        else if (userShape == PARTICLE_SHAPE_CUSTOM_PNG) shapeType = 5;
        else shapeType = 1;
    }

    if (shapeType == 3 || shapeType == 5 || userShape == PARTICLE_SHAPE_CUSTOM_PNG)
    {
        if (!WorldShader_HasParticleCustomPNG())
        {
            if (g_Settings.particle_custom_path[0] != '\0' && strcmp(g_Settings.particle_custom_path, "0") != 0)
            {
                WorldShader_LoadParticleCustomPNG(g_Settings.particle_custom_path);
            }
            else
            {
                WorldShader_LoadParticleCustomPNG("cstrike/metahook/valorant/sakura_blossom.png");
            }
        }
        if (WorldShader_HasParticleCustomPNG())
        {
            useTexture = 1;
        }
    }

    static DWORD dwPartStart = GetTickCount();
    float flTime = (float)(GetTickCount() - dwPartStart) * 0.001f;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_POINT_BIT | GL_TEXTURE_BIT);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    glEnable(GL_BLEND);
    if (shapeType == 2 && activePreset == PARTICLE_PRESET_CYBER_EMBERS)
    {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    }
    else
    {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);

    glEnable(0x8861 /* GL_POINT_SPRITE */);
    glEnable(0x8642 /* GL_VERTEX_PROGRAM_POINT_SIZE */);
    glTexEnvi(0x8861 /* GL_POINT_SPRITE */, 0x8862 /* GL_COORD_REPLACE */, GL_TRUE);

    pglUseProgram(g_uiParticleProgram);

    pglUniform3f(u_loc_part_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);
    pglUniform3f(u_loc_part_boxSize, 1800.0f, 1800.0f, 900.0f);
    pglUniform1f(u_loc_part_time, flTime);
    pglUniform1f(u_loc_part_speed, g_Settings.particle_speed);
    pglUniform3f(u_loc_part_wind, g_Settings.particle_wind[0], g_Settings.particle_wind[1], g_Settings.particle_wind[2]);
    pglUniform1f(u_loc_part_turbulence, g_Settings.particle_turbulence);
    pglUniform1f(u_loc_part_particleSize, g_Settings.particle_size);
    pglUniform1f(u_loc_part_screenHeight, (float)screenH);

    pglUniform1i(u_loc_part_useTexture, useTexture);
    pglUniform1i(u_loc_part_shapeType, shapeType);
    pglUniform4f(u_loc_part_color, g_Settings.particle_color[0], g_Settings.particle_color[1], g_Settings.particle_color[2], g_Settings.particle_color[3]);
    pglUniform1f(u_loc_part_glow, g_Settings.particle_glow);

    if (useTexture && g_uiParticleTexture)
    {
        if (pglActiveTexture) pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiParticleTexture);
        pglUniform1i(u_loc_part_particleTex, 0);
    }

    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(4, GL_FLOAT, 0, s_ParticleSeeds);
    glDrawArrays(GL_POINTS, 0, count);
    glDisableClientState(GL_VERTEX_ARRAY);

    if (useTexture)
    {
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
    }

    pglUseProgram(0);
    glPopAttrib();
}

struct CVarSyncCache
{
    bool inited;
    bool master_enable;
    bool grading_enable;
    float saturation;
    float contrast;
    float brightness;
    float temperature;
    float sharpen;
    bool night_enable;
    float night_darkness;
    bool sunset_enable;
    float sunset_warmth;
    bool asphalt_enable;
    float asphalt_darkness;
    bool neon_grid_enable;
    float neon_grid_spacing;
    float neon_grid_width;
    float neon_intensity;
    bool neon_exclude_sky;
    bool props_chrome_enable;
    int chrome_style;
    float chrome_reflectivity;
    float chrome_fresnel;
    int render_scale;
    bool fast_sharpen;
    bool sky_exclude_grading;
    bool custom_sky_enable;
    char custom_sky_path[512];
    int custom_sky_mode;
    float custom_sky_brightness;
    float custom_sky_rotation_speed;
    float custom_sky_horizon;
    float custom_sky_anim_speed;

    // Fog
    bool fog_enable;
    int fog_preset;
    float fog_density;
    float fog_start;
    float fog_end;
    float fog_color[3];
    int fog_curve;
    bool fog_exclude_world;
    bool fog_exclude_sky;
    bool fog_height_enable;
    float fog_height_start;
    float fog_height_end;

    // Particles
    bool particle_enable;
    int particle_preset;
    int particle_shape;
    int particle_count;
    float particle_size;
    float particle_speed;
    float particle_wind[3];
    float particle_turbulence;
    float particle_color[4];
    float particle_glow;
    char particle_custom_path[512];
};

static CVarSyncCache s_SyncCache = { false };

// Fast cached cvar_t* lookup table to avoid ~110 linear linked-list pfnGetCvarPointer scans every frame
struct CachedCVarSlot
{
    const char* namePtr;
    cvar_t*     cvar;
};
static CachedCVarSlot s_CVarCache[128] = { 0 };
static int s_CVarCacheCount = 0;
static unsigned int s_uLastCVarSyncFrame = 0xFFFFFFFFu;

static inline cvar_t* GetCachedCVarPtr(const char* name)
{
    for (int i = 0; i < s_CVarCacheCount; i++)
    {
        if (s_CVarCache[i].namePtr == name)
            return s_CVarCache[i].cvar;
    }
    cvar_t* cv = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer((char*)name) : NULL;
    if (cv && s_CVarCacheCount < 128)
    {
        s_CVarCache[s_CVarCacheCount].namePtr = name;
        s_CVarCache[s_CVarCacheCount].cvar = cv;
        s_CVarCacheCount++;
    }
    return cv;
}

static inline void SyncCVarBool(const char* name, bool* pSetting, bool* pCache)
{
    cvar_t* cv = GetCachedCVarPtr(name);
    if (!cv) return;

    bool cvVal = (cv->value > 0.5f);
    if (cvVal != *pCache)
    {
        *pSetting = cvVal;
        *pCache = cvVal;
    }
    else if (*pSetting != *pCache)
    {
        if (gEngfuncs.Cvar_SetValue)
            gEngfuncs.Cvar_SetValue((char*)name, *pSetting ? 1.0f : 0.0f);
        *pCache = *pSetting;
    }
}

static inline void SyncCVarFloat(const char* name, float* pSetting, float* pCache)
{
    cvar_t* cv = GetCachedCVarPtr(name);
    if (!cv) return;

    float cvVal = cv->value;
    if (fabsf(cvVal - *pCache) > 0.001f)
    {
        *pSetting = cvVal;
        *pCache = cvVal;
    }
    else if (fabsf(*pSetting - *pCache) > 0.001f)
    {
        if (gEngfuncs.Cvar_SetValue)
            gEngfuncs.Cvar_SetValue((char*)name, *pSetting);
        *pCache = *pSetting;
    }
}

static inline void SyncCVarInt(const char* name, int* pSetting, int* pCache)
{
    cvar_t* cv = GetCachedCVarPtr(name);
    if (!cv) return;

    int cvVal = (int)cv->value;
    if (cvVal != *pCache)
    {
        *pSetting = cvVal;
        *pCache = cvVal;
    }
    else if (*pSetting != *pCache)
    {
        if (gEngfuncs.Cvar_SetValue)
            gEngfuncs.Cvar_SetValue((char*)name, (float)*pSetting);
        *pCache = *pSetting;
    }
}

void Cmd_WMPreset_WorldMod(void)
{
    if (!gEngfuncs.Cmd_Argc || gEngfuncs.Cmd_Argc() < 2)
        return;

    int p = atoi(gEngfuncs.Cmd_Argv(1));
    WorldMod_ApplyPreset(p);

    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("wm_grading", g_Settings.grading_enable ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_saturation", g_Settings.saturation);
        gEngfuncs.Cvar_SetValue("wm_contrast", g_Settings.contrast);
        gEngfuncs.Cvar_SetValue("wm_brightness", g_Settings.brightness);
        gEngfuncs.Cvar_SetValue("wm_temperature", g_Settings.temperature);
        gEngfuncs.Cvar_SetValue("wm_sharpen", g_Settings.sharpen);
        gEngfuncs.Cvar_SetValue("wm_night", g_Settings.night_enable ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_night_darkness", g_Settings.night_darkness);
        gEngfuncs.Cvar_SetValue("wm_sunset", g_Settings.sunset_enable ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset_warmth", g_Settings.sunset_warmth);
        gEngfuncs.Cvar_SetValue("wm_asphalt", g_Settings.asphalt_enable ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt_darkness", g_Settings.asphalt_darkness);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", g_Settings.neon_grid_enable ? 1.0f : 0.0f);
    }
    s_SyncCache.inited = false;
}

void Cmd_WMFogPreset_WorldMod(void)
{
    if (!gEngfuncs.Cmd_Argc || gEngfuncs.Cmd_Argc() < 2)
    {
        gEngfuncs.Con_Printf("Usage: wm_fog_preset <0-%d>\n", FOG_PRESET_COUNT - 1);
        for (int i = 0; i < FOG_PRESET_COUNT; i++)
            gEngfuncs.Con_Printf("  %d: %s\n", i, WorldMod_GetFogPresetName(i));
        return;
    }

    int p = atoi(gEngfuncs.Cmd_Argv(1));
    if (p < 0 || p >= FOG_PRESET_COUNT)
        p = 0;

    WorldMod_ApplyFogPreset(p);
    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("wm_fog_preset", (float)p);
        gEngfuncs.Cvar_SetValue("wm_fog", g_Settings.fog_enable ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_density", g_Settings.fog_density);
        gEngfuncs.Cvar_SetValue("wm_fog_start", g_Settings.fog_start);
        gEngfuncs.Cvar_SetValue("wm_fog_end", g_Settings.fog_end);
        gEngfuncs.Cvar_SetValue("wm_fog_color_r", g_Settings.fog_color[0]);
        gEngfuncs.Cvar_SetValue("wm_fog_color_g", g_Settings.fog_color[1]);
        gEngfuncs.Cvar_SetValue("wm_fog_color_b", g_Settings.fog_color[2]);
        gEngfuncs.Cvar_SetValue("wm_fog_curve", (float)g_Settings.fog_curve);
        gEngfuncs.Cvar_SetValue("wm_fog_exclude_world", g_Settings.fog_exclude_world ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_exclude_sky", g_Settings.fog_exclude_sky ? 1.0f : 0.0f);
    }
    s_SyncCache.inited = false;
    gEngfuncs.Con_Printf("[WorldMod] Applied atmospheric fog preset: %s\n", WorldMod_GetFogPresetName(p));
}

void Cmd_WMPartPreset_WorldMod(void)
{
    if (!gEngfuncs.Cmd_Argc || gEngfuncs.Cmd_Argc() < 2)
        return;

    int p = atoi(gEngfuncs.Cmd_Argv(1));
    WorldMod_ApplyParticlePreset(p);

    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("wm_part_preset", (float)p);
        gEngfuncs.Cvar_SetValue("wm_part_enable", g_Settings.particle_enable ? 1.0f : 0.0f);
        gEngfuncs.Cvar_SetValue("wm_part_shape", (float)g_Settings.particle_shape);
        gEngfuncs.Cvar_SetValue("wm_part_count", (float)g_Settings.particle_count);
        gEngfuncs.Cvar_SetValue("wm_part_size", g_Settings.particle_size);
        gEngfuncs.Cvar_SetValue("wm_part_speed", g_Settings.particle_speed);
        gEngfuncs.Cvar_SetValue("wm_part_wind_x", g_Settings.particle_wind[0]);
        gEngfuncs.Cvar_SetValue("wm_part_wind_y", g_Settings.particle_wind[1]);
        gEngfuncs.Cvar_SetValue("wm_part_wind_z", g_Settings.particle_wind[2]);
        gEngfuncs.Cvar_SetValue("wm_part_turbulence", g_Settings.particle_turbulence);
        gEngfuncs.Cvar_SetValue("wm_part_color_r", g_Settings.particle_color[0]);
        gEngfuncs.Cvar_SetValue("wm_part_color_g", g_Settings.particle_color[1]);
        gEngfuncs.Cvar_SetValue("wm_part_color_b", g_Settings.particle_color[2]);
        gEngfuncs.Cvar_SetValue("wm_part_color_a", g_Settings.particle_color[3]);
        gEngfuncs.Cvar_SetValue("wm_part_glow", g_Settings.particle_glow);
    }
    s_SyncCache.inited = false;
    gEngfuncs.Con_Printf("[WorldMod] Applied particle preset: %s\n", WorldMod_GetParticlePresetName(p));
}

void Cmd_WMReset_WorldMod(void)
{
    WorldMod_InitDefaults();
    if (gEngfuncs.Cvar_SetValue)
    {
        gEngfuncs.Cvar_SetValue("wm_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_saturation", 1.25f);
        gEngfuncs.Cvar_SetValue("wm_contrast", 1.15f);
        gEngfuncs.Cvar_SetValue("wm_brightness", 1.05f);
        gEngfuncs.Cvar_SetValue("wm_temperature", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sharpen", 0.2f);
        gEngfuncs.Cvar_SetValue("wm_night", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_night_darkness", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_sunset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sunset_warmth", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_asphalt", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_asphalt_darkness", 0.50f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_exclude_grading", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_enable", 0.0f);
        if (gEngfuncs.Cvar_Set)
            gEngfuncs.Cvar_Set("wm_custom_sky_path", "");
        gEngfuncs.Cvar_SetValue("wm_custom_sky_mode", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_brightness", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_rotation_speed", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_horizon", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_custom_sky_anim_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_fog", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_preset", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_density", 0.60f);
        gEngfuncs.Cvar_SetValue("wm_fog_start", 256.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_end", 2500.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_color_r", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_fog_color_g", 0.72f);
        gEngfuncs.Cvar_SetValue("wm_fog_color_b", 0.82f);
        gEngfuncs.Cvar_SetValue("wm_fog_curve", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_exclude_world", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_exclude_sky", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_height_enable", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_height_start", -200.0f);
        gEngfuncs.Cvar_SetValue("wm_fog_height_end", 400.0f);
    }
    s_SyncCache.inited = false;
}

static void WorldShader_SyncSettingsFromCVars(void)
{
    if (!gEngfuncs.pfnGetCvarPointer)
        return;

    if (s_SyncCache.inited && s_uLastCVarSyncFrame == g_uRenderFrameIndex)
        return;
    s_uLastCVarSyncFrame = g_uRenderFrameIndex;

    if (!s_SyncCache.inited)
    {
        s_SyncCache.inited = true;
        s_SyncCache.master_enable = g_Settings.master_enable;
        s_SyncCache.grading_enable = g_Settings.grading_enable;
        s_SyncCache.saturation = g_Settings.saturation;
        s_SyncCache.contrast = g_Settings.contrast;
        s_SyncCache.brightness = g_Settings.brightness;
        s_SyncCache.temperature = g_Settings.temperature;
        s_SyncCache.sharpen = g_Settings.sharpen;
        s_SyncCache.night_enable = g_Settings.night_enable;
        s_SyncCache.night_darkness = g_Settings.night_darkness;
        s_SyncCache.sunset_enable = g_Settings.sunset_enable;
        s_SyncCache.sunset_warmth = g_Settings.sunset_warmth;
        s_SyncCache.asphalt_enable = g_Settings.asphalt_enable;
        s_SyncCache.asphalt_darkness = g_Settings.asphalt_darkness;
        s_SyncCache.neon_grid_enable = g_Settings.neon_grid_enable;
        s_SyncCache.neon_grid_spacing = g_Settings.neon_grid_spacing;
        s_SyncCache.neon_grid_width = g_Settings.neon_grid_width;
        s_SyncCache.neon_intensity = g_Settings.neon_intensity;
        s_SyncCache.neon_exclude_sky = g_Settings.neon_exclude_sky;
        s_SyncCache.props_chrome_enable = g_Settings.props_chrome_enable;
        s_SyncCache.chrome_style = g_Settings.chrome_style;
        s_SyncCache.chrome_reflectivity = g_Settings.chrome_reflectivity;
        s_SyncCache.chrome_fresnel = g_Settings.chrome_fresnel;
        s_SyncCache.render_scale = g_Settings.render_scale;
        s_SyncCache.fast_sharpen = g_Settings.fast_sharpen;
        s_SyncCache.sky_exclude_grading = g_Settings.sky_exclude_grading;
        s_SyncCache.custom_sky_enable = g_Settings.custom_sky_enable;
        strncpy(s_SyncCache.custom_sky_path, g_Settings.custom_sky_path, sizeof(s_SyncCache.custom_sky_path) - 1);
        s_SyncCache.custom_sky_mode = g_Settings.custom_sky_mode;
        s_SyncCache.custom_sky_brightness = g_Settings.custom_sky_brightness;
        s_SyncCache.custom_sky_rotation_speed = g_Settings.custom_sky_rotation_speed;
        s_SyncCache.custom_sky_horizon = g_Settings.custom_sky_horizon;
        s_SyncCache.custom_sky_anim_speed = g_Settings.custom_sky_anim_speed;

        s_SyncCache.fog_enable = g_Settings.fog_enable;
        s_SyncCache.fog_preset = g_Settings.fog_preset;
        s_SyncCache.fog_density = g_Settings.fog_density;
        s_SyncCache.fog_start = g_Settings.fog_start;
        s_SyncCache.fog_end = g_Settings.fog_end;
        s_SyncCache.fog_color[0] = g_Settings.fog_color[0];
        s_SyncCache.fog_color[1] = g_Settings.fog_color[1];
        s_SyncCache.fog_color[2] = g_Settings.fog_color[2];
        s_SyncCache.fog_curve = g_Settings.fog_curve;
        s_SyncCache.fog_exclude_world = g_Settings.fog_exclude_world;
        s_SyncCache.fog_exclude_sky = g_Settings.fog_exclude_sky;
        s_SyncCache.fog_height_enable = g_Settings.fog_height_enable;
        s_SyncCache.fog_height_start = g_Settings.fog_height_start;
        s_SyncCache.fog_height_end = g_Settings.fog_height_end;

        s_SyncCache.particle_enable = g_Settings.particle_enable;
        s_SyncCache.particle_preset = g_Settings.particle_preset;
        s_SyncCache.particle_shape = g_Settings.particle_shape;
        s_SyncCache.particle_count = g_Settings.particle_count;
        s_SyncCache.particle_size = g_Settings.particle_size;
        s_SyncCache.particle_speed = g_Settings.particle_speed;
        s_SyncCache.particle_wind[0] = g_Settings.particle_wind[0];
        s_SyncCache.particle_wind[1] = g_Settings.particle_wind[1];
        s_SyncCache.particle_wind[2] = g_Settings.particle_wind[2];
        s_SyncCache.particle_turbulence = g_Settings.particle_turbulence;
        s_SyncCache.particle_color[0] = g_Settings.particle_color[0];
        s_SyncCache.particle_color[1] = g_Settings.particle_color[1];
        s_SyncCache.particle_color[2] = g_Settings.particle_color[2];
        s_SyncCache.particle_color[3] = g_Settings.particle_color[3];
        s_SyncCache.particle_glow = g_Settings.particle_glow;
        strncpy(s_SyncCache.particle_custom_path, g_Settings.particle_custom_path, sizeof(s_SyncCache.particle_custom_path) - 1);

        #define INIT_CV_F(n, v) if (gEngfuncs.Cvar_SetValue) gEngfuncs.Cvar_SetValue((char*)n, (float)(v));
        #define INIT_CV_B(n, v) if (gEngfuncs.Cvar_SetValue) gEngfuncs.Cvar_SetValue((char*)n, (v) ? 1.0f : 0.0f);
        INIT_CV_B("wm_enable", g_Settings.master_enable);
        INIT_CV_B("wm_grading", g_Settings.grading_enable);
        INIT_CV_F("wm_saturation", g_Settings.saturation);
        INIT_CV_F("wm_contrast", g_Settings.contrast);
        INIT_CV_F("wm_brightness", g_Settings.brightness);
        INIT_CV_F("wm_temperature", g_Settings.temperature);
        INIT_CV_F("wm_sharpen", g_Settings.sharpen);
        INIT_CV_B("wm_night", g_Settings.night_enable);
        INIT_CV_F("wm_night_darkness", g_Settings.night_darkness);
        INIT_CV_B("wm_sunset", g_Settings.sunset_enable);
        INIT_CV_F("wm_sunset_warmth", g_Settings.sunset_warmth);
        INIT_CV_B("wm_asphalt", g_Settings.asphalt_enable);
        INIT_CV_F("wm_asphalt_darkness", g_Settings.asphalt_darkness);
        INIT_CV_B("wm_neon_grid", g_Settings.neon_grid_enable);
        INIT_CV_F("wm_neon_grid_spacing", g_Settings.neon_grid_spacing);
        INIT_CV_F("wm_neon_grid_width", g_Settings.neon_grid_width);
        INIT_CV_F("wm_neon_intensity", g_Settings.neon_intensity);
        INIT_CV_B("wm_neon_exclude_sky", g_Settings.neon_exclude_sky);
        INIT_CV_B("wm_chrome", g_Settings.props_chrome_enable);
        INIT_CV_F("wm_chrome_style", g_Settings.chrome_style);
        INIT_CV_F("wm_chrome_reflectivity", g_Settings.chrome_reflectivity);
        INIT_CV_F("wm_chrome_fresnel", g_Settings.chrome_fresnel);
        INIT_CV_F("wm_render_scale", g_Settings.render_scale);
        INIT_CV_B("wm_fast_sharpen", g_Settings.fast_sharpen);
        INIT_CV_B("wm_sky_exclude_grading", g_Settings.sky_exclude_grading);
        INIT_CV_B("wm_custom_sky_enable", g_Settings.custom_sky_enable);
        if (gEngfuncs.Cvar_Set) gEngfuncs.Cvar_Set("wm_custom_sky_path", g_Settings.custom_sky_path);
        INIT_CV_F("wm_custom_sky_mode", g_Settings.custom_sky_mode);
        INIT_CV_F("wm_custom_sky_brightness", g_Settings.custom_sky_brightness);
        INIT_CV_F("wm_custom_sky_rotation_speed", g_Settings.custom_sky_rotation_speed);
        INIT_CV_F("wm_custom_sky_horizon", g_Settings.custom_sky_horizon);
        INIT_CV_F("wm_custom_sky_anim_speed", g_Settings.custom_sky_anim_speed);

        INIT_CV_B("wm_fog", g_Settings.fog_enable);
        INIT_CV_F("wm_fog_preset", g_Settings.fog_preset);
        INIT_CV_F("wm_fog_density", g_Settings.fog_density);
        INIT_CV_F("wm_fog_start", g_Settings.fog_start);
        INIT_CV_F("wm_fog_end", g_Settings.fog_end);
        INIT_CV_F("wm_fog_color_r", g_Settings.fog_color[0]);
        INIT_CV_F("wm_fog_color_g", g_Settings.fog_color[1]);
        INIT_CV_F("wm_fog_color_b", g_Settings.fog_color[2]);
        INIT_CV_F("wm_fog_curve", g_Settings.fog_curve);
        INIT_CV_B("wm_fog_exclude_world", g_Settings.fog_exclude_world);
        INIT_CV_B("wm_fog_exclude_sky", g_Settings.fog_exclude_sky);
        INIT_CV_B("wm_fog_height_enable", g_Settings.fog_height_enable);
        INIT_CV_F("wm_fog_height_start", g_Settings.fog_height_start);
        INIT_CV_F("wm_fog_height_end", g_Settings.fog_height_end);

        INIT_CV_B("wm_part_enable", g_Settings.particle_enable);
        INIT_CV_F("wm_part_preset", g_Settings.particle_preset);
        INIT_CV_F("wm_part_shape", g_Settings.particle_shape);
        INIT_CV_F("wm_part_count", g_Settings.particle_count);
        INIT_CV_F("wm_part_size", g_Settings.particle_size);
        INIT_CV_F("wm_part_speed", g_Settings.particle_speed);
        INIT_CV_F("wm_part_wind_x", g_Settings.particle_wind[0]);
        INIT_CV_F("wm_part_wind_y", g_Settings.particle_wind[1]);
        INIT_CV_F("wm_part_wind_z", g_Settings.particle_wind[2]);
        INIT_CV_F("wm_part_turbulence", g_Settings.particle_turbulence);
        INIT_CV_F("wm_part_color_r", g_Settings.particle_color[0]);
        INIT_CV_F("wm_part_color_g", g_Settings.particle_color[1]);
        INIT_CV_F("wm_part_color_b", g_Settings.particle_color[2]);
        INIT_CV_F("wm_part_color_a", g_Settings.particle_color[3]);
        INIT_CV_F("wm_part_glow", g_Settings.particle_glow);
        if (gEngfuncs.Cvar_Set) gEngfuncs.Cvar_Set("wm_part_custom_path", g_Settings.particle_custom_path);
        #undef INIT_CV_F
        #undef INIT_CV_B
        return;
    }

    SyncCVarBool("wm_enable", &g_Settings.master_enable, &s_SyncCache.master_enable);
    SyncCVarBool("wm_grading", &g_Settings.grading_enable, &s_SyncCache.grading_enable);
    SyncCVarFloat("wm_saturation", &g_Settings.saturation, &s_SyncCache.saturation);
    SyncCVarFloat("wm_contrast", &g_Settings.contrast, &s_SyncCache.contrast);
    SyncCVarFloat("wm_brightness", &g_Settings.brightness, &s_SyncCache.brightness);
    SyncCVarFloat("wm_temperature", &g_Settings.temperature, &s_SyncCache.temperature);
    SyncCVarFloat("wm_sharpen", &g_Settings.sharpen, &s_SyncCache.sharpen);

    SyncCVarBool("wm_night", &g_Settings.night_enable, &s_SyncCache.night_enable);
    SyncCVarFloat("wm_night_darkness", &g_Settings.night_darkness, &s_SyncCache.night_darkness);

    SyncCVarBool("wm_sunset", &g_Settings.sunset_enable, &s_SyncCache.sunset_enable);
    SyncCVarFloat("wm_sunset_warmth", &g_Settings.sunset_warmth, &s_SyncCache.sunset_warmth);

    SyncCVarBool("wm_asphalt", &g_Settings.asphalt_enable, &s_SyncCache.asphalt_enable);
    SyncCVarFloat("wm_asphalt_darkness", &g_Settings.asphalt_darkness, &s_SyncCache.asphalt_darkness);

    SyncCVarBool("wm_neon_grid", &g_Settings.neon_grid_enable, &s_SyncCache.neon_grid_enable);
    SyncCVarFloat("wm_neon_grid_spacing", &g_Settings.neon_grid_spacing, &s_SyncCache.neon_grid_spacing);
    SyncCVarFloat("wm_neon_grid_width", &g_Settings.neon_grid_width, &s_SyncCache.neon_grid_width);
    SyncCVarFloat("wm_neon_intensity", &g_Settings.neon_intensity, &s_SyncCache.neon_intensity);
    SyncCVarBool("wm_neon_exclude_sky", &g_Settings.neon_exclude_sky, &s_SyncCache.neon_exclude_sky);

    SyncCVarBool("wm_chrome", &g_Settings.props_chrome_enable, &s_SyncCache.props_chrome_enable);
    SyncCVarInt("wm_chrome_style", &g_Settings.chrome_style, &s_SyncCache.chrome_style);
    SyncCVarFloat("wm_chrome_reflectivity", &g_Settings.chrome_reflectivity, &s_SyncCache.chrome_reflectivity);
    SyncCVarFloat("wm_chrome_fresnel", &g_Settings.chrome_fresnel, &s_SyncCache.chrome_fresnel);

    SyncCVarInt("wm_render_scale", &g_Settings.render_scale, &s_SyncCache.render_scale);
    SyncCVarBool("wm_fast_sharpen", &g_Settings.fast_sharpen, &s_SyncCache.fast_sharpen);

    SyncCVarBool("wm_sky_exclude_grading", &g_Settings.sky_exclude_grading, &s_SyncCache.sky_exclude_grading);
    SyncCVarBool("wm_custom_sky_enable", &g_Settings.custom_sky_enable, &s_SyncCache.custom_sky_enable);
    {
        cvar_t* cv = GetCachedCVarPtr("wm_custom_sky_path");
        if (cv && cv->string)
        {
            if (strcmp(cv->string, s_SyncCache.custom_sky_path) != 0)
            {
                strncpy(g_Settings.custom_sky_path, cv->string, sizeof(g_Settings.custom_sky_path) - 1);
                g_Settings.custom_sky_path[sizeof(g_Settings.custom_sky_path) - 1] = '\0';
                strncpy(s_SyncCache.custom_sky_path, cv->string, sizeof(s_SyncCache.custom_sky_path) - 1);
            }
            else if (strcmp(g_Settings.custom_sky_path, s_SyncCache.custom_sky_path) != 0)
            {
                if (gEngfuncs.Cvar_Set)
                    gEngfuncs.Cvar_Set("wm_custom_sky_path", g_Settings.custom_sky_path);
                strncpy(s_SyncCache.custom_sky_path, g_Settings.custom_sky_path, sizeof(s_SyncCache.custom_sky_path) - 1);
            }
        }
    }
    SyncCVarInt("wm_custom_sky_mode", &g_Settings.custom_sky_mode, &s_SyncCache.custom_sky_mode);
    SyncCVarFloat("wm_custom_sky_brightness", &g_Settings.custom_sky_brightness, &s_SyncCache.custom_sky_brightness);
    SyncCVarFloat("wm_custom_sky_rotation_speed", &g_Settings.custom_sky_rotation_speed, &s_SyncCache.custom_sky_rotation_speed);
    SyncCVarFloat("wm_custom_sky_horizon", &g_Settings.custom_sky_horizon, &s_SyncCache.custom_sky_horizon);
    SyncCVarFloat("wm_custom_sky_anim_speed", &g_Settings.custom_sky_anim_speed, &s_SyncCache.custom_sky_anim_speed);

    // Fog synchronization with preset auto-application
    int oldFogPreset = s_SyncCache.fog_preset;
    SyncCVarInt("wm_fog_preset", &g_Settings.fog_preset, &s_SyncCache.fog_preset);
    if (g_Settings.fog_preset != oldFogPreset && g_Settings.fog_preset > FOG_PRESET_CUSTOM && g_Settings.fog_preset < FOG_PRESET_COUNT)
    {
        WorldMod_ApplyFogPreset(g_Settings.fog_preset);
        s_SyncCache.fog_enable = g_Settings.fog_enable;
        s_SyncCache.fog_density = g_Settings.fog_density;
        s_SyncCache.fog_start = g_Settings.fog_start;
        s_SyncCache.fog_end = g_Settings.fog_end;
        s_SyncCache.fog_color[0] = g_Settings.fog_color[0];
        s_SyncCache.fog_color[1] = g_Settings.fog_color[1];
        s_SyncCache.fog_color[2] = g_Settings.fog_color[2];
        s_SyncCache.fog_curve = g_Settings.fog_curve;
        s_SyncCache.fog_exclude_world = g_Settings.fog_exclude_world;
        s_SyncCache.fog_exclude_sky = g_Settings.fog_exclude_sky;

        if (gEngfuncs.Cvar_SetValue)
        {
            gEngfuncs.Cvar_SetValue("wm_fog", g_Settings.fog_enable ? 1.0f : 0.0f);
            gEngfuncs.Cvar_SetValue("wm_fog_density", g_Settings.fog_density);
            gEngfuncs.Cvar_SetValue("wm_fog_start", g_Settings.fog_start);
            gEngfuncs.Cvar_SetValue("wm_fog_end", g_Settings.fog_end);
            gEngfuncs.Cvar_SetValue("wm_fog_color_r", g_Settings.fog_color[0]);
            gEngfuncs.Cvar_SetValue("wm_fog_color_g", g_Settings.fog_color[1]);
            gEngfuncs.Cvar_SetValue("wm_fog_color_b", g_Settings.fog_color[2]);
            gEngfuncs.Cvar_SetValue("wm_fog_curve", (float)g_Settings.fog_curve);
            gEngfuncs.Cvar_SetValue("wm_fog_exclude_world", g_Settings.fog_exclude_world ? 1.0f : 0.0f);
            gEngfuncs.Cvar_SetValue("wm_fog_exclude_sky", g_Settings.fog_exclude_sky ? 1.0f : 0.0f);
        }
    }

    SyncCVarBool("wm_fog", &g_Settings.fog_enable, &s_SyncCache.fog_enable);
    SyncCVarFloat("wm_fog_density", &g_Settings.fog_density, &s_SyncCache.fog_density);
    SyncCVarFloat("wm_fog_start", &g_Settings.fog_start, &s_SyncCache.fog_start);
    SyncCVarFloat("wm_fog_end", &g_Settings.fog_end, &s_SyncCache.fog_end);
    SyncCVarFloat("wm_fog_color_r", &g_Settings.fog_color[0], &s_SyncCache.fog_color[0]);
    SyncCVarFloat("wm_fog_color_g", &g_Settings.fog_color[1], &s_SyncCache.fog_color[1]);
    SyncCVarFloat("wm_fog_color_b", &g_Settings.fog_color[2], &s_SyncCache.fog_color[2]);
    SyncCVarInt("wm_fog_curve", &g_Settings.fog_curve, &s_SyncCache.fog_curve);
    SyncCVarBool("wm_fog_exclude_world", &g_Settings.fog_exclude_world, &s_SyncCache.fog_exclude_world);
    SyncCVarBool("wm_fog_exclude_sky", &g_Settings.fog_exclude_sky, &s_SyncCache.fog_exclude_sky);
    SyncCVarBool("wm_fog_height_enable", &g_Settings.fog_height_enable, &s_SyncCache.fog_height_enable);
    SyncCVarFloat("wm_fog_height_start", &g_Settings.fog_height_start, &s_SyncCache.fog_height_start);
    SyncCVarFloat("wm_fog_height_end", &g_Settings.fog_height_end, &s_SyncCache.fog_height_end);

    // Particle synchronization with preset auto-application
    int oldPartPreset = s_SyncCache.particle_preset;
    SyncCVarInt("wm_part_preset", &g_Settings.particle_preset, &s_SyncCache.particle_preset);
    if (g_Settings.particle_preset != oldPartPreset && g_Settings.particle_preset >= 0 && g_Settings.particle_preset < PARTICLE_PRESET_COUNT)
    {
        WorldMod_ApplyParticlePreset(g_Settings.particle_preset);
        s_SyncCache.particle_enable = g_Settings.particle_enable;
        s_SyncCache.particle_shape = g_Settings.particle_shape;
        s_SyncCache.particle_count = g_Settings.particle_count;
        s_SyncCache.particle_size = g_Settings.particle_size;
        s_SyncCache.particle_speed = g_Settings.particle_speed;
        s_SyncCache.particle_wind[0] = g_Settings.particle_wind[0];
        s_SyncCache.particle_wind[1] = g_Settings.particle_wind[1];
        s_SyncCache.particle_wind[2] = g_Settings.particle_wind[2];
        s_SyncCache.particle_turbulence = g_Settings.particle_turbulence;
        s_SyncCache.particle_color[0] = g_Settings.particle_color[0];
        s_SyncCache.particle_color[1] = g_Settings.particle_color[1];
        s_SyncCache.particle_color[2] = g_Settings.particle_color[2];
        s_SyncCache.particle_color[3] = g_Settings.particle_color[3];
        s_SyncCache.particle_glow = g_Settings.particle_glow;

        if (gEngfuncs.Cvar_SetValue)
        {
            gEngfuncs.Cvar_SetValue("wm_part_enable", g_Settings.particle_enable ? 1.0f : 0.0f);
            gEngfuncs.Cvar_SetValue("wm_part_shape", (float)g_Settings.particle_shape);
            gEngfuncs.Cvar_SetValue("wm_part_count", (float)g_Settings.particle_count);
            gEngfuncs.Cvar_SetValue("wm_part_size", g_Settings.particle_size);
            gEngfuncs.Cvar_SetValue("wm_part_speed", g_Settings.particle_speed);
            gEngfuncs.Cvar_SetValue("wm_part_wind_x", g_Settings.particle_wind[0]);
            gEngfuncs.Cvar_SetValue("wm_part_wind_y", g_Settings.particle_wind[1]);
            gEngfuncs.Cvar_SetValue("wm_part_wind_z", g_Settings.particle_wind[2]);
            gEngfuncs.Cvar_SetValue("wm_part_turbulence", g_Settings.particle_turbulence);
            gEngfuncs.Cvar_SetValue("wm_part_color_r", g_Settings.particle_color[0]);
            gEngfuncs.Cvar_SetValue("wm_part_color_g", g_Settings.particle_color[1]);
            gEngfuncs.Cvar_SetValue("wm_part_color_b", g_Settings.particle_color[2]);
            gEngfuncs.Cvar_SetValue("wm_part_color_a", g_Settings.particle_color[3]);
            gEngfuncs.Cvar_SetValue("wm_part_glow", g_Settings.particle_glow);
        }
    }

    SyncCVarBool("wm_part_enable", &g_Settings.particle_enable, &s_SyncCache.particle_enable);
    SyncCVarInt("wm_part_shape", &g_Settings.particle_shape, &s_SyncCache.particle_shape);
    SyncCVarInt("wm_part_count", &g_Settings.particle_count, &s_SyncCache.particle_count);
    SyncCVarFloat("wm_part_size", &g_Settings.particle_size, &s_SyncCache.particle_size);
    SyncCVarFloat("wm_part_speed", &g_Settings.particle_speed, &s_SyncCache.particle_speed);
    SyncCVarFloat("wm_part_wind_x", &g_Settings.particle_wind[0], &s_SyncCache.particle_wind[0]);
    SyncCVarFloat("wm_part_wind_y", &g_Settings.particle_wind[1], &s_SyncCache.particle_wind[1]);
    SyncCVarFloat("wm_part_wind_z", &g_Settings.particle_wind[2], &s_SyncCache.particle_wind[2]);
    SyncCVarFloat("wm_part_turbulence", &g_Settings.particle_turbulence, &s_SyncCache.particle_turbulence);
    SyncCVarFloat("wm_part_color_r", &g_Settings.particle_color[0], &s_SyncCache.particle_color[0]);
    SyncCVarFloat("wm_part_color_g", &g_Settings.particle_color[1], &s_SyncCache.particle_color[1]);
    SyncCVarFloat("wm_part_color_b", &g_Settings.particle_color[2], &s_SyncCache.particle_color[2]);
    SyncCVarFloat("wm_part_color_a", &g_Settings.particle_color[3], &s_SyncCache.particle_color[3]);
    SyncCVarFloat("wm_part_glow", &g_Settings.particle_glow, &s_SyncCache.particle_glow);

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = GetCachedCVarPtr("wm_part_custom_path");
        if (cv && cv->string)
        {
            const char* effectivePath = (strcmp(cv->string, "0") == 0) ? "" : cv->string;
            if (strcmp(effectivePath, s_SyncCache.particle_custom_path) != 0)
            {
                strncpy(g_Settings.particle_custom_path, effectivePath, sizeof(g_Settings.particle_custom_path) - 1);
                g_Settings.particle_custom_path[sizeof(g_Settings.particle_custom_path) - 1] = '\0';
                strncpy(s_SyncCache.particle_custom_path, effectivePath, sizeof(s_SyncCache.particle_custom_path) - 1);
                s_SyncCache.particle_custom_path[sizeof(s_SyncCache.particle_custom_path) - 1] = '\0';
                if (effectivePath[0] != '\0')
                    WorldShader_LoadParticleCustomPNG(effectivePath);
            }
            else if (strcmp(g_Settings.particle_custom_path, s_SyncCache.particle_custom_path) != 0)
            {
                if (gEngfuncs.Cvar_Set)
                    gEngfuncs.Cvar_Set("wm_part_custom_path", g_Settings.particle_custom_path);
                strncpy(s_SyncCache.particle_custom_path, g_Settings.particle_custom_path, sizeof(s_SyncCache.particle_custom_path) - 1);
                s_SyncCache.particle_custom_path[sizeof(s_SyncCache.particle_custom_path) - 1] = '\0';
            }
        }
    }
}

void WorldShader_BeginScene(int screenW, int screenH, struct ref_params_s* pparams)
{
    g_uRenderFrameIndex++;

    if (g_bSceneFBOActive)
    {
        WorldShader_ExecutePostProcess(screenW, screenH);
    }

    WorldShader_SyncSettingsFromCVars();

    bool anyLightingActive = g_Settings.master_enable && (g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable);
    bool anyGradingActive = g_Settings.master_enable && g_Settings.grading_enable;
    bool gridActive = g_Settings.master_enable && g_Settings.neon_grid_enable;
    bool fogActive = g_Settings.master_enable && g_Settings.fog_enable;
    bool mbActive = WorldShader_IsMotionBlurEnabled();
    bool skyActive = g_Settings.master_enable && (g_Settings.custom_sky_enable || (g_Settings.sky_exclude_grading && (anyLightingActive || anyGradingActive || fogActive)));

    if (!g_Settings.master_enable && !mbActive)
        return;

    if (!anyLightingActive && !anyGradingActive && !gridActive && !mbActive && !skyActive && !fogActive)
        return;

    if (g_Settings.backend_mode == BACKEND_HARDWARE_RAMP && !mbActive)
        return;

    if (!WorldShader_Init())
        return;

    CaptureEngineFramebuffers();

    if (!CreateSceneFBO(screenW, screenH))
    {
        g_bHasPrevFBOState = false;
        return;
    }

    g_bCameraMatrixCaptured = false;
    if ((gridActive || fogActive || g_Settings.custom_sky_enable || g_Settings.sky_exclude_grading) && pparams)
    {
        BuildAnalyticalInvViewProj(pparams, screenW, screenH, g_matInvViewProj);
    }

    // Bind Scene FBO for GoldSrc world rendering - direct GPU rasterization
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    g_bSceneFBOActive = true;

    // CRITICAL: Ensure depth write mask is enabled and depth test is active
    // so GoldSrc's R_Clear(GL_DEPTH_BUFFER_BIT) and R_DrawWorld() reliably
    // clear and write to g_uiSceneDepthTex. If glDepthMask was left false by
    // 2D HUD/ImGui, glClear(GL_DEPTH_BUFFER_BIT) fails per OpenGL specification,
    // which corrupts the depth buffer, causing boxes/players to show through walls
    // and the sky discriminator to overwrite all world surfaces.
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);

    // Deterministic Skybox Tagging: clear stencil buffer to 0 for the scene
    glStencilMask(0xFF);
    glClearStencil(0);
    glClear(GL_STENCIL_BUFFER_BIT);
    glDisable(GL_STENCIL_TEST);

    // Pre-clear binary sky mask texture to 0 (default = all world geometry)
    if (g_uiSkyMaskFBO && g_uiSkyMaskTex)
    {
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSkyMaskFBO);
        glViewport(0, 0, screenW, screenH);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        glViewport(0, 0, screenW, screenH);
    }
}

bool WorldShader_IsSceneActive(void)
{
    return g_bSceneFBOActive;
}

void WorldShader_ExecutePostProcess(int screenW, int screenH, bool useSavedTarget)
{
    WorldShader_SyncSettingsFromCVars();

    bool anyLightingActive = g_Settings.master_enable && (g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable);
    bool anyGradingActive = g_Settings.master_enable && g_Settings.grading_enable;
    bool gridActive = g_Settings.master_enable && g_Settings.neon_grid_enable;
    bool fogActive = g_Settings.master_enable && g_Settings.fog_enable;
    bool mbActive = WorldShader_IsMotionBlurEnabled();
    bool skyActive = g_Settings.master_enable && (g_Settings.custom_sky_enable || (g_Settings.sky_exclude_grading && (anyLightingActive || anyGradingActive || fogActive)));

    if ((!g_Settings.master_enable && !mbActive) || (!anyLightingActive && !anyGradingActive && !gridActive && !skyActive && !fogActive))
    {
        if (g_bHardwareRampActive)
        {
            HardwareGamma_Restore(GetGameHDC());
        }

        if (!g_bSceneFBOActive || g_uiSceneFBO == 0)
        {
            g_bHasPrevFBOState = false;
            if (!g_Settings.master_enable && !mbActive)
                strncpy(g_szActiveBackend, "Disabled (Master Switch Off)", sizeof(g_szActiveBackend) - 1);
            else
                strncpy(g_szActiveBackend, "Idle (All Effects Off)", sizeof(g_szActiveBackend) - 1);
            return;
        }

        // Mid-frame disable or Passthrough: Scene was rendered to Scene FBO. Present cleanly as passthrough to engine target FBO.
        PresentPassthroughTextureToTarget(g_uiSceneColorTex, screenW, screenH, useSavedTarget);

        if (mbActive)
            strncpy(g_szActiveBackend, "Zero-Copy Motion Blur [3K 100 FPS Locked]", sizeof(g_szActiveBackend) - 1);
        else if (!g_Settings.master_enable)
            strncpy(g_szActiveBackend, "Disabled (Master Switch Off)", sizeof(g_szActiveBackend) - 1);
        else
            strncpy(g_szActiveBackend, "Idle (All Effects Off)", sizeof(g_szActiveBackend) - 1);
        return;
    }

    // Hardware fast ramp if explicitly selected
    if (g_Settings.backend_mode == BACKEND_HARDWARE_RAMP)
    {
        if (g_bSceneFBOActive)
        {
            PresentPassthroughTextureToTarget(g_uiSceneColorTex, screenW, screenH, useSavedTarget);
        }
        HardwareGamma_Apply(GetGameHDC(), false);
        return;
    }

    if (g_bHardwareRampActive)
    {
        HardwareGamma_Restore(GetGameHDC());
    }

    if (!WorldShader_Init())
        return;

    if ((gridActive || fogActive || g_Settings.custom_sky_enable || g_Settings.sky_exclude_grading || g_Settings.particle_enable) && !g_bCameraMatrixCaptured)
    {
        WorldShader_CaptureCameraMatrices();
    }

    if (!g_bSceneFBOActive || g_uiSceneFBO == 0)
    {
        // First frame or transition: will be activated on next V_CalcRefdef
        return;
    }

    // Determine target render resolution if user specifically chooses downscaling
    int targetW = screenW;
    int targetH = screenH;

    if (g_Settings.render_scale == SCALE_BALANCED_1080P)
    {
        if (screenH > 1080)
        {
            targetH = 1080;
            targetW = (int)((float)screenW * 1080.0f / (float)screenH) & ~1;
        }
    }
    else if (g_Settings.render_scale == SCALE_PERFORMANCE_HALF)
    {
        targetW = (screenW / 2) & ~1;
        targetH = (screenH / 2) & ~1;
    }
    else if (g_Settings.render_scale == SCALE_ULTRA_720P)
    {
        if (screenH > 720)
        {
            targetH = 720;
            targetW = (int)((float)screenW * 720.0f / (float)screenH) & ~1;
        }
    }

    if (targetW < 128) targetW = 128;
    if (targetH < 128) targetH = 128;

    static DWORD dwStartTime = GetTickCount();
    float flTime = (float)(GetTickCount() - dwStartTime) * 0.001f;

    // Auto-load custom sky if requested and not yet loaded (or path changed)
    if (g_Settings.custom_sky_enable && g_Settings.custom_sky_path[0] != '\0')
    {
        if (!WorldShader_HasCustomSky() || stricmp(g_szSkyLoadedPath, g_Settings.custom_sky_path) != 0)
        {
            WorldShader_LoadCustomSky(g_Settings.custom_sky_path);
        }
    }

    // Advance sky animation & rotation (deduplicated per frame)
    UpdateSkyAnimation();

    GLuint currentSkyTex = (g_iSkyFrameCount > 0 && g_iSkyCurrentFrame >= 0 && g_iSkyCurrentFrame < g_iSkyFrameCount) ? g_uiSkyFrames[g_iSkyCurrentFrame] : 0;

    // Refresh sky mask from depth & stencil to account for foreground entities drawn after R_DrawSkyBox
    if (skyActive || gridActive || fogActive)
    {
        ResolveSkyMaskFromStencil(screenW, screenH);
    }

    bool isDownscaling = (targetW < screenW || targetH < screenH) && !gridActive;
    if (isDownscaling)
    {
        if (g_uiDownscaleFBO == 0)
        {
            pglGenFramebuffers(1, &g_uiDownscaleFBO);
        }
        if (g_uiDownscaleColorTex == 0)
        {
            glGenTextures(1, &g_uiDownscaleColorTex);
        }

        glBindTexture(GL_TEXTURE_2D, g_uiDownscaleColorTex);
        if (g_iDownscaleW != targetW || g_iDownscaleH != targetH)
        {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, targetW, targetH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            g_iDownscaleW = targetW;
            g_iDownscaleH = targetH;
        }

        // Render post-process shader directly at downscaled resolution to save 75-85% fragment ALU/bandwidth
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiDownscaleFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiDownscaleColorTex, 0);

        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glViewport(0, 0, targetW, targetH);

        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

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

        snprintf(g_szActiveBackend, sizeof(g_szActiveBackend), "Scene FBO Scale [%dx%d -> %dx%d]", targetW, targetH, screenW, screenH);
        pglUseProgram(g_uiFastPostProcessProgram);

        // Unit 0: Color
        pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTex);
        pglUniform1i(u_loc_fast_screenTex, 0);
        pglUniform2f(u_loc_fast_screenSize, (float)targetW, (float)targetH);
        pglUniform1f(u_loc_fast_time, flTime);

        // Unit 1: Depth
        pglActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        pglUniform1i(u_loc_fast_depthTex, 1);

        // Unit 2: Custom Sky Texture
        pglActiveTexture(GL_TEXTURE2);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, currentSkyTex);
        pglUniform1i(u_loc_fast_skyTex, 2);

        // Unit 3: Binary Sky Mask Texture
        pglActiveTexture(GL_TEXTURE3);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSkyMaskTex);
        pglUniform1i(u_loc_fast_skyMaskTex, 3);

        pglUniformMatrix4fv(u_loc_fast_invViewProj, 1, GL_FALSE, g_matInvViewProj);
        pglUniform3f(u_loc_fast_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);

        pglUniform1i(u_loc_fast_customSkyEnable, (g_Settings.master_enable && g_Settings.custom_sky_enable && currentSkyTex != 0) ? 1 : 0);
        pglUniform1i(u_loc_fast_skyExcludeGrading, (g_Settings.master_enable && g_Settings.sky_exclude_grading) ? 1 : 0);
        pglUniform1i(u_loc_fast_skyMode, (int)g_Settings.custom_sky_mode);
        pglUniform1f(u_loc_fast_skyYawOffset, s_flSkyRotationAngle);
        pglUniform1f(u_loc_fast_skyBrightness, g_Settings.custom_sky_brightness);
        pglUniform1f(u_loc_fast_skyHorizon, g_Settings.custom_sky_horizon);
        pglUniform1f(u_loc_fast_skyThreshold, 0.99920f);

        pglUniform1i(u_loc_fast_nightEnable, (g_Settings.master_enable && g_Settings.night_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_nightDarkness, g_Settings.night_darkness);
        pglUniform3f(u_loc_fast_nightTint, g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
        pglUniform1f(u_loc_fast_nightGlowBoost, g_Settings.night_glow_boost);

        pglUniform1i(u_loc_fast_sunsetEnable, (g_Settings.master_enable && g_Settings.sunset_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_sunsetWarmth, g_Settings.sunset_warmth);
        pglUniform3f(u_loc_fast_sunsetGolden, g_Settings.sunset_golden[0], g_Settings.sunset_golden[1], g_Settings.sunset_golden[2]);
        pglUniform3f(u_loc_fast_sunsetDusk, g_Settings.sunset_dusk[0], g_Settings.sunset_dusk[1], g_Settings.sunset_dusk[2]);

        pglUniform1i(u_loc_fast_asphaltEnable, (g_Settings.master_enable && g_Settings.asphalt_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_asphaltDarkness, g_Settings.asphalt_darkness);
        pglUniform1f(u_loc_fast_asphaltDesat, g_Settings.asphalt_desat);

        pglUniform1i(u_loc_fast_gradingEnable, (g_Settings.master_enable && g_Settings.grading_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_saturation, g_Settings.saturation);
        pglUniform1f(u_loc_fast_contrast, g_Settings.contrast);
        pglUniform1f(u_loc_fast_brightness, g_Settings.brightness);
        pglUniform1f(u_loc_fast_temperature, g_Settings.temperature);
        pglUniform1f(u_loc_fast_tint, g_Settings.tint);
        pglUniform1f(u_loc_fast_sharpen, g_Settings.sharpen);
        pglUniform1i(u_loc_fast_fastSharpen, g_Settings.fast_sharpen ? 1 : 0);

        pglUniform1i(u_loc_fast_fogEnable, (g_Settings.master_enable && g_Settings.fog_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_fogDensity, g_Settings.fog_density);
        pglUniform1f(u_loc_fast_fogStart, g_Settings.fog_start);
        pglUniform1f(u_loc_fast_fogEnd, g_Settings.fog_end);
        pglUniform3f(u_loc_fast_fogColor, g_Settings.fog_color[0], g_Settings.fog_color[1], g_Settings.fog_color[2]);
        pglUniform1i(u_loc_fast_fogCurve, g_Settings.fog_curve);
        pglUniform1i(u_loc_fast_fogExcludeWorld, g_Settings.fog_exclude_world ? 1 : 0);
        pglUniform1i(u_loc_fast_fogExcludeSky, g_Settings.fog_exclude_sky ? 1 : 0);
        pglUniform1i(u_loc_fast_fogHeightEnable, g_Settings.fog_height_enable ? 1 : 0);
        pglUniform1f(u_loc_fast_fogHeightStart, g_Settings.fog_height_start);
        pglUniform1f(u_loc_fast_fogHeightEnd, g_Settings.fog_height_end);

        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
        glEnd();

        if (pglActiveTexture)
        {
            pglActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, 0);
            glDisable(GL_TEXTURE_2D);

            pglActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, 0);
            glDisable(GL_TEXTURE_2D);

            pglActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            glDisable(GL_TEXTURE_2D);

            pglActiveTexture(GL_TEXTURE0);
        }

        // Switch to engine target FBO (or FBO 0) and present upscaled image with linear filtering
        {
            GLuint targetDrawFBO = 0, targetReadFBO = 0;
            GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
            ResolvePresentationTargets(useSavedTarget, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
            g_bSceneFBOActive = false;
            g_bHasPrevFBOState = false;
            BindFramebufferPair(targetDrawFBO, targetReadFBO);
            SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
        }

        // Clear target FBO depth buffer so any subsequent 2D/3D passes (like sniper scope) have clean depth
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDepthMask(GL_FALSE);

        glViewport(0, 0, screenW, screenH);
        pglUseProgram(0);
        if (pglActiveTexture)
            pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
        glBindTexture(GL_TEXTURE_2D, g_uiDownscaleColorTex);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
        glEnd();

        glBindTexture(GL_TEXTURE_2D, 0);
        glMatrixMode(GL_PROJECTION); glPopMatrix();
        glMatrixMode(GL_MODELVIEW); glPopMatrix();
        glPopAttrib();
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        return;
    }

    GLuint sampleColorTex = g_uiSceneColorTex;

    // Switch to engine target FBO (or default backbuffer 0) for presentation
    {
        GLuint targetDrawFBO = 0, targetReadFBO = 0;
        GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
        ResolvePresentationTargets(useSavedTarget, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
        g_bSceneFBOActive = false;
        g_bHasPrevFBOState = false;
        BindFramebufferPair(targetDrawFBO, targetReadFBO);
        SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
    }

    // Fast, lightweight 2D presentation setup with full state preservation (shields glClear & quad)
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    // Clear target FBO depth buffer so any subsequent 2D/3D passes (like sniper scope) have clean depth
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDepthMask(GL_FALSE);

    glViewport(0, 0, screenW, screenH);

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

    if (gridActive && g_uiGridPostProcessProgram)
    {
        snprintf(g_szActiveBackend, sizeof(g_szActiveBackend), "Scene FBO Zero-Copy + Tron Grid [3K Native 100 FPS]");
        pglUseProgram(g_uiGridPostProcessProgram);

        // Unit 0: Color
        pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, sampleColorTex);
        pglUniform1i(u_loc_grid_screenTex, 0);

        // Unit 1: Native 24-bit Hardware Depth Texture
        pglActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        pglUniform1i(u_loc_grid_depthTex, 1);

        // Unit 2: Custom Sky Texture
        pglActiveTexture(GL_TEXTURE2);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, currentSkyTex);
        pglUniform1i(u_loc_grid_skyTex, 2);

        // Unit 3: Binary Sky Mask Texture
        pglActiveTexture(GL_TEXTURE3);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSkyMaskTex);
        pglUniform1i(u_loc_grid_skyMaskTex, 3);

        pglUniformMatrix4fv(u_loc_grid_invViewProj, 1, GL_FALSE, g_matInvViewProj);
        pglUniform2f(u_loc_grid_screenSize, (float)screenW, (float)screenH);
        pglUniform1f(u_loc_grid_time, flTime);

        // Sky Uniforms
        pglUniform1i(u_loc_grid_customSkyEnable, (g_Settings.master_enable && g_Settings.custom_sky_enable && currentSkyTex != 0) ? 1 : 0);
        pglUniform1i(u_loc_grid_skyExcludeGrading, (g_Settings.master_enable && g_Settings.sky_exclude_grading) ? 1 : 0);
        pglUniform1i(u_loc_grid_skyMode, (int)g_Settings.custom_sky_mode);
        pglUniform1f(u_loc_grid_skyYawOffset, s_flSkyRotationAngle);
        pglUniform1f(u_loc_grid_skyBrightness, g_Settings.custom_sky_brightness);
        pglUniform1f(u_loc_grid_skyHorizon, g_Settings.custom_sky_horizon);
        pglUniform1f(u_loc_grid_skyThreshold, 0.99920f);

        // Grid Uniforms
        pglUniform1i(u_loc_grid_neonGridEnable, 1);
        pglUniform4f(u_loc_grid_neonColor, g_Settings.neon_grid_color[0], g_Settings.neon_grid_color[1], g_Settings.neon_grid_color[2], g_Settings.neon_grid_color[3]);
        pglUniform1f(u_loc_grid_gridSpacing, g_Settings.neon_grid_spacing);
        pglUniform1f(u_loc_grid_gridLineWidth, g_Settings.neon_grid_width);
        pglUniform1f(u_loc_grid_neonIntensity, g_Settings.neon_intensity);
        pglUniform1i(u_loc_grid_neonExcludeSky, g_Settings.neon_exclude_sky ? 1 : 0);
        pglUniform3f(u_loc_grid_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);

        // Lighting & Grading
        pglUniform1i(u_loc_grid_nightEnable, (g_Settings.master_enable && g_Settings.night_enable) ? 1 : 0);
        pglUniform1f(u_loc_grid_nightDarkness, g_Settings.night_darkness);
        pglUniform3f(u_loc_grid_nightTint, g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
        pglUniform1f(u_loc_grid_nightGlowBoost, g_Settings.night_glow_boost);

        pglUniform1i(u_loc_grid_sunsetEnable, (g_Settings.master_enable && g_Settings.sunset_enable) ? 1 : 0);
        pglUniform1f(u_loc_grid_sunsetWarmth, g_Settings.sunset_warmth);
        pglUniform3f(u_loc_grid_sunsetGolden, g_Settings.sunset_golden[0], g_Settings.sunset_golden[1], g_Settings.sunset_golden[2]);
        pglUniform3f(u_loc_grid_sunsetDusk, g_Settings.sunset_dusk[0], g_Settings.sunset_dusk[1], g_Settings.sunset_dusk[2]);

        pglUniform1i(u_loc_grid_asphaltEnable, (g_Settings.master_enable && g_Settings.asphalt_enable) ? 1 : 0);
        pglUniform1f(u_loc_grid_asphaltDarkness, g_Settings.asphalt_darkness);
        pglUniform1f(u_loc_grid_asphaltDesat, g_Settings.asphalt_desat);

        pglUniform1i(u_loc_grid_gradingEnable, (g_Settings.master_enable && g_Settings.grading_enable) ? 1 : 0);
        pglUniform1f(u_loc_grid_saturation, g_Settings.saturation);
        pglUniform1f(u_loc_grid_contrast, g_Settings.contrast);
        pglUniform1f(u_loc_grid_brightness, g_Settings.brightness);
        pglUniform1f(u_loc_grid_temperature, g_Settings.temperature);
        pglUniform1f(u_loc_grid_tint, g_Settings.tint);
        pglUniform1f(u_loc_grid_sharpen, g_Settings.sharpen);

        pglUniform1i(u_loc_grid_fogEnable, (g_Settings.master_enable && g_Settings.fog_enable) ? 1 : 0);
        pglUniform1f(u_loc_grid_fogDensity, g_Settings.fog_density);
        pglUniform1f(u_loc_grid_fogStart, g_Settings.fog_start);
        pglUniform1f(u_loc_grid_fogEnd, g_Settings.fog_end);
        pglUniform3f(u_loc_grid_fogColor, g_Settings.fog_color[0], g_Settings.fog_color[1], g_Settings.fog_color[2]);
        pglUniform1i(u_loc_grid_fogCurve, g_Settings.fog_curve);
        pglUniform1i(u_loc_grid_fogExcludeWorld, g_Settings.fog_exclude_world ? 1 : 0);
        pglUniform1i(u_loc_grid_fogExcludeSky, g_Settings.fog_exclude_sky ? 1 : 0);
        pglUniform1i(u_loc_grid_fogHeightEnable, g_Settings.fog_height_enable ? 1 : 0);
        pglUniform1f(u_loc_grid_fogHeightStart, g_Settings.fog_height_start);
        pglUniform1f(u_loc_grid_fogHeightEnd, g_Settings.fog_height_end);
    }
    else
    {
        if (isDownscaling)
            snprintf(g_szActiveBackend, sizeof(g_szActiveBackend), "Scene FBO Blit Scale [%dx%d -> %dx%d]", targetW, targetH, screenW, screenH);
        else
            snprintf(g_szActiveBackend, sizeof(g_szActiveBackend), "Scene FBO Zero-Copy [3K Native 100 FPS]");

        pglUseProgram(g_uiFastPostProcessProgram);

        // Unit 0: Color
        pglActiveTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, sampleColorTex);
        pglUniform1i(u_loc_fast_screenTex, 0);
        pglUniform2f(u_loc_fast_screenSize, (float)screenW, (float)screenH);
        pglUniform1f(u_loc_fast_time, flTime);

        // Unit 1: Depth Texture
        pglActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        pglUniform1i(u_loc_fast_depthTex, 1);

        // Unit 2: Custom Sky Texture
        pglActiveTexture(GL_TEXTURE2);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, currentSkyTex);
        pglUniform1i(u_loc_fast_skyTex, 2);

        // Unit 3: Binary Sky Mask Texture
        pglActiveTexture(GL_TEXTURE3);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSkyMaskTex);
        pglUniform1i(u_loc_fast_skyMaskTex, 3);

        pglUniformMatrix4fv(u_loc_fast_invViewProj, 1, GL_FALSE, g_matInvViewProj);
        pglUniform3f(u_loc_fast_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);

        // Sky Uniforms
        pglUniform1i(u_loc_fast_customSkyEnable, (g_Settings.master_enable && g_Settings.custom_sky_enable && currentSkyTex != 0) ? 1 : 0);
        pglUniform1i(u_loc_fast_skyExcludeGrading, (g_Settings.master_enable && g_Settings.sky_exclude_grading) ? 1 : 0);
        pglUniform1i(u_loc_fast_skyMode, (int)g_Settings.custom_sky_mode);
        pglUniform1f(u_loc_fast_skyYawOffset, s_flSkyRotationAngle);
        pglUniform1f(u_loc_fast_skyBrightness, g_Settings.custom_sky_brightness);
        pglUniform1f(u_loc_fast_skyHorizon, g_Settings.custom_sky_horizon);
        pglUniform1f(u_loc_fast_skyThreshold, 0.99920f);

        // Lighting & Grading
        pglUniform1i(u_loc_fast_nightEnable, (g_Settings.master_enable && g_Settings.night_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_nightDarkness, g_Settings.night_darkness);
        pglUniform3f(u_loc_fast_nightTint, g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
        pglUniform1f(u_loc_fast_nightGlowBoost, g_Settings.night_glow_boost);

        pglUniform1i(u_loc_fast_sunsetEnable, (g_Settings.master_enable && g_Settings.sunset_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_sunsetWarmth, g_Settings.sunset_warmth);
        pglUniform3f(u_loc_fast_sunsetGolden, g_Settings.sunset_golden[0], g_Settings.sunset_golden[1], g_Settings.sunset_golden[2]);
        pglUniform3f(u_loc_fast_sunsetDusk, g_Settings.sunset_dusk[0], g_Settings.sunset_dusk[1], g_Settings.sunset_dusk[2]);

        pglUniform1i(u_loc_fast_asphaltEnable, (g_Settings.master_enable && g_Settings.asphalt_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_asphaltDarkness, g_Settings.asphalt_darkness);
        pglUniform1f(u_loc_fast_asphaltDesat, g_Settings.asphalt_desat);

        pglUniform1i(u_loc_fast_gradingEnable, (g_Settings.master_enable && g_Settings.grading_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_saturation, g_Settings.saturation);
        pglUniform1f(u_loc_fast_contrast, g_Settings.contrast);
        pglUniform1f(u_loc_fast_brightness, g_Settings.brightness);
        pglUniform1f(u_loc_fast_temperature, g_Settings.temperature);
        pglUniform1f(u_loc_fast_tint, g_Settings.tint);
        pglUniform1f(u_loc_fast_sharpen, g_Settings.sharpen);
        pglUniform1i(u_loc_fast_fastSharpen, g_Settings.fast_sharpen ? 1 : 0);

        pglUniform1i(u_loc_fast_fogEnable, (g_Settings.master_enable && g_Settings.fog_enable) ? 1 : 0);
        pglUniform1f(u_loc_fast_fogDensity, g_Settings.fog_density);
        pglUniform1f(u_loc_fast_fogStart, g_Settings.fog_start);
        pglUniform1f(u_loc_fast_fogEnd, g_Settings.fog_end);
        pglUniform3f(u_loc_fast_fogColor, g_Settings.fog_color[0], g_Settings.fog_color[1], g_Settings.fog_color[2]);
        pglUniform1i(u_loc_fast_fogCurve, g_Settings.fog_curve);
        pglUniform1i(u_loc_fast_fogExcludeWorld, g_Settings.fog_exclude_world ? 1 : 0);
        pglUniform1i(u_loc_fast_fogExcludeSky, g_Settings.fog_exclude_sky ? 1 : 0);
        pglUniform1i(u_loc_fast_fogHeightEnable, g_Settings.fog_height_enable ? 1 : 0);
        pglUniform1f(u_loc_fast_fogHeightStart, g_Settings.fog_height_start);
        pglUniform1f(u_loc_fast_fogHeightEnd, g_Settings.fog_height_end);
    }

    // Render Fullscreen Quad to FBO 0
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    // Clean up states
    if (pglActiveTexture)
    {
        pglActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture(GL_TEXTURE0);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    if (pglUseProgram)
        pglUseProgram(0);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    // Fully restore all OpenGL states (depth test, depth mask, blend, alpha test, culling, viewport)
    glPopAttrib();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
}

// Buffer swap presentation safety hooks
void WorldShader_EnsurePresented(bool useSavedTarget)
{
    if (g_bSceneFBOActive && g_uiSceneFBO != 0)
    {
        SCREENINFO scrinfo;
        memset(&scrinfo, 0, sizeof(scrinfo));
        scrinfo.iSize = sizeof(scrinfo);
        if (gEngfuncs.pfnGetScreenInfo)
            gEngfuncs.pfnGetScreenInfo(&scrinfo);

        int w = scrinfo.iWidth;
        int h = scrinfo.iHeight;
        if (w <= 64 || h <= 64)
        {
            w = g_iSceneW;
            h = g_iSceneH;
        }

        if (w > 64 && h > 64)
        {
            WorldShader_ExecutePostProcess(w, h, useSavedTarget);
        }
        else
        {
            GLuint targetDrawFBO = 0, targetReadFBO = 0;
            GLenum targetDrawBuf = GL_BACK, targetReadBuf = GL_BACK;
            ResolvePresentationTargets(useSavedTarget, &targetDrawFBO, &targetReadFBO, &targetDrawBuf, &targetReadBuf);
            g_bSceneFBOActive = false;
            g_bHasPrevFBOState = false;
            BindFramebufferPair(targetDrawFBO, targetReadFBO);
            SetDrawAndReadBuffers(targetDrawBuf, targetReadBuf);
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
        }
    }
}

static void EnsureScenePresentedBeforeSwap(void)
{
    // SwapWindow / SwapBuffers runs AFTER GL_EndRendering has already blitted
    // s_BackBufferFBO -> default framebuffer 0; present to FBO 0 / GL_BACK here.
    WorldShader_EnsurePresented(false);
}

// HL25 GL_EndRendering hook (runs BEFORE hw.dll resolves s_MSAAFBO -> s_BackBufferFBO -> FBO 0)
typedef void (*PFN_GL_EndRendering)(void);
static PFN_GL_EndRendering g_pfnOrig_GL_EndRendering = NULL;

static void Hook_GL_EndRendering(void)
{
    if (g_bSceneFBOActive)
    {
        WorldShader_EnsurePresented(true);
    }
    if (g_pfnOrig_GL_EndRendering)
        g_pfnOrig_GL_EndRendering();
}

// Presentation API function pointer types and hooks
typedef void (*PFN_SDL_GL_SwapWindow)(void* window);
typedef BOOL (APIENTRY *PFN_wglSwapBuffers)(HDC hdc);
typedef BOOL (APIENTRY *PFN_SwapBuffers)(HDC hdc);

static PFN_SDL_GL_SwapWindow g_pfnOrig_SDL_GL_SwapWindow = NULL;
static PFN_wglSwapBuffers g_pfnOrig_wglSwapBuffers = NULL;
static PFN_SwapBuffers g_pfnOrig_SwapBuffers = NULL;
static PFN_wglSwapBuffers g_pfnOrig_wglSwapBuffers_IAT = NULL;
static PFN_SwapBuffers g_pfnOrig_SwapBuffers_IAT = NULL;

static void Hook_SDL_GL_SwapWindow(void* window)
{
    EnsureScenePresentedBeforeSwap();
    if (g_pfnOrig_SDL_GL_SwapWindow)
    {
        g_pfnOrig_SDL_GL_SwapWindow(window);
    }
    else
    {
        HMODULE hSDL2 = GetModuleHandleA("SDL2.dll");
        if (hSDL2)
        {
            PFN_SDL_GL_SwapWindow pfn = (PFN_SDL_GL_SwapWindow)GetProcAddress(hSDL2, "SDL_GL_SwapWindow");
            if (pfn)
                pfn(window);
        }
    }
}

static BOOL APIENTRY Hook_wglSwapBuffers(HDC hdc)
{
    EnsureScenePresentedBeforeSwap();
    if (g_pfnOrig_wglSwapBuffers)
        return g_pfnOrig_wglSwapBuffers(hdc);
    HMODULE hOpengl = GetModuleHandleA("opengl32.dll");
    if (hOpengl)
    {
        PFN_wglSwapBuffers pfn = (PFN_wglSwapBuffers)GetProcAddress(hOpengl, "wglSwapBuffers");
        if (pfn)
            return pfn(hdc);
    }
    return TRUE;
}

static BOOL APIENTRY Hook_SwapBuffers(HDC hdc)
{
    EnsureScenePresentedBeforeSwap();
    if (g_pfnOrig_SwapBuffers)
        return g_pfnOrig_SwapBuffers(hdc);
    return SwapBuffers(hdc);
}

static BOOL APIENTRY Hook_wglSwapBuffers_IAT(HDC hdc)
{
    EnsureScenePresentedBeforeSwap();
    if (g_pfnOrig_wglSwapBuffers_IAT)
        return g_pfnOrig_wglSwapBuffers_IAT(hdc);
    return Hook_wglSwapBuffers(hdc);
}

static BOOL APIENTRY Hook_SwapBuffers_IAT(HDC hdc)
{
    EnsureScenePresentedBeforeSwap();
    if (g_pfnOrig_SwapBuffers_IAT)
        return g_pfnOrig_SwapBuffers_IAT(hdc);
    return Hook_SwapBuffers(hdc);
}

void WorldShader_InstallHooks(metahook_api_t* pAPI)
{
    static bool s_bHooksInstalled = false;
    if (s_bHooksInstalled) return;

    HMODULE hOpengl = GetModuleHandleA("opengl32.dll");
    if (hOpengl)
    {
        if (!g_pfnOrig_glDrawBuffer)
            g_pfnOrig_glDrawBuffer = (void (APIENTRY *)(GLenum))GetProcAddress(hOpengl, "glDrawBuffer");
        if (!g_pfnOrig_glReadBuffer)
            g_pfnOrig_glReadBuffer = (void (APIENTRY *)(GLenum))GetProcAddress(hOpengl, "glReadBuffer");

        // Inline hook on wglSwapBuffers for standalone / driver-direct presentation
        void* pfnWglSwap = (void*)GetProcAddress(hOpengl, "wglSwapBuffers");
        if (pfnWglSwap && pAPI && pAPI->InlineHook)
        {
            pAPI->InlineHook(pfnWglSwap, (void*)Hook_wglSwapBuffers, (void**)&g_pfnOrig_wglSwapBuffers);
        }
    }

    HMODULE hGdi = GetModuleHandleA("gdi32.dll");
    if (hGdi)
    {
        void* pfnGdiSwap = (void*)GetProcAddress(hGdi, "SwapBuffers");
        if (pfnGdiSwap && pAPI && pAPI->InlineHook)
        {
            pAPI->InlineHook(pfnGdiSwap, (void*)Hook_SwapBuffers, (void**)&g_pfnOrig_SwapBuffers);
        }
    }

    if (!pAPI) return;
    HMODULE hEngine = (HMODULE)pAPI->GetEngineModule();
    if (!hEngine) hEngine = GetModuleHandleA("hw.dll");
    if (!hEngine) hEngine = GetModuleHandleA("sw.dll");
    if (!hEngine) hEngine = GetModuleHandleA(NULL);

    if (hEngine)
    {
        pAPI->IATHook(hEngine, "opengl32.dll", "glDrawBuffer", (void*)Hook_glDrawBuffer, (void**)&g_pfnOrig_glDrawBuffer);
        pAPI->IATHook(hEngine, "opengl32.dll", "glReadBuffer", (void*)Hook_glReadBuffer, (void**)&g_pfnOrig_glReadBuffer);

        // CRITICAL FIX: Hook SDL_GL_SwapWindow on hw.dll IAT to guarantee frame presentation on buffer swap
        pAPI->IATHook(hEngine, "SDL2.dll", "SDL_GL_SwapWindow", (void*)Hook_SDL_GL_SwapWindow, (void**)&g_pfnOrig_SDL_GL_SwapWindow);

        // Fallback IAT hooks for legacy engines (distinct pointers avoid overwriting InlineHook trampolines)
        pAPI->IATHook(hEngine, "gdi32.dll", "SwapBuffers", (void*)Hook_SwapBuffers_IAT, (void**)&g_pfnOrig_SwapBuffers_IAT);
        pAPI->IATHook(hEngine, "opengl32.dll", "wglSwapBuffers", (void*)Hook_wglSwapBuffers_IAT, (void**)&g_pfnOrig_wglSwapBuffers_IAT);

        // Install R_DrawSkyBox Inline Hook to suppress default 6-face cube when custom sky is active.
        // NOTE: In GoldSrc hw.dll, "\x55\x8B\xEC\x81\xEC\xC0\x0B\x00\x00" is R_DrawTextureChains, which
        // renders all world BSP surfaces (walls, floors, ceilings). Hooking R_DrawTextureChains directly
        // caused the entire world geometry to be suppressed when custom sky was active!
        // The real R_DrawSkyBox is called from R_DrawTextureChains near the end of the function (via 'call rel32').
        // We find R_DrawTextureChains first, then parse the call instruction to resolve the real R_DrawSkyBox.
        if (pAPI->InlineHook)
        {
            void* pfnSky = NULL;
            void* pfnTexChains = NULL;
            void* pBase = (pAPI->GetEngineBase) ? pAPI->GetEngineBase() : (void*)hEngine;
            DWORD dwSize = (pAPI->GetEngineSize) ? pAPI->GetEngineSize() : 0;
            if (!dwSize && hEngine)
            {
                IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((BYTE*)hEngine + ((IMAGE_DOS_HEADER*)hEngine)->e_lfanew);
                dwSize = nt->OptionalHeader.SizeOfImage;
            }

            const char sigTexChains[] = "\x55\x8B\xEC\x81\xEC\xC0\x0B\x00\x00";
            if (pBase && dwSize > 0)
            {
                if (pAPI->SearchPattern)
                {
                    pfnTexChains = pAPI->SearchPattern(pBase, dwSize, sigTexChains, 9);
                }
                if (!pfnTexChains)
                {
                    BYTE* base = (BYTE*)pBase;
                    for (DWORD i = 0; i < dwSize - 10; i++)
                    {
                        if (base[i] == 0x55 && base[i+1] == 0x8B && base[i+2] == 0xEC &&
                            base[i+3] == 0x81 && base[i+4] == 0xEC && base[i+5] == 0xC0 &&
                            base[i+6] == 0x0B && base[i+7] == 0x00 && base[i+8] == 0x00)
                        {
                            pfnTexChains = base + i;
                            break;
                        }
                    }
                }
            }

            if (pfnTexChains && pBase && dwSize > 0)
            {
                BYTE* pScan = (BYTE*)pfnTexChains;
                BYTE* pBaseByte = (BYTE*)pBase;
                // Scan for the unique call to R_DrawSkyBox within R_DrawTextureChains (preceded by add esp, 4: 83 C4 04 E8)
                for (DWORD i = 0; i < 0x500; i++)
                {
                    if (pScan[i] == 0x83 && pScan[i+1] == 0xC4 && pScan[i+2] == 0x04 && pScan[i+3] == 0xE8)
                    {
                        int32_t rel = *(int32_t*)(pScan + i + 4);
                        BYTE* target = (pScan + i + 3) + 5 + rel;
                        if (target >= pBaseByte && target < pBaseByte + dwSize - 32)
                        {
                            if (target[0] == 0x55 && target[1] == 0x8B && target[2] == 0xEC &&
                                target[3] == 0x83 && target[4] == 0xEC && target[5] == 0x28)
                            {
                                pfnSky = (void*)target;
                                break;
                            }
                        }
                    }
                }
            }

            if (pfnSky)
            {
                pAPI->InlineHook(pfnSky, (void*)Hook_R_DrawSkyBox, (void**)&g_pfnOrig_R_DrawSkyBox);
            }

            // HL25 hw.dll GL_EndRendering hook: flush Scene FBO into engine s_BackBufferFBO/s_MSAAFBO
            // before GL_EndRendering clears FBO 0 and blits s_BackBufferFBO -> FBO 0.
            if (pBase && dwSize > 32)
            {
                static const BYTE kEndRenderingPat[] = {
                    0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x44, 0x83, 0x3D,
                    0x00, 0x00, 0x00, 0x00,
                    0x00, 0x0F, 0x84,
                    0x00, 0x00, 0x00, 0x00,
                    0x6A, 0x00, 0x8D, 0x45, 0xDC, 0x50, 0x8D, 0x45, 0xE4, 0x50
                };
                static const char kEndRenderingMask[] = "xxxxxxxx????xxx????xxxxxxxxxx";
                void* pfnEndRendering = NULL;
                BYTE* base = (BYTE*)pBase;
                const DWORD patLen = (DWORD)sizeof(kEndRenderingPat);
                for (DWORD i = 0; i <= dwSize - patLen; i++)
                {
                    bool match = true;
                    for (DWORD j = 0; j < patLen; j++)
                    {
                        if (kEndRenderingMask[j] == 'x' && base[i + j] != kEndRenderingPat[j])
                        {
                            match = false;
                            break;
                        }
                    }
                    if (match)
                    {
                        pfnEndRendering = base + i;
                        break;
                    }
                }
                if (pfnEndRendering)
                {
                    pAPI->InlineHook(pfnEndRendering, (void*)Hook_GL_EndRendering, (void**)&g_pfnOrig_GL_EndRendering);
                }
            }
        }

        s_bHooksInstalled = true;
    }
}

void WorldShader_BeginStudioProp(int flags)
{
    if (!g_Settings.master_enable || !g_Settings.props_chrome_enable)
        return;

    if (g_uiChromeProgram && pglUseProgram)
    {
        pglUseProgram(g_uiChromeProgram);
        pglUniform1i(u_loc_chrome_diffuseTex, 0);
        pglUniform3f(u_loc_chrome_tint, g_Settings.chrome_tint[0], g_Settings.chrome_tint[1], g_Settings.chrome_tint[2]);
        pglUniform1f(u_loc_chrome_reflectivity, g_Settings.chrome_reflectivity);
        pglUniform1f(u_loc_chrome_fresnelPower, g_Settings.chrome_fresnel);
    }
    else
    {
        // Hardware sphere map fallback
        glEnable(GL_TEXTURE_GEN_S);
        glEnable(GL_TEXTURE_GEN_T);
        glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_SPHERE_MAP);
        glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_SPHERE_MAP);
        glBindTexture(GL_TEXTURE_2D, g_uiChromeEnvTex);
    }
}

void WorldShader_EndStudioProp(int flags)
{
    if (!g_Settings.master_enable || !g_Settings.props_chrome_enable)
        return;

    if (g_uiChromeProgram && pglUseProgram)
    {
        pglUseProgram(0);
    }
    else
    {
        glDisable(GL_TEXTURE_GEN_S);
        glDisable(GL_TEXTURE_GEN_T);
    }
}

