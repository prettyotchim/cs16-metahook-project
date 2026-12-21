#include "frametime.h"
#include "plugins.h"
#include <cvardef.h>
#include <usercmd.h>
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_opengl2.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// CVars
static cvar_t *ft_enable = NULL;
static cvar_t *ft_width = NULL;
static cvar_t *ft_height = NULL;
static cvar_t *ft_margin_x = NULL;
static cvar_t *ft_margin_y = NULL;
static cvar_t *ft_max_fps = NULL;        // 0 = auto-detect from fps_max engine cvar, or manual
static cvar_t *ft_min_fps = NULL;        // 0 by default (bottom = 0 FPS)
static cvar_t *ft_bg_alpha = NULL;       // Clean translucent glass background
static cvar_t *ft_line_thick = NULL;
static cvar_t *ft_show_text = NULL;
static cvar_t *ft_mode = NULL;           // 0 = FPS graph (Top=Max FPS, Bottom=0, straight line unless drop), 1 = Frametime ms
static cvar_t *ft_color_mode = NULL;     // 0 = Adaptive (Green -> Yellow -> Red on drops), 1 = CS2 Neon Cyan
static cvar_t *ft_show_target_lines = NULL; // 1 = Draw reference lines for 100, 60, 30 FPS
static cvar_t *ft_smooth = NULL;         // 0 = Raw 1-frame, 1 = Light (4 frames), 2 = Smooth (8 frames, default), 3 = Calm (16 frames)
static cvar_t *g_pCvarFpsMax = NULL;     // Cached pointer to engine fps_max
static bool    g_bTimerPeriodSet = false;

// Ring buffer of sampled frame FPS values
#define FT_HISTORY_CAPACITY 512
static float g_HistoryFPS[FT_HISTORY_CAPACITY] = { 0 };
static float g_HistoryRawFPS[FT_HISTORY_CAPACITY] = { 0 };
static float g_HistoryMS[FT_HISTORY_CAPACITY] = { 0 };
static int g_HistoryCount = 0;
static int g_HistoryHead = 0;

// High-resolution timing
static LARGE_INTEGER g_TimerFrequency = { 0 };
static LARGE_INTEGER g_LastCounter = { 0 };
static bool g_bTimerInit = false;

// Statistics
static float g_InstantFPS = 0.0f;
static float g_SmoothFPS = 0.0f;
static float g_InstantMS = 0.0f;
static float g_SmoothMS = 0.0f;
static float g_MinFPSInWindow = 0.0f;
static float g_MaxFPSInWindow = 0.0f;

// ImGui state
static bool g_bImGuiInitialized = false;
static ImGuiContext* g_pImGuiContext = NULL;
static HWND g_hGameWnd = NULL;
static WNDPROC g_pfnOrigWndProc = NULL;
static ImFont* g_pFontRegular = NULL;
static ImFont* g_pFontSmall = NULL;
static ImFont* g_pFontBold = NULL;
static float g_flCurrentScale = 1.0f;
static bool g_bMenuOpen = false;

static HWND FindGameWindow(void)
{
	HWND hWnd = FindWindowA("Valve001", NULL);
	if (hWnd) return hWnd;
	hWnd = FindWindowA("Half-Life", NULL);
	if (hWnd) return hWnd;
	return GetActiveWindow();
}

static LRESULT CALLBACK Frametime_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (g_pImGuiContext)
		ImGui::SetCurrentContext(g_pImGuiContext);

	if (g_bMenuOpen)
	{
		if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
			return 1;

		if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			if (wParam == VK_ESCAPE || wParam == VK_F6)
			{
				Frametime_ToggleMenu();
				return 1;
			}
		}

		if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)
			return 1;
	}
	else
	{
		if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			if (wParam == VK_F6)
			{
				Frametime_ToggleMenu();
				return 0;
			}
		}
	}

	if (g_pfnOrigWndProc && g_pfnOrigWndProc != (WNDPROC)Frametime_WndProc)
		return CallWindowProc(g_pfnOrigWndProc, hWnd, msg, wParam, lParam);

	return DefWindowProc(hWnd, msg, wParam, lParam);
}

