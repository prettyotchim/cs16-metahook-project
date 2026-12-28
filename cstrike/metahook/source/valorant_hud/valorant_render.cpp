#include <metahook.h>
#include <cvardef.h>
#include <cl_entity.h>
#include <triangleapi.h>
#include "valorant_hud.h"
#include "valorant_render.h"
#include "valorant_gui.h"
#include "valorant_stats.h"
#include "valorant_holo.h"
#include "plugins.h"
#include "imgui/imgui.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_opengl2.h"
#include <GL/gl.h>
#include <stdio.h>
#include <math.h>
#include <vector>
#include <algorithm>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

static bool ResolveExeValorantPath(const char* name, char* out, size_t outSize)
{
	char exePath[MAX_PATH] = { 0 };
	DWORD len = GetModuleFileNameA(NULL, exePath, MAX_PATH);
	if (len == 0 || len >= MAX_PATH)
		return false;
	char* lastSlash = strrchr(exePath, '\\');
	if (!lastSlash) lastSlash = strrchr(exePath, '/');
	if (!lastSlash) return false;
	*lastSlash = '\0';
	int n = snprintf(out, outSize, "%s\\cstrike\\metahook\\valorant\\%s", exePath, name);
	return (n > 0 && (size_t)n < outSize);
}

ImFont* g_pFontHugeBold = NULL;
ImFont* g_pFontMediumBold = NULL;
ImFont* g_pFontSmall = NULL;
ImFont* g_pFontTiny = NULL;

ImFont* g_pFontCS2Title = NULL;
ImFont* g_pFontCS2Sub = NULL;
ImFont* g_pFontCS2Header = NULL;
ImFont* g_pFontCS2Row = NULL;
ImFont* g_pFontCS2Digits = NULL;

// Dedicated CS2 End-of-Match Lineup Card Fonts
ImFont* g_pFontEndBigNum = NULL;
ImFont* g_pFontEndStatNum = NULL;
ImFont* g_pFontEndStatLbl = NULL;
ImFont* g_pFontEndName = NULL;
ImFont* g_pFontEndAward = NULL;
ImFont* g_pFontEndSub = NULL;

// Dedicated CS 1.6 Classic Olive VGUI2 Scoreboard Fonts (Tahoma, true screenH scaling)
static ImFont* g_pFontSBTitle   = NULL;
static ImFont* g_pFontSBTab     = NULL;
static ImFont* g_pFontSBHeader  = NULL;
static ImFont* g_pFontSBRow     = NULL;
static ImFont* g_pFontSBRowBold = NULL;
static ImFont* g_pFontSBSmall   = NULL;
static ImFont* g_pFontSBNum     = NULL;


static GLuint g_TexSakura = 0;
static GLuint g_TexBow = 0;
static GLuint g_TexHeart = 0;
static GLuint g_TexSparkle = 0;
static GLuint g_TexShield = 0;
static GLuint g_TexC4 = 0;
static GLuint g_TexHPLeft = 0;
static GLuint g_TexAmmoRight = 0;
static GLuint g_TexScoreHeader = 0;
static GLuint g_TexHeadshot = 0;
static GLuint g_TexHeadshotVal = 0;
static GLuint g_TexSnowBall = 0;
static GLuint g_TexSnowBomb = 0;
static GLuint g_TexSnowCocoa = 0;
static GLuint g_TexSnowFireworks = 0;
static GLuint g_TexSnowSnowman = 0;
static bool g_bTexturesLoaded = false;
static float g_flLastFontScale = -1.0f;
static float g_flLastEndFontScale = -1.0f;
ImFont* g_pFontKillfeed = NULL;

static GLuint TryLoadTexture(const char* name)
{
	char path[260];
	// Try standard relative paths
	snprintf(path, sizeof(path), "cstrike/metahook/valorant/%s", name);
	int w = 0, h = 0, ch = 0;
	unsigned char* data = stbi_load(path, &w, &h, &ch, 4);

	if (!data)
	{
		snprintf(path, sizeof(path), "metahook/valorant/%s", name);
		data = stbi_load(path, &w, &h, &ch, 4);
	}

	if (!data)
	{
		if (ResolveExeValorantPath(name, path, sizeof(path)))
			data = stbi_load(path, &w, &h, &ch, 4);
	}

	if (!data)
		return 0;

	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); // GL_CLAMP_TO_EDGE
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
	glBindTexture(GL_TEXTURE_2D, 0);

	stbi_image_free(data);
	return tex;
}

static void LoadHUDTextures(void)
{
	if (g_bTexturesLoaded)
		return;

	g_TexSakura = TryLoadTexture("sakura_blossom.png");
	g_TexBow = TryLoadTexture("bow_candy.png");
	g_TexHeart = TryLoadTexture("heart_charm.png");
	g_TexSparkle = TryLoadTexture("sparkle_star.png");
	g_TexShield = TryLoadTexture("shield_icon.png");
	g_TexC4 = TryLoadTexture("c4_icon.png");
	g_TexHPLeft = TryLoadTexture("valorant_hp_left.png");
	g_TexAmmoRight = TryLoadTexture("valorant_ammo_right.png");
	g_TexScoreHeader = TryLoadTexture("valorant_score.png");
	g_TexHeadshot = TryLoadTexture("valorant_headshot.png");
	g_TexHeadshotVal = TryLoadTexture("valorant_headshot_val.png");
	g_TexSnowBall = TryLoadTexture("snow_icon_ball.png");
	g_TexSnowBomb = TryLoadTexture("snow_icon_bomb.png");
	g_TexSnowCocoa = TryLoadTexture("snow_icon_cocoa.png");
	g_TexSnowFireworks = TryLoadTexture("snow_icon_fireworks.png");
	g_TexSnowSnowman = TryLoadTexture("snow_icon_snowman.png");

	g_bTexturesLoaded = true;
}

struct WeaponTexEntry
{
	char name[32];
	GLuint tex;
	int width;
	int height;
};

#define MAX_WEAPON_TEX 40
static WeaponTexEntry g_WeaponTexCache[MAX_WEAPON_TEX];
static int g_iWeaponTexCount = 0;

struct MapPreviewTexEntry
{
	char name[64];
	GLuint tex;
	int width;
	int height;
	bool attempted;
};

#define MAX_MAP_PREVIEW_TEX 16
static MapPreviewTexEntry g_MapPreviewCache[MAX_MAP_PREVIEW_TEX];
static int g_iMapPreviewCount = 0;

static void FreeHUDTextures(void)
{
	if (g_TexSakura) { glDeleteTextures(1, &g_TexSakura); g_TexSakura = 0; }
	if (g_TexBow) { glDeleteTextures(1, &g_TexBow); g_TexBow = 0; }
	if (g_TexHeart) { glDeleteTextures(1, &g_TexHeart); g_TexHeart = 0; }
	if (g_TexSparkle) { glDeleteTextures(1, &g_TexSparkle); g_TexSparkle = 0; }
	if (g_TexShield) { glDeleteTextures(1, &g_TexShield); g_TexShield = 0; }
	if (g_TexC4) { glDeleteTextures(1, &g_TexC4); g_TexC4 = 0; }
	if (g_TexHPLeft) { glDeleteTextures(1, &g_TexHPLeft); g_TexHPLeft = 0; }
	if (g_TexAmmoRight) { glDeleteTextures(1, &g_TexAmmoRight); g_TexAmmoRight = 0; }
	if (g_TexScoreHeader) { glDeleteTextures(1, &g_TexScoreHeader); g_TexScoreHeader = 0; }
	if (g_TexHeadshot) { glDeleteTextures(1, &g_TexHeadshot); g_TexHeadshot = 0; }
	if (g_TexHeadshotVal) { glDeleteTextures(1, &g_TexHeadshotVal); g_TexHeadshotVal = 0; }
	if (g_TexSnowBall) { glDeleteTextures(1, &g_TexSnowBall); g_TexSnowBall = 0; }
	if (g_TexSnowBomb) { glDeleteTextures(1, &g_TexSnowBomb); g_TexSnowBomb = 0; }
	if (g_TexSnowCocoa) { glDeleteTextures(1, &g_TexSnowCocoa); g_TexSnowCocoa = 0; }
	if (g_TexSnowFireworks) { glDeleteTextures(1, &g_TexSnowFireworks); g_TexSnowFireworks = 0; }
	if (g_TexSnowSnowman) { glDeleteTextures(1, &g_TexSnowSnowman); g_TexSnowSnowman = 0; }

	for (int i = 0; i < g_iWeaponTexCount; i++)
	{
		if (g_WeaponTexCache[i].tex)
		{
			glDeleteTextures(1, &g_WeaponTexCache[i].tex);
			g_WeaponTexCache[i].tex = 0;
		}
	}
	g_iWeaponTexCount = 0;

	for (int i = 0; i < g_iMapPreviewCount; i++)
	{
		if (g_MapPreviewCache[i].tex)
		{
			glDeleteTextures(1, &g_MapPreviewCache[i].tex);
			g_MapPreviewCache[i].tex = 0;
		}
	}
	g_iMapPreviewCount = 0;

	g_bTexturesLoaded = false;
}

static void LoadHUDHighResFonts(float scale, float endScale)
{
	if (fabsf(scale - g_flLastFontScale) < 0.05f &&
	    fabsf(endScale - g_flLastEndFontScale) < 0.05f &&
	    g_pFontHugeBold != NULL)
		return;

	g_flLastFontScale = scale;
	g_flLastEndFontScale = endScale;

	ImGuiIO& io = ImGui::GetIO();
	io.Fonts->Clear();

	ImFontConfig config;
	config.OversampleH = 3;
	config.OversampleV = 3;
	config.PixelSnapH = false;

	float hugeSize = 48.0f * scale;
	float medSize  = 22.0f * scale;
	float smlSize  = 14.0f * scale;
	float tinySize = 11.0f * scale;

	char exeValFont[MAX_PATH] = { 0 };
	bool hasExeValFont = ResolveExeValorantPath("Font_Valorant.ttf", exeValFont, sizeof(exeValFont));
	const char* valFontPaths[] = {
		"cstrike/metahook/valorant/Font_Valorant.ttf",
		"metahook/valorant/Font_Valorant.ttf",
		hasExeValFont ? exeValFont : "cstrike/metahook/valorant/Font_Valorant.ttf"
	};

	const char* pValFont = NULL;
	for (int i = 0; i < 3; i++) {
		FILE* f = fopen(valFontPaths[i], "rb");
		if (f) { fclose(f); pValFont = valFontPaths[i]; break; }
	}

	ImFontConfig mergeCyrillic;
	mergeCyrillic.MergeMode = true;
	mergeCyrillic.OversampleH = 2;
	mergeCyrillic.OversampleV = 2;

	if (pValFont)
	{
		g_pFontHugeBold = io.Fonts->AddFontFromFileTTF(pValFont, hugeSize, &config, io.Fonts->GetGlyphRangesDefault());
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", hugeSize, &mergeCyrillic, io.Fonts->GetGlyphRangesCyrillic());

		g_pFontMediumBold = io.Fonts->AddFontFromFileTTF(pValFont, medSize, &config, io.Fonts->GetGlyphRangesDefault());
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", medSize, &mergeCyrillic, io.Fonts->GetGlyphRangesCyrillic());

		g_pFontSmall = io.Fonts->AddFontFromFileTTF(pValFont, smlSize, &config, io.Fonts->GetGlyphRangesDefault());
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", smlSize, &mergeCyrillic, io.Fonts->GetGlyphRangesCyrillic());
	}
	else
	{
		g_pFontHugeBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", hugeSize, &config, io.Fonts->GetGlyphRangesCyrillic());
		g_pFontMediumBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", medSize, &config, io.Fonts->GetGlyphRangesCyrillic());
		g_pFontSmall = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", smlSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	}

	g_pFontTiny = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", tinySize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontTiny)
		g_pFontTiny = g_pFontSmall;

	g_pFontKillfeed = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 15.0f * scale, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontKillfeed)
		g_pFontKillfeed = g_pFontSmall;

	// Dedicated CS2 UI Fonts (Segoe UI Bold & Segoe UI Regular - crisp, beautiful Cyrillic & tabular numerals)
	g_pFontCS2Title  = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 22.0f * scale, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontCS2Title) g_pFontCS2Title = g_pFontMediumBold;

	g_pFontCS2Sub    = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf",  13.0f * scale, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontCS2Sub) g_pFontCS2Sub = g_pFontSmall;

	g_pFontCS2Header = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 12.5f * scale, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontCS2Header) g_pFontCS2Header = g_pFontTiny;

	g_pFontCS2Row    = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 15.0f * scale, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontCS2Row) g_pFontCS2Row = g_pFontSmall;

	g_pFontCS2Digits = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 15.5f * scale, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontCS2Digits) g_pFontCS2Digits = g_pFontSmall;

	// CS2 End-of-Match Lineup Card Fonts (rasterized from true screen height so 1080p/1440p/3K/4K are razor-sharp!)
	float es = endScale * 0.99f;
	if (es < 0.65f) es = 0.65f;
	if (es > 2.4f) es = 2.4f;

	ImFontConfig endCfg;
	endCfg.OversampleH = 2;
	endCfg.OversampleV = 2;
	endCfg.PixelSnapH = true;

	g_pFontEndBigNum = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf", 33.0f * es, &endCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontEndBigNum) g_pFontEndBigNum = g_pFontCS2Title;

	g_pFontEndStatNum = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf", 15.5f * es, &endCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontEndStatNum) g_pFontEndStatNum = g_pFontCS2Digits;

	g_pFontEndStatLbl = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 9.0f * es, &endCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontEndStatLbl) g_pFontEndStatLbl = g_pFontTiny;

	g_pFontEndName = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 18.8f * es, &endCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontEndName) g_pFontEndName = g_pFontCS2Row;

	g_pFontEndAward = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuiz.ttf", 14.8f * es, &endCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontEndAward) g_pFontEndAward = g_pFontCS2Row;

	g_pFontEndSub = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 12.4f * es, &endCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontEndSub) g_pFontEndSub = g_pFontCS2Sub;

	// Classic CS 1.6 VGUI2 Scoreboard Fonts (Tahoma / Tahoma Bold - crisp Cyrillic & tabular numbers)
	float sbs = endScale;
	if (sbs < 0.65f) sbs = 0.65f;
	if (sbs > 2.6f) sbs = 2.6f;

	ImFontConfig sbCfg;
	sbCfg.OversampleH = 2;
	sbCfg.OversampleV = 1;
	sbCfg.PixelSnapH = true;

	g_pFontSBTitle = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahomabd.ttf", 18.0f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBTitle) g_pFontSBTitle = g_pFontCS2Title;

	g_pFontSBTab = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahomabd.ttf", 15.0f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBTab) g_pFontSBTab = g_pFontCS2Header;

	g_pFontSBHeader = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahomabd.ttf", 13.5f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBHeader) g_pFontSBHeader = g_pFontCS2Header;

	g_pFontSBRow = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 16.5f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBRow) g_pFontSBRow = g_pFontCS2Row;

	g_pFontSBRowBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahomabd.ttf", 16.5f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBRowBold) g_pFontSBRowBold = g_pFontCS2Digits;

	g_pFontSBSmall = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 13.5f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBSmall) g_pFontSBSmall = g_pFontCS2Sub;

	g_pFontSBNum = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahomabd.ttf", 28.0f * sbs, &sbCfg, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSBNum) g_pFontSBNum = g_pFontSBTitle;

	ImGui_ImplOpenGL2_DestroyDeviceObjects();
	ImGui_ImplOpenGL2_CreateDeviceObjects();
}

void ValorantRender_Init(void)
{
}

void ValorantRender_VidInit(void)
{
	FreeHUDTextures();
	g_flLastFontScale = -1.0f;
	g_flLastEndFontScale = -1.0f;
}

void ValorantRender_Shutdown(void)
{
	FreeHUDTextures();
}

static GLuint GetWeaponTexture(const char* rawWpn, int* outW, int* outH)
{
	if (!rawWpn || !rawWpn[0])
		return 0;

	const char* wpnName = rawWpn;
	if (strncmp(wpnName, "weapon_", 7) == 0)
		wpnName += 7;

	for (int i = 0; i < g_iWeaponTexCount; i++)
	{
		if (stricmp(g_WeaponTexCache[i].name, wpnName) == 0)
		{
			if (outW) *outW = g_WeaponTexCache[i].width;
			if (outH) *outH = g_WeaponTexCache[i].height;
			return g_WeaponTexCache[i].tex;
		}
	}

	if (g_iWeaponTexCount >= MAX_WEAPON_TEX)
		return 0;

	char filename[64];
	snprintf(filename, sizeof(filename), "weapons/d_%s.png", wpnName);

	char path[260];
	snprintf(path, sizeof(path), "cstrike/metahook/valorant/%s", filename);
	int w = 0, h = 0, ch = 0;
	unsigned char* data = stbi_load(path, &w, &h, &ch, 4);
	if (!data)
	{
		snprintf(path, sizeof(path), "metahook/valorant/%s", filename);
		data = stbi_load(path, &w, &h, &ch, 4);
	}
	if (!data)
	{
		if (ResolveExeValorantPath(filename, path, sizeof(path)))
			data = stbi_load(path, &w, &h, &ch, 4);
	}

	// Fallback to skull if weapon not found
	if (!data)
	{
		snprintf(path, sizeof(path), "metahook/valorant/weapons/d_skull.png");
		data = stbi_load(path, &w, &h, &ch, 4);
	}

	if (!data)
		return 0;

	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
	glBindTexture(GL_TEXTURE_2D, 0);
	stbi_image_free(data);

	int idx = g_iWeaponTexCount++;
	strncpy(g_WeaponTexCache[idx].name, wpnName, 31);
	g_WeaponTexCache[idx].tex = tex;
	g_WeaponTexCache[idx].width = w;
	g_WeaponTexCache[idx].height = h;

	if (outW) *outW = w;
	if (outH) *outH = h;
	return tex;
}

// Draw Helpers
static inline ImU32 GetPinkColor(int a = 230)
{
	int r = vh_pink_r ? (int)vh_pink_r->value : 255;
	int g = vh_pink_g ? (int)vh_pink_g->value : 174;
	int b = vh_pink_b ? (int)vh_pink_b->value : 201;
	return IM_COL32(r, g, b, a);
}

static inline ImU32 GetAccentColor(int a = 230)
{
	int r = vh_accent_r ? (int)vh_accent_r->value : 0;
	int g = vh_accent_g ? (int)vh_accent_g->value : 245;
	int b = vh_accent_b ? (int)vh_accent_b->value : 212;
	return IM_COL32(r, g, b, a);
}

// 1. TOP MATCH BAR (1:1 Valorant Original)
static void DrawTopMatchBar(ImDrawList* drawList, float screenW, float scale, float curTime)
{
	if (!g_TexScoreHeader)
		return;

	float cx = screenW * 0.5f;
	float topY = 10.0f * scale;
	float headerW = 760.0f * scale;
	float headerH = headerW * (177.0f / 1675.0f); // ~80.3f * scale

	// 1:1 Authentic Valorant Match Header Texture
	drawList->AddImage((ImTextureID)(intptr_t)g_TexScoreHeader, ImVec2(cx - headerW * 0.5f, topY), ImVec2(cx + headerW * 0.5f, topY + headerH));

	// Timer text in authentic Valorant Font (centered in the timer capsule)
	char timerStr[32] = "1:45";
	if (g_HUDState.bombPlanted)
	{
		snprintf(timerStr, sizeof(timerStr), "C4");
	}
	else if (g_HUDState.roundTimeSeconds > 0 && g_HUDState.roundTimeSeconds <= 3600)
	{
		float elapsed = curTime - g_HUDState.roundTimeReceived;
		int remaining = g_HUDState.roundTimeSeconds - (int)elapsed;
		if (remaining < 0) remaining = 0;
		int mins = remaining / 60;
		int secs = remaining % 60;
		snprintf(timerStr, sizeof(timerStr), "%d:%02d", mins, secs);
	}

	ImU32 colWhite = IM_COL32(255, 255, 255, 255);
	ImU32 colRed = IM_COL32(255, 70, 90, 255);
	bool isWarning = (g_HUDState.bombPlanted || (g_HUDState.roundTimeSeconds > 0 && g_HUDState.roundTimeSeconds <= 10));
	ImU32 timerCol = isWarning ? colRed : colWhite;

	ImVec2 textSize = g_pFontMediumBold ? g_pFontMediumBold->CalcTextSizeA(g_pFontMediumBold->FontSize, FLT_MAX, 0.0f, timerStr) : ImVec2(40, 16);
	float timerY = topY + 7.0f * scale + (24.0f * scale - textSize.y) * 0.5f;
	drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(cx - textSize.x * 0.5f, timerY), timerCol, timerStr);

	// Team Scores in authentic Valorant Font (centered in texture round score boxes)
	float scoreCenterY = topY + (50.0f / 177.0f) * headerH;

	// Left Score (CT / Defenders green side)
	char sLeftStr[16];
	snprintf(sLeftStr, sizeof(sLeftStr), "%d", g_HUDState.scoreCT);
	ImVec2 slSize = g_pFontMediumBold ? g_pFontMediumBold->CalcTextSizeA(g_pFontMediumBold->FontSize, FLT_MAX, 0.0f, sLeftStr) : ImVec2(20, 16);
	float scoreLeftX = cx - (203.0f / 1675.0f) * headerW;
	drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(scoreLeftX - slSize.x * 0.5f, scoreCenterY - slSize.y * 0.5f), colWhite, sLeftStr);

	// Right Score (T / Attackers red side)
	char sRightStr[16];
	snprintf(sRightStr, sizeof(sRightStr), "%d", g_HUDState.scoreT);
	ImVec2 srSize = g_pFontMediumBold ? g_pFontMediumBold->CalcTextSizeA(g_pFontMediumBold->FontSize, FLT_MAX, 0.0f, sRightStr) : ImVec2(20, 16);
	float scoreRightX = cx + (203.0f / 1675.0f) * headerW;
	drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(scoreRightX - srSize.x * 0.5f, scoreCenterY - srSize.y * 0.5f), colWhite, sRightStr);
}

struct DMBarPlayer
{
	int index;
	char name[32];
	uint64 steamId;
	int kills;
	int deaths;
	bool isLocal;
	bool isBot;
};

// 1.1 DEATHMATCH TOP LEADERBOARD BAR (Continuous strip with Steam avatars, bot checks, and kills)
static void DrawDeathmatchTopBar(ImDrawList* drawList, float screenW, float scale, float curTime)
{
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	int localIndex = pLocal ? pLocal->index : 0;

	std::vector<DMBarPlayer> players;
	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(i, &info);
		if (!info.name || info.name[0] == '\0')
			continue;

		DMBarPlayer p;
		memset(&p, 0, sizeof(p));
		p.index = i;
		strncpy(p.name, info.name, sizeof(p.name) - 1);
		p.steamId = info.m_nSteamID;
		p.isLocal = (i == localIndex) || (info.thisplayer != 0);
		p.isBot = ValorantHUD_IsPlayerBot(i);

		const MatchPlayerStats& ms = ValorantStats_GetMatchStats(i);
		int frags = g_HUDState.players[i].frags;
		p.kills = (frags < 0) ? 0 : frags;
		int deaths = g_HUDState.players[i].deaths;
		p.deaths = (deaths < 0) ? 0 : deaths;

		players.push_back(p);
	}

	if (players.empty())
		return;

	// Dynamic sorting: highest kills on the left (descending)
	std::sort(players.begin(), players.end(), [](const DMBarPlayer& a, const DMBarPlayer& b) {
		if (a.kills != b.kills)
			return a.kills > b.kills;
		if (a.isLocal != b.isLocal)
			return a.isLocal > b.isLocal; // Local player prioritised on tie
		if (a.deaths != b.deaths)
			return a.deaths < b.deaths;   // Fewer deaths ranks higher on tie
		return a.index < b.index;         // Stable tiebreak
	});

	// At most 10 players fit in the row
	int numSlots = (int)players.size();
	if (numSlots > 10) numSlots = 10;

	// Geometry and positioning
	float cx = screenW * 0.5f;
	float topY = 8.0f * scale;

	float slotW = 44.0f * scale;
	float slotGap = 6.0f * scale;
	float avSize = 38.0f * scale;
	float sidePad = 22.0f * scale;

	float totalSlotsW = (float)numSlots * slotW + (float)(numSlots - 1) * slotGap;
	float barW = totalSlotsW + sidePad * 2.0f;
	float barH = 74.0f * scale;
	float barX = cx - barW * 0.5f;
	float barY = topY;

	// Valorant continuous bar background: chamfered bottom corners
	float cut = 10.0f * scale;
	ImVec2 poly[6] = {
		ImVec2(barX, barY),
		ImVec2(barX + barW, barY),
		ImVec2(barX + barW, barY + barH - cut),
		ImVec2(barX + barW - cut, barY + barH),
		ImVec2(barX + cut, barY + barH),
		ImVec2(barX, barY + barH - cut)
	};

	// Drop shadow
	ImVec2 shadowPoly[6];
	for (int j = 0; j < 6; j++) {
		shadowPoly[j] = ImVec2(poly[j].x, poly[j].y + 3.0f * scale);
	}
	drawList->AddConvexPolyFilled(shadowPoly, 6, IM_COL32(0, 0, 0, 105));

	// Dark slate frosted fill
	drawList->AddConvexPolyFilled(poly, 6, IM_COL32(14, 19, 28, 235));

	// Subtle border
	drawList->AddPolyline(poly, 6, IM_COL32(255, 255, 255, 38), ImDrawFlags_Closed, 1.0f * scale);

	// Thin top accent line with angled end notches (matching original Valorant style)
	float lineExt = 14.0f * scale;
	float lineY = barY - 1.0f * scale;
	drawList->AddLine(ImVec2(barX - lineExt, lineY), ImVec2(barX + barW + lineExt, lineY),
		IM_COL32(255, 255, 255, 110), 1.0f * scale);
	drawList->AddLine(ImVec2(barX - lineExt, lineY), ImVec2(barX - lineExt - 5.0f * scale, lineY + 5.0f * scale),
		IM_COL32(255, 255, 255, 110), 1.0f * scale);
	drawList->AddLine(ImVec2(barX + barW + lineExt, lineY), ImVec2(barX + barW + lineExt + 5.0f * scale, lineY + 5.0f * scale),
		IM_COL32(255, 255, 255, 110), 1.0f * scale);

	// Center bottom spike chevron accent
	float chevW = 10.0f * scale;
	float chevH = 6.0f * scale;
	float chevY = barY + barH;
	drawList->AddLine(ImVec2(cx - chevW, chevY), ImVec2(cx, chevY + chevH), IM_COL32(255, 255, 255, 90), 1.0f * scale);
	drawList->AddLine(ImVec2(cx + chevW, chevY), ImVec2(cx, chevY + chevH), IM_COL32(255, 255, 255, 90), 1.0f * scale);

	// Match timer badge underneath the central chevron at the bottom of the bar
	if (vh_dm_timer && vh_dm_timer->value > 0.0f)
	{
		char timerStr[32];
		int remaining = 0;
		bool isRetakeTimer = g_HUDState.retake.active;
		bool isUrgent = false;
		ImU32 colTimerOverride = 0;
		ImU32 colCapsuleBorder = IM_COL32(255, 255, 255, 45);

		if (isRetakeTimer)
		{
			float rElapsed = curTime - g_HUDState.retake.lastUpdateTime;
			if (rElapsed < 0.0f) rElapsed = 0.0f;
			float bombRem = (g_HUDState.retake.state == 1) ? (g_HUDState.retake.bombLeft - rElapsed) : g_HUDState.retake.bombLeft;
			if (bombRem < 0.0f) bombRem = 0.0f;

			if (g_HUDState.retake.state == 1)
			{
				if (bombRem < 10.0f)
				{
					snprintf(timerStr, sizeof(timerStr), "%.1f", bombRem);
					isUrgent = true;
					float pulse = 0.65f + 0.35f * sinf(curTime * 10.0f);
					colTimerOverride = IM_COL32(255, 75, 95, 255);
					colCapsuleBorder = IM_COL32(255, 75, 95, (int)(180.0f * pulse));
				}
				else
				{
					int sec = (int)ceilf(bombRem);
					snprintf(timerStr, sizeof(timerStr), "0:%02d", sec);
					colTimerOverride = IM_COL32(255, 210, 95, 250);
					colCapsuleBorder = IM_COL32(255, 190, 75, 95);
				}
			}
			else if (g_HUDState.retake.state == 2)
			{
				snprintf(timerStr, sizeof(timerStr), "END");
				colTimerOverride = IM_COL32(255, 215, 0, 240);
			}
			else
			{
				snprintf(timerStr, sizeof(timerStr), "0:25");
				colTimerOverride = IM_COL32(215, 228, 245, 235);
			}
		}
		else if (g_HUDState.bombPlanted)
		{
			snprintf(timerStr, sizeof(timerStr), "C4");
		}
		else if (g_HUDState.roundTimeSeconds > 0 && g_HUDState.roundTimeSeconds <= 3600)
		{
			float elapsed = curTime - g_HUDState.roundTimeReceived;
			remaining = g_HUDState.roundTimeSeconds - (int)elapsed;
			if (remaining < 0) remaining = 0;
			int mins = remaining / 60;
			int secs = remaining % 60;
			snprintf(timerStr, sizeof(timerStr), "%d:%02d", mins, secs);
		}
		else
		{
			// Fallback: check mp_timelimit if available
			float tl = 0.0f;
			cvar_t *pCvarTL = gEngfuncs.pfnGetCvarPointer("mp_timelimit");
			if (pCvarTL && pCvarTL->value > 0.0f)
				tl = pCvarTL->value * 60.0f;
			if (tl > 0.0f)
			{
				int rem = (int)(tl - curTime);
				if (rem < 0) rem = 0;
				int mins = rem / 60;
				int secs = rem % 60;
				snprintf(timerStr, sizeof(timerStr), "%d:%02d", mins, secs);
			}
			else
			{
				snprintf(timerStr, sizeof(timerStr), "10:00");
			}
		}

		float tCapsuleW = 64.0f * scale;
		float tCapsuleH = 21.0f * scale;
		float tCapsuleX = cx - tCapsuleW * 0.5f;
		float tCapsuleY = chevY + chevH + 2.0f * scale;

		// Drop shadow
		drawList->AddRectFilled(ImVec2(tCapsuleX, tCapsuleY + 2.0f * scale),
			ImVec2(tCapsuleX + tCapsuleW, tCapsuleY + tCapsuleH + 2.0f * scale),
			IM_COL32(0, 0, 0, 110), 4.0f * scale);

		// Dark frosted fill (subtle crimson tint when Retake C4 < 10s)
		ImU32 colCapsuleBg = isUrgent ? IM_COL32(36, 14, 20, 240) : IM_COL32(14, 19, 28, 235);
		drawList->AddRectFilled(ImVec2(tCapsuleX, tCapsuleY),
			ImVec2(tCapsuleX + tCapsuleW, tCapsuleY + tCapsuleH),
			colCapsuleBg, 4.0f * scale);

		// Subtle border
		drawList->AddRect(ImVec2(tCapsuleX, tCapsuleY),
			ImVec2(tCapsuleX + tCapsuleW, tCapsuleY + tCapsuleH),
			colCapsuleBorder, 4.0f * scale, 0, 1.0f * scale);

		// Subtle connector tick from chevron tip to the timer capsule
		drawList->AddLine(ImVec2(cx, chevY + chevH), ImVec2(cx, tCapsuleY),
			IM_COL32(255, 255, 255, 80), 1.0f * scale);

		ImFont* fTimer = g_pFontCS2Digits ? g_pFontCS2Digits : (g_pFontMediumBold ? g_pFontMediumBold : g_pFontSmall);
		if (fTimer)
		{
			ImVec2 tSz = fTimer->CalcTextSizeA(fTimer->FontSize, FLT_MAX, 0.0f, timerStr);
			ImU32 colTimer = colTimerOverride ? colTimerOverride
				: ((remaining <= 10 && !g_HUDState.bombPlanted && g_HUDState.roundTimeSeconds > 0 && g_HUDState.roundTimeSeconds <= 3600)
					? IM_COL32(255, 75, 95, 255) : IM_COL32(235, 240, 250, 240));
			drawList->AddText(fTimer, fTimer->FontSize,
				ImVec2(cx - tSz.x * 0.5f, tCapsuleY + (tCapsuleH - tSz.y) * 0.5f), colTimer, timerStr);
		}
	}

	ImFont* fDigits = g_pFontCS2Digits ? g_pFontCS2Digits : (g_pFontMediumBold ? g_pFontMediumBold : g_pFontSmall);
	ImFont* fQ = g_pFontMediumBold ? g_pFontMediumBold : g_pFontSmall;
	ImFont* fTiny = g_pFontTiny ? g_pFontTiny : g_pFontSmall;

	// Draw top players slots (max 10)
	for (int i = 0; i < numSlots; i++)
	{
		const DMBarPlayer& p = players[i];
		float slotX = barX + sidePad + (float)i * (slotW + slotGap);
		float avX = slotX + (slotW - avSize) * 0.5f;
		float avY = barY + 8.0f * scale;

		// Slot background
		if (p.isLocal)
		{
			// Golden highlight for the local player's column
			drawList->AddRectFilled(ImVec2(slotX, barY + 5.0f * scale),
				ImVec2(slotX + slotW, barY + barH - 5.0f * scale),
				IM_COL32(255, 215, 0, 26), 4.0f * scale);
			drawList->AddRect(ImVec2(slotX, barY + 5.0f * scale),
				ImVec2(slotX + slotW, barY + barH - 5.0f * scale),
				IM_COL32(255, 215, 0, 60), 4.0f * scale, 0, 1.0f * scale);
		}
		else
		{
			drawList->AddRectFilled(ImVec2(slotX, barY + 5.0f * scale),
				ImVec2(slotX + slotW, barY + barH - 5.0f * scale),
				IM_COL32(20, 26, 38, 110), 4.0f * scale);
		}

		// Bot & Steam Avatar verification
		bool isBotDetected = false;
		GLuint avTex = ValorantHUD_GetPlayerAvatar(p.index, &isBotDetected);
		bool isBot = p.isBot || isBotDetected;

		if (isBot)
		{
			// Default Steam Bot avatar: neutral gray background, white '?' and 'BOT' underneath
			drawList->AddRectFilled(ImVec2(avX, avY), ImVec2(avX + avSize, avY + avSize),
				IM_COL32(75, 82, 94, 255), 4.0f * scale);

			// White Question mark '?'
			if (fQ)
			{
				ImVec2 qSz = fQ->CalcTextSizeA(fQ->FontSize, FLT_MAX, 0.0f, "?");
				float qX = avX + (avSize - qSz.x) * 0.5f;
				float qY = avY + 2.0f * scale;
				drawList->AddText(fQ, fQ->FontSize, ImVec2(qX, qY), IM_COL32(225, 230, 240, 255), "?");
			}

			// Text 'BOT' under question mark on the avatar
			if (fTiny)
			{
				ImVec2 bSz = fTiny->CalcTextSizeA(fTiny->FontSize, FLT_MAX, 0.0f, "BOT");
				float bX = avX + (avSize - bSz.x) * 0.5f;
				float bY = avY + avSize - bSz.y - 2.5f * scale;
				drawList->AddText(fTiny, fTiny->FontSize, ImVec2(bX, bY), IM_COL32(215, 222, 232, 255), "BOT");
			}
		}
		else
		{
			// Real human player with authentic Steam avatar
			if (avTex != 0)
			{
				drawList->AddImageRounded((ImTextureID)(intptr_t)avTex,
					ImVec2(avX, avY), ImVec2(avX + avSize, avY + avSize),
					ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), 4.0f * scale);
			}
			else
			{
				// Real human player whose avatar is currently loading from Steam
				drawList->AddRectFilled(ImVec2(avX, avY), ImVec2(avX + avSize, avY + avSize),
					IM_COL32(75, 82, 94, 255), 4.0f * scale);
				if (fQ)
				{
					ImVec2 qSz = fQ->CalcTextSizeA(fQ->FontSize, FLT_MAX, 0.0f, "?");
					float qX = avX + (avSize - qSz.x) * 0.5f;
					float qY = avY + (avSize - qSz.y) * 0.5f;
					drawList->AddText(fQ, fQ->FontSize, ImVec2(qX, qY), IM_COL32(225, 230, 240, 255), "?");
				}
			}
		}

		// Avatar Frame: Yellow border for local player!
		if (p.isLocal)
		{
			// Bright gold / yellow border for local player
			drawList->AddRect(ImVec2(avX, avY), ImVec2(avX + avSize, avY + avSize),
				IM_COL32(255, 215, 0, 255), 4.0f * scale, 0, 2.0f * scale);
			// Soft outer golden glow
			drawList->AddRect(ImVec2(avX - 1.5f * scale, avY - 1.5f * scale),
				ImVec2(avX + avSize + 1.5f * scale, avY + avSize + 1.5f * scale),
				IM_COL32(255, 215, 0, 90), 5.0f * scale, 0, 1.0f * scale);
		}
		else
		{
			drawList->AddRect(ImVec2(avX, avY), ImVec2(avX + avSize, avY + avSize),
				IM_COL32(255, 255, 255, 45), 4.0f * scale, 0, 1.0f * scale);
		}

		// Kills count under avatar ("просто число")
		char szKills[16];
		snprintf(szKills, sizeof(szKills), "%d", p.kills);
		if (fDigits)
		{
			ImVec2 kSz = fDigits->CalcTextSizeA(fDigits->FontSize, FLT_MAX, 0.0f, szKills);
			float kX = slotX + (slotW - kSz.x) * 0.5f;
			float kY = avY + avSize + 4.0f * scale;

			ImU32 colKills = p.isLocal ? IM_COL32(255, 220, 60, 255) : IM_COL32(240, 245, 255, 255);
			drawList->AddText(fDigits, fDigits->FontSize, ImVec2(kX, kY), colKills, szKills);
		}
	}
}

