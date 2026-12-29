#pragma once

#include <windows.h>
#include <GL/gl.h>
#include <string>
#include <vector>

struct HoloPreviewParams
{
	bool  enable;
	int   weaponId;      // CSW_* (18=AWP, 28=AK47, 26=Deagle, 16=USP, 17=Glock, 29=Knife)
	bool  depthTest;
	int   followMode;    // 0=rigid 1:1, 1=soft roll
	int   knifeMode;     // 0=knife, 1=right hand, 2=left hand, 3=static HUD
	float scale;
	float alpha;
	float offsetX;
	float offsetY;
	float offsetZ;
	float tiltYaw;
	float tiltPitch;
	bool  showAmmo;
	bool  showHP;
	bool  showArmor;
	bool  showWASD;
	bool  showSPD;
	bool  lowAlert;
};

bool ModelRenderer_Init(void);
void ModelRenderer_Shutdown(void);

// Renders the specified GoldSrc viewmodel (.mdl) from true first-person player camera
// with GoldSrc viewmodel perspective and evaluates its idle and attack animation sequences in real-time.
// Auto-mirrors left-handed CS 1.6 viewmodels so all weapons appear right-handed (like cl_righthand 1).
// Optional paintPath + paintSlotMask override specific texture slots with an external BMP paint.
// Optional holo renders the live 3D weapon-attached hologram inside the same depth-buffered FBO.
GLuint ModelRenderer_RenderModel(const std::string& mdlPath, float yaw, float pitch, float zoom, bool showHands, int viewW = 512, int viewH = 512, const char* paintPath = nullptr, unsigned int paintSlotMask = 0u, const HoloPreviewParams* holo = nullptr, bool leftHand = false);

// Lazy-loads and caches an external BMP paint texture (8-bit indexed, 24-bit, or 32-bit) as an OpenGL texture.
GLuint ModelRenderer_GetOrLoadPaintTexture(const char* paintPath);

// Immediately triggers an action/attack sequence if available
void ModelRenderer_TriggerAction(const std::string& mdlPath);

// Immediately triggers the weapon inspect (lookat) sequence if available
void ModelRenderer_TriggerInspect(const std::string& mdlPath);
int  ModelRenderer_GetInspectSequence(const std::string& mdlPath);

// Clear cached models and textures
void ModelRenderer_ClearCache(void);
