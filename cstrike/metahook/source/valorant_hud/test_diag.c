#include <windows.h>
#include <stdio.h>

int main() {
    HMODULE h = LoadLibraryExA("valorant_hud_local.dll", NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!h) {
        printf("DONT_RESOLVE failed: %lu\n", GetLastError());
    } else {
        printf("DONT_RESOLVE succeeded! %p\n", h);
        FreeLibrary(h);
    }
    return 0;
}
