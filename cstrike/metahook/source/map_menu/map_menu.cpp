#include "map_menu.h"
#include "map_menu_gui.h"
#include "model_renderer.h"
#include "plugins.h"
#include "imgui.h"
#include <usercmd.h>

#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>
#include <map>
#include <algorithm>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

std::vector<MapItem> g_RotationMaps;
std::vector<MapItem> g_InstalledMaps;
std::string g_CurrentBindKey = ""; // Disabled by default, managed by master_menu
bool g_bWaitingForKeyBind = false;

std::vector<WeaponItem> g_PrimaryWeapons;
std::vector<WeaponItem> g_SecondaryWeapons;
int g_iSelectedPrimary = 1; // Default AK-47
int g_iSelectedSecondary = 0; // Default Deagle
bool g_bGunGameEnabled = false;

std::vector<WeaponSkinGroup> g_WeaponSkinGroups;
std::string g_szEquippedSkinKnife = "";
std::string g_szEquippedSkinAK47 = "";
std::string g_szEquippedSkinM4A1 = "";
std::string g_szEquippedSkinDeagle = "";
std::string g_szEquippedSkinFamas = "";
std::string g_szEquippedSkinUSP = "";
std::string g_szEquippedSkinGlock18 = "";
std::string g_szEquippedSkinScout = "";
std::string g_szEquippedSkinAWP = "";
std::string g_szEquippedSkinM3 = "";
bool g_bSkinAutoDeploy = false;
bool g_bSkinAutoKill = false;
std::string g_szSkinApplyFeedback = "";
double g_flSkinApplyFeedbackTime = 0.0;

static std::map<std::string, unsigned int> g_TextureCache;
static pfnUserMsgHook g_pfnSayText = NULL;

static void EnsureConfigDirExists(void)
{
	CreateDirectoryA("cstrike/metahook/configs", NULL);
}

