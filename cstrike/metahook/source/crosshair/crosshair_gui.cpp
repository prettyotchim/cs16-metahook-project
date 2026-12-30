#include "crosshair_gui.h"
#include "crosshair.h"
#include "plugins.h"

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
#include <GL/gl.h>

#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

// Forward declaration of ImGui Win32 message handler
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Settings state
struct CrosshairSettingsData
{
	bool enable;
	bool hide_default;
	int size;
	int gap;
	int thickness;
	bool dot;
	int dot_size;
	bool outline;
	int outline_thickness;
	bool t_style;
	bool sniper_crosshair;
	bool spectator;
	int r;
	int g;
	int b;
	int alpha;
	int render_mode;
	bool rainbow;
	int rainbow_speed;
	int menu_key;
	int menu_key_mods;

	// Damage Counter settings
	bool dmg_enable;
	int dmg_font;          // 0=Impact (Bold stylish), 1=Segoe UI, 2=Consolas, 3=Arial
	int dmg_size;          // 14..48 pt
	int dmg_duration;      // 5..30 (0.5s .. 3.0s)
	int dmg_anim;          // 0=Float Up, 1=Pop & Bounce, 2=Static Fade, 3=Burst Out
	int dmg_pos;           // 0=Center (Near crosshair), 1=Random Scatter, 2=Offset Right, 3=Offset Left
	int dmg_color_mode;    // 0=Tiered (Yellow/Orange/Red), 1=Static Custom, 2=Rainbow Chroma
	int dmg_custom_r;
	int dmg_custom_g;
	int dmg_custom_b;
	int dmg_show_hs;       // 1=Show CRIT! / HS prefix
	int dmg_outline;       // 0=Off, 1=Shadow, 2=Full Outline
	int dmg_sound;         // 0=Off, 1=Hit Ding (bell), 2=CS:GO Bodyshot
	int dmg_dist;          // Distance from crosshair in px (0..120)

	// Second Recoil Crosshair (Follow Recoil) settings
	bool recoil_enable;
	int  recoil_style;             // 0=Dot, 1=Cross, 2=Circle, 3=Clone
	int  recoil_size;              // 1..20 px
	int  recoil_gap;               // 0..20 px
	int  recoil_thickness;         // 1..8 px
	bool recoil_dot;
	int  recoil_dot_size;          // 1..8 px
	bool recoil_outline;
	int  recoil_outline_thickness; // 1..4 px
	bool recoil_t_style;
	bool recoil_hide_idle;
	bool recoil_smooth;
	int  recoil_smooth_speed;
	int  recoil_r;
	int  recoil_g;
	int  recoil_b;
	int  recoil_alpha;

	// GPU Camera Velocity Motion Blur settings
	bool mb_enable;
	int  mb_strength;       // 10..200 % (default 65)
	int  mb_center_focus;   // 0..100 % (default 50)
	int  mb_deadzone;       // 0..60 deg/s (default 18)
	int  mb_samples;        // 6..16 GPU taps (default 8)
	bool mb_half_res;       // Half-res 2x downsampling pass (default true)
	bool mb_keep_weapon;    // Keep 1st-person weapon sharp (default true)
	bool mb_movement;       // Include movement optical flow (default false)

	// Valorant HUD Settings
	bool  hud_enable;
	bool  hud_hide_default;
	bool  hud_menu_override;
	float hud_ammo_offset_x;
	float hud_scale;
	bool  hud_killfeed;
	bool  hud_killfeed_avatars;
	bool  hud_killfeed_streaks;
	bool  hud_killfeed_me_name;
	float hud_killfeed_alpha;
	float hud_killfeed_time;
	float hud_killfeed_max;
	bool  hud_combatreport;
	bool  hud_combatreport_show_enemy_hp;
	float hud_combatreport_time;
	float hud_combatreport_pos_y;
};

static CrosshairSettingsData g_Settings = {
	true,  // enable
	true,  // hide_default
	6,     // size
	4,     // gap
	1,     // thickness
	false, // dot
	2,     // dot_size
	true,  // outline
	1,     // outline_thickness
	false, // t_style
	false, // sniper_crosshair
	true,  // spectator
	0, 255, 0, // r, g, b
	255,   // alpha
	2,     // render_mode
	false, // rainbow
	20,    // rainbow_speed (1..100)
	0,     // menu_key (0 = disabled, managed by master_menu)
	0,     // menu_key_mods (0=none, 1=ctrl, 2=shift, 4=alt)

	// Damage Counter defaults
	true,  // dmg_enable
	0,     // dmg_font (Impact)
	22,    // dmg_size (22px)
	12,    // dmg_duration (1.2 sec)
	1,     // dmg_anim (Pop & Bounce)
	0,     // dmg_pos (Near Crosshair)
	0,     // dmg_color_mode (Tiered)
	255, 215, 0, // dmg_custom_r, g, b (Gold)
	1,     // dmg_show_hs (Show HS/CRIT)
	2,     // dmg_outline (Full outline)
	1,     // dmg_sound (Ding)
	12,    // dmg_dist (12px from center)

	// Recoil Crosshair defaults
	true,        // recoil_enable (Enabled)
	0,           // recoil_style (0=Dot)
	5,           // recoil_size
	3,           // recoil_gap
	1,           // recoil_thickness
	true,        // recoil_dot
	3,           // recoil_dot_size
	true,        // recoil_outline
	1,           // recoil_outline_thickness
	false,       // recoil_t_style
	false,       // recoil_hide_idle
	true,        // recoil_smooth
	38,          // recoil_smooth_speed
	255, 75, 75, // recoil_r, g, b (Coral Red)
	240,         // recoil_alpha

	// Motion Blur defaults (strong, pleasant GPU camera velocity blur)
	true,        // mb_enable
	100,         // mb_strength (100%)
	30,          // mb_center_focus (30% crosshair focus)
	6,           // mb_deadzone (6 deg/s micro-aim deadzone)
	8,           // mb_samples (8 GPU taps)
	true,        // mb_half_res (half-resolution pass 2x downsampling)
	true,        // mb_keep_weapon (keep gun/hands crisp)
	false,       // mb_movement (pure camera pan by default)

	// Valorant HUD defaults
	true,        // hud_enable
	true,        // hud_hide_default
	true,        // hud_menu_override
	0.0f,        // hud_ammo_offset_x
	1.0f,        // hud_scale
	true,        // hud_killfeed
	true,        // hud_killfeed_avatars
	true,        // hud_killfeed_streaks
	true,        // hud_killfeed_me_name
	210.0f,      // hud_killfeed_alpha
	5.0f,        // hud_killfeed_time
	5.0f,        // hud_killfeed_max
	true,        // hud_combatreport
	true,        // hud_combatreport_show_enemy_hp
	6.0f,        // hud_combatreport_time
	40.0f        // hud_combatreport_pos_y
};



static bool g_bMenuOpen = false;
static bool g_bImGuiInitialized = false;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static int g_iPreviewBgType = 0; // 0=Dark, 1=Dust2, 2=Sky, 3=Checkerboard
static bool g_bShowPreviewGuides = true;

// Fonts and DPI Scaling
static float g_flCurrentScale = 1.0f;
static ImFont* g_pFontRegular = NULL;
static ImFont* g_pFontBold = NULL;
static ImFont* g_pFontBahnschrift = NULL;
static ImFont* g_pFontTrebuchet = NULL;
static ImFont* g_pFontImpact = NULL;
static ImFont* g_pFontConsolas = NULL;
static ImFont* g_pFontArial = NULL;

// Window Finder using current process ID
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

// Key combination binding state
static bool g_bWaitingForKey = false;

static void FormatKeyComboName(int vk, int mods, char* out, size_t outSize)
{
	if (vk <= 0)
	{
		snprintf(out, outSize, "Не назначена");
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
	case VK_OEM_4: keyName = "["; break;
	case VK_OEM_6: keyName = "]"; break;
	case VK_OEM_1: keyName = ";"; break;
	case VK_OEM_7: keyName = "'"; break;
	case VK_OEM_COMMA: keyName = ","; break;
	case VK_OEM_PERIOD: keyName = "."; break;
	case VK_OEM_2: keyName = "/"; break;
	case VK_OEM_5: keyName = "\\"; break;
	case VK_PAUSE: keyName = "Pause"; break;
	case VK_SCROLL: keyName = "Scroll Lock"; break;
	case VK_NUMPAD0: keyName = "Num 0"; break;
	case VK_NUMPAD1: keyName = "Num 1"; break;
	case VK_NUMPAD2: keyName = "Num 2"; break;
	case VK_NUMPAD3: keyName = "Num 3"; break;
	case VK_NUMPAD4: keyName = "Num 4"; break;
	case VK_NUMPAD5: keyName = "Num 5"; break;
	case VK_NUMPAD6: keyName = "Num 6"; break;
	case VK_NUMPAD7: keyName = "Num 7"; break;
	case VK_NUMPAD8: keyName = "Num 8"; break;
	case VK_NUMPAD9: keyName = "Num 9"; break;
	case VK_MULTIPLY: keyName = "Num *"; break;
	case VK_ADD: keyName = "Num +"; break;
	case VK_SUBTRACT: keyName = "Num -"; break;
	case VK_DECIMAL: keyName = "Num ."; break;
	case VK_DIVIDE: keyName = "Num /"; break;
	case VK_UP: keyName = "Up Arrow"; break;
	case VK_DOWN: keyName = "Down Arrow"; break;
	case VK_LEFT: keyName = "Left Arrow"; break;
	case VK_RIGHT: keyName = "Right Arrow"; break;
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
			{
				keyName = keyBuf;
			}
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
	cvar_t *c_menu_key = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("ch_menu_key") : NULL;
	cvar_t *c_menu_key_mods = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("ch_menu_key_mods") : NULL;
	int targetKey = (c_menu_key && (int)c_menu_key->value > 0) ? (int)c_menu_key->value : g_Settings.menu_key;
	int requiredMods = c_menu_key_mods ? (int)c_menu_key_mods->value : g_Settings.menu_key_mods;

	// If targetKey <= 0, menu hotkey is disabled (managed by master_menu)
	if (targetKey <= 0)
	{
		return false;
	}

	bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
	bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
	bool altDown = (GetKeyState(VK_MENU) & 0x8000) != 0;

	if ((requiredMods & 1) && !ctrlDown) return false;
	if (!(requiredMods & 1) && ctrlDown) return false;

	if ((requiredMods & 2) && !shiftDown) return false;
	if (!(requiredMods & 2) && shiftDown) return false;

	if ((requiredMods & 4) && !altDown) return false;
	if (!(requiredMods & 4) && altDown) return false;

	return (vk == (WPARAM)targetKey);
}

// Hooked Window Procedure
static LRESULT CALLBACK Crosshair_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (g_bWaitingForKey)
	{
		if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			// Check if Escape was pressed to cancel rebinding
			if (wParam == VK_ESCAPE)
			{
				g_bWaitingForKey = false;
				return 0;
			}

			// Ignore solo modifier presses, wait for the actual main key
			if (wParam != VK_CONTROL && wParam != VK_LCONTROL && wParam != VK_RCONTROL &&
				wParam != VK_SHIFT && wParam != VK_LSHIFT && wParam != VK_RSHIFT &&
				wParam != VK_MENU && wParam != VK_LMENU && wParam != VK_RMENU)
			{
				int mods = 0;
				if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) mods |= 1;
				if ((GetKeyState(VK_SHIFT) & 0x8000) != 0)   mods |= 2;
				if ((GetKeyState(VK_MENU) & 0x8000) != 0)    mods |= 4;

				g_Settings.menu_key = (int)wParam;
				g_Settings.menu_key_mods = mods;
				g_bWaitingForKey = false;

				CrosshairGUI_SyncUIToCVars();
				CrosshairGUI_SaveConfig();
				return 0;
			}
			return 0;
		}
		if (msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_CHAR)
		{
			return 0;
		}
	}

	if (g_bMenuOpen)
	{
		ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam);

		switch (msg)
		{
		case WM_LBUTTONDOWN:
		case WM_LBUTTONUP:
		case WM_RBUTTONDOWN:
		case WM_RBUTTONUP:
		case WM_MBUTTONDOWN:
		case WM_MBUTTONUP:
		case WM_MOUSEWHEEL:
		case WM_MOUSEHWHEEL:
		case WM_MOUSEMOVE:
			return 0; // Block game window from seeing mouse input while GUI is open

		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (CheckMenuHotkey(wParam))
			{
				CrosshairGUI_Toggle();
				return 0;
			}
			if (wParam == VK_ESCAPE)
			{
				CrosshairGUI_Close();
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
				CrosshairGUI_Toggle();
				return 0;
			}
		}
	}

	return CallWindowProc(g_pfnOrigWndProc, hWnd, msg, wParam, lParam);
}

// Modern Dark Acrylic Theme with DPI Scaling
static void SetupModernTheme(float scale)
{
	ImGuiStyle& style = ImGui::GetStyle();
	style = ImGuiStyle(); // Reset to default metrics before applying scale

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
	style.GrabMinSize       = 12.0f * scale;

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_WindowBg]          = ImVec4(0.08f, 0.10f, 0.14f, 0.98f);
	colors[ImGuiCol_ChildBg]           = ImVec4(0.11f, 0.14f, 0.19f, 0.65f);
	colors[ImGuiCol_PopupBg]           = ImVec4(0.09f, 0.12f, 0.17f, 0.98f);
	colors[ImGuiCol_Border]            = ImVec4(0.20f, 0.26f, 0.36f, 0.70f);
	colors[ImGuiCol_BorderShadow]      = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

	colors[ImGuiCol_TitleBg]           = ImVec4(0.06f, 0.08f, 0.11f, 1.00f);
	colors[ImGuiCol_TitleBgActive]     = ImVec4(0.08f, 0.12f, 0.18f, 1.00f);
	colors[ImGuiCol_TitleBgCollapsed]  = ImVec4(0.06f, 0.08f, 0.11f, 0.80f);

	colors[ImGuiCol_Text]              = ImVec4(0.95f, 0.97f, 1.00f, 1.00f);
	colors[ImGuiCol_TextDisabled]      = ImVec4(0.55f, 0.62f, 0.70f, 1.00f);

	colors[ImGuiCol_FrameBg]           = ImVec4(0.14f, 0.18f, 0.25f, 0.85f);
	colors[ImGuiCol_FrameBgHovered]    = ImVec4(0.18f, 0.24f, 0.34f, 1.00f);
	colors[ImGuiCol_FrameBgActive]     = ImVec4(0.22f, 0.30f, 0.42f, 1.00f);

	colors[ImGuiCol_Button]            = ImVec4(0.15f, 0.21f, 0.30f, 0.90f);
	colors[ImGuiCol_ButtonHovered]     = ImVec4(0.00f, 0.55f, 0.88f, 0.85f);
	colors[ImGuiCol_ButtonActive]      = ImVec4(0.00f, 0.45f, 0.75f, 1.00f);

	colors[ImGuiCol_SliderGrab]        = ImVec4(0.00f, 0.75f, 1.00f, 1.00f);
	colors[ImGuiCol_SliderGrabActive]  = ImVec4(0.25f, 0.85f, 1.00f, 1.00f);

	colors[ImGuiCol_CheckMark]         = ImVec4(0.10f, 0.90f, 0.50f, 1.00f);

	colors[ImGuiCol_Tab]               = ImVec4(0.11f, 0.15f, 0.21f, 0.90f);
	colors[ImGuiCol_TabHovered]        = ImVec4(0.00f, 0.55f, 0.88f, 0.80f);
	colors[ImGuiCol_TabActive]         = ImVec4(0.00f, 0.48f, 0.80f, 1.00f);
	colors[ImGuiCol_TabUnfocused]      = ImVec4(0.09f, 0.12f, 0.17f, 0.90f);
	colors[ImGuiCol_TabUnfocusedActive]= ImVec4(0.12f, 0.17f, 0.24f, 1.00f);

	colors[ImGuiCol_Header]            = ImVec4(0.15f, 0.21f, 0.30f, 0.80f);
	colors[ImGuiCol_HeaderHovered]     = ImVec4(0.00f, 0.55f, 0.88f, 0.80f);
	colors[ImGuiCol_HeaderActive]      = ImVec4(0.00f, 0.48f, 0.78f, 1.00f);

	colors[ImGuiCol_Separator]         = ImVec4(0.20f, 0.26f, 0.36f, 0.60f);
	colors[ImGuiCol_SeparatorHovered]  = ImVec4(0.00f, 0.70f, 1.00f, 0.78f);
	colors[ImGuiCol_SeparatorActive]   = ImVec4(0.00f, 0.70f, 1.00f, 1.00f);

	colors[ImGuiCol_ResizeGrip]        = ImVec4(0.00f, 0.65f, 0.95f, 0.45f);
	colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.00f, 0.75f, 1.00f, 0.80f);
	colors[ImGuiCol_ResizeGripActive]  = ImVec4(0.00f, 0.85f, 1.00f, 1.00f);
}

// Dynamic TrueType Font Loading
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

	// Load Segoe UI with Cyrillic support
	g_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontRegular)
	{
		g_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", fontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	}
	if (!g_pFontRegular)
	{
		g_pFontRegular = io.Fonts->AddFontDefault();
	}

	g_pFontBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", boldSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontBold)
	{
		g_pFontBold = g_pFontRegular;
	}

	// Stylized Damage Counter Fonts
	float dmgFontSize = 32.0f * scale; // Large base glyph size for crisp rendering when scaled
	g_pFontBahnschrift = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\bahnschrift.ttf", dmgFontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontBahnschrift) g_pFontBahnschrift = g_pFontBold;

	g_pFontTrebuchet = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\trebucbd.ttf", dmgFontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontTrebuchet) g_pFontTrebuchet = g_pFontBold;

	g_pFontImpact = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\impact.ttf", dmgFontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontImpact) g_pFontImpact = g_pFontBold;

	g_pFontConsolas = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consolab.ttf", dmgFontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontConsolas) g_pFontConsolas = g_pFontBold;

	g_pFontArial = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arialbd.ttf", dmgFontSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontArial) g_pFontArial = g_pFontBold;

	ImGui_ImplOpenGL2_DestroyDeviceObjects();
	ImGui_ImplOpenGL2_CreateDeviceObjects();
}


