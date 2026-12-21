#pragma once

#include <metahook.h>
#include <string>
#include <vector>

struct MapItem
{
	std::string name;
	std::string title;
	unsigned int textureId;
	bool hasTexture;
	bool inRotation;
};

struct WeaponItem
{
	int id;
	std::string name;
	std::string entName;
	std::string iconFile;
	unsigned int textureId;
	int width;
	int height;
};

struct SkinVariant
{
	std::string variantName;
	std::string modelPath;
};

struct SkinInfo
{
	std::string skinId;
	std::string displayName;
	std::string defaultModelPath;
	std::vector<SkinVariant> variants;
};

struct WeaponSkinGroup
{
	std::string weaponId;
	std::string displayName;
	std::vector<SkinInfo> skins;
};

void MapMenu_Init(void);
void MapMenu_VidInit(void);
void MapMenu_Redraw(float time, int intermission);
void MapMenu_Reset(void);
void MapMenu_Shutdown(void);
int  MapMenu_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void MapMenu_MouseEvent(int mstate);
void MapMenu_Accumulate(void);
void MapMenu_CreateMove(float frametime, struct usercmd_s *cmd, int active);

bool MapMenu_IsOpen(void);
void MapMenu_Open(void);
void MapMenu_Close(void);
void MapMenu_Toggle(void);

void MapMenu_LoadRotationMaps(void);
void MapMenu_ScanInstalledMaps(void);
void MapMenu_AddMapToRotation(const std::string& mapName);
void MapMenu_RemoveMapFromRotation(const std::string& mapName);
void MapMenu_SelectMap(const std::string& mapName);
void MapMenu_SetKeyBind(const std::string& keyName);

// Weapons selection
void MapMenu_InitWeapons(void);
void MapMenu_SelectPrimary(int idx);
void MapMenu_SelectSecondary(int idx);
void MapMenu_ToggleGunGame(void);
void MapMenu_SetGunGame(bool enable);
void MapMenu_BotAdd(void);
void MapMenu_BotKick(void);
void MapMenu_BotKickAll(void);

// Skins management
void MapMenu_ScanWeaponSkins(void);
void MapMenu_ApplySkin(const std::string& weaponId, const std::string& skinId);
void MapMenu_ToggleAutoDeploy(void);
void MapMenu_ToggleAutoKill(void);
void MapMenu_SetAutoDeploy(bool enable);
void MapMenu_SetAutoKill(bool enable);

extern std::vector<MapItem> g_RotationMaps;
extern std::vector<MapItem> g_InstalledMaps;
extern std::string g_CurrentBindKey;
extern bool g_bWaitingForKeyBind;

extern std::vector<WeaponItem> g_PrimaryWeapons;
extern std::vector<WeaponItem> g_SecondaryWeapons;
extern int g_iSelectedPrimary;
extern int g_iSelectedSecondary;
extern bool g_bGunGameEnabled;

extern std::vector<WeaponSkinGroup> g_WeaponSkinGroups;
extern std::string g_szEquippedSkinKnife;
extern std::string g_szEquippedSkinAK47;
extern std::string g_szEquippedSkinM4A1;
extern std::string g_szEquippedSkinDeagle;
extern std::string g_szEquippedSkinFamas;
extern std::string g_szEquippedSkinUSP;
extern std::string g_szEquippedSkinGlock18;
extern std::string g_szEquippedSkinScout;
extern std::string g_szEquippedSkinAWP;
extern std::string g_szEquippedSkinM3;
extern bool g_bSkinAutoDeploy;
extern bool g_bSkinAutoKill;
extern std::string g_szSkinApplyFeedback;
extern double g_flSkinApplyFeedbackTime;
