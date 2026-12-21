#include <windows.h>
#include <stdio.h>

int main()
{
    FILE *log = fopen("test_output.txt", "w");
    if (!log) log = stdout;
    fprintf(log, "Starting test_renderer...\n");
    fflush(log);

    SetDllDirectoryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life");
    HMODULE hClientOrig = LoadLibraryA("c:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\cstrike\\cl_dlls\\client_orig.dll");
    if (!hClientOrig) {
        fprintf(log, "Failed to load client_orig.dll, err=%lu\n", GetLastError());
        fflush(log);
        return 1;
    }
    fprintf(log, "client_orig.dll loaded at %p\n", hClientOrig);
    fflush(log);

    void *pfnDrawPlayer = (char *)hClientOrig + 0x4a420;
    fprintf(log, "pfnDrawPlayer = %p\n", pfnDrawPlayer);
    fflush(log);

    const unsigned char *code = (const unsigned char *)pfnDrawPlayer;
    void *pRenderer = NULL;
    for (int i = 0; i < 1500; i++)
    {
        if (code[i] == 0xA1 && code[i + 5] == 0xB9)
        {
            void *p1 = *(void **)&code[i + 1];
            void *p2 = *(void **)&code[i + 6];

            if (p1 == p2 && p1 != NULL)
            {
                fprintf(log, "Found pattern at +%d (0x%x): p1 = %p, next 5: %02x %02x %02x %02x %02x\n",
                       i, i, p1, code[i+10], code[i+11], code[i+12], code[i+13], code[i+14]);
                fflush(log);
                if (code[i + 10] == 0x57 && code[i + 11] == 0x53 &&
                    code[i + 12] == 0xFF && code[i + 13] == 0x50 && code[i + 14] == 0x64)
                {
                    pRenderer = p1;
                    break;
                }
            }
        }
    }
    fprintf(log, "pRenderer found: %p\n", pRenderer);
    fflush(log);

    if (pRenderer) {
        void **vtable = *(void ***)pRenderer;
        fprintf(log, "vtable = %p\n", vtable);
        fflush(log);
        if (vtable) {
            for (int s = 0; s < 30; s++) {
                fprintf(log, "  slot %d (+0x%x): %p\n", s, s*4, vtable[s]);
            }
            fflush(log);
        }
    }
    fclose(log);
    return 0;
}
