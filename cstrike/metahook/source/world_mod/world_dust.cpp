#include <metahook.h>
#include <cvardef.h>
#include <com_model.h>
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include "gl_framework.h"
#include "plugins.h"
#include "world_dust.h"

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif

#ifndef GL_TEXTURE_BINDING_2D
#define GL_TEXTURE_BINDING_2D 0x8069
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
static DustTextureEntry s_DefaultTextures[MAX_DUST_TEXTURES];
static int s_NumDefaultTextures = 0;

static DustTextureEntry s_WinterTextures[MAX_DUST_TEXTURES];
static int s_NumWinterTextures = 0;

static bool s_bLoaded = false;
static bool s_bCurrentlyWinter = false;
static bool s_bWorldDustRegisteredCvar = false;
static bool s_bInitMatchedIni = false;
static bool s_bSyncedIniOnFirstVidInit = false;

static model_t *s_pLastAppliedModel = NULL;
static int s_iLastAppliedState = -1; // -1: unapplied, 0: default, 1: winter
static GLuint s_uLastFirstTexNum = 0;
static char s_szLastAppliedMap[MAX_PATH] = { 0 };

static void EnsureActiveTextureProc(void)
{
    if (!pglActiveTexture)
    {
        pglActiveTexture = (PFNGLACTIVETEXTUREPROC)wglGetProcAddress("glActiveTexture");
        if (!pglActiveTexture)
            pglActiveTexture = (PFNGLACTIVETEXTUREPROC)wglGetProcAddress("glActiveTextureARB");
    }
}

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

