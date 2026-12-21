#include <windows.h>
#include <stdio.h>

int main() {
    HMODULE hMod = LoadLibraryExA("valorant_hud_local.dll", NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!hMod) {
        printf("Failed to load DLL\n");
        return 1;
    }
    PIMAGE_DOS_HEADER dos = (PIMAGE_DOS_HEADER)hMod;
    PIMAGE_NT_HEADERS nt = (PIMAGE_NT_HEADERS)((BYTE*)hMod + dos->e_lfanew);
    DWORD importRva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    PIMAGE_IMPORT_DESCRIPTOR desc = (PIMAGE_IMPORT_DESCRIPTOR)((BYTE*)hMod + importRva);

    while (desc->Name) {
        const char* dllName = (const char*)((BYTE*)hMod + desc->Name);
        HMODULE hDep = LoadLibraryA(dllName);
        printf("Scanning %s (handle %p)...\n", dllName, hDep);
        PIMAGE_THUNK_DATA thunk = (PIMAGE_THUNK_DATA)((BYTE*)hMod + (desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk));
        while (thunk->u1.AddressOfData) {
            if (IMAGE_SNAP_BY_ORDINAL(thunk->u1.Ordinal)) {
                // Ordinal
            } else {
                PIMAGE_IMPORT_BY_NAME ibn = (PIMAGE_IMPORT_BY_NAME)((BYTE*)hMod + thunk->u1.AddressOfData);
                FARPROC proc = GetProcAddress(hDep, ibn->Name);
                if (!proc) {
                    printf("  MISSING IMPORT: [%s] -> %s\n", dllName, ibn->Name);
                }
            }
            thunk++;
        }
        desc++;
    }
    FreeLibrary(hMod);
    printf("Done scanning imports!\n");
    return 0;
}
