#include <windows.h>
#include <stdio.h>

int main() {
    SetDllDirectoryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life");
    HMODULE h = LoadLibraryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\cl_dlls\\client_orig.dll");
    if (!h) { printf("Failed\n"); return 1; }

    unsigned char *f21 = (unsigned char *)h + 0x683B0;
    printf("Slot 21 (0x683B0) bytes (len 300):\n");
    for (int i = 0; i < 300; i++) {
        printf("%02X ", f21[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    printf("\n");
    return 0;
}