// CVar Sync Implementation
void CrosshairGUI_SyncCVarsToUI(void)
{
	cvar_t *c_enable = gEngfuncs.pfnGetCvarPointer("ch_enable");
	cvar_t *c_hide = gEngfuncs.pfnGetCvarPointer("ch_hide_default");
	cvar_t *c_size = gEngfuncs.pfnGetCvarPointer("ch_size");
	cvar_t *c_gap = gEngfuncs.pfnGetCvarPointer("ch_gap");
	cvar_t *c_thick = gEngfuncs.pfnGetCvarPointer("ch_thickness");
	cvar_t *c_dot = gEngfuncs.pfnGetCvarPointer("ch_dot");
	cvar_t *c_dot_size = gEngfuncs.pfnGetCvarPointer("ch_dot_size");
	cvar_t *c_outline = gEngfuncs.pfnGetCvarPointer("ch_outline");
	cvar_t *c_outline_th = gEngfuncs.pfnGetCvarPointer("ch_outline_thickness");
	cvar_t *c_t = gEngfuncs.pfnGetCvarPointer("ch_t");
	cvar_t *c_sniper = gEngfuncs.pfnGetCvarPointer("ch_sniper_crosshair");
	cvar_t *c_spec = gEngfuncs.pfnGetCvarPointer("ch_spectator");
	cvar_t *c_r = gEngfuncs.pfnGetCvarPointer("ch_color_r");
	cvar_t *c_g = gEngfuncs.pfnGetCvarPointer("ch_color_g");
	cvar_t *c_b = gEngfuncs.pfnGetCvarPointer("ch_color_b");
	cvar_t *c_color = gEngfuncs.pfnGetCvarPointer("ch_color");
	cvar_t *c_alpha = gEngfuncs.pfnGetCvarPointer("ch_alpha");
	cvar_t *c_mode = gEngfuncs.pfnGetCvarPointer("ch_render_mode");
	cvar_t *c_rainbow = gEngfuncs.pfnGetCvarPointer("ch_rainbow");
	cvar_t *c_speed = gEngfuncs.pfnGetCvarPointer("ch_rainbow_speed");
	cvar_t *c_menu_key = gEngfuncs.pfnGetCvarPointer("ch_menu_key");
	cvar_t *c_menu_key_mods = gEngfuncs.pfnGetCvarPointer("ch_menu_key_mods");

	// Damage Counter CVars
	cvar_t *c_dmg_enable = gEngfuncs.pfnGetCvarPointer("ch_dmg_enable");
	cvar_t *c_dmg_font = gEngfuncs.pfnGetCvarPointer("ch_dmg_font");
	cvar_t *c_dmg_size = gEngfuncs.pfnGetCvarPointer("ch_dmg_size");
	cvar_t *c_dmg_duration = gEngfuncs.pfnGetCvarPointer("ch_dmg_duration");
	cvar_t *c_dmg_anim = gEngfuncs.pfnGetCvarPointer("ch_dmg_anim");
	cvar_t *c_dmg_pos = gEngfuncs.pfnGetCvarPointer("ch_dmg_pos");
	cvar_t *c_dmg_color_mode = gEngfuncs.pfnGetCvarPointer("ch_dmg_color_mode");
	cvar_t *c_dmg_custom_r = gEngfuncs.pfnGetCvarPointer("ch_dmg_custom_r");
	cvar_t *c_dmg_custom_g = gEngfuncs.pfnGetCvarPointer("ch_dmg_custom_g");
	cvar_t *c_dmg_custom_b = gEngfuncs.pfnGetCvarPointer("ch_dmg_custom_b");
	cvar_t *c_dmg_show_hs = gEngfuncs.pfnGetCvarPointer("ch_dmg_show_hs");
	cvar_t *c_dmg_outline = gEngfuncs.pfnGetCvarPointer("ch_dmg_outline");
	cvar_t *c_dmg_sound = gEngfuncs.pfnGetCvarPointer("ch_dmg_sound");
	cvar_t *c_dmg_dist = gEngfuncs.pfnGetCvarPointer("ch_dmg_dist");

	// Recoil Crosshair CVars
	cvar_t *c_rec = gEngfuncs.pfnGetCvarPointer("ch_recoil");
	cvar_t *c_rec_style = gEngfuncs.pfnGetCvarPointer("ch_recoil_style");
	cvar_t *c_rec_size = gEngfuncs.pfnGetCvarPointer("ch_recoil_size");
	cvar_t *c_rec_gap = gEngfuncs.pfnGetCvarPointer("ch_recoil_gap");
	cvar_t *c_rec_th = gEngfuncs.pfnGetCvarPointer("ch_recoil_thickness");
	cvar_t *c_rec_dot = gEngfuncs.pfnGetCvarPointer("ch_recoil_dot");
	cvar_t *c_rec_dot_sz = gEngfuncs.pfnGetCvarPointer("ch_recoil_dot_size");
	cvar_t *c_rec_out = gEngfuncs.pfnGetCvarPointer("ch_recoil_outline");
	cvar_t *c_rec_out_th = gEngfuncs.pfnGetCvarPointer("ch_recoil_outline_thickness");
	cvar_t *c_rec_t = gEngfuncs.pfnGetCvarPointer("ch_recoil_t");
	cvar_t *c_rec_hide = gEngfuncs.pfnGetCvarPointer("ch_recoil_hide_idle");
	cvar_t *c_rec_smooth = gEngfuncs.pfnGetCvarPointer("ch_recoil_smooth");
	cvar_t *c_rec_smooth_spd = gEngfuncs.pfnGetCvarPointer("ch_recoil_smooth_speed");
	cvar_t *c_rec_col = gEngfuncs.pfnGetCvarPointer("ch_recoil_color");
	cvar_t *c_rec_r = gEngfuncs.pfnGetCvarPointer("ch_recoil_color_r");
	cvar_t *c_rec_g = gEngfuncs.pfnGetCvarPointer("ch_recoil_color_g");
	cvar_t *c_rec_b = gEngfuncs.pfnGetCvarPointer("ch_recoil_color_b");
	cvar_t *c_rec_a = gEngfuncs.pfnGetCvarPointer("ch_recoil_alpha");

	if (c_enable) g_Settings.enable = (c_enable->value > 0.0f);
	if (c_hide) g_Settings.hide_default = (c_hide->value > 0.0f);
	if (c_size) g_Settings.size = (int)c_size->value;
	if (c_gap) g_Settings.gap = (int)c_gap->value;
	if (c_thick) g_Settings.thickness = (int)c_thick->value;
	if (c_dot) g_Settings.dot = (c_dot->value > 0.0f);
	if (c_dot_size) g_Settings.dot_size = (int)c_dot_size->value;
	if (c_outline) g_Settings.outline = (c_outline->value > 0.0f);
	if (c_outline_th) g_Settings.outline_thickness = (int)c_outline_th->value;
	if (c_t) g_Settings.t_style = (c_t->value > 0.0f);
	if (c_sniper) g_Settings.sniper_crosshair = (c_sniper->value > 0.0f);
	if (c_spec) g_Settings.spectator = (c_spec->value > 0.0f);
	if (c_rainbow) g_Settings.rainbow = (c_rainbow->value > 0.0f);
	if (c_speed) g_Settings.rainbow_speed = (int)c_speed->value;
	if (c_menu_key && (int)c_menu_key->value > 0) g_Settings.menu_key = (int)c_menu_key->value;
	if (c_menu_key_mods) g_Settings.menu_key_mods = (int)c_menu_key_mods->value;

	if (c_dmg_enable) g_Settings.dmg_enable = (c_dmg_enable->value > 0.0f);
	if (c_dmg_font) g_Settings.dmg_font = (int)c_dmg_font->value;
	if (c_dmg_size) g_Settings.dmg_size = (int)c_dmg_size->value;
	if (c_dmg_duration) g_Settings.dmg_duration = (int)c_dmg_duration->value;
	if (c_dmg_anim) g_Settings.dmg_anim = (int)c_dmg_anim->value;
	if (c_dmg_pos) g_Settings.dmg_pos = (int)c_dmg_pos->value;
	if (c_dmg_color_mode) g_Settings.dmg_color_mode = (int)c_dmg_color_mode->value;
	if (c_dmg_custom_r) g_Settings.dmg_custom_r = (int)c_dmg_custom_r->value;
	if (c_dmg_custom_g) g_Settings.dmg_custom_g = (int)c_dmg_custom_g->value;
	if (c_dmg_custom_b) g_Settings.dmg_custom_b = (int)c_dmg_custom_b->value;
	if (c_dmg_show_hs) g_Settings.dmg_show_hs = (int)c_dmg_show_hs->value;
	if (c_dmg_outline) g_Settings.dmg_outline = (int)c_dmg_outline->value;
	if (c_dmg_sound) g_Settings.dmg_sound = (int)c_dmg_sound->value;
	if (c_dmg_dist) g_Settings.dmg_dist = (int)c_dmg_dist->value;

	if (c_rec) g_Settings.recoil_enable = (c_rec->value > 0.0f);
	if (c_rec_style) g_Settings.recoil_style = (int)c_rec_style->value;
	if (c_rec_size) g_Settings.recoil_size = (int)c_rec_size->value;
	if (c_rec_gap) g_Settings.recoil_gap = (int)c_rec_gap->value;
	if (c_rec_th) g_Settings.recoil_thickness = (int)c_rec_th->value;
	if (c_rec_dot) g_Settings.recoil_dot = (c_rec_dot->value > 0.0f);
	if (c_rec_dot_sz) g_Settings.recoil_dot_size = (int)c_rec_dot_sz->value;
	if (c_rec_out) g_Settings.recoil_outline = (c_rec_out->value > 0.0f);
	if (c_rec_out_th) g_Settings.recoil_outline_thickness = (int)c_rec_out_th->value;
	if (c_rec_t) g_Settings.recoil_t_style = (c_rec_t->value > 0.0f);
	if (c_rec_hide) g_Settings.recoil_hide_idle = (c_rec_hide->value > 0.0f);
	if (c_rec_smooth) g_Settings.recoil_smooth = (c_rec_smooth->value > 0.0f);
	if (c_rec_smooth_spd) g_Settings.recoil_smooth_speed = (int)c_rec_smooth_spd->value;
	if (c_rec_col && c_rec_col->string && c_rec_col->string[0])
	{
		int rcr = -1, rcg = -1, rcb = -1;
		if (sscanf(c_rec_col->string, "%d %d %d", &rcr, &rcg, &rcb) == 3)
		{
			g_Settings.recoil_r = rcr;
			g_Settings.recoil_g = rcg;
			g_Settings.recoil_b = rcb;
		}
		else if (c_rec_r && c_rec_g && c_rec_b)
		{
			g_Settings.recoil_r = (int)c_rec_r->value;
			g_Settings.recoil_g = (int)c_rec_g->value;
			g_Settings.recoil_b = (int)c_rec_b->value;
		}
	}
	else if (c_rec_r && c_rec_g && c_rec_b)
	{
		g_Settings.recoil_r = (int)c_rec_r->value;
		g_Settings.recoil_g = (int)c_rec_g->value;
		g_Settings.recoil_b = (int)c_rec_b->value;
	}
	if (c_rec_a) g_Settings.recoil_alpha = (int)c_rec_a->value;

	if (c_color && c_color->string && c_color->string[0])
	{
		int cr = -1, cg = -1, cb = -1;
		if (sscanf(c_color->string, "%d %d %d", &cr, &cg, &cb) == 3)
		{
			g_Settings.r = cr;
			g_Settings.g = cg;
			g_Settings.b = cb;
		}
	}
	else if (c_r && c_g && c_b)
	{
		g_Settings.r = (int)c_r->value;
		g_Settings.g = (int)c_g->value;
		g_Settings.b = (int)c_b->value;
	}

	if (c_alpha) g_Settings.alpha = (int)c_alpha->value;
	if (c_mode) g_Settings.render_mode = (int)c_mode->value;

	// Motion Blur CVars
	cvar_t *c_mb_en   = gEngfuncs.pfnGetCvarPointer("ch_mb_enable");
	cvar_t *c_mb_str  = gEngfuncs.pfnGetCvarPointer("ch_mb_strength");
	cvar_t *c_mb_foc  = gEngfuncs.pfnGetCvarPointer("ch_mb_center_focus");
	cvar_t *c_mb_dz   = gEngfuncs.pfnGetCvarPointer("ch_mb_deadzone");
	cvar_t *c_mb_smp  = gEngfuncs.pfnGetCvarPointer("ch_mb_samples");
	cvar_t *c_mb_hr   = gEngfuncs.pfnGetCvarPointer("ch_mb_half_res");
	cvar_t *c_mb_wpn  = gEngfuncs.pfnGetCvarPointer("ch_mb_keep_weapon");
	cvar_t *c_mb_mov  = gEngfuncs.pfnGetCvarPointer("ch_mb_movement");

	if (c_mb_en)  g_Settings.mb_enable       = (c_mb_en->value > 0.0f);
	if (c_mb_str) g_Settings.mb_strength     = (int)c_mb_str->value;
	if (c_mb_foc) g_Settings.mb_center_focus = (int)c_mb_foc->value;
	if (c_mb_dz)  g_Settings.mb_deadzone     = (int)c_mb_dz->value;
	if (c_mb_smp) g_Settings.mb_samples      = (int)c_mb_smp->value;
	if (c_mb_hr)  g_Settings.mb_half_res     = (c_mb_hr->value > 0.0f);
	if (c_mb_wpn) g_Settings.mb_keep_weapon  = (c_mb_wpn->value > 0.0f);
	if (c_mb_mov) g_Settings.mb_movement     = (c_mb_mov->value > 0.0f);

	// Valorant HUD CVars
	cvar_t *c_hud_en     = gEngfuncs.pfnGetCvarPointer("vh_enable");
	cvar_t *c_hud_hd     = gEngfuncs.pfnGetCvarPointer("vh_hide_default");
	cvar_t *c_hud_mo     = gEngfuncs.pfnGetCvarPointer("vh_menu_override");
	cvar_t *c_hud_off    = gEngfuncs.pfnGetCvarPointer("vh_ammo_offset_x");
	cvar_t *c_hud_scale  = gEngfuncs.pfnGetCvarPointer("vh_scale");
	cvar_t *c_hud_kf     = gEngfuncs.pfnGetCvarPointer("vh_killfeed");
	cvar_t *c_hud_kfav   = gEngfuncs.pfnGetCvarPointer("vh_killfeed_avatars");
	cvar_t *c_hud_kfstr  = gEngfuncs.pfnGetCvarPointer("vh_killfeed_streaks");
	cvar_t *c_hud_kfme   = gEngfuncs.pfnGetCvarPointer("vh_killfeed_me_name");
	cvar_t *c_hud_kfa    = gEngfuncs.pfnGetCvarPointer("vh_killfeed_alpha");
	cvar_t *c_hud_kft    = gEngfuncs.pfnGetCvarPointer("vh_killfeed_time");
	cvar_t *c_hud_kfm    = gEngfuncs.pfnGetCvarPointer("vh_killfeed_max");
	cvar_t *c_hud_cr     = gEngfuncs.pfnGetCvarPointer("vh_combatreport");
	cvar_t *c_hud_crehp  = gEngfuncs.pfnGetCvarPointer("vh_combatreport_show_enemy_hp");
	cvar_t *c_hud_crt    = gEngfuncs.pfnGetCvarPointer("vh_combatreport_time");
	cvar_t *c_hud_cry    = gEngfuncs.pfnGetCvarPointer("vh_combatreport_pos_y");

	if (c_hud_en)    g_Settings.hud_enable                  = (c_hud_en->value > 0.0f);
	if (c_hud_hd)    g_Settings.hud_hide_default            = (c_hud_hd->value > 0.0f);
	if (c_hud_mo)    g_Settings.hud_menu_override           = (c_hud_mo->value > 0.0f);
	if (c_hud_off)   g_Settings.hud_ammo_offset_x           = c_hud_off->value;
	if (c_hud_scale) g_Settings.hud_scale                  = c_hud_scale->value;
	if (c_hud_kf)    g_Settings.hud_killfeed                = (c_hud_kf->value > 0.0f);
	if (c_hud_kfav)  g_Settings.hud_killfeed_avatars        = (c_hud_kfav->value > 0.0f);
	if (c_hud_kfstr) g_Settings.hud_killfeed_streaks        = (c_hud_kfstr->value > 0.0f);
	if (c_hud_kfme)  g_Settings.hud_killfeed_me_name        = (c_hud_kfme->value > 0.0f);
	if (c_hud_kfa)   g_Settings.hud_killfeed_alpha          = c_hud_kfa->value;
	if (c_hud_kft)   g_Settings.hud_killfeed_time           = c_hud_kft->value;
	if (c_hud_kfm)   g_Settings.hud_killfeed_max            = c_hud_kfm->value;
	if (c_hud_cr)    g_Settings.hud_combatreport            = (c_hud_cr->value > 0.0f);
	if (c_hud_crehp) g_Settings.hud_combatreport_show_enemy_hp = (c_hud_crehp->value > 0.0f);
	if (c_hud_crt)   g_Settings.hud_combatreport_time       = c_hud_crt->value;
	if (c_hud_cry)   g_Settings.hud_combatreport_pos_y      = c_hud_cry->value;
}

