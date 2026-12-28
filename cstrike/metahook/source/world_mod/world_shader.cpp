#include <metahook.h>
#include <cvardef.h>
#include <cl_entity.h>
#include <com_model.h>
#include <const.h>
#include "plugins.h"
#include "world_shader.h"
#include "world_mod.h"
#include "world_postfx.h"
#include "world_water.h"
#include "world_weather.h"
#include "world_headshot.h"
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
static int g_iNativeScreenW = 0;
static int g_iNativeScreenH = 0;
static bool g_bSceneFBOActive = false;
static bool s_bSceneHDR = false;
static bool s_bSceneDepthStencil = false;

// Dedicated Half-Res Motion Blur FBO & Texture
static GLuint g_uiMBHalfFBO = 0;
static GLuint g_uiMBHalfColorTex = 0;
static int g_iMBHalfW = 0;
static int g_iMBHalfH = 0;
static bool g_bMBHalfHDR = false;

// Downscale FBO & Textures for optional / 3K user downscaling
static GLuint g_uiDownscaleFBO = 0;
static GLuint g_uiDownscaleColorTex = 0;
static int g_iDownscaleW = 0;
static int g_iDownscaleH = 0;
static bool g_bDownscaleHDR = false;

static GLuint g_uiChromeEnvTex = 0;

static float g_matView[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};
static float g_matInvView[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};
static float g_matViewProj[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};
static float g_matInvViewProj[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};
static bool g_bCameraMatrixCaptured = false;
static bool g_bHasAnalyticalView = false;
static float g_vecCameraPos[3] = { 0.0f, 0.0f, 0.0f };
static unsigned int g_uRenderFrameIndex = 0;
static bool g_bSkyDrawnThisFrame = false;

// Internal FBO Registry (prevents Hook_glDrawBuffer/ReadBuffer & CaptureEngineFramebuffers interference)
#define MAX_INTERNAL_FBOS 64
static GLuint g_InternalFBOs[MAX_INTERNAL_FBOS] = { 0 };
static int g_NumInternalFBOs = 0;

void WorldShader_RegisterInternalFBO(GLuint fbo)
{
    if (fbo == 0)
        return;
    for (int i = 0; i < g_NumInternalFBOs; i++)
    {
        if (g_InternalFBOs[i] == fbo)
            return;
    }
    if (g_NumInternalFBOs < MAX_INTERNAL_FBOS)
    {
        g_InternalFBOs[g_NumInternalFBOs++] = fbo;
    }
}

void WorldShader_UnregisterInternalFBO(GLuint fbo)
{
    if (fbo == 0)
        return;
    for (int i = 0; i < g_NumInternalFBOs; i++)
    {
        if (g_InternalFBOs[i] == fbo)
        {
            g_InternalFBOs[i] = g_InternalFBOs[g_NumInternalFBOs - 1];
            g_InternalFBOs[g_NumInternalFBOs - 1] = 0;
            g_NumInternalFBOs--;
            return;
        }
    }
}

// HL25 / Engine FBO State Preservation (prevents overwriting s_BackBufferFBO / s_MSAAFBO)
static void (APIENTRY *g_pfnOrig_glDrawBuffer)(GLenum mode) = NULL;
static void (APIENTRY *g_pfnOrig_glReadBuffer)(GLenum mode) = NULL;
static void (APIENTRY *g_pfnOrig_glViewport)(GLint x, GLint y, GLsizei width, GLsizei height) = NULL;
static bool s_bInternalViewportCall = false;
static bool s_bInternalBufferCall = false;
static GLuint g_uiPrevDrawFBO = 0;
static GLuint g_uiPrevReadFBO = 0;
static GLenum g_ePrevDrawBuffer = GL_BACK;
static GLenum g_ePrevReadBuffer = GL_BACK;
static bool g_bHasPrevFBOState = false;

static bool IsInternalFBO(GLuint fbo)
{
    if (fbo == 0)
        return false;
    if (fbo == g_uiSceneFBO || fbo == g_uiScenePingPongFBO || fbo == g_uiSkyMaskFBO || fbo == g_uiDownscaleFBO || fbo == g_uiMBHalfFBO)
        return true;
    for (int i = 0; i < g_NumInternalFBOs; i++)
    {
        if (g_InternalFBOs[i] == fbo)
            return true;
    }
    return false;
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
    s_bInternalBufferCall = true;
    if (g_pfnOrig_glDrawBuffer)
        g_pfnOrig_glDrawBuffer(drawBuf);
    else
        glDrawBuffer(drawBuf);

    if (g_pfnOrig_glReadBuffer)
        g_pfnOrig_glReadBuffer(readBuf);
    else
        glReadBuffer(readBuf);
    s_bInternalBufferCall = false;
}

static void WorldShader_SetViewportRaw(GLint x, GLint y, GLsizei width, GLsizei height)
{
    s_bInternalViewportCall = true;
    if (g_pfnOrig_glViewport)
        g_pfnOrig_glViewport(x, y, width, height);
    else
        glViewport(x, y, width, height);
    s_bInternalViewportCall = false;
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
    {
        if (screenW > 0 && screenH > 0)
            WorldShader_SetViewportRaw(0, 0, screenW, screenH);
        return;
    }

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    WorldShader_SetViewportRaw(0, 0, screenW, screenH);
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
    WorldShader_SetViewportRaw(0, 0, screenW, screenH);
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
    if (!s_bInternalBufferCall && g_bSceneFBOActive && (mode == GL_BACK || mode == GL_FRONT))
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
    if (!s_bInternalBufferCall && g_bSceneFBOActive && (mode == GL_BACK || mode == GL_FRONT))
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

static void APIENTRY Hook_glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
    if (!s_bInternalViewportCall &&
        g_bSceneFBOActive && g_uiSceneFBO != 0 &&
        g_iSceneW > 0 && g_iSceneH > 0 &&
        g_iNativeScreenW > 0 && g_iNativeScreenH > 0 &&
        (g_iSceneW != g_iNativeScreenW || g_iSceneH != g_iNativeScreenH))
    {
        GLint drawFbo = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
        if ((GLuint)drawFbo == g_uiSceneFBO)
        {
            float sx = (float)g_iSceneW / (float)g_iNativeScreenW;
            float sy = (float)g_iSceneH / (float)g_iNativeScreenH;
            x = (GLint)(x * sx + 0.5f);
            y = (GLint)(y * sy + 0.5f);
            width = (GLsizei)(width * sx + 0.5f);
            height = (GLsizei)(height * sy + 0.5f);
            if (width < 1) width = 1;
            if (height < 1) height = 1;
        }
    }

    if (g_pfnOrig_glViewport)
        g_pfnOrig_glViewport(x, y, width, height);
    else
        glViewport(x, y, width, height);
}

// Hook for GoldSrc R_DrawBrushModel (hw.dll RVA 0x249960) to stencil-tag opaque BSP brush entities (bit 0x04)
typedef void (__cdecl *PFN_R_DrawBrushModel)(cl_entity_t* e);
static PFN_R_DrawBrushModel g_pfnOrig_R_DrawBrushModel = NULL;

static void __cdecl Hook_R_DrawBrushModel(cl_entity_t* e)
{
    if (!g_pfnOrig_R_DrawBrushModel)
        return;

    bool bTagBrush = (g_bSceneFBOActive &&
                      g_Settings.master_enable &&
                      g_Settings.props_chrome_enable &&
                      g_Settings.chrome_apply_brushes &&
                      s_bSceneDepthStencil &&
                      e != NULL);

    if (bTagBrush)
    {
        int rm = e->curstate.rendermode;
        if (rm == kRenderTransTexture || rm == kRenderTransAdd || rm == kRenderGlow)
        {
            bTagBrush = false;
        }
        else if (e->curstate.skin == CONTENTS_WATER || e->curstate.skin == CONTENTS_SLIME || e->curstate.skin == CONTENTS_LAVA)
        {
            bTagBrush = false;
        }
        else if (e->model && e->model->nummodelsurfaces > 0 && e->model->surfaces)
        {
            bool allTurb = true;
            int start = e->model->firstmodelsurface;
            int count = e->model->nummodelsurfaces;
            if (start >= 0 && start + count <= e->model->numsurfaces)
            {
                for (int s = 0; s < count; ++s)
                {
                    if ((e->model->surfaces[start + s].flags & 0x10) == 0) // SURF_DRAWTURB
                    {
                        allTurb = false;
                        break;
                    }
                }
                if (allTurb)
                    bTagBrush = false;
            }
        }
    }

    if (bTagBrush)
    {
        glPushAttrib(GL_ENABLE_BIT | GL_STENCIL_BUFFER_BIT);
        glEnable(GL_STENCIL_TEST);
        glStencilMask(0x04);
        glStencilFunc(GL_ALWAYS, 0x04, 0x04);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        g_pfnOrig_R_DrawBrushModel(e);
        glPopAttrib();
    }
    else
    {
        g_pfnOrig_R_DrawBrushModel(e);
    }
}

// Forward declarations for deterministic skybox rendering & segmentation
static void UpdateSkyAnimation(void);
static void RenderCustomSkyInHook(void);
static void ResolveSkyMaskFromStencil(int width, int height);

// Hook for GoldSrc R_DrawSkyChain (hw.dll RVA 0x2513c0)
typedef void (__cdecl *PFN_R_DrawSkyChain)(void* s);
static PFN_R_DrawSkyChain g_pfnOrig_R_DrawSkyChain = NULL;

