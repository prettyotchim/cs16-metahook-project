#pragma once
#include "master_menu.h"
#include "master_menu_gui.h"
#include "master_widgets.h"
#include <GL/gl.h>
#include <imgui.h>

// Safe CVar accessors & command executor
float       GetCVarFloat(const char* name, float defVal = 0.0f);
bool        GetCVarBool(const char* name, bool defVal = false);
int         GetCVarInt(const char* name, int defVal = 0);
const char* GetCVarString(const char* name, const char* defVal = "");
void        GetCVarColor(const char* name, float col[3], float defR = 1.0f, float defG = 1.0f, float defB = 1.0f);

void SetCVarFloat(const char* name, float val);
void SetCVarBool(const char* name, bool val);
void SetCVarInt(const char* name, int val);
void SetCVarString(const char* name, const char* val);
void SetCVarColor(const char* name, const float col[3]);
void ExecCmd(const char* cmd);

// Reusable keybind capture row (label left, sharp [KEY] or [PRESS KEY...] button right).
// When outClearClicked == nullptr, omit the [X] unbind button (e.g., for g_MasterSettings.menu_key).
bool Tac_KeybindRow(const char* id, const char* label, const char* keyDisplay, bool isWaiting, bool* outClearClicked = nullptr);

// Shared Auto Double-Duck / Ground Strafe (GS / SGS) controls (used under Bunnyhop in Match & Others->BHOP tabs)
void DrawDDRunSettingsSection(const char* idSuffix, float scale, bool* pbWaitingDDRunKey);

// Texture caches
struct TextureInfo
{
    GLuint texId;
    int    width;
    int    height;
};

GLuint      GetMapThumbnailTexture(const char* mapName);
void        ClearMapTextureCache(void);
GLuint      GetAbilityTexture(const char* id);
void        ClearAbilityTextureCache(void);
TextureInfo GetKnifeIconTexture(const char* knifeKey);
void        ClearKnifeIconTextureCache(void);

// Async Explorer dialogs (Skybox, Particle PNG & Demo Folder — Wide-char / UTF-8, Windows + Proton safe)
void StartSkyboxAsyncDialog(void);
void PollSkyboxAsyncDialog(void);
bool IsSkyboxDialogActive(void);

void StartParticleAsyncDialog(void);
void PollParticleAsyncDialog(void);
bool IsParticleDialogActive(void);
const char* GetLastPickedParticlePath(void);
void ClearLastPickedParticlePath(void);

void StartDemoFolderAsyncDialog(void);
void PollDemoFolderAsyncDialog(void);
bool IsDemoFolderDialogActive(void);