void CrosshairGUI_SyncUIToCVars(void)
{
	gEngfuncs.Cvar_SetValue("ch_enable", g_Settings.enable ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_hide_default", g_Settings.hide_default ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_size", (float)g_Settings.size);
	gEngfuncs.Cvar_SetValue("ch_gap", (float)g_Settings.gap);
	gEngfuncs.Cvar_SetValue("ch_thickness", (float)g_Settings.thickness);
	gEngfuncs.Cvar_SetValue("ch_dot", g_Settings.dot ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_dot_size", (float)g_Settings.dot_size);
	gEngfuncs.Cvar_SetValue("ch_outline", g_Settings.outline ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_outline_thickness", (float)g_Settings.outline_thickness);
	gEngfuncs.Cvar_SetValue("ch_t", g_Settings.t_style ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_sniper_crosshair", g_Settings.sniper_crosshair ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_spectator", g_Settings.spectator ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_rainbow", g_Settings.rainbow ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_rainbow_speed", (float)g_Settings.rainbow_speed);
	gEngfuncs.Cvar_SetValue("ch_menu_key", (float)g_Settings.menu_key);
	gEngfuncs.Cvar_SetValue("ch_menu_key_mods", (float)g_Settings.menu_key_mods);

	// Damage Counter CVars
	gEngfuncs.Cvar_SetValue("ch_dmg_enable", g_Settings.dmg_enable ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_dmg_font", (float)g_Settings.dmg_font);
	gEngfuncs.Cvar_SetValue("ch_dmg_size", (float)g_Settings.dmg_size);
	gEngfuncs.Cvar_SetValue("ch_dmg_duration", (float)g_Settings.dmg_duration);
	gEngfuncs.Cvar_SetValue("ch_dmg_anim", (float)g_Settings.dmg_anim);
	gEngfuncs.Cvar_SetValue("ch_dmg_pos", (float)g_Settings.dmg_pos);
	gEngfuncs.Cvar_SetValue("ch_dmg_color_mode", (float)g_Settings.dmg_color_mode);
	gEngfuncs.Cvar_SetValue("ch_dmg_custom_r", (float)g_Settings.dmg_custom_r);
	gEngfuncs.Cvar_SetValue("ch_dmg_custom_g", (float)g_Settings.dmg_custom_g);
	gEngfuncs.Cvar_SetValue("ch_dmg_custom_b", (float)g_Settings.dmg_custom_b);
	gEngfuncs.Cvar_SetValue("ch_dmg_show_hs", (float)g_Settings.dmg_show_hs);
	gEngfuncs.Cvar_SetValue("ch_dmg_outline", (float)g_Settings.dmg_outline);
	gEngfuncs.Cvar_SetValue("ch_dmg_sound", (float)g_Settings.dmg_sound);
	gEngfuncs.Cvar_SetValue("ch_dmg_dist", (float)g_Settings.dmg_dist);

	// Recoil Crosshair CVars
	gEngfuncs.Cvar_SetValue("ch_recoil", g_Settings.recoil_enable ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_recoil_style", (float)g_Settings.recoil_style);
	gEngfuncs.Cvar_SetValue("ch_recoil_size", (float)g_Settings.recoil_size);
	gEngfuncs.Cvar_SetValue("ch_recoil_gap", (float)g_Settings.recoil_gap);
	gEngfuncs.Cvar_SetValue("ch_recoil_thickness", (float)g_Settings.recoil_thickness);
	gEngfuncs.Cvar_SetValue("ch_recoil_dot", g_Settings.recoil_dot ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_recoil_dot_size", (float)g_Settings.recoil_dot_size);
	gEngfuncs.Cvar_SetValue("ch_recoil_outline", g_Settings.recoil_outline ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_recoil_outline_thickness", (float)g_Settings.recoil_outline_thickness);
	gEngfuncs.Cvar_SetValue("ch_recoil_t", g_Settings.recoil_t_style ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_recoil_hide_idle", g_Settings.recoil_hide_idle ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_recoil_smooth", g_Settings.recoil_smooth ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_recoil_smooth_speed", (float)g_Settings.recoil_smooth_speed);

	char recColStr[64];
	snprintf(recColStr, sizeof(recColStr), "%d %d %d", g_Settings.recoil_r, g_Settings.recoil_g, g_Settings.recoil_b);
	gEngfuncs.Cvar_Set("ch_recoil_color", recColStr);
	gEngfuncs.Cvar_SetValue("ch_recoil_color_r", (float)g_Settings.recoil_r);
	gEngfuncs.Cvar_SetValue("ch_recoil_color_g", (float)g_Settings.recoil_g);
	gEngfuncs.Cvar_SetValue("ch_recoil_color_b", (float)g_Settings.recoil_b);
	gEngfuncs.Cvar_SetValue("ch_recoil_alpha", (float)g_Settings.recoil_alpha);

	char colStr[64];
	snprintf(colStr, sizeof(colStr), "%d %d %d", g_Settings.r, g_Settings.g, g_Settings.b);
	gEngfuncs.Cvar_Set("ch_color", colStr);
	gEngfuncs.Cvar_SetValue("ch_color_r", (float)g_Settings.r);
	gEngfuncs.Cvar_SetValue("ch_color_g", (float)g_Settings.g);
	gEngfuncs.Cvar_SetValue("ch_color_b", (float)g_Settings.b);
	gEngfuncs.Cvar_SetValue("ch_alpha", (float)g_Settings.alpha);
	gEngfuncs.Cvar_SetValue("ch_render_mode", (float)g_Settings.render_mode);

	// Motion Blur CVars
	gEngfuncs.Cvar_SetValue("ch_mb_enable", g_Settings.mb_enable ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_mb_strength", (float)g_Settings.mb_strength);
	gEngfuncs.Cvar_SetValue("ch_mb_center_focus", (float)g_Settings.mb_center_focus);
	gEngfuncs.Cvar_SetValue("ch_mb_deadzone", (float)g_Settings.mb_deadzone);
	gEngfuncs.Cvar_SetValue("ch_mb_samples", (float)g_Settings.mb_samples);
	gEngfuncs.Cvar_SetValue("ch_mb_half_res", g_Settings.mb_half_res ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_mb_keep_weapon", g_Settings.mb_keep_weapon ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("ch_mb_movement", g_Settings.mb_movement ? 1.0f : 0.0f);

	// Valorant HUD CVars
	if (gEngfuncs.pfnGetCvarPointer("vh_enable"))
		gEngfuncs.Cvar_SetValue("vh_enable", g_Settings.hud_enable ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_hide_default"))
		gEngfuncs.Cvar_SetValue("vh_hide_default", g_Settings.hud_hide_default ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_menu_override"))
		gEngfuncs.Cvar_SetValue("vh_menu_override", g_Settings.hud_menu_override ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_ammo_offset_x"))
		gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", g_Settings.hud_ammo_offset_x);
	if (gEngfuncs.pfnGetCvarPointer("vh_scale"))
		gEngfuncs.Cvar_SetValue("vh_scale", g_Settings.hud_scale);
	if (gEngfuncs.pfnGetCvarPointer("vh_killfeed"))
		gEngfuncs.Cvar_SetValue("vh_killfeed", g_Settings.hud_killfeed ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_killfeed_avatars"))
		gEngfuncs.Cvar_SetValue("vh_killfeed_avatars", g_Settings.hud_killfeed_avatars ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_killfeed_streaks"))
		gEngfuncs.Cvar_SetValue("vh_killfeed_streaks", g_Settings.hud_killfeed_streaks ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_killfeed_me_name"))
		gEngfuncs.Cvar_SetValue("vh_killfeed_me_name", g_Settings.hud_killfeed_me_name ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_killfeed_alpha"))
		gEngfuncs.Cvar_SetValue("vh_killfeed_alpha", g_Settings.hud_killfeed_alpha);
	cvar_t *c_hud_kft = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_time") : NULL;
	if (c_hud_kft && c_hud_kft->value > 0.5f)
		g_Settings.hud_killfeed_time = c_hud_kft->value;
	else if (c_hud_kft)
		gEngfuncs.Cvar_SetValue("vh_killfeed_time", g_Settings.hud_killfeed_time);
	if (gEngfuncs.pfnGetCvarPointer("vh_killfeed_max"))
		gEngfuncs.Cvar_SetValue("vh_killfeed_max", g_Settings.hud_killfeed_max);
	if (gEngfuncs.pfnGetCvarPointer("vh_combatreport"))
		gEngfuncs.Cvar_SetValue("vh_combatreport", g_Settings.hud_combatreport ? 1.0f : 0.0f);
	if (gEngfuncs.pfnGetCvarPointer("vh_combatreport_show_enemy_hp"))
		gEngfuncs.Cvar_SetValue("vh_combatreport_show_enemy_hp", g_Settings.hud_combatreport_show_enemy_hp ? 1.0f : 0.0f);
	cvar_t *c_hud_crt = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_combatreport_time") : NULL;
	if (c_hud_crt && c_hud_crt->value > 0.5f)
		g_Settings.hud_combatreport_time = c_hud_crt->value;
	else if (c_hud_crt)
		gEngfuncs.Cvar_SetValue("vh_combatreport_time", g_Settings.hud_combatreport_time);
	if (gEngfuncs.pfnGetCvarPointer("vh_combatreport_pos_y"))
		gEngfuncs.Cvar_SetValue("vh_combatreport_pos_y", g_Settings.hud_combatreport_pos_y);
}

void CrosshairGUI_SaveConfig(void)
{
	CrosshairGUI_SyncUIToCVars();

	FILE* f = fopen("cstrike/crosshair.cfg", "w");
	if (!f)
	{
		gEngfuncs.Con_Printf("[Crosshair] Error: Could not open cstrike/crosshair.cfg for writing!\n");
		return;
	}

	fprintf(f, "// =========================================================\n");
	fprintf(f, "// MetaHook Custom Crosshair & Damage Counter Configuration\n");
	fprintf(f, "// Generated automatically by In-Game Crosshair GUI Menu\n");
	fprintf(f, "// =========================================================\n\n");
	fprintf(f, "ch_enable %d\n", g_Settings.enable ? 1 : 0);
	fprintf(f, "ch_hide_default %d\n", g_Settings.hide_default ? 1 : 0);
	fprintf(f, "ch_size %d\n", g_Settings.size);
	fprintf(f, "ch_gap %d\n", g_Settings.gap);
	fprintf(f, "ch_thickness %d\n", g_Settings.thickness);
	fprintf(f, "ch_dot %d\n", g_Settings.dot ? 1 : 0);
	fprintf(f, "ch_dot_size %d\n", g_Settings.dot_size);
	fprintf(f, "ch_outline %d\n", g_Settings.outline ? 1 : 0);
	fprintf(f, "ch_outline_thickness %d\n", g_Settings.outline_thickness);
	fprintf(f, "ch_t %d\n", g_Settings.t_style ? 1 : 0);
	fprintf(f, "ch_sniper_crosshair %d\n", g_Settings.sniper_crosshair ? 1 : 0);
	fprintf(f, "ch_spectator %d\n", g_Settings.spectator ? 1 : 0);
	fprintf(f, "ch_rainbow %d\n", g_Settings.rainbow ? 1 : 0);
	fprintf(f, "ch_rainbow_speed %d\n", g_Settings.rainbow_speed);
	fprintf(f, "ch_menu_key %d\n", g_Settings.menu_key);
	fprintf(f, "ch_menu_key_mods %d\n", g_Settings.menu_key_mods);
	fprintf(f, "ch_color \"%d %d %d\"\n", g_Settings.r, g_Settings.g, g_Settings.b);
	fprintf(f, "ch_color_r %d\n", g_Settings.r);
	fprintf(f, "ch_color_g %d\n", g_Settings.g);
	fprintf(f, "ch_color_b %d\n", g_Settings.b);
	fprintf(f, "ch_alpha %d\n", g_Settings.alpha);
	fprintf(f, "ch_render_mode %d\n", g_Settings.render_mode);

	// Damage Counter
	fprintf(f, "ch_dmg_enable %d\n", g_Settings.dmg_enable ? 1 : 0);
	fprintf(f, "ch_dmg_font %d\n", g_Settings.dmg_font);
	fprintf(f, "ch_dmg_size %d\n", g_Settings.dmg_size);
	fprintf(f, "ch_dmg_duration %d\n", g_Settings.dmg_duration);
	fprintf(f, "ch_dmg_anim %d\n", g_Settings.dmg_anim);
	fprintf(f, "ch_dmg_pos %d\n", g_Settings.dmg_pos);
	fprintf(f, "ch_dmg_color_mode %d\n", g_Settings.dmg_color_mode);
	fprintf(f, "ch_dmg_custom_r %d\n", g_Settings.dmg_custom_r);
	fprintf(f, "ch_dmg_custom_g %d\n", g_Settings.dmg_custom_g);
	fprintf(f, "ch_dmg_custom_b %d\n", g_Settings.dmg_custom_b);
	fprintf(f, "ch_dmg_show_hs %d\n", g_Settings.dmg_show_hs);
	fprintf(f, "ch_dmg_outline %d\n", g_Settings.dmg_outline);
	fprintf(f, "ch_dmg_sound %d\n", g_Settings.dmg_sound);
	fprintf(f, "ch_dmg_dist %d\n", g_Settings.dmg_dist);

	// Recoil Crosshair
	fprintf(f, "ch_recoil %d\n", g_Settings.recoil_enable ? 1 : 0);
	fprintf(f, "ch_recoil_style %d\n", g_Settings.recoil_style);
	fprintf(f, "ch_recoil_size %d\n", g_Settings.recoil_size);
	fprintf(f, "ch_recoil_gap %d\n", g_Settings.recoil_gap);
	fprintf(f, "ch_recoil_thickness %d\n", g_Settings.recoil_thickness);
	fprintf(f, "ch_recoil_dot %d\n", g_Settings.recoil_dot ? 1 : 0);
	fprintf(f, "ch_recoil_dot_size %d\n", g_Settings.recoil_dot_size);
	fprintf(f, "ch_recoil_outline %d\n", g_Settings.recoil_outline ? 1 : 0);
	fprintf(f, "ch_recoil_outline_thickness %d\n", g_Settings.recoil_outline_thickness);
	fprintf(f, "ch_recoil_t %d\n", g_Settings.recoil_t_style ? 1 : 0);
	fprintf(f, "ch_recoil_hide_idle %d\n", g_Settings.recoil_hide_idle ? 1 : 0);
	fprintf(f, "ch_recoil_smooth %d\n", g_Settings.recoil_smooth ? 1 : 0);
	fprintf(f, "ch_recoil_smooth_speed %d\n", g_Settings.recoil_smooth_speed);
	fprintf(f, "ch_recoil_color \"%d %d %d\"\n", g_Settings.recoil_r, g_Settings.recoil_g, g_Settings.recoil_b);
	fprintf(f, "ch_recoil_color_r %d\n", g_Settings.recoil_r);
	fprintf(f, "ch_recoil_color_g %d\n", g_Settings.recoil_g);
	fprintf(f, "ch_recoil_color_b %d\n", g_Settings.recoil_b);
	fprintf(f, "ch_recoil_alpha %d\n", g_Settings.recoil_alpha);

	// GPU Motion Blur
	fprintf(f, "ch_mb_enable %d\n", g_Settings.mb_enable ? 1 : 0);
	fprintf(f, "ch_mb_strength %d\n", g_Settings.mb_strength);
	fprintf(f, "ch_mb_center_focus %d\n", g_Settings.mb_center_focus);
	fprintf(f, "ch_mb_deadzone %d\n", g_Settings.mb_deadzone);
	fprintf(f, "ch_mb_samples %d\n", g_Settings.mb_samples);
	fprintf(f, "ch_mb_half_res %d\n", g_Settings.mb_half_res ? 1 : 0);
	fprintf(f, "ch_mb_keep_weapon %d\n", g_Settings.mb_keep_weapon ? 1 : 0);
	fprintf(f, "ch_mb_movement %d\n", g_Settings.mb_movement ? 1 : 0);

	// Valorant HUD & Interface
	fprintf(f, "\n// Valorant HUD & Interface\n");
	fprintf(f, "vh_enable %d\n", g_Settings.hud_enable ? 1 : 0);
	fprintf(f, "vh_hide_default %d\n", g_Settings.hud_hide_default ? 1 : 0);
	fprintf(f, "vh_menu_override %d\n", g_Settings.hud_menu_override ? 1 : 0);
	fprintf(f, "vh_ammo_offset_x %.1f\n", g_Settings.hud_ammo_offset_x);
	fprintf(f, "vh_scale %.2f\n", g_Settings.hud_scale);
	fprintf(f, "vh_killfeed %d\n", g_Settings.hud_killfeed ? 1 : 0);
	fprintf(f, "vh_killfeed_avatars %d\n", g_Settings.hud_killfeed_avatars ? 1 : 0);
	fprintf(f, "vh_killfeed_streaks %d\n", g_Settings.hud_killfeed_streaks ? 1 : 0);
	fprintf(f, "vh_killfeed_me_name %d\n", g_Settings.hud_killfeed_me_name ? 1 : 0);
	fprintf(f, "vh_killfeed_alpha %.0f\n", g_Settings.hud_killfeed_alpha);
	fprintf(f, "vh_killfeed_time %.1f\n", g_Settings.hud_killfeed_time);
	fprintf(f, "vh_killfeed_max %.0f\n", g_Settings.hud_killfeed_max);
	fprintf(f, "vh_combatreport %d\n", g_Settings.hud_combatreport ? 1 : 0);
	fprintf(f, "vh_combatreport_show_enemy_hp %d\n", g_Settings.hud_combatreport_show_enemy_hp ? 1 : 0);
	fprintf(f, "vh_combatreport_time %.1f\n", g_Settings.hud_combatreport_time);
	fprintf(f, "vh_combatreport_pos_y %.0f\n", g_Settings.hud_combatreport_pos_y);
	fclose(f);

	gEngfuncs.Con_Printf("[Crosshair] Settings successfully saved to cstrike/crosshair.cfg!\n");
}

void CrosshairGUI_LoadConfig(void)
{
	// 1. Directly read and parse cstrike/crosshair.cfg so settings take effect immediately
	FILE* f = fopen("cstrike/crosshair.cfg", "r");
	if (f)
	{
		char line[256];
		while (fgets(line, sizeof(line), f))
		{
			char key[64], val[128];
			if (sscanf(line, "%63s %127[^\r\n]", key, val) == 2)
			{
				if (key[0] != '/' && key[0] != '#')
				{
					char *v = val;
					if (*v == '"')
					{
						v++;
						size_t len = strlen(v);
						if (len > 0 && v[len - 1] == '"') v[len - 1] = 0;
					}
					cvar_t *cv = gEngfuncs.pfnGetCvarPointer(key);
					if (cv)
					{
						gEngfuncs.Cvar_Set(key, v);
					}

					// Direct assignment to g_Settings to ensure 100% persistence
					// 1. Crosshair Main
					if (!strcmp(key, "ch_enable")) g_Settings.enable = (atoi(v) > 0);
					else if (!strcmp(key, "ch_hide_default")) g_Settings.hide_default = (atoi(v) > 0);
					else if (!strcmp(key, "ch_size")) g_Settings.size = atoi(v);
					else if (!strcmp(key, "ch_gap")) g_Settings.gap = atoi(v);
					else if (!strcmp(key, "ch_thickness")) g_Settings.thickness = atoi(v);
					else if (!strcmp(key, "ch_dot")) g_Settings.dot = (atoi(v) > 0);
					else if (!strcmp(key, "ch_dot_size")) g_Settings.dot_size = atoi(v);
					else if (!strcmp(key, "ch_outline")) g_Settings.outline = (atoi(v) > 0);
					else if (!strcmp(key, "ch_outline_thickness")) g_Settings.outline_thickness = atoi(v);
					else if (!strcmp(key, "ch_t")) g_Settings.t_style = (atoi(v) > 0);
					else if (!strcmp(key, "ch_sniper_crosshair") || !strcmp(key, "ch_sniper")) g_Settings.sniper_crosshair = (atoi(v) > 0);
					else if (!strcmp(key, "ch_spectator")) g_Settings.spectator = (atoi(v) > 0);
					else if (!strcmp(key, "ch_rainbow")) g_Settings.rainbow = (atoi(v) > 0);
					else if (!strcmp(key, "ch_rainbow_speed")) g_Settings.rainbow_speed = atoi(v);
					else if (!strcmp(key, "ch_menu_key")) g_Settings.menu_key = atoi(v);
					else if (!strcmp(key, "ch_menu_key_mods")) g_Settings.menu_key_mods = atoi(v);
					else if (!strcmp(key, "ch_color_r")) g_Settings.r = atoi(v);
					else if (!strcmp(key, "ch_color_g")) g_Settings.g = atoi(v);
					else if (!strcmp(key, "ch_color_b")) g_Settings.b = atoi(v);
					else if (!strcmp(key, "ch_color"))
					{
						int cr = -1, cg = -1, cb = -1;
						if (sscanf(v, "%d %d %d", &cr, &cg, &cb) == 3)
						{
							g_Settings.r = cr;
							g_Settings.g = cg;
							g_Settings.b = cb;
						}
					}
					else if (!strcmp(key, "ch_alpha")) g_Settings.alpha = atoi(v);
					else if (!strcmp(key, "ch_render_mode")) g_Settings.render_mode = atoi(v);

					// 2. Damage Counter
					else if (!strcmp(key, "ch_dmg_enable")) g_Settings.dmg_enable = (atoi(v) > 0);
					else if (!strcmp(key, "ch_dmg_font")) g_Settings.dmg_font = atoi(v);
					else if (!strcmp(key, "ch_dmg_size")) g_Settings.dmg_size = atoi(v);
					else if (!strcmp(key, "ch_dmg_duration")) g_Settings.dmg_duration = atoi(v);
					else if (!strcmp(key, "ch_dmg_anim")) g_Settings.dmg_anim = atoi(v);
					else if (!strcmp(key, "ch_dmg_pos")) g_Settings.dmg_pos = atoi(v);
					else if (!strcmp(key, "ch_dmg_color_mode")) g_Settings.dmg_color_mode = atoi(v);
					else if (!strcmp(key, "ch_dmg_custom_r")) g_Settings.dmg_custom_r = atoi(v);
					else if (!strcmp(key, "ch_dmg_custom_g")) g_Settings.dmg_custom_g = atoi(v);
					else if (!strcmp(key, "ch_dmg_custom_b")) g_Settings.dmg_custom_b = atoi(v);
					else if (!strcmp(key, "ch_dmg_show_hs")) g_Settings.dmg_show_hs = atoi(v);
					else if (!strcmp(key, "ch_dmg_outline")) g_Settings.dmg_outline = atoi(v);
					else if (!strcmp(key, "ch_dmg_sound")) g_Settings.dmg_sound = atoi(v);
					else if (!strcmp(key, "ch_dmg_dist")) g_Settings.dmg_dist = atoi(v);

					// 3. Recoil Crosshair
					else if (!strcmp(key, "ch_recoil")) g_Settings.recoil_enable = (atoi(v) > 0);
					else if (!strcmp(key, "ch_recoil_style")) g_Settings.recoil_style = atoi(v);
					else if (!strcmp(key, "ch_recoil_size")) g_Settings.recoil_size = atoi(v);
					else if (!strcmp(key, "ch_recoil_gap")) g_Settings.recoil_gap = atoi(v);
					else if (!strcmp(key, "ch_recoil_thickness")) g_Settings.recoil_thickness = atoi(v);
					else if (!strcmp(key, "ch_recoil_dot")) g_Settings.recoil_dot = (atoi(v) > 0);
					else if (!strcmp(key, "ch_recoil_dot_size")) g_Settings.recoil_dot_size = atoi(v);
					else if (!strcmp(key, "ch_recoil_outline")) g_Settings.recoil_outline = (atoi(v) > 0);
					else if (!strcmp(key, "ch_recoil_outline_thickness")) g_Settings.recoil_outline_thickness = atoi(v);
					else if (!strcmp(key, "ch_recoil_t")) g_Settings.recoil_t_style = (atoi(v) > 0);
					else if (!strcmp(key, "ch_recoil_hide_idle")) g_Settings.recoil_hide_idle = (atoi(v) > 0);
					else if (!strcmp(key, "ch_recoil_smooth")) g_Settings.recoil_smooth = (atoi(v) > 0);
					else if (!strcmp(key, "ch_recoil_smooth_speed")) g_Settings.recoil_smooth_speed = atoi(v);
					else if (!strcmp(key, "ch_recoil_color_r")) g_Settings.recoil_r = atoi(v);
					else if (!strcmp(key, "ch_recoil_color_g")) g_Settings.recoil_g = atoi(v);
					else if (!strcmp(key, "ch_recoil_color_b")) g_Settings.recoil_b = atoi(v);
					else if (!strcmp(key, "ch_recoil_color"))
					{
						int rcr = -1, rcg = -1, rcb = -1;
						if (sscanf(v, "%d %d %d", &rcr, &rcg, &rcb) == 3)
						{
							g_Settings.recoil_r = rcr;
							g_Settings.recoil_g = rcg;
							g_Settings.recoil_b = rcb;
						}
					}
					else if (!strcmp(key, "ch_recoil_alpha")) g_Settings.recoil_alpha = atoi(v);

					// 4. GPU Motion Blur
					else if (!strcmp(key, "ch_mb_enable")) g_Settings.mb_enable = (atoi(v) > 0);
					else if (!strcmp(key, "ch_mb_strength")) g_Settings.mb_strength = atoi(v);
					else if (!strcmp(key, "ch_mb_center_focus")) g_Settings.mb_center_focus = atoi(v);
					else if (!strcmp(key, "ch_mb_deadzone")) g_Settings.mb_deadzone = atoi(v);
					else if (!strcmp(key, "ch_mb_samples")) g_Settings.mb_samples = atoi(v);
					else if (!strcmp(key, "ch_mb_half_res")) g_Settings.mb_half_res = (atoi(v) > 0);
					else if (!strcmp(key, "ch_mb_keep_weapon")) g_Settings.mb_keep_weapon = (atoi(v) > 0);
					else if (!strcmp(key, "ch_mb_movement")) g_Settings.mb_movement = (atoi(v) > 0);

					// 5. Valorant HUD
					else if (!strcmp(key, "vh_enable")) g_Settings.hud_enable = (atoi(v) > 0);
					else if (!strcmp(key, "vh_hide_default")) g_Settings.hud_hide_default = (atoi(v) > 0);
					else if (!strcmp(key, "vh_menu_override")) g_Settings.hud_menu_override = (atoi(v) > 0);
					else if (!strcmp(key, "vh_ammo_offset_x")) g_Settings.hud_ammo_offset_x = (float)atof(v);
					else if (!strcmp(key, "vh_scale")) g_Settings.hud_scale = (float)atof(v);
					else if (!strcmp(key, "vh_killfeed")) g_Settings.hud_killfeed = (atoi(v) > 0);
					else if (!strcmp(key, "vh_killfeed_avatars")) g_Settings.hud_killfeed_avatars = (atoi(v) > 0);
					else if (!strcmp(key, "vh_killfeed_streaks")) g_Settings.hud_killfeed_streaks = (atoi(v) > 0);
					else if (!strcmp(key, "vh_killfeed_me_name")) g_Settings.hud_killfeed_me_name = (atoi(v) > 0);
					else if (!strcmp(key, "vh_killfeed_alpha")) g_Settings.hud_killfeed_alpha = (float)atof(v);
					else if (!strcmp(key, "vh_killfeed_time")) g_Settings.hud_killfeed_time = (float)atof(v);
					else if (!strcmp(key, "vh_killfeed_max")) g_Settings.hud_killfeed_max = (float)atof(v);
					else if (!strcmp(key, "vh_combatreport")) g_Settings.hud_combatreport = (atoi(v) > 0);
					else if (!strcmp(key, "vh_combatreport_show_enemy_hp")) g_Settings.hud_combatreport_show_enemy_hp = (atoi(v) > 0);
					else if (!strcmp(key, "vh_combatreport_time")) g_Settings.hud_combatreport_time = (float)atof(v);
					else if (!strcmp(key, "vh_combatreport_pos_y")) g_Settings.hud_combatreport_pos_y = (float)atof(v);
				}
			}
		}
		fclose(f);
	}
	else
	{
		gEngfuncs.pfnClientCmd("exec crosshair.cfg\n");
	}

	CrosshairGUI_SyncCVarsToUI();
	gEngfuncs.Con_Printf("[Crosshair] Loaded settings from cstrike/crosshair.cfg (Hotkey: VK_%d).\n", g_Settings.menu_key);
}

void CrosshairGUI_ResetDefaults(void)
{
	g_Settings.enable = true;
	g_Settings.hide_default = true;
	g_Settings.size = 6;
	g_Settings.gap = 4;
	g_Settings.thickness = 1;
	g_Settings.dot = false;
	g_Settings.dot_size = 2;
	g_Settings.outline = true;
	g_Settings.outline_thickness = 1;
	g_Settings.t_style = false;
	g_Settings.sniper_crosshair = false;
	g_Settings.spectator = true;
	g_Settings.rainbow = false;
	g_Settings.rainbow_speed = 20;
	g_Settings.menu_key = 0; // Disabled, managed by master_menu
	g_Settings.menu_key_mods = 0;
	g_Settings.r = 0;
	g_Settings.g = 255;
	g_Settings.b = 0;
	g_Settings.alpha = 255;
	g_Settings.render_mode = 2;

	// Reset Damage Counter defaults
	g_Settings.dmg_enable = true;
	g_Settings.dmg_font = 0;
	g_Settings.dmg_size = 22;
	g_Settings.dmg_duration = 12;
	g_Settings.dmg_anim = 1;
	g_Settings.dmg_pos = 0;
	g_Settings.dmg_color_mode = 0;
	g_Settings.dmg_custom_r = 255;
	g_Settings.dmg_custom_g = 215;
	g_Settings.dmg_custom_b = 0;
	g_Settings.dmg_show_hs = 1;
	g_Settings.dmg_outline = 2;
	g_Settings.dmg_sound = 1;
	g_Settings.dmg_dist = 12;

	// Reset Recoil Crosshair defaults
	g_Settings.recoil_enable = true;
	g_Settings.recoil_style = 0;
	g_Settings.recoil_size = 5;
	g_Settings.recoil_gap = 3;
	g_Settings.recoil_thickness = 1;
	g_Settings.recoil_dot = true;
	g_Settings.recoil_dot_size = 3;
	g_Settings.recoil_outline = true;
	g_Settings.recoil_outline_thickness = 1;
	g_Settings.recoil_t_style = false;
	g_Settings.recoil_hide_idle = false;
	g_Settings.recoil_smooth = true;
	g_Settings.recoil_smooth_speed = 38;
	g_Settings.recoil_r = 255;
	g_Settings.recoil_g = 75;
	g_Settings.recoil_b = 75;
	g_Settings.recoil_alpha = 240;

	// Reset Motion Blur defaults
	g_Settings.mb_enable = true;
	g_Settings.mb_strength = 100;
	g_Settings.mb_center_focus = 30;
	g_Settings.mb_deadzone = 6;
	g_Settings.mb_samples = 8;
	g_Settings.mb_half_res = true;
	g_Settings.mb_keep_weapon = true;
	g_Settings.mb_movement = false;

	// Reset Valorant HUD defaults
	g_Settings.hud_enable = true;
	g_Settings.hud_hide_default = true;
	g_Settings.hud_menu_override = true;
	g_Settings.hud_ammo_offset_x = 0.0f;
	g_Settings.hud_scale = 1.0f;
	g_Settings.hud_killfeed = true;
	g_Settings.hud_killfeed_avatars = true;
	g_Settings.hud_killfeed_streaks = true;
	g_Settings.hud_killfeed_me_name = true;
	g_Settings.hud_killfeed_alpha = 210.0f;
	g_Settings.hud_killfeed_time = 5.0f;
	g_Settings.hud_killfeed_max = 5.0f;
	g_Settings.hud_combatreport = true;
	g_Settings.hud_combatreport_show_enemy_hp = true;
	g_Settings.hud_combatreport_time = 6.0f;
	g_Settings.hud_combatreport_pos_y = 40.0f;

	CrosshairGUI_SyncUIToCVars();
	gEngfuncs.Con_Printf("[Crosshair] Restored default settings.\n");
}



void CrosshairGUI_ApplyPreset(int index)
{
	g_Settings.rainbow = false;
	switch (index)
	{
	case 0: // Classic CS 1.6
		g_Settings.size = 6;
		g_Settings.gap = 4;
		g_Settings.thickness = 1;
		g_Settings.dot = false;
		g_Settings.outline = false;
		g_Settings.t_style = false;
		g_Settings.r = 0; g_Settings.g = 255; g_Settings.b = 0;
		g_Settings.alpha = 255;
		break;

	case 1: // CS:GO / CS2 Competitive
		g_Settings.size = 5;
		g_Settings.gap = 2;
		g_Settings.thickness = 1;
		g_Settings.dot = false;
		g_Settings.outline = true;
		g_Settings.outline_thickness = 1;
		g_Settings.t_style = false;
		g_Settings.r = 0; g_Settings.g = 255; g_Settings.b = 255;
		g_Settings.alpha = 255;
		break;

	case 2: // One-Tap Red Dot Only
		g_Settings.size = 0;
		g_Settings.gap = 0;
		g_Settings.thickness = 1;
		g_Settings.dot = true;
		g_Settings.dot_size = 3;
		g_Settings.outline = true;
		g_Settings.outline_thickness = 1;
		g_Settings.t_style = false;
		g_Settings.r = 255; g_Settings.g = 30; g_Settings.b = 30;
		g_Settings.alpha = 255;
		break;

	case 3: // Pro: s1mple (NAVI)
		g_Settings.size = 4;
		g_Settings.gap = -1;
		g_Settings.thickness = 1;
		g_Settings.dot = true;
		g_Settings.dot_size = 2;
		g_Settings.outline = false;
		g_Settings.t_style = false;
		g_Settings.r = 255; g_Settings.g = 255; g_Settings.b = 0;
		g_Settings.alpha = 255;
		break;

	case 4: // Pro: NiKo (G2)
		g_Settings.size = 4;
		g_Settings.gap = 2;
		g_Settings.thickness = 1;
		g_Settings.dot = false;
		g_Settings.outline = false;
		g_Settings.t_style = false;
		g_Settings.r = 0; g_Settings.g = 255; g_Settings.b = 255;
		g_Settings.alpha = 255;
		break;

	case 5: // Pro: ZywOo (Vitality)
		g_Settings.size = 4;
		g_Settings.gap = -2;
		g_Settings.thickness = 1;
		g_Settings.dot = false;
		g_Settings.outline = false;
		g_Settings.t_style = false;
		g_Settings.r = 0; g_Settings.g = 255; g_Settings.b = 255;
		g_Settings.alpha = 230;
		break;

	case 6: // T-Crosshair Headhunter
		g_Settings.size = 7;
		g_Settings.gap = 4;
		g_Settings.thickness = 1;
		g_Settings.dot = false;
		g_Settings.outline = true;
		g_Settings.outline_thickness = 1;
		g_Settings.t_style = true;
		g_Settings.r = 50; g_Settings.g = 255; g_Settings.b = 50;
		g_Settings.alpha = 255;
		break;

	case 7: // Heavy Duty High-Visibility
		g_Settings.size = 8;
		g_Settings.gap = 4;
		g_Settings.thickness = 2;
		g_Settings.dot = false;
		g_Settings.outline = true;
		g_Settings.outline_thickness = 2;
		g_Settings.t_style = false;
		g_Settings.r = 255; g_Settings.g = 255; g_Settings.b = 255;
		g_Settings.alpha = 255;
		break;

	case 8: // Unscoped Sniper Scout Dot
		g_Settings.size = 3;
		g_Settings.gap = 3;
		g_Settings.thickness = 1;
		g_Settings.dot = true;
		g_Settings.dot_size = 2;
		g_Settings.outline = true;
		g_Settings.outline_thickness = 1;
		g_Settings.t_style = false;
		g_Settings.sniper_crosshair = true;
		g_Settings.r = 0; g_Settings.g = 255; g_Settings.b = 128;
		g_Settings.alpha = 255;
		break;
	}

	CrosshairGUI_SyncUIToCVars();
}

// GUI Lifecycle
void CrosshairGUI_Init(void)
{
	gEngfuncs.pfnAddCommand("ch_menu", Cmd_Crosshair_Menu_Toggle);
	gEngfuncs.pfnAddCommand("crosshair_menu", Cmd_Crosshair_Menu_Toggle);
	CrosshairGUI_LoadConfig();
}

void CrosshairGUI_VidInit(void)
{
	CrosshairGUI_LoadConfig();

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	float scale = 1.0f;
	if (scrinfo.iHeight >= 2000)
		scale = 2.0f;        // 4K (3840x2160)
	else if (scrinfo.iHeight >= 1500)
		scale = 1.65f;       // 3K (2880x1800, 3200x1800)
	else if (scrinfo.iHeight >= 1300)
		scale = 1.35f;       // 2K / 1440p (2560x1440)
	else if (scrinfo.iHeight >= 1000)
		scale = 1.15f;       // 1080p
	else
		scale = 1.0f;

	g_flCurrentScale = scale;

	if (!g_bImGuiInitialized)
	{
		g_hGameWnd = FindGameWindow();
		if (g_hGameWnd)
		{
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			SetupModernTheme(scale);
			ImGui_ImplWin32_Init(g_hGameWnd);
			ImGui_ImplOpenGL2_Init();
			LoadHighResFonts(scale);

			g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)Crosshair_WndProc);
			g_bImGuiInitialized = true;
			gEngfuncs.Con_Printf("[Crosshair] In-Game GUI initialized (Scale: %.2fx)! Press F4 or type 'ch_menu' to open.\n", scale);
		}
	}
	else
	{
		SetupModernTheme(scale);
		LoadHighResFonts(scale);
	}
}

void CrosshairGUI_Shutdown(void)
{
	CrosshairGUI_SaveConfig();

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

bool CrosshairGUI_IsOpen(void)
{
	return g_bMenuOpen;
}

void CrosshairGUI_Open(void)
{
	// Legacy standalone menu disabled — all settings live in Master Menu (L).
	g_bMenuOpen = false;
}

void CrosshairGUI_Close(void)
{
	if (!g_bMenuOpen)
		return;

	// Automatically save any configuration changes made while menu was open
	CrosshairGUI_SaveConfig();

	g_bMenuOpen = false;

	if (gEngfuncs.pfnSetMouseEnable)
	{
		gEngfuncs.pfnSetMouseEnable(0);
	}

	ImGuiIO& io = ImGui::GetIO();
	io.MouseDrawCursor = false;

	// Flush any mouse / key buttons that might have been latched while interacting with ImGui
	gEngfuncs.pfnClientCmd("-attack; -attack2; -forward; -back; -moveright; -moveleft\n");
	if (gExportfuncs.IN_MouseEvent)
		gExportfuncs.IN_MouseEvent(0);
}

void CrosshairGUI_Toggle(void)
{
	// Legacy standalone menu disabled — all settings live in Master Menu (L).
	g_bMenuOpen = false;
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

void Cmd_Crosshair_Menu_Toggle(void)
{
	// Close GameUI Pause Menu (VGUI Resume Game) and console directly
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

	// In GoldSrc engine, cancelselect closes the ESC pause menu and resumes the game!
	gEngfuncs.pfnClientCmd("hideconsole; cancelselect; -commandmenu\n");

	CrosshairGUI_Toggle();
}

static int GoldSrcKeynumToVK(int keynum)
{
	if (keynum >= 135 && keynum <= 146) // K_F1 .. K_F12
		return VK_F1 + (keynum - 135);
	if (keynum == 147) return VK_INSERT;
	if (keynum == 148) return VK_DELETE;
	if (keynum == 149) return VK_NEXT;
	if (keynum == 150) return VK_PRIOR;
	if (keynum == 151) return VK_HOME;
	if (keynum == 152) return VK_END;
	if (keynum == 9)   return VK_TAB;
	if (keynum == 13)  return VK_RETURN;
	if (keynum == 27)  return VK_ESCAPE;
	if (keynum == 32)  return VK_SPACE;
	if (keynum == 127) return VK_BACK;

	SHORT vkScan = VkKeyScanA((char)keynum);
	if (vkScan != -1)
	{
		return (vkScan & 0xFF);
	}

	return 0;
}

// Input Hook implementations
int CrosshairGUI_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	// Legacy standalone menu disabled — never intercept keys.
	(void)down;
	(void)keynum;
	(void)pszCurrentBinding;
	return 0;
}

void CrosshairGUI_MouseEvent(int mstate)
{
	if (g_bMenuOpen)
	{
		ImGuiIO& io = ImGui::GetIO();
		io.AddMouseButtonEvent(0, (mstate & 1) != 0);
		io.AddMouseButtonEvent(1, (mstate & 2) != 0);
		io.AddMouseButtonEvent(2, (mstate & 4) != 0);
	}
}

void CrosshairGUI_Accumulate(void)
{
	// Bypass accumulating mouse deltas while menu is open
}

void CrosshairGUI_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (g_bMenuOpen && cmd)
	{
		memset(cmd, 0, sizeof(*cmd));
		gEngfuncs.GetViewAngles(cmd->viewangles);
	}
}

// Helper: Pick damage indicator font
static ImFont* GetDamageFont(int fontIndex)
{
	ImFont* pFont = g_pFontBahnschrift;
	if (fontIndex == 1) pFont = g_pFontTrebuchet;
	else if (fontIndex == 2) pFont = g_pFontBold ? g_pFontBold : g_pFontRegular;
	else if (fontIndex == 3) pFont = g_pFontImpact;
	else if (fontIndex == 4) pFont = g_pFontConsolas;
	else if (fontIndex == 5) pFont = g_pFontArial;
	if (!pFont) pFont = g_pFontBold ? g_pFontBold : ImGui::GetFont();
	return pFont;
}

// Helper: Calculate modern aesthetic damage color
static void GetDamageColor(int damage, int isHeadshot, int colorMode, float time, int& r, int& g, int& b)
{
	switch (colorMode)
	{
	default:
	case 0: // CS2 & Valorant (Modern Competitive Esports)
	{
		if (isHeadshot || damage >= 100)
		{
			// Intense Ruby Red Crit
			r = 255; g = 35; b = 70;
		}
		else if (damage >= 75)
		{
			// Radiant Neon Coral
			r = 255; g = 65; b = 85;
		}
		else if (damage >= 35)
		{
			// Warm Golden Amber (Crisp & High Contrast)
			r = 255; g = 175; b = 30;
		}
		else
		{
			// Crisp Diamond White / Platinum for normal body hits
			r = 248; g = 250; b = 255;
		}
		break;
	}
	case 1: // Apex Legends (Neon Cyberpunk & Gold)
	{
		if (isHeadshot || damage >= 100)
		{
			// Radiant Trophy Gold
			r = 255; g = 215; b = 0;
		}
		else if (damage >= 75)
		{
			// Electric Purple
			r = 215; g = 50; b = 255;
		}
		else if (damage >= 35)
		{
			// Cyber Cyan
			r = 0; g = 230; b = 255;
		}
		else
		{
			// Clean White
			r = 255; g = 255; b = 255;
		}
		break;
	}
	case 2: // Sunset Flame (Modern warm gradient)
	{
		if (isHeadshot || damage >= 100)
		{
			r = 255; g = 20; b = 100;
		}
		else if (damage >= 75)
		{
			r = 255; g = 70; b = 50;
		}
		else if (damage >= 35)
		{
			r = 255; g = 140; b = 50;
		}
		else
		{
			r = 255; g = 240; b = 180;
		}
		break;
	}
	case 3: // Custom user color
	{
		r = g_Settings.dmg_custom_r;
		g = g_Settings.dmg_custom_g;
		b = g_Settings.dmg_custom_b;
		break;
	}
	case 4: // Chroma RGB Rainbow
	{
		float hue = fmodf(time * 2.0f, 1.0f);
		r = (int)((sinf(hue * 6.28f) * 0.5f + 0.5f) * 255.0f);
		g = (int)((sinf((hue + 0.33f) * 6.28f) * 0.5f + 0.5f) * 255.0f);
		b = (int)((sinf((hue + 0.66f) * 6.28f) * 0.5f + 0.5f) * 255.0f);
		break;
	}
	}
}

// Helper: Draw smooth 8-point outline and soft ambient shadow
static void DrawOutlinedText(ImDrawList* drawList, ImFont* pFont, float fontSize, ImVec2 pos, ImU32 textColor, int outlineMode, int alpha, float scale, const char* text)
{
	float curX = pos.x;
	float curY = pos.y;

	if (outlineMode == 2) // 8-point outline + ambient drop shadow
	{
		ImU32 outlineCol = IM_COL32(0, 0, 0, (int)((float)alpha * 0.95f));
		float o = (fontSize < 16.0f * scale) ? (1.0f * scale) : (1.5f * scale);
		float d = o * 0.7071f;

		// Subtle ambient drop shadow for depth
		ImU32 shadowCol = IM_COL32(0, 0, 0, (int)((float)alpha * 0.50f));
		drawList->AddText(pFont, fontSize, ImVec2(curX, curY + 1.5f * scale), shadowCol, text);

		// 8-point smooth outline
		drawList->AddText(pFont, fontSize, ImVec2(curX - o, curY), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX + o, curY), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX, curY - o), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX, curY + o), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX - d, curY - d), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX + d, curY - d), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX - d, curY + d), outlineCol, text);
		drawList->AddText(pFont, fontSize, ImVec2(curX + d, curY + d), outlineCol, text);
	}
	else if (outlineMode == 1) // Modern Soft Drop Shadow
	{
		ImU32 shadowCol = IM_COL32(0, 0, 0, (int)((float)alpha * 0.85f));
		float o = (fontSize < 16.0f * scale) ? (1.2f * scale) : (1.8f * scale);
		drawList->AddText(pFont, fontSize, ImVec2(curX + o, curY + o), shadowCol, text);
	}

	drawList->AddText(pFont, fontSize, ImVec2(curX, curY), textColor, text);
}

// Live Preview Canvas rendering
static void DrawLivePreviewCanvas(ImVec2 canvas_size)
{
	ImDrawList* draw_list = ImGui::GetWindowDrawList();
	ImVec2 p0 = ImGui::GetCursorScreenPos();
	ImVec2 p1 = ImVec2(p0.x + canvas_size.x, p0.y + canvas_size.y);

	// 1. Draw Simulated Background
	if (g_iPreviewBgType == 0) // Dark / Tunnel
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(16, 20, 26, 255), 6.0f);
	}
	else if (g_iPreviewBgType == 1) // Dust2 Wall
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(192, 160, 110, 255), 6.0f);
	}
	else if (g_iPreviewBgType == 2) // Sky
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(100, 160, 220, 255), 6.0f);
	}
	else // Checkerboard grid
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(28, 33, 43, 255), 6.0f);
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
					draw_list->AddRectFilled(ImVec2(rx1, ry1), ImVec2(rx2, ry2), IM_COL32(40, 48, 62, 255));
				}
			}
		}
	}

	// Border around canvas
	draw_list->AddRect(p0, p1, IM_COL32(0, 180, 255, 140), 6.0f, 0, 1.2f);

	ImVec2 center = ImVec2(p0.x + canvas_size.x * 0.5f, p0.y + canvas_size.y * 0.5f);
	int cx = (int)center.x;
	int cy = (int)center.y;

	// Live Motion Blur visualization inside the preview canvas when testing or adjusting Motion Blur
	if (MotionBlur_IsPreviewActive() && g_Settings.mb_enable)
	{
		draw_list->PushClipRect(ImVec2(p0.x + 2.0f, p0.y + 2.0f), ImVec2(p1.x - 2.0f, p1.y - 2.0f), true);
		float phase = MotionBlur_GetPreviewPhase();
		float tNow = (float)ImGui::GetTime();
		float velDir = cosf(tNow * 7.0f);
		float strNorm = (float)g_Settings.mb_strength / 100.0f;
		float trailSpan = 34.0f * strNorm * g_flCurrentScale * (0.4f + 0.6f * fabsf(velDir));
		int taps = (g_Settings.mb_samples < 6) ? 6 : g_Settings.mb_samples;

		const float baseOffsets[3] = { -68.0f, 0.0f, 68.0f };
		for (int obj = 0; obj < 3; ++obj)
		{
			float objCenter = center.x + (baseOffsets[obj] + phase * 48.0f) * g_flCurrentScale;
			float distNorm = fabsf(objCenter - center.x) / (canvas_size.x * 0.5f);
			float centerFade = 1.0f - (distNorm > 1.0f ? 1.0f : distNorm);
			float focusMult = 1.0f - ((float)g_Settings.mb_center_focus / 100.0f) * centerFade;
			if (focusMult < 0.0f) focusMult = 0.0f;
			float localSpan = trailSpan * focusMult;

			for (int s = 0; s < taps; ++s)
			{
				float u = ((float)s / (float)(taps - 1)) - 0.5f;
				float u2 = u * u;
				float w = 1.0f - u2 * (2.25f - 1.9f * u2);
				int alphaTap = (int)(w * (175.0f / (float)taps) * 2.4f);
				if (alphaTap > 190) alphaTap = 190;
				float sx = objCenter + u * localSpan;
				float boxW = 14.0f * g_flCurrentScale;
				float boxH = 54.0f * g_flCurrentScale;
				draw_list->AddRectFilled(
					ImVec2(sx - boxW * 0.5f, center.y - boxH * 0.5f),
					ImVec2(sx + boxW * 0.5f, center.y + boxH * 0.5f),
					IM_COL32(70, 215, 255, alphaTap), 3.0f);
			}
		}
		draw_list->PopClipRect();
	}

	// 2. Faint aim guide reticle
	if (g_bShowPreviewGuides)
	{
		ImU32 guideCol = (g_iPreviewBgType == 1 || g_iPreviewBgType == 2) ? IM_COL32(20, 20, 30, 70) : IM_COL32(255, 255, 255, 35);
		draw_list->AddLine(ImVec2(p0.x + 8.0f, center.y), ImVec2(p1.x - 8.0f, center.y), guideCol, 1.0f);
		draw_list->AddLine(ImVec2(center.x, p0.y + 8.0f), ImVec2(center.x, p1.y - 8.0f), guideCol, 1.0f);
		draw_list->AddCircle(center, 42.0f, guideCol, 36, 1.0f);
	}

	// If crosshair is disabled, show indicator
	if (!g_Settings.enable)
	{
		ImU32 disCol = IM_COL32(255, 60, 60, 160);
		draw_list->AddLine(ImVec2(center.x - 18.0f, center.y - 18.0f), ImVec2(center.x + 18.0f, center.y + 18.0f), disCol, 2.0f);
		draw_list->AddLine(ImVec2(center.x - 18.0f, center.y + 18.0f), ImVec2(center.x + 18.0f, center.y - 18.0f), disCol, 2.0f);
		ImGui::Dummy(canvas_size);
		return;
	}

	// 3. Render Custom Crosshair exactly like in-game
	int size = g_Settings.size;
	int gap = g_Settings.gap;
	int th = g_Settings.thickness;
	if (th < 1) th = 1;
	int dot = g_Settings.dot ? 1 : 0;
	int dot_size = g_Settings.dot_size;
	if (dot_size < 1) dot_size = 1;
	int outline = g_Settings.outline ? 1 : 0;
	int out_th = g_Settings.outline_thickness;
	if (out_th < 1) out_th = 1;
	bool t_style = g_Settings.t_style;

	int r = g_Settings.r;
	int g = g_Settings.g;
	int b = g_Settings.b;
	int a = g_Settings.alpha;

	if (g_Settings.rainbow)
	{
		float pTime = (float)GetTickCount() * 0.001f;
		float spd = (float)g_Settings.rainbow_speed;
		if (spd < 1.0f) spd = 1.0f;
		float hue = fmodf(pTime * spd * 0.05f, 1.0f);
		if (hue < 0.0f) hue += 1.0f;

		// 7-color rainbow cycle: Red, Orange, Yellow, Green, Cyan, Blue, Violet
		float c = 1.0f;
		float x = c * (1.0f - fabsf(fmodf(hue * 6.0f, 2.0f) - 1.0f));
		float rf = 0.0f, gf = 0.0f, bf = 0.0f;
		int sector = (int)(hue * 6.0f) % 6;
		switch (sector)
		{
		case 0: rf = c; gf = x; bf = 0; break;
		case 1: rf = x; gf = c; bf = 0; break;
		case 2: rf = 0; gf = c; bf = x; break;
		case 3: rf = 0; gf = x; bf = c; break;
		case 4: rf = x; gf = 0; bf = c; break;
		case 5: rf = c; gf = 0; bf = x; break;
		}
		r = (int)(rf * 255.0f + 0.5f);
		g = (int)(gf * 255.0f + 0.5f);
		b = (int)(bf * 255.0f + 0.5f);
	}

	int half_th = th / 2;
	int odd_th = (th % 2 != 0) ? 1 : 0;

	// Crosshair bars coordinates
	int lx = cx - gap - size;
	int ly = cy - half_th;
	int lw = size;
	int lh = th;

	int rx = cx + gap + odd_th;
	int ry = cy - half_th;
	int rw = size;
	int rh = th;

	int tx = cx - half_th;
	int ty = cy - gap - size;
	int tw = th;
	int th_bar = size;

	int bx = cx - half_th;
	int by = cy + gap + odd_th;
	int bw = th;
	int bh = size;

	int half_dot = dot_size / 2;
	int dot_x = cx - half_dot;
	int dot_y = cy - half_dot;
	int dot_w = dot_size;
	int dot_h = dot_size;

	ImU32 outColor = IM_COL32(0, 0, 0, a);
	ImU32 chColor = IM_COL32(r, g, b, a);

	// Black outline
	if (outline > 0)
	{
		if (size > 0)
		{
			draw_list->AddRectFilled(ImVec2((float)(lx - out_th), (float)(ly - out_th)), ImVec2((float)(lx + lw + out_th), (float)(ly + lh + out_th)), outColor);
			draw_list->AddRectFilled(ImVec2((float)(rx - out_th), (float)(ry - out_th)), ImVec2((float)(rx + rw + out_th), (float)(ry + rh + out_th)), outColor);
			if (!t_style)
			{
				draw_list->AddRectFilled(ImVec2((float)(tx - out_th), (float)(ty - out_th)), ImVec2((float)(tx + tw + out_th), (float)(ty + th_bar + out_th)), outColor);
			}
			draw_list->AddRectFilled(ImVec2((float)(bx - out_th), (float)(by - out_th)), ImVec2((float)(bx + bw + out_th), (float)(by + bh + out_th)), outColor);
		}
		if (dot > 0)
		{
			draw_list->AddRectFilled(ImVec2((float)(dot_x - out_th), (float)(dot_y - out_th)), ImVec2((float)(dot_x + dot_w + out_th), (float)(dot_y + dot_h + out_th)), outColor);
		}
	}

	// Crosshair bars
	if (size > 0)
	{
		draw_list->AddRectFilled(ImVec2((float)lx, (float)ly), ImVec2((float)(lx + lw), (float)(ly + lh)), chColor);
		draw_list->AddRectFilled(ImVec2((float)rx, (float)ry), ImVec2((float)(rx + rw), (float)(ry + rh)), chColor);
		if (!t_style)
		{
			draw_list->AddRectFilled(ImVec2((float)tx, (float)ty), ImVec2((float)(tx + tw), (float)(ty + th_bar)), chColor);
		}
		draw_list->AddRectFilled(ImVec2((float)bx, (float)by), ImVec2((float)(bx + bw), (float)(by + bh)), chColor);
	}

	// Center dot
	if (dot > 0)
	{
		draw_list->AddRectFilled(ImVec2((float)dot_x, (float)dot_y), ImVec2((float)(dot_x + dot_w), (float)(dot_y + dot_h)), chColor);
	}

	// 4. Preview Second Recoil Crosshair (Follow Recoil) in Canvas if enabled
	if (g_Settings.recoil_enable)
	{
		float pTime = (float)GetTickCount() * 0.001f;
		float cycle = fmodf(pTime * 1.5f, 3.2f); // 3.2s cyclic spray simulation

		float prRecoilX = 0.0f;
		float prRecoilY = 0.0f;
		bool showRecoilPreview = true;

		if (cycle < 1.4f)
		{
			// Spraying animation: kicks upward and sways slightly
			float sprayT = cycle / 1.4f;
			prRecoilY = -sinf(sprayT * (float)M_PI) * (26.0f * g_flCurrentScale);
			prRecoilX = sinf(sprayT * (float)M_PI * 2.0f) * (7.0f * g_flCurrentScale);
		}
		else
		{
			// Idle state
			if (g_Settings.recoil_hide_idle)
			{
				showRecoilPreview = false;
			}
		}

		if (showRecoilPreview)
		{
			int pr_cx = cx + (int)(prRecoilX + 0.5f);
			int pr_cy = cy + (int)(prRecoilY + 0.5f);

			// Connect with subtle trajectory line during recoil
			if (fabsf(prRecoilY) > 2.0f || fabsf(prRecoilX) > 2.0f)
			{
				draw_list->AddLine(ImVec2((float)cx, (float)cy), ImVec2((float)pr_cx, (float)pr_cy), IM_COL32(255, 100, 100, 50), 1.0f);
			}

			int r_size = g_Settings.recoil_size;
			int r_gap = g_Settings.recoil_gap;
			int r_th = g_Settings.recoil_thickness;
			if (r_th < 1) r_th = 1;
			int r_dot = g_Settings.recoil_dot ? 1 : 0;
			int r_dot_size = g_Settings.recoil_dot_size;
			if (r_dot_size < 1) r_dot_size = 1;
			int r_outline = g_Settings.recoil_outline ? 1 : 0;
			int r_out_th = g_Settings.recoil_outline_thickness;
			if (r_out_th < 1) r_out_th = 1;
			bool r_t = g_Settings.recoil_t_style;

			ImU32 rOutColor = IM_COL32(0, 0, 0, g_Settings.recoil_alpha);
			ImU32 rColor = IM_COL32(g_Settings.recoil_r, g_Settings.recoil_g, g_Settings.recoil_b, g_Settings.recoil_alpha);

			if (g_Settings.recoil_style == 0) // Dot
			{
				int half_rd = r_dot_size / 2;
				int rdx = pr_cx - half_rd;
				int rdy = pr_cy - half_rd;
				if (r_outline > 0)
				{
					draw_list->AddRectFilled(ImVec2((float)(rdx - r_out_th), (float)(rdy - r_out_th)),
					                         ImVec2((float)(rdx + r_dot_size + r_out_th), (float)(rdy + r_dot_size + r_out_th)), rOutColor);
				}
				draw_list->AddRectFilled(ImVec2((float)rdx, (float)rdy),
				                         ImVec2((float)(rdx + r_dot_size), (float)(rdy + r_dot_size)), rColor);
			}
			else if (g_Settings.recoil_style == 1) // Cross
			{
				int half_rth = r_th / 2;
				int odd_rth = (r_th % 2 != 0) ? 1 : 0;
				int rlx = pr_cx - r_gap - r_size, rly = pr_cy - half_rth;
				int rrx = pr_cx + r_gap + odd_rth, rry = pr_cy - half_rth;
				int rtx = pr_cx - half_rth, rty = pr_cy - r_gap - r_size;
				int rbx = pr_cx - half_rth, rby = pr_cy + r_gap + odd_rth;

				if (r_outline > 0)
				{
					if (r_size > 0)
					{
						draw_list->AddRectFilled(ImVec2((float)(rlx - r_out_th), (float)(rly - r_out_th)), ImVec2((float)(rlx + r_size + r_out_th), (float)(rly + r_th + r_out_th)), rOutColor);
						draw_list->AddRectFilled(ImVec2((float)(rrx - r_out_th), (float)(rry - r_out_th)), ImVec2((float)(rrx + r_size + r_out_th), (float)(rry + r_th + r_out_th)), rOutColor);
						if (!r_t) draw_list->AddRectFilled(ImVec2((float)(rtx - r_out_th), (float)(rty - r_out_th)), ImVec2((float)(rtx + r_th + r_out_th), (float)(rty + r_size + r_out_th)), rOutColor);
						draw_list->AddRectFilled(ImVec2((float)(rbx - r_out_th), (float)(rby - r_out_th)), ImVec2((float)(rbx + r_th + r_out_th), (float)(rby + r_size + r_out_th)), rOutColor);
					}
					if (r_dot > 0)
					{
						int half_rd = r_dot_size / 2;
						draw_list->AddRectFilled(ImVec2((float)(pr_cx - half_rd - r_out_th), (float)(pr_cy - half_rd - r_out_th)),
						                         ImVec2((float)(pr_cx - half_rd + r_dot_size + r_out_th), (float)(pr_cy - half_rd + r_dot_size + r_out_th)), rOutColor);
					}
				}
				if (r_size > 0)
				{
					draw_list->AddRectFilled(ImVec2((float)rlx, (float)rly), ImVec2((float)(rlx + r_size), (float)(rly + r_th)), rColor);
					draw_list->AddRectFilled(ImVec2((float)rrx, (float)rry), ImVec2((float)(rrx + r_size), (float)(rry + r_th)), rColor);
					if (!r_t) draw_list->AddRectFilled(ImVec2((float)rtx, (float)rty), ImVec2((float)(rtx + r_th), (float)(rty + r_size)), rColor);
					draw_list->AddRectFilled(ImVec2((float)rbx, (float)rby), ImVec2((float)(rbx + r_th), (float)(rby + r_size)), rColor);
				}
				if (r_dot > 0)
				{
					int half_rd = r_dot_size / 2;
					draw_list->AddRectFilled(ImVec2((float)(pr_cx - half_rd), (float)(pr_cy - half_rd)),
					                         ImVec2((float)(pr_cx - half_rd + r_dot_size), (float)(pr_cy - half_rd + r_dot_size)), rColor);
				}
			}
			else if (g_Settings.recoil_style == 2) // Circle
			{
				float radius = (float)(r_size + r_gap);
				if (radius < 3.0f) radius = 3.0f;
				if (r_outline > 0)
				{
					draw_list->AddCircle(ImVec2((float)pr_cx, (float)pr_cy), radius, rOutColor, 28, (float)r_th + 2.0f);
				}
				draw_list->AddCircle(ImVec2((float)pr_cx, (float)pr_cy), radius, rColor, 28, (float)r_th);
				if (r_dot > 0)
				{
					int half_rd = r_dot_size / 2;
					if (r_outline > 0)
					{
						draw_list->AddRectFilled(ImVec2((float)(pr_cx - half_rd - r_out_th), (float)(pr_cy - half_rd - r_out_th)),
						                         ImVec2((float)(pr_cx - half_rd + r_dot_size + r_out_th), (float)(pr_cy - half_rd + r_dot_size + r_out_th)), rOutColor);
					}
					draw_list->AddRectFilled(ImVec2((float)(pr_cx - half_rd), (float)(pr_cy - half_rd)),
					                         ImVec2((float)(pr_cx - half_rd + r_dot_size), (float)(pr_cy - half_rd + r_dot_size)), rColor);
				}
			}
			else if (g_Settings.recoil_style == 3) // Clone
			{
				int half_th2 = th / 2;
				int odd_th2 = (th % 2 != 0) ? 1 : 0;
				int clx = pr_cx - gap - size, cly = pr_cy - half_th2;
				int crx = pr_cx + gap + odd_th2, cry = pr_cy - half_th2;
				int ctx = pr_cx - half_th2, cty = pr_cy - gap - size;
				int cbx = pr_cx - half_th2, cby = pr_cy + gap + odd_th2;

				if (outline > 0)
				{
					if (size > 0)
					{
						draw_list->AddRectFilled(ImVec2((float)(clx - out_th), (float)(cly - out_th)), ImVec2((float)(clx + size + out_th), (float)(cly + th + out_th)), rOutColor);
						draw_list->AddRectFilled(ImVec2((float)(crx - out_th), (float)(cry - out_th)), ImVec2((float)(crx + size + out_th), (float)(cry + th + out_th)), rOutColor);
						if (!t_style) draw_list->AddRectFilled(ImVec2((float)(ctx - out_th), (float)(cty - out_th)), ImVec2((float)(ctx + th + out_th), (float)(cty + size + out_th)), rOutColor);
						draw_list->AddRectFilled(ImVec2((float)(cbx - out_th), (float)(cby - out_th)), ImVec2((float)(cbx + th + out_th), (float)(cby + size + out_th)), rOutColor);
					}
					if (dot > 0)
					{
						int half_d = dot_size / 2;
						draw_list->AddRectFilled(ImVec2((float)(pr_cx - half_d - out_th), (float)(pr_cy - half_d - out_th)),
						                         ImVec2((float)(pr_cx - half_d + dot_size + out_th), (float)(pr_cy - half_d + dot_size + out_th)), rOutColor);
					}
				}
				if (size > 0)
				{
					draw_list->AddRectFilled(ImVec2((float)clx, (float)cly), ImVec2((float)(clx + size), (float)(cly + th)), rColor);
					draw_list->AddRectFilled(ImVec2((float)crx, (float)cry), ImVec2((float)(crx + size), (float)(cry + th)), rColor);
					if (!t_style) draw_list->AddRectFilled(ImVec2((float)ctx, (float)cty), ImVec2((float)(ctx + th), (float)(cty + size)), rColor);
					draw_list->AddRectFilled(ImVec2((float)cbx, (float)cby), ImVec2((float)(cbx + th), (float)(cby + size)), rColor);
				}
				if (dot > 0)
				{
					int half_d = dot_size / 2;
					draw_list->AddRectFilled(ImVec2((float)(pr_cx - half_d), (float)(pr_cy - half_d)),
					                         ImVec2((float)(pr_cx - half_d + dot_size), (float)(pr_cy - half_d + dot_size)), rColor);
				}
			}
		}
	}

	// Preview Damage Indicator in Canvas if enabled (Real-time animated preview matching in-game exactly)
	if (g_Settings.dmg_enable)
	{
		ImFont* pDmgFont = GetDamageFont(g_Settings.dmg_font);

		// Two-phase cyclic preview: Phase 1 (Right hit), Phase 2 (Left hit)
		float dur = (float)g_Settings.dmg_duration * 0.1f;
		if (dur < 0.4f) dur = 0.4f;
		float halfCycle = dur + 0.25f;
		float totalCycle = halfCycle * 2.0f;
		float cycleTime = fmodf((float)ImGui::GetTime(), totalCycle);

		bool isPhase2 = (cycleTime >= halfCycle);
		float animAge = isPhase2 ? (cycleTime - halfCycle) : cycleTime;
		if (animAge > dur) animAge = dur;
		float t = animAge / dur;

		int previewDmg = isPhase2 ? 115 : 42;
		int previewHs = isPhase2 ? (g_Settings.dmg_show_hs ? 1 : 0) : 0;
		int previewSide = (g_Settings.dmg_pos == 3) ? -1 : 1;

		float dist = (float)g_Settings.dmg_dist * g_flCurrentScale;

		float spawnX = (float)cx;
		if (previewSide > 0)
		{
			spawnX = (float)cx + dist;
		}
		else
		{
			float approxWidth = 26.0f * g_flCurrentScale;
			spawnX = (float)cx - dist - approxWidth;
		}

		float fontRel = (float)g_Settings.dmg_size / 22.0f;
		if (fontRel < 0.40f) fontRel = 0.40f;
		if (fontRel > 1.50f) fontRel = 1.50f;

		float spawnY = (float)cy - ((float)g_Settings.dmg_size * 0.5f * g_flCurrentScale);

		float vy = -35.0f * fontRel * g_flCurrentScale;
		if (g_Settings.dmg_anim == 0) // Float Up
		{
			vy = -40.0f * fontRel * g_flCurrentScale;
		}
		else if (g_Settings.dmg_anim == 1) // Pop & Upward Drift
		{
			vy = -50.0f * fontRel * g_flCurrentScale;
		}
		else if (g_Settings.dmg_anim == 2) // Fade Out in place
		{
			vy = -8.0f * fontRel * g_flCurrentScale;
		}
		else if (g_Settings.dmg_anim == 3) // Fast Float Up
		{
			vy = -65.0f * fontRel * g_flCurrentScale;
		}

		float curX = spawnX;
		float curY = spawnY + (vy * animAge);

		// Pop scale (punch at start, subtle and elegant for small fonts)
		float popScale = 1.0f;
		if (animAge < 0.12f)
		{
			float maxPop = 0.20f * fontRel; // Reduced punch for small fonts to avoid sudden bloating
			popScale = 1.0f + ((0.12f - animAge) / 0.12f) * maxPop;
		}

		// Fade out alpha
		float alphaFactor = 1.0f;
		if (t > 0.65f)
		{
			alphaFactor = 1.0f - ((t - 0.65f) / 0.35f);
		}
		int alpha = (int)(alphaFactor * 255.0f);
		if (alpha < 0) alpha = 0; if (alpha > 255) alpha = 255;

		float finalFontSize = (float)g_Settings.dmg_size * g_flCurrentScale * popScale;

		// Text formatting
		char previewTxt[64];
		if (previewHs && g_Settings.dmg_show_hs)
		{
			snprintf(previewTxt, sizeof(previewTxt), "CRIT %d", previewDmg);
		}
		else
		{
			snprintf(previewTxt, sizeof(previewTxt), "%d", previewDmg);
		}

		// Color calculation
		int r = 255, g = 255, b = 255;
		GetDamageColor(previewDmg, previewHs, g_Settings.dmg_color_mode, (float)ImGui::GetTime(), r, g, b);
		ImU32 dmgColor = IM_COL32(r, g, b, alpha);

		DrawOutlinedText(draw_list, pDmgFont, finalFontSize, ImVec2(curX, curY), dmgColor, g_Settings.dmg_outline, alpha, g_flCurrentScale, previewTxt);
	}

	ImGui::Dummy(canvas_size);
}