static int GoldSrc_RoundDownPOT(int val)
{
    if (val <= 0)
        return 16;

    int round_down = 3;
    cvar_t *cv = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("gl_round_down") : NULL;
    if (cv)
        round_down = (int)cv->value;
    if (round_down < 0) round_down = 0;
    if (round_down > 30) round_down = 30;

    int max_size = 512;
    cvar_t *cvMax = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("gl_max_size") : NULL;
    if (cvMax && cvMax->value > 0)
        max_size = (int)cvMax->value;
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

static FILE* OpenConfigWithFallbacks(const char* relPath)
{
    if (!relPath || !*relPath)
        return NULL;

    const char* pGameDir = (gEngfuncs.pfnGetGameDirectory) ? gEngfuncs.pfnGetGameDirectory() : "cstrike";
    char pathBuf[MAX_PATH];

    if (pGameDir && *pGameDir)
    {
        snprintf(pathBuf, sizeof(pathBuf), "%s/%s", pGameDir, relPath);
        FILE* fp = fopen(pathBuf, "rt");
        if (fp) return fp;
    }

    FILE* fp = fopen(relPath, "rt");
    if (fp) return fp;

    snprintf(pathBuf, sizeof(pathBuf), "cstrike/%s", relPath);
    fp = fopen(pathBuf, "rt");
    if (fp) return fp;

    snprintf(pathBuf, sizeof(pathBuf), "c:/Program Files (x86)/Steam/steamapps/common/Half-Life/cstrike/%s", relPath);
    fp = fopen(pathBuf, "rt");
    if (fp) return fp;

    return NULL;
}

static bool ParseWinterDustFromIniFile(FILE* fp, const char* requiredSection, bool* outWinterDust)
{
    if (!fp)
        return false;

    char currentSection[64] = "";
    char line[512];
    bool found = false;

    while (fgets(line, sizeof(line), fp))
    {
        char* p = line;
        while (*p && isspace((unsigned char)*p))
            p++;

        if (*p == ';' || *p == '#' || *p == '\0')
            continue;

        if (*p == '[')
        {
            char* end = strchr(p + 1, ']');
            if (end)
            {
                *end = '\0';
                char* sec = p + 1;
                while (*sec && isspace((unsigned char)*sec)) sec++;
                size_t len = strlen(sec);
                while (len > 0 && isspace((unsigned char)sec[len - 1]))
                    sec[--len] = '\0';
                strncpy(currentSection, sec, sizeof(currentSection) - 1);
                currentSection[sizeof(currentSection) - 1] = '\0';
            }
            continue;
        }

        char* eq = strchr(p, '=');
        if (!eq)
            continue;

        *eq = '\0';
        char* key = p;
        char* val = eq + 1;

        size_t keyLen = strlen(key);
        while (keyLen > 0 && isspace((unsigned char)key[keyLen - 1]))
            key[--keyLen] = '\0';

        while (*val && isspace((unsigned char)*val))
            val++;
        size_t valLen = strlen(val);
        while (valLen > 0 && isspace((unsigned char)val[valLen - 1]))
            val[--valLen] = '\0';

        if ((!requiredSection || _stricmp(currentSection, requiredSection) == 0) &&
            _stricmp(key, "winter_dust") == 0)
        {
            if (outWinterDust)
                *outWinterDust = (atoi(val) != 0);
            found = true;
            break;
        }
    }

    fclose(fp);
    return found;
}

static bool ReadWinterDustFromIni(bool* outWinterDust)
{
    FILE* fp = OpenConfigWithFallbacks("metahook/configs/master_menu.ini");
    if (fp && ParseWinterDustFromIniFile(fp, "World", outWinterDust))
        return true;

    fp = OpenConfigWithFallbacks("metahook/configs/world_mod.ini");
    if (fp && ParseWinterDustFromIniFile(fp, NULL, outWinterDust))
        return true;

    return false;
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

    const DustTextureEntry* pList = bWinter ? s_WinterTextures : s_DefaultTextures;
    int count = bWinter ? s_NumWinterTextures : s_NumDefaultTextures;

    for (int i = 0; i < count; i++)
    {
        if (_stricmp(pList[i].name, safeName) == 0)
            return &pList[i];
    }
    return NULL;
}

void WorldDust_Init(void)
{
    if (s_bLoaded)
        return;

    // Register CVar wm_winter_dust (without FCVAR_ARCHIVE) if not already registered by master_menu
    cvar_t *cv = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("wm_winter_dust") : NULL;
    if (!cv)
    {
        bool bIniWinter = true;
        ReadWinterDustFromIni(&bIniWinter);
        if (gEngfuncs.pfnRegisterVariable)
        {
            gEngfuncs.pfnRegisterVariable((char*)"wm_winter_dust", (char*)(bIniWinter ? "1" : "0"), 0);
            s_bWorldDustRegisteredCvar = true;
        }
    }
    else
    {
        bool bIniWinter = true;
        if (ReadWinterDustFromIni(&bIniWinter))
            s_bInitMatchedIni = ((cv->value != 0.0f) == bIniWinter);
    }

    const char* pGameDir = (gEngfuncs.pfnGetGameDirectory) ? gEngfuncs.pfnGetGameDirectory() : "cstrike";
    char szDefPath[MAX_PATH];
    char szWinPath[MAX_PATH];
    snprintf(szDefPath, sizeof(szDefPath), "%s/metahook/textures/dust/cs_dust_default.wad", pGameDir);
    snprintf(szWinPath, sizeof(szWinPath), "%s/metahook/textures/dust/cs_dust_winter.wad", pGameDir);

    s_NumDefaultTextures = LoadWadFile(szDefPath, s_DefaultTextures, MAX_DUST_TEXTURES);
    if (s_NumDefaultTextures == 0)
        s_NumDefaultTextures = LoadWadFile("metahook/textures/dust/cs_dust_default.wad", s_DefaultTextures, MAX_DUST_TEXTURES);

    s_NumWinterTextures = LoadWadFile(szWinPath, s_WinterTextures, MAX_DUST_TEXTURES);
    if (s_NumWinterTextures == 0)
        s_NumWinterTextures = LoadWadFile("metahook/textures/dust/cs_dust_winter.wad", s_WinterTextures, MAX_DUST_TEXTURES);

    if (s_NumDefaultTextures > 0 && s_NumWinterTextures > 0)
    {
        // Align winter texture dimensions to match default texture dimensions for 100% UV parity
        for (int i = 0; i < s_NumWinterTextures; i++)
        {
            for (int j = 0; j < s_NumDefaultTextures; j++)
            {
                if (_stricmp(s_WinterTextures[i].name, s_DefaultTextures[j].name) == 0)
                {
                    if (s_WinterTextures[i].width != s_DefaultTextures[j].width ||
                        s_WinterTextures[i].height != s_DefaultTextures[j].height)
                    {
                        uint32_t targetW = s_DefaultTextures[j].width;
                        uint32_t targetH = s_DefaultTextures[j].height;

                        uint8_t* newMip0 = (uint8_t*)malloc(targetW * targetH * 3);
                        if (newMip0)
                        {
                            ResampleRGB(s_WinterTextures[i].rgbMip[0], s_WinterTextures[i].width, s_WinterTextures[i].height,
                                        newMip0, targetW, targetH);

                            free(s_WinterTextures[i].rgbMip[0]);
                            s_WinterTextures[i].rgbMip[0] = newMip0;
                            s_WinterTextures[i].width = targetW;
                            s_WinterTextures[i].height = targetH;
                            s_WinterTextures[i].mipW[0] = targetW;
                            s_WinterTextures[i].mipH[0] = targetH;
                        }
                    }
                    break;
                }
            }
        }
        s_bLoaded = true;
    }
}

void WorldDust_Apply(bool bWinter)
{
    if (!s_bLoaded)
    {
        WorldDust_Init();
        if (!s_bLoaded)
            return;
    }

    cl_entity_t *world = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(0) : NULL;
    if (!world || !world->model)
        return;

    model_t *pWorld = world->model;
    if (!pWorld->textures || pWorld->numtextures <= 0)
        return;

    if (!IsDustMap(pWorld->name))
        return;

    EnsureActiveTextureProc();

    // 1. Save and set active texture unit to GL_TEXTURE0
    GLint prevActiveTexture = GL_TEXTURE0;
    if (pglActiveTexture)
    {
        glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTexture);
        if (prevActiveTexture != GL_TEXTURE0)
        {
            pglActiveTexture(GL_TEXTURE0);
        }
    }

    // 2. Save 2D texture binding on GL_TEXTURE0
    GLint prevBoundTex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevBoundTex);

    // 3. Save unpack alignment and set to 1
    GLint prevUnpackAlign = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    int swappedCount = 0;

    for (int i = 0; i < pWorld->numtextures; i++)
    {
        texture_t *pTex = pWorld->textures[i];
        if (!pTex || pTex->gl_texturenum <= 0 || !pTex->name[0])
            continue;

        const DustTextureEntry *pEntry = FindTexture(pTex->name, bWinter);
        if (!pEntry || !pEntry->rgbMip[0])
            continue;

        glBindTexture(GL_TEXTURE_2D, pTex->gl_texturenum);

        // Query authoritative dimensions allocated by GoldSrc for this texture
        GLint glW = 0, glH = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &glW);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &glH);

        // Fallback: GoldSrc POT calculation
        if (glW <= 0 || glH <= 0)
        {
            int baseW = pTex->width > 0 ? (int)pTex->width : (int)pEntry->width;
            int baseH = pTex->height > 0 ? (int)pTex->height : (int)pEntry->height;
            glW = GoldSrc_RoundDownPOT(baseW);
            glH = GoldSrc_RoundDownPOT(baseH);
        }

        if (glW < 16) glW = 16;
        if (glW > 2048) glW = 2048;
        if (glH < 16) glH = 16;
        if (glH > 2048) glH = 2048;

        // Resample Level 0 to (glW, glH) and expand to RGBA8 (alpha = 255)
        uint8_t *pLevel0RGBA = (uint8_t*)malloc((size_t)glW * glH * 4);
        if (!pLevel0RGBA)
            continue;

        if ((int)pEntry->width == glW && (int)pEntry->height == glH)
        {
            const uint8_t *srcRGB = pEntry->rgbMip[0];
            for (int p = 0; p < glW * glH; p++)
            {
                pLevel0RGBA[p * 4 + 0] = srcRGB[p * 3 + 0];
                pLevel0RGBA[p * 4 + 1] = srcRGB[p * 3 + 1];
                pLevel0RGBA[p * 4 + 2] = srcRGB[p * 3 + 2];
                pLevel0RGBA[p * 4 + 3] = 255;
            }
        }
        else
        {
            uint8_t *tempRGB = (uint8_t*)malloc((size_t)glW * glH * 3);
            if (tempRGB)
            {
                ResampleRGB(pEntry->rgbMip[0], pEntry->width, pEntry->height, tempRGB, glW, glH);
                for (int p = 0; p < glW * glH; p++)
                {
                    pLevel0RGBA[p * 4 + 0] = tempRGB[p * 3 + 0];
                    pLevel0RGBA[p * 4 + 1] = tempRGB[p * 3 + 1];
                    pLevel0RGBA[p * 4 + 2] = tempRGB[p * 3 + 2];
                    pLevel0RGBA[p * 4 + 3] = 255;
                }
                free(tempRGB);
            }
            else
            {
                free(pLevel0RGBA);
                continue;
            }
        }

        // Upload Level 0
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, glW, glH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pLevel0RGBA);

        // Build and upload complete mipmap pyramid down to 1x1
        int mipLevel = 0;
        int curW = glW;
        int curH = glH;
        uint8_t *pCurrentData = pLevel0RGBA;
        bool bCompletePyramid = true;

        while (curW > 1 || curH > 1)
        {
            int nextW = curW > 1 ? (curW >> 1) : 1;
            int nextH = curH > 1 ? (curH >> 1) : 1;

            uint8_t *pNextData = (uint8_t*)malloc((size_t)nextW * nextH * 4);
            if (!pNextData)
            {
                bCompletePyramid = false;
                break;
            }

            DownsampleMip2xRGBA(pCurrentData, curW, curH, pNextData, nextW, nextH);

            mipLevel++;
            glTexImage2D(GL_TEXTURE_2D, mipLevel, GL_RGBA8, nextW, nextH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pNextData);

            if (pCurrentData != pLevel0RGBA)
                free(pCurrentData);

            pCurrentData = pNextData;
            curW = nextW;
            curH = nextH;
        }

        if (pCurrentData != pLevel0RGBA)
            free(pCurrentData);
        free(pLevel0RGBA);

        if (bCompletePyramid && curW == 1 && curH == 1)
        {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        }
        else
        {
            // Defensive: if downsample couldn't reach 1x1, avoid incomplete mipmap disable
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        swappedCount++;
    }

    // Restore OpenGL state
    glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpackAlign);
    glBindTexture(GL_TEXTURE_2D, prevBoundTex);
    if (pglActiveTexture && prevActiveTexture != GL_TEXTURE0)
    {
        pglActiveTexture(prevActiveTexture);
    }

    if (swappedCount > 0)
    {
        s_bCurrentlyWinter = bWinter;
        s_pLastAppliedModel = pWorld;
        s_iLastAppliedState = bWinter ? 1 : 0;
        s_uLastFirstTexNum = (pWorld->numtextures > 0 && pWorld->textures[0]) ? pWorld->textures[0]->gl_texturenum : 0;
        if (pWorld->name[0])
        {
            strncpy(s_szLastAppliedMap, pWorld->name, sizeof(s_szLastAppliedMap) - 1);
            s_szLastAppliedMap[sizeof(s_szLastAppliedMap) - 1] = '\0';
        }
    }
}

