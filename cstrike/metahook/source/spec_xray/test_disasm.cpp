#include <windows.h>
#include <stdio.h>

int main() {
    SetDllDirectoryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life");
    HMODULE h = LoadLibraryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\cl_dlls\\client_orig.dll");
    if (!h) return 1;

    unsigned char *pDrawPlayerWrapper = (unsigned char *)h + 0x4a420;
    void *pRenderer = *(void **)(pDrawPlayerWrapper + 0x14a);
    void **vtable = *(void ***)pRenderer;
    unsigned char *f21 = (unsigned char *)vtable[21];

    printf("Slot 21 bytes (len 120):\n");
    for (int i = 0; i < 120; i++) {
        printf("%02X ", f21[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    printf("\n");
    return 0;
}
