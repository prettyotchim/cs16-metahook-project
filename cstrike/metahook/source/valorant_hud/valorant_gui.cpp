#include "valorant_gui.h"
#include "valorant_hud.h"
#include "plugins.h"

#include <usercmd.h>
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_opengl2.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <GL/gl.h>

#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static bool g_bMenuOpen = false;
static bool g_bImGuiInitialized = false;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static float g_flCurrentScale = 1.0f;

struct EnumWndData
{
	DWORD dwProcessId;
	HWND hWnd;
};

static BOOL CALLBACK EnumWindowsCallback(HWND hWnd, LPARAM lParam)
{
	EnumWndData* pData = (EnumWndData*)lParam;
	DWORD dwProcId = 0;
	GetWindowThreadProcessId(hWnd, &dwProcId);
	if (dwProcId == pData->dwProcessId)
	{
		char className[256];
		if (GetClassNameA(hWnd, className, sizeof(className)))
		{
			if (strstr(className, "Valve001") || strstr(className, "SDL_app") || strstr(className, "Half-Life"))
			{
				pData->hWnd = hWnd;
				return FALSE;
			}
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

	HWND hVal = FindWindowA("Valve001", NULL);
	if (hVal) return hVal;

	HWND hSDL = FindWindowA("SDL_app", NULL);
	if (hSDL) return hSDL;

	return NULL;
}

static LRESULT CALLBACK Valorant_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	bool bActiveModal = g_bMenuOpen || ValorantHUD_IsScoreboardCursorActive() || ValorantMapVote_IsCursorActive();
	if (bActiveModal)
	{
		ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam);

		// Handle ESC to close menu, all-time scoreboard, or preview map vote
		if (msg == WM_KEYDOWN && wParam == VK_ESCAPE)
		{
			if (g_bMenuOpen)
				ValorantGUI_Close();
			if (ValorantHUD_IsAllTimeScoreboardOpen())
				ValorantHUD_CloseAllTimeScoreboard();
			if (ValorantMapVote_IsPreview())
				ValorantMapVote_CancelPreview();
			return 1;
		}

		// Handle direct 1/2/3 number keys for post-endscreen map vote (since WM_KEYDOWN is swallowed here)
		if (msg == WM_KEYDOWN && !g_bMenuOpen && ValorantMapVote_IsCursorActive())
		{
			if (wParam == '1' || wParam == VK_NUMPAD1) { ValorantMapVote_CastVote(0); return 1; }
			if (wParam == '2' || wParam == VK_NUMPAD2) { ValorantMapVote_CastVote(1); return 1; }
			if (wParam == '3' || wParam == VK_NUMPAD3) { ValorantMapVote_CastVote(2); return 1; }
		}

		// Swallow game mouse and keyboard inputs
		switch (msg)
		{
		case WM_LBUTTONDOWN: case WM_LBUTTONUP:
		case WM_RBUTTONDOWN: case WM_RBUTTONUP:
		case WM_MBUTTONDOWN: case WM_MBUTTONUP:
		case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
		case WM_MOUSEMOVE:
			return 1;
		case WM_KEYDOWN: case WM_KEYUP:
		case WM_CHAR:
			return 1;
		}
	}

	if (g_pfnOrigWndProc)
		return CallWindowProc(g_pfnOrigWndProc, hWnd, msg, wParam, lParam);

	return DefWindowProc(hWnd, msg, wParam, lParam);
}

