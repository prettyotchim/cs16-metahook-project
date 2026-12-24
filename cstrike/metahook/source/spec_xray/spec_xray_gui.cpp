#include "spec_xray_gui.h"
#include "spec_xray.h"
#include "plugins.h"

#include <com_model.h>
#include <studio.h>
#include <usercmd.h>

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_opengl2.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <GL/gl.h>

#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

// Forward declaration of ImGui Win32 message handler
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Settings state
struct XRaySettingsData
{
	bool enable;
	bool test_mode_all;       // 1 = Spec only, 2 = Everyone / Testing
	bool unblock_pvs;         // 0 = off, 1 = patch mp.dll PVS
	int  box;                 // 0=off, 1=on
	int  box_style;           // 0=3D Box, 1=CS2 Corners, 2=Full Rect, 3=Glow Corners
	int  corner_len;          // 15 - 50 %
	float thickness;          // 0.4 - 4.0 px
	int  fill_alpha;          // 0 - 80
	bool sight_line;          // 3D sight line forward
	bool name;
	bool avatar;              // Steam avatar in badge
	int  health;              // 0=off, 1=left bar, 2=box fill, 3=both
	int  hp_fill_alpha;       // 5 - 80 %
	bool health_num;          // HP number in badge
	bool distance;            // Distance in meters
	bool snaplines;
	bool rays;                // Dynamic rays to enemies
	bool team_rays;           // Dynamic rays to teammates
	bool rays_human_pink;     // Start rays to humans with pink
	int  head;                // 0=off, 1=hitbox+glow, 2=hitbox, 3=glow, 4=dot
	bool head_custom_color;   // Independent custom head hitbox color
	int  head_r, head_g, head_b;// Custom head RGB
	bool skeleton;            // Studio bone skeleton
	float skeleton_thick;     // 0.3 - 3.0 px
	int  skeleton_alpha;      // 0 = inherit overlay alpha, or 10 - 255
	bool common_color;        // true = single color for all, false = separate T/CT
	int  cr, cg, cb;          // Common color (0, 220, 255)
	int  tr, tg, tb;          // Terrorist color
	int  ctr, ctg, ctb;       // CT color
	int  alpha;               // 30 - 255
	int  fade_dist;           // 0=off, 30-200m
	int  menu_key;            // Hotkey (VK_F5)
	int  menu_key_mods;       // Modifiers
	bool glow;                // Enemy glow on/off
	bool glow_vis_only;       // Only when NOT behind wall
	int  glow_style;          // 0=Aura, 1=Model Shell, 2=Full
	float glow_power;         // 0.5 - 5.0
	int  glow_r, glow_g, glow_b; // Glow RGB
	bool glow_team_col;       // Inherit team color

	// Third-Person Mode Settings
	bool  tp_enable;          // Master 3rd-person toggle
	int   tp_dist;            // Camera distance (30..220, default 85)
	int   tp_right;           // Shoulder offset magnitude (0..60, default 18)
	int   tp_up;              // Height offset (-25..55, default 10)
	int   tp_shoulder;        // 0=Right, 1=Left, 2=Center
	bool  tp_aim_converge;    // Parallax raycast aim convergence + MoveFix
	bool  tp_collision;       // Wall/corner camera collision protection
	bool  tp_smooth;          // Smooth camera position transitions
	int   tp_smooth_speed;    // Smoothing speed (5..40, default 18)
	bool  tp_auto_scope;      // Auto 1st-person when zoomed in with scope
	int   tp_model_alpha;     // Base player model opacity (20..255, default 255)
	bool  tp_close_fade;      // Auto fade model when camera pushed close by wall
	bool  tp_pitch_anim;      // Sync local player upper-body pitch & yaw with live aim
	int   tp_laser;           // 0=Off, 1=3D Laser, 2=Aim Dot, 3=Laser + Dot
	int   tp_laser_r, tp_laser_g, tp_laser_b; // Laser RGB
	int   tp_key;             // Quick toggle hotkey VK (default 'E' = 69)
	int   tp_key_mods;        // Modifiers
	int   tp_swap_key;        // Shoulder swap hotkey VK (default 'H' = 72)
	int   tp_swap_key_mods;   // Modifiers
};

static XRaySettingsData g_Settings = {
	true,                     // enable
	true,                     // test_mode_all (spec_xray 2 for convenient testing & spectating)
	true,                     // unblock_pvs (remove engine PVS culling)
	1,                        // box on
	0,                        // box_style (0 = 3D Box)
	28,                       // corner_len %
	1.6f,                     // thickness px (delicate esports standard)
	0,                        // fill_alpha (clean transparent)
	true,                     // sight_line
	true,                     // name
	true,                     // avatar
	1,                        // health (1 = left bar)
	25,                       // hp_fill_alpha (25%)
	true,                     // health_num
	true,                     // distance
	false,                    // snaplines
	false,                    // rays (dynamic enemy rays off by default)
	false,                    // team_rays (dynamic teammate rays off by default)
	false,                    // rays_human_pink (off by default)
	1,                        // head (hitbox+glow)
	false,                    // head_custom_color (off by default: inherits team/common)
	255, 215, 0,              // head_r, head_g, head_b (Gold)
	true,                     // skeleton (true by default)
	1.0f,                     // skeleton_thick (1.0px delicate)
	0,                        // skeleton_alpha (0 = inherit)
	true,                     // common_color (true by default)
	0, 220, 255,              // cr, cg, cb (Cyan)
	235, 125, 35,             // T amber
	45, 155, 245,             // CT sapphire
	225,                      // alpha
	0,                        // fade_dist
	0,                        // menu_key (0 = disabled, managed by master_menu)
	0,                        // mods
	true,                     // glow (enabled)
	true,                     // glow_vis_only (visible only / not behind wall)
	0,                        // glow_style (0 = Neon Aura)
	2.0f,                     // glow_power (2.0x)
	255, 45, 45,              // glow_r, glow_g, glow_b (Neon Crimson Red)
	false,                    // glow_team_col (custom color by default)

	// Third-Person Mode Defaults
	false,                    // tp_enable
	85,                       // tp_dist
	18,                       // tp_right
	10,                       // tp_up
	0,                        // tp_shoulder (0 = Right shoulder)
	true,                     // tp_aim_converge
	true,                     // tp_collision
	true,                     // tp_smooth
	18,                       // tp_smooth_speed
	true,                     // tp_auto_scope
	255,                      // tp_model_alpha
	true,                     // tp_close_fade
	true,                     // tp_pitch_anim
	0,                        // tp_laser (0 = off)
	0, 255, 140,              // tp_laser_r, tp_laser_g, tp_laser_b
	'E',                      // tp_key ('E' = 69)
	0,                        // tp_key_mods
	'H',                      // tp_swap_key ('H' = 72)
	0                         // tp_swap_key_mods
};

static bool g_bMenuOpen = false;
static bool g_bImGuiInitialized = false;
static ImGuiContext* g_pImGuiContext = NULL;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static bool g_bWaitingForKey = false;
static int  g_iWaitingForKeyTarget = 0; // 0=none, 1=menu_key, 2=tp_key, 3=tp_swap_key
static int  g_iPreviewBgType = 0; // 0=Dark, 1=Dust2, 2=Mirage Sky, 3=Grid
static int  g_iPreviewTeam = 1;   // 1=T, 2=CT
static float g_flPreviewYaw = 145.0f; // 3D turntable yaw angle
static float g_flPreviewCamDist = 125.0f; // 3D camera distance (zoom)
static int   g_iPreviewAnimMode = 0; // 0=Idle (Standing), 1=Walk, 2=Run
static int   g_iPreviewModelChoice = 0; // 0 = Auto by team, 1..N = default models, N+1 = custom
static char  g_szCustomModelPath[MAX_PATH] = { 0 };
static ImVec2 s_previewCanvasP0(-1.0f, -1.0f);
static ImVec2 s_previewCanvasP1(-1.0f, -1.0f);
static bool   s_bPreviewCanvasHovered = false;

// DPI Scaling & Fonts
static float g_flCurrentScale = 1.0f;
static ImFont* g_pFontRegular = NULL;
static ImFont* g_pFontBold = NULL;
static ImFont* g_pFontSmall = NULL;
static ImFont* g_pFontSmallBold = NULL;

// Window Finder using process ID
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
		char className[128] = { 0 };
		GetClassNameA(hWnd, className, sizeof(className));
		if (strcmp(className, "Valve001") == 0 || strcmp(className, "SDL_app") == 0)
		{
			pData->hWnd = hWnd;
			return FALSE;
		}
		if (!pData->hWnd)
		{
			pData->hWnd = hWnd;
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

	return GetActiveWindow();
}

static void FormatKeyName(int vk, int mods, char *out, size_t outSize)
{
	if (vk <= 0)
	{
		snprintf(out, outSize, "Отключена");
		return;
	}

	char modPart[64] = { 0 };
	if (mods & 1) strcat(modPart, "Ctrl + ");
	if (mods & 2) strcat(modPart, "Shift + ");
	if (mods & 4) strcat(modPart, "Alt + ");

	const char* keyName = NULL;
	switch (vk)
	{
	case VK_F1: keyName = "F1"; break;
	case VK_F2: keyName = "F2"; break;
	case VK_F3: keyName = "F3"; break;
	case VK_F4: keyName = "F4"; break;
	case VK_F5: keyName = "F5"; break;
	case VK_F6: keyName = "F6"; break;
	case VK_F7: keyName = "F7"; break;
	case VK_F8: keyName = "F8"; break;
	case VK_F9: keyName = "F9"; break;
	case VK_F10: keyName = "F10"; break;
	case VK_F11: keyName = "F11"; break;
	case VK_F12: keyName = "F12"; break;
	case VK_INSERT: keyName = "Insert"; break;
	case VK_DELETE: keyName = "Delete"; break;
	case VK_HOME: keyName = "Home"; break;
	case VK_END: keyName = "End"; break;
	case VK_PRIOR: keyName = "Page Up"; break;
	case VK_NEXT: keyName = "Page Down"; break;
	case VK_TAB: keyName = "Tab"; break;
	case VK_CAPITAL: keyName = "Caps Lock"; break;
	case VK_SPACE: keyName = "Space"; break;
	case VK_OEM_3: keyName = "` (~ / Tilde)"; break;
	case VK_OEM_MINUS: keyName = "-"; break;
	case VK_OEM_PLUS: keyName = "="; break;
	case VK_MBUTTON: keyName = "Mouse 3 (Колесо)"; break;
	case VK_XBUTTON1: keyName = "Mouse 4"; break;
	case VK_XBUTTON2: keyName = "Mouse 5"; break;
	}

	char singleChar[16] = { 0 };
	if (!keyName)
	{
		if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
		{
			singleChar[0] = (char)vk;
			singleChar[1] = '\0';
			keyName = singleChar;
		}
		else
		{
			UINT scanCode = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
			char keyBuf[64] = { 0 };
			if (scanCode && GetKeyNameTextA(scanCode << 16, keyBuf, sizeof(keyBuf)) > 0)
				keyName = keyBuf;
			else
			{
				snprintf(singleChar, sizeof(singleChar), "VK_%d", vk);
				keyName = singleChar;
			}
		}
	}

	snprintf(out, outSize, "%s%s", modPart, keyName);
}

static bool CheckMenuHotkey(WPARAM vk)
{
	if (g_Settings.menu_key <= 0)
		return false; // Hotkey disabled, managed by master_menu

	int requiredMods = g_Settings.menu_key_mods;
	bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
	bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
	bool altDown = (GetKeyState(VK_MENU) & 0x8000) != 0;

	if ((requiredMods & 1) && !ctrlDown) return false;
	if (!(requiredMods & 1) && ctrlDown) return false;
	if ((requiredMods & 2) && !shiftDown) return false;
	if (!(requiredMods & 2) && shiftDown) return false;
	if ((requiredMods & 4) && !altDown) return false;
	if (!(requiredMods & 4) && altDown) return false;

	return (vk == (WPARAM)g_Settings.menu_key);
}

static void AssignBoundHotkey(int vk, int mods)
{
	if (g_iWaitingForKeyTarget == 2)
	{
		g_Settings.tp_key = vk;
		g_Settings.tp_key_mods = mods;
	}
	else if (g_iWaitingForKeyTarget == 3)
	{
		g_Settings.tp_swap_key = vk;
		g_Settings.tp_swap_key_mods = mods;
	}
	else
	{
		g_Settings.menu_key = vk;
		g_Settings.menu_key_mods = mods;
	}
	g_bWaitingForKey = false;
	g_iWaitingForKeyTarget = 0;
	SpecXRayGUI_SyncUIToCVars();
	SpecXRayGUI_SaveConfig();
}

// Hooked Window Procedure
static LRESULT CALLBACK SpecXRay_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (g_pImGuiContext)
		ImGui::SetCurrentContext(g_pImGuiContext);

	if (g_bWaitingForKey || g_iWaitingForKeyTarget != 0)
	{
		if (msg == WM_MBUTTONDOWN && g_iWaitingForKeyTarget >= 2)
		{
			AssignBoundHotkey(VK_MBUTTON, 0);
			return 0;
		}
		if (msg == WM_XBUTTONDOWN && g_iWaitingForKeyTarget >= 2)
		{
			int xbtn = GET_XBUTTON_WPARAM(wParam);
			AssignBoundHotkey((xbtn == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2, 0);
			return 0;
		}
		if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			if (wParam == VK_ESCAPE)
			{
				g_bWaitingForKey = false;
				g_iWaitingForKeyTarget = 0;
				return 0;
			}

			if (wParam != VK_CONTROL && wParam != VK_LCONTROL && wParam != VK_RCONTROL &&
				wParam != VK_SHIFT && wParam != VK_LSHIFT && wParam != VK_RSHIFT &&
				wParam != VK_MENU && wParam != VK_LMENU && wParam != VK_RMENU)
			{
				int mods = 0;
				if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) mods |= 1;
				if ((GetKeyState(VK_SHIFT) & 0x8000) != 0)   mods |= 2;
				if ((GetKeyState(VK_MENU) & 0x8000) != 0)    mods |= 4;

				AssignBoundHotkey((int)wParam, mods);
				return 0;
			}
			return 0;
		}
		if (msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_CHAR)
			return 0;
	}

	if (g_bMenuOpen)
	{
		if (msg == WM_MOUSEWHEEL)
		{
			POINT pt;
			pt.x = GET_X_LPARAM(lParam);
			pt.y = GET_Y_LPARAM(lParam);
			ScreenToClient(hWnd, &pt);

			if (pt.x >= s_previewCanvasP0.x && pt.x <= s_previewCanvasP1.x &&
			    pt.y >= s_previewCanvasP0.y && pt.y <= s_previewCanvasP1.y &&
			    s_previewCanvasP0.y < s_previewCanvasP1.y)
			{
				short zDelta = GET_WHEEL_DELTA_WPARAM(wParam);
				float wheel = (float)zDelta / (float)WHEEL_DELTA;
				g_flPreviewCamDist -= wheel * 6.0f;
				if (g_flPreviewCamDist < 70.0f) g_flPreviewCamDist = 70.0f;
				if (g_flPreviewCamDist > 190.0f) g_flPreviewCamDist = 190.0f;
				return 0; // Handled directly; do not pass to ImGui to prevent RightPreviewPanel from scrolling
			}
		}

		ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam);

		switch (msg)
		{
		case WM_LBUTTONDOWN:
		case WM_LBUTTONUP:
		case WM_RBUTTONDOWN:
		case WM_RBUTTONUP:
		case WM_MBUTTONDOWN:
		case WM_MBUTTONUP:
		case WM_XBUTTONDOWN:
		case WM_XBUTTONUP:
		case WM_MOUSEWHEEL:
		case WM_MOUSEHWHEEL:
		case WM_MOUSEMOVE:
			return 0;

		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (CheckMenuHotkey(wParam))
			{
				SpecXRayGUI_Toggle();
				return 0;
			}
			if (wParam == VK_ESCAPE)
			{
				SpecXRayGUI_Close();
				return 0;
			}
			return 0;

		case WM_KEYUP:
		case WM_SYSKEYUP:
		case WM_CHAR:
			return 0;
		}
	}
	else
	{
		if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			if (CheckMenuHotkey(wParam))
			{
				SpecXRayGUI_Toggle();
				return 0;
			}
		}
	}

	if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)SpecXRay_WndProc)
		return CallWindowProc(g_pfnOrigWndProc, hWnd, msg, wParam, lParam);

	return DefWindowProc(hWnd, msg, wParam, lParam);
}

// Tournament Obsidian Theme with Accent Blue/Amber
static void SetupModernTheme(float scale)
{
	ImGuiStyle& style = ImGui::GetStyle();
	style = ImGuiStyle();

	style.WindowRounding    = 8.0f * scale;
	style.ChildRounding     = 6.0f * scale;
	style.FrameRounding     = 5.0f * scale;
	style.PopupRounding     = 6.0f * scale;
	style.ScrollbarRounding = 5.0f * scale;
	style.GrabRounding      = 4.0f * scale;
	style.TabRounding       = 5.0f * scale;

	style.WindowBorderSize  = 1.0f;
	style.FrameBorderSize   = 1.0f;
	style.PopupBorderSize   = 1.0f;
	style.ChildBorderSize   = 1.0f;

	style.WindowPadding     = ImVec2(12.0f * scale, 12.0f * scale);
	style.FramePadding      = ImVec2(8.0f * scale, 5.0f * scale);
	style.ItemSpacing       = ImVec2(8.0f * scale, 7.0f * scale);
	style.ItemInnerSpacing  = ImVec2(6.0f * scale, 5.0f * scale);
	style.ScrollbarSize     = 12.0f * scale;

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_WindowBg]          = ImVec4(0.07f, 0.09f, 0.13f, 0.98f);
	colors[ImGuiCol_ChildBg]           = ImVec4(0.10f, 0.13f, 0.18f, 0.70f);
	colors[ImGuiCol_PopupBg]           = ImVec4(0.08f, 0.11f, 0.16f, 0.98f);
	colors[ImGuiCol_Border]            = ImVec4(0.18f, 0.25f, 0.35f, 0.75f);
	colors[ImGuiCol_BorderShadow]      = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

	colors[ImGuiCol_TitleBg]           = ImVec4(0.06f, 0.08f, 0.11f, 1.00f);
	colors[ImGuiCol_TitleBgActive]     = ImVec4(0.09f, 0.13f, 0.19f, 1.00f);
	colors[ImGuiCol_TitleBgCollapsed]  = ImVec4(0.06f, 0.08f, 0.11f, 0.80f);

	colors[ImGuiCol_Text]              = ImVec4(0.95f, 0.97f, 1.00f, 1.00f);
	colors[ImGuiCol_TextDisabled]      = ImVec4(0.55f, 0.62f, 0.70f, 1.00f);

	colors[ImGuiCol_FrameBg]           = ImVec4(0.13f, 0.17f, 0.24f, 0.90f);
	colors[ImGuiCol_FrameBgHovered]    = ImVec4(0.17f, 0.23f, 0.33f, 1.00f);
	colors[ImGuiCol_FrameBgActive]     = ImVec4(0.21f, 0.29f, 0.40f, 1.00f);

	colors[ImGuiCol_Button]            = ImVec4(0.14f, 0.20f, 0.29f, 0.95f);
	colors[ImGuiCol_ButtonHovered]     = ImVec4(0.00f, 0.55f, 0.88f, 0.85f);
	colors[ImGuiCol_ButtonActive]      = ImVec4(0.00f, 0.45f, 0.75f, 1.00f);

	colors[ImGuiCol_SliderGrab]        = ImVec4(0.00f, 0.75f, 1.00f, 1.00f);
	colors[ImGuiCol_SliderGrabActive]  = ImVec4(0.25f, 0.85f, 1.00f, 1.00f);

	colors[ImGuiCol_CheckMark]         = ImVec4(0.10f, 0.90f, 0.50f, 1.00f);

	colors[ImGuiCol_Tab]               = ImVec4(0.10f, 0.14f, 0.20f, 0.90f);
	colors[ImGuiCol_TabHovered]        = ImVec4(0.00f, 0.55f, 0.88f, 0.80f);
	colors[ImGuiCol_TabActive]         = ImVec4(0.00f, 0.48f, 0.80f, 1.00f);

	colors[ImGuiCol_Header]            = ImVec4(0.14f, 0.20f, 0.29f, 0.80f);
	colors[ImGuiCol_HeaderHovered]     = ImVec4(0.00f, 0.55f, 0.88f, 0.80f);
	colors[ImGuiCol_HeaderActive]      = ImVec4(0.00f, 0.48f, 0.78f, 1.00f);

	colors[ImGuiCol_Separator]         = ImVec4(0.18f, 0.25f, 0.35f, 0.65f);
}

static void LoadHighResFonts(float scale)
{
	ImGuiIO& io = ImGui::GetIO();
	io.Fonts->Clear();

	ImFontConfig config;
	config.OversampleH = 2;
	config.OversampleV = 2;
	config.PixelSnapH = true;

	float fontSize = 15.0f * scale;
	float boldSize = 17.0f * scale;
	float smallSize = 11.5f * scale;
	float smallBoldSize = 12.0f * scale;

	g_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontRegular)
		g_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", fontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontRegular)
		g_pFontRegular = io.Fonts->AddFontDefault();

	g_pFontBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", boldSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontBold)
		g_pFontBold = g_pFontRegular;

	// High precision anti-aliased micro fonts for in-game nicknames and distance tags
	g_pFontSmall = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", smallSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSmall)
		g_pFontSmall = g_pFontRegular;

	g_pFontSmallBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", smallBoldSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSmallBold)
		g_pFontSmallBold = g_pFontBold;

	ImGui_ImplOpenGL2_DestroyDeviceObjects();
	ImGui_ImplOpenGL2_CreateDeviceObjects();
}