static void __cdecl Hook_R_DrawSkyChain(void* s)
{
    g_bSkyDrawnThisFrame = true;

    if (!g_Settings.master_enable)
    {
        if (g_pfnOrig_R_DrawSkyChain)
            g_pfnOrig_R_DrawSkyChain(s);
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
            // Direct Custom Skybox Rendering into Scene FBO with stencil bit 0x01
            RenderCustomSkyInHook();
            return;
        }
    }

    if (g_pfnOrig_R_DrawSkyChain)
    {
        if (g_bSceneFBOActive && g_uiSceneFBO != 0)
        {
            glPushAttrib(GL_ALL_ATTRIB_BITS);

            // Stencil Buffer Tagging: tag bit 0x01 cleanly (preserves water bit 0x02)
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(GL_ALWAYS, 1, 0x01);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            glStencilMask(0x01);

            glDepthMask(GL_FALSE);
            g_pfnOrig_R_DrawSkyChain(s);

            glPopAttrib();
            glDisable(GL_STENCIL_TEST);
        }
        else
        {
            g_pfnOrig_R_DrawSkyChain(s);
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
static GLint u_loc_fast_lastStand = -1;
static GLint u_loc_fast_hsImpact = -1;
static GLint u_loc_fast_viewProj = -1;
static GLint u_loc_fast_sunDir = -1;
static GLint u_loc_fast_gtaoTex = -1;
static GLint u_loc_fast_bloomTex = -1;
static GLint u_loc_fast_godRaysTex = -1;
static GLint u_loc_fast_gtaoEnable = -1;
static GLint u_loc_fast_gtaoIntensity = -1;
static GLint u_loc_fast_bloomEnable = -1;
static GLint u_loc_fast_bloomIntensity = -1;
static GLint u_loc_fast_godraysEnable = -1;
static GLint u_loc_fast_godraysIntensity = -1;
static GLint u_loc_fast_puddlesEnable = -1;
static GLint u_loc_fast_puddleCoverage = -1;
static GLint u_loc_fast_puddleReflect = -1;
static GLint u_loc_fast_puddleRain = -1;
static GLint u_loc_fast_procSkyEnable = -1;
static GLint u_loc_fast_hasSky = -1;
static GLint u_loc_fast_skyCloudCov = -1;
static GLint u_loc_fast_skyCloudSpeed = -1;
static GLint u_loc_fast_chromeEnable = -1;
static GLint u_loc_fast_chromeBrushesEnable = -1;
static GLint u_loc_fast_chromeWorldEnable = -1;
static GLint u_loc_fast_chromeIntensity = -1;
static GLint u_loc_fast_chromeFresnel = -1;
static GLint u_loc_fast_chromeStyle = -1;
static GLint u_loc_fast_chromeTint = -1;
static GLint u_loc_fast_roofMapTex = -1;
static GLint u_loc_fast_weatherMode = -1;
static GLint u_loc_fast_weatherIntensity = -1;
static GLint u_loc_fast_weatherCamExposure = -1;
static GLint u_loc_fast_weatherLightning = -1;
static GLint u_loc_fast_weatherLightningDir = -1;
static GLint u_loc_fast_weatherLensDrops = -1;
static GLint u_loc_fast_weatherLensStrength = -1;
static GLint u_loc_fast_weatherSnowCover = -1;
static GLint u_loc_fast_weatherSnowAmount = -1;
static GLint u_loc_fast_weatherAtmosphere = -1;
static GLint u_loc_fast_roofOriginXY = -1;
static GLint u_loc_fast_roofInvSize = -1;
static GLint u_loc_fast_weatherRoofClip = -1;
static GLint u_loc_fast_weatherStormMix = -1;
static GLint u_loc_fast_weatherWetness = -1;
static GLint u_loc_fast_weatherCloudTime = -1;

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
static GLint u_loc_grid_lastStand = -1;
static GLint u_loc_grid_hsImpact = -1;
static GLint u_loc_grid_viewProj = -1;
static GLint u_loc_grid_sunDir = -1;
static GLint u_loc_grid_gtaoTex = -1;
static GLint u_loc_grid_bloomTex = -1;
static GLint u_loc_grid_godRaysTex = -1;
static GLint u_loc_grid_gtaoEnable = -1;
static GLint u_loc_grid_gtaoIntensity = -1;
static GLint u_loc_grid_bloomEnable = -1;
static GLint u_loc_grid_bloomIntensity = -1;
static GLint u_loc_grid_godraysEnable = -1;
static GLint u_loc_grid_godraysIntensity = -1;
static GLint u_loc_grid_puddlesEnable = -1;
static GLint u_loc_grid_puddleCoverage = -1;
static GLint u_loc_grid_puddleReflect = -1;
static GLint u_loc_grid_puddleRain = -1;
static GLint u_loc_grid_procSkyEnable = -1;
static GLint u_loc_grid_hasSky = -1;
static GLint u_loc_grid_skyCloudCov = -1;
static GLint u_loc_grid_skyCloudSpeed = -1;
static GLint u_loc_grid_chromeEnable = -1;
static GLint u_loc_grid_chromeBrushesEnable = -1;
static GLint u_loc_grid_chromeWorldEnable = -1;
static GLint u_loc_grid_chromeIntensity = -1;
static GLint u_loc_grid_chromeFresnel = -1;
static GLint u_loc_grid_chromeStyle = -1;
static GLint u_loc_grid_chromeTint = -1;
static GLint u_loc_grid_roofMapTex = -1;
static GLint u_loc_grid_weatherMode = -1;
static GLint u_loc_grid_weatherIntensity = -1;
static GLint u_loc_grid_weatherCamExposure = -1;
static GLint u_loc_grid_weatherLightning = -1;
static GLint u_loc_grid_weatherLightningDir = -1;
static GLint u_loc_grid_weatherLensDrops = -1;
static GLint u_loc_grid_weatherLensStrength = -1;
static GLint u_loc_grid_weatherSnowCover = -1;
static GLint u_loc_grid_weatherSnowAmount = -1;
static GLint u_loc_grid_weatherAtmosphere = -1;
static GLint u_loc_grid_roofOriginXY = -1;
static GLint u_loc_grid_roofInvSize = -1;
static GLint u_loc_grid_weatherRoofClip = -1;
static GLint u_loc_grid_weatherStormMix = -1;
static GLint u_loc_grid_weatherWetness = -1;
static GLint u_loc_grid_weatherCloudTime = -1;

static float s_flLastStandIntensity = 0.0f;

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
static GLint u_loc_mb_depthTex = -1;
static GLint u_loc_mb_blurVec = -1;
static GLint u_loc_mb_rollVel = -1;
static GLint u_loc_mb_forwardVel = -1;
static GLint u_loc_mb_centerFocus = -1;
static GLint u_loc_mb_aspect = -1;
static GLint u_loc_mb_frameSeed = -1;
static GLint u_loc_mb_samples = -1;
static GLint u_loc_mb_halfResOutput = -1;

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
static cvar_t* g_pCvarMBHalfRes = NULL;
static cvar_t* g_pCvarMBKeepWeapon = NULL;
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
    {
        static cvar_t* s_pCvarDefaultFov = NULL;
        static cvar_t* s_pCvarWideYfov = NULL;
        if (!s_pCvarDefaultFov && gEngfuncs.pfnGetCvarPointer)
            s_pCvarDefaultFov = gEngfuncs.pfnGetCvarPointer("default_fov");
        if (!s_pCvarWideYfov && gEngfuncs.pfnGetCvarPointer)
            s_pCvarWideYfov = gEngfuncs.pfnGetCvarPointer("gl_widescreen_yfov");

        float fovDeg = (s_pCvarDefaultFov && s_pCvarDefaultFov->value > 1.0f) ? s_pCvarDefaultFov->value : 90.0f;
        if (fovDeg < 10.0f) fovDeg = 10.0f;
        if (fovDeg > 170.0f) fovDeg = 170.0f;

        const float deg2rad = 3.14159265358979323846f / 180.0f;
        float tanHalfH = tanf(fovDeg * 0.5f * deg2rad);
        bool wideYfov = (s_pCvarWideYfov && s_pCvarWideYfov->value != 0.0f);
        if (wideYfov)
        {
            tanHalfH *= (aspect / (4.0f / 3.0f));
        }
        if (tanHalfH > 1e-4f)
        {
            sx = 1.0f / tanHalfH;
            sy = sx * aspect;
        }
    }
    float P[16] = {
        sx,   0.0f, 0.0f,                                    0.0f,
        0.0f, sy,   0.0f,                                    0.0f,
        0.0f, 0.0f, -(zfar + znear) / (zfar - znear),       -1.0f,
        0.0f, 0.0f, -(2.0f * zfar * znear) / (zfar - znear), 0.0f
    };

    float VP[16];
    Matrix4_Multiply(P, V, VP);
    memcpy(g_matView, V, sizeof(g_matView));
    Matrix4_Invert(V, g_matInvView);
    memcpy(g_matViewProj, VP, sizeof(g_matViewProj));
    Matrix4_Invert(VP, outInv);
    g_bHasAnalyticalView = true;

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

static bool IsScenePipelineActive(bool* outPostProcess = NULL, bool* outParticles = NULL, bool* outMB = NULL, bool* outLastStand = NULL)
{
    bool anyLightingActive = g_Settings.master_enable && (g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable);
    bool anyGradingActive = g_Settings.master_enable && g_Settings.grading_enable;
    bool gridActive = g_Settings.master_enable && g_Settings.neon_grid_enable;
    bool fogActive = g_Settings.master_enable && g_Settings.fog_enable;
    bool waterActive = g_Settings.master_enable && g_Settings.water;
    bool gtaoActive = g_Settings.master_enable && g_Settings.gtao;
    bool bloomActive = g_Settings.master_enable && g_Settings.bloom;
    bool godraysActive = g_Settings.master_enable && g_Settings.godrays;
    bool puddlesActive = g_Settings.master_enable && g_Settings.puddles;
    bool procSkyActive = g_Settings.master_enable && g_Settings.proc_sky;
    bool customSkyActive = g_Settings.master_enable && g_Settings.custom_sky_enable;
    bool particleActive = g_Settings.master_enable && g_Settings.particle_enable;
    bool weatherActive = g_Settings.master_enable && (g_Settings.weather_mode > WEATHER_OFF || g_Settings.weather_dynamic);
    bool worldChromeActive = g_Settings.master_enable && g_Settings.props_chrome_enable &&
                             (g_Settings.chrome_apply_brushes || g_Settings.chrome_apply_world);
    bool skyActive = g_Settings.master_enable && (customSkyActive || procSkyActive || godraysActive || weatherActive ||
                     (g_Settings.sky_exclude_grading && (anyLightingActive || anyGradingActive || fogActive)));
    bool mbActive = WorldShader_IsMotionBlurEnabled();
    bool lastStandActive = (s_flLastStandIntensity > 0.001f);
    bool hsImpactActive = WorldHeadshot_IsScreenImpactActive();

    bool postProcessActive = (g_Settings.master_enable &&
        (anyLightingActive || anyGradingActive || gridActive || skyActive || fogActive ||
         waterActive || gtaoActive || bloomActive || godraysActive || puddlesActive ||
         procSkyActive || customSkyActive || worldChromeActive || weatherActive)) || lastStandActive || hsImpactActive;

    bool sceneActive = postProcessActive || particleActive || mbActive;
    if (sceneActive && g_Settings.backend_mode == BACKEND_HARDWARE_RAMP && !mbActive && !lastStandActive && !hsImpactActive)
        sceneActive = false;

    if (outPostProcess) *outPostProcess = postProcessActive;
    if (outParticles) *outParticles = particleActive;
    if (outMB) *outMB = mbActive;
    if (outLastStand) *outLastStand = lastStandActive;
    return sceneActive;
}

void WorldShader_CaptureCameraMatrices(void)
{
    if (!IsScenePipelineActive())
        return;

    float matMV[16], matProj[16], matVP[16], matInv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, matMV);
    glGetFloatv(GL_PROJECTION_MATRIX, matProj);
    Matrix4_Multiply(matProj, matMV, matVP);
    if (Matrix4_Invert(matVP, matInv))
    {
        memcpy(g_matView, matMV, sizeof(g_matView));
        Matrix4_Invert(matMV, g_matInvView);
        memcpy(g_matViewProj, matVP, sizeof(g_matViewProj));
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

void WorldShader_GetSunDirection(float outDir[3])
{
    if (!outDir)
        return;
    float elevDeg = g_Settings.sky_sun_elev;
    float azimDeg = g_Settings.sky_sun_azim;
    WorldWeather_GetEffectiveSun(&elevDeg, &azimDeg);
    if (elevDeg < 5.0f) elevDeg = 5.0f;
    if (elevDeg > 85.0f) elevDeg = 85.0f;

    const float deg2rad = 3.14159265358979323846f / 180.0f;
    float elev = elevDeg * deg2rad;
    float azim = azimDeg * deg2rad;

    float cosE = cosf(elev);
    float x = cosE * cosf(azim);
    float y = cosE * sinf(azim);
    float z = sinf(elev);
    float len = sqrtf(x * x + y * y + z * z);
    if (len > 1e-6f)
    {
        outDir[0] = x / len;
        outDir[1] = y / len;
        outDir[2] = z / len;
    }
    else
    {
        outDir[0] = 0.6f;
        outDir[1] = 0.5f;
        outDir[2] = 0.62f;
    }
}

void WorldShader_GetCameraPos(float outPos[3])
{
    if (!outPos) return;
    outPos[0] = g_vecCameraPos[0];
    outPos[1] = g_vecCameraPos[1];
    outPos[2] = g_vecCameraPos[2];
}

void WorldShader_GetViewMatrix(float outMat[16])
{
    if (outMat) memcpy(outMat, g_matView, sizeof(g_matView));
}

void WorldShader_GetInvViewMatrix(float outMat[16])
{
    if (outMat) memcpy(outMat, g_matInvView, sizeof(g_matInvView));
}

void WorldShader_GetViewProjMatrix(float outMat[16])
{
    if (outMat) memcpy(outMat, g_matViewProj, sizeof(g_matViewProj));
}

void WorldShader_GetInvViewProjMatrix(float outMat[16])
{
    if (outMat) memcpy(outMat, g_matInvViewProj, sizeof(g_matInvViewProj));
}

bool WorldShader_IsCameraMatrixCaptured(void)
{
    return g_bCameraMatrixCaptured;
}

void WorldShader_EnsureCameraMatricesFromCurrentProj(void)
{
    if (g_bCameraMatrixCaptured)
        return;

    float matV[16], matProj[16], matVP[16], matInv[16];
    glGetFloatv(GL_PROJECTION_MATRIX, matProj);
    if (g_bHasAnalyticalView)
    {
        memcpy(matV, g_matView, sizeof(matV));
    }
    else
    {
        glGetFloatv(GL_MODELVIEW_MATRIX, matV);
    }

    Matrix4_Multiply(matProj, matV, matVP);
    if (Matrix4_Invert(matVP, matInv))
    {
        memcpy(g_matView, matV, sizeof(g_matView));
        Matrix4_Invert(matV, g_matInvView);
        memcpy(g_matViewProj, matVP, sizeof(g_matViewProj));
        memcpy(g_matInvViewProj, matInv, sizeof(g_matInvViewProj));
        g_bCameraMatrixCaptured = true;
    }
}

GLuint WorldShader_GetSceneFBO(void)
{
    return g_uiSceneFBO;
}

GLuint WorldShader_GetSceneColorTex(void)
{
    return g_uiSceneColorTex;
}

GLuint WorldShader_GetSceneDepthTex(void)
{
    return g_uiSceneDepthTex;
}

GLuint WorldShader_GetSkyMaskTex(void)
{
    return g_uiSkyMaskTex;
}

int WorldShader_GetSceneWidth(void)
{
    return g_iSceneW;
}

int WorldShader_GetSceneHeight(void)
{
    return g_iSceneH;
}

bool WorldShader_IsSceneHDR(void)
{
    return s_bSceneHDR;
}

bool WorldShader_IsSceneDepthStencil(void)
{
    return s_bSceneDepthStencil;
}

unsigned int WorldShader_GetRenderFrameIndex(void)
{
    return g_uRenderFrameIndex;
}

bool WorldShader_HasSkyDrawnThisFrame(void)
{
    return g_bSkyDrawnThisFrame;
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
    WorldShader_SetViewportRaw(0, 0, g_iSceneW, g_iSceneH);

    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    // Depth test GL_LEQUAL with z = 1.0f ensures only pristine clear sky pixels (depth == 1.0f) are rendered!
    // Distant world walls (depth < 1.0f) are 100% protected and never painted over.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    // Stencil tagging: write bit 0x01 for all custom sky pixels (preserves water bit 0x02)
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0x01);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glStencilMask(0x01);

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
    WorldShader_SetViewportRaw(0, 0, width, height);

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    // Pass 1: Sky (stencil bit 0x01 -> R channel)
    // Depth test GL_LEQUAL with z_ndc = 0.9976f (depth = 0.9988f):
    // Since g_uiSkyMaskFBO shares g_uiSceneDepthTex with g_uiSceneFBO,
    // both untouched far depth (1.0) and HL25 skybox cube depth (0.9990..0.99986) pass,
    // while foreground models/weapons/walls (depth < 0.9988) fail!
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);

    if (s_bSceneDepthStencil)
    {
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_EQUAL, 0x01, 0x01);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    }
    else
    {
        glDisable(GL_STENCIL_TEST);
    }

    if (pglActiveTexture)
        pglActiveTexture(GL_TEXTURE0);
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    if (pglUseProgram)
        pglUseProgram(0);

    glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_FALSE);
    glColor4f(1.0f, 0.0f, 0.0f, 0.0f);
    glBegin(GL_QUADS);
    glVertex3f(-1.0f, -1.0f, 0.9976f);
    glVertex3f( 1.0f, -1.0f, 0.9976f);
    glVertex3f( 1.0f,  1.0f, 0.9976f);
    glVertex3f(-1.0f,  1.0f, 0.9976f);
    glEnd();

    // Foreground masks (MUST disable depth test since foreground depth < 0.9988)
    if (s_bSceneDepthStencil)
    {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_STENCIL_TEST);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

        // Pass 2: BSP Brush Entities (stencil bit 0x04 -> G channel)
        glColorMask(GL_FALSE, GL_TRUE, GL_FALSE, GL_FALSE);
        glStencilFunc(GL_EQUAL, 0x04, 0x04);
        glColor4f(0.0f, 1.0f, 0.0f, 0.0f);
        glBegin(GL_QUADS);
        glVertex3f(-1.0f, -1.0f, 0.0f);
        glVertex3f( 1.0f, -1.0f, 0.0f);
        glVertex3f( 1.0f,  1.0f, 0.0f);
        glVertex3f(-1.0f,  1.0f, 0.0f);
        glEnd();

        // Pass 3: ViewModel (stencil bit 0x08 -> B channel)
        glColorMask(GL_FALSE, GL_FALSE, GL_TRUE, GL_FALSE);
        glStencilFunc(GL_EQUAL, 0x08, 0x08);
        glColor4f(0.0f, 0.0f, 1.0f, 0.0f);
        glBegin(GL_QUADS);
        glVertex3f(-1.0f, -1.0f, 0.0f);
        glVertex3f( 1.0f, -1.0f, 0.0f);
        glVertex3f( 1.0f,  1.0f, 0.0f);
        glVertex3f(-1.0f,  1.0f, 0.0f);
        glEnd();

        // Pass 4: Water (stencil bit 0x02 -> A channel)
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
        glStencilFunc(GL_EQUAL, 0x02, 0x02);
        glColor4f(0.0f, 0.0f, 0.0f, 1.0f);
        glBegin(GL_QUADS);
        glVertex3f(-1.0f, -1.0f, 0.0f);
        glVertex3f( 1.0f, -1.0f, 0.0f);
        glVertex3f( 1.0f,  1.0f, 0.0f);
        glVertex3f(-1.0f,  1.0f, 0.0f);
        glEnd();
    }

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glDisable(GL_STENCIL_TEST);
    glPopAttrib();

    // Restore Scene FBO bindings (or engine FBO if scene is no longer active)
    if (g_bSceneFBOActive && g_uiSceneFBO != 0)
    {
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        WorldShader_SetViewportRaw(0, 0, width, height);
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

// Program 1: Fast Post-Process Fragment Shader (Includes ProcSky, Wet Floor SSR, PostFX, Fog, Lighting, Grading)
static const char* g_szFastPostProcessFS =
    "#version 120\n"
    "uniform sampler2D u_screenTex;\n"
    "uniform sampler2D u_depthTex;\n"
    "uniform sampler2D u_skyMaskTex;\n"
    "uniform sampler2D u_gtaoTex;\n"
    "uniform sampler2D u_bloomTex;\n"
    "uniform sampler2D u_godRaysTex;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform mat4 u_viewProj;\n"
    "uniform vec3 u_camPos;\n"
    "uniform vec3 u_sunDir;\n"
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
    "uniform int u_gtaoEnable;\n"
    "uniform float u_gtaoIntensity;\n"
    "uniform int u_bloomEnable;\n"
    "uniform float u_bloomIntensity;\n"
    "uniform int u_godraysEnable;\n"
    "uniform float u_godraysIntensity;\n"
    "\n"
    "uniform int u_puddlesEnable;\n"
    "uniform float u_puddleCoverage;\n"
    "uniform float u_puddleReflect;\n"
    "uniform float u_puddleRain;\n"
    "\n"
    "uniform int u_procSkyEnable;\n"
    "uniform int u_hasSky;\n"
    "uniform float u_skyCloudCov;\n"
    "uniform float u_skyCloudSpeed;\n"
    "\n"
    "uniform int u_chromeEnable;\n"
    "uniform int u_chromeBrushesEnable;\n"
    "uniform int u_chromeWorldEnable;\n"
    "uniform float u_chromeIntensity;\n"
    "uniform float u_chromeFresnel;\n"
    "uniform int u_chromeStyle;\n"
    "uniform vec3 u_chromeTint;\n"
    "\n"
    "uniform sampler2D u_roofMapTex;\n"
    "uniform int u_weatherMode;\n"
    "uniform float u_weatherIntensity;\n"
    "uniform float u_weatherCamExposure;\n"
    "uniform float u_weatherLightning;\n"
    "uniform vec3 u_weatherLightningDir;\n"
    "uniform int u_weatherLensDrops;\n"
    "uniform float u_weatherLensStrength;\n"
    "uniform int u_weatherSnowCover;\n"
    "uniform float u_weatherSnowAmount;\n"
    "uniform float u_weatherAtmosphere;\n"
    "uniform vec2 u_roofOriginXY;\n"
    "uniform float u_roofInvSize;\n"
    "uniform int u_weatherRoofClip;\n"
    "uniform float u_weatherStormMix;\n"
    "uniform float u_weatherWetness;\n"
    "uniform float u_weatherCloudTime;\n"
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
    "uniform float u_lastStand;\n"
    "uniform vec4 u_hsImpact;\n"
    "\n"
    "varying vec2 v_uv;\n"
    "\n"
    "float hash12(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * 0.1031);\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.x + p3.y) * p3.z);\n"
    "}\n"
    "\n"
    "vec2 hash22(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.xx + p3.yz) * p3.zy);\n"
    "}\n"
    "\n"
    "float valueNoise(vec2 p) {\n"
    "    vec2 i = floor(p);\n"
    "    vec2 f = fract(p);\n"
    "    vec2 u = f * f * (3.0 - 2.0 * f);\n"
    "    float a = hash12(i);\n"
    "    float b = hash12(i + vec2(1.0, 0.0));\n"
    "    float c = hash12(i + vec2(0.0, 1.0));\n"
    "    float d = hash12(i + vec2(1.0, 1.0));\n"
    "    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);\n"
    "}\n"
    "\n"
    "float fbm4(vec2 p) {\n"
    "    float v = 0.0;\n"
    "    float a = 0.5;\n"
    "    mat2 rot = mat2(0.80, -0.60, 0.60, 0.80);\n"
    "    for (int i = 0; i < 4; i++) {\n"
    "        v += a * valueNoise(p);\n"
    "        p = rot * p * 2.03 + vec2(17.1, 31.7);\n"
    "        a *= 0.5;\n"
    "    }\n"
    "    return v;\n"
    "}\n"
    "\n"
    "vec3 ReconstructWorldPos(vec2 uv, float d) {\n"
    "    vec4 ndc = vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);\n"
    "    vec4 worldH = u_invViewProj * ndc;\n"
    "    float invW = (abs(worldH.w) > 0.00001) ? (1.0 / worldH.w) : 1.0;\n"
    "    return worldH.xyz * invW;\n"
    "}\n"
    "\n"
    "vec3 ReconstructEdgeSafeNormal(vec2 uv, vec3 centerPos, float centerDepth) {\n"
    "    vec2 texel = 1.0 / max(u_screenSize, vec2(1.0));\n"
    "    vec2 uvL = uv - vec2(texel.x, 0.0);\n"
    "    vec2 uvR = uv + vec2(texel.x, 0.0);\n"
    "    vec2 uvD = uv - vec2(0.0, texel.y);\n"
    "    vec2 uvU = uv + vec2(0.0, texel.y);\n"
    "    vec2 uvL2 = uv - vec2(texel.x * 2.0, 0.0);\n"
    "    vec2 uvR2 = uv + vec2(texel.x * 2.0, 0.0);\n"
    "    vec2 uvD2 = uv - vec2(0.0, texel.y * 2.0);\n"
    "    vec2 uvU2 = uv + vec2(0.0, texel.y * 2.0);\n"
    "    vec2 cL = clamp(uvL, 0.001, 0.999);\n"
    "    vec2 cR = clamp(uvR, 0.001, 0.999);\n"
    "    vec2 cD = clamp(uvD, 0.001, 0.999);\n"
    "    vec2 cU = clamp(uvU, 0.001, 0.999);\n"
    "    float dL = texture2D(u_depthTex, cL).r;\n"
    "    float dR = texture2D(u_depthTex, cR).r;\n"
    "    float dD = texture2D(u_depthTex, cD).r;\n"
    "    float dU = texture2D(u_depthTex, cU).r;\n"
    "    float dL2 = texture2D(u_depthTex, clamp(uvL2, 0.001, 0.999)).r;\n"
    "    float dR2 = texture2D(u_depthTex, clamp(uvR2, 0.001, 0.999)).r;\n"
    "    float dD2 = texture2D(u_depthTex, clamp(uvD2, 0.001, 0.999)).r;\n"
    "    float dU2 = texture2D(u_depthTex, clamp(uvU2, 0.001, 0.999)).r;\n"
    "    float errL = (uvL2.x < 0.001) ? 1e6 : abs((2.0 * dL - dL2) - centerDepth);\n"
    "    float errR = (uvR2.x > 0.999) ? 1e6 : abs((2.0 * dR - dR2) - centerDepth);\n"
    "    float errD = (uvD2.y < 0.001) ? 1e6 : abs((2.0 * dD - dD2) - centerDepth);\n"
    "    float errU = (uvU2.y > 0.999) ? 1e6 : abs((2.0 * dU - dU2) - centerDepth);\n"
    "    vec3 ddx = (errR < errL) ? (ReconstructWorldPos(cR, dR) - centerPos) : (centerPos - ReconstructWorldPos(cL, dL));\n"
    "    vec3 ddy = (errU < errD) ? (ReconstructWorldPos(cU, dU) - centerPos) : (centerPos - ReconstructWorldPos(cD, dD));\n"
    "    vec3 n = cross(ddx, ddy);\n"
    "    float nLen = length(n);\n"
    "    n = (nLen > 1e-5) ? (n / nLen) : vec3(0.0, 0.0, 1.0);\n"
    "    if (dot(n, u_camPos - centerPos) < 0.0) n = -n;\n"
    "    return n;\n"
    "}\n"
    "\n"
    "float EvalRoofCellMask(vec2 cellIdx, float wz) {\n"
    "    vec2 uv = (clamp(cellIdx, vec2(0.0), vec2(95.0)) + vec2(0.5)) / 96.0;\n"
    "    vec2 roof = texture2D(u_roofMapTex, uv).rg;\n"
    "    if (roof.g < 0.5) return 0.0;\n"
    "    if (roof.g < 1.5) return 1.0;\n"
    "    return smoothstep(roof.r - 56.0, roof.r - 24.0, wz);\n"
    "}\n"
    "\n"
    "float WeatherOutdoorMask(vec3 wpos, vec3 nrm) {\n"
    "    if (u_weatherRoofClip == 0) return 1.0;\n"
    "    // Offset slightly along outward surface normal so walls/crates aligned on 24u roof grid planes never Z-fight\n"
    "    vec3 sp = wpos + vec3(nrm.xy * 10.0, nrm.z * 2.0);\n"
    "    vec2 ruv = (sp.xy - u_roofOriginXY) * u_roofInvSize;\n"
    "    if (ruv.x < 0.005 || ruv.x > 0.995 || ruv.y < 0.005 || ruv.y > 0.995) return 1.0;\n"
    "    vec2 gridPos = ruv * 96.0 - vec2(0.5);\n"
    "    vec2 baseCell = floor(gridPos);\n"
    "    vec2 frac = clamp(gridPos - baseCell, 0.0, 1.0);\n"
    "    vec2 f = frac * frac * (3.0 - 2.0 * frac);\n"
    "    float m00 = EvalRoofCellMask(baseCell + vec2(0.0, 0.0), sp.z);\n"
    "    float m10 = EvalRoofCellMask(baseCell + vec2(1.0, 0.0), sp.z);\n"
    "    float m01 = EvalRoofCellMask(baseCell + vec2(0.0, 1.0), sp.z);\n"
    "    float m11 = EvalRoofCellMask(baseCell + vec2(1.0, 1.0), sp.z);\n"
    "    return mix(mix(m00, m10, f.x), mix(m01, m11, f.x), f.y);\n"
    "}\n"
    "\n"
    "vec3 EvalProceduralSky(vec3 dir) {\n"
    "    vec3 d = normalize(dir);\n"
    "    float z = clamp(d.z, -0.2, 1.0);\n"
    "    float horizonFactor = pow(1.0 - clamp(z, 0.0, 1.0), 3.2);\n"
    "    float sunDot = max(dot(d, u_sunDir), 0.0);\n"
    "    float sunElev = clamp(u_sunDir.z, 0.05, 1.0);\n"
    "\n"
    "    bool dynSky = (u_weatherStormMix >= 0.0);\n"
    "    vec3 zenithCol = dynSky ? vec3(0.14, 0.34, 0.72) : vec3(0.11, 0.34, 0.78);\n"
    "    vec3 horizonCol = dynSky ? vec3(0.56, 0.72, 0.86) : vec3(0.58, 0.76, 0.94);\n"
    "    vec3 sunCol = dynSky ? vec3(0.98, 0.94, 0.86) : vec3(1.00, 0.94, 0.82);\n"
    "\n"
    "    float atm = clamp(u_weatherAtmosphere, 0.0, 1.5);\n"
    "    float stormMix = 0.0;\n"
    "    float snowSkyMix = 0.0;\n"
    "    if (u_weatherStormMix >= 0.0) {\n"
    "        stormMix = clamp(u_weatherStormMix * clamp(atm, 0.35, 1.4), 0.0, 0.98);\n"
    "    } else if (u_weatherMode == 1) stormMix = clamp((0.42 + 0.18 * u_weatherIntensity) * clamp(atm, 0.35, 1.4), 0.0, 0.80);\n"
    "    else if (u_weatherMode == 2) stormMix = clamp((0.82 + 0.16 * u_weatherIntensity) * clamp(atm, 0.45, 1.4), 0.0, 0.98);\n"
    "    else if (u_weatherMode == 3) snowSkyMix = clamp((0.58 + 0.18 * u_weatherIntensity) * clamp(atm, 0.35, 1.4), 0.0, 0.88);\n"
    "    else if (u_weatherMode == 4) snowSkyMix = clamp((0.85 + 0.12 * u_weatherIntensity) * clamp(atm, 0.45, 1.4), 0.0, 0.98);\n"
    "\n"
    "    float sunsetFactor = clamp(1.0 - smoothstep(0.08, 0.55, sunElev), 0.0, 1.0);\n"
    "    if (u_sunsetEnable != 0) {\n"
    "        sunsetFactor = max(sunsetFactor, clamp(u_sunsetWarmth, 0.35, 1.0));\n"
    "    }\n"
    "    float skySunScale = dynSky ? 0.62 : 1.0;\n"
    "    zenithCol = mix(zenithCol, vec3(0.18, 0.22, 0.42), sunsetFactor * (0.75 * skySunScale));\n"
    "    horizonCol = mix(horizonCol, dynSky ? vec3(0.90, 0.60, 0.42) : vec3(0.98, 0.52, 0.28), sunsetFactor * (0.82 * skySunScale));\n"
    "    sunCol = mix(sunCol, dynSky ? vec3(0.98, 0.76, 0.52) : vec3(1.00, 0.68, 0.34), sunsetFactor * (0.75 * skySunScale));\n"
    "\n"
    "    if (stormMix > 0.01) {\n"
    "        zenithCol = mix(zenithCol, vec3(0.042, 0.058, 0.088), stormMix);\n"
    "        horizonCol = mix(horizonCol, vec3(0.135, 0.170, 0.225), stormMix);\n"
    "        sunCol = mix(sunCol, vec3(0.38, 0.45, 0.56), stormMix);\n"
    "    } else if (snowSkyMix > 0.01) {\n"
    "        zenithCol = mix(zenithCol, vec3(0.28, 0.35, 0.45), snowSkyMix);\n"
    "        horizonCol = mix(horizonCol, vec3(0.60, 0.67, 0.76), snowSkyMix);\n"
    "        sunCol = mix(sunCol, vec3(0.78, 0.84, 0.92), snowSkyMix);\n"
    "    }\n"
    "\n"
    "    if (u_nightEnable != 0) {\n"
    "        float nStrength = clamp(u_nightDarkness, 0.2, 1.0);\n"
    "        zenithCol = mix(zenithCol, u_nightTint * vec3(0.28, 0.35, 0.55), nStrength);\n"
    "        horizonCol = mix(horizonCol, u_nightTint * vec3(0.55, 0.65, 0.85), nStrength);\n"
    "        sunCol = mix(sunCol, vec3(0.68, 0.80, 1.00), nStrength * 0.85);\n"
    "    }\n"
    "\n"
    "    vec3 sky = mix(zenithCol, horizonCol, horizonFactor);\n"
    "    float sunAtten = clamp(1.0 - stormMix * 0.96 - snowSkyMix * 0.80, 0.02, 1.0);\n"
    "    float mie = dynSky\n"
    "                ? (pow(sunDot, 8.0) * 0.26 + pow(sunDot, 48.0) * 0.38)\n"
    "                : (pow(sunDot, 8.0) * 0.42 + pow(sunDot, 48.0) * 0.55);\n"
    "    float mieGain = dynSky ? (0.50 + 0.28 * sunsetFactor) : (0.65 + 0.55 * sunsetFactor);\n"
    "    sky += sunCol * mie * mieGain * sunAtten;\n"
    "\n"
    "    float cosTheta = dot(d, u_sunDir);\n"
    "    float sunDisc = smoothstep(0.99915, 0.99965, cosTheta);\n"
    "    float limb = clamp((cosTheta - 0.99915) / (1.0 - 0.99915), 0.0, 1.0);\n"
    "    float limbDark = pow(limb, 0.35);\n"
    "    float sunIntensity = ((u_nightEnable != 0) ? 1.8 : (dynSky ? 3.0 : 4.2)) * sunAtten;\n"
    "    sky += sunCol * sunDisc * limbDark * sunIntensity;\n"
    "\n"
    "    float effCloudCov = u_skyCloudCov;\n"
    "    if (u_weatherStormMix < 0.0) {\n"
    "        if (stormMix > 0.01) effCloudCov = max(effCloudCov, mix(0.76, 0.97, stormMix));\n"
    "        if (snowSkyMix > 0.01) effCloudCov = max(effCloudCov, mix(0.68, 0.94, snowSkyMix));\n"
    "    }\n"
    "    if (d.z > 0.01 && effCloudCov > 0.01) {\n"
    "        float planeT = 220.0 / max(d.z, 0.035);\n"
    "        vec2 cloudUV = d.xy * planeT * 0.0024;\n"
    "        float cloudSpeedMult = (stormMix > 0.01) ? (1.2 + stormMix * 1.9) : (1.0 + snowSkyMix * 0.9);\n"
    "        float cloudTimeArg = (u_weatherStormMix >= 0.0) ? u_weatherCloudTime : (u_time * u_skyCloudSpeed * cloudSpeedMult);\n"
    "        vec2 wind = vec2(0.025, 0.012) * cloudTimeArg;\n"
    "        float c1 = fbm4(cloudUV + wind);\n"
    "        float c2 = fbm4(cloudUV * 2.25 - wind * 1.45 + vec2(4.3, 9.1));\n"
    "        float densityRaw = c1 * 0.62 + c2 * 0.38;\n"
    "        float covThresh = mix(0.82, 0.22, clamp(effCloudCov, 0.0, 1.0));\n"
    "        float cloudAlpha = smoothstep(covThresh, covThresh + 0.22, densityRaw);\n"
    "        cloudAlpha *= smoothstep(0.01, 0.14, d.z);\n"
    "        float silver = (pow(sunDot, 6.0) * 0.75 + pow(sunDot, 24.0) * 0.95) * sunAtten;\n"
    "        float selfShadow = clamp(1.0 - (densityRaw - covThresh) * 1.65, 0.22, 1.0);\n"
    "        vec3 cloudBase = mix(horizonCol * 0.85, vec3(0.95, 0.97, 1.0), 0.55);\n"
    "        if (stormMix > 0.01) {\n"
    "            vec3 darkStormCloud = mix(vec3(0.06, 0.08, 0.11), vec3(0.24, 0.28, 0.35), selfShadow);\n"
    "            cloudBase = mix(cloudBase, darkStormCloud, stormMix * 0.96);\n"
    "        } else if (snowSkyMix > 0.01) {\n"
    "            cloudBase = mix(cloudBase, vec3(0.68, 0.74, 0.82), snowSkyMix * 0.85);\n"
    "        }\n"
    "        if (u_nightEnable != 0) {\n"
    "            cloudBase = u_nightTint * 0.50;\n"
    "        } else if ((u_sunsetEnable != 0 || dynSky) && stormMix < 0.65) {\n"
    "            cloudBase = mix(cloudBase, dynSky ? vec3(0.92, 0.72, 0.58) : vec3(0.96, 0.62, 0.48), sunsetFactor * (dynSky ? 0.38 : 0.68) * (1.0 - stormMix));\n"
    "        }\n"
    "        vec3 cloudLit = cloudBase * mix(selfShadow, 1.0, stormMix * 0.5) + sunCol * silver * (0.45 + 0.55 * selfShadow);\n"
    "        if (u_weatherLightning > 0.005) {\n"
    "            vec3 lDir = normalize(u_weatherLightningDir);\n"
    "            float lDot = max(dot(d, lDir), 0.0);\n"
    "            float sheetGlow = pow(lDot, 4.0) * 1.85 + pow(lDot, 22.0) * 2.4 + 0.28;\n"
    "            cloudLit += vec3(0.72, 0.84, 1.00) * (sheetGlow * u_weatherLightning * (0.55 + 0.45 * cloudAlpha));\n"
    "        }\n"
    "        sky = mix(sky, cloudLit, clamp(cloudAlpha * 0.96, 0.0, 1.0));\n"
    "    }\n"
    "\n"
    "    if (u_weatherLightning > 0.06 && d.z > 0.02) {\n"
    "        vec3 lDir = normalize(u_weatherLightningDir);\n"
    "        float lDotSky = max(dot(d, lDir), 0.0);\n"
    "        sky += vec3(0.65, 0.78, 1.00) * (pow(lDotSky, 10.0) * 1.35 + 0.16) * u_weatherLightning;\n"
    "        if (lDotSky > 0.72) {\n"
    "            vec3 lRight = normalize(cross(vec3(0.0, 0.0, 1.0), lDir));\n"
    "            vec3 lUp = cross(lDir, lRight);\n"
    "            float bx = dot(d - lDir, lRight);\n"
    "            float by = dot(d - lDir, lUp);\n"
    "            float zig = sin(by * 34.0 + floor(u_time * 3.0) * 5.7) * 0.018\n"
    "                      + sin(by * 88.0 - floor(u_time * 3.0) * 11.3) * 0.007;\n"
    "            float boltDist = abs(bx - zig);\n"
    "            float boltV = smoothstep(0.32, 0.02, abs(by));\n"
    "            float boltCore = exp(-boltDist * 320.0) * boltV;\n"
    "            float boltHalo = exp(-boltDist * 45.0) * boltV * 0.55;\n"
    "            float b2x = bx - (zig + max(0.0, -by - 0.02) * 0.42 + sin(by * 62.0) * 0.006);\n"
    "            float branch = exp(-abs(b2x) * 380.0) * smoothstep(0.02, -0.04, by) * smoothstep(-0.26, -0.10, by) * 0.75;\n"
    "            sky += vec3(0.82, 0.92, 1.00) * ((boltCore * 3.2 + boltHalo + branch * 2.2) * u_weatherLightning);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    if (d.z < 0.0) {\n"
    "        sky = mix(sky, horizonCol * 0.45, smoothstep(0.0, -0.18, d.z));\n"
    "    }\n"
    "    return sky;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec4 baseColor = texture2D(u_screenTex, v_uv);\n"
    "    vec3 origTexColor = baseColor.rgb;\n"
    "    float depth = texture2D(u_depthTex, v_uv).r;\n"
    "    vec4 skyMaskVec = texture2D(u_skyMaskTex, v_uv);\n"
    "    float skyMask = skyMaskVec.r;\n"
    "    bool isSky = (skyMask > 0.5 || depth >= u_skyThreshold);\n"
    "    bool isWater = (skyMaskVec.a > 0.5);\n"
    "    bool isViewModel = (skyMaskVec.b > 0.5);\n"
    "    bool isBrush = (skyMaskVec.g > 0.5);\n"
    "\n"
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
    "    // Effect 6: Procedural Live Sky + Sun + Volumetric FBM Clouds\n"
    "    if (isSky && u_procSkyEnable != 0) {\n"
    "        vec3 farPos = ReconstructWorldPos(v_uv, 1.0);\n"
    "        vec3 skyRay = farPos - u_camPos;\n"
    "        float skyRayLen = length(skyRay);\n"
    "        vec3 viewDir = (skyRayLen > 1e-5) ? (skyRay / skyRayLen) : vec3(1.0, 0.0, 0.2);\n"
    "        vec3 procSkyCol = EvalProceduralSky(viewDir);\n"
    "        if (u_customSkyEnable != 0) {\n"
    "            baseColor.rgb = mix(baseColor.rgb, procSkyCol, 0.72);\n"
    "        } else {\n"
    "            baseColor.rgb = procSkyCol;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Shared edge-safe world normal for BSP Brush/World Chrome, Wet Floor Puddles & Dynamic Snow Cover (at most 1x per pixel)\n"
    "    bool wantWorldChrome = (!isSky && !isWater && !isViewModel && hasWorldPos && depth > 0.15 &&\n"
    "                            u_chromeEnable != 0 &&\n"
    "                            ((isBrush && u_chromeBrushesEnable != 0) || (!isBrush && u_chromeWorldEnable != 0)));\n"
    "    bool dynWeather = (u_weatherStormMix >= 0.0);\n"
    "    bool wantPuddles = (!isSky && !isWater && !isViewModel && u_puddlesEnable != 0 && hasWorldPos && depth > 0.15 &&\n"
    "                        (!dynWeather || u_weatherWetness > 0.01));\n"
    "    bool wantSnowCover = (!isSky && !isWater && !isViewModel && hasWorldPos && depth > 0.15 &&\n"
    "                          u_weatherMode >= 3 && u_weatherSnowCover != 0 && u_weatherSnowAmount > 0.01);\n"
    "    bool wantWetSheen = (!isSky && !isWater && !isViewModel && hasWorldPos && depth > 0.15 && u_weatherAtmosphere > 0.05 &&\n"
    "                         (dynWeather ? (u_weatherWetness > 0.01) : (u_weatherMode == 1 || u_weatherMode == 2)));\n"
    "    bool wantWeatherMask = (!isSky && !isViewModel && hasWorldPos && depth > 0.15 &&\n"
    "                            (dynWeather ? (u_weatherAtmosphere > 0.01 || u_weatherStormMix > 0.01 || u_weatherWetness > 0.01) : (u_weatherMode > 0)));\n"
    "    vec3 worldNormal = vec3(0.0, 0.0, 1.0);\n"
    "    if (wantWorldChrome || wantPuddles || wantSnowCover || wantWetSheen || wantWeatherMask) {\n"
    "        worldNormal = ReconstructEdgeSafeNormal(v_uv, worldPos, depth);\n"
    "    }\n"
    "    float cachedOutdoorMask = wantWeatherMask ? WeatherOutdoorMask(worldPos, worldNormal) : 1.0;\n"
    "\n"
    "    // Clean Organic Powdery Snow Cover on outdoor surfaces (ZERO square artifacts, suppresses puddle glare)\n"
    "    float appliedSnowMask = 0.0;\n"
    "    if (wantSnowCover) {\n"
    "        float upSlope = smoothstep(0.56, 0.86, worldNormal.z);\n"
    "        if (upSlope > 0.005) {\n"
    "            float outdoor = cachedOutdoorMask;\n"
    "            if (outdoor > 0.005) {\n"
    "                float n1 = fbm4(worldPos.xy * 0.009);\n"
    "                float n2 = fbm4(worldPos.xy * 0.036 + vec2(7.3, 2.9));\n"
    "                float grain = fbm4(worldPos.xy * 0.18 + vec2(13.1, 5.4));\n"
    "                float snowThreshold = 1.0 - clamp(u_weatherSnowAmount, 0.05, 1.0) * 0.90;\n"
    "                float coverVal = upSlope * 0.72 + n1 * 0.34 + n2 * 0.12;\n"
    "                float snowMask = smoothstep(snowThreshold - 0.12, snowThreshold + 0.18, coverVal) * upSlope * outdoor;\n"
    "                snowMask = clamp(snowMask, 0.0, 0.90);\n"
    "                if (snowMask > 0.002) {\n"
    "                    appliedSnowMask = snowMask;\n"
    "                    float surfLum = clamp(dot(origTexColor, vec3(0.299, 0.587, 0.114)) * 1.25, 0.18, 0.96);\n"
    "                    vec3 shadowSnow = vec3(0.52, 0.62, 0.75);\n"
    "                    vec3 litSnow = vec3(0.84, 0.88, 0.93);\n"
    "                    vec3 snowCol = mix(shadowSnow, litSnow, smoothstep(0.18, 0.86, surfLum));\n"
    "                    snowCol *= (0.50 + 0.55 * surfLum) * (0.93 + 0.11 * grain);\n"
    "                    baseColor.rgb = mix(baseColor.rgb, clamp(snowCol, 0.0, 0.88), snowMask);\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Rain-Soaked Outdoor Wet Darkening & Damp Sky Fresnel Sheen (even when puddles are off!)\n"
    "    if (wantWetSheen) {\n"
    "        float outM = cachedOutdoorMask;\n"
    "        if (outM > 0.005) {\n"
    "            float atm = clamp(u_weatherAtmosphere, 0.0, 1.5);\n"
    "            float wetBase = (dynWeather ? (clamp(u_weatherWetness, 0.0, 1.0) * 0.85) : ((u_weatherMode == 2) ? 0.85 : 0.45)) * clamp(atm, 0.25, 1.35);\n"
    "            float wetAmt = clamp(outM * wetBase * (0.45 + 0.55 * clamp(worldNormal.z, 0.0, 1.0)), 0.0, 0.85);\n"
    "            baseColor.rgb *= mix(1.0, 0.74, wetAmt);\n"
    "            vec3 Vw = (camDist > 1e-3) ? ((u_camPos - worldPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "            vec3 Nw = worldNormal;\n"
    "            if (dot(Nw, Vw) < 0.0) Nw = -Nw;\n"
    "            float fres = pow(1.0 - clamp(dot(Nw, Vw), 0.0, 1.0), 3.6);\n"
    "            float dampGlow = fres * wetAmt * (0.16 + 0.22 * u_weatherLightning) * (1.0 - smoothstep(650.0, 1500.0, camDist));\n"
    "            baseColor.rgb += vec3(0.42, 0.52, 0.66) * dampGlow;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // R2: BSP Brush Objects & Map Geometry Metallic Chrome\n"
    "    if (wantWorldChrome) {\n"
    "        vec3 V = (camDist > 1e-3) ? ((u_camPos - worldPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "        vec3 N = worldNormal;\n"
    "        if (dot(N, V) < 0.0) N = -N;\n"
    "        vec3 R = reflect(-V, N);\n"
    "\n"
    "        vec3 sunDir = normalize(u_sunDir);\n"
    "        vec3 fillDir = normalize(vec3(-0.42, 0.58, 0.70));\n"
    "\n"
    "        float skyGrad = clamp(R.z * 0.5 + 0.5, 0.0, 1.0);\n"
    "        float horizonBand = pow(clamp(1.0 - abs(R.z), 0.0, 1.0), 4.5);\n"
    "        float sunEnvSpec = pow(clamp(dot(R, sunDir), 0.0, 1.0), 24.0);\n"
    "        float fillEnvSpec = pow(clamp(dot(R, fillDir), 0.0, 1.0), 12.0);\n"
    "\n"
    "        vec3 envCol = mix(vec3(0.14, 0.16, 0.20), vec3(0.76, 0.86, 0.98), skyGrad);\n"
    "        envCol += vec3(0.95, 0.98, 1.00) * horizonBand * 0.75;\n"
    "        envCol += vec3(1.25, 1.18, 1.05) * sunEnvSpec * 1.55;\n"
    "        envCol += vec3(0.55, 0.65, 0.80) * fillEnvSpec * 0.65;\n"
    "\n"
    "        float fresnelC = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), clamp(u_chromeFresnel, 1.0, 5.0));\n"
    "        float styleBoost = (u_chromeStyle == 4) ? 1.18 : ((u_chromeStyle == 1) ? 1.08 : 1.0);\n"
    "        float baseLum = clamp(dot(baseColor.rgb, vec3(0.299, 0.587, 0.114)) * 1.35, 0.22, 1.15);\n"
    "        vec3 chromeRGB = envCol * u_chromeTint * (0.42 + 0.58 * baseLum) * styleBoost + u_chromeTint * (fresnelC * 0.55);\n"
    "\n"
    "        if (isBrush) {\n"
    "            vec3 litDiffuse = baseColor.rgb * clamp(0.85 + 0.35 * baseLum, 0.45, 1.25);\n"
    "            float reflectAmt = clamp(u_chromeIntensity * (0.45 + 0.55 * fresnelC), 0.0, 0.94);\n"
    "            baseColor.rgb = mix(litDiffuse, chromeRGB, reflectAmt);\n"
    "        } else {\n"
    "            float sheenAmt = clamp(u_chromeIntensity * (0.14 + 0.44 * fresnelC), 0.0, 0.55);\n"
    "            float distFade = 1.0 - smoothstep(1400.0, 2600.0, camDist);\n"
    "            vec3 specAdd = u_chromeTint * (sunEnvSpec * 0.45 + fillEnvSpec * 0.18) * u_chromeIntensity;\n"
    "            baseColor.rgb = mix(baseColor.rgb, chromeRGB * (0.65 + 0.35 * baseColor.rgb), sheenAmt * distFade) + specAdd * distFade;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Effect 5: Wet Floor / Puddles with Surface-Aligned SSR & Animated Raindrop Ripples\n"
    "    if (wantPuddles) {\n"
    "        vec3 surfN = normalize(worldNormal);\n"
    "        float upGuard = smoothstep(0.72, 0.86, surfN.z);\n"
    "        if (upGuard > 0.001) {\n"
    "            float puddleNoise = fbm4(worldPos.xy * 0.0085);\n"
    "            // Gently drain standing water on steeper ramps while avoiding razor-sharp cutoffs at flat-to-slope seams\n"
    "            float slopeDrain = (1.0 - smoothstep(0.86, 0.985, surfN.z)) * 0.18;\n"
    "            float pNoise = puddleNoise - slopeDrain;\n"
    "            float dynWet = dynWeather ? clamp(u_weatherWetness, 0.0, 1.0) : 1.0;\n"
    "            float effPudCov = dynWeather ? (u_puddleCoverage * smoothstep(0.0, 0.85, dynWet)) : u_puddleCoverage;\n"
    "            float covThresh = 1.0 - clamp(effPudCov, 0.02, 0.95);\n"
    "            float puddleFade = dynWeather ? smoothstep(0.06, 0.45, dynWet) : 1.0;\n"
    "            float dampFade = dynWeather ? smoothstep(0.01, 0.35, dynWet) : 1.0;\n"
    "            float puddleMask = smoothstep(covThresh - 0.05, covThresh + 0.05, pNoise) * upGuard * (1.0 - appliedSnowMask * 0.92) * puddleFade;\n"
    "            float wetMask = smoothstep(covThresh - 0.16, covThresh + 0.02, pNoise) * upGuard * (1.0 - appliedSnowMask * 0.85) * dampFade;\n"
    "            baseColor.rgb *= mix(1.0, 0.62, wetMask);\n"
    "\n"
    "            if (puddleMask > 0.001) {\n"
    "                vec2 rippleNormal = vec2(0.0);\n"
    "                if (u_puddleRain > 0.01) {\n"
    "                    vec2 rUV = worldPos.xy * 0.055;\n"
    "                    vec2 cell = floor(rUV);\n"
    "                    vec2 loc = fract(rUV);\n"
    "                    for (int ry = -1; ry <= 1; ry++) {\n"
    "                        for (int rx = -1; rx <= 1; rx++) {\n"
    "                            vec2 nb = vec2(float(rx), float(ry));\n"
    "                            vec2 rnd = hash22(cell + nb);\n"
    "                            vec2 center = nb + 0.15 + 0.70 * rnd;\n"
    "                            vec2 diff = loc - center;\n"
    "                            float dist = length(diff);\n"
    "                            float tPhase = fract(u_time * 1.15 + rnd.x * 7.13 + rnd.y * 3.71);\n"
    "                            float rad = tPhase * 1.15;\n"
    "                            float ring = exp(-abs(dist - rad) * 14.0) * (1.0 - tPhase);\n"
    "                            float wave = sin((dist - rad) * 34.0) * ring;\n"
    "                            vec2 dir2 = (dist > 0.001) ? (diff / dist) : vec2(0.0);\n"
    "                            rippleNormal += dir2 * wave;\n"
    "                        }\n"
    "                    }\n"
    "                    rippleNormal *= (0.18 * u_puddleRain * puddleMask);\n"
    "                }\n"
    "\n"
    "                // Align puddle normal and rain ripples to the actual surface tangent plane (fixes crooked/cut reflections on ramps!)\n"
    "                vec3 upRef = (abs(surfN.z) < 0.99) ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);\n"
    "                vec3 tanT = normalize(cross(upRef, surfN));\n"
    "                vec3 tanB = cross(surfN, tanT);\n"
    "                vec3 puddleN = normalize(surfN + tanT * rippleNormal.x + tanB * rippleNormal.y);\n"
    "                vec3 V = (camDist > 1e-3) ? ((worldPos - u_camPos) / camDist) : vec3(0.0, 0.0, -1.0);\n"
    "                if (dot(puddleN, -V) < 0.0) puddleN = surfN;\n"
    "                vec3 R = reflect(V, puddleN);\n"
    "                if (dot(R, surfN) < 0.02) R = reflect(V, surfN);\n"
    "\n"
    "                vec3 hitCol = vec3(0.0);\n"
    "                float hitEdgeW = 0.0;\n"
    "                bool hitGeom = false;\n"
    "                bool hitSky = false;\n"
    "                float originBias = max(0.35, camDist * 0.0025);\n"
    "                vec3 rayOrigin = worldPos + surfN * originBias;\n"
    "\n"
    "                if (dot(R, surfN) > 0.005) {\n"
    "                    float prevT = 0.0;\n"
    "                    float loT = 0.0;\n"
    "                    float hiT = 0.0;\n"
    "                    bool crossed = false;\n"
    "                    float stepBase = max(5.0, camDist * 0.012);\n"
    "                    for (int s = 1; s <= 24; s++) {\n"
    "                        float fs = float(s);\n"
    "                        float curT = prevT + stepBase + fs * 2.2 + fs * fs * 0.14;\n"
    "                        vec3 rayPos = rayOrigin + R * curT;\n"
    "                        vec4 clipP = u_viewProj * vec4(rayPos, 1.0);\n"
    "                        if (clipP.w <= 0.01) break;\n"
    "                        vec3 ndcP = clipP.xyz / clipP.w;\n"
    "                        vec2 sUV = ndcP.xy * 0.5 + 0.5;\n"
    "                        float sDepth = ndcP.z * 0.5 + 0.5;\n"
    "                        if (sUV.x < 0.002 || sUV.x > 0.998 || sUV.y < 0.002 || sUV.y > 0.998) break;\n"
    "                        if (sDepth < 0.0 || sDepth > 1.0) break;\n"
    "                        float sceneD = texture2D(u_depthTex, sUV).r;\n"
    "                        vec4 sMask = texture2D(u_skyMaskTex, sUV);\n"
    "                        if (sceneD >= u_skyThreshold || sMask.r > 0.5) {\n"
    "                            hitSky = true;\n"
    "                        } else if (sMask.b <= 0.5) {\n"
    "                            vec3 sceneW = ReconstructWorldPos(sUV, sceneD);\n"
    "                            float rayDist = length(rayPos - u_camPos);\n"
    "                            float sceneDist = length(sceneW - u_camPos);\n"
    "                            float delta = rayDist - sceneDist;\n"
    "                            if (delta > 0.0) {\n"
    "                                float maxThick = max(36.0, (curT - prevT) * 1.8 + rayDist * 0.05);\n"
    "                                if (delta < maxThick) {\n"
    "                                    loT = prevT;\n"
    "                                    hiT = curT;\n"
    "                                    crossed = true;\n"
    "                                    break;\n"
    "                                }\n"
    "                            }\n"
    "                        }\n"
    "                        prevT = curT;\n"
    "                    }\n"
    "\n"
    "                    if (crossed) {\n"
    "                        for (int b = 0; b < 5; b++) {\n"
    "                            float midT = 0.5 * (loT + hiT);\n"
    "                            vec3 midPos = rayOrigin + R * midT;\n"
    "                            vec4 clipM = u_viewProj * vec4(midPos, 1.0);\n"
    "                            if (clipM.w <= 0.01) break;\n"
    "                            vec2 mUV = (clipM.xy / clipM.w) * 0.5 + 0.5;\n"
    "                            if (mUV.x < 0.002 || mUV.x > 0.998 || mUV.y < 0.002 || mUV.y > 0.998) break;\n"
    "                            float mDepth = texture2D(u_depthTex, mUV).r;\n"
    "                            vec4 mMask = texture2D(u_skyMaskTex, mUV);\n"
    "                            if (mDepth >= u_skyThreshold || mMask.r > 0.5 || mMask.b > 0.5) {\n"
    "                                loT = midT;\n"
    "                            } else {\n"
    "                                vec3 mWorld = ReconstructWorldPos(mUV, mDepth);\n"
    "                                if (length(midPos - u_camPos) > length(mWorld - u_camPos)) {\n"
    "                                    hiT = midT;\n"
    "                                } else {\n"
    "                                    loT = midT;\n"
    "                                }\n"
    "                            }\n"
    "                        }\n"
    "\n"
    "                        vec3 finalPos = rayOrigin + R * hiT;\n"
    "                        vec4 clipF = u_viewProj * vec4(finalPos, 1.0);\n"
    "                        if (clipF.w > 0.01) {\n"
    "                            vec2 fUV = (clipF.xy / clipF.w) * 0.5 + 0.5;\n"
    "                            if (fUV.x > 0.002 && fUV.x < 0.998 && fUV.y > 0.002 && fUV.y < 0.998) {\n"
    "                                float fDepth = texture2D(u_depthTex, fUV).r;\n"
    "                                vec4 fMask = texture2D(u_skyMaskTex, fUV);\n"
    "                                if (fDepth < u_skyThreshold && fMask.r <= 0.5 && fMask.b <= 0.5) {\n"
    "                                    vec3 fWorld = ReconstructWorldPos(fUV, fDepth);\n"
    "                                    float fRayDist = length(finalPos - u_camPos);\n"
    "                                    float fErr = abs(fRayDist - length(fWorld - u_camPos));\n"
    "                                    float distFromOrigin = length(fWorld - worldPos);\n"
    "                                    if (fErr < max(22.0, fRayDist * 0.06) && distFromOrigin > originBias * 2.0) {\n"
    "                                        vec2 edgeD = min(fUV, 1.0 - fUV);\n"
    "                                        hitEdgeW = smoothstep(0.004, 0.09, min(edgeD.x, edgeD.y));\n"
    "                                        hitEdgeW *= smoothstep(originBias * 2.0, originBias * 8.0, distFromOrigin);\n"
    "                                        hitEdgeW *= smoothstep(0.0, 0.06, fUV.y);\n"
    "                                        hitCol = texture2D(u_screenTex, fUV).rgb;\n"
    "                                        hitGeom = true;\n"
    "                                    }\n"
    "                                }\n"
    "                            }\n"
    "                        }\n"
    "                    }\n"
    "                }\n"
    "\n"
    "                float floorLum = dot(origTexColor, vec3(0.299, 0.587, 0.114));\n"
    "                float skyVis = 0.0;\n"
    "                if (u_hasSky != 0) {\n"
    "                    skyVis = hitSky ? 1.0 : (smoothstep(0.30, 0.65, floorLum) * 0.45);\n"
    "                }\n"
    "                vec3 ambientFallback = origTexColor * 0.55 + vec3(floorLum * 0.18);\n"
    "                vec3 skyFallback = EvalProceduralSky(R) * mix(0.28, 0.85, clamp(floorLum * 1.4, 0.0, 1.0));\n"
    "                vec3 envFallback = mix(ambientFallback, skyFallback, skyVis);\n"
    "                vec3 reflCol = hitGeom ? mix(envFallback, hitCol, hitEdgeW) : envFallback;\n"
    "                float missAtten = hitGeom ? mix(0.25, 1.0, hitEdgeW) : mix(0.18, 0.85, skyVis);\n"
    "\n"
    "                float fresnel = 0.02 + 0.98 * pow(1.0 - max(dot(puddleN, -V), 0.0), 5.0);\n"
    "                float effPudRefl = dynWeather ? (u_puddleReflect * smoothstep(0.06, 0.72, dynWet)) : u_puddleReflect;\n"
    "                float reflWeight = clamp(puddleMask * fresnel * effPudRefl * missAtten, 0.0, dynWeather ? 0.72 : 0.90);\n"
    "                baseColor.rgb = mix(baseColor.rgb, reflCol, reflWeight);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Effect 2: GTAO Contact Shadows (applied to surface BEFORE HDR Bloom)\n"
    "    if (!isSky && u_gtaoEnable != 0) {\n"
    "        float gtao = texture2D(u_gtaoTex, v_uv).r;\n"
    "        float aoFactor = clamp(1.0 - (1.0 - gtao) * u_gtaoIntensity, 0.0, 1.0);\n"
    "        baseColor.rgb *= aoFactor;\n"
    "    }\n"
    "\n"
    "    // Effects 3 & 4: Dual Kawase HDR Bloom + Volumetric God Rays\n"
    "    if (u_bloomEnable != 0) {\n"
    "        baseColor.rgb += texture2D(u_bloomTex, v_uv).rgb * u_bloomIntensity;\n"
    "    }\n"
    "    if (u_godraysEnable != 0) {\n"
    "        float wRayAtten = (u_weatherStormMix >= 0.0)\n"
    "                          ? 1.0\n"
    "                          : ((u_weatherMode == 2 || u_weatherMode == 4) ? 0.10 : ((u_weatherMode == 1 || u_weatherMode == 3) ? 0.38 : 1.0));\n"
    "        baseColor.rgb += texture2D(u_godRaysTex, v_uv).rgb * (u_godraysIntensity * wRayAtten);\n"
    "    }\n"
    "\n"
    "    // Soft highlight tone-rolloff for HDR peaks above 0.95\n"
    "    vec3 overBright = max(baseColor.rgb - vec3(0.95), vec3(0.0));\n"
    "    baseColor.rgb = min(baseColor.rgb, vec3(0.95)) + overBright / (vec3(1.0) + overBright * 1.25);\n"
    "\n"
    "    // Atmospheric Distance Fog calculation (harmonizes with active weather sky & storm/winter haze)\n"
    "    float fogFactor = 0.0;\n"
    "    vec3 effFogColor = u_fogColor;\n"
    "    if (u_weatherAtmosphere > 0.02) {\n"
    "        if (dynWeather) {\n"
    "            float sm = clamp(u_weatherStormMix, 0.0, 1.0);\n"
    "            float lowSunFog = 1.0 - smoothstep(0.16, 0.56, clamp(u_sunDir.z, 0.05, 1.0));\n"
    "            vec3 dynDayMist = mix(vec3(0.64, 0.73, 0.85), vec3(0.75, 0.73, 0.71), lowSunFog * 0.60);\n"
    "            vec3 dynStormMist = mix(vec3(0.32, 0.38, 0.46), vec3(0.13, 0.17, 0.23), smoothstep(0.30, 0.95, sm));\n"
    "            vec3 wFogCol = mix(dynDayMist, dynStormMist, smoothstep(0.10, 0.78, sm));\n"
    "            effFogColor = mix(u_fogColor, wFogCol, clamp(0.92 * u_weatherAtmosphere, 0.0, 0.96));\n"
    "        } else if (!dynWeather && u_weatherMode > 0) {\n"
    "            vec3 wFogCol = (u_weatherMode == 2) ? vec3(0.12, 0.16, 0.22) :\n"
    "                           ((u_weatherMode == 1) ? vec3(0.24, 0.29, 0.36) :\n"
    "                           ((u_weatherMode == 4) ? vec3(0.64, 0.70, 0.78) : vec3(0.56, 0.63, 0.72)));\n"
    "            effFogColor = mix(u_fogColor, wFogCol, clamp(0.82 * u_weatherAtmosphere, 0.0, 0.95));\n"
    "        }\n"
    "    }\n"
    "    if (u_fogEnable != 0) {\n"
    "        if (isSky) {\n"
    "            if (u_fogExcludeSky == 0) {\n"
    "                fogFactor = clamp(u_fogDensity, 0.0, 1.0);\n"
    "                if (dynWeather) fogFactor *= mix(0.16, 0.12, clamp(u_weatherStormMix, 0.0, 1.0));\n"
    "                else if (u_weatherMode > 0) fogFactor *= 0.14;\n"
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
    "    // If fog is NOT excluded from world modulation, blend into baseColor BEFORE world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld == 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, effFogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    if (!(isSky && u_skyExcludeGrading != 0)) {\n"
    "        float lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "\n"
    "        // Deep Night Mode\n"
    "        if (u_nightEnable != 0) {\n"
    "            vec3 nightAmb = u_nightTint * lum * (1.0 - u_nightDarkness * 0.75);\n"
    "            float glow = smoothstep(0.55, 0.95, lum) * u_nightGlowBoost;\n"
    "            vec3 nightColor = mix(nightAmb, baseColor.rgb * (1.0 - u_nightDarkness * 0.45), lum * 0.5) + (baseColor.rgb * glow * 0.4);\n"
    "            baseColor.rgb = nightColor;\n"
    "            lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        }\n"
    "\n"
    "        // Sunset / Golden Hour\n"
    "        if (u_sunsetEnable != 0) {\n"
    "            vec3 golden = baseColor.rgb * u_sunsetGolden;\n"
    "            vec3 dusk = baseColor.rgb * u_sunsetDusk;\n"
    "            float factor = smoothstep(0.12, 0.65, lum);\n"
    "            vec3 sunsetColor = mix(dusk, golden, factor);\n"
    "            baseColor.rgb = mix(baseColor.rgb, sunsetColor, u_sunsetWarmth);\n"
    "            lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        }\n"
    "\n"
    "        // Asphalt / Minimalist Dark World\n"
    "        if (u_asphaltEnable != 0) {\n"
    "            vec3 desat = mix(baseColor.rgb, vec3(lum), u_asphaltDesat);\n"
    "            baseColor.rgb = desat * (1.0 - u_asphaltDarkness * 0.65);\n"
    "            lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        }\n"
    "\n"
    "        // Screen Color Grading\n"
    "        if (u_gradingEnable != 0) {\n"
    "            baseColor.rgb *= vec3(1.0 + u_temperature * 0.22, 1.0 + u_tint * 0.12, 1.0 - u_temperature * 0.22);\n"
    "            float curLum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "            baseColor.rgb = mix(vec3(curLum), baseColor.rgb, u_saturation);\n"
    "            baseColor.rgb = ((baseColor.rgb - 0.5) * u_contrast + 0.5) * u_brightness;\n"
    "\n"
    "            // Sharpening: only fetch neighbors if sharpening is actually enabled (guard sky silhouette edges)\n"
    "            if (u_sharpen > 0.01) {\n"
    "                vec2 texel = 1.0 / u_screenSize;\n"
    "                if (u_fastSharpen != 0) {\n"
    "                    vec2 uv1 = v_uv + vec2(texel.x, texel.y);\n"
    "                    vec2 uv2 = v_uv - vec2(texel.x, texel.y);\n"
    "                    bool s1Sky = (texture2D(u_depthTex, uv1).r >= u_skyThreshold || texture2D(u_skyMaskTex, uv1).r > 0.5);\n"
    "                    bool s2Sky = (texture2D(u_depthTex, uv2).r >= u_skyThreshold || texture2D(u_skyMaskTex, uv2).r > 0.5);\n"
    "                    if (s1Sky == isSky && s2Sky == isSky) {\n"
    "                        vec3 s1 = texture2D(u_screenTex, uv1).rgb;\n"
    "                        vec3 s2 = texture2D(u_screenTex, uv2).rgb;\n"
    "                        vec3 edge = origTexColor * 2.0 - (s1 + s2);\n"
    "                        baseColor.rgb += edge * (u_sharpen * 0.40);\n"
    "                    }\n"
    "                } else {\n"
    "                    vec2 uvU = v_uv + vec2(0.0, texel.y);\n"
    "                    vec2 uvD = v_uv - vec2(0.0, texel.y);\n"
    "                    vec2 uvL = v_uv - vec2(texel.x, 0.0);\n"
    "                    vec2 uvR = v_uv + vec2(texel.x, 0.0);\n"
    "                    bool uSky = (texture2D(u_depthTex, uvU).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvU).r > 0.5);\n"
    "                    bool dSky = (texture2D(u_depthTex, uvD).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvD).r > 0.5);\n"
    "                    bool lSky = (texture2D(u_depthTex, uvL).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvL).r > 0.5);\n"
    "                    bool rSky = (texture2D(u_depthTex, uvR).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvR).r > 0.5);\n"
    "                    if (uSky == isSky && dSky == isSky && lSky == isSky && rSky == isSky) {\n"
    "                        vec3 up = texture2D(u_screenTex, uvU).rgb;\n"
    "                        vec3 down = texture2D(u_screenTex, uvD).rgb;\n"
    "                        vec3 left = texture2D(u_screenTex, uvL).rgb;\n"
    "                        vec3 right = texture2D(u_screenTex, uvR).rgb;\n"
    "                        vec3 edge = origTexColor * 4.0 - (up + down + left + right);\n"
    "                        baseColor.rgb += edge * (u_sharpen * 0.45);\n"
    "                    }\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // If fog IS excluded from world modulation, blend pure fog color AFTER all world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld != 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, effFogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    // Cinematic Dynamic Aerial Haze / Storm Mood, Lightning Illumination & Weather Distance Fog\n"
    "    if (!isSky && (dynWeather || u_weatherMode > 0)) {\n"
    "        float atm = clamp(u_weatherAtmosphere, 0.0, 1.5);\n"
    "        float outM = cachedOutdoorMask;\n"
    "\n"
    "        if (!isViewModel && atm > 0.01) {\n"
    "            float curL = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "            if (dynWeather) {\n"
    "                // Zero tint/darkening/desat during clear day, low sun, and sunbreak — ramps in only as storm clouds arrive!\n"
    "                float sCool = smoothstep(0.18, 0.95, clamp(u_weatherStormMix, 0.0, 1.0));\n"
    "                if (sCool > 0.002) {\n"
    "                    float desatA = clamp(0.42 * sCool * atm, 0.0, 0.62);\n"
    "                    vec3 cooled = mix(baseColor.rgb, vec3(curL), desatA) * mix(vec3(1.0), vec3(0.74, 0.83, 0.96), sCool);\n"
    "                    float darkA = mix(1.0, mix(0.74, 0.56, outM), sCool);\n"
    "                    baseColor.rgb = mix(baseColor.rgb, cooled * darkA, clamp(sCool * atm, 0.0, 1.0));\n"
    "                }\n"
    "            } else if (u_weatherMode == 1) {\n"
    "                float desatA = clamp(0.22 * atm, 0.0, 0.40);\n"
    "                vec3 cooled = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.86, 0.91, 0.98);\n"
    "                float darkA = mix(0.92, 0.82, outM);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cooled * darkA, clamp(atm, 0.0, 1.0));\n"
    "            } else if (u_weatherMode == 2) {\n"
    "                float desatA = clamp(0.40 * atm, 0.0, 0.62);\n"
    "                vec3 cooled = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.74, 0.83, 0.96);\n"
    "                float darkA = mix(0.74, 0.56, outM);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cooled * darkA, clamp(atm * 0.95, 0.0, 1.15));\n"
    "            } else if (u_weatherMode == 3) {\n"
    "                float desatA = clamp(0.30 * atm, 0.0, 0.50);\n"
    "                vec3 cold = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.86, 0.92, 1.02);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cold * 0.88, clamp(atm, 0.0, 1.0));\n"
    "            } else if (u_weatherMode == 4) {\n"
    "                float desatA = clamp(0.44 * atm, 0.0, 0.65);\n"
    "                vec3 cold = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.84, 0.91, 1.02);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cold * 0.82, clamp(atm, 0.0, 1.0));\n"
    "            }\n"
    "        }\n"
    "\n"
    "        if (u_weatherLightning > 0.005 && !isViewModel) {\n"
    "            baseColor.rgb += vec3(0.40, 0.48, 0.65) * (u_weatherLightning * (0.18 + 0.58 * outM));\n"
    "        }\n"
    "\n"
    "        if (!isViewModel && hasWorldPos && atm > 0.01) {\n"
    "            if (dynWeather) {\n"
    "                float s = clamp(u_weatherStormMix, 0.0, 1.0);\n"
    "                float w = clamp(u_weatherWetness, 0.0, 1.0);\n"
    "                float sunEl = clamp(u_sunDir.z, 0.05, 1.0);\n"
    "                float lowSun = 1.0 - smoothstep(0.16, 0.56, sunEl);\n"
    "                float stormT = smoothstep(0.05, 0.95, s);\n"
    "                float hazeStart = mix(460.0, 160.0, stormT);\n"
    "                hazeStart = mix(hazeStart, 310.0, clamp(w * (1.0 - s) * 0.70, 0.0, 1.0));\n"
    "                float hazeEnd = mix(3200.0, 2100.0, stormT);\n"
    "                float dayMax = mix(0.16, 0.23, lowSun) + w * (1.0 - s) * 0.10;\n"
    "                float hazeMax = mix(dayMax, 0.62, smoothstep(0.12, 0.98, s));\n"
    "                float hd = clamp((camDist - hazeStart) / max(hazeEnd - hazeStart, 64.0), 0.0, 1.0);\n"
    "                float lowLift = mix(1.0, 1.25, smoothstep(60.0, -240.0, worldPos.z - u_camPos.z) * (1.0 - smoothstep(0.45, 0.95, s)));\n"
    "                float hazeF = (1.0 - exp(-hd * hd * 2.4)) * clamp(hazeMax * atm * lowLift, 0.0, 0.86);\n"
    "                hazeF *= mix(mix(0.38, 0.55, s), 1.0, outM);\n"
    "                if (u_fogEnable != 0) hazeF *= (1.0 - fogFactor * 0.65);\n"
    "                vec3 vDir = (camDist > 1e-3) ? ((worldPos - u_camPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "                float sunScatter = pow(max(dot(vDir, normalize(u_sunDir)), 0.0), 4.0) * (1.0 - smoothstep(0.10, 0.70, s)) * (0.35 + 0.65 * lowSun);\n"
    "                vec3 dayMistCol = mix(vec3(0.64, 0.73, 0.85), vec3(0.75, 0.73, 0.71), lowSun * 0.60) + vec3(0.96, 0.86, 0.72) * (sunScatter * 0.16);\n"
    "                vec3 stormMistCol = mix(vec3(0.32, 0.38, 0.46), vec3(0.13, 0.17, 0.23), smoothstep(0.30, 0.95, s));\n"
    "                vec3 hazeCol = mix(dayMistCol, stormMistCol, smoothstep(0.10, 0.78, s)) + vec3(0.28, 0.34, 0.48) * u_weatherLightning;\n"
    "                baseColor.rgb = mix(baseColor.rgb, hazeCol, hazeF);\n"
    "            } else {\n"
    "                float hazeStart = (u_weatherMode == 2) ? 160.0 : ((u_weatherMode == 4) ? 110.0 : 280.0);\n"
    "                float hazeEnd   = (u_weatherMode == 2) ? 2100.0 : ((u_weatherMode == 4) ? 1450.0 : 2600.0);\n"
    "                float hazeMax   = (u_weatherMode == 2) ? 0.62 : ((u_weatherMode == 4) ? 0.80 : ((u_weatherMode == 3) ? 0.42 : 0.32));\n"
    "                float hd = clamp((camDist - hazeStart) / max(hazeEnd - hazeStart, 64.0), 0.0, 1.0);\n"
    "                float hazeF = (1.0 - exp(-hd * hd * 2.6)) * clamp(hazeMax * atm, 0.0, 0.88);\n"
    "                hazeF *= mix(0.55, 1.0, outM);\n"
    "                vec3 hazeCol = (u_weatherMode == 2) ? (vec3(0.13, 0.17, 0.23) + vec3(0.28, 0.34, 0.48) * u_weatherLightning) :\n"
    "                               ((u_weatherMode == 1) ? (vec3(0.24, 0.29, 0.36) + vec3(0.18, 0.22, 0.30) * u_weatherLightning) :\n"
    "                               ((u_weatherMode == 4) ? vec3(0.66, 0.72, 0.80) : vec3(0.56, 0.63, 0.72)));\n"
    "                baseColor.rgb = mix(baseColor.rgb, hazeCol, hazeF);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    if (u_lastStand > 0.001) {\n"
    "        float lsLum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        vec2 lsD = v_uv - vec2(0.5);\n"
    "        float lsVig = smoothstep(0.16, 0.72, length(lsD));\n"
    "        float lsDark = (1.0 - u_lastStand * 0.24) * (1.0 - lsVig * u_lastStand * 0.68);\n"
    "        baseColor.rgb = mix(baseColor.rgb, vec3(lsLum), u_lastStand * 0.52) * lsDark;\n"
    "    }\n"
    "\n"
    "    if (u_hsImpact.x > 0.001) {\n"
    "        vec2 hsD = v_uv - vec2(0.5);\n"
    "        float hsDist = length(hsD);\n"
    "        float hsEdge = smoothstep(0.32, 0.72, hsDist);\n"
    "        if (u_hsImpact.y > 0.001 && hsEdge > 0.001) {\n"
    "            vec2 hsOff = hsD * (hsEdge * u_hsImpact.y * 0.0075);\n"
    "            float hsR = texture2D(u_screenTex, clamp(v_uv + hsOff, 0.001, 0.999)).r;\n"
    "            float hsB = texture2D(u_screenTex, clamp(v_uv - hsOff, 0.001, 0.999)).b;\n"
    "            float hsBlend = 0.65 * hsEdge * min(u_hsImpact.y, 1.0);\n"
    "            baseColor.r = mix(baseColor.r, hsR, hsBlend);\n"
    "            baseColor.b = mix(baseColor.b, hsB, hsBlend);\n"
    "        }\n"
    "        float hsCon = 1.0 + u_hsImpact.w * 0.16;\n"
    "        baseColor.rgb = (baseColor.rgb - 0.5) * hsCon + 0.5;\n"
    "        vec3 hsTint = mix(vec3(1.0, 0.24, 0.14), vec3(1.0, 0.80, 0.34), clamp(u_hsImpact.z, 0.0, 1.0));\n"
    "        float hsRim = smoothstep(0.36, 0.78, hsDist);\n"
    "        baseColor.rgb += hsTint * (hsRim * u_hsImpact.x * 0.16);\n"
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
    "uniform sampler2D u_gtaoTex;\n"
    "uniform sampler2D u_bloomTex;\n"
    "uniform sampler2D u_godRaysTex;\n"
    "uniform mat4 u_invViewProj;\n"
    "uniform mat4 u_viewProj;\n"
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
    "uniform vec3 u_sunDir;\n"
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
    "uniform int u_gtaoEnable;\n"
    "uniform float u_gtaoIntensity;\n"
    "uniform int u_bloomEnable;\n"
    "uniform float u_bloomIntensity;\n"
    "uniform int u_godraysEnable;\n"
    "uniform float u_godraysIntensity;\n"
    "\n"
    "uniform int u_puddlesEnable;\n"
    "uniform float u_puddleCoverage;\n"
    "uniform float u_puddleReflect;\n"
    "uniform float u_puddleRain;\n"
    "\n"
    "uniform int u_procSkyEnable;\n"
    "uniform int u_hasSky;\n"
    "uniform float u_skyCloudCov;\n"
    "uniform float u_skyCloudSpeed;\n"
    "\n"
    "uniform int u_chromeEnable;\n"
    "uniform int u_chromeBrushesEnable;\n"
    "uniform int u_chromeWorldEnable;\n"
    "uniform float u_chromeIntensity;\n"
    "uniform float u_chromeFresnel;\n"
    "uniform int u_chromeStyle;\n"
    "uniform vec3 u_chromeTint;\n"
    "\n"
    "uniform sampler2D u_roofMapTex;\n"
    "uniform int u_weatherMode;\n"
    "uniform float u_weatherIntensity;\n"
    "uniform float u_weatherCamExposure;\n"
    "uniform float u_weatherLightning;\n"
    "uniform vec3 u_weatherLightningDir;\n"
    "uniform int u_weatherLensDrops;\n"
    "uniform float u_weatherLensStrength;\n"
    "uniform int u_weatherSnowCover;\n"
    "uniform float u_weatherSnowAmount;\n"
    "uniform float u_weatherAtmosphere;\n"
    "uniform vec2 u_roofOriginXY;\n"
    "uniform float u_roofInvSize;\n"
    "uniform int u_weatherRoofClip;\n"
    "uniform float u_weatherStormMix;\n"
    "uniform float u_weatherWetness;\n"
    "uniform float u_weatherCloudTime;\n"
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
    "uniform float u_lastStand;\n"
    "uniform vec4 u_hsImpact;\n"
    "\n"
    "varying vec2 v_uv;\n"
    "\n"
    "float hash12(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * 0.1031);\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.x + p3.y) * p3.z);\n"
    "}\n"
    "\n"
    "vec2 hash22(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.xx + p3.yz) * p3.zy);\n"
    "}\n"
    "\n"
    "float valueNoise(vec2 p) {\n"
    "    vec2 i = floor(p);\n"
    "    vec2 f = fract(p);\n"
    "    vec2 u = f * f * (3.0 - 2.0 * f);\n"
    "    float a = hash12(i);\n"
    "    float b = hash12(i + vec2(1.0, 0.0));\n"
    "    float c = hash12(i + vec2(0.0, 1.0));\n"
    "    float d = hash12(i + vec2(1.0, 1.0));\n"
    "    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);\n"
    "}\n"
    "\n"
    "float fbm4(vec2 p) {\n"
    "    float v = 0.0;\n"
    "    float a = 0.5;\n"
    "    mat2 rot = mat2(0.80, -0.60, 0.60, 0.80);\n"
    "    for (int i = 0; i < 4; i++) {\n"
    "        v += a * valueNoise(p);\n"
    "        p = rot * p * 2.03 + vec2(17.1, 31.7);\n"
    "        a *= 0.5;\n"
    "    }\n"
    "    return v;\n"
    "}\n"
    "\n"
    "vec3 ReconstructWorldPos(vec2 uv, float d) {\n"
    "    vec4 ndc = vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);\n"
    "    vec4 worldH = u_invViewProj * ndc;\n"
    "    float invW = (abs(worldH.w) > 0.00001) ? (1.0 / worldH.w) : 1.0;\n"
    "    return worldH.xyz * invW;\n"
    "}\n"
    "\n"
    "vec3 ReconstructEdgeSafeNormal(vec2 uv, vec3 centerPos, float centerDepth) {\n"
    "    vec2 texel = 1.0 / max(u_screenSize, vec2(1.0));\n"
    "    vec2 uvL = uv - vec2(texel.x, 0.0);\n"
    "    vec2 uvR = uv + vec2(texel.x, 0.0);\n"
    "    vec2 uvD = uv - vec2(0.0, texel.y);\n"
    "    vec2 uvU = uv + vec2(0.0, texel.y);\n"
    "    vec2 uvL2 = uv - vec2(texel.x * 2.0, 0.0);\n"
    "    vec2 uvR2 = uv + vec2(texel.x * 2.0, 0.0);\n"
    "    vec2 uvD2 = uv - vec2(0.0, texel.y * 2.0);\n"
    "    vec2 uvU2 = uv + vec2(0.0, texel.y * 2.0);\n"
    "    vec2 cL = clamp(uvL, 0.001, 0.999);\n"
    "    vec2 cR = clamp(uvR, 0.001, 0.999);\n"
    "    vec2 cD = clamp(uvD, 0.001, 0.999);\n"
    "    vec2 cU = clamp(uvU, 0.001, 0.999);\n"
    "    float dL = texture2D(u_depthTex, cL).r;\n"
    "    float dR = texture2D(u_depthTex, cR).r;\n"
    "    float dD = texture2D(u_depthTex, cD).r;\n"
    "    float dU = texture2D(u_depthTex, cU).r;\n"
    "    float dL2 = texture2D(u_depthTex, clamp(uvL2, 0.001, 0.999)).r;\n"
    "    float dR2 = texture2D(u_depthTex, clamp(uvR2, 0.001, 0.999)).r;\n"
    "    float dD2 = texture2D(u_depthTex, clamp(uvD2, 0.001, 0.999)).r;\n"
    "    float dU2 = texture2D(u_depthTex, clamp(uvU2, 0.001, 0.999)).r;\n"
    "    float errL = (uvL2.x < 0.001) ? 1e6 : abs((2.0 * dL - dL2) - centerDepth);\n"
    "    float errR = (uvR2.x > 0.999) ? 1e6 : abs((2.0 * dR - dR2) - centerDepth);\n"
    "    float errD = (uvD2.y < 0.001) ? 1e6 : abs((2.0 * dD - dD2) - centerDepth);\n"
    "    float errU = (uvU2.y > 0.999) ? 1e6 : abs((2.0 * dU - dU2) - centerDepth);\n"
    "    vec3 ddx = (errR < errL) ? (ReconstructWorldPos(cR, dR) - centerPos) : (centerPos - ReconstructWorldPos(cL, dL));\n"
    "    vec3 ddy = (errU < errD) ? (ReconstructWorldPos(cU, dU) - centerPos) : (centerPos - ReconstructWorldPos(cD, dD));\n"
    "    vec3 n = cross(ddx, ddy);\n"
    "    float nLen = length(n);\n"
    "    n = (nLen > 1e-5) ? (n / nLen) : vec3(0.0, 0.0, 1.0);\n"
    "    if (dot(n, u_camPos - centerPos) < 0.0) n = -n;\n"
    "    return n;\n"
    "}\n"
    "\n"
    "float EvalRoofCellMask(vec2 cellIdx, float wz) {\n"
    "    vec2 uv = (clamp(cellIdx, vec2(0.0), vec2(95.0)) + vec2(0.5)) / 96.0;\n"
    "    vec2 roof = texture2D(u_roofMapTex, uv).rg;\n"
    "    if (roof.g < 0.5) return 0.0;\n"
    "    if (roof.g < 1.5) return 1.0;\n"
    "    return smoothstep(roof.r - 56.0, roof.r - 24.0, wz);\n"
    "}\n"
    "\n"
    "float WeatherOutdoorMask(vec3 wpos, vec3 nrm) {\n"
    "    if (u_weatherRoofClip == 0) return 1.0;\n"
    "    // Offset slightly along outward surface normal so walls/crates aligned on 24u roof grid planes never Z-fight\n"
    "    vec3 sp = wpos + vec3(nrm.xy * 10.0, nrm.z * 2.0);\n"
    "    vec2 ruv = (sp.xy - u_roofOriginXY) * u_roofInvSize;\n"
    "    if (ruv.x < 0.005 || ruv.x > 0.995 || ruv.y < 0.005 || ruv.y > 0.995) return 1.0;\n"
    "    vec2 gridPos = ruv * 96.0 - vec2(0.5);\n"
    "    vec2 baseCell = floor(gridPos);\n"
    "    vec2 frac = clamp(gridPos - baseCell, 0.0, 1.0);\n"
    "    vec2 f = frac * frac * (3.0 - 2.0 * frac);\n"
    "    float m00 = EvalRoofCellMask(baseCell + vec2(0.0, 0.0), sp.z);\n"
    "    float m10 = EvalRoofCellMask(baseCell + vec2(1.0, 0.0), sp.z);\n"
    "    float m01 = EvalRoofCellMask(baseCell + vec2(0.0, 1.0), sp.z);\n"
    "    float m11 = EvalRoofCellMask(baseCell + vec2(1.0, 1.0), sp.z);\n"
    "    return mix(mix(m00, m10, f.x), mix(m01, m11, f.x), f.y);\n"
    "}\n"
    "\n"
    "vec3 EvalProceduralSky(vec3 dir) {\n"
    "    vec3 d = normalize(dir);\n"
    "    float z = clamp(d.z, -0.2, 1.0);\n"
    "    float horizonFactor = pow(1.0 - clamp(z, 0.0, 1.0), 3.2);\n"
    "    float sunDot = max(dot(d, u_sunDir), 0.0);\n"
    "    float sunElev = clamp(u_sunDir.z, 0.05, 1.0);\n"
    "\n"
    "    bool dynSky = (u_weatherStormMix >= 0.0);\n"
    "    vec3 zenithCol = dynSky ? vec3(0.14, 0.34, 0.72) : vec3(0.11, 0.34, 0.78);\n"
    "    vec3 horizonCol = dynSky ? vec3(0.56, 0.72, 0.86) : vec3(0.58, 0.76, 0.94);\n"
    "    vec3 sunCol = dynSky ? vec3(0.98, 0.94, 0.86) : vec3(1.00, 0.94, 0.82);\n"
    "\n"
    "    float atm = clamp(u_weatherAtmosphere, 0.0, 1.5);\n"
    "    float stormMix = 0.0;\n"
    "    float snowSkyMix = 0.0;\n"
    "    if (u_weatherStormMix >= 0.0) {\n"
    "        stormMix = clamp(u_weatherStormMix * clamp(atm, 0.35, 1.4), 0.0, 0.98);\n"
    "    } else if (u_weatherMode == 1) stormMix = clamp((0.42 + 0.18 * u_weatherIntensity) * clamp(atm, 0.35, 1.4), 0.0, 0.80);\n"
    "    else if (u_weatherMode == 2) stormMix = clamp((0.82 + 0.16 * u_weatherIntensity) * clamp(atm, 0.45, 1.4), 0.0, 0.98);\n"
    "    else if (u_weatherMode == 3) snowSkyMix = clamp((0.58 + 0.18 * u_weatherIntensity) * clamp(atm, 0.35, 1.4), 0.0, 0.88);\n"
    "    else if (u_weatherMode == 4) snowSkyMix = clamp((0.85 + 0.12 * u_weatherIntensity) * clamp(atm, 0.45, 1.4), 0.0, 0.98);\n"
    "\n"
    "    float sunsetFactor = clamp(1.0 - smoothstep(0.08, 0.55, sunElev), 0.0, 1.0);\n"
    "    if (u_sunsetEnable != 0) {\n"
    "        sunsetFactor = max(sunsetFactor, clamp(u_sunsetWarmth, 0.35, 1.0));\n"
    "    }\n"
    "    float skySunScale = dynSky ? 0.62 : 1.0;\n"
    "    zenithCol = mix(zenithCol, vec3(0.18, 0.22, 0.42), sunsetFactor * (0.75 * skySunScale));\n"
    "    horizonCol = mix(horizonCol, dynSky ? vec3(0.90, 0.60, 0.42) : vec3(0.98, 0.52, 0.28), sunsetFactor * (0.82 * skySunScale));\n"
    "    sunCol = mix(sunCol, dynSky ? vec3(0.98, 0.76, 0.52) : vec3(1.00, 0.68, 0.34), sunsetFactor * (0.75 * skySunScale));\n"
    "\n"
    "    if (stormMix > 0.01) {\n"
    "        zenithCol = mix(zenithCol, vec3(0.042, 0.058, 0.088), stormMix);\n"
    "        horizonCol = mix(horizonCol, vec3(0.135, 0.170, 0.225), stormMix);\n"
    "        sunCol = mix(sunCol, vec3(0.38, 0.45, 0.56), stormMix);\n"
    "    } else if (snowSkyMix > 0.01) {\n"
    "        zenithCol = mix(zenithCol, vec3(0.28, 0.35, 0.45), snowSkyMix);\n"
    "        horizonCol = mix(horizonCol, vec3(0.60, 0.67, 0.76), snowSkyMix);\n"
    "        sunCol = mix(sunCol, vec3(0.78, 0.84, 0.92), snowSkyMix);\n"
    "    }\n"
    "\n"
    "    if (u_nightEnable != 0) {\n"
    "        float nStrength = clamp(u_nightDarkness, 0.2, 1.0);\n"
    "        zenithCol = mix(zenithCol, u_nightTint * vec3(0.28, 0.35, 0.55), nStrength);\n"
    "        horizonCol = mix(horizonCol, u_nightTint * vec3(0.55, 0.65, 0.85), nStrength);\n"
    "        sunCol = mix(sunCol, vec3(0.68, 0.80, 1.00), nStrength * 0.85);\n"
    "    }\n"
    "\n"
    "    vec3 sky = mix(zenithCol, horizonCol, horizonFactor);\n"
    "    float sunAtten = clamp(1.0 - stormMix * 0.96 - snowSkyMix * 0.80, 0.02, 1.0);\n"
    "    float mie = dynSky\n"
    "                ? (pow(sunDot, 8.0) * 0.26 + pow(sunDot, 48.0) * 0.38)\n"
    "                : (pow(sunDot, 8.0) * 0.42 + pow(sunDot, 48.0) * 0.55);\n"
    "    float mieGain = dynSky ? (0.50 + 0.28 * sunsetFactor) : (0.65 + 0.55 * sunsetFactor);\n"
    "    sky += sunCol * mie * mieGain * sunAtten;\n"
    "\n"
    "    float cosTheta = dot(d, u_sunDir);\n"
    "    float sunDisc = smoothstep(0.99915, 0.99965, cosTheta);\n"
    "    float limb = clamp((cosTheta - 0.99915) / (1.0 - 0.99915), 0.0, 1.0);\n"
    "    float limbDark = pow(limb, 0.35);\n"
    "    float sunIntensity = ((u_nightEnable != 0) ? 1.8 : (dynSky ? 3.0 : 4.2)) * sunAtten;\n"
    "    sky += sunCol * sunDisc * limbDark * sunIntensity;\n"
    "\n"
    "    float effCloudCov = u_skyCloudCov;\n"
    "    if (u_weatherStormMix < 0.0) {\n"
    "        if (stormMix > 0.01) effCloudCov = max(effCloudCov, mix(0.76, 0.97, stormMix));\n"
    "        if (snowSkyMix > 0.01) effCloudCov = max(effCloudCov, mix(0.68, 0.94, snowSkyMix));\n"
    "    }\n"
    "    if (d.z > 0.01 && effCloudCov > 0.01) {\n"
    "        float planeT = 220.0 / max(d.z, 0.035);\n"
    "        vec2 cloudUV = d.xy * planeT * 0.0024;\n"
    "        float cloudSpeedMult = (stormMix > 0.01) ? (1.2 + stormMix * 1.9) : (1.0 + snowSkyMix * 0.9);\n"
    "        float cloudTimeArg = (u_weatherStormMix >= 0.0) ? u_weatherCloudTime : (u_time * u_skyCloudSpeed * cloudSpeedMult);\n"
    "        vec2 wind = vec2(0.025, 0.012) * cloudTimeArg;\n"
    "        float c1 = fbm4(cloudUV + wind);\n"
    "        float c2 = fbm4(cloudUV * 2.25 - wind * 1.45 + vec2(4.3, 9.1));\n"
    "        float densityRaw = c1 * 0.62 + c2 * 0.38;\n"
    "        float covThresh = mix(0.82, 0.22, clamp(effCloudCov, 0.0, 1.0));\n"
    "        float cloudAlpha = smoothstep(covThresh, covThresh + 0.22, densityRaw);\n"
    "        cloudAlpha *= smoothstep(0.01, 0.14, d.z);\n"
    "        float silver = (pow(sunDot, 6.0) * 0.75 + pow(sunDot, 24.0) * 0.95) * sunAtten;\n"
    "        float selfShadow = clamp(1.0 - (densityRaw - covThresh) * 1.65, 0.22, 1.0);\n"
    "        vec3 cloudBase = mix(horizonCol * 0.85, vec3(0.95, 0.97, 1.0), 0.55);\n"
    "        if (stormMix > 0.01) {\n"
    "            vec3 darkStormCloud = mix(vec3(0.06, 0.08, 0.11), vec3(0.24, 0.28, 0.35), selfShadow);\n"
    "            cloudBase = mix(cloudBase, darkStormCloud, stormMix * 0.96);\n"
    "        } else if (snowSkyMix > 0.01) {\n"
    "            cloudBase = mix(cloudBase, vec3(0.68, 0.74, 0.82), snowSkyMix * 0.85);\n"
    "        }\n"
    "        if (u_nightEnable != 0) {\n"
    "            cloudBase = u_nightTint * 0.50;\n"
    "        } else if ((u_sunsetEnable != 0 || dynSky) && stormMix < 0.65) {\n"
    "            cloudBase = mix(cloudBase, dynSky ? vec3(0.92, 0.72, 0.58) : vec3(0.96, 0.62, 0.48), sunsetFactor * (dynSky ? 0.38 : 0.68) * (1.0 - stormMix));\n"
    "        }\n"
    "        vec3 cloudLit = cloudBase * mix(selfShadow, 1.0, stormMix * 0.5) + sunCol * silver * (0.45 + 0.55 * selfShadow);\n"
    "        if (u_weatherLightning > 0.005) {\n"
    "            vec3 lDir = normalize(u_weatherLightningDir);\n"
    "            float lDot = max(dot(d, lDir), 0.0);\n"
    "            float sheetGlow = pow(lDot, 4.0) * 1.85 + pow(lDot, 22.0) * 2.4 + 0.28;\n"
    "            cloudLit += vec3(0.72, 0.84, 1.00) * (sheetGlow * u_weatherLightning * (0.55 + 0.45 * cloudAlpha));\n"
    "        }\n"
    "        sky = mix(sky, cloudLit, clamp(cloudAlpha * 0.96, 0.0, 1.0));\n"
    "    }\n"
    "\n"
    "    if (u_weatherLightning > 0.06 && d.z > 0.02) {\n"
    "        vec3 lDir = normalize(u_weatherLightningDir);\n"
    "        float lDotSky = max(dot(d, lDir), 0.0);\n"
    "        sky += vec3(0.65, 0.78, 1.00) * (pow(lDotSky, 10.0) * 1.35 + 0.16) * u_weatherLightning;\n"
    "        if (lDotSky > 0.72) {\n"
    "            vec3 lRight = normalize(cross(vec3(0.0, 0.0, 1.0), lDir));\n"
    "            vec3 lUp = cross(lDir, lRight);\n"
    "            float bx = dot(d - lDir, lRight);\n"
    "            float by = dot(d - lDir, lUp);\n"
    "            float zig = sin(by * 34.0 + floor(u_time * 3.0) * 5.7) * 0.018\n"
    "                      + sin(by * 88.0 - floor(u_time * 3.0) * 11.3) * 0.007;\n"
    "            float boltDist = abs(bx - zig);\n"
    "            float boltV = smoothstep(0.32, 0.02, abs(by));\n"
    "            float boltCore = exp(-boltDist * 320.0) * boltV;\n"
    "            float boltHalo = exp(-boltDist * 45.0) * boltV * 0.55;\n"
    "            float b2x = bx - (zig + max(0.0, -by - 0.02) * 0.42 + sin(by * 62.0) * 0.006);\n"
    "            float branch = exp(-abs(b2x) * 380.0) * smoothstep(0.02, -0.04, by) * smoothstep(-0.26, -0.10, by) * 0.75;\n"
    "            sky += vec3(0.82, 0.92, 1.00) * ((boltCore * 3.2 + boltHalo + branch * 2.2) * u_weatherLightning);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    if (d.z < 0.0) {\n"
    "        sky = mix(sky, horizonCol * 0.45, smoothstep(0.0, -0.18, d.z));\n"
    "    }\n"
    "    return sky;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec4 baseColor = texture2D(u_screenTex, v_uv);\n"
    "    vec3 origTexColor = baseColor.rgb;\n"
    "    float depth = texture2D(u_depthTex, v_uv).r;\n"
    "    vec4 skyMaskVec = texture2D(u_skyMaskTex, v_uv);\n"
    "    float skyMask = skyMaskVec.r;\n"
    "    bool isSky = (skyMask > 0.5 || depth >= u_skyThreshold);\n"
    "    bool isWater = (skyMaskVec.a > 0.5);\n"
    "    bool isViewModel = (skyMaskVec.b > 0.5);\n"
    "    bool isBrush = (skyMaskVec.g > 0.5);\n"
    "\n"
    "    // Single-pass world coordinate reconstruction for Neon Grid, Puddles, Chrome, and Atmospheric Fog\n"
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
    "    // Effect 6: Procedural Live Sky + Sun + Volumetric FBM Clouds\n"
    "    if (isSky && u_procSkyEnable != 0) {\n"
    "        vec3 farPos = ReconstructWorldPos(v_uv, 1.0);\n"
    "        vec3 skyRay = farPos - u_camPos;\n"
    "        float skyRayLen = length(skyRay);\n"
    "        vec3 viewDir = (skyRayLen > 1e-5) ? (skyRay / skyRayLen) : vec3(1.0, 0.0, 0.2);\n"
    "        vec3 procSkyCol = EvalProceduralSky(viewDir);\n"
    "        if (u_customSkyEnable != 0) {\n"
    "            baseColor.rgb = mix(baseColor.rgb, procSkyCol, 0.72);\n"
    "        } else {\n"
    "            baseColor.rgb = procSkyCol;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Shared edge-safe world normal for BSP Brush/World Chrome, Wet Floor Puddles & Dynamic Snow Cover (at most 1x per pixel)\n"
    "    bool wantWorldChrome = (!isSky && !isWater && !isViewModel && hasWorldPos && depth > 0.15 &&\n"
    "                            u_chromeEnable != 0 &&\n"
    "                            ((isBrush && u_chromeBrushesEnable != 0) || (!isBrush && u_chromeWorldEnable != 0)));\n"
    "    bool dynWeather = (u_weatherStormMix >= 0.0);\n"
    "    bool wantPuddles = (!isSky && !isWater && !isViewModel && u_puddlesEnable != 0 && hasWorldPos && depth > 0.15 &&\n"
    "                        (!dynWeather || u_weatherWetness > 0.01));\n"
    "    bool wantSnowCover = (!isSky && !isWater && !isViewModel && hasWorldPos && depth > 0.15 &&\n"
    "                          u_weatherMode >= 3 && u_weatherSnowCover != 0 && u_weatherSnowAmount > 0.01);\n"
    "    bool wantWetSheen = (!isSky && !isWater && !isViewModel && hasWorldPos && depth > 0.15 && u_weatherAtmosphere > 0.05 &&\n"
    "                         (dynWeather ? (u_weatherWetness > 0.01) : (u_weatherMode == 1 || u_weatherMode == 2)));\n"
    "    bool wantWeatherMask = (!isSky && !isViewModel && hasWorldPos && depth > 0.15 &&\n"
    "                            (dynWeather ? (u_weatherAtmosphere > 0.01 || u_weatherStormMix > 0.01 || u_weatherWetness > 0.01) : (u_weatherMode > 0)));\n"
    "    vec3 worldNormal = vec3(0.0, 0.0, 1.0);\n"
    "    if (wantWorldChrome || wantPuddles || wantSnowCover || wantWetSheen || wantWeatherMask) {\n"
    "        worldNormal = ReconstructEdgeSafeNormal(v_uv, worldPos, depth);\n"
    "    }\n"
    "    float cachedOutdoorMask = wantWeatherMask ? WeatherOutdoorMask(worldPos, worldNormal) : 1.0;\n"
    "\n"
    "    // Clean Organic Powdery Snow Cover on outdoor surfaces (ZERO square artifacts, suppresses puddle glare)\n"
    "    float appliedSnowMask = 0.0;\n"
    "    if (wantSnowCover) {\n"
    "        float upSlope = smoothstep(0.56, 0.86, worldNormal.z);\n"
    "        if (upSlope > 0.005) {\n"
    "            float outdoor = cachedOutdoorMask;\n"
    "            if (outdoor > 0.005) {\n"
    "                float n1 = fbm4(worldPos.xy * 0.009);\n"
    "                float n2 = fbm4(worldPos.xy * 0.036 + vec2(7.3, 2.9));\n"
    "                float grain = fbm4(worldPos.xy * 0.18 + vec2(13.1, 5.4));\n"
    "                float snowThreshold = 1.0 - clamp(u_weatherSnowAmount, 0.05, 1.0) * 0.90;\n"
    "                float coverVal = upSlope * 0.72 + n1 * 0.34 + n2 * 0.12;\n"
    "                float snowMask = smoothstep(snowThreshold - 0.12, snowThreshold + 0.18, coverVal) * upSlope * outdoor;\n"
    "                snowMask = clamp(snowMask, 0.0, 0.90);\n"
    "                if (snowMask > 0.002) {\n"
    "                    appliedSnowMask = snowMask;\n"
    "                    float surfLum = clamp(dot(origTexColor, vec3(0.299, 0.587, 0.114)) * 1.25, 0.18, 0.96);\n"
    "                    vec3 shadowSnow = vec3(0.52, 0.62, 0.75);\n"
    "                    vec3 litSnow = vec3(0.84, 0.88, 0.93);\n"
    "                    vec3 snowCol = mix(shadowSnow, litSnow, smoothstep(0.18, 0.86, surfLum));\n"
    "                    snowCol *= (0.50 + 0.55 * surfLum) * (0.93 + 0.11 * grain);\n"
    "                    baseColor.rgb = mix(baseColor.rgb, clamp(snowCol, 0.0, 0.88), snowMask);\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Rain-Soaked Outdoor Wet Darkening & Damp Sky Fresnel Sheen (even when puddles are off!)\n"
    "    if (wantWetSheen) {\n"
    "        float outM = cachedOutdoorMask;\n"
    "        if (outM > 0.005) {\n"
    "            float atm = clamp(u_weatherAtmosphere, 0.0, 1.5);\n"
    "            float wetBase = (dynWeather ? (clamp(u_weatherWetness, 0.0, 1.0) * 0.85) : ((u_weatherMode == 2) ? 0.85 : 0.45)) * clamp(atm, 0.25, 1.35);\n"
    "            float wetAmt = clamp(outM * wetBase * (0.45 + 0.55 * clamp(worldNormal.z, 0.0, 1.0)), 0.0, 0.85);\n"
    "            baseColor.rgb *= mix(1.0, 0.74, wetAmt);\n"
    "            vec3 Vw = (camDist > 1e-3) ? ((u_camPos - worldPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "            vec3 Nw = worldNormal;\n"
    "            if (dot(Nw, Vw) < 0.0) Nw = -Nw;\n"
    "            float fres = pow(1.0 - clamp(dot(Nw, Vw), 0.0, 1.0), 3.6);\n"
    "            float dampGlow = fres * wetAmt * (0.16 + 0.22 * u_weatherLightning) * (1.0 - smoothstep(650.0, 1500.0, camDist));\n"
    "            baseColor.rgb += vec3(0.42, 0.52, 0.66) * dampGlow;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // R2: BSP Brush Objects & Map Geometry Metallic Chrome\n"
    "    if (wantWorldChrome) {\n"
    "        vec3 V = (camDist > 1e-3) ? ((u_camPos - worldPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "        vec3 N = worldNormal;\n"
    "        if (dot(N, V) < 0.0) N = -N;\n"
    "        vec3 R = reflect(-V, N);\n"
    "\n"
    "        vec3 sunDir = normalize(u_sunDir);\n"
    "        vec3 fillDir = normalize(vec3(-0.42, 0.58, 0.70));\n"
    "\n"
    "        float skyGrad = clamp(R.z * 0.5 + 0.5, 0.0, 1.0);\n"
    "        float horizonBand = pow(clamp(1.0 - abs(R.z), 0.0, 1.0), 4.5);\n"
    "        float sunEnvSpec = pow(clamp(dot(R, sunDir), 0.0, 1.0), 24.0);\n"
    "        float fillEnvSpec = pow(clamp(dot(R, fillDir), 0.0, 1.0), 12.0);\n"
    "\n"
    "        vec3 envCol = mix(vec3(0.14, 0.16, 0.20), vec3(0.76, 0.86, 0.98), skyGrad);\n"
    "        envCol += vec3(0.95, 0.98, 1.00) * horizonBand * 0.75;\n"
    "        envCol += vec3(1.25, 1.18, 1.05) * sunEnvSpec * 1.55;\n"
    "        envCol += vec3(0.55, 0.65, 0.80) * fillEnvSpec * 0.65;\n"
    "\n"
    "        float fresnelC = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), clamp(u_chromeFresnel, 1.0, 5.0));\n"
    "        float styleBoost = (u_chromeStyle == 4) ? 1.18 : ((u_chromeStyle == 1) ? 1.08 : 1.0);\n"
    "        float baseLum = clamp(dot(baseColor.rgb, vec3(0.299, 0.587, 0.114)) * 1.35, 0.22, 1.15);\n"
    "        vec3 chromeRGB = envCol * u_chromeTint * (0.42 + 0.58 * baseLum) * styleBoost + u_chromeTint * (fresnelC * 0.55);\n"
    "\n"
    "        if (isBrush) {\n"
    "            vec3 litDiffuse = baseColor.rgb * clamp(0.85 + 0.35 * baseLum, 0.45, 1.25);\n"
    "            float reflectAmt = clamp(u_chromeIntensity * (0.45 + 0.55 * fresnelC), 0.0, 0.94);\n"
    "            baseColor.rgb = mix(litDiffuse, chromeRGB, reflectAmt);\n"
    "        } else {\n"
    "            float sheenAmt = clamp(u_chromeIntensity * (0.14 + 0.44 * fresnelC), 0.0, 0.55);\n"
    "            float distFade = 1.0 - smoothstep(1400.0, 2600.0, camDist);\n"
    "            vec3 specAdd = u_chromeTint * (sunEnvSpec * 0.45 + fillEnvSpec * 0.18) * u_chromeIntensity;\n"
    "            baseColor.rgb = mix(baseColor.rgb, chromeRGB * (0.65 + 0.35 * baseColor.rgb), sheenAmt * distFade) + specAdd * distFade;\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Effect 5: Wet Floor / Puddles with Surface-Aligned SSR & Animated Raindrop Ripples\n"
    "    if (wantPuddles) {\n"
    "        vec3 surfN = normalize(worldNormal);\n"
    "        float upGuard = smoothstep(0.72, 0.86, surfN.z);\n"
    "        if (upGuard > 0.001) {\n"
    "            float puddleNoise = fbm4(worldPos.xy * 0.0085);\n"
    "            // Gently drain standing water on steeper ramps while avoiding razor-sharp cutoffs at flat-to-slope seams\n"
    "            float slopeDrain = (1.0 - smoothstep(0.86, 0.985, surfN.z)) * 0.18;\n"
    "            float pNoise = puddleNoise - slopeDrain;\n"
    "            float dynWet = dynWeather ? clamp(u_weatherWetness, 0.0, 1.0) : 1.0;\n"
    "            float effPudCov = dynWeather ? (u_puddleCoverage * smoothstep(0.0, 0.85, dynWet)) : u_puddleCoverage;\n"
    "            float covThresh = 1.0 - clamp(effPudCov, 0.02, 0.95);\n"
    "            float puddleFade = dynWeather ? smoothstep(0.06, 0.45, dynWet) : 1.0;\n"
    "            float dampFade = dynWeather ? smoothstep(0.01, 0.35, dynWet) : 1.0;\n"
    "            float puddleMask = smoothstep(covThresh - 0.05, covThresh + 0.05, pNoise) * upGuard * (1.0 - appliedSnowMask * 0.92) * puddleFade;\n"
    "            float wetMask = smoothstep(covThresh - 0.16, covThresh + 0.02, pNoise) * upGuard * (1.0 - appliedSnowMask * 0.85) * dampFade;\n"
    "            baseColor.rgb *= mix(1.0, 0.62, wetMask);\n"
    "\n"
    "            if (puddleMask > 0.001) {\n"
    "                vec2 rippleNormal = vec2(0.0);\n"
    "                if (u_puddleRain > 0.01) {\n"
    "                    vec2 rUV = worldPos.xy * 0.055;\n"
    "                    vec2 cell = floor(rUV);\n"
    "                    vec2 loc = fract(rUV);\n"
    "                    for (int ry = -1; ry <= 1; ry++) {\n"
    "                        for (int rx = -1; rx <= 1; rx++) {\n"
    "                            vec2 nb = vec2(float(rx), float(ry));\n"
    "                            vec2 rnd = hash22(cell + nb);\n"
    "                            vec2 center = nb + 0.15 + 0.70 * rnd;\n"
    "                            vec2 diff = loc - center;\n"
    "                            float dist = length(diff);\n"
    "                            float tPhase = fract(u_time * 1.15 + rnd.x * 7.13 + rnd.y * 3.71);\n"
    "                            float rad = tPhase * 1.15;\n"
    "                            float ring = exp(-abs(dist - rad) * 14.0) * (1.0 - tPhase);\n"
    "                            float wave = sin((dist - rad) * 34.0) * ring;\n"
    "                            vec2 dir2 = (dist > 0.001) ? (diff / dist) : vec2(0.0);\n"
    "                            rippleNormal += dir2 * wave;\n"
    "                        }\n"
    "                    }\n"
    "                    rippleNormal *= (0.18 * u_puddleRain * puddleMask);\n"
    "                }\n"
    "\n"
    "                // Align puddle normal and rain ripples to the actual surface tangent plane (fixes crooked/cut reflections on ramps!)\n"
    "                vec3 upRef = (abs(surfN.z) < 0.99) ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);\n"
    "                vec3 tanT = normalize(cross(upRef, surfN));\n"
    "                vec3 tanB = cross(surfN, tanT);\n"
    "                vec3 puddleN = normalize(surfN + tanT * rippleNormal.x + tanB * rippleNormal.y);\n"
    "                vec3 V = (camDist > 1e-3) ? ((worldPos - u_camPos) / camDist) : vec3(0.0, 0.0, -1.0);\n"
    "                if (dot(puddleN, -V) < 0.0) puddleN = surfN;\n"
    "                vec3 R = reflect(V, puddleN);\n"
    "                if (dot(R, surfN) < 0.02) R = reflect(V, surfN);\n"
    "\n"
    "                vec3 hitCol = vec3(0.0);\n"
    "                float hitEdgeW = 0.0;\n"
    "                bool hitGeom = false;\n"
    "                bool hitSky = false;\n"
    "                float originBias = max(0.35, camDist * 0.0025);\n"
    "                vec3 rayOrigin = worldPos + surfN * originBias;\n"
    "\n"
    "                if (dot(R, surfN) > 0.005) {\n"
    "                    float prevT = 0.0;\n"
    "                    float loT = 0.0;\n"
    "                    float hiT = 0.0;\n"
    "                    bool crossed = false;\n"
    "                    float stepBase = max(5.0, camDist * 0.012);\n"
    "                    for (int s = 1; s <= 24; s++) {\n"
    "                        float fs = float(s);\n"
    "                        float curT = prevT + stepBase + fs * 2.2 + fs * fs * 0.14;\n"
    "                        vec3 rayPos = rayOrigin + R * curT;\n"
    "                        vec4 clipP = u_viewProj * vec4(rayPos, 1.0);\n"
    "                        if (clipP.w <= 0.01) break;\n"
    "                        vec3 ndcP = clipP.xyz / clipP.w;\n"
    "                        vec2 sUV = ndcP.xy * 0.5 + 0.5;\n"
    "                        float sDepth = ndcP.z * 0.5 + 0.5;\n"
    "                        if (sUV.x < 0.002 || sUV.x > 0.998 || sUV.y < 0.002 || sUV.y > 0.998) break;\n"
    "                        if (sDepth < 0.0 || sDepth > 1.0) break;\n"
    "                        float sceneD = texture2D(u_depthTex, sUV).r;\n"
    "                        vec4 sMask = texture2D(u_skyMaskTex, sUV);\n"
    "                        if (sceneD >= u_skyThreshold || sMask.r > 0.5) {\n"
    "                            hitSky = true;\n"
    "                        } else if (sMask.b <= 0.5) {\n"
    "                            vec3 sceneW = ReconstructWorldPos(sUV, sceneD);\n"
    "                            float rayDist = length(rayPos - u_camPos);\n"
    "                            float sceneDist = length(sceneW - u_camPos);\n"
    "                            float delta = rayDist - sceneDist;\n"
    "                            if (delta > 0.0) {\n"
    "                                float maxThick = max(36.0, (curT - prevT) * 1.8 + rayDist * 0.05);\n"
    "                                if (delta < maxThick) {\n"
    "                                    loT = prevT;\n"
    "                                    hiT = curT;\n"
    "                                    crossed = true;\n"
    "                                    break;\n"
    "                                }\n"
    "                            }\n"
    "                        }\n"
    "                        prevT = curT;\n"
    "                    }\n"
    "\n"
    "                    if (crossed) {\n"
    "                        for (int b = 0; b < 5; b++) {\n"
    "                            float midT = 0.5 * (loT + hiT);\n"
    "                            vec3 midPos = rayOrigin + R * midT;\n"
    "                            vec4 clipM = u_viewProj * vec4(midPos, 1.0);\n"
    "                            if (clipM.w <= 0.01) break;\n"
    "                            vec2 mUV = (clipM.xy / clipM.w) * 0.5 + 0.5;\n"
    "                            if (mUV.x < 0.002 || mUV.x > 0.998 || mUV.y < 0.002 || mUV.y > 0.998) break;\n"
    "                            float mDepth = texture2D(u_depthTex, mUV).r;\n"
    "                            vec4 mMask = texture2D(u_skyMaskTex, mUV);\n"
    "                            if (mDepth >= u_skyThreshold || mMask.r > 0.5 || mMask.b > 0.5) {\n"
    "                                loT = midT;\n"
    "                            } else {\n"
    "                                vec3 mWorld = ReconstructWorldPos(mUV, mDepth);\n"
    "                                if (length(midPos - u_camPos) > length(mWorld - u_camPos)) {\n"
    "                                    hiT = midT;\n"
    "                                } else {\n"
    "                                    loT = midT;\n"
    "                                }\n"
    "                            }\n"
    "                        }\n"
    "\n"
    "                        vec3 finalPos = rayOrigin + R * hiT;\n"
    "                        vec4 clipF = u_viewProj * vec4(finalPos, 1.0);\n"
    "                        if (clipF.w > 0.01) {\n"
    "                            vec2 fUV = (clipF.xy / clipF.w) * 0.5 + 0.5;\n"
    "                            if (fUV.x > 0.002 && fUV.x < 0.998 && fUV.y > 0.002 && fUV.y < 0.998) {\n"
    "                                float fDepth = texture2D(u_depthTex, fUV).r;\n"
    "                                vec4 fMask = texture2D(u_skyMaskTex, fUV);\n"
    "                                if (fDepth < u_skyThreshold && fMask.r <= 0.5 && fMask.b <= 0.5) {\n"
    "                                    vec3 fWorld = ReconstructWorldPos(fUV, fDepth);\n"
    "                                    float fRayDist = length(finalPos - u_camPos);\n"
    "                                    float fErr = abs(fRayDist - length(fWorld - u_camPos));\n"
    "                                    float distFromOrigin = length(fWorld - worldPos);\n"
    "                                    if (fErr < max(22.0, fRayDist * 0.06) && distFromOrigin > originBias * 2.0) {\n"
    "                                        vec2 edgeD = min(fUV, 1.0 - fUV);\n"
    "                                        hitEdgeW = smoothstep(0.004, 0.09, min(edgeD.x, edgeD.y));\n"
    "                                        hitEdgeW *= smoothstep(originBias * 2.0, originBias * 8.0, distFromOrigin);\n"
    "                                        hitEdgeW *= smoothstep(0.0, 0.06, fUV.y);\n"
    "                                        hitCol = texture2D(u_screenTex, fUV).rgb;\n"
    "                                        hitGeom = true;\n"
    "                                    }\n"
    "                                }\n"
    "                            }\n"
    "                        }\n"
    "                    }\n"
    "                }\n"
    "\n"
    "                float floorLum = dot(origTexColor, vec3(0.299, 0.587, 0.114));\n"
    "                float skyVis = 0.0;\n"
    "                if (u_hasSky != 0) {\n"
    "                    skyVis = hitSky ? 1.0 : (smoothstep(0.30, 0.65, floorLum) * 0.45);\n"
    "                }\n"
    "                vec3 ambientFallback = origTexColor * 0.55 + vec3(floorLum * 0.18);\n"
    "                vec3 skyFallback = EvalProceduralSky(R) * mix(0.28, 0.85, clamp(floorLum * 1.4, 0.0, 1.0));\n"
    "                vec3 envFallback = mix(ambientFallback, skyFallback, skyVis);\n"
    "                vec3 reflCol = hitGeom ? mix(envFallback, hitCol, hitEdgeW) : envFallback;\n"
    "                float missAtten = hitGeom ? mix(0.25, 1.0, hitEdgeW) : mix(0.18, 0.85, skyVis);\n"
    "\n"
    "                float fresnel = 0.02 + 0.98 * pow(1.0 - max(dot(puddleN, -V), 0.0), 5.0);\n"
    "                float effPudRefl = dynWeather ? (u_puddleReflect * smoothstep(0.06, 0.72, dynWet)) : u_puddleReflect;\n"
    "                float reflWeight = clamp(puddleMask * fresnel * effPudRefl * missAtten, 0.0, dynWeather ? 0.72 : 0.90);\n"
    "                baseColor.rgb = mix(baseColor.rgb, reflCol, reflWeight);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Tron / Synthwave Neon Grid with tri-planar normal anti-speckle & Nyquist anti-moire\n"
    "    if (u_neonGridEnable != 0 && depth > 0.32 && hasWorldPos) {\n"
    "        if (u_neonExcludeSky == 0 || !isSky) {\n"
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
    "            vec3 absNorm = abs(normal);\n"
    "            vec3 normalWeights = 1.0 - smoothstep(vec3(0.55), vec3(0.92), absNorm);\n"
    "            vec3 coord = worldPos / max(u_gridSpacing, 4.0);\n"
    "            vec3 dcoord = max(fwidth(coord), vec3(1e-5));\n"
    "            vec3 f = abs(fract(coord - 0.5) - 0.5);\n"
    "            vec3 lineDistPixels = f / dcoord;\n"
    "            float halfWidth = max(u_gridLineWidth * 0.5, 0.5);\n"
    "            vec3 lines = clamp(vec3(halfWidth + 0.5) - lineDistPixels, 0.0, 1.0);\n"
    "            lines *= normalWeights;\n"
    "\n"
    "            vec3 antiMoire = 1.0 - smoothstep(vec3(0.08), vec3(0.35), dcoord);\n"
    "            lines *= antiMoire;\n"
    "\n"
    "            vec3 viewRay = (camDist > 1e-3) ? ((worldPos - u_camPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "            float grazing = clamp(abs(dot(normal, viewRay)) * 4.0, 0.0, 1.0);\n"
    "            lines *= grazing;\n"
    "\n"
    "            float nearFade = smoothstep(14.0, 28.0, camDist);\n"
    "            lines *= nearFade;\n"
    "\n"
    "            vec2 edgeDist = min(v_uv, 1.0 - v_uv);\n"
    "            float edgeFade = smoothstep(0.0, 0.015, min(edgeDist.x, edgeDist.y));\n"
    "            lines *= edgeFade;\n"
    "\n"
    "            float gridFactor = max(max(lines.x, lines.y), lines.z);\n"
    "            baseColor.rgb += u_neonColor.rgb * (gridFactor * u_neonIntensity);\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // Effect 2: GTAO Contact Shadows (applied to surface BEFORE HDR Bloom)\n"
    "    if (!isSky && u_gtaoEnable != 0) {\n"
    "        float gtao = texture2D(u_gtaoTex, v_uv).r;\n"
    "        float aoFactor = clamp(1.0 - (1.0 - gtao) * u_gtaoIntensity, 0.0, 1.0);\n"
    "        baseColor.rgb *= aoFactor;\n"
    "    }\n"
    "\n"
    "    // Effects 3 & 4: Dual Kawase HDR Bloom + Volumetric God Rays\n"
    "    if (u_bloomEnable != 0) {\n"
    "        baseColor.rgb += texture2D(u_bloomTex, v_uv).rgb * u_bloomIntensity;\n"
    "    }\n"
    "    if (u_godraysEnable != 0) {\n"
    "        float wRayAtten = (u_weatherStormMix >= 0.0)\n"
    "                          ? 1.0\n"
    "                          : ((u_weatherMode == 2 || u_weatherMode == 4) ? 0.10 : ((u_weatherMode == 1 || u_weatherMode == 3) ? 0.38 : 1.0));\n"
    "        baseColor.rgb += texture2D(u_godRaysTex, v_uv).rgb * (u_godraysIntensity * wRayAtten);\n"
    "    }\n"
    "\n"
    "    // Soft highlight tone-rolloff for HDR peaks above 0.95\n"
    "    vec3 overBright = max(baseColor.rgb - vec3(0.95), vec3(0.0));\n"
    "    baseColor.rgb = min(baseColor.rgb, vec3(0.95)) + overBright / (vec3(1.0) + overBright * 1.25);\n"
    "\n"
    "    // Atmospheric Distance Fog calculation (harmonizes with active weather sky & storm/winter haze)\n"
    "    float fogFactor = 0.0;\n"
    "    vec3 effFogColor = u_fogColor;\n"
    "    if (u_weatherAtmosphere > 0.02) {\n"
    "        if (dynWeather) {\n"
    "            float sm = clamp(u_weatherStormMix, 0.0, 1.0);\n"
    "            float lowSunFog = 1.0 - smoothstep(0.16, 0.56, clamp(u_sunDir.z, 0.05, 1.0));\n"
    "            vec3 dynDayMist = mix(vec3(0.64, 0.73, 0.85), vec3(0.75, 0.73, 0.71), lowSunFog * 0.60);\n"
    "            vec3 dynStormMist = mix(vec3(0.32, 0.38, 0.46), vec3(0.13, 0.17, 0.23), smoothstep(0.30, 0.95, sm));\n"
    "            vec3 wFogCol = mix(dynDayMist, dynStormMist, smoothstep(0.10, 0.78, sm));\n"
    "            effFogColor = mix(u_fogColor, wFogCol, clamp(0.92 * u_weatherAtmosphere, 0.0, 0.96));\n"
    "        } else if (!dynWeather && u_weatherMode > 0) {\n"
    "            vec3 wFogCol = (u_weatherMode == 2) ? vec3(0.12, 0.16, 0.22) :\n"
    "                           ((u_weatherMode == 1) ? vec3(0.24, 0.29, 0.36) :\n"
    "                           ((u_weatherMode == 4) ? vec3(0.64, 0.70, 0.78) : vec3(0.56, 0.63, 0.72)));\n"
    "            effFogColor = mix(u_fogColor, wFogCol, clamp(0.82 * u_weatherAtmosphere, 0.0, 0.95));\n"
    "        }\n"
    "    }\n"
    "    if (u_fogEnable != 0) {\n"
    "        if (isSky) {\n"
    "            if (u_fogExcludeSky == 0) {\n"
    "                fogFactor = clamp(u_fogDensity, 0.0, 1.0);\n"
    "                if (dynWeather) fogFactor *= mix(0.16, 0.12, clamp(u_weatherStormMix, 0.0, 1.0));\n"
    "                else if (u_weatherMode > 0) fogFactor *= 0.14;\n"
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
    "    // If fog is NOT excluded from world modulation, blend into baseColor BEFORE world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld == 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, effFogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    if (!(isSky && u_skyExcludeGrading != 0)) {\n"
    "        float lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "\n"
    "        if (u_nightEnable != 0) {\n"
    "            vec3 nightAmb = u_nightTint * lum * (1.0 - u_nightDarkness * 0.75);\n"
    "            float glow = smoothstep(0.55, 0.95, lum) * u_nightGlowBoost;\n"
    "            vec3 nightColor = mix(nightAmb, baseColor.rgb * (1.0 - u_nightDarkness * 0.45), lum * 0.5) + (baseColor.rgb * glow * 0.4);\n"
    "            baseColor.rgb = nightColor;\n"
    "            lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        }\n"
    "\n"
    "        if (u_sunsetEnable != 0) {\n"
    "            vec3 golden = baseColor.rgb * u_sunsetGolden;\n"
    "            vec3 dusk = baseColor.rgb * u_sunsetDusk;\n"
    "            float factor = smoothstep(0.12, 0.65, lum);\n"
    "            vec3 sunsetColor = mix(dusk, golden, factor);\n"
    "            baseColor.rgb = mix(baseColor.rgb, sunsetColor, u_sunsetWarmth);\n"
    "            lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        }\n"
    "\n"
    "        if (u_asphaltEnable != 0) {\n"
    "            vec3 desat = mix(baseColor.rgb, vec3(lum), u_asphaltDesat);\n"
    "            baseColor.rgb = desat * (1.0 - u_asphaltDarkness * 0.65);\n"
    "            lum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        }\n"
    "\n"
    "        if (u_gradingEnable != 0) {\n"
    "            baseColor.rgb *= vec3(1.0 + u_temperature * 0.22, 1.0 + u_tint * 0.12, 1.0 - u_temperature * 0.22);\n"
    "            float curLum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "            baseColor.rgb = mix(vec3(curLum), baseColor.rgb, u_saturation);\n"
    "            baseColor.rgb = ((baseColor.rgb - 0.5) * u_contrast + 0.5) * u_brightness;\n"
    "\n"
    "            if (u_sharpen > 0.01) {\n"
    "                vec2 texel = 1.0 / u_screenSize;\n"
    "                vec2 uvU = v_uv + vec2(0.0, texel.y);\n"
    "                vec2 uvD = v_uv - vec2(0.0, texel.y);\n"
    "                vec2 uvL = v_uv - vec2(texel.x, 0.0);\n"
    "                vec2 uvR = v_uv + vec2(texel.x, 0.0);\n"
    "                bool uSky = (texture2D(u_depthTex, uvU).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvU).r > 0.5);\n"
    "                bool dSky = (texture2D(u_depthTex, uvD).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvD).r > 0.5);\n"
    "                bool lSky = (texture2D(u_depthTex, uvL).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvL).r > 0.5);\n"
    "                bool rSky = (texture2D(u_depthTex, uvR).r >= u_skyThreshold || texture2D(u_skyMaskTex, uvR).r > 0.5);\n"
    "                if (uSky == isSky && dSky == isSky && lSky == isSky && rSky == isSky) {\n"
    "                    vec3 up = texture2D(u_screenTex, uvU).rgb;\n"
    "                    vec3 down = texture2D(u_screenTex, uvD).rgb;\n"
    "                    vec3 left = texture2D(u_screenTex, uvL).rgb;\n"
    "                    vec3 right = texture2D(u_screenTex, uvR).rgb;\n"
    "                    vec3 edge = origTexColor * 4.0 - (up + down + left + right);\n"
    "                    baseColor.rgb += edge * (u_sharpen * 0.45);\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    // If fog IS excluded from world modulation, blend pure fog color AFTER all world lighting & grading\n"
    "    if (u_fogEnable != 0 && u_fogExcludeWorld != 0 && fogFactor > 0.0) {\n"
    "        baseColor.rgb = mix(baseColor.rgb, effFogColor, fogFactor);\n"
    "    }\n"
    "\n"
    "    // Cinematic Dynamic Aerial Haze / Storm Mood, Lightning Illumination & Weather Distance Fog\n"
    "    if (!isSky && (dynWeather || u_weatherMode > 0)) {\n"
    "        float atm = clamp(u_weatherAtmosphere, 0.0, 1.5);\n"
    "        float outM = cachedOutdoorMask;\n"
    "\n"
    "        if (!isViewModel && atm > 0.01) {\n"
    "            float curL = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "            if (dynWeather) {\n"
    "                // Zero tint/darkening/desat during clear day, low sun, and sunbreak — ramps in only as storm clouds arrive!\n"
    "                float sCool = smoothstep(0.18, 0.95, clamp(u_weatherStormMix, 0.0, 1.0));\n"
    "                if (sCool > 0.002) {\n"
    "                    float desatA = clamp(0.42 * sCool * atm, 0.0, 0.62);\n"
    "                    vec3 cooled = mix(baseColor.rgb, vec3(curL), desatA) * mix(vec3(1.0), vec3(0.74, 0.83, 0.96), sCool);\n"
    "                    float darkA = mix(1.0, mix(0.74, 0.56, outM), sCool);\n"
    "                    baseColor.rgb = mix(baseColor.rgb, cooled * darkA, clamp(sCool * atm, 0.0, 1.0));\n"
    "                }\n"
    "            } else if (u_weatherMode == 1) {\n"
    "                float desatA = clamp(0.22 * atm, 0.0, 0.40);\n"
    "                vec3 cooled = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.86, 0.91, 0.98);\n"
    "                float darkA = mix(0.92, 0.82, outM);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cooled * darkA, clamp(atm, 0.0, 1.0));\n"
    "            } else if (u_weatherMode == 2) {\n"
    "                float desatA = clamp(0.40 * atm, 0.0, 0.62);\n"
    "                vec3 cooled = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.74, 0.83, 0.96);\n"
    "                float darkA = mix(0.74, 0.56, outM);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cooled * darkA, clamp(atm * 0.95, 0.0, 1.15));\n"
    "            } else if (u_weatherMode == 3) {\n"
    "                float desatA = clamp(0.30 * atm, 0.0, 0.50);\n"
    "                vec3 cold = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.86, 0.92, 1.02);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cold * 0.88, clamp(atm, 0.0, 1.0));\n"
    "            } else if (u_weatherMode == 4) {\n"
    "                float desatA = clamp(0.44 * atm, 0.0, 0.65);\n"
    "                vec3 cold = mix(baseColor.rgb, vec3(curL), desatA) * vec3(0.84, 0.91, 1.02);\n"
    "                baseColor.rgb = mix(baseColor.rgb, cold * 0.82, clamp(atm, 0.0, 1.0));\n"
    "            }\n"
    "        }\n"
    "\n"
    "        if (u_weatherLightning > 0.005 && !isViewModel) {\n"
    "            baseColor.rgb += vec3(0.40, 0.48, 0.65) * (u_weatherLightning * (0.18 + 0.58 * outM));\n"
    "        }\n"
    "\n"
    "        if (!isViewModel && hasWorldPos && atm > 0.01) {\n"
    "            if (dynWeather) {\n"
    "                float s = clamp(u_weatherStormMix, 0.0, 1.0);\n"
    "                float w = clamp(u_weatherWetness, 0.0, 1.0);\n"
    "                float sunEl = clamp(u_sunDir.z, 0.05, 1.0);\n"
    "                float lowSun = 1.0 - smoothstep(0.16, 0.56, sunEl);\n"
    "                float stormT = smoothstep(0.05, 0.95, s);\n"
    "                float hazeStart = mix(460.0, 160.0, stormT);\n"
    "                hazeStart = mix(hazeStart, 310.0, clamp(w * (1.0 - s) * 0.70, 0.0, 1.0));\n"
    "                float hazeEnd = mix(3200.0, 2100.0, stormT);\n"
    "                float dayMax = mix(0.16, 0.23, lowSun) + w * (1.0 - s) * 0.10;\n"
    "                float hazeMax = mix(dayMax, 0.62, smoothstep(0.12, 0.98, s));\n"
    "                float hd = clamp((camDist - hazeStart) / max(hazeEnd - hazeStart, 64.0), 0.0, 1.0);\n"
    "                float lowLift = mix(1.0, 1.25, smoothstep(60.0, -240.0, worldPos.z - u_camPos.z) * (1.0 - smoothstep(0.45, 0.95, s)));\n"
    "                float hazeF = (1.0 - exp(-hd * hd * 2.4)) * clamp(hazeMax * atm * lowLift, 0.0, 0.86);\n"
    "                hazeF *= mix(mix(0.38, 0.55, s), 1.0, outM);\n"
    "                if (u_fogEnable != 0) hazeF *= (1.0 - fogFactor * 0.65);\n"
    "                vec3 vDir = (camDist > 1e-3) ? ((worldPos - u_camPos) / camDist) : vec3(0.0, 0.0, 1.0);\n"
    "                float sunScatter = pow(max(dot(vDir, normalize(u_sunDir)), 0.0), 4.0) * (1.0 - smoothstep(0.10, 0.70, s)) * (0.35 + 0.65 * lowSun);\n"
    "                vec3 dayMistCol = mix(vec3(0.64, 0.73, 0.85), vec3(0.75, 0.73, 0.71), lowSun * 0.60) + vec3(0.96, 0.86, 0.72) * (sunScatter * 0.16);\n"
    "                vec3 stormMistCol = mix(vec3(0.32, 0.38, 0.46), vec3(0.13, 0.17, 0.23), smoothstep(0.30, 0.95, s));\n"
    "                vec3 hazeCol = mix(dayMistCol, stormMistCol, smoothstep(0.10, 0.78, s)) + vec3(0.28, 0.34, 0.48) * u_weatherLightning;\n"
    "                baseColor.rgb = mix(baseColor.rgb, hazeCol, hazeF);\n"
    "            } else {\n"
    "                float hazeStart = (u_weatherMode == 2) ? 160.0 : ((u_weatherMode == 4) ? 110.0 : 280.0);\n"
    "                float hazeEnd   = (u_weatherMode == 2) ? 2100.0 : ((u_weatherMode == 4) ? 1450.0 : 2600.0);\n"
    "                float hazeMax   = (u_weatherMode == 2) ? 0.62 : ((u_weatherMode == 4) ? 0.80 : ((u_weatherMode == 3) ? 0.42 : 0.32));\n"
    "                float hd = clamp((camDist - hazeStart) / max(hazeEnd - hazeStart, 64.0), 0.0, 1.0);\n"
    "                float hazeF = (1.0 - exp(-hd * hd * 2.6)) * clamp(hazeMax * atm, 0.0, 0.88);\n"
    "                hazeF *= mix(0.55, 1.0, outM);\n"
    "                vec3 hazeCol = (u_weatherMode == 2) ? (vec3(0.13, 0.17, 0.23) + vec3(0.28, 0.34, 0.48) * u_weatherLightning) :\n"
    "                               ((u_weatherMode == 1) ? (vec3(0.24, 0.29, 0.36) + vec3(0.18, 0.22, 0.30) * u_weatherLightning) :\n"
    "                               ((u_weatherMode == 4) ? vec3(0.66, 0.72, 0.80) : vec3(0.56, 0.63, 0.72)));\n"
    "                baseColor.rgb = mix(baseColor.rgb, hazeCol, hazeF);\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    if (u_lastStand > 0.001) {\n"
    "        float lsLum = dot(baseColor.rgb, vec3(0.299, 0.587, 0.114));\n"
    "        vec2 lsD = v_uv - vec2(0.5);\n"
    "        float lsVig = smoothstep(0.16, 0.72, length(lsD));\n"
    "        float lsDark = (1.0 - u_lastStand * 0.24) * (1.0 - lsVig * u_lastStand * 0.68);\n"
    "        baseColor.rgb = mix(baseColor.rgb, vec3(lsLum), u_lastStand * 0.52) * lsDark;\n"
    "    }\n"
    "\n"
    "    if (u_hsImpact.x > 0.001) {\n"
    "        vec2 hsD = v_uv - vec2(0.5);\n"
    "        float hsDist = length(hsD);\n"
    "        float hsEdge = smoothstep(0.32, 0.72, hsDist);\n"
    "        if (u_hsImpact.y > 0.001 && hsEdge > 0.001) {\n"
    "            vec2 hsOff = hsD * (hsEdge * u_hsImpact.y * 0.0075);\n"
    "            float hsR = texture2D(u_screenTex, clamp(v_uv + hsOff, 0.001, 0.999)).r;\n"
    "            float hsB = texture2D(u_screenTex, clamp(v_uv - hsOff, 0.001, 0.999)).b;\n"
    "            float hsBlend = 0.65 * hsEdge * min(u_hsImpact.y, 1.0);\n"
    "            baseColor.r = mix(baseColor.r, hsR, hsBlend);\n"
    "            baseColor.b = mix(baseColor.b, hsB, hsBlend);\n"
    "        }\n"
    "        float hsCon = 1.0 + u_hsImpact.w * 0.16;\n"
    "        baseColor.rgb = (baseColor.rgb - 0.5) * hsCon + 0.5;\n"
    "        vec3 hsTint = mix(vec3(1.0, 0.24, 0.14), vec3(1.0, 0.80, 0.34), clamp(u_hsImpact.z, 0.0, 1.0));\n"
    "        float hsRim = smoothstep(0.36, 0.78, hsDist);\n"
    "        baseColor.rgb += hsTint * (hsRim * u_hsImpact.x * 0.16);\n"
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
    "uniform sampler2D u_DepthTex;\n"
    "uniform vec2 u_BlurVec;\n"
    "uniform float u_RollVel;\n"
    "uniform float u_ForwardVel;\n"
    "uniform float u_CenterFocus;\n"
    "uniform float u_Aspect;\n"
    "uniform float u_FrameSeed;\n"
    "uniform float u_Samples;\n"
    "uniform int u_HalfResOutput;\n"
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
    "    float centerDepth = texture2D(u_DepthTex, uv).r;\n"
    "    bool centerIsSky = (centerDepth >= 0.9985);\n"
    "    if (dot(flow, flow) < 0.00000002 || centerIsSky)\n"
    "    {\n"
    "        gl_FragColor = (u_HalfResOutput != 0) ? vec4(0.0, 0.0, 0.0, 0.0) : vec4(origColor, 1.0);\n"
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
    "        // Prevent raw BSP skybox (e.g. de_aztec doom1) from bleeding cyan/blue halos onto foreground wall silhouettes\n"
    "        if (texture2D(u_DepthTex, sampleUV).r >= 0.9985) continue;\n"
    "        vec3 sCol = texture2D(u_ScreenTex, sampleUV).rgb;\n"
    "        accumLinear += sCol * w;\n"
    "        accumGamma2 += (sCol * sCol) * w;\n"
    "        accumWeight += w;\n"
    "    }\n"
    "\n"
    "    vec3 finalColor = origColor;\n"
    "    if (accumWeight > 0.0001)\n"
    "    {\n"
    "        float invW = 1.0 / accumWeight;\n"
    "        vec3 avgLin = accumLinear * invW;\n"
    "        vec3 avgRms = sqrt(max(accumGamma2 * invW, vec3(0.0)));\n"
    "        finalColor = mix(avgLin, avgRms, 0.60);\n"
    "    }\n"
    "\n"
    "    float flowLen = length(flow);\n"
    "    float motionAmount = smoothstep(0.0006, 0.0035, flowLen);\n"
    "    float blurMask = motionAmount * centerAtten;\n"
    "\n"
    "    if (u_HalfResOutput != 0)\n"
    "    {\n"
    "        gl_FragColor = vec4(finalColor * blurMask, blurMask);\n"
    "    }\n"
    "    else\n"
    "    {\n"
    "        vec3 blended = mix(origColor, finalColor, blurMask);\n"
    "        gl_FragColor = vec4(blended, 1.0);\n"
    "    }\n"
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
    u_loc_fast_lastStand = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_lastStand");
    u_loc_fast_hsImpact = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_hsImpact");
    u_loc_fast_viewProj = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_viewProj");
    u_loc_fast_sunDir = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_sunDir");
    u_loc_fast_gtaoTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_gtaoTex");
    u_loc_fast_bloomTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_bloomTex");
    u_loc_fast_godRaysTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_godRaysTex");
    u_loc_fast_gtaoEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_gtaoEnable");
    u_loc_fast_gtaoIntensity = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_gtaoIntensity");
    u_loc_fast_bloomEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_bloomEnable");
    u_loc_fast_bloomIntensity = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_bloomIntensity");
    u_loc_fast_godraysEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_godraysEnable");
    u_loc_fast_godraysIntensity = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_godraysIntensity");
    u_loc_fast_puddlesEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_puddlesEnable");
    u_loc_fast_puddleCoverage = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_puddleCoverage");
    u_loc_fast_puddleReflect = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_puddleReflect");
    u_loc_fast_puddleRain = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_puddleRain");
    u_loc_fast_procSkyEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_procSkyEnable");
    u_loc_fast_hasSky = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_hasSky");
    u_loc_fast_skyCloudCov = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyCloudCov");
    u_loc_fast_skyCloudSpeed = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_skyCloudSpeed");
    u_loc_fast_chromeEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeEnable");
    u_loc_fast_chromeBrushesEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeBrushesEnable");
    u_loc_fast_chromeWorldEnable = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeWorldEnable");
    u_loc_fast_chromeIntensity = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeIntensity");
    u_loc_fast_chromeFresnel = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeFresnel");
    u_loc_fast_chromeStyle = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeStyle");
    u_loc_fast_chromeTint = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_chromeTint");
    u_loc_fast_roofMapTex = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_roofMapTex");
    u_loc_fast_weatherMode = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherMode");
    u_loc_fast_weatherIntensity = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherIntensity");
    u_loc_fast_weatherCamExposure = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherCamExposure");
    u_loc_fast_weatherLightning = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherLightning");
    u_loc_fast_weatherLightningDir = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherLightningDir");
    u_loc_fast_weatherLensDrops = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherLensDrops");
    u_loc_fast_weatherLensStrength = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherLensStrength");
    u_loc_fast_weatherSnowCover = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherSnowCover");
    u_loc_fast_weatherSnowAmount = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherSnowAmount");
    u_loc_fast_weatherAtmosphere = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherAtmosphere");
    u_loc_fast_roofOriginXY = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_roofOriginXY");
    u_loc_fast_roofInvSize = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_roofInvSize");
    u_loc_fast_weatherRoofClip = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherRoofClip");
    u_loc_fast_weatherStormMix = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherStormMix");
    u_loc_fast_weatherWetness = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherWetness");
    u_loc_fast_weatherCloudTime = pglGetUniformLocation(g_uiFastPostProcessProgram, "u_weatherCloudTime");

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
            u_loc_grid_lastStand = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_lastStand");
            u_loc_grid_hsImpact = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_hsImpact");
            u_loc_grid_viewProj = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_viewProj");
            u_loc_grid_sunDir = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_sunDir");
            u_loc_grid_gtaoTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_gtaoTex");
            u_loc_grid_bloomTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_bloomTex");
            u_loc_grid_godRaysTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_godRaysTex");
            u_loc_grid_gtaoEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_gtaoEnable");
            u_loc_grid_gtaoIntensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_gtaoIntensity");
            u_loc_grid_bloomEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_bloomEnable");
            u_loc_grid_bloomIntensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_bloomIntensity");
            u_loc_grid_godraysEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_godraysEnable");
            u_loc_grid_godraysIntensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_godraysIntensity");
            u_loc_grid_puddlesEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_puddlesEnable");
            u_loc_grid_puddleCoverage = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_puddleCoverage");
            u_loc_grid_puddleReflect = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_puddleReflect");
            u_loc_grid_puddleRain = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_puddleRain");
            u_loc_grid_procSkyEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_procSkyEnable");
            u_loc_grid_hasSky = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_hasSky");
            u_loc_grid_skyCloudCov = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyCloudCov");
            u_loc_grid_skyCloudSpeed = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_skyCloudSpeed");
            u_loc_grid_chromeEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeEnable");
            u_loc_grid_chromeBrushesEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeBrushesEnable");
            u_loc_grid_chromeWorldEnable = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeWorldEnable");
            u_loc_grid_chromeIntensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeIntensity");
            u_loc_grid_chromeFresnel = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeFresnel");
            u_loc_grid_chromeStyle = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeStyle");
            u_loc_grid_chromeTint = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_chromeTint");
            u_loc_grid_roofMapTex = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_roofMapTex");
            u_loc_grid_weatherMode = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherMode");
            u_loc_grid_weatherIntensity = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherIntensity");
            u_loc_grid_weatherCamExposure = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherCamExposure");
            u_loc_grid_weatherLightning = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherLightning");
            u_loc_grid_weatherLightningDir = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherLightningDir");
            u_loc_grid_weatherLensDrops = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherLensDrops");
            u_loc_grid_weatherLensStrength = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherLensStrength");
            u_loc_grid_weatherSnowCover = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherSnowCover");
            u_loc_grid_weatherSnowAmount = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherSnowAmount");
            u_loc_grid_weatherAtmosphere = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherAtmosphere");
            u_loc_grid_roofOriginXY = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_roofOriginXY");
            u_loc_grid_roofInvSize = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_roofInvSize");
            u_loc_grid_weatherRoofClip = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherRoofClip");
            u_loc_grid_weatherStormMix = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherStormMix");
            u_loc_grid_weatherWetness = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherWetness");
            u_loc_grid_weatherCloudTime = pglGetUniformLocation(g_uiGridPostProcessProgram, "u_weatherCloudTime");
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
            u_loc_mb_depthTex = pglGetUniformLocation(g_uiMotionBlurProgram, "u_DepthTex");
            u_loc_mb_blurVec = pglGetUniformLocation(g_uiMotionBlurProgram, "u_BlurVec");
            u_loc_mb_rollVel = pglGetUniformLocation(g_uiMotionBlurProgram, "u_RollVel");
            u_loc_mb_forwardVel = pglGetUniformLocation(g_uiMotionBlurProgram, "u_ForwardVel");
            u_loc_mb_centerFocus = pglGetUniformLocation(g_uiMotionBlurProgram, "u_CenterFocus");
            u_loc_mb_aspect = pglGetUniformLocation(g_uiMotionBlurProgram, "u_Aspect");
            u_loc_mb_frameSeed = pglGetUniformLocation(g_uiMotionBlurProgram, "u_FrameSeed");
            u_loc_mb_samples = pglGetUniformLocation(g_uiMotionBlurProgram, "u_Samples");
            u_loc_mb_halfResOutput = pglGetUniformLocation(g_uiMotionBlurProgram, "u_HalfResOutput");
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
            g_pCvarMBStrength = gEngfuncs.pfnRegisterVariable("ch_mb_strength", "100", FCVAR_ARCHIVE);

        g_pCvarMBCenterFocus = gEngfuncs.pfnGetCvarPointer("ch_mb_center_focus");
        if (!g_pCvarMBCenterFocus)
            g_pCvarMBCenterFocus = gEngfuncs.pfnRegisterVariable("ch_mb_center_focus", "30", FCVAR_ARCHIVE);

        g_pCvarMBDeadzone = gEngfuncs.pfnGetCvarPointer("ch_mb_deadzone");
        if (!g_pCvarMBDeadzone)
            g_pCvarMBDeadzone = gEngfuncs.pfnRegisterVariable("ch_mb_deadzone", "6", FCVAR_ARCHIVE);

        g_pCvarMBSamples = gEngfuncs.pfnGetCvarPointer("ch_mb_samples");
        if (!g_pCvarMBSamples)
            g_pCvarMBSamples = gEngfuncs.pfnRegisterVariable("ch_mb_samples", "8", FCVAR_ARCHIVE);

        g_pCvarMBHalfRes = gEngfuncs.pfnGetCvarPointer("ch_mb_half_res");
        if (!g_pCvarMBHalfRes)
            g_pCvarMBHalfRes = gEngfuncs.pfnRegisterVariable("ch_mb_half_res", "1", FCVAR_ARCHIVE);

        g_pCvarMBKeepWeapon = gEngfuncs.pfnGetCvarPointer("ch_mb_keep_weapon");
        if (!g_pCvarMBKeepWeapon)
            g_pCvarMBKeepWeapon = gEngfuncs.pfnRegisterVariable("ch_mb_keep_weapon", "1", FCVAR_ARCHIVE);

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
        REG_WM_CVAR("wm_3k_autoscale", "2");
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

        // Last Stand (<25 HP) CVars (never mutate user g_Settings)
        REG_WM_CVAR("wm_last_stand", "0");
        REG_WM_CVAR("wm_last_stand_hp", "30");
        REG_WM_CVAR("wm_last_stand_strength", "0.62");

        // Viewmodel Exclusion & Chrome Target Filters
        REG_WM_CVAR("wm_viewmodel_exclude", "1");
        REG_WM_CVAR("wm_chrome_viewmodel", "0");
        REG_WM_CVAR("wm_chrome_players", "0");
        REG_WM_CVAR("wm_chrome_weapons", "1");
        REG_WM_CVAR("wm_chrome_props", "1");
        REG_WM_CVAR("wm_chrome_brushes", "1");
        REG_WM_CVAR("wm_chrome_world", "1");

        // Realistic Water
        REG_WM_CVAR("wm_water", "1");
        REG_WM_CVAR("wm_water_wave_scale", "1.0");
        REG_WM_CVAR("wm_water_clarity", "1.0");
        REG_WM_CVAR("wm_water_refract", "1.0");
        REG_WM_CVAR("wm_water_foam", "1.0");

        // GTAO Contact Shadows
        REG_WM_CVAR("wm_gtao", "1");
        REG_WM_CVAR("wm_gtao_intensity", "0.75");
        REG_WM_CVAR("wm_gtao_radius", "28.0");

        // Dual Kawase HDR Bloom
        REG_WM_CVAR("wm_bloom", "1");
        REG_WM_CVAR("wm_bloom_intensity", "0.55");
        REG_WM_CVAR("wm_bloom_threshold", "0.78");
        REG_WM_CVAR("wm_bloom_spread", "1.0");

        // Volumetric God Rays
        REG_WM_CVAR("wm_godrays", "1");
        REG_WM_CVAR("wm_godrays_intensity", "0.45");
        REG_WM_CVAR("wm_godrays_decay", "0.95");

        // Wet Floor & Puddles SSR
        REG_WM_CVAR("wm_puddles", "0");
        REG_WM_CVAR("wm_puddle_coverage", "0.45");
        REG_WM_CVAR("wm_puddle_reflect", "0.75");
        REG_WM_CVAR("wm_puddle_rain", "0.60");

        // Procedural Live Sky + Unified Sun
        REG_WM_CVAR("wm_proc_sky", "1");
        REG_WM_CVAR("wm_sky_cloud_cov", "0.48");
        REG_WM_CVAR("wm_sky_cloud_speed", "1.0");
        REG_WM_CVAR("wm_sky_sun_elev", "32.0");
        REG_WM_CVAR("wm_sky_sun_azim", "42.0");

        // Skin Rim-Light + Specular
        REG_WM_CVAR("wm_skin_light", "1");
        REG_WM_CVAR("wm_skin_light_players", "0");
        REG_WM_CVAR("wm_skin_rim_intensity", "0.65");
        REG_WM_CVAR("wm_skin_spec_intensity", "0.70");

        // GPU Atmospheric Weather
        REG_WM_CVAR("wm_weather_mode", "0");
        REG_WM_CVAR("wm_weather_intensity", "1.0");
        REG_WM_CVAR("wm_weather_wind", "0.65");
        REG_WM_CVAR("wm_weather_wind_dir", "35.0");
        REG_WM_CVAR("wm_weather_size", "1.0");
        REG_WM_CVAR("wm_weather_roof_clip", "1");
        REG_WM_CVAR("wm_weather_lens_drops", "1");
        REG_WM_CVAR("wm_weather_lens_strength", "0.75");
        REG_WM_CVAR("wm_weather_lightning", "1");
        REG_WM_CVAR("wm_weather_lightning_freq", "1.0");
        REG_WM_CVAR("wm_weather_snow_cover", "1");
        REG_WM_CVAR("wm_weather_snow_amount", "0.75");
        REG_WM_CVAR("wm_weather_atmosphere", "1.0");
        REG_WM_CVAR("wm_weather_sound", "1");
        REG_WM_CVAR("wm_weather_sound_vol", "0.35");
        REG_WM_CVAR("wm_weather_sound_muffle", "1");
        REG_WM_CVAR("wm_weather_dynamic", "0");
        REG_WM_CVAR("wm_weather_dyn_speed", "1.0");
        REG_WM_CVAR("wm_weather_dyn_b0", "0.28");
        REG_WM_CVAR("wm_weather_dyn_b1", "0.41");
        REG_WM_CVAR("wm_weather_dyn_b2", "0.51");
        REG_WM_CVAR("wm_weather_dyn_b3", "0.63");
        REG_WM_CVAR("wm_weather_dyn_b4", "0.85");

        // Non-archived runtime telemetry CVars for Master Menu dynamic weather bar
        if (!gEngfuncs.pfnGetCvarPointer("wm_weather_dyn_phase"))
            gEngfuncs.pfnRegisterVariable("wm_weather_dyn_phase", "0.0", 0);
        if (!gEngfuncs.pfnGetCvarPointer("wm_weather_dyn_elev"))
            gEngfuncs.pfnRegisterVariable("wm_weather_dyn_elev", "32.0", 0);
        if (!gEngfuncs.pfnGetCvarPointer("wm_weather_dyn_rain"))
            gEngfuncs.pfnRegisterVariable("wm_weather_dyn_rain", "0.0", 0);
        if (!gEngfuncs.pfnGetCvarPointer("wm_weather_dyn_wet"))
            gEngfuncs.pfnRegisterVariable("wm_weather_dyn_wet", "0.0", 0);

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
        gEngfuncs.pfnAddCommand("wm_weather_dyn_next", WorldWeather_JumpNextPhase);
        gEngfuncs.pfnAddCommand("wm_weather_dyn_seek", []() {
            if (!gEngfuncs.Cmd_Argc || !gEngfuncs.Cmd_Argv || gEngfuncs.Cmd_Argc() < 2)
                return;
            WorldWeather_SeekPhase((float)atof(gEngfuncs.Cmd_Argv(1)));
        });
        s_bWorldCommandsRegistered = true;
    }

    g_bShaderReady = true;
    return true;
}

static bool CreateSceneFBO(int width, int height, bool wantHDR)
{
    if (g_uiSceneFBO != 0 && g_uiSceneColorTex != 0 && g_uiSceneDepthTex != 0 &&
        g_uiSkyMaskFBO != 0 && g_uiSkyMaskTex != 0 &&
        g_uiScenePingPongFBO != 0 && g_uiSceneColorTexPingPong != 0 &&
        g_iSceneW == width && g_iSceneH == height && s_bSceneHDR == wantHDR)
        return true;

    if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
        return false;

    const bool prevHDR = s_bSceneHDR;

    if (g_uiSceneFBO)
    {
        WorldShader_UnregisterInternalFBO(g_uiSceneFBO);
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
        WorldShader_UnregisterInternalFBO(g_uiSkyMaskFBO);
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
        WorldShader_UnregisterInternalFBO(g_uiScenePingPongFBO);
        pglDeleteFramebuffers(1, &g_uiScenePingPongFBO);
        g_uiScenePingPongFBO = 0;
    }
    if (g_uiSceneColorTexPingPong)
    {
        glDeleteTextures(1, &g_uiSceneColorTexPingPong);
        g_uiSceneColorTexPingPong = 0;
    }

    auto allocateAndVerify = [&](bool useHDR, bool useDepthStencil) -> bool
    {
        GLenum colorInternal = useHDR ? GL_RGBA16F : GL_RGBA8;
        GLenum colorType = useHDR ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;

        // 1. Primary Scene Color Texture
        glGenTextures(1, &g_uiSceneColorTex);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, colorInternal, width, height, 0, GL_RGBA, colorType, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        // 1b. Ping-Pong Color Texture for Zero-Copy Motion Blur pass
        glGenTextures(1, &g_uiSceneColorTexPingPong);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTexPingPong);
        glTexImage2D(GL_TEXTURE_2D, 0, colorInternal, width, height, 0, GL_RGBA, colorType, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        // 2. Hardware Depth-Stencil (or Depth24 fallback) Texture
        glGenTextures(1, &g_uiSceneDepthTex);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        if (useDepthStencil)
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, width, height, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
        else
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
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
        glBindTexture(GL_TEXTURE_2D, 0);

        GLenum depthAttach = useDepthStencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT;

        // 3. Primary Scene FBO
        pglGenFramebuffers(1, &g_uiSceneFBO);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSceneColorTex, 0);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, depthAttach, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);
        GLenum stScene = pglCheckFramebufferStatus(GL_FRAMEBUFFER);

        // 3b. Sky Mask FBO (Shares Depth/Stencil attachment with Scene FBO)
        pglGenFramebuffers(1, &g_uiSkyMaskFBO);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSkyMaskFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSkyMaskTex, 0);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, depthAttach, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);
        GLenum stSky = pglCheckFramebufferStatus(GL_FRAMEBUFFER);

        // 3c. Ping-Pong FBO (Pre-attaches g_uiSceneDepthTex so full-res MB swap needs ZERO glFramebufferTexture2D calls)
        pglGenFramebuffers(1, &g_uiScenePingPongFBO);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiScenePingPongFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiSceneColorTexPingPong, 0);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, depthAttach, GL_TEXTURE_2D, g_uiSceneDepthTex, 0);
        GLenum stPP = pglCheckFramebufferStatus(GL_FRAMEBUFFER);

        if (stScene == GL_FRAMEBUFFER_COMPLETE && stSky == GL_FRAMEBUFFER_COMPLETE && stPP == GL_FRAMEBUFFER_COMPLETE)
        {
            pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
            return true;
        }

        if (g_uiSceneFBO) { pglDeleteFramebuffers(1, &g_uiSceneFBO); g_uiSceneFBO = 0; }
        if (g_uiSceneColorTex) { glDeleteTextures(1, &g_uiSceneColorTex); g_uiSceneColorTex = 0; }
        if (g_uiSceneDepthTex) { glDeleteTextures(1, &g_uiSceneDepthTex); g_uiSceneDepthTex = 0; }
        if (g_uiSkyMaskFBO) { pglDeleteFramebuffers(1, &g_uiSkyMaskFBO); g_uiSkyMaskFBO = 0; }
        if (g_uiSkyMaskTex) { glDeleteTextures(1, &g_uiSkyMaskTex); g_uiSkyMaskTex = 0; }
        if (g_uiScenePingPongFBO) { pglDeleteFramebuffers(1, &g_uiScenePingPongFBO); g_uiScenePingPongFBO = 0; }
        if (g_uiSceneColorTexPingPong) { glDeleteTextures(1, &g_uiSceneColorTexPingPong); g_uiSceneColorTexPingPong = 0; }
        return false;
    };

    bool ok = false;
    s_bSceneHDR = false;
    s_bSceneDepthStencil = true;

    if (wantHDR)
    {
        if (allocateAndVerify(true, true))
        {
            s_bSceneHDR = true;
            s_bSceneDepthStencil = true;
            ok = true;
        }
        else if (allocateAndVerify(true, false))
        {
            s_bSceneHDR = true;
            s_bSceneDepthStencil = false;
            ok = true;
        }
    }

    if (!ok)
    {
        if (allocateAndVerify(false, true))
        {
            s_bSceneHDR = false;
            s_bSceneDepthStencil = true;
            ok = true;
        }
        else if (allocateAndVerify(false, false))
        {
            s_bSceneHDR = false;
            s_bSceneDepthStencil = false;
            ok = true;
        }
    }

    if (ok)
    {
        WorldShader_RegisterInternalFBO(g_uiSceneFBO);
        WorldShader_RegisterInternalFBO(g_uiSkyMaskFBO);
        WorldShader_RegisterInternalFBO(g_uiScenePingPongFBO);

        if (prevHDR != s_bSceneHDR)
        {
            g_iDownscaleW = 0;
            g_iDownscaleH = 0;
            g_iMBHalfW = 0;
            g_iMBHalfH = 0;
        }

        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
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

    s_bSceneHDR = false;
    s_bSceneDepthStencil = false;
    g_iSceneW = 0;
    g_iSceneH = 0;
    return false;
}

