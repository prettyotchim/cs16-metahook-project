#include <metahook.h>
#include <cvardef.h>
#include <cl_entity.h>
#include <triangleapi.h>
#include "valorant_hud.h"
#include "valorant_render.h"
#include "valorant_gui.h"
#include "valorant_stats.h"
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

static GLuint g_TexBlurScreen = 0;
static const int BLUR_TEX_SIZE = 512;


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
	if (g_TexBlurScreen) { glDeleteTextures(1, &g_TexBlurScreen); g_TexBlurScreen = 0; }

	for (int i = 0; i < g_iWeaponTexCount; i++)
	{
		if (g_WeaponTexCache[i].tex)
		{
			glDeleteTextures(1, &g_WeaponTexCache[i].tex);
			g_WeaponTexCache[i].tex = 0;
		}
	}
	g_iWeaponTexCount = 0;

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

// 5. KILL FEED (TOP RIGHT) - Valorant 1:1 Chevron Design & Steam Avatars
static void DrawKillFeed(ImDrawList* drawList, float screenW, float scale, float curTime)
{
	if (!vh_killfeed || vh_killfeed->value <= 0.0f)
		return;

	float cardH = 34.0f * scale;
	float cardW = 390.0f * scale;
	float slant = 9.0f * scale; // 45° slant on outer edges matching the streak badge
	float chevronW = 8.0f * scale;
	float startX = screenW - cardW - 20.0f;
	float startY = 22.0f;

	int maxNotices = (vh_killfeed_max && vh_killfeed_max->value >= 3.0f) ? (int)vh_killfeed_max->value : 5;
	if (maxNotices > g_HUDState.killNoticeCount)
		maxNotices = g_HUDState.killNoticeCount;

	if (!vh_killfeed_time && gEngfuncs.pfnGetCvarPointer)
		vh_killfeed_time = gEngfuncs.pfnGetCvarPointer("vh_killfeed_time");

	float maxLife = (vh_killfeed_time && vh_killfeed_time->value > 0.5f) ? vh_killfeed_time->value : 5.0f;

	for (int i = 0; i < maxNotices; i++)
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

		// 3. Highlight for LOCAL PLAYER kills (Tapering lime border around left message section)
		if (notice.isKillerLocal)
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

// 6. COMBAT REPORT (Valorant Death Damage Card)
static void DrawCombatReport(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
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

	// Smooth fade-in (0.2s) and fade-out (0.7s)
	float alpha = 1.0f;
	if (age < 0.2f)
		alpha = age / 0.2f;
	else if (age > duration - 0.7f)
		alpha = (duration - age) / 0.7f;

	if (alpha <= 0.01f)
		return;

	int aBg = (int)(alpha * 230);
	int aBorder = (int)(alpha * 210);
	int aText = (int)(alpha * 255);

	float cardW = 460.0f * scale;
	float cardH = 170.0f * scale;
	float cardX = (screenW - cardW) * 0.5f;
	float cardY = screenH * 0.5f + (vh_combatreport_pos_y ? vh_combatreport_pos_y->value : 40.0f) * scale;

	// Opposite 45° chamfers on top-right and bottom-left
	float chamfer = 14.0f * scale;
	ImVec2 cardPoly[6] = {
		ImVec2(cardX, cardY),
		ImVec2(cardX + cardW - chamfer, cardY),
		ImVec2(cardX + cardW, cardY + chamfer),
		ImVec2(cardX + cardW, cardY + cardH),
		ImVec2(cardX + chamfer, cardY + cardH),
		ImVec2(cardX, cardY + cardH - chamfer)
	};
	drawList->AddConvexPolyFilled(cardPoly, 6, IM_COL32(11, 15, 23, aBg));
	drawList->AddPolyline(cardPoly, 6, IM_COL32(255, 70, 85, aBorder), ImDrawFlags_Closed, 1.6f * scale);

	// Top glowing line
	drawList->AddLine(ImVec2(cardX + 20.0f * scale, cardY), ImVec2(cardX + cardW - 30.0f * scale, cardY), IM_COL32(255, 70, 85, (int)(alpha * 255)), 2.0f * scale);

	// HEADER: // COMBAT REPORT // and KILLED BY + ENEMY REMAINING HP
	float hY = cardY + 12.0f * scale;
	drawList->AddText(g_pFontMediumBold, g_pFontMediumBold->FontSize, ImVec2(cardX + 16.0f * scale, hY), IM_COL32(0, 245, 212, aText), "// COMBAT REPORT //");

	// Killer Name & HP Bar
	char killedByStr[64];
	snprintf(killedByStr, sizeof(killedByStr), "KILLED BY: %s", g_HUDState.combatReport.killerName);
	ImFont* fName = g_pFontSmall ? g_pFontSmall : g_pFontMediumBold;
	ImVec2 kbSz = fName->CalcTextSizeA(fName->FontSize, FLT_MAX, 0.0f, killedByStr);

	float rAreaX = cardX + cardW - 16.0f * scale;
	int enemyHp = g_HUDState.combatReport.killerRemainingHp;
	if (enemyHp < 0) enemyHp = 0;

	// Enemy Remaining HP pill & mini-bar
	if (vh_combatreport_show_enemy_hp && vh_combatreport_show_enemy_hp->value > 0.0f)
	{
		char hpStr[32];
		snprintf(hpStr, sizeof(hpStr), "%d HP", enemyHp);
		ImVec2 hpSz = fName->CalcTextSizeA(fName->FontSize, FLT_MAX, 0.0f, hpStr);

		float hpPillW = hpSz.x + 55.0f * scale;
		float hpPillH = 18.0f * scale;
		float hpPillX = rAreaX - hpPillW;
		float hpPillY = hY + 1.0f * scale;

		drawList->AddRectFilled(ImVec2(hpPillX, hpPillY), ImVec2(hpPillX + hpPillW, hpPillY + hpPillH), IM_COL32(20, 28, 42, aBg), 3.0f * scale);
		drawList->AddRect(ImVec2(hpPillX, hpPillY), ImVec2(hpPillX + hpPillW, hpPillY + hpPillH), IM_COL32(255, 255, 255, (int)(alpha * 40)), 3.0f * scale);

		// Mini health bar inside pill
		float barW = 34.0f * scale;
		float barH = 5.0f * scale;
		float barX = hpPillX + 6.0f * scale;
		float barY = hpPillY + (hpPillH - barH) * 0.5f;
		drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH), IM_COL32(10, 14, 20, aBg), 2.0f * scale);
		float hpPct = (float)enemyHp / 100.0f;
		if (hpPct > 1.0f) hpPct = 1.0f;
		if (hpPct > 0.0f)
		{
			drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW * hpPct, barY + barH), IM_COL32(50, 220, 130, aText), 2.0f * scale);
		}
		drawList->AddText(fName, fName->FontSize, ImVec2(barX + barW + 5.0f * scale, hpPillY + 1.0f * scale), IM_COL32(50, 220, 130, aText), hpStr);

		rAreaX = hpPillX - 10.0f * scale;
	}

	drawList->AddText(fName, fName->FontSize, ImVec2(rAreaX - kbSz.x, hY), IM_COL32(255, 100, 120, aText), killedByStr);

	// SPLIT CARDS (LEFT: YOU DEALT, RIGHT: YOU TOOK)
	float bodyY = cardY + 44.0f * scale;
	float subCardW = (cardW - 42.0f * scale) * 0.5f;
	float subCardH = 110.0f * scale;

	// LEFT CARD: YOU DEALT
	float leftCardX = cardX + 16.0f * scale;
	drawList->AddRectFilled(ImVec2(leftCardX, bodyY), ImVec2(leftCardX + subCardW, bodyY + subCardH), IM_COL32(17, 24, 35, aBg), 4.0f * scale);
	drawList->AddRect(ImVec2(leftCardX, bodyY), ImVec2(leftCardX + subCardW, bodyY + subCardH), IM_COL32(0, 245, 212, (int)(alpha * 80)), 4.0f * scale);
	drawList->AddLine(ImVec2(leftCardX, bodyY), ImVec2(leftCardX, bodyY + subCardH), IM_COL32(0, 245, 212, aText), 3.0f * scale);

	// Card 1 Header: YOU DEALT + HITS
	drawList->AddText(g_pFontSmall, g_pFontSmall->FontSize, ImVec2(leftCardX + 10.0f * scale, bodyY + 8.0f * scale), IM_COL32(0, 245, 212, aText), "YOU DEALT");
	char dealtHitsStr[32];
	snprintf(dealtHitsStr, sizeof(dealtHitsStr), "%d HITS", g_HUDState.combatReport.hitsDealt);
	ImVec2 dhSz = g_pFontSmall->CalcTextSizeA(g_pFontSmall->FontSize, FLT_MAX, 0.0f, dealtHitsStr);
	drawList->AddText(g_pFontSmall, g_pFontSmall->FontSize, ImVec2(leftCardX + subCardW - dhSz.x - 10.0f * scale, bodyY + 8.0f * scale), IM_COL32(0, 245, 212, aText), dealtHitsStr);

	// Large Damage Number
	char dealtDmgStr[32];
	snprintf(dealtDmgStr, sizeof(dealtDmgStr), "%d", g_HUDState.combatReport.dmgDealt);
	ImFont* fHuge = g_pFontHugeBold ? g_pFontHugeBold : g_pFontMediumBold;
	drawList->AddText(fHuge, fHuge->FontSize, ImVec2(leftCardX + 10.0f * scale, bodyY + 28.0f * scale), IM_COL32(255, 255, 255, aText), dealtDmgStr);
	ImVec2 dDmgSz = fHuge->CalcTextSizeA(fHuge->FontSize, FLT_MAX, 0.0f, dealtDmgStr);
	drawList->AddText(g_pFontTiny, g_pFontTiny->FontSize, ImVec2(leftCardX + 14.0f * scale + dDmgSz.x, bodyY + 48.0f * scale), IM_COL32(0, 245, 212, aText), "DMG");

	// 4-Segmented Bar for Damage Dealt
	float segAreaX = leftCardX + 10.0f * scale;
	float segAreaY = bodyY + 82.0f * scale;
	float segTotalW = subCardW - 20.0f * scale;
	float segH = 7.0f * scale;
	int numSegs = 4;
	float segGap = 3.0f * scale;
	float oneSegW = (segTotalW - segGap * (numSegs - 1)) / (float)numSegs;

	float dealtFrac = (float)g_HUDState.combatReport.dmgDealt / 100.0f;
	if (dealtFrac > 1.0f) dealtFrac = 1.0f;
	for (int s = 0; s < numSegs; s++)
	{
		float sx = segAreaX + s * (oneSegW + segGap);
		float segFracStart = (float)s / (float)numSegs;
		ImU32 sCol = (dealtFrac > segFracStart) ? IM_COL32(0, 245, 212, aText) : IM_COL32(35, 45, 60, aBg);
		drawList->AddRectFilled(ImVec2(sx, segAreaY), ImVec2(sx + oneSegW, segAreaY + segH), sCol, 1.5f * scale);
	}

	// RIGHT CARD: YOU TOOK (FATAL)
	float rightCardX = cardX + cardW - subCardW - 16.0f * scale;
	drawList->AddRectFilled(ImVec2(rightCardX, bodyY), ImVec2(rightCardX + subCardW, bodyY + subCardH), IM_COL32(26, 20, 28, aBg), 4.0f * scale);
	drawList->AddRect(ImVec2(rightCardX, bodyY), ImVec2(rightCardX + subCardW, bodyY + subCardH), IM_COL32(255, 70, 85, (int)(alpha * 80)), 4.0f * scale);
	drawList->AddLine(ImVec2(rightCardX + subCardW, bodyY), ImVec2(rightCardX + subCardW, bodyY + subCardH), IM_COL32(255, 70, 85, aText), 3.0f * scale);

	// Card 2 Header: YOU TOOK + HITS
	drawList->AddText(g_pFontSmall, g_pFontSmall->FontSize, ImVec2(rightCardX + 10.0f * scale, bodyY + 8.0f * scale), IM_COL32(255, 70, 85, aText), "YOU TOOK");
	char takenHitsStr[32];
	snprintf(takenHitsStr, sizeof(takenHitsStr), "%d HITS", g_HUDState.combatReport.hitsTaken);
	ImVec2 thSz = g_pFontSmall->CalcTextSizeA(g_pFontSmall->FontSize, FLT_MAX, 0.0f, takenHitsStr);
	drawList->AddText(g_pFontSmall, g_pFontSmall->FontSize, ImVec2(rightCardX + subCardW - thSz.x - 10.0f * scale, bodyY + 8.0f * scale), IM_COL32(255, 70, 85, aText), takenHitsStr);

	// Large Damage Taken Number
	char takenDmgStr[32];
	snprintf(takenDmgStr, sizeof(takenDmgStr), "%d", g_HUDState.combatReport.dmgTaken);
	drawList->AddText(fHuge, fHuge->FontSize, ImVec2(rightCardX + 10.0f * scale, bodyY + 28.0f * scale), IM_COL32(255, 80, 95, aText), takenDmgStr);
	ImVec2 tDmgSz = fHuge->CalcTextSizeA(fHuge->FontSize, FLT_MAX, 0.0f, takenDmgStr);
	drawList->AddText(g_pFontTiny, g_pFontTiny->FontSize, ImVec2(rightCardX + 14.0f * scale + tDmgSz.x, bodyY + 48.0f * scale), IM_COL32(255, 70, 85, aText), "FATAL");

	// 4-Segmented Bar for Damage Taken
	float rSegAreaX = rightCardX + 10.0f * scale;
	float takenFrac = (float)g_HUDState.combatReport.dmgTaken / 100.0f;
	if (takenFrac > 1.0f) takenFrac = 1.0f;
	for (int s = 0; s < numSegs; s++)
	{
		float sx = rSegAreaX + s * (oneSegW + segGap);
		float segFracStart = (float)s / (float)numSegs;
		ImU32 sCol = (takenFrac > segFracStart) ? IM_COL32(255, 70, 85, aText) : IM_COL32(35, 45, 60, aBg);
		drawList->AddRectFilled(ImVec2(sx, segAreaY), ImVec2(sx + oneSegW, segAreaY + segH), sCol, 1.5f * scale);
	}

	// Weapon Used & Headshot badge at bottom of right card
	int origW = 48, origH = 16;
	GLuint wpnTex = GetWeaponTexture(g_HUDState.combatReport.killerWeapon, &origW, &origH);
	float kwH = 14.0f * scale;
	float kwW = kwH * ((float)origW / (float)(origH > 0 ? origH : 16));
	if (kwW > 50.0f * scale) kwW = 50.0f * scale;
	float kwX = rightCardX + 10.0f * scale;
	float kwY = bodyY + 93.0f * scale;

	if (wpnTex)
	{
		drawList->AddImage((ImTextureID)(intptr_t)wpnTex, ImVec2(kwX, kwY), ImVec2(kwX + kwW, kwY + kwH), ImVec2(0,0), ImVec2(1,1), IM_COL32(255, 255, 255, aText));
		kwX += kwW + 6.0f * scale;
	}
	else
	{
		drawList->AddText(g_pFontTiny, g_pFontTiny->FontSize, ImVec2(kwX, kwY), IM_COL32(220, 220, 220, aText), g_HUDState.combatReport.killerWeapon);
		kwX += 50.0f * scale;
	}

	if (g_HUDState.combatReport.isHeadshot)
	{
		if (g_TexHeadshotVal)
		{
			drawList->AddImage((ImTextureID)(intptr_t)g_TexHeadshotVal, ImVec2(kwX, kwY - 1.0f * scale), ImVec2(kwX + kwH + 2.0f * scale, kwY + kwH + 1.0f * scale), ImVec2(0,0), ImVec2(1,1), IM_COL32(255, 70, 85, aText));
		}
		else
		{
			drawList->AddText(g_pFontTiny, g_pFontTiny->FontSize, ImVec2(kwX, kwY), IM_COL32(255, 70, 85, aText), "HEADSHOT");
		}
	}
}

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