// 2. CIRCULAR MINIMAP / RADAR (TOP LEFT)
static void DrawCircularMinimap(ImDrawList* drawList, float scale, float curTime)
{
	if (!vh_minimap || vh_minimap->value <= 0.0f)
		return;

	float baseRadius = vh_minimap_size ? vh_minimap_size->value : 115.0f;
	float radR = baseRadius * scale;
	float marginX = 20.0f;
	float marginY = 20.0f;
	float radCX = marginX + radR;
	float radCY = marginY + radR;

	ImU32 colDarkDisc = IM_COL32(15, 18, 28, 220);
	ImU32 colPinkLine = GetPinkColor(240);
	ImU32 colGrid = GetPinkColor(50);
	ImU32 colWhite = IM_COL32(255, 255, 255, 255);
	ImU32 colTeammate = IM_COL32(0, 245, 212, 230);
	ImU32 colHostile = IM_COL32(255, 75, 100, 240);

	// Radar disc
	drawList->AddCircleFilled(ImVec2(radCX, radCY), radR, colDarkDisc, 64);
	drawList->AddCircle(ImVec2(radCX, radCY), radR, colPinkLine, 64, 1.5f * scale);

	// Tactical grid
	drawList->AddCircle(ImVec2(radCX, radCY), radR * 0.55f, colGrid, 48, 1.0f * scale);
	drawList->AddLine(ImVec2(radCX - radR * 0.9f, radCY), ImVec2(radCX + radR * 0.9f, radCY), colGrid, 1.0f);
	drawList->AddLine(ImVec2(radCX, radCY - radR * 0.9f), ImVec2(radCX, radCY + radR * 0.9f), colGrid, 1.0f);

	// Local player arrow in center
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	float playerYaw = 0.0f;
	if (pLocal)
	{
		float viewAngles[3];
		gEngfuncs.GetViewAngles(viewAngles);
		playerYaw = viewAngles[1];
	}

	float radYaw = (playerYaw - 90.0f) * (3.14159265f / 180.0f);
	float tipX = radCX + cosf(radYaw) * (14.0f * scale);
	float tipY = radCY + sinf(radYaw) * (14.0f * scale);
	float backLX = radCX + cosf(radYaw + 2.5f) * (10.0f * scale);
	float backLY = radCY + sinf(radYaw + 2.5f) * (10.0f * scale);
	float backRX = radCX + cosf(radYaw - 2.5f) * (10.0f * scale);
	float backRY = radCY - sinf(radYaw - 2.5f) * (10.0f * scale);

	drawList->AddTriangleFilled(ImVec2(tipX, tipY), ImVec2(backLX, backLY), ImVec2(backRX, backRY), colWhite);

	// Radar Blips
	float radarZoom = (vh_minimap_zoom && vh_minimap_zoom->value > 0.1f) ? vh_minimap_zoom->value : 1.0f;
	float radarScale = (radR / 2500.0f) * radarZoom;

	if (pLocal)
	{
		for (int i = 1; i < MAX_PLAYERS; i++)
		{
			if (i == pLocal->index) continue;
			if (!g_HUDState.players[i].active || !g_HUDState.players[i].alive) continue;

			float dx = g_HUDState.players[i].origin[0] - pLocal->origin[0];
			float dy = g_HUDState.players[i].origin[1] - pLocal->origin[1];

			float rotAng = -playerYaw * (3.14159265f / 180.0f);
			float rotX = dx * cosf(rotAng) - dy * sinf(rotAng);
			float rotY = dx * sinf(rotAng) + dy * cosf(rotAng);

			float blipX = radCX + rotY * radarScale;
			float blipY = radCY - rotX * radarScale;

			float distSq = (blipX - radCX)*(blipX - radCX) + (blipY - radCY)*(blipY - radCY);
			if (distSq > (radR - 6.0f * scale)*(radR - 6.0f * scale))
				continue;

			bool isTeammate = (g_HUDState.players[i].team == g_HUDState.players[pLocal->index].team);
			if (isTeammate)
			{
				drawList->AddCircleFilled(ImVec2(blipX, blipY), 4.5f * scale, colTeammate, 16);
				drawList->AddCircle(ImVec2(blipX, blipY), 4.5f * scale, colWhite, 16, 1.0f);
			}
			else
			{
				float ds = 5.0f * scale;
				ImVec2 diamond[4] = {
					ImVec2(blipX, blipY - ds),
					ImVec2(blipX + ds, blipY),
					ImVec2(blipX, blipY + ds),
					ImVec2(blipX - ds, blipY)
				};
				drawList->AddConvexPolyFilled(diamond, 4, colHostile);
			}
		}
	}
}

// 3. BOTTOM-LEFT HEALTH & SHIELD (1:1 Valorant Original)
static void DrawBottomLeftHealth(ImDrawList* drawList, float screenH, float scale, float curTime)
{
	if (!g_TexHPLeft)
		return;

	float hpX = 40.0f * scale;
	float frameW = 295.0f * scale;
	float frameH = frameW * (83.0f / 307.0f); // ~79.8f * scale
	float frameBottom = screenH - 25.0f;
	float imgTop = frameBottom - frameH;
	float hpY = frameBottom - 12.0f * scale;

	// Draw authentic 1:1 Valorant Left Vector Frame (Hexagon Shield + Health Lines + Angled Ramp)
	drawList->AddImage((ImTextureID)(intptr_t)g_TexHPLeft, ImVec2(hpX, imgTop), ImVec2(hpX + frameW, hpY + 12.0f * scale));

	int hp = g_HUDState.health;
	if (hp < 0) hp = 0;
	int armor = g_HUDState.armor;
	if (armor < 0) armor = 0;

	ImU32 colWhite = IM_COL32(255, 255, 255, 255);
	ImU32 colCyan = IM_COL32(0, 245, 212, 240);

	// Armor numeral centered inside the cyan hexagonal shield (texture shield center: 50/614, 95.5/166)
	char armStr[16];
	snprintf(armStr, sizeof(armStr), "%d", armor);
	ImVec2 armSize = g_pFontMediumBold ? g_pFontMediumBold->CalcTextSizeA(g_pFontMediumBold->FontSize, FLT_MAX, 0.0f, armStr) : ImVec2(20, 16);
	float armCenterX = hpX + (50.0f / 614.0f) * frameW;
	float armCenterY = imgTop + (95.5f / 166.0f) * frameH;
	drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(armCenterX - armSize.x * 0.5f, armCenterY - armSize.y * 0.5f), colWhite, armStr);

	// Health numeral in large bold Valorant Font (sits directly above bottom baseline and health bar)
	char hpStr[16];
	snprintf(hpStr, sizeof(hpStr), "%d", hp);
	ImVec2 hpSize = g_pFontHugeBold ? g_pFontHugeBold->CalcTextSizeA(g_pFontHugeBold->FontSize, FLT_MAX, 0.0f, hpStr) : ImVec2(50, 36);
	float hpBaselineY = hpY + 12.0f * scale;
	float hpNumX = hpX + (125.0f / 614.0f) * frameW;
	float hpNumY = hpBaselineY - hpSize.y - 6.0f * scale;

	// Shadow
	drawList->AddText(g_pFontHugeBold, g_pFontHugeBold->FontSize, ImVec2(hpNumX + 2.0f * scale, hpNumY + 2.0f * scale), IM_COL32(0, 0, 0, 180), hpStr);
	// Text
	drawList->AddText(g_pFontHugeBold, g_pFontHugeBold->FontSize, ImVec2(hpNumX, hpNumY), colWhite, hpStr);

	// Health bar fill along the bottom horizontal line of the texture
	float barX = hpX + 60.0f * scale;
	float barY = hpY + 4.0f * scale;
	float barMaxLen = 85.0f * scale;
	float barH = 5.0f * scale;

	float pct = (float)hp / 100.0f;
	if (pct > 1.0f) pct = 1.0f;
	if (pct > 0.0f)
	{
		float fillLen = barMaxLen * pct;
		drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + fillLen, barY + barH), colCyan);
	}
}

// 4. BOTTOM-RIGHT WEAPON & AMMO & CASH (1:1 Valorant Original)
static void DrawBottomRightAmmo(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	if (!g_TexAmmoRight)
		return;

	float offsetX = (vh_ammo_offset_x ? vh_ammo_offset_x->value : 0.0f) * scale;
	float frameW = 295.0f * scale;
	float frameH = frameW * (83.0f / 307.0f); // ~79.8f * scale
	float frameBottom = screenH - 25.0f;
	float imgTop = frameBottom - frameH;
	float ammoY = frameBottom - 12.0f * scale;
	float ammoX = screenW - frameW - 40.0f * scale - offsetX;

	// Draw authentic 1:1 Valorant Right Vector Frame (Angled Ramp + Ammo Lines + 3 Bullets)
	drawList->AddImage((ImTextureID)(intptr_t)g_TexAmmoRight, ImVec2(ammoX, imgTop), ImVec2(ammoX + frameW, ammoY + 12.0f * scale));

	ImU32 colWhite = IM_COL32(255, 255, 255, 255);
	ImU32 colCyan = IM_COL32(0, 245, 212, 240);
	ImU32 colGreenCash = IM_COL32(110, 245, 170, 240);
	ImU32 colGraySubtle = IM_COL32(160, 175, 195, 220);

	// Weapon Name & Money above the frame
	char moneyStr[32];
	snprintf(moneyStr, sizeof(moneyStr), "$ %d", g_HUDState.money);
	drawList->AddText(g_pFontSmall, g_pFontSmall->FontSize, ImVec2(ammoX + 110.0f * scale, imgTop - 18.0f * scale), colGreenCash, moneyStr);
	drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(ammoX + 110.0f * scale, imgTop + 2.0f * scale), colWhite, g_HUDState.weaponName);

	// Ammo Numbers in authentic Valorant Font (sits directly above bottom baseline and ammo bar)
	char clipStr[16] = "-";
	char rsvStr[16] = "";
	if (g_HUDState.clip >= 0)
	{
		snprintf(clipStr, sizeof(clipStr), "%d", g_HUDState.clip);
		snprintf(rsvStr, sizeof(rsvStr), "/ %d", g_HUDState.ammoReserve);
	}

	ImVec2 clipSize = g_pFontHugeBold ? g_pFontHugeBold->CalcTextSizeA(g_pFontHugeBold->FontSize, FLT_MAX, 0.0f, clipStr) : ImVec2(30, 24);
	ImVec2 rsvSize = (rsvStr[0] && g_pFontMediumBold) ? g_pFontMediumBold->CalcTextSizeA(g_pFontMediumBold->FontSize, FLT_MAX, 0.0f, rsvStr) : ImVec2(0, 0);

	float ammoBaselineY = ammoY + 12.0f * scale;
	// 3 bullets sit on the far right of the texture between (ammoX + frameW - 35) and (ammoX + frameW - 10)
	// Position reserve text cleanly to the left of the bullets without overlapping
	float rsvX = ammoX + frameW - 40.0f * scale - rsvSize.x;
	float rsvY = ammoBaselineY - rsvSize.y - 8.0f * scale;

	// Position clip text cleanly to the left of the reserve text
	float clipX = (rsvStr[0] ? rsvX : (ammoX + frameW - 40.0f * scale)) - clipSize.x - 10.0f * scale;
	float clipY = ammoBaselineY - clipSize.y - 6.0f * scale;

	// Shadow
	drawList->AddText(g_pFontHugeBold, g_pFontHugeBold->FontSize, ImVec2(clipX + 2.0f * scale, clipY + 2.0f * scale), IM_COL32(0, 0, 0, 180), clipStr);
	// Text
	drawList->AddText(g_pFontHugeBold, g_pFontHugeBold->FontSize, ImVec2(clipX, clipY), colWhite, clipStr);

	if (rsvStr[0])
	{
		drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(rsvX + 1.0f * scale, rsvY + 1.0f * scale), IM_COL32(0, 0, 0, 180), rsvStr);
		drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(rsvX, rsvY), IM_COL32(215, 230, 250, 255), rsvStr);
	}

	// Ammo bar fill along the bottom horizontal line of the texture
	float barX = ammoX + 155.0f * scale;
	float barY = ammoY + 4.0f * scale;
	float barMaxLen = 85.0f * scale;
	float barH = 5.0f * scale;

	drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barMaxLen, barY + barH), colCyan);
}

static void ExpandSlantedCard(const ImVec2 base[4], float padX, float padY, float slantRatio, ImVec2 out[4])
{
	float dxSlant = padY * slantRatio;
	out[0] = ImVec2(base[0].x - padX + dxSlant, base[0].y - padY);
	out[1] = ImVec2(base[1].x + padX + dxSlant, base[1].y - padY);
	out[2] = ImVec2(base[2].x + padX - dxSlant, base[2].y + padY);
	out[3] = ImVec2(base[3].x - padX - dxSlant, base[3].y + padY);
}

static ImVec2 SampleSlantedPerimeter(const ImVec2 poly[4], const float segLen[4], float perim, float u)
{
	float d = fmodf(u, 1.0f);
	if (d < 0.0f) d += 1.0f;
	d *= perim;

	for (int e = 0; e < 4; ++e)
	{
		if (d <= segLen[e] || e == 3)
		{
			float len = (segLen[e] > 0.001f) ? segLen[e] : 1.0f;
			float t = d / len;
			if (t < 0.0f) t = 0.0f;
			if (t > 1.0f) t = 1.0f;
			const ImVec2& a = poly[e];
			const ImVec2& b = poly[(e + 1) & 3];
			return ImVec2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
		}
		d -= segLen[e];
	}
	return poly[0];
}

static int FindPerimeterEdge(const float segLen[4], float perim, float u)
{
	float d = fmodf(u, 1.0f);
	if (d < 0.0f) d += 1.0f;
	d *= perim;

	for (int e = 0; e < 4; ++e)
	{
		if (d <= segLen[e] || e == 3)
			return e;
		d -= segLen[e];
	}
	return 0;
}

static void DrawSlantedFlameArc(ImDrawList* drawList, const ImVec2 poly[4], const float segLen[4],
                                float perim, float headU, float arcFrac, float scale, float alpha, float pulse)
{
	const int NUM_SEGS = 10;
	for (int s = 0; s < NUM_SEGS; ++s)
	{
		float f0 = (float)s / (float)NUM_SEGS;
		float f1 = (float)(s + 1) / (float)NUM_SEGS;
		// f = 0 is tail, f = 1 is bright leading flame tip
		float u0 = headU - (1.0f - f0) * arcFrac;
		float u1 = headU - (1.0f - f1) * arcFrac;

		float glow = f1 * f1;
		int r = 255;
		int g = (int)(110.0f + 135.0f * glow);
		int b = (int)(25.0f + 145.0f * glow * glow);
		int a = (int)(alpha * (55.0f + 195.0f * f1) * (0.85f + 0.15f * pulse));
		if (a > 255) a = 255;
		float thick = (1.6f + 1.15f * f1) * scale;
		ImU32 col = IM_COL32(r, g, b, a);

		ImVec2 p0 = SampleSlantedPerimeter(poly, segLen, perim, u0);
		ImVec2 p1 = SampleSlantedPerimeter(poly, segLen, perim, u1);
		int e0 = FindPerimeterEdge(segLen, perim, u0);
		int e1 = FindPerimeterEdge(segLen, perim, u1);
		if (e0 == e1)
		{
			drawList->AddLine(p0, p1, col, thick);
		}
		else
		{
			ImVec2 corner = poly[(e0 + 1) & 3];
			drawList->AddLine(p0, corner, col, thick);
			drawList->AddLine(corner, p1, col, thick);
		}
	}
}

static void DrawPvPKillFireEmbers(ImDrawList* drawList, float topLeftX, float topRightX, float topY,
                                  float scale, float curTime, float seed, float alpha)
{
	const int NUM_EMBERS = 6;
	float spanW = topRightX - topLeftX;
	if (spanW <= 10.0f) return;

	for (int k = 0; k < NUM_EMBERS; ++k)
	{
		float fk = (float)k;
		float period = 0.88f + 0.11f * fmodf(fk * 1.73f, 4.0f);
		float phase = fmodf((curTime + seed * 0.41f + fk * 0.29f) / period, 1.0f);
		if (phase < 0.0f) phase += 1.0f;

		float baseU = 0.08f + 0.84f * ((fk + 0.5f) / (float)NUM_EMBERS);
		float sway = sinf(phase * 6.28318f + seed + fk * 2.1f) * 3.0f * scale;
		float rise = (1.5f + phase * 9.5f) * scale;
		float ex = topLeftX + baseU * spanW + sway;
		float ey = topY - rise;

		if (ey < 2.0f) continue;

		// Soft birth and fade-out, plus gentle edge fade if near very top of screen
		float lifeAlpha = sinf(phase * 3.14159f);
		if (ey < 8.0f)
			lifeAlpha *= (ey - 2.0f) / 6.0f;
		float finalA = alpha * lifeAlpha;
		if (finalA <= 0.04f) continue;

		int r = 255;
		int g = (int)(228.0f - 125.0f * phase);
		int b = (int)(120.0f * (1.0f - phase) * (1.0f - phase));
		float radius = (1.9f - 1.1f * phase) * scale;

		drawList->AddCircleFilled(ImVec2(ex, ey), radius * 1.9f, IM_COL32(255, 105, 25, (int)(finalA * 72.0f)), 8);
		drawList->AddCircleFilled(ImVec2(ex, ey), radius, IM_COL32(r, g, b, (int)(finalA * 225.0f)), 8);
	}
}

// 5. KILL FEED (TOP RIGHT) - Valorant 1:1 Chevron Design & Steam Avatars
static void DrawKillFeed(ImDrawList* drawList, float screenW, float scale, float curTime)
{
	if (!vh_killfeed || vh_killfeed->value <= 0.0f)
		return;

	float cardH = 34.0f * scale;
	float cardW = 390.0f * scale;
	float slant = 9.0f * scale; // 45° slant on outer edges matching the streak badge
	float slantRatio = (cardH > 0.001f) ? (slant / cardH) : 0.0f;
	float chevronW = 8.0f * scale;
	float startX = screenW - cardW - 20.0f;
	float startY = 22.0f;

	int maxNotices = (vh_killfeed_max && vh_killfeed_max->value >= 3.0f) ? (int)vh_killfeed_max->value : 5;
	if (maxNotices > g_HUDState.killNoticeCount)
		maxNotices = g_HUDState.killNoticeCount;

	if (!vh_killfeed_time && gEngfuncs.pfnGetCvarPointer)
		vh_killfeed_time = gEngfuncs.pfnGetCvarPointer("vh_killfeed_time");
	if (!vh_killfeed_pvp_highlight && gEngfuncs.pfnGetCvarPointer)
		vh_killfeed_pvp_highlight = gEngfuncs.pfnGetCvarPointer("vh_killfeed_pvp_highlight");

	bool bPvPEnabled = (!vh_killfeed_pvp_highlight || vh_killfeed_pvp_highlight->value > 0.0f);
	float maxLife = (vh_killfeed_time && vh_killfeed_time->value > 0.5f) ? vh_killfeed_time->value : 5.0f;

	// Draw bottom-to-top so newer kill rows sit cleanly above any subtle glow/embers of older rows
	for (int i = maxNotices - 1; i >= 0; i--)
	{
		const ValorantKillNotice& notice = g_HUDState.killNotices[i];
		float age = curTime - notice.timestamp;
		if (age > maxLife) continue;

		float alpha = 1.0f;
		if (age > maxLife - 0.8f)
			alpha = (maxLife - age) / 0.8f;
		if (alpha <= 0.01f) continue;

		// Slide-in animation from right on birth
		float slideOffset = 0.0f;
		if (age < 0.15f)
			slideOffset = (1.0f - (age / 0.15f)) * 35.0f * scale;

		float rowX = startX + slideOffset;
		float cy = startY + i * (cardH + 5.0f * scale);

		bool isPvP = (!notice.isKillerBot && !notice.isVictimBot &&
		              notice.killerId > 0 && notice.victimId > 0 &&
		              notice.killerId != notice.victimId);
		bool bShowPvP = (bPvPEnabled && isPvP);

		ImVec2 cardPoly[4] = {
			ImVec2(rowX + slant, cy),
			ImVec2(rowX + cardW, cy),
			ImVec2(rowX + cardW - slant, cy + cardH),
			ImVec2(rowX, cy + cardH)
		};

		float pvpPulse = 1.0f;
		if (bShowPvP)
		{
			float waveA = sinf(curTime * 4.4f + (float)i * 1.37f + notice.timestamp * 1.7f);
			float waveB = 0.78f + 0.22f * sinf(curTime * 10.6f + notice.timestamp * 3.1f);
			pvpPulse = 0.80f + 0.20f * waveA * waveB;

			// Soft double slanted fiery aura behind the card (matching the ACE badge glow aesthetic)
			ImVec2 auraOuter[4];
			ImVec2 auraInner[4];
			ExpandSlantedCard(cardPoly, 4.6f * scale, 2.6f * scale, slantRatio, auraOuter);
			ExpandSlantedCard(cardPoly, 2.4f * scale, 1.5f * scale, slantRatio, auraInner);
			drawList->AddConvexPolyFilled(auraOuter, 4, IM_COL32(255, 65, 20, (int)(alpha * pvpPulse * 46.0f)));
			drawList->AddConvexPolyFilled(auraInner, 4, IM_COL32(255, 145, 32, (int)(alpha * pvpPulse * 78.0f)));

			// Minimal rising ember sparks along the top edge (behind newer rows above)
			DrawPvPKillFireEmbers(drawList, cardPoly[0].x, cardPoly[1].x, cy, scale, curTime, notice.timestamp + (float)i * 0.7f, alpha);
		}

		// Colors
		float cvarAlphaVal = (vh_killfeed_alpha && vh_killfeed_alpha->value >= 10.0f) ? vh_killfeed_alpha->value : 210.0f;
		if (cvarAlphaVal > 255.0f) cvarAlphaVal = 255.0f;
		int aBg = (int)(alpha * cvarAlphaVal);

		// Killer side: Mint Green for ally/local, Coral Red for enemy
		ImU32 colKiller = (notice.killerTeam != 1) 
			? IM_COL32(50, 155, 115, aBg)   // Mint Green
			: IM_COL32(175, 55, 65, aBg);   // Coral Red

		// Victim side: Coral Red for enemy, Mint Green for ally
		ImU32 colVictim = (notice.victimTeam == 1)
			? IM_COL32(215, 68, 78, aBg)    // Coral Red
			: IM_COL32(50, 155, 115, aBg);  // Mint Green

		// Division point (slanted chevron)
		float divX = rowX + cardW * 0.60f;
		float midY = cy + cardH * 0.5f;

		// 1. Draw VICTIM side (Split into two convex quads to cleanly cut around chevron tip > without overlapping!)
		// Upper quad
		ImVec2 vPolyUpper[4] = {
			ImVec2(divX, cy),
			ImVec2(rowX + cardW, cy),
			ImVec2(rowX + cardW - slant * 0.5f, midY),
			ImVec2(divX + chevronW, midY)
		};
		drawList->AddConvexPolyFilled(vPolyUpper, 4, colVictim);

		// Lower quad
		ImVec2 vPolyLower[4] = {
			ImVec2(divX + chevronW, midY),
			ImVec2(rowX + cardW - slant * 0.5f, midY),
			ImVec2(rowX + cardW - slant, cy + cardH),
			ImVec2(divX, cy + cardH)
		};
		drawList->AddConvexPolyFilled(vPolyLower, 4, colVictim);

		// 2. Draw KILLER side (Left region with Chevron tip extending into the right section)
		ImVec2 kPoly[5] = {
			ImVec2(rowX + slant, cy),
			ImVec2(divX, cy),
			ImVec2(divX + chevronW, midY), // Arrow peak >
			ImVec2(divX, cy + cardH),
			ImVec2(rowX, cy + cardH)
		};
		drawList->AddConvexPolyFilled(kPoly, 5, colKiller);

		// 3. Highlight border: animated fiery ACE-style frame for Human vs Human kills,
		//    or tapering lime left-edge highlight for local player bot kills
		if (bShowPvP)
		{
			// Full-card crisp fiery border
			ImU32 baseBorderCol = IM_COL32(255, 142, 34, (int)(alpha * (198.0f + 42.0f * pvpPulse)));
			drawList->AddPolyline(cardPoly, 4, baseBorderCol, ImDrawFlags_Closed, 1.9f * scale);

			// Two smooth opposite traveling flame shimmer arcs hugging the slanted perimeter
			float segLen[4];
			float perim = 0.0f;
			for (int e = 0; e < 4; ++e)
			{
				const ImVec2& a = cardPoly[e];
				const ImVec2& b = cardPoly[(e + 1) & 3];
				float dx = b.x - a.x;
				float dy = b.y - a.y;
				segLen[e] = sqrtf(dx * dx + dy * dy);
				perim += segLen[e];
			}
			if (perim > 1.0f)
			{
				float headU = fmodf(curTime * 0.36f + notice.timestamp * 0.31f, 1.0f);
				DrawSlantedFlameArc(drawList, cardPoly, segLen, perim, headU, 0.20f, scale, alpha, pvpPulse);
				DrawSlantedFlameArc(drawList, cardPoly, segLen, perim, headU + 0.5f, 0.20f, scale, alpha, pvpPulse);
			}
		}
		else if (notice.isKillerLocal)
		{
			// Left slanted edge (full thickness)
			drawList->AddLine(ImVec2(rowX, cy + cardH), ImVec2(rowX + slant, cy), IM_COL32(220, 235, 90, (int)(alpha * 255)), 2.6f * scale);

			// Top line (tapering from 2.6px down to 0px towards divX)
			// Bottom line (tapering from 2.6px down to 0px towards divX)
			const int NUM_SEGS = 12;
			for (int s = 0; s < NUM_SEGS; s++)
			{
				float t0 = (float)s / (float)NUM_SEGS;
				float t1 = (float)(s + 1) / (float)NUM_SEGS;

				float thick = (1.0f - t0) * (2.6f * scale);
				int aLime = (int)((1.0f - t0 * 0.85f) * alpha * 255);
				ImU32 segCol = IM_COL32(220, 235, 90, aLime);

				// Top segment
				ImVec2 pTop0(rowX + slant + t0 * (divX - (rowX + slant)), cy);
				ImVec2 pTop1(rowX + slant + t1 * (divX - (rowX + slant)), cy);
				drawList->AddLine(pTop0, pTop1, segCol, thick);

				// Bottom segment
				ImVec2 pBot0(rowX + t0 * (divX - rowX), cy + cardH);
				ImVec2 pBot1(rowX + t1 * (divX - rowX), cy + cardH);
				drawList->AddLine(pBot0, pBot1, segCol, thick);
			}
		}

		// 4. MULTI-KILL STREAK BADGE (Left of the card, with glowing fiery aura matching slant)
		if (vh_killfeed_streaks && vh_killfeed_streaks->value > 0.0f && notice.streak >= 2)
		{
			float bW = 28.0f * scale;
			float bH = 26.0f * scale;
			float bSlant = 6.0f * scale;
			float bX = rowX - bW - 8.0f * scale;
			float bY = cy + (cardH - bH) * 0.5f;

			// Slanted glow aura behind badge (same parallelogram shape, expanded by 3.5px)
			float gPad = 3.5f * scale;
			ImVec2 bGlowPoly[4] = {
				ImVec2(bX + bSlant - gPad, bY - gPad),
				ImVec2(bX + bW + gPad, bY - gPad),
				ImVec2(bX + bW - bSlant + gPad, bY + bH + gPad),
				ImVec2(bX - gPad, bY + bH + gPad)
			};
			ImU32 glowCol = notice.isKillerLocal ? IM_COL32(255, 215, 0, (int)(alpha * 85)) : IM_COL32(245, 45, 65, (int)(alpha * 85));
			drawList->AddConvexPolyFilled(bGlowPoly, 4, glowCol);

			// Angular badge body
			ImVec2 bPoly[4] = {
				ImVec2(bX + bSlant, bY),
				ImVec2(bX + bW, bY),
				ImVec2(bX + bW - bSlant, bY + bH),
				ImVec2(bX, bY + bH)
			};
			ImU32 bCol = notice.isKillerLocal ? IM_COL32(230, 180, 20, (int)(alpha * 240)) : IM_COL32(210, 35, 50, (int)(alpha * 240));
			drawList->AddConvexPolyFilled(bPoly, 4, bCol);
			drawList->AddPolyline(bPoly, 4, IM_COL32(255, 255, 255, (int)(alpha * 200)), ImDrawFlags_Closed, 1.2f * scale);

			// Roman numeral text: II, III, IV, V, ACE
			const char* streakStr = "II";
			if (notice.streak == 3) streakStr = "III";
			else if (notice.streak == 4) streakStr = "IV";
			else if (notice.streak == 5) streakStr = "V";
			else if (notice.streak >= 6) streakStr = "ACE";

			ImFont* fNum = g_pFontKillfeed ? g_pFontKillfeed : g_pFontSmall;
			ImVec2 numSz = fNum->CalcTextSizeA(fNum->FontSize, FLT_MAX, 0.0f, streakStr);
			float nx = bX + (bW - numSz.x) * 0.5f;
			float ny = bY + (bH - numSz.y) * 0.5f;
			drawList->AddText(fNum, fNum->FontSize, ImVec2(nx, ny), IM_COL32(255, 255, 255, (int)(alpha * 255)), streakStr);
		}

		// 5. Killer Avatar (Steam avatar if player, empty if bot)
		bool isKillerBot = notice.isKillerBot;
		GLuint kAvatarTex = (!isKillerBot && vh_killfeed_avatars && vh_killfeed_avatars->value > 0.0f) ? ValorantHUD_GetPlayerAvatar(notice.killerId, &isKillerBot) : 0;
		float curX = rowX + slant + 4.0f * scale;

		if (!isKillerBot && kAvatarTex)
		{
			float avSz = 26.0f * scale;
			float avY = cy + (cardH - avSz) * 0.5f;
			drawList->AddImage((ImTextureID)(intptr_t)kAvatarTex, ImVec2(curX, avY), ImVec2(curX + avSz, avY + avSz), ImVec2(0,0), ImVec2(1,1), IM_COL32(255, 255, 255, (int)(alpha * 255)));
			curX += avSz + 7.0f * scale;
		}
		else
		{
			curX += 4.0f * scale;
		}

		// 6. Killer Name
		const char* killerDisplayName = notice.killer;
		if (notice.isKillerLocal && vh_killfeed_me_name && vh_killfeed_me_name->value > 0.0f)
		{
			killerDisplayName = "Me";
		}
		ImFont* fontKF = g_pFontKillfeed ? g_pFontKillfeed : g_pFontSmall;
		ImVec2 kSz = fontKF->CalcTextSizeA(fontKF->FontSize, FLT_MAX, 0.0f, killerDisplayName);
		float ky = cy + (cardH - kSz.y) * 0.5f;
		drawList->AddText(fontKF, fontKF->FontSize, ImVec2(curX + 1.0f, ky + 1.0f), IM_COL32(0, 0, 0, (int)(alpha * 180)), killerDisplayName);
		drawList->AddText(fontKF, fontKF->FontSize, ImVec2(curX, ky), IM_COL32(255, 255, 255, (int)(alpha * 255)), killerDisplayName);

		// 7. Weapon Silhouette & Headshot Icon
		int origW = 48, origH = 16;
		GLuint wpnTex = GetWeaponTexture(notice.weapon, &origW, &origH);
		float wpnH = 16.0f * scale;
		float wpnW = wpnH * ((float)origW / (float)(origH > 0 ? origH : 16));
		if (wpnW > 58.0f * scale) wpnW = 58.0f * scale;

		float hsSz = notice.isHeadshot ? 16.0f * scale : 0.0f;
		float totalCenterW = wpnW + (notice.isHeadshot ? (hsSz + 6.0f * scale) : 0.0f);

		float centerAreaX = divX - totalCenterW - 10.0f * scale;
		float wpnX = centerAreaX;
		float wpnY = cy + (cardH - wpnH) * 0.5f;

		if (wpnTex)
		{
			drawList->AddImage((ImTextureID)(intptr_t)wpnTex, ImVec2(wpnX, wpnY), ImVec2(wpnX + wpnW, wpnY + wpnH), ImVec2(0,0), ImVec2(1,1), IM_COL32(255, 255, 255, (int)(alpha * 255)));
		}

		if (notice.isHeadshot)
		{
			float hsX = wpnX + wpnW + 6.0f * scale;
			float hsY = cy + (cardH - hsSz) * 0.5f;
			if (g_TexHeadshotVal)
			{
				drawList->AddImage((ImTextureID)(intptr_t)g_TexHeadshotVal, ImVec2(hsX, hsY), ImVec2(hsX + hsSz, hsY + hsSz), ImVec2(0,0), ImVec2(1,1), IM_COL32(255, 255, 255, (int)(alpha * 255)));
			}
			else
			{
				float cx = hsX + hsSz * 0.5f, c_y = hsY + hsSz * 0.5f;
				drawList->AddCircleFilled(ImVec2(cx, c_y), 2.2f * scale, IM_COL32(255, 255, 255, (int)(alpha * 255)));
				drawList->AddCircle(ImVec2(cx, c_y), 6.0f * scale, IM_COL32(255, 255, 255, (int)(alpha * 255)), 8, 1.5f * scale);
			}
		}

		// 8. Victim Avatar on the far right
		bool isVictimBot = notice.isVictimBot;
		GLuint vAvatarTex = (!isVictimBot && vh_killfeed_avatars && vh_killfeed_avatars->value > 0.0f) ? ValorantHUD_GetPlayerAvatar(notice.victimId, &isVictimBot) : 0;
		float rightMargin = rowX + cardW - slant - 4.0f * scale;
		if (!isVictimBot && vAvatarTex)
		{
			float avSz = 26.0f * scale;
			float avY = cy + (cardH - avSz) * 0.5f;
			float avX = rightMargin - avSz;
			drawList->AddImage((ImTextureID)(intptr_t)vAvatarTex, ImVec2(avX, avY), ImVec2(avX + avSz, avY + avSz), ImVec2(0,0), ImVec2(1,1), IM_COL32(255, 255, 255, (int)(alpha * 255)));
			rightMargin = avX - 6.0f * scale;
		}

		// 9. Victim Name
		ImVec2 vSz = fontKF->CalcTextSizeA(fontKF->FontSize, FLT_MAX, 0.0f, notice.victim);
		float vx = divX + chevronW + 12.0f * scale;
		float vy = cy + (cardH - vSz.y) * 0.5f;
		drawList->AddText(fontKF, fontKF->FontSize, ImVec2(vx + 1.0f, vy + 1.0f), IM_COL32(0, 0, 0, (int)(alpha * 180)), notice.victim);
		drawList->AddText(fontKF, fontKF->FontSize, ImVec2(vx, vy), IM_COL32(255, 255, 255, (int)(alpha * 255)), notice.victim);
	}
}

// 6. COMBAT REPORT (defined below in Classic CS 1.6 VGUI2 Olive Green section)

// 6.5. MODE & BOUNTY STATUS PILLS (VIP Bounty, Retake, Escalation)
static void DrawModePillFrame(ImDrawList* drawList, float x, float y, float w, float h, float scale, ImU32 accentCol, ImU32 borderCol)
{
	float r = 6.0f * scale;
	drawList->AddRectFilled(ImVec2(x, y + 2.0f * scale), ImVec2(x + w, y + h + 2.0f * scale), IM_COL32(0, 0, 0, 105), r);
	drawList->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(14, 19, 28, 228), r);
	drawList->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), borderCol, r, 0, 1.0f * scale);
	drawList->AddRectFilled(ImVec2(x, y + 3.0f * scale), ImVec2(x + 3.0f * scale, y + h - 3.0f * scale), accentCol, 1.5f * scale);
}

