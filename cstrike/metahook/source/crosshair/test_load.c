#include <windows.h>
#include <stdio.h>

int main() {
    HMODULE h = LoadLibraryA("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\metahook\\plugins\\crosshair.dll");
    if (h) {
        printf("SUCCESS: %p\n", h);
        FreeLibrary(h);
        return 0;
    } else {
        DWORD err = GetLastError();
        printf("FAILED: 0x%lx (%lu)\n", err, err);
        return (int)err;
    }
}