void SpecXRayGUI_SyncCVarsToUI(void)
{
	cvar_t *c_xray       = gEngfuncs.pfnGetCvarPointer("spec_xray");
	cvar_t *c_box        = gEngfuncs.pfnGetCvarPointer("spec_xray_box");
	cvar_t *c_box_style  = gEngfuncs.pfnGetCvarPointer("spec_xray_box_style");
	cvar_t *c_corner_len = gEngfuncs.pfnGetCvarPointer("spec_xray_corner_len");
	cvar_t *c_thick      = gEngfuncs.pfnGetCvarPointer("spec_xray_thickness");
	cvar_t *c_fill       = gEngfuncs.pfnGetCvarPointer("spec_xray_fill");
	cvar_t *c_sight      = gEngfuncs.pfnGetCvarPointer("spec_xray_sight_line");
	cvar_t *c_name       = gEngfuncs.pfnGetCvarPointer("spec_xray_name");
	cvar_t *c_hp         = gEngfuncs.pfnGetCvarPointer("spec_xray_health");
	cvar_t *c_hp_fill    = gEngfuncs.pfnGetCvarPointer("spec_xray_hp_fill_alpha");
	cvar_t *c_hp_num     = gEngfuncs.pfnGetCvarPointer("spec_xray_health_num");
	cvar_t *c_avatar     = gEngfuncs.pfnGetCvarPointer("spec_xray_avatar");
	cvar_t *c_dist       = gEngfuncs.pfnGetCvarPointer("spec_xray_distance");
	cvar_t *c_snap       = gEngfuncs.pfnGetCvarPointer("spec_xray_snaplines");
	cvar_t *c_rays       = gEngfuncs.pfnGetCvarPointer("spec_xray_rays");
	cvar_t *c_team_rays  = gEngfuncs.pfnGetCvarPointer("spec_xray_team_rays");
	cvar_t *c_rays_pink  = gEngfuncs.pfnGetCvarPointer("spec_xray_rays_human_pink");
	cvar_t *c_head       = gEngfuncs.pfnGetCvarPointer("spec_xray_head");
	cvar_t *c_head_c     = gEngfuncs.pfnGetCvarPointer("spec_xray_head_custom_color");
	cvar_t *c_head_col   = gEngfuncs.pfnGetCvarPointer("spec_xray_head_color");
	cvar_t *c_skel       = gEngfuncs.pfnGetCvarPointer("spec_xray_skeleton");
	cvar_t *c_skel_th    = gEngfuncs.pfnGetCvarPointer("spec_xray_skeleton_thick");
	cvar_t *c_skel_a     = gEngfuncs.pfnGetCvarPointer("spec_xray_skeleton_alpha");
	cvar_t *c_com_col    = gEngfuncs.pfnGetCvarPointer("spec_xray_common_color");
	cvar_t *c_col        = gEngfuncs.pfnGetCvarPointer("spec_xray_color");
	cvar_t *c_t_col      = gEngfuncs.pfnGetCvarPointer("spec_xray_t_color");
	cvar_t *c_ct_col     = gEngfuncs.pfnGetCvarPointer("spec_xray_ct_color");
	cvar_t *c_alpha      = gEngfuncs.pfnGetCvarPointer("spec_xray_alpha");
	cvar_t *c_fade       = gEngfuncs.pfnGetCvarPointer("spec_xray_fade_dist");
	cvar_t *c_mkey       = gEngfuncs.pfnGetCvarPointer("spec_xray_menu_key");
	cvar_t *c_mkey_mods  = gEngfuncs.pfnGetCvarPointer("spec_xray_menu_key_mods");
	cvar_t *c_pvs        = gEngfuncs.pfnGetCvarPointer("spec_xray_unblock_pvs");
	cvar_t *c_glow       = gEngfuncs.pfnGetCvarPointer("spec_xray_glow");
	cvar_t *c_glow_vis   = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_vis_only");
	cvar_t *c_glow_style = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_style");
	cvar_t *c_glow_power = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_power");
	cvar_t *c_glow_color = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_color");
	cvar_t *c_glow_team  = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_team_col");

	if (c_xray)
	{
		g_Settings.enable = (c_xray->value > 0.0f);
		g_Settings.test_mode_all = (c_xray->value >= 2.0f);
	}
	if (c_pvs)        g_Settings.unblock_pvs = (c_pvs->value > 0.0f);
	if (c_box)        g_Settings.box = (int)c_box->value;
	if (c_box_style)  g_Settings.box_style = (int)c_box_style->value;
	if (c_corner_len) g_Settings.corner_len = (int)c_corner_len->value;
	if (c_thick)      g_Settings.thickness = c_thick->value;
	if (c_fill)       g_Settings.fill_alpha = (int)c_fill->value;
	if (c_sight)      g_Settings.sight_line = (c_sight->value > 0.0f);
	if (c_name)       g_Settings.name = (c_name->value > 0.0f);
	if (c_hp)         g_Settings.health = (int)c_hp->value;
	if (c_hp_fill)    g_Settings.hp_fill_alpha = (int)c_hp_fill->value;
	if (c_hp_num)     g_Settings.health_num = (c_hp_num->value > 0.0f);
	if (c_avatar)     g_Settings.avatar = (c_avatar->value > 0.0f);
	if (c_dist)       g_Settings.distance = (c_dist->value > 0.0f);
	if (c_snap)       g_Settings.snaplines = (c_snap->value > 0.0f);
	if (c_rays)       g_Settings.rays = (c_rays->value > 0.0f);
	if (c_team_rays)  g_Settings.team_rays = (c_team_rays->value > 0.0f);
	if (c_rays_pink)  g_Settings.rays_human_pink = (c_rays_pink->value > 0.0f);
	if (c_head) {
		g_Settings.head = (int)c_head->value;
		if (g_Settings.head < 0) g_Settings.head = 0;
		if (g_Settings.head > 4) g_Settings.head = 4;
	}
	if (c_head_c)     g_Settings.head_custom_color = (c_head_c->value > 0.0f);
	if (c_head_col && c_head_col->string && c_head_col->string[0])
		sscanf(c_head_col->string, "%d %d %d", &g_Settings.head_r, &g_Settings.head_g, &g_Settings.head_b);
	if (c_skel)       g_Settings.skeleton = (c_skel->value > 0.0f);
	if (c_skel_th)    g_Settings.skeleton_thick = c_skel_th->value;
	if (c_skel_a)     g_Settings.skeleton_alpha = (int)c_skel_a->value;
	if (c_com_col)    g_Settings.common_color = (c_com_col->value > 0.0f);
	if (c_alpha)      g_Settings.alpha = (int)c_alpha->value;
	if (c_fade)       g_Settings.fade_dist = (int)c_fade->value;
	if (c_mkey && (int)c_mkey->value > 0) g_Settings.menu_key = (int)c_mkey->value;
	if (c_mkey_mods)  g_Settings.menu_key_mods = (int)c_mkey_mods->value;
	if (c_glow)       g_Settings.glow = (c_glow->value > 0.0f);
	if (c_glow_vis)   g_Settings.glow_vis_only = (c_glow_vis->value > 0.0f);
	if (c_glow_style) g_Settings.glow_style = (int)c_glow_style->value;
	if (c_glow_power) g_Settings.glow_power = c_glow_power->value;
	if (c_glow_team)
	{
		bool bTeam = (c_glow_team->value > 0.0f);
		if (c_glow_team->string && (c_glow_team->string[0] == '0' || stricmp(c_glow_team->string, "false") == 0 || stricmp(c_glow_team->string, "off") == 0))
			bTeam = false;
		g_Settings.glow_team_col = bTeam;
	}
	if (c_glow_color && c_glow_color->string && c_glow_color->string[0])
		sscanf(c_glow_color->string, "%d %d %d", &g_Settings.glow_r, &g_Settings.glow_g, &g_Settings.glow_b);

	if (c_col && c_col->string && c_col->string[0])
		sscanf(c_col->string, "%d %d %d", &g_Settings.cr, &g_Settings.cg, &g_Settings.cb);

	if (c_t_col && c_t_col->string && c_t_col->string[0])
		sscanf(c_t_col->string, "%d %d %d", &g_Settings.tr, &g_Settings.tg, &g_Settings.tb);

	if (c_ct_col && c_ct_col->string && c_ct_col->string[0])
		sscanf(c_ct_col->string, "%d %d %d", &g_Settings.ctr, &g_Settings.ctg, &g_Settings.ctb);

	// Sync Third-Person Mode CVars
	cvar_t *c_tp             = gEngfuncs.pfnGetCvarPointer("spec_tp");
	cvar_t *c_tp_dist        = gEngfuncs.pfnGetCvarPointer("spec_tp_dist");
	cvar_t *c_tp_right       = gEngfuncs.pfnGetCvarPointer("spec_tp_right");
	cvar_t *c_tp_up          = gEngfuncs.pfnGetCvarPointer("spec_tp_up");
	cvar_t *c_tp_shoulder    = gEngfuncs.pfnGetCvarPointer("spec_tp_shoulder");
	cvar_t *c_tp_converge    = gEngfuncs.pfnGetCvarPointer("spec_tp_aim_converge");
	cvar_t *c_tp_collision   = gEngfuncs.pfnGetCvarPointer("spec_tp_collision");
	cvar_t *c_tp_smooth      = gEngfuncs.pfnGetCvarPointer("spec_tp_smooth");
	cvar_t *c_tp_smooth_spd  = gEngfuncs.pfnGetCvarPointer("spec_tp_smooth_speed");
	cvar_t *c_tp_auto_scope  = gEngfuncs.pfnGetCvarPointer("spec_tp_auto_scope");
	cvar_t *c_tp_model_alpha = gEngfuncs.pfnGetCvarPointer("spec_tp_model_alpha");
	cvar_t *c_tp_close_fade  = gEngfuncs.pfnGetCvarPointer("spec_tp_close_fade");
	cvar_t *c_tp_pitch_anim  = gEngfuncs.pfnGetCvarPointer("spec_tp_pitch_anim");
	cvar_t *c_tp_laser       = gEngfuncs.pfnGetCvarPointer("spec_tp_laser");
	cvar_t *c_tp_laser_col   = gEngfuncs.pfnGetCvarPointer("spec_tp_laser_color");
	cvar_t *c_tp_key         = gEngfuncs.pfnGetCvarPointer("spec_tp_key");
	cvar_t *c_tp_key_mods    = gEngfuncs.pfnGetCvarPointer("spec_tp_key_mods");
	cvar_t *c_tp_swap_key    = gEngfuncs.pfnGetCvarPointer("spec_tp_swap_key");
	cvar_t *c_tp_swap_mods   = gEngfuncs.pfnGetCvarPointer("spec_tp_swap_key_mods");

	if (c_tp)             g_Settings.tp_enable = (c_tp->value > 0.0f);
	if (c_tp_dist)        g_Settings.tp_dist = (int)c_tp_dist->value;
	if (c_tp_right)       g_Settings.tp_right = (int)fabsf(c_tp_right->value);
	if (c_tp_up)          g_Settings.tp_up = (int)c_tp_up->value;
	if (c_tp_shoulder)    g_Settings.tp_shoulder = (int)c_tp_shoulder->value;
	if (c_tp_converge)    g_Settings.tp_aim_converge = (c_tp_converge->value > 0.0f);
	if (c_tp_collision)   g_Settings.tp_collision = (c_tp_collision->value > 0.0f);
	if (c_tp_smooth)      g_Settings.tp_smooth = (c_tp_smooth->value > 0.0f);
	if (c_tp_smooth_spd)  g_Settings.tp_smooth_speed = (int)c_tp_smooth_spd->value;
	if (c_tp_auto_scope)  g_Settings.tp_auto_scope = (c_tp_auto_scope->value > 0.0f);
	if (c_tp_model_alpha) g_Settings.tp_model_alpha = (int)c_tp_model_alpha->value;
	if (c_tp_close_fade)  g_Settings.tp_close_fade = (c_tp_close_fade->value > 0.0f);
	if (c_tp_pitch_anim)  g_Settings.tp_pitch_anim = (c_tp_pitch_anim->value > 0.0f);
	if (c_tp_laser)       g_Settings.tp_laser = (int)c_tp_laser->value;
	if (c_tp_laser_col && c_tp_laser_col->string && c_tp_laser_col->string[0])
		sscanf(c_tp_laser_col->string, "%d %d %d", &g_Settings.tp_laser_r, &g_Settings.tp_laser_g, &g_Settings.tp_laser_b);
	if (c_tp_key)         g_Settings.tp_key = (int)c_tp_key->value;
	if (c_tp_key_mods)    g_Settings.tp_key_mods = (int)c_tp_key_mods->value;
	if (c_tp_swap_key)    g_Settings.tp_swap_key = (int)c_tp_swap_key->value;
	if (c_tp_swap_mods)   g_Settings.tp_swap_key_mods = (int)c_tp_swap_mods->value;
}