static void LoadHighResFonts(float scale)
{
	ImGuiIO& io = ImGui::GetIO();
	io.Fonts->Clear();

	ImFontConfig config;
	config.OversampleH = 2;
	config.OversampleV = 2;
	config.PixelSnapH = true;

	float regularSize = 13.0f * scale;
	float smallSize = 11.0f * scale;
	float boldSize = 14.0f * scale;

	g_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", regularSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontRegular)
		g_pFontRegular = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", regularSize, &config, io.Fonts->GetGlyphRangesCyrillic());

	g_pFontBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", boldSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontBold)
		g_pFontBold = g_pFontRegular;

	g_pFontSmall = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", smallSize, &config, io.Fonts->GetGlyphRangesCyrillic());
	if (!g_pFontSmall)
		g_pFontSmall = g_pFontRegular;

	io.Fonts->Build();
}

static cvar_t* RegisterCVar(const char* name, const char* defaultValue, int flags)
{
	cvar_t* pCvar = gEngfuncs.pfnGetCvarPointer(name);
	if (!pCvar)
	{
		pCvar = gEngfuncs.pfnRegisterVariable(name, defaultValue, flags);
	}
	return pCvar;
}

static void Cmd_Frametime_Toggle(void)
{
	if (!ft_enable) return;
	float val = (ft_enable->value > 0.0f) ? 0.0f : 1.0f;
	gEngfuncs.Cvar_SetValue("ft_enable", val);
	gEngfuncs.Con_Printf("[Frametime] Graph is now %s\n", val > 0.0f ? "ENABLED" : "DISABLED");
}

static void Cmd_Frametime_Menu(void)
{
	gEngfuncs.pfnClientCmd("hideconsole; cancelselect\n");
	Frametime_ToggleMenu();
}

void Frametime_Init(void)
{
	// Request 1 ms Windows system timer resolution so hw.dll's Sleep(1) frame limiter
	// doesn't overshoot by 5-15.6 ms on Windows 11 (eliminates artificial frame-pacing sawtooth).
	if (!g_bTimerPeriodSet && timeBeginPeriod(1) == TIMERR_NOERROR)
	{
		g_bTimerPeriodSet = true;
	}

	QueryPerformanceFrequency(&g_TimerFrequency);
	QueryPerformanceCounter(&g_LastCounter);
	g_bTimerInit = true;

	ft_enable           = RegisterCVar("ft_enable", "1", FCVAR_ARCHIVE);
	ft_width            = RegisterCVar("ft_width", "320", FCVAR_ARCHIVE);    // Вытянутый красивый график
	ft_height           = RegisterCVar("ft_height", "75", FCVAR_ARCHIVE);
	ft_margin_x         = RegisterCVar("ft_margin_x", "16", FCVAR_ARCHIVE);
	ft_margin_y         = RegisterCVar("ft_margin_y", "16", FCVAR_ARCHIVE);
	ft_max_fps          = RegisterCVar("ft_max_fps", "0", FCVAR_ARCHIVE);    // 0 = автоопределение из fps_max
	ft_min_fps          = RegisterCVar("ft_min_fps", "0", FCVAR_ARCHIVE);    // 0 FPS снизу
	ft_bg_alpha         = RegisterCVar("ft_bg_alpha", "110", FCVAR_ARCHIVE); // Полупрозрачный фон
	ft_line_thick       = RegisterCVar("ft_line_thick", "1.8", FCVAR_ARCHIVE);
	ft_show_text        = RegisterCVar("ft_show_text", "1", FCVAR_ARCHIVE);
	ft_mode             = RegisterCVar("ft_mode", "0", FCVAR_ARCHIVE);       // 0 = FPS график (Верх=Max FPS, Низ=0), 1 = миллисекунды
	ft_color_mode       = RegisterCVar("ft_color_mode", "0", FCVAR_ARCHIVE); // 0 = адаптивный цвет
	ft_show_target_lines= RegisterCVar("ft_show_target_lines", "1", FCVAR_ARCHIVE);
	ft_smooth           = RegisterCVar("ft_smooth", "2", FCVAR_ARCHIVE);     // 0=Raw, 1=4f, 2=8f (по умолчанию), 3=16f
	g_pCvarFpsMax       = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("fps_max") : NULL;

	gEngfuncs.pfnAddCommand("ft_toggle", Cmd_Frametime_Toggle);
	gEngfuncs.pfnAddCommand("ft_menu", Cmd_Frametime_Menu);

	gEngfuncs.Con_Printf("[Frametime] Plugin v1.1 loaded (1ms timer + smoothed FPS graph). F6 to configure.\n");
}

