#pragma once

#include <windows.h>
#include <GL/gl.h>
#include <stdbool.h>

struct metahook_api_s;

bool WorldShader_Init(void);
void WorldShader_Shutdown(void);
void WorldShader_VidInit(void);
void WorldShader_InstallHooks(struct metahook_api_s* pAPI);

struct ref_params_s;

// Zero-Copy Pipelined Scene FBO hooks
void WorldShader_BeginScene(int screenW, int screenH, struct ref_params_s* pparams);
void WorldShader_CaptureCameraMatrices(void);
void WorldShader_ExecutePostProcess(int screenW, int screenH, bool useSavedTarget = true);
void WorldShader_EnsurePresented(bool useSavedTarget = true);
void WorldShader_SetCameraPos(float x, float y, float z);
bool WorldShader_IsSceneActive(void);

// Metallic / Chrome prop rendering hooks around StudioDrawModel
void WorldShader_BeginStudioProp(int flags);
void WorldShader_EndStudioProp(int flags);

// Status for GUI
bool WorldShader_IsReady(void);
const char* WorldShader_GetGLSLVersion(void);
const char* WorldShader_GetRendererName(void);
bool WorldShader_IsHardwareRampActive(void);
const char* WorldShader_GetActiveBackendName(void);

// Camera Motion Blur (Zero-Copy Pipelined)
void WorldShader_UpdateMotionBlur(struct ref_params_s* pparams);
void WorldShader_ExecuteMotionBlur(int screenW, int screenH);
bool WorldShader_IsMotionBlurEnabled(void);
void WorldShader_TriggerPreview(float durationSec);

// Last Stand (<25 HP) Transient Visual Cue
void WorldShader_UpdateLastStand(const struct ref_params_s* pparams);
void WorldShader_ResetLastStand(void);

// Custom GPU Skybox API
bool WorldShader_LoadCustomSky(const char* szPath);
void WorldShader_UnloadCustomSky(void);
bool WorldShader_HasCustomSky(void);
int WorldShader_GetSkyFrameCount(void);
int WorldShader_GetCurrentSkyFrame(void);
const char* WorldShader_GetCustomSkyLoadedPath(void);

// Atmospheric GPU Particles API
void WorldShader_RenderParticles(int screenW, int screenH);
bool WorldShader_LoadParticleCustomPNG(const char* szPath);
void WorldShader_UnloadParticleCustomPNG(void);
bool WorldShader_HasParticleCustomPNG(void);
const char* WorldShader_GetParticleLoadedTexturePath(void);

// Inter-Module Rendering & Matrix Contracts
void WorldShader_RegisterInternalFBO(GLuint fbo);
void WorldShader_UnregisterInternalFBO(GLuint fbo);
void WorldShader_GetSunDirection(float outDir[3]);
void WorldShader_GetCameraPos(float outPos[3]);
void WorldShader_GetViewMatrix(float outMat[16]);
void WorldShader_GetInvViewMatrix(float outMat[16]);
void WorldShader_GetViewProjMatrix(float outMat[16]);
void WorldShader_GetInvViewProjMatrix(float outMat[16]);
bool WorldShader_IsCameraMatrixCaptured(void);
void WorldShader_EnsureCameraMatricesFromCurrentProj(void);
GLuint WorldShader_GetSceneFBO(void);
GLuint WorldShader_GetSceneColorTex(void);
GLuint WorldShader_GetSceneDepthTex(void);
GLuint WorldShader_GetSkyMaskTex(void);
int WorldShader_GetSceneWidth(void);
int WorldShader_GetSceneHeight(void);
bool WorldShader_IsSceneHDR(void);
bool WorldShader_IsSceneDepthStencil(void);
unsigned int WorldShader_GetRenderFrameIndex(void);
bool WorldShader_HasSkyDrawnThisFrame(void);