static void SetupValorantTheme(float scale)
{
	ImGuiStyle& style = ImGui::GetStyle();
	style.WindowRounding = 8.0f * scale;
	style.FrameRounding = 5.0f * scale;
	style.PopupRounding = 6.0f * scale;
	style.ScrollbarRounding = 6.0f * scale;
	style.GrabRounding = 4.0f * scale;
	style.TabRounding = 6.0f * scale;

	style.WindowPadding = ImVec2(16.0f * scale, 16.0f * scale);
	style.FramePadding = ImVec2(10.0f * scale, 6.0f * scale);
	style.ItemSpacing = ImVec2(10.0f * scale, 8.0f * scale);
	style.ItemInnerSpacing = ImVec2(6.0f * scale, 4.0f * scale);

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_WindowBg]             = ImVec4(0.08f, 0.09f, 0.14f, 0.94f);
	colors[ImGuiCol_Border]               = ImVec4(1.00f, 0.68f, 0.79f, 0.65f); // Candy Pink
	colors[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
	colors[ImGuiCol_FrameBg]              = ImVec4(0.12f, 0.14f, 0.22f, 0.85f);
	colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.20f, 0.22f, 0.32f, 0.90f);
	colors[ImGuiCol_FrameBgActive]        = ImVec4(0.28f, 0.30f, 0.42f, 1.00f);
	colors[ImGuiCol_TitleBg]              = ImVec4(0.12f, 0.14f, 0.20f, 1.00f);
	colors[ImGuiCol_TitleBgActive]        = ImVec4(0.18f, 0.16f, 0.26f, 1.00f);
	colors[ImGuiCol_CheckMark]            = ImVec4(1.00f, 0.68f, 0.79f, 1.00f); // Pink
	colors[ImGuiCol_SliderGrab]           = ImVec4(1.00f, 0.68f, 0.79f, 0.90f);
	colors[ImGuiCol_SliderGrabActive]     = ImVec4(1.00f, 0.82f, 0.89f, 1.00f);
	colors[ImGuiCol_Button]               = ImVec4(0.18f, 0.20f, 0.30f, 0.85f);
	colors[ImGuiCol_ButtonHovered]        = ImVec4(0.95f, 0.55f, 0.70f, 0.80f); // Pink hover
	colors[ImGuiCol_ButtonActive]         = ImVec4(0.85f, 0.45f, 0.60f, 1.00f);
	colors[ImGuiCol_Header]               = ImVec4(0.22f, 0.24f, 0.34f, 0.80f);
	colors[ImGuiCol_HeaderHovered]        = ImVec4(0.95f, 0.55f, 0.70f, 0.70f);
	colors[ImGuiCol_HeaderActive]         = ImVec4(0.85f, 0.45f, 0.60f, 0.90f);
	colors[ImGuiCol_Text]                 = ImVec4(0.96f, 0.96f, 0.98f, 1.00f);
	colors[ImGuiCol_TextDisabled]         = ImVec4(0.55f, 0.58f, 0.65f, 1.00f);
}

void ValorantGUI_Init(void)
{
}

void ValorantGUI_VidInit(void)
{
	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	float scale = (float)scrinfo.iHeight / 1080.0f;
	if (scale < 0.6f) scale = 0.6f;
	g_flCurrentScale = scale;

	if (!g_bImGuiInitialized)
	{
		g_hGameWnd = FindGameWindow();
		if (g_hGameWnd)
		{
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			SetupValorantTheme(scale);
			ImGui_ImplWin32_Init(g_hGameWnd);
			ImGui_ImplOpenGL2_Init();

			g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)Valorant_WndProc);
			g_bImGuiInitialized = true;
			gEngfuncs.Con_Printf("[ValorantHUD] Settings Menu initialized (Scale: %.2fx)! Press F6 or type 'vh_menu' to open.\n", scale);
		}
	}
	else
	{
		SetupValorantTheme(scale);
	}
}

void ValorantGUI_Shutdown(void)
{
	if (g_bImGuiInitialized)
	{
		if (g_pfnOrigWndProc && g_hGameWnd)
		{
			SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)g_pfnOrigWndProc);
			g_pfnOrigWndProc = NULL;
		}
		ImGui_ImplOpenGL2_Shutdown();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();
		g_bImGuiInitialized = false;
	}
}

void ValorantGUI_Open(void)
{
	g_bMenuOpen = true;
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\nhideconsole\n");
}

void ValorantGUI_Close(void)
{
	if (!g_bMenuOpen)
		return;

	g_bMenuOpen = false;
	ValorantHUD_SaveConfig();
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
}