static bool EnsureMBHalfFBO(int width, int height, bool wantHDR)
{
    if (g_uiMBHalfFBO != 0 && g_uiMBHalfColorTex != 0 &&
        g_iMBHalfW == width && g_iMBHalfH == height && g_bMBHalfHDR == wantHDR)
        return true;

    if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
        return false;

    if (g_uiMBHalfFBO)
    {
        WorldShader_UnregisterInternalFBO(g_uiMBHalfFBO);
        pglDeleteFramebuffers(1, &g_uiMBHalfFBO);
        g_uiMBHalfFBO = 0;
    }
    if (g_uiMBHalfColorTex)
    {
        glDeleteTextures(1, &g_uiMBHalfColorTex);
        g_uiMBHalfColorTex = 0;
    }

    GLenum colorInternal = wantHDR ? GL_RGBA16F : GL_RGBA8;
    GLenum colorType = wantHDR ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;

    glGenTextures(1, &g_uiMBHalfColorTex);
    glBindTexture(GL_TEXTURE_2D, g_uiMBHalfColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, colorInternal, width, height, 0, GL_RGBA, colorType, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    pglGenFramebuffers(1, &g_uiMBHalfFBO);
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiMBHalfFBO);
    pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiMBHalfColorTex, 0);
    GLenum st = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE && wantHDR)
    {
        glBindTexture(GL_TEXTURE_2D, g_uiMBHalfColorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glBindTexture(GL_TEXTURE_2D, 0);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiMBHalfColorTex, 0);
        st = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
        wantHDR = false;
    }

    if (st != GL_FRAMEBUFFER_COMPLETE)
    {
        pglDeleteFramebuffers(1, &g_uiMBHalfFBO);
        g_uiMBHalfFBO = 0;
        glDeleteTextures(1, &g_uiMBHalfColorTex);
        g_uiMBHalfColorTex = 0;
        g_iMBHalfW = 0;
        g_iMBHalfH = 0;
        g_bMBHalfHDR = false;
        return false;
    }

    WorldShader_RegisterInternalFBO(g_uiMBHalfFBO);
    g_iMBHalfW = width;
    g_iMBHalfH = height;
    g_bMBHalfHDR = wantHDR;
    return true;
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
        WorldShader_UnregisterInternalFBO(g_uiSceneFBO);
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
        WorldShader_UnregisterInternalFBO(g_uiSkyMaskFBO);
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
        WorldShader_UnregisterInternalFBO(g_uiScenePingPongFBO);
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
        WorldShader_UnregisterInternalFBO(g_uiDownscaleFBO);
        pglDeleteFramebuffers(1, &g_uiDownscaleFBO);
        g_uiDownscaleFBO = 0;
    }
    if (g_uiDownscaleColorTex)
    {
        glDeleteTextures(1, &g_uiDownscaleColorTex);
        g_uiDownscaleColorTex = 0;
    }
    if (g_uiMBHalfFBO && pglDeleteFramebuffers)
    {
        WorldShader_UnregisterInternalFBO(g_uiMBHalfFBO);
        pglDeleteFramebuffers(1, &g_uiMBHalfFBO);
        g_uiMBHalfFBO = 0;
    }
    if (g_uiMBHalfColorTex)
    {
        glDeleteTextures(1, &g_uiMBHalfColorTex);
        g_uiMBHalfColorTex = 0;
    }
    g_iMBHalfW = 0;
    g_iMBHalfH = 0;
    g_bMBHalfHDR = false;
    g_iDownscaleW = 0;
    g_iDownscaleH = 0;
    g_bDownscaleHDR = false;
    g_iSceneW = 0;
    g_iSceneH = 0;
    s_bSceneHDR = false;
    s_bSceneDepthStencil = false;
    g_bCameraMatrixCaptured = false;
    g_bHasAnalyticalView = false;
    g_bShaderReady = false;
    s_flLastStandIntensity = 0.0f;
    WorldShader_UnloadCustomSky();
}