static void DrawModeStatusPills(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	(void)screenH;
	ImFont* fHead = g_pFontCS2Header ? g_pFontCS2Header : (g_pFontSmall ? g_pFontSmall : g_pFontTiny);
	ImFont* fSub  = g_pFontCS2Sub ? g_pFontCS2Sub : fHead;
	if (!fHead)
		return;

	float cx = screenW * 0.5f;
	float curY = (vh_dm_topbar && vh_dm_topbar->value > 0.0f && vh_dm_timer && vh_dm_timer->value > 0.0f)
		? (118.0f * scale)
		: (96.0f * scale);

	// 1. VIP BOUNTY PILL
	if (g_HUDState.vipBounty.active)
	{
		float elapsed = curTime - g_HUDState.vipBounty.lastUpdateTime;
		if (elapsed < 0.0f) elapsed = 0.0f;
		float rem = g_HUDState.vipBounty.timeLeft - elapsed;
		if (rem < 0.0f) rem = 0.0f;
		float maxT = (g_HUDState.vipBounty.maxTime > 0.1f) ? g_HUDState.vipBounty.maxTime : 14.0f;
		float pct = (g_HUDState.vipBounty.targetEnt > 0) ? (rem / maxT) : 0.0f;
		if (pct < 0.0f) pct = 0.0f;
		if (pct > 1.0f) pct = 1.0f;

		char leftStr[32];
		char midStr[24];
		char rightStr[32];
		snprintf(leftStr, sizeof(leftStr), "BOUNTY x%d", g_HUDState.vipBounty.streak);
		if (g_HUDState.vipBounty.targetEnt > 0)
			snprintf(midStr, sizeof(midStr), "%.1fs", rem);
		else
			snprintf(midStr, sizeof(midStr), "WAIT");
		snprintf(rightStr, sizeof(rightStr), "REC: %d", g_HUDState.vipBounty.mapRecord);

		ImVec2 szL = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, leftStr);
		ImVec2 szM = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, midStr);
		ImVec2 szR = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, rightStr);

		float padX = 12.0f * scale;
		float gap = 14.0f * scale;
		float pillW = padX * 2.0f + szL.x + szM.x + szR.x + gap * 2.0f;
		if (pillW < 230.0f * scale) pillW = 230.0f * scale;
		float pillH = 32.0f * scale;
		float pillX = cx - pillW * 0.5f;

		ImU32 colGold = IM_COL32(255, 215, 0, 245);
		DrawModePillFrame(drawList, pillX, curY, pillW, pillH, scale, colGold, IM_COL32(255, 215, 0, 95));

		float textY = curY + 5.0f * scale;
		drawList->AddText(fHead, fHead->FontSize, ImVec2(pillX + padX, textY), colGold, leftStr);

		ImU32 colTimer = (g_HUDState.vipBounty.targetEnt > 0 && rem <= 3.0f) ? IM_COL32(255, 110, 90, 255) : IM_COL32(245, 248, 255, 245);
		drawList->AddText(fHead, fHead->FontSize, ImVec2(cx - szM.x * 0.5f, textY), colTimer, midStr);

		drawList->AddText(fSub, fSub->FontSize, ImVec2(pillX + pillW - padX - szR.x, textY + (szL.y - szR.y) * 0.5f), IM_COL32(195, 208, 225, 225), rightStr);

		// Thin gold countdown bar
		float barX = pillX + 10.0f * scale;
		float barW = pillW - 20.0f * scale;
		float barH = 3.0f * scale;
		float barY = curY + pillH - 6.0f * scale;
		drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH), IM_COL32(30, 38, 52, 220), 1.5f * scale);
		if (pct > 0.005f)
		{
			drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW * pct, barY + barH), colGold, 1.5f * scale);
		}

		curY += pillH + 6.0f * scale;
	}

	// 2. SOLO FAST RETAKE PILL (C4 countdown now lives in the main top timer capsule)
	if (g_HUDState.retake.active)
	{
		float elapsed = curTime - g_HUDState.retake.lastUpdateTime;
		if (elapsed < 0.0f) elapsed = 0.0f;
		float bombRem = (g_HUDState.retake.state == 1) ? (g_HUDState.retake.bombLeft - elapsed) : g_HUDState.retake.bombLeft;
		if (bombRem < 0.0f) bombRem = 0.0f;

		ImU32 accentCol = IM_COL32(0, 245, 212, 240);
		if (g_HUDState.retake.state == 1 && bombRem > 0.0f && bombRem <= 10.0f)
			accentCol = IM_COL32(255, 75, 95, 245);
		else if (g_HUDState.retake.state == 2)
			accentCol = IM_COL32(255, 215, 0, 240);

		char siteStr[32];
		char botsStr[24];
		char wsStr[32];
		snprintf(siteStr, sizeof(siteStr), "RETAKE SITE %s", g_HUDState.retake.site[0] ? g_HUDState.retake.site : "A");
		snprintf(botsStr, sizeof(botsStr), "%d ALIVE", g_HUDState.retake.aliveBots);
		snprintf(wsStr, sizeof(wsStr), "W:%d  STR:%d", g_HUDState.retake.wins, g_HUDState.retake.streak);

		ImVec2 szSite = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, siteStr);
		ImVec2 szBots = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, botsStr);
		ImVec2 szWS   = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, wsStr);

		float padX = 12.0f * scale;
		float gap = 12.0f * scale;
		float pillW = padX * 2.0f + szSite.x + szBots.x + szWS.x + gap * 2.0f;
		float pillH = 26.0f * scale;
		float pillX = cx - pillW * 0.5f;

		DrawModePillFrame(drawList, pillX, curY, pillW, pillH, scale, accentCol, IM_COL32(255, 255, 255, 42));

		float xPos = pillX + padX;
		float textY = curY + (pillH - szSite.y) * 0.5f;
		drawList->AddText(fHead, fHead->FontSize, ImVec2(xPos, textY), accentCol, siteStr);
		xPos += szSite.x + gap;

		drawList->AddText(fHead, fHead->FontSize, ImVec2(xPos, textY), IM_COL32(235, 240, 250, 240), botsStr);
		xPos += szBots.x + gap;

		drawList->AddText(fSub, fSub->FontSize, ImVec2(xPos, curY + (pillH - szWS.y) * 0.5f), IM_COL32(190, 205, 225, 230), wsStr);

		curY += pillH + 6.0f * scale;
	}

	// 4. ESCALATION PILL
	if (g_HUDState.escalation.active)
	{
		ImU32 accentCol = IM_COL32(0, 245, 212, 240);
		if (g_HUDState.escalation.state == 2)
			accentCol = IM_COL32(255, 215, 0, 240);
		else if (g_HUDState.escalation.state == 0)
			accentCol = IM_COL32(140, 158, 185, 220);

		char waveStr[24];
		char leftStr[24];
		char streakStr[24];
		char bestStr[24];
		snprintf(waveStr, sizeof(waveStr), "WAVE 1v%d", g_HUDState.escalation.wave);
		if (g_HUDState.escalation.state == 2)
			snprintf(leftStr, sizeof(leftStr), "CLEAR");
		else
			snprintf(leftStr, sizeof(leftStr), "%d LEFT", g_HUDState.escalation.aliveBots);
		snprintf(streakStr, sizeof(streakStr), "STREAK %d", g_HUDState.escalation.streak);
		snprintf(bestStr, sizeof(bestStr), "BEST %d", g_HUDState.escalation.bestStreak);

		ImVec2 szW = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, waveStr);
		ImVec2 szL = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, leftStr);
		ImVec2 szS = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, streakStr);
		ImVec2 szB = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, bestStr);

		float padX = 12.0f * scale;
		float gap = 12.0f * scale;
		float pillW = padX * 2.0f + szW.x + szL.x + szS.x + szB.x + gap * 3.0f;
		float pillH = 28.0f * scale;
		float pillX = cx - pillW * 0.5f;

		DrawModePillFrame(drawList, pillX, curY, pillW, pillH, scale, accentCol, IM_COL32(255, 255, 255, 42));

		float xPos = pillX + padX;
		float textY = curY + (pillH - szW.y) * 0.5f;
		drawList->AddText(fHead, fHead->FontSize, ImVec2(xPos, textY), accentCol, waveStr);
		xPos += szW.x + gap;

		drawList->AddText(fHead, fHead->FontSize, ImVec2(xPos, textY), IM_COL32(240, 245, 255, 245), leftStr);
		xPos += szL.x + gap;

		drawList->AddText(fSub, fSub->FontSize, ImVec2(xPos, curY + (pillH - szS.y) * 0.5f), IM_COL32(210, 222, 238, 235), streakStr);
		xPos += szS.x + gap;

		drawList->AddText(fSub, fSub->FontSize, ImVec2(xPos, curY + (pillH - szB.y) * 0.5f), IM_COL32(255, 215, 0, 225), bestStr);

		curY += pillH + 6.0f * scale;
	}

	// 5. FLYING SCOUTSMAN DM PILL
	if (g_HUDState.scoutsman.active)
	{
		ImU32 accentCol = g_HUDState.scoutsman.ffa
			? IM_COL32(90, 205, 255, 245)
			: IM_COL32(255, 195, 75, 245);

		char modeStr[24];
		char scoreStr[32];
		char plStr[24];
		char gravStr[24];

		if (g_HUDState.scoutsman.ffa)
		{
			snprintf(modeStr, sizeof(modeStr), "SCOUT FFA");
			snprintf(scoreStr, sizeof(scoreStr), "FRAGS %d", g_HUDState.scoutsman.myFrags);
		}
		else
		{
			snprintf(modeStr, sizeof(modeStr), "SCOUT TDM");
			snprintf(scoreStr, sizeof(scoreStr), "CT %d:%d T", g_HUDState.scoutsman.scoreCT, g_HUDState.scoutsman.scoreT);
		}
		snprintf(plStr, sizeof(plStr), "%d PL", g_HUDState.scoutsman.players);
		snprintf(gravStr, sizeof(gravStr), "G %d", g_HUDState.scoutsman.gravity);

		ImVec2 szM = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, modeStr);
		ImVec2 szS = fHead->CalcTextSizeA(fHead->FontSize, FLT_MAX, 0.0f, scoreStr);
		ImVec2 szP = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, plStr);
		ImVec2 szG = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, gravStr);

		float padX = 12.0f * scale;
		float gap = 12.0f * scale;
		float pillW = padX * 2.0f + szM.x + szS.x + szP.x + szG.x + gap * 3.0f;
		float pillH = 28.0f * scale;
		float pillX = cx - pillW * 0.5f;

		DrawModePillFrame(drawList, pillX, curY, pillW, pillH, scale, accentCol, IM_COL32(255, 255, 255, 42));

		float xPos = pillX + padX;
		float textY = curY + (pillH - szM.y) * 0.5f;
		drawList->AddText(fHead, fHead->FontSize, ImVec2(xPos, textY), accentCol, modeStr);
		xPos += szM.x + gap;

		drawList->AddText(fHead, fHead->FontSize, ImVec2(xPos, textY), IM_COL32(240, 245, 255, 245), scoreStr);
		xPos += szS.x + gap;

		drawList->AddText(fSub, fSub->FontSize, ImVec2(xPos, curY + (pillH - szP.y) * 0.5f), IM_COL32(210, 222, 238, 235), plStr);
		xPos += szP.x + gap;

		drawList->AddText(fSub, fSub->FontSize, ImVec2(xPos, curY + (pillH - szG.y) * 0.5f), IM_COL32(190, 215, 240, 225), gravStr);

		curY += pillH + 6.0f * scale;
	}
}

// 6.6. WINTER SNOWBALL MODE HUD (Zone Capture Bar, Inventory Dock, Charge Gauge & 3D Gift/Zone Markers)
static bool IsSnowballHudActive(float curTime)
{
	if (!g_HUDState.snowball.active)
		return false;
	if (curTime - g_HUDState.snowball.lastUpdateTime > 3.5f)
		return false;
	return true;
}

static bool SnowWorldToScreen(const float world[3], float screenW, float screenH, float& outX, float& outY)
{
	if (!gEngfuncs.pTriAPI || !gEngfuncs.pTriAPI->WorldToScreen)
		return false;
	float ndc[3] = { 0.0f, 0.0f, 0.0f };
	if (gEngfuncs.pTriAPI->WorldToScreen((float*)world, ndc) != 0)
		return false;
	outX = (ndc[0] + 1.0f) * 0.5f * screenW;
	outY = (1.0f - ndc[1]) * 0.5f * screenH;
	return (outX >= -40.0f && outX <= screenW + 40.0f && outY >= -40.0f && outY <= screenH + 40.0f);
}

static void DrawVgui2Box(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 bgCol, bool sunken)
{
	x0 = floorf(x0); y0 = floorf(y0); x1 = floorf(x1); y1 = floorf(y1);
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), bgCol, 0.0f);
	ImU32 colTL = sunken ? IM_COL32(36, 42, 31, 255)   : IM_COL32(138, 147, 128, 255);
	ImU32 colBR = sunken ? IM_COL32(138, 147, 128, 255): IM_COL32(36, 42, 31, 255);
	// Top & left 1px bevel
	dl->AddLine(ImVec2(x0, y0 + 0.5f), ImVec2(x1 - 1.0f, y0 + 0.5f), colTL, 1.0f);
	dl->AddLine(ImVec2(x0 + 0.5f, y0), ImVec2(x0 + 0.5f, y1 - 1.0f), colTL, 1.0f);
	// Bottom & right 1px bevel
	dl->AddLine(ImVec2(x0, y1 - 0.5f), ImVec2(x1, y1 - 0.5f), colBR, 1.0f);
	dl->AddLine(ImVec2(x1 - 0.5f, y0), ImVec2(x1 - 0.5f, y1), colBR, 1.0f);
}

static void DrawSnowballTopBar(ImDrawList* drawList, float screenW, float scale, float curTime)
{
	const ValorantSnowballState& sb = g_HUDState.snowball;
	ImFont* fTitle = g_pFontCS2Header ? g_pFontCS2Header : (g_pFontMediumBold ? g_pFontMediumBold : g_pFontSmall);
	ImFont* fHead  = g_pFontCS2Header ? g_pFontCS2Header : g_pFontSmall;
	ImFont* fSub   = g_pFontCS2Sub ? g_pFontCS2Sub : fHead;
	if (!fHead || !fSub || !fTitle)
		return;

	// Classic CS 1.6 VGUI2 Settings Palette (olive-green, sharp 0px corners, 1px bevels)
	const ImU32 colOuterBg   = IM_COL32(76, 87, 70, 244);
	const ImU32 colTitleBg   = IM_COL32(68, 78, 62, 248);
	const ImU32 colWellBg    = IM_COL32(62, 69, 55, 248);
	const ImU32 colTabBg     = IM_COL32(84, 94, 77, 250);
	const ImU32 colDivider   = IM_COL32(42, 48, 37, 255);
	const ImU32 colDividerHi = IM_COL32(118, 127, 109, 255);
	const ImU32 colGoldTxt   = IM_COL32(196, 181, 80, 255);
	const ImU32 colGoldFill  = IM_COL32(151, 136, 43, 255);
	const ImU32 colText      = IM_COL32(218, 224, 210, 255);
	const ImU32 colMuted     = IM_COL32(164, 165, 134, 255);
	const ImU32 colCT        = IM_COL32(98, 162, 214, 255);
	const ImU32 colCTHi      = IM_COL32(146, 200, 242, 255);
	const ImU32 colT         = IM_COL32(198, 84, 68, 255);
	const ImU32 colTHi       = IM_COL32(236, 128, 110, 255);

	float cx = floorf(screenW * 0.5f);
	float topY = floorf(10.0f * scale);
	float cardW = floorf(496.0f * scale);
	float titleH = floorf(22.0f * scale);
	float wellPad = floorf(6.0f * scale);
	float wellH = sb.ffa ? floorf(32.0f * scale) : (sb.hillEnabled ? floorf(62.0f * scale) : floorf(36.0f * scale));
	float cardH = titleH + wellH + wellPad * 2.0f;
	float cardX = floorf(cx - cardW * 0.5f);

	// 1px outer black silhouette + raised VGUI2 olive window frame
	drawList->AddRectFilled(ImVec2(cardX - 1.0f, topY - 1.0f), ImVec2(cardX + cardW + 2.0f, topY + cardH + 2.0f), IM_COL32(14, 17, 12, 190), 0.0f);
	DrawVgui2Box(drawList, cardX, topY, cardX + cardW, topY + cardH, colOuterBg, false);

	// Classic VGUI2 title bar strip
	drawList->AddRectFilled(ImVec2(cardX + 1.0f, topY + 1.0f), ImVec2(cardX + cardW - 1.0f, topY + titleH), colTitleBg, 0.0f);
	drawList->AddLine(ImVec2(cardX + 2.0f, topY + titleH), ImVec2(cardX + cardW - 2.0f, topY + titleH), colDivider, 1.0f);
	drawList->AddLine(ImVec2(cardX + 2.0f, topY + titleH + 1.0f), ImVec2(cardX + cardW - 2.0f, topY + titleH + 1.0f), colDividerHi, 1.0f);

	// Small retro Steam-style badge square on title bar left
	float badgeSz = floorf(8.0f * scale);
	float bx = floorf(cardX + 8.0f * scale);
	float by = floorf(topY + (titleH - badgeSz) * 0.5f);
	drawList->AddRectFilled(ImVec2(bx, by), ImVec2(bx + badgeSz, by + badgeSz), colText, 0.0f);
	drawList->AddRectFilled(ImVec2(bx + 2.0f, by + 2.0f), ImVec2(bx + badgeSz - 2.0f, by + badgeSz - 2.0f), colTitleBg, 0.0f);

	const char* winTitle = sb.ffa ? "Снежки FFA — Настройки матча" : (sb.hillEnabled ? "Царь Ёлки — Снежки" : "Снежки — Командный бой");
	ImVec2 szWin = fSub->CalcTextSizeA(fSub->FontSize * 0.95f, FLT_MAX, 0.0f, winTitle);
	drawList->AddText(fSub, fSub->FontSize * 0.95f, ImVec2(floorf(bx + badgeSz + 6.0f * scale), floorf(topY + (titleH - szWin.y) * 0.5f)), colText, winTitle);

	char winRight[48];
	snprintf(winRight, sizeof(winRight), "лимит: %d очк.", sb.scoreLimit);
	ImVec2 szWR = fSub->CalcTextSizeA(fSub->FontSize * 0.88f, FLT_MAX, 0.0f, winRight);
	drawList->AddText(fSub, fSub->FontSize * 0.88f, ImVec2(floorf(cardX + cardW - szWR.x - 8.0f * scale), floorf(topY + (titleH - szWR.y) * 0.5f)), colMuted, winRight);

	// Inner sunken well (just like the CS 1.6 keybind list container)
	float wx0 = floorf(cardX + wellPad);
	float wy0 = floorf(topY + titleH + wellPad);
	float wx1 = floorf(cardX + cardW - wellPad);
	float wy1 = floorf(wy0 + wellH);
	DrawVgui2Box(drawList, wx0, wy0, wx1, wy1, colWellBg, true);

	if (sb.ffa)
	{
		char ffaBuf[96];
		snprintf(ffaBuf, sizeof(ffaBuf), "ПОПАДАНИЯ: %d   |   ДО %d ОЧКОВ", sb.myFrags, sb.scoreLimit);
		ImVec2 sz = fHead->CalcTextSizeA(fHead->FontSize * 1.05f, FLT_MAX, 0.0f, ffaBuf);
		drawList->AddText(fHead, fHead->FontSize * 1.05f, ImVec2(floorf(cx - sz.x * 0.5f), floorf(wy0 + (wellH - sz.y) * 0.5f)), colGoldTxt, ffaBuf);
	}
	else
	{
		float rowY = floorf(wy0 + 6.0f * scale);
		float rowH = floorf(23.0f * scale);
		float limit = (float)(sb.scoreLimit > 0 ? sb.scoreLimit : 50);
		float pctCT = (float)sb.scoreCT / limit; if (pctCT < 0.0f) pctCT = 0.0f; if (pctCT > 1.0f) pctCT = 1.0f;
		float pctT  = (float)sb.scoreT  / limit; if (pctT  < 0.0f) pctT  = 0.0f; if (pctT  > 1.0f) pctT  = 1.0f;

		// Center VGUI2 raised tab showing active zone + rotate countdown
		float zW = floorf(142.0f * scale);
		float zX = floorf(cx - zW * 0.5f);
		ImU32 zoneTxtCol = colGoldTxt;
		ImU32 zoneStrip  = colGoldFill;
		if (sb.hillOwner == 2)      { zoneTxtCol = colCTHi; zoneStrip = colCT; }
		else if (sb.hillOwner == 1) { zoneTxtCol = colTHi;  zoneStrip = colT; }
		else if (sb.hillOwner == 3) { zoneTxtCol = IM_COL32(236, 206, 92, 255); zoneStrip = colGoldFill; }

		DrawVgui2Box(drawList, zX, rowY, zX + zW, rowY + rowH, colTabBg, false);
		drawList->AddRectFilled(ImVec2(zX + 1.0f, rowY + 1.0f), ImVec2(zX + zW - 1.0f, rowY + 3.0f), zoneStrip, 0.0f);

		char zoneStr[64];
		if (sb.hillEnabled)
			snprintf(zoneStr, sizeof(zoneStr), "%s • %ds", sb.zoneName[0] ? sb.zoneName : "ТОЧКА", sb.rotateSec);
		else
			snprintf(zoneStr, sizeof(zoneStr), "ДО %d ОЧКОВ", sb.scoreLimit);
		ImVec2 szZ = fSub->CalcTextSizeA(fSub->FontSize * 0.94f, FLT_MAX, 0.0f, zoneStr);
		drawList->AddText(fSub, fSub->FontSize * 0.94f, ImVec2(floorf(cx - szZ.x * 0.5f + 1.0f), floorf(rowY + (rowH - szZ.y) * 0.5f + 1.0f)), IM_COL32(20, 24, 18, 220), zoneStr);
		drawList->AddText(fSub, fSub->FontSize * 0.94f, ImVec2(floorf(cx - szZ.x * 0.5f), floorf(rowY + (rowH - szZ.y) * 0.5f)), zoneTxtCol, zoneStr);

		// Left: CT score + sharp sunken bar
		char ctNum[24];
		snprintf(ctNum, sizeof(ctNum), "CT  %d", sb.scoreCT);
		ImVec2 szCT = fTitle->CalcTextSizeA(fTitle->FontSize * 0.98f, FLT_MAX, 0.0f, ctNum);
		drawList->AddText(fTitle, fTitle->FontSize * 0.98f, ImVec2(floorf(wx0 + 8.0f * scale), floorf(rowY + (rowH - szCT.y) * 0.5f)), colCTHi, ctNum);

		float barL0 = floorf(wx0 + 68.0f * scale);
		float barL1 = floorf(zX - 8.0f * scale);
		float barY = floorf(rowY + 6.0f * scale);
		float barH = floorf(11.0f * scale);
		if (barL1 > barL0 + 10.0f)
		{
			DrawVgui2Box(drawList, barL0, barY, barL1, barY + barH, IM_COL32(42, 48, 37, 255), true);
			float bW = (barL1 - barL0) - 2.0f;
			if (pctCT > 0.005f)
			{
				float fx = floorf(barL1 - 1.0f - bW * pctCT);
				drawList->AddRectFilled(ImVec2(fx, barY + 1.0f), ImVec2(barL1 - 1.0f, barY + barH - 1.0f), colCT, 0.0f);
				drawList->AddLine(ImVec2(fx, barY + 1.5f), ImVec2(barL1 - 1.0f, barY + 1.5f), colCTHi, 1.0f);
			}
		}

		// Right: T score + sharp sunken bar
		char tNum[24];
		snprintf(tNum, sizeof(tNum), "%d  T", sb.scoreT);
		ImVec2 szT = fTitle->CalcTextSizeA(fTitle->FontSize * 0.98f, FLT_MAX, 0.0f, tNum);
		drawList->AddText(fTitle, fTitle->FontSize * 0.98f, ImVec2(floorf(wx1 - 8.0f * scale - szT.x), floorf(rowY + (rowH - szT.y) * 0.5f)), colTHi, tNum);

		float barR0 = floorf(zX + zW + 8.0f * scale);
		float barR1 = floorf(wx1 - 68.0f * scale);
		if (barR1 > barR0 + 10.0f)
		{
			DrawVgui2Box(drawList, barR0, barY, barR1, barY + barH, IM_COL32(42, 48, 37, 255), true);
			float bW = (barR1 - barR0) - 2.0f;
			if (pctT > 0.005f)
			{
				float fx = floorf(barR0 + 1.0f + bW * pctT);
				drawList->AddRectFilled(ImVec2(barR0 + 1.0f, barY + 1.0f), ImVec2(fx, barY + barH - 1.0f), colT, 0.0f);
				drawList->AddLine(ImVec2(barR0 + 1.0f, barY + 1.5f), ImVec2(fx, barY + 1.5f), colTHi, 1.0f);
			}
		}

		// Row 2: Classic CS 1.6 VGUI2 Capture Percentage Bar (0%..100%)
		if (sb.hillEnabled)
		{
			float capX = floorf(wx0 + 7.0f * scale);
			float capW = floorf((wx1 - wx0) - 14.0f * scale);
			float capY = floorf(rowY + rowH + 6.0f * scale);
			float capH = floorf(21.0f * scale);

			DrawVgui2Box(drawList, capX, capY, capX + capW, capY + capH, IM_COL32(44, 50, 39, 255), true);

			int absPct = abs(sb.capturePct);
			float fillFrac = (float)absPct / 100.0f;
			ImU32 fillCol = colGoldFill;
			ImU32 sheenCol = colGoldTxt;
			ImU32 txtCol = colText;
			char capText[112];

			if (sb.hillOwner == 3)
			{
				float pulse = 0.72f + 0.28f * sinf(curTime * 8.0f);
				fillCol = IM_COL32(151, 136, 43, (int)(245.0f * pulse));
				sheenCol = IM_COL32(215, 200, 96, (int)(250.0f * pulse));
				fillFrac = (fillFrac < 0.15f) ? 1.0f : fillFrac;
				snprintf(capText, sizeof(capText), "СПОР! ВЫБЕЙТЕ ВРАГОВ ИЗ КРУГА (%d%%)", absPct);
			}
			else if (sb.hillOwner == 2)
			{
				fillCol = colCT;
				sheenCol = colCTHi;
				fillFrac = 1.0f;
				if (sb.inZone)
					snprintf(capText, sizeof(capText), "УДЕРЖАНИЕ CT: 100%%  •  +1 очко / 1.5с  •  +4 HP/с");
				else
					snprintf(capText, sizeof(capText), "CT УДЕРЖИВАЕТ ТОЧКУ — 100%% (до %d очков)", sb.scoreLimit);
			}
			else if (sb.hillOwner == 1)
			{
				fillCol = colT;
				sheenCol = colTHi;
				fillFrac = 1.0f;
				if (sb.inZone)
					snprintf(capText, sizeof(capText), "УДЕРЖАНИЕ T: 100%%  •  +1 очко / 1.5с  •  +4 HP/с");
				else
					snprintf(capText, sizeof(capText), "T УДЕРЖИВАЕТ ТОЧКУ — 100%% (до %d очков)", sb.scoreLimit);
			}
			else if (sb.capturePct > 0)
			{
				fillCol = colCT;
				sheenCol = colCTHi;
				snprintf(capText, sizeof(capText), "ЗАХВАТ CT: %d%%", absPct);
			}
			else if (sb.capturePct < 0)
			{
				fillCol = colT;
				sheenCol = colTHi;
				snprintf(capText, sizeof(capText), "ЗАХВАТ T: %d%%", absPct);
			}
			else
			{
				txtCol = colGoldTxt;
				snprintf(capText, sizeof(capText), "СВОБОДНАЯ ЗОНА — ВСТАНЬТЕ В КРУГ (3с = захват)");
			}

			if (fillFrac > 0.01f)
			{
				float fw = floorf((capW - 2.0f) * fillFrac);
				drawList->AddRectFilled(ImVec2(capX + 1.0f, capY + 1.0f), ImVec2(capX + 1.0f + fw, capY + capH - 1.0f), fillCol, 0.0f);
				drawList->AddLine(ImVec2(capX + 1.0f, capY + 1.5f), ImVec2(capX + 1.0f + fw, capY + 1.5f), sheenCol, 1.0f);
			}

			ImVec2 szC = fSub->CalcTextSizeA(fSub->FontSize * 0.94f, FLT_MAX, 0.0f, capText);
			drawList->AddText(fSub, fSub->FontSize * 0.94f, ImVec2(floorf(cx - szC.x * 0.5f + 1.0f), floorf(capY + (capH - szC.y) * 0.5f + 1.0f)), IM_COL32(18, 22, 16, 225), capText);
			drawList->AddText(fSub, fSub->FontSize * 0.94f, ImVec2(floorf(cx - szC.x * 0.5f), floorf(capY + (capH - szC.y) * 0.5f)), txtCol, capText);
		}
	}

	// Row 3: Active Mini-Event Strip in matching CS 1.6 VGUI2 style
	if (sb.activeEvent != 0 && sb.eventLeft > 0)
	{
		const char* evtFmt = "";
		ImU32 evtCol = colGoldTxt;
		ImU32 evtStrip = colGoldFill;
		switch (sb.activeEvent)
		{
			case 1: evtFmt = "БУРАН: сверхбыстрые снежки (%ds)"; evtCol = colCTHi; evtStrip = colCT; break;
			case 2: evtFmt = "ДОЖДЬ ПОДАРКОВ: бегите к лучам света (%ds)"; evtCol = colGoldTxt; evtStrip = colGoldFill; break;
			case 3: evtFmt = "БЕЗУМИЕ БОМБ: ПКМ БЕЗЛИМИТ! (%ds)"; evtCol = IM_COL32(240, 152, 108, 255); evtStrip = colT; break;
			case 4: evtFmt = "БОЛЬШОЙ САЛЮТ: с Новым Годом! (%ds)"; evtCol = IM_COL32(236, 186, 212, 255); evtStrip = IM_COL32(176, 94, 140, 255); break;
			case 5:
				evtFmt = sb.isSanta ? "ВЫ — ГЛАВНЫЙ САНТА! 250 HP и ПКМ БЕЗЛИМИТ (%ds)" : "ГЛАВНЫЙ САНТА: +5 очков за победу (%ds)";
				evtCol = colGoldTxt; evtStrip = colGoldFill;
				break;
		}
		if (evtFmt[0])
		{
			char eBuf[96];
			snprintf(eBuf, sizeof(eBuf), evtFmt, sb.eventLeft);
			ImVec2 szE = fSub->CalcTextSizeA(fSub->FontSize * 0.94f, FLT_MAX, 0.0f, eBuf);
			float eW = floorf(szE.x + 26.0f * scale);
			float eH = floorf(22.0f * scale);
			float eX = floorf(cx - eW * 0.5f);
			float eY = floorf(topY + cardH + 5.0f * scale);
			drawList->AddRectFilled(ImVec2(eX - 1.0f, eY - 1.0f), ImVec2(eX + eW + 1.0f, eY + eH + 1.0f), IM_COL32(14, 17, 12, 185), 0.0f);
			DrawVgui2Box(drawList, eX, eY, eX + eW, eY + eH, colOuterBg, false);
			drawList->AddRectFilled(ImVec2(eX + 2.0f, eY + 2.0f), ImVec2(eX + 5.0f, eY + eH - 2.0f), evtStrip, 0.0f);
			drawList->AddText(fSub, fSub->FontSize * 0.94f, ImVec2(floorf(cx - szE.x * 0.5f + 2.0f), floorf(eY + (eH - szE.y) * 0.5f)), evtCol, eBuf);
		}
	}
}

static void DrawSnowballInventoryDock(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	(void)curTime;
	const ValorantSnowballState& sb = g_HUDState.snowball;
	ImFont* fKey = g_pFontTiny ? g_pFontTiny : g_pFontCS2Header;
	ImFont* fLbl = g_pFontCS2Sub ? g_pFontCS2Sub : g_pFontTiny;
	ImFont* fCnt = g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontCS2Header;
	if (!fKey || !fLbl || !fCnt)
		return;

	struct SnowSlot
	{
		const char* key;
		const char* label;
		GLuint tex;
		ImU32 accent;
		int count;
		bool infinite;
		float cdLeft;
		float cdTotal;
		bool highlight;
	};

	SnowSlot slots[5] = {
		{ "ЛКМ", "Снежок",   g_TexSnowBall,      IM_COL32(115, 225, 255, 255), 1,           true,        0.0f,         1.0f,  (sb.chargePct > 0) },
		{ "ПКМ", "Бомба",    g_TexSnowBomb,      IM_COL32(255, 102, 54,  255), sb.bombs,    sb.infBombs, sb.bombCd,    8.0f,  sb.infBombs },
		{ "R",   "Какао",    g_TexSnowCocoa,     IM_COL32(255, 175, 82,  255), sb.cocoa,    false,       0.0f,         1.0f,  false },
		{ "G",   "Салют",    g_TexSnowFireworks, IM_COL32(255, 102, 192, 255), sb.fireworks,false,       0.0f,         1.0f,  false },
		{ "Q",   "Снеговик", g_TexSnowSnowman,   IM_COL32(110, 228, 255, 255), sb.snowmen,  false,       sb.snowmanCd, 25.0f, false }
	};

	float cardW = floorf(166.0f * scale);
	float cardH = floorf(44.0f * scale);
	float gap   = floorf(7.0f * scale);
	float totalH = cardH * 5.0f + gap * 4.0f;
	float startX = floorf(screenW - cardW - 18.0f * scale);
	float startY = floorf((screenH - totalH) * 0.5f + 48.0f * scale);
	float minTop = floorf(215.0f * scale);
	float maxTop = floorf(screenH - totalH - 22.0f * scale);
	if (startY < minTop) startY = minTop;
	if (startY > maxTop) startY = maxTop;

	for (int i = 0; i < 5; i++)
	{
		const SnowSlot& s = slots[i];
		float x = startX;
		float y = floorf(startY + i * (cardH + gap));
		bool ready = (s.infinite || s.count > 0);
		float r = 7.0f * scale;

		// Shadow & card background
		drawList->AddRectFilled(ImVec2(x, y + 2.0f * scale), ImVec2(x + cardW, y + cardH + 2.0f * scale), IM_COL32(0, 0, 0, 125), r);
		drawList->AddRectFilled(ImVec2(x, y), ImVec2(x + cardW, y + cardH), ready ? IM_COL32(14, 22, 34, 232) : IM_COL32(16, 18, 24, 200), r);

		ImU32 borderCol = ready
			? (s.highlight ? s.accent : IM_COL32((s.accent >> 0) & 255, (s.accent >> 8) & 255, (s.accent >> 16) & 255, 160))
			: IM_COL32(120, 130, 145, 70);
		drawList->AddRect(ImVec2(x, y), ImVec2(x + cardW, y + cardH), borderCol, r, 0, s.highlight ? (2.0f * scale) : (1.1f * scale));

		// Accent bar along left edge when ready
		if (ready)
			drawList->AddRectFilled(ImVec2(x + 2.0f * scale, y + 7.0f * scale), ImVec2(x + 5.0f * scale, y + cardH - 7.0f * scale), s.accent, 1.5f * scale);

		// Icon on left
		float iconSz = floorf(32.0f * scale);
		float ix = floorf(x + 11.0f * scale);
		float iy = floorf(y + (cardH - iconSz) * 0.5f);
		if (s.tex)
		{
			ImU32 tint = ready ? IM_COL32(255, 255, 255, 255) : IM_COL32(150, 158, 170, 115);
			drawList->AddImage((ImTextureID)(intptr_t)s.tex, ImVec2(ix, iy), ImVec2(ix + iconSz, iy + iconSz), ImVec2(0, 0), ImVec2(1, 1), tint);
		}

		// Middle: keybind pill on top, Russian label underneath
		float midX = floorf(ix + iconSz + 8.0f * scale);
		ImVec2 szK = fKey->CalcTextSizeA(fKey->FontSize * 0.82f, FLT_MAX, 0.0f, s.key);
		float kpW = szK.x + 8.0f * scale;
		float kpH = szK.y + 2.0f * scale;
		float kpY = floorf(y + 6.0f * scale);
		drawList->AddRectFilled(ImVec2(midX, kpY), ImVec2(midX + kpW, kpY + kpH), IM_COL32(6, 10, 18, 225), 3.0f * scale);
		drawList->AddText(fKey, fKey->FontSize * 0.82f, ImVec2(midX + 4.0f * scale, kpY + 1.0f * scale), ready ? s.accent : IM_COL32(145, 155, 170, 210), s.key);

		ImVec2 szL = fLbl->CalcTextSizeA(fLbl->FontSize * 0.90f, FLT_MAX, 0.0f, s.label);
		drawList->AddText(fLbl, fLbl->FontSize * 0.90f, ImVec2(midX, floorf(y + cardH - szL.y - 8.0f * scale)), ready ? IM_COL32(235, 242, 252, 245) : IM_COL32(150, 160, 175, 195), s.label);

		// Right: count or ∞ badge (or cooldown seconds if 0 left)
		if (!s.infinite && s.count <= 0 && s.cdLeft > 0.05f)
		{
			char cdStr[16];
			if (s.cdLeft >= 10.0f)
				snprintf(cdStr, sizeof(cdStr), "%.0fс", s.cdLeft);
			else
				snprintf(cdStr, sizeof(cdStr), "%.1fс", s.cdLeft);
			ImVec2 szCd = fKey->CalcTextSizeA(fKey->FontSize, FLT_MAX, 0.0f, cdStr);
			drawList->AddText(fKey, fKey->FontSize, ImVec2(floorf(x + cardW - szCd.x - 9.0f * scale + 1.0f), floorf(y + (cardH - szCd.y) * 0.5f + 1.0f)), IM_COL32(0, 0, 0, 235), cdStr);
			drawList->AddText(fKey, fKey->FontSize, ImVec2(floorf(x + cardW - szCd.x - 9.0f * scale), floorf(y + (cardH - szCd.y) * 0.5f)), IM_COL32(255, 235, 195, 255), cdStr);
		}
		else
		{
			char cntStr[16];
			if (s.infinite)
				snprintf(cntStr, sizeof(cntStr), "∞");
			else
				snprintf(cntStr, sizeof(cntStr), "%d", s.count);
			ImVec2 szC = fCnt->CalcTextSizeA(fCnt->FontSize * 1.0f, FLT_MAX, 0.0f, cntStr);
			drawList->AddText(fCnt, fCnt->FontSize * 1.0f, ImVec2(floorf(x + cardW - szC.x - 10.0f * scale + 1.0f), floorf(y + (cardH - szC.y) * 0.5f - 1.0f * scale + 1.0f)), IM_COL32(0, 0, 0, 230), cntStr);
			drawList->AddText(fCnt, fCnt->FontSize * 1.0f, ImVec2(floorf(x + cardW - szC.x - 10.0f * scale), floorf(y + (cardH - szC.y) * 0.5f - 1.0f * scale)), ready ? IM_COL32(250, 252, 255, 255) : IM_COL32(165, 172, 185, 190), cntStr);
		}

		// Thin recharge progress bar along bottom edge when regenerating
		if (!s.infinite && s.cdLeft > 0.05f && s.cdTotal > 0.1f)
		{
			float prog = 1.0f - (s.cdLeft / s.cdTotal);
			if (prog < 0.0f) prog = 0.0f;
			if (prog > 1.0f) prog = 1.0f;
			drawList->AddRectFilled(ImVec2(x + 8.0f * scale, y + cardH - 4.0f * scale), ImVec2(x + cardW - 8.0f * scale, y + cardH - 2.0f * scale), IM_COL32(30, 38, 52, 225), 1.0f);
			drawList->AddRectFilled(ImVec2(x + 8.0f * scale, y + cardH - 4.0f * scale), ImVec2(x + 8.0f * scale + (cardW - 16.0f * scale) * prog, y + cardH - 2.0f * scale), s.accent, 1.0f);
		}
	}
}

