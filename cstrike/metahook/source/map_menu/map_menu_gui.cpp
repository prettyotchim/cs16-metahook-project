#include "map_menu_gui.h"
#include "map_menu.h"
#include "model_renderer.h"
#include "plugins.h"

#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>
#include <algorithm>

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_opengl2.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static bool g_bImGuiInitialized = false;
static ImGuiContext* g_pImGuiContext = NULL;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static bool g_bMenuOpen = false;

static int g_iCurrentPage = 0;
static char g_szSearchFilter[64] = { 0 };
static char g_szInstallSearch[64] = { 0 };
static int g_iActiveTab = 0; // 0 = Rotation & Weapons, 1 = Add from PC, 2 = Weapon Skins

struct EnumWndData
{
	DWORD pid;
	HWND hWnd;
};

static BOOL CALLBACK EnumWindowsCallback(HWND hWnd, LPARAM lParam)
{
	EnumWndData* pData = (EnumWndData*)lParam;
	DWORD pid = 0;
	GetWindowThreadProcessId(hWnd, &pid);
	if (pid == pData->pid && IsWindowVisible(hWnd))
	{
		char className[64] = { 0 };
		GetClassNameA(hWnd, className, sizeof(className));
		if (strcmp(className, "Valve001") == 0 || strcmp(className, "SDL_app") == 0 || strcmp(className, "Half-Life") == 0)
		{
			pData->hWnd = hWnd;
			return FALSE;
		}
	}
	return TRUE;
}

static HWND FindGameWindow(void)
{
	EnumWndData data = { GetCurrentProcessId(), NULL };
	EnumWindows(EnumWindowsCallback, (LPARAM)&data);
	if (data.hWnd)
		return data.hWnd;

	HWND hWnd = FindWindowA("Valve001", NULL);
	if (hWnd) return hWnd;
	hWnd = FindWindowA("SDL_app", NULL);
	if (hWnd) return hWnd;
	hWnd = FindWindowA("Half-Life", NULL);
	if (hWnd) return hWnd;
	return GetActiveWindow();
}

static LRESULT CALLBACK MapMenu_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (!g_bImGuiInitialized || !g_pImGuiContext)
	{
		if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)MapMenu_WndProc)
			return CallWindowProc(g_pfnOrigWndProc, hWnd, msg, wParam, lParam);
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}

	ImGui::SetCurrentContext(g_pImGuiContext);

	if (g_bMenuOpen)
	{
		if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
			return 1;

		if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			if (g_bWaitingForKeyBind)
			{
				if (wParam == VK_ESCAPE)
				{
					g_bWaitingForKeyBind = false;
					return 1;
				}

				char keyStr[32] = { 0 };
				if (wParam >= 'A' && wParam <= 'Z')
				{
					snprintf(keyStr, sizeof(keyStr), "%c", (char)tolower((int)wParam));
				}
				else if (wParam >= '0' && wParam <= '9')
				{
					snprintf(keyStr, sizeof(keyStr), "%c", (char)wParam);
				}
				else if (wParam >= VK_F1 && wParam <= VK_F12)
				{
					snprintf(keyStr, sizeof(keyStr), "f%d", (int)(wParam - VK_F1 + 1));
				}
				else
				{
					switch (wParam)
					{
					case VK_TAB: snprintf(keyStr, sizeof(keyStr), "tab"); break;
					case VK_SPACE: snprintf(keyStr, sizeof(keyStr), "space"); break;
					case VK_INSERT: snprintf(keyStr, sizeof(keyStr), "ins"); break;
					case VK_DELETE: snprintf(keyStr, sizeof(keyStr), "del"); break;
					case VK_NEXT: snprintf(keyStr, sizeof(keyStr), "pgdn"); break;
					case VK_PRIOR: snprintf(keyStr, sizeof(keyStr), "pgup"); break;
					case VK_HOME: snprintf(keyStr, sizeof(keyStr), "home"); break;
					case VK_END: snprintf(keyStr, sizeof(keyStr), "end"); break;
					case VK_OEM_3: snprintf(keyStr, sizeof(keyStr), "`"); break;
					default: snprintf(keyStr, sizeof(keyStr), "vk%d", (int)wParam); break;
					}
				}

				if (strlen(keyStr) > 0)
				{
					MapMenu_SetKeyBind(keyStr);
					g_bWaitingForKeyBind = false;
					return 1;
				}
			}

			if (wParam == VK_ESCAPE)
			{
				MapMenuGUI_Close();
				return 1;
			}
			return 1;
		}

		if (msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_CHAR)
			return 1;

		if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)
			return 1;
	}

	if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)MapMenu_WndProc)
		return CallWindowProc(g_pfnOrigWndProc, hWnd, msg, wParam, lParam);

	return DefWindowProc(hWnd, msg, wParam, lParam);
}