void SpecXRayGUI_SyncUIToCVars(void)
{
	float xrayVal = !g_Settings.enable ? 0.0f : (g_Settings.test_mode_all ? 2.0f : 1.0f);
	gEngfuncs.Cvar_SetValue("spec_xray", xrayVal);
	gEngfuncs.Cvar_SetValue("spec_xray_unblock_pvs", g_Settings.unblock_pvs ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_box", (float)g_Settings.box);
	gEngfuncs.Cvar_SetValue("spec_xray_box_style", (float)g_Settings.box_style);
	gEngfuncs.Cvar_SetValue("spec_xray_corner_len", (float)g_Settings.corner_len);
	gEngfuncs.Cvar_SetValue("spec_xray_thickness", g_Settings.thickness);
	gEngfuncs.Cvar_SetValue("spec_xray_fill", (float)g_Settings.fill_alpha);
	gEngfuncs.Cvar_SetValue("spec_xray_sight_line", g_Settings.sight_line ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_name", g_Settings.name ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_health", (float)g_Settings.health);
	gEngfuncs.Cvar_SetValue("spec_xray_hp_fill_alpha", (float)g_Settings.hp_fill_alpha);
	gEngfuncs.Cvar_SetValue("spec_xray_health_num", g_Settings.health_num ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_avatar", g_Settings.avatar ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_distance", g_Settings.distance ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_snaplines", g_Settings.snaplines ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_rays", g_Settings.rays ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_team_rays", g_Settings.team_rays ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_rays_human_pink", g_Settings.rays_human_pink ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_head", (float)g_Settings.head);
	gEngfuncs.Cvar_SetValue("spec_xray_head_custom_color", g_Settings.head_custom_color ? 1.0f : 0.0f);
	char headColStr[64];
	snprintf(headColStr, sizeof(headColStr), "%d %d %d", g_Settings.head_r, g_Settings.head_g, g_Settings.head_b);
	gEngfuncs.Cvar_Set("spec_xray_head_color", headColStr);
	gEngfuncs.Cvar_SetValue("spec_xray_skeleton", g_Settings.skeleton ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_skeleton_thick", g_Settings.skeleton_thick);
	gEngfuncs.Cvar_SetValue("spec_xray_skeleton_alpha", (float)g_Settings.skeleton_alpha);
	gEngfuncs.Cvar_SetValue("spec_xray_common_color", g_Settings.common_color ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_alpha", (float)g_Settings.alpha);
	gEngfuncs.Cvar_SetValue("spec_xray_fade_dist", (float)g_Settings.fade_dist);
	gEngfuncs.Cvar_SetValue("spec_xray_menu_key", (float)g_Settings.menu_key);
	gEngfuncs.Cvar_SetValue("spec_xray_menu_key_mods", (float)g_Settings.menu_key_mods);

	gEngfuncs.Cvar_SetValue("spec_xray_glow", g_Settings.glow ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_glow_vis_only", g_Settings.glow_vis_only ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_xray_glow_style", (float)g_Settings.glow_style);
	gEngfuncs.Cvar_SetValue("spec_xray_glow_power", g_Settings.glow_power);
	float teamColVal = g_Settings.glow_team_col ? 1.0f : 0.0f;
	gEngfuncs.Cvar_SetValue("spec_xray_glow_team_col", teamColVal);
	gEngfuncs.Cvar_SetValue("spec_xray_glow_team", teamColVal);
	cvar_t *cvTCol = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_team_col");
	if (cvTCol) cvTCol->value = teamColVal;
	cvar_t *cvTAlias = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_team");
	if (cvTAlias) cvTAlias->value = teamColVal;
	char glowColStr[64];
	snprintf(glowColStr, sizeof(glowColStr), "%d %d %d", g_Settings.glow_r, g_Settings.glow_g, g_Settings.glow_b);
	gEngfuncs.Cvar_Set("spec_xray_glow_color", glowColStr);

	char colStr[64], tStr[64], ctStr[64];
	snprintf(colStr, sizeof(colStr), "%d %d %d", g_Settings.cr, g_Settings.cg, g_Settings.cb);
	snprintf(tStr, sizeof(tStr), "%d %d %d", g_Settings.tr, g_Settings.tg, g_Settings.tb);
	snprintf(ctStr, sizeof(ctStr), "%d %d %d", g_Settings.ctr, g_Settings.ctg, g_Settings.ctb);
	gEngfuncs.Cvar_Set("spec_xray_color", colStr);
	gEngfuncs.Cvar_Set("spec_xray_t_color", tStr);
	gEngfuncs.Cvar_Set("spec_xray_ct_color", ctStr);

	// Sync Third-Person Mode CVars
	gEngfuncs.Cvar_SetValue("spec_tp", g_Settings.tp_enable ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_dist", (float)g_Settings.tp_dist);
	gEngfuncs.Cvar_SetValue("spec_tp_right", (float)g_Settings.tp_right);
	gEngfuncs.Cvar_SetValue("spec_tp_up", (float)g_Settings.tp_up);
	gEngfuncs.Cvar_SetValue("spec_tp_shoulder", (float)g_Settings.tp_shoulder);
	gEngfuncs.Cvar_SetValue("spec_tp_aim_converge", g_Settings.tp_aim_converge ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_collision", g_Settings.tp_collision ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_smooth", g_Settings.tp_smooth ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_smooth_speed", (float)g_Settings.tp_smooth_speed);
	gEngfuncs.Cvar_SetValue("spec_tp_auto_scope", g_Settings.tp_auto_scope ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_model_alpha", (float)g_Settings.tp_model_alpha);
	gEngfuncs.Cvar_SetValue("spec_tp_close_fade", g_Settings.tp_close_fade ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_pitch_anim", g_Settings.tp_pitch_anim ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("spec_tp_laser", (float)g_Settings.tp_laser);
	char tpLaserStr[64];
	snprintf(tpLaserStr, sizeof(tpLaserStr), "%d %d %d", g_Settings.tp_laser_r, g_Settings.tp_laser_g, g_Settings.tp_laser_b);
	gEngfuncs.Cvar_Set("spec_tp_laser_color", tpLaserStr);
	gEngfuncs.Cvar_SetValue("spec_tp_key", (float)g_Settings.tp_key);
	gEngfuncs.Cvar_SetValue("spec_tp_key_mods", (float)g_Settings.tp_key_mods);
	gEngfuncs.Cvar_SetValue("spec_tp_swap_key", (float)g_Settings.tp_swap_key);
	gEngfuncs.Cvar_SetValue("spec_tp_swap_key_mods", (float)g_Settings.tp_swap_key_mods);
}

void SpecXRayGUI_SaveConfig(void)
{
	SpecXRayGUI_SyncUIToCVars();

	FILE* f = fopen("cstrike/spec_xray.cfg", "w");
	if (!f)
	{
		gEngfuncs.Con_Printf("[Spec X-Ray] Error: Could not open cstrike/spec_xray.cfg for writing!\n");
		return;
	}

	fprintf(f, "// =========================================================\n");
	fprintf(f, "// MetaHook Caster X-Ray & Third-Person Configuration\n");
	fprintf(f, "// Generated automatically by In-Game X-Ray Settings GUI\n");
	fprintf(f, "// =========================================================\n\n");
	fprintf(f, "spec_xray %d\n", !g_Settings.enable ? 0 : (g_Settings.test_mode_all ? 2 : 1));
	fprintf(f, "spec_xray_unblock_pvs %d\n", g_Settings.unblock_pvs ? 1 : 0);
	fprintf(f, "spec_xray_box %d\n", g_Settings.box);
	fprintf(f, "spec_xray_box_style %d\n", g_Settings.box_style);
	fprintf(f, "spec_xray_corner_len %d\n", g_Settings.corner_len);
	fprintf(f, "spec_xray_thickness %.1f\n", g_Settings.thickness);
	fprintf(f, "spec_xray_fill %d\n", g_Settings.fill_alpha);
	fprintf(f, "spec_xray_sight_line %d\n", g_Settings.sight_line ? 1 : 0);
	fprintf(f, "spec_xray_name %d\n", g_Settings.name ? 1 : 0);
	fprintf(f, "spec_xray_health %d\n", g_Settings.health);
	fprintf(f, "spec_xray_hp_fill_alpha %d\n", g_Settings.hp_fill_alpha);
	fprintf(f, "spec_xray_health_num %d\n", g_Settings.health_num ? 1 : 0);
	fprintf(f, "spec_xray_avatar %d\n", g_Settings.avatar ? 1 : 0);
	fprintf(f, "spec_xray_distance %d\n", g_Settings.distance ? 1 : 0);
	fprintf(f, "spec_xray_snaplines %d\n", g_Settings.snaplines ? 1 : 0);
	fprintf(f, "spec_xray_rays %d\n", g_Settings.rays ? 1 : 0);
	fprintf(f, "spec_xray_team_rays %d\n", g_Settings.team_rays ? 1 : 0);
	fprintf(f, "spec_xray_rays_human_pink %d\n", g_Settings.rays_human_pink ? 1 : 0);
	fprintf(f, "spec_xray_head %d\n", g_Settings.head);
	fprintf(f, "spec_xray_head_custom_color %d\n", g_Settings.head_custom_color ? 1 : 0);
	fprintf(f, "spec_xray_head_color \"%d %d %d\"\n", g_Settings.head_r, g_Settings.head_g, g_Settings.head_b);
	fprintf(f, "spec_xray_skeleton %d\n", g_Settings.skeleton ? 1 : 0);
	fprintf(f, "spec_xray_skeleton_thick %.1f\n", g_Settings.skeleton_thick);
	fprintf(f, "spec_xray_skeleton_alpha %d\n", g_Settings.skeleton_alpha);
	fprintf(f, "spec_xray_common_color %d\n", g_Settings.common_color ? 1 : 0);
	fprintf(f, "spec_xray_alpha %d\n", g_Settings.alpha);
	fprintf(f, "spec_xray_fade_dist %d\n", g_Settings.fade_dist);
	fprintf(f, "spec_xray_menu_key %d\n", g_Settings.menu_key);
	fprintf(f, "spec_xray_menu_key_mods %d\n", g_Settings.menu_key_mods);
	fprintf(f, "spec_xray_glow %d\n", g_Settings.glow ? 1 : 0);
	fprintf(f, "spec_xray_glow_vis_only %d\n", g_Settings.glow_vis_only ? 1 : 0);
	fprintf(f, "spec_xray_glow_style %d\n", g_Settings.glow_style);
	fprintf(f, "spec_xray_glow_power %.1f\n", g_Settings.glow_power);
	fprintf(f, "spec_xray_glow_team_col %d\n", g_Settings.glow_team_col ? 1 : 0);
	fprintf(f, "spec_xray_glow_color \"%d %d %d\"\n", g_Settings.glow_r, g_Settings.glow_g, g_Settings.glow_b);
	fprintf(f, "spec_xray_color \"%d %d %d\"\n", g_Settings.cr, g_Settings.cg, g_Settings.cb);
	fprintf(f, "spec_xray_t_color \"%d %d %d\"\n", g_Settings.tr, g_Settings.tg, g_Settings.tb);
	fprintf(f, "spec_xray_ct_color \"%d %d %d\"\n", g_Settings.ctr, g_Settings.ctg, g_Settings.ctb);
	fprintf(f, "spec_xray_preview_model %d\n", g_iPreviewModelChoice);
	fprintf(f, "spec_xray_preview_zoom %.1f\n", g_flPreviewCamDist);
	fprintf(f, "spec_xray_preview_anim %d\n", g_iPreviewAnimMode);
	if (g_szCustomModelPath[0])
		fprintf(f, "spec_xray_preview_custom_path \"%s\"\n", g_szCustomModelPath);

	// Third-Person Mode Config
	fprintf(f, "\n// Third-Person Mode Settings\n");
	fprintf(f, "spec_tp %d\n", g_Settings.tp_enable ? 1 : 0);
	fprintf(f, "spec_tp_dist %d\n", g_Settings.tp_dist);
	fprintf(f, "spec_tp_right %d\n", g_Settings.tp_right);
	fprintf(f, "spec_tp_up %d\n", g_Settings.tp_up);
	fprintf(f, "spec_tp_shoulder %d\n", g_Settings.tp_shoulder);
	fprintf(f, "spec_tp_aim_converge %d\n", g_Settings.tp_aim_converge ? 1 : 0);
	fprintf(f, "spec_tp_collision %d\n", g_Settings.tp_collision ? 1 : 0);
	fprintf(f, "spec_tp_smooth %d\n", g_Settings.tp_smooth ? 1 : 0);
	fprintf(f, "spec_tp_smooth_speed %d\n", g_Settings.tp_smooth_speed);
	fprintf(f, "spec_tp_auto_scope %d\n", g_Settings.tp_auto_scope ? 1 : 0);
	fprintf(f, "spec_tp_model_alpha %d\n", g_Settings.tp_model_alpha);
	fprintf(f, "spec_tp_close_fade %d\n", g_Settings.tp_close_fade ? 1 : 0);
	fprintf(f, "spec_tp_pitch_anim %d\n", g_Settings.tp_pitch_anim ? 1 : 0);
	fprintf(f, "spec_tp_laser %d\n", g_Settings.tp_laser);
	fprintf(f, "spec_tp_laser_color \"%d %d %d\"\n", g_Settings.tp_laser_r, g_Settings.tp_laser_g, g_Settings.tp_laser_b);
	fprintf(f, "spec_tp_key %d\n", g_Settings.tp_key);
	fprintf(f, "spec_tp_key_mods %d\n", g_Settings.tp_key_mods);
	fprintf(f, "spec_tp_swap_key %d\n", g_Settings.tp_swap_key);
	fprintf(f, "spec_tp_swap_key_mods %d\n", g_Settings.tp_swap_key_mods);
	fflush(f);
	fclose(f);

	SpecXRay_ShowToast("X-RAY: НАСТРОЙКИ СОХРАНЕНЫ");
	gEngfuncs.Con_Printf("[Spec X-Ray] Settings successfully saved to cstrike/spec_xray.cfg!\n");
}

void SpecXRayGUI_LoadConfig(void)
{
	FILE* f = fopen("cstrike/spec_xray.cfg", "r");
	if (!f)
		f = fopen("spec_xray.cfg", "r");

	if (f)
	{
		char line[256];
		while (fgets(line, sizeof(line), f))
		{
			char* p = line;
			while (*p == ' ' || *p == '\t') p++;
			if (*p == '/' || *p == '#' || *p == ';' || *p == '\r' || *p == '\n' || *p == '\0')
				continue;

			char* end = p + strlen(p) - 1;
			while (end >= p && (*end == '\r' || *end == '\n' || *end == ' ' || *end == '\t'))
			{
				*end = '\0';
				end--;
			}

			char cvarName[64] = { 0 };
			char cvarVal[128] = { 0 };
			if (sscanf(p, "%63s \"%127[^\"]\"", cvarName, cvarVal) == 2 ||
			    sscanf(p, "%63s %127s", cvarName, cvarVal) == 2)
			{
				// Never let legacy cstrike/spec_xray.cfg clobber master_menu's third-person keybind
				if (strcmp(cvarName, "spec_tp_key") == 0 || strcmp(cvarName, "spec_tp_key_mods") == 0)
					continue;

				if (strcmp(cvarName, "spec_xray_preview_model") == 0)
				{
					g_iPreviewModelChoice = atoi(cvarVal);
				}
				else if (strcmp(cvarName, "spec_xray_preview_zoom") == 0)
				{
					g_flPreviewCamDist = (float)atof(cvarVal);
					if (g_flPreviewCamDist < 70.0f) g_flPreviewCamDist = 70.0f;
					if (g_flPreviewCamDist > 190.0f) g_flPreviewCamDist = 190.0f;
				}
				else if (strcmp(cvarName, "spec_xray_preview_anim") == 0)
				{
					g_iPreviewAnimMode = atoi(cvarVal);
					if (g_iPreviewAnimMode < 0 || g_iPreviewAnimMode > 2) g_iPreviewAnimMode = 0;
				}
				else if (strcmp(cvarName, "spec_xray_preview_custom_path") == 0)
				{
					strncpy(g_szCustomModelPath, cvarVal, sizeof(g_szCustomModelPath) - 1);
					g_szCustomModelPath[sizeof(g_szCustomModelPath) - 1] = '\0';
				}

				cvar_t* pCvar = gEngfuncs.pfnGetCvarPointer(cvarName);
				if (pCvar)
				{
					float fVal = (float)atof(cvarVal);
					pCvar->value = fVal;
					if (gEngfuncs.Cvar_SetValue)
						gEngfuncs.Cvar_SetValue(cvarName, fVal);
					if (gEngfuncs.Cvar_Set)
						gEngfuncs.Cvar_Set(cvarName, cvarVal);

					if (strcmp(cvarName, "spec_xray_glow_team_col") == 0)
					{
						cvar_t* pAlias = gEngfuncs.pfnGetCvarPointer("spec_xray_glow_team");
						if (pAlias)
						{
							pAlias->value = fVal;
							if (gEngfuncs.Cvar_SetValue)
								gEngfuncs.Cvar_SetValue("spec_xray_glow_team", fVal);
						}
					}
				}
			}
		}
		fclose(f);
		SpecXRayGUI_SyncCVarsToUI();
		gEngfuncs.Con_Printf("[Spec X-Ray] Successfully loaded settings from cstrike/spec_xray.cfg\n");
	}
	else
	{
		gEngfuncs.pfnClientCmd("exec spec_xray.cfg\n");
		SpecXRayGUI_SyncCVarsToUI();
	}
}

void SpecXRayGUI_ResetDefaults(void)
{
	g_Settings.enable = true;
	g_Settings.test_mode_all = true;
	g_Settings.unblock_pvs = true;
	g_Settings.box = 1;
	g_Settings.box_style = 0;       // 0 = 3D Box
	g_Settings.corner_len = 28;
	g_Settings.thickness = 1.6f;
	g_Settings.fill_alpha = 0;
	g_Settings.sight_line = true;
	g_Settings.name = true;
	g_Settings.avatar = true;
	g_Settings.health = 1;
	g_Settings.hp_fill_alpha = 25;
	g_Settings.health_num = true;
	g_Settings.distance = true;
	g_Settings.snaplines = false;
	g_Settings.rays = false;
	g_Settings.team_rays = false;
	g_Settings.rays_human_pink = false;
	g_Settings.head = 1;
	g_Settings.head_custom_color = false;
	g_Settings.head_r = 255; g_Settings.head_g = 215; g_Settings.head_b = 0;
	g_Settings.skeleton = true;
	g_Settings.skeleton_thick = 1.0f;
	g_Settings.skeleton_alpha = 0;
	g_Settings.common_color = true;
	g_Settings.cr = 0; g_Settings.cg = 220; g_Settings.cb = 255;
	g_Settings.tr = 235; g_Settings.tg = 125; g_Settings.tb = 35;
	g_Settings.ctr = 45; g_Settings.ctg = 155; g_Settings.ctb = 245;
	g_Settings.alpha = 225;
	g_Settings.fade_dist = 0;
	g_Settings.menu_key = 0; // Disabled, managed by master_menu
	g_Settings.menu_key_mods = 0;
	g_Settings.glow = true;
	g_Settings.glow_vis_only = true;
	g_Settings.glow_style = 0;
	g_Settings.glow_power = 2.0f;
	g_Settings.glow_r = 255; g_Settings.glow_g = 45; g_Settings.glow_b = 45;
	g_Settings.glow_team_col = false;

	g_Settings.tp_enable = false;
	g_Settings.tp_dist = 85;
	g_Settings.tp_right = 18;
	g_Settings.tp_up = 10;
	g_Settings.tp_shoulder = 0;
	g_Settings.tp_aim_converge = true;
	g_Settings.tp_collision = true;
	g_Settings.tp_smooth = true;
	g_Settings.tp_smooth_speed = 18;
	g_Settings.tp_auto_scope = true;
	g_Settings.tp_model_alpha = 255;
	g_Settings.tp_close_fade = true;
	g_Settings.tp_pitch_anim = true;
	g_Settings.tp_laser = 0;
	g_Settings.tp_laser_r = 0; g_Settings.tp_laser_g = 255; g_Settings.tp_laser_b = 140;
	g_Settings.tp_key = 'E';
	g_Settings.tp_key_mods = 0;
	g_Settings.tp_swap_key = 'H';
	g_Settings.tp_swap_key_mods = 0;

	g_flPreviewYaw = 145.0f;
	g_flPreviewCamDist = 125.0f;
	g_iPreviewAnimMode = 0;

	SpecXRayGUI_SyncUIToCVars();
	gEngfuncs.Con_Printf("[Spec X-Ray] Restored default settings.\n");
}

typedef void* (*CreateInterfaceFn_t)(const char *pName, int *pReturnCode);

class IGameUI_Lite
{
public:
	virtual void Initialize(void *factories, int count) = 0;
	virtual void Start(void *engineFuncs, int interfaceVersion, void *system) = 0;
	virtual void Shutdown(void) = 0;
	virtual int ActivateGameUI(void) = 0;
	virtual int ActivateDemoUI(void) = 0;
	virtual int HasExclusiveInput(void) = 0;
	virtual void RunFrame(void) = 0;
	virtual void ConnectToServer(const char *game, int IP, int port) = 0;
	virtual void DisconnectFromServer(void) = 0;
	virtual void HideGameUI(void) = 0;
	virtual bool IsGameUIActive(void) = 0;
};

class IBaseUI_Lite
{
public:
	virtual void Initialize(void *factories, int count) = 0;
	virtual void Start(void *engineFuncs, int interfaceVersion) = 0;
	virtual void Shutdown(void) = 0;
	virtual int Key_Event(int down, int keynum, const char *pszCurrentBinding) = 0;
	virtual void CallEngineSurfaceAppHandler(void* pevent, void* userData) = 0;
	virtual void Paint(int x, int y, int right, int bottom) = 0;
	virtual void HideGameUI(void) = 0;
	virtual void ActivateGameUI(void) = 0;
	virtual void HideConsole(void) = 0;
	virtual void ShowConsole(void) = 0;
};

static void DismissGameUIAndConsole(void)
{
	HMODULE hGameUI = GetModuleHandleA("GameUI.dll");
	if (hGameUI)
	{
		CreateInterfaceFn_t pfnCreateInterface = (CreateInterfaceFn_t)GetProcAddress(hGameUI, "CreateInterface");
		if (pfnCreateInterface)
		{
			IGameUI_Lite* pGameUI = (IGameUI_Lite*)pfnCreateInterface("GameUI007", NULL);
			if (pGameUI)
			{
				pGameUI->HideGameUI();
			}
		}
	}

	HMODULE hEngine = GetModuleHandleA("hw.dll");
	if (hEngine)
	{
		CreateInterfaceFn_t pfnCreateInterface = (CreateInterfaceFn_t)GetProcAddress(hEngine, "CreateInterface");
		if (pfnCreateInterface)
		{
			IBaseUI_Lite* pBaseUI = (IBaseUI_Lite*)pfnCreateInterface("BaseUI001", NULL);
			if (pBaseUI)
			{
				pBaseUI->HideConsole();
				pBaseUI->HideGameUI();
			}
		}
	}

	gEngfuncs.pfnClientCmd("hideconsole; cancelselect; -commandmenu\n");
}

bool SpecXRayGUI_IsOpen(void)
{
	return g_bMenuOpen;
}

void SpecXRayGUI_Open(void)
{
	if (g_bMenuOpen)
		return;

	// Release any active game movement / attack buttons so opening menu doesn't leave them latched
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");

	g_bMenuOpen = true;
	SpecXRayGUI_SyncCVarsToUI();

	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(1);
	}
	ClipCursor(NULL);

	if (g_pImGuiContext)
		ImGui::SetCurrentContext(g_pImGuiContext);

	ImGuiIO& io = ImGui::GetIO();
	io.MouseDrawCursor = true;
}

void SpecXRayGUI_Close(void)
{
	if (!g_bMenuOpen)
		return;

	g_bMenuOpen = false;
	g_bWaitingForKey = false;
	g_iWaitingForKeyTarget = 0;
	s_bPreviewCanvasHovered = false;
	s_previewCanvasP0 = s_previewCanvasP1 = ImVec2(-1.0f, -1.0f);

	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(0);
	}

	if (g_pImGuiContext)
		ImGui::SetCurrentContext(g_pImGuiContext);

	ImGuiIO& io = ImGui::GetIO();
	io.MouseDrawCursor = false;

	// Flush any mouse / key buttons that might have been latched while interacting with ImGui
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(0);
}

void SpecXRayGUI_Toggle(void)
{
	if (g_bMenuOpen)
		SpecXRayGUI_Close();
	else
		SpecXRayGUI_Open();
}

void Cmd_SpecXRay_Menu_Toggle(void)
{
	DismissGameUIAndConsole();
	SpecXRayGUI_Toggle();
}

int SpecXRayGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	if (g_bMenuOpen)
	{
		// 27 = K_ESCAPE
		if (keynum == 27)
		{
			if (down)
			{
				SpecXRayGUI_Close();
			}
			return 1;
		}

		// Block all other game keys while menu is open
		return 1;
	}

	return 0;
}

void SpecXRayGUI_MouseEvent(int mstate)
{
	if (g_bMenuOpen)
	{
		ImGuiIO& io = ImGui::GetIO();
		io.AddMouseButtonEvent(0, (mstate & 1) != 0);
		io.AddMouseButtonEvent(1, (mstate & 2) != 0);
		io.AddMouseButtonEvent(2, (mstate & 4) != 0);
	}
}

void SpecXRayGUI_Accumulate(void)
{
}

void SpecXRayGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (g_bMenuOpen && cmd)
	{
		memset(cmd, 0, sizeof(*cmd));
		gEngfuncs.GetViewAngles(cmd->viewangles);
	}
}

void SpecXRayGUI_Init(void)
{
	cvar_t* pCvarKey = gEngfuncs.pfnGetCvarPointer("spec_xray_menu_key");
	if (!pCvarKey)
		gEngfuncs.pfnRegisterVariable("spec_xray_menu_key", "0", FCVAR_ARCHIVE); // Default 0 (disabled, managed by master_menu)

	cvar_t* pCvarMods = gEngfuncs.pfnGetCvarPointer("spec_xray_menu_key_mods");
	if (!pCvarMods)
		gEngfuncs.pfnRegisterVariable("spec_xray_menu_key_mods", "0", FCVAR_ARCHIVE);

	gEngfuncs.pfnAddCommand("spec_xray_menu", Cmd_SpecXRay_Menu_Toggle);
	gEngfuncs.pfnAddCommand("xray_menu", Cmd_SpecXRay_Menu_Toggle);
}

void SpecXRayGUI_VidInit(void)
{
	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	float scale = 1.0f;
	if (scrinfo.iHeight >= 2000)
		scale = 2.0f;
	else if (scrinfo.iHeight >= 1500)
		scale = 1.65f;
	else if (scrinfo.iHeight >= 1300)
		scale = 1.35f;
	else if (scrinfo.iHeight >= 1000)
		scale = 1.15f;
	else
		scale = 1.0f;

	g_flCurrentScale = scale;

	if (!g_bImGuiInitialized)
	{
		g_hGameWnd = FindGameWindow();
		if (g_hGameWnd)
		{
			IMGUI_CHECKVERSION();
			g_pImGuiContext = ImGui::CreateContext();
			ImGui::SetCurrentContext(g_pImGuiContext);
			SetupModernTheme(scale);
			ImGui_ImplWin32_Init(g_hGameWnd);
			ImGui_ImplOpenGL2_Init();
			LoadHighResFonts(scale);

			g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)SpecXRay_WndProc);
			g_bImGuiInitialized = true;
			gEngfuncs.Con_Printf("[Spec X-Ray] In-Game GUI initialized (Scale: %.2fx)! Press F5 or type 'spec_xray_menu' to open.\n", scale);
		}
	}
	else
	{
		SetupModernTheme(scale);
		LoadHighResFonts(scale);
	}
}

void SpecXRayGUI_Shutdown(void)
{
	if (g_bImGuiInitialized)
	{
		if (g_hGameWnd && g_pfnOrigWndProc)
		{
			SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)g_pfnOrigWndProc);
			g_pfnOrigWndProc = NULL;
		}

		extern void CleanupPreviewStudioModels(void);
		CleanupPreviewStudioModels();

		ImGui_ImplOpenGL2_Shutdown();
		ImGui_ImplWin32_Shutdown();
		if (g_pImGuiContext)
		{
			ImGui::DestroyContext(g_pImGuiContext);
			g_pImGuiContext = NULL;
		}
		g_bImGuiInitialized = false;
	}
}

// Section Header Helper
static void DrawSectionHeader(const char* label)
{
	ImGui::Spacing();
	ImGui::TextColored(ImVec4(0.00f, 0.78f, 1.00f, 1.00f), "%s", label);
	ImGui::Separator();
	ImGui::Spacing();
}

static bool DrawSettingSlider(const char* label, int* val, int minVal, int maxVal, const char* unit, float labelWidth)
{
	bool changed = false;
	ImGui::PushID(label);

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::SameLine(labelWidth);

	float btnSize = ImGui::GetFrameHeight();
	if (ImGui::Button("-", ImVec2(btnSize, btnSize)))
	{
		if (*val > minVal) { (*val)--; changed = true; }
	}

	ImGui::SameLine(0, 3.0f);
	float avail = ImGui::GetContentRegionAvail().x - btnSize - 3.0f;
	ImGui::SetNextItemWidth(avail);

	char fmt[32];
	snprintf(fmt, sizeof(fmt), "%%d %s", unit);
	if (ImGui::SliderInt("##slider", val, minVal, maxVal, fmt))
	{
		changed = true;
	}

	ImGui::SameLine(0, 3.0f);
	if (ImGui::Button("+", ImVec2(btnSize, btnSize)))
	{
		if (*val < maxVal) { (*val)++; changed = true; }
	}

	ImGui::PopID();
	return changed;
}

static bool DrawSettingSliderFloat(const char* label, float* val, float minVal, float maxVal, float step, const char* unit, float labelWidth)
{
	bool changed = false;
	ImGui::PushID(label);

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::SameLine(labelWidth);

	float btnSize = ImGui::GetFrameHeight();
	if (ImGui::Button("-", ImVec2(btnSize, btnSize)))
	{
		if (*val > minVal + 0.001f)
		{
			*val -= step;
			if (*val < minVal) *val = minVal;
			changed = true;
		}
	}

	ImGui::SameLine(0, 3.0f);
	float avail = ImGui::GetContentRegionAvail().x - btnSize - 3.0f;
	ImGui::SetNextItemWidth(avail);

	char fmt[32];
	snprintf(fmt, sizeof(fmt), "%%.1f %s", unit);
	if (ImGui::SliderFloat("##slider", val, minVal, maxVal, fmt))
	{
		changed = true;
	}

	ImGui::SameLine(0, 3.0f);
	if (ImGui::Button("+", ImVec2(btnSize, btnSize)))
	{
		if (*val < maxVal - 0.001f)
		{
			*val += step;
			if (*val > maxVal) *val = maxVal;
			changed = true;
		}
	}

	ImGui::PopID();
	return changed;
}

// ----------------------------------------------------------------------------
// 3D GoldSrc Studio Model Loader & Preview Renderer
// ----------------------------------------------------------------------------

struct PreviewStudioModel
{
	bool valid;
	char filePath[MAX_PATH];
	unsigned char* fileData;
	size_t fileSize;
	studiohdr_t* pHdr;
	GLuint* glTexIds;
	int* texWidths;
	int* texHeights;
	int numTextures;
	float bonematrix[128][3][4];
	PlayerBoneMapping boneMap;
	bool hasBones;

	PreviewStudioModel()
	{
		valid = false;
		filePath[0] = '\0';
		fileData = NULL;
		fileSize = 0;
		pHdr = NULL;
		glTexIds = NULL;
		texWidths = NULL;
		texHeights = NULL;
		numTextures = 0;
		memset(bonematrix, 0, sizeof(bonematrix));
		memset(&boneMap, 0, sizeof(boneMap));
		hasBones = false;
	}

	void Cleanup()
	{
		if (glTexIds)
		{
			for (int t = 0; t < numTextures; t++)
			{
				if (glTexIds[t])
				{
					glDeleteTextures(1, &glTexIds[t]);
					glTexIds[t] = 0;
				}
			}
			free(glTexIds);
			glTexIds = NULL;
		}
		if (texWidths)
		{
			free(texWidths);
			texWidths = NULL;
		}
		if (texHeights)
		{
			free(texHeights);
			texHeights = NULL;
		}
		if (fileData)
		{
			free(fileData);
			fileData = NULL;
		}
		valid = false;
		pHdr = NULL;
		numTextures = 0;
		filePath[0] = '\0';
		hasBones = false;
	}