void WorldDust_VidInit(void)
{
    s_pLastAppliedModel = NULL;
    s_iLastAppliedState = -1;
    s_uLastFirstTexNum = 0;
    s_szLastAppliedMap[0] = '\0';

    cvar_t *cv = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("wm_winter_dust") : NULL;
    bool bWantWinter = cv ? (cv->value != 0.0f) : true;

    if (!s_bSyncedIniOnFirstVidInit)
    {
        s_bSyncedIniOnFirstVidInit = true;
        bool bIniWinter = bWantWinter;
        if (ReadWinterDustFromIni(&bIniWinter))
        {
            // Sync from INI if master_menu did not register/override wm_winter_dust,
            // or if stale config.cfg clobbered the value between HUD_Init and HUD_VidInit.
            if (s_bWorldDustRegisteredCvar || !cv || (s_bInitMatchedIni && bWantWinter != bIniWinter))
            {
                bWantWinter = bIniWinter;
                if (!cv && gEngfuncs.pfnRegisterVariable)
                {
                    cv = gEngfuncs.pfnRegisterVariable((char*)"wm_winter_dust", (char*)(bIniWinter ? "1" : "0"), 0);
                    s_bWorldDustRegisteredCvar = true;
                }
                if (cv)
                {
                    cv->value = bIniWinter ? 1.0f : 0.0f;
                    if (gEngfuncs.Cvar_SetValue)
                        gEngfuncs.Cvar_SetValue("wm_winter_dust", cv->value);
                    if (gEngfuncs.Cvar_Set)
                        gEngfuncs.Cvar_Set("wm_winter_dust", (char*)(bIniWinter ? "1" : "0"));
                }
            }
        }
    }

    WorldDust_Apply(bWantWinter);
}