// UI Section Header
static void DrawSectionHeader(const char* title, const ImVec4& accent = ImVec4(0.00f, 0.82f, 1.00f, 1.00f))
{
	ImGui::Spacing();
	if (g_pFontBold) ImGui::PushFont(g_pFontBold);
	ImGui::TextColored(accent, "%s", title);
	if (g_pFontBold) ImGui::PopFont();
	ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(accent.x, accent.y, accent.z, 0.35f));
	ImGui::Separator();
	ImGui::PopStyleColor();
	ImGui::Spacing();
}

// Compact Setting Slider in a single aligned row: Label (left) | [-] [======= 6 px] [+] (right)
static bool DrawSettingSlider(const char* label, int* v, int v_min, int v_max, const char* unit, float labelWidth)
{
	bool changed = false;
	ImGui::PushID(label);

	float btnW = 22.0f * g_flCurrentScale;
	float availW = ImGui::GetContentRegionAvail().x;
	float sliderW = availW - labelWidth - (btnW * 2.0f) - (8.0f * g_flCurrentScale);
	if (sliderW < 80.0f * g_flCurrentScale) sliderW = 80.0f * g_flCurrentScale;

	ImGui::AlignTextToFramePadding();
	ImGui::Text("%s", label);
	ImGui::SameLine(labelWidth);

	if (ImGui::Button("-", ImVec2(btnW, 0)))
	{
		if (*v > v_min) { (*v)--; changed = true; }
	}
	ImGui::SameLine(0, 3.0f * g_flCurrentScale);
	ImGui::SetNextItemWidth(sliderW);
	char fmt[32];
	snprintf(fmt, sizeof(fmt), "%%d %s", unit);
	if (ImGui::SliderInt("##slider", v, v_min, v_max, fmt))
	{
		changed = true;
	}
	ImGui::SameLine(0, 3.0f * g_flCurrentScale);
	if (ImGui::Button("+", ImVec2(btnW, 0)))
	{
		if (*v < v_max) { (*v)++; changed = true; }
	}

	ImGui::PopID();
	return changed;
}