void WorldShader_VidInit(void)
{
    s_flLastStandIntensity = 0.0f;
    WorldShader_Shutdown();
    WorldShader_Init();
}

void WorldShader_ResetLastStand(void)
{
    s_flLastStandIntensity = 0.0f;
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
    if (!g_pCvarMBEnable && gEngfuncs.pfnGetCvarPointer)
        g_pCvarMBEnable = gEngfuncs.pfnGetCvarPointer("ch_mb_enable");
    if (g_pCvarMBEnable)
        return (g_pCvarMBEnable->value > 0.0f);
    return g_Settings.motion_blur_enable;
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

    if (!g_uiMotionBlurProgram)
        return;

    int sceneW = (g_iSceneW > 0) ? g_iSceneW : screenW;
    int sceneH = (g_iSceneH > 0) ? g_iSceneH : screenH;
    if (sceneW <= 0 || sceneH <= 0)
        return;

    if (!g_pCvarMBHalfRes && gEngfuncs.pfnGetCvarPointer)
        g_pCvarMBHalfRes = gEngfuncs.pfnGetCvarPointer("ch_mb_half_res");

    bool mbHalfCvar = (g_pCvarMBHalfRes ? (g_pCvarMBHalfRes->value > 0.5f) : g_Settings.motion_blur_half_res);
    bool is3KDisplay = (g_iNativeScreenW >= 2560 || g_iNativeScreenH >= 1600 || sceneW >= 2560 || sceneH >= 1600);
    bool useHalfRes = (mbHalfCvar || (g_Settings.auto_3k_scale >= 1 && is3KDisplay));

    int mbW = sceneW;
    int mbH = sceneH;
    if (useHalfRes)
    {
        mbW = (sceneW / 2) & ~1;
        mbH = (sceneH / 2) & ~1;
        if (mbW < 128) mbW = 128;
        if (mbH < 128) mbH = 128;
        if (!EnsureMBHalfFBO(mbW, mbH, s_bSceneHDR))
        {
            useHalfRes = false;
            mbW = sceneW;
            mbH = sceneH;
        }
    }

    if (!useHalfRes && (!g_uiScenePingPongFBO || !g_uiSceneColorTexPingPong))
        return;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_VIEWPORT_BIT);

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

    pglBindFramebuffer(GL_FRAMEBUFFER, useHalfRes ? g_uiMBHalfFBO : g_uiScenePingPongFBO);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    WorldShader_SetViewportRaw(0, 0, mbW, mbH);

    pglUseProgram(g_uiMotionBlurProgram);

    if (pglActiveTexture)
        pglActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_uiSceneColorTex);
    if (pglActiveTexture)
    {
        pglActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        pglActiveTexture(GL_TEXTURE0);
    }

    float aspect = (float)sceneW / (float)sceneH;
    float centerFocus = (g_pCvarMBCenterFocus ? g_pCvarMBCenterFocus->value : g_Settings.motion_blur_center_focus) / 100.0f;
    if (centerFocus < 0.0f) centerFocus = 0.0f;
    if (centerFocus > 1.0f) centerFocus = 1.0f;

    int samples = (g_pCvarMBSamples ? (int)g_pCvarMBSamples->value : g_Settings.motion_blur_samples);
    if (samples < 6) samples = 6;
    if (samples > 16) samples = 16;

    float frameSeed = (float)(g_uMBFrameCounter % 64) / 64.0f;

    if (u_loc_mb_screenTex >= 0)     pglUniform1i(u_loc_mb_screenTex, 0);
    if (u_loc_mb_depthTex >= 0)      pglUniform1i(u_loc_mb_depthTex, 1);
    if (u_loc_mb_blurVec >= 0)       pglUniform2f(u_loc_mb_blurVec, g_flMBBlurVecX, g_flMBBlurVecY * aspect);
    if (u_loc_mb_rollVel >= 0)       pglUniform1f(u_loc_mb_rollVel, g_flMBRollVel);
    if (u_loc_mb_forwardVel >= 0)    pglUniform1f(u_loc_mb_forwardVel, g_flMBForwardVel);
    if (u_loc_mb_centerFocus >= 0)   pglUniform1f(u_loc_mb_centerFocus, centerFocus);
    if (u_loc_mb_aspect >= 0)        pglUniform1f(u_loc_mb_aspect, aspect);
    if (u_loc_mb_frameSeed >= 0)     pglUniform1f(u_loc_mb_frameSeed, frameSeed);
    if (u_loc_mb_samples >= 0)       pglUniform1f(u_loc_mb_samples, (float)samples);
    if (u_loc_mb_halfResOutput >= 0) pglUniform1i(u_loc_mb_halfResOutput, useHalfRes ? 1 : 0);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    if (pglActiveTexture)
    {
        pglActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
        pglActiveTexture(GL_TEXTURE0);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    pglUseProgram(0);

    if (useHalfRes)
    {
        // Composite half-res blurred result (blurredRGB, blurMask) onto g_uiSceneFBO (sceneW x sceneH)
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        WorldShader_SetViewportRaw(0, 0, sceneW, sceneH);

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
        glBindTexture(GL_TEXTURE_2D, g_uiMBHalfColorTex);

        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
        glEnd();

        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_BLEND);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    else
    {
        // Zero-copy pre-bound FBO & texture swap (both FBOs already share g_uiSceneDepthTex — ZERO glFramebufferTexture2D calls!)
        GLuint tmpFBO = g_uiSceneFBO;
        g_uiSceneFBO = g_uiScenePingPongFBO;
        g_uiScenePingPongFBO = tmpFBO;

        GLuint tmpTex = g_uiSceneColorTex;
        g_uiSceneColorTex = g_uiSceneColorTexPingPong;
        g_uiSceneColorTexPingPong = tmpTex;

        // Switch to new g_uiSceneFBO ready for GoldSrc R_DrawViewModel (1st-person weapon)!
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        WorldShader_SetViewportRaw(0, 0, sceneW, sceneH);
    }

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
    int effH = (g_bSceneFBOActive && g_iSceneH > 0) ? g_iSceneH : screenH;
    pglUniform1f(u_loc_part_screenHeight, (float)effH);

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
    bool chrome_apply_props;
    bool chrome_apply_viewmodel;
    bool chrome_apply_weapons;
    bool chrome_apply_players;
    bool chrome_apply_brushes;
    bool chrome_apply_world;
    int chrome_style;
    float chrome_reflectivity;
    float chrome_fresnel;
    int render_scale;
    int auto_3k_scale;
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

    // Viewmodel Exclusion
    bool viewmodel_exclude;

    // Realistic Water
    bool water;
    float water_wave_scale;
    float water_clarity;
    float water_refract;
    float water_foam;

    // GTAO Contact Shadows
    bool gtao;
    float gtao_intensity;
    float gtao_radius;

    // Dual Kawase HDR Bloom
    bool bloom;
    float bloom_intensity;
    float bloom_threshold;
    float bloom_spread;

    // Volumetric God Rays
    bool godrays;
    float godrays_intensity;
    float godrays_decay;

    // Wet Floor & Puddles SSR
    bool puddles;
    float puddle_coverage;
    float puddle_reflect;
    float puddle_rain;

    // Procedural Live Sky + Unified Sun
    bool proc_sky;
    float sky_cloud_cov;
    float sky_cloud_speed;
    float sky_sun_elev;
    float sky_sun_azim;

    // Skin Rim-Light + Specular
    bool skin_light;
    bool skin_light_players;
    float skin_rim_intensity;
    float skin_spec_intensity;

    // Motion Blur (independent of wm_enable)
    bool motion_blur_enable;
    float motion_blur_strength;
    float motion_blur_center_focus;
    float motion_blur_deadzone;
    int motion_blur_samples;
    bool motion_blur_half_res;
    bool motion_blur_keep_weapon;
    bool motion_blur_movement;

    // GPU Atmospheric Weather
    int weather_mode;
    float weather_intensity;
    float weather_wind;
    float weather_wind_dir;
    float weather_size;
    bool weather_roof_clip;
    bool weather_lens_drops;
    float weather_lens_strength;
    bool weather_lightning;
    float weather_lightning_freq;
    bool weather_snow_cover;
    float weather_snow_amount;
    float weather_atmosphere;
    bool weather_sound;
    float weather_sound_vol;
    bool weather_sound_muffle;
    bool weather_dynamic;
    float weather_dyn_speed;
    float weather_dyn_b[5];
};