static void DrawSnowballChargeBar(ImDrawList* drawList, float screenW, float screenH, float scale)
{
	const ValorantSnowballState& sb = g_HUDState.snowball;
	if (sb.chargePct <= 0)
		return;
	float frac = (float)sb.chargePct / 100.0f;
	if (frac > 1.0f) frac = 1.0f;
	bool ready = (sb.chargePct >= 90);

	float w = 160.0f * scale;
	float h = 8.0f * scale;
	float x = (screenW - w) * 0.5f;
	float y = screenH * 0.5f + 36.0f * scale;

	drawList->AddRectFilled(ImVec2(x - 1.5f, y - 1.5f), ImVec2(x + w + 1.5f, y + h + 1.5f), IM_COL32(8, 12, 20, 220), 5.0f * scale);
	ImU32 fillCol = ready ? IM_COL32(85, 242, 255, 255) : IM_COL32(255, 225, 115, 245);
	drawList->AddRectFilled(ImVec2(x, y), ImVec2(x + w * frac, y + h), fillCol, 4.0f * scale);

	ImFont* f = g_pFontTiny ? g_pFontTiny : g_pFontCS2Header;
	if (f)
	{
		const char* txt = ready ? "ЛЕДЯНОЙ ВЫСТРЕЛ ГОТОВ!" : "ЗАРЯДКА...";
		ImVec2 sz = f->CalcTextSizeA(f->FontSize * 0.90f, FLT_MAX, 0.0f, txt);
		drawList->AddText(f, f->FontSize * 0.90f, ImVec2((screenW - sz.x) * 0.5f + 1.0f, y + h + 3.0f * scale + 1.0f), IM_COL32(0, 0, 0, 220), txt);
		drawList->AddText(f, f->FontSize * 0.90f, ImVec2((screenW - sz.x) * 0.5f, y + h + 3.0f * scale), fillCol, txt);
	}
}

static void DrawSnowballWorldMarkers(ImDrawList* drawList, float screenW, float screenH, float scale)
{
	const ValorantSnowballState& sb = g_HUDState.snowball;
	ImFont* f = g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny;
	ImFont* fSub = g_pFontTiny ? g_pFontTiny : f;
	if (!f || !fSub)
		return;

	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	float eye[3] = { 0.0f, 0.0f, 0.0f };
	if (local)
	{
		eye[0] = local->origin[0];
		eye[1] = local->origin[1];
		eye[2] = local->origin[2];
	}

	// 1. Floating Zone Beacon Marker (when not already standing inside it)
	if (sb.hillEnabled && !sb.inZone && (sb.hillOrigin[0] != 0.0f || sb.hillOrigin[1] != 0.0f))
	{
		float wp[3] = { sb.hillOrigin[0], sb.hillOrigin[1], sb.hillOrigin[2] + 92.0f };
		float sx = 0.0f, sy = 0.0f;
		if (SnowWorldToScreen(wp, screenW, screenH, sx, sy))
		{
			float dx = sb.hillOrigin[0] - eye[0];
			float dy = sb.hillOrigin[1] - eye[1];
			float dz = sb.hillOrigin[2] - eye[2];
			int meters = (int)(sqrtf(dx * dx + dy * dy + dz * dz) * 0.0254f + 0.5f);

			ImU32 col = IM_COL32(255, 215, 70, 245);
			if (sb.hillOwner == 2)      col = IM_COL32(80, 200, 255, 245);
			else if (sb.hillOwner == 1) col = IM_COL32(255, 92, 72, 245);
			else if (sb.hillOwner == 3) col = IM_COL32(255, 115, 255, 245);

			// Crisp diamond beacon
			float d = 9.0f * scale;
			ImVec2 pts[4] = { ImVec2(sx, sy - d), ImVec2(sx + d, sy), ImVec2(sx, sy + d), ImVec2(sx - d, sy) };
			drawList->AddConvexPolyFilled(pts, 4, col);
			drawList->AddPolyline(pts, 4, IM_COL32(10, 14, 22, 230), true, 1.5f * scale);

			char buf[64];
			snprintf(buf, sizeof(buf), "%s • %dм", sb.zoneName[0] ? sb.zoneName : "ТОЧКА", meters);
			ImVec2 sz = f->CalcTextSizeA(f->FontSize * 0.90f, FLT_MAX, 0.0f, buf);
			float pw = sz.x + 12.0f * scale;
			float ph = sz.y + 4.0f * scale;
			drawList->AddRectFilled(ImVec2(sx - pw * 0.5f, sy - d - ph - 3.0f * scale), ImVec2(sx + pw * 0.5f, sy - d - 3.0f * scale), IM_COL32(10, 16, 26, 220), 4.0f * scale);
			drawList->AddRect(ImVec2(sx - pw * 0.5f, sy - d - ph - 3.0f * scale), ImVec2(sx + pw * 0.5f, sy - d - 3.0f * scale), col, 4.0f * scale, 0, 1.0f * scale);
			drawList->AddText(f, f->FontSize * 0.90f, ImVec2(sx - sz.x * 0.5f, sy - d - ph - 1.0f * scale), col, buf);
		}
	}

	// 2. Floating Gift Labels with Icons right over ground gifts!
	for (int i = 0; i < sb.giftCount && i < SNOW_MAX_GIFTS; i++)
	{
		const ValorantSnowGift& g = sb.gifts[i];
		float wp[3] = { g.origin[0], g.origin[1], g.origin[2] + 34.0f };
		float sx = 0.0f, sy = 0.0f;
		if (!SnowWorldToScreen(wp, screenW, screenH, sx, sy))
			continue;

		float dx = g.origin[0] - eye[0];
		float dy = g.origin[1] - eye[1];
		float dz = g.origin[2] - eye[2];
		int meters = (int)(sqrtf(dx * dx + dy * dy + dz * dz) * 0.0254f + 0.5f);

		const char* label = "ПОДАРОК";
		GLuint tex = 0;
		ImU32 col = IM_COL32(255, 220, 90, 245);
		switch (g.type)
		{
			case 0: label = "БОМБА +2";  tex = g_TexSnowBomb;      col = IM_COL32(255, 108, 58, 250);  break;
			case 1: label = "КАКАО +50"; tex = g_TexSnowCocoa;     col = IM_COL32(255, 178, 84, 250);  break;
			case 2: label = "САЛЮТ";     tex = g_TexSnowFireworks; col = IM_COL32(255, 108, 198, 250); break;
			case 3: label = "СНЕГОВИК";  tex = g_TexSnowSnowman;   col = IM_COL32(110, 228, 255, 250); break;
		}

		char full[48];
		snprintf(full, sizeof(full), "%s (%dм)", label, meters);
		ImVec2 sz = fSub->CalcTextSizeA(fSub->FontSize * 0.88f, FLT_MAX, 0.0f, full);
		float iconSz = tex ? (18.0f * scale) : 0.0f;
		float padX = 6.0f * scale;
		float gapI = tex ? (4.0f * scale) : 0.0f;
		float pw = padX * 2.0f + iconSz + gapI + sz.x;
		float ph = 22.0f * scale;
		float px = sx - pw * 0.5f;
		float py = sy - ph;

		drawList->AddRectFilled(ImVec2(px, py), ImVec2(px + pw, py + ph), IM_COL32(10, 16, 26, 222), 5.0f * scale);
		drawList->AddRect(ImVec2(px, py), ImVec2(px + pw, py + ph), col, 5.0f * scale, 0, 1.1f * scale);
		if (tex)
			drawList->AddImage((ImTextureID)(intptr_t)tex, ImVec2(px + padX, py + (ph - iconSz) * 0.5f), ImVec2(px + padX + iconSz, py + (ph + iconSz) * 0.5f));
		drawList->AddText(fSub, fSub->FontSize * 0.88f, ImVec2(px + padX + iconSz + gapI, py + (ph - sz.y) * 0.5f), col, full);
	}
}

// 7. Dynamic Keybinds Prompt on Server Join (MetaHook ImGui Card)
struct KeybindPromptState
{
	bool  active;
	bool  initialized;
	float showStartTime;
	float duration; // e.g. 10.0 seconds
	char  szCrosshairKey[32];
	char  szXRayKey[32];
	char  szMapMenuKey[32];
	char  szCustomMenuKey[32];
};

static KeybindPromptState g_KeyPrompt = { false, false, 0.0f, 10.0f, "F4", "F5", "M", "HOME" };

static void HelperFormatKeyName(int vk, char* out, size_t outSize)
{
	if (vk <= 0)
	{
		strncpy(out, "-", outSize);
		return;
	}
	switch (vk)
	{
	case VK_F1: strncpy(out, "F1", outSize); return;
	case VK_F2: strncpy(out, "F2", outSize); return;
	case VK_F3: strncpy(out, "F3", outSize); return;
	case VK_F4: strncpy(out, "F4", outSize); return;
	case VK_F5: strncpy(out, "F5", outSize); return;
	case VK_F6: strncpy(out, "F6", outSize); return;
	case VK_F7: strncpy(out, "F7", outSize); return;
	case VK_F8: strncpy(out, "F8", outSize); return;
	case VK_F9: strncpy(out, "F9", outSize); return;
	case VK_F10: strncpy(out, "F10", outSize); return;
	case VK_F11: strncpy(out, "F11", outSize); return;
	case VK_F12: strncpy(out, "F12", outSize); return;
	case VK_INSERT: strncpy(out, "INS", outSize); return;
	case VK_DELETE: strncpy(out, "DEL", outSize); return;
	case VK_HOME: strncpy(out, "HOME", outSize); return;
	case VK_END: strncpy(out, "END", outSize); return;
	case VK_PRIOR: strncpy(out, "PGUP", outSize); return;
	case VK_NEXT: strncpy(out, "PGDN", outSize); return;
	case VK_TAB: strncpy(out, "TAB", outSize); return;
	case VK_SPACE: strncpy(out, "SPACE", outSize); return;
	case VK_CAPITAL: strncpy(out, "CAPS", outSize); return;

	// OEM Punctuation & Brackets
	case VK_OEM_4: strncpy(out, "[", outSize); return;       // 219 (0xDB) '['
	case VK_OEM_6: strncpy(out, "]", outSize); return;       // 221 (0xDD) ']'
	case VK_OEM_1: strncpy(out, ";", outSize); return;       // 186 ';'
	case VK_OEM_PLUS: strncpy(out, "=", outSize); return;    // 187 '='
	case VK_OEM_COMMA: strncpy(out, ",", outSize); return;   // 188 ','
	case VK_OEM_MINUS: strncpy(out, "-", outSize); return;   // 189 '-'
	case VK_OEM_PERIOD: strncpy(out, ".", outSize); return;  // 190 '.'
	case VK_OEM_2: strncpy(out, "/", outSize); return;       // 191 '/'
	case VK_OEM_3: strncpy(out, "~", outSize); return;       // 192 '`' / '~'
	case VK_OEM_5: strncpy(out, "\\", outSize); return;      // 220 '\'
	case VK_OEM_7: strncpy(out, "'", outSize); return;       // 222 '''

	// Numpad
	case VK_NUMPAD0: strncpy(out, "NUM 0", outSize); return;
	case VK_NUMPAD1: strncpy(out, "NUM 1", outSize); return;
	case VK_NUMPAD2: strncpy(out, "NUM 2", outSize); return;
	case VK_NUMPAD3: strncpy(out, "NUM 3", outSize); return;
	case VK_NUMPAD4: strncpy(out, "NUM 4", outSize); return;
	case VK_NUMPAD5: strncpy(out, "NUM 5", outSize); return;
	case VK_NUMPAD6: strncpy(out, "NUM 6", outSize); return;
	case VK_NUMPAD7: strncpy(out, "NUM 7", outSize); return;
	case VK_NUMPAD8: strncpy(out, "NUM 8", outSize); return;
	case VK_NUMPAD9: strncpy(out, "NUM 9", outSize); return;
	case VK_MULTIPLY: strncpy(out, "NUM *", outSize); return;
	case VK_ADD: strncpy(out, "NUM +", outSize); return;
	case VK_SUBTRACT: strncpy(out, "NUM -", outSize); return;
	case VK_DECIMAL: strncpy(out, "NUM .", outSize); return;
	case VK_DIVIDE: strncpy(out, "NUM /", outSize); return;
	}

	if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
	{
		out[0] = (char)vk;
		out[1] = 0;
		return;
	}

	// Try Windows keyboard driver scan-code lookup
	UINT scanCode = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
	if (scanCode)
	{
		char keyBuf[64] = { 0 };
		if (GetKeyNameTextA(scanCode << 16, keyBuf, sizeof(keyBuf)) > 0 && keyBuf[0])
		{
			strncpy(out, keyBuf, outSize - 1);
			out[outSize - 1] = 0;
			return;
		}
	}

	snprintf(out, outSize, "KEY_%d", vk);
}

static void DetectPlayerKeybinds(void)
{
	// 1. Crosshair menu key
	bool chFound = false;
	if (gEngfuncs.Key_LookupBinding)
	{
		const char* b = gEngfuncs.Key_LookupBinding("ch_menu");
		if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("crosshair_menu");
		if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("+crosshair");
		if (b && b[0])
		{
			strncpy(g_KeyPrompt.szCrosshairKey, b, sizeof(g_KeyPrompt.szCrosshairKey) - 1);
			for (char* p = g_KeyPrompt.szCrosshairKey; *p; ++p) *p = (char)toupper((unsigned char)*p);
			chFound = true;
		}
	}
	if (!chFound)
	{
		cvar_t* cv = gEngfuncs.pfnGetCvarPointer("ch_menu_key");
		int vk = cv ? (int)cv->value : 115; // default VK_F4 = 115
		HelperFormatKeyName(vk, g_KeyPrompt.szCrosshairKey, sizeof(g_KeyPrompt.szCrosshairKey));
	}

	// 2. Spectator X-Ray menu key
	bool xrFound = false;
	if (gEngfuncs.Key_LookupBinding)
	{
		const char* b = gEngfuncs.Key_LookupBinding("spec_xray_menu");
		if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("xray_menu");
		if (b && b[0])
		{
			strncpy(g_KeyPrompt.szXRayKey, b, sizeof(g_KeyPrompt.szXRayKey) - 1);
			for (char* p = g_KeyPrompt.szXRayKey; *p; ++p) *p = (char)toupper((unsigned char)*p);
			xrFound = true;
		}
	}
	if (!xrFound)
	{
		cvar_t* cv = gEngfuncs.pfnGetCvarPointer("spec_xray_menu_key");
		int vk = cv ? (int)cv->value : 116; // default VK_F5 = 116
		HelperFormatKeyName(vk, g_KeyPrompt.szXRayKey, sizeof(g_KeyPrompt.szXRayKey));
	}

	// 3. Map menu key
	bool mmFound = false;
	if (gEngfuncs.Key_LookupBinding)
	{
		const char* b = gEngfuncs.Key_LookupBinding("mapmenu");
		if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("mapsmenu");
		if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("map_menu");
		if (b && b[0])
		{
			strncpy(g_KeyPrompt.szMapMenuKey, b, sizeof(g_KeyPrompt.szMapMenuKey) - 1);
			for (char* p = g_KeyPrompt.szMapMenuKey; *p; ++p) *p = (char)toupper((unsigned char)*p);
			mmFound = true;
		}
	}
	if (!mmFound)
	{
		FILE* f = fopen("cstrike/metahook/configs/map_menu.ini", "rt");
		if (f)
		{
			char line[128];
			while (fgets(line, sizeof(line), f))
			{
				char k[64], v[64];
				if (sscanf(line, "%63[^=]=%63s", k, v) == 2)
				{
					if (strcmp(k, "bind_key") == 0 && v[0])
					{
						strncpy(g_KeyPrompt.szMapMenuKey, v, sizeof(g_KeyPrompt.szMapMenuKey) - 1);
						for (char* p = g_KeyPrompt.szMapMenuKey; *p; ++p) *p = (char)toupper((unsigned char)*p);
						mmFound = true;
						break;
					}
				}
			}
			fclose(f);
		}
	}
	if (!mmFound)
	{
		strncpy(g_KeyPrompt.szMapMenuKey, "M", sizeof(g_KeyPrompt.szMapMenuKey) - 1);
	}

	// 4. Custom AMX Menu key
	bool cmFound = false;
	if (gEngfuncs.Key_LookupBinding)
	{
		const char* b = gEngfuncs.Key_LookupBinding("amx_custom_menu");
		if (!b || !b[0]) b = gEngfuncs.Key_LookupBinding("custom_menu");
		if (b && b[0])
		{
			strncpy(g_KeyPrompt.szCustomMenuKey, b, sizeof(g_KeyPrompt.szCustomMenuKey) - 1);
			for (char* p = g_KeyPrompt.szCustomMenuKey; *p; ++p) *p = (char)toupper((unsigned char)*p);
			cmFound = true;
		}
	}
	if (!cmFound)
	{
		strncpy(g_KeyPrompt.szCustomMenuKey, "HOME", sizeof(g_KeyPrompt.szCustomMenuKey) - 1);
	}
}

void ValorantRender_TriggerKeybindPrompt(void)
{
	// Keybinds prompt on spawn disabled per user request
	g_KeyPrompt.active = false;
}

void ValorantRender_DismissKeybindPrompt(void)
{
	g_KeyPrompt.active = false;
}

static void DrawKeyBadge(ImDrawList* dl, ImFont* font, float fontSize, float x, float y, float badgeW, float badgeH, float scale, int alpha, const char* text, ImU32 badgeCol, ImU32 borderCol)
{
	ImVec2 p0(x, y);
	ImVec2 p1(x + badgeW, y + badgeH);
	dl->AddRectFilled(p0, p1, badgeCol, 5.0f * scale);
	dl->AddRect(p0, p1, borderCol, 5.0f * scale, 0, 1.2f * scale);

	ImVec2 txtSz = font ? font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text) : ImVec2(10, 10);
	float tx = x + (badgeW - txtSz.x) * 0.5f;
	float ty = y + (badgeH - txtSz.y) * 0.5f - 1.0f * scale;
	dl->AddText(font, fontSize, ImVec2(tx + 1.0f * scale, ty + 1.0f * scale), IM_COL32(0, 0, 0, (int)(alpha * 0.8f)), text);
	dl->AddText(font, fontSize, ImVec2(tx, ty), IM_COL32(255, 255, 255, alpha), text);
}

static void DrawKeybindsNotice(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	return;

	float elapsed = curTime - g_KeyPrompt.showStartTime;
	if (elapsed < 0.0f) elapsed = 0.0f;
	if (elapsed > g_KeyPrompt.duration)
	{
		g_KeyPrompt.active = false;
		return;
	}

	// Smooth Fade In (0.5s) & Fade Out (1.2s at end)
	float alphaFactor = 1.0f;
	if (elapsed < 0.5f)
	{
		alphaFactor = elapsed / 0.5f;
	}
	else if (elapsed > (g_KeyPrompt.duration - 1.2f))
	{
		alphaFactor = (g_KeyPrompt.duration - elapsed) / 1.2f;
	}
	if (alphaFactor < 0.0f) alphaFactor = 0.0f;
	if (alphaFactor > 1.0f) alphaFactor = 1.0f;

	int alphaBg = (int)(230.0f * alphaFactor);
	int alphaText = (int)(255.0f * alphaFactor);
	int alphaBadge = (int)(240.0f * alphaFactor);
	int alphaSub = (int)(200.0f * alphaFactor);

	// Compact, elegant modern card on the left side (Y: centered-high, so it doesn't block center crosshair or bottom HUD)
	float cardW = 310.0f * scale;
	float cardH = 168.0f * scale;
	float cardX = 22.0f * scale;
	float cardY = (screenH * 0.35f) - (cardH * 0.5f);

	ImVec2 cMin(cardX, cardY);
	ImVec2 cMax(cardX + cardW, cardY + cardH);

	// Drop shadow
	drawList->AddRectFilled(ImVec2(cardX + 4.0f * scale, cardY + 4.0f * scale), ImVec2(cMax.x + 4.0f * scale, cMax.y + 4.0f * scale), IM_COL32(0, 0, 0, (int)(110.0f * alphaFactor)), 8.0f * scale);

	// Background card
	drawList->AddRectFilled(cMin, cMax, IM_COL32(14, 18, 24, alphaBg), 8.0f * scale);

	// Accent border & top gradient glow
	ImU32 borderColor = IM_COL32(0, 245, 212, (int)(180.0f * alphaFactor)); // Cyan neon
	drawList->AddRect(cMin, cMax, borderColor, 8.0f * scale, 0, 1.5f * scale);

	// Header banner
	float headerH = 28.0f * scale;
	drawList->AddRectFilled(cMin, ImVec2(cardX + cardW, cardY + headerH), IM_COL32(20, 28, 38, alphaBg), 8.0f * scale, ImDrawFlags_RoundCornersTop);
	drawList->AddLine(ImVec2(cardX, cardY + headerH), ImVec2(cardX + cardW, cardY + headerH), IM_COL32(0, 245, 212, (int)(100.0f * alphaFactor)), 1.0f * scale);

	// Header Icon & Title
	ImFont* fTitle = g_pFontSmall ? g_pFontSmall : g_pFontMediumBold;
	ImFont* fBold = g_pFontMediumBold ? g_pFontMediumBold : g_pFontSmall;
	ImFont* fTiny = g_pFontTiny ? g_pFontTiny : g_pFontSmall;

	if (fTitle)
	{
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(cardX + 12.0f * scale, cardY + 5.0f * scale), IM_COL32(0, 245, 212, alphaText), "[ МЕНЮ СЕРВЕРА ]  ГОРЯЧИЕ КЛАВИШИ");
	}

	// 4 Row Keybind Items
	struct KeyItemDef {
		const char* key;
		const char* title;
		ImU32 badgeCol;
		ImU32 borderCol;
	};

	KeyItemDef items[4] = {
		{ g_KeyPrompt.szCrosshairKey, "Настройка прицела (Crosshair)", IM_COL32(0, 150, 214, alphaBadge), IM_COL32(0, 210, 255, alphaBadge) },
		{ g_KeyPrompt.szXRayKey,     "Меню Spectator X-Ray (ВХ)",   IM_COL32(235, 87, 87, alphaBadge),  IM_COL32(255, 120, 120, alphaBadge) },
		{ g_KeyPrompt.szMapMenuKey,  "Выбор и ротация карт (Maps)", IM_COL32(242, 153, 74, alphaBadge), IM_COL32(255, 185, 90, alphaBadge) },
		{ g_KeyPrompt.szCustomMenuKey,"Эффекты, дым, туман и скины", IM_COL32(111, 207, 151, alphaBadge),IM_COL32(130, 230, 170, alphaBadge) }
	};

	float rowStartY = cardY + headerH + 8.0f * scale;
	float rowH = 26.0f * scale;
	float badgeW = 60.0f * scale;
	float badgeH = 20.0f * scale;

	for (int i = 0; i < 4; i++)
	{
		float curRowY = rowStartY + i * (rowH + 5.0f * scale);
		float bx = cardX + 12.0f * scale;
		float by = curRowY + (rowH - badgeH) * 0.5f;

		// Draw Key Badge
		DrawKeyBadge(drawList, fBold, fBold ? fBold->FontSize : 14.0f, bx, by, badgeW, badgeH, scale, alphaText, items[i].key, items[i].badgeCol, items[i].borderCol);

		// Draw Label
		float tx = bx + badgeW + 10.0f * scale;
		float ty = curRowY + 4.0f * scale;
		if (fTiny)
		{
			drawList->AddText(fTiny, fTiny->FontSize, ImVec2(tx, ty), IM_COL32(230, 235, 245, alphaSub), items[i].title);
		}
	}
}

struct CS2MatchPlayer
{
	int index;
	char name[32];
	uint64 steamId;
	int kills;
	int deaths;
	int headshots;
	int knifeKills;
	short ping;
	bool isLocal;
	bool isAlive;
	bool isBot;
	float kd;
	int hsPct;
	int knifePct;
};

// =========================================================================
// Classic CS 1.6 VGUI2 Olive Green Scoreboard ("болотный" стиль)
// =========================================================================

static void TruncateTextUTF8(ImFont* font, float fontSize, char* buf, size_t bufSize, float maxWidth);

static float GetScoreboardScale(float screenH)
{
	float s = screenH / 1080.0f;
	if (s < 0.65f) s = 0.65f;
	if (s > 2.6f) s = 2.6f;
	return s;
}

namespace CS16Col
{
	static const ImU32 BgPanel        = IM_COL32( 76,  88,  68, 248); // #4C5844 main olive body
	static const ImU32 BgTitle        = IM_COL32( 66,  77,  58, 252); // #424D3A title strip
	static const ImU32 BgTabInactive  = IM_COL32( 62,  72,  55, 246); // #3E4837 inactive tab
	static const ImU32 BgTabHover     = IM_COL32( 74,  86,  66, 250); // #4A5642 hovered tab
	static const ImU32 BgList         = IM_COL32( 60,  68,  53, 252); // #3C4435 sunken table well
	static const ImU32 BgColHeader    = IM_COL32( 51,  59,  45, 255); // #333B2D column header strip
	static const ImU32 BgRowEven      = IM_COL32( 62,  70,  55, 255); // #3E4637 row A
	static const ImU32 BgRowOdd       = IM_COL32( 52,  60,  46, 255); // #343C2E row B
	static const ImU32 BgRowTop1      = IM_COL32( 80,  77,  46, 255); // #504D2E subtle warm #1
	static const ImU32 BgRowTop2      = IM_COL32( 68,  76,  63, 255); // #444C3F subtle silver #2
	static const ImU32 BgRowTop3      = IM_COL32( 74,  67,  49, 255); // #4A4331 subtle bronze #3
	static const ImU32 BgRowLocal     = IM_COL32(126, 115,  42, 242); // #7E732A olive-gold selection
	static const ImU32 BgBtn          = IM_COL32( 76,  88,  68, 255); // #4C5844 button face
	static const ImU32 BgBtnHover     = IM_COL32( 92, 106,  82, 255); // #5C6A52 button hover
	static const ImU32 BgCloseHover   = IM_COL32(154,  64,  54, 255); // #9A4036 close X hover
	static const ImU32 BgKeycap       = IM_COL32( 54,  62,  48, 255); // #363E30 recessed key badge

	static const ImU32 BorderBright   = IM_COL32(140, 150, 130, 255); // #8C9682 raised top/left
	static const ImU32 BorderDark     = IM_COL32( 36,  42,  31, 255); // #242A1F raised bottom/right
	static const ImU32 BorderOuter    = IM_COL32( 20,  24,  18, 220); // #141812 crisp outer frame
	static const ImU32 BorderGold     = IM_COL32(226, 205,  94, 255); // #E2CD5E active/local focus
	static const ImU32 BorderGoldSoft = IM_COL32(198, 180,  82, 190); // subtle gold inner focus
	static const ImU32 LineRow        = IM_COL32( 38,  45,  33, 235); // horizontal row separator
	static const ImU32 LineCol        = IM_COL32(102, 113,  92,  85); // subtle vertical column divider
	static const ImU32 LineEtchDark   = IM_COL32( 38,  44,  33, 240); // CS 1.6 etched divider top
	static const ImU32 LineEtchLight  = IM_COL32(130, 140, 120, 165); // CS 1.6 etched divider bottom

	static const ImU32 TextMain       = IM_COL32(238, 241, 232, 255); // #EEF1E8 crisp primary
	static const ImU32 TextDead       = IM_COL32(158, 167, 150, 235); // #9EA796 dead player (still readable)
	static const ImU32 TextMuted      = IM_COL32(186, 196, 176, 255); // #BAC4B0 headers & subtitle
	static const ImU32 TextDim        = IM_COL32(150, 160, 140, 245); // #96A08C bot / secondary notes
	static const ImU32 TextGold       = IM_COL32(226, 205,  94, 255); // #E2CD5E signature CS 1.6 gold
	static const ImU32 TextLocal      = IM_COL32(255, 248, 196, 255); // #FFF8C4 bright cream on gold row
	static const ImU32 TextKDGood     = IM_COL32(156, 228, 128, 255); // #9CE480 harmonious sage-lime
	static const ImU32 TextKDLow      = IM_COL32(204, 202, 184, 240); // #CCCAB8 calm neutral
	static const ImU32 TextHS         = IM_COL32(228, 210, 108, 255); // #E4D26C pale CS 1.6 gold
	static const ImU32 TextKnife      = IM_COL32(224, 168,  98, 255); // #E0A862 warm brass
	static const ImU32 TextRank1      = IM_COL32(244, 214,  98, 255); // gold
	static const ImU32 TextRank2      = IM_COL32(218, 226, 212, 255); // silver
	static const ImU32 TextRank3      = IM_COL32(218, 160, 100, 255); // bronze
}

static void DrawScoreboardBackdrop(ImDrawList* drawList, float screenW, float screenH, float s)
{
	// Clean full-screen olive-charcoal dim (replaces the broken 512x512 glCopyTexSubImage2D blur crop)
	drawList->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(screenW, screenH), IM_COL32(11, 14, 10, 132));

	float vigH = floorf(160.0f * s);
	if (vigH > screenH * 0.25f) vigH = screenH * 0.25f;
	drawList->AddRectFilledMultiColor(
		ImVec2(0.0f, 0.0f), ImVec2(screenW, vigH),
		IM_COL32(5, 7, 5, 110), IM_COL32(5, 7, 5, 110),
		IM_COL32(5, 7, 5, 0),   IM_COL32(5, 7, 5, 0));
	drawList->AddRectFilledMultiColor(
		ImVec2(0.0f, screenH - vigH), ImVec2(screenW, screenH),
		IM_COL32(5, 7, 5, 0),   IM_COL32(5, 7, 5, 0),
		IM_COL32(5, 7, 5, 110), IM_COL32(5, 7, 5, 110));
}

static void DrawCS16BevelBox(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 fillCol, bool sunken, float s)
{
	x0 = floorf(x0); y0 = floorf(y0);
	x1 = floorf(x1); y1 = floorf(y1);
	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	if ((fillCol >> 24) > 0)
		dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), fillCol);

	ImU32 topLeft  = sunken ? CS16Col::BorderDark   : CS16Col::BorderBright;
	ImU32 botRight = sunken ? CS16Col::BorderBright : CS16Col::BorderDark;

	// Top & Left edges
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + t), topLeft);
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + t, y1), topLeft);
	// Bottom & Right edges
	dl->AddRectFilled(ImVec2(x0, y1 - t), ImVec2(x1, y1), botRight);
	dl->AddRectFilled(ImVec2(x1 - t, y0), ImVec2(x1, y1), botRight);
}

static void DrawCS16EtchedHLine(ImDrawList* dl, float x0, float x1, float y, float s)
{
	x0 = floorf(x0); x1 = floorf(x1); y = floorf(y);
	float t = (s >= 1.55f) ? 2.0f : 1.0f;
	dl->AddRectFilled(ImVec2(x0, y),     ImVec2(x1, y + t),       CS16Col::LineEtchDark);
	dl->AddRectFilled(ImVec2(x0, y + t), ImVec2(x1, y + t * 2.0f), CS16Col::LineEtchLight);
}

static void DrawCS16WindowIcon(ImDrawList* dl, float x, float y, float size)
{
	x = floorf(x); y = floorf(y); size = floorf(size);
	float barH = floorf(size * 0.22f);
	if (barH < 2.0f) barH = 2.0f;
	float gap = floorf((size - barH * 3.0f) * 0.5f);
	if (gap < 1.0f) gap = 1.0f;

	// Compact classic CS 1.6 emblem: crisp white/gold scoreboard bars
	dl->AddRectFilled(ImVec2(x, y), ImVec2(x + size, y + barH), CS16Col::TextGold);
	dl->AddRectFilled(ImVec2(x, y + barH + gap), ImVec2(x + floorf(size * 0.85f), y + barH * 2.0f + gap), CS16Col::TextMain);
	dl->AddRectFilled(ImVec2(x, y + (barH + gap) * 2.0f), ImVec2(x + floorf(size * 0.65f), y + barH * 3.0f + gap * 2.0f), CS16Col::TextMuted);
}

static void DrawCS16Tab(ImDrawList* dl, ImFont* font, float fontSz, float x0, float yTop, float w, float yBottom,
	const char* label, bool active, bool hovered, float s)
{
	float t = (s >= 1.45f) ? 2.0f : 1.0f;
	float x1 = floorf(x0 + w);
	x0 = floorf(x0);
	yBottom = floorf(yBottom);
	float y0 = floorf(active ? yTop : (yTop + 3.0f * s));

	ImU32 bg = active ? CS16Col::BgPanel : (hovered ? CS16Col::BgTabHover : CS16Col::BgTabInactive);
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, active ? (yBottom + t) : yBottom), bg);

	// Top & Left bright bevel
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + t), CS16Col::BorderBright);
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + t, active ? (yBottom + t) : yBottom), CS16Col::BorderBright);
	// Right dark bevel
	dl->AddRectFilled(ImVec2(x1 - t, y0), ImVec2(x1, active ? (yBottom + t) : yBottom), CS16Col::BorderDark);

	// Inactive tab keeps bright bottom lip (panel top border); active tab merges seamlessly into panel!
	if (!active)
		dl->AddRectFilled(ImVec2(x0, yBottom), ImVec2(x1, yBottom + t), CS16Col::BorderBright);

	if (font && label)
	{
		ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, label);
		float tx = floorf(x0 + (w - sz.x) * 0.5f);
		float ty = floorf(y0 + (yBottom - y0 - sz.y) * 0.5f);
		ImU32 tc = active ? CS16Col::TextGold : (hovered ? CS16Col::TextMain : IM_COL32(222, 226, 214, 245));
		dl->AddText(font, fontSz, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(22, 26, 18, 175), label);
		dl->AddText(font, fontSz, ImVec2(tx, ty), tc, label);
	}
}

static void DrawCS16Button(ImDrawList* dl, ImFont* font, float fontSz, ImVec2 bMin, ImVec2 bMax,
	const char* label, bool hovered, bool focused, float s)
{
	float t = (s >= 1.45f) ? 2.0f : 1.0f;
	DrawCS16BevelBox(dl, bMin.x, bMin.y, bMax.x, bMax.y, hovered ? CS16Col::BgBtnHover : CS16Col::BgBtn, false, s);

	if (hovered || focused)
	{
		float inset = t + 2.0f;
		dl->AddRect(ImVec2(floorf(bMin.x + inset), floorf(bMin.y + inset)),
			ImVec2(floorf(bMax.x - inset), floorf(bMax.y - inset)),
			hovered ? CS16Col::BorderGold : CS16Col::BorderGoldSoft, 0.0f, 0, 1.0f);
	}

	if (font && label)
	{
		ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, label);
		float tx = floorf(bMin.x + ((bMax.x - bMin.x) - sz.x) * 0.5f);
		float ty = floorf(bMin.y + ((bMax.y - bMin.y) - sz.y) * 0.5f);
		dl->AddText(font, fontSz, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(20, 24, 16, 165), label);
		dl->AddText(font, fontSz, ImVec2(tx, ty), hovered ? CS16Col::TextLocal : CS16Col::TextMain, label);
	}
}

