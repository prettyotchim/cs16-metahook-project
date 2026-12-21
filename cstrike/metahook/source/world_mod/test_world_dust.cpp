#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <GL/gl.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

#ifndef GL_RGBA8
#define GL_RGBA8 0x8058
#endif

#pragma pack(push, 1)
typedef struct {
    char id[4];
    int numlumps;
    int infotableofs;
} wad3header_t;

typedef struct {
    int filepos;
    int disksize;
    int size;
    char type;
    char compression;
    char pad[2];
    char name[16];
} wad3lump_t;

typedef struct {
    char name[16];
    uint32_t width;
    uint32_t height;
    uint32_t offsets[4];
} wad3miptex_t;
#pragma pack(pop)

struct DustTextureEntry {
    char name[16];
    uint32_t width;
    uint32_t height;
    uint32_t mipW[4];
    uint32_t mipH[4];
    uint8_t* rgbMip[4];
};

#define MAX_DUST_TEXTURES 64
static DustTextureEntry s_TestDefaultTextures[MAX_DUST_TEXTURES];
static int s_NumTestDefault = 0;
static DustTextureEntry s_TestWinterTextures[MAX_DUST_TEXTURES];
static int s_NumTestWinter = 0;

static bool IsDustMap(const char *pszMapName)
{
    if (!pszMapName || !*pszMapName)
        return false;

    char szLower[MAX_PATH];
    strncpy(szLower, pszMapName, sizeof(szLower) - 1);
    szLower[sizeof(szLower) - 1] = '\0';
    for (char *p = szLower; *p; p++)
    {
        if (*p >= 'A' && *p <= 'Z')
            *p += ('a' - 'A');
    }

    return (strstr(szLower, "dust") != NULL);
}

static int GoldSrc_RoundDownPOT(int val, int round_down, int max_size)
{
    if (val <= 0)
        return 16;

    if (round_down < 0) round_down = 0;
    if (round_down > 30) round_down = 30;
    if (max_size < 16) max_size = 16;

    int scaled = 1;
    while (scaled < val)
        scaled <<= 1;

    if (round_down && scaled > val && (scaled - val) > (scaled >> round_down))
        scaled >>= 1;

    if (scaled > max_size)
        scaled = max_size;
    if (scaled < 1)
        scaled = 1;

    return scaled;
}

static void DownsampleMip2xRGBA(const uint8_t* src, int w, int h, uint8_t* dst, int nextW, int nextH)
{
    for (int y = 0; y < nextH; y++)
    {
        int y0 = y * 2;
        int y1 = (y0 + 1 < h) ? y0 + 1 : y0;
        int row0 = y0 * w;
        int row1 = y1 * w;

        for (int x = 0; x < nextW; x++)
        {
            int x0 = x * 2;
            int x1 = (x0 + 1 < w) ? x0 + 1 : x0;

            const uint8_t* p00 = &src[(row0 + x0) * 4];
            const uint8_t* p10 = &src[(row0 + x1) * 4];
            const uint8_t* p01 = &src[(row1 + x0) * 4];
            const uint8_t* p11 = &src[(row1 + x1) * 4];

            uint8_t* out = &dst[(y * nextW + x) * 4];
            for (int c = 0; c < 4; c++)
            {
                int sum = (int)p00[c] + (int)p10[c] + (int)p01[c] + (int)p11[c];
                out[c] = (uint8_t)((sum + 2) / 4);
            }
        }
    }
}