bool ValorantGUI_IsOpen(void)
{
	return g_bMenuOpen;
}

int ValorantGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	int hotkey = vh_menu_key ? (int)vh_menu_key->value : 117; // VK_F6
	if (down && (keynum == hotkey || keynum == VK_F6 || keynum == VK_INSERT))
	{
		if (g_bMenuOpen)
			ValorantGUI_Close();
		else
			ValorantGUI_Open();
		return 1;
	}

	if (g_bMenuOpen && down && keynum == 27) // Escape
	{
		ValorantGUI_Close();
		return 1;
	}

	return g_bMenuOpen ? 1 : 0;
}

void ValorantGUI_MouseEvent(int mstate)
{
}

void ValorantGUI_Accumulate(void)
{
}

void ValorantGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (g_bMenuOpen && cmd)
	{
		memset(cmd, 0, sizeof(*cmd));
		gEngfuncs.GetViewAngles(cmd->viewangles);
	}
}

HWND ValorantGUI_GetGameWindow(void)
{
	return g_hGameWnd;
}

void ValorantGUI_Render(float time)
{
	if (!g_bMenuOpen)
		return;

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	float scale = (vh_scale && vh_scale->value > 0.1f) ? vh_scale->value : ((float)scrinfo.iHeight / 1080.0f);
	if (scale < 0.6f) scale = 0.6f;

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);

	SetCursor(LoadCursor(NULL, IDC_ARROW));

	float winW = 560.0f * scale;
	float winH = 580.0f * scale;
	ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowPos(ImVec2((scrinfo.iWidth - winW) * 0.5f, (scrinfo.iHeight - winH) * 0.5f), ImGuiCond_FirstUseEver);

	if (ImGui::Begin("Valorant Candy Ribbon HUD - Settings [F6]", &g_bMenuOpen, ImGuiWindowFlags_NoCollapse))
	{
		ImGui::TextColored(ImVec4(1.0f, 0.68f, 0.79f, 1.0f), "VALORANT CANDY RIBBON OVERLAY (1:1 HUD)");
		ImGui::Separator();
		ImGui::Spacing();

		// Master toggles
		bool bEnable = (vh_enable && vh_enable->value > 0.0f);
		if (ImGui::Checkbox("Enable Valorant HUD", &bEnable))
		{
			gEngfuncs.Cvar_SetValue("vh_enable", bEnable ? 1.0f : 0.0f);
		}

		ImGui::SameLine();
		bool bHideDef = (vh_hide_default && vh_hide_default->value > 0.0f);
		if (ImGui::Checkbox("Auto-Hide Default CS 1.6 HUD", &bHideDef))
		{
			gEngfuncs.Cvar_SetValue("vh_hide_default", bHideDef ? 1.0f : 0.0f);
		}

		bool bMenuOver = (vh_menu_override && vh_menu_override->value > 0.0f);
		if (ImGui::Checkbox("Разрешить показ боковых меню модов (AMXX / CSDM)", &bMenuOver))
		{
			gEngfuncs.Cvar_SetValue("vh_menu_override", bMenuOver ? 1.0f : 0.0f);
		}

		bool bDmTopBar = (vh_dm_topbar && vh_dm_topbar->value > 0.0f);
		if (ImGui::Checkbox("Полоса Deathmatch (Топ-10 игроков и аватарки Steam)", &bDmTopBar))
		{
			gEngfuncs.Cvar_SetValue("vh_dm_topbar", bDmTopBar ? 1.0f : 0.0f);
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		// Layout & Positioning (Ammo X Offset)
		if (ImGui::CollapsingHeader("Позиция правого блока (Оружие / Патроны)", ImGuiTreeNodeFlags_DefaultOpen))
		{
			float curOffX = vh_ammo_offset_x ? vh_ammo_offset_x->value : 0.0f;
			if (ImGui::SliderFloat("Смещение влево по X", &curOffX, 0.0f, 600.0f, "%.0f px"))
			{
				gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", curOffX);
			}

			if (ImGui::Button("По умолчанию (0 px)"))
			{
				gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", 0.0f);
			}
			ImGui::SameLine();
			if (ImGui::Button("Левее графика фреймтайма (280 px)"))
			{
				gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", 280.0f);
			}
			ImGui::SameLine();
			if (ImGui::Button("Широкий отступ (350 px)"))
			{
				gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", 350.0f);
			}
			ImGui::TextDisabled("Сдвигает интерфейс патронов и денег левее, чтобы не перекрывать график фреймтайма.");
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		// Scale Slider
		float curScale = vh_scale ? vh_scale->value : 1.0f;
		if (ImGui::SliderFloat("HUD Scale", &curScale, 0.6f, 2.0f, "%.2fx"))
		{
			gEngfuncs.Cvar_SetValue("vh_scale", curScale);
		}
		if (ImGui::Button("Reset to Auto-DPI Scale"))
		{
			float autoScale = (float)scrinfo.iHeight / 1080.0f;
			gEngfuncs.Cvar_SetValue("vh_scale", autoScale);
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		// Minimap / Radar Section
		if (ImGui::CollapsingHeader("1. Circular Minimap / Radar", ImGuiTreeNodeFlags_DefaultOpen))
		{
			bool bMini = (vh_minimap && vh_minimap->value > 0.0f);
			if (ImGui::Checkbox("Show Circular Minimap", &bMini))
			{
				gEngfuncs.Cvar_SetValue("vh_minimap", bMini ? 1.0f : 0.0f);
			}

			float miniSize = vh_minimap_size ? vh_minimap_size->value : 115.0f;
			if (ImGui::SliderFloat("Radar Radius", &miniSize, 80.0f, 160.0f, "%.0f px"))
			{
				gEngfuncs.Cvar_SetValue("vh_minimap_size", miniSize);
			}

			float miniZoom = vh_minimap_zoom ? vh_minimap_zoom->value : 1.0f;
			if (ImGui::SliderFloat("Radar Zoom", &miniZoom, 0.5f, 2.5f, "%.1fx"))
			{
				gEngfuncs.Cvar_SetValue("vh_minimap_zoom", miniZoom);
			}
		}

		// Colors & Theme Section
		if (ImGui::CollapsingHeader("2. Candy Colors & Palette", ImGuiTreeNodeFlags_DefaultOpen))
		{
			float pinkCol[3] = {
				(vh_pink_r ? vh_pink_r->value : 255.0f) / 255.0f,
				(vh_pink_g ? vh_pink_g->value : 174.0f) / 255.0f,
				(vh_pink_b ? vh_pink_b->value : 201.0f) / 255.0f
			};
			if (ImGui::ColorEdit3("Ribbon Pink", pinkCol))
			{
				gEngfuncs.Cvar_SetValue("vh_pink_r", pinkCol[0] * 255.0f);
				gEngfuncs.Cvar_SetValue("vh_pink_g", pinkCol[1] * 255.0f);
				gEngfuncs.Cvar_SetValue("vh_pink_b", pinkCol[2] * 255.0f);
			}

			float accentCol[3] = {
				(vh_accent_r ? vh_accent_r->value : 0.0f) / 255.0f,
				(vh_accent_g ? vh_accent_g->value : 245.0f) / 255.0f,
				(vh_accent_b ? vh_accent_b->value : 212.0f) / 255.0f
			};
			if (ImGui::ColorEdit3("Health Cyan Accent", accentCol))
			{
				gEngfuncs.Cvar_SetValue("vh_accent_r", accentCol[0] * 255.0f);
				gEngfuncs.Cvar_SetValue("vh_accent_g", accentCol[1] * 255.0f);
				gEngfuncs.Cvar_SetValue("vh_accent_b", accentCol[2] * 255.0f);
			}

			ImGui::Spacing();
			ImGui::Text("Quick Themes:");
			if (ImGui::Button("Candy Pink (Default)"))
			{
				gEngfuncs.Cvar_SetValue("vh_pink_r", 255);
				gEngfuncs.Cvar_SetValue("vh_pink_g", 174);
				gEngfuncs.Cvar_SetValue("vh_pink_b", 201);
				gEngfuncs.Cvar_SetValue("vh_accent_r", 0);
				gEngfuncs.Cvar_SetValue("vh_accent_g", 245);
				gEngfuncs.Cvar_SetValue("vh_accent_b", 212);
			}
			ImGui::SameLine();
			if (ImGui::Button("Cherry Blossom"))
			{
				gEngfuncs.Cvar_SetValue("vh_pink_r", 255);
				gEngfuncs.Cvar_SetValue("vh_pink_g", 140);
				gEngfuncs.Cvar_SetValue("vh_pink_b", 180);
				gEngfuncs.Cvar_SetValue("vh_accent_r", 255);
				gEngfuncs.Cvar_SetValue("vh_accent_g", 182);
				gEngfuncs.Cvar_SetValue("vh_accent_b", 193);
			}
			ImGui::SameLine();
			if (ImGui::Button("Soft Violet"))
			{
				gEngfuncs.Cvar_SetValue("vh_pink_r", 220);
				gEngfuncs.Cvar_SetValue("vh_pink_g", 160);
				gEngfuncs.Cvar_SetValue("vh_pink_b", 255);
				gEngfuncs.Cvar_SetValue("vh_accent_r", 140);
				gEngfuncs.Cvar_SetValue("vh_accent_g", 230);
				gEngfuncs.Cvar_SetValue("vh_accent_b", 255);
			}
		}

		// Killfeed & Test Buttons
		if (ImGui::CollapsingHeader("3. Testing & Feedback", ImGuiTreeNodeFlags_DefaultOpen))
		{
			bool bKill = (vh_killfeed && vh_killfeed->value > 0.0f);
			if (ImGui::Checkbox("Valorant Killfeed", &bKill))
			{
				gEngfuncs.Cvar_SetValue("vh_killfeed", bKill ? 1.0f : 0.0f);
			}

			ImGui::SameLine();
			bool bRep = (vh_combatreport && vh_combatreport->value > 0.0f);
			if (ImGui::Checkbox("Death Combat Report (Карточка урона)", &bRep))
			{
				gEngfuncs.Cvar_SetValue("vh_combatreport", bRep ? 1.0f : 0.0f);
			}

			if (!vh_combatreport_time && gEngfuncs.pfnGetCvarPointer)
				vh_combatreport_time = gEngfuncs.pfnGetCvarPointer("vh_combatreport_time");
			float repTime = (vh_combatreport_time && vh_combatreport_time->value > 0.5f) ? vh_combatreport_time->value : 6.0f;
			if (ImGui::SliderFloat("Combat Report Duration", &repTime, 2.0f, 10.0f, "%.1f sec"))
			{
				gEngfuncs.Cvar_SetValue("vh_combatreport_time", repTime);
			}

			ImGui::Spacing();
			if (ImGui::Button("Test HP / Damage"))
			{
				gEngfuncs.pfnClientCmd("vh_test_dmg\n");
			}
			ImGui::SameLine();
			if (ImGui::Button("Test Kill Notice"))
			{
				gEngfuncs.pfnClientCmd("vh_test_kill\n");
			}
			ImGui::SameLine();
			if (ImGui::Button("Test Combat Report"))
			{
				gEngfuncs.pfnClientCmd("vh_test_report\n");
			}
			ImGui::SameLine();
			if (ImGui::Button("Toggle C4 Plant"))
			{
				g_HUDState.bombPlanted = !g_HUDState.bombPlanted;
			}
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		if (ImGui::Button("💾 Сохранить настройки интерфейса", ImVec2(-1, 30.0f * scale)))
		{
			ValorantHUD_SaveConfig();
		}

		if (ImGui::Button("Close Menu [ESC]", ImVec2(-1, 32.0f * scale)))
		{
			ValorantGUI_Close();
		}
	}
	ImGui::End();
}