static void DrawCS16CloseButton(ImDrawList* dl, ImVec2 cMin, ImVec2 cMax, bool hovered, float s)
{
	DrawCS16BevelBox(dl, cMin.x, cMin.y, cMax.x, cMax.y, hovered ? CS16Col::BgCloseHover : CS16Col::BgBtn, false, s);

	float pad = floorf((cMax.x - cMin.x) * 0.28f);
	float lw = (s >= 1.45f) ? 2.4f : 1.7f;
	ImU32 xCol = hovered ? IM_COL32(255, 250, 245, 255) : CS16Col::TextMain;
	dl->AddLine(ImVec2(cMin.x + pad, cMin.y + pad), ImVec2(cMax.x - pad, cMax.y - pad), xCol, lw);
	dl->AddLine(ImVec2(cMax.x - pad, cMin.y + pad), ImVec2(cMin.x + pad, cMax.y - pad), xCol, lw);
}

static void DrawTextRight(ImDrawList* dl, ImFont* font, float fontSz, float rightX, float y, ImU32 col, const char* text)
{
	if (!font || !text) return;
	ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, text);
	dl->AddText(font, fontSz, ImVec2(floorf(rightX - sz.x), floorf(y)), col, text);
}

static void DrawTextCentered(ImDrawList* dl, ImFont* font, float fontSz, float centerX, float y, ImU32 col, const char* text)
{
	if (!font || !text) return;
	ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, text);
	dl->AddText(font, fontSz, ImVec2(floorf(centerX - sz.x * 0.5f), floorf(y)), col, text);
}

static void DrawCS16PingBars(ImDrawList* dl, float x, float centerY, int ping, float s)
{
	ImU32 barCol = (ping < 50) ? IM_COL32(142, 224, 118, 255) :
	               (ping < 100) ? IM_COL32(230, 198, 92, 255) :
	                              IM_COL32(232, 108, 96, 255);
	ImU32 offCol = IM_COL32(78, 86, 70, 220);

	int litBars = (ping < 50) ? 3 : ((ping < 100) ? 2 : 1);
	float bw = floorf(3.0f * s);
	if (bw < 2.0f) bw = 2.0f;
	float gap = floorf(2.0f * s);
	if (gap < 1.0f) gap = 1.0f;
	float baseY = floorf(centerY + 6.0f * s);

	for (int b = 0; b < 3; b++)
	{
		float bh = floorf((4.5f + (float)b * 4.0f) * s);
		float bx = floorf(x + (float)b * (bw + gap));
		dl->AddRectFilled(ImVec2(bx, baseY - bh), ImVec2(bx + bw, baseY), (b < litBars) ? barCol : offCol);
	}
}

static void GetCurrentMapShortName(char* out, size_t outSize)
{
	if (!out || outSize == 0) return;
	out[0] = '\0';
	if (!gEngfuncs.pfnGetLevelName) return;
	const char* raw = gEngfuncs.pfnGetLevelName();
	if (!raw || !raw[0]) return;

	const char* base = strrchr(raw, '/');
	if (!base) base = strrchr(raw, '\\');
	base = base ? (base + 1) : raw;

	strncpy(out, base, outSize - 1);
	out[outSize - 1] = '\0';

	char* dot = strrchr(out, '.');
	if (dot && !stricmp(dot, ".bsp"))
		*dot = '\0';
}

static const char* GetScoreboardModeTitle(void)
{
	if (g_HUDState.retake.active)
		return "Retake";
	if (g_HUDState.escalation.active)
		return "Escalation";
	if (g_HUDState.snowball.active)
		return "Snowballs";
	if (g_HUDState.scoutsman.active)
		return g_HUDState.scoutsman.ffa ? "Scoutsman — FFA" : "Scoutsman";
	if (g_HUDState.vipBounty.active)
		return "VIP Bounty";
	if (vh_dm_topbar && vh_dm_topbar->value > 0.0f)
		return "Deathmatch — FFA";
	return VHLoc("Матч", "Match");
}

static ImVec2 GetScaledMousePos(float screenW, float screenH)
{
	HWND hWnd = ValorantGUI_GetGameWindow();
	if (hWnd)
	{
		POINT pt;
		RECT rc;
		if (GetCursorPos(&pt) && ScreenToClient(hWnd, &pt) && GetClientRect(hWnd, &rc) && rc.right > 0 && rc.bottom > 0)
		{
			float mx = (float)pt.x * (screenW / (float)rc.right);
			float my = (float)pt.y * (screenH / (float)rc.bottom);
			ImGui::GetIO().AddMousePosEvent(mx, my);
			return ImVec2(mx, my);
		}
	}
	return ImGui::GetIO().MousePos;
}

static bool IsPointInRect(ImVec2 pt, ImVec2 rMin, ImVec2 rMax)
{
	return (pt.x >= rMin.x && pt.x <= rMax.x && pt.y >= rMin.y && pt.y <= rMax.y);
}

static void GatherMatchPlayers(std::vector<CS2MatchPlayer>& outPlayers, int& outLocalIdx, bool& outHasAnyAvatar)
{
	outPlayers.clear();
	outHasAnyAvatar = false;
	ValorantStats_UpdatePings();

	cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
	outLocalIdx = pLocal ? pLocal->index : 0;

	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(i, &info);
		if (!info.name || info.name[0] == '\0')
			continue;

		CS2MatchPlayer p;
		memset(&p, 0, sizeof(p));
		p.index = i;
		strncpy(p.name, info.name, sizeof(p.name) - 1);
		p.steamId = info.m_nSteamID;
		p.ping = info.ping;
		p.isLocal = (i == outLocalIdx) || (info.thisplayer != 0);
		p.isAlive = g_HUDState.players[i].alive;
		p.isBot = ValorantHUD_IsPlayerBot(i);

		const MatchPlayerStats& ms = ValorantStats_GetMatchStats(i);
		p.kills = g_HUDState.players[i].frags;
		p.deaths = g_HUDState.players[i].deaths;
		p.headshots = ms.headshots;
		p.knifeKills = ms.knifeKills;

		int safeK = (p.kills > 0) ? p.kills : 0;
		p.kd = (p.deaths <= 0) ? (float)safeK : ((float)safeK / (float)p.deaths);
		p.hsPct = (safeK <= 0) ? 0 : (p.headshots * 100 / safeK);
		if (p.hsPct > 100) p.hsPct = 100;
		p.knifePct = (safeK <= 0) ? 0 : (p.knifeKills * 100 / safeK);
		if (p.knifePct > 100) p.knifePct = 100;

		if (!p.isBot)
		{
			bool isBotDetected = false;
			GLuint avTex = ValorantHUD_GetPlayerAvatar(p.index, &isBotDetected);
			if (avTex != 0 && !isBotDetected)
				outHasAnyAvatar = true;
		}

		outPlayers.push_back(p);
	}

	std::sort(outPlayers.begin(), outPlayers.end(), [](const CS2MatchPlayer& a, const CS2MatchPlayer& b) {
		if (a.kills != b.kills) return a.kills > b.kills;
		if (fabsf(a.kd - b.kd) > 0.0001f) return a.kd > b.kd;
		if (a.deaths != b.deaths) return a.deaths < b.deaths;
		if (a.isLocal != b.isLocal) return a.isLocal > b.isLocal;
		return a.index < b.index;
	});
}

static void DrawCS16MatchTable(ImDrawList* dl, const std::vector<CS2MatchPlayer>& players, bool hasAnyAvatar,
	float listX, float listY, float listW, float listH, float colHeaderH, float rowH, float s)
{
	ImFont* fHeader  = g_pFontSBHeader  ? g_pFontSBHeader  : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny);
	ImFont* fRow     = g_pFontSBRow     ? g_pFontSBRow     : (g_pFontCS2Row    ? g_pFontCS2Row    : g_pFontSmall);
	ImFont* fRowBold = g_pFontSBRowBold ? g_pFontSBRowBold : (g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontMediumBold);
	ImFont* fSmall   = g_pFontSBSmall   ? g_pFontSBSmall   : (g_pFontCS2Sub    ? g_pFontCS2Sub    : g_pFontSmall);

	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	// Sunken olive list well
	DrawCS16BevelBox(dl, listX, listY, listX + listW, listY + listH, CS16Col::BgList, true, s);

	// Inner coordinates inside the bevel
	float innerX = listX + t;
	float innerY = listY + t;
	float innerW = listW - t * 2.0f;
	float innerH = listH - t * 2.0f;

	// Column layout (numeric columns cleanly right-aligned!)
	float padR = floorf(20.0f * s);
	float rankW = floorf(56.0f * s);
	float pingW = floorf(92.0f * s);

	float wKnife = floorf(104.0f * s);
	float wHS    = floorf(90.0f * s);
	float wKD    = floorf(92.0f * s);
	float wD     = floorf(98.0f * s);
	float wK     = floorf(110.0f * s);

	float rightEdge = innerX + innerW - padR;
	float rKnife = rightEdge;
	float rHS    = rKnife - wKnife;
	float rKD    = rHS    - wHS;
	float rD     = rKD    - wKD;
	float rK     = rD     - wD;
	float statsDivX = floorf(rK - wK - 8.0f * s);

	float rankCenterX = innerX + rankW * 0.5f;
	float pingLeftX   = innerX + rankW + floorf(8.0f * s);
	float pingRightX  = innerX + rankW + pingW - floorf(10.0f * s);
	float playerColX  = innerX + rankW + pingW + floorf(16.0f * s);
	float playerMaxX  = statsDivX - floorf(14.0f * s);

	// Column header bar
	dl->AddRectFilled(ImVec2(innerX, innerY), ImVec2(innerX + innerW, innerY + colHeaderH), CS16Col::BgColHeader);
	dl->AddRectFilled(ImVec2(innerX, innerY + colHeaderH - t), ImVec2(innerX + innerW, innerY + colHeaderH), CS16Col::BorderDark);

	if (fHeader)
	{
		float hdrSz = fHeader->FontSize;
		float hdrY = floorf(innerY + (colHeaderH - hdrSz) * 0.5f);
		DrawTextCentered(dl, fHeader, hdrSz, rankCenterX, hdrY, CS16Col::TextMuted, "#");
		DrawTextRight(dl, fHeader, hdrSz, pingRightX, hdrY, CS16Col::TextMuted, VHLoc("ПИНГ", "PING"));
		dl->AddText(fHeader, hdrSz, ImVec2(playerColX, hdrY), CS16Col::TextMuted, VHLoc("ИГРОК", "PLAYER"));
		DrawTextRight(dl, fHeader, hdrSz, rK,     hdrY, CS16Col::TextMuted, VHLoc("УБИЙСТВА", "KILLS"));
		DrawTextRight(dl, fHeader, hdrSz, rD,     hdrY, CS16Col::TextMuted, VHLoc("СМЕРТИ", "DEATHS"));
		DrawTextRight(dl, fHeader, hdrSz, rKD,    hdrY, CS16Col::TextMuted, "K/D");
		DrawTextRight(dl, fHeader, hdrSz, rHS,    hdrY, CS16Col::TextMuted, "HS%");
		DrawTextRight(dl, fHeader, hdrSz, rKnife, hdrY, CS16Col::TextMuted, "KNIFE%");
	}

	// Subtle vertical section dividers
	float divTopY = innerY + floorf(4.0f * s);
	float divBotY = innerY + innerH - floorf(2.0f * s);
	dl->AddRectFilled(ImVec2(innerX + rankW, divTopY), ImVec2(innerX + rankW + 1.0f, divBotY), CS16Col::LineCol);
	dl->AddRectFilled(ImVec2(innerX + rankW + pingW, divTopY), ImVec2(innerX + rankW + pingW + 1.0f, divBotY), CS16Col::LineCol);
	dl->AddRectFilled(ImVec2(statsDivX, divTopY), ImVec2(statsDivX + 1.0f, divBotY), CS16Col::LineCol);

	// Auto-fit text scale slightly if a 32-player server compresses rows below 30px*s
	float textFit = 1.0f;
	float rowSzRef = fRow ? fRow->FontSize : (16.5f * s);
	if (rowH < rowSzRef + 8.0f * s)
	{
		textFit = (rowH - 6.0f * s) / rowSzRef;
		if (textFit < 0.72f) textFit = 0.72f;
	}

	float avSize = floorf(rowH - 8.0f * s);
	if (avSize > floorf(28.0f * s)) avSize = floorf(28.0f * s);
	if (avSize < floorf(16.0f * s)) avSize = floorf(16.0f * s);

	float curRowY = innerY + colHeaderH;
	dl->PushClipRect(ImVec2(innerX, curRowY), ImVec2(innerX + innerW, innerY + innerH), true);

	if (players.empty())
	{
		if (fRow)
		{
			const char* emptyMsg = VHLoc("На сервере пока нет игроков", "No players on the server yet");
			DrawTextCentered(dl, fRow, fRow->FontSize, innerX + innerW * 0.5f,
				curRowY + (innerH - colHeaderH - fRow->FontSize) * 0.5f, CS16Col::TextMuted, emptyMsg);
		}
	}

	for (size_t idx = 0; idx < players.size(); idx++)
	{
		const CS2MatchPlayer& p = players[idx];
		float rY0 = floorf(curRowY);
		float rY1 = floorf(curRowY + rowH);

		// Alternating solid olive rows + subtle top-3 / CS 1.6 gold local highlight
		if (p.isLocal)
		{
			dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + innerW, rY1), CS16Col::BgRowLocal);
			dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + floorf(4.0f * s), rY1), CS16Col::BorderGold);
			dl->AddRect(ImVec2(innerX + 1.0f, rY0), ImVec2(innerX + innerW - 1.0f, rY1 - 1.0f), CS16Col::BorderGold, 0.0f, 0, 1.0f);
		}
		else if (idx == 0 && p.kills > 0)
		{
			dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + innerW, rY1), CS16Col::BgRowTop1);
		}
		else if (idx == 1 && p.kills > 0)
		{
			dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + innerW, rY1), CS16Col::BgRowTop2);
		}
		else if (idx == 2 && p.kills > 0)
		{
			dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + innerW, rY1), CS16Col::BgRowTop3);
		}
		else
		{
			dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + innerW, rY1), (idx % 2 == 0) ? CS16Col::BgRowEven : CS16Col::BgRowOdd);
		}

		// Crisp horizontal divider between every row
		if (!p.isLocal)
			dl->AddRectFilled(ImVec2(innerX, rY1 - 1.0f), ImVec2(innerX + innerW, rY1), CS16Col::LineRow);

		// Keep faint vertical guide lines visible inside rows
		dl->AddRectFilled(ImVec2(innerX + rankW, rY0), ImVec2(innerX + rankW + 1.0f, rY1), CS16Col::LineCol);
		dl->AddRectFilled(ImVec2(innerX + rankW + pingW, rY0), ImVec2(innerX + rankW + pingW + 1.0f, rY1), CS16Col::LineCol);
		dl->AddRectFilled(ImVec2(statsDivX, rY0), ImVec2(statsDivX + 1.0f, rY1), CS16Col::LineCol);

		float rowCenterY = (rY0 + rY1) * 0.5f;
		float rowFontSz = (fRow ? fRow->FontSize : (16.5f * s)) * textFit;
		float boldFontSz = (fRowBold ? fRowBold->FontSize : (16.5f * s)) * textFit;
		float smallFontSz = (fSmall ? fSmall->FontSize : (13.5f * s)) * textFit;
		float textY = floorf(rowCenterY - rowFontSz * 0.5f);
		float boldTextY = floorf(rowCenterY - boldFontSz * 0.5f);
		float smallTextY = floorf(rowCenterY - smallFontSz * 0.5f);

		// 1. Rank
		char szRank[16];
		snprintf(szRank, sizeof(szRank), "%zu", idx + 1);
		ImU32 colRank = p.isLocal ? CS16Col::TextLocal :
		                (idx == 0 && p.kills > 0) ? CS16Col::TextRank1 :
		                (idx == 1 && p.kills > 0) ? CS16Col::TextRank2 :
		                (idx == 2 && p.kills > 0) ? CS16Col::TextRank3 :
		                                            CS16Col::TextMuted;
		DrawTextCentered(dl, fRowBold, boldFontSz, rankCenterX, boldTextY, colRank, szRank);

		// 2. Ping (BOT cleanly labeled in muted olive; humans get bars + real ms)
		if (p.isBot)
		{
			DrawTextRight(dl, fSmall, smallFontSz, pingRightX, smallTextY, p.isLocal ? CS16Col::TextLocal : CS16Col::TextDim, "BOT");
		}
		else
		{
			int dispPing = (p.ping >= 0) ? p.ping : 0;
			char szPing[16];
			snprintf(szPing, sizeof(szPing), "%d", dispPing);
			ImU32 colPing = p.isLocal ? CS16Col::TextLocal :
			                (dispPing < 50) ? IM_COL32(142, 224, 118, 255) :
			                (dispPing < 100) ? IM_COL32(230, 198, 92, 255) :
			                                   IM_COL32(232, 108, 96, 255);
			DrawCS16PingBars(dl, pingLeftX, rowCenterY, dispPing, s);
			DrawTextRight(dl, fSmall, smallFontSz, pingRightX, smallTextY, colPing, szPing);
		}

		// 3. Avatar (Steam players only; NO icon for bots!) & Player Name
		float nameStartX = playerColX;
		if (hasAnyAvatar)
		{
			if (!p.isBot)
			{
				bool isBotDetected = false;
				GLuint avTex = ValorantHUD_GetPlayerAvatar(p.index, &isBotDetected);
				if (avTex != 0 && !isBotDetected)
				{
					float avY = floorf(rowCenterY - avSize * 0.5f);
					dl->AddImage((ImTextureID)(intptr_t)avTex,
						ImVec2(playerColX, avY), ImVec2(playerColX + avSize, avY + avSize),
						ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32(255, 255, 255, 255));
					// Sharp classic 1px CS 1.6 border around square avatar
					dl->AddRect(ImVec2(playerColX, avY), ImVec2(playerColX + avSize, avY + avSize),
						p.isLocal ? CS16Col::BorderGold : CS16Col::BorderDark, 0.0f, 0, 1.0f);
				}
			}
			// Keep all names aligned in one crisp vertical column whenever any Steam avatar is present
			nameStartX = playerColX + avSize + floorf(10.0f * s);
		}

		ImU32 colName = p.isLocal ? CS16Col::TextLocal : (p.isAlive ? CS16Col::TextMain : CS16Col::TextDead);
		ImFont* fNameUse = p.isLocal ? fRowBold : fRow;
		float nameFontSz = p.isLocal ? boldFontSz : rowFontSz;
		float nameTextY = p.isLocal ? boldTextY : textY;

		char dispName[64];
		strncpy(dispName, p.name, sizeof(dispName) - 1);
		dispName[sizeof(dispName) - 1] = '\0';

		float tagReserve = 0.0f;
		const char* localTag = VHLoc("[ВЫ]", "[YOU]");
		ImVec2 tagSz(0.0f, 0.0f);
		if (p.isLocal && fSmall)
		{
			tagSz = fSmall->CalcTextSizeA(smallFontSz, FLT_MAX, 0.0f, localTag);
			tagReserve = tagSz.x + 12.0f * s;
		}
		TruncateTextUTF8(fNameUse, nameFontSz, dispName, sizeof(dispName), (playerMaxX - nameStartX) - tagReserve);

		if (fNameUse)
		{
			dl->AddText(fNameUse, nameFontSz, ImVec2(nameStartX + 1.0f, nameTextY + 1.0f), IM_COL32(18, 22, 14, 150), dispName);
			dl->AddText(fNameUse, nameFontSz, ImVec2(nameStartX, nameTextY), colName, dispName);
			if (p.isLocal && fSmall)
			{
				ImVec2 nameSz = fNameUse->CalcTextSizeA(nameFontSz, FLT_MAX, 0.0f, dispName);
				dl->AddText(fSmall, smallFontSz, ImVec2(floorf(nameStartX + nameSz.x + 10.0f * s), smallTextY), CS16Col::TextGold, localTag);
			}
		}

		// 4. Right-aligned crisp tabular stats
		char szK[16], szD[16], szKD[16], szHS[16], szKnife[16];
		snprintf(szK, sizeof(szK), "%d", p.kills);
		snprintf(szD, sizeof(szD), "%d", p.deaths);
		snprintf(szKD, sizeof(szKD), "%.2f", p.kd);
		snprintf(szHS, sizeof(szHS), "%d%%", p.hsPct);
		snprintf(szKnife, sizeof(szKnife), "%d%%", p.knifePct);

		ImU32 colK     = p.isLocal ? CS16Col::TextLocal : (p.isAlive ? CS16Col::TextMain : CS16Col::TextDead);
		ImU32 colD     = p.isLocal ? CS16Col::TextLocal : CS16Col::TextMuted;
		ImU32 colKD    = p.isLocal ? CS16Col::TextLocal : ((p.kd >= 1.0f) ? CS16Col::TextKDGood : CS16Col::TextKDLow);
		ImU32 colHS    = p.isLocal ? CS16Col::TextLocal : ((p.hsPct > 0) ? CS16Col::TextHS : CS16Col::TextDim);
		ImU32 colKnife = p.isLocal ? CS16Col::TextLocal : ((p.knifePct > 0) ? CS16Col::TextKnife : CS16Col::TextDim);

		if (fRowBold && fRow)
		{
			DrawTextRight(dl, fRowBold, boldFontSz, rK,     boldTextY, colK,     szK);
			DrawTextRight(dl, fRow,     rowFontSz,  rD,     textY,     colD,     szD);
			DrawTextRight(dl, fRowBold, boldFontSz, rKD,    boldTextY, colKD,    szKD);
			DrawTextRight(dl, fRow,     rowFontSz,  rHS,    textY,     colHS,    szHS);
			DrawTextRight(dl, fRow,     rowFontSz,  rKnife, textY,     colKnife, szKnife);
		}

		curRowY += rowH;
	}

	dl->PopClipRect();
}

void DrawCS2MatchScoreboard(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	(void)scale;
	(void)curTime;

	float s = GetScoreboardScale(screenH);
	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	std::vector<CS2MatchPlayer> players;
	int localIdx = 0;
	bool hasAnyAvatar = false;
	GatherMatchPlayers(players, localIdx, hasAnyAvatar);

	// 1. Clean full-screen backdrop (zero blur corruption / zero zoomed crop)
	DrawScoreboardBackdrop(drawList, screenW, screenH, s);

	ImFont* fTitle  = g_pFontSBTitle  ? g_pFontSBTitle  : (g_pFontCS2Title  ? g_pFontCS2Title  : g_pFontMediumBold);
	ImFont* fTab    = g_pFontSBTab    ? g_pFontSBTab    : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontSmall);
	ImFont* fSmall  = g_pFontSBSmall  ? g_pFontSBSmall  : (g_pFontCS2Sub    ? g_pFontCS2Sub    : g_pFontSmall);
	ImFont* fHeader = g_pFontSBHeader ? g_pFontSBHeader : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny);

	// 2. Classic CS 1.6 olive window dimensions (true resolution scaling, spacious & balanced)
	float maxW = screenW - 48.0f * s;
	if (maxW > screenW * 0.92f) maxW = screenW * 0.92f;
	float panelW = floorf(1160.0f * s);
	if (panelW > maxW) panelW = floorf(maxW);

	float pad        = floorf(12.0f * s);
	float titleH     = floorf(38.0f * s);
	float tabAreaH   = floorf(34.0f * s);
	float colHeaderH = floorf(34.0f * s);
	float footerH    = floorf(50.0f * s);

	int pCount = (int)players.size();
	float fixedChromeH = titleH + tabAreaH + pad * 2.0f + colHeaderH + footerH + floorf(10.0f * s);
	float maxRowsH = screenH - fixedChromeH - 56.0f * s;
	float rowH = floorf(37.0f * s);
	if (pCount > 0 && (float)pCount * rowH > maxRowsH)
	{
		rowH = floorf(maxRowsH / (float)pCount);
		if (rowH < floorf(23.0f * s)) rowH = floorf(23.0f * s);
	}
	float rowsH = (pCount > 0) ? ((float)pCount * rowH) : floorf(84.0f * s);
	float listH = colHeaderH + rowsH + t * 2.0f;
	float bodyH = pad * 2.0f + listH + footerH;
	float panelH = titleH + tabAreaH + bodyH + pad * 0.5f;

	float panelX = floorf((screenW - panelW) * 0.5f);
	float panelY = floorf((screenH - panelH) * 0.5f);
	if (panelY < floorf(12.0f * s)) panelY = floorf(12.0f * s);

	// 3. Soft outer shadow + outer dark frame + main raised CS 1.6 olive window
	drawList->AddRectFilled(
		ImVec2(panelX + floorf(4.0f * s), panelY + floorf(5.0f * s)),
		ImVec2(panelX + panelW + floorf(4.0f * s), panelY + panelH + floorf(5.0f * s)),
		IM_COL32(0, 0, 0, 120));
	drawList->AddRect(
		ImVec2(panelX - 1.0f, panelY - 1.0f),
		ImVec2(panelX + panelW + 1.0f, panelY + panelH + 1.0f),
		CS16Col::BorderOuter, 0.0f, 0, 1.0f);
	DrawCS16BevelBox(drawList, panelX, panelY, panelX + panelW, panelY + panelH, CS16Col::BgPanel, false, s);

	// 4. Title bar (classic CS 1.6 Options dialog top strip)
	drawList->AddRectFilled(
		ImVec2(panelX + t, panelY + t),
		ImVec2(panelX + panelW - t, panelY + titleH),
		CS16Col::BgTitle);

	float iconSz = floorf(15.0f * s);
	DrawCS16WindowIcon(drawList, panelX + pad + 2.0f * s, panelY + (titleH - iconSz) * 0.5f, iconSz);

	char mapName[64];
	GetCurrentMapShortName(mapName, sizeof(mapName));
	char titleBuf[128];
	snprintf(titleBuf, sizeof(titleBuf), VHLoc("Таблица счёта — %s", "Scoreboard — %s"), GetScoreboardModeTitle());

	if (fTitle)
	{
		float tx = floorf(panelX + pad + iconSz + 10.0f * s);
		float ty = floorf(panelY + (titleH - fTitle->FontSize) * 0.5f);
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(18, 22, 14, 180), titleBuf);
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(tx, ty), CS16Col::TextMain, titleBuf);
	}

	// Decorative classic beveled [X] button (matching reference)
	float closeSz = floorf(22.0f * s);
	ImVec2 closeMin(floorf(panelX + panelW - pad - closeSz), floorf(panelY + (titleH - closeSz) * 0.5f));
	ImVec2 closeMax(closeMin.x + closeSz, closeMin.y + closeSz);
	DrawCS16CloseButton(drawList, closeMin, closeMax, false, s);

	// Map badge cleanly left of [X]
	if (mapName[0] && fSmall)
	{
		char mapBadge[96];
		snprintf(mapBadge, sizeof(mapBadge), VHLoc("Карта: %s", "Map: %s"), mapName);
		float my = floorf(panelY + (titleH - fSmall->FontSize) * 0.5f);
		DrawTextRight(drawList, fSmall, fSmall->FontSize, closeMin.x - 14.0f * s, my, CS16Col::TextGold, mapBadge);
	}

	// 5. Classic CS 1.6 Tab Strip (active "Текущий матч" seamlessly merges into body!)
	float bodyX = panelX + pad;
	float bodyW = panelW - pad * 2.0f;
	float bodyTopY = panelY + titleH + tabAreaH;
	float bodyBotY = bodyTopY + bodyH;

	DrawCS16BevelBox(drawList, bodyX, bodyTopY, bodyX + bodyW, bodyBotY, CS16Col::BgPanel, false, s);

	float tab1W = floorf(190.0f * s);
	float tab2W = floorf(210.0f * s);
	float tabYTop = panelY + titleH + floorf(3.0f * s);
	size_t allTimeCnt = ValorantStats_GetAllTimePlayers().size();
	char tab2Label[64];
	if (allTimeCnt > 0)
		snprintf(tab2Label, sizeof(tab2Label), VHLoc("За всё время (%zu)", "All-Time (%zu)"), allTimeCnt);
	else
		snprintf(tab2Label, sizeof(tab2Label), "%s", VHLoc("За всё время", "All-Time"));

	DrawCS16Tab(drawList, fTab, fTab ? fTab->FontSize : 15.0f * s, bodyX, tabYTop, tab1W, bodyTopY, VHLoc("Текущий матч", "Current Match"), true, false, s);
	DrawCS16Tab(drawList, fTab, fTab ? fTab->FontSize : 15.0f * s, bodyX + tab1W + floorf(3.0f * s), tabYTop, tab2W, bodyTopY, tab2Label, false, false, s);

	// 6. Sunken Match Player List Table
	float listX = bodyX + pad;
	float listY = bodyTopY + pad;
	float listW = bodyW - pad * 2.0f;
	DrawCS16MatchTable(drawList, players, hasAnyAvatar, listX, listY, listW, listH, colHeaderH, rowH, s);

	// 7. Etched divider + Classic CS 1.6 Footer Strip
	float footY = listY + listH + floorf(6.0f * s);
	DrawCS16EtchedHLine(drawList, listX, listX + listW, footY, s);

	float footCenterY = footY + (bodyBotY - footY) * 0.5f;
	if (fSmall)
	{
		char szSummary[160];
		if (!players.empty())
			snprintf(szSummary, sizeof(szSummary), VHLoc("Игроков: %d   •   Лидер: %s (%d)", "Players: %d   •   Leader: %s (%d)"), pCount, players[0].name, players[0].kills);
		else
			snprintf(szSummary, sizeof(szSummary), "%s", VHLoc("Игроков: 0", "Players: 0"));
		drawList->AddText(fSmall, fSmall->FontSize, ImVec2(listX, floorf(footCenterY - fSmall->FontSize * 0.5f)), CS16Col::TextMuted, szSummary);
	}

	// Clean CS 1.6 keycap hint on the right
	if (fHeader)
	{
		const char* hintText = VHLoc("2× TAB — Таблица за всё время", "2× TAB — All-Time Leaderboard");
		ImVec2 hSz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, hintText);
		float badgeW = hSz.x + 24.0f * s;
		float badgeH = floorf(28.0f * s);
		float bx = listX + listW - badgeW;
		float by = floorf(footCenterY - badgeH * 0.5f);
		DrawCS16BevelBox(drawList, bx, by, bx + badgeW, by + badgeH, CS16Col::BgKeycap, true, s);
		drawList->AddText(fHeader, fHeader->FontSize,
			ImVec2(floorf(bx + (badgeW - hSz.x) * 0.5f), floorf(by + (badgeH - hSz.y) * 0.5f)),
			CS16Col::TextGold, hintText);
	}
}

static bool s_bAllTimeModalShowMatchTab = false;