	bool Load(const char* path)
	{
		if (!path || !path[0])
			return false;

		if (valid && strcmp(filePath, path) == 0)
			return true;

		Cleanup();

		FILE* f = fopen(path, "rb");
		if (!f)
			return false;

		fseek(f, 0, SEEK_END);
		long sz = ftell(f);
		fseek(f, 0, SEEK_SET);

		if (sz < (long)sizeof(studiohdr_t))
		{
			fclose(f);
			return false;
		}

		fileData = (unsigned char*)malloc(sz);
		if (!fileData)
		{
			fclose(f);
			return false;
		}

		if (fread(fileData, 1, sz, f) != (size_t)sz)
		{
			fclose(f);
			Cleanup();
			return false;
		}
		fclose(f);

		fileSize = (size_t)sz;
		pHdr = (studiohdr_t*)fileData;

		// Verify IDST magic and version 10
		if (pHdr->id != (('T' << 24) + ('S' << 16) + ('D' << 8) + 'I') || pHdr->version != 10)
		{
			Cleanup();
			return false;
		}

		strncpy(filePath, path, sizeof(filePath) - 1);
		filePath[sizeof(filePath) - 1] = '\0';

		// Upload 8-bit indexed textures to OpenGL RGBA textures
		numTextures = pHdr->numtextures;
		const mstudiotexture_t* pTextures = NULL;
		const unsigned char* texData = fileData;
		size_t texDataSize = fileSize;
		unsigned char* tFileData = NULL;

		// If numtextures == 0, GoldSrc models store textures in an external <model>T.mdl file (e.g. sas.mdl -> sasT.mdl)
		if (numTextures == 0 && pHdr->textureindex == 0)
		{
			char tPath[MAX_PATH];
			strncpy(tPath, path, sizeof(tPath) - 1);
			tPath[sizeof(tPath) - 1] = '\0';
			size_t pathLen = strlen(tPath);
			if (pathLen > 4 && (stricmp(tPath + pathLen - 4, ".mdl") == 0))
			{
				tPath[pathLen - 4] = 'T';
				tPath[pathLen - 3] = '.';
				tPath[pathLen - 2] = 'm';
				tPath[pathLen - 1] = 'd';
				tPath[pathLen] = 'l';
				tPath[pathLen + 1] = '\0';

				FILE* ft = fopen(tPath, "rb");
				if (!ft)
				{
					tPath[pathLen - 4] = 't';
					ft = fopen(tPath, "rb");
				}
				if (ft)
				{
					fseek(ft, 0, SEEK_END);
					long tSz = ftell(ft);
					fseek(ft, 0, SEEK_SET);
					if (tSz >= (long)sizeof(studiohdr_t))
					{
						tFileData = (unsigned char*)malloc(tSz);
						if (tFileData && fread(tFileData, 1, tSz, ft) == (size_t)tSz)
						{
							studiohdr_t* tHdr = (studiohdr_t*)tFileData;
							if (tHdr->id == (('T' << 24) + ('S' << 16) + ('D' << 8) + 'I') && tHdr->version == 10)
							{
								if (tHdr->numtextures > 0 && tHdr->textureindex > 0)
								{
									numTextures = tHdr->numtextures;
									pTextures = (const mstudiotexture_t*)(tFileData + tHdr->textureindex);
									texData = tFileData;
									texDataSize = (size_t)tSz;
								}
							}
						}
					}
					fclose(ft);
				}
			}
		}
		else if (numTextures > 0 && pHdr->textureindex > 0)
		{
			pTextures = (const mstudiotexture_t*)(fileData + pHdr->textureindex);
		}

		if (numTextures > 0 && pTextures != NULL)
		{
			glTexIds = (GLuint*)calloc(numTextures, sizeof(GLuint));
			texWidths = (int*)calloc(numTextures, sizeof(int));
			texHeights = (int*)calloc(numTextures, sizeof(int));

			for (int t = 0; t < numTextures; t++)
			{
				int w = pTextures[t].width;
				int h = pTextures[t].height;
				int offset = pTextures[t].index;
				texWidths[t] = w;
				texHeights[t] = h;

				if (w <= 0 || h <= 0 || offset <= 0 || (size_t)(offset + w * h + 768) > texDataSize)
					continue;

				const unsigned char* pixels = texData + offset;
				const unsigned char* pal = pixels + (w * h);

				unsigned char* rgba = (unsigned char*)malloc(w * h * 4);
				if (!rgba) continue;

				for (int p = 0; p < w * h; p++)
				{
					unsigned char idx = pixels[p];
					rgba[p * 4 + 0] = pal[idx * 3 + 0];
					rgba[p * 4 + 1] = pal[idx * 3 + 1];
					rgba[p * 4 + 2] = pal[idx * 3 + 2];
					rgba[p * 4 + 3] = (idx == 255 && (pTextures[t].flags & 1)) ? 0 : 255;
				}

				glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
				glGenTextures(1, &glTexIds[t]);
				glBindTexture(GL_TEXTURE_2D, glTexIds[t]);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
				glBindTexture(GL_TEXTURE_2D, 0);
				glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

				free(rgba);
			}
		}

		if (tFileData)
		{
			free(tFileData);
			tFileData = NULL;
		}

		SpecXRay_ResolveModelBones(pHdr, boneMap);
		valid = true;
		return true;
	}
};

static PreviewStudioModel g_PreviewPlayerModel;
static PreviewStudioModel g_PreviewWeaponModel;

void CleanupPreviewStudioModels(void)
{
	g_PreviewPlayerModel.Cleanup();
	g_PreviewWeaponModel.Cleanup();
}

static inline float GetAnimVal(const unsigned char* data, size_t fileSize, int panim_off, int dof, int frame, float base_val, float scale_val)
{
	if (panim_off <= 0 || (size_t)(panim_off + dof * 2 + 2) > fileSize)
		return base_val;

	unsigned short offset = *(const unsigned short*)(data + panim_off + dof * 2);
	if (offset == 0)
		return base_val;

	int v_off = panim_off + offset;
	int k = frame;
	while (v_off >= 0 && (size_t)(v_off + 2) <= fileSize)
	{
		unsigned char valid = data[v_off + 0];
		unsigned char total = data[v_off + 1];
		if (total == 0)
			return base_val;

		if (k < total)
		{
			short sh = 0;
			int sampleIdx = (k < valid) ? (k + 1) : valid;
			if ((size_t)(v_off + (sampleIdx + 1) * 2) <= fileSize)
			{
				sh = *(const short*)(data + v_off + sampleIdx * 2);
			}
			return base_val + (float)sh * scale_val;
		}

		k -= total;
		v_off += (valid + 1) * 2;
	}
	return base_val;
}

static inline void AngleQuaternion(const float angles[3], float q[4])
{
	float sy = sinf(angles[2] * 0.5f); float cy = cosf(angles[2] * 0.5f);
	float sp = sinf(angles[1] * 0.5f); float cp = cosf(angles[1] * 0.5f);
	float sr = sinf(angles[0] * 0.5f); float cr = cosf(angles[0] * 0.5f);

	q[0] = sr * cp * cy - cr * sp * sy;
	q[1] = cr * sp * cy + sr * cp * sy;
	q[2] = cr * cp * sy - sr * sp * cy;
	q[3] = cr * cp * cy + sr * sp * sy;
}

static inline void QuaternionMatrix(const float q[4], const float pos[3], float m[3][4])
{
	float x = q[0], y = q[1], z = q[2], w = q[3];
	m[0][0] = 1.0f - 2.0f * (y * y + z * z);
	m[0][1] = 2.0f * (x * y - w * z);
	m[0][2] = 2.0f * (x * z + w * y);
	m[0][3] = pos[0];

	m[1][0] = 2.0f * (x * y + w * z);
	m[1][1] = 1.0f - 2.0f * (x * x + z * z);
	m[1][2] = 2.0f * (y * z - w * x);
	m[1][3] = pos[1];

	m[2][0] = 2.0f * (x * z - w * y);
	m[2][1] = 2.0f * (y * z + w * x);
	m[2][2] = 1.0f - 2.0f * (x * x + y * y);
	m[2][3] = pos[2];
}

static inline void ConcatTransforms(const float in1[3][4], const float in2[3][4], float out[3][4])
{
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			out[i][j] = in1[i][0] * in2[0][j] + in1[i][1] * in2[1][j] + in1[i][2] * in2[2][j];
		}
		out[i][3] = in1[i][0] * in2[0][3] + in1[i][1] * in2[1][3] + in1[i][2] * in2[2][3] + in1[i][3];
	}
}

static inline void VectorTransform(const float in1[3], const float in2[3][4], float out[3])
{
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[0][1] + in1[2] * in2[0][2] + in2[0][3];
	out[1] = in1[0] * in2[1][0] + in1[1] * in2[1][1] + in1[2] * in2[1][2] + in2[1][3];
	out[2] = in1[0] * in2[2][0] + in1[1] * in2[2][1] + in1[2] * in2[2][2] + in2[2][3];
}

// Select the best standing animation sequence matching the requested mode (Idle / Walk / Run)
static int FindPreviewSequence(const studiohdr_t* pHdr, const unsigned char* fileData, int animMode)
{
	if (!pHdr || !fileData || pHdr->numseq <= 0) return 0;
	const mstudioseqdesc_t* pseqs = (const mstudioseqdesc_t*)(fileData + pHdr->seqindex);

	const char* preferred = "idle1";
	if (animMode == 1) preferred = "walk";
	else if (animMode == 2) preferred = "run";

	// 1. Exact match with preferred
	for (int s = 0; s < pHdr->numseq; s++)
	{
		if (stricmp(pseqs[s].label, preferred) == 0)
			return s;
	}

	// 2. Contains preferred, not crouching/ducking/dying
	for (int s = 0; s < pHdr->numseq; s++)
	{
		const char* lbl = pseqs[s].label;
		if (strstr(lbl, "crouch") || strstr(lbl, "duck") || strstr(lbl, "die") || strstr(lbl, "death"))
			continue;
		if (strstr(lbl, preferred))
			return s;
	}

	// 3. Fallback for idle: look for "idle", "stand", or "look"
	if (animMode == 0)
	{
		for (int s = 0; s < pHdr->numseq; s++)
		{
			const char* lbl = pseqs[s].label;
			if (strstr(lbl, "crouch") || strstr(lbl, "duck") || strstr(lbl, "die") || strstr(lbl, "death"))
				continue;
			if (strstr(lbl, "idle") || strstr(lbl, "stand") || strstr(lbl, "look"))
				return s;
		}
	}

	// 4. Any sequence with > 1 frame not crouching/ducking/dying
	for (int s = 0; s < pHdr->numseq; s++)
	{
		const char* lbl = pseqs[s].label;
		if (strstr(lbl, "crouch") || strstr(lbl, "duck") || strstr(lbl, "die") || strstr(lbl, "death"))
			continue;
		if (pseqs[s].numframes > 1)
			return s;
	}

	// 5. If index 1 exists and is not crouch
	if (pHdr->numseq > 1)
	{
		if (!strstr(pseqs[1].label, "crouch") && !strstr(pseqs[1].label, "duck"))
			return 1;
	}

	return 0;
}

// Evaluate bones for a GoldSrc Studio Model in preview space with smooth interpolation
static void EvaluatePreviewBones(PreviewStudioModel& mdl, int seqIdx, float frameFraction, float yawDeg, int blendIdx = 0)
{
	if (!mdl.valid || !mdl.pHdr) return;
	studiohdr_t* pHdr = mdl.pHdr;
	int numBones = pHdr->numbones;
	if (numBones > 128) numBones = 128;

	if (seqIdx < 0 || seqIdx >= pHdr->numseq) seqIdx = 0;
	mstudioseqdesc_t* pseqdesc = (mstudioseqdesc_t*)(mdl.fileData + pHdr->seqindex) + seqIdx;
	mstudiobone_t* pbones = (mstudiobone_t*)(mdl.fileData + pHdr->boneindex);

	int numFrames = pseqdesc->numframes;
	if (numFrames < 1) numFrames = 1;
	int frame0 = ((int)frameFraction) % numFrames;
	if (frame0 < 0) frame0 += numFrames;
	int frame1 = (frame0 + 1) % numFrames;
	float frac = frameFraction - floorf(frameFraction);

	int numBlends = pseqdesc->numblends;
	if (numBlends < 1) numBlends = 1;
	if (blendIdx < 0) blendIdx = 0;
	if (blendIdx >= numBlends) blendIdx = numBlends - 1;

	int animIndex = pseqdesc->animindex + blendIdx * numBones * (int)sizeof(mstudioanim_t);

	float rad = yawDeg * (3.1415926535f / 180.0f);
	float cosY = cosf(rad);
	float sinY = sinf(rad);
	float rootRot[3][4] = {
		{ cosY, -sinY, 0.0f, 0.0f },
		{ sinY,  cosY, 0.0f, 0.0f },
		{ 0.0f,  0.0f, 1.0f, 0.0f }
	};

	float localBones[128][3][4];

	for (int b = 0; b < numBones; b++)
	{
		int panim_off = animIndex + b * (int)sizeof(mstudioanim_t);
		float pos0[3], rot0[3];
		for (int j = 0; j < 3; j++)
			pos0[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j, frame0, pbones[b].value[j], pbones[b].scale[j]);
		for (int j = 0; j < 3; j++)
			rot0[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j + 3, frame0, pbones[b].value[j + 3], pbones[b].scale[j + 3]);

		float pos[3];
		float q[4];

		if (numFrames > 1 && frac > 0.001f)
		{
			float pos1[3], rot1[3];
			for (int j = 0; j < 3; j++)
				pos1[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j, frame1, pbones[b].value[j], pbones[b].scale[j]);
			for (int j = 0; j < 3; j++)
				rot1[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j + 3, frame1, pbones[b].value[j + 3], pbones[b].scale[j + 3]);

			for (int j = 0; j < 3; j++)
				pos[j] = pos0[j] * (1.0f - frac) + pos1[j] * frac;

			float q0[4], q1[4];
			AngleQuaternion(rot0, q0);
			AngleQuaternion(rot1, q1);

			float dot = q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2] + q0[3] * q1[3];
			float q1_sign = (dot < 0.0f) ? -1.0f : 1.0f;
			for (int j = 0; j < 4; j++)
				q[j] = q0[j] * (1.0f - frac) + q1[j] * (frac * q1_sign);

			float len = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
			if (len > 0.0001f)
			{
				float invL = 1.0f / len;
				q[0] *= invL; q[1] *= invL; q[2] *= invL; q[3] *= invL;
			}
		}
		else
		{
			for (int j = 0; j < 3; j++)
				pos[j] = pos0[j];
			AngleQuaternion(rot0, q);
		}

		float m[3][4];
		QuaternionMatrix(q, pos, m);

		int p = pbones[b].parent;
		if (p == -1)
		{
			memcpy(localBones[b], m, sizeof(m));
			ConcatTransforms(rootRot, localBones[b], mdl.bonematrix[b]);
		}
		else if (p >= 0 && p < numBones)
		{
			ConcatTransforms(localBones[p], m, localBones[b]);
			ConcatTransforms(rootRot, localBones[b], mdl.bonematrix[b]);
		}
		else
		{
			memcpy(localBones[b], m, sizeof(m));
			ConcatTransforms(rootRot, localBones[b], mdl.bonematrix[b]);
		}
	}

	mdl.hasBones = true;
}

// Merge weapon bones onto player bones (GoldSrc StudioMergeBones)
static void MergeWeaponBones(PreviewStudioModel& wpn, const PreviewStudioModel& player, float yawDeg)
{
	if (!wpn.valid || !wpn.pHdr || !player.valid || !player.pHdr) return;
	studiohdr_t* wHdr = wpn.pHdr;
	studiohdr_t* pHdr = player.pHdr;
	int wBones = wHdr->numbones;
	if (wBones > 128) wBones = 128;
	int pBones = pHdr->numbones;
	if (pBones > 128) pBones = 128;

	mstudiobone_t* pwbones = (mstudiobone_t*)(wpn.fileData + wHdr->boneindex);
	mstudiobone_t* ppbones = (mstudiobone_t*)(player.fileData + pHdr->boneindex);

	mstudioseqdesc_t* pseqdesc = (mstudioseqdesc_t*)(wpn.fileData + wHdr->seqindex);
	int animIndex = pseqdesc->animindex;

	float rad = yawDeg * (3.1415926535f / 180.0f);
	float cosY = cosf(rad);
	float sinY = sinf(rad);
	float rootRot[3][4] = {
		{ cosY, -sinY, 0.0f, 0.0f },
		{ sinY,  cosY, 0.0f, 0.0f },
		{ 0.0f,  0.0f, 1.0f, 0.0f }
	};

	float wpnLocalBones[128][3][4];

	for (int b = 0; b < wBones; b++)
	{
		int matchPlayerBone = -1;
		for (int pb = 0; pb < pBones; pb++)
		{
			if (stricmp(pwbones[b].name, ppbones[pb].name) == 0)
			{
				matchPlayerBone = pb;
				break;
			}
		}

		if (matchPlayerBone != -1)
		{
			memcpy(wpn.bonematrix[b], player.bonematrix[matchPlayerBone], sizeof(wpn.bonematrix[b]));
		}
		else
		{
			int panim_off = animIndex + b * (int)sizeof(mstudioanim_t);
			float pos[3], rot[3];
			for (int j = 0; j < 3; j++)
				pos[j] = GetAnimVal(wpn.fileData, wpn.fileSize, panim_off, j, 0, pwbones[b].value[j], pwbones[b].scale[j]);
			for (int j = 0; j < 3; j++)
				rot[j] = GetAnimVal(wpn.fileData, wpn.fileSize, panim_off, j + 3, 0, pwbones[b].value[j + 3], pwbones[b].scale[j + 3]);

			float q[4];
			AngleQuaternion(rot, q);
			float m[3][4];
			QuaternionMatrix(q, pos, m);

			int p = pwbones[b].parent;
			if (p >= 0 && p < wBones)
			{
				ConcatTransforms(wpn.bonematrix[p], m, wpn.bonematrix[b]);
			}
			else
			{
				ConcatTransforms(rootRot, m, wpn.bonematrix[b]);
			}
		}
	}

	wpn.hasBones = true;
}

// 3D Perspective Projection for preview canvas
struct PreviewCamera
{
	float camPos[3];
	float camFwd[3];
	float camRight[3];
	float camUp[3];
	float focal;
	ImVec2 center;
	ImVec2 clipMin;
	ImVec2 clipMax;
};

static bool PreviewWorldToScreen(const PreviewCamera& cam, const float world[3], float& sx, float& sy, float& cz)
{
	float dx = world[0] - cam.camPos[0];
	float dy = world[1] - cam.camPos[1];
	float dz = world[2] - cam.camPos[2];

	cz = dx * cam.camFwd[0] + dy * cam.camFwd[1] + dz * cam.camFwd[2];
	if (cz < 4.0f)
		return false;

	float cx = dx * cam.camRight[0] + dy * cam.camRight[1] + dz * cam.camRight[2];
	float cy = dx * cam.camUp[0] + dy * cam.camUp[1] + dz * cam.camUp[2];

	sx = cam.center.x + (cx / cz) * cam.focal;
	sy = cam.center.y - (cy / cz) * cam.focal;

	return true; // Hardware scissor test clips pixels cleanly at canvas boundaries
}

// Render 3D Studio Model Meshes in OpenGL
static void DrawPreviewStudioModelGL(const PreviewStudioModel& mdl, const PreviewCamera& cam)
{
	if (!mdl.valid || !mdl.pHdr || !mdl.hasBones) return;
	studiohdr_t* pHdr = mdl.pHdr;

	float lightDir[3] = { 0.45f, -0.65f, 0.60f };
	float lLen = sqrtf(lightDir[0] * lightDir[0] + lightDir[1] * lightDir[1] + lightDir[2] * lightDir[2]);
	lightDir[0] /= lLen; lightDir[1] /= lLen; lightDir[2] /= lLen;

	short* pskinref = (short*)(mdl.fileData + pHdr->skinindex);
	int numskinref = pHdr->numskinref;

	mstudiobodyparts_t* pbodyparts = (mstudiobodyparts_t*)(mdl.fileData + pHdr->bodypartindex);
	for (int bp = 0; bp < pHdr->numbodyparts; bp++)
	{
		int modelIndex = pbodyparts[bp].modelindex;
		mstudiomodel_t* psubmodel = (mstudiomodel_t*)(mdl.fileData + modelIndex);
		if (psubmodel->numverts <= 0) continue;

		vec3_t* pverts = (vec3_t*)(mdl.fileData + psubmodel->vertindex);
		unsigned char* pvertinfo = (unsigned char*)(mdl.fileData + psubmodel->vertinfoindex);
		vec3_t* pnorms = (vec3_t*)(mdl.fileData + psubmodel->normindex);
		unsigned char* pnorminfo = (unsigned char*)(mdl.fileData + psubmodel->norminfoindex);

		int numV = psubmodel->numverts;
		if (numV > 2048) numV = 2048;

		static float transVerts[2048][3];
		static float screenVerts[2048][3]; // [0]=sx, [1]=sy, [2]=cz
		static bool  vertValid[2048];

		for (int v = 0; v < numV; v++)
		{
			int bone = pvertinfo[v];
			if (bone < 0 || bone >= pHdr->numbones) bone = 0;
			VectorTransform(pverts[v], mdl.bonematrix[bone], transVerts[v]);
			vertValid[v] = PreviewWorldToScreen(cam, transVerts[v], screenVerts[v][0], screenVerts[v][1], screenVerts[v][2]);
		}

		mstudiomesh_t* pmesh = (mstudiomesh_t*)(mdl.fileData + psubmodel->meshindex);
		for (int m = 0; m < psubmodel->nummesh; m++)
		{
			int skinRef = pmesh[m].skinref;
			int texIdx = (skinRef >= 0 && skinRef < numskinref) ? pskinref[skinRef] : skinRef;

			float invW = 1.0f / 256.0f;
			float invH = 1.0f / 256.0f;
			bool hasTex = (texIdx >= 0 && texIdx < mdl.numTextures && mdl.glTexIds && mdl.glTexIds[texIdx]);
			if (hasTex)
			{
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, mdl.glTexIds[texIdx]);
				if (mdl.texWidths && mdl.texWidths[texIdx] > 0)
					invW = 1.0f / (float)mdl.texWidths[texIdx];
				if (mdl.texHeights && mdl.texHeights[texIdx] > 0)
					invH = 1.0f / (float)mdl.texHeights[texIdx];
			}
			else
			{
				glDisable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, 0);
			}

			short* ptricmds = (short*)(mdl.fileData + pmesh[m].triindex);
			while (*ptricmds != 0)
			{
				int count = *ptricmds++;
				GLenum mode = (count > 0) ? GL_TRIANGLE_STRIP : GL_TRIANGLE_FAN;
				if (count < 0) count = -count;

				glBegin(mode);
				for (int i = 0; i < count; i++)
				{
					short vi = ptricmds[0];
					short ni = ptricmds[1];
					short s = ptricmds[2];
					short t = ptricmds[3];
					ptricmds += 4;

					if (vi >= 0 && vi < numV && vertValid[vi])
					{
						float normTrans[3] = { 0, 0, 1 };
						if (ni >= 0 && ni < psubmodel->numnorms)
						{
							int nbone = pnorminfo[ni];
							if (nbone < 0 || nbone >= pHdr->numbones) nbone = 0;
							normTrans[0] = pnorms[ni][0] * mdl.bonematrix[nbone][0][0] + pnorms[ni][1] * mdl.bonematrix[nbone][0][1] + pnorms[ni][2] * mdl.bonematrix[nbone][0][2];
							normTrans[1] = pnorms[ni][0] * mdl.bonematrix[nbone][1][0] + pnorms[ni][1] * mdl.bonematrix[nbone][1][1] + pnorms[ni][2] * mdl.bonematrix[nbone][1][2];
							normTrans[2] = pnorms[ni][0] * mdl.bonematrix[nbone][2][0] + pnorms[ni][1] * mdl.bonematrix[nbone][2][1] + pnorms[ni][2] * mdl.bonematrix[nbone][2][2];
						}

						float dot = normTrans[0] * lightDir[0] + normTrans[1] * lightDir[1] + normTrans[2] * lightDir[2];
						if (dot < 0.0f) dot = 0.0f;
						float light = 0.38f + 0.62f * dot;
						if (light > 1.0f) light = 1.0f;

						float u = (float)s * invW;
						float v = (float)t * invH;
						float cz = screenVerts[vi][2];

						// OpenGL depth value mapped from camera distance cz
						float zNdc = (cz - cam.camPos[0]) / 80.0f;
						if (zNdc < -0.95f) zNdc = -0.95f;
						if (zNdc > 0.95f) zNdc = 0.95f;

						glColor4f(light, light, light, 1.0f);
						glTexCoord2f(u, v);
						glVertex3f(screenVerts[vi][0], screenVerts[vi][1], zNdc);
					}
				}
				glEnd();
			}
		}
	}
}