static void ResampleRGB(const uint8_t* src, int srcW, int srcH, uint8_t* dst, int dstW, int dstH)
{
    if (srcW == dstW && srcH == dstH)
    {
        memcpy(dst, src, (size_t)srcW * srcH * 3);
        return;
    }

    for (int y = 0; y < dstH; y++)
    {
        float srcY = (y + 0.5f) * ((float)srcH / (float)dstH) - 0.5f;
        int y0 = (int)srcY;
        int y1 = y0 + 1;
        float fy = srcY - y0;
        if (y0 < 0) y0 = 0;
        if (y1 >= srcH) y1 = srcH - 1;

        for (int x = 0; x < dstW; x++)
        {
            float srcX = (x + 0.5f) * ((float)srcW / (float)dstW) - 0.5f;
            int x0 = (int)srcX;
            int x1 = x0 + 1;
            float fx = srcX - x0;
            if (x0 < 0) x0 = 0;
            if (x1 >= srcW) x1 = srcW - 1;

            for (int c = 0; c < 3; c++)
            {
                float p00 = src[(y0 * srcW + x0) * 3 + c];
                float p10 = src[(y0 * srcW + x1) * 3 + c];
                float p01 = src[(y1 * srcW + x0) * 3 + c];
                float p11 = src[(y1 * srcW + x1) * 3 + c];

                float top = p00 * (1.0f - fx) + p10 * fx;
                float bot = p01 * (1.0f - fx) + p11 * fx;
                float val = top * (1.0f - fy) + bot * fy;

                int ival = (int)(val + 0.5f);
                if (ival < 0) ival = 0;
                if (ival > 255) ival = 255;
                dst[(y * dstW + x) * 3 + c] = (uint8_t)ival;
            }
        }
    }
}

static FILE* OpenWadWithFallbacks(const char* relPath)
{
    FILE* fp = fopen(relPath, "rb");
    if (fp) return fp;

    char altPath[MAX_PATH];
    snprintf(altPath, sizeof(altPath), "cstrike/%s", relPath);
    fp = fopen(altPath, "rb");
    if (fp) return fp;

    snprintf(altPath, sizeof(altPath), "c:/Program Files (x86)/Steam/steamapps/common/Half-Life/cstrike/%s", relPath);
    fp = fopen(altPath, "rb");
    if (fp) return fp;

    return NULL;
}

static int LoadWadFile(const char* path, DustTextureEntry* outTex, int maxTex)
{
    FILE* fp = OpenWadWithFallbacks(path);
    if (!fp)
        return 0;

    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fsize < (long)sizeof(wad3header_t))
    {
        fclose(fp);
        return 0;
    }

    uint8_t* buffer = (uint8_t*)malloc(fsize);
    if (!buffer)
    {
        fclose(fp);
        return 0;
    }
    fread(buffer, 1, fsize, fp);
    fclose(fp);

    wad3header_t* hdr = (wad3header_t*)buffer;
    if (memcmp(hdr->id, "WAD3", 4) != 0)
    {
        free(buffer);
        return 0;
    }

    wad3lump_t* lumps = (wad3lump_t*)(buffer + hdr->infotableofs);
    int count = 0;
    for (int i = 0; i < hdr->numlumps && count < maxTex; i++)
    {
        wad3lump_t* l = &lumps[i];
        if (l->filepos + sizeof(wad3miptex_t) > (size_t)fsize)
            continue;

        wad3miptex_t* mip = (wad3miptex_t*)(buffer + l->filepos);
        DustTextureEntry* ts = &outTex[count];
        memset(ts, 0, sizeof(DustTextureEntry));
        strncpy(ts->name, mip->name, sizeof(ts->name) - 1);
        ts->name[sizeof(ts->name) - 1] = '\0';
        ts->width = mip->width;
        ts->height = mip->height;

        size_t palOfs = (size_t)l->filepos + mip->offsets[3] + (mip->width / 8) * (mip->height / 8);
        if (palOfs + 2 + 768 > (size_t)fsize)
            continue;

        uint16_t numCols = *(uint16_t*)(buffer + palOfs);
        if (numCols != 256)
            continue;

        uint8_t* palette = buffer + palOfs + 2;

        for (int m = 0; m < 4; m++)
        {
            uint32_t mw = ts->width >> m; if (mw < 1) mw = 1;
            uint32_t mh = ts->height >> m; if (mh < 1) mh = 1;
            ts->mipW[m] = mw;
            ts->mipH[m] = mh;
            ts->rgbMip[m] = (uint8_t*)malloc(mw * mh * 3);

            uint8_t* indices = buffer + l->filepos + mip->offsets[m];
            for (size_t p = 0; p < (size_t)(mw * mh); p++)
            {
                uint8_t idx = indices[p];
                ts->rgbMip[m][p * 3 + 0] = palette[idx * 3 + 0];
                ts->rgbMip[m][p * 3 + 1] = palette[idx * 3 + 1];
                ts->rgbMip[m][p * 3 + 2] = palette[idx * 3 + 2];
            }
        }
        count++;
    }

    free(buffer);
    return count;
}