static void DrawCS16AllTimeTable(float listX, float listY, float listW, float listH, float colHeaderH, float s)
{
	ImDrawList* bgDL = ImGui::GetBackgroundDrawList();
	ImFont* fHeader  = g_pFontSBHeader  ? g_pFontSBHeader  : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny);
	ImFont* fRow     = g_pFontSBRow     ? g_pFontSBRow     : (g_pFontCS2Row    ? g_pFontCS2Row    : g_pFontSmall);
	ImFont* fRowBold = g_pFontSBRowBold ? g_pFontSBRowBold : (g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontMediumBold);
	ImFont* fSmall   = g_pFontSBSmall   ? g_pFontSBSmall   : (g_pFontCS2Sub    ? g_pFontCS2Sub    : g_pFontSmall);

	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	DrawCS16BevelBox(bgDL, listX, listY, listX + listW, listY + listH, CS16Col::BgList, true, s);

	float innerX = listX + t;
	float innerY = listY + t;
	float innerW = listW - t * 2.0f;
	float innerH = listH - t * 2.0f;

	float scrollbarReserve = floorf(18.0f * s);
	float padR = floorf(16.0f * s);
	float rankW = floorf(70.0f * s);

	float wKnife = floorf(104.0f * s);
	float wHS    = floorf(90.0f * s);
	float wKD    = floorf(92.0f * s);
	float wD     = floorf(98.0f * s);
	float wK     = floorf(110.0f * s);

	float rightEdge = innerX + innerW - scrollbarReserve - padR;
	float rKnife = rightEdge;
	float rHS    = rKnife - wKnife;
	float rKD    = rHS    - wHS;
	float rD     = rKD    - wKD;
	float rK     = rD     - wD;
	float statsDivX = floorf(rK - wK - 8.0f * s);

	float rankCenterX = innerX + rankW * 0.5f;
	float playerColX  = innerX + rankW + floorf(16.0f * s);
	float playerMaxX  = statsDivX - floorf(14.0f * s);

	// Header bar (drawn on background list, stays fixed while rows scroll!)
	bgDL->AddRectFilled(ImVec2(innerX, innerY), ImVec2(innerX + innerW, innerY + colHeaderH), CS16Col::BgColHeader);
	bgDL->AddRectFilled(ImVec2(innerX, innerY + colHeaderH - t), ImVec2(innerX + innerW, innerY + colHeaderH), CS16Col::BorderDark);

	if (fHeader)
	{
		float hdrSz = fHeader->FontSize;
		float hdrY = floorf(innerY + (colHeaderH - hdrSz) * 0.5f);
		DrawTextCentered(bgDL, fHeader, hdrSz, rankCenterX, hdrY, CS16Col::TextMuted, VHLoc("РАНГ", "RANK"));
		bgDL->AddText(fHeader, hdrSz, ImVec2(playerColX, hdrY), CS16Col::TextMuted, VHLoc("ИГРОК", "PLAYER"));
		DrawTextRight(bgDL, fHeader, hdrSz, rK,     hdrY, CS16Col::TextMuted, VHLoc("УБИЙСТВА", "KILLS"));
		DrawTextRight(bgDL, fHeader, hdrSz, rD,     hdrY, CS16Col::TextMuted, VHLoc("СМЕРТИ", "DEATHS"));
		DrawTextRight(bgDL, fHeader, hdrSz, rKD,    hdrY, CS16Col::TextMuted, "K/D");
		DrawTextRight(bgDL, fHeader, hdrSz, rHS,    hdrY, CS16Col::TextMuted, "HS%");
		DrawTextRight(bgDL, fHeader, hdrSz, rKnife, hdrY, CS16Col::TextMuted, "KNIFE%");
	}
	bgDL->AddRectFilled(ImVec2(innerX + rankW, innerY + 4.0f * s), ImVec2(innerX + rankW + 1.0f, innerY + colHeaderH - t), CS16Col::LineCol);
	bgDL->AddRectFilled(ImVec2(statsDivX, innerY + 4.0f * s), ImVec2(statsDivX + 1.0f, innerY + colHeaderH - t), CS16Col::LineCol);

	// Scrollable rows child window styled 100% in CS 1.6 Olive VGUI2 colors (overrides pink Valorant ImGui theme!)
	const std::vector<AllTimePlayerEntry>& allPlayers = ValorantStats_GetAllTimePlayers();
	bool hasAnyAvatar = false;
	for (size_t i = 0; i < allPlayers.size(); i++)
	{
		if (allPlayers[i].steamId != 0 && ValorantHUD_GetAvatarBySteamID(allPlayers[i].steamId) != 0)
		{
			hasAnyAvatar = true;
			break;
		}
	}

	cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer();
	hud_player_info_t localInfo;
	memset(&localInfo, 0, sizeof(localInfo));
	if (pLocal)
		gEngfuncs.pfnGetPlayerInfo(pLocal->index, &localInfo);

	float childX = innerX;
	float childY = innerY + colHeaderH;
	float childW = innerW;
	float childH = innerH - colHeaderH;

	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.14f, 0.16f, 0.12f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.20f, 0.24f, 0.18f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.35f, 0.41f, 0.31f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.45f, 0.52f, 0.40f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, ImVec4(0.62f, 0.56f, 0.22f, 1.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, scrollbarReserve);

	ImGui::SetNextWindowPos(ImVec2(childX, childY), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(childW, childH), ImGuiCond_Always);
	ImGuiWindowFlags hostFlags =
		ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoBackground |
		ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_AlwaysVerticalScrollbar;

	if (ImGui::Begin("##CS16AllTimeRows", NULL, hostFlags))
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		float rowH = floorf(38.0f * s);
		float rowW = innerW - scrollbarReserve;
		float startY = ImGui::GetCursorScreenPos().y;
		float curRowY = startY;

		float avSize = floorf(rowH - 10.0f * s);
		if (avSize > floorf(28.0f * s)) avSize = floorf(28.0f * s);

		float rowSz = fRow ? fRow->FontSize : (16.5f * s);
		float boldSz = fRowBold ? fRowBold->FontSize : (16.5f * s);
		float smallSz = fSmall ? fSmall->FontSize : (13.5f * s);

		if (allPlayers.empty())
		{
			if (fRow)
			{
				const char* emptyMsg = VHLoc("Статистика пуста. Делайте фраги на сервере, чтобы попасть в таблицу лидеров.",
				                             "No stats yet. Get kills on the server to appear on the leaderboard.");
				DrawTextCentered(dl, fRow, rowSz, childX + rowW * 0.5f, childY + (childH - rowSz) * 0.5f, CS16Col::TextMuted, emptyMsg);
			}
			ImGui::Dummy(ImVec2(rowW, childH));
		}
		else
		{
			for (size_t i = 0; i < allPlayers.size(); i++)
			{
				const AllTimePlayerEntry& entry = allPlayers[i];
				bool isLocal = false;
				if (localInfo.name && localInfo.name[0])
				{
					if (entry.steamId != 0 && localInfo.m_nSteamID != 0 && entry.steamId == localInfo.m_nSteamID)
						isLocal = true;
					else if (!stricmp(entry.name, localInfo.name))
						isLocal = true;
				}

				int safeK = (entry.kills > 0) ? entry.kills : 0;
				float kd = (entry.deaths <= 0) ? (float)safeK : ((float)safeK / (float)entry.deaths);
				int hsPct = (safeK <= 0) ? 0 : (entry.headshots * 100 / safeK);
				if (hsPct > 100) hsPct = 100;
				int knifePct = (safeK <= 0) ? 0 : (entry.knifeKills * 100 / safeK);
				if (knifePct > 100) knifePct = 100;

				float rY0 = floorf(curRowY);
				float rY1 = floorf(curRowY + rowH);

				if (isLocal)
				{
					dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + rowW, rY1), CS16Col::BgRowLocal);
					dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + floorf(4.0f * s), rY1), CS16Col::BorderGold);
					dl->AddRect(ImVec2(innerX + 1.0f, rY0), ImVec2(innerX + rowW - 1.0f, rY1 - 1.0f), CS16Col::BorderGold, 0.0f, 0, 1.0f);
				}
				else if (i == 0)
				{
					dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + rowW, rY1), CS16Col::BgRowTop1);
				}
				else if (i == 1)
				{
					dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + rowW, rY1), CS16Col::BgRowTop2);
				}
				else if (i == 2)
				{
					dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + rowW, rY1), CS16Col::BgRowTop3);
				}
				else
				{
					dl->AddRectFilled(ImVec2(innerX, rY0), ImVec2(innerX + rowW, rY1), (i % 2 == 0) ? CS16Col::BgRowEven : CS16Col::BgRowOdd);
				}

				if (!isLocal)
					dl->AddRectFilled(ImVec2(innerX, rY1 - 1.0f), ImVec2(innerX + rowW, rY1), CS16Col::LineRow);

				dl->AddRectFilled(ImVec2(innerX + rankW, rY0), ImVec2(innerX + rankW + 1.0f, rY1), CS16Col::LineCol);
				dl->AddRectFilled(ImVec2(statsDivX, rY0), ImVec2(statsDivX + 1.0f, rY1), CS16Col::LineCol);

				float rowCenterY = (rY0 + rY1) * 0.5f;
				float textY = floorf(rowCenterY - rowSz * 0.5f);
				float boldTextY = floorf(rowCenterY - boldSz * 0.5f);
				float smallTextY = floorf(rowCenterY - smallSz * 0.5f);

				char szRank[24];
				snprintf(szRank, sizeof(szRank), "#%zu", i + 1);
				ImU32 colRank = isLocal ? CS16Col::TextLocal :
				                (i == 0) ? CS16Col::TextRank1 :
				                (i == 1) ? CS16Col::TextRank2 :
				                (i == 2) ? CS16Col::TextRank3 :
				                           CS16Col::TextMuted;
				DrawTextCentered(dl, fRowBold, boldSz, rankCenterX, boldTextY, colRank, szRank);

				float nameStartX = playerColX;
				if (hasAnyAvatar)
				{
					if (entry.steamId != 0)
					{
						GLuint avTex = ValorantHUD_GetAvatarBySteamID(entry.steamId);
						if (avTex != 0)
						{
							float avY = floorf(rowCenterY - avSize * 0.5f);
							dl->AddImage((ImTextureID)(intptr_t)avTex,
								ImVec2(playerColX, avY), ImVec2(playerColX + avSize, avY + avSize),
								ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32(255, 255, 255, 255));
							dl->AddRect(ImVec2(playerColX, avY), ImVec2(playerColX + avSize, avY + avSize),
								isLocal ? CS16Col::BorderGold : CS16Col::BorderDark, 0.0f, 0, 1.0f);
						}
					}
					nameStartX = playerColX + avSize + floorf(10.0f * s);
				}

				char dispName[64];
				strncpy(dispName, entry.name, sizeof(dispName) - 1);
				dispName[sizeof(dispName) - 1] = '\0';

				ImFont* fNameUse = isLocal ? fRowBold : fRow;
				float nameSz = isLocal ? boldSz : rowSz;
				float nameY = isLocal ? boldTextY : textY;
				const char* localTag = VHLoc("[ВЫ]", "[YOU]");
				float tagReserve = (isLocal && fSmall) ? (fSmall->CalcTextSizeA(smallSz, FLT_MAX, 0.0f, localTag).x + 12.0f * s) : 0.0f;
				TruncateTextUTF8(fNameUse, nameSz, dispName, sizeof(dispName), (playerMaxX - nameStartX) - tagReserve);

				if (fNameUse)
				{
					dl->AddText(fNameUse, nameSz, ImVec2(nameStartX + 1.0f, nameY + 1.0f), IM_COL32(18, 22, 14, 150), dispName);
					dl->AddText(fNameUse, nameSz, ImVec2(nameStartX, nameY), isLocal ? CS16Col::TextLocal : CS16Col::TextMain, dispName);
					if (isLocal && fSmall)
					{
						ImVec2 nSz = fNameUse->CalcTextSizeA(nameSz, FLT_MAX, 0.0f, dispName);
						dl->AddText(fSmall, smallSz, ImVec2(floorf(nameStartX + nSz.x + 10.0f * s), smallTextY), CS16Col::TextGold, localTag);
					}
				}

				char szK[16], szD[16], szKD[16], szHS[16], szKnife[16];
				snprintf(szK, sizeof(szK), "%d", entry.kills);
				snprintf(szD, sizeof(szD), "%d", entry.deaths);
				snprintf(szKD, sizeof(szKD), "%.2f", kd);
				snprintf(szHS, sizeof(szHS), "%d%%", hsPct);
				snprintf(szKnife, sizeof(szKnife), "%d%%", knifePct);

				ImU32 colKD    = isLocal ? CS16Col::TextLocal : ((kd >= 1.0f) ? CS16Col::TextKDGood : CS16Col::TextKDLow);
				ImU32 colHS    = isLocal ? CS16Col::TextLocal : ((hsPct > 0) ? CS16Col::TextHS : CS16Col::TextDim);
				ImU32 colKnife = isLocal ? CS16Col::TextLocal : ((knifePct > 0) ? CS16Col::TextKnife : CS16Col::TextDim);

				DrawTextRight(dl, fRowBold, boldSz, rK,     boldTextY, isLocal ? CS16Col::TextLocal : CS16Col::TextMain, szK);
				DrawTextRight(dl, fRow,     rowSz,  rD,     textY,     isLocal ? CS16Col::TextLocal : CS16Col::TextMuted, szD);
				DrawTextRight(dl, fRowBold, boldSz, rKD,    boldTextY, colKD, szKD);
				DrawTextRight(dl, fRow,     rowSz,  rHS,    textY,     colHS, szHS);
				DrawTextRight(dl, fRow,     rowSz,  rKnife, textY,     colKnife, szKnife);

				curRowY += rowH;
			}
			// Register full scrollable height cleanly so mouse-wheel scrolling works accurately for any count
			ImGui::Dummy(ImVec2(rowW, (float)allPlayers.size() * rowH));
		}
	}
	ImGui::End();
	ImGui::PopStyleVar(5);
	ImGui::PopStyleColor(7);
}

void DrawCS2AllTimeScoreboard(float screenW, float screenH, float scale, float curTime)
{
	(void)scale;
	(void)curTime;

	ImDrawList* drawList = ImGui::GetBackgroundDrawList();
	float s = GetScoreboardScale(screenH);
	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	// 1. Clean full-screen backdrop
	DrawScoreboardBackdrop(drawList, screenW, screenH, s);

	// 2. Accurate scaled mouse position for hover/click hit-testing
	ImVec2 mousePos = GetScaledMousePos(screenW, screenH);
	bool mouseClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);

	ImFont* fTitle  = g_pFontSBTitle  ? g_pFontSBTitle  : (g_pFontCS2Title  ? g_pFontCS2Title  : g_pFontMediumBold);
	ImFont* fTab    = g_pFontSBTab    ? g_pFontSBTab    : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontSmall);
	ImFont* fHeader = g_pFontSBHeader ? g_pFontSBHeader : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny);
	ImFont* fSmall  = g_pFontSBSmall  ? g_pFontSBSmall  : (g_pFontCS2Sub    ? g_pFontCS2Sub    : g_pFontSmall);

	// 3. Matching classic CS 1.6 olive window dimensions
	float maxW = screenW - 48.0f * s;
	if (maxW > screenW * 0.92f) maxW = screenW * 0.92f;
	float panelW = floorf(1160.0f * s);
	if (panelW > maxW) panelW = floorf(maxW);

	float panelH = floorf(740.0f * s);
	if (panelH > screenH - 56.0f * s) panelH = floorf(screenH - 56.0f * s);

	float panelX = floorf((screenW - panelW) * 0.5f);
	float panelY = floorf((screenH - panelH) * 0.5f);

	float pad        = floorf(12.0f * s);
	float titleH     = floorf(38.0f * s);
	float tabAreaH   = floorf(34.0f * s);
	float colHeaderH = floorf(34.0f * s);
	float footerH    = floorf(52.0f * s);

	// Outer drop shadow & raised olive dialog box
	drawList->AddRectFilled(
		ImVec2(panelX + floorf(4.0f * s), panelY + floorf(5.0f * s)),
		ImVec2(panelX + panelW + floorf(4.0f * s), panelY + panelH + floorf(5.0f * s)),
		IM_COL32(0, 0, 0, 140));
	drawList->AddRect(
		ImVec2(panelX - 1.0f, panelY - 1.0f),
		ImVec2(panelX + panelW + 1.0f, panelY + panelH + 1.0f),
		CS16Col::BorderOuter, 0.0f, 0, 1.0f);
	DrawCS16BevelBox(drawList, panelX, panelY, panelX + panelW, panelY + panelH, CS16Col::BgPanel, false, s);

	// 4. Title bar
	drawList->AddRectFilled(
		ImVec2(panelX + t, panelY + t),
		ImVec2(panelX + panelW - t, panelY + titleH),
		CS16Col::BgTitle);

	float iconSz = floorf(15.0f * s);
	DrawCS16WindowIcon(drawList, panelX + pad + 2.0f * s, panelY + (titleH - iconSz) * 0.5f, iconSz);

	const char* titleText = s_bAllTimeModalShowMatchTab
		? VHLoc("Таблица счёта — Текущий матч", "Scoreboard — Current Match")
		: VHLoc("Таблица лидеров — За всё время", "Leaderboard — All-Time");
	if (fTitle)
	{
		float tx = floorf(panelX + pad + iconSz + 10.0f * s);
		float ty = floorf(panelY + (titleH - fTitle->FontSize) * 0.5f);
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(18, 22, 14, 180), titleText);
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(tx, ty), CS16Col::TextMain, titleText);
	}

	// Interactive [X] Close button
	float closeSz = floorf(22.0f * s);
	ImVec2 closeMin(floorf(panelX + panelW - pad - closeSz), floorf(panelY + (titleH - closeSz) * 0.5f));
	ImVec2 closeMax(closeMin.x + closeSz, closeMin.y + closeSz);
	bool closeHovered = IsPointInRect(mousePos, closeMin, closeMax);
	DrawCS16CloseButton(drawList, closeMin, closeMax, closeHovered, s);
	if (closeHovered && mouseClicked)
	{
		s_bAllTimeModalShowMatchTab = false;
		ValorantHUD_CloseAllTimeScoreboard();
		return;
	}

	// 5. Interactive Classic CS 1.6 Tab Strip
	float bodyX = panelX + pad;
	float bodyW = panelW - pad * 2.0f;
	float bodyTopY = panelY + titleH + tabAreaH;
	float bodyBotY = panelY + panelH - floorf(pad * 0.6f);
	DrawCS16BevelBox(drawList, bodyX, bodyTopY, bodyX + bodyW, bodyBotY, CS16Col::BgPanel, false, s);

	const std::vector<AllTimePlayerEntry>& allPlayers = ValorantStats_GetAllTimePlayers();
	char tab2Label[64];
	if (!allPlayers.empty())
		snprintf(tab2Label, sizeof(tab2Label), VHLoc("За всё время (%zu)", "All-Time (%zu)"), allPlayers.size());
	else
		snprintf(tab2Label, sizeof(tab2Label), "%s", VHLoc("За всё время", "All-Time"));

	float tab1W = floorf(190.0f * s);
	float tab2W = floorf(210.0f * s);
	float tabYTop = panelY + titleH + floorf(3.0f * s);
	ImVec2 tab1Min(bodyX, tabYTop);
	ImVec2 tab1Max(bodyX + tab1W, bodyTopY);
	ImVec2 tab2Min(bodyX + tab1W + floorf(3.0f * s), tabYTop);
	ImVec2 tab2Max(tab2Min.x + tab2W, bodyTopY);

	bool tab1Hov = !s_bAllTimeModalShowMatchTab && IsPointInRect(mousePos, tab1Min, tab1Max);
	bool tab2Hov =  s_bAllTimeModalShowMatchTab && IsPointInRect(mousePos, tab2Min, tab2Max);
	if (tab1Hov && mouseClicked) s_bAllTimeModalShowMatchTab = true;
	if (tab2Hov && mouseClicked) s_bAllTimeModalShowMatchTab = false;

	DrawCS16Tab(drawList, fTab, fTab ? fTab->FontSize : 15.0f * s, tab1Min.x, tabYTop, tab1W, bodyTopY, VHLoc("Текущий матч", "Current Match"), s_bAllTimeModalShowMatchTab, tab1Hov, s);
	DrawCS16Tab(drawList, fTab, fTab ? fTab->FontSize : 15.0f * s, tab2Min.x, tabYTop, tab2W, bodyTopY, tab2Label, !s_bAllTimeModalShowMatchTab, tab2Hov, s);

	// 6. Active Tab Table Content
	float listX = bodyX + pad;
	float listY = bodyTopY + pad;
	float listW = bodyW - pad * 2.0f;
	float listH = bodyBotY - listY - footerH - floorf(8.0f * s);

	if (s_bAllTimeModalShowMatchTab)
	{
		std::vector<CS2MatchPlayer> players;
		int localIdx = 0;
		bool hasAnyAvatar = false;
		GatherMatchPlayers(players, localIdx, hasAnyAvatar);

		float mRowH = floorf(37.0f * s);
		float mMaxRowsH = listH - colHeaderH - t * 2.0f;
		if (!players.empty() && (float)players.size() * mRowH > mMaxRowsH)
		{
			mRowH = floorf(mMaxRowsH / (float)players.size());
			if (mRowH < floorf(23.0f * s)) mRowH = floorf(23.0f * s);
		}
		DrawCS16MatchTable(drawList, players, hasAnyAvatar, listX, listY, listW, listH, colHeaderH, mRowH, s);
	}
	else
	{
		DrawCS16AllTimeTable(listX, listY, listW, listH, colHeaderH, s);
	}

	// 7. Etched divider + Footer with classic CS 1.6 "Закрыть" button
	float footY = listY + listH + floorf(6.0f * s);
	DrawCS16EtchedHLine(drawList, listX, listX + listW, footY, s);

	float footCenterY = footY + (bodyBotY - footY) * 0.5f;
	if (fSmall)
	{
		const char* noteText = s_bAllTimeModalShowMatchTab
			? VHLoc("Нажмите «За всё время», чтобы вернуться к рейтингу", "Click \"All-Time\" to return to the leaderboard")
			: VHLoc("Учитываются только реальные игроки  •  Боты исключены  •  stats_alltime.json",
			        "Real players only  •  Bots excluded  •  stats_alltime.json");
		drawList->AddText(fSmall, fSmall->FontSize,
			ImVec2(listX, floorf(footCenterY - fSmall->FontSize * 0.5f)),
			CS16Col::TextMuted, noteText);
	}

	float btnW = floorf(196.0f * s);
	float btnH = floorf(32.0f * s);
	ImVec2 btnMin(floorf(listX + listW - btnW), floorf(footCenterY - btnH * 0.5f));
	ImVec2 btnMax(btnMin.x + btnW, btnMin.y + btnH);
	bool btnHovered = IsPointInRect(mousePos, btnMin, btnMax);

	DrawCS16Button(drawList, fHeader, fHeader ? fHeader->FontSize : 13.5f * s, btnMin, btnMax, VHLoc("Закрыть  [ESC / TAB]", "Close  [ESC / TAB]"), btnHovered, true, s);
	if (btnHovered && mouseClicked)
	{
		s_bAllTimeModalShowMatchTab = false;
		ValorantHUD_CloseAllTimeScoreboard();
	}
}

static int CountBitsU32(unsigned int v)
{
	int c = 0;
	while (v)
	{
		c += (int)(v & 1u);
		v >>= 1;
	}
	return c;
}

static void TruncateTextUTF8(ImFont* font, float fontSize, char* buf, size_t bufSize, float maxWidth)
{
	if (!font || !buf || maxWidth <= 8.0f) return;
	if (font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, buf).x <= maxWidth)
		return;

	size_t len = strlen(buf);
	while (len > 1)
	{
		len--;
		while (len > 0 && ((unsigned char)buf[len] & 0xC0) == 0x80)
			len--;
		buf[len] = '\0';
		char tmp[128];
		snprintf(tmp, sizeof(tmp), "%s...", buf);
		if (font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, tmp).x <= maxWidth)
		{
			strncpy(buf, tmp, bufSize - 1);
			buf[bufSize - 1] = '\0';
			return;
		}
	}
}

static void DrawShadowTextCentered(ImDrawList* dl, ImFont* font, float fontSize, float centerX, float y, ImU32 col, ImU32 shadowCol, float shadowOff, const char* text)
{
	if (!font || !text || !text[0]) return;
	ImVec2 sz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
	float x = centerX - sz.x * 0.5f;
	dl->AddText(font, fontSize, ImVec2(x + shadowOff, y + shadowOff), shadowCol, text);
	dl->AddText(font, fontSize, ImVec2(x, y), col, text);
}

static void DrawStarFilled(ImDrawList* dl, ImVec2 center, float outerR, float innerR, ImU32 col)
{
	ImVec2 pts[10];
	const float pi = 3.14159265f;
	for (int i = 0; i < 10; i++)
	{
		float ang = -pi * 0.5f + (float)i * (pi / 5.0f);
		float r = (i % 2 == 0) ? outerR : innerR;
		pts[i] = ImVec2(center.x + cosf(ang) * r, center.y + sinf(ang) * r);
	}
	dl->AddConvexPolyFilled(pts, 10, col);
}

static void DrawCS2CardCamo(ImDrawList* dl, float cx, float cy, float cw, float ch, int seed)
{
	// Procedural matte CS2 tactical camo polygons (deterministic per card slot)
	static const float kShards[][6] = {
		{ 0.00f, 0.12f, 0.28f, 0.00f, 0.34f, 0.26f },
		{ 0.32f, 0.04f, 0.68f, 0.00f, 0.58f, 0.22f },
		{ 0.62f, 0.08f, 1.00f, 0.02f, 0.88f, 0.32f },
		{ 0.04f, 0.34f, 0.36f, 0.24f, 0.22f, 0.58f },
		{ 0.44f, 0.28f, 0.82f, 0.36f, 0.64f, 0.62f },
		{ 0.72f, 0.42f, 1.00f, 0.26f, 1.00f, 0.68f },
		{ 0.00f, 0.64f, 0.32f, 0.52f, 0.44f, 0.82f },
		{ 0.38f, 0.68f, 0.76f, 0.60f, 0.62f, 0.94f },
		{ 0.68f, 0.74f, 1.00f, 0.64f, 0.94f, 1.00f },
		{ 0.00f, 0.82f, 0.26f, 0.74f, 0.30f, 1.00f }
	};
	int n = (int)(sizeof(kShards) / sizeof(kShards[0]));
	for (int i = 0; i < n; i++)
	{
		int flip = (seed + i) & 1;
		ImVec2 p0(cx + (flip ? (1.0f - kShards[i][0]) : kShards[i][0]) * cw, cy + kShards[i][1] * ch);
		ImVec2 p1(cx + (flip ? (1.0f - kShards[i][2]) : kShards[i][2]) * cw, cy + kShards[i][3] * ch);
		ImVec2 p2(cx + (flip ? (1.0f - kShards[i][4]) : kShards[i][4]) * cw, cy + kShards[i][5] * ch);
		ImU32 shardCol = ((i + seed * 3) % 3 == 0) ? IM_COL32(255, 255, 255, 11) :
		                 ((i + seed * 3) % 3 == 1) ? IM_COL32(0, 0, 0, 42) :
		                                             IM_COL32(255, 255, 255, 6);
		dl->AddTriangleFilled(p0, p1, p2, shardCol);
	}
}

struct EndScreenAwardEntry
{
	char title[64];
	char subtitle[96];
};

static void ComputeEndScreenAwards(const ValorantEndScreenState& es, EndScreenAwardEntry outAwards[ENDSCREEN_MAX_SLOTS])
{
	static float s_cachedStartTime = -1.0f;
	static int s_cachedCount = 0;
	static EndScreenAwardEntry s_cached[ENDSCREEN_MAX_SLOTS];

	if (fabsf(s_cachedStartTime - es.startTime) < 0.01f && s_cachedCount == es.count)
	{
		memcpy(outAwards, s_cached, sizeof(s_cached));
		return;
	}

	s_cachedStartTime = es.startTime;
	s_cachedCount = es.count;
	memset(s_cached, 0, sizeof(s_cached));

	enum AwardId
	{
		AW_MVP_STREAK = 0,
		AW_MVP_HS,
		AW_MVP_KD,
		AW_MVP_DEFAULT,
		AW_KNIFE_KILL,
		AW_KNIFED_VICTIM,
		AW_GRENADE,
		AW_SNIPER,
		AW_WEAPONS_MASTER,
		AW_PISTOL,
		AW_SHOTGUN,
		AW_MG,
		AW_BERSERK,
		AW_SERIAL_KILLER,
		AW_GOOD_SHOT,
		AW_HS_MAGNET,
		AW_RESPAWN_FAN,
		AW_SUICIDE,
		AW_FRAG_SPONSOR,
		AW_RIFLEMAN,
		AW_SMG,
		AW_FIRST_BLOOD,
		AW_REVENGE,
		AW_CHILL,
		AW_DANCER,
		AW_FIGHTER,
		AW_LEGEND,
		AW_BOT_BANE,
		AW_SHADOW,
		AW_COUNT
	};

	bool usedAward[AW_COUNT] = { false };
	bool assigned[ENDSCREEN_MAX_SLOTS] = { false };

	auto getStats = [&](int slotIdx, int& kills, int& deaths, int& hsPct, int& knifePct, float& kd, int& uniqWpns) -> const MatchPlayerStats&
	{
		const ValorantEndScreenSlot& sl = es.slots[slotIdx];
		const MatchPlayerStats& ms = ValorantStats_GetMatchStats(sl.playerId);
		kills = sl.frags;
		deaths = sl.deaths;
		int safeK = (kills > 0) ? kills : 0;
		kd = (deaths > 0) ? ((float)kills / (float)deaths) : (float)safeK;
		hsPct = (safeK > 0) ? (int)((ms.headshots * 100.0f / (float)safeK) + 0.5f) : 0;
		if (hsPct > 100) hsPct = 100;
		knifePct = (safeK > 0) ? (int)((ms.knifeKills * 100.0f / (float)safeK) + 0.5f) : 0;
		if (knifePct > 100) knifePct = 100;
		uniqWpns = CountBitsU32(ms.uniqueWeaponMask);
		return ms;
	};

	// 1. Always give #1 MVP (slot 0) a standout title
	if (es.count > 0)
	{
		int kills = 0, deaths = 0, hsPct = 0, knifePct = 0, uniqWpns = 0;
		float kd = 0.0f;
		const MatchPlayerStats& ms = getStats(0, kills, deaths, hsPct, knifePct, kd, uniqWpns);
		if (ms.bestStreak >= 5)
		{
			strncpy(s_cached[0].title, "Неудержимый MVP", 63);
			snprintf(s_cached[0].subtitle, 95, "Серия убийств: %d подряд", ms.bestStreak);
			usedAward[AW_MVP_STREAK] = true;
		}
		else if (hsPct >= 50 && kills >= 4)
		{
			strncpy(s_cached[0].title, "Король хэдшотов", 63);
			snprintf(s_cached[0].subtitle, 95, "MVP матча | Хэдшоты: %d%%", hsPct);
			usedAward[AW_MVP_HS] = true;
		}
		else if (kd >= 2.0f && kills >= 5)
		{
			strncpy(s_cached[0].title, "Машина убийств", 63);
			snprintf(s_cached[0].subtitle, 95, "Лучший K/D матча: %.2f", kd);
			usedAward[AW_MVP_KD] = true;
		}
		else
		{
			strncpy(s_cached[0].title, "Самый ценный игрок", 63);
			snprintf(s_cached[0].subtitle, 95, "Лидер по фрагам: %d", kills);
			usedAward[AW_MVP_DEFAULT] = true;
		}
		assigned[0] = true;
	}

	// 2. Greedy unique award matching for remaining slots (pick the strongest/funniest stat per player)
	struct Candidate
	{
		int slotIdx;
		int awardId;
		int score;
		char title[64];
		char sub[96];
	};
	Candidate cands[128];
	int candCount = 0;
	auto pushCand = [&](int slotIdx, int awardId, int score, const char* title, const char* sub)
	{
		if (candCount >= 128 || assigned[slotIdx]) return;
		Candidate& c = cands[candCount++];
		c.slotIdx = slotIdx;
		c.awardId = awardId;
		c.score = score;
		strncpy(c.title, title, 63); c.title[63] = '\0';
		strncpy(c.sub, sub, 95); c.sub[95] = '\0';
	};

	for (int s = 1; s < es.count && s < ENDSCREEN_MAX_SLOTS; s++)
	{
		int kills = 0, deaths = 0, hsPct = 0, knifePct = 0, uniqWpns = 0;
		float kd = 0.0f;
		const MatchPlayerStats& ms = getStats(s, kills, deaths, hsPct, knifePct, kd, uniqWpns);
		char sb[96];

		if (ms.knifeKills >= 1)
		{
			snprintf(sb, sizeof(sb), "Ножом: %d (%d%%)", ms.knifeKills, knifePct);
			pushCand(s, AW_KNIFE_KILL, 95 + ms.knifeKills * 10, "Мясник с ножом", sb);
		}
		if (ms.grenadeKills >= 1)
		{
			snprintf(sb, sizeof(sb), "Взорвал гранатой: %d", ms.grenadeKills);
			pushCand(s, AW_GRENADE, 92 + ms.grenadeKills * 10, "Гранатометчик", sb);
		}
		if (ms.knifedDeaths >= 1)
		{
			snprintf(sb, sizeof(sb), "Зарезан ножом: %d раз", ms.knifedDeaths);
			pushCand(s, AW_KNIFED_VICTIM, 88 + ms.knifedDeaths * 8, "Жертва маньяка", sb);
		}
		if (ms.suicides >= 1)
		{
			snprintf(sb, sizeof(sb), "Самоубийств: %d", ms.suicides);
			pushCand(s, AW_SUICIDE, 86 + ms.suicides * 8, "Сам себе враг", sb);
		}
		if (ms.maxMultiKill >= 2)
		{
			snprintf(sb, sizeof(sb), "Мультикилл: %d за 4 сек", ms.maxMultiKill);
			pushCand(s, AW_BERSERK, 84 + ms.maxMultiKill * 6, "Берсерк", sb);
		}
		if (ms.sniperKills >= 2 && ms.sniperKills * 2 >= kills)
		{
			snprintf(sb, sizeof(sb), "Со снайперки: %d", ms.sniperKills);
			pushCand(s, AW_SNIPER, 82 + ms.sniperKills * 3, "Снайпер", sb);
		}
		if (uniqWpns >= 3)
		{
			snprintf(sb, sizeof(sb), "Разного оружия: %d", uniqWpns);
			pushCand(s, AW_WEAPONS_MASTER, 80 + uniqWpns * 4, "Оружейный мастер", sb);
		}
		if (ms.pistolKills >= 2 && ms.pistolKills * 2 >= kills)
		{
			snprintf(sb, sizeof(sb), "С пистолета: %d", ms.pistolKills);
			pushCand(s, AW_PISTOL, 78 + ms.pistolKills * 3, "Царь пистолетов", sb);
		}
		if (ms.shotgunKills >= 2)
		{
			snprintf(sb, sizeof(sb), "С дробовика: %d", ms.shotgunKills);
			pushCand(s, AW_SHOTGUN, 76 + ms.shotgunKills * 4, "Дробовик в упор", sb);
		}
		if (ms.mgKills >= 2)
		{
			snprintf(sb, sizeof(sb), "С M249: %d фрагов", ms.mgKills);
			pushCand(s, AW_MG, 75 + ms.mgKills * 4, "Не отпускал гашетку", sb);
		}
		if (ms.bestStreak >= 3)
		{
			snprintf(sb, sizeof(sb), "Лучшая серия: %d", ms.bestStreak);
			pushCand(s, AW_SERIAL_KILLER, 74 + ms.bestStreak * 3, "Серийный киллер", sb);
		}
		if (hsPct >= 45 && ms.headshots >= 2)
		{
			snprintf(sb, sizeof(sb), "В голову: %d (%d%%)", ms.headshots, hsPct);
			pushCand(s, AW_GOOD_SHOT, 72 + hsPct / 3, "Снайперский глаз", sb);
		}
		if (deaths >= 3 && ms.headshotDeaths * 100 >= deaths * 55)
		{
			int hsd = (int)((ms.headshotDeaths * 100.0f / (float)deaths) + 0.5f);
			snprintf(sb, sizeof(sb), "Получил в голову: %d%%", hsd);
			pushCand(s, AW_HS_MAGNET, 70 + hsd / 4, "Магнит для пуль", sb);
		}
		if (ms.maxDeathStreak >= 3)
		{
			snprintf(sb, sizeof(sb), "Смертей подряд: %d", ms.maxDeathStreak);
			pushCand(s, AW_RESPAWN_FAN, 68 + ms.maxDeathStreak * 4, "Любитель респавна", sb);
		}
		if (ms.revengeKills >= 2)
		{
			snprintf(sb, sizeof(sb), "Отомстил врагам: %d раз", ms.revengeKills);
			pushCand(s, AW_REVENGE, 66 + ms.revengeKills * 4, "Мститель", sb);
		}
		if (ms.firstBlood)
		{
			pushCand(s, AW_FIRST_BLOOD, 64, "Первая кровь", "Открыл счет в матче");
		}
		if (deaths >= kills + 2 && deaths >= 3)
		{
			snprintf(sb, sizeof(sb), "Подарил смертей: %d", deaths);
			pushCand(s, AW_FRAG_SPONSOR, 62 + (deaths - kills), "Спонсор фрагов", sb);
		}
		if (ms.akM4Kills >= 3)
		{
			snprintf(sb, sizeof(sb), "С AK / M4: %d фрагов", ms.akM4Kills);
			pushCand(s, AW_RIFLEMAN, 58 + ms.akM4Kills, "Стрелок без промаха", sb);
		}
		if (ms.smgKills >= 2)
		{
			snprintf(sb, sizeof(sb), "С ПП: %d фрагов", ms.smgKills);
			pushCand(s, AW_SMG, 55 + ms.smgKills * 2, "Спец по эко", sb);
		}

		// Graceful fallbacks for quiet / early-preview matches
		if (kills == 0 && deaths == 0)
		{
			pushCand(s, AW_CHILL, 20, "Чисто на чилле", "Пришел просто потанцевать");
			pushCand(s, AW_DANCER, 18, "Звезда танцпола", "Вышел на сцену без фрагов");
			pushCand(s, AW_SHADOW, 16, "Теневой агент", "Берег патроны весь матч");
			pushCand(s, AW_LEGEND, 14, "Тихий наблюдатель", "Главное - участие");
		}
		else
		{
			snprintf(sb, sizeof(sb), "Рейтинг K/D: %.2f", kd);
			pushCand(s, AW_LEGEND, 30 + (int)(kd * 5.0f), "Живая легенда", sb);
			snprintf(sb, sizeof(sb), "Фрагов: %d | Смертей: %d", kills, deaths);
			pushCand(s, AW_FIGHTER, 25, "Упорный боец", sb);
			snprintf(sb, sizeof(sb), "Настрелял %d фрагов", kills);
			pushCand(s, AW_BOT_BANE, 22, "Гроза сервера", sb);
			pushCand(s, AW_DANCER, 18, "Звезда танцпола", "Пора праздновать");
			pushCand(s, AW_SHADOW, 14, "Теневой игрок", "Незаметный герой");
		}
	}

	// Sort descending by score
	for (int a = 0; a < candCount - 1; a++)
	{
		for (int b = a + 1; b < candCount; b++)
		{
			if (cands[b].score > cands[a].score)
			{
				Candidate tmp = cands[a];
				cands[a] = cands[b];
				cands[b] = tmp;
			}
		}
	}

	for (int i = 0; i < candCount; i++)
	{
		const Candidate& c = cands[i];
		if (assigned[c.slotIdx] || usedAward[c.awardId])
			continue;
		assigned[c.slotIdx] = true;
		usedAward[c.awardId] = true;
		strncpy(s_cached[c.slotIdx].title, c.title, 63);
		strncpy(s_cached[c.slotIdx].subtitle, c.sub, 95);
	}

	for (int s = 0; s < es.count && s < ENDSCREEN_MAX_SLOTS; s++)
	{
		if (!assigned[s])
		{
			strncpy(s_cached[s].title, "Боец матча", 63);
			snprintf(s_cached[s].subtitle, 95, "Фрагов: %d | Смертей: %d", es.slots[s].frags, es.slots[s].deaths);
		}
	}

	memcpy(outAwards, s_cached, sizeof(s_cached));
}

