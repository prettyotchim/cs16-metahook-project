#include <windows.h>
#include <stdio.h>

int main() {
    UINT oldMode = SetErrorMode(SEM_FAILCRITICALERRORS);
    const char* paths[] = {
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\crosshair.dll",
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\valorant_hud.dll",
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\source\\crosshair\\crosshair_local.dll",
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\source\\valorant_hud\\valorant_hud_local.dll"
    };
    for (int i = 0; i < 4; i++) {
        HMODULE h = LoadLibraryExA(paths[i], NULL, 0);
        if (!h) {
            printf("[%d] FAILED %s: error %lu (0x%08lX)\n", i, paths[i], GetLastError(), GetLastError());
        } else {
            printf("[%d] SUCCESS %s: handle %p\n", i, paths[i], h);
            FreeLibrary(h);
        }
    }
    SetErrorMode(oldMode);
    return 0;
}