static void SetupModernTheme(void)
{
	ImGuiStyle& style = ImGui::GetStyle();
	style.WindowRounding = 8.0f;
	style.FrameRounding = 6.0f;
	style.PopupRounding = 6.0f;
	style.ScrollbarRounding = 6.0f;
	style.GrabRounding = 6.0f;
	style.WindowBorderSize = 1.0f;
	style.FrameBorderSize = 1.0f;
	style.ItemSpacing = ImVec2(8.0f, 8.0f);
	style.WindowPadding = ImVec2(14.0f, 14.0f);

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_WindowBg] = ImVec4(0.08f, 0.09f, 0.12f, 0.95f);
	colors[ImGuiCol_Border] = ImVec4(0.24f, 0.28f, 0.36f, 0.70f);
	colors[ImGuiCol_TitleBg] = ImVec4(0.10f, 0.12f, 0.16f, 1.00f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.14f, 0.17f, 0.24f, 1.00f);
	colors[ImGuiCol_Header] = ImVec4(0.18f, 0.22f, 0.30f, 0.80f);
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.28f, 0.34f, 0.46f, 0.90f);
	colors[ImGuiCol_HeaderActive] = ImVec4(0.32f, 0.40f, 0.54f, 1.00f);
	colors[ImGuiCol_Button] = ImVec4(0.16f, 0.20f, 0.28f, 0.90f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.34f, 0.48f, 1.00f);
	colors[ImGuiCol_ButtonActive] = ImVec4(0.35f, 0.46f, 0.65f, 1.00f);
	colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.14f, 0.18f, 0.85f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.18f, 0.22f, 0.28f, 0.90f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.22f, 0.28f, 0.36f, 1.00f);
	colors[ImGuiCol_Text] = ImVec4(0.92f, 0.94f, 0.96f, 1.00f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.54f, 0.60f, 1.00f);
}

static void MapMenuGUI_EnsureInitialized(void)
{
	if (g_bImGuiInitialized)
		return;

	g_hGameWnd = FindGameWindow();
	if (!g_hGameWnd)
		return;

	IMGUI_CHECKVERSION();
	g_pImGuiContext = ImGui::CreateContext();
	ImGui::SetCurrentContext(g_pImGuiContext);

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = NULL;

	// Load Cyrillic font
	ImFontConfig config;
	config.OversampleH = 2;
	config.OversampleV = 2;
	config.PixelSnapH = true;

	ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 15.0f, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!font)
	{
		font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 15.0f, &config, io.Fonts->GetGlyphRangesCyrillic());
	}
	if (!font)
	{
		io.Fonts->AddFontDefault();
	}

	SetupModernTheme();
	ImGui_ImplWin32_Init(g_hGameWnd);
	ImGui_ImplOpenGL2_Init();

	g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)MapMenu_WndProc);
	g_bImGuiInitialized = true;
}

void MapMenuGUI_Init(void)
{
}

void MapMenuGUI_VidInit(void)
{
	MapMenuGUI_EnsureInitialized();
}

void MapMenuGUI_Shutdown(void)
{
	if (g_bImGuiInitialized)
	{
		if (g_hGameWnd && g_pfnOrigWndProc)
		{
			SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)g_pfnOrigWndProc);
			g_pfnOrigWndProc = NULL;
		}

		ImGui_ImplOpenGL2_Shutdown();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext(g_pImGuiContext);
		g_pImGuiContext = NULL;
		g_bImGuiInitialized = false;
	}
}

bool MapMenuGUI_IsOpen(void)
{
	return g_bMenuOpen;
}

void MapMenuGUI_Open(void)
{
	if (g_bMenuOpen)
		return;

	MapMenuGUI_EnsureInitialized();
	g_bMenuOpen = true;

	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(1);
	}
	ClipCursor(NULL);

	if (g_pImGuiContext)
	{
		ImGui::SetCurrentContext(g_pImGuiContext);
		ImGui::GetIO().MouseDrawCursor = true;
	}
}

void MapMenuGUI_Close(void)
{
	if (!g_bMenuOpen)
		return;

	g_bMenuOpen = false;
	g_bWaitingForKeyBind = false;

	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(0);
	}

	if (g_pImGuiContext)
	{
		ImGui::SetCurrentContext(g_pImGuiContext);
		ImGui::GetIO().MouseDrawCursor = false;
	}
}

void MapMenuGUI_Toggle(void)
{
	if (g_bMenuOpen)
		MapMenuGUI_Close();
	else
		MapMenuGUI_Open();
}

void MapMenuGUI_MouseEvent(int mstate)
{
	if (g_bMenuOpen && g_bImGuiInitialized && g_pImGuiContext)
	{
		ImGui::SetCurrentContext(g_pImGuiContext);
		ImGuiIO& io = ImGui::GetIO();
		io.AddMouseButtonEvent(0, (mstate & 1) != 0);
		io.AddMouseButtonEvent(1, (mstate & 2) != 0);
		io.AddMouseButtonEvent(2, (mstate & 4) != 0);
	}
}