// OpenGL callback data for rendering 3D preview model
struct Preview3DCallbackData
{
	PreviewCamera cam;
	int screenW;
	int screenH;
	bool drawWeapon;
};

static void RenderPreview3DCallback(const ImDrawList* parent_list, const ImDrawCmd* cmd)
{
	Preview3DCallbackData* pData = (Preview3DCallbackData*)cmd->UserCallbackData;
	if (!pData) return;

	float scissorX1 = cmd->ClipRect.x;
	float scissorY1 = cmd->ClipRect.y;
	float scissorX2 = cmd->ClipRect.z;
	float scissorY2 = cmd->ClipRect.w;

	if (pData->cam.clipMin.x > scissorX1) scissorX1 = pData->cam.clipMin.x;
	if (pData->cam.clipMin.y > scissorY1) scissorY1 = pData->cam.clipMin.y;
	if (pData->cam.clipMax.x < scissorX2) scissorX2 = pData->cam.clipMax.x;
	if (pData->cam.clipMax.y < scissorY2) scissorY2 = pData->cam.clipMax.y;

	int scX = (int)scissorX1;
	int scY = (int)((float)pData->screenH - scissorY2);
	int scW = (int)(scissorX2 - scissorX1);
	int scH = (int)(scissorY2 - scissorY1);

	if (scW <= 0 || scH <= 0)
	{
		delete pData;
		return;
	}

	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);

	glEnable(GL_SCISSOR_TEST);
	glScissor(scX, scY, scW, scH);

	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_TRUE);

	glDisable(GL_CULL_FACE);

	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.3f);

	DrawPreviewStudioModelGL(g_PreviewPlayerModel, pData->cam);
	if (pData->drawWeapon)
	{
		DrawPreviewStudioModelGL(g_PreviewWeaponModel, pData->cam);
	}

#ifndef GL_COMBINE
#define GL_COMBINE 0x8570
#endif
#ifndef GL_COMBINE_RGB
#define GL_COMBINE_RGB 0x8571
#endif
#ifndef GL_COMBINE_ALPHA
#define GL_COMBINE_ALPHA 0x8572
#endif
#ifndef GL_SOURCE0_RGB
#define GL_SOURCE0_RGB 0x8580
#endif
#ifndef GL_SOURCE0_ALPHA
#define GL_SOURCE0_ALPHA 0x8588
#endif
#ifndef GL_OPERAND0_RGB
#define GL_OPERAND0_RGB 0x8590
#endif
#ifndef GL_OPERAND0_ALPHA
#define GL_OPERAND0_ALPHA 0x8598
#endif
#ifndef GL_CONSTANT
#define GL_CONSTANT 0x8576
#endif

	if (g_Settings.glow)
	{
		int gr = g_Settings.glow_r, gg = g_Settings.glow_g, gb = g_Settings.glow_b;
		if (g_Settings.glow_team_col)
		{
			if (g_iPreviewTeam == 1) { gr = g_Settings.tr; gg = g_Settings.tg; gb = g_Settings.tb; }
			else { gr = g_Settings.ctr; gg = g_Settings.ctg; gb = g_Settings.ctb; }
		}

		float power = g_Settings.glow_power;
		if (power < 0.5f) power = 0.5f;
		if (power > 5.0f) power = 5.0f;

		int gStyle = g_Settings.glow_style;

		glPushAttrib(GL_ALL_ATTRIB_BITS);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glDepthMask(GL_FALSE);
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDisable(GL_ALPHA_TEST);

		float glowColor[4] = { (float)gr / 255.0f, (float)gg / 255.0f, (float)gb / 255.0f, 1.0f };
		glEnable(GL_TEXTURE_2D);
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_REPLACE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_CONSTANT);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_REPLACE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_CONSTANT);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);

		if (gStyle == GLOW_STYLE_FULL || gStyle == GLOW_STYLE_BODY)
		{
			glowColor[3] = 0.12f + (power / 5.0f) * 0.28f;
			glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, glowColor);
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			DrawPreviewStudioModelGL(g_PreviewPlayerModel, pData->cam);
		}

		if (gStyle == GLOW_STYLE_FULL || gStyle == GLOW_STYLE_SHELL)
		{
			glowColor[3] = 0.35f + (power / 5.0f) * 0.50f;
			glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, glowColor);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glEnable(GL_LINE_SMOOTH);
			glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
			glLineWidth(1.0f + power * 0.7f);
			DrawPreviewStudioModelGL(g_PreviewPlayerModel, pData->cam);
		}

		glPopAttrib();
	}

	glBindTexture(GL_TEXTURE_2D, 0);
	glDisable(GL_TEXTURE_2D);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	delete pData;
}