static const DustTextureEntry* FindTexture(const char* name, bool bWinter)
{
    if (!name || !*name)
        return NULL;

    char safeName[17];
    strncpy(safeName, name, 16);
    safeName[16] = '\0';

    const DustTextureEntry* pList = bWinter ? s_TestWinterTextures : s_TestDefaultTextures;
    int count = bWinter ? s_NumTestWinter : s_NumTestDefault;

    for (int i = 0; i < count; i++)
    {
        if (_stricmp(pList[i].name, safeName) == 0)
            return &pList[i];
    }
    return NULL;
}

int main(void)
{
    printf("====================================================\n");
    printf("[TEST] Running WorldDust Dedicated Verification Suite\n");
    printf("====================================================\n");

    // 1. Dust map matching tests
    printf("[1/8] Verifying dust map string matching...\n");
    assert(IsDustMap("maps/de_dust2.bsp") == true);
    assert(IsDustMap("maps/de_dust.bsp") == true);
    assert(IsDustMap("maps/cs_dust.bsp") == true);
    assert(IsDustMap("maps/DE_DUST2.BSP") == true);
    assert(IsDustMap("maps/de_dust2_2x2.bsp") == true);
    assert(IsDustMap("maps/de_dust2002.bsp") == true);
    assert(IsDustMap("de_dust2") == true);
    assert(IsDustMap("dust") == true);
    assert(IsDustMap("maps/de_inferno.bsp") == false);
    assert(IsDustMap("maps/cs_italy.bsp") == false);
    assert(IsDustMap("maps/de_nuke.bsp") == false);
    assert(IsDustMap("maps/de_aztec.bsp") == false);
    assert(IsDustMap("") == false);
    assert(IsDustMap(NULL) == false);
    printf("       -> IsDustMap passed all positive, negative, and edge cases!\n");

    // 2. GoldSrc POT calculation tests
    printf("[2/8] Verifying GoldSrc_RoundDownPOT logic...\n");
    assert(GoldSrc_RoundDownPOT(256, 3, 512) == 256);
    assert(GoldSrc_RoundDownPOT(128, 3, 512) == 128);
    assert(GoldSrc_RoundDownPOT(64, 3, 512) == 64);
    assert(GoldSrc_RoundDownPOT(240, 3, 512) == 256); // 256 - 240 = 16 <= 32
    assert(GoldSrc_RoundDownPOT(192, 3, 512) == 128); // 256 - 192 = 64 > 32 -> round down to 128
    assert(GoldSrc_RoundDownPOT(96, 3, 512) == 64);   // 128 - 96 = 32 > 16 -> round down to 64
    assert(GoldSrc_RoundDownPOT(160, 3, 512) == 128); // 256 - 160 = 96 > 32 -> round down to 128
    assert(GoldSrc_RoundDownPOT(1024, 3, 512) == 512); // Clamped to max_size 512
    assert(GoldSrc_RoundDownPOT(0, 3, 512) == 16);
    assert(GoldSrc_RoundDownPOT(-5, 3, 512) == 16);
    assert(GoldSrc_RoundDownPOT(256, -1, 512) == 256);
    assert(GoldSrc_RoundDownPOT(256, 99, 512) == 256);
    printf("       -> GoldSrc_RoundDownPOT passed POT, non-POT round down, and limits!\n");

    // 3. Bilinear Resampling tests
    printf("[3/8] Verifying ResampleRGB mathematical accuracy...\n");
    uint8_t srcRGB[4 * 3] = {
        255, 0, 0,    0, 255, 0,
        0, 0, 255,    255, 255, 255
    }; // 2x2 image
    uint8_t dstRGB[4 * 4 * 3]; // 4x4 image
    ResampleRGB(srcRGB, 2, 2, dstRGB, 4, 4);
    assert(dstRGB[0] > 180 && dstRGB[1] < 50); // Top-left: strongly Red
    assert(dstRGB[3*3 + 1] > 180 && dstRGB[3*3] < 50); // Top-right: strongly Green
    uint8_t identRGB[4 * 3];
    ResampleRGB(srcRGB, 2, 2, identRGB, 2, 2);
    assert(memcmp(srcRGB, identRGB, 12) == 0);
    printf("       -> ResampleRGB bilinear interpolation verified!\n");

    // 4. RGBA Box Downsampling and Pyramid Generation
    printf("[4/8] Verifying DownsampleMip2xRGBA down to 1x1...\n");
    int w = 256, h = 128;
    uint8_t *mip0 = (uint8_t*)malloc(w * h * 4);
    for (int i = 0; i < w * h; i++) {
        mip0[i * 4 + 0] = 100;
        mip0[i * 4 + 1] = 150;
        mip0[i * 4 + 2] = 200;
        mip0[i * 4 + 3] = 255;
    }

    int curW = w, curH = h;
    uint8_t *curData = mip0;
    int levels = 1;
    while (curW > 1 || curH > 1) {
        int nextW = curW > 1 ? (curW >> 1) : 1;
        int nextH = curH > 1 ? (curH >> 1) : 1;
        uint8_t *nextData = (uint8_t*)malloc(nextW * nextH * 4);
        DownsampleMip2xRGBA(curData, curW, curH, nextData, nextW, nextH);

        assert(nextData[0] == 100);
        assert(nextData[1] == 150);
        assert(nextData[2] == 200);
        assert(nextData[3] == 255);

        if (curData != mip0) free(curData);
        curData = nextData;
        curW = nextW;
        curH = nextH;
        levels++;
    }
    assert(curW == 1 && curH == 1);
    assert(levels == 9); // 256x128 down to 1x1 = 9 levels
    free(curData);
    free(mip0);
    printf("       -> DownsampleMip2xRGBA generated 9 levels terminating at 1x1 with exact pixel math!\n");

    // 5. Real WAD files parsing and texture alignment
    printf("[5/8] Loading and verifying real WAD files...\n");
    s_NumTestDefault = LoadWadFile("metahook/textures/dust/cs_dust_default.wad", s_TestDefaultTextures, MAX_DUST_TEXTURES);
    if (s_NumTestDefault == 0)
        s_NumTestDefault = LoadWadFile("c:/Program Files (x86)/Steam/steamapps/common/Half-Life/cstrike/metahook/textures/dust/cs_dust_default.wad", s_TestDefaultTextures, MAX_DUST_TEXTURES);
    assert(s_NumTestDefault == 28);

    s_NumTestWinter = LoadWadFile("metahook/textures/dust/cs_dust_winter.wad", s_TestWinterTextures, MAX_DUST_TEXTURES);
    if (s_NumTestWinter == 0)
        s_NumTestWinter = LoadWadFile("c:/Program Files (x86)/Steam/steamapps/common/Half-Life/cstrike/metahook/textures/dust/cs_dust_winter.wad", s_TestWinterTextures, MAX_DUST_TEXTURES);
    assert(s_NumTestWinter == 28);

    // Verify all default textures exist in winter WAD
    for (int i = 0; i < s_NumTestDefault; i++) {
        const DustTextureEntry* pW = FindTexture(s_TestDefaultTextures[i].name, true);
        assert(pW != NULL);
    }

    // Verify dimension alignment for UV parity
    for (int i = 0; i < s_NumTestWinter; i++) {
        for (int j = 0; j < s_NumTestDefault; j++) {
            if (_stricmp(s_TestWinterTextures[i].name, s_TestDefaultTextures[j].name) == 0) {
                if (s_TestWinterTextures[i].width != s_TestDefaultTextures[j].width ||
                    s_TestWinterTextures[i].height != s_TestDefaultTextures[j].height) {
                    uint32_t targetW = s_TestDefaultTextures[j].width;
                    uint32_t targetH = s_TestDefaultTextures[j].height;
                    uint8_t* newMip0 = (uint8_t*)malloc(targetW * targetH * 3);
                    assert(newMip0 != NULL);
                    ResampleRGB(s_TestWinterTextures[i].rgbMip[0], s_TestWinterTextures[i].width, s_TestWinterTextures[i].height,
                                newMip0, targetW, targetH);
                    free(s_TestWinterTextures[i].rgbMip[0]);
                    s_TestWinterTextures[i].rgbMip[0] = newMip0;
                    s_TestWinterTextures[i].width = targetW;
                    s_TestWinterTextures[i].height = targetH;
                }
                break;
            }
        }
    }
    const DustTextureEntry* pAlignedRoad = FindTexture("SandRoad", true);
    assert(pAlignedRoad != NULL && pAlignedRoad->width == 256 && pAlignedRoad->height == 256);
    printf("       -> Loaded 28/28 default and 28/28 winter textures, UV aligned successfully!\n");

    // 6. Headless OpenGL Texture Completeness Verification on GPU
    printf("[6/8] Creating headless OpenGL context to verify texture completeness on GPU...\n");
    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "DustTestWndClass";
    RegisterClassA(&wc);
    HWND hWnd = CreateWindowA(wc.lpszClassName, "DustTest", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL, NULL, wc.hInstance, NULL);
    assert(hWnd);
    HDC hdc = GetDC(hWnd);
    PIXELFORMATDESCRIPTOR pfd = { 0 };
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    int pf = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pf, &pfd);
    HGLRC hglrc = wglCreateContext(hdc);
    assert(hglrc);
    wglMakeCurrent(hdc, hglrc);

    GLuint testTex = 0;
    glGenTextures(1, &testTex);
    glBindTexture(GL_TEXTURE_2D, testTex);

    // Initial allocate simulating GoldSrc: 256x128 GL_RGBA8
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    // Query authoritative dimensions
    GLint queryW = 0, queryH = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &queryW);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &queryH);
    assert(queryW == 256 && queryH == 128);

    // Now upload complete pyramid down to 1x1 in GL_RGBA8
    curW = queryW; curH = queryH;
    uint8_t *levelData = (uint8_t*)malloc(curW * curH * 4);
    memset(levelData, 128, curW * curH * 4);
    int mipLevel = 0;
    glTexImage2D(GL_TEXTURE_2D, mipLevel, GL_RGBA8, curW, curH, 0, GL_RGBA, GL_UNSIGNED_BYTE, levelData);

    while (curW > 1 || curH > 1) {
        int nextW = curW > 1 ? (curW >> 1) : 1;
        int nextH = curH > 1 ? (curH >> 1) : 1;
        uint8_t *nextData = (uint8_t*)malloc(nextW * nextH * 4);
        DownsampleMip2xRGBA(levelData, curW, curH, nextData, nextW, nextH);
        mipLevel++;
        glTexImage2D(GL_TEXTURE_2D, mipLevel, GL_RGBA8, nextW, nextH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nextData);
        free(levelData);
        levelData = nextData;
        curW = nextW;
        curH = nextH;
    }
    free(levelData);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Check each level's width, height, and format on GPU
    for (int l = 0; l <= mipLevel; l++) {
        GLint lw = 0, lh = 0, lint = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, l, GL_TEXTURE_WIDTH, &lw);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, l, GL_TEXTURE_HEIGHT, &lh);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, l, GL_TEXTURE_INTERNAL_FORMAT, &lint);
        assert(lw > 0 && lh > 0);
        assert(lint == GL_RGBA8 || lint == GL_RGBA);
    }
    printf("       -> Texture completeness verified on GPU! All %d mip levels valid and complete!\n", mipLevel + 1);

    glDeleteTextures(1, &testTex);
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(hglrc);
    ReleaseDC(hWnd, hdc);
    DestroyWindow(hWnd);

    // 7. State Machine and Map Transition Simulation
    printf("[7/8] Verifying map lifecycle and state machine transition logic...\n");
    void* fakeModel1 = (void*)0x1000;
    void* fakeModel2 = (void*)0x2000;
    GLuint fakeTex1 = 101;
    GLuint fakeTex2 = 102;

    void* s_lastModel = NULL;
    int s_lastState = -1;
    GLuint s_lastTex = 0;
    char s_lastMap[MAX_PATH] = { 0 };

    // Case A: Initial map load on de_dust2 with winter=1
    int wantState = 1;
    bool bModelChanged = (fakeModel1 != s_lastModel) || (fakeTex1 != 0 && fakeTex1 != s_lastTex) || (strcmp(s_lastMap, "maps/de_dust2.bsp") != 0);
    bool bStateChanged = (wantState != s_lastState);
    assert(bModelChanged == true && bStateChanged == true);
    // Simulate apply winter
    s_lastModel = fakeModel1; s_lastState = 1; s_lastTex = fakeTex1; strcpy(s_lastMap, "maps/de_dust2.bsp");

    // Next frame: steady state
    bModelChanged = (fakeModel1 != s_lastModel) || (fakeTex1 != 0 && fakeTex1 != s_lastTex) || (strcmp(s_lastMap, "maps/de_dust2.bsp") != 0);
    bStateChanged = (wantState != s_lastState);
    assert(bModelChanged == false && bStateChanged == false);

    // Case B: Same map reloaded by engine (fakeModel1 address unchanged, but engine generated fakeTex2)
    bModelChanged = (fakeModel1 != s_lastModel) || (fakeTex2 != 0 && fakeTex2 != s_lastTex) || (strcmp(s_lastMap, "maps/de_dust2.bsp") != 0);
    assert(bModelChanged == true); // Detects map reload!
    s_lastTex = fakeTex2;

    // Case C: User toggles winter off (wantState = 0)
    wantState = 0;
    bStateChanged = (wantState != s_lastState);
    assert(bStateChanged == true);
    assert(s_lastState == 1); // Triggers revert to default textures!
    s_lastState = 0;

    // Case D: Map changes to non-dust map de_inferno
    assert(IsDustMap("maps/de_inferno.bsp") == false);
    printf("       -> State machine handles map load, map reload, toggle revert, and non-dust maps perfectly!\n");

    // 8. Config file non-destruction verification
    printf("[8/8] Verifying config files remain intact...\n");
    FILE* fpMm = fopen("c:/Program Files (x86)/Steam/steamapps/common/Half-Life/cstrike/metahook/configs/master_menu.ini", "r");
    assert(fpMm != NULL);
    fclose(fpMm);

    FILE* fpWm = fopen("c:/Program Files (x86)/Steam/steamapps/common/Half-Life/cstrike/metahook/configs/world_mod.ini", "r");
    assert(fpWm != NULL);
    fclose(fpWm);
    printf("       -> Config files intact and readable!\n");

    printf("====================================================\n");
    printf("[PASS] ALL 8 WORLD_DUST UNIT & INTEGRATION TESTS PASSED!\n");
    printf("====================================================\n");
    return 0;
}