// Render Menu Window
static void RenderCrosshairWindow(int screenW, int screenH, float scale)
{
	float defaultW = 830.0f * scale;
	float defaultH = 560.0f * scale;
	if (defaultW > (float)screenW - 24.0f) defaultW = (float)screenW - 24.0f;
	if (defaultH > (float)screenH - 24.0f) defaultH = (float)screenH - 24.0f;

	ImGui::SetNextWindowSize(ImVec2(defaultW, defaultH), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowPos(ImVec2((float)screenW * 0.5f, (float)screenH * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSizeConstraints(ImVec2(680.0f * scale, 480.0f * scale), ImVec2((float)screenW, (float)screenH));

	bool mbPreviewActive = MotionBlur_IsPreviewActive();
	if (mbPreviewActive)
	{
		// Make menu window translucent during Motion Blur test so the 3D camera turn is clearly visible!
		ImGui::SetNextWindowBgAlpha(0.14f);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.28f);

		ImDrawList* fg = ImGui::GetForegroundDrawList();
		const char* bannerTxt = "ТЕСТ MOTION BLUR АКТИВЕН — КАМЕРА ПОВОРАЧИВАЕТСЯ ВПРАВО-ВЛЕВО (СМОТРИТЕ НА 3D-МИР И ПРЕДПРОСМОТР)";
		ImVec2 txtSz = ImGui::CalcTextSize(bannerTxt);
		float bx = ((float)screenW - txtSz.x) * 0.5f;
		float by = 24.0f * scale;
		fg->AddRectFilled(ImVec2(bx - 16.0f * scale, by - 8.0f * scale), ImVec2(bx + txtSz.x + 16.0f * scale, by + txtSz.y + 8.0f * scale), IM_COL32(8, 28, 44, 230), 6.0f);
		fg->AddRect(ImVec2(bx - 16.0f * scale, by - 8.0f * scale), ImVec2(bx + txtSz.x + 16.0f * scale, by + txtSz.y + 8.0f * scale), IM_COL32(0, 215, 255, 255), 6.0f, 0, 1.5f);
		fg->AddText(ImVec2(bx, by), IM_COL32(110, 240, 255, 255), bannerTxt);
	}

	ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoCollapse;
	if (ImGui::Begin("Настройка прицела // MetaHookSv###CrosshairWindow", &g_bMenuOpen, winFlags))
	{
		// Top Header Row
		if (g_pFontBold) ImGui::PushFont(g_pFontBold);
		ImGui::TextColored(ImVec4(0.00f, 0.85f, 1.00f, 1.00f), "MetaHook // Прицел CS 1.6");
		if (g_pFontBold) ImGui::PopFont();

		ImGui::SameLine();
		ImGui::TextDisabled("| F4 / ESC: закрыть");

		float closeW = 30.0f * scale;
		ImGui::SameLine(ImGui::GetWindowWidth() - closeW - (12.0f * scale));
		if (ImGui::Button("✕##close", ImVec2(closeW, 0)))
		{
			CrosshairGUI_Close();
		}

		// Master Toggles Row
		bool masterChanged = false;
		if (ImGui::Checkbox("Включить прицел", &g_Settings.enable)) masterChanged = true;
		ImGui::SameLine(0, 16.0f * scale);
		if (ImGui::Checkbox("Скрыть дефолтный CS 1.6", &g_Settings.hide_default)) masterChanged = true;

		if (masterChanged)
		{
			CrosshairGUI_SyncUIToCVars();
		}

		ImGui::Separator();

		// Two Column Layout via BeginChild for 100% stable, aligned positioning
		float rightColW = 300.0f * scale;
		float availW = ImGui::GetContentRegionAvail().x;
		float leftColW = availW - rightColW - (10.0f * scale);
		if (leftColW < 360.0f * scale) leftColW = 360.0f * scale;

		// ================= LEFT COLUMN: SETTINGS TABS =================
		ImGui::BeginChild("LeftSettingsPanel", ImVec2(leftColW, 0), false);
		{
			if (ImGui::BeginTabBar("MainSettingsTabs", ImGuiTabBarFlags_None))
			{
				// TAB 1: ВСЕ ОСНОВНЫЕ НАСТРОЙКИ (ФОРМА + ТОЧКА + КОНТУР + ЦВЕТ) НА ОДНОМ ЭКРАНЕ
				if (ImGui::BeginTabItem("Настройка"))
				{
					bool changed = false;

					// --- СЕКЦИЯ 1: ФОРМА ---
					DrawSectionHeader("1. Форма прицела");
					float labelW = 120.0f * scale;
					if (DrawSettingSlider("Размер (длина)", &g_Settings.size, 0, 30, "px", labelW)) changed = true;
					if (DrawSettingSlider("Зазор (центр)", &g_Settings.gap, -10, 30, "px", labelW)) changed = true;
					if (DrawSettingSlider("Толщина линий", &g_Settings.thickness, 1, 10, "px", labelW)) changed = true;

					// --- СЕКЦИЯ 2: ТОЧКА И КОНТУР ---
					DrawSectionHeader("2. Точка и Контур");
					
					// Точка в центре
					if (ImGui::Checkbox("Точка в центре", &g_Settings.dot)) changed = true;
					if (g_Settings.dot)
					{
						ImGui::SameLine(160.0f * scale);
						ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
						if (ImGui::SliderInt("##dot_sz", &g_Settings.dot_size, 1, 10, "Размер: %d px")) changed = true;
					}

					// Контур
					if (ImGui::Checkbox("Чёрный контур", &g_Settings.outline)) changed = true;
					if (g_Settings.outline)
					{
						ImGui::SameLine(160.0f * scale);
						ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
						if (ImGui::SliderInt("##out_th", &g_Settings.outline_thickness, 1, 5, "Контур: %d px")) changed = true;
					}

					// Т-стиль
					if (ImGui::Checkbox("Т-образный (без верхней линии)", &g_Settings.t_style)) changed = true;

					// --- СЕКЦИЯ 3: ЦВЕТ И ПРОЗРАЧНОСТЬ ---
					DrawSectionHeader("3. Цвет и Прозрачность");

					// Радужный RGB перелив (Chroma 7 цветов)
					if (ImGui::Checkbox("Радужный RGB режим (перелив 7 цветов)", &g_Settings.rainbow)) changed = true;
					if (g_Settings.rainbow)
					{
						if (DrawSettingSlider("Скорость RGB", &g_Settings.rainbow_speed, 1, 100, "%", labelW)) changed = true;
						ImGui::Spacing();
					}

					struct QuickColor { const char* name; int r, g, b; ImVec4 col; };
					static const QuickColor qcols[] = {
						{ "Зеленый",    0, 255,   0, ImVec4(0.00f, 0.90f, 0.20f, 1.0f) },
						{ "Бирюзовый",  0, 255, 255, ImVec4(0.00f, 0.85f, 0.95f, 1.0f) },
						{ "Желтый",   255, 255,   0, ImVec4(0.95f, 0.90f, 0.10f, 1.0f) },
						{ "Красный",  255,  40,  40, ImVec4(0.95f, 0.20f, 0.20f, 1.0f) },
						{ "Белый",    255, 255, 255, ImVec4(0.95f, 0.95f, 0.95f, 1.0f) },
						{ "Розовый",  255,  30, 150, ImVec4(0.95f, 0.25f, 0.65f, 1.0f) },
						{ "Оранжевый",255, 140,   0, ImVec4(0.95f, 0.55f, 0.10f, 1.0f) },
						{ "Синий",     70, 160, 255, ImVec4(0.25f, 0.55f, 0.95f, 1.0f) },
					};

					float chipW = 32.0f * scale;
					float chipH = 24.0f * scale;

					for (int i = 0; i < 8; i++)
					{
						ImGui::PushID(i);
						bool isCur = (!g_Settings.rainbow && g_Settings.r == qcols[i].r && g_Settings.g == qcols[i].g && g_Settings.b == qcols[i].b);
						if (isCur)
						{
							ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
						}

						ImGui::PushStyleColor(ImGuiCol_Button, qcols[i].col);
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(qcols[i].col.x * 1.15f, qcols[i].col.y * 1.15f, qcols[i].col.z * 1.15f, 1.0f));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, qcols[i].col);

						if (ImGui::Button("##colorchip", ImVec2(chipW, chipH)))
						{
							g_Settings.rainbow = false;
							g_Settings.r = qcols[i].r;
							g_Settings.g = qcols[i].g;
							g_Settings.b = qcols[i].b;
							changed = true;
						}

						ImGui::PopStyleColor(3);
						if (isCur) ImGui::PopStyleColor();
						ImGui::PopID();

						ImGui::SameLine(0, 5.0f * scale);
					}

					// Custom Color Picker Button
					float customCol[3] = { g_Settings.r / 255.0f, g_Settings.g / 255.0f, g_Settings.b / 255.0f };
					if (ImGui::ColorEdit3("Свой цвет##picker", customCol, ImGuiColorEditFlags_NoInputs))
					{
						g_Settings.rainbow = false;
						g_Settings.r = (int)(customCol[0] * 255.0f + 0.5f);
						g_Settings.g = (int)(customCol[1] * 255.0f + 0.5f);
						g_Settings.b = (int)(customCol[2] * 255.0f + 0.5f);
						changed = true;
					}

					// Прозрачность
					int alphaPct = (int)((float)g_Settings.alpha / 255.0f * 100.0f + 0.5f);
					if (DrawSettingSlider("Прозрачность", &alphaPct, 10, 100, "%", labelW))
					{
						g_Settings.alpha = (alphaPct * 255) / 100;
						changed = true;
					}

					if (changed)
					{
						CrosshairGUI_SyncUIToCVars();
					}

					ImGui::EndTabItem();
				}

				// TAB 2: ПРИЦЕЛ ОТДАЧИ (FOLLOW RECOIL)
				if (ImGui::BeginTabItem("Прицел отдачи (Recoil)"))
				{
					bool changed = false;
					float labelW = 130.0f * scale;

					ImGui::Spacing();
					ImGui::TextColored(ImVec4(1.00f, 0.45f, 0.45f, 1.00f), "Второй динамический прицел (Follow Recoil):");
					ImGui::TextDisabled("Считывает отдачу оружия и следует за пулями в реальном времени.");
					ImGui::Spacing();

					// --- СЕКЦИЯ 1: АКТИВАЦИЯ ---
					DrawSectionHeader("1. Активация и поведение");
					if (ImGui::Checkbox("Включить прицел отдачи (Follow Recoil)", &g_Settings.recoil_enable)) changed = true;
					if (ImGui::Checkbox("Скрывать в покое (показывать только при стрельбе)", &g_Settings.recoil_hide_idle)) changed = true;
					if (ImGui::Checkbox("Плавная анимация движения при стрельбе", &g_Settings.recoil_smooth)) changed = true;
					if (g_Settings.recoil_smooth)
					{
						if (DrawSettingSlider("Скорость сглаживания", &g_Settings.recoil_smooth_speed, 15, 60, "", labelW)) changed = true;
					}
					ImGui::Spacing();

					// --- СЕКЦИЯ 2: СТИЛЬ ПРИЦЕЛА ---
					DrawSectionHeader("2. Стиль и форма прицела");
					const char* styleNames[] = { "Точка (Dot)", "Крестик (Cross)", "Кольцо (Circle)", "Копия основного (Clone)" };
					ImGui::Text("Стиль маркера:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##rec_style", &g_Settings.recoil_style, styleNames, 4)) changed = true;

					if (g_Settings.recoil_style == 1 || g_Settings.recoil_style == 2)
					{
						if (DrawSettingSlider("Размер маркера", &g_Settings.recoil_size, 1, 25, "px", labelW)) changed = true;
						if (DrawSettingSlider("Зазор (центр)", &g_Settings.recoil_gap, 0, 20, "px", labelW)) changed = true;
						if (DrawSettingSlider("Толщина линий", &g_Settings.recoil_thickness, 1, 8, "px", labelW)) changed = true;
						if (g_Settings.recoil_style == 1)
						{
							if (ImGui::Checkbox("Т-стиль отдачи", &g_Settings.recoil_t_style)) changed = true;
						}
					}

					if (g_Settings.recoil_style != 3)
					{
						if (ImGui::Checkbox("Центральная точка##rec", &g_Settings.recoil_dot)) changed = true;
						if (g_Settings.recoil_dot)
						{
							ImGui::SameLine(160.0f * scale);
							ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
							if (ImGui::SliderInt("##rec_dot_sz", &g_Settings.recoil_dot_size, 1, 8, "Размер: %d px")) changed = true;
						}
					}

					if (ImGui::Checkbox("Чёрный контур##rec", &g_Settings.recoil_outline)) changed = true;
					if (g_Settings.recoil_outline)
					{
						ImGui::SameLine(160.0f * scale);
						ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
						if (ImGui::SliderInt("##rec_out_th", &g_Settings.recoil_outline_thickness, 1, 4, "Контур: %d px")) changed = true;
					}

					// --- СЕКЦИЯ 3: ЦВЕТ И ПРОЗРАЧНОСТЬ ---
					DrawSectionHeader("3. Цвет прицела отдачи");

					struct QuickRecColor { const char* name; int r, g, b; ImVec4 col; };
					static const QuickRecColor qrec_cols[] = {
						{ "Коралл",   255,  75,  75, ImVec4(1.00f, 0.30f, 0.30f, 1.0f) },
						{ "Красный",  255,  25,  25, ImVec4(1.00f, 0.10f, 0.10f, 1.0f) },
						{ "Желтый",   255, 230,   0, ImVec4(1.00f, 0.90f, 0.00f, 1.0f) },
						{ "Оранжевый",255, 140,   0, ImVec4(1.00f, 0.55f, 0.00f, 1.0f) },
						{ "Бирюзовый",  0, 240, 255, ImVec4(0.00f, 0.94f, 1.00f, 1.0f) },
						{ "Фиолетовый",200, 80, 255, ImVec4(0.78f, 0.31f, 1.00f, 1.0f) },
						{ "Белый",    255, 255, 255, ImVec4(1.00f, 1.00f, 1.00f, 1.0f) }
					};

					float btnW = (ImGui::GetContentRegionAvail().x - 6.0f * 6.0f * scale) / 7.0f;
					for (int i = 0; i < 7; i++)
					{
						if (i > 0) ImGui::SameLine(0.0f, 6.0f * scale);
						bool isCur = (g_Settings.recoil_r == qrec_cols[i].r &&
						              g_Settings.recoil_g == qrec_cols[i].g &&
						              g_Settings.recoil_b == qrec_cols[i].b);
						if (isCur)
						{
							ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
						}
						ImGui::PushStyleColor(ImGuiCol_Button, qrec_cols[i].col);
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(qrec_cols[i].col.x, qrec_cols[i].col.y, qrec_cols[i].col.z, 0.8f));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(qrec_cols[i].col.x, qrec_cols[i].col.y, qrec_cols[i].col.z, 1.0f));

						char btnId[32];
						snprintf(btnId, sizeof(btnId), "##qrec_col_%d", i);
						if (ImGui::Button(btnId, ImVec2(btnW, 22.0f * scale)))
						{
							g_Settings.recoil_r = qrec_cols[i].r;
							g_Settings.recoil_g = qrec_cols[i].g;
							g_Settings.recoil_b = qrec_cols[i].b;
							changed = true;
						}
						ImGui::PopStyleColor(isCur ? 4 : 3);
					}

					float colf[3] = {
						(float)g_Settings.recoil_r / 255.0f,
						(float)g_Settings.recoil_g / 255.0f,
						(float)g_Settings.recoil_b / 255.0f
					};
					ImGui::Text("Свой оттенок:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::ColorEdit3("##rec_custom_col", colf, ImGuiColorEditFlags_NoInputs))
					{
						g_Settings.recoil_r = (int)(colf[0] * 255.0f + 0.5f);
						g_Settings.recoil_g = (int)(colf[1] * 255.0f + 0.5f);
						g_Settings.recoil_b = (int)(colf[2] * 255.0f + 0.5f);
						changed = true;
					}

					int alphaPct = (int)((float)g_Settings.recoil_alpha / 255.0f * 100.0f + 0.5f);
					if (DrawSettingSlider("Прозрачность", &alphaPct, 10, 100, "%", labelW))
					{
						g_Settings.recoil_alpha = (alphaPct * 255) / 100;
						changed = true;
					}

					// Быстрые пресеты для прицела отдачи
					DrawSectionHeader("4. Быстрые стили отдачи");
					float pBtnW = (ImGui::GetContentRegionAvail().x - 6.0f * scale) / 2.0f;
					if (ImGui::Button("Красная точка (CS2)", ImVec2(pBtnW, 24.0f * scale)))
					{
						g_Settings.recoil_style = 0;
						g_Settings.recoil_dot = true;
						g_Settings.recoil_dot_size = 3;
						g_Settings.recoil_outline = true;
						g_Settings.recoil_r = 255; g_Settings.recoil_g = 60; g_Settings.recoil_b = 60;
						changed = true;
					}
					ImGui::SameLine(0.0f, 6.0f * scale);
					if (ImGui::Button("Коралловый крестик", ImVec2(pBtnW, 24.0f * scale)))
					{
						g_Settings.recoil_style = 1;
						g_Settings.recoil_size = 4;
						g_Settings.recoil_gap = 2;
						g_Settings.recoil_thickness = 1;
						g_Settings.recoil_dot = false;
						g_Settings.recoil_outline = true;
						g_Settings.recoil_r = 255; g_Settings.recoil_g = 100; g_Settings.recoil_b = 75;
						changed = true;
					}
					if (ImGui::Button("Желтое кольцо", ImVec2(pBtnW, 24.0f * scale)))
					{
						g_Settings.recoil_style = 2;
						g_Settings.recoil_size = 4;
						g_Settings.recoil_gap = 3;
						g_Settings.recoil_thickness = 1;
						g_Settings.recoil_dot = true;
						g_Settings.recoil_dot_size = 2;
						g_Settings.recoil_outline = true;
						g_Settings.recoil_r = 255; g_Settings.recoil_g = 220; g_Settings.recoil_b = 0;
						changed = true;
					}
					ImGui::SameLine(0.0f, 6.0f * scale);
					if (ImGui::Button("Копия основного", ImVec2(pBtnW, 24.0f * scale)))
					{
						g_Settings.recoil_style = 3;
						g_Settings.recoil_r = 0; g_Settings.recoil_g = 240; g_Settings.recoil_b = 255;
						changed = true;
					}

					if (changed)
					{
						CrosshairGUI_SyncUIToCVars();
					}

					ImGui::EndTabItem();
				}

				// TAB 3: ПРЕСЕТЫ ИГРОКОВ И СТИЛЕЙ
				if (ImGui::BeginTabItem("Пресеты"))
				{
					ImGui::Spacing();
					ImGui::TextColored(ImVec4(0.00f, 0.82f, 1.00f, 1.00f), "Коллекция готовых прицелов:");
					ImGui::TextDisabled("Нажмите на любой стиль для мгновенного применения.");
					ImGui::Spacing();

					struct PresetItem { const char* title; const char* desc; int id; };
					PresetItem items[] = {
						{ "Classic CS 1.6", "Стандартный зеленый динамичный стиль (6 / 4 / 1)", 0 },
						{ "CS:GO / CS2 Clean", "Бирюзовый с тонкой обводкой (5 / 2 / 1)", 1 },
						{ "Точка (Red Dot)", "Красная пиксельная точка 3px без лучей", 2 },
						{ "s1mple (NAVI)", "Желтый компактный прицел с центральной точкой", 3 },
						{ "NiKo (G2)", "Сверхточный бирюзовый крестик без зазора", 4 },
						{ "ZywOo (Vitality)", "Компактный бирюзовый крестик для точной стрельбы", 5 },
						{ "Т-образный", "Зеленый T-Style без верхней риски для хедшотов", 6 },
						{ "Жирный (Heavy)", "Белый 2px с черным контуром для высокой видимости", 7 },
						{ "Scout / AWP Dot", "Прицел-точка для стрельбы без зума", 8 },
					};

					for (int i = 0; i < 9; i++)
					{
						ImGui::PushID(i);
						if (ImGui::Button(items[i].title, ImVec2(170.0f * scale, 28.0f * scale)))
						{
							CrosshairGUI_ApplyPreset(items[i].id);
						}
						ImGui::SameLine();
						ImGui::AlignTextToFramePadding();
						ImGui::TextDisabled("%s", items[i].desc);
						ImGui::PopID();
					}

					ImGui::EndTabItem();
				}

				// TAB 3: СЧЁТЧИК УРОНА (DAMAGE COUNTER)
				if (ImGui::BeginTabItem("Счётчик урона"))
				{
					bool changed = false;

					DrawSectionHeader("1. Основное");
					if (ImGui::Checkbox("Включить счётчик урона возле прицела", &g_Settings.dmg_enable)) changed = true;
					ImGui::SameLine(0, 16.0f * scale);
					if (ImGui::Button("Тестовый урон (Test Hit)", ImVec2(180.0f * scale, 24.0f * scale)))
					{
						int testDmg = (rand() % 65) + 15;
						int isHs = (rand() % 4 == 0) ? 1 : 0;
						if (isHs) testDmg = 100 + (rand() % 50);
						DamageIndicator_Add(testDmg, isHs);
					}

					float labelW = 140.0f * scale;

					// --- СТИЛЬ ШРИФТА ---
					DrawSectionHeader("2. Красивый шрифт и Размер");
					const char* fontNames[] = {
						"Bahnschrift (Современный киберспорт / CS2 & Valorant)",
						"Trebuchet Bold (Плавный игровой стиль)",
						"Segoe UI Bold (Аккуратный минимализм)",
						"Impact (Классический жирный боевой)",
						"Consolas (Моноширинный хай-тек)",
						"Arial Black (Классика)"
					};
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Шрифт текста:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##dmg_font", &g_Settings.dmg_font, fontNames, IM_ARRAYSIZE(fontNames))) changed = true;

					if (DrawSettingSlider("Размер шрифта", &g_Settings.dmg_size, 6, 28, "px", labelW)) changed = true;
					if (DrawSettingSlider("Время на экране", &g_Settings.dmg_duration, 5, 30, "x0.1s", labelW)) changed = true;

					// --- АНИМАЦИЯ И ПОЗИЦИЯ ---
					DrawSectionHeader("3. Анимация и Позиционирование");
					const char* animNames[] = {
						"Плавное всплытие вверх (Float Up)",
						"Подскок и всплытие вверх (Pop & Drift)",
						"Затухание на месте (Fade Out)",
						"Быстрое всплытие вверх (Fast Rise)"
					};
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Анимация цифр:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##dmg_anim", &g_Settings.dmg_anim, animNames, IM_ARRAYSIZE(animNames))) changed = true;

					const char* posNames[] = {
						"Справа по вертикальной оси (+Right X)",
						"Справа по вертикальной оси (+Right X)",
						"Справа от прицела (+Right)",
						"Слева от прицела (-Left)"
					};
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Позиция цифр:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##dmg_pos", &g_Settings.dmg_pos, posNames, IM_ARRAYSIZE(posNames))) changed = true;

					if (DrawSettingSlider("Дистанция от центра", &g_Settings.dmg_dist, 0, 50, "px", labelW)) changed = true;

					// --- ЭСТЕТИКА: ЦВЕТ, КОНТУР И ХИТМАРКЕР ---
					DrawSectionHeader("4. Эстетика: Цвета и Обводка");
					const char* colorModes[] = {
						"CS2 & Valorant (Белый / Янтарь / Коралл / Крит)",
						"Apex Legends (Неоновый киберпанк / Золото)",
						"Sunset Flame (Тёплый закатный градиент)",
						"Свой фиксированный цвет",
						"Радужный перелив (Chroma RGB)"
					};
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Цветовая схема:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##dmg_colmode", &g_Settings.dmg_color_mode, colorModes, IM_ARRAYSIZE(colorModes))) changed = true;

					if (g_Settings.dmg_color_mode == 3)
					{
						float customCol[3] = { g_Settings.dmg_custom_r / 255.0f, g_Settings.dmg_custom_g / 255.0f, g_Settings.dmg_custom_b / 255.0f };
						ImGui::AlignTextToFramePadding();
						ImGui::Text("Выбор цвета:");
						ImGui::SameLine(labelW);
						if (ImGui::ColorEdit3("##dmg_colpick", customCol, ImGuiColorEditFlags_NoInputs))
						{
							g_Settings.dmg_custom_r = (int)(customCol[0] * 255.0f + 0.5f);
							g_Settings.dmg_custom_g = (int)(customCol[1] * 255.0f + 0.5f);
							g_Settings.dmg_custom_b = (int)(customCol[2] * 255.0f + 0.5f);
							changed = true;
						}
					}

					const char* outlineNames[] = {
						"Без контура",
						"Мягкая объёмная тень (Drop Shadow)",
						"Премиальная 8-точечная обводка с тенью (Esports Outline)"
					};
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Обводка текста:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##dmg_outline", &g_Settings.dmg_outline, outlineNames, IM_ARRAYSIZE(outlineNames))) changed = true;

					if (ImGui::Checkbox("Показывать отметку 'CRIT' при попадании в голову", (bool*)&g_Settings.dmg_show_hs)) changed = true;

					const char* soundNames[] = { "Без звука", "Колокольчик попадания (Hit Ding)", "Звук попадания в тело (Hit Bodyshot)" };
					ImGui::AlignTextToFramePadding();
					ImGui::Text("Звук при попадании:");
					ImGui::SameLine(labelW);
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
					if (ImGui::Combo("##dmg_snd", &g_Settings.dmg_sound, soundNames, IM_ARRAYSIZE(soundNames))) changed = true;

					if (changed)
					{
						CrosshairGUI_SyncUIToCVars();
					}

					ImGui::Spacing();
					ImGui::Separator();
					ImGui::Spacing();
					if (ImGui::Button("Сохранить настройки урона в crosshair.cfg", ImVec2(ImGui::GetContentRegionAvail().x, 28.0f * scale)))
					{
						CrosshairGUI_SaveConfig();
					}

					ImGui::EndTabItem();
				}

				// TAB 4: ДОПОЛНИТЕЛЬНО
				if (ImGui::BeginTabItem("Дополнительно"))
				{
					bool changed = false;


					DrawSectionHeader("Клавиша открытия меню");
					char comboName[128];
					FormatKeyComboName(g_Settings.menu_key, g_Settings.menu_key_mods, comboName, sizeof(comboName));

					ImGui::AlignTextToFramePadding();
					ImGui::Text("Текущая клавиша:");
					ImGui::SameLine();

					if (g_bWaitingForKey)
					{
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.40f, 0.00f, 1.0f));
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.50f, 0.10f, 1.0f));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.75f, 0.35f, 0.00f, 1.0f));
						ImGui::Button("[ Нажмите клавишу или комбинацию... (ESC - отмена) ]", ImVec2(320.0f * scale, 28.0f * scale));
						ImGui::PopStyleColor(3);
					}
					else
					{
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.45f, 0.75f, 0.85f));
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.55f, 0.88f, 1.0f));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.00f, 0.38f, 0.65f, 1.0f));
						char btnLabel[160];
						snprintf(btnLabel, sizeof(btnLabel), "[ %s ]##bindBtn", comboName);
						if (ImGui::Button(btnLabel, ImVec2(200.0f * scale, 28.0f * scale)))
						{
							g_bWaitingForKey = true;
						}
						ImGui::PopStyleColor(3);

						ImGui::SameLine();
						if (ImGui::Button("По умолчанию (F4)", ImVec2(130.0f * scale, 28.0f * scale)))
						{
							g_Settings.menu_key = VK_F4;
							g_Settings.menu_key_mods = 0;
							CrosshairGUI_SyncUIToCVars();
							CrosshairGUI_SaveConfig();
						}
					}
					ImGui::TextDisabled("Поддерживаются любые одиночные клавиши, а также сочетания с Ctrl, Shift, Alt.");
					ImGui::Spacing();

					DrawSectionHeader("Особые режимы");
					if (ImGui::Checkbox("Прицел на снайперках (AWP / Scout без зума)", &g_Settings.sniper_crosshair)) changed = true;
					if (ImGui::Checkbox("Отображать от 1-го лица наблюдателя (Spectator)", &g_Settings.spectator)) changed = true;

					DrawSectionHeader("Режим отрисовки");
					if (ImGui::RadioButton("OpenGL 1.1 Direct", &g_Settings.render_mode, 0)) changed = true;
					ImGui::SameLine();
					if (ImGui::RadioButton("Engine FillRGBA", &g_Settings.render_mode, 1)) changed = true;
					ImGui::SameLine();
					if (ImGui::RadioButton("Оба (Рекомендуется)", &g_Settings.render_mode, 2)) changed = true;

					if (changed)
					{
						CrosshairGUI_SyncUIToCVars();
					}

					DrawSectionHeader("Управление конфигурацией");
					float cfgBtnW = 280.0f * scale;
					if (ImGui::Button("Сохранить в cstrike/crosshair.cfg", ImVec2(cfgBtnW, 28.0f * scale)))
					{
						CrosshairGUI_SaveConfig();
					}
					if (ImGui::Button("Загрузить из cstrike/crosshair.cfg", ImVec2(cfgBtnW, 28.0f * scale)))
					{
						CrosshairGUI_LoadConfig();
					}
					if (ImGui::Button("Сбросить все настройки по умолчанию", ImVec2(cfgBtnW, 28.0f * scale)))
					{
						CrosshairGUI_ResetDefaults();
					}

					DrawSectionHeader("Консольная строка для autoexec.cfg");
					char cmdStr[320];
					snprintf(cmdStr, sizeof(cmdStr), "ch_size %d; ch_gap %d; ch_thickness %d; ch_dot %d; ch_outline %d; ch_color \"%d %d %d\"; ch_alpha %d; ch_rainbow %d; ch_rainbow_speed %d; ch_menu_key %d; ch_menu_key_mods %d",
						g_Settings.size, g_Settings.gap, g_Settings.thickness, g_Settings.dot ? 1 : 0,
						g_Settings.outline ? 1 : 0, g_Settings.r, g_Settings.g, g_Settings.b, g_Settings.alpha,
						g_Settings.rainbow ? 1 : 0, g_Settings.rainbow_speed, g_Settings.menu_key, g_Settings.menu_key_mods);
					ImGui::InputText("##cmdCopy", cmdStr, sizeof(cmdStr), ImGuiInputTextFlags_ReadOnly);

					ImGui::EndTabItem();
				}

				// TAB 5: ИНТЕРФЕЙС (HUD)
				if (ImGui::BeginTabItem("Интерфейс (HUD)"))
				{
					// ================= GPU CAMERA VELOCITY MOTION BLUR =================
					DrawSectionHeader("Кинематографичный Motion Blur (GPU Шейдер)");
					ImGui::TextColored(ImVec4(0.45f, 0.88f, 1.0f, 1.0f), "Плавное размытие 3D-сцены на видеокарте при поворотах камеры (GLSL 1.20 + Temporal)");
					ImGui::Spacing();

					bool mbChanged = false;
					if (ImGui::Checkbox("Включить плавный Motion Blur при поворотах камеры вправо-влево", &g_Settings.mb_enable))
					{
						mbChanged = true;
					}

					if (g_Settings.mb_enable)
					{
						ImGui::Spacing();
						ImGui::TextDisabled("Быстрые профили (нажмите для применения и авто-проверки):");
						if (ImGui::Button("Киберспорт (Лёгкий)", ImVec2(165.0f * scale, 25.0f * scale)))
						{
							g_Settings.mb_strength = 65;
							g_Settings.mb_center_focus = 45;
							g_Settings.mb_deadzone = 12;
							g_Settings.mb_samples = 6;
							g_Settings.mb_half_res = true;
							g_Settings.mb_keep_weapon = true;
							mbChanged = true;
							MotionBlur_TriggerPreview(1.4f);
						}
						ImGui::SameLine();
						if (ImGui::Button("Приятный баланс (Рекомендуется)", ImVec2(235.0f * scale, 25.0f * scale)))
						{
							g_Settings.mb_strength = 100;
							g_Settings.mb_center_focus = 30;
							g_Settings.mb_deadzone = 6;
							g_Settings.mb_samples = 8;
							g_Settings.mb_half_res = true;
							g_Settings.mb_keep_weapon = true;
							mbChanged = true;
							MotionBlur_TriggerPreview(1.4f);
						}
						ImGui::SameLine();
						if (ImGui::Button("Киношный (Сильный)", ImVec2(165.0f * scale, 25.0f * scale)))
						{
							g_Settings.mb_strength = 155;
							g_Settings.mb_center_focus = 15;
							g_Settings.mb_deadzone = 2;
							g_Settings.mb_samples = 12;
							g_Settings.mb_half_res = true;
							g_Settings.mb_keep_weapon = true;
							mbChanged = true;
							MotionBlur_TriggerPreview(1.4f);
						}

						ImGui::Spacing();
						if (ImGui::SliderInt("Сила размытия (Strength)", &g_Settings.mb_strength, 10, 250, "%d%%"))
						{
							mbChanged = true;
							MotionBlur_TriggerPreview(0.45f);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Интенсивность смазывания при вращении камеры. 100%% — насыщенный приятный блюр, 150-200%% — сильный киношный шлейф.");

						if (ImGui::SliderInt("Чёткость в центре прицела (Фокус)", &g_Settings.mb_center_focus, 0, 100, "%d%%"))
						{
							mbChanged = true;
							MotionBlur_TriggerPreview(0.45f);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Сохраняет область вокруг прицела более чёткой для комфортной стрельбы (0%% — размывать весь экран одинаково).");

						if (ImGui::SliderInt("Порог плавности (Игнор микро-доводки)", &g_Settings.mb_deadzone, 0, 60, "%d град/с"))
						{
							mbChanged = true;
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("При медленной микро-доводке прицела размытие не мешает целиться, включаясь при поворотах камеры.");

						if (ImGui::SliderInt("Качество шейдера (Выборки GPU)", &g_Settings.mb_samples, 6, 16, "%d выборок"))
						{
							mbChanged = true;
							MotionBlur_TriggerPreview(0.45f);
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Количество билинейных сэмплов видеокарты с шумом Джименеса (IGN) + межкадровое накопление.");

						if (ImGui::Checkbox("Половинное разрешение размытия (Downsampling 2x, гладкий FPS)", &g_Settings.mb_half_res))
						{
							mbChanged = true;
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Выполняет размытие в буфере вдвое меньшего размера (в 4 раза меньше пикселей), устраняя микрофризы и эффект «расчёски» фреймтайма.");

						if (ImGui::Checkbox("Не размывать руки и оружие (Чёткий Viewmodel)", &g_Settings.mb_keep_weapon))
						{
							mbChanged = true;
						}
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("Размывает только 3D-мир вокруг, оставляя оружие и руки на переднем плане идеально резкими без двоения.");

						if (ImGui::Checkbox("Добавлять лёгкий оптический поток при быстром беге и стрейфах", &g_Settings.mb_movement))
						{
							mbChanged = true;
						}

						ImGui::Spacing();
						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.52f, 0.78f, 0.95f));
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.08f, 0.65f, 0.94f, 1.00f));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.04f, 0.40f, 0.62f, 1.00f));
						if (ImGui::Button("▶ Тест Motion Blur (Покрутить камерой вправо-влево 1.8 сек)", ImVec2(410.0f * scale, 30.0f * scale)))
						{
							CrosshairGUI_SyncUIToCVars();
							MotionBlur_TriggerPreview(1.8f);
						}
						ImGui::PopStyleColor(3);
						ImGui::TextDisabled("При нажатии меню станет полупрозрачным, а камера плавно повернётся влево-вправо.");
					}

					if (mbChanged)
					{
						CrosshairGUI_SyncUIToCVars();
					}

					ImGui::Spacing();
					DrawSectionHeader("Настройка положения элементов HUD");

					cvar_t* cvarOffset = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_ammo_offset_x") : NULL;
					cvar_t* cvarEnable = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_enable") : NULL;
					cvar_t* cvarHideDef = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_hide_default") : NULL;
					cvar_t* cvarMenuOver = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_menu_override") : NULL;
					cvar_t* cvarScale = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_scale") : NULL;


					if (cvarOffset || cvarEnable)
					{
						ImGui::TextColored(ImVec4(1.0f, 0.68f, 0.79f, 1.0f), "Кастомный HUD (Valorant Candy Style)");
						ImGui::Spacing();

						// Toggles
						if (cvarEnable)
						{
							if (ImGui::Checkbox("Включить кастомный HUD", &g_Settings.hud_enable))
							{
								gEngfuncs.Cvar_SetValue("vh_enable", g_Settings.hud_enable ? 1.0f : 0.0f);
							}
						}

						if (cvarHideDef)
						{
							if (ImGui::Checkbox("Скрыть дефолтные цифры здоровья и патронов CS 1.6", &g_Settings.hud_hide_default))
							{
								gEngfuncs.Cvar_SetValue("vh_hide_default", g_Settings.hud_hide_default ? 1.0f : 0.0f);
							}
						}

						if (cvarMenuOver)
						{
							if (ImGui::Checkbox("Показывать боковые меню модов (AMXX / CSDM под цифрами 1-9)", &g_Settings.hud_menu_override))
							{
								gEngfuncs.Cvar_SetValue("vh_menu_override", g_Settings.hud_menu_override ? 1.0f : 0.0f);
							}
						}

						ImGui::Spacing();
						DrawSectionHeader("1. Лента убийств (Valorant Killfeed 1:1)");

						cvar_t* cvarKF = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed") : NULL;
						cvar_t* cvarKFAvatars = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_avatars") : NULL;
						cvar_t* cvarKFStreaks = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_streaks") : NULL;
						cvar_t* cvarKFMe = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_me_name") : NULL;
						cvar_t* cvarKFTime = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_time") : NULL;
						cvar_t* cvarKFMax = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_max") : NULL;

						if (cvarKF)
						{
							if (ImGui::Checkbox("Включить киллфид Valorant (Шеврон '>' со срезами)", &g_Settings.hud_killfeed))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed", g_Settings.hud_killfeed ? 1.0f : 0.0f);
							}
						}

						if (cvarKFAvatars)
						{
							if (ImGui::Checkbox("Аватары профиля Steam (для ботов поле пустое)", &g_Settings.hud_killfeed_avatars))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed_avatars", g_Settings.hud_killfeed_avatars ? 1.0f : 0.0f);
							}
						}

						if (cvarKFStreaks)
						{
							if (ImGui::Checkbox("Огненный бэйдж серии убийств слева (II, III, IV, ACE)", &g_Settings.hud_killfeed_streaks))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed_streaks", g_Settings.hud_killfeed_streaks ? 1.0f : 0.0f);
							}
						}

						if (cvarKFMe)
						{
							if (ImGui::Checkbox("Лаймовая сужающаяся рамка и имя 'Me' для своих фрагов", &g_Settings.hud_killfeed_me_name))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed_me_name", g_Settings.hud_killfeed_me_name ? 1.0f : 0.0f);
							}
						}

						cvar_t* cvarKFAlpha = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_killfeed_alpha") : NULL;
						if (cvarKFAlpha)
						{
							if (ImGui::SliderFloat("Прозрачность фона киллфида", &g_Settings.hud_killfeed_alpha, 40.0f, 255.0f, "%.0f"))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed_alpha", g_Settings.hud_killfeed_alpha);
							}
						}

						if (cvarKFTime)
						{
							if (ImGui::SliderFloat("Длительность показа строк", &g_Settings.hud_killfeed_time, 2.0f, 10.0f, "%.1f сек"))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed_time", g_Settings.hud_killfeed_time);
							}
						}

						if (cvarKFMax)
						{
							if (ImGui::SliderFloat("Максимум строк киллфида", &g_Settings.hud_killfeed_max, 3.0f, 8.0f, "%.0f строк"))
							{
								gEngfuncs.Cvar_SetValue("vh_killfeed_max", g_Settings.hud_killfeed_max);
							}
						}

						ImGui::Spacing();
						if (ImGui::Button("Тест: Обычное убийство", ImVec2(180.0f * scale, 26.0f * scale)))
						{
							gEngfuncs.pfnClientCmd("vh_test_kill\n");
						}
						ImGui::SameLine();
						if (ImGui::Button("Тест: Серия убийств (IV)", ImVec2(200.0f * scale, 26.0f * scale)))
						{
							gEngfuncs.pfnClientCmd("vh_test_kill_streak\n");
						}

						ImGui::Spacing();
						DrawSectionHeader("2. Боевая сводка после смерти (Combat Report)");

						cvar_t* cvarCR = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_combatreport") : NULL;
						cvar_t* cvarCRTime = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_combatreport_time") : NULL;
						cvar_t* cvarCRY = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_combatreport_pos_y") : NULL;
						cvar_t* cvarCREnemyHP = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("vh_combatreport_show_enemy_hp") : NULL;

						if (cvarCR)
						{
							if (ImGui::Checkbox("Включить карточку Combat Report после смерти", &g_Settings.hud_combatreport))
							{
								gEngfuncs.Cvar_SetValue("vh_combatreport", g_Settings.hud_combatreport ? 1.0f : 0.0f);
							}
						}

						if (cvarCREnemyHP)
						{
							if (ImGui::Checkbox("Показывать мини-бар и число оставшегося HP врага", &g_Settings.hud_combatreport_show_enemy_hp))
							{
								gEngfuncs.Cvar_SetValue("vh_combatreport_show_enemy_hp", g_Settings.hud_combatreport_show_enemy_hp ? 1.0f : 0.0f);
							}
						}

						if (cvarCRTime)
						{
							if (ImGui::SliderFloat("Время показа сводки", &g_Settings.hud_combatreport_time, 2.0f, 10.0f, "%.1f сек"))
							{
								gEngfuncs.Cvar_SetValue("vh_combatreport_time", g_Settings.hud_combatreport_time);
							}
						}

						if (cvarCRY)
						{
							if (ImGui::SliderFloat("Смещение сводки по вертикали (Y)", &g_Settings.hud_combatreport_pos_y, -200.0f, 200.0f, "%.0f px"))
							{
								gEngfuncs.Cvar_SetValue("vh_combatreport_pos_y", g_Settings.hud_combatreport_pos_y);
							}
						}

						ImGui::Spacing();
						if (ImGui::Button("Тест: Показать карточку урона", ImVec2(240.0f * scale, 26.0f * scale)))
						{
							gEngfuncs.pfnClientCmd("vh_test_report\n");
						}

						ImGui::Spacing();
						DrawSectionHeader("3. Позиционирование правого блока (Оружие / Патроны)");
						ImGui::TextWrapped("Сдвиг правого угла интерфейса влево по оси X, чтобы он не перекрывал график фреймтайма:");

						if (ImGui::SliderFloat("Смещение влево (X)", &g_Settings.hud_ammo_offset_x, 0.0f, 600.0f, "%.0f px"))
						{
							gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", g_Settings.hud_ammo_offset_x);
						}

						ImGui::Spacing();
						if (ImGui::Button("По умолчанию (0 px)", ImVec2(150.0f * scale, 26.0f * scale)))
						{
							g_Settings.hud_ammo_offset_x = 0.0f;
							gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", 0.0f);
						}
						ImGui::SameLine();
						if (ImGui::Button("Левее графика фреймтайма (280 px)", ImVec2(230.0f * scale, 26.0f * scale)))
						{
							g_Settings.hud_ammo_offset_x = 280.0f;
							gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", 280.0f);
						}
						ImGui::SameLine();
						if (ImGui::Button("Широкий отступ (350 px)", ImVec2(170.0f * scale, 26.0f * scale)))
						{
							g_Settings.hud_ammo_offset_x = 350.0f;
							gEngfuncs.Cvar_SetValue("vh_ammo_offset_x", 350.0f);
						}

						ImGui::Spacing();
						DrawSectionHeader("4. Масштаб интерфейса");
						if (ImGui::SliderFloat("Масштаб HUD", &g_Settings.hud_scale, 0.6f, 2.0f, "%.2fx"))
						{
							gEngfuncs.Cvar_SetValue("vh_scale", g_Settings.hud_scale);
						}

						ImGui::Spacing();
						if (ImGui::Button("По умолчанию (1.00x)", ImVec2(160.0f * scale, 26.0f * scale)))
						{
							g_Settings.hud_scale = 1.0f;
							gEngfuncs.Cvar_SetValue("vh_scale", 1.0f);
						}
						ImGui::SameLine();
						if (ImGui::Button("Крупный (1.25x)", ImVec2(140.0f * scale, 26.0f * scale)))
						{
							g_Settings.hud_scale = 1.25f;
							gEngfuncs.Cvar_SetValue("vh_scale", 1.25f);
						}
						ImGui::SameLine();
						if (ImGui::Button("Компактный (0.85x)", ImVec2(150.0f * scale, 26.0f * scale)))
						{
							g_Settings.hud_scale = 0.85f;
							gEngfuncs.Cvar_SetValue("vh_scale", 0.85f);
						}

						ImGui::Spacing();
						ImGui::Separator();
						ImGui::Spacing();

						ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.55f, 0.40f, 0.90f));
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.08f, 0.70f, 0.50f, 1.00f));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.03f, 0.42f, 0.30f, 1.00f));
						if (ImGui::Button("💾 Сохранить настройки интерфейса", ImVec2(320.0f * scale, 30.0f * scale)))
						{
							CrosshairGUI_SaveConfig();
						}
						ImGui::PopStyleColor(3);

						ImGui::Spacing();
						ImGui::TextDisabled("Быстрый вызов полного меню оформления HUD: клавиша [F6] или 'vh_menu'");
					}
					else
					{
						ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Плагин valorant_hud.dll не обнаружен в памяти.");
						ImGui::TextDisabled("Убедитесь, что valorant_hud.dll указан в cstrike/metahook/configs/plugins.lst");
					}

					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}
		}
		ImGui::EndChild();

		ImGui::SameLine();

		// ================= RIGHT COLUMN: HERO LIVE PREVIEW =================
		ImGui::BeginChild("RightPreviewPanel", ImVec2(rightColW, 0), true, ImGuiWindowFlags_NoScrollbar);
		{
			// Preview Header
			if (g_pFontBold) ImGui::PushFont(g_pFontBold);
			ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "ПРЕДПРОСМОТР");
			if (g_pFontBold) ImGui::PopFont();
			ImGui::Separator();

			// Scaled Preview Canvas
			float canvasW = rightColW - (20.0f * scale);
			float canvasH = canvasW * 0.88f;
			DrawLivePreviewCanvas(ImVec2(canvasW, canvasH));

			// Background Switcher Buttons
			float bgBtnW = (canvasW - (9.0f * scale)) / 4.0f;
			const char* bgNames[] = { "Тёмный", "Dust II", "Небо", "Сетка" };
			for (int b = 0; b < 4; b++)
			{
				bool isCurBg = (g_iPreviewBgType == b);
				if (isCurBg)
				{
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.48f, 0.78f, 1.00f));
					ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.00f, 0.85f, 1.00f, 1.00f));
				}
				if (ImGui::Button(bgNames[b], ImVec2(bgBtnW, 24.0f * scale)))
				{
					g_iPreviewBgType = b;
				}
				if (isCurBg)
				{
					ImGui::PopStyleColor(2);
				}
				if (b < 3) ImGui::SameLine(0, 3.0f * scale);
			}

			ImGui::Checkbox("Направляющие оси", &g_bShowPreviewGuides);

			// Live info summary
			int totalSpan = (g_Settings.gap + g_Settings.size) * 2;
			ImGui::TextDisabled("Радиус: %d px | Зазор: %d px | Толщ: %d px", totalSpan, g_Settings.gap, g_Settings.thickness);
			if (g_Settings.rainbow)
			{
				ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.95f, 1.0f), "Цвет: Радужный RGB (%d%%)", g_Settings.rainbow_speed);
			}
			else
			{
				ImGui::TextDisabled("Цвет: RGB(%d, %d, %d) | %d%%", g_Settings.r, g_Settings.g, g_Settings.b, (int)(g_Settings.alpha * 100 / 255));
			}

			// Quick presets bar
			ImGui::Spacing();
			ImGui::TextColored(ImVec4(0.70f, 0.85f, 1.00f, 1.00f), "Быстрый стиль:");
			float qpW = (canvasW - (12.0f * scale)) / 4.0f;
			if (ImGui::Button("1.6", ImVec2(qpW, 22.0f * scale))) { CrosshairGUI_ApplyPreset(0); }
			ImGui::SameLine(0, 4.0f * scale);
			if (ImGui::Button("CS2", ImVec2(qpW, 22.0f * scale))) { CrosshairGUI_ApplyPreset(1); }
			ImGui::SameLine(0, 4.0f * scale);
			if (ImGui::Button("s1mple", ImVec2(qpW, 22.0f * scale))) { CrosshairGUI_ApplyPreset(3); }
			ImGui::SameLine(0, 4.0f * scale);
			if (ImGui::Button("Точка", ImVec2(qpW, 22.0f * scale))) { CrosshairGUI_ApplyPreset(2); }

			// Bottom Action Buttons
			ImGui::Spacing();
			float actW = (canvasW - (6.0f * scale)) * 0.5f;
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.55f, 0.40f, 0.90f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.08f, 0.70f, 0.50f, 1.00f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.04f, 0.45f, 0.35f, 1.00f));
			if (ImGui::Button("Сохранить", ImVec2(actW, 30.0f * scale)))
			{
				CrosshairGUI_SaveConfig();
			}
			ImGui::PopStyleColor(3);

			ImGui::SameLine();
			if (ImGui::Button("Закрыть", ImVec2(actW, 30.0f * scale)))
			{
				CrosshairGUI_SyncUIToCVars();
				CrosshairGUI_Close();
			}
		}
		ImGui::EndChild();
	}
	ImGui::End();

	if (!g_bMenuOpen)
	{
		g_bMenuOpen = true;
		CrosshairGUI_Close();
	}

	if (mbPreviewActive)
	{
		ImGui::PopStyleVar();
	}
}