void WorldDust_Frame(void)
{
    if (!s_bLoaded)
    {
        WorldDust_Init();
        if (!s_bLoaded)
            return;
    }

    cl_entity_t *world = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(0) : NULL;
    if (!world || !world->model)
    {
        s_pLastAppliedModel = NULL;
        s_iLastAppliedState = -1;
        s_uLastFirstTexNum = 0;
        s_szLastAppliedMap[0] = '\0';
        return;
    }

    model_t *pWorld = world->model;
    if (!pWorld->textures || pWorld->numtextures <= 0)
        return;

    if (!IsDustMap(pWorld->name))
    {
        s_pLastAppliedModel = pWorld;
        s_iLastAppliedState = -1;
        s_uLastFirstTexNum = 0;
        s_szLastAppliedMap[0] = '\0';
        return;
    }

    cvar_t *cv = gEngfuncs.pfnGetCvarPointer ? gEngfuncs.pfnGetCvarPointer("wm_winter_dust") : NULL;
    bool bWantWinter = cv ? (cv->value != 0.0f) : true;
    int wantState = bWantWinter ? 1 : 0;

    GLuint firstTexNum = (pWorld->numtextures > 0 && pWorld->textures[0]) ? pWorld->textures[0]->gl_texturenum : 0;
    bool bModelOrMapChanged = (pWorld != s_pLastAppliedModel) ||
                              (firstTexNum != 0 && firstTexNum != s_uLastFirstTexNum) ||
                              (strncmp(s_szLastAppliedMap, pWorld->name, sizeof(s_szLastAppliedMap)) != 0);
    bool bStateChanged = (wantState != s_iLastAppliedState);

    if (bModelOrMapChanged || bStateChanged)
    {
        // Always upload the requested WAD (winter or default) instead of assuming
        // the base cstrike/cs_dust.wad contains default (non-winter) textures.
        WorldDust_Apply(bWantWinter);
    }
}

bool WorldDust_IsWinter(void)
{
    return s_bCurrentlyWinter;
}