static void LoadSettings(void)
{
	FILE* f = fopen("cstrike/metahook/configs/map_menu.ini", "rt");
	if (f)
	{
		char line[128];
		while (fgets(line, sizeof(line), f))
		{
			char key[64], val[64];
			if (sscanf(line, "%63[^=]=%63s", key, val) == 2)
			{
				if (strcmp(key, "bind_key") == 0)
				{
					g_CurrentBindKey = (strcmp(val, "none") == 0) ? "" : val;
				}
				else if (strcmp(key, "primary") == 0)
				{
					g_iSelectedPrimary = atoi(val);
				}
				else if (strcmp(key, "secondary") == 0)
				{
					g_iSelectedSecondary = atoi(val);
				}
				else if (strcmp(key, "skin_knife") == 0)
				{
					g_szEquippedSkinKnife = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_ak47") == 0)
				{
					g_szEquippedSkinAK47 = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_m4a1") == 0)
				{
					g_szEquippedSkinM4A1 = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_deagle") == 0)
				{
					g_szEquippedSkinDeagle = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_famas") == 0)
				{
					g_szEquippedSkinFamas = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_usp") == 0)
				{
					g_szEquippedSkinUSP = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_glock18") == 0)
				{
					g_szEquippedSkinGlock18 = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_scout") == 0)
				{
					g_szEquippedSkinScout = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_awp") == 0)
				{
					g_szEquippedSkinAWP = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_m3") == 0)
				{
					g_szEquippedSkinM3 = (strcmp(val, "default") == 0) ? "" : val;
				}
				else if (strcmp(key, "skin_autodeploy") == 0)
				{
					g_bSkinAutoDeploy = (atoi(val) != 0);
				}
				else if (strcmp(key, "skin_autokill") == 0)
				{
					g_bSkinAutoKill = (atoi(val) != 0);
				}
				else if (strcmp(key, "gungame") == 0)
				{
					g_bGunGameEnabled = (atoi(val) != 0);
				}
			}
		}
		fclose(f);
	}
}

static void SaveSettings(void)
{
	EnsureConfigDirExists();
	FILE* f = fopen("cstrike/metahook/configs/map_menu.ini", "wt");
	if (f)
	{
		fprintf(f, "bind_key=%s\n", g_CurrentBindKey.c_str());
		fprintf(f, "primary=%d\n", g_iSelectedPrimary);
		fprintf(f, "secondary=%d\n", g_iSelectedSecondary);
		fprintf(f, "gungame=%d\n", g_bGunGameEnabled ? 1 : 0);
		fprintf(f, "skin_knife=%s\n", g_szEquippedSkinKnife.empty() ? "default" : g_szEquippedSkinKnife.c_str());
		fprintf(f, "skin_ak47=%s\n", g_szEquippedSkinAK47.empty() ? "default" : g_szEquippedSkinAK47.c_str());
		fprintf(f, "skin_m4a1=%s\n", g_szEquippedSkinM4A1.empty() ? "default" : g_szEquippedSkinM4A1.c_str());
		fprintf(f, "skin_deagle=%s\n", g_szEquippedSkinDeagle.empty() ? "default" : g_szEquippedSkinDeagle.c_str());
		fprintf(f, "skin_famas=%s\n", g_szEquippedSkinFamas.empty() ? "default" : g_szEquippedSkinFamas.c_str());
		fprintf(f, "skin_usp=%s\n", g_szEquippedSkinUSP.empty() ? "default" : g_szEquippedSkinUSP.c_str());
		fprintf(f, "skin_glock18=%s\n", g_szEquippedSkinGlock18.empty() ? "default" : g_szEquippedSkinGlock18.c_str());
		fprintf(f, "skin_scout=%s\n", g_szEquippedSkinScout.empty() ? "default" : g_szEquippedSkinScout.c_str());
		fprintf(f, "skin_awp=%s\n", g_szEquippedSkinAWP.empty() ? "default" : g_szEquippedSkinAWP.c_str());
		fprintf(f, "skin_m3=%s\n", g_szEquippedSkinM3.empty() ? "default" : g_szEquippedSkinM3.c_str());
		fprintf(f, "skin_autodeploy=%d\n", g_bSkinAutoDeploy ? 1 : 0);
		fprintf(f, "skin_autokill=%d\n", g_bSkinAutoKill ? 1 : 0);
		fclose(f);
	}
}

static std::string FormatMapTitle(const std::string& name)
{
	std::string title = name;
	for (size_t i = 0; i < title.length(); i++)
	{
		title[i] = (char)toupper(title[i]);
	}
	return title;
}

static unsigned int LoadTextureFromFile(const char* filepath)
{
	if (!wglGetCurrentContext())
		return 0;

	int w = 0, h = 0, channels = 0;
	stbi_set_flip_vertically_on_load(false);
	unsigned char* data = stbi_load(filepath, &w, &h, &channels, 4);
	if (!data)
	{
		return 0;
	}

	GLint lastTex = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &lastTex);

	GLuint texId = 0;
	glGenTextures(1, &texId);
	glBindTexture(GL_TEXTURE_2D, texId);

	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
	stbi_image_free(data);

	glBindTexture(GL_TEXTURE_2D, (GLuint)lastTex);

	return texId;
}

static unsigned int CreatePlaceholderTexture(void)
{
	if (!wglGetCurrentContext())
		return 0;

	const int w = 32, h = 18;
	unsigned char pixels[w * h * 4];
	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			int idx = (y * w + x) * 4;
			pixels[idx + 0] = 30 + (y * 2); // R
			pixels[idx + 1] = 35 + (y * 2); // G
			pixels[idx + 2] = 45 + (y * 2); // B
			pixels[idx + 3] = 255;          // A
		}
	}

	GLint lastTex = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &lastTex);

	GLuint texId = 0;
	glGenTextures(1, &texId);
	glBindTexture(GL_TEXTURE_2D, texId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

	glBindTexture(GL_TEXTURE_2D, (GLuint)lastTex);

	return texId;
}

static unsigned int GetMapTexture(const std::string& mapName)
{
	auto it = g_TextureCache.find(mapName);
	if (it != g_TextureCache.end())
	{
		return it->second;
	}

	char path[260];
	unsigned int texId = 0;

	// 1. Try cstrike/metahook/maps/<name>.png
	snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.png", mapName.c_str());
	texId = LoadTextureFromFile(path);

	// 2. Try metahook/maps/<name>.png
	if (!texId)
	{
		snprintf(path, sizeof(path), "metahook/maps/%s.png", mapName.c_str());
		texId = LoadTextureFromFile(path);
	}

	// 3. Try cstrike/metahook/maps/<name>.jpg
	if (!texId)
	{
		snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.jpg", mapName.c_str());
		texId = LoadTextureFromFile(path);
	}

	// 4. Try cstrike/overviews/<name>.bmp
	if (!texId)
	{
		snprintf(path, sizeof(path), "cstrike/overviews/%s.bmp", mapName.c_str());
		texId = LoadTextureFromFile(path);
	}

	// 5. Try overviews/<name>.bmp
	if (!texId)
	{
		snprintf(path, sizeof(path), "overviews/%s.bmp", mapName.c_str());
		texId = LoadTextureFromFile(path);
	}

	// 6. Fallback placeholder
	if (!texId)
	{
		texId = CreatePlaceholderTexture();
	}

	g_TextureCache[mapName] = texId;
	return texId;
}

static unsigned int LoadWeaponIconTexture(const std::string& iconFile)
{
	auto it = g_TextureCache.find(iconFile);
	if (it != g_TextureCache.end())
	{
		return it->second;
	}

	char path[260];
	snprintf(path, sizeof(path), "cstrike/metahook/valorant/weapons/%s", iconFile.c_str());
	unsigned int texId = LoadTextureFromFile(path);

	if (!texId)
	{
		snprintf(path, sizeof(path), "metahook/valorant/weapons/%s", iconFile.c_str());
		texId = LoadTextureFromFile(path);
	}
	if (!texId)
	{
		snprintf(path, sizeof(path), "cstrike/metahook/valorant/%s", iconFile.c_str());
		texId = LoadTextureFromFile(path);
	}

	// Always record in cache so we don't spam disk every frame if file is missing
	g_TextureCache[iconFile] = texId;
	return texId;
}

void MapMenu_InitWeapons(void)
{
	g_PrimaryWeapons.clear();
	g_SecondaryWeapons.clear();

	// Primary weapons matching CSDM plugin: M4A1, AK-47, AWP, Scout, FAMAS, MP5, M3 Super90
	g_PrimaryWeapons.push_back({ 0, "M4A1", "weapon_m4a1", "d_m4a1.png", 0, 48, 16 });
	g_PrimaryWeapons.push_back({ 1, "AK-47", "weapon_ak47", "d_ak47.png", 0, 48, 16 });
	g_PrimaryWeapons.push_back({ 2, "AWP", "weapon_awp", "d_awp.png", 0, 48, 16 });
	g_PrimaryWeapons.push_back({ 3, "Scout", "weapon_scout", "d_scout.png", 0, 48, 16 });
	g_PrimaryWeapons.push_back({ 4, "FAMAS", "weapon_famas", "d_famas.png", 0, 48, 16 });
	g_PrimaryWeapons.push_back({ 5, "MP5", "weapon_mp5navy", "d_mp5navy.png", 0, 32, 16 });
	g_PrimaryWeapons.push_back({ 6, "M3 Super90", "weapon_m3", "d_m3.png", 0, 48, 16 });

	// Secondary pistols matching CSDM plugin: Desert Eagle, USP, Glock 18
	g_SecondaryWeapons.push_back({ 0, "Desert Eagle", "weapon_deagle", "d_deagle.png", 0, 32, 16 });
	g_SecondaryWeapons.push_back({ 1, "USP", "weapon_usp", "d_usp.png", 0, 32, 16 });
	g_SecondaryWeapons.push_back({ 2, "Glock 18", "weapon_glock18", "d_glock18.png", 0, 32, 16 });
}

void MapMenu_SelectPrimary(int idx)
{
	if (idx < 0 || idx >= (int)g_PrimaryWeapons.size())
		return;

	g_iSelectedPrimary = idx;
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "csdm_set_primary %d\n", idx);
	gEngfuncs.pfnClientCmd(cmd);
	SaveSettings();
}

void MapMenu_SelectSecondary(int idx)
{
	if (idx < 0 || idx >= (int)g_SecondaryWeapons.size())
		return;

	g_iSelectedSecondary = idx;
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "csdm_set_secondary %d\n", idx);
	gEngfuncs.pfnClientCmd(cmd);
	SaveSettings();
}

void MapMenu_SetGunGame(bool enable)
{
	g_bGunGameEnabled = enable;
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "csdm_set_gungame %d\n", g_bGunGameEnabled ? 1 : 0);
	gEngfuncs.pfnClientCmd(cmd);
	SaveSettings();
}

void MapMenu_ToggleGunGame(void)
{
	MapMenu_SetGunGame(!g_bGunGameEnabled);
}

void MapMenu_BotAdd(void)
{
	gEngfuncs.pfnClientCmd("csdm_bot_add\n");
}

void MapMenu_BotKick(void)
{
	gEngfuncs.pfnClientCmd("csdm_bot_kick\n");
}

void MapMenu_BotKickAll(void)
{
	gEngfuncs.pfnClientCmd("csdm_bot_kickall\n");
}

void MapMenu_ScanWeaponSkins(void)
{
	g_WeaponSkinGroups.clear();

	struct WpnDef {
		const char* id;
		const char* display;
		const char* defaultMdl;
	};

	WpnDef defs[] = {
		{ "knife", "Нож (Knife)", "cstrike/models/v_knife.mdl" },
		{ "ak47", "АК-47 (AK-47)", "cstrike/models/v_ak47.mdl" },
		{ "m4a1", "M4A1", "cstrike/models/v_m4a1.mdl" },
		{ "deagle", "Desert Eagle", "cstrike/models/v_deagle.mdl" },
		{ "famas", "FAMAS", "cstrike/models/v_famas.mdl" },
		{ "usp", "USP", "cstrike/models/v_usp.mdl" },
		{ "glock18", "Glock-18", "cstrike/models/v_glock18.mdl" },
		{ "scout", "Scout", "cstrike/models/v_scout.mdl" },
		{ "awp", "AWP", "cstrike/models/v_awp.mdl" },
		{ "m3", "M3 Super90", "cstrike/models/v_m3.mdl" }
	};

	for (size_t d = 0; d < sizeof(defs) / sizeof(defs[0]); d++)
	{
		WeaponSkinGroup grp;
		grp.weaponId = defs[d].id;
		grp.displayName = defs[d].display;

		// Default skin
		SkinInfo defSkin;
		defSkin.skinId = "";
		defSkin.displayName = "По умолчанию (Default)";
		defSkin.defaultModelPath = defs[d].defaultMdl;
		grp.skins.push_back(defSkin);

		char searchPath[260];
		snprintf(searchPath, sizeof(searchPath), "cstrike/models/custom_skins/%s/*", defs[d].id);

		WIN32_FIND_DATAA fd;
		HANDLE hFind = FindFirstFileA(searchPath, &fd);
		if (hFind != INVALID_HANDLE_VALUE)
		{
			do
			{
				if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.')
				{
					std::string skinFolder = fd.cFileName;
					char baseMdl[260];
					snprintf(baseMdl, sizeof(baseMdl), "cstrike/models/custom_skins/%s/%s/v_%s.mdl",
						defs[d].id, skinFolder.c_str(), defs[d].id);

					bool hasBase = (GetFileAttributesA(baseMdl) != INVALID_FILE_ATTRIBUTES);

					char varDir[260];
					snprintf(varDir, sizeof(varDir), "cstrike/models/custom_skins/%s/%s/variant/*",
						defs[d].id, skinFolder.c_str());

					SkinInfo skin;
					skin.skinId = skinFolder;

					std::string dName = skinFolder;
					if (dName == "gaia") dName = "Gaia Vandal";
					else if (dName == "rgx") dName = "RGX 11z Pro";
					else if (dName == "reaver") dName = "Reaver";
					else if (dName == "katana") dName = "Katana";
					else if (dName == "onikatana") dName = "Oni Katana";
					else if (dName == "champions") dName = "Champions";
					else if (dName == "butterfly2") dName = "Butterfly";
					else if (dName == "bucky") dName = "Bucky";
					else if (dName == "primordium") dName = "Primordium Vandal";
					else if (dName == "dragon") dName = "Dragon";
					else if (dName == "anarchia") dName = "Anarchia";
					else if (dName == "xenohunter") dName = "Xenohunter";
					else if (dName == "custom")
					{
						if (std::string(defs[d].id) == "deagle") dName = "Custom Deagle";
						else if (std::string(defs[d].id) == "famas") dName = "Custom FAMAS";
						else if (std::string(defs[d].id) == "usp") dName = "Custom USP";
						else if (std::string(defs[d].id) == "glock18") dName = "Custom Glock-18";
						else if (std::string(defs[d].id) == "scout") dName = "Custom Scout";
						else if (std::string(defs[d].id) == "awp") dName = "Custom AWP";
						else if (std::string(defs[d].id) == "m3") dName = "Custom M3 Super90";
						else dName = "Custom";
					}
					else if (!dName.empty()) dName[0] = toupper(dName[0]);

					skin.displayName = dName;
					skin.defaultModelPath = baseMdl;

					WIN32_FIND_DATAA vfd;
					HANDLE hVFind = FindFirstFileA(varDir, &vfd);
					if (hVFind != INVALID_HANDLE_VALUE)
					{
						do
						{
							if ((vfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && vfd.cFileName[0] != '.')
							{
								std::string vName = vfd.cFileName;
								char vMdl[260];
								snprintf(vMdl, sizeof(vMdl), "cstrike/models/custom_skins/%s/%s/variant/%s/v_%s.mdl",
									defs[d].id, skinFolder.c_str(), vName.c_str(), defs[d].id);
								if (GetFileAttributesA(vMdl) != INVALID_FILE_ATTRIBUTES)
								{
									SkinVariant v;
									v.variantName = vName;
									v.modelPath = vMdl;
									skin.variants.push_back(v);
								}
							}
						} while (FindNextFileA(hVFind, &vfd));
						FindClose(hVFind);
					}

					if (hasBase || !skin.variants.empty())
					{
						if (!hasBase && !skin.variants.empty())
						{
							skin.defaultModelPath = skin.variants[0].modelPath;
						}
						grp.skins.push_back(skin);
					}
				}
			} while (FindNextFileA(hFind, &fd));
			FindClose(hFind);
		}

		g_WeaponSkinGroups.push_back(grp);
	}
}

void MapMenu_ApplySkin(const std::string& weaponId, const std::string& skinId)
{
	char cmd[260];
	if (skinId.empty() || skinId == "default")
	{
		snprintf(cmd, sizeof(cmd), "amx_set_skin %s default\n", weaponId.c_str());
		if (weaponId == "knife") g_szEquippedSkinKnife = "";
		else if (weaponId == "ak47") g_szEquippedSkinAK47 = "";
		else if (weaponId == "m4a1") g_szEquippedSkinM4A1 = "";
		else if (weaponId == "deagle") g_szEquippedSkinDeagle = "";
		else if (weaponId == "famas") g_szEquippedSkinFamas = "";
		else if (weaponId == "usp") g_szEquippedSkinUSP = "";
		else if (weaponId == "glock18") g_szEquippedSkinGlock18 = "";
		else if (weaponId == "scout") g_szEquippedSkinScout = "";
		else if (weaponId == "awp") g_szEquippedSkinAWP = "";
		else if (weaponId == "m3") g_szEquippedSkinM3 = "";
		g_szSkinApplyFeedback = "Скин сброшен на стандартный!";
	}
	else
	{
		snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"\n", weaponId.c_str(), skinId.c_str());
		if (weaponId == "knife") g_szEquippedSkinKnife = skinId;
		else if (weaponId == "ak47") g_szEquippedSkinAK47 = skinId;
		else if (weaponId == "m4a1") g_szEquippedSkinM4A1 = skinId;
		else if (weaponId == "deagle") g_szEquippedSkinDeagle = skinId;
		else if (weaponId == "famas") g_szEquippedSkinFamas = skinId;
		else if (weaponId == "usp") g_szEquippedSkinUSP = skinId;
		else if (weaponId == "glock18") g_szEquippedSkinGlock18 = skinId;
		else if (weaponId == "scout") g_szEquippedSkinScout = skinId;
		else if (weaponId == "awp") g_szEquippedSkinAWP = skinId;
		else if (weaponId == "m3") g_szEquippedSkinM3 = skinId;
		g_szSkinApplyFeedback = "Скин успешно установлен и применён!";
	}
	g_flSkinApplyFeedbackTime = ImGui::GetTime();
	gEngfuncs.pfnClientCmd(cmd);
	SaveSettings();
}

void MapMenu_SetAutoDeploy(bool enable)
{
	g_bSkinAutoDeploy = enable;
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "amx_skin_autodeploy %d\n", g_bSkinAutoDeploy ? 1 : 0);
	gEngfuncs.pfnClientCmd(cmd);
	SaveSettings();
}

void MapMenu_SetAutoKill(bool enable)
{
	g_bSkinAutoKill = enable;
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "amx_skin_autokill %d\n", g_bSkinAutoKill ? 1 : 0);
	gEngfuncs.pfnClientCmd(cmd);
	SaveSettings();
}

void MapMenu_ToggleAutoDeploy(void)
{
	MapMenu_SetAutoDeploy(!g_bSkinAutoDeploy);
}

void MapMenu_ToggleAutoKill(void)
{
	MapMenu_SetAutoKill(!g_bSkinAutoKill);
}

void MapMenu_LoadRotationMaps(void)
{
	g_RotationMaps.clear();

	// Primary: cstrike/addons/amxmodx/configs/csdm/maps.ini
	FILE* f = fopen("cstrike/addons/amxmodx/configs/csdm/maps.ini", "rt");
	if (!f)
	{
		// Fallback: mapcycle.txt
		f = fopen("cstrike/mapcycle.txt", "rt");
	}

	if (f)
	{
		char line[128];
		while (fgets(line, sizeof(line), f))
		{
			char* p = line;
			while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
			if (*p == 0 || *p == ';' || *p == '#' || *p == '/') continue;

			char* end = p + strlen(p) - 1;
			while (end > p && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n'))
			{
				*end = 0;
				end--;
			}

			if (strlen(p) > 0)
			{
				MapItem item;
				item.name = p;
				item.title = FormatMapTitle(item.name);
				item.textureId = 0;
				item.hasTexture = true;
				item.inRotation = true;
				g_RotationMaps.push_back(item);
			}
		}
		fclose(f);
	}
}

void MapMenu_ScanInstalledMaps(void)
{
	g_InstalledMaps.clear();

	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA("cstrike/maps/*.bsp", &fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				std::string filename = fd.cFileName;
				if (filename.length() > 4 && filename.substr(filename.length() - 4) == ".bsp")
				{
					std::string mapname = filename.substr(0, filename.length() - 4);
					MapItem item;
					item.name = mapname;
					item.title = FormatMapTitle(mapname);
					item.textureId = 0;
					item.hasTexture = true;

					bool inRot = false;
					for (const auto& rot : g_RotationMaps)
					{
						if (_stricmp(rot.name.c_str(), mapname.c_str()) == 0)
						{
							inRot = true;
							break;
						}
					}
					item.inRotation = inRot;
					g_InstalledMaps.push_back(item);
				}
			}
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}

	std::sort(g_InstalledMaps.begin(), g_InstalledMaps.end(), [](const MapItem& a, const MapItem& b) {
		return a.name < b.name;
	});
}

void MapMenu_AddMapToRotation(const std::string& mapName)
{
	for (const auto& m : g_RotationMaps)
	{
		if (_stricmp(m.name.c_str(), mapName.c_str()) == 0)
			return;
	}

	MapItem item;
	item.name = mapName;
	item.title = FormatMapTitle(mapName);
	item.textureId = GetMapTexture(mapName);
	item.hasTexture = true;
	item.inRotation = true;
	g_RotationMaps.push_back(item);

	for (auto& inst : g_InstalledMaps)
	{
		if (_stricmp(inst.name.c_str(), mapName.c_str()) == 0)
		{
			inst.inRotation = true;
			break;
		}
	}

	FILE* f = fopen("cstrike/addons/amxmodx/configs/csdm/maps.ini", "at");
	if (f)
	{
		fprintf(f, "%s\n", mapName.c_str());
		fclose(f);
	}

	gEngfuncs.pfnClientCmd("amx_csdm_reload_maps\n");
	gEngfuncs.pfnClientCmd("say /csdm_reload_maps\n");
}

void MapMenu_RemoveMapFromRotation(const std::string& mapName)
{
	for (auto it = g_RotationMaps.begin(); it != g_RotationMaps.end(); ++it)
	{
		if (_stricmp(it->name.c_str(), mapName.c_str()) == 0)
		{
			g_RotationMaps.erase(it);
			break;
		}
	}

	for (auto& inst : g_InstalledMaps)
	{
		if (_stricmp(inst.name.c_str(), mapName.c_str()) == 0)
		{
			inst.inRotation = false;
			break;
		}
	}

	FILE* f = fopen("cstrike/addons/amxmodx/configs/csdm/maps.ini", "wt");
	if (f)
	{
		for (const auto& m : g_RotationMaps)
		{
			fprintf(f, "%s\n", m.name.c_str());
		}
		fclose(f);
	}

	gEngfuncs.pfnClientCmd("amx_csdm_reload_maps\n");
	gEngfuncs.pfnClientCmd("say /csdm_reload_maps\n");
}

void MapMenu_SelectMap(const std::string& mapName)
{
	MapMenu_Close();

	char cmd[128];
	// Send single authoritative CSDM server change map command
	snprintf(cmd, sizeof(cmd), "amx_csdm_change_map \"%s\"\n", mapName.c_str());
	gEngfuncs.pfnClientCmd(cmd);

	if (gEngfuncs.Con_Printf)
	{
		gEngfuncs.Con_Printf("[MapMenu] Запуск смены карты на [%s]\n", mapName.c_str());
	}
}

void MapMenu_SetKeyBind(const std::string& keyName)
{
	if (keyName.empty() || keyName == "none")
	{
		g_CurrentBindKey = "";
		SaveSettings();
		return;
	}

	g_CurrentBindKey = keyName;
	SaveSettings();

	char cmd[128];
	snprintf(cmd, sizeof(cmd), "bind \"%s\" \"mapmenu\"\n", keyName.c_str());
	gEngfuncs.pfnClientCmd(cmd);

	if (gEngfuncs.Con_Printf)
	{
		gEngfuncs.Con_Printf("[MapMenu] Меню назначено на клавишу [%s]\n", keyName.c_str());
	}
}

static void Cmd_MapMenu_Toggle(void)
{
	MapMenu_Toggle();
}

static void Cmd_MapMenu_Empty(void)
{
}

static int __MsgFunc_SayText(const char *pszName, int iSize, void *pbuf)
{
	return g_pfnSayText ? g_pfnSayText(pszName, iSize, pbuf) : 0;
}

void MapMenu_Init(void)
{
	gEngfuncs.pfnAddCommand("mapmenu", Cmd_MapMenu_Toggle);
	gEngfuncs.pfnAddCommand("+mapmenu", Cmd_MapMenu_Toggle);
	gEngfuncs.pfnAddCommand("-mapmenu", Cmd_MapMenu_Empty);
	if (g_pMetaHookAPI)
	{
		g_pfnSayText = g_pMetaHookAPI->HookUserMsg("SayText", __MsgFunc_SayText);
	}

	LoadSettings();
	MapMenu_LoadRotationMaps();
	MapMenu_ScanInstalledMaps();
	MapMenu_InitWeapons();
	MapMenu_ScanWeaponSkins();

	MapMenuGUI_Init();
}

void MapMenu_VidInit(void)
{
	ModelRenderer_Shutdown();
	for (auto& pair : g_TextureCache)
	{
		if (pair.second)
		{
			GLuint tex = pair.second;
			glDeleteTextures(1, &tex);
		}
	}
	g_TextureCache.clear();

	for (auto& m : g_RotationMaps) m.textureId = 0;
	for (auto& m : g_InstalledMaps) m.textureId = 0;
	for (auto& w : g_PrimaryWeapons) w.textureId = 0;
	for (auto& w : g_SecondaryWeapons) w.textureId = 0;

	MapMenuGUI_VidInit();
}

void MapMenu_Redraw(float time, int intermission)
{
	if (!MapMenuGUI_IsOpen())
		return;

	if (!wglGetCurrentContext())
		return;

	// Load any missing textures for current maps only when menu is open!
	for (auto& m : g_RotationMaps)
	{
		if (m.textureId == 0)
		{
			m.textureId = GetMapTexture(m.name);
		}
	}

	for (auto& w : g_PrimaryWeapons)
	{
		if (w.textureId == 0)
		{
			w.textureId = LoadWeaponIconTexture(w.iconFile);
		}
	}

	for (auto& w : g_SecondaryWeapons)
	{
		if (w.textureId == 0)
		{
			w.textureId = LoadWeaponIconTexture(w.iconFile);
		}
	}

	MapMenuGUI_Render(time);
}

void MapMenu_Reset(void)
{
}

void MapMenu_Shutdown(void)
{
	ModelRenderer_Shutdown();
	MapMenuGUI_Shutdown();

	// Free textures
	for (auto& pair : g_TextureCache)
	{
		if (pair.second)
		{
			GLuint tex = pair.second;
			glDeleteTextures(1, &tex);
		}
	}
	g_TextureCache.clear();
}

bool MapMenu_IsOpen(void)
{
	return MapMenuGUI_IsOpen();
}

void MapMenu_Open(void)
{
	MapMenuGUI_Open();
}

void MapMenu_Close(void)
{
	MapMenuGUI_Close();
}

void MapMenu_Toggle(void)
{
	MapMenuGUI_Toggle();
}

int MapMenu_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	if (!down)
		return 0;

	// If waiting for key bind
	if (g_bWaitingForKeyBind && MapMenu_IsOpen())
	{
		if (keynum == 27) // ESC cancels
		{
			g_bWaitingForKeyBind = false;
			return 1;
		}

		char keyStr[32] = { 0 };
		if (keynum >= 'a' && keynum <= 'z')
		{
			snprintf(keyStr, sizeof(keyStr), "%c", (char)keynum);
		}
		else if (keynum >= '0' && keynum <= '9')
		{
			snprintf(keyStr, sizeof(keyStr), "%c", (char)keynum);
		}
		else if (keynum >= 135 && keynum <= 146) // F1..F12
		{
			snprintf(keyStr, sizeof(keyStr), "f%d", keynum - 134);
		}
		else
		{
			switch (keynum)
			{
			case 9:  snprintf(keyStr, sizeof(keyStr), "tab"); break;
			case 32: snprintf(keyStr, sizeof(keyStr), "space"); break;
			case 147: snprintf(keyStr, sizeof(keyStr), "ins"); break;
			case 148: snprintf(keyStr, sizeof(keyStr), "del"); break;
			case 149: snprintf(keyStr, sizeof(keyStr), "pgdn"); break;
			case 150: snprintf(keyStr, sizeof(keyStr), "pgup"); break;
			case 151: snprintf(keyStr, sizeof(keyStr), "home"); break;
			case 152: snprintf(keyStr, sizeof(keyStr), "end"); break;
			default: snprintf(keyStr, sizeof(keyStr), "k%d", keynum); break;
			}
		}

		if (strlen(keyStr) > 0)
		{
			MapMenu_SetKeyBind(keyStr);
			g_bWaitingForKeyBind = false;
			return 1;
		}
	}

	if (MapMenu_IsOpen())
	{
		if (keynum == 27) // ESC closes
		{
			MapMenu_Close();
			return 1;
		}
		return 1; // Block game actions while open
	}

	return 0;
}

void MapMenu_MouseEvent(int mstate)
{
	MapMenuGUI_MouseEvent(mstate);
}

void MapMenu_Accumulate(void)
{
	if (MapMenu_IsOpen())
	{
	}
}

void MapMenu_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (MapMenu_IsOpen() && cmd)
	{
		cmd->forwardmove = 0.0f;
		cmd->sidemove = 0.0f;
		cmd->upmove = 0.0f;
		cmd->buttons = 0;
		gEngfuncs.GetViewAngles(cmd->viewangles);
	}
}