void MapMenuGUI_Render(float flTime)
{
	if (!g_bMenuOpen)
		return;

	if (!wglGetCurrentContext())
		return;

	MapMenuGUI_EnsureInitialized();
	if (!g_bImGuiInitialized || !g_pImGuiContext)
		return;

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	ImGui::SetCurrentContext(g_pImGuiContext);

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);

	static float s_flLastTime = 0.0f;
	if (s_flLastTime > 0.0f && flTime > s_flLastTime)
		io.DeltaTime = flTime - s_flLastTime;
	else
		io.DeltaTime = 1.0f / 60.0f;
	s_flLastTime = flTime;

	// Mouse management
	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(1);
	}
	ClipCursor(NULL);
	io.MouseDrawCursor = true;

	if (g_hGameWnd)
	{
		POINT pt;
		if (GetCursorPos(&pt) && ScreenToClient(g_hGameWnd, &pt))
		{
			io.AddMousePosEvent((float)pt.x, (float)pt.y);
		}
	}

	ImGui_ImplOpenGL2_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	// Fullscreen darkened translucent backdrop
	ImDrawList* drawList = ImGui::GetBackgroundDrawList();
	drawList->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(5, 7, 12, 190));

	// Centered Main Window (size ~1020x730)
	float winWidth = std::min(io.DisplaySize.x * 0.96f, 1020.0f);
	float winHeight = std::min(io.DisplaySize.y * 0.94f, 730.0f);
	ImVec2 winPos((io.DisplaySize.x - winWidth) * 0.5f, (io.DisplaySize.y - winHeight) * 0.5f);

	ImGui::SetNextWindowPos(winPos, ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(winWidth, winHeight), ImGuiCond_Always);

	ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar;

	ImGui::Begin("MapChooserWindow", NULL, flags);

	// HEADER BAR
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.35f, 1.0f));
		ImGui::SetWindowFontScale(1.22f);
		ImGui::Text("CSDM & MAP CONTROL CENTER");
		ImGui::SetWindowFontScale(1.0f);
		ImGui::PopStyleColor();

		ImGui::SameLine();
		ImGui::TextColored(ImVec4(0.6f, 0.65f, 0.75f, 1.0f), "| Карты, Оружие и Скины");

		// Header Buttons on right: Bind button, Refresh, Close
		float rightButtonsWidth = 330.0f;
		ImGui::SameLine(winWidth - rightButtonsWidth - 20.0f);

		// Keybind Button
		if (g_bWaitingForKeyBind)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.65f, 0.10f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.05f, 0.05f, 0.05f, 1.0f));
			ImGui::Button("[ Нажмите клавишу... ]", ImVec2(160, 26));
			ImGui::PopStyleColor(2);
		}
		else
		{
			char bindText[64];
			snprintf(bindText, sizeof(bindText), "Бинд: [%s]", g_CurrentBindKey.c_str());
			if (ImGui::Button(bindText, ImVec2(140, 26)))
			{
				g_bWaitingForKeyBind = true;
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Кликните, чтобы назначить новую клавишу открытия меню");
			}
		}

		ImGui::SameLine();
		if (ImGui::Button("Обновить", ImVec2(80, 26)))
		{
			MapMenu_LoadRotationMaps();
			MapMenu_ScanInstalledMaps();
			MapMenu_ScanWeaponSkins();
		}

		ImGui::SameLine();
		if (ImGui::Button("X", ImVec2(32, 26)))
		{
			MapMenuGUI_Close();
		}
	}

	ImGui::Separator();
	ImGui::Spacing();

	// TABS
	{
		char tab1Label[64];
		snprintf(tab1Label, sizeof(tab1Label), "Ротация карт (%d)", (int)g_RotationMaps.size());

		char tab2Label[64];
		snprintf(tab2Label, sizeof(tab2Label), "+ Добавить карты (%d)", (int)g_InstalledMaps.size());

		char tab3Label[64];
		snprintf(tab3Label, sizeof(tab3Label), "Скины оружия");

		if (g_iActiveTab == 0)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.38f, 0.60f, 1.0f));
			ImGui::Button(tab1Label, ImVec2(170, 30));
			ImGui::PopStyleColor();
		}
		else
		{
			if (ImGui::Button(tab1Label, ImVec2(170, 30)))
				g_iActiveTab = 0;
		}

		ImGui::SameLine();

		if (g_iActiveTab == 1)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.38f, 0.60f, 1.0f));
			ImGui::Button(tab2Label, ImVec2(200, 30));
			ImGui::PopStyleColor();
		}
		else
		{
			if (ImGui::Button(tab2Label, ImVec2(200, 30)))
				g_iActiveTab = 1;
		}

		ImGui::SameLine();

		if (g_iActiveTab == 2)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.38f, 0.60f, 1.0f));
			ImGui::Button(tab3Label, ImVec2(160, 30));
			ImGui::PopStyleColor();
		}
		else
		{
			if (ImGui::Button(tab3Label, ImVec2(160, 30)))
				g_iActiveTab = 2;
		}

		// Search Filter input on the right side of tabs (for map tabs)
		if (g_iActiveTab == 0 || g_iActiveTab == 1)
		{
			ImGui::SameLine(winWidth - 250.0f);
			ImGui::SetNextItemWidth(230.0f);
			if (g_iActiveTab == 0)
				ImGui::InputTextWithHint("##filter", "Поиск карты...", g_szSearchFilter, sizeof(g_szSearchFilter));
			else
				ImGui::InputTextWithHint("##instfilter", "Поиск среди файлов...", g_szInstallSearch, sizeof(g_szInstallSearch));
		}
	}

	ImGui::Spacing();

	// TAB 0: ROTATION MAPS + WEAPON SELECTOR ROW
	if (g_iActiveTab == 0)
	{
		// Filter maps
		std::vector<MapItem> filteredMaps;
		for (const auto& m : g_RotationMaps)
		{
			if (g_szSearchFilter[0] == 0 || strstr(m.name.c_str(), g_szSearchFilter) != NULL)
			{
				filteredMaps.push_back(m);
			}
		}

		const int MAPS_PER_PAGE = 10;
		int totalMaps = (int)filteredMaps.size();
		int totalPages = (totalMaps + MAPS_PER_PAGE - 1) / MAPS_PER_PAGE;
		if (totalPages < 1) totalPages = 1;
		if (g_iCurrentPage >= totalPages) g_iCurrentPage = totalPages - 1;
		if (g_iCurrentPage < 0) g_iCurrentPage = 0;

		int startIndex = g_iCurrentPage * MAPS_PER_PAGE;
		int endIndex = std::min(startIndex + MAPS_PER_PAGE, totalMaps);

		// Grid layout: 5 columns x 2 rows
		const int COLS = 5;
		float availWidth = ImGui::GetContentRegionAvail().x;
		float cardWidth = (availWidth - (COLS - 1) * 10.0f) / COLS;
		float thumbHeight = cardWidth * (9.0f / 16.0f);
		float cardHeight = thumbHeight + 30.0f;

		ImGui::BeginChild("CardsArea", ImVec2(availWidth, cardHeight * 2.0f + 14.0f), false);

		for (int i = startIndex; i < endIndex; i++)
		{
			int col = (i - startIndex) % COLS;
			if (col > 0)
			{
				ImGui::SameLine(0, 10.0f);
			}

			const auto& map = filteredMaps[i];

			ImGui::PushID(i);
			ImVec2 curPos = ImGui::GetCursorScreenPos();

			bool clicked = ImGui::InvisibleButton("CardHit", ImVec2(cardWidth, cardHeight));
			bool hovered = ImGui::IsItemHovered();

			ImDrawList* dl = ImGui::GetWindowDrawList();

			ImU32 bgColor = hovered ? IM_COL32(35, 45, 60, 255) : IM_COL32(22, 26, 34, 255);
			ImU32 borderColor = hovered ? IM_COL32(255, 205, 60, 255) : IM_COL32(50, 60, 75, 220);
			float borderThick = hovered ? 2.5f : 1.0f;

			dl->AddRectFilled(curPos, ImVec2(curPos.x + cardWidth, curPos.y + cardHeight), bgColor, 6.0f);

			if (map.textureId != 0)
			{
				dl->AddImageRounded((ImTextureID)(intptr_t)map.textureId,
					curPos,
					ImVec2(curPos.x + cardWidth, curPos.y + thumbHeight),
					ImVec2(0, 0), ImVec2(1, 1),
					hovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 230, 230, 255),
					6.0f, ImDrawFlags_RoundCornersTop);
			}

			ImVec2 bannerMin(curPos.x, curPos.y + thumbHeight);
			ImVec2 bannerMax(curPos.x + cardWidth, curPos.y + cardHeight);
			dl->AddRectFilled(bannerMin, bannerMax, IM_COL32(14, 18, 24, 240), 6.0f, ImDrawFlags_RoundCornersBottom);

			dl->AddRect(curPos, ImVec2(curPos.x + cardWidth, curPos.y + cardHeight), borderColor, 6.0f, 0, borderThick);

			ImVec2 textPos(curPos.x + 8.0f, curPos.y + thumbHeight + 6.0f);
			ImU32 textColor = hovered ? IM_COL32(255, 220, 80, 255) : IM_COL32(230, 235, 240, 255);
			dl->AddText(textPos, textColor, map.name.c_str());

			if (clicked)
			{
				MapMenu_SelectMap(map.name);
			}

			if (hovered)
			{
				ImGui::SetTooltip("Кликните, чтобы запустить карту: %s", map.name.c_str());
			}

			ImGui::PopID();
		}

		ImGui::EndChild();

		// PAGINATION BAR
		{
			float navButtonWidth = 120.0f;
			float centerPos = (winWidth - 340.0f) * 0.5f;

			ImGui::SetCursorPosX(centerPos);

			bool hasPrev = g_iCurrentPage > 0;
			if (!hasPrev) ImGui::BeginDisabled();
			if (ImGui::Button("< Пред", ImVec2(navButtonWidth, 26)))
			{
				g_iCurrentPage--;
			}
			if (!hasPrev) ImGui::EndDisabled();

			ImGui::SameLine();

			char pageText[64];
			snprintf(pageText, sizeof(pageText), "Стр. %d / %d", g_iCurrentPage + 1, totalPages);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4.0f);
			ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", pageText);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 4.0f);

			ImGui::SameLine();

			bool hasNext = g_iCurrentPage < totalPages - 1;
			if (!hasNext) ImGui::BeginDisabled();
			if (ImGui::Button("След >", ImVec2(navButtonWidth, 26)))
			{
				g_iCurrentPage++;
			}
			if (!hasNext) ImGui::EndDisabled();
		}

		// WEAPON SELECTION SECTION (CSDM / KSDM)
		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		float availW = ImGui::GetContentRegionAvail().x;
		float btnPlusBotW = 62.0f;
		float btnMinusBotW = 62.0f;
		float btnKickAllW = 98.0f;
		float ggBtnW = 180.0f;
		float ggBtnH = 26.0f;
		float totalControlW = btnPlusBotW + 6.0f + btnMinusBotW + 6.0f + btnKickAllW + 10.0f + ggBtnW;

		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.35f, 1.0f));
		ImGui::Text("ВЫБОР ОРУЖИЯ ДЛЯ СПАВНА:");
		ImGui::PopStyleColor();

		// Control buttons aligned to right
		ImGui::SameLine(availW - totalControlW);

		// Button 1: + Бот (Add bot)
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.52f, 0.28f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.65f, 0.35f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.40f, 0.20f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		if (ImGui::Button("+ Бот", ImVec2(btnPlusBotW, ggBtnH)))
		{
			MapMenu_BotAdd();
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Добавить бота");
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(3);

		ImGui::SameLine(0, 6.0f);

		// Button 2: - Бот (Kick bot)
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.40f, 0.16f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.78f, 0.50f, 0.22f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.50f, 0.30f, 0.10f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		if (ImGui::Button("- Бот", ImVec2(btnMinusBotW, ggBtnH)))
		{
			MapMenu_BotKick();
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Убрать бота");
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(3);

		ImGui::SameLine(0, 6.0f);

		// Button 3: ✖ Все боты (Kick all bots)
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.58f, 0.20f, 0.20f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.72f, 0.26f, 0.26f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.44f, 0.14f, 0.14f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		if (ImGui::Button("✖ Все боты", ImVec2(btnKickAllW, ggBtnH)))
		{
			MapMenu_BotKickAll();
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Убрать всех ботов с сервера");
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(3);

		ImGui::SameLine(0, 10.0f);

		// Button 4: GUN GAME Toggle Button
		if (g_bGunGameEnabled)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.30f, 0.30f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.70f, 0.15f, 0.15f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
			if (ImGui::Button("⚡ GUN GAME: ВКЛ", ImVec2(ggBtnW, ggBtnH)))
			{
				MapMenu_ToggleGunGame();
			}
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(3);
		}
		else
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.75f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.55f, 0.88f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.38f, 0.65f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
			if (ImGui::Button("🎮 Gun Game", ImVec2(ggBtnW, ggBtnH)))
			{
				MapMenu_ToggleGunGame();
			}
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(3);
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip(g_bGunGameEnabled
				? "Режим Gun Game активен! Оружие повышается за фраги. Нажмите, чтобы выключить."
				: "Включить режим Gun Game (Гонка вооружений): смена оружия за убийства!");
		}

		if (g_bGunGameEnabled)
		{
			ImGui::Spacing();
			ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.25f, 1.0f), "★ Режим Gun Game активен: оружие выдаётся автоматически по уровням за фраги!");
		}

		// Primary Weapons row (7 weapons in a line)
		int primCount = (int)g_PrimaryWeapons.size();
		if (primCount > 0)
		{
			float btnW = (availW - (primCount - 1) * 8.0f) / primCount;
			float btnH = 50.0f;

			for (int i = 0; i < primCount; i++)
			{
				if (i > 0) ImGui::SameLine(0, 8.0f);
				ImGui::PushID(100 + i);

				bool isSelected = (g_iSelectedPrimary == i);
				ImVec2 curPos = ImGui::GetCursorScreenPos();
				bool clicked = ImGui::InvisibleButton("PrimWpnBtn", ImVec2(btnW, btnH));
				bool hovered = ImGui::IsItemHovered();

				ImDrawList* dl = ImGui::GetWindowDrawList();
				ImU32 bgCol = isSelected ? IM_COL32(28, 55, 85, 255) :
					(hovered ? IM_COL32(32, 40, 52, 255) : IM_COL32(18, 22, 30, 255));
				ImU32 borderCol = isSelected ? IM_COL32(255, 215, 60, 255) :
					(hovered ? IM_COL32(100, 160, 230, 255) : IM_COL32(45, 55, 70, 220));

				dl->AddRectFilled(curPos, ImVec2(curPos.x + btnW, curPos.y + btnH), bgCol, 5.0f);
				dl->AddRect(curPos, ImVec2(curPos.x + btnW, curPos.y + btnH), borderCol, 5.0f, 0, isSelected ? 2.5f : 1.0f);

				// Draw weapon PNG icon
				if (g_PrimaryWeapons[i].textureId)
				{
					float iconW = 56.0f;
					float iconH = 20.0f;
					ImVec2 iconPos(curPos.x + (btnW - iconW) * 0.5f, curPos.y + 4.0f);
					dl->AddImage((ImTextureID)(intptr_t)g_PrimaryWeapons[i].textureId,
						iconPos, ImVec2(iconPos.x + iconW, iconPos.y + iconH),
						ImVec2(0, 0), ImVec2(1, 1),
						isSelected ? IM_COL32(255, 255, 255, 255) : (hovered ? IM_COL32(240, 240, 240, 255) : IM_COL32(180, 190, 200, 230)));
				}

				// Draw weapon name
				const char* nameStr = g_PrimaryWeapons[i].name.c_str();
				ImVec2 textSize = ImGui::CalcTextSize(nameStr);
				ImVec2 textPos(curPos.x + (btnW - textSize.x) * 0.5f, curPos.y + 28.0f);
				dl->AddText(textPos, isSelected ? IM_COL32(255, 225, 90, 255) : IM_COL32(210, 215, 225, 255), nameStr);

				if (clicked)
				{
					MapMenu_SelectPrimary(i);
				}

				if (hovered)
				{
					ImGui::SetTooltip("Выбрать %s как основное оружие", nameStr);
				}

				ImGui::PopID();
			}
		}

		// Secondary Weapons row (3 pistols centered)
		ImGui::Spacing();
		int secCount = (int)g_SecondaryWeapons.size();
		if (secCount > 0)
		{
			float btnW = 200.0f;
			float totalSecW = secCount * btnW + (secCount - 1) * 12.0f;
			float startX = (availW - totalSecW) * 0.5f;
			if (startX > 0.0f)
			{
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);
			}
			else
			{
				btnW = (availW - (secCount - 1) * 8.0f) / secCount;
			}
			float btnH = 48.0f;

			for (int i = 0; i < secCount; i++)
			{
				if (i > 0) ImGui::SameLine(0, 12.0f);
				ImGui::PushID(200 + i);

				bool isSelected = (g_iSelectedSecondary == i);
				ImVec2 curPos = ImGui::GetCursorScreenPos();
				bool clicked = ImGui::InvisibleButton("SecWpnBtn", ImVec2(btnW, btnH));
				bool hovered = ImGui::IsItemHovered();

				ImDrawList* dl = ImGui::GetWindowDrawList();
				ImU32 bgCol = isSelected ? IM_COL32(28, 55, 85, 255) :
					(hovered ? IM_COL32(32, 40, 52, 255) : IM_COL32(18, 22, 30, 255));
				ImU32 borderCol = isSelected ? IM_COL32(255, 215, 60, 255) :
					(hovered ? IM_COL32(100, 160, 230, 255) : IM_COL32(45, 55, 70, 220));

				dl->AddRectFilled(curPos, ImVec2(curPos.x + btnW, curPos.y + btnH), bgCol, 5.0f);
				dl->AddRect(curPos, ImVec2(curPos.x + btnW, curPos.y + btnH), borderCol, 5.0f, 0, isSelected ? 2.5f : 1.0f);

				// Draw pistol PNG icon (38x19: 2:1 native ratio for 32x16 texture)
				if (g_SecondaryWeapons[i].textureId)
				{
					float iconW = 38.0f;
					float iconH = 19.0f;
					ImVec2 iconPos(curPos.x + (btnW - iconW) * 0.5f, curPos.y + 4.0f);
					dl->AddImage((ImTextureID)(intptr_t)g_SecondaryWeapons[i].textureId,
						iconPos, ImVec2(iconPos.x + iconW, iconPos.y + iconH),
						ImVec2(0, 0), ImVec2(1, 1),
						isSelected ? IM_COL32(255, 255, 255, 255) : (hovered ? IM_COL32(240, 240, 240, 255) : IM_COL32(180, 190, 200, 230)));
				}

				// Draw pistol name
				const char* nameStr = g_SecondaryWeapons[i].name.c_str();
				ImVec2 textSize = ImGui::CalcTextSize(nameStr);
				ImVec2 textPos(curPos.x + (btnW - textSize.x) * 0.5f, curPos.y + 26.0f);
				dl->AddText(textPos, isSelected ? IM_COL32(255, 225, 90, 255) : IM_COL32(210, 215, 225, 255), nameStr);

				if (clicked)
				{
					MapMenu_SelectSecondary(i);
				}

				if (hovered)
				{
					ImGui::SetTooltip("Выбрать %s как пистолет", nameStr);
				}

				ImGui::PopID();
			}
		}

		// Tip at bottom
		ImGui::Spacing();
		ImGui::SetCursorPosX(16.0f);
		ImGui::TextColored(ImVec4(0.5f, 0.55f, 0.65f, 1.0f),
			"Нажмите ESC или повторите бинд [%s] для закрытия | Всего карт в ротации: %d",
			g_CurrentBindKey.c_str(), (int)g_RotationMaps.size());
	}
	// TAB 1: ADD MAP FROM PC
	else if (g_iActiveTab == 1)
	{
		ImGui::TextColored(ImVec4(0.8f, 0.85f, 0.95f, 1.0f),
			"Здесь отображаются все установленные карты на вашем компьютере (cstrike/maps/*.bsp).");
		ImGui::Spacing();

		float availWidth = ImGui::GetContentRegionAvail().x;
		float listHeight = winHeight - 170.0f;

		ImGui::BeginChild("InstalledList", ImVec2(availWidth, listHeight), true);

		int shownCount = 0;
		for (size_t i = 0; i < g_InstalledMaps.size(); i++)
		{
			const auto& map = g_InstalledMaps[i];
			if (g_szInstallSearch[0] != 0 && strstr(map.name.c_str(), g_szInstallSearch) == NULL)
				continue;

			shownCount++;
			ImGui::PushID((int)i);

			ImGui::AlignTextToFramePadding();
			if (map.inRotation)
			{
				ImGui::TextColored(ImVec4(0.4f, 0.8f, 0.4f, 1.0f), "[ В ротации ]");
			}
			else
			{
				ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "[ Не в ротации ]");
			}

			ImGui::SameLine(130.0f);
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", map.name.c_str());

			ImGui::SameLine(availWidth - 280.0f);
			if (map.inRotation)
			{
				if (ImGui::Button("Убрать из ротации", ImVec2(150, 24)))
				{
					MapMenu_RemoveMapFromRotation(map.name);
				}
			}
			else
			{
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.50f, 0.28f, 1.0f));
				if (ImGui::Button("+ В ротацию", ImVec2(150, 24)))
				{
					MapMenu_AddMapToRotation(map.name);
				}
				ImGui::PopStyleColor();
			}

			ImGui::SameLine();
			if (ImGui::Button("Запустить", ImVec2(90, 24)))
			{
				MapMenu_SelectMap(map.name);
			}

			ImGui::PopID();
			ImGui::Separator();
		}

		if (shownCount == 0)
		{
			ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Карты не найдены по текущему запросу.");
		}

		ImGui::EndChild();
	}
	// TAB 2: WEAPON SKINS (3D INSPECTION & SELECTION)
	else if (g_iActiveTab == 2)
	{
		static int s_iActiveWeaponCat = 0;
		if (s_iActiveWeaponCat >= (int)g_WeaponSkinGroups.size()) s_iActiveWeaponCat = 0;

		// Subtabs for weapons
		for (int w = 0; w < (int)g_WeaponSkinGroups.size(); w++)
		{
			if (w > 0) ImGui::SameLine();
			bool isActiveCat = (s_iActiveWeaponCat == w);
			if (isActiveCat) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.40f, 0.65f, 1.0f));
			if (ImGui::Button(g_WeaponSkinGroups[w].displayName.c_str(), ImVec2(160, 30)))
			{
				s_iActiveWeaponCat = w;
			}
			if (isActiveCat) ImGui::PopStyleColor();
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		if (s_iActiveWeaponCat >= 0 && s_iActiveWeaponCat < (int)g_WeaponSkinGroups.size())
		{
			WeaponSkinGroup& curGroup = g_WeaponSkinGroups[s_iActiveWeaponCat];
			static int s_iSelectedSkin[16] = { 0 };
			static int s_iSelectedVariant[16][32] = { 0 };
			static bool s_bSelectionInit = false;
			if (!s_bSelectionInit && !g_WeaponSkinGroups.empty())
			{
				s_bSelectionInit = true;
				for (size_t w = 0; w < g_WeaponSkinGroups.size(); w++)
				{
					std::string eq;
					if (g_WeaponSkinGroups[w].weaponId == "knife") eq = g_szEquippedSkinKnife;
					else if (g_WeaponSkinGroups[w].weaponId == "ak47") eq = g_szEquippedSkinAK47;
					else if (g_WeaponSkinGroups[w].weaponId == "m4a1") eq = g_szEquippedSkinM4A1;
					else if (g_WeaponSkinGroups[w].weaponId == "deagle") eq = g_szEquippedSkinDeagle;
					else if (g_WeaponSkinGroups[w].weaponId == "famas") eq = g_szEquippedSkinFamas;
					else if (g_WeaponSkinGroups[w].weaponId == "usp") eq = g_szEquippedSkinUSP;
					else if (g_WeaponSkinGroups[w].weaponId == "glock18") eq = g_szEquippedSkinGlock18;
					else if (g_WeaponSkinGroups[w].weaponId == "scout") eq = g_szEquippedSkinScout;
					else if (g_WeaponSkinGroups[w].weaponId == "awp") eq = g_szEquippedSkinAWP;
					else if (g_WeaponSkinGroups[w].weaponId == "m3") eq = g_szEquippedSkinM3;

					if (!eq.empty())
					{
						for (size_t s = 0; s < g_WeaponSkinGroups[w].skins.size(); s++)
						{
							const auto& skin = g_WeaponSkinGroups[w].skins[s];
							if (!skin.skinId.empty() && eq.find(skin.skinId) != std::string::npos)
							{
								s_iSelectedSkin[w] = (int)s;
								for (size_t v = 0; v < skin.variants.size(); v++)
								{
									if (eq.find(skin.variants[v].variantName) != std::string::npos)
									{
										s_iSelectedVariant[w][s] = (int)v;
										break;
									}
								}
								break;
							}
						}
					}
				}
			}

			int selSkinIdx = s_iSelectedSkin[s_iActiveWeaponCat];
			if (selSkinIdx >= (int)curGroup.skins.size()) selSkinIdx = 0;

			float availWidth = ImGui::GetContentRegionAvail().x;
			float availHeight = winHeight - 170.0f;

			float leftPanelW = 340.0f;
			float rightPanelW = availWidth - leftPanelW - 14.0f;

			// LEFT PANEL: Skin list & Variants
			ImGui::BeginChild("SkinsLeftPanel", ImVec2(leftPanelW, availHeight), true);

			ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "СПИСОК СКИНОВ:");
			ImGui::Spacing();

			std::string currentEquipped;
			if (curGroup.weaponId == "knife") currentEquipped = g_szEquippedSkinKnife;
			else if (curGroup.weaponId == "ak47") currentEquipped = g_szEquippedSkinAK47;
			else if (curGroup.weaponId == "m4a1") currentEquipped = g_szEquippedSkinM4A1;
			else if (curGroup.weaponId == "deagle") currentEquipped = g_szEquippedSkinDeagle;
			else if (curGroup.weaponId == "famas") currentEquipped = g_szEquippedSkinFamas;
			else if (curGroup.weaponId == "usp") currentEquipped = g_szEquippedSkinUSP;
			else if (curGroup.weaponId == "glock18") currentEquipped = g_szEquippedSkinGlock18;
			else if (curGroup.weaponId == "scout") currentEquipped = g_szEquippedSkinScout;
			else if (curGroup.weaponId == "awp") currentEquipped = g_szEquippedSkinAWP;
			else if (curGroup.weaponId == "m3") currentEquipped = g_szEquippedSkinM3;

			for (int s = 0; s < (int)curGroup.skins.size(); s++)
			{
				SkinInfo& skin = curGroup.skins[s];
				ImGui::PushID(s);

				bool isSelected = (selSkinIdx == s);
				bool isEquipped = (skin.skinId.empty() && currentEquipped.empty()) ||
								  (!skin.skinId.empty() && strstr(currentEquipped.c_str(), skin.skinId.c_str()) != NULL);

				char label[128];
				if (isEquipped)
					snprintf(label, sizeof(label), "%s [Установлен]", skin.displayName.c_str());
				else
					snprintf(label, sizeof(label), "%s", skin.displayName.c_str());

				if (isSelected) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.35f, 0.55f, 1.0f));
				if (ImGui::Button(label, ImVec2(leftPanelW - 28.0f, 32.0f)))
				{
					s_iSelectedSkin[s_iActiveWeaponCat] = s;
					selSkinIdx = s;
				}
				if (isSelected) ImGui::PopStyleColor();

				// If skin has variants and is currently selected, display variants below it
				if (isSelected && !skin.variants.empty())
				{
					ImGui::Indent(10.0f);
					ImGui::TextColored(ImVec4(0.7f, 0.75f, 0.85f, 1.0f), "Расцветки / Варианты:");

					int selVarIdx = s_iSelectedVariant[s_iActiveWeaponCat][s];
					if (selVarIdx >= (int)skin.variants.size()) selVarIdx = 0;

					for (int v = 0; v < (int)skin.variants.size(); v++)
					{
						ImGui::PushID(1000 + v);
						bool isVarSelected = (selVarIdx == v);
						char vLabel[64];
						snprintf(vLabel, sizeof(vLabel), "%s", skin.variants[v].variantName.c_str());
						if (vLabel[0]) vLabel[0] = toupper(vLabel[0]);

						if (isVarSelected) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.65f, 0.15f, 1.0f));
						if (ImGui::Button(vLabel, ImVec2(80, 24)))
						{
							s_iSelectedVariant[s_iActiveWeaponCat][s] = v;
						}
						if (isVarSelected) ImGui::PopStyleColor();
						if ((v + 1) % 3 != 0 && v < (int)skin.variants.size() - 1) ImGui::SameLine();
						ImGui::PopID();
					}
					ImGui::Unindent(10.0f);
					ImGui::Spacing();
				}

				ImGui::PopID();
				ImGui::Spacing();
			}

			ImGui::Separator();
			ImGui::Spacing();

			// Auto cycle options from custom_fog
			ImGui::TextColored(ImVec4(0.8f, 0.85f, 0.95f, 1.0f), "Режимы смены:");
			if (ImGui::Checkbox("Авто-смена при взятии в руки", &g_bSkinAutoDeploy))
			{
				MapMenu_SetAutoDeploy(g_bSkinAutoDeploy);
			}
			if (ImGui::Checkbox("Авто-смена после каждого фрага", &g_bSkinAutoKill))
			{
				MapMenu_SetAutoKill(g_bSkinAutoKill);
			}

			ImGui::EndChild();

			ImGui::SameLine();

			// RIGHT PANEL: 3D Model Inspection Viewport
			ImGui::BeginChild("SkinsRightPanel", ImVec2(rightPanelW, availHeight), true);

			SkinInfo& selSkin = curGroup.skins[selSkinIdx];
			std::string activeMdlPath = selSkin.defaultModelPath;
			std::string fullSkinId = selSkin.skinId;

			if (!selSkin.variants.empty())
			{
				int selVarIdx = s_iSelectedVariant[s_iActiveWeaponCat][selSkinIdx];
				if (selVarIdx >= 0 && selVarIdx < (int)selSkin.variants.size())
				{
					activeMdlPath = selSkin.variants[selVarIdx].modelPath;
					fullSkinId = selSkin.skinId + "/variant/" + selSkin.variants[selVarIdx].variantName;
				}
			}

			ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.35f, 1.0f), "3D ОСМОТР: %s - %s",
				curGroup.displayName.c_str(), selSkin.displayName.c_str());

			float viewW = rightPanelW - 20.0f;
			float viewH = availHeight - 95.0f;
			if (viewW < 64.0f) viewW = 64.0f;
			if (viewH < 64.0f) viewH = 64.0f;

			GLuint previewTex = ModelRenderer_RenderModel(activeMdlPath, 0.0f, 0.0f, 1.0f, true, (int)viewW, (int)viewH);

			ImVec2 imgPos = ImGui::GetCursorScreenPos();
			if (previewTex)
			{
				// Invert Y UV (uv0 = (0,1), uv1 = (1,0)) so OpenGL FBO texture renders right-side up
				ImGui::Image((ImTextureID)(intptr_t)previewTex, ImVec2(viewW, viewH), ImVec2(0, 1), ImVec2(1, 0));
				if (ImGui::IsItemClicked())
				{
					ModelRenderer_TriggerAction(activeMdlPath);
				}
				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("Кликните по модели, чтобы выполнить атаку");
				}
			}
			else
			{
				ImGui::Dummy(ImVec2(viewW, viewH));
				ImDrawList* dl = ImGui::GetWindowDrawList();
				dl->AddRectFilled(imgPos, ImVec2(imgPos.x + viewW, imgPos.y + viewH), IM_COL32(15, 20, 28, 255), 6.0f);
				dl->AddText(ImVec2(imgPos.x + viewW * 0.35f, imgPos.y + viewH * 0.45f), IM_COL32(200, 200, 200, 255),
					"Стандартная модель CS 1.6");
			}

			// Viewport bottom control bar
			ImGui::Spacing();

			float btnW = rightPanelW - 20.0f;
			float btnH = 40.0f;
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.62f, 0.32f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.75f, 0.40f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.50f, 0.24f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);

			if (ImGui::Button("✔  ПРИМЕНИТЬ ЭТОТ СКИН", ImVec2(btnW, btnH)))
			{
				MapMenu_ApplySkin(curGroup.weaponId, fullSkinId);
			}

			ImGui::PopStyleVar();
			ImGui::PopStyleColor(3);

			double curT = ImGui::GetTime();
			if (curT - g_flSkinApplyFeedbackTime < 3.5 && !g_szSkinApplyFeedback.empty())
			{
				ImGui::Spacing();
				ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.45f, 1.0f), "%s", g_szSkinApplyFeedback.c_str());
			}
			else
			{
				ImGui::TextDisabled("Кликните по модели для атаки | Нажмите кнопку для применения");
			}

			ImGui::EndChild();

		}
	}

	ImGui::End();

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}
