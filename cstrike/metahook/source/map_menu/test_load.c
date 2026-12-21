#include <windows.h>
#include <stdio.h>

int main() {
    HMODULE h = LoadLibraryExA("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\map_menu.dll", NULL, 0);
    if (!h) {
        printf("FAILED: error %lu (0x%08lX)\n", GetLastError(), GetLastError());
    } else {
        printf("SUCCESS: handle %p\n", h);
        FreeLibrary(h);
    }
    return 0;
}