// Render callback inside HUD_Redraw
void CrosshairGUI_Render(float flTime)
{
	if (!g_bMenuOpen)
		return;

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	// Calculate DPI scaling factor
	float scale = 1.0f;
	if (scrinfo.iHeight >= 2000)
		scale = 2.0f;        // 4K (3840x2160)
	else if (scrinfo.iHeight >= 1500)
		scale = 1.65f;       // 3K (2880x1800, 3200x1800)
	else if (scrinfo.iHeight >= 1300)
		scale = 1.35f;       // 2K / 1440p (2560x1440)
	else if (scrinfo.iHeight >= 1000)
		scale = 1.15f;       // 1080p
	else
		scale = 1.0f;

	if (!g_bImGuiInitialized)
	{
		g_hGameWnd = FindGameWindow();
		if (g_hGameWnd)
		{
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			SetupModernTheme(scale);
			ImGui_ImplWin32_Init(g_hGameWnd);
			ImGui_ImplOpenGL2_Init();
			LoadHighResFonts(scale);

			g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)Crosshair_WndProc);
			g_bImGuiInitialized = true;
			g_flCurrentScale = scale;
		}
		else
		{
			return;
		}
	}
	else if (g_flCurrentScale != scale)
	{
		g_flCurrentScale = scale;
		SetupModernTheme(scale);
		LoadHighResFonts(scale);
	}

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);

	static float s_flLastTime = 0.0f;
	if (s_flLastTime > 0.0f && flTime > s_flLastTime)
		io.DeltaTime = flTime - s_flLastTime;
	else
		io.DeltaTime = 1.0f / 60.0f;
	s_flLastTime = flTime;

	// Keep mouse position synchronized with game window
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

	RenderCrosshairWindow(scrinfo.iWidth, scrinfo.iHeight, scale);

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}

