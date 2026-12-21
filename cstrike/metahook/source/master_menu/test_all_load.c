#include <windows.h>
#include <stdio.h>

void Test(const char* name, const char* path) {
    SetLastError(0);
    HMODULE h = LoadLibraryExA(path, NULL, 0);
    if (!h) {
        printf("[FAIL] %s: Error %lu\n", name, GetLastError());
    } else {
        printf("[ OK ] %s: Loaded at %p\n", name, h);
        FreeLibrary(h);
    }
}

int main() {
    Test("master_menu.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\master_menu.dll");
    Test("world_mod.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\world_mod.dll");
    Test("crosshair.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\crosshair.dll");
    Test("map_menu.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\map_menu.dll");
    Test("spec_xray.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\spec_xray.dll");
    Test("frametime.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\frametime.dll");
    Test("valorant_hud.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\valorant_hud.dll");
    return 0;
}
