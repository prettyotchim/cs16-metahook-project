#include <windows.h>
#include <stdio.h>

int main() {
    SetDllDirectoryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life");
    HMODULE h = LoadLibraryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\cl_dlls\\client_orig.dll");
    if (!h) return 1;

    unsigned char *f25 = (unsigned char *)h + 0x4cc00;
    printf("0x4cc00 bytes 256 to 512:\n");
    for (int i = 256; i < 512; i++) {
        printf("%02X ", f25[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    return 0;
}
