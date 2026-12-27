#pragma once

#include <windows.h>
#include <GL/gl.h>
#include <string>
#include <vector>

bool ModelRenderer_Init(void);
void ModelRenderer_Shutdown(void);

// Renders the specified GoldSrc viewmodel (.mdl) from true first-person player camera
// with GoldSrc viewmodel perspective and evaluates its idle and attack animation sequences in real-time.
// Optional paintPath + paintSlotMask override specific texture slots with an external BMP paint.
GLuint ModelRenderer_RenderModel(const std::string& mdlPath, float yaw, float pitch, float zoom, bool showHands, int viewW = 512, int viewH = 512, const char* paintPath = nullptr, unsigned int paintSlotMask = 0u);

// Lazy-loads and caches an external BMP paint texture (8-bit indexed, 24-bit, or 32-bit) as an OpenGL texture.
GLuint ModelRenderer_GetOrLoadPaintTexture(const char* paintPath);

// Immediately triggers an action/attack sequence if available
void ModelRenderer_TriggerAction(const std::string& mdlPath);

// Immediately triggers the weapon inspect (lookat) sequence if available
void ModelRenderer_TriggerInspect(const std::string& mdlPath);
int  ModelRenderer_GetInspectSequence(const std::string& mdlPath);

// Clear cached models and textures
void ModelRenderer_ClearCache(void);
