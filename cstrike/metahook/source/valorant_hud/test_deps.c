#include <windows.h>
#include <stdio.h>

int main() {
    const char* dlls[] = {
        "dwmapi.dll", "GDI32.dll", "KERNEL32.dll", "msvcrt.dll", "OPENGL32.DLL", "SHELL32.dll", "USER32.dll"
    };
    for (int i = 0; i < 7; i++) {
        HMODULE h = LoadLibraryA(dlls[i]);
        printf("%s: %p\n", dlls[i], h);
    }
    return 0;
}
