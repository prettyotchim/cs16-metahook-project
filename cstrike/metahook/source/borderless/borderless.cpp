#include "plugins.h"
#include "borderless.h"
#include <windows.h>
#include <stdio.h>

static cvar_t *g_pCvarBorderless = NULL;
static char g_szBorderlessName[] = "borderless";
static char g_szBorderlessVal[] = "1";
static cvar_t g_cvarBorderless = { g_szBorderlessName, g_szBorderlessVal, FCVAR_ARCHIVE, 1.0f, NULL };

typedef int (*pfnSDL_SetWindowFullscreen_t)(void *window, unsigned int flags);
static pfnSDL_SetWindowFullscreen_t g_pfnSDL_SetWindowFullscreen = NULL;

static hook_t *g_pHookSDL = NULL;
static bool g_bPatchedCmovg = false;
static void *g_pPatchedAddress = NULL;
static BYTE g_OriginalBytes[3] = { 0 };

static int New_SDL_SetWindowFullscreen(void *window, unsigned int flags)
{
	// 0x1 = SDL_WINDOW_FULLSCREEN (Exclusive fullscreen)
	// 0x1001 = SDL_WINDOW_FULLSCREEN_DESKTOP (Borderless windowed desktop)
	if (flags == 1)
	{
		bool enabled = true;
		if (g_pCvarBorderless)
		{
			enabled = (g_pCvarBorderless->value != 0.0f);
		}

		if (enabled)
		{
			flags = 0x1001;
			if (gEngfuncs.Con_DPrintf)
			{
				gEngfuncs.Con_DPrintf("[Borderless] Overriding SDL_WINDOW_FULLSCREEN (1) -> SDL_WINDOW_FULLSCREEN_DESKTOP (0x1001)\n");
			}
		}
	}

	if (g_pfnSDL_SetWindowFullscreen)
	{
		return g_pfnSDL_SetWindowFullscreen(window, flags);
	}

	// Dynamic fallback if original pointer was not captured
	HMODULE hSDL2 = GetModuleHandleA("SDL2.dll");
	if (hSDL2)
	{
		pfnSDL_SetWindowFullscreen_t pOriginal = (pfnSDL_SetWindowFullscreen_t)GetProcAddress(hSDL2, "SDL_SetWindowFullscreen");
		if (pOriginal && pOriginal != New_SDL_SetWindowFullscreen)
		{
			return pOriginal(window, flags);
		}
	}

	return 0;
}

static void Command_BorderlessStatus(void)
{
	gEngfuncs.Con_Printf("\n--- [Borderless Fullscreen Plugin] ---\n");
	gEngfuncs.Con_Printf("Status: %s\n", (g_pCvarBorderless && g_pCvarBorderless->value != 0.0f) ? "ENABLED (Instant Alt-Tab / Win key)" : "DISABLED (Exclusive Fullscreen)");
	gEngfuncs.Con_Printf("Engine patch: %s\n", g_bPatchedCmovg ? "APPLIED (hw.dll cmovg NOP'd)" : "NOT APPLIED");
	gEngfuncs.Con_Printf("SDL2 hook: %s\n", g_pfnSDL_SetWindowFullscreen ? "ACTIVE (SDL_SetWindowFullscreen intercepted)" : "INACTIVE");
	gEngfuncs.Con_Printf("cvar 'borderless' is '%s'\n", (g_pCvarBorderless && g_pCvarBorderless->value != 0.0f) ? "1" : "0");
	gEngfuncs.Con_Printf("--------------------------------------\n\n");
}