static void DrawCS2EndScreen(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	if (!g_HUDState.endScreen.active)
		return;

	const ValorantEndScreenState& es = g_HUDState.endScreen;
	int count = es.count;
	if (count <= 0) return;
	if (count > ENDSCREEN_MAX_SLOTS) count = ENDSCREEN_MAX_SLOTS;

	float elapsed = curTime - es.startTime;
	if (elapsed < 0.0f) elapsed = 0.0f;

	// Resolution-independent base scale derived strictly from screenH (ignores custom gameplay vh_scale!)
	// so layout looks identical on 720p, Full HD (1080p), 2K (1440p), 3K (1800p), and 4K (2160p).
	float u = screenH / 1080.0f;
	if (u < 0.65f) u = 0.65f;
	if (u > 2.6f) u = 2.6f;

	// Smooth 0.35s entrance slide-up & fade-in (then 100% STATIC, zero jitter or model chasing!)
	float enterT = elapsed / 0.35f;
	if (enterT > 1.0f) enterT = 1.0f;
	float enterEase = 1.0f - (1.0f - enterT) * (1.0f - enterT) * (1.0f - enterT);
	float alphaMul = enterEase;
	float slideY = (1.0f - enterEase) * 26.0f * u;

	auto colA = [alphaMul](int r, int g, int b, int a) -> ImU32
	{
		int aa = (int)((float)a * alphaMul);
		if (aa < 0) aa = 0;
		if (aa > 255) aa = 255;
		return IM_COL32(r, g, b, aa);
	};

	// Subtle bottom cinema vignette behind the cards (NO top banner, NO progress bar!)
	float botGradH = screenH * 0.34f;
	drawList->AddRectFilledMultiColor(
		ImVec2(0, screenH - botGradH), ImVec2(screenW, screenH),
		IM_COL32(8, 10, 14, 0), IM_COL32(8, 10, 14, 0),
		colA(8, 10, 14, 185), colA(8, 10, 14, 185));

	// Compute deterministic unique funny/match-based titles once per endscreen session
	EndScreenAwardEntry awards[ENDSCREEN_MAX_SLOTS];
	ComputeEndScreenAwards(es, awards);

	// Order left-to-right to match the V-formation standing on screen (#4 | #2 | #1 MVP | #3 | #5)
	int colOrder[ENDSCREEN_MAX_SLOTS] = { 0 };
	if (count >= 5)      { colOrder[0] = 3; colOrder[1] = 1; colOrder[2] = 0; colOrder[3] = 2; colOrder[4] = 4; }
	else if (count == 4) { colOrder[0] = 3; colOrder[1] = 1; colOrder[2] = 0; colOrder[3] = 2; }
	else if (count == 3) { colOrder[0] = 1; colOrder[1] = 0; colOrder[2] = 2; }
	else if (count == 2) { colOrder[0] = 1; colOrder[1] = 0; }
	else                 { colOrder[0] = 0; }

	// CS2 5-player accent palette (matches Blue | Yellow | Purple/Magenta | Orange | Green)
	static const int kCS2Colors[5][3] = {
		{  74, 152, 232 }, // Blue    (#4)
		{ 222, 198,  42 }, // Yellow  (#2)
		{ 186,  56, 178 }, // Purple  (#1 MVP center)
		{ 230, 122,  42 }, // Orange  (#3)
		{  34, 170, 126 }  // Green   (#5)
	};

	// Proportional CS2 card sizing: height = 22.7% of screenH (~246px @ 1080p, ~410px @ 3K 1800p)
	// Base internal layout uses 192x248 units scaled by k = u * 0.99f * fit.
	float baseK = u * 0.99f;
	float cardW = 192.0f * baseK;
	float cardH = 248.0f * baseK;
	float gap   = 20.0f * baseK;
	float maxRowW = screenW * 0.90f;
	float totalW = (float)count * cardW + (float)(count - 1) * gap;
	float fit = 1.0f;
	if (totalW > maxRowW && totalW > 1.0f)
	{
		fit = maxRowW / totalW;
		cardW *= fit;
		cardH *= fit;
		gap   *= fit;
		totalW = (float)count * cardW + (float)(count - 1) * gap;
	}
	float s = baseK * fit;

	// Positioned near the bottom like standard CS2 (bottom at 94.2% of screenH, clear of bottom-right frametime graph!)
	float startX = (screenW - totalW) * 0.5f;
	float bottomY = screenH * 0.942f + slideY;

	// Fonts
	ImFont* fBigNum  = g_pFontEndBigNum  ? g_pFontEndBigNum  : (g_pFontCS2Title ? g_pFontCS2Title : g_pFontMediumBold);
	ImFont* fStatNum = g_pFontEndStatNum ? g_pFontEndStatNum : (g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontSmall);
	ImFont* fStatLbl = g_pFontEndStatLbl ? g_pFontEndStatLbl : (g_pFontTiny ? g_pFontTiny : g_pFontSmall);
	ImFont* fName    = g_pFontEndName    ? g_pFontEndName    : (g_pFontCS2Row ? g_pFontCS2Row : g_pFontSmall);
	ImFont* fAward   = g_pFontEndAward   ? g_pFontEndAward   : (g_pFontCS2Row ? g_pFontCS2Row : g_pFontSmall);
	ImFont* fSub     = g_pFontEndSub     ? g_pFontEndSub     : (g_pFontCS2Sub ? g_pFontCS2Sub : g_pFontSmall);

	for (int pos = 0; pos < count; pos++)
	{
		int slotIdx = colOrder[pos];
		const ValorantEndScreenSlot& slot = es.slots[slotIdx];
		bool isMvp = (slotIdx == 0);

		int palIdx = (count >= 5) ? pos : ((pos == count / 2) ? 2 : (pos % 5));
		int cr = kCS2Colors[palIdx][0];
		int cg = kCS2Colors[palIdx][1];
		int cb = kCS2Colors[palIdx][2];
		bool isYellow = (palIdx == 1);

		float cx = startX + (float)pos * (cardW + gap);
		float curH = cardH + (isMvp ? 10.0f * s : 0.0f);
		float cy = bottomY - curH;

		// Lookup player name & match stats
		char playerName[64] = { 0 };
		hud_player_info_t pinfo;
		memset(&pinfo, 0, sizeof(pinfo));
		if (gEngfuncs.pfnGetPlayerInfo)
			gEngfuncs.pfnGetPlayerInfo(slot.playerId, &pinfo);
		if (pinfo.name && pinfo.name[0])
			strncpy(playerName, pinfo.name, sizeof(playerName) - 1);
		else if (slot.playerId >= 1 && slot.playerId < MAX_PLAYERS && g_HUDState.players[slot.playerId].name[0])
			strncpy(playerName, g_HUDState.players[slot.playerId].name, sizeof(playerName) - 1);
		else
			snprintf(playerName, sizeof(playerName), "Player %d", slot.playerId);

		const MatchPlayerStats& ms = ValorantStats_GetMatchStats(slot.playerId);
		int kills = slot.frags;
		int deaths = slot.deaths;
		int safeKills = (kills > 0) ? kills : 0;
		float kdRatio = (deaths > 0) ? ((float)kills / (float)deaths) : (float)safeKills;
		int hsPct = (safeKills > 0) ? (int)((ms.headshots * 100.0f / (float)safeKills) + 0.5f) : 0;
		if (hsPct > 100) hsPct = 100;
		int knifePct = (safeKills > 0) ? (int)((ms.knifeKills * 100.0f / (float)safeKills) + 0.5f) : 0;
		if (knifePct > 100) knifePct = 100;

		// Soft outer drop shadow & subtle MVP aura
		drawList->AddRectFilled(
			ImVec2(cx + 3.0f * s, cy + 6.0f * s),
			ImVec2(cx + cardW + 3.0f * s, cy + curH + 6.0f * s),
			colA(0, 0, 0, 145), 3.0f * s);
		if (isMvp)
		{
			drawList->AddRect(
				ImVec2(cx - 2.0f * s, cy - 2.0f * s),
				ImVec2(cx + cardW + 2.0f * s, cy + curH + 2.0f * s),
				colA(cr, cg, cb, 95), 4.0f * s, 0, 3.0f * s);
		}

		// Card dark body + subtle tactical camo shards + color tint glow
		drawList->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + cardW, cy + curH), colA(19, 22, 28, 240), 3.0f * s);
		drawList->PushClipRect(ImVec2(cx, cy), ImVec2(cx + cardW, cy + curH), true);
		DrawCS2CardCamo(drawList, cx, cy, cardW, curH, slotIdx + 1);
		drawList->AddRectFilledMultiColor(
			ImVec2(cx, cy + curH * 0.42f), ImVec2(cx + cardW, cy + curH),
			colA(cr, cg, cb, 0), colA(cr, cg, cb, 0),
			colA(cr, cg, cb, 42), colA(cr, cg, cb, 22));
		drawList->AddRectFilledMultiColor(
			ImVec2(cx, cy), ImVec2(cx + cardW, cy + 52.0f * s),
			colA(cr, cg, cb, 28), colA(cr, cg, cb, 6),
			colA(cr, cg, cb, 0), colA(cr, cg, cb, 0));
		drawList->PopClipRect();

		// Crisp colored border
		drawList->AddRect(ImVec2(cx, cy), ImVec2(cx + cardW, cy + curH),
			colA(cr, cg, cb, isMvp ? 255 : 225), 3.0f * s, 0, (isMvp ? 2.1f : 1.6f) * s);

		// =========================================================================
		// CS2 slanted colored left stat ribbon (protrudes cleanly above top edge!)
		// =========================================================================
		float ribX = cx + 8.0f * s;
		float ribW = 58.0f * s;
		float ribTopY = cy - 17.0f * s;
		float ribBotY = cy + 165.0f * s + (isMvp ? 8.0f * s : 0.0f);
		float slantTop = 6.0f * s;
		float slantBot = 6.0f * s;

		ImVec2 ribPts[4] = {
			ImVec2(ribX,        ribTopY),
			ImVec2(ribX + ribW, ribTopY + slantTop),
			ImVec2(ribX + ribW, ribBotY - slantBot),
			ImVec2(ribX,        ribBotY)
		};
		// Subtle drop shadow behind protruding ribbon
		ImVec2 ribShPts[4] = {
			ImVec2(ribPts[0].x + 2.0f * s, ribPts[0].y + 3.0f * s),
			ImVec2(ribPts[1].x + 2.0f * s, ribPts[1].y + 3.0f * s),
			ImVec2(ribPts[2].x + 2.0f * s, ribPts[2].y + 3.0f * s),
			ImVec2(ribPts[3].x + 2.0f * s, ribPts[3].y + 3.0f * s)
		};
		drawList->AddConvexPolyFilled(ribShPts, 4, colA(0, 0, 0, 120));
		drawList->AddConvexPolyFilled(ribPts, 4, colA(cr, cg, cb, 242));

		// Subtle vertical darkening gradient & diagonal glossy sheen inside the ribbon
		drawList->PushClipRect(ImVec2(ribX, ribTopY), ImVec2(ribX + ribW, ribBotY), true);
		drawList->AddRectFilledMultiColor(
			ImVec2(ribX, ribTopY), ImVec2(ribX + ribW, ribBotY),
			colA(255, 255, 255, isYellow ? 14 : 26), colA(255, 255, 255, 0),
			colA(0, 0, 0, isYellow ? 125 : 95), colA(0, 0, 0, isYellow ? 140 : 110));
		ImVec2 sheenPts[4] = {
			ImVec2(ribX, ribTopY + 18.0f * s),
			ImVec2(ribX + ribW, ribTopY + 34.0f * s),
			ImVec2(ribX + ribW, ribTopY + 62.0f * s),
			ImVec2(ribX, ribTopY + 46.0f * s)
		};
		drawList->AddConvexPolyFilled(sheenPts, 4, colA(255, 255, 255, isYellow ? 18 : 26));
		drawList->PopClipRect();

		float ribCX = ribX + ribW * 0.5f;
		ImU32 txtShadow = colA(0, 0, 0, isYellow ? 175 : 135);
		ImU32 txtMain   = colA(255, 255, 255, 255);
		ImU32 txtLbl    = colA(245, 248, 252, isYellow ? 235 : 210);

		// Stacked ribbon metrics: Kills -> K-D -> K/D -> HS% -> KNIFE%
		char bufKills[16], bufKDScore[24], bufKDRatio[16], bufHS[16], bufKnife[16];
		snprintf(bufKills, sizeof(bufKills), "%d", kills);
		snprintf(bufKDScore, sizeof(bufKDScore), "%d-%d", kills, deaths);
		snprintf(bufKDRatio, sizeof(bufKDRatio), "%.2f", kdRatio);
		snprintf(bufHS, sizeof(bufHS), "%d%%", hsPct);
		snprintf(bufKnife, sizeof(bufKnife), "%d%%", knifePct);

		float ry = ribTopY + 6.0f * s;
		DrawShadowTextCentered(drawList, fBigNum, fBigNum->FontSize * fit, ribCX, ry, txtMain, txtShadow, 1.3f * s, bufKills);
		ry += fBigNum->FontSize * fit - 2.0f * s;
		DrawShadowTextCentered(drawList, fStatLbl, fStatLbl->FontSize * fit * 0.92f, ribCX, ry, txtLbl, txtShadow, 1.0f * s, "KILLS");
		ry += fStatLbl->FontSize * fit + 4.0f * s;

		drawList->AddLine(ImVec2(ribX + 10.0f * s, ry), ImVec2(ribX + ribW - 10.0f * s, ry), colA(255, 255, 255, 65), 1.0f * s);
		ry += 4.5f * s;

		auto drawRibbonStat = [&](const char* val, const char* lbl)
		{
			DrawShadowTextCentered(drawList, fStatNum, fStatNum->FontSize * fit, ribCX, ry, txtMain, txtShadow, 1.1f * s, val);
			ry += fStatNum->FontSize * fit - 1.5f * s;
			DrawShadowTextCentered(drawList, fStatLbl, fStatLbl->FontSize * fit * 0.88f, ribCX, ry, txtLbl, txtShadow, 0.9f * s, lbl);
			ry += fStatLbl->FontSize * fit + 4.0f * s;
		};

		drawRibbonStat(bufKDScore, "K-D");
		drawRibbonStat(bufKDRatio, "K/D");
		drawRibbonStat(bufHS,      "HS%");
		drawRibbonStat(bufKnife,   "KNIFE%");

		// =========================================================================
		// Large circular Steam Avatar on the right side (exact CS2 layout!)
		// =========================================================================
		float avAreaL = ribX + ribW + 6.0f * s;
		float avAreaR = cx + cardW - 8.0f * s;
		float avSize = avAreaR - avAreaL;
		if (avSize > 106.0f * s) avSize = 106.0f * s;
		float avCX = (avAreaL + avAreaR) * 0.5f;
		float avCY = cy + (ribBotY - cy) * 0.50f + 2.0f * s;
		float avR  = avSize * 0.5f;
		ImVec2 avMin(avCX - avR, avCY - avR);
		ImVec2 avMax(avCX + avR, avCY + avR);

		// Soft shadow & dark base ring behind circle avatar
		drawList->AddCircleFilled(ImVec2(avCX, avCY + 3.0f * s), avR + 2.0f * s, colA(0, 0, 0, 125), 48);

		bool isBotDetected = false;
		GLuint avTex = ValorantHUD_GetPlayerAvatar(slot.playerId, &isBotDetected);

		if (avTex != 0 && !isBotDetected)
		{
			drawList->AddImageRounded((ImTextureID)(intptr_t)avTex, avMin, avMax,
				ImVec2(0, 0), ImVec2(1, 1), colA(255, 255, 255, 255), avR);
		}
		else
		{
			// Clean CS2 dark circle with large '?' (no boxy BOT tag!)
			drawList->AddCircleFilled(ImVec2(avCX, avCY), avR, colA(44, 48, 56, 255), 48);
			float qSz = avSize * 0.54f;
			DrawShadowTextCentered(drawList, fBigNum, qSz, avCX, avCY - qSz * 0.52f,
				colA(235, 240, 248, 240), colA(0, 0, 0, 110), 1.5f * s, "?");
		}

		// Thin crisp avatar ring border
		drawList->AddCircle(ImVec2(avCX, avCY), avR + 0.8f * s, colA(cr, cg, cb, isMvp ? 250 : 175), 48, (isMvp ? 2.2f : 1.5f) * s);

		// Golden MVP star emblem pinned at top-right of #1 avatar (pure vector geometry, zero missing glyphs!)
		if (isMvp)
		{
			ImVec2 badgeC(avCX + avR * 0.72f, avCY - avR * 0.70f);
			drawList->AddCircleFilled(badgeC, 12.5f * s, colA(22, 20, 16, 245), 24);
			drawList->AddCircle(badgeC, 12.5f * s, colA(245, 200, 66, 255), 24, 1.8f * s);
			DrawStarFilled(drawList, badgeC, 7.6f * s, 3.2f * s, colA(250, 210, 72, 255));
		}

		// =========================================================================
		// Bottom text block: Nickname -> Divider -> Italic Award -> Stat Subtitle
		// =========================================================================
		float cardCX = cx + cardW * 0.5f;
		float textMaxW = cardW - 16.0f * s;

		// Nickname
		char dispName[64];
		strncpy(dispName, playerName, sizeof(dispName) - 1);
		dispName[sizeof(dispName) - 1] = '\0';
		float nameFontSz = fName->FontSize * fit;
		TruncateTextUTF8(fName, nameFontSz, dispName, sizeof(dispName), textMaxW);
		float nameY = ribBotY + 6.5f * s;
		DrawShadowTextCentered(drawList, fName, nameFontSz, cardCX, nameY,
			colA(250, 252, 255, 255), colA(0, 0, 0, 160), 1.2f * s, dispName);

		// Thin centered accent divider
		float divY = nameY + nameFontSz + 4.5f * s;
		float divW = 54.0f * s;
		drawList->AddRectFilled(
			ImVec2(cardCX - divW * 0.5f, divY),
			ImVec2(cardCX + divW * 0.5f, divY + 1.5f * s),
			colA(cr, cg, cb, 185), 1.0f * s);

		// Italic bold award title
		char dispTitle[64];
		strncpy(dispTitle, awards[slotIdx].title, sizeof(dispTitle) - 1);
		dispTitle[sizeof(dispTitle) - 1] = '\0';
		float awardFontSz = fAward->FontSize * fit;
		TruncateTextUTF8(fAward, awardFontSz, dispTitle, sizeof(dispTitle), textMaxW);
		float awardY = divY + 5.0f * s;
		DrawShadowTextCentered(drawList, fAward, awardFontSz, cardCX, awardY,
			isMvp ? colA(255, 238, 175, 255) : colA(240, 245, 252, 250),
			colA(0, 0, 0, 155), 1.0f * s, dispTitle);

		// Crisp subtitle with exact stat value
		char dispSub[96];
		strncpy(dispSub, awards[slotIdx].subtitle, sizeof(dispSub) - 1);
		dispSub[sizeof(dispSub) - 1] = '\0';
		float subFontSz = fSub->FontSize * fit;
		TruncateTextUTF8(fSub, subFontSz, dispSub, sizeof(dispSub), textMaxW);
		float subY = awardY + awardFontSz + 2.5f * s;
		DrawShadowTextCentered(drawList, fSub, subFontSz, cardCX, subY,
			colA(185, 196, 214, 240), colA(0, 0, 0, 130), 0.9f * s, dispSub);
	}
}

static bool ResolveExeSubPath(const char* relPath, char* out, size_t outSize)
{
	char exePath[MAX_PATH] = { 0 };
	DWORD len = GetModuleFileNameA(NULL, exePath, MAX_PATH);
	if (len == 0 || len >= MAX_PATH)
		return false;
	char* lastSlash = strrchr(exePath, '\\');
	if (!lastSlash) lastSlash = strrchr(exePath, '/');
	if (!lastSlash) return false;
	*lastSlash = '\0';
	int n = snprintf(out, outSize, "%s\\%s", exePath, relPath);
	return (n > 0 && (size_t)n < outSize);
}

static GLuint GetMapPreviewTexture(const char* mapName, int* outW, int* outH)
{
	if (outW) *outW = 0;
	if (outH) *outH = 0;
	if (!mapName || !mapName[0])
		return 0;

	for (int i = 0; i < g_iMapPreviewCount; i++)
	{
		if (stricmp(g_MapPreviewCache[i].name, mapName) == 0)
		{
			if (outW) *outW = g_MapPreviewCache[i].width;
			if (outH) *outH = g_MapPreviewCache[i].height;
			return g_MapPreviewCache[i].tex;
		}
	}

	int w = 0, h = 0, ch = 0;
	unsigned char* data = NULL;
	char path[320];
	char rel[256];

	stbi_set_flip_vertically_on_load(false);

	const char* mapExts[] = { "png", "jpg" };
	for (int e = 0; e < 2 && !data; e++)
	{
		snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.%s", mapName, mapExts[e]);
		data = stbi_load(path, &w, &h, &ch, 4);
		if (!data)
		{
			snprintf(path, sizeof(path), "metahook/maps/%s.%s", mapName, mapExts[e]);
			data = stbi_load(path, &w, &h, &ch, 4);
		}
		if (!data)
		{
			snprintf(rel, sizeof(rel), "cstrike\\metahook\\maps\\%s.%s", mapName, mapExts[e]);
			if (ResolveExeSubPath(rel, path, sizeof(path)))
				data = stbi_load(path, &w, &h, &ch, 4);
		}
	}

	const char* ovExts[] = { "bmp", "tga" };
	for (int e = 0; e < 2 && !data; e++)
	{
		snprintf(path, sizeof(path), "cstrike/overviews/%s.%s", mapName, ovExts[e]);
		data = stbi_load(path, &w, &h, &ch, 4);
		if (!data)
		{
			snprintf(path, sizeof(path), "overviews/%s.%s", mapName, ovExts[e]);
			data = stbi_load(path, &w, &h, &ch, 4);
		}
	}

	GLuint tex = 0;
	if (data && w > 0 && h > 0)
	{
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
	if (data)
		stbi_image_free(data);

	int idx = -1;
	if (g_iMapPreviewCount < MAX_MAP_PREVIEW_TEX)
	{
		idx = g_iMapPreviewCount++;
	}
	else
	{
		if (g_MapPreviewCache[0].tex)
			glDeleteTextures(1, &g_MapPreviewCache[0].tex);
		for (int i = 0; i < MAX_MAP_PREVIEW_TEX - 1; i++)
			g_MapPreviewCache[i] = g_MapPreviewCache[i + 1];
		idx = MAX_MAP_PREVIEW_TEX - 1;
	}

	strncpy(g_MapPreviewCache[idx].name, mapName, sizeof(g_MapPreviewCache[idx].name) - 1);
	g_MapPreviewCache[idx].name[sizeof(g_MapPreviewCache[idx].name) - 1] = '\0';
	g_MapPreviewCache[idx].tex = tex;
	g_MapPreviewCache[idx].width = w;
	g_MapPreviewCache[idx].height = h;
	g_MapPreviewCache[idx].attempted = true;

	if (outW) *outW = w;
	if (outH) *outH = h;
	return tex;
}

static void DrawCS16MapVoteKeycap(ImDrawList* dl, ImFont* font, float fontSz, float x0, float y0, float w, float h, const char* keyText, bool highlight, float s)
{
	DrawCS16BevelBox(dl, x0, y0, x0 + w, y0 + h, highlight ? IM_COL32(96, 86, 36, 255) : CS16Col::BgKeycap, !highlight, s);
	if (highlight)
		dl->AddRect(ImVec2(floorf(x0), floorf(y0)), ImVec2(floorf(x0 + w), floorf(y0 + h)), CS16Col::BorderGold, 0.0f, 0, 1.0f);
	if (font && keyText)
	{
		ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, keyText);
		float tx = floorf(x0 + (w - sz.x) * 0.5f);
		float ty = floorf(y0 + (h - sz.y) * 0.5f);
		dl->AddText(font, fontSz, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(14, 18, 12, 190), keyText);
		dl->AddText(font, fontSz, ImVec2(tx, ty), highlight ? CS16Col::TextLocal : CS16Col::TextGold, keyText);
	}
}

void DrawCS16MapVote(float screenW, float screenH, float curTime)
{
	if (!ValorantMapVote_IsActive())
		return;

	const ValorantMapVoteState& mv = g_HUDState.mapVote;
	int count = mv.count;
	if (count <= 0)
		return;
	if (count > MAPVOTE_MAX_MAPS)
		count = MAPVOTE_MAX_MAPS;

	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	float s = GetScoreboardScale(screenH);
	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	float elapsed = curTime - mv.startTime;
	if (elapsed < 0.0f) elapsed = 0.0f;
	float dur = (mv.duration > 0.5f) ? mv.duration : 5.0f;
	float remain = mv.revealing ? 0.0f : (dur - elapsed);
	if (remain < 0.0f) remain = 0.0f;
	float frac = (dur > 0.0f) ? (remain / dur) : 0.0f;
	if (frac > 1.0f) frac = 1.0f;

	// 1. Classic CS 1.6 backdrop darkening the live EndScreen behind the dialog
	DrawScoreboardBackdrop(dl, screenW, screenH, s);

	// 2. Scaled mouse input
	ImVec2 mousePos = GetScaledMousePos(screenW, screenH);
	bool mouseClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);

	ImFont* fTitle   = g_pFontSBTitle   ? g_pFontSBTitle   : (g_pFontCS2Title  ? g_pFontCS2Title  : g_pFontMediumBold);
	ImFont* fTab     = g_pFontSBTab     ? g_pFontSBTab     : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontSmall);
	ImFont* fHeader  = g_pFontSBHeader  ? g_pFontSBHeader  : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny);
	ImFont* fRowBold = g_pFontSBRowBold ? g_pFontSBRowBold : (g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontMediumBold);
	ImFont* fSmall   = g_pFontSBSmall   ? g_pFontSBSmall   : (g_pFontCS2Sub    ? g_pFontCS2Sub    : g_pFontSmall);

	// 3. Large classic CS 1.6 olive dialog sizing (big, crystal-clear previews of all 3 maps)
	float maxWinW = screenW - 44.0f * s;
	if (maxWinW > screenW * 0.94f) maxWinW = screenW * 0.94f;
	float panelW = floorf(1420.0f * s);
	if (panelW > maxWinW) panelW = floorf(maxWinW);

	float pad         = floorf(14.0f * s);
	float bodyPad     = floorf(14.0f * s);
	float titleH      = floorf(42.0f * s);
	float cardGap     = floorf(16.0f * s);
	float cardPad     = floorf(9.0f * s);
	float cardHeaderH = floorf(36.0f * s);
	float avatarTrayH = floorf(62.0f * s);
	float footerH     = floorf(56.0f * s);
	float bodyExtraH  = bodyPad * 2.0f + floorf(8.0f * s) + footerH;

	float bodyW = panelW - pad * 2.0f;
	float cardsAreaW = bodyW - bodyPad * 2.0f;
	float cardW = floorf((cardsAreaW - cardGap * (float)(count - 1)) / (float)count);
	if (cardW < floorf(180.0f * s)) cardW = floorf(180.0f * s);
	float totalCardsW = cardW * (float)count + cardGap * (float)(count - 1);
	float cardsStartX = floorf((screenW - totalCardsW) * 0.5f);

	float previewW = cardW - cardPad * 2.0f;
	float previewH = floorf(previewW * 0.625f); // Clean 16:10 crop target (works great for both 16:9 and 4:3 previews!)

	float fixedCardH = cardPad + cardHeaderH + floorf(6.0f * s) + floorf(8.0f * s) + avatarTrayH + cardPad;
	float maxPanelH = screenH - 52.0f * s;
	float maxPreviewH = maxPanelH - titleH - pad - bodyExtraH - fixedCardH - floorf(10.0f * s);
	if (maxPreviewH < floorf(110.0f * s)) maxPreviewH = floorf(110.0f * s);
	if (previewH > maxPreviewH) previewH = floorf(maxPreviewH);

	float cardH = fixedCardH + previewH;
	float bodyH = bodyPad + cardH + floorf(14.0f * s) + floorf(2.0f * s) + footerH;
	float panelH = titleH + pad * 0.35f + bodyH + pad;
	panelH = floorf(panelH);

	float panelX = floorf((screenW - panelW) * 0.5f);
	float panelY = floorf((screenH - panelH) * 0.5f);

	// 4. Outer drop shadow + CS 1.6 olive raised dialog frame
	dl->AddRectFilled(
		ImVec2(panelX + floorf(5.0f * s), panelY + floorf(6.0f * s)),
		ImVec2(panelX + panelW + floorf(5.0f * s), panelY + panelH + floorf(6.0f * s)),
		IM_COL32(0, 0, 0, 155));
	dl->AddRect(
		ImVec2(panelX - 1.0f, panelY - 1.0f),
		ImVec2(panelX + panelW + 1.0f, panelY + panelH + 1.0f),
		CS16Col::BorderOuter, 0.0f, 0, 1.0f);
	DrawCS16BevelBox(dl, panelX, panelY, panelX + panelW, panelY + panelH, CS16Col::BgPanel, false, s);

	// 5. Classic CS 1.6 Title Bar
	dl->AddRectFilled(
		ImVec2(panelX + t, panelY + t),
		ImVec2(panelX + panelW - t, panelY + titleH),
		CS16Col::BgTitle);

	float iconSz = floorf(16.0f * s);
	DrawCS16WindowIcon(dl, panelX + pad + 2.0f * s, panelY + (titleH - iconSz) * 0.5f, iconSz);

	char titleBuf[128];
	if (mv.revealing)
		snprintf(titleBuf, sizeof(titleBuf), "%sСледующая карта выбрана", mv.preview ? "[ПРЕВЬЮ] " : "");
	else
		snprintf(titleBuf, sizeof(titleBuf), "%sГолосование за следующую карту", mv.preview ? "[ПРЕВЬЮ] " : "");

	if (fTitle)
	{
		float tx = floorf(panelX + pad + iconSz + 10.0f * s);
		float ty = floorf(panelY + (titleH - fTitle->FontSize) * 0.5f);
		dl->AddText(fTitle, fTitle->FontSize, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(18, 22, 14, 190), titleBuf);
		dl->AddText(fTitle, fTitle->FontSize, ImVec2(tx, ty), mv.revealing ? CS16Col::TextGold : CS16Col::TextMain, titleBuf);
	}

	// Top-right close [X] button (preview mode only) or compact status badge
	float rightCursorX = panelX + panelW - pad;
	if (mv.preview)
	{
		float closeSz = floorf(23.0f * s);
		ImVec2 closeMin(floorf(rightCursorX - closeSz), floorf(panelY + (titleH - closeSz) * 0.5f));
		ImVec2 closeMax(closeMin.x + closeSz, closeMin.y + closeSz);
		bool closeHovered = IsPointInRect(mousePos, closeMin, closeMax);
		DrawCS16CloseButton(dl, closeMin, closeMax, closeHovered, s);
		if (closeHovered && mouseClicked)
		{
			ValorantMapVote_CancelPreview();
			return;
		}
		rightCursorX = closeMin.x - floorf(10.0f * s);
	}

	{
		char badge[32];
		if (mv.revealing)
			snprintf(badge, sizeof(badge), "ВЫБРАНО");
		else
			snprintf(badge, sizeof(badge), "%d СЕК", (int)ceilf(remain));
		if (fHeader)
		{
			ImVec2 bsz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, badge);
			float bw = floorf(bsz.x + 18.0f * s);
			float bh = floorf(24.0f * s);
			float bx = floorf(rightCursorX - bw);
			float by = floorf(panelY + (titleH - bh) * 0.5f);
			DrawCS16BevelBox(dl, bx, by, bx + bw, by + bh, CS16Col::BgKeycap, true, s);
			DrawTextCentered(dl, fHeader, fHeader->FontSize, bx + bw * 0.5f, by + (bh - bsz.y) * 0.5f,
				(mv.revealing || remain <= 2.0f) ? CS16Col::TextGold : CS16Col::TextMain, badge);
		}
	}

	// 6. Inner Raised Body Container
	float bodyX = panelX + pad;
	float bodyY = floorf(panelY + titleH + pad * 0.35f);
	DrawCS16BevelBox(dl, bodyX, bodyY, bodyX + bodyW, bodyY + bodyH, CS16Col::BgPanel, false, s);

	// Tooltip tracking for hovered voter avatar (drawn on top after all cards)
	bool hasTooltip = false;
	char tooltipText[64] = { 0 };
	ImVec2 tooltipAnchor(0.0f, 0.0f);

	cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	int localId = pLocal ? pLocal->index : 0;

	// 7. Draw 3 Large Map Preview Cards
	float cardsY = floorf(bodyY + bodyPad);
	for (int m = 0; m < count; m++)
	{
		float cx = floorf(cardsStartX + (float)m * (cardW + cardGap));
		float cy = cardsY;
		ImVec2 cMin(cx, cy);
		ImVec2 cMax(cx + cardW, cy + cardH);

		// Collect ONLY real connected human players who voted for this map
		int voters[MAX_PLAYERS];
		int voterCount = 0;
		// Put local player first so their avatar is immediately obvious
		if (localId >= 1 && localId < MAX_PLAYERS && mv.votes[localId] == m && !ValorantHUD_IsPlayerBot(localId))
			voters[voterCount++] = localId;
		for (int pid = 1; pid < MAX_PLAYERS; pid++)
		{
			if (pid == localId) continue;
			if (mv.votes[pid] != m) continue;
			if (ValorantHUD_IsPlayerBot(pid)) continue;
			voters[voterCount++] = pid;
		}

		bool isMyVote = (mv.localChoice == m);
		bool isWinner = (mv.revealing && mv.winnerIdx == m);
		bool isLoser  = (mv.revealing && mv.winnerIdx != m);
		bool isHovered = (!mv.revealing && IsPointInRect(mousePos, cMin, cMax));

		if (isHovered && mouseClicked)
		{
			ValorantMapVote_CastVote(m);
		}

		ImU32 cardBg = isWinner  ? IM_COL32(114, 104, 42, 252) :
		               isMyVote  ? IM_COL32( 92,  98, 56, 250) :
		               isHovered ? CS16Col::BgBtnHover :
		                           CS16Col::BgTabInactive;
		DrawCS16BevelBox(dl, cMin.x, cMin.y, cMax.x, cMax.y, cardBg, false, s);

		if (isWinner)
		{
			dl->AddRect(ImVec2(cMin.x - 1.0f, cMin.y - 1.0f), ImVec2(cMax.x + 1.0f, cMax.y + 1.0f),
				CS16Col::BorderGold, 0.0f, 0, floorf(3.0f * s));
		}
		else if (isMyVote || isHovered)
		{
			dl->AddRect(ImVec2(cMin.x, cMin.y), ImVec2(cMax.x, cMax.y),
				isMyVote ? CS16Col::BorderGold : CS16Col::BorderGoldSoft, 0.0f, 0, floorf(2.0f * s));
		}

		float innerX = cx + cardPad;
		float innerW = previewW;

		// 7a. Card Header: [1] Map Name ... Vote Count
		float hdrY = cy + cardPad;
		float keySz = floorf(26.0f * s);
		char keyBuf[4];
		snprintf(keyBuf, sizeof(keyBuf), "%d", m + 1);
		DrawCS16MapVoteKeycap(dl, fRowBold, fRowBold ? fRowBold->FontSize : 15.0f * s,
			innerX, hdrY + floorf((cardHeaderH - keySz) * 0.5f), keySz, keySz, keyBuf, isWinner || isMyVote, s);

		// Vote count badge on right
		float countBadgeW = floorf(34.0f * s);
		float countBadgeH = floorf(24.0f * s);
		float countBadgeX = floorf(innerX + innerW - countBadgeW);
		float countBadgeY = floorf(hdrY + (cardHeaderH - countBadgeH) * 0.5f);
		DrawCS16BevelBox(dl, countBadgeX, countBadgeY, countBadgeX + countBadgeW, countBadgeY + countBadgeH,
			(voterCount > 0) ? IM_COL32(84, 78, 36, 255) : CS16Col::BgKeycap, true, s);
		if (voterCount > 0)
			dl->AddRect(ImVec2(countBadgeX, countBadgeY), ImVec2(countBadgeX + countBadgeW, countBadgeY + countBadgeH),
				CS16Col::BorderGoldSoft, 0.0f, 0, 1.0f);
		char cntBuf[16];
		snprintf(cntBuf, sizeof(cntBuf), "%d", voterCount);
		if (fHeader)
		{
			ImVec2 csz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, cntBuf);
			DrawTextCentered(dl, fHeader, fHeader->FontSize, countBadgeX + countBadgeW * 0.5f,
				countBadgeY + (countBadgeH - csz.y) * 0.5f,
				(voterCount > 0) ? CS16Col::TextGold : CS16Col::TextDim, cntBuf);
		}

		// Map Name
		if (fTab)
		{
			char dispMap[64];
			strncpy(dispMap, mv.maps[m], sizeof(dispMap) - 1);
			dispMap[sizeof(dispMap) - 1] = '\0';
			float nameX = innerX + keySz + floorf(10.0f * s);
			float nameMaxW = countBadgeX - nameX - floorf(8.0f * s);
			TruncateTextUTF8(fTab, fTab->FontSize, dispMap, sizeof(dispMap), nameMaxW);
			float nameY = floorf(hdrY + (cardHeaderH - fTab->FontSize) * 0.5f);
			ImU32 nameCol = isWinner ? CS16Col::TextLocal : (isLoser ? CS16Col::TextDead : (isMyVote ? CS16Col::TextLocal : CS16Col::TextMain));
			dl->AddText(fTab, fTab->FontSize, ImVec2(nameX + 1.0f, nameY + 1.0f), IM_COL32(16, 20, 12, 185), dispMap);
			dl->AddText(fTab, fTab->FontSize, ImVec2(nameX, nameY), nameCol, dispMap);
		}

		// 7b. Large Map Preview Image (sunken bevel frame, aspect-preserving center-crop)
		float pvX = innerX;
		float pvY = hdrY + cardHeaderH + floorf(6.0f * s);
		DrawCS16BevelBox(dl, pvX, pvY, pvX + innerW, pvY + previewH, IM_COL32(28, 33, 24, 255), true, s);

		float imgX0 = pvX + t;
		float imgY0 = pvY + t;
		float imgX1 = pvX + innerW - t;
		float imgY1 = pvY + previewH - t;
		float imgBoxW = imgX1 - imgX0;
		float imgBoxH = imgY1 - imgY0;

		int texW = 0, texH = 0;
		GLuint mapTex = GetMapPreviewTexture(mv.maps[m], &texW, &texH);
		if (mapTex != 0 && texW > 0 && texH > 0)
		{
			float imgAspect = (float)texW / (float)texH;
			float boxAspect = (imgBoxH > 0.0f) ? (imgBoxW / imgBoxH) : 1.6f;
			ImVec2 uv0(0.0f, 0.0f), uv1(1.0f, 1.0f);
			if (imgAspect > boxAspect)
			{
				float cropW = boxAspect / imgAspect;
				uv0.x = (1.0f - cropW) * 0.5f;
				uv1.x = 1.0f - uv0.x;
			}
			else if (imgAspect < boxAspect)
			{
				float cropH = imgAspect / boxAspect;
				uv0.y = (1.0f - cropH) * 0.5f;
				uv1.y = 1.0f - uv0.y;
			}
			ImU32 tint = isLoser ? IM_COL32(138, 142, 132, 255) :
			             (isWinner || isMyVote || isHovered) ? IM_COL32(255, 255, 255, 255) :
			                                                   IM_COL32(236, 238, 232, 255);
			dl->AddImage((ImTextureID)(intptr_t)mapTex, ImVec2(imgX0, imgY0), ImVec2(imgX1, imgY1), uv0, uv1, tint);
		}
		else
		{
			// Classic CS 1.6 olive placeholder for maps without a preview PNG/JPG (e.g. de_svo)
			dl->AddRectFilled(ImVec2(imgX0, imgY0), ImVec2(imgX1, imgY1), IM_COL32(44, 52, 39, 255));
			float midX = (imgX0 + imgX1) * 0.5f;
			float midY = (imgY0 + imgY1) * 0.5f;
			dl->AddLine(ImVec2(imgX0 + 18.0f * s, midY), ImVec2(imgX1 - 18.0f * s, midY), IM_COL32(82, 92, 72, 90), 1.0f);
			dl->AddLine(ImVec2(midX, imgY0 + 18.0f * s), ImVec2(midX, imgY1 - 18.0f * s), IM_COL32(82, 92, 72, 90), 1.0f);
			if (fTitle)
				DrawTextCentered(dl, fTitle, fTitle->FontSize, midX, midY - fTitle->FontSize * 0.85f, CS16Col::TextMain, mv.maps[m]);
			if (fSmall)
				DrawTextCentered(dl, fSmall, fSmall->FontSize, midX, midY + fSmall->FontSize * 0.45f, CS16Col::TextDim, "Нет превью");
		}

		// Dim veil over non-winning maps during winner reveal
		if (isLoser)
		{
			dl->AddRectFilled(ImVec2(imgX0, imgY0), ImVec2(imgX1, imgY1), IM_COL32(14, 18, 12, 130));
		}

		// Subtle crisp bottom gradient inside preview for contrast
		dl->AddRectFilledMultiColor(
			ImVec2(imgX0, imgY1 - floorf(38.0f * s)), ImVec2(imgX1, imgY1),
			IM_COL32(12, 16, 10, 0), IM_COL32(12, 16, 10, 0),
			IM_COL32(12, 16, 10, 125), IM_COL32(12, 16, 10, 125));

		// Status ribbon on preview
		if (isWinner)
		{
			float ribH = floorf(34.0f * s);
			float ribY0 = imgY1 - ribH;
			dl->AddRectFilled(ImVec2(imgX0, ribY0), ImVec2(imgX1, imgY1), IM_COL32(38, 34, 14, 232));
			dl->AddRectFilled(ImVec2(imgX0, ribY0), ImVec2(imgX1, ribY0 + floorf(2.0f * s)), CS16Col::BorderGold);
			if (fTab)
			{
				const char* winText = "СЛЕДУЮЩАЯ КАРТА";
				ImVec2 wsz = fTab->CalcTextSizeA(fTab->FontSize, FLT_MAX, 0.0f, winText);
				DrawTextCentered(dl, fTab, fTab->FontSize, (imgX0 + imgX1) * 0.5f,
					ribY0 + (ribH - wsz.y) * 0.5f, CS16Col::TextGold, winText);
			}
		}
		else if (isMyVote && !mv.revealing && fHeader)
		{
			const char* myTag = "ВАШ ГОЛОС";
			ImVec2 tsz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, myTag);
			float tw = floorf(tsz.x + 16.0f * s);
			float th = floorf(22.0f * s);
			float tx0 = floorf(imgX1 - tw - 8.0f * s);
			float ty0 = floorf(imgY1 - th - 8.0f * s);
			dl->AddRectFilled(ImVec2(tx0, ty0), ImVec2(tx0 + tw, ty0 + th), IM_COL32(38, 35, 16, 230));
			dl->AddRect(ImVec2(tx0, ty0), ImVec2(tx0 + tw, ty0 + th), CS16Col::BorderGold, 0.0f, 0, 1.0f);
			DrawTextCentered(dl, fHeader, fHeader->FontSize, tx0 + tw * 0.5f,
				ty0 + (th - tsz.y) * 0.5f, CS16Col::TextGold, myTag);
		}
		else if (isHovered && !mv.revealing)
		{
			dl->AddRect(ImVec2(imgX0, imgY0), ImVec2(imgX1, imgY1), CS16Col::BorderGold, 0.0f, 0, floorf(2.0f * s));
		}

		// 7c. Voter Avatars Tray right under the map preview (strictly real human players!)
		float trayY = pvY + previewH + floorf(8.0f * s);
		DrawCS16BevelBox(dl, innerX, trayY, innerX + innerW, trayY + avatarTrayH, CS16Col::BgColHeader, true, s);

		if (voterCount == 0)
		{
			if (fSmall)
			{
				const char* noVotes = "Нет голосов";
				ImVec2 nsz = fSmall->CalcTextSizeA(fSmall->FontSize, FLT_MAX, 0.0f, noVotes);
				DrawTextCentered(dl, fSmall, fSmall->FontSize, innerX + innerW * 0.5f,
					trayY + (avatarTrayH - nsz.y) * 0.5f, CS16Col::TextDim, noVotes);
			}
		}
		else
		{
			float avPadX = floorf(10.0f * s);
			float avGap = floorf(8.0f * s);
			float avSz = floorf(42.0f * s);
			float maxAvAreaW = innerW - avPadX * 2.0f;
			int maxVisible = (int)((maxAvAreaW + avGap) / (avSz + avGap));
			if (maxVisible < 1) maxVisible = 1;
			if (voterCount > maxVisible)
			{
				avSz = floorf(34.0f * s);
				avGap = floorf(6.0f * s);
				maxVisible = (int)((maxAvAreaW + avGap) / (avSz + avGap));
				if (maxVisible < 1) maxVisible = 1;
			}
			bool hasOverflow = (voterCount > maxVisible);
			int drawCnt = hasOverflow ? (maxVisible - 1) : voterCount;
			if (drawCnt < 1) drawCnt = 1;

			float avY = floorf(trayY + (avatarTrayH - avSz) * 0.5f);
			float avX = floorf(innerX + avPadX);

			for (int vi = 0; vi < drawCnt; vi++)
			{
				int pid = voters[vi];
				bool isLocalVoter = (pid == localId);
				bool isBotDetected = false;
				GLuint avTex = ValorantHUD_GetPlayerAvatar(pid, &isBotDetected);

				hud_player_info_t pinfo;
				memset(&pinfo, 0, sizeof(pinfo));
				if (gEngfuncs.pfnGetPlayerInfo)
					gEngfuncs.pfnGetPlayerInfo(pid, &pinfo);
				const char* pName = (pinfo.name && pinfo.name[0]) ? pinfo.name : "Player";

				ImVec2 aMin(avX, avY);
				ImVec2 aMax(avX + avSz, avY + avSz);

				// Shadow behind avatar tile
				dl->AddRectFilled(ImVec2(aMin.x + 2.0f, aMin.y + 2.0f), ImVec2(aMax.x + 2.0f, aMax.y + 2.0f), IM_COL32(0, 0, 0, 110));

				if (avTex != 0 && !isBotDetected)
				{
					dl->AddImage((ImTextureID)(intptr_t)avTex, aMin, aMax,
						ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32(255, 255, 255, 255));
				}
				else
				{
					// Fallback tile with first letter if Steam avatar is still loading
					dl->AddRectFilled(aMin, aMax, isLocalVoter ? IM_COL32(104, 96, 42, 255) : CS16Col::BgBtn);
					char initCh[2] = { (char)toupper((unsigned char)pName[0]), '\0' };
					if (initCh[0] == '\0') initCh[0] = '?';
					if (fRowBold)
					{
						ImVec2 isz = fRowBold->CalcTextSizeA(fRowBold->FontSize, FLT_MAX, 0.0f, initCh);
						DrawTextCentered(dl, fRowBold, fRowBold->FontSize, avX + avSz * 0.5f,
							avY + (avSz - isz.y) * 0.5f, isLocalVoter ? CS16Col::TextLocal : CS16Col::TextMain, initCh);
					}
				}

				// Sharp classic CS 1.6 border around square avatar
				dl->AddRect(aMin, aMax, isLocalVoter ? CS16Col::BorderGold : CS16Col::BorderBright, 0.0f, 0, isLocalVoter ? floorf(2.0f * s) : 1.0f);

				if (IsPointInRect(mousePos, aMin, aMax))
				{
					hasTooltip = true;
					snprintf(tooltipText, sizeof(tooltipText), "%s%s", pName, isLocalVoter ? " (вы)" : "");
					tooltipAnchor = ImVec2(avX + avSz * 0.5f, avY - floorf(6.0f * s));
				}

				avX += avSz + avGap;
			}

			if (hasOverflow)
			{
				char moreBuf[16];
				snprintf(moreBuf, sizeof(moreBuf), "+%d", voterCount - drawCnt);
				ImVec2 mMin(avX, avY);
				ImVec2 mMax(avX + avSz, avY + avSz);
				DrawCS16BevelBox(dl, mMin.x, mMin.y, mMax.x, mMax.y, CS16Col::BgKeycap, false, s);
				if (fHeader)
				{
					ImVec2 msz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, moreBuf);
					DrawTextCentered(dl, fHeader, fHeader->FontSize, avX + avSz * 0.5f,
						avY + (avSz - msz.y) * 0.5f, CS16Col::TextGold, moreBuf);
				}
			}
		}
	}

	// 8. Etched Divider + Footer (Hint + CS 1.6 Gold Timer Bar)
	float footLineY = cardsY + cardH + floorf(12.0f * s);
	DrawCS16EtchedHLine(dl, bodyX + bodyPad, bodyX + bodyW - bodyPad, footLineY, s);

	float footCenterY = footLineY + floorf(2.0f * s) + (bodyY + bodyH - (footLineY + floorf(2.0f * s))) * 0.5f;

	char hintBuf[192];
	if (mv.revealing)
	{
		const char* wName = mv.winnerMap[0] ? mv.winnerMap : ((mv.winnerIdx >= 0 && mv.winnerIdx < count) ? mv.maps[mv.winnerIdx] : "");
		if (mv.preview)
			snprintf(hintBuf, sizeof(hintBuf), "Победитель предпросмотра: %s", wName);
		else
			snprintf(hintBuf, sizeof(hintBuf), "Загрузка карты: %s...", wName);
	}
	else if (mv.localChoice >= 0 && mv.localChoice < count)
	{
		snprintf(hintBuf, sizeof(hintBuf), "Ваш выбор: %s  •  Нажмите другую карту или [1–%d], чтобы изменить", mv.maps[mv.localChoice], count);
	}
	else
	{
		snprintf(hintBuf, sizeof(hintBuf), "Кликните по карте или нажмите клавиши [1] [2] [3]");
	}

	float timerNumW = floorf(84.0f * s);
	float barW = floorf(260.0f * s);
	if (barW > bodyW * 0.30f) barW = floorf(bodyW * 0.30f);
	float barH = floorf(20.0f * s);
	float barRightX = bodyX + bodyW - bodyPad;
	float timerNumX = barRightX;
	float barX1 = barRightX - timerNumW - floorf(10.0f * s);
	float barX0 = barX1 - barW;
	float barY0 = floorf(footCenterY - barH * 0.5f);
	float barY1 = barY0 + barH;

	if (fSmall)
	{
		float maxHintW = barX0 - (bodyX + bodyPad) - floorf(16.0f * s);
		TruncateTextUTF8(fSmall, fSmall->FontSize, hintBuf, sizeof(hintBuf), maxHintW);
		dl->AddText(fSmall, fSmall->FontSize,
			ImVec2(bodyX + bodyPad, floorf(footCenterY - fSmall->FontSize * 0.5f)),
			mv.revealing ? CS16Col::TextGold : CS16Col::TextMuted, hintBuf);
	}

	// Recessed CS 1.6 Progress Bar
	DrawCS16BevelBox(dl, barX0, barY0, barX1, barY1, CS16Col::BgKeycap, true, s);
	float innerBarX0 = barX0 + t + 1.0f;
	float innerBarY0 = barY0 + t + 1.0f;
	float innerBarX1 = barX1 - t - 1.0f;
	float innerBarY1 = barY1 - t - 1.0f;
	float fillFrac = mv.revealing ? 1.0f : frac;
	float fillW = floorf((innerBarX1 - innerBarX0) * fillFrac);
	if (fillW > 1.0f)
	{
		ImU32 fillCol = mv.revealing ? IM_COL32(156, 228, 128, 255) :
		                (remain <= 1.5f ? IM_COL32(232, 134, 88, 255) : CS16Col::BorderGold);
		dl->AddRectFilled(ImVec2(innerBarX0, innerBarY0), ImVec2(innerBarX0 + fillW, innerBarY1), fillCol);
		dl->AddRectFilled(ImVec2(innerBarX0, innerBarY0), ImVec2(innerBarX0 + fillW, innerBarY0 + floorf(2.0f * s)), IM_COL32(255, 255, 255, 70));
	}

	if (fRowBold)
	{
		char timeBuf[24];
		if (mv.revealing)
			snprintf(timeBuf, sizeof(timeBuf), "ГОТОВО");
		else
			snprintf(timeBuf, sizeof(timeBuf), "%.1f с", remain);
		DrawTextRight(dl, fRowBold, fRowBold->FontSize, timerNumX,
			floorf(footCenterY - fRowBold->FontSize * 0.5f),
			mv.revealing ? CS16Col::TextKDGood : CS16Col::TextGold, timeBuf);
	}

	// 9. Draw hovered voter nickname tooltip cleanly on top
	if (hasTooltip && fSmall)
	{
		ImVec2 tsz = fSmall->CalcTextSizeA(fSmall->FontSize, FLT_MAX, 0.0f, tooltipText);
		float tw = floorf(tsz.x + 14.0f * s);
		float th = floorf(tsz.y + 8.0f * s);
		float tx0 = floorf(tooltipAnchor.x - tw * 0.5f);
		float ty0 = floorf(tooltipAnchor.y - th);
		if (tx0 < 8.0f) tx0 = 8.0f;
		if (tx0 + tw > screenW - 8.0f) tx0 = screenW - 8.0f - tw;
		if (ty0 < 8.0f) ty0 = 8.0f;
		dl->AddRectFilled(ImVec2(tx0 + 2.0f, ty0 + 2.0f), ImVec2(tx0 + tw + 2.0f, ty0 + th + 2.0f), IM_COL32(0, 0, 0, 140));
		DrawCS16BevelBox(dl, tx0, ty0, tx0 + tw, ty0 + th, CS16Col::BgTitle, false, s);
		dl->AddRect(ImVec2(tx0, ty0), ImVec2(tx0 + tw, ty0 + th), CS16Col::BorderGoldSoft, 0.0f, 0, 1.0f);
		dl->AddText(fSmall, fSmall->FontSize, ImVec2(floorf(tx0 + 7.0f * s), floorf(ty0 + 4.0f * s)), CS16Col::TextLocal, tooltipText);
	}
}

