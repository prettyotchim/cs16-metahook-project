#include <windows.h>
#include <stdio.h>

void Test(const char* name, const char* path) {
    HMODULE h = LoadLibraryExA(path, NULL, 0);
    if (!h) {
        printf("%s FAILED! Error = %lu\n", name, GetLastError());
    } else {
        printf("%s SUCCEEDED! Handle = %p\n", name, h);
        FreeLibrary(h);
    }
}

int main() {
    UINT oldMode = SetErrorMode(SEM_FAILCRITICALERRORS);
    Test("frametime.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\frametime.dll");
    Test("map_menu.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\map_menu.dll");
    Test("spec_xray.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\spec_xray.dll");
    Test("world_mod.dll", "c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\world_mod.dll");
    Test("world_mod_local.dll", ".\\world_mod_local.dll");
    SetErrorMode(oldMode);
    return 0;
}