static void UpdateScreenBlurTexture(float screenW, float screenH)
{
	if (!g_TexBlurScreen)
	{
		glGenTextures(1, &g_TexBlurScreen);
		glBindTexture(GL_TEXTURE_2D, g_TexBlurScreen);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, BLUR_TEX_SIZE, BLUR_TEX_SIZE, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); // GL_CLAMP_TO_EDGE
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	if (g_TexBlurScreen && screenW > 0 && screenH > 0)
	{
		glBindTexture(GL_TEXTURE_2D, g_TexBlurScreen);
		int copyW = (int)screenW;
		int copyH = (int)screenH;
		if (copyW > BLUR_TEX_SIZE) copyW = BLUR_TEX_SIZE;
		if (copyH > BLUR_TEX_SIZE) copyH = BLUR_TEX_SIZE;
		glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, copyW, copyH);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
}

static void DrawFrostedGlassBackdrop(ImDrawList* drawList, float screenW, float screenH, float scale)
{
	UpdateScreenBlurTexture(screenW, screenH);

	// 1. Multi-pass blurred screen texture (produces a smooth hardware-accelerated frosted blur)
	if (g_TexBlurScreen)
	{
		float bOff = 3.5f * scale;
		ImVec2 offsets[4] = {
			ImVec2(-bOff, -bOff),
			ImVec2( bOff, -bOff),
			ImVec2(-bOff,  bOff),
			ImVec2( bOff,  bOff)
		};
		for (int i = 0; i < 4; i++)
		{
			drawList->AddImage(
				(ImTextureID)(intptr_t)g_TexBlurScreen,
				ImVec2(offsets[i].x, offsets[i].y),
				ImVec2(screenW + offsets[i].x, screenH + offsets[i].y),
				ImVec2(0, 1), ImVec2(1, 0),
				IM_COL32(150, 165, 190, 75)
			);
		}
	}

	// 2. Deep frosted dark tint wash (CS2 style)
	drawList->AddRectFilled(ImVec2(0, 0), ImVec2(screenW, screenH), IM_COL32(10, 14, 22, 190));

	// 3. Subtle edge vignette
	drawList->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(screenW, 140.0f * scale),
		IM_COL32(0, 0, 0, 140), IM_COL32(0, 0, 0, 140),
		IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0));
	drawList->AddRectFilledMultiColor(ImVec2(0, screenH - 140.0f * scale), ImVec2(screenW, screenH),
		IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0),
		IM_COL32(0, 0, 0, 140), IM_COL32(0, 0, 0, 140));
}