// =========================================================================
// Classic CS 1.6 VGUI2 Olive Green Combat Report (Death / Killer Card)
// Matches DrawCS16MapVote and DrawCS2MatchScoreboard palette & bevels
// =========================================================================
static inline ImU32 CS16ScaleAlpha(ImU32 col, float alpha)
{
	if (alpha >= 0.999f) return col;
	if (alpha <= 0.0f) return (col & 0x00FFFFFFu);
	unsigned int a = (col >> 24) & 0xFFu;
	unsigned int na = (unsigned int)((float)a * alpha);
	if (na > 255u) na = 255u;
	return (col & 0x00FFFFFFu) | (na << 24);
}

static void DrawCS16BevelBoxA(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 fillCol, bool sunken, float s, float alpha)
{
	x0 = floorf(x0); y0 = floorf(y0);
	x1 = floorf(x1); y1 = floorf(y1);
	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	if ((fillCol >> 24) > 0)
		dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), CS16ScaleAlpha(fillCol, alpha));

	ImU32 topLeft  = CS16ScaleAlpha(sunken ? CS16Col::BorderDark   : CS16Col::BorderBright, alpha);
	ImU32 botRight = CS16ScaleAlpha(sunken ? CS16Col::BorderBright : CS16Col::BorderDark, alpha);

	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + t), topLeft);
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + t, y1), topLeft);
	dl->AddRectFilled(ImVec2(x0, y1 - t), ImVec2(x1, y1), botRight);
	dl->AddRectFilled(ImVec2(x1 - t, y0), ImVec2(x1, y1), botRight);
}

static const char* NormalizeWeaponIconName(const char* rawWpn)
{
	if (!rawWpn || !rawWpn[0]) return "";
	const char* w = rawWpn;
	if (strncmp(w, "weapon_", 7) == 0) w += 7;
	if (stricmp(w, "hegrenade") == 0 || stricmp(w, "he") == 0) return "grenade";
	if (stricmp(w, "mp5") == 0) return "mp5navy";
	if (stricmp(w, "weapon") == 0 || stricmp(w, "world") == 0 || stricmp(w, "worldspawn") == 0) return "skull";
	return w;
}

static void DrawCS16FlatBar(ImDrawList* dl, float x0, float y0, float x1, float y1, float frac, ImU32 fillCol, float alpha)
{
	if (frac < 0.0f) frac = 0.0f;
	if (frac > 1.0f) frac = 1.0f;

	x0 = floorf(x0); y0 = floorf(y0);
	x1 = floorf(x1); y1 = floorf(y1);

	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), CS16ScaleAlpha(IM_COL32(34, 40, 30, 255), alpha));
	float innerW = (x1 - x0) - 2.0f;
	float fillW = floorf(innerW * frac);
	if (fillW > 0.0f)
		dl->AddRectFilled(ImVec2(x0 + 1.0f, y0 + 1.0f), ImVec2(x0 + 1.0f + fillW, y1 - 1.0f), CS16ScaleAlpha(fillCol, alpha));
	dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), CS16ScaleAlpha(CS16Col::BorderOuter, alpha), 0.0f, 0, 1.0f);
}

static void DrawCombatReport(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	(void)scale;

	if (!vh_combatreport || vh_combatreport->value <= 0.0f)
		return;

	if (!g_HUDState.combatReport.active)
		return;

	if (!vh_combatreport_time && gEngfuncs.pfnGetCvarPointer)
		vh_combatreport_time = gEngfuncs.pfnGetCvarPointer("vh_combatreport_time");

	float duration = (vh_combatreport_time && vh_combatreport_time->value > 0.5f) ? vh_combatreport_time->value : g_HUDState.combatReport.duration;
	if (duration <= 0.5f) duration = 6.0f;

	float age = curTime - g_HUDState.combatReport.showTime;
	if (age < 0.0f || age >= duration)
	{
		g_HUDState.combatReport.active = false;
		return;
	}

	// Smooth fade-in (0.18s) and fade-out (0.65s)
	float alpha = 1.0f;
	if (age < 0.18f)
		alpha = age / 0.18f;
	else if (age > duration - 0.65f)
		alpha = (duration - age) / 0.65f;

	if (alpha <= 0.01f)
		return;

	float remain = duration - age;
	if (remain < 0.0f) remain = 0.0f;
	float timeFrac = (duration > 0.0f) ? (remain / duration) : 0.0f;

	const ValorantCombatReport& cr = g_HUDState.combatReport;
	float s = GetScoreboardScale(screenH);
	float t = (s >= 1.45f) ? 2.0f : 1.0f;

	ImFont* fHeader  = g_pFontSBHeader  ? g_pFontSBHeader  : (g_pFontCS2Header ? g_pFontCS2Header : g_pFontSmall);
	ImFont* fRowBold = g_pFontSBRowBold ? g_pFontSBRowBold : (g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontMediumBold);
	ImFont* fSmall   = g_pFontSBSmall   ? g_pFontSBSmall   : (g_pFontCS2Sub    ? g_pFontCS2Sub    : g_pFontSmall);
	ImFont* fNum     = g_pFontSBNum     ? g_pFontSBNum     : (g_pFontEndBigNum ? g_pFontEndBigNum : fRowBold);

	// 1. Lightweight CS 1.6 VGUI2 Olive Card (no title bar, no footer, no armor)
	float maxW = screenW - 36.0f * s;
	float panelW = floorf(460.0f * s);
	if (panelW > maxW) panelW = floorf(maxW);

	float pad      = floorf(10.0f * s);
	float topRowH  = floorf(26.0f * s);
	float rowGap   = floorf(6.0f * s);
	float statBoxH = floorf(74.0f * s);
	float timerH   = floorf(2.0f * s);
	float panelH   = floorf(pad + topRowH + rowGap + statBoxH + pad + timerH);

	float panelX = floorf((screenW - panelW) * 0.5f);
	float panelY = floorf(screenH * 0.5f + (vh_combatreport_pos_y ? vh_combatreport_pos_y->value : 40.0f) * s);
	if (panelY + panelH > screenH - 16.0f * s) panelY = floorf(screenH - panelH - 16.0f * s);
	if (panelY < 16.0f * s) panelY = floorf(16.0f * s);

	// 2. Drop Shadow + 1px Dark Outline + Raised Olive Panel
	drawList->AddRectFilled(
		ImVec2(panelX + floorf(3.0f * s), panelY + floorf(4.0f * s)),
		ImVec2(panelX + panelW + floorf(3.0f * s), panelY + panelH + floorf(4.0f * s)),
		CS16ScaleAlpha(IM_COL32(0, 0, 0, 130), alpha));
	drawList->AddRect(
		ImVec2(panelX - 1.0f, panelY - 1.0f),
		ImVec2(panelX + panelW + 1.0f, panelY + panelH + 1.0f),
		CS16ScaleAlpha(CS16Col::BorderOuter, alpha), 0.0f, 0, 1.0f);
	DrawCS16BevelBoxA(drawList, panelX, panelY, panelX + panelW, panelY + panelH, CS16Col::BgPanel, false, s, alpha);

	float contentX = panelX + pad;
	float contentW = panelW - pad * 2.0f;

	// 3. Top Row (directly on panel): [Avatar] KillerName          [====] 100 HP
	float topY = panelY + pad;
	float topCenterY = topY + topRowH * 0.5f;
	float rightBoundX = contentX + contentW - floorf(2.0f * s);

	int enemyHp = (cr.killerRemainingHp < 0) ? 0 : cr.killerRemainingHp;
	if (vh_combatreport_show_enemy_hp && vh_combatreport_show_enemy_hp->value > 0.0f && fHeader)
	{
		char hpStr[24];
		snprintf(hpStr, sizeof(hpStr), "%d HP", enemyHp);
		ImVec2 hpSz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, hpStr);
		ImU32 hpCol = (enemyHp <= 0)  ? CS16Col::TextMuted :
		              (enemyHp <= 25) ? IM_COL32(228, 122, 104, 255) :
		              (enemyHp <= 50) ? CS16Col::TextGold :
		                                CS16Col::TextKDGood;

		float hpTextX = floorf(rightBoundX - hpSz.x);
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(hpTextX + 1.0f, floorf(topCenterY - hpSz.y * 0.5f) + 1.0f),
			CS16ScaleAlpha(IM_COL32(16, 20, 12, 170), alpha), hpStr);
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(hpTextX, floorf(topCenterY - hpSz.y * 0.5f)),
			CS16ScaleAlpha(hpCol, alpha), hpStr);

		float miniBarW = floorf(42.0f * s);
		float miniBarH = floorf(6.0f * s);
		float mbX1 = hpTextX - floorf(7.0f * s);
		float mbX0 = mbX1 - miniBarW;
		float mbY0 = floorf(topCenterY - miniBarH * 0.5f);
		DrawCS16FlatBar(drawList, mbX0, mbY0, mbX1, mbY0 + miniBarH, (float)enemyHp / 100.0f, hpCol, alpha);

		rightBoundX = mbX0 - floorf(10.0f * s);
	}

	float curLeftX = contentX + floorf(2.0f * s);
	if (cr.killerId >= 1 && cr.killerId < MAX_PLAYERS)
	{
		bool isBotDetected = false;
		GLuint avTex = ValorantHUD_GetPlayerAvatar(cr.killerId, &isBotDetected);
		if (avTex != 0 && !isBotDetected && !ValorantHUD_IsPlayerBot(cr.killerId))
		{
			float avSz = floorf(21.0f * s);
			float avY = floorf(topCenterY - avSz * 0.5f);
			drawList->AddImage((ImTextureID)(intptr_t)avTex,
				ImVec2(curLeftX, avY), ImVec2(curLeftX + avSz, avY + avSz),
				ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), CS16ScaleAlpha(IM_COL32(255, 255, 255, 255), alpha));
			drawList->AddRect(ImVec2(curLeftX, avY), ImVec2(curLeftX + avSz, avY + avSz),
				CS16ScaleAlpha(CS16Col::BorderGoldSoft, alpha), 0.0f, 0, 1.0f);
			curLeftX += avSz + floorf(8.0f * s);
		}
	}

	if (fRowBold)
	{
		char dispKiller[64];
		strncpy(dispKiller, cr.killerName[0] ? cr.killerName : VHLoc("Неизвестный", "Unknown"), sizeof(dispKiller) - 1);
		dispKiller[sizeof(dispKiller) - 1] = '\0';
		TruncateTextUTF8(fRowBold, fRowBold->FontSize, dispKiller, sizeof(dispKiller), rightBoundX - curLeftX);
		float ny = floorf(topCenterY - fRowBold->FontSize * 0.5f);
		drawList->AddText(fRowBold, fRowBold->FontSize, ImVec2(curLeftX + 1.0f, ny + 1.0f),
			CS16ScaleAlpha(IM_COL32(16, 20, 12, 185), alpha), dispKiller);
		drawList->AddText(fRowBold, fRowBold->FontSize, ImVec2(curLeftX, ny),
			CS16ScaleAlpha(CS16Col::TextLocal, alpha), dispKiller);
	}

	// 4. Two Clean Sunken Damage Boxes
	float boxesY = topY + topRowH + rowGap;
	float boxGap = floorf(8.0f * s);
	float boxW = floorf((contentW - boxGap) * 0.5f);
	float leftX = contentX;
	float rightX = contentX + contentW - boxW;
	float boxPadX = floorf(11.0f * s);
	float barH = floorf(6.0f * s);
	float barY0 = boxesY + statBoxH - floorf(15.0f * s);
	float barY1 = barY0 + barH;

	const ImU32 colDealtAccent = IM_COL32(138, 214, 118, 255);
	const ImU32 colDealtText   = IM_COL32(156, 228, 128, 255);
	const ImU32 colTakenAccent = IM_COL32(198,  92,  76, 255);
	const ImU32 colTakenText   = IM_COL32(236, 134, 116, 255);

	// 4a. LEFT BOX: ВЫ НАНЕСЛИ
	DrawCS16BevelBoxA(drawList, leftX, boxesY, leftX + boxW, boxesY + statBoxH, CS16Col::BgList, true, s, alpha);
	drawList->AddRectFilled(
		ImVec2(leftX + t, boxesY + t),
		ImVec2(leftX + boxW - t, boxesY + t + floorf(2.0f * s)),
		CS16ScaleAlpha((cr.dmgDealt > 0) ? colDealtAccent : CS16Col::BorderDark, alpha));

	if (fHeader)
	{
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(leftX + boxPadX, floorf(boxesY + 8.0f * s)),
			CS16ScaleAlpha((cr.dmgDealt > 0) ? colDealtText : CS16Col::TextMuted, alpha), VHLoc("ВЫ НАНЕСЛИ", "YOU DEALT"));
	}
	if (fSmall)
	{
		int hd = cr.hitsDealt > 0 ? cr.hitsDealt : 0;
		char dealtHitsStr[24];
		snprintf(dealtHitsStr, sizeof(dealtHitsStr),
			ValorantHUD_IsEnglish() ? ((hd == 1) ? "%d hit" : "%d hits") : "%d поп.", hd);
		DrawTextRight(drawList, fSmall, fSmall->FontSize, leftX + boxW - boxPadX, floorf(boxesY + 8.0f * s),
			CS16ScaleAlpha(CS16Col::TextMuted, alpha), dealtHitsStr);
	}
	if (fNum)
	{
		char dealtDmgStr[24];
		snprintf(dealtDmgStr, sizeof(dealtDmgStr), "%d", cr.dmgDealt > 0 ? cr.dmgDealt : 0);
		float numY = floorf(boxesY + 26.0f * s);
		ImU32 numCol = (cr.dmgDealt > 0) ? CS16Col::TextMain : CS16Col::TextDim;
		drawList->AddText(fNum, fNum->FontSize, ImVec2(leftX + boxPadX + 1.0f, numY + 1.0f),
			CS16ScaleAlpha(IM_COL32(16, 20, 12, 185), alpha), dealtDmgStr);
		drawList->AddText(fNum, fNum->FontSize, ImVec2(leftX + boxPadX, numY),
			CS16ScaleAlpha(numCol, alpha), dealtDmgStr);
	}
	DrawCS16FlatBar(drawList, leftX + boxPadX, barY0, leftX + boxW - boxPadX, barY1,
		(float)cr.dmgDealt / 100.0f, colDealtAccent, alpha);

	// 4b. RIGHT BOX: ВАМ НАНЕСЛИ (+ clean weapon & headshot icons beside the number)
	DrawCS16BevelBoxA(drawList, rightX, boxesY, rightX + boxW, boxesY + statBoxH, CS16Col::BgList, true, s, alpha);
	drawList->AddRectFilled(
		ImVec2(rightX + t, boxesY + t),
		ImVec2(rightX + boxW - t, boxesY + t + floorf(2.0f * s)),
		CS16ScaleAlpha(colTakenAccent, alpha));

	if (fHeader)
	{
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(rightX + boxPadX, floorf(boxesY + 8.0f * s)),
			CS16ScaleAlpha(colTakenText, alpha), VHLoc("ВАМ НАНЕСЛИ", "YOU TOOK"));
	}
	if (fSmall)
	{
		int ht = cr.hitsTaken > 0 ? cr.hitsTaken : 0;
		char takenHitsStr[24];
		snprintf(takenHitsStr, sizeof(takenHitsStr),
			ValorantHUD_IsEnglish() ? ((ht == 1) ? "%d hit" : "%d hits") : "%d поп.", ht);
		DrawTextRight(drawList, fSmall, fSmall->FontSize, rightX + boxW - boxPadX, floorf(boxesY + 8.0f * s),
			CS16ScaleAlpha(CS16Col::TextMuted, alpha), takenHitsStr);
	}

	float numRightEndX = rightX + boxPadX;
	float iconCenterY = floorf(boxesY + 41.0f * s);
	if (fNum)
	{
		char takenDmgStr[24];
		snprintf(takenDmgStr, sizeof(takenDmgStr), "%d", cr.dmgTaken > 0 ? cr.dmgTaken : 0);
		float numY = floorf(boxesY + 26.0f * s);
		drawList->AddText(fNum, fNum->FontSize, ImVec2(rightX + boxPadX + 1.0f, numY + 1.0f),
			CS16ScaleAlpha(IM_COL32(16, 20, 12, 185), alpha), takenDmgStr);
		drawList->AddText(fNum, fNum->FontSize, ImVec2(rightX + boxPadX, numY),
			CS16ScaleAlpha(colTakenText, alpha), takenDmgStr);
		ImVec2 tsz = fNum->CalcTextSizeA(fNum->FontSize, FLT_MAX, 0.0f, takenDmgStr);
		numRightEndX = rightX + boxPadX + tsz.x + floorf(8.0f * s);
		iconCenterY = floorf(numY + tsz.y * 0.54f);
	}

	// Compact weapon silhouette + classic headshot icon right-aligned in the right box
	float ix = rightX + boxW - boxPadX;
	if (cr.isHeadshot)
	{
		int hoW = 36, hoH = 16;
		GLuint hsTex = GetWeaponTexture("headshot", &hoW, &hoH);
		if (hsTex && hoH > 0)
		{
			float hsH = floorf(15.0f * s);
			float hsW = floorf(hsH * ((float)hoW / (float)hoH));
			if (hsW > floorf(36.0f * s)) hsW = floorf(36.0f * s);
			if (ix - hsW >= numRightEndX)
			{
				ix -= hsW;
				float hy = floorf(iconCenterY - hsH * 0.5f);
				drawList->AddImage((ImTextureID)(intptr_t)hsTex,
					ImVec2(ix, hy), ImVec2(ix + hsW, hy + hsH),
					ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), CS16ScaleAlpha(CS16Col::TextGold, alpha));
				ix -= floorf(6.0f * s);
			}
		}
	}

	const char* normWpn = NormalizeWeaponIconName(cr.killerWeapon);
	int origW = 48, origH = 16;
	GLuint wpnTex = normWpn[0] ? GetWeaponTexture(normWpn, &origW, &origH) : 0;
	if (wpnTex && origH > 0)
	{
		float kwH = floorf(16.0f * s);
		float kwW = floorf(kwH * ((float)origW / (float)origH));
		if (kwW > floorf(52.0f * s)) kwW = floorf(52.0f * s);
		if (ix - kwW >= numRightEndX)
		{
			ix -= kwW;
			float kwY = floorf(iconCenterY - kwH * 0.5f);
			drawList->AddImage((ImTextureID)(intptr_t)wpnTex,
				ImVec2(ix, kwY), ImVec2(ix + kwW, kwY + kwH),
				ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), CS16ScaleAlpha(CS16Col::TextMain, alpha));
		}
	}

	// 5. Thin Gold Lifetime Strip along the very bottom inner edge
	float tBarY0 = panelY + panelH - t - timerH;
	float tBarFullW = (panelW - t * 2.0f);
	float tFillW = floorf(tBarFullW * timeFrac);
	drawList->AddRectFilled(ImVec2(panelX + t, tBarY0), ImVec2(panelX + panelW - t, tBarY0 + timerH),
		CS16ScaleAlpha(IM_COL32(34, 40, 30, 180), alpha));
	if (tFillW > 0.0f)
	{
		drawList->AddRectFilled(ImVec2(panelX + t, tBarY0), ImVec2(panelX + t + tFillW, tBarY0 + timerH),
			CS16ScaleAlpha(CS16Col::BorderGold, alpha));
	}
}

void ValorantRender_Draw(float time)
{
	SCREENINFO scrinfo;
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	float scale = (vh_scale && vh_scale->value > 0.1f) ? vh_scale->value : ((float)scrinfo.iHeight / 1080.0f);
	if (scale < 0.5f) scale = 0.5f;
	float endScale = (float)scrinfo.iHeight / 1080.0f;
	if (endScale < 0.65f) endScale = 0.65f;
	if (endScale > 2.6f) endScale = 2.6f;

	LoadHUDTextures();
	LoadHUDHighResFonts(scale, endScale);

	ImGui_ImplOpenGL2_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::GetIO().DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);
	ImGui::NewFrame();

	if (ValorantEndScreen_IsActive())
	{
		ImDrawList* drawList = ImGui::GetBackgroundDrawList();
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawCS2EndScreen(drawList, screenW, screenH, scale, curTime);
	}
	else if (vh_enable && vh_enable->value > 0.0f)
	{
		ImDrawList* drawList = ImGui::GetBackgroundDrawList();

		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();

		bool snowActive = IsSnowballHudActive(curTime);

		// 1. Top Match Bar (Snowball Objective Bar, Deathmatch Top Bar, or Classic Round Score)
		if (snowActive)
		{
			DrawSnowballTopBar(drawList, screenW, scale, curTime);
			DrawSnowballWorldMarkers(drawList, screenW, screenH, scale);
			DrawSnowballChargeBar(drawList, screenW, screenH, scale);
		}
		else if (vh_dm_topbar && vh_dm_topbar->value > 0.0f)
		{
			DrawDeathmatchTopBar(drawList, screenW, scale, curTime);
		}
		else
		{
			DrawTopMatchBar(drawList, screenW, scale, curTime);
		}

		// 2. Circular Minimap / Radar
		DrawCircularMinimap(drawList, scale, curTime);

		bool hideBottomForHolo = ValorantHolo_ShouldHideBottomHUD();

		// 3. Bottom-Left Health & Shield
		if (!hideBottomForHolo)
			DrawBottomLeftHealth(drawList, screenH, scale, curTime);

		// 4. Bottom-Right Weapon & Ammo & Cash (or vertical right-side Snowball Inventory Dock!)
		if (snowActive)
		{
			DrawSnowballInventoryDock(drawList, screenW, screenH, scale, curTime);
		}
		else if (!hideBottomForHolo)
		{
			DrawBottomRightAmmo(drawList, screenW, screenH, scale, curTime);
		}

		// 5. Kill Feed
		DrawKillFeed(drawList, screenW, scale, curTime);

		// 6. Combat Report (Death Damage Card)
		DrawCombatReport(drawList, screenW, screenH, scale, curTime);

		// 6.5. Mode & Bounty Status Pills (VIP Bounty, Retake, Escalation)
		DrawModeStatusPills(drawList, screenW, screenH, scale, curTime);
	}

	// 7. Keybind Notice Overlay (always drawn when active, hidden during endscreen)
	if (g_KeyPrompt.active && !ValorantEndScreen_IsActive())
	{
		ImDrawList* drawList = ImGui::GetBackgroundDrawList();
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawKeybindsNotice(drawList, screenW, screenH, scale, curTime);
	}

	// 8. CS2 Match Scoreboard (when holding TAB)
	if (g_bMatchScoreboardOpen && !g_bAllTimeScoreboardOpen && !ValorantMapVote_IsActive())
	{
		ImDrawList* drawList = ImGui::GetBackgroundDrawList();
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawCS2MatchScoreboard(drawList, screenW, screenH, scale, curTime);
	}

	// 9. CS 1.6 Classic All-Time Leaderboard (when double-tapped TAB)
	if (g_bAllTimeScoreboardOpen && !ValorantMapVote_IsActive())
	{
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawCS2AllTimeScoreboard(screenW, screenH, scale, curTime);
	}
	else
	{
		s_bAllTimeModalShowMatchTab = false;
	}

	// 10. CS 1.6 Classic Post-EndScreen 3-Map Vote Overlay (drawn directly over the live EndScreen)
	if (ValorantMapVote_IsActive())
	{
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawCS16MapVote(screenW, screenH, curTime);
	}

	// Render GUI settings menu (if open) within the active ImGui frame before ImGui::Render()
	ValorantGUI_Render(time);

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

	ValorantHolo_UpdateTexture(gEngfuncs.GetClientTime());
}
