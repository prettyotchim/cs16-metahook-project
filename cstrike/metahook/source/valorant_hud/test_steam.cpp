#include <windows.h>
#include <stdio.h>
#include <stdint.h>

typedef void* (__cdecl *pfnSteamFriends_v017_t)(void);
typedef void* (__cdecl *pfnSteamUtils_v010_t)(void);
typedef void* (__cdecl *pfnSteamUser_v021_t)(void);
typedef int (__cdecl *pfnSteamAPI_GetHSteamUser_t)(void);
typedef void* (__cdecl *pfnSteamInternal_FindOrCreateUserInterface_t)(int hUser, const char *pszVersion);
typedef uint64_t (__cdecl *pfnGetSteamID_t)(void* self);

int main()
{
    HMODULE hSteam = LoadLibraryA("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Half-Life\\steam_api.dll");
    if (!hSteam) {
        printf("Failed to load steam_api.dll\n");
        return 1;
    }
    printf("Loaded steam_api.dll: %p\n", hSteam);

    pfnSteamFriends_v017_t pFriends = (pfnSteamFriends_v017_t)GetProcAddress(hSteam, "SteamAPI_SteamFriends_v017");
    pfnSteamUtils_v010_t pUtils = (pfnSteamUtils_v010_t)GetProcAddress(hSteam, "SteamAPI_SteamUtils_v010");
    pfnSteamUser_v021_t pUser = (pfnSteamUser_v021_t)GetProcAddress(hSteam, "SteamAPI_SteamUser_v021");
    pfnSteamAPI_GetHSteamUser_t pGetHUser = (pfnSteamAPI_GetHSteamUser_t)GetProcAddress(hSteam, "SteamAPI_GetHSteamUser");
    pfnSteamInternal_FindOrCreateUserInterface_t pFind = (pfnSteamInternal_FindOrCreateUserInterface_t)GetProcAddress(hSteam, "SteamInternal_FindOrCreateUserInterface");
    pfnGetSteamID_t pGetSteamID = (pfnGetSteamID_t)GetProcAddress(hSteam, "SteamAPI_ISteamUser_GetSteamID");

    printf("pFriends: %p\n", pFriends);
    printf("pUtils: %p\n", pUtils);
    printf("pUser: %p\n", pUser);
    printf("pGetHUser: %p\n", pGetHUser);
    printf("pFind: %p\n", pFind);
    printf("pGetSteamID: %p\n", pGetSteamID);

    if (pGetHUser) {
        int hUser = pGetHUser();
        printf("hUser: %d\n", hUser);
        if (pFind) {
            void* ifaceFriends = pFind(hUser, "SteamFriends017");
            printf("pFind(SteamFriends017): %p\n", ifaceFriends);
            void* ifaceUser = pFind(hUser, "SteamUser021");
            printf("pFind(SteamUser021): %p\n", ifaceUser);
        }
    }

    if (pFriends) {
        void* f = pFriends();
        printf("pFriends(): %p\n", f);
    }
    if (pUser) {
        void* u = pUser();
        printf("pUser(): %p\n", u);
    }

    return 0;
}