void Frametime_VidInit(void)
{
	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	float scale = 1.0f;
	if (scrinfo.iHeight >= 2000)      scale = 1.8f;
	else if (scrinfo.iHeight >= 1400) scale = 1.4f;
	else if (scrinfo.iHeight >= 1000) scale = 1.15f;
	else                             scale = 1.0f;

	float prevScale = g_flCurrentScale;
	g_flCurrentScale = scale;

	if (!g_bImGuiInitialized)
	{
		g_hGameWnd = FindGameWindow();
		if (g_hGameWnd)
		{
			IMGUI_CHECKVERSION();
			g_pImGuiContext = ImGui::CreateContext();
			ImGui::SetCurrentContext(g_pImGuiContext);

			ImGui_ImplWin32_Init(g_hGameWnd);
			ImGui_ImplOpenGL2_Init();
			LoadHighResFonts(scale);

			g_pfnOrigWndProc = (WNDPROC)SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)Frametime_WndProc);
			g_bImGuiInitialized = true;
		}
	}
	else
	{
		if (g_pImGuiContext)
			ImGui::SetCurrentContext(g_pImGuiContext);
		ImGuiIO& io = ImGui::GetIO();
		if (fabsf(scale - prevScale) > 0.01f || !g_pFontRegular || !io.Fonts->TexID)
		{
			ImGui_ImplOpenGL2_DestroyFontsTexture();
			LoadHighResFonts(scale);
			ImGui_ImplOpenGL2_CreateFontsTexture();
		}
	}
}

void Frametime_Reset(void)
{
	g_HistoryCount = 0;
	g_HistoryHead = 0;
	g_SmoothFPS = 0.0f;
	g_SmoothMS = 0.0f;
	g_bMenuOpen = false;
	if (gEngfuncs.pfnSetMouseEnable)
		gEngfuncs.pfnSetMouseEnable(0);
}