// Live Interactive 3D Preview for X-Ray
static void RenderXRayLivePreview(float canvasW, float canvasH, float scale)
{
	ImVec2 canvas_size(canvasW, canvasH);
	ImVec2 p0 = ImGui::GetCursorScreenPos();
	ImVec2 p1 = ImVec2(p0.x + canvas_size.x, p0.y + canvas_size.y);
	ImDrawList* draw_list = ImGui::GetWindowDrawList();

	ImVec2 winClipMin = draw_list->GetClipRectMin();
	ImVec2 winClipMax = draw_list->GetClipRectMax();
	ImVec2 visibleMin(p0.x > winClipMin.x ? p0.x : winClipMin.x,
	                  p0.y > winClipMin.y ? p0.y : winClipMin.y);
	ImVec2 visibleMax(p1.x < winClipMax.x ? p1.x : winClipMax.x,
	                  p1.y < winClipMax.y ? p1.y : winClipMax.y);

	s_previewCanvasP0 = visibleMin;
	s_previewCanvasP1 = visibleMax;

	draw_list->PushClipRect(visibleMin, visibleMax, true);

	// Backgrounds
	if (g_iPreviewBgType == 0) // Dark Slate
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(18, 22, 29, 255), 6.0f);
	}
	else if (g_iPreviewBgType == 1) // Dust II Sandstone
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(185, 155, 110, 255), 6.0f);
	}
	else if (g_iPreviewBgType == 2) // Mirage Sky
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(95, 150, 215, 255), 6.0f);
	}
	else // Checkerboard
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(24, 28, 38, 255), 6.0f);
		int step = 16;
		for (int x = (int)p0.x; x < (int)p1.x; x += step)
		{
			for (int y = (int)p0.y; y < (int)p1.y; y += step)
			{
				if (((x / step) + (y / step)) % 2 == 0)
				{
					float rx1 = (float)x;
					float ry1 = (float)y;
					float rx2 = (rx1 + step > p1.x) ? p1.x : rx1 + step;
					float ry2 = (ry1 + step > p1.y) ? p1.y : ry1 + step;
					draw_list->AddRectFilled(ImVec2(rx1, ry1), ImVec2(rx2, ry2), IM_COL32(36, 44, 58, 255));
				}
			}
		}
	}

	draw_list->AddRect(p0, p1, IM_COL32(0, 180, 255, 140), 6.0f, 0, 1.2f);

	// Interactive mouse rotation and zoom of the 3D model
	ImGui::SetCursorScreenPos(p0);
	ImGui::InvisibleButton("##XRay3DPreviewCanvas", canvas_size);
	bool isHovered = ImGui::IsItemHovered();
	bool isActive = ImGui::IsItemActive();

	s_bPreviewCanvasHovered = isHovered && (visibleMin.y < visibleMax.y);

	if (isActive && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
	{
		ImGuiIO& io = ImGui::GetIO();
		g_flPreviewYaw += io.MouseDelta.x * 0.90f;
		while (g_flPreviewYaw < 0.0f) g_flPreviewYaw += 360.0f;
		while (g_flPreviewYaw >= 360.0f) g_flPreviewYaw -= 360.0f;
	}

	if (isHovered)
	{
		float wheel = ImGui::GetIO().MouseWheel;
		if (wheel != 0.0f)
		{
			g_flPreviewCamDist -= wheel * 6.0f;
			if (g_flPreviewCamDist < 70.0f) g_flPreviewCamDist = 70.0f;
			if (g_flPreviewCamDist > 190.0f) g_flPreviewCamDist = 190.0f;
			ImGui::GetIO().MouseWheel = 0.0f;
		}
	}

	if (isHovered && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
	{
		g_flPreviewYaw = 145.0f; // Reset to 3/4 tournament studio angle
		g_flPreviewCamDist = 125.0f; // Reset zoom to comfortable default view
	}

	ImVec2 center = ImVec2(p0.x + canvas_size.x * 0.5f, p0.y + canvas_size.y * 0.50f);

	if (!g_Settings.enable)
	{
		ImU32 disCol = IM_COL32(255, 60, 60, 160);
		draw_list->AddLine(ImVec2(center.x - 20.0f, center.y - 20.0f), ImVec2(center.x + 20.0f, center.y + 20.0f), disCol, 2.0f);
		draw_list->AddLine(ImVec2(center.x - 20.0f, center.y + 20.0f), ImVec2(center.x + 20.0f, center.y - 20.0f), disCol, 2.0f);
		draw_list->AddText(ImVec2(center.x - 45.0f, center.y + 30.0f), disCol, "X-RAY ВЫКЛЮЧЕН");
		return;
	}

	// Resolve which 3D model path to load
	const char* playerModelPath = NULL;
	const char* weaponModelPath = NULL;

	if (g_iPreviewModelChoice == 0) // Auto by preview team
	{
		if (g_iPreviewTeam == 1)
		{
			playerModelPath = "cstrike/models/player/leet/leet.mdl";
			weaponModelPath = "cstrike/models/p_ak47.mdl";
		}
		else
		{
			playerModelPath = "cstrike/models/player/urban/urban.mdl";
			weaponModelPath = "cstrike/models/p_m4a1.mdl";
		}
	}
	else
	{
		static const char* s_defaultModelPaths[] = {
			"",
			"cstrike/models/player/leet/leet.mdl",
			"cstrike/models/player/terror/terror.mdl",
			"cstrike/models/player/guerilla/guerilla.mdl",
			"cstrike/models/player/arctic/arctic.mdl",
			"cstrike/models/player/urban/urban.mdl",
			"cstrike/models/player/gsg9/gsg9.mdl",
			"cstrike/models/player/gign/gign.mdl",
			"cstrike/models/player/sas/sas.mdl",
			"cstrike/models/player/vip/vip.mdl",
			"cstrike/models/player/asuka/asuka.mdl"
		};

		if (g_iPreviewModelChoice >= 1 && g_iPreviewModelChoice <= 10)
		{
			playerModelPath = s_defaultModelPaths[g_iPreviewModelChoice];
			weaponModelPath = (g_iPreviewModelChoice <= 4) ? "cstrike/models/p_ak47.mdl" : "cstrike/models/p_m4a1.mdl";
		}
		else if (g_iPreviewModelChoice == 11 && g_szCustomModelPath[0])
		{
			playerModelPath = g_szCustomModelPath;
			weaponModelPath = (g_iPreviewTeam == 1) ? "cstrike/models/p_ak47.mdl" : "cstrike/models/p_m4a1.mdl";
		}
		else
		{
			playerModelPath = (g_iPreviewTeam == 1) ? "cstrike/models/player/leet/leet.mdl" : "cstrike/models/player/urban/urban.mdl";
			weaponModelPath = (g_iPreviewTeam == 1) ? "cstrike/models/p_ak47.mdl" : "cstrike/models/p_m4a1.mdl";
		}
	}

	// Load models
	bool modelLoaded = g_PreviewPlayerModel.Load(playerModelPath);
	if (!modelLoaded && g_iPreviewTeam == 1) modelLoaded = g_PreviewPlayerModel.Load("cstrike/models/player/terror/terror.mdl");
	if (!modelLoaded && g_iPreviewTeam != 1) modelLoaded = g_PreviewPlayerModel.Load("cstrike/models/player/gsg9/gsg9.mdl");

	bool weaponLoaded = false;
	if (weaponModelPath)
	{
		weaponLoaded = g_PreviewWeaponModel.Load(weaponModelPath);
	}

	// Setup 3D camera
	PreviewCamera cam;
	cam.center = center;
	cam.clipMin = visibleMin;
	cam.clipMax = visibleMax;
	cam.focal = (canvasH * 0.5f) / tanf(42.0f * 0.5f * (3.14159265f / 180.0f));

	cam.camPos[0] = g_flPreviewCamDist;
	cam.camPos[1] = 0.0f;
	cam.camPos[2] = -5.5f;

	cam.camFwd[0] = -1.0f; cam.camFwd[1] = 0.0f; cam.camFwd[2] = 0.0f;
	cam.camRight[0] = 0.0f; cam.camRight[1] = -1.0f; cam.camRight[2] = 0.0f;
	cam.camUp[0] = 0.0f; cam.camUp[1] = 0.0f; cam.camUp[2] = 1.0f;

	// Evaluate 3D standing skeleton animation
	int animSeq = 0;
	float animFps = 20.0f;
	if (g_PreviewPlayerModel.valid && g_PreviewPlayerModel.pHdr)
	{
		studiohdr_t* pHdr = g_PreviewPlayerModel.pHdr;
		animSeq = FindPreviewSequence(pHdr, g_PreviewPlayerModel.fileData, g_iPreviewAnimMode);
		if (animSeq >= 0 && animSeq < pHdr->numseq)
		{
			mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)(g_PreviewPlayerModel.fileData + pHdr->seqindex);
			if (pseqs[animSeq].fps > 1.0f)
				animFps = pseqs[animSeq].fps;
		}
	}

	float animTime = (float)ImGui::GetTime();
	float frameFrac = animTime * animFps;

	EvaluatePreviewBones(g_PreviewPlayerModel, animSeq, frameFrac, g_flPreviewYaw, 0);
	if (weaponLoaded)
	{
		MergeWeaponBones(g_PreviewWeaponModel, g_PreviewPlayerModel, g_flPreviewYaw);
	}

	// 1. OpenGL Hardware 3D Render Callback for the textured 3D player model and weapon
	if (modelLoaded && visibleMin.x < visibleMax.x && visibleMin.y < visibleMax.y)
	{
		SCREENINFO scrinfo;
		memset(&scrinfo, 0, sizeof(scrinfo));
		scrinfo.iSize = sizeof(scrinfo);
		gEngfuncs.pfnGetScreenInfo(&scrinfo);

		Preview3DCallbackData* pCbData = new Preview3DCallbackData();
		pCbData->cam = cam;
		pCbData->screenW = scrinfo.iWidth;
		pCbData->screenH = scrinfo.iHeight;
		pCbData->drawWeapon = weaponLoaded;

		draw_list->AddCallback(RenderPreview3DCallback, pCbData);
		draw_list->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
	}

	// Colors setup
	int r, g, b;
	if (g_Settings.common_color)
	{
		r = g_Settings.cr; g = g_Settings.cg; b = g_Settings.cb;
	}
	else
	{
		r = (g_iPreviewTeam == 1) ? g_Settings.tr : g_Settings.ctr;
		g = (g_iPreviewTeam == 1) ? g_Settings.tg : g_Settings.ctg;
		b = (g_iPreviewTeam == 1) ? g_Settings.tb : g_Settings.ctb;
	}
	int a = g_Settings.alpha;

	// Calculate 3D rotated bounding corners for the model in preview space
	float rad = g_flPreviewYaw * (3.1415926535f / 180.0f);
	float cosY = cosf(rad);
	float sinY = sinf(rad);
	float fwd[3] = { cosY, sinY, 0.0f };
	float right[3] = { sinY, -cosY, 0.0f };

	float xMin = -16.0f, xMax = 16.0f;
	float yMin = -16.0f, yMax = 16.0f;
	float zMin = -36.0f, zMax = 36.0f;

	float localPts[8][3] = {
		{ xMin, yMin, zMin }, { xMax, yMin, zMin }, { xMax, yMax, zMin }, { xMin, yMax, zMin },
		{ xMin, yMin, zMax }, { xMax, yMin, zMax }, { xMax, yMax, zMax }, { xMin, yMax, zMax }
	};

	float worldBoxPts[8][3];
	ImVec2 scrBoxPts[8];
	bool validBoxPts[8];
	float boxCz[8];

	float outMinX = 99999.0f, outMaxX = -99999.0f;
	float outMinY = 99999.0f, outMaxY = -99999.0f;

	for (int i = 0; i < 8; i++)
	{
		worldBoxPts[i][0] = fwd[0] * localPts[i][0] + right[0] * localPts[i][1];
		worldBoxPts[i][1] = fwd[1] * localPts[i][0] + right[1] * localPts[i][1];
		worldBoxPts[i][2] = localPts[i][2];

		validBoxPts[i] = PreviewWorldToScreen(cam, worldBoxPts[i], scrBoxPts[i].x, scrBoxPts[i].y, boxCz[i]);
		if (validBoxPts[i])
		{
			if (scrBoxPts[i].x < outMinX) outMinX = scrBoxPts[i].x;
			if (scrBoxPts[i].x > outMaxX) outMaxX = scrBoxPts[i].x;
			if (scrBoxPts[i].y < outMinY) outMinY = scrBoxPts[i].y;
			if (scrBoxPts[i].y > outMaxY) outMaxY = scrBoxPts[i].y;
		}
	}

	float boxW = (outMaxX > outMinX) ? (outMaxX - outMinX) : (canvasH * 0.28f);
	float boxH = (outMaxY > outMinY) ? (outMaxY - outMinY) : (canvasH * 0.58f);
	float boxX = outMinX;
	float boxY = outMinY;


	// 2. Real Studio Bone Skeleton projected from 3D model bones
	if (g_Settings.skeleton && g_PreviewPlayerModel.hasBones)
	{
		const auto& bm = g_PreviewPlayerModel.boneMap;
		int skelA = (g_Settings.skeleton_alpha > 0) ? g_Settings.skeleton_alpha : a;
		float skelTh = g_Settings.skeleton_thick;
		if (skelTh < 0.3f) skelTh = 0.3f;
		float baseThick = skelTh * scale;
		float shadowOffset = (baseThick <= 0.8f) ? 0.6f : (baseThick <= 1.2f ? 0.9f : (baseThick <= 1.8f ? 1.3f : 1.6f));
		int shadowA = (skelA * 150) / 255;
		ImU32 skelShadow = IM_COL32(0, 0, 0, shadowA);
		ImU32 skelCol = IM_COL32(r, g, b, skelA);

		auto DrawSkelBone = [&](int bA, int bB) {
			if (bA < 0 || bA >= g_PreviewPlayerModel.pHdr->numbones ||
			    bB < 0 || bB >= g_PreviewPlayerModel.pHdr->numbones)
				return;

			float wA[3] = { g_PreviewPlayerModel.bonematrix[bA][0][3], g_PreviewPlayerModel.bonematrix[bA][1][3], g_PreviewPlayerModel.bonematrix[bA][2][3] };
			float wB[3] = { g_PreviewPlayerModel.bonematrix[bB][0][3], g_PreviewPlayerModel.bonematrix[bB][1][3], g_PreviewPlayerModel.bonematrix[bB][2][3] };

			float sx1, sy1, cz1, sx2, sy2, cz2;
			if (PreviewWorldToScreen(cam, wA, sx1, sy1, cz1) && PreviewWorldToScreen(cam, wB, sx2, sy2, cz2))
			{
				draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelShadow, baseThick + shadowOffset);
				draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelCol, baseThick);
			}
		};

		// Head top to neck
		if (bm.head != -1)
		{
			float wHead[3] = { g_PreviewPlayerModel.bonematrix[bm.head][0][3], g_PreviewPlayerModel.bonematrix[bm.head][1][3], g_PreviewPlayerModel.bonematrix[bm.head][2][3] };
			float wHeadTop[3] = { wHead[0], wHead[1], wHead[2] + 7.0f };
			float sx1, sy1, cz1, sx2, sy2, cz2;
			if (PreviewWorldToScreen(cam, wHeadTop, sx1, sy1, cz1) && PreviewWorldToScreen(cam, wHead, sx2, sy2, cz2))
			{
				draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelShadow, baseThick + shadowOffset);
				draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelCol, baseThick);
			}
		}

		if (bm.head != -1 && bm.neck != -1) DrawSkelBone(bm.head, bm.neck);
		if (bm.neck != -1 && bm.spine3 != -1) DrawSkelBone(bm.neck, bm.spine3);
		if (bm.spine3 != -1 && bm.spine != -1) DrawSkelBone(bm.spine3, bm.spine);
		if (bm.spine != -1 && bm.pelvis != -1) DrawSkelBone(bm.spine, bm.pelvis);

		if (bm.l_shoulder != -1 && bm.neck != -1) DrawSkelBone(bm.l_shoulder, bm.neck);
		if (bm.r_shoulder != -1 && bm.neck != -1) DrawSkelBone(bm.r_shoulder, bm.neck);

		if (bm.l_shoulder != -1 && bm.l_upperarm != -1) DrawSkelBone(bm.l_shoulder, bm.l_upperarm);
		if (bm.l_upperarm != -1 && bm.l_forearm != -1) DrawSkelBone(bm.l_upperarm, bm.l_forearm);
		if (bm.l_forearm != -1 && bm.l_hand != -1) DrawSkelBone(bm.l_forearm, bm.l_hand);

		if (bm.r_shoulder != -1 && bm.r_upperarm != -1) DrawSkelBone(bm.r_shoulder, bm.r_upperarm);
		if (bm.r_upperarm != -1 && bm.r_forearm != -1) DrawSkelBone(bm.r_upperarm, bm.r_forearm);
		if (bm.r_forearm != -1 && bm.r_hand != -1) DrawSkelBone(bm.r_forearm, bm.r_hand);

		if (bm.pelvis != -1 && bm.l_thigh != -1) DrawSkelBone(bm.pelvis, bm.l_thigh);
		if (bm.l_thigh != -1 && bm.l_calf != -1) DrawSkelBone(bm.l_thigh, bm.l_calf);
		if (bm.l_calf != -1 && bm.l_foot != -1) DrawSkelBone(bm.l_calf, bm.l_foot);

		if (bm.pelvis != -1 && bm.r_thigh != -1) DrawSkelBone(bm.pelvis, bm.r_thigh);
		if (bm.r_thigh != -1 && bm.r_calf != -1) DrawSkelBone(bm.r_thigh, bm.r_calf);
		if (bm.r_calf != -1 && bm.r_foot != -1) DrawSkelBone(bm.r_calf, bm.r_foot);
	}

	// 3. Real 3D Head Hitbox & Highlight from mstudiobbox_t
	if (g_Settings.head > 0 && g_PreviewPlayerModel.hasBones)
	{
		int hr = r, hg = g, hb = b;
		if (g_Settings.head_custom_color)
		{
			hr = g_Settings.head_r;
			hg = g_Settings.head_g;
			hb = g_Settings.head_b;
		}

		float headThick = (g_Settings.thickness > 0.0f ? g_Settings.thickness * 0.85f : 1.1f) * scale;
		if (headThick < 0.5f) headThick = 0.5f;
		float headShadowOff = (headThick <= 0.8f) ? 0.6f : (headThick <= 1.2f ? 0.9f : 1.2f);

		int headBone = g_PreviewPlayerModel.boneMap.head;
		if (headBone < 0 || headBone >= g_PreviewPlayerModel.pHdr->numbones)
			headBone = 0;

		float hbbmin[3] = { -0.3f, -4.5f, -2.5f };
		float hbbmax[3] = {  8.0f,  4.5f,  2.5f };

		studiohdr_t* pHdr = g_PreviewPlayerModel.pHdr;
		if (pHdr->numhitboxes > 0 && pHdr->hitboxindex > 0)
		{
			mstudiobbox_t* pbboxes = (mstudiobbox_t*)(g_PreviewPlayerModel.fileData + pHdr->hitboxindex);
			for (int h = 0; h < pHdr->numhitboxes; h++)
			{
				if (pbboxes[h].group == 1) // HITGROUP_HEAD
				{
					headBone = pbboxes[h].bone;
					memcpy(hbbmin, pbboxes[h].bbmin, sizeof(hbbmin));
					memcpy(hbbmax, pbboxes[h].bbmax, sizeof(hbbmax));
					break;
				}
			}
		}

		float hCorners[8][3];
		ImVec2 scrHCorners[8];
		bool validHCorners[8];
		float hcz[8];

		for (int c = 0; c < 8; c++)
		{
			float lpt[3] = {
				(c & 1) ? hbbmax[0] : hbbmin[0],
				(c & 2) ? hbbmax[1] : hbbmin[1],
				(c & 4) ? hbbmax[2] : hbbmin[2]
			};
			VectorTransform(lpt, g_PreviewPlayerModel.bonematrix[headBone], hCorners[c]);
			validHCorners[c] = PreviewWorldToScreen(cam, hCorners[c], scrHCorners[c].x, scrHCorners[c].y, hcz[c]);
		}

		float hCenterLocal[3] = { (hbbmin[0] + hbbmax[0]) * 0.5f, (hbbmin[1] + hbbmax[1]) * 0.5f, (hbbmin[2] + hbbmax[2]) * 0.5f };
		float hCenterWorld[3];
		VectorTransform(hCenterLocal, g_PreviewPlayerModel.bonematrix[headBone], hCenterWorld);
		ImVec2 scrHCenter;
		float hCenterCz;
		bool validHCenter = PreviewWorldToScreen(cam, hCenterWorld, scrHCenter.x, scrHCenter.y, hCenterCz);

		// 3D Oriented Head Hitbox (modes 1 & 2)
		if (g_Settings.head == 1 || g_Settings.head == 2)
		{
			static const int hfaces[6][4] = {
				{ 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 },
				{ 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 }
			};

			ImU32 faceCol = IM_COL32(hr, hg, hb, (a * 35) / 255);
			for (int f = 0; f < 6; f++)
			{
				int i0 = hfaces[f][0], i1 = hfaces[f][1], i2 = hfaces[f][2], i3 = hfaces[f][3];
				if (validHCorners[i0] && validHCorners[i1] && validHCorners[i2] && validHCorners[i3])
				{
					ImVec2 quad[4] = { scrHCorners[i0], scrHCorners[i1], scrHCorners[i2], scrHCorners[i3] };
					draw_list->AddConvexPolyFilled(quad, 4, faceCol);
				}
			}

			static const int hedges[12][2] = {
				{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
				{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
				{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
			};

			for (int e = 0; e < 12; e++)
			{
				int iA = hedges[e][0], iB = hedges[e][1];
				if (validHCorners[iA] && validHCorners[iB])
				{
					draw_list->AddLine(scrHCorners[iA], scrHCorners[iB], IM_COL32(0, 0, 0, (a * 170) / 255), headThick + headShadowOff);
					draw_list->AddLine(scrHCorners[iA], scrHCorners[iB], IM_COL32(hr, hg, hb, a), headThick);
				}
			}
		}

		// Glow Aura / Pip / Dot (modes 1, 3, 4)
		if (validHCenter)
		{
			float dx = hbbmax[0] - hbbmin[0];
			float dy = hbbmax[1] - hbbmin[1];
			float dz = hbbmax[2] - hbbmin[2];
			float headRadius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
			if (headRadius < 4.0f) headRadius = 6.5f;

			float ptUp[3] = { hCenterWorld[0], hCenterWorld[1], hCenterWorld[2] + headRadius };
			float scUpX, scUpY, scUpCz;
			float screenR = 7.0f * scale;
			if (PreviewWorldToScreen(cam, ptUp, scUpX, scUpY, scUpCz))
			{
				screenR = fabsf(scUpY - scrHCenter.y);
			}
			if (screenR < 4.0f * scale) screenR = 4.0f * scale;
			if (screenR > 35.0f * scale) screenR = 35.0f * scale;

			if (g_Settings.head == 1 || g_Settings.head == 3)
			{
				draw_list->AddCircleFilled(scrHCenter, screenR * 1.35f, IM_COL32(hr, hg, hb, (a * 35) / 255), 20);
				draw_list->AddCircleFilled(scrHCenter, screenR * 0.90f, IM_COL32(hr, hg, hb, (a * 55) / 255), 20);
				draw_list->AddCircle(scrHCenter, screenR + 1.0f, IM_COL32(0, 0, 0, (a * 170) / 255), 20, headThick + headShadowOff);
				draw_list->AddCircle(scrHCenter, screenR, IM_COL32(hr, hg, hb, a), 20, headThick);
				draw_list->AddCircleFilled(scrHCenter, 2.0f, IM_COL32(0, 0, 0, (a * 200) / 255));
				draw_list->AddCircleFilled(scrHCenter, 1.3f, IM_COL32(255, 255, 255, a));
			}
			else if (g_Settings.head == 4) // CS2 Precision Dot
			{
				float pipR = screenR * 0.55f;
				draw_list->AddCircle(scrHCenter, pipR + 1.0f, IM_COL32(0, 0, 0, (a * 190) / 255), 16, headThick + headShadowOff);
				draw_list->AddCircle(scrHCenter, pipR, IM_COL32(hr, hg, hb, a), 16, headThick);
				draw_list->AddCircleFilled(scrHCenter, 1.6f, IM_COL32(255, 255, 255, a));
			}
		}
	}

	// 4. Bounding Box & Overlays
	if (g_Settings.box > 0)
	{
		float th = g_Settings.thickness * scale;
		if (th < 0.3f) th = 0.3f;
		float boxShadowOff = (th <= 0.8f) ? 0.6f : (th <= 1.2f ? 0.9f : (th <= 2.0f ? 1.3f : 1.7f));
		float outTh = th + boxShadowOff;
		ImU32 shadowCol = IM_COL32(0, 0, 0, (a * 160) / 255);
		ImU32 boxCol = IM_COL32(r, g, b, a);

		if (g_Settings.box_style == 0) // 3D Box (Real 3D Rotated Parallelepiped)
		{
			// Volumetric 3D HP fill inside box
			if (g_Settings.health == 2 || g_Settings.health == 3)
			{
				float hpFrac = (g_iPreviewTeam == 1) ? 0.20f : 1.0f;
				float zHp = zMin + (zMax - zMin) * hpFrac;
				int fillA = (g_Settings.hp_fill_alpha * a) / 100;
				if (fillA < 5) fillA = 5;
				ImU32 hpFillCol = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, fillA) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, fillA) : IM_COL32(235, 55, 65, fillA));

				float hpLocalPts[8][3] = {
					{ xMin, yMin, zMin }, { xMax, yMin, zMin }, { xMax, yMax, zMin }, { xMin, yMax, zMin },
					{ xMin, yMin, zHp },  { xMax, yMin, zHp },  { xMax, yMax, zHp },  { xMin, yMax, zHp }
				};

				ImVec2 scrHp[8];
				bool validHp[8];
				float hpCz[8];
				for (int k = 0; k < 8; k++)
				{
					float w[3] = { fwd[0] * hpLocalPts[k][0] + right[0] * hpLocalPts[k][1],
					               fwd[1] * hpLocalPts[k][0] + right[1] * hpLocalPts[k][1],
					               hpLocalPts[k][2] };
					validHp[k] = PreviewWorldToScreen(cam, w, scrHp[k].x, scrHp[k].y, hpCz[k]);
				}

				static const int faceIndices[6][4] = {
					{ 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 },
					{ 0, 1, 5, 4 }, { 4, 5, 6, 7 }, { 0, 3, 2, 1 }
				};

				float faceNormals[6][3] = {
					{  fwd[0],   fwd[1],   0.0f },
					{  right[0], right[1], 0.0f },
					{ -fwd[0],  -fwd[1],   0.0f },
					{ -right[0],-right[1], 0.0f },
					{  0.0f,     0.0f,     1.0f },
					{  0.0f,     0.0f,    -1.0f }
				};

				for (int f = 0; f < 6; f++)
				{
					int i0 = faceIndices[f][0], i1 = faceIndices[f][1], i2 = faceIndices[f][2], i3 = faceIndices[f][3];
					if (validHp[i0] && validHp[i1] && validHp[i2] && validHp[i3])
					{
						float dot = faceNormals[f][0] * (0.0f - cam.camPos[0]) +
						            faceNormals[f][1] * (0.0f - cam.camPos[1]) +
						            faceNormals[f][2] * (0.0f - cam.camPos[2]);
						if (dot < 0.0f)
						{
							draw_list->AddQuadFilled(scrHp[i0], scrHp[i1], scrHp[i2], scrHp[i3], hpFillCol);
						}
					}
				}

				if (hpFrac < 1.0f && validHp[4] && validHp[5] && validHp[6] && validHp[7])
				{
					ImU32 rimCol = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, (a * 180) / 255) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, (a * 180) / 255) : IM_COL32(235, 55, 65, (a * 180) / 255));
					draw_list->AddLine(scrHp[4], scrHp[5], rimCol, 1.2f);
					draw_list->AddLine(scrHp[5], scrHp[6], rimCol, 1.2f);
					draw_list->AddLine(scrHp[6], scrHp[7], rimCol, 1.2f);
					draw_list->AddLine(scrHp[7], scrHp[4], rimCol, 1.2f);
				}
			}

			static const int boxEdges[12][2] = {
				{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
				{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
				{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
			};

			for (int e = 0; e < 12; e++)
			{
				int i1 = boxEdges[e][0], i2 = boxEdges[e][1];
				if (validBoxPts[i1] && validBoxPts[i2])
				{
					draw_list->AddLine(scrBoxPts[i1], scrBoxPts[i2], shadowCol, th + boxShadowOff);
					draw_list->AddLine(scrBoxPts[i1], scrBoxPts[i2], boxCol, th);
				}
			}

			// 3D Sight Line forward
			if (g_Settings.sight_line)
			{
				float headZ = 23.0f;
				float sA[3] = { fwd[0] * 16.0f, fwd[1] * 16.0f, headZ };
				float sB[3] = { fwd[0] * 45.0f, fwd[1] * 45.0f, headZ };
				float sx1, sy1, cz1, sx2, sy2, cz2;
				if (PreviewWorldToScreen(cam, sA, sx1, sy1, cz1) && PreviewWorldToScreen(cam, sB, sx2, sy2, cz2))
				{
					draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), shadowCol, th + boxShadowOff);
					draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(255, 255, 255, a), th);
				}
			}
		}
		else
		{
			// 2D Box Styles
			if (g_Settings.fill_alpha > 0)
			{
				draw_list->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), IM_COL32(r, g, b, (g_Settings.fill_alpha * a) / 255));
			}

			if (g_Settings.box_style == 1 || g_Settings.box_style == 3) // Corners
			{
				float cPct = (float)g_Settings.corner_len / 100.0f;
				float len = boxW * cPct;
				if (len > boxW * 0.45f) len = boxW * 0.45f;
				if (len > boxH * 0.45f) len = boxH * 0.45f;

				if (g_Settings.box_style == 3) // Glow
				{
					draw_list->AddRect(ImVec2(boxX - 2, boxY - 2), ImVec2(boxX + boxW + 2, boxY + boxH + 2), IM_COL32(r, g, b, (a * 50) / 255), 0, 0, th + boxShadowOff);
				}

				float out = 1.0f;
				draw_list->AddRectFilled(ImVec2(boxX - out, boxY - out), ImVec2(boxX + len + out, boxY + outTh), shadowCol);
				draw_list->AddRectFilled(ImVec2(boxX - out, boxY - out), ImVec2(boxX + outTh, boxY + len + out), shadowCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - len - out, boxY - out), ImVec2(boxX + boxW + out, boxY + outTh), shadowCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - th - out, boxY - out), ImVec2(boxX + boxW + out, boxY + len + out), shadowCol);

				draw_list->AddRectFilled(ImVec2(boxX - out, boxY + boxH - th - out), ImVec2(boxX + len + out, boxY + boxH + out), shadowCol);
				draw_list->AddRectFilled(ImVec2(boxX - out, boxY + boxH - len - out), ImVec2(boxX + outTh, boxY + boxH + out), shadowCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - len - out, boxY + boxH - th - out), ImVec2(boxX + boxW + out, boxY + boxH + out), shadowCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - th - out, boxY + boxH - len - out), ImVec2(boxX + boxW + out, boxY + boxH + out), shadowCol);

				draw_list->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + len, boxY + th), boxCol);
				draw_list->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + th, boxY + len), boxCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - len, boxY), ImVec2(boxX + boxW, boxY + th), boxCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - th, boxY), ImVec2(boxX + boxW, boxY + len), boxCol);

				draw_list->AddRectFilled(ImVec2(boxX, boxY + boxH - th), ImVec2(boxX + len, boxY + boxH), boxCol);
				draw_list->AddRectFilled(ImVec2(boxX, boxY + boxH - len), ImVec2(boxX + th, boxY + boxH), boxCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - len, boxY + boxH - th), ImVec2(boxX + boxW, boxY + boxH), boxCol);
				draw_list->AddRectFilled(ImVec2(boxX + boxW - th, boxY + boxH - len), ImVec2(boxX + boxW, boxY + boxH), boxCol);
			}
			else if (g_Settings.box_style == 2) // Full Rect
			{
				draw_list->AddRect(ImVec2(boxX - 1.0f, boxY - 1.0f), ImVec2(boxX + boxW + 1.0f, boxY + boxH + 1.0f), shadowCol, 0, 0, th + boxShadowOff);
				draw_list->AddRect(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), boxCol, 0, 0, th);
			}

			// 2D Health fill inside 2D box
			if (g_Settings.health == 2 || g_Settings.health == 3)
			{
				float hpFrac = (g_iPreviewTeam == 1) ? 0.20f : 1.0f;
				float fillH = boxH * hpFrac;
				float fillTop = boxY + (boxH - fillH);
				int fillA = (g_Settings.hp_fill_alpha * a) / 100;
				if (fillA < 5) fillA = 5;
				ImU32 hpFillCol = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, fillA) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, fillA) : IM_COL32(235, 55, 65, fillA));
				draw_list->AddRectFilled(ImVec2(boxX, fillTop), ImVec2(boxX + boxW, boxY + boxH), hpFillCol, 2.0f);
			}
		}
	}

	// 5. Feet screen anchor for tracer rays and snaplines
	float feetWorld[3] = { 0.0f, 0.0f, -36.0f };
	float feetSx, feetSy, feetCz;
	bool validFeet = PreviewWorldToScreen(cam, feetWorld, feetSx, feetSy, feetCz);
	float feetAnchorX = validFeet ? feetSx : center.x;
	float feetAnchorY = validFeet ? feetSy : (boxY + boxH);

	// Tracer Ray (dynamic enemy / teammate ray)
	if (g_Settings.rays || g_Settings.team_rays)
	{
		float rayStartX = p0.x + canvas_size.x * 0.5f;
		float rayStartY = p0.y + canvas_size.y;
		float rThick = 2.4f;
		int rR = 255, rG = 255, rB = 255;
		if (g_Settings.rays_human_pink)
		{
			// Pink tone for human target at medium range
			rR = 255; rG = 75; rB = 145;
		}
		else
		{
			// Amber tone
			rR = 255; rG = 185; rB = 35;
		}
		draw_list->AddLine(ImVec2(rayStartX, rayStartY), ImVec2(feetAnchorX, feetAnchorY), IM_COL32(0, 0, 0, (a * 140) / 255), rThick + 1.0f);
		draw_list->AddLine(ImVec2(rayStartX, rayStartY), ImVec2(feetAnchorX, feetAnchorY), IM_COL32(rR, rG, rB, (a * 210) / 255), rThick);
	}

	// Snaplines
	if (g_Settings.snaplines)
	{
		ImU32 snapCol = IM_COL32(r, g, b, (a * 90) / 255);
		draw_list->AddLine(ImVec2(p0.x + canvas_size.x * 0.5f, p1.y), ImVec2(feetAnchorX, feetAnchorY), snapCol, 1.2f);
	}

	// Left Health Bar (modes 1 and 3)
	if (g_Settings.health == 1 || g_Settings.health == 3)
	{
		float barW = 2.5f * scale;
		float barX = boxX - barW - 3.5f * scale;
		float barY = boxY;

		draw_list->AddRectFilled(ImVec2(barX - 0.5f, barY - 0.5f), ImVec2(barX + barW + 0.5f, barY + boxH + 0.5f), IM_COL32(10, 14, 20, (a * 210) / 255), 1.5f);
		float hpFrac = (g_iPreviewTeam == 1) ? 0.20f : 1.0f;
		float curBarH = boxH * hpFrac;
		float curBarY = barY + (boxH - curBarH);
		ImU32 hpColor = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, a) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, a) : IM_COL32(235, 55, 65, a));
		draw_list->AddRectFilled(ImVec2(barX, curBarY), ImVec2(barX + barW, barY + boxH), hpColor, 1.5f);
	}

	// Modern Esports Nickname Badge (Head Capsule)
	if (g_Settings.name)
	{
		const char* sampleName = (g_iPreviewTeam == 1) ? "s1mple" : "b1t";

		ImVec2 nameSz = ImGui::CalcTextSize(sampleName);

		float padX = 6.0f * scale;
		float padY = 2.0f * scale;
		float badgeH = nameSz.y + padY * 2.0f;

		float avSz = nameSz.y;
		bool showAvatar = g_Settings.avatar;
		float avGap = showAvatar ? (3.5f * scale) : 0.0f;
		float avW = showAvatar ? (avSz + avGap) : 0.0f;

		float badgeW = nameSz.x + avW + padX * 2.0f + 2.0f * scale;
		float badgeX = (boxX + boxW * 0.5f) - badgeW * 0.5f;
		float badgeY = boxY - badgeH - 3.5f * scale;

		draw_list->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), IM_COL32(12, 16, 24, (a * 190) / 255), 4.0f);
		draw_list->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + 2.5f * scale, badgeY + badgeH), IM_COL32(r, g, b, a), 4.0f, ImDrawFlags_RoundCornersLeft);
		draw_list->AddRect(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), IM_COL32(50, 65, 85, (a * 140) / 255), 4.0f, 0, 1.0f);

		float curDrawX = badgeX + padX + 2.0f * scale;
		if (showAvatar)
		{
			float avY = badgeY + (badgeH - avSz) * 0.5f;
			ImU32 avCol = (g_iPreviewTeam == 1) ? IM_COL32(235, 125, 35, 200) : IM_COL32(45, 155, 245, 200);
			draw_list->AddRectFilled(ImVec2(curDrawX, avY), ImVec2(curDrawX + avSz, avY + avSz), avCol, 1.0f);
			draw_list->AddRect(ImVec2(curDrawX, avY), ImVec2(curDrawX + avSz, avY + avSz), IM_COL32(255, 255, 255, (a * 90) / 255), 1.0f);
			curDrawX += avSz + avGap;
		}

		float textY = badgeY + padY;
		draw_list->AddText(ImVec2(curDrawX + 1.0f, textY + 1.0f), IM_COL32(0, 0, 0, (a * 190) / 255), sampleName);
		draw_list->AddText(ImVec2(curDrawX, textY), IM_COL32(245, 248, 252, 255), sampleName);
	}

	// Distance docked to bottom-right corner of box
	if (g_Settings.distance)
	{
		const char* sampleDist = "14m";
		ImVec2 txtSz = ImGui::CalcTextSize(sampleDist);
		float padX = 4.0f * scale;
		float padY = 1.5f * scale;
		float dW = txtSz.x + padX * 2.0f;
		float dH = txtSz.y + padY * 2.0f;
		float dX = boxX + boxW - dW;
		float dY = boxY + boxH + 2.0f * scale;

		draw_list->AddRectFilled(ImVec2(dX, dY), ImVec2(dX + dW, dY + dH), IM_COL32(12, 16, 24, (a * 185) / 255), 2.5f);
		draw_list->AddRect(ImVec2(dX, dY), ImVec2(dX + dW, dY + dH), IM_COL32(55, 70, 90, (a * 130) / 255), 2.5f, 0, 1.0f);
		draw_list->AddText(ImVec2(dX + padX + 1.0f, dY + padY + 1.0f), IM_COL32(0, 0, 0, (a * 180) / 255), sampleDist);
		draw_list->AddText(ImVec2(dX + padX, dY + padY), IM_COL32(190, 220, 240, 255), sampleDist);
	}

	// Instruction hint in bottom-left corner of preview canvas
	draw_list->AddText(ImVec2(p0.x + 8.0f * scale, p1.y - 18.0f * scale), IM_COL32(160, 190, 220, 180), "ЛКМ: вращать | Колесо: зум | ПКМ: сброс");

	draw_list->PopClipRect();
}

