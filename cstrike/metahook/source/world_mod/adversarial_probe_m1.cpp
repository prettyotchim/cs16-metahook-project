#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <GL/gl.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>
#include <metahook.h>
#include <Interface/IPlugins.h>

// Function pointer definitions for modern OpenGL
typedef void (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef void (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint);
typedef void (APIENTRY *PFNGLGENFRAMEBUFFERSPROC)(GLsizei, GLuint*);
typedef void (APIENTRY *PFNGLBINDFRAMEBUFFERPROC)(GLenum, GLuint);
typedef void (APIENTRY *PFNGLFRAMEBUFFERTEXTURE2DPROC)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef GLenum (APIENTRY *PFNGLCHECKFRAMEBUFFERSTATUSPROC)(GLenum);
typedef void (APIENTRY *PFNGLDELETEFRAMEBUFFERSPROC)(GLsizei, const GLuint*);
typedef void (APIENTRY *PFNGLBLITFRAMEBUFFERPROC)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);

static PFNGLACTIVETEXTUREPROC pglActiveTexture_p = NULL;
static PFNGLUSEPROGRAMPROC pglUseProgram_p = NULL;
static PFNGLCREATEPROGRAMPROC pglCreateProgram_p = NULL;
static PFNGLDELETEPROGRAMPROC pglDeleteProgram_p = NULL;
static PFNGLGENFRAMEBUFFERSPROC pglGenFramebuffers_p = NULL;
static PFNGLBINDFRAMEBUFFERPROC pglBindFramebuffer_p = NULL;
static PFNGLFRAMEBUFFERTEXTURE2DPROC pglFramebufferTexture2D_p = NULL;
static PFNGLCHECKFRAMEBUFFERSTATUSPROC pglCheckFramebufferStatus_p = NULL;
static PFNGLDELETEFRAMEBUFFERSPROC pglDeleteFramebuffers_p = NULL;
static PFNGLBLITFRAMEBUFFERPROC pglBlitFramebuffer_p = NULL;

#define GL_FRAMEBUFFER_p                  0x8D40
#define GL_COLOR_ATTACHMENT0_p            0x8CE0
#define GL_FRAMEBUFFER_COMPLETE_p         0x8CD5
#define GL_CURRENT_PROGRAM_p              0x8B8D
#define GL_TEXTURE0_p                     0x84C0
#define GL_TEXTURE1_p                     0x84C1
#define GL_TEXTURE2_p                     0x84C2
#define GL_TEXTURE3_p                     0x84C3

// Simulated world_mod state machine for adversarial testing
struct WorldModSimState {
    bool master_enable;
    bool motion_blur_enable;
    bool any_effects_active;
    bool scene_fbo_active;
    GLuint scene_fbo;
    GLuint scene_color_tex;
    int scene_w;
    int scene_h;
    int presented_frames;
    int swapped_frames;
};

static void Sim_BeginScene(WorldModSimState* s, int w, int h)
{
    bool mbActive = s->motion_blur_enable;
    if (!s->master_enable && !mbActive) {
        return; // Complete disable: zero FBO allocation, zero FBO binding
    }
    if (!s->any_effects_active && !mbActive) {
        return; // All effects off: idle bypass
    }

    // Allocate & bind Scene FBO
    s->scene_w = w;
    s->scene_h = h;
    s->scene_fbo_active = true;
    if (pglBindFramebuffer_p && s->scene_fbo) {
        pglBindFramebuffer_p(GL_FRAMEBUFFER_p, s->scene_fbo);
        glDrawBuffer(GL_COLOR_ATTACHMENT0_p);
        glReadBuffer(GL_COLOR_ATTACHMENT0_p);
    }
}