static CVarSyncCache s_SyncCache = { false };

// Fast cached cvar_t* lookup table to avoid ~150 linear linked-list pfnGetCvarPointer scans every frame
struct CachedCVarSlot
{
    const char* namePtr;
    cvar_t*     cvar;
};
static CachedCVarSlot s_CVarCache[256] = { 0 };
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
    if (cv && s_CVarCacheCount < 256)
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
        gEngfuncs.Cvar_SetValue("wm_enable", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_winter_dust", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_last_stand", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_last_stand_hp", 30.0f);
        gEngfuncs.Cvar_SetValue("wm_last_stand_strength", 0.62f);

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
        gEngfuncs.Cvar_SetValue("wm_neon_grid_spacing", 64.0f);
        gEngfuncs.Cvar_SetValue("wm_neon_grid_width", 1.2f);
        gEngfuncs.Cvar_SetValue("wm_neon_intensity", 1.2f);
        gEngfuncs.Cvar_SetValue("wm_neon_exclude_sky", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_style", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_reflectivity", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_chrome_fresnel", 2.5f);
        gEngfuncs.Cvar_SetValue("wm_render_scale", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_3k_autoscale", 2.0f);
        gEngfuncs.Cvar_SetValue("wm_fast_sharpen", 1.0f);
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

        // Atmospheric Particles
        gEngfuncs.Cvar_SetValue("wm_part_enable", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_part_preset", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_part_shape", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_part_count", 1200.0f);
        gEngfuncs.Cvar_SetValue("wm_part_size", 14.0f);
        gEngfuncs.Cvar_SetValue("wm_part_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_part_wind_x", 15.0f);
        gEngfuncs.Cvar_SetValue("wm_part_wind_y", 8.0f);
        gEngfuncs.Cvar_SetValue("wm_part_wind_z", -5.0f);
        gEngfuncs.Cvar_SetValue("wm_part_turbulence", 0.8f);
        gEngfuncs.Cvar_SetValue("wm_part_color_r", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_part_color_g", 0.85f);
        gEngfuncs.Cvar_SetValue("wm_part_color_b", 0.45f);
        gEngfuncs.Cvar_SetValue("wm_part_color_a", 0.80f);
        gEngfuncs.Cvar_SetValue("wm_part_glow", 1.3f);
        if (gEngfuncs.Cvar_Set)
            gEngfuncs.Cvar_Set("wm_part_custom_path", "");

        // Section 3: Viewmodel Exclusion & Chrome Target Filters
        gEngfuncs.Cvar_SetValue("wm_viewmodel_exclude", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_viewmodel", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_players", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_weapons", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_props", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_brushes", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_chrome_world", 1.0f);

        // Section 3: Realistic Water
        gEngfuncs.Cvar_SetValue("wm_water", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_wave_scale", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_clarity", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_refract", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_water_foam", 1.0f);

        // Section 3: GTAO Contact Shadows
        gEngfuncs.Cvar_SetValue("wm_gtao", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_gtao_intensity", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_gtao_radius", 28.0f);

        // Section 3: Dual Kawase HDR Bloom
        gEngfuncs.Cvar_SetValue("wm_bloom", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_bloom_intensity", 0.55f);
        gEngfuncs.Cvar_SetValue("wm_bloom_threshold", 0.78f);
        gEngfuncs.Cvar_SetValue("wm_bloom_spread", 1.0f);

        // Section 3: Volumetric God Rays
        gEngfuncs.Cvar_SetValue("wm_godrays", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_godrays_intensity", 0.45f);
        gEngfuncs.Cvar_SetValue("wm_godrays_decay", 0.95f);

        // Section 3: Wet Floor & Puddles SSR
        gEngfuncs.Cvar_SetValue("wm_puddles", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_puddle_coverage", 0.45f);
        gEngfuncs.Cvar_SetValue("wm_puddle_reflect", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_puddle_rain", 0.60f);

        // Section 3: Procedural Live Sky + Unified Sun
        gEngfuncs.Cvar_SetValue("wm_proc_sky", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_cloud_cov", 0.48f);
        gEngfuncs.Cvar_SetValue("wm_sky_cloud_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_sun_elev", 32.0f);
        gEngfuncs.Cvar_SetValue("wm_sky_sun_azim", 42.0f);

        // Section 3: Skin Rim-Light + Specular
        gEngfuncs.Cvar_SetValue("wm_skin_light", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_skin_light_players", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_skin_rim_intensity", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_skin_spec_intensity", 0.70f);

        // GPU Atmospheric Weather
        gEngfuncs.Cvar_SetValue("wm_weather_mode", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_intensity", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_wind", 0.65f);
        gEngfuncs.Cvar_SetValue("wm_weather_wind_dir", 35.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_size", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_roof_clip", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_lens_drops", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_lens_strength", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_weather_lightning", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_lightning_freq", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_snow_cover", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_snow_amount", 0.75f);
        gEngfuncs.Cvar_SetValue("wm_weather_atmosphere", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_sound", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_sound_vol", 0.35f);
        gEngfuncs.Cvar_SetValue("wm_weather_sound_muffle", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_dynamic", 0.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_speed", 1.0f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b0", 0.28f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b1", 0.41f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b2", 0.51f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b3", 0.63f);
        gEngfuncs.Cvar_SetValue("wm_weather_dyn_b4", 0.85f);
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

        #define READ_INIT_CV_B(n, setting, cache) \
            do { cvar_t* _cv = GetCachedCVarPtr(n); if (_cv) { setting = (_cv->value > 0.5f); } cache = setting; } while(0)
        #define READ_INIT_CV_F(n, setting, cache) \
            do { cvar_t* _cv = GetCachedCVarPtr(n); if (_cv) { setting = _cv->value; } cache = setting; } while(0)
        #define READ_INIT_CV_I(n, setting, cache) \
            do { cvar_t* _cv = GetCachedCVarPtr(n); if (_cv) { setting = (int)_cv->value; } cache = setting; } while(0)

        READ_INIT_CV_B("wm_enable", g_Settings.master_enable, s_SyncCache.master_enable);
        READ_INIT_CV_B("wm_grading", g_Settings.grading_enable, s_SyncCache.grading_enable);
        READ_INIT_CV_F("wm_saturation", g_Settings.saturation, s_SyncCache.saturation);
        READ_INIT_CV_F("wm_contrast", g_Settings.contrast, s_SyncCache.contrast);
        READ_INIT_CV_F("wm_brightness", g_Settings.brightness, s_SyncCache.brightness);
        READ_INIT_CV_F("wm_temperature", g_Settings.temperature, s_SyncCache.temperature);
        READ_INIT_CV_F("wm_sharpen", g_Settings.sharpen, s_SyncCache.sharpen);
        READ_INIT_CV_B("wm_night", g_Settings.night_enable, s_SyncCache.night_enable);
        READ_INIT_CV_F("wm_night_darkness", g_Settings.night_darkness, s_SyncCache.night_darkness);
        READ_INIT_CV_B("wm_sunset", g_Settings.sunset_enable, s_SyncCache.sunset_enable);
        READ_INIT_CV_F("wm_sunset_warmth", g_Settings.sunset_warmth, s_SyncCache.sunset_warmth);
        READ_INIT_CV_B("wm_asphalt", g_Settings.asphalt_enable, s_SyncCache.asphalt_enable);
        READ_INIT_CV_F("wm_asphalt_darkness", g_Settings.asphalt_darkness, s_SyncCache.asphalt_darkness);
        READ_INIT_CV_B("wm_neon_grid", g_Settings.neon_grid_enable, s_SyncCache.neon_grid_enable);
        READ_INIT_CV_F("wm_neon_grid_spacing", g_Settings.neon_grid_spacing, s_SyncCache.neon_grid_spacing);
        READ_INIT_CV_F("wm_neon_grid_width", g_Settings.neon_grid_width, s_SyncCache.neon_grid_width);
        READ_INIT_CV_F("wm_neon_intensity", g_Settings.neon_intensity, s_SyncCache.neon_intensity);
        READ_INIT_CV_B("wm_neon_exclude_sky", g_Settings.neon_exclude_sky, s_SyncCache.neon_exclude_sky);

        READ_INIT_CV_B("wm_chrome", g_Settings.props_chrome_enable, s_SyncCache.props_chrome_enable);
        READ_INIT_CV_B("wm_chrome_props", g_Settings.chrome_apply_props, s_SyncCache.chrome_apply_props);
        READ_INIT_CV_B("wm_chrome_viewmodel", g_Settings.chrome_apply_viewmodel, s_SyncCache.chrome_apply_viewmodel);
        READ_INIT_CV_B("wm_chrome_weapons", g_Settings.chrome_apply_weapons, s_SyncCache.chrome_apply_weapons);
        READ_INIT_CV_B("wm_chrome_players", g_Settings.chrome_apply_players, s_SyncCache.chrome_apply_players);
        READ_INIT_CV_B("wm_chrome_brushes", g_Settings.chrome_apply_brushes, s_SyncCache.chrome_apply_brushes);
        READ_INIT_CV_B("wm_chrome_world", g_Settings.chrome_apply_world, s_SyncCache.chrome_apply_world);
        READ_INIT_CV_I("wm_chrome_style", g_Settings.chrome_style, s_SyncCache.chrome_style);
        READ_INIT_CV_F("wm_chrome_reflectivity", g_Settings.chrome_reflectivity, s_SyncCache.chrome_reflectivity);
        READ_INIT_CV_F("wm_chrome_fresnel", g_Settings.chrome_fresnel, s_SyncCache.chrome_fresnel);
        if (g_Settings.chrome_style != 0)
        {
            float savedRefl = g_Settings.chrome_reflectivity;
            float savedFresnel = g_Settings.chrome_fresnel;
            WorldMod_ApplyChromePreset(g_Settings.chrome_style);
            g_Settings.chrome_reflectivity = savedRefl;
            g_Settings.chrome_fresnel = savedFresnel;
            s_SyncCache.chrome_reflectivity = savedRefl;
            s_SyncCache.chrome_fresnel = savedFresnel;
        }

        READ_INIT_CV_I("wm_render_scale", g_Settings.render_scale, s_SyncCache.render_scale);
        READ_INIT_CV_I("wm_3k_autoscale", g_Settings.auto_3k_scale, s_SyncCache.auto_3k_scale);
        READ_INIT_CV_B("wm_fast_sharpen", g_Settings.fast_sharpen, s_SyncCache.fast_sharpen);
        READ_INIT_CV_B("wm_sky_exclude_grading", g_Settings.sky_exclude_grading, s_SyncCache.sky_exclude_grading);
        READ_INIT_CV_B("wm_custom_sky_enable", g_Settings.custom_sky_enable, s_SyncCache.custom_sky_enable);
        {
            cvar_t* cv = GetCachedCVarPtr("wm_custom_sky_path");
            if (cv && cv->string)
            {
                strncpy(g_Settings.custom_sky_path, cv->string, sizeof(g_Settings.custom_sky_path) - 1);
                g_Settings.custom_sky_path[sizeof(g_Settings.custom_sky_path) - 1] = '\0';
            }
            strncpy(s_SyncCache.custom_sky_path, g_Settings.custom_sky_path, sizeof(s_SyncCache.custom_sky_path) - 1);
            s_SyncCache.custom_sky_path[sizeof(s_SyncCache.custom_sky_path) - 1] = '\0';
        }
        READ_INIT_CV_I("wm_custom_sky_mode", g_Settings.custom_sky_mode, s_SyncCache.custom_sky_mode);
        READ_INIT_CV_F("wm_custom_sky_brightness", g_Settings.custom_sky_brightness, s_SyncCache.custom_sky_brightness);
        READ_INIT_CV_F("wm_custom_sky_rotation_speed", g_Settings.custom_sky_rotation_speed, s_SyncCache.custom_sky_rotation_speed);
        READ_INIT_CV_F("wm_custom_sky_horizon", g_Settings.custom_sky_horizon, s_SyncCache.custom_sky_horizon);
        READ_INIT_CV_F("wm_custom_sky_anim_speed", g_Settings.custom_sky_anim_speed, s_SyncCache.custom_sky_anim_speed);

        READ_INIT_CV_B("wm_fog", g_Settings.fog_enable, s_SyncCache.fog_enable);
        READ_INIT_CV_I("wm_fog_preset", g_Settings.fog_preset, s_SyncCache.fog_preset);
        READ_INIT_CV_F("wm_fog_density", g_Settings.fog_density, s_SyncCache.fog_density);
        READ_INIT_CV_F("wm_fog_start", g_Settings.fog_start, s_SyncCache.fog_start);
        READ_INIT_CV_F("wm_fog_end", g_Settings.fog_end, s_SyncCache.fog_end);
        READ_INIT_CV_F("wm_fog_color_r", g_Settings.fog_color[0], s_SyncCache.fog_color[0]);
        READ_INIT_CV_F("wm_fog_color_g", g_Settings.fog_color[1], s_SyncCache.fog_color[1]);
        READ_INIT_CV_F("wm_fog_color_b", g_Settings.fog_color[2], s_SyncCache.fog_color[2]);
        READ_INIT_CV_I("wm_fog_curve", g_Settings.fog_curve, s_SyncCache.fog_curve);
        READ_INIT_CV_B("wm_fog_exclude_world", g_Settings.fog_exclude_world, s_SyncCache.fog_exclude_world);
        READ_INIT_CV_B("wm_fog_exclude_sky", g_Settings.fog_exclude_sky, s_SyncCache.fog_exclude_sky);
        READ_INIT_CV_B("wm_fog_height_enable", g_Settings.fog_height_enable, s_SyncCache.fog_height_enable);
        READ_INIT_CV_F("wm_fog_height_start", g_Settings.fog_height_start, s_SyncCache.fog_height_start);
        READ_INIT_CV_F("wm_fog_height_end", g_Settings.fog_height_end, s_SyncCache.fog_height_end);

        READ_INIT_CV_B("wm_part_enable", g_Settings.particle_enable, s_SyncCache.particle_enable);
        READ_INIT_CV_I("wm_part_preset", g_Settings.particle_preset, s_SyncCache.particle_preset);
        READ_INIT_CV_I("wm_part_shape", g_Settings.particle_shape, s_SyncCache.particle_shape);
        READ_INIT_CV_I("wm_part_count", g_Settings.particle_count, s_SyncCache.particle_count);
        READ_INIT_CV_F("wm_part_size", g_Settings.particle_size, s_SyncCache.particle_size);
        READ_INIT_CV_F("wm_part_speed", g_Settings.particle_speed, s_SyncCache.particle_speed);
        READ_INIT_CV_F("wm_part_wind_x", g_Settings.particle_wind[0], s_SyncCache.particle_wind[0]);
        READ_INIT_CV_F("wm_part_wind_y", g_Settings.particle_wind[1], s_SyncCache.particle_wind[1]);
        READ_INIT_CV_F("wm_part_wind_z", g_Settings.particle_wind[2], s_SyncCache.particle_wind[2]);
        READ_INIT_CV_F("wm_part_turbulence", g_Settings.particle_turbulence, s_SyncCache.particle_turbulence);
        READ_INIT_CV_F("wm_part_color_r", g_Settings.particle_color[0], s_SyncCache.particle_color[0]);
        READ_INIT_CV_F("wm_part_color_g", g_Settings.particle_color[1], s_SyncCache.particle_color[1]);
        READ_INIT_CV_F("wm_part_color_b", g_Settings.particle_color[2], s_SyncCache.particle_color[2]);
        READ_INIT_CV_F("wm_part_color_a", g_Settings.particle_color[3], s_SyncCache.particle_color[3]);
        READ_INIT_CV_F("wm_part_glow", g_Settings.particle_glow, s_SyncCache.particle_glow);
        {
            cvar_t* cv = GetCachedCVarPtr("wm_part_custom_path");
            if (cv && cv->string)
            {
                const char* effectivePath = (strcmp(cv->string, "0") == 0) ? "" : cv->string;
                strncpy(g_Settings.particle_custom_path, effectivePath, sizeof(g_Settings.particle_custom_path) - 1);
                g_Settings.particle_custom_path[sizeof(g_Settings.particle_custom_path) - 1] = '\0';
            }
            strncpy(s_SyncCache.particle_custom_path, g_Settings.particle_custom_path, sizeof(s_SyncCache.particle_custom_path) - 1);
            s_SyncCache.particle_custom_path[sizeof(s_SyncCache.particle_custom_path) - 1] = '\0';
        }

        READ_INIT_CV_B("wm_viewmodel_exclude", g_Settings.viewmodel_exclude, s_SyncCache.viewmodel_exclude);
        READ_INIT_CV_B("wm_water", g_Settings.water, s_SyncCache.water);
        READ_INIT_CV_F("wm_water_wave_scale", g_Settings.water_wave_scale, s_SyncCache.water_wave_scale);
        READ_INIT_CV_F("wm_water_clarity", g_Settings.water_clarity, s_SyncCache.water_clarity);
        READ_INIT_CV_F("wm_water_refract", g_Settings.water_refract, s_SyncCache.water_refract);
        READ_INIT_CV_F("wm_water_foam", g_Settings.water_foam, s_SyncCache.water_foam);
        READ_INIT_CV_B("wm_gtao", g_Settings.gtao, s_SyncCache.gtao);
        READ_INIT_CV_F("wm_gtao_intensity", g_Settings.gtao_intensity, s_SyncCache.gtao_intensity);
        READ_INIT_CV_F("wm_gtao_radius", g_Settings.gtao_radius, s_SyncCache.gtao_radius);
        READ_INIT_CV_B("wm_bloom", g_Settings.bloom, s_SyncCache.bloom);
        READ_INIT_CV_F("wm_bloom_intensity", g_Settings.bloom_intensity, s_SyncCache.bloom_intensity);
        READ_INIT_CV_F("wm_bloom_threshold", g_Settings.bloom_threshold, s_SyncCache.bloom_threshold);
        READ_INIT_CV_F("wm_bloom_spread", g_Settings.bloom_spread, s_SyncCache.bloom_spread);
        READ_INIT_CV_B("wm_godrays", g_Settings.godrays, s_SyncCache.godrays);
        READ_INIT_CV_F("wm_godrays_intensity", g_Settings.godrays_intensity, s_SyncCache.godrays_intensity);
        READ_INIT_CV_F("wm_godrays_decay", g_Settings.godrays_decay, s_SyncCache.godrays_decay);
        READ_INIT_CV_B("wm_puddles", g_Settings.puddles, s_SyncCache.puddles);
        READ_INIT_CV_F("wm_puddle_coverage", g_Settings.puddle_coverage, s_SyncCache.puddle_coverage);
        READ_INIT_CV_F("wm_puddle_reflect", g_Settings.puddle_reflect, s_SyncCache.puddle_reflect);
        READ_INIT_CV_F("wm_puddle_rain", g_Settings.puddle_rain, s_SyncCache.puddle_rain);
        READ_INIT_CV_B("wm_proc_sky", g_Settings.proc_sky, s_SyncCache.proc_sky);
        READ_INIT_CV_F("wm_sky_cloud_cov", g_Settings.sky_cloud_cov, s_SyncCache.sky_cloud_cov);
        READ_INIT_CV_F("wm_sky_cloud_speed", g_Settings.sky_cloud_speed, s_SyncCache.sky_cloud_speed);
        READ_INIT_CV_F("wm_sky_sun_elev", g_Settings.sky_sun_elev, s_SyncCache.sky_sun_elev);
        READ_INIT_CV_F("wm_sky_sun_azim", g_Settings.sky_sun_azim, s_SyncCache.sky_sun_azim);
        READ_INIT_CV_B("wm_skin_light", g_Settings.skin_light, s_SyncCache.skin_light);
        READ_INIT_CV_B("wm_skin_light_players", g_Settings.skin_light_players, s_SyncCache.skin_light_players);
        READ_INIT_CV_F("wm_skin_rim_intensity", g_Settings.skin_rim_intensity, s_SyncCache.skin_rim_intensity);
        READ_INIT_CV_F("wm_skin_spec_intensity", g_Settings.skin_spec_intensity, s_SyncCache.skin_spec_intensity);

        READ_INIT_CV_B("ch_mb_enable", g_Settings.motion_blur_enable, s_SyncCache.motion_blur_enable);
        READ_INIT_CV_F("ch_mb_strength", g_Settings.motion_blur_strength, s_SyncCache.motion_blur_strength);
        READ_INIT_CV_F("ch_mb_center_focus", g_Settings.motion_blur_center_focus, s_SyncCache.motion_blur_center_focus);
        READ_INIT_CV_F("ch_mb_deadzone", g_Settings.motion_blur_deadzone, s_SyncCache.motion_blur_deadzone);
        READ_INIT_CV_I("ch_mb_samples", g_Settings.motion_blur_samples, s_SyncCache.motion_blur_samples);
        READ_INIT_CV_B("ch_mb_half_res", g_Settings.motion_blur_half_res, s_SyncCache.motion_blur_half_res);
        READ_INIT_CV_B("ch_mb_keep_weapon", g_Settings.motion_blur_keep_weapon, s_SyncCache.motion_blur_keep_weapon);
        READ_INIT_CV_B("ch_mb_movement", g_Settings.motion_blur_movement, s_SyncCache.motion_blur_movement);

        READ_INIT_CV_I("wm_weather_mode", g_Settings.weather_mode, s_SyncCache.weather_mode);
        READ_INIT_CV_F("wm_weather_intensity", g_Settings.weather_intensity, s_SyncCache.weather_intensity);
        READ_INIT_CV_F("wm_weather_wind", g_Settings.weather_wind, s_SyncCache.weather_wind);
        READ_INIT_CV_F("wm_weather_wind_dir", g_Settings.weather_wind_dir, s_SyncCache.weather_wind_dir);
        READ_INIT_CV_F("wm_weather_size", g_Settings.weather_size, s_SyncCache.weather_size);
        READ_INIT_CV_B("wm_weather_roof_clip", g_Settings.weather_roof_clip, s_SyncCache.weather_roof_clip);
        READ_INIT_CV_B("wm_weather_lens_drops", g_Settings.weather_lens_drops, s_SyncCache.weather_lens_drops);
        READ_INIT_CV_F("wm_weather_lens_strength", g_Settings.weather_lens_strength, s_SyncCache.weather_lens_strength);
        READ_INIT_CV_B("wm_weather_lightning", g_Settings.weather_lightning, s_SyncCache.weather_lightning);
        READ_INIT_CV_F("wm_weather_lightning_freq", g_Settings.weather_lightning_freq, s_SyncCache.weather_lightning_freq);
        READ_INIT_CV_B("wm_weather_snow_cover", g_Settings.weather_snow_cover, s_SyncCache.weather_snow_cover);
        READ_INIT_CV_F("wm_weather_snow_amount", g_Settings.weather_snow_amount, s_SyncCache.weather_snow_amount);
        READ_INIT_CV_F("wm_weather_atmosphere", g_Settings.weather_atmosphere, s_SyncCache.weather_atmosphere);
        READ_INIT_CV_B("wm_weather_sound", g_Settings.weather_sound, s_SyncCache.weather_sound);
        READ_INIT_CV_F("wm_weather_sound_vol", g_Settings.weather_sound_vol, s_SyncCache.weather_sound_vol);
        READ_INIT_CV_B("wm_weather_sound_muffle", g_Settings.weather_sound_muffle, s_SyncCache.weather_sound_muffle);
        READ_INIT_CV_B("wm_weather_dynamic", g_Settings.weather_dynamic, s_SyncCache.weather_dynamic);
        READ_INIT_CV_F("wm_weather_dyn_speed", g_Settings.weather_dyn_speed, s_SyncCache.weather_dyn_speed);
        READ_INIT_CV_F("wm_weather_dyn_b0", g_Settings.weather_dyn_b[0], s_SyncCache.weather_dyn_b[0]);
        READ_INIT_CV_F("wm_weather_dyn_b1", g_Settings.weather_dyn_b[1], s_SyncCache.weather_dyn_b[1]);
        READ_INIT_CV_F("wm_weather_dyn_b2", g_Settings.weather_dyn_b[2], s_SyncCache.weather_dyn_b[2]);
        READ_INIT_CV_F("wm_weather_dyn_b3", g_Settings.weather_dyn_b[3], s_SyncCache.weather_dyn_b[3]);
        READ_INIT_CV_F("wm_weather_dyn_b4", g_Settings.weather_dyn_b[4], s_SyncCache.weather_dyn_b[4]);

        #undef READ_INIT_CV_B
        #undef READ_INIT_CV_F
        #undef READ_INIT_CV_I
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
    SyncCVarBool("wm_chrome_viewmodel", &g_Settings.chrome_apply_viewmodel, &s_SyncCache.chrome_apply_viewmodel);
    SyncCVarBool("wm_chrome_players", &g_Settings.chrome_apply_players, &s_SyncCache.chrome_apply_players);
    SyncCVarBool("wm_chrome_weapons", &g_Settings.chrome_apply_weapons, &s_SyncCache.chrome_apply_weapons);
    SyncCVarBool("wm_chrome_props", &g_Settings.chrome_apply_props, &s_SyncCache.chrome_apply_props);
    SyncCVarBool("wm_chrome_brushes", &g_Settings.chrome_apply_brushes, &s_SyncCache.chrome_apply_brushes);
    SyncCVarBool("wm_chrome_world", &g_Settings.chrome_apply_world, &s_SyncCache.chrome_apply_world);
    int oldChromeStyle = s_SyncCache.chrome_style;
    SyncCVarInt("wm_chrome_style", &g_Settings.chrome_style, &s_SyncCache.chrome_style);
    if (g_Settings.chrome_style != oldChromeStyle)
    {
        WorldMod_ApplyChromePreset(g_Settings.chrome_style);
        s_SyncCache.chrome_reflectivity = g_Settings.chrome_reflectivity;
        s_SyncCache.chrome_fresnel = g_Settings.chrome_fresnel;
        if (gEngfuncs.Cvar_SetValue)
        {
            gEngfuncs.Cvar_SetValue("wm_chrome_reflectivity", g_Settings.chrome_reflectivity);
            gEngfuncs.Cvar_SetValue("wm_chrome_fresnel", g_Settings.chrome_fresnel);
        }
    }
    SyncCVarFloat("wm_chrome_reflectivity", &g_Settings.chrome_reflectivity, &s_SyncCache.chrome_reflectivity);
    SyncCVarFloat("wm_chrome_fresnel", &g_Settings.chrome_fresnel, &s_SyncCache.chrome_fresnel);

    SyncCVarInt("wm_render_scale", &g_Settings.render_scale, &s_SyncCache.render_scale);
    SyncCVarInt("wm_3k_autoscale", &g_Settings.auto_3k_scale, &s_SyncCache.auto_3k_scale);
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

    SyncCVarBool("wm_viewmodel_exclude", &g_Settings.viewmodel_exclude, &s_SyncCache.viewmodel_exclude);

    SyncCVarBool("wm_water", &g_Settings.water, &s_SyncCache.water);
    SyncCVarFloat("wm_water_wave_scale", &g_Settings.water_wave_scale, &s_SyncCache.water_wave_scale);
    SyncCVarFloat("wm_water_clarity", &g_Settings.water_clarity, &s_SyncCache.water_clarity);
    SyncCVarFloat("wm_water_refract", &g_Settings.water_refract, &s_SyncCache.water_refract);
    SyncCVarFloat("wm_water_foam", &g_Settings.water_foam, &s_SyncCache.water_foam);

    SyncCVarBool("wm_gtao", &g_Settings.gtao, &s_SyncCache.gtao);
    SyncCVarFloat("wm_gtao_intensity", &g_Settings.gtao_intensity, &s_SyncCache.gtao_intensity);
    SyncCVarFloat("wm_gtao_radius", &g_Settings.gtao_radius, &s_SyncCache.gtao_radius);

    SyncCVarBool("wm_bloom", &g_Settings.bloom, &s_SyncCache.bloom);
    SyncCVarFloat("wm_bloom_intensity", &g_Settings.bloom_intensity, &s_SyncCache.bloom_intensity);
    SyncCVarFloat("wm_bloom_threshold", &g_Settings.bloom_threshold, &s_SyncCache.bloom_threshold);
    SyncCVarFloat("wm_bloom_spread", &g_Settings.bloom_spread, &s_SyncCache.bloom_spread);

    SyncCVarBool("wm_godrays", &g_Settings.godrays, &s_SyncCache.godrays);
    SyncCVarFloat("wm_godrays_intensity", &g_Settings.godrays_intensity, &s_SyncCache.godrays_intensity);
    SyncCVarFloat("wm_godrays_decay", &g_Settings.godrays_decay, &s_SyncCache.godrays_decay);

    SyncCVarBool("wm_puddles", &g_Settings.puddles, &s_SyncCache.puddles);
    SyncCVarFloat("wm_puddle_coverage", &g_Settings.puddle_coverage, &s_SyncCache.puddle_coverage);
    SyncCVarFloat("wm_puddle_reflect", &g_Settings.puddle_reflect, &s_SyncCache.puddle_reflect);
    SyncCVarFloat("wm_puddle_rain", &g_Settings.puddle_rain, &s_SyncCache.puddle_rain);

    SyncCVarBool("wm_proc_sky", &g_Settings.proc_sky, &s_SyncCache.proc_sky);
    SyncCVarFloat("wm_sky_cloud_cov", &g_Settings.sky_cloud_cov, &s_SyncCache.sky_cloud_cov);
    SyncCVarFloat("wm_sky_cloud_speed", &g_Settings.sky_cloud_speed, &s_SyncCache.sky_cloud_speed);
    SyncCVarFloat("wm_sky_sun_elev", &g_Settings.sky_sun_elev, &s_SyncCache.sky_sun_elev);
    SyncCVarFloat("wm_sky_sun_azim", &g_Settings.sky_sun_azim, &s_SyncCache.sky_sun_azim);

    SyncCVarBool("wm_skin_light", &g_Settings.skin_light, &s_SyncCache.skin_light);
    SyncCVarBool("wm_skin_light_players", &g_Settings.skin_light_players, &s_SyncCache.skin_light_players);
    SyncCVarFloat("wm_skin_rim_intensity", &g_Settings.skin_rim_intensity, &s_SyncCache.skin_rim_intensity);
    SyncCVarFloat("wm_skin_spec_intensity", &g_Settings.skin_spec_intensity, &s_SyncCache.skin_spec_intensity);

    SyncCVarBool("ch_mb_enable", &g_Settings.motion_blur_enable, &s_SyncCache.motion_blur_enable);
    SyncCVarFloat("ch_mb_strength", &g_Settings.motion_blur_strength, &s_SyncCache.motion_blur_strength);
    SyncCVarFloat("ch_mb_center_focus", &g_Settings.motion_blur_center_focus, &s_SyncCache.motion_blur_center_focus);
    SyncCVarFloat("ch_mb_deadzone", &g_Settings.motion_blur_deadzone, &s_SyncCache.motion_blur_deadzone);
    SyncCVarInt("ch_mb_samples", &g_Settings.motion_blur_samples, &s_SyncCache.motion_blur_samples);
    SyncCVarBool("ch_mb_half_res", &g_Settings.motion_blur_half_res, &s_SyncCache.motion_blur_half_res);
    SyncCVarBool("ch_mb_keep_weapon", &g_Settings.motion_blur_keep_weapon, &s_SyncCache.motion_blur_keep_weapon);
    SyncCVarBool("ch_mb_movement", &g_Settings.motion_blur_movement, &s_SyncCache.motion_blur_movement);

    // GPU Atmospheric Weather synchronization
    SyncCVarInt("wm_weather_mode", &g_Settings.weather_mode, &s_SyncCache.weather_mode);
    SyncCVarFloat("wm_weather_intensity", &g_Settings.weather_intensity, &s_SyncCache.weather_intensity);
    SyncCVarFloat("wm_weather_wind", &g_Settings.weather_wind, &s_SyncCache.weather_wind);
    SyncCVarFloat("wm_weather_wind_dir", &g_Settings.weather_wind_dir, &s_SyncCache.weather_wind_dir);
    SyncCVarFloat("wm_weather_size", &g_Settings.weather_size, &s_SyncCache.weather_size);
    SyncCVarBool("wm_weather_roof_clip", &g_Settings.weather_roof_clip, &s_SyncCache.weather_roof_clip);
    SyncCVarBool("wm_weather_lens_drops", &g_Settings.weather_lens_drops, &s_SyncCache.weather_lens_drops);
    SyncCVarFloat("wm_weather_lens_strength", &g_Settings.weather_lens_strength, &s_SyncCache.weather_lens_strength);
    SyncCVarBool("wm_weather_lightning", &g_Settings.weather_lightning, &s_SyncCache.weather_lightning);
    SyncCVarFloat("wm_weather_lightning_freq", &g_Settings.weather_lightning_freq, &s_SyncCache.weather_lightning_freq);
    SyncCVarBool("wm_weather_snow_cover", &g_Settings.weather_snow_cover, &s_SyncCache.weather_snow_cover);
    SyncCVarFloat("wm_weather_snow_amount", &g_Settings.weather_snow_amount, &s_SyncCache.weather_snow_amount);
    SyncCVarFloat("wm_weather_atmosphere", &g_Settings.weather_atmosphere, &s_SyncCache.weather_atmosphere);
    SyncCVarBool("wm_weather_sound", &g_Settings.weather_sound, &s_SyncCache.weather_sound);
    SyncCVarFloat("wm_weather_sound_vol", &g_Settings.weather_sound_vol, &s_SyncCache.weather_sound_vol);
    SyncCVarBool("wm_weather_sound_muffle", &g_Settings.weather_sound_muffle, &s_SyncCache.weather_sound_muffle);
    SyncCVarBool("wm_weather_dynamic", &g_Settings.weather_dynamic, &s_SyncCache.weather_dynamic);
    SyncCVarFloat("wm_weather_dyn_speed", &g_Settings.weather_dyn_speed, &s_SyncCache.weather_dyn_speed);
    SyncCVarFloat("wm_weather_dyn_b0", &g_Settings.weather_dyn_b[0], &s_SyncCache.weather_dyn_b[0]);
    SyncCVarFloat("wm_weather_dyn_b1", &g_Settings.weather_dyn_b[1], &s_SyncCache.weather_dyn_b[1]);
    SyncCVarFloat("wm_weather_dyn_b2", &g_Settings.weather_dyn_b[2], &s_SyncCache.weather_dyn_b[2]);
    SyncCVarFloat("wm_weather_dyn_b3", &g_Settings.weather_dyn_b[3], &s_SyncCache.weather_dyn_b[3]);
    SyncCVarFloat("wm_weather_dyn_b4", &g_Settings.weather_dyn_b[4], &s_SyncCache.weather_dyn_b[4]);
}

void WorldShader_UpdateLastStand(const struct ref_params_s* pparams)
{
    if (!gEngfuncs.pfnGetCvarPointer)
    {
        s_flLastStandIntensity = 0.0f;
        return;
    }

    cvar_t* cvEnable = GetCachedCVarPtr("wm_last_stand");
    cvar_t* cvHp = GetCachedCVarPtr("wm_last_stand_hp");
    cvar_t* cvStrength = GetCachedCVarPtr("wm_last_stand_strength");

    bool enabled = (cvEnable && cvEnable->value > 0.5f);
    float threshold = (cvHp ? cvHp->value : 30.0f);
    if (threshold < 1.0f) threshold = 30.0f;
    if (threshold > 99.0f) threshold = 99.0f;

    float strength = (cvStrength ? cvStrength->value : 0.62f);
    if (strength < 0.0f) strength = 0.0f;
    if (strength > 1.0f) strength = 1.0f;

    float target = 0.0f;
    if (enabled && pparams && pparams->health > 0 && pparams->spectator == 0 && pparams->intermission == 0)
    {
        if ((float)pparams->health < threshold)
        {
            target = strength;
        }
    }

    float dt = (pparams && pparams->frametime > 0.0001f && pparams->frametime < 0.25f) ? pparams->frametime : 0.016f;
    float lerpSpeed = (target > s_flLastStandIntensity) ? 8.0f : 6.0f;
    float alpha = 1.0f - expf(-dt * lerpSpeed);
    s_flLastStandIntensity += (target - s_flLastStandIntensity) * alpha;
    if (target == 0.0f && s_flLastStandIntensity < 0.001f)
        s_flLastStandIntensity = 0.0f;
    if (s_flLastStandIntensity > 1.0f)
        s_flLastStandIntensity = 1.0f;
}

static void ComputeTargetSceneSize(int nativeW, int nativeH, int* outW, int* outH)
{
    int targetW = nativeW;
    int targetH = nativeH;

    if (g_Settings.render_scale == SCALE_BALANCED_1080P)
    {
        if (nativeH > 1080)
        {
            targetH = 1080;
            targetW = (int)((float)nativeW * 1080.0f / (float)nativeH + 0.5f) & ~1;
        }
    }
    else if (g_Settings.render_scale == SCALE_PERFORMANCE_HALF)
    {
        targetW = (nativeW / 2) & ~1;
        targetH = (nativeH / 2) & ~1;
    }
    else if (g_Settings.render_scale == SCALE_ULTRA_720P)
    {
        if (nativeH > 720)
        {
            targetH = 720;
            targetW = (int)((float)nativeW * 720.0f / (float)nativeH + 0.5f) & ~1;
        }
    }
    else if (g_Settings.auto_3k_scale == 2 && (nativeW >= 2560 || nativeH >= 1600))
    {
        // Full 3D Scene + Buffers Auto-Downscale: target ~1080p/70% tier preserving exact aspect ratio (even-aligned)
        float sx = 1920.0f / (float)nativeW;
        float sy = 1200.0f / (float)nativeH;
        float scale = (sx < sy) ? sx : sy;
        if (scale > 0.75f) scale = 0.75f;
        if (scale < 1.0f)
        {
            targetW = (int)((float)nativeW * scale + 0.5f) & ~1;
            targetH = (int)((float)nativeH * scale + 0.5f) & ~1;
        }
    }

    if (targetW < 128) targetW = 128;
    if (targetH < 128) targetH = 128;

    *outW = targetW;
    *outH = targetH;
}

void WorldShader_BeginScene(int screenW, int screenH, struct ref_params_s* pparams)
{
    g_uRenderFrameIndex++;
    g_bSkyDrawnThisFrame = false;
    g_iNativeScreenW = screenW;
    g_iNativeScreenH = screenH;

    if (g_bSceneFBOActive)
    {
        WorldShader_ExecutePostProcess(screenW, screenH);
    }

    WorldShader_SyncSettingsFromCVars();

    g_bCameraMatrixCaptured = false;
    g_bHasAnalyticalView = false;

    bool postProcessActive = false;
    bool particleActive = false;
    bool mbActive = false;
    bool lastStandActive = false;
    if (!IsScenePipelineActive(&postProcessActive, &particleActive, &mbActive, &lastStandActive))
    {
        // Zero-overhead bypass: Studio-only skin_light / .mdl chrome needs no Scene FBO;
        // still precompute analytical camera matrix if Studio shaders might read it.
        if (pparams && g_Settings.master_enable && (g_Settings.skin_light || g_Settings.props_chrome_enable))
        {
            BuildAnalyticalInvViewProj(pparams, screenW, screenH, g_matInvViewProj);
        }
        return;
    }

    if (g_Settings.backend_mode == BACKEND_HARDWARE_RAMP && !mbActive && !lastStandActive && !WorldHeadshot_IsScreenImpactActive())
        return;

    if (pparams && g_Settings.master_enable && (g_Settings.skin_light || g_Settings.props_chrome_enable))
    {
        BuildAnalyticalInvViewProj(pparams, screenW, screenH, g_matInvViewProj);
    }

    if (!WorldShader_Init())
        return;

    CaptureEngineFramebuffers();

    int targetW = screenW;
    int targetH = screenH;
    ComputeTargetSceneSize(screenW, screenH, &targetW, &targetH);
    bool wantHDR = (g_Settings.master_enable && g_Settings.bloom);

    if (!CreateSceneFBO(targetW, targetH, wantHDR))
    {
        g_bHasPrevFBOState = false;
        return;
    }

    if (!g_bHasAnalyticalView && pparams)
    {
        bool anyLightingActive = g_Settings.master_enable && (g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable);
        bool anyGradingActive = g_Settings.master_enable && g_Settings.grading_enable;
        bool gridActive = g_Settings.master_enable && g_Settings.neon_grid_enable;
        bool fogActive = g_Settings.master_enable && g_Settings.fog_enable;
        bool waterActive = g_Settings.master_enable && g_Settings.water;
        bool gtaoActive = g_Settings.master_enable && g_Settings.gtao;
        bool bloomActive = g_Settings.master_enable && g_Settings.bloom;
        bool godraysActive = g_Settings.master_enable && g_Settings.godrays;
        bool puddlesActive = g_Settings.master_enable && g_Settings.puddles;
        bool procSkyActive = g_Settings.master_enable && g_Settings.proc_sky;
        bool weatherActive = g_Settings.master_enable && (g_Settings.weather_mode > WEATHER_OFF || g_Settings.weather_dynamic);
        bool worldChromeActive = g_Settings.master_enable && g_Settings.props_chrome_enable &&
                                 (g_Settings.chrome_apply_brushes || g_Settings.chrome_apply_world);
        if (gridActive || fogActive || g_Settings.custom_sky_enable ||
            (g_Settings.sky_exclude_grading && (anyLightingActive || anyGradingActive || fogActive)) ||
            waterActive || gtaoActive || bloomActive || godraysActive || puddlesActive || procSkyActive ||
            worldChromeActive || particleActive || weatherActive)
        {
            BuildAnalyticalInvViewProj(pparams, screenW, screenH, g_matInvViewProj);
        }
    }

    // Bind Scene FBO for GoldSrc world rendering - direct GPU rasterization
    pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    g_bSceneFBOActive = true;
    WorldShader_SetViewportRaw(0, 0, targetW, targetH);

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
        WorldShader_SetViewportRaw(0, 0, targetW, targetH);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiSceneFBO);
        WorldShader_SetViewportRaw(0, 0, targetW, targetH);
    }
}

bool WorldShader_IsSceneActive(void)
{
    return g_bSceneFBOActive;
}

static void BindAndUploadPostProcessProgram(
    bool useGrid,
    GLuint sampleColorTex,
    GLuint currentSkyTex,
    int sceneW,
    int sceneH,
    float flTime,
    const float sunDir[3])
{
    DynamicWeatherState dynW;
    WorldWeather_GetDynamicState(&dynW);
    bool effSunsetEnable = false;
    float effSunsetWarmth = g_Settings.sunset_warmth;
    WorldWeather_GetEffectiveSunset(&effSunsetEnable, &effSunsetWarmth);
    float effCloudCov = dynW.active ? dynW.cloudCov : g_Settings.sky_cloud_cov;
    float effGodraysInt = dynW.active ? (g_Settings.godrays_intensity * dynW.godraysMult) : g_Settings.godrays_intensity;
    float effPuddleRain = dynW.active ? (g_Settings.puddle_rain * dynW.rainAmount) : g_Settings.puddle_rain;
    int effWeatherMode = (g_Settings.master_enable && !dynW.active) ? g_Settings.weather_mode : 0;
    float effStormMix = dynW.active ? dynW.stormMix : -1.0f;
    float effWetness = dynW.active ? dynW.wetness : -1.0f;
    float effCloudTime = dynW.active ? dynW.cloudTime : 0.0f;
    float effSunGold[3] = {
        g_Settings.sunset_golden[0],
        g_Settings.sunset_golden[1],
        g_Settings.sunset_golden[2]
    };
    float effSunDusk[3] = {
        g_Settings.sunset_dusk[0],
        g_Settings.sunset_dusk[1],
        g_Settings.sunset_dusk[2]
    };

    if (useGrid && g_uiGridPostProcessProgram)
    {
        pglUseProgram(g_uiGridPostProcessProgram);

        pglActiveTexture(GL_TEXTURE0); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sampleColorTex);
        pglUniform1i(u_loc_grid_screenTex, 0);
        pglActiveTexture(GL_TEXTURE1); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        pglUniform1i(u_loc_grid_depthTex, 1);
        pglActiveTexture(GL_TEXTURE2); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, currentSkyTex);
        pglUniform1i(u_loc_grid_skyTex, 2);
        pglActiveTexture(GL_TEXTURE3); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_uiSkyMaskTex);
        pglUniform1i(u_loc_grid_skyMaskTex, 3);
        pglActiveTexture(GL_TEXTURE4); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldPostFX_GetGTAOTex());
        pglUniform1i(u_loc_grid_gtaoTex, 4);
        pglActiveTexture(GL_TEXTURE5); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldPostFX_GetBloomTex());
        pglUniform1i(u_loc_grid_bloomTex, 5);
        pglActiveTexture(GL_TEXTURE6); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldPostFX_GetGodRaysTex());
        pglUniform1i(u_loc_grid_godRaysTex, 6);

        pglUniformMatrix4fv(u_loc_grid_invViewProj, 1, GL_FALSE, g_matInvViewProj);
        pglUniformMatrix4fv(u_loc_grid_viewProj, 1, GL_FALSE, g_matViewProj);
        pglUniform2f(u_loc_grid_screenSize, (float)sceneW, (float)sceneH);
        pglUniform1f(u_loc_grid_time, flTime);
        pglUniform3f(u_loc_grid_sunDir, sunDir[0], sunDir[1], sunDir[2]);
        pglUniform3f(u_loc_grid_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);

        pglUniform1i(u_loc_grid_gtaoEnable, WorldPostFX_IsGTAOActive() ? 1 : 0);
        pglUniform1f(u_loc_grid_gtaoIntensity, g_Settings.gtao_intensity);
        pglUniform1i(u_loc_grid_bloomEnable, WorldPostFX_IsBloomActive() ? 1 : 0);
        pglUniform1f(u_loc_grid_bloomIntensity, g_Settings.bloom_intensity);
        pglUniform1i(u_loc_grid_godraysEnable, WorldPostFX_IsGodRaysActive() ? 1 : 0);
        pglUniform1f(u_loc_grid_godraysIntensity, effGodraysInt);

        pglUniform1i(u_loc_grid_puddlesEnable, (g_Settings.master_enable && g_Settings.puddles) ? 1 : 0);
        pglUniform1f(u_loc_grid_puddleCoverage, g_Settings.puddle_coverage);
        pglUniform1f(u_loc_grid_puddleReflect, g_Settings.puddle_reflect);
        pglUniform1f(u_loc_grid_puddleRain, effPuddleRain);

        pglUniform1i(u_loc_grid_procSkyEnable, (g_Settings.master_enable && g_Settings.proc_sky) ? 1 : 0);
        if (u_loc_grid_hasSky >= 0) pglUniform1i(u_loc_grid_hasSky, g_bSkyDrawnThisFrame ? 1 : 0);
        pglUniform1f(u_loc_grid_skyCloudCov, effCloudCov);
        pglUniform1f(u_loc_grid_skyCloudSpeed, g_Settings.sky_cloud_speed);

        pglUniform1i(u_loc_grid_customSkyEnable, (g_Settings.master_enable && g_Settings.custom_sky_enable && currentSkyTex != 0) ? 1 : 0);
        pglUniform1i(u_loc_grid_skyExcludeGrading, (g_Settings.master_enable && g_Settings.sky_exclude_grading) ? 1 : 0);
        pglUniform1i(u_loc_grid_skyMode, (int)g_Settings.custom_sky_mode);
        pglUniform1f(u_loc_grid_skyYawOffset, s_flSkyRotationAngle);
        pglUniform1f(u_loc_grid_skyBrightness, g_Settings.custom_sky_brightness);
        pglUniform1f(u_loc_grid_skyHorizon, g_Settings.custom_sky_horizon);
        pglUniform1f(u_loc_grid_skyThreshold, 0.99920f);

        pglUniform1i(u_loc_grid_neonGridEnable, 1);
        pglUniform4f(u_loc_grid_neonColor, g_Settings.neon_grid_color[0], g_Settings.neon_grid_color[1], g_Settings.neon_grid_color[2], g_Settings.neon_grid_color[3]);
        pglUniform1f(u_loc_grid_gridSpacing, g_Settings.neon_grid_spacing);
        pglUniform1f(u_loc_grid_gridLineWidth, g_Settings.neon_grid_width);
        pglUniform1f(u_loc_grid_neonIntensity, g_Settings.neon_intensity);
        pglUniform1i(u_loc_grid_neonExcludeSky, g_Settings.neon_exclude_sky ? 1 : 0);

        pglUniform1i(u_loc_grid_nightEnable, (g_Settings.master_enable && g_Settings.night_enable) ? 1 : 0);
        pglUniform1f(u_loc_grid_nightDarkness, g_Settings.night_darkness);
        pglUniform3f(u_loc_grid_nightTint, g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
        pglUniform1f(u_loc_grid_nightGlowBoost, g_Settings.night_glow_boost);

        pglUniform1i(u_loc_grid_sunsetEnable, effSunsetEnable ? 1 : 0);
        pglUniform1f(u_loc_grid_sunsetWarmth, effSunsetWarmth);
        pglUniform3f(u_loc_grid_sunsetGolden, effSunGold[0], effSunGold[1], effSunGold[2]);
        pglUniform3f(u_loc_grid_sunsetDusk, effSunDusk[0], effSunDusk[1], effSunDusk[2]);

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
        if (u_loc_grid_lastStand >= 0) pglUniform1f(u_loc_grid_lastStand, s_flLastStandIntensity);
        if (u_loc_grid_hsImpact >= 0) { float hsV[4]; WorldHeadshot_GetScreenImpact(hsV); pglUniform4f(u_loc_grid_hsImpact, hsV[0], hsV[1], hsV[2], hsV[3]); }

        pglUniform1i(u_loc_grid_chromeEnable, (g_Settings.master_enable && g_Settings.props_chrome_enable) ? 1 : 0);
        pglUniform1i(u_loc_grid_chromeBrushesEnable, g_Settings.chrome_apply_brushes ? 1 : 0);
        pglUniform1i(u_loc_grid_chromeWorldEnable, g_Settings.chrome_apply_world ? 1 : 0);
        pglUniform1f(u_loc_grid_chromeIntensity, g_Settings.chrome_reflectivity);
        pglUniform1f(u_loc_grid_chromeFresnel, g_Settings.chrome_fresnel);
        pglUniform1i(u_loc_grid_chromeStyle, g_Settings.chrome_style);
        pglUniform3f(u_loc_grid_chromeTint, g_Settings.chrome_tint[0], g_Settings.chrome_tint[1], g_Settings.chrome_tint[2]);

        float wRoofOrig[2] = { 0.0f, 0.0f }, wRoofInv = 1.0f / 3072.0f;
        float wLightDir[3] = { 0.5f, 0.4f, 0.76f };
        WorldWeather_GetRoofMapBounds(wRoofOrig, &wRoofInv);
        WorldWeather_GetLightningDir(wLightDir);
        pglActiveTexture(GL_TEXTURE7); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldWeather_GetRoofMapTex());
        if (u_loc_grid_roofMapTex >= 0) pglUniform1i(u_loc_grid_roofMapTex, 7);
        if (u_loc_grid_weatherMode >= 0) pglUniform1i(u_loc_grid_weatherMode, effWeatherMode);
        if (u_loc_grid_weatherIntensity >= 0) pglUniform1f(u_loc_grid_weatherIntensity, g_Settings.weather_intensity);
        if (u_loc_grid_weatherCamExposure >= 0) pglUniform1f(u_loc_grid_weatherCamExposure, WorldWeather_GetCamExposure());
        if (u_loc_grid_weatherLightning >= 0) pglUniform1f(u_loc_grid_weatherLightning, WorldWeather_GetLightningFlash());
        if (u_loc_grid_weatherLightningDir >= 0) pglUniform3f(u_loc_grid_weatherLightningDir, wLightDir[0], wLightDir[1], wLightDir[2]);
        if (u_loc_grid_weatherLensDrops >= 0) pglUniform1i(u_loc_grid_weatherLensDrops, g_Settings.weather_lens_drops ? 1 : 0);
        if (u_loc_grid_weatherLensStrength >= 0) pglUniform1f(u_loc_grid_weatherLensStrength, g_Settings.weather_lens_strength);
        if (u_loc_grid_weatherSnowCover >= 0) pglUniform1i(u_loc_grid_weatherSnowCover, g_Settings.weather_snow_cover ? 1 : 0);
        if (u_loc_grid_weatherSnowAmount >= 0) pglUniform1f(u_loc_grid_weatherSnowAmount, g_Settings.weather_snow_amount);
        if (u_loc_grid_weatherAtmosphere >= 0) pglUniform1f(u_loc_grid_weatherAtmosphere, g_Settings.weather_atmosphere);
        if (u_loc_grid_roofOriginXY >= 0) pglUniform2f(u_loc_grid_roofOriginXY, wRoofOrig[0], wRoofOrig[1]);
        if (u_loc_grid_roofInvSize >= 0) pglUniform1f(u_loc_grid_roofInvSize, wRoofInv);
        if (u_loc_grid_weatherRoofClip >= 0) pglUniform1i(u_loc_grid_weatherRoofClip, g_Settings.weather_roof_clip ? 1 : 0);
        if (u_loc_grid_weatherStormMix >= 0) pglUniform1f(u_loc_grid_weatherStormMix, effStormMix);
        if (u_loc_grid_weatherWetness >= 0) pglUniform1f(u_loc_grid_weatherWetness, effWetness);
        if (u_loc_grid_weatherCloudTime >= 0) pglUniform1f(u_loc_grid_weatherCloudTime, effCloudTime);
    }
    else
    {
        pglUseProgram(g_uiFastPostProcessProgram);

        pglActiveTexture(GL_TEXTURE0); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sampleColorTex);
        pglUniform1i(u_loc_fast_screenTex, 0);
        pglUniform2f(u_loc_fast_screenSize, (float)sceneW, (float)sceneH);
        pglUniform1f(u_loc_fast_time, flTime);

        pglActiveTexture(GL_TEXTURE1); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_uiSceneDepthTex);
        pglUniform1i(u_loc_fast_depthTex, 1);
        pglActiveTexture(GL_TEXTURE2); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, currentSkyTex);
        pglUniform1i(u_loc_fast_skyTex, 2);
        pglActiveTexture(GL_TEXTURE3); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_uiSkyMaskTex);
        pglUniform1i(u_loc_fast_skyMaskTex, 3);
        pglActiveTexture(GL_TEXTURE4); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldPostFX_GetGTAOTex());
        pglUniform1i(u_loc_fast_gtaoTex, 4);
        pglActiveTexture(GL_TEXTURE5); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldPostFX_GetBloomTex());
        pglUniform1i(u_loc_fast_bloomTex, 5);
        pglActiveTexture(GL_TEXTURE6); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldPostFX_GetGodRaysTex());
        pglUniform1i(u_loc_fast_godRaysTex, 6);

        pglUniformMatrix4fv(u_loc_fast_invViewProj, 1, GL_FALSE, g_matInvViewProj);
        pglUniformMatrix4fv(u_loc_fast_viewProj, 1, GL_FALSE, g_matViewProj);
        pglUniform3f(u_loc_fast_camPos, g_vecCameraPos[0], g_vecCameraPos[1], g_vecCameraPos[2]);
        pglUniform3f(u_loc_fast_sunDir, sunDir[0], sunDir[1], sunDir[2]);

        pglUniform1i(u_loc_fast_gtaoEnable, WorldPostFX_IsGTAOActive() ? 1 : 0);
        pglUniform1f(u_loc_fast_gtaoIntensity, g_Settings.gtao_intensity);
        pglUniform1i(u_loc_fast_bloomEnable, WorldPostFX_IsBloomActive() ? 1 : 0);
        pglUniform1f(u_loc_fast_bloomIntensity, g_Settings.bloom_intensity);
        pglUniform1i(u_loc_fast_godraysEnable, WorldPostFX_IsGodRaysActive() ? 1 : 0);
        pglUniform1f(u_loc_fast_godraysIntensity, effGodraysInt);

        pglUniform1i(u_loc_fast_puddlesEnable, (g_Settings.master_enable && g_Settings.puddles) ? 1 : 0);
        pglUniform1f(u_loc_fast_puddleCoverage, g_Settings.puddle_coverage);
        pglUniform1f(u_loc_fast_puddleReflect, g_Settings.puddle_reflect);
        pglUniform1f(u_loc_fast_puddleRain, effPuddleRain);

        pglUniform1i(u_loc_fast_procSkyEnable, (g_Settings.master_enable && g_Settings.proc_sky) ? 1 : 0);
        if (u_loc_fast_hasSky >= 0) pglUniform1i(u_loc_fast_hasSky, g_bSkyDrawnThisFrame ? 1 : 0);
        pglUniform1f(u_loc_fast_skyCloudCov, effCloudCov);
        pglUniform1f(u_loc_fast_skyCloudSpeed, g_Settings.sky_cloud_speed);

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

        pglUniform1i(u_loc_fast_sunsetEnable, effSunsetEnable ? 1 : 0);
        pglUniform1f(u_loc_fast_sunsetWarmth, effSunsetWarmth);
        pglUniform3f(u_loc_fast_sunsetGolden, effSunGold[0], effSunGold[1], effSunGold[2]);
        pglUniform3f(u_loc_fast_sunsetDusk, effSunDusk[0], effSunDusk[1], effSunDusk[2]);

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
        if (u_loc_fast_lastStand >= 0) pglUniform1f(u_loc_fast_lastStand, s_flLastStandIntensity);
        if (u_loc_fast_hsImpact >= 0) { float hsV[4]; WorldHeadshot_GetScreenImpact(hsV); pglUniform4f(u_loc_fast_hsImpact, hsV[0], hsV[1], hsV[2], hsV[3]); }

        pglUniform1i(u_loc_fast_chromeEnable, (g_Settings.master_enable && g_Settings.props_chrome_enable) ? 1 : 0);
        pglUniform1i(u_loc_fast_chromeBrushesEnable, g_Settings.chrome_apply_brushes ? 1 : 0);
        pglUniform1i(u_loc_fast_chromeWorldEnable, g_Settings.chrome_apply_world ? 1 : 0);
        pglUniform1f(u_loc_fast_chromeIntensity, g_Settings.chrome_reflectivity);
        pglUniform1f(u_loc_fast_chromeFresnel, g_Settings.chrome_fresnel);
        pglUniform1i(u_loc_fast_chromeStyle, g_Settings.chrome_style);
        pglUniform3f(u_loc_fast_chromeTint, g_Settings.chrome_tint[0], g_Settings.chrome_tint[1], g_Settings.chrome_tint[2]);

        float wRoofOrig[2] = { 0.0f, 0.0f }, wRoofInv = 1.0f / 3072.0f;
        float wLightDir[3] = { 0.5f, 0.4f, 0.76f };
        WorldWeather_GetRoofMapBounds(wRoofOrig, &wRoofInv);
        WorldWeather_GetLightningDir(wLightDir);
        pglActiveTexture(GL_TEXTURE7); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, WorldWeather_GetRoofMapTex());
        if (u_loc_fast_roofMapTex >= 0) pglUniform1i(u_loc_fast_roofMapTex, 7);
        if (u_loc_fast_weatherMode >= 0) pglUniform1i(u_loc_fast_weatherMode, effWeatherMode);
        if (u_loc_fast_weatherIntensity >= 0) pglUniform1f(u_loc_fast_weatherIntensity, g_Settings.weather_intensity);
        if (u_loc_fast_weatherCamExposure >= 0) pglUniform1f(u_loc_fast_weatherCamExposure, WorldWeather_GetCamExposure());
        if (u_loc_fast_weatherLightning >= 0) pglUniform1f(u_loc_fast_weatherLightning, WorldWeather_GetLightningFlash());
        if (u_loc_fast_weatherLightningDir >= 0) pglUniform3f(u_loc_fast_weatherLightningDir, wLightDir[0], wLightDir[1], wLightDir[2]);
        if (u_loc_fast_weatherLensDrops >= 0) pglUniform1i(u_loc_fast_weatherLensDrops, g_Settings.weather_lens_drops ? 1 : 0);
        if (u_loc_fast_weatherLensStrength >= 0) pglUniform1f(u_loc_fast_weatherLensStrength, g_Settings.weather_lens_strength);
        if (u_loc_fast_weatherSnowCover >= 0) pglUniform1i(u_loc_fast_weatherSnowCover, g_Settings.weather_snow_cover ? 1 : 0);
        if (u_loc_fast_weatherSnowAmount >= 0) pglUniform1f(u_loc_fast_weatherSnowAmount, g_Settings.weather_snow_amount);
        if (u_loc_fast_weatherAtmosphere >= 0) pglUniform1f(u_loc_fast_weatherAtmosphere, g_Settings.weather_atmosphere);
        if (u_loc_fast_roofOriginXY >= 0) pglUniform2f(u_loc_fast_roofOriginXY, wRoofOrig[0], wRoofOrig[1]);
        if (u_loc_fast_roofInvSize >= 0) pglUniform1f(u_loc_fast_roofInvSize, wRoofInv);
        if (u_loc_fast_weatherRoofClip >= 0) pglUniform1i(u_loc_fast_weatherRoofClip, g_Settings.weather_roof_clip ? 1 : 0);
        if (u_loc_fast_weatherStormMix >= 0) pglUniform1f(u_loc_fast_weatherStormMix, effStormMix);
        if (u_loc_fast_weatherWetness >= 0) pglUniform1f(u_loc_fast_weatherWetness, effWetness);
        if (u_loc_fast_weatherCloudTime >= 0) pglUniform1f(u_loc_fast_weatherCloudTime, effCloudTime);
    }
}