// ========================================================
// FLOATING DAMAGE INDICATOR SYSTEM
// ========================================================
struct ActiveDamageText
{
	int damage;
	int isHeadshot;
	float spawnTime;
	float duration;
	float startX;
	float startY;
	float velX;
	float velY;
};

#define MAX_ACTIVE_DMG 32
static ActiveDamageText g_ActiveDamage[MAX_ACTIVE_DMG];
static int g_iActiveDamageCount = 0;
static float s_flLastDmgHitTime = -999.0f;
static int s_iLastDmgHitValue = 0;
static float s_flLastDmgRenderTime = -1.0f;

void DamageIndicator_Clear(void)
{
	g_iActiveDamageCount = 0;
	s_flLastDmgHitTime = -999.0f;
	s_iLastDmgHitValue = 0;
	s_flLastDmgRenderTime = -1.0f;
}

static void DamageIndicator_SyncCVars(void)
{
	static cvar_t *c_dmg_enable = NULL;
	static cvar_t *c_dmg_font = NULL;
	static cvar_t *c_dmg_size = NULL;
	static cvar_t *c_dmg_duration = NULL;
	static cvar_t *c_dmg_anim = NULL;
	static cvar_t *c_dmg_pos = NULL;
	static cvar_t *c_dmg_color_mode = NULL;
	static cvar_t *c_dmg_custom_r = NULL;
	static cvar_t *c_dmg_custom_g = NULL;
	static cvar_t *c_dmg_custom_b = NULL;
	static cvar_t *c_dmg_show_hs = NULL;
	static cvar_t *c_dmg_outline = NULL;
	static cvar_t *c_dmg_sound = NULL;
	static cvar_t *c_dmg_dist = NULL;

	if (!c_dmg_enable) c_dmg_enable = gEngfuncs.pfnGetCvarPointer("ch_dmg_enable");
	if (!c_dmg_font) c_dmg_font = gEngfuncs.pfnGetCvarPointer("ch_dmg_font");
	if (!c_dmg_size) c_dmg_size = gEngfuncs.pfnGetCvarPointer("ch_dmg_size");
	if (!c_dmg_duration) c_dmg_duration = gEngfuncs.pfnGetCvarPointer("ch_dmg_duration");
	if (!c_dmg_anim) c_dmg_anim = gEngfuncs.pfnGetCvarPointer("ch_dmg_anim");
	if (!c_dmg_pos) c_dmg_pos = gEngfuncs.pfnGetCvarPointer("ch_dmg_pos");
	if (!c_dmg_color_mode) c_dmg_color_mode = gEngfuncs.pfnGetCvarPointer("ch_dmg_color_mode");
	if (!c_dmg_custom_r) c_dmg_custom_r = gEngfuncs.pfnGetCvarPointer("ch_dmg_custom_r");
	if (!c_dmg_custom_g) c_dmg_custom_g = gEngfuncs.pfnGetCvarPointer("ch_dmg_custom_g");
	if (!c_dmg_custom_b) c_dmg_custom_b = gEngfuncs.pfnGetCvarPointer("ch_dmg_custom_b");
	if (!c_dmg_show_hs) c_dmg_show_hs = gEngfuncs.pfnGetCvarPointer("ch_dmg_show_hs");
	if (!c_dmg_outline) c_dmg_outline = gEngfuncs.pfnGetCvarPointer("ch_dmg_outline");
	if (!c_dmg_sound) c_dmg_sound = gEngfuncs.pfnGetCvarPointer("ch_dmg_sound");
	if (!c_dmg_dist) c_dmg_dist = gEngfuncs.pfnGetCvarPointer("ch_dmg_dist");

	if (c_dmg_enable) g_Settings.dmg_enable = (c_dmg_enable->value > 0.0f);
	if (c_dmg_font) g_Settings.dmg_font = (int)c_dmg_font->value;
	if (c_dmg_size) g_Settings.dmg_size = (int)c_dmg_size->value;
	if (c_dmg_duration) g_Settings.dmg_duration = (int)c_dmg_duration->value;
	if (c_dmg_anim) g_Settings.dmg_anim = (int)c_dmg_anim->value;
	if (c_dmg_pos) g_Settings.dmg_pos = (int)c_dmg_pos->value;
	if (c_dmg_color_mode) g_Settings.dmg_color_mode = (int)c_dmg_color_mode->value;
	if (c_dmg_custom_r) g_Settings.dmg_custom_r = (int)c_dmg_custom_r->value;
	if (c_dmg_custom_g) g_Settings.dmg_custom_g = (int)c_dmg_custom_g->value;
	if (c_dmg_custom_b) g_Settings.dmg_custom_b = (int)c_dmg_custom_b->value;
	if (c_dmg_show_hs) g_Settings.dmg_show_hs = (int)c_dmg_show_hs->value;
	if (c_dmg_outline) g_Settings.dmg_outline = (int)c_dmg_outline->value;
	if (c_dmg_sound) g_Settings.dmg_sound = (int)c_dmg_sound->value;
	if (c_dmg_dist) g_Settings.dmg_dist = (int)c_dmg_dist->value;
}