void Borderless_InstallEngineHooks(void)
{
	HMODULE hEngine = (HMODULE)g_pMetaHookAPI->GetEngineModule();
	if (!hEngine)
	{
		hEngine = GetModuleHandleA("hw.dll");
	}

	if (hEngine)
	{
		// 1. Direct memory patch of cmovg in hw.dll:
		// Pattern in hw.dll (sys_getmodes.cpp):
		// 83 3D [4 bytes] 00 BE 01 10 00 00 B8 01 00 00 00 0F 4F F0 39 35
		// The 0F 4F F0 is 'cmovg %eax, %esi' which forcibly resets 0x1001 back to 1.
		DWORD engineSize = g_pMetaHookAPI->GetModuleSize(hEngine);
		if (!engineSize)
		{
			engineSize = 0x2C0000;
		}

		BYTE *pBase = (BYTE *)hEngine;
		for (DWORD i = 0; i < engineSize - 22; i++)
		{
			if (pBase[i] == 0x83 && pBase[i+1] == 0x3D &&
				pBase[i+6] == 0x00 &&
				pBase[i+7] == 0xBE && pBase[i+8] == 0x01 && pBase[i+9] == 0x10 && pBase[i+10] == 0x00 && pBase[i+11] == 0x00 &&
				pBase[i+12] == 0xB8 && pBase[i+13] == 0x01 && pBase[i+14] == 0x00 && pBase[i+15] == 0x00 && pBase[i+16] == 0x00 &&
				pBase[i+17] == 0x0F && pBase[i+18] == 0x4F && pBase[i+19] == 0xF0)
			{
				void *pTarget = (void *)&pBase[i+17];
				DWORD oldProtect = 0;
				if (VirtualProtect(pTarget, 3, PAGE_EXECUTE_READWRITE, &oldProtect))
				{
					g_OriginalBytes[0] = pBase[i+17];
					g_OriginalBytes[1] = pBase[i+18];
					g_OriginalBytes[2] = pBase[i+19];

					pBase[i+17] = 0x90; // NOP
					pBase[i+18] = 0x90; // NOP
					pBase[i+19] = 0x90; // NOP

					VirtualProtect(pTarget, 3, oldProtect, &oldProtect);
					FlushInstructionCache(GetCurrentProcess(), pTarget, 3);

					g_bPatchedCmovg = true;
					g_pPatchedAddress = pTarget;
					break;
				}
			}
		}

		// 2. IATHook on hw.dll -> SDL2.dll!SDL_SetWindowFullscreen
		g_pHookSDL = g_pMetaHookAPI->IATHook(hEngine, "SDL2.dll", "SDL_SetWindowFullscreen", (void *)New_SDL_SetWindowFullscreen, (void **)&g_pfnSDL_SetWindowFullscreen);
	}

	// 3. InlineHook fallback on SDL2.dll if IATHook was not applied
	if (!g_pfnSDL_SetWindowFullscreen)
	{
		HMODULE hSDL2 = GetModuleHandleA("SDL2.dll");
		if (hSDL2)
		{
			void *pFunc = (void *)GetProcAddress(hSDL2, "SDL_SetWindowFullscreen");
			if (pFunc)
			{
				g_pHookSDL = g_pMetaHookAPI->InlineHook(pFunc, (void *)New_SDL_SetWindowFullscreen, (void **)&g_pfnSDL_SetWindowFullscreen);
			}
		}
	}
}

void Borderless_Init(void)
{
	g_pCvarBorderless = gEngfuncs.pfnRegisterVariable("borderless", "1", FCVAR_ARCHIVE);
	if (!g_pCvarBorderless)
	{
		g_pCvarBorderless = &g_cvarBorderless;
	}

	gEngfuncs.pfnAddCommand("borderless_status", Command_BorderlessStatus);

	gEngfuncs.Con_Printf("[Borderless] Borderless Fullscreen Plugin v1.0.0 loaded successfully!\n");
	gEngfuncs.Con_Printf("[Borderless] Engine patch: %s | SDL2 hook: %s\n",
		g_bPatchedCmovg ? "ACTIVE (cmovg NOP'd)" : "SKIPPED",
		g_pfnSDL_SetWindowFullscreen ? "ACTIVE" : "INACTIVE");
}

void Borderless_Shutdown(void)
{
	if (g_bPatchedCmovg && g_pPatchedAddress)
	{
		DWORD oldProtect = 0;
		if (VirtualProtect(g_pPatchedAddress, 3, PAGE_EXECUTE_READWRITE, &oldProtect))
		{
			BYTE *p = (BYTE *)g_pPatchedAddress;
			p[0] = g_OriginalBytes[0];
			p[1] = g_OriginalBytes[1];
			p[2] = g_OriginalBytes[2];
			VirtualProtect(g_pPatchedAddress, 3, oldProtect, &oldProtect);
			FlushInstructionCache(GetCurrentProcess(), g_pPatchedAddress, 3);
		}
		g_bPatchedCmovg = false;
	}

	if (g_pHookSDL && g_pMetaHookAPI && g_pMetaHookAPI->UnHook)
	{
		g_pMetaHookAPI->UnHook(g_pHookSDL);
		g_pHookSDL = NULL;
	}
}
