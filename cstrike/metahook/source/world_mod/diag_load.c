#include <windows.h>
#include <stdio.h>

int main() {
    SetErrorMode(0);
    HMODULE h1 = LoadLibraryA("dwmapi.dll");
    HMODULE h2 = LoadLibraryA("gdi32.dll");
    HMODULE h3 = LoadLibraryA("opengl32.dll");
    HMODULE h4 = LoadLibraryA("user32.dll");
    printf("dwmapi: %p, gdi32: %p, opengl32: %p, user32: %p\n", h1, h2, h3, h4);

    HMODULE h = LoadLibraryExA("world_mod_local.dll", NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) {
        printf("LoadLibraryExA local failed! Error = %lu\n", GetLastError());
    } else {
        printf("LoadLibraryExA local SUCCEEDED! Handle = %p\n", h);
        FreeLibrary(h);
    }
    return 0;
}