void DamageIndicator_Add(int damage, int isHeadshot)
{
	DamageIndicator_SyncCVars();
	if (!g_Settings.dmg_enable || damage <= 0)
		return;

	// Prevent duplicate notifications from multiple hooks within 150ms
	float curTime = (float)gEngfuncs.GetClientTime();
	if ((s_flLastDmgHitTime > -900.0f && curTime < s_flLastDmgHitTime - 0.1f) ||
	    (s_flLastDmgRenderTime >= 0.0f && curTime < s_flLastDmgRenderTime - 0.1f))
	{
		DamageIndicator_Clear();
	}
	if (damage == s_iLastDmgHitValue && fabsf(curTime - s_flLastDmgHitTime) < 0.15f)
	{
		return;
	}
	s_flLastDmgHitTime = curTime;
	s_iLastDmgHitValue = damage;

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);
	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	float cx = (float)(scrinfo.iWidth / 2);
	float cy = (float)(scrinfo.iHeight / 2);

	// Sound effect
	if (g_Settings.dmg_sound == 1)
	{
		gEngfuncs.pfnPlaySoundByName("buttons/bell1.wav", 0.9f);
	}
	else if (g_Settings.dmg_sound == 2)
	{
		gEngfuncs.pfnPlaySoundByName("weapons/ric_metal-1.wav", 0.8f);
	}

	static int s_iHitIndex = 0;
	s_iHitIndex++;

	// Position calculation along a single clean vertical track (one X axis)
	float dist = (float)g_Settings.dmg_dist * g_flCurrentScale;

	// In single X axis mode, numbers appear right beside the crosshair (default right side or configured)
	// Side selection: 1 = Right of crosshair, -1 = Left of crosshair
	int side = (g_Settings.dmg_pos == 3) ? -1 : 1;
	if (g_Settings.dmg_pos == 0) // Alternating or single side: user requested "по одной оси X"
	{
		side = 1; // Clean single X axis on the right side of the crosshair
	}

	float sx = cx;
	if (side > 0)
	{
		sx = cx + dist;
	}
	else
	{
		// Left side: placed to the left of the crosshair center
		float approxWidth = 26.0f * g_flCurrentScale;
		sx = cx - dist - approxWidth;
	}

	// Height centered or slight vertical stagger if multiple rapid hits occur
	// Scale offsets and movement proportionally to font size so small fonts have subtle, elegant animations
	float fontRel = (float)g_Settings.dmg_size / 22.0f;
	if (fontRel < 0.40f) fontRel = 0.40f;
	if (fontRel > 1.50f) fontRel = 1.50f;

	int vertSlot = (s_iHitIndex % 3) - 1;
	float vertOffset = (float)(vertSlot * 10) * g_flCurrentScale * fontRel;
	float sy = cy - ((float)g_Settings.dmg_size * 0.5f * g_flCurrentScale) + vertOffset;

	// Pure vertical float along the exact same X coordinate (velX = 0)
	// Base rise speed scaled to font size
	float baseRise = 35.0f * fontRel * g_flCurrentScale;
	float vx = 0.0f;
	float vy = -baseRise;

	if (g_Settings.dmg_anim == 0) // Float Up
	{
		vy = -40.0f * fontRel * g_flCurrentScale;
	}
	else if (g_Settings.dmg_anim == 1) // Pop & Upward Drift
	{
		vy = -50.0f * fontRel * g_flCurrentScale;
	}
	else if (g_Settings.dmg_anim == 2) // Fade Out in place
	{
		vy = -8.0f * fontRel * g_flCurrentScale;
	}
	else if (g_Settings.dmg_anim == 3) // Fast Float Up
	{
		vy = -65.0f * fontRel * g_flCurrentScale;
	}

	float dur = (float)g_Settings.dmg_duration * 0.1f;
	if (dur < 0.3f) dur = 0.3f;

	if (g_iActiveDamageCount < MAX_ACTIVE_DMG)
	{
		g_ActiveDamage[g_iActiveDamageCount].damage = damage;
		g_ActiveDamage[g_iActiveDamageCount].isHeadshot = isHeadshot;
		g_ActiveDamage[g_iActiveDamageCount].spawnTime = (float)gEngfuncs.GetClientTime();
		g_ActiveDamage[g_iActiveDamageCount].duration = dur;
		g_ActiveDamage[g_iActiveDamageCount].startX = sx;
		g_ActiveDamage[g_iActiveDamageCount].startY = sy;
		g_ActiveDamage[g_iActiveDamageCount].velX = vx;
		g_ActiveDamage[g_iActiveDamageCount].velY = vy;
		g_iActiveDamageCount++;
	}
	else
	{
		// Shift array to make room for newest hit
		for (int i = 0; i < MAX_ACTIVE_DMG - 1; i++)
			g_ActiveDamage[i] = g_ActiveDamage[i + 1];

		g_ActiveDamage[MAX_ACTIVE_DMG - 1].damage = damage;
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].isHeadshot = isHeadshot;
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].spawnTime = (float)gEngfuncs.GetClientTime();
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].duration = dur;
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].startX = sx;
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].startY = sy;
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].velX = vx;
		g_ActiveDamage[MAX_ACTIVE_DMG - 1].velY = vy;
	}
}

void DamageIndicator_Render(float time)
{
	DamageIndicator_SyncCVars();
	if (!g_Settings.dmg_enable)
	{
		if (g_iActiveDamageCount > 0)
			DamageIndicator_Clear();
		return;
	}

	// Clear stale damage numbers immediately if client time jumped backwards (demo seek/rewind/restart)
	if (s_flLastDmgRenderTime >= 0.0f && time < s_flLastDmgRenderTime - 0.1f)
	{
		DamageIndicator_Clear();
		s_flLastDmgRenderTime = time;
		return;
	}
	s_flLastDmgRenderTime = time;

	if (g_iActiveDamageCount <= 0)
		return;

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);
	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	ImFont* pFont = GetDamageFont(g_Settings.dmg_font);
	float baseFontSize = (float)g_Settings.dmg_size * g_flCurrentScale;

	// Begin standalone background ImGui canvas overlay
	ImGui_ImplOpenGL2_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	ImDrawList* drawList = ImGui::GetBackgroundDrawList();

	int activeCount = 0;
	for (int i = 0; i < g_iActiveDamageCount; i++)
	{
		ActiveDamageText* dmg = &g_ActiveDamage[i];
		float age = time - dmg->spawnTime;
		if (age < -0.25f || age >= dmg->duration)
			continue; // Expired or spawned in the future relative to rewound demo time
		if (age < 0.0f) age = 0.0f;

		float t = age / dmg->duration; // 0.0 -> 1.0

		// Position trajectory: strictly fixed X axis and smooth upward float along Y
		float curX = dmg->startX;
		float curY = dmg->startY + (dmg->velY * age);

		// Initial punch scale (first 12% of duration, scaled down for smaller fonts)
		float popScale = 1.0f;
		if (age < 0.12f)
		{
			float fontRel = (float)g_Settings.dmg_size / 22.0f;
			if (fontRel < 0.40f) fontRel = 0.40f;
			if (fontRel > 1.50f) fontRel = 1.50f;
			float maxPop = 0.20f * fontRel;
			popScale = 1.0f + ((0.12f - age) / 0.12f) * maxPop;
		}

		// Fade out alpha at last 35% of duration
		float alphaFactor = 1.0f;
		if (t > 0.65f)
		{
			alphaFactor = 1.0f - ((t - 0.65f) / 0.35f);
		}
		int alpha = (int)(alphaFactor * 255.0f);
		if (alpha < 0) alpha = 0;
		if (alpha > 255) alpha = 255;

		// Text formatting
		char textBuf[64];
		if (dmg->isHeadshot && g_Settings.dmg_show_hs)
		{
			snprintf(textBuf, sizeof(textBuf), "CRIT %d", dmg->damage);
		}
		else
		{
			snprintf(textBuf, sizeof(textBuf), "%d", dmg->damage);
		}

		// Modern aesthetic color calculation
		int r = 255, g = 255, b = 255;
		GetDamageColor(dmg->damage, dmg->isHeadshot, g_Settings.dmg_color_mode, time, r, g, b);

		ImU32 textColor = IM_COL32(r, g, b, alpha);
		float finalFontSize = baseFontSize * popScale;

		// Draw smooth outline / shadow
		DrawOutlinedText(drawList, pFont, finalFontSize, ImVec2(curX, curY), textColor, g_Settings.dmg_outline, alpha, g_flCurrentScale, textBuf);

		// Compact keeping active array clean
		if (activeCount != i)
		{
			g_ActiveDamage[activeCount] = g_ActiveDamage[i];
		}
		activeCount++;
	}

	g_iActiveDamageCount = activeCount;

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}