void DrawCS2MatchScoreboard(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	ValorantStats_UpdatePings();
	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	int localIndex = pLocal ? pLocal->index : 0;

	std::vector<CS2MatchPlayer> players;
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
		p.isLocal = (i == localIndex) || (info.thisplayer != 0);
		p.isAlive = g_HUDState.players[i].alive;
		p.isBot = ValorantHUD_IsPlayerBot(i);

		const MatchPlayerStats& ms = ValorantStats_GetMatchStats(i);
		p.kills = g_HUDState.players[i].frags;
		p.deaths = g_HUDState.players[i].deaths;
		p.headshots = ms.headshots;
		p.knifeKills = ms.knifeKills;

		p.kd = (p.deaths == 0) ? (float)p.kills : ((float)p.kills / (float)p.deaths);
		p.hsPct = (p.kills == 0) ? 0 : (p.headshots * 100 / p.kills);
		if (p.hsPct > 100) p.hsPct = 100;
		p.knifePct = (p.kills == 0) ? 0 : (p.knifeKills * 100 / p.kills);
		if (p.knifePct > 100) p.knifePct = 100;

		players.push_back(p);
	}

	// Sort by Kills descending, then K/D descending
	std::sort(players.begin(), players.end(), [](const CS2MatchPlayer& a, const CS2MatchPlayer& b) {
		if (a.kills != b.kills)
			return a.kills > b.kills;
		return a.kd > b.kd;
	});

	// 1. Frosted Glass Backdrop
	DrawFrostedGlassBackdrop(drawList, screenW, screenH, scale);

	// 2. Scoreboard card sizing & positioning
	float tableW = 980.0f * scale;
	if (tableW > screenW - 40.0f * scale) tableW = screenW - 40.0f * scale;
	float tableX = (screenW - tableW) * 0.5f;

	float headerH = 50.0f * scale;
	float colHeaderH = 30.0f * scale;
	float footerH = 32.0f * scale;

	int pCount = (int)players.size();
	float rowH = 34.0f * scale;
	float rowGap = 4.0f * scale;
	if (pCount > 14)
	{
		float maxRowsH = screenH * 0.72f - headerH - colHeaderH - footerH;
		rowH = maxRowsH / (float)pCount - 2.0f * scale;
		if (rowH > 34.0f * scale) rowH = 34.0f * scale;
		if (rowH < 22.0f * scale) rowH = 22.0f * scale;
		rowGap = 2.0f * scale;
	}

	float rowsTotalH = (float)pCount * (rowH + rowGap);
	if (pCount == 0) rowsTotalH = 40.0f * scale;
	float tableH = headerH + colHeaderH + rowsTotalH + footerH + 10.0f * scale;
	float tableY = (screenH - tableH) * 0.45f;
	if (tableY < 15.0f * scale) tableY = 15.0f * scale;

	// 3. Drop shadow & frosted card background
	drawList->AddRectFilled(ImVec2(tableX - 6.0f * scale, tableY - 6.0f * scale),
		ImVec2(tableX + tableW + 6.0f * scale, tableY + tableH + 6.0f * scale),
		IM_COL32(0, 0, 0, 130), 12.0f * scale);

	drawList->AddRectFilled(ImVec2(tableX, tableY), ImVec2(tableX + tableW, tableY + tableH),
		IM_COL32(14, 18, 26, 246), 10.0f * scale);

	drawList->AddRect(ImVec2(tableX, tableY), ImVec2(tableX + tableW, tableY + tableH),
		IM_COL32(255, 255, 255, 30), 10.0f * scale, 0, 1.0f);

	// 4. Header banner
	drawList->AddRectFilled(ImVec2(tableX, tableY), ImVec2(tableX + tableW, tableY + headerH),
		IM_COL32(20, 26, 38, 255), 10.0f * scale, ImDrawFlags_RoundCornersTop);
	drawList->AddLine(ImVec2(tableX, tableY + headerH), ImVec2(tableX + tableW, tableY + headerH),
		IM_COL32(255, 255, 255, 25), 1.0f);

	ImFont* fTitle = g_pFontCS2Title ? g_pFontCS2Title : g_pFontMediumBold;
	ImFont* fSub = g_pFontCS2Sub ? g_pFontCS2Sub : g_pFontSmall;
	ImFont* fHeader = g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny;
	ImFont* fRow = g_pFontCS2Row ? g_pFontCS2Row : g_pFontSmall;
	ImFont* fDigits = g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontMediumBold;

	if (fTitle)
	{
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(tableX + 22.0f * scale, tableY + 13.0f * scale),
			IM_COL32(245, 248, 255, 255), "DEATHMATCH  //  FFA");
	}

	char szCount[64];
	snprintf(szCount, sizeof(szCount), "%d ИГРОКОВ В МАТЧЕ", pCount);
	if (fSub)
	{
		ImVec2 cntSz = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, szCount);
		drawList->AddText(fSub, fSub->FontSize, ImVec2(tableX + tableW - cntSz.x - 22.0f * scale, tableY + 17.0f * scale),
			IM_COL32(160, 175, 200, 220), szCount);
	}

	// 5. Column Headers
	float colPingX = tableX + 18.0f * scale;
	float colPlayerX = tableX + 85.0f * scale;
	float colRightAreaW = 440.0f * scale;
	float colRightStartX = tableX + tableW - colRightAreaW;
	float colKW = 60.0f * scale;
	float colDW = 60.0f * scale;
	float colKDW = 75.0f * scale;
	float colHSW = 85.0f * scale;
	float colKnifeW = 95.0f * scale;

	float colKX = colRightStartX;
	float colDX = colKX + colKW;
	float colKDX = colDX + colDW;
	float colHSX = colKDX + colKDW;
	float colKnifeX = colHSX + colHSW;

	float colHeaderY = tableY + headerH + 6.0f * scale;
	ImU32 colHeaderCol = IM_COL32(165, 175, 195, 210);

	if (fHeader)
	{
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colPingX, colHeaderY), colHeaderCol, "PING");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colPlayerX, colHeaderY), colHeaderCol, "PLAYER");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colKX + 10.0f * scale, colHeaderY), colHeaderCol, "K");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colDX + 10.0f * scale, colHeaderY), colHeaderCol, "D");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colKDX + 10.0f * scale, colHeaderY), colHeaderCol, "K/D");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colHSX + 10.0f * scale, colHeaderY), colHeaderCol, "HS%");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colKnifeX + 10.0f * scale, colHeaderY), colHeaderCol, "KNIFE%");
	}

	// 6. Player Rows
	float curRowY = tableY + headerH + colHeaderH + 2.0f * scale;
	for (size_t idx = 0; idx < players.size(); idx++)
	{
		const CS2MatchPlayer& p = players[idx];
		ImVec2 rowMin(tableX + 8.0f * scale, curRowY);
		ImVec2 rowMax(tableX + tableW - 8.0f * scale, curRowY + rowH);

		if (p.isLocal)
		{
			// CS2 Gold/Amber highlight (mouz innersh1ne style from screenshot)
			drawList->AddRectFilledMultiColor(rowMin, rowMax,
				IM_COL32(195, 150, 40, 200), IM_COL32(115, 88, 22, 160),
				IM_COL32(115, 88, 22, 160), IM_COL32(195, 150, 40, 200));
			drawList->AddRect(rowMin, rowMax, IM_COL32(255, 215, 90, 230), 5.0f * scale, 0, 1.5f * scale);
		}
		else
		{
			ImU32 rowBg = (idx % 2 == 0) ? IM_COL32(22, 28, 40, 160) : IM_COL32(17, 21, 30, 160);
			drawList->AddRectFilled(rowMin, rowMax, rowBg, 5.0f * scale);
		}

		// Ping
		char szPing[16];
		snprintf(szPing, sizeof(szPing), "%d", (p.ping > 0) ? p.ping : 5);
		ImU32 colPing = (p.ping < 50) ? IM_COL32(80, 230, 130, 230) : ((p.ping < 100) ? IM_COL32(240, 200, 70, 230) : IM_COL32(240, 80, 80, 230));

		float barBaseX = colPingX;
		float barBaseY = curRowY + rowH * 0.5f + 4.0f * scale;
		drawList->AddRectFilled(ImVec2(barBaseX, barBaseY - 4.0f * scale), ImVec2(barBaseX + 2.5f * scale, barBaseY), colPing);
		drawList->AddRectFilled(ImVec2(barBaseX + 4.0f * scale, barBaseY - 7.0f * scale), ImVec2(barBaseX + 6.5f * scale, barBaseY), colPing);
		drawList->AddRectFilled(ImVec2(barBaseX + 8.0f * scale, barBaseY - 10.0f * scale), ImVec2(barBaseX + 10.5f * scale, barBaseY), colPing);

		float pingY = curRowY + (rowH - (fHeader ? fHeader->FontSize : 12.0f)) * 0.5f;
		if (fHeader)
		{
			drawList->AddText(fHeader, fHeader->FontSize, ImVec2(colPingX + 16.0f * scale, pingY), colPing, szPing);
		}

		// Avatar & Nickname: NO ICON for bots/non-steam (per user instruction)
		float nameStartX = colPlayerX;
		bool isBotDetected = false;
		GLuint avTex = ValorantHUD_GetPlayerAvatar(p.index, &isBotDetected);
		if (avTex != 0 && !isBotDetected && !p.isBot)
		{
			float avH = rowH - 6.0f * scale;
			if (avH > 26.0f * scale) avH = 26.0f * scale;
			float avY = curRowY + (rowH - avH) * 0.5f;
			drawList->AddImageRounded((ImTextureID)(intptr_t)avTex,
				ImVec2(colPlayerX, avY), ImVec2(colPlayerX + avH, avY + avH),
				ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), 4.0f * scale);
			drawList->AddRect(ImVec2(colPlayerX, avY), ImVec2(colPlayerX + avH, avY + avH),
				IM_COL32(255, 255, 255, 70), 4.0f * scale);
			nameStartX = colPlayerX + avH + 8.0f * scale;
		}

		ImU32 colName = p.isLocal ? IM_COL32(255, 245, 175, 255) : (p.isAlive ? IM_COL32(240, 244, 250, 240) : IM_COL32(150, 155, 170, 180));
		float textY = curRowY + (rowH - (fRow ? fRow->FontSize : 14.0f)) * 0.5f;
		if (fRow)
		{
			drawList->AddText(fRow, fRow->FontSize, ImVec2(nameStartX, textY), colName, p.name);
		}

		// Stats
		char szK[16], szD[16], szKD[16], szHS[16], szKnife[16];
		snprintf(szK, sizeof(szK), "%d", p.kills);
		snprintf(szD, sizeof(szD), "%d", p.deaths);
		snprintf(szKD, sizeof(szKD), "%.2f", p.kd);
		snprintf(szHS, sizeof(szHS), "%d%%", p.hsPct);
		snprintf(szKnife, sizeof(szKnife), "%d%%", p.knifePct);

		ImU32 colStat = p.isLocal ? IM_COL32(255, 245, 175, 255) : IM_COL32(230, 235, 245, 230);
		ImU32 colKD = (p.kd >= 1.0f) ? (p.isLocal ? IM_COL32(255, 245, 175, 255) : IM_COL32(80, 230, 130, 240)) : IM_COL32(180, 185, 200, 200);

		if (fDigits)
		{
			drawList->AddText(fDigits, fDigits->FontSize, ImVec2(colKX + 10.0f * scale, textY), colStat, szK);
			drawList->AddText(fDigits, fDigits->FontSize, ImVec2(colDX + 10.0f * scale, textY), IM_COL32(180, 185, 200, 200), szD);
			drawList->AddText(fDigits, fDigits->FontSize, ImVec2(colKDX + 10.0f * scale, textY), colKD, szKD);
			drawList->AddText(fDigits, fDigits->FontSize, ImVec2(colHSX + 10.0f * scale, textY), IM_COL32(0, 240, 215, 240), szHS);
			drawList->AddText(fDigits, fDigits->FontSize, ImVec2(colKnifeX + 10.0f * scale, textY), IM_COL32(255, 180, 80, 240), szKnife);
		}

		curRowY += rowH + rowGap;
	}

	// 7. Footer Hint
	float footerY = tableY + tableH - footerH;
	drawList->AddLine(ImVec2(tableX + 10.0f * scale, footerY), ImVec2(tableX + tableW - 10.0f * scale, footerY),
		IM_COL32(255, 255, 255, 20), 1.0f);

	const char* szHint = "[ ДВОЙНОЙ КЛИК TAB: ТАБЛИЦА ЛИДЕРОВ ЗА ВСЕ ВРЕМЯ ]";
	if (fSub)
	{
		ImVec2 hintSz = fSub->CalcTextSizeA(fSub->FontSize, FLT_MAX, 0.0f, szHint);
		float hintX = tableX + (tableW - hintSz.x) * 0.5f;
		float hintY = footerY + (footerH - hintSz.y) * 0.5f;
		drawList->AddText(fSub, fSub->FontSize, ImVec2(hintX, hintY), IM_COL32(0, 245, 212, 220), szHint);
	}
}