void Frametime_Shutdown(void)
{
	if (g_bTimerPeriodSet)
	{
		timeEndPeriod(1);
		g_bTimerPeriodSet = false;
	}

	if (g_bImGuiInitialized)
	{
		if (g_hGameWnd && g_pfnOrigWndProc)
		{
			SetWindowLongPtr(g_hGameWnd, GWLP_WNDPROC, (LONG_PTR)g_pfnOrigWndProc);
			g_pfnOrigWndProc = NULL;
		}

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

bool Frametime_IsMenuOpen(void)
{
	return g_bMenuOpen;
}

void Frametime_ToggleMenu(void)
{
	g_bMenuOpen = !g_bMenuOpen;
	if (gEngfuncs.pfnSetMouseEnable)
		gEngfuncs.pfnSetMouseEnable(g_bMenuOpen ? 1 : 0);

	ClipCursor(NULL);

	if (g_pImGuiContext)
	{
		ImGui::SetCurrentContext(g_pImGuiContext);
		ImGuiIO& io = ImGui::GetIO();
		io.MouseDrawCursor = g_bMenuOpen;
	}
}

int Frametime_KeyEvent(int down, int keynum, const char *pszCurrentBinding)
{
	if (keynum == 140) // K_F6
	{
		if (down)
		{
			Frametime_ToggleMenu();
		}
		return 1;
	}

	if (g_bMenuOpen)
	{
		if (keynum == 27) // K_ESCAPE
		{
			if (down)
			{
				Frametime_ToggleMenu();
			}
			return 1;
		}
		return 1;
	}

	return 0;
}

void Frametime_MouseEvent(int mstate)
{
	if (g_bMenuOpen)
	{
		ImGuiIO& io = ImGui::GetIO();
		io.AddMouseButtonEvent(0, (mstate & 1) != 0);
		io.AddMouseButtonEvent(1, (mstate & 2) != 0);
		io.AddMouseButtonEvent(2, (mstate & 4) != 0);
	}
}

void Frametime_Accumulate(void)
{
}

void Frametime_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	if (g_bMenuOpen && cmd)
	{
		memset(cmd, 0, sizeof(*cmd));
		gEngfuncs.GetViewAngles(cmd->viewangles);
	}
}

// Получение максимального лимита FPS (из ft_max_fps или движкового fps_max)
static float GetEffectiveMaxFPS(void)
{
	if (ft_max_fps && ft_max_fps->value > 10.0f)
		return ft_max_fps->value;

	if (!g_pCvarFpsMax && gEngfuncs.pfnGetCvarPointer)
		g_pCvarFpsMax = gEngfuncs.pfnGetCvarPointer("fps_max");

	if (g_pCvarFpsMax && g_pCvarFpsMax->value > 10.0f)
		return g_pCvarFpsMax->value;

	return 120.0f; // Default standard
}

// Цвет линии в зависимости от просадки FPS
static ImU32 GetFPSColor(float currentFps, float maxFps, float alpha = 1.0f)
{
	if (maxFps <= 0.0f) maxFps = 100.0f;
	float ratio = currentFps / maxFps;

	float r, g, b;
	if (ratio >= 0.95f)
	{
		// Идеальный стабильный FPS (Зеленый #00E676)
		r = 0.0f;
		g = 0.92f;
		b = 0.45f;
	}
	else if (ratio >= 0.75f)
	{
		// Небольшая просадка (Желтый)
		float t = (ratio - 0.75f) / 0.20f;
		r = 1.0f - (0.5f * t);
		g = 0.85f;
		b = 0.1f * t;
	}
	else
	{
		// Серьезный дроп (Красный)
		float t = ratio / 0.75f;
		if (t < 0.0f) t = 0.0f;
		r = 1.0f;
		g = 0.2f + 0.6f * t;
		b = 0.15f * t;
	}

	int a = (int)(255.0f * alpha);
	if (a < 0) a = 0; if (a > 255) a = 255;
	return IM_COL32((int)(r * 255.0f), (int)(g * 255.0f), (int)(b * 255.0f), a);
}

// Отрисовка интуитивного графика FPS / Frametime
static void DrawFrametimeGraphHUD(ImDrawList* drawList, float screenW, float screenH, float scale)
{
	if (!ft_enable || ft_enable->value <= 0.0f)
		return;

	float baseW = ft_width ? ft_width->value : 320.0f;
	float baseH = ft_height ? ft_height->value : 75.0f;
	float marginX = ft_margin_x ? ft_margin_x->value * scale : 16.0f * scale;
	float marginY = ft_margin_y ? ft_margin_y->value * scale : 16.0f * scale;

	float maxFPS = GetEffectiveMaxFPS();
	float minFPS = ft_min_fps ? ft_min_fps->value : 0.0f;
	if (minFPS < 0.0f) minFPS = 0.0f;
	if (maxFPS <= minFPS + 10.0f) maxFPS = minFPS + 60.0f;

	float bgAlpha = ft_bg_alpha ? ft_bg_alpha->value : 110.0f;
	float lineThick = ft_line_thick ? ft_line_thick->value * scale : 1.8f * scale;
	bool showText = ft_show_text ? (ft_show_text->value > 0.0f) : true;
	int colorMode = ft_color_mode ? (int)ft_color_mode->value : 0;
	bool showTargetLines = ft_show_target_lines ? (ft_show_target_lines->value > 0.0f) : true;

	float graphW = baseW * scale;
	float graphH = baseH * scale;

	// Расположение в правом нижнем углу
	float x2 = screenW - marginX;
	float y2 = screenH - marginY;
	float x1 = x2 - graphW;
	float y1 = y2 - graphH;

	ImVec2 pMin(x1, y1);
	ImVec2 pMax(x2, y2);

	// 1. Полупрозрачный аккуратный фон (Glassmorphism)
	float rounding = 6.0f * scale;
	ImU32 bgCol = IM_COL32(10, 14, 20, (int)bgAlpha);
	ImU32 borderCol = IM_COL32(255, 255, 255, (int)(bgAlpha * 0.22f));
	drawList->AddRectFilled(pMin, pMax, bgCol, rounding);
	drawList->AddRect(pMin, pMax, borderCol, rounding, 0, 1.0f);

	// Область построения графика
	float padLeft = 32.0f * scale; // Место слева под метки оси Y (например "120", "60", "0")
	float padRight = 8.0f * scale;
	float padTop = showText ? (22.0f * scale) : (8.0f * scale);
	float padBottom = 8.0f * scale;

	float plotX1 = x1 + padLeft;
	float plotX2 = x2 - padRight;
	float plotY1 = y1 + padTop;
	float plotY2 = y2 - padBottom;
	float plotW = plotX2 - plotX1;
	float plotH = plotY2 - plotY1;

	if (plotW <= 20.0f || plotH <= 15.0f)
		return;

	// 2. Линии сетки и понятные метки оси Y (Max FPS наверху, 0 внизу)
	ImFont* pLabelFont = g_pFontSmall ? g_pFontSmall : ImGui::GetFont();
	ImU32 gridCol = IM_COL32(255, 255, 255, 25);
	ImU32 textDimCol = IM_COL32(160, 175, 195, 140);

	// Верхняя линия (Max FPS)
	drawList->AddLine(ImVec2(plotX1, plotY1), ImVec2(plotX2, plotY1), IM_COL32(255, 255, 255, 45), 1.0f);
	char maxLabel[16];
	snprintf(maxLabel, sizeof(maxLabel), "%.0f", maxFPS);
	drawList->AddText(pLabelFont, 10.0f * scale, ImVec2(x1 + 6.0f * scale, plotY1 - 5.0f * scale), textDimCol, maxLabel);

	// Нижняя линия (0 FPS)
	drawList->AddLine(ImVec2(plotX1, plotY2), ImVec2(plotX2, plotY2), IM_COL32(255, 255, 255, 45), 1.0f);
	char minLabel[16];
	snprintf(minLabel, sizeof(minLabel), "%.0f", minFPS);
	drawList->AddText(pLabelFont, 10.0f * scale, ImVec2(x1 + 6.0f * scale, plotY2 - 7.0f * scale), textDimCol, minLabel);

	// Промежуточные линии ориентиров (например, 60 FPS или середина)
	if (showTargetLines)
	{
		float midFPS = (maxFPS + minFPS) * 0.5f;
		float normMidY = 1.0f - ((midFPS - minFPS) / (maxFPS - minFPS));
		float midY = plotY1 + normMidY * plotH;
		drawList->AddLine(ImVec2(plotX1, midY), ImVec2(plotX2, midY), gridCol, 1.0f);

		char midLabel[16];
		snprintf(midLabel, sizeof(midLabel), "%.0f", midFPS);
		drawList->AddText(pLabelFont, 9.5f * scale, ImVec2(x1 + 6.0f * scale, midY - 6.0f * scale), IM_COL32(140, 155, 175, 100), midLabel);
	}

	// 3. Построение графика FPS
	int count = g_HistoryCount;
	if (count >= 2)
	{
		int samplesToPlot = count;
		if (samplesToPlot > (int)plotW)
			samplesToPlot = (int)plotW;

		float dx = plotW / (float)(samplesToPlot - 1);

		static ImVec2 pts[FT_HISTORY_CAPACITY];
		int ptIdx = 0;

		for (int i = 0; i < samplesToPlot; i++)
		{
			int sampleIdx = (g_HistoryHead - 1 - i + FT_HISTORY_CAPACITY) % FT_HISTORY_CAPACITY;
			float fps = g_HistoryFPS[sampleIdx];

			// Ограничиваем рамками графика
			if (fps < minFPS) fps = minFPS;
			if (fps > maxFPS) fps = maxFPS;

			// Верх (plotY1) = maxFPS, Низ (plotY2) = minFPS
			float norm = (fps - minFPS) / (maxFPS - minFPS);
			float px = plotX2 - i * dx;
			float py = plotY2 - norm * plotH;

			pts[ptIdx++] = ImVec2(px, py);
		}

		if (ptIdx >= 2)
		{
			// Построчный рендер без паразитных артефактов AddConvexPolyFilled!
			// Для каждого сегмента строим аккуратную вертикальную трапецию/прямоугольник до низа
			for (int i = 0; i < ptIdx - 1; i++)
			{
				int sampleIdx = (g_HistoryHead - 1 - i + FT_HISTORY_CAPACITY) % FT_HISTORY_CAPACITY;
				float fps = g_HistoryFPS[sampleIdx];

				ImU32 segCol;
				ImU32 fillCol;

				if (colorMode == 1)
				{
					segCol = IM_COL32(0, 220, 255, 230);
					fillCol = IM_COL32(0, 200, 255, 22);
				}
				else
				{
					segCol = GetFPSColor(fps, maxFPS, 0.95f);
					// Мягкое затенение под графиком
					fillCol = (fps >= maxFPS * 0.95f) ? IM_COL32(0, 230, 118, 20) : IM_COL32(255, 170, 0, 30);
				}

				// Аккуратная трапеция под каждым шагом (без самопересечений)
				ImVec2 quad[4] = {
					pts[i],
					pts[i + 1],
					ImVec2(pts[i + 1].x, plotY2),
					ImVec2(pts[i].x, plotY2)
				};
				drawList->AddConvexPolyFilled(quad, 4, fillCol);

				// Сама чистая линия графика
				drawList->AddLine(pts[i], pts[i + 1], segCol, lineThick);
			}

			// Точка на текущем (последнем) значении кадра
			float displayFPS = (ft_smooth && ft_smooth->value <= 0.0f) ? g_InstantFPS : (g_SmoothFPS > 0.0f ? g_SmoothFPS : g_InstantFPS);
			ImU32 dotCol = (colorMode == 1) ? IM_COL32(255, 255, 255, 255) : GetFPSColor(displayFPS, maxFPS, 1.0f);
			drawList->AddCircleFilled(pts[0], 2.5f * scale, dotCol);
			drawList->AddCircle(pts[0], 4.0f * scale, IM_COL32(255, 255, 255, 120), 0, 1.0f);
		}
	}

	// 4. Понятная информативная верхняя строка
	if (showText)
	{
		ImFont* pHeaderFont = g_pFontSmall ? g_pFontSmall : ImGui::GetFont();
		float textY = y1 + 5.0f * scale;

		bool bRaw = (ft_smooth && ft_smooth->value <= 0.0f);
		float dispFPS = (!bRaw && g_SmoothFPS > 0.0f) ? g_SmoothFPS : g_InstantFPS;
		float dispMS  = (!bRaw && g_SmoothMS  > 0.0f) ? g_SmoothMS  : g_InstantMS;

		// Текущий FPS (плавный или сырой в зависимости от ft_smooth)
		char fpsBuf[64];
		snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS", dispFPS);

		// Минимальный зафиксированный в окне (чтобы сразу видеть просадку, например: MIN: 78)
		char minBuf[64];
		snprintf(minBuf, sizeof(minBuf), "MIN: %.0f", g_MinFPSInWindow);

		// Время кадра (понятно в скобках, например 8.3 ms)
		char msBuf[64];
		snprintf(msBuf, sizeof(msBuf), "(%.1f ms)", dispMS);

		ImU32 textTitleCol = IM_COL32(220, 230, 245, 220);
		ImU32 fpsColor = GetFPSColor(dispFPS, maxFPS, 1.0f);

		// Заголовок и текущий FPS
		drawList->AddText(pHeaderFont, 12.0f * scale, ImVec2(x1 + 10.0f * scale, textY), textTitleCol, "FPS:");
		drawList->AddText(pHeaderFont, 12.5f * scale, ImVec2(x1 + (44.0f * scale), textY), fpsColor, fpsBuf);

		// Время кадра в мс
		drawList->AddText(pHeaderFont, 11.0f * scale, ImVec2(x1 + (112.0f * scale), textY), IM_COL32(150, 165, 185, 180), msBuf);

		// Минимальная просадка
		ImU32 minColor = (g_MinFPSInWindow < maxFPS * 0.85f) ? IM_COL32(255, 80, 80, 240) : IM_COL32(150, 200, 255, 200);
		drawList->AddText(pHeaderFont, 11.5f * scale, ImVec2(x2 - (78.0f * scale), textY), minColor, minBuf);
	}
}

// In-Game Settings Window (F6)
static void DrawSettingsWindow(float screenW, float screenH, float scale)
{
	ImGui::SetNextWindowSize(ImVec2(390.0f * scale, 340.0f * scale), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowPos(ImVec2(screenW * 0.5f - 195.0f * scale, screenH * 0.5f - 170.0f * scale), ImGuiCond_FirstUseEver);

	if (ImGui::Begin("Настройки графика FPS / Frametime [F6]", &g_bMenuOpen, ImGuiWindowFlags_NoCollapse))
	{
		bool enable = ft_enable ? (ft_enable->value > 0.0f) : true;
		if (ImGui::Checkbox("Включить график", &enable))
		{
			gEngfuncs.Cvar_SetValue("ft_enable", enable ? 1.0f : 0.0f);
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		if (ft_max_fps)
		{
			int maxF = (int)ft_max_fps->value;
			if (ImGui::SliderInt("Верх графика (Max FPS, 0 = авто)", &maxF, 0, 300, "%d FPS"))
				gEngfuncs.Cvar_SetValue("ft_max_fps", (float)maxF);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("0 = автоматически использовать fps_max из игры. Либо установите вручную 100, 120, 144, 240.");
		}

		if (ft_width)
		{
			int w = (int)ft_width->value;
			if (ImGui::SliderInt("Длина графика (px)", &w, 180, 600))
				gEngfuncs.Cvar_SetValue("ft_width", (float)w);
		}

		if (ft_height)
		{
			int h = (int)ft_height->value;
			if (ImGui::SliderInt("Высота графика (px)", &h, 40, 180))
				gEngfuncs.Cvar_SetValue("ft_height", (float)h);
		}

		if (ft_bg_alpha)
		{
			int alpha = (int)ft_bg_alpha->value;
			if (ImGui::SliderInt("Прозрачность фона", &alpha, 0, 255))
				gEngfuncs.Cvar_SetValue("ft_bg_alpha", (float)alpha);
		}

		if (ft_show_text)
		{
			bool txt = (ft_show_text->value > 0.0f);
			if (ImGui::Checkbox("Показывать инфо-строку (FPS, мс, просадки MIN)", &txt))
				gEngfuncs.Cvar_SetValue("ft_show_text", txt ? 1.0f : 0.0f);
		}

		if (ft_show_target_lines)
		{
			bool lines = (ft_show_target_lines->value > 0.0f);
			if (ImGui::Checkbox("Показывать шкалу FPS (Max, Mid, 0)", &lines))
				gEngfuncs.Cvar_SetValue("ft_show_target_lines", lines ? 1.0f : 0.0f);
		}

		if (ft_color_mode)
		{
			int cMode = (int)ft_color_mode->value;
			const char* modes[] = { "Адаптивный (Зеленый -> Желтый -> Красный при просадках)", "Неоновый CS2 Cyan" };
			if (ImGui::Combo("Цвет", &cMode, modes, 2))
				gEngfuncs.Cvar_SetValue("ft_color_mode", (float)cMode);
		}

		if (ft_smooth)
		{
			int sMode = (int)ft_smooth->value;
			if (sMode < 0) sMode = 0;
			if (sMode > 3) sMode = 3;
			const char* sModes[] = {
				"Выкл (каждый кадр, видна пила)",
				"Лёгкое (4 кадра)",
				"Плавное (8 кадров, рекомендуется)",
				"Спокойное (16 кадров)"
			};
			if (ImGui::Combo("Сглаживание графика", &sMode, sModes, 4))
				gEngfuncs.Cvar_SetValue("ft_smooth", (float)sMode);
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		if (ImGui::Button("Скрыть меню [F6 / ESC]", ImVec2(-1, 28.0f * scale)))
		{
			Frametime_ToggleMenu();
		}
	}
	ImGui::End();
}

void Frametime_Redraw(float time, int intermission)
{
	// 1. Измерение дельты времени кадра через высокоточный QPC
	if (g_bTimerInit)
	{
		LARGE_INTEGER currentCounter;
		QueryPerformanceCounter(&currentCounter);

		double elapsedSec = (double)(currentCounter.QuadPart - g_LastCounter.QuadPart) / (double)g_TimerFrequency.QuadPart;
		g_LastCounter = currentCounter;

		// Фильтр от аномальных спайков при сворачивании игры или загрузке карты
		if (elapsedSec > 0.0001 && elapsedSec < 0.5)
		{
			float frameMs = (float)(elapsedSec * 1000.0);
			float frameFPS = (elapsedSec > 0.0) ? (float)(1.0 / elapsedSec) : 0.0f;

			g_InstantMS = frameMs;
			g_InstantFPS = frameFPS;

			// Запись сырых значений в кольцевой буфер
			g_HistoryRawFPS[g_HistoryHead] = frameFPS;
			g_HistoryMS[g_HistoryHead] = frameMs;

			// Вычисление сглаженного среднего по времени кадра (среднее время -> 1000/ms — математически честный FPS!)
			int smoothMode = ft_smooth ? (int)ft_smooth->value : 2;
			int avgWindow = 1;
			if (smoothMode == 1)      avgWindow = 4;
			else if (smoothMode == 2) avgWindow = 8;
			else if (smoothMode >= 3) avgWindow = 16;

			int curAvail = (g_HistoryCount < FT_HISTORY_CAPACITY) ? (g_HistoryCount + 1) : FT_HISTORY_CAPACITY;
			if (avgWindow > curAvail) avgWindow = curAvail;

			float sumMs = 0.0f;
			for (int k = 0; k < avgWindow; k++)
			{
				int idx = (g_HistoryHead - k + FT_HISTORY_CAPACITY) % FT_HISTORY_CAPACITY;
				sumMs += g_HistoryMS[idx];
			}
			float avgMs = (avgWindow > 0) ? (sumMs / (float)avgWindow) : frameMs;
			float plottedFPS = (avgMs > 0.01f) ? (1000.0f / avgMs) : frameFPS;

			// Плавное значение для верхней строки (EMA, чтобы цифры не мельтешили)
			g_SmoothMS  = (g_SmoothMS  <= 0.0f) ? avgMs      : (g_SmoothMS  * 0.88f + avgMs      * 0.12f);
			g_SmoothFPS = (g_SmoothMS  > 0.01f) ? (1000.0f / g_SmoothMS) : plottedFPS;

			g_HistoryFPS[g_HistoryHead] = (smoothMode <= 0) ? frameFPS : plottedFPS;
			g_HistoryHead = (g_HistoryHead + 1) % FT_HISTORY_CAPACITY;
			if (g_HistoryCount < FT_HISTORY_CAPACITY)
				g_HistoryCount++;

			// Расчет минимального FPS в видимом окне (последние 128 сэмплов, с учётом режима сглаживания)
			int checkCount = (g_HistoryCount < 128) ? g_HistoryCount : 128;
			float minF = 9999.0f;
			float maxF = 0.0f;
			for (int i = 0; i < checkCount; i++)
			{
				int idx = (g_HistoryHead - 1 - i + FT_HISTORY_CAPACITY) % FT_HISTORY_CAPACITY;
				float f = g_HistoryFPS[idx];
				if (f < minF) minF = f;
				if (f > maxF) maxF = f;
			}
			g_MinFPSInWindow = minF;
			g_MaxFPSInWindow = maxF;
		}
	}

	SCREENINFO scrinfo;
	memset(&scrinfo, 0, sizeof(scrinfo));
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);

	if (scrinfo.iWidth <= 0 || scrinfo.iHeight <= 0)
		return;

	float scale = g_flCurrentScale;

	if (!g_bImGuiInitialized)
	{
		Frametime_VidInit();
		if (!g_bImGuiInitialized)
			return;
	}

	if (!g_bMenuOpen && (!ft_enable || ft_enable->value <= 0.0f))
		return;

	if (g_pImGuiContext)
		ImGui::SetCurrentContext(g_pImGuiContext);

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2((float)scrinfo.iWidth, (float)scrinfo.iHeight);
	io.DeltaTime = (g_InstantMS > 0.0f) ? (g_InstantMS / 1000.0f) : (1.0f / 60.0f);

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

	ImGui_ImplOpenGL2_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	// 1. Отрисовка чистого понятного HUD графика
	ImDrawList* bgDrawList = ImGui::GetBackgroundDrawList();
	DrawFrametimeGraphHUD(bgDrawList, (float)scrinfo.iWidth, (float)scrinfo.iHeight, scale);

	// 2. Окно настроек (F6)
	if (g_bMenuOpen)
	{
		DrawSettingsWindow((float)scrinfo.iWidth, (float)scrinfo.iHeight, scale);
	}

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}
