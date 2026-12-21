#include <windows.h>
#include <stdio.h>

int main() {
    UINT oldMode = SetErrorMode(SEM_FAILCRITICALERRORS);
    HMODULE h = LoadLibraryExA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\frametime.dll", NULL, 0);
    if (!h) {
        printf("LoadLibrary failed! GetLastError = %lu (0x%08lX)\n", GetLastError(), GetLastError());
    } else {
        printf("LoadLibrary succeeded! Handle = %p\n", h);
        FreeLibrary(h);
    }
    SetErrorMode(oldMode);
    return 0;
}