void DrawCS2AllTimeScoreboard(float screenW, float screenH, float scale, float curTime)
{
	ImDrawList* drawList = ImGui::GetBackgroundDrawList();

	// 1. Frosted Glass Backdrop
	DrawFrostedGlassBackdrop(drawList, screenW, screenH, scale);

	// Update mouse position for smooth interactive cursor
	HWND hWnd = ValorantGUI_GetGameWindow();
	if (hWnd)
	{
		POINT pt;
		if (GetCursorPos(&pt) && ScreenToClient(hWnd, &pt))
		{
			ImGui::GetIO().AddMousePosEvent((float)pt.x, (float)pt.y);
		}
	}

	ImVec2 mousePos = ImGui::GetIO().MousePos;
	bool mouseClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);

	// 2. Custom CS2 Modal Card
	float cardW = 1040.0f * scale;
	float cardH = 680.0f * scale;
	if (cardW > screenW - 24.0f * scale) cardW = screenW - 24.0f * scale;
	if (cardH > screenH - 24.0f * scale) cardH = screenH - 24.0f * scale;

	float cardX = (screenW - cardW) * 0.5f;
	float cardY = (screenH - cardH) * 0.5f;

	ImFont* fTitle = g_pFontCS2Title ? g_pFontCS2Title : g_pFontMediumBold;
	ImFont* fSub = g_pFontCS2Sub ? g_pFontCS2Sub : g_pFontSmall;
	ImFont* fHeader = g_pFontCS2Header ? g_pFontCS2Header : g_pFontTiny;
	ImFont* fRow = g_pFontCS2Row ? g_pFontCS2Row : g_pFontSmall;
	ImFont* fDigits = g_pFontCS2Digits ? g_pFontCS2Digits : g_pFontMediumBold;

	// Drop shadow
	drawList->AddRectFilled(ImVec2(cardX - 8.0f * scale, cardY - 8.0f * scale),
		ImVec2(cardX + cardW + 8.0f * scale, cardY + cardH + 8.0f * scale),
		IM_COL32(0, 0, 0, 160), 14.0f * scale);

	// Card background (Dark Frosted Glass)
	drawList->AddRectFilled(ImVec2(cardX, cardY), ImVec2(cardX + cardW, cardY + cardH),
		IM_COL32(14, 18, 26, 248), 12.0f * scale);

	// Outer border (Cyan glow)
	drawList->AddRect(ImVec2(cardX, cardY), ImVec2(cardX + cardW, cardY + cardH),
		IM_COL32(0, 245, 212, 100), 12.0f * scale, 0, 1.5f * scale);

	// 3. Header Banner
	float headerH = 64.0f * scale;
	drawList->AddRectFilled(ImVec2(cardX, cardY), ImVec2(cardX + cardW, cardY + headerH),
		IM_COL32(20, 26, 38, 255), 12.0f * scale, ImDrawFlags_RoundCornersTop);
	drawList->AddLine(ImVec2(cardX, cardY + headerH), ImVec2(cardX + cardW, cardY + headerH),
		IM_COL32(0, 245, 212, 70), 1.0f);

	if (fTitle)
	{
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(cardX + 22.0f * scale, cardY + 12.0f * scale),
			IM_COL32(0, 245, 212, 255), "[ ТАБЛИЦА ЛИДЕРОВ ]");

		ImVec2 tSz = fTitle->CalcTextSizeA(fTitle->FontSize, FLT_MAX, 0.0f, "[ ТАБЛИЦА ЛИДЕРОВ ]");
		drawList->AddText(fTitle, fTitle->FontSize, ImVec2(cardX + 22.0f * scale + tSz.x + 10.0f * scale, cardY + 12.0f * scale),
			IM_COL32(245, 248, 255, 255), "ОБЩАЯ СТАТИСТИКА ЗА ВСЕ ВРЕМЯ");
	}

	const std::vector<AllTimePlayerEntry>& allPlayers = ValorantStats_GetAllTimePlayers();
	char szSub[128];
	snprintf(szSub, sizeof(szSub), "Учитываются только реальные игроки  •  Боты исключены  •  Всего в базе: %zu", allPlayers.size());
	if (fSub)
	{
		drawList->AddText(fSub, fSub->FontSize, ImVec2(cardX + 24.0f * scale, cardY + 39.0f * scale),
			IM_COL32(160, 175, 200, 220), szSub);
	}

	// Close [X] Button in Top-Right
	float closeBtnSize = 28.0f * scale;
	ImVec2 closeMin(cardX + cardW - closeBtnSize - 18.0f * scale, cardY + 18.0f * scale);
	ImVec2 closeMax(closeMin.x + closeBtnSize, closeMin.y + closeBtnSize);
	bool closeHovered = (mousePos.x >= closeMin.x && mousePos.x <= closeMax.x && mousePos.y >= closeMin.y && mousePos.y <= closeMax.y);

	drawList->AddRectFilled(closeMin, closeMax, closeHovered ? IM_COL32(230, 60, 80, 220) : IM_COL32(40, 48, 65, 200), 6.0f * scale);
	drawList->AddRect(closeMin, closeMax, closeHovered ? IM_COL32(255, 100, 120, 255) : IM_COL32(80, 95, 125, 200), 6.0f * scale);
	if (fHeader)
	{
		ImVec2 xSz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, "X");
		drawList->AddText(fHeader, fHeader->FontSize,
			ImVec2(closeMin.x + (closeBtnSize - xSz.x) * 0.5f, closeMin.y + (closeBtnSize - xSz.y) * 0.5f),
			IM_COL32(255, 255, 255, 255), "X");
	}
	if (closeHovered && mouseClicked)
	{
		ValorantHUD_CloseAllTimeScoreboard();
		return;
	}

	// 4. Column Header Capsule
	float colCapY = cardY + headerH + 8.0f * scale;
	float colCapH = 28.0f * scale;
	drawList->AddRectFilled(ImVec2(cardX + 14.0f * scale, colCapY), ImVec2(cardX + cardW - 14.0f * scale, colCapY + colCapH),
		IM_COL32(24, 30, 44, 200), 6.0f * scale);

	float cRankX = cardX + 28.0f * scale;
	float cPlayerX = cardX + 115.0f * scale;
	float cRightStartX = cardX + cardW - 470.0f * scale;

	float cKW = 65.0f * scale;
	float cDW = 65.0f * scale;
	float cKDW = 80.0f * scale;
	float cHSW = 95.0f * scale;
	float cKnifeW = 105.0f * scale;

	float cKX = cRightStartX;
	float cDX = cKX + cKW;
	float cKDX = cDX + cDW;
	float cHSX = cKDX + cKDW;
	float cKnifeX = cHSX + cHSW;

	float headerTextY = colCapY + (colCapH - (fHeader ? fHeader->FontSize : 12.0f)) * 0.5f;
	ImU32 colHeaderCol = IM_COL32(165, 175, 195, 220);

	if (fHeader)
	{
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cRankX, headerTextY), colHeaderCol, "РАНГ");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cPlayerX, headerTextY), colHeaderCol, "ИГРОК");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cKX + 10.0f * scale, headerTextY), colHeaderCol, "УБИЙСТВА");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cDX + 10.0f * scale, headerTextY), colHeaderCol, "СМЕРТИ");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cKDX + 10.0f * scale, headerTextY), colHeaderCol, "K / D");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cHSX + 10.0f * scale, headerTextY), colHeaderCol, "HS %");
		drawList->AddText(fHeader, fHeader->FontSize, ImVec2(cKnifeX + 10.0f * scale, headerTextY), colHeaderCol, "KNIFE %");
	}

	// 5. Scrollable Player Rows (via borderless transparent ImGui Child)
	float listY = colCapY + colCapH + 6.0f * scale;
	float footerH = 46.0f * scale;
	float listH = cardH - (listY - cardY) - footerH;

	ImGui::SetCursorScreenPos(ImVec2(cardX + 14.0f * scale, listY));

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
	hud_player_info_t localInfo;
	memset(&localInfo, 0, sizeof(localInfo));
	if (pLocal)
		gEngfuncs.pfnGetPlayerInfo(pLocal->index, &localInfo);

	if (ImGui::BeginChild("CS2AllTimeRows", ImVec2(cardW - 28.0f * scale, listH), false, ImGuiWindowFlags_AlwaysVerticalScrollbar))
	{
		ImDrawList* childDraw = ImGui::GetWindowDrawList();
		float rowH = 36.0f * scale;
		float rowGap = 4.0f * scale;
		float curRowY = ImGui::GetCursorScreenPos().y;
		float childW = ImGui::GetWindowWidth() - 16.0f * scale;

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

			float kd = (entry.deaths == 0) ? (float)entry.kills : ((float)entry.kills / (float)entry.deaths);
			int hsPct = (entry.kills == 0) ? 0 : (entry.headshots * 100 / entry.kills);
			if (hsPct > 100) hsPct = 100;
			int knifePct = (entry.kills == 0) ? 0 : (entry.knifeKills * 100 / entry.kills);
			if (knifePct > 100) knifePct = 100;

			ImVec2 rMin(cardX + 14.0f * scale, curRowY);
			ImVec2 rMax(cardX + 14.0f * scale + childW, curRowY + rowH);

			if (isLocal)
			{
				// CS2 Amber Gold gradient pill for local player
				childDraw->AddRectFilledMultiColor(rMin, rMax,
					IM_COL32(195, 150, 40, 200), IM_COL32(115, 88, 22, 160),
					IM_COL32(115, 88, 22, 160), IM_COL32(195, 150, 40, 200));
				childDraw->AddRect(rMin, rMax, IM_COL32(255, 215, 90, 230), 6.0f * scale, 0, 1.5f * scale);
			}
			else if (i == 0)
			{
				// Rank 1 Gold Glow
				childDraw->AddRectFilled(rMin, rMax, IM_COL32(50, 42, 20, 180), 6.0f * scale);
				childDraw->AddRect(rMin, rMax, IM_COL32(245, 197, 66, 160), 6.0f * scale, 0, 1.0f);
			}
			else if (i == 1)
			{
				// Rank 2 Silver Glow
				childDraw->AddRectFilled(rMin, rMax, IM_COL32(36, 42, 54, 180), 6.0f * scale);
				childDraw->AddRect(rMin, rMax, IM_COL32(212, 223, 238, 140), 6.0f * scale, 0, 1.0f);
			}
			else if (i == 2)
			{
				// Rank 3 Bronze Glow
				childDraw->AddRectFilled(rMin, rMax, IM_COL32(45, 34, 25, 180), 6.0f * scale);
				childDraw->AddRect(rMin, rMax, IM_COL32(205, 127, 50, 140), 6.0f * scale, 0, 1.0f);
			}
			else
			{
				ImU32 rBg = (i % 2 == 0) ? IM_COL32(22, 28, 40, 160) : IM_COL32(17, 21, 30, 160);
				childDraw->AddRectFilled(rMin, rMax, rBg, 6.0f * scale);
			}

			float rowTextY = curRowY + (rowH - (fRow ? fRow->FontSize : 15.0f)) * 0.5f;

			// Rank Badge
			char szRank[32];
			ImU32 colRank = IM_COL32(160, 175, 200, 220);
			if (i == 0) { snprintf(szRank, sizeof(szRank), "#1 [TOP]"); colRank = IM_COL32(245, 197, 66, 255); }
			else if (i == 1) { snprintf(szRank, sizeof(szRank), "#2 [TOP]"); colRank = IM_COL32(212, 223, 238, 255); }
			else if (i == 2) { snprintf(szRank, sizeof(szRank), "#3 [TOP]"); colRank = IM_COL32(205, 127, 50, 255); }
			else { snprintf(szRank, sizeof(szRank), "#%zu", i + 1); }

			if (fRow)
			{
				childDraw->AddText(fRow, fRow->FontSize, ImVec2(cRankX, rowTextY), colRank, szRank);
			}

			// Avatar & Nickname: NO ICON for non-steam / bots
			float nameX = cPlayerX;
			if (entry.steamId != 0)
			{
				GLuint avTex = ValorantHUD_GetAvatarBySteamID(entry.steamId);
				if (avTex != 0)
				{
					float avH = rowH - 8.0f * scale;
					float avY = curRowY + 4.0f * scale;
					childDraw->AddImageRounded((ImTextureID)(intptr_t)avTex,
						ImVec2(nameX, avY), ImVec2(nameX + avH, avY + avH),
						ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), 4.0f * scale);
					childDraw->AddRect(ImVec2(nameX, avY), ImVec2(nameX + avH, avY + avH),
						IM_COL32(255, 255, 255, 60), 4.0f * scale);
					nameX += avH + 8.0f * scale;
				}
			}

			char dispName[64];
			if (isLocal)
				snprintf(dispName, sizeof(dispName), "> %s < (ВЫ)", entry.name);
			else
				snprintf(dispName, sizeof(dispName), "%s", entry.name);

			ImU32 colName = isLocal ? IM_COL32(255, 245, 175, 255) : IM_COL32(240, 244, 250, 240);
			if (fRow)
			{
				childDraw->AddText(fRow, fRow->FontSize, ImVec2(nameX, rowTextY), colName, dispName);
			}

			// Digits
			char szK[16], szD[16], szKD[16], szHS[16], szKnife[16];
			snprintf(szK, sizeof(szK), "%d", entry.kills);
			snprintf(szD, sizeof(szD), "%d", entry.deaths);
			snprintf(szKD, sizeof(szKD), "%.2f", kd);
			snprintf(szHS, sizeof(szHS), "%d%%", hsPct);
			snprintf(szKnife, sizeof(szKnife), "%d%%", knifePct);

			ImU32 colKD = (kd >= 1.0f) ? (isLocal ? IM_COL32(255, 245, 175, 255) : IM_COL32(80, 230, 130, 240)) : IM_COL32(180, 185, 200, 200);

			if (fDigits)
			{
				childDraw->AddText(fDigits, fDigits->FontSize, ImVec2(cKX + 10.0f * scale, rowTextY), isLocal ? IM_COL32(255, 245, 175, 255) : IM_COL32(235, 238, 245, 240), szK);
				childDraw->AddText(fDigits, fDigits->FontSize, ImVec2(cDX + 10.0f * scale, rowTextY), IM_COL32(180, 185, 200, 200), szD);
				childDraw->AddText(fDigits, fDigits->FontSize, ImVec2(cKDX + 10.0f * scale, rowTextY), colKD, szKD);
				childDraw->AddText(fDigits, fDigits->FontSize, ImVec2(cHSX + 10.0f * scale, rowTextY), IM_COL32(0, 240, 215, 240), szHS);
				childDraw->AddText(fDigits, fDigits->FontSize, ImVec2(cKnifeX + 10.0f * scale, rowTextY), IM_COL32(255, 180, 80, 240), szKnife);
			}

			curRowY += rowH + rowGap;
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + rowH + rowGap);
		}

		if (allPlayers.empty())
		{
			if (fRow)
			{
				childDraw->AddText(fRow, fRow->FontSize, ImVec2(cardX + 30.0f * scale, curRowY + 20.0f * scale),
					IM_COL32(160, 175, 200, 220), "Статистика пуста. Делайте фраги на сервере, чтобы попасть в таблицу лидеров!");
			}
		}
	}
	ImGui::EndChild();

	// 6. Bottom Footer
	float footY = cardY + cardH - footerH;
	drawList->AddLine(ImVec2(cardX + 16.0f * scale, footY), ImVec2(cardX + cardW - 16.0f * scale, footY),
		IM_COL32(255, 255, 255, 25), 1.0f);

	// Pill Button [ ЗАКРЫТЬ [ESC / TAB] ]
	float btnW = 190.0f * scale;
	float btnH = 32.0f * scale;
	ImVec2 btnMin(cardX + 22.0f * scale, footY + (footerH - btnH) * 0.5f);
	ImVec2 btnMax(btnMin.x + btnW, btnMin.y + btnH);
	bool btnHovered = (mousePos.x >= btnMin.x && mousePos.x <= btnMax.x && mousePos.y >= btnMin.y && mousePos.y <= btnMax.y);

	drawList->AddRectFilled(btnMin, btnMax, btnHovered ? IM_COL32(0, 245, 212, 190) : IM_COL32(32, 40, 56, 220), 6.0f * scale);
	drawList->AddRect(btnMin, btnMax, btnHovered ? IM_COL32(100, 255, 230, 255) : IM_COL32(0, 245, 212, 120), 6.0f * scale, 0, 1.0f);

	if (fHeader)
	{
		const char* btnText = "ЗАКРЫТЬ [ESC / TAB]";
		ImVec2 bSz = fHeader->CalcTextSizeA(fHeader->FontSize, FLT_MAX, 0.0f, btnText);
		drawList->AddText(fHeader, fHeader->FontSize,
			ImVec2(btnMin.x + (btnW - bSz.x) * 0.5f, btnMin.y + (btnH - bSz.y) * 0.5f),
			btnHovered ? IM_COL32(10, 14, 22, 255) : IM_COL32(240, 245, 255, 240), btnText);
	}

	if (btnHovered && mouseClicked)
	{
		ValorantHUD_CloseAllTimeScoreboard();
	}

	// Auto-save notification note
	if (fSub)
	{
		const char* noteText = "Данные сохраняются автономно в stats_alltime.json";
		drawList->AddText(fSub, fSub->FontSize, ImVec2(cardX + 230.0f * scale, footY + (footerH - fSub->FontSize) * 0.5f),
			IM_COL32(140, 155, 180, 200), noteText);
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

		// 1. Top Match Bar (Deathmatch Top Bar or Classic Round Score)
		if (vh_dm_topbar && vh_dm_topbar->value > 0.0f)
		{
			DrawDeathmatchTopBar(drawList, screenW, scale, curTime);
		}
		else
		{
			DrawTopMatchBar(drawList, screenW, scale, curTime);
		}

		// 2. Circular Minimap / Radar
		DrawCircularMinimap(drawList, scale, curTime);

		// 3. Bottom-Left Health & Shield
		DrawBottomLeftHealth(drawList, screenH, scale, curTime);

		// 4. Bottom-Right Weapon & Ammo & Cash
		DrawBottomRightAmmo(drawList, screenW, screenH, scale, curTime);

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
	if (g_bMatchScoreboardOpen && !g_bAllTimeScoreboardOpen)
	{
		ImDrawList* drawList = ImGui::GetBackgroundDrawList();
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawCS2MatchScoreboard(drawList, screenW, screenH, scale, curTime);
	}

	// 9. CS2 All-Time Leaderboard (when double-tapped TAB)
	if (g_bAllTimeScoreboardOpen)
	{
		float screenW = (float)scrinfo.iWidth;
		float screenH = (float)scrinfo.iHeight;
		float curTime = gEngfuncs.GetClientTime();
		DrawCS2AllTimeScoreboard(screenW, screenH, scale, curTime);
	}

	// Render GUI settings menu (if open) within the active ImGui frame before ImGui::Render()
	ValorantGUI_Render(time);

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}