// Window Render Function
static void RenderSpecXRayWindow(int screenW, int screenH, float scale)
{
	float winW = 890.0f * scale;
	float winH = 610.0f * scale;
	if (winW > (float)screenW * 0.96f) winW = (float)screenW * 0.96f;
	if (winH > (float)screenH * 0.94f) winH = (float)screenH * 0.94f;

	ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_FirstUseEver);

	static bool s_bFirstPos = true;
	if (s_bFirstPos)
	{
		ImGui::SetNextWindowPos(ImVec2(((float)screenW - winW) * 0.5f, ((float)screenH - winH) * 0.5f), ImGuiCond_Always);
		s_bFirstPos = false;
	}

	ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse;
	char titleBuf[128];
	snprintf(titleBuf, sizeof(titleBuf), "  Caster X-Ray Broadcast Studio v2.1  ###XRayStudioWin");

	if (ImGui::Begin(titleBuf, &g_bMenuOpen, flags))
	{
		if (g_pFontBold) ImGui::PushFont(g_pFontBold);
		ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.00f), "НАСТРОЙКА ТУРНИРНОГО X-RAY И ВИДА ОТ 3-ГО ЛИЦА");
		if (g_pFontBold) ImGui::PopFont();

		ImGui::SameLine();
		ImGui::TextDisabled(" [F5 / spec_xray_menu]");

		// Top Master Row
		bool masterChanged = false;
		if (ImGui::Checkbox("Включить Caster X-Ray", &g_Settings.enable)) masterChanged = true;
		ImGui::SameLine(0, 14.0f * scale);
		if (ImGui::Checkbox("Тестовый режим (Видеть всех)", &g_Settings.test_mode_all)) masterChanged = true;
		ImGui::SameLine(0, 14.0f * scale);
		if (ImGui::Checkbox("PVS Анблокер", &g_Settings.unblock_pvs)) masterChanged = true;
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Снимает PVS-блокировку движка на локальном сервере, чтобы дальние враги за стенами всегда передавались и не застывали.");
		ImGui::SameLine(0, 14.0f * scale);
		if (ImGui::Checkbox("Вид от 3-го лица", &g_Settings.tp_enable)) masterChanged = true;
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Включает режим камеры от третьего лица с точным сведением пуль в прицел и неизменной сенсой мыши.");

		if (masterChanged)
		{
			SpecXRayGUI_SyncUIToCVars();
		}

		ImGui::Separator();

		// Two Column Layout
		float rightColW = 345.0f * scale;
		float availW = ImGui::GetContentRegionAvail().x;
		float leftColW = availW - rightColW - (10.0f * scale);
		if (leftColW < 380.0f * scale) leftColW = 380.0f * scale;

		// ================= LEFT COLUMN: TABS =================
		ImGui::BeginChild("LeftTabsPanel", ImVec2(leftColW, 0), false);
		{
			if (ImGui::BeginTabBar("XRayTabs", ImGuiTabBarFlags_None))
			{
				// TAB 1: ВСЕ НАСТРОЙКИ X-RAY (ЛОГИЧНЫЕ 3 СЕКЦИИ)
				if (ImGui::BeginTabItem("Настройки X-Ray"))
				{
					bool changed = false;
					float labelW = 140.0f * scale;

					// --- СЕКЦИЯ 1: ФОРМА И ГЕОМЕТРИЯ РАМКИ ---
					DrawSectionHeader("1. Форма и геометрия рамки");

					int curBoxChoice = (g_Settings.box == 0) ? 4 : g_Settings.box_style;
					const char* boxChoices[] = {
						"3D Куб / Параллелепипед (3D Box)",
						"2D CS2 Уголки (Corner Brackets)",
						"2D Полная рамка (Rectangle)",
						"2D Неоновые уголки с Glow",
						"Рамка отключена"
					};
					if (ImGui::Combo("Форма рамки", &curBoxChoice, boxChoices, 5))
					{
						if (curBoxChoice == 4)
						{
							g_Settings.box = 0;
						}
						else
						{
							g_Settings.box = 1;
							g_Settings.box_style = curBoxChoice;
						}
						changed = true;
					}

					if (g_Settings.box > 0)
					{
						if (DrawSettingSliderFloat("Толщина линий", &g_Settings.thickness, 0.4f, 4.0f, 0.2f, "px", labelW)) changed = true;

						if (g_Settings.box_style == 0) // 3D Box
						{
							if (ImGui::Checkbox("Линия взгляда из 3D куба (куда целится игрок)", &g_Settings.sight_line)) changed = true;
							if (ImGui::IsItemHovered())
								ImGui::SetTooltip("Отображает луч взгляда из головы игрока через стену.");
						}
						else if (g_Settings.box_style == 1 || g_Settings.box_style == 3) // 2D Corners
						{
							if (DrawSettingSlider("Длина уголков", &g_Settings.corner_len, 15, 45, "%", labelW)) changed = true;
						}

						if (g_Settings.box_style != 0) // 2D interior tint
						{
							if (DrawSettingSlider("Фоновая заливка", &g_Settings.fill_alpha, 0, 70, "%", labelW)) changed = true;
						}
					}

					// --- СЕКЦИЯ 2: ЦВЕТА И ПРОЗРАЧНОСТЬ ---
					DrawSectionHeader("2. Цвета и прозрачность");

					if (ImGui::Checkbox("Единый цвет для всех (без деления на T и CT)", &g_Settings.common_color)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Отображает единый цвет рамок и для союзников, и для врагов.");

					if (g_Settings.common_color)
					{
						struct QCol { const char* name; int r, g, b; ImVec4 col; };
						static const QCol qcols[] = {
							{ "Бирюзовый",  0, 220, 255, ImVec4(0.00f, 0.86f, 1.00f, 1.0f) },
							{ "Зеленый",    0, 255, 120, ImVec4(0.00f, 1.00f, 0.47f, 1.0f) },
							{ "Желтый",   255, 210,  30, ImVec4(1.00f, 0.82f, 0.12f, 1.0f) },
							{ "Оранжевый",255, 120,  20, ImVec4(1.00f, 0.47f, 0.08f, 1.0f) },
							{ "Пурпурный",190,  80, 255, ImVec4(0.75f, 0.31f, 1.00f, 1.0f) },
							{ "Красный",  255,  50,  50, ImVec4(1.00f, 0.20f, 0.20f, 1.0f) },
							{ "Белый",    255, 255, 255, ImVec4(0.95f, 0.95f, 0.95f, 1.0f) },
							{ "Синий",     60, 150, 255, ImVec4(0.24f, 0.59f, 1.00f, 1.0f) },
						};

						float chipW = 28.0f * scale;
						float chipH = 22.0f * scale;
						ImGui::TextDisabled("Быстрый цвет:");
						ImGui::SameLine();
						for (int qc = 0; qc < 8; qc++)
						{
							ImGui::PushID(qc);
							bool isCur = (g_Settings.cr == qcols[qc].r && g_Settings.cg == qcols[qc].g && g_Settings.cb == qcols[qc].b);
							if (isCur)
							{
								ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
							}
							ImGui::PushStyleColor(ImGuiCol_Button, qcols[qc].col);
							ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(qcols[qc].col.x * 1.15f, qcols[qc].col.y * 1.15f, qcols[qc].col.z * 1.15f, 1.0f));
							ImGui::PushStyleColor(ImGuiCol_ButtonActive, qcols[qc].col);

							if (ImGui::Button("##qcol", ImVec2(chipW, chipH)))
							{
								g_Settings.cr = qcols[qc].r;
								g_Settings.cg = qcols[qc].g;
								g_Settings.cb = qcols[qc].b;
								changed = true;
							}
							ImGui::PopStyleColor(isCur ? 4 : 3);
							if (qc < 7) ImGui::SameLine(0, 3.0f * scale);
							ImGui::PopID();
						}

						float cCol[3] = { g_Settings.cr / 255.0f, g_Settings.cg / 255.0f, g_Settings.cb / 255.0f };
						if (ImGui::ColorEdit3("Основной цвет##comcol", cCol))
						{
							g_Settings.cr = (int)(cCol[0] * 255.0f + 0.5f);
							g_Settings.cg = (int)(cCol[1] * 255.0f + 0.5f);
							g_Settings.cb = (int)(cCol[2] * 255.0f + 0.5f);
							changed = true;
						}
					}
					else
					{
						float tCol[3] = { g_Settings.tr / 255.0f, g_Settings.tg / 255.0f, g_Settings.tb / 255.0f };
						if (ImGui::ColorEdit3("Террористы (T)##tcol", tCol))
						{
							g_Settings.tr = (int)(tCol[0] * 255.0f + 0.5f);
							g_Settings.tg = (int)(tCol[1] * 255.0f + 0.5f);
							g_Settings.tb = (int)(tCol[2] * 255.0f + 0.5f);
							changed = true;
						}

						float ctCol[3] = { g_Settings.ctr / 255.0f, g_Settings.ctg / 255.0f, g_Settings.ctb / 255.0f };
						if (ImGui::ColorEdit3("Спецназ (CT)##ctcol", ctCol))
						{
							g_Settings.ctr = (int)(ctCol[0] * 255.0f + 0.5f);
							g_Settings.ctg = (int)(ctCol[1] * 255.0f + 0.5f);
							g_Settings.ctb = (int)(ctCol[2] * 255.0f + 0.5f);
							changed = true;
						}
					}

					int alphaPct = (int)((float)g_Settings.alpha / 255.0f * 100.0f + 0.5f);
					if (DrawSettingSlider("Яркость оверлея", &alphaPct, 10, 100, "%", labelW))
					{
						g_Settings.alpha = (alphaPct * 255) / 100;
						changed = true;
					}

					if (DrawSettingSlider("Дальность затухания", &g_Settings.fade_dist, 0, 180, "м", labelW)) changed = true;
					if (g_Settings.fade_dist == 0)
						ImGui::TextDisabled("  (0 м = видно на всю карту без затухания)");

					// --- СЕКЦИЯ 3: ИНДИКАТОРЫ И ДАННЫЕ ---
					DrawSectionHeader("3. Индикаторы и данные игрока");

					if (ImGui::Checkbox("Никнейм игрока над головой", &g_Settings.name)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Отображать плашку с именем только над настоящими игроками (боты игнорируются)");
					if (g_Settings.name)
					{
						ImGui::SameLine(0, 14.0f * scale);
						if (ImGui::Checkbox("Аватарка Steam", &g_Settings.avatar)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Подгружать и отображать аватарку Steam рядом с ником игроков");
					}

					const char* hpStyles[] = {
						"Выключена",
						"Полоска здоровья (слева)",
						"Заливка в рамку X-Ray",
						"Полоска + Заливка в рамку"
					};
					if (ImGui::Combo("Отображение HP", &g_Settings.health, hpStyles, 4)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Стиль отображения здоровья: полоска слева или цветная заливка внутри рамки X-Ray по уровню HP");

					if (g_Settings.health == 2 || g_Settings.health == 3)
					{
						if (DrawSettingSlider("Прозрачность заливки HP", &g_Settings.hp_fill_alpha, 5, 80, "%", labelW)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Прозрачность заливки рамки, меняющей уровень и цвет в зависимости от HP игрока");
					}

					if (ImGui::Checkbox("Дистанция в метрах под ногами", &g_Settings.distance)) changed = true;

					if (ImGui::Checkbox("Лучи к врагам (от модельки)", &g_Settings.rays)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Динамические лучи от модельки снизу к каждому из врагов.\nЦвет и толщина адаптивно меняются по дистанции (красный и толще вблизи, белый вдали, желтея на 20-30м).");

					if (ImGui::Checkbox("Лучи к тиммейтам (от модельки)", &g_Settings.team_rays)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Динамические лучи от модельки снизу к каждому из союзников.\nЦвет и толщина адаптивно меняются по дистанции аналогично лучам к врагам.");

					if (g_Settings.rays || g_Settings.team_rays)
					{
						ImGui::Indent(18.0f * scale);
						if (ImGui::Checkbox("Розовые лучи к людям (не ботам)", &g_Settings.rays_human_pink)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Если цель — человек (не бот), луч начинается с розового цвета вместо белого, становясь красным при приближении.");
						ImGui::Unindent(18.0f * scale);
					}

					const char* headModes[] = {
						"Выключена",
						"3D Хитбокс + Ореол (CS2 Broadcast)",
						"3D Хитбокс (3D Head Box)",
						"Неоновый Ореол (Glow Aura)",
						"Точка хедшота (CS2 Dot)"
					};
					if (ImGui::Combo("Подсветка головы", &g_Settings.head, headModes, 5)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Анатомическая 3D подсветка головы: ориентированный хитбокс модели, объемное неоновое свечение и турнирный маркер");

					if (g_Settings.head > 0)
					{
						if (ImGui::Checkbox("Отдельный цвет головы", &g_Settings.head_custom_color)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Позволяет настроить цвет хитбокса и маркера головы отдельно от цвета команды/оверлея.");

						if (g_Settings.head_custom_color)
						{
							struct HeadQCol { const char* name; int r, g, b; ImVec4 col; };
							static const HeadQCol headqcols[] = {
								{ "Золотой",   255, 215,   0, ImVec4(1.00f, 0.84f, 0.00f, 1.0f) },
								{ "Красный",   255,  50,  50, ImVec4(1.00f, 0.20f, 0.20f, 1.0f) },
								{ "Зеленый",     0, 255, 120, ImVec4(0.00f, 1.00f, 0.47f, 1.0f) },
								{ "Бирюзовый",   0, 220, 255, ImVec4(0.00f, 0.86f, 1.00f, 1.0f) },
								{ "Оранжевый", 255, 120,  20, ImVec4(1.00f, 0.47f, 0.08f, 1.0f) },
								{ "Желтый",    255, 255,  50, ImVec4(1.00f, 1.00f, 0.20f, 1.0f) },
								{ "Пурпурный", 220,  80, 255, ImVec4(0.86f, 0.31f, 1.00f, 1.0f) },
								{ "Белый",     255, 255, 255, ImVec4(0.95f, 0.95f, 0.95f, 1.0f) },
							};

							float chipW = 28.0f * scale;
							float chipH = 20.0f * scale;
							ImGui::TextDisabled("Быстрый цвет:");
							ImGui::SameLine();
							for (int qc = 0; qc < 8; qc++)
							{
								ImGui::PushID(200 + qc);
								bool isCur = (g_Settings.head_r == headqcols[qc].r && g_Settings.head_g == headqcols[qc].g && g_Settings.head_b == headqcols[qc].b);
								if (isCur)
								{
									ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
								}
								ImGui::PushStyleColor(ImGuiCol_Button, headqcols[qc].col);
								ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(headqcols[qc].col.x * 1.15f, headqcols[qc].col.y * 1.15f, headqcols[qc].col.z * 1.15f, 1.0f));
								ImGui::PushStyleColor(ImGuiCol_ButtonActive, headqcols[qc].col);

								if (ImGui::Button("##hqcol", ImVec2(chipW, chipH)))
								{
									g_Settings.head_r = headqcols[qc].r;
									g_Settings.head_g = headqcols[qc].g;
									g_Settings.head_b = headqcols[qc].b;
									changed = true;
								}
								ImGui::PopStyleColor(isCur ? 4 : 3);
								if (qc < 7) ImGui::SameLine(0, 3.0f * scale);
								ImGui::PopID();
							}

							float hCol[3] = { g_Settings.head_r / 255.0f, g_Settings.head_g / 255.0f, g_Settings.head_b / 255.0f };
							if (ImGui::ColorEdit3("Цвет головы##headpick", hCol))
							{
								g_Settings.head_r = (int)(hCol[0] * 255.0f + 0.5f);
								g_Settings.head_g = (int)(hCol[1] * 255.0f + 0.5f);
								g_Settings.head_b = (int)(hCol[2] * 255.0f + 0.5f);
								changed = true;
							}
						}
					}

					if (ImGui::Checkbox("Скелет игрока (Bones)", &g_Settings.skeleton)) changed = true;
					if (g_Settings.skeleton)
					{
						if (DrawSettingSliderFloat("  Толщина костей", &g_Settings.skeleton_thick, 0.3f, 3.0f, 0.1f, "px", labelW)) changed = true;

						int skelAlphaPct = (g_Settings.skeleton_alpha <= 0) ? 0 : (int)((float)g_Settings.skeleton_alpha / 255.0f * 100.0f + 0.5f);
						if (DrawSettingSlider("  Яркость костей", &skelAlphaPct, 0, 100, "%", labelW))
						{
							if (skelAlphaPct == 0)
								g_Settings.skeleton_alpha = 0; // inherit
							else
								g_Settings.skeleton_alpha = (skelAlphaPct * 255) / 100;
							changed = true;
						}
						if (skelAlphaPct == 0)
							ImGui::TextDisabled("    (0%% = как у оверлея, 10-100%% = фикс)");
					}

					if (ImGui::Checkbox("Snaplines (линии от низа экрана к ногам)", &g_Settings.snaplines)) changed = true;

					// --- СВЕЧЕНИЕ ВРАГОВ (ENEMY GLOW) ---
					ImGui::Spacing();
					ImGui::Separator();
					ImGui::Spacing();

					if (ImGui::Checkbox("Свечение врагов (Enemy Glow)", &g_Settings.glow)) changed = true;
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("Аппаратно-ускоренное свечение врагов на GPU (минимальная нагрузка на видеокарту).");

					if (g_Settings.glow)
					{
						ImGui::Indent(18.0f * scale);

						if (ImGui::Checkbox("Только когда враг не за стеной", &g_Settings.glow_vis_only)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Свечение отображается ТОЛЬКО когда враг находится в прямой видимости (не скрыт стенами или препятствиями).");

						const char* glowStyles[] = {
							"3D Сетка модели (Wireframe Shell)",
							"3D Силуэт модели (Chams / Заливка)",
							"Полное 3D свечение (Силуэт + Сетка)"
						};
						if (ImGui::Combo("Стиль свечения", &g_Settings.glow_style, glowStyles, 3)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Технология рендеринга свечения видеокартой.");

						if (DrawSettingSliderFloat("Сила свечения", &g_Settings.glow_power, 0.5f, 5.0f, 0.1f, "x", labelW)) changed = true;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Интенсивность и объем ореола свечения вокруг врага.");

						if (ImGui::Checkbox("Цвет свечения по команде (T / CT)", &g_Settings.glow_team_col))
						{
							changed = true;
							if (spec_xray_glow_team) gEngfuncs.Cvar_SetValue("spec_xray_glow_team", g_Settings.glow_team_col ? 1.0f : 0.0f);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Если включено, цвет свечения берется из цвета команды (T / CT), иначе используется независимый цвет ниже.");

						if (!g_Settings.glow_team_col)
						{
							struct GlowQCol { const char* name; int r, g, b; ImVec4 col; };
							static const GlowQCol glowqcols[] = {
								{ "Красный",   255,  45,  45, ImVec4(1.00f, 0.18f, 0.18f, 1.0f) },
								{ "Золотой",   255, 215,   0, ImVec4(1.00f, 0.84f, 0.00f, 1.0f) },
								{ "Пурпурный", 220,  80, 255, ImVec4(0.86f, 0.31f, 1.00f, 1.0f) },
								{ "Бирюзовый",   0, 220, 255, ImVec4(0.00f, 0.86f, 1.00f, 1.0f) },
								{ "Оранжевый", 255, 120,  20, ImVec4(1.00f, 0.47f, 0.08f, 1.0f) },
								{ "Зеленый",     0, 255, 120, ImVec4(0.00f, 1.00f, 0.47f, 1.0f) },
								{ "Розовый",   255,  70, 160, ImVec4(1.00f, 0.27f, 0.63f, 1.0f) },
								{ "Белый",     255, 255, 255, ImVec4(0.95f, 0.95f, 0.95f, 1.0f) },
							};

							float chipW = 28.0f * scale;
							float chipH = 20.0f * scale;
							ImGui::TextDisabled("Быстрый цвет:");
							ImGui::SameLine();
							for (int qc = 0; qc < 8; qc++)
							{
								ImGui::PushID(300 + qc);
								bool isCur = (g_Settings.glow_r == glowqcols[qc].r && g_Settings.glow_g == glowqcols[qc].g && g_Settings.glow_b == glowqcols[qc].b);
								if (isCur)
								{
									ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
								}
								ImGui::PushStyleColor(ImGuiCol_Button, glowqcols[qc].col);
								ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(glowqcols[qc].col.x * 1.15f, glowqcols[qc].col.y * 1.15f, glowqcols[qc].col.z * 1.15f, 1.0f));
								ImGui::PushStyleColor(ImGuiCol_ButtonActive, glowqcols[qc].col);

								if (ImGui::Button("##gqcol", ImVec2(chipW, chipH)))
								{
									g_Settings.glow_r = glowqcols[qc].r;
									g_Settings.glow_g = glowqcols[qc].g;
									g_Settings.glow_b = glowqcols[qc].b;
									changed = true;
								}
								ImGui::PopStyleColor(isCur ? 4 : 3);
								if (qc < 7) ImGui::SameLine(0, 3.0f * scale);
								ImGui::PopID();
							}

							float gCol[3] = { g_Settings.glow_r / 255.0f, g_Settings.glow_g / 255.0f, g_Settings.glow_b / 255.0f };
							if (ImGui::ColorEdit3("Цвет свечения##glowpick", gCol))
							{
								g_Settings.glow_r = (int)(gCol[0] * 255.0f + 0.5f);
								g_Settings.glow_g = (int)(gCol[1] * 255.0f + 0.5f);
								g_Settings.glow_b = (int)(gCol[2] * 255.0f + 0.5f);
								changed = true;
							}
						}

						ImGui::Unindent(18.0f * scale);
					}

					if (changed)
					{
						SpecXRayGUI_SyncUIToCVars();
					}

					ImGui::EndTabItem();
				}

				// TAB 2: ВИД ОТ 3-ГО ЛИЦА
				if (ImGui::BeginTabItem("Третье лицо"))
				{
					bool changed = false;
					float labelW = 140.0f * scale;

					DrawSectionHeader("Включение и Базовые Настройки");
					if (ImGui::Checkbox("Включить вид от 3-го лица", &g_Settings.tp_enable)) changed = true;
					
					char tpKeyBuf[64] = { 0 };
					FormatKeyName(g_Settings.tp_key, g_Settings.tp_key_mods, tpKeyBuf, sizeof(tpKeyBuf));
					ImGui::AlignTextToFramePadding();
					ImGui::TextDisabled("Бинд:");
					ImGui::SameLine();
					if (g_bWaitingForKey && g_iWaitingForKeyTarget == 2)
					{
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
						ImGui::Button("Нажмите клавишу...##wait_tp2", ImVec2(140.0f * scale, 20.0f * scale));
						ImGui::PopStyleColor();
					}
					else
					{
						char btnLabel[128];
						snprintf(btnLabel, sizeof(btnLabel), "[ %s ]##rebind_tp2", tpKeyBuf);
						if (ImGui::Button(btnLabel, ImVec2(140.0f * scale, 20.0f * scale)))
						{
							g_bWaitingForKey = true;
							g_iWaitingForKeyTarget = 2;
						}
					}

					if (ImGui::Checkbox("Авто-переход от 1-го лица в снайперском прицеле", &g_Settings.tp_auto_scope)) changed = true;

					DrawSectionHeader("Позиция камеры (смещение)");
					ImGui::SetNextItemWidth(150.0f * scale);
					if (ImGui::SliderInt("Дистанция (отдаление)##tp_dist", &g_Settings.tp_dist, 30, 220)) changed = true;
					ImGui::SetNextItemWidth(150.0f * scale);
					if (ImGui::SliderInt("Смещение вбок (плечо)##tp_right", &g_Settings.tp_right, 0, 60)) changed = true;
					ImGui::SetNextItemWidth(150.0f * scale);
					if (ImGui::SliderInt("Высота##tp_up", &g_Settings.tp_up, -25, 55)) changed = true;
					
					const char* tp_shoulders[] = { "Правое плечо", "Левое плечо", "По центру" };
					if (ImGui::Combo("Сторона плеча##tp_sh", &g_Settings.tp_shoulder, tp_shoulders, 3)) changed = true;

					DrawSectionHeader("Сглаживание и Коллизии");
					if (ImGui::Checkbox("Плавное движение камеры", &g_Settings.tp_smooth)) changed = true;
					if (g_Settings.tp_smooth)
					{
						ImGui::Indent(15.0f * scale);
						ImGui::SetNextItemWidth(150.0f * scale);
						if (ImGui::SliderInt("Скорость сглаживания##tp_sm_spd", &g_Settings.tp_smooth_speed, 5, 40)) changed = true;
						ImGui::Unindent(15.0f * scale);
					}
					if (ImGui::Checkbox("Защита от прохода камеры сквозь стены (Collision)", &g_Settings.tp_collision)) changed = true;

					DrawSectionHeader("Модель Игрока");
					ImGui::SetNextItemWidth(150.0f * scale);
					if (ImGui::SliderInt("Прозрачность своей модели##tp_alpha", &g_Settings.tp_model_alpha, 20, 255)) changed = true;
					if (ImGui::Checkbox("Авто-скрытие модели у стен", &g_Settings.tp_close_fade)) changed = true;
					if (ImGui::Checkbox("Анимация наклона туловища (Pitch/Yaw) за прицелом", &g_Settings.tp_pitch_anim)) changed = true;

					DrawSectionHeader("Прицеливание (Aim)");
					if (ImGui::Checkbox("Сведение прицела (Parallax Raycast) + Коррекция отдачи", &g_Settings.tp_aim_converge)) changed = true;
					
					const char* laser_modes[] = { "Выключен", "3D Лазер из дула", "Точка прицеливания в мире (Dot)", "Лазер + Точка" };
					if (ImGui::Combo("Вспомогательный лазер", &g_Settings.tp_laser, laser_modes, 4)) changed = true;
					if (g_Settings.tp_laser > 0)
					{
						float lCol[3] = { g_Settings.tp_laser_r / 255.0f, g_Settings.tp_laser_g / 255.0f, g_Settings.tp_laser_b / 255.0f };
						if (ImGui::ColorEdit3("Цвет лазера/точки", lCol))
						{
							g_Settings.tp_laser_r = (int)(lCol[0] * 255.0f + 0.5f);
							g_Settings.tp_laser_g = (int)(lCol[1] * 255.0f + 0.5f);
							g_Settings.tp_laser_b = (int)(lCol[2] * 255.0f + 0.5f);
							changed = true;
						}
					}

					if (changed)
					{
						SpecXRayGUI_SyncUIToCVars();
					}
					
					ImGui::EndTabItem();
				}

				// TAB 3: КЛАВИШИ И КОНФИГ
				if (ImGui::BeginTabItem("Клавиши и Конфиг"))
				{
					DrawSectionHeader("Горячая клавиша вызова меню X-Ray");
					char keyNameBuf[64] = { 0 };
					FormatKeyName(g_Settings.menu_key, g_Settings.menu_key_mods, keyNameBuf, sizeof(keyNameBuf));

					ImGui::AlignTextToFramePadding();
					ImGui::Text("Текущая клавиша: ");
					ImGui::SameLine();
					ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.0f), "[ %s ]", keyNameBuf);

					ImGui::SameLine(0, 12.0f * scale);
					if (g_bWaitingForKey)
					{
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
						ImGui::Button("Нажмите любую клавишу...", ImVec2(200.0f * scale, 26.0f * scale));
						ImGui::PopStyleColor();
					}
					else
					{
						if (ImGui::Button("Изменить клавишу##rebind", ImVec2(150.0f * scale, 26.0f * scale)))
						{
							g_bWaitingForKey = true;
							g_iWaitingForKeyTarget = 1;
						}
					}

					DrawSectionHeader("Горячие клавиши Вида от 3-го лица");
					
					char tpKeyBuf[64] = { 0 };
					FormatKeyName(g_Settings.tp_key, g_Settings.tp_key_mods, tpKeyBuf, sizeof(tpKeyBuf));
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Вкл/Выкл 3-е лицо: ");
					ImGui::SameLine();
					ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.0f), "[ %s ]", tpKeyBuf);
					ImGui::SameLine(0, 12.0f * scale);
					if (g_bWaitingForKey && g_iWaitingForKeyTarget == 2)
					{
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
						ImGui::Button("Нажмите любую клавишу...##wait_tp", ImVec2(200.0f * scale, 26.0f * scale));
						ImGui::PopStyleColor();
					}
					else
					{
						if (ImGui::Button("Изменить клавишу##rebind_tp", ImVec2(150.0f * scale, 26.0f * scale)))
						{
							g_bWaitingForKey = true;
							g_iWaitingForKeyTarget = 2;
						}
					}

					char tpSwapKeyBuf[64] = { 0 };
					FormatKeyName(g_Settings.tp_swap_key, g_Settings.tp_swap_key_mods, tpSwapKeyBuf, sizeof(tpSwapKeyBuf));
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Смена плеча камеры: ");
					ImGui::SameLine();
					ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.0f), "[ %s ]", tpSwapKeyBuf);
					ImGui::SameLine(0, 12.0f * scale);
					if (g_bWaitingForKey && g_iWaitingForKeyTarget == 3)
					{
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
						ImGui::Button("Нажмите любую клавишу...##wait_tps", ImVec2(200.0f * scale, 26.0f * scale));
						ImGui::PopStyleColor();
					}
					else
					{
						if (ImGui::Button("Изменить клавишу##rebind_tps", ImVec2(150.0f * scale, 26.0f * scale)))
						{
							g_bWaitingForKey = true;
							g_iWaitingForKeyTarget = 3;
						}
					}

					DrawSectionHeader("Конфигурация cstrike/spec_xray.cfg");
					float cfgBtnW = 280.0f * scale;
					if (ImGui::Button("Сохранить в cstrike/spec_xray.cfg", ImVec2(cfgBtnW, 28.0f * scale)))
					{
						SpecXRayGUI_SaveConfig();
					}
					if (ImGui::Button("Загрузить из cstrike/spec_xray.cfg", ImVec2(cfgBtnW, 28.0f * scale)))
					{
						SpecXRayGUI_LoadConfig();
					}
					if (ImGui::Button("Сбросить все настройки по умолчанию", ImVec2(cfgBtnW, 28.0f * scale)))
					{
						SpecXRayGUI_ResetDefaults();
					}

					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}
		}
		ImGui::EndChild();

		// ================= RIGHT COLUMN: LIVE PREVIEW =================
		ImGui::SameLine();
		ImGuiWindowFlags rightFlags = s_bPreviewCanvasHovered ? ImGuiWindowFlags_NoScrollWithMouse : 0;
		ImGui::BeginChild("RightPreviewPanel", ImVec2(rightColW, 0), false, rightFlags);
		{
			if (g_pFontBold) ImGui::PushFont(g_pFontBold);
			ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.00f), "ПРЕДПРОСМОТР РАМКИ");
			if (g_pFontBold) ImGui::PopFont();
			ImGui::Spacing();

			float canvasW = rightColW - (10.0f * scale);
			float canvasH = 260.0f * scale;
			RenderXRayLivePreview(canvasW, canvasH, scale);

			ImGui::Spacing();
			if (g_Settings.common_color)
			{
				ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.00f), "Цвет: общий для обеих команд");
			}
			else
			{
				ImGui::TextDisabled("Тест команды:");
				ImGui::SameLine();
				if (ImGui::RadioButton("Террорист (T)", &g_iPreviewTeam, 1)) {}
				ImGui::SameLine();
				if (ImGui::RadioButton("Спецназ (CT)", &g_iPreviewTeam, 2)) {}
			}

			ImGui::Spacing();
			ImGui::TextDisabled("3D Модель предпросмотра:");
			const char* modelOptionNames[] = {
				"По умолчанию (по команде)",
				"T: Leet (leet.mdl)",
				"T: Terror (terror.mdl)",
				"T: Guerilla (guerilla.mdl)",
				"T: Arctic (arctic.mdl)",
				"CT: Urban (urban.mdl)",
				"CT: GSG-9 (gsg9.mdl)",
				"CT: GIGN (gign.mdl)",
				"CT: SAS (sas.mdl)",
				"VIP (vip.mdl)",
				"Asuka (asuka.mdl)",
				"Кастомная модель (.mdl)..."
			};
			int prevChoice = g_iPreviewModelChoice;
			ImGui::SetNextItemWidth(canvasW);
			if (ImGui::Combo("##PreviewModelCombo", &g_iPreviewModelChoice, modelOptionNames, 12))
			{
				if (g_iPreviewModelChoice == 11 && !g_szCustomModelPath[0])
				{
					// If custom selected but no path set, prompt open file dialog
					char szFile[MAX_PATH] = { 0 };
					OPENFILENAMEA ofn;
					memset(&ofn, 0, sizeof(ofn));
					ofn.lStructSize = sizeof(ofn);
					ofn.hwndOwner = g_hGameWnd;
					ofn.lpstrFilter = "GoldSrc Studio Model (*.mdl)\0*.mdl\0All Files (*.*)\0*.*\0";
					ofn.lpstrFile = szFile;
					ofn.nMaxFile = sizeof(szFile);
					ofn.lpstrTitle = "Выберите 3D модель игрока (.mdl)";
					ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

					char initialDir[MAX_PATH] = { 0 };
					GetCurrentDirectoryA(sizeof(initialDir), initialDir);
					strcat(initialDir, "\\cstrike\\models\\player");
					ofn.lpstrInitialDir = initialDir;

					if (GetOpenFileNameA(&ofn))
					{
						strncpy(g_szCustomModelPath, szFile, sizeof(g_szCustomModelPath) - 1);
						g_szCustomModelPath[sizeof(g_szCustomModelPath) - 1] = '\0';
					}
					else if (!g_szCustomModelPath[0])
					{
						g_iPreviewModelChoice = prevChoice;
					}
				}
			}

			if (g_iPreviewModelChoice == 11)
			{
				ImGui::Spacing();
				float browseBtnW = 100.0f * scale;
				if (ImGui::Button("Обзор...", ImVec2(browseBtnW, 22.0f * scale)))
				{
					char szFile[MAX_PATH] = { 0 };
					if (g_szCustomModelPath[0])
						strncpy(szFile, g_szCustomModelPath, sizeof(szFile) - 1);

					OPENFILENAMEA ofn;
					memset(&ofn, 0, sizeof(ofn));
					ofn.lStructSize = sizeof(ofn);
					ofn.hwndOwner = g_hGameWnd;
					ofn.lpstrFilter = "GoldSrc Studio Model (*.mdl)\0*.mdl\0All Files (*.*)\0*.*\0";
					ofn.lpstrFile = szFile;
					ofn.nMaxFile = sizeof(szFile);
					ofn.lpstrTitle = "Выберите 3D модель игрока (.mdl)";
					ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

					char initialDir[MAX_PATH] = { 0 };
					GetCurrentDirectoryA(sizeof(initialDir), initialDir);
					strcat(initialDir, "\\cstrike\\models\\player");
					ofn.lpstrInitialDir = initialDir;

					if (GetOpenFileNameA(&ofn))
					{
						strncpy(g_szCustomModelPath, szFile, sizeof(g_szCustomModelPath) - 1);
						g_szCustomModelPath[sizeof(g_szCustomModelPath) - 1] = '\0';
					}
				}
				ImGui::SameLine();
				const char* pFileName = g_szCustomModelPath[0] ? strrchr(g_szCustomModelPath, '\\') : NULL;
				if (!pFileName && g_szCustomModelPath[0]) pFileName = strrchr(g_szCustomModelPath, '/');
				if (pFileName) pFileName++;
				else pFileName = g_szCustomModelPath[0] ? g_szCustomModelPath : "Файл не выбран";

				ImGui::TextUnformatted(pFileName);
				if (ImGui::IsItemHovered() && g_szCustomModelPath[0])
					ImGui::SetTooltip("%s", g_szCustomModelPath);
			}

			ImGui::Spacing();
			ImGui::TextDisabled("Поза / Анимация:");
			const char* animNames[] = { "Покой (Idle)", "Ходьба (Walk)", "Бег (Run)" };
			float animBtnW = (canvasW - (6.0f * scale)) / 3.0f;
			for (int a = 0; a < 3; a++)
			{
				bool isCur = (g_iPreviewAnimMode == a);
				if (isCur)
				{
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.78f, 1.00f));
					ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.00f, 0.85f, 1.00f, 1.00f));
				}
				if (ImGui::Button(animNames[a], ImVec2(animBtnW, 22.0f * scale)))
				{
					g_iPreviewAnimMode = a;
				}
				if (isCur) ImGui::PopStyleColor(2);
				if (a < 2) ImGui::SameLine(0, 3.0f * scale);
			}

			ImGui::Spacing();
			ImGui::TextDisabled("Масштаб (Зум):");
			ImGui::SetNextItemWidth(canvasW - (76.0f * scale));
			ImGui::SliderFloat("##PreviewZoomSlider", &g_flPreviewCamDist, 190.0f, 70.0f, "Дистанция: %.0f");
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Также можно крутить колёсиком мыши над окном предпросмотра");
			ImGui::SameLine(0, 4.0f * scale);
			if (ImGui::Button("Сброс", ImVec2(72.0f * scale, 20.0f * scale)))
			{
				g_flPreviewCamDist = 125.0f;
				g_flPreviewYaw = 145.0f;
			}

			ImGui::Spacing();
			ImGui::TextDisabled("Фон превью:");
			const char* bgNames[] = { "Тёмный", "Dust II", "Mirage", "Сетка" };
			float bgBtnW = (canvasW - (9.0f * scale)) / 4.0f;
			for (int b = 0; b < 4; b++)
			{
				bool isCur = (g_iPreviewBgType == b);
				if (isCur)
				{
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.78f, 1.00f));
					ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.00f, 0.85f, 1.00f, 1.00f));
				}
				if (ImGui::Button(bgNames[b], ImVec2(bgBtnW, 22.0f * scale)))
				{
					g_iPreviewBgType = b;
				}
				if (isCur) ImGui::PopStyleColor(2);
				if (b < 3) ImGui::SameLine(0, 3.0f * scale);
			}

			ImGui::Spacing();
			float actW = (canvasW - (6.0f * scale)) * 0.5f;
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.55f, 0.40f, 0.90f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.08f, 0.70f, 0.50f, 1.00f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.04f, 0.45f, 0.35f, 1.00f));
			if (ImGui::Button("Сохранить", ImVec2(actW, 30.0f * scale)))
			{
				SpecXRayGUI_SaveConfig();
			}
			ImGui::PopStyleColor(3);

			ImGui::SameLine();
			if (ImGui::Button("Закрыть", ImVec2(actW, 30.0f * scale)))
			{
				SpecXRayGUI_SyncUIToCVars();
				SpecXRayGUI_Close();
			}
		}
		ImGui::EndChild();
	}
	ImGui::End();
}

