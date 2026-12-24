#pragma once

#include <windows.h>
#include <GL/gl.h>
#include <stdbool.h>

bool WorldPostFX_Init(void);
void WorldPostFX_Shutdown(void);
void WorldPostFX_VidInit(void);
void WorldPostFX_Execute(int screenW, int screenH, GLuint sceneColorTex, GLuint sceneDepthTex, GLuint skyMaskTex, const float invViewProj[16], const float viewProj[16], const float camPos[3], const float sunDir[3]);
GLuint WorldPostFX_GetGTAOTex(void);
GLuint WorldPostFX_GetBloomTex(void);
GLuint WorldPostFX_GetGodRaysTex(void);
bool WorldPostFX_IsGTAOActive(void);
bool WorldPostFX_IsBloomActive(void);
bool WorldPostFX_IsGodRaysActive(void);