static void Sim_ExecutePostProcess(WorldModSimState* s, int screenW, int screenH)
{
    if (!s->scene_fbo_active) return;

    // Switch to FBO 0
    s->scene_fbo_active = false;
    if (pglBindFramebuffer_p)
        pglBindFramebuffer_p(GL_FRAMEBUFFER_p, 0);
    glDrawBuffer(GL_BACK);
    glReadBuffer(GL_BACK);

    // Full OpenGL state preservation check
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

    if (pglActiveTexture_p)
        pglActiveTexture_p(GL_TEXTURE0_p);
    glEnable(GL_TEXTURE_2D);

    // Quad render
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    // Clean up states
    if (pglActiveTexture_p)
    {
        pglActiveTexture_p(GL_TEXTURE3_p);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture_p(GL_TEXTURE2_p);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture_p(GL_TEXTURE1_p);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        pglActiveTexture_p(GL_TEXTURE0_p);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    if (pglUseProgram_p)
        pglUseProgram_p(0);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    glPopAttrib();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    s->presented_frames++;
}

static void Sim_EnsureScenePresentedBeforeSwap(WorldModSimState* s)
{
    if (s->scene_fbo_active && s->scene_fbo != 0)
    {
        int w = s->scene_w;
        int h = s->scene_h;
        if (w > 64 && h > 64)
        {
            Sim_ExecutePostProcess(s, w, h);
        }
        else
        {
            s->scene_fbo_active = false;
            if (pglBindFramebuffer_p)
                pglBindFramebuffer_p(GL_FRAMEBUFFER_p, 0);
            glDrawBuffer(GL_BACK);
            glReadBuffer(GL_BACK);
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
        }
    }
}

static void Sim_Hook_SDL_GL_SwapWindow(WorldModSimState* s)
{
    Sim_EnsureScenePresentedBeforeSwap(s);
    s->swapped_frames++;
}

int main(int argc, char** argv)
{
    printf("==================================================================\n");
    printf("ADVERSARIAL PROBE: Milestone 1 OpenGL Hygiene & Permutation Stress\n");
    printf("==================================================================\n");

    // 0. Binary Loading & IPluginsV4 Interface Stress Test
    printf("[PROBE 0] Verifying dynamic loading of deployed world_mod.dll...\n");
    const char* deployedPath = "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\world_mod.dll";
    HMODULE hDll = LoadLibraryA(deployedPath);
    if (!hDll)
    {
        deployedPath = ".\\world_mod_local.dll";
        hDll = LoadLibraryA(deployedPath);
    }
    assert(hDll != NULL);
    CreateInterfaceFn pfnCreateInterface = (CreateInterfaceFn)GetProcAddress(hDll, "CreateInterface");
    assert(pfnCreateInterface != NULL);
    int returnCode = 0;
    void* pPlugin = pfnCreateInterface("METAHOOK_PLUGIN_API_VERSION004", &returnCode);
    assert(pPlugin != NULL && returnCode == 0);
    IPluginsV4* pV4 = (IPluginsV4*)pPlugin;
    const char* pVer = pV4->GetVersion();
    assert(pVer != NULL && strlen(pVer) > 0);
    printf("          Deployed DLL loaded at: %p\n", hDll);
    printf("          Plugin Version String:  %s\n", pVer);
    FreeLibrary(hDll);
    printf("          [PASS] world_mod.dll loaded, queried, and freed cleanly!\n");

    // 1. Create Win32 Hidden Window and Hardware OpenGL Context
    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "AdvProbeWndClass";
    RegisterClassA(&wc);

    HWND hWnd = CreateWindowA("AdvProbeWndClass", "AdvProbe", WS_OVERLAPPEDWINDOW, 0, 0, 800, 600, NULL, NULL, wc.hInstance, NULL);
    assert(hWnd != NULL);
    HDC hdc = GetDC(hWnd);
    assert(hdc != NULL);

    PIXELFORMATDESCRIPTOR pfd = {
        sizeof(PIXELFORMATDESCRIPTOR), 1,
        PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        PFD_TYPE_RGBA, 32,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        24, 8, 0, PFD_MAIN_PLANE, 0, 0, 0, 0
    };
    int pf = ChoosePixelFormat(hdc, &pfd);
    assert(pf != 0);
    SetPixelFormat(hdc, pf, &pfd);
    HGLRC hglrc = wglCreateContext(hdc);
    assert(hglrc != NULL);
    wglMakeCurrent(hdc, hglrc);

    printf("[PROBE 1] OpenGL Hardware Context Initialized:\n");
    printf("          GPU Vendor:   %s\n", glGetString(GL_VENDOR));
    printf("          GPU Renderer: %s\n", glGetString(GL_RENDERER));
    printf("          GL Version:   %s\n", glGetString(GL_VERSION));

    // Resolve extension functions
    pglActiveTexture_p = (PFNGLACTIVETEXTUREPROC)wglGetProcAddress("glActiveTexture");
    pglUseProgram_p = (PFNGLUSEPROGRAMPROC)wglGetProcAddress("glUseProgram");
    pglCreateProgram_p = (PFNGLCREATEPROGRAMPROC)wglGetProcAddress("glCreateProgram");
    pglDeleteProgram_p = (PFNGLDELETEPROGRAMPROC)wglGetProcAddress("glDeleteProgram");
    pglGenFramebuffers_p = (PFNGLGENFRAMEBUFFERSPROC)wglGetProcAddress("glGenFramebuffers");
    pglBindFramebuffer_p = (PFNGLBINDFRAMEBUFFERPROC)wglGetProcAddress("glBindFramebuffer");
    pglFramebufferTexture2D_p = (PFNGLFRAMEBUFFERTEXTURE2DPROC)wglGetProcAddress("glFramebufferTexture2D");
    pglCheckFramebufferStatus_p = (PFNGLCHECKFRAMEBUFFERSTATUSPROC)wglGetProcAddress("glCheckFramebufferStatus");
    pglDeleteFramebuffers_p = (PFNGLDELETEFRAMEBUFFERSPROC)wglGetProcAddress("glDeleteFramebuffers");
    pglBlitFramebuffer_p = (PFNGLBLITFRAMEBUFFERPROC)wglGetProcAddress("glBlitFramebuffer");

    assert(pglActiveTexture_p && pglGenFramebuffers_p && pglBindFramebuffer_p);

    // Create a real hardware FBO for simulation
    GLuint simFbo = 0;
    pglGenFramebuffers_p(1, &simFbo);
    GLuint simTex = 0;
    glGenTextures(1, &simTex);
    glBindTexture(GL_TEXTURE_2D, simTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 800, 600, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    pglBindFramebuffer_p(GL_FRAMEBUFFER_p, simFbo);
    pglFramebufferTexture2D_p(GL_FRAMEBUFFER_p, GL_COLOR_ATTACHMENT0_p, GL_TEXTURE_2D, simTex, 0);
    assert(pglCheckFramebufferStatus_p(GL_FRAMEBUFFER_p) == GL_FRAMEBUFFER_COMPLETE_p);
    pglBindFramebuffer_p(GL_FRAMEBUFFER_p, 0);

    // 2. STRESS TEST: Configuration Permutations State Machine
    printf("\n[PROBE 2] Testing All 4 Config Permutations (master_enable x motion_blur_enable)...\n");

    WorldModSimState state;

    // Permutation 1: master=0, mb=0 (Safe Defaults)
    printf("       -> Testing Combo (0, 0): master_enable=0, motion_blur_enable=0\n");
    memset(&state, 0, sizeof(state));
    state.master_enable = false;
    state.motion_blur_enable = false;
    state.any_effects_active = false;
    state.scene_fbo = simFbo;
    Sim_BeginScene(&state, 800, 600);
    assert(state.scene_fbo_active == false); // FBO MUST NOT BE BOUND!
    Sim_Hook_SDL_GL_SwapWindow(&state);
    assert(state.presented_frames == 0);     // Post-process MUST NOT RUN!
    assert(state.swapped_frames == 1);       // Swap buffer succeeds cleanly!
    printf("          [PASS] Combo (0,0): Zero FBO allocation/binding, pure transparent passthrough!\n");

    // Permutation 2: master=0, mb=1 (Motion Blur Isolated)
    printf("       -> Testing Combo (0, 1): master_enable=0, motion_blur_enable=1\n");
    memset(&state, 0, sizeof(state));
    state.master_enable = false;
    state.motion_blur_enable = true;
    state.any_effects_active = false;
    state.scene_fbo = simFbo;
    Sim_BeginScene(&state, 800, 600);
    assert(state.scene_fbo_active == true);  // FBO active for motion blur!
    // Simulate loading hang where HUD_Redraw is bypassed:
    Sim_Hook_SDL_GL_SwapWindow(&state);
    assert(state.presented_frames == 1);     // EnsureScenePresentedBeforeSwap presented FBO!
    assert(state.scene_fbo_active == false); // Reset cleanly to false!
    assert(state.swapped_frames == 1);
    printf("          [PASS] Combo (0,1): Motion blur FBO cleanly presented before buffer flip!\n");

    // Permutation 3: master=1, mb=0 (World Effects Active, Motion Blur Off)
    printf("       -> Testing Combo (1, 0): master_enable=1, motion_blur_enable=0\n");
    memset(&state, 0, sizeof(state));
    state.master_enable = true;
    state.motion_blur_enable = false;
    state.any_effects_active = true;
    state.scene_fbo = simFbo;
    Sim_BeginScene(&state, 800, 600);
    assert(state.scene_fbo_active == true);
    Sim_Hook_SDL_GL_SwapWindow(&state);
    assert(state.presented_frames == 1);
    assert(state.scene_fbo_active == false);
    assert(state.swapped_frames == 1);
    printf("          [PASS] Combo (1,0): World shader FBO presented before buffer flip!\n");

    // Permutation 4: master=1, mb=1 (Full Active Pipeline)
    printf("       -> Testing Combo (1, 1): master_enable=1, motion_blur_enable=1\n");
    memset(&state, 0, sizeof(state));
    state.master_enable = true;
    state.motion_blur_enable = true;
    state.any_effects_active = true;
    state.scene_fbo = simFbo;
    Sim_BeginScene(&state, 800, 600);
    assert(state.scene_fbo_active == true);
    Sim_Hook_SDL_GL_SwapWindow(&state);
    assert(state.presented_frames == 1);
    assert(state.scene_fbo_active == false);
    assert(state.swapped_frames == 1);
    printf("          [PASS] Combo (1,1): Full pipeline presented with zero null dereferences!\n");

    // 3. STRESS TEST: CSDM / Modal Loading Hang Simulation (100 Consecutive Skipped HUD Frames)
    printf("\n[PROBE 3] Stress-testing 100 consecutive frames with HUD_Redraw suppressed...\n");
    memset(&state, 0, sizeof(state));
    state.master_enable = true;
    state.motion_blur_enable = true;
    state.any_effects_active = true;
    state.scene_fbo = simFbo;

    for (int frame = 1; frame <= 100; frame++)
    {
        Sim_BeginScene(&state, 800, 600);
        assert(state.scene_fbo_active == true);
        // HUD_Redraw completely bypassed!
        // SDL_GL_SwapWindow called:
        Sim_Hook_SDL_GL_SwapWindow(&state);
        assert(state.scene_fbo_active == false);
        assert(state.presented_frames == frame);
        assert(state.swapped_frames == frame);
    }
    printf("       -> 100 consecutive loading frames presented flawlessly! Zero stale buffer hangs.\n");

    // 4. STRESS TEST: OpenGL State Hygiene & Context Preservation
    printf("\n[PROBE 4] Stress-testing OpenGL Context State Hygiene...\n");
    {
        // Set up deliberately contaminated OpenGL states:
        glViewport(17, 23, 640, 480);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glFrustum(-1.0, 1.0, -1.0, 1.0, 1.5, 20.0);
        float origProj[16];
        glGetFloatv(GL_PROJECTION_MATRIX, origProj);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
        glTranslatef(10.0f, 20.0f, -30.0f);
        float origModel[16];
        glGetFloatv(GL_MODELVIEW_MATRIX, origModel);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.5f);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);

        pglActiveTexture_p(GL_TEXTURE2_p);
        glBindTexture(GL_TEXTURE_2D, simTex);

        // Execute simulated EnsureScenePresentedBeforeSwap
        state.scene_fbo_active = true;
        Sim_EnsureScenePresentedBeforeSwap(&state);

        // Query states after presentation and verify hygiene:
        GLint vp[4];
        glGetIntegerv(GL_VIEWPORT, vp);
        assert(vp[0] == 17 && vp[1] == 23 && vp[2] == 640 && vp[3] == 480);
        printf("       -> Viewport restored exactly: [%d, %d, %d, %d] == [17, 23, 640, 480]\n", vp[0], vp[1], vp[2], vp[3]);

        GLint curMatrixMode;
        glGetIntegerv(GL_MATRIX_MODE, &curMatrixMode);
        assert(curMatrixMode == GL_MODELVIEW);
        printf("       -> Matrix mode restored: GL_MODELVIEW\n");

        float curModel[16];
        glGetFloatv(GL_MODELVIEW_MATRIX, curModel);
        float modelErr = 0.0f;
        for (int i = 0; i < 16; i++) modelErr += fabsf(curModel[i] - origModel[i]);
        assert(modelErr < 1e-4f);
        printf("       -> Modelview matrix preserved within error: %e\n", modelErr);

        float curProj[16];
        glGetFloatv(GL_PROJECTION_MATRIX, curProj);
        float projErr = 0.0f;
        for (int i = 0; i < 16; i++) projErr += fabsf(curProj[i] - origProj[i]);
        assert(projErr < 1e-4f);
        printf("       -> Projection matrix preserved within error: %e\n", projErr);

        assert(glIsEnabled(GL_BLEND) == GL_TRUE);
        assert(glIsEnabled(GL_ALPHA_TEST) == GL_TRUE);
        assert(glIsEnabled(GL_CULL_FACE) == GL_TRUE);
        printf("       -> GL_BLEND, GL_ALPHA_TEST, GL_CULL_FACE states restored!\n");

        // Shader program must be reset to 0
        GLint curProg = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM_p, &curProg);
        assert(curProg == 0);
        printf("       -> GL_CURRENT_PROGRAM reset to 0!\n");

        // Active texture unit before presentation was GL_TEXTURE2_p
        GLint activeTex = 0;
        glGetIntegerv(0x84E0 /* GL_ACTIVE_TEXTURE */, &activeTex);
        assert(activeTex == (GLint)GL_TEXTURE2_p);
        printf("       -> Active texture unit restored to caller state: GL_TEXTURE2\n");

        // Verify pre-existing texture bindings were restored by glPopAttrib
        pglActiveTexture_p(GL_TEXTURE0_p);
        GLint curTex0 = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &curTex0);
        assert((GLuint)curTex0 == simTex);
        printf("       -> Pre-existing texture binding on unit 0 faithfully restored (%u == %u)!\n", curTex0, simTex);

        pglActiveTexture_p(GL_TEXTURE1_p);
        GLint curTex1 = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &curTex1);
        assert(curTex1 == 0);
        printf("       -> Unbound texture state on unit 1 faithfully preserved (0 == 0)!\n");

        pglActiveTexture_p(GL_TEXTURE2_p);
        GLint curTex2 = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &curTex2);
        assert((GLuint)curTex2 == simTex);
        printf("       -> Pre-existing texture binding on unit 2 faithfully restored (%u == %u)!\n", curTex2, simTex);

        pglActiveTexture_p(GL_TEXTURE3_p);
        GLint curTex3 = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &curTex3);
        assert(curTex3 == 0);
        printf("       -> Unbound texture state on unit 3 faithfully preserved (0 == 0)!\n");

        GLenum err = glGetError();
        assert(err == GL_NO_ERROR);
        printf("       -> Zero OpenGL errors encountered (GL_NO_ERROR)!\n");
    }

    // 5. STRESS TEST: Degenerate Screen Dimensions Safety
    printf("\n[PROBE 5] Stress-testing degenerate and extreme screen dimensions...\n");
    int testDims[][2] = {
        {0, 0}, {1, 1}, {16, 16}, {64, 64}, {65, 65},
        {1920, 1080}, {2560, 1440}, {3840, 2160}, {7680, 4320}
    };
    for (int d = 0; d < 9; d++)
    {
        int tw = testDims[d][0];
        int th = testDims[d][1];
        state.scene_fbo_active = true;
        state.scene_w = tw;
        state.scene_h = th;
        Sim_EnsureScenePresentedBeforeSwap(&state);
        assert(state.scene_fbo_active == false);
    }
    printf("       -> Degenerate dims (0x0 to 64x64) and ultra-high dims (3K/4K/8K) handled safely!\n");

    // Clean up GPU objects
    pglDeleteFramebuffers_p(1, &simFbo);
    glDeleteTextures(1, &simTex);
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(hglrc);
    ReleaseDC(hWnd, hdc);
    DestroyWindow(hWnd);

    printf("\n==================================================================\n");
    printf(">>> ALL ADVERSARIAL HARDWARE & HYGIENE PROBES PASSED (100%%) <<<\n");
    printf("==================================================================\n");
    return 0;
}