void SpecXRayGUI_Render(float flTime)
{
	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	float scale = 1.0f;
	if (scrinfo.iHeight >= 2000)
		scale = 2.0f;
	else if (scrinfo.iHeight >= 1500)
		scale = 1.65f;
	else if (scrinfo.iHeight >= 1300)
		scale = 1.35f;
	else if (scrinfo.iHeight >= 1000)
		scale = 1.15f;
	else
		scale = 1.0f;

	if (!g_bImGuiInitialized)
	{
		g_hGameWnd = FindGameWindow();
		if (g_hGameWnd)
		{
			IMGUI_CHECKVERSION();
			g_pImGuiContext = ImGui::CreateContext();
			ImGui::SetCurrentContext(g_pImGuiContext);
			SetupModernTheme(scale);
			ImGui_ImplWin32_Init(g_hGameWnd);
			ImGui_ImplOpenGL2_Init();
			LoadHighResFonts(scale);

			g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)SpecXRay_WndProc);
			g_bImGuiInitialized = true;
			g_flCurrentScale = scale;
		}
		else
		{
			return;
		}
	}
	else
	{
		if (!g_bMenuOpen && !SpecXRay_IsActive() && !SpecXRay_IsThirdPersonActive() && !SpecXRay_IsPerfOverlayActive())
			return;

		if (g_pImGuiContext)
			ImGui::SetCurrentContext(g_pImGuiContext);

		if (g_flCurrentScale != scale)
		{
			g_flCurrentScale = scale;
			SetupModernTheme(scale);
			LoadHighResFonts(scale);
		}
	}

	if (!g_bMenuOpen && !SpecXRay_IsActive() && !SpecXRay_IsThirdPersonActive() && !SpecXRay_IsPerfOverlayActive() && !SpecXRay_IsRetakeC4Active())
		return;

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);

	static float s_flLastTime = 0.0f;
	if (s_flLastTime > 0.0f && flTime > s_flLastTime)
		io.DeltaTime = flTime - s_flLastTime;
	else
		io.DeltaTime = 1.0f / 60.0f;
	s_flLastTime = flTime;

	if (g_bMenuOpen)
	{
		io.MouseDrawCursor = true;
		if (g_hGameWnd)
		{
			POINT pt;
			if (GetCursorPos(&pt) && ScreenToClient(g_hGameWnd, &pt))
			{
				io.AddMousePosEvent((float)pt.x, (float)pt.y);
			}
		}
	}
	else
	{
		io.MouseDrawCursor = false;
		io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
		io.ClearInputKeys();
	}

	bool bPerf = SpecXRay_IsPerfOverlayActive();
	LARGE_INTEGER qpcStart = { 0 }, qpcFreq = { 0 };
	if (bPerf)
	{
		QueryPerformanceFrequency(&qpcFreq);
		QueryPerformanceCounter(&qpcStart);
	}

	ImGui_ImplOpenGL2_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	// Render in-game X-Ray HUD overlay (players, 3D boxes, badges, docked distance tags)
	ImDrawList* bgDrawList = ImGui::GetBackgroundDrawList();
	SpecXRay_RenderInGameHUD(bgDrawList, scrinfo.iWidth, scrinfo.iHeight, scale, g_pFontSmall, g_pFontSmallBold);

	// Render optional live micro-profiler pill (spec_xray_perf 1)
	if (bPerf)
	{
		SpecXRay_RenderPerfOverlay(bgDrawList, scrinfo.iWidth, scrinfo.iHeight, scale, g_pFontSmall);
	}

	// If configuration window is open, render GUI window on top
	if (g_bMenuOpen)
	{
		RenderSpecXRayWindow(scrinfo.iWidth, scrinfo.iHeight, scale);
	}

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

	if (bPerf && qpcFreq.QuadPart > 0)
	{
		LARGE_INTEGER qpcEnd;
		QueryPerformanceCounter(&qpcEnd);
		SpecXRay_PerfSetHudTime((double)(qpcEnd.QuadPart - qpcStart.QuadPart) * 1000.0 / (double)qpcFreq.QuadPart);
	}
}