void WorldShader_ExecutePostProcess(int screenW, int screenH, bool useSavedTarget)
{
    WorldShader_SyncSettingsFromCVars();

    bool postProcessActive = false;
    bool particleActive = false;
    bool mbActive = false;
    bool lastStandActive = false;
    bool pipelineActive = IsScenePipelineActive(&postProcessActive, &particleActive, &mbActive, &lastStandActive);

    if (!pipelineActive || !postProcessActive)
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

        // Mid-frame disable, Motion-Blur-only, or Particles-only: Scene was rendered to Scene FBO. Present cleanly to engine target FBO.
        PresentPassthroughTextureToTarget(g_uiSceneColorTex, screenW, screenH, useSavedTarget);

        if (mbActive)
            strncpy(g_szActiveBackend, "Zero-Copy Motion Blur [3K 100 FPS Locked]", sizeof(g_szActiveBackend) - 1);
        else if (particleActive)
            strncpy(g_szActiveBackend, "Atmospheric Particles Pass", sizeof(g_szActiveBackend) - 1);
        else if (!g_Settings.master_enable)
            strncpy(g_szActiveBackend, "Disabled (Master Switch Off)", sizeof(g_szActiveBackend) - 1);
        else
            strncpy(g_szActiveBackend, "Idle (All Effects Off)", sizeof(g_szActiveBackend) - 1);
        return;
    }

    // Hardware fast ramp if explicitly selected (bypassed temporarily while Last Stand shader cue is active)
    if (g_Settings.backend_mode == BACKEND_HARDWARE_RAMP && !lastStandActive)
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

    bool anyLightingActive = g_Settings.master_enable && (g_Settings.night_enable || g_Settings.sunset_enable || g_Settings.asphalt_enable);
    bool anyGradingActive = g_Settings.master_enable && g_Settings.grading_enable;
    bool gridActive = g_Settings.master_enable && g_Settings.neon_grid_enable;
    bool fogActive = g_Settings.master_enable && g_Settings.fog_enable;
    bool waterActive = g_Settings.master_enable && g_Settings.water;
    bool gtaoActive = g_Settings.master_enable && g_Settings.gtao;
    bool bloomActive = g_Settings.master_enable && g_Settings.bloom;
    bool godraysActive = g_Settings.master_enable && g_Settings.godrays;
    bool puddlesActive = g_Settings.master_enable && g_Settings.puddles;
    bool procSkyActive = g_Settings.master_enable && g_Settings.proc_sky;
    bool weatherActive = g_Settings.master_enable && (g_Settings.weather_mode > WEATHER_OFF || g_Settings.weather_dynamic);
    bool skyActive = g_Settings.master_enable && (g_Settings.custom_sky_enable || procSkyActive || godraysActive || weatherActive || (g_Settings.sky_exclude_grading && (anyLightingActive || anyGradingActive || fogActive)));
    bool worldChromeActive = g_Settings.master_enable && g_Settings.props_chrome_enable &&
                             (g_Settings.chrome_apply_brushes || g_Settings.chrome_apply_world);

    if ((gridActive || fogActive || g_Settings.custom_sky_enable ||
         (g_Settings.sky_exclude_grading && (anyLightingActive || anyGradingActive || fogActive)) ||
         particleActive || waterActive || gtaoActive || bloomActive || godraysActive ||
         puddlesActive || procSkyActive || worldChromeActive || weatherActive) && !g_bCameraMatrixCaptured)
    {
        WorldShader_CaptureCameraMatrices();
    }

    if (!g_bSceneFBOActive || g_uiSceneFBO == 0)
    {
        // First frame or transition: will be activated on next V_CalcRefdef
        return;
    }

    int sceneW = (g_iSceneW > 0) ? g_iSceneW : screenW;
    int sceneH = (g_iSceneH > 0) ? g_iSceneH : screenH;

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

    // Refresh multi-channel mask from depth & stencil (R=sky, G=brushes, B=viewmodel, A=water)
    if (skyActive || gridActive || fogActive || gtaoActive || godraysActive || puddlesActive || procSkyActive || worldChromeActive)
    {
        ResolveSkyMaskFromStencil(sceneW, sceneH);
    }

    float sunDir[3] = { 0.6f, 0.5f, 0.62f };
    WorldShader_GetSunDirection(sunDir);
    WorldPostFX_Execute(sceneW, sceneH, g_uiSceneColorTex, g_uiSceneDepthTex, g_uiSkyMaskTex,
                        g_matInvViewProj, g_matViewProj, g_vecCameraPos, sunDir);

    int targetW = sceneW;
    int targetH = sceneH;
    bool isDownscaling = (targetW < screenW || targetH < screenH);
    if (isDownscaling)
    {
        if (g_uiDownscaleFBO == 0)
        {
            pglGenFramebuffers(1, &g_uiDownscaleFBO);
        }
        WorldShader_RegisterInternalFBO(g_uiDownscaleFBO);
        if (g_uiDownscaleColorTex == 0)
        {
            glGenTextures(1, &g_uiDownscaleColorTex);
        }

        if (g_iDownscaleW != targetW || g_iDownscaleH != targetH || g_bDownscaleHDR != s_bSceneHDR)
        {
            glPushAttrib(GL_TEXTURE_BIT);
            glBindTexture(GL_TEXTURE_2D, g_uiDownscaleColorTex);
            GLenum downInternal = s_bSceneHDR ? GL_RGBA16F : GL_RGBA8;
            GLenum downType = s_bSceneHDR ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;
            glTexImage2D(GL_TEXTURE_2D, 0, downInternal, targetW, targetH, 0, GL_RGBA, downType, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPopAttrib();
            g_iDownscaleW = targetW;
            g_iDownscaleH = targetH;
            g_bDownscaleHDR = s_bSceneHDR;
        }

        // Render post-process shader at scene/downscaled resolution to save 55-85% fragment ALU/bandwidth
        pglBindFramebuffer(GL_FRAMEBUFFER, g_uiDownscaleFBO);
        pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiDownscaleColorTex, 0);
        if (pglCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
        {
            glDrawBuffer(GL_COLOR_ATTACHMENT0);

            glPushAttrib(GL_ALL_ATTRIB_BITS);
            WorldShader_SetViewportRaw(0, 0, targetW, targetH);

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

            bool useGridProgram = (gridActive && g_uiGridPostProcessProgram != 0);
            snprintf(g_szActiveBackend, sizeof(g_szActiveBackend),
                     useGridProgram ? "Scene FBO Scale + Tron Grid [%dx%d -> %dx%d]" : "Scene FBO Scale [%dx%d -> %dx%d]",
                     targetW, targetH, screenW, screenH);
            BindAndUploadPostProcessProgram(useGridProgram, g_uiSceneColorTex, currentSkyTex, targetW, targetH, flTime, sunDir);

            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            glBegin(GL_QUADS);
            glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
            glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
            glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
            glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
            glEnd();

            if (pglActiveTexture)
            {
                pglActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
                pglActiveTexture(GL_TEXTURE0);
            }
            glBindTexture(GL_TEXTURE_2D, 0);
            pglUseProgram(0);
            // Render post-sky 4-layer volumetric 3D Rain/Snow directly into g_uiDownscaleFBO (visible over skybox, clipped by depth/roof/viewmodel!)
            if (WorldWeather_IsActive())
            {
                WorldWeather_RenderOverlay(targetW, targetH, flTime, g_uiSceneDepthTex, g_uiSkyMaskTex);
            }
            glMatrixMode(GL_PROJECTION); glPopMatrix();
            glMatrixMode(GL_MODELVIEW); glPopMatrix();
            glPopAttrib();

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
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glDisable(GL_ALPHA_TEST);
            glDisable(GL_CULL_FACE);

            WorldShader_SetViewportRaw(0, 0, screenW, screenH);
            glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);
            glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

            if (WorldWeather_ShouldRenderLensDrops())
            {
                // Crisp post-sky refracted rain droplets on outer screen edges using FINAL graded g_uiDownscaleColorTex
                WorldWeather_RenderLensDrops(screenW, screenH, flTime, g_uiDownscaleColorTex);
            }
            else
            {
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
            }

            glMatrixMode(GL_PROJECTION); glPopMatrix();
            glMatrixMode(GL_MODELVIEW); glPopMatrix();
            glPopAttrib();
            // Explicitly restore full native viewport AFTER glPopAttrib so shrunk Scene FBO viewport never leaks
            WorldShader_SetViewportRaw(0, 0, screenW, screenH);
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            return;
        }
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

    WorldShader_SetViewportRaw(0, 0, screenW, screenH);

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

    bool useGridDirect = (gridActive && g_uiGridPostProcessProgram != 0);
    snprintf(g_szActiveBackend, sizeof(g_szActiveBackend),
             useGridDirect ? "Scene FBO Zero-Copy + Tron Grid [3K Native 100 FPS]" : "Scene FBO Zero-Copy [3K Native 100 FPS]");
    BindAndUploadPostProcessProgram(useGridDirect, sampleColorTex, currentSkyTex, sceneW, sceneH, flTime, sunDir);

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
        pglActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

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

    // Direct Native path: render post-sky 4-layer volumetric 3D Rain/Snow + subtle specular edge droplets
    if (WorldWeather_IsActive())
    {
        WorldWeather_RenderOverlay(screenW, screenH, flTime, g_uiSceneDepthTex, g_uiSkyMaskTex);
        if (WorldWeather_ShouldRenderLensDrops())
        {
            WorldWeather_RenderLensDrops(screenW, screenH, flTime, 0);
        }
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    // Fully restore all OpenGL states (depth test, depth mask, blend, alpha test, culling, viewport)
    glPopAttrib();
    WorldShader_SetViewportRaw(0, 0, screenW, screenH);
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

    bool bDrawBufInline = false;
    bool bReadBufInline = false;
    bool bViewportInline = false;

    HMODULE hOpengl = GetModuleHandleA("opengl32.dll");
    if (hOpengl)
    {
        void* pfnDrawBuf = (void*)GetProcAddress(hOpengl, "glDrawBuffer");
        void* pfnReadBuf = (void*)GetProcAddress(hOpengl, "glReadBuffer");
        void* pfnViewport = (void*)GetProcAddress(hOpengl, "glViewport");

        if (!g_pfnOrig_glDrawBuffer)
            g_pfnOrig_glDrawBuffer = (void (APIENTRY *)(GLenum))pfnDrawBuf;
        if (!g_pfnOrig_glReadBuffer)
            g_pfnOrig_glReadBuffer = (void (APIENTRY *)(GLenum))pfnReadBuf;
        if (!g_pfnOrig_glViewport)
            g_pfnOrig_glViewport = (void (APIENTRY *)(GLint, GLint, GLsizei, GLsizei))pfnViewport;

        // Inline hooks on opengl32.dll procs intercept BOTH qgl* pointers (via SDL_GL_GetProcAddress) and IAT callers
        if (pAPI && pAPI->InlineHook)
        {
            if (pfnDrawBuf && pAPI->InlineHook(pfnDrawBuf, (void*)Hook_glDrawBuffer, (void**)&g_pfnOrig_glDrawBuffer))
                bDrawBufInline = true;
            if (pfnReadBuf && pAPI->InlineHook(pfnReadBuf, (void*)Hook_glReadBuffer, (void**)&g_pfnOrig_glReadBuffer))
                bReadBufInline = true;
            if (pfnViewport && pAPI->InlineHook(pfnViewport, (void*)Hook_glViewport, (void**)&g_pfnOrig_glViewport))
                bViewportInline = true;
        }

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
        // Only install IAT hooks if opengl32.dll InlineHook did not attach (avoids overwriting InlineHook trampolines)
        if (!bDrawBufInline)
            pAPI->IATHook(hEngine, "opengl32.dll", "glDrawBuffer", (void*)Hook_glDrawBuffer, (void**)&g_pfnOrig_glDrawBuffer);
        if (!bReadBufInline)
            pAPI->IATHook(hEngine, "opengl32.dll", "glReadBuffer", (void*)Hook_glReadBuffer, (void**)&g_pfnOrig_glReadBuffer);
        if (!bViewportInline)
            pAPI->IATHook(hEngine, "opengl32.dll", "glViewport", (void*)Hook_glViewport, (void**)&g_pfnOrig_glViewport);

        // CRITICAL FIX: Hook SDL_GL_SwapWindow on hw.dll IAT to guarantee frame presentation on buffer swap
        pAPI->IATHook(hEngine, "SDL2.dll", "SDL_GL_SwapWindow", (void*)Hook_SDL_GL_SwapWindow, (void**)&g_pfnOrig_SDL_GL_SwapWindow);

        // Fallback IAT hooks for legacy engines (distinct pointers avoid overwriting InlineHook trampolines)
        pAPI->IATHook(hEngine, "gdi32.dll", "SwapBuffers", (void*)Hook_SwapBuffers_IAT, (void**)&g_pfnOrig_SwapBuffers_IAT);
        pAPI->IATHook(hEngine, "opengl32.dll", "wglSwapBuffers", (void*)Hook_wglSwapBuffers_IAT, (void**)&g_pfnOrig_wglSwapBuffers_IAT);

        // Install R_DrawSkyChain Inline Hook (HL25 hw.dll RVA 0x2513c0) for deterministic skybox stencil tagging & custom sky rendering.
        if (pAPI->InlineHook)
        {
            void* pfnSkyChain = NULL;
            void* pBase = (pAPI->GetEngineBase) ? pAPI->GetEngineBase() : (void*)hEngine;
            DWORD dwSize = (pAPI->GetEngineSize) ? pAPI->GetEngineSize() : 0;
            if (!dwSize && hEngine)
            {
                IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((BYTE*)hEngine + ((IMAGE_DOS_HEADER*)hEngine)->e_lfanew);
                dwSize = nt->OptionalHeader.SizeOfImage;
            }

            if (pBase && dwSize > 32)
            {
                static const BYTE kSkyChainPat[] = {
                    0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x10, 0x03, 0x00, 0x00,
                    0xA1, 0x00, 0x00, 0x00, 0x00,
                    0x33, 0xC5, 0x89, 0x45, 0xFC, 0x53, 0x8B, 0x5D, 0x08, 0xE8
                };
                static const char kSkyChainMask[] = "xxxxxxxxxx????xxxxxxxxxx";
                BYTE* base = (BYTE*)pBase;
                const DWORD patLen = (DWORD)sizeof(kSkyChainPat);
                for (DWORD i = 0; i <= dwSize - patLen; i++)
                {
                    bool match = true;
                    for (DWORD j = 0; j < patLen; j++)
                    {
                        if (kSkyChainMask[j] == 'x' && base[i + j] != kSkyChainPat[j])
                        {
                            match = false;
                            break;
                        }
                    }
                    if (match)
                    {
                        pfnSkyChain = base + i;
                        break;
                    }
                }
            }

            if (pfnSkyChain)
            {
                pAPI->InlineHook(pfnSkyChain, (void*)Hook_R_DrawSkyChain, (void**)&g_pfnOrig_R_DrawSkyChain);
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

                // HL25 hw.dll R_DrawBrushModel hook (RVA 0x249960): stencil-tag opaque BSP brush entities (bit 0x04)
                static const BYTE kBrushModelPat[] = {
                    0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x5C, 0xA1,
                    0x00, 0x00, 0x00, 0x00,
                    0x33, 0xC5, 0x89, 0x45, 0xFC, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x0F, 0x57, 0xC9
                };
                static const char kBrushModelMask[] = "xxxxxxx????xxxxxxxxxxxxx";
                void* pfnBrushModel = NULL;
                const DWORD brushPatLen = (DWORD)sizeof(kBrushModelPat);
                for (DWORD i = 0; i <= dwSize - brushPatLen; i++)
                {
                    bool match = true;
                    for (DWORD j = 0; j < brushPatLen; j++)
                    {
                        if (kBrushModelMask[j] == 'x' && base[i + j] != kBrushModelPat[j])
                        {
                            match = false;
                            break;
                        }
                    }
                    if (match)
                    {
                        pfnBrushModel = base + i;
                        break;
                    }
                }
                if (pfnBrushModel)
                {
                    pAPI->InlineHook(pfnBrushModel, (void*)Hook_R_DrawBrushModel, (void**)&g_pfnOrig_R_DrawBrushModel);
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

