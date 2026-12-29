#include <metahook.h>
#include <cvardef.h>
#include <cl_entity.h>
#include <ref_params.h>
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "plugins.h"
#include "world_headshot.h"
#include "world_shader.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

typedef void (APIENTRY *PFN_HS_glActiveTexture)(GLenum texture);
typedef void (APIENTRY *PFN_HS_glUseProgram)(GLuint program);

static PFN_HS_glActiveTexture s_pglActiveTexture = NULL;
static PFN_HS_glUseProgram    s_pglUseProgram    = NULL;
static bool s_bGLProcsTried = false;

static void EnsureGLProcs(void)
{
    if (s_bGLProcsTried)
        return;
    s_bGLProcsTried = true;

    s_pglActiveTexture = (PFN_HS_glActiveTexture)wglGetProcAddress("glActiveTexture");
    s_pglUseProgram    = (PFN_HS_glUseProgram)wglGetProcAddress("glUseProgram");
    if (!s_pglActiveTexture || !s_pglUseProgram)
    {
        HMODULE hSDL = GetModuleHandleA("SDL2.dll");
        if (hSDL)
        {
            typedef void* (__cdecl *PFN_SDL_GL_GetProcAddress)(const char*);
            PFN_SDL_GL_GetProcAddress pSDL = (PFN_SDL_GL_GetProcAddress)GetProcAddress(hSDL, "SDL_GL_GetProcAddress");
            if (pSDL)
            {
                if (!s_pglActiveTexture) s_pglActiveTexture = (PFN_HS_glActiveTexture)pSDL("glActiveTexture");
                if (!s_pglUseProgram)    s_pglUseProgram    = (PFN_HS_glUseProgram)pSDL("glUseProgram");
            }
        }
    }
}

// ============================================================================
// CVar & Math Helpers
// ============================================================================
static inline bool GetHsBool(const char* name, bool defVal)
{
    if (!gEngfuncs.pfnGetCvarPointer) return defVal;
    cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
    return cv ? (cv->value > 0.5f) : defVal;
}

static inline float GetHsFloat(const char* name, float defVal)
{
    if (!gEngfuncs.pfnGetCvarPointer) return defVal;
    cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
    return cv ? cv->value : defVal;
}

static inline float ClampF(float v, float lo, float hi)
{
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static uint32_t s_Rng = 0x9E3779B9u;
static inline float Rand01(void)
{
    s_Rng = s_Rng * 1664525u + 1013904223u;
    return (float)(s_Rng >> 8) * (1.0f / 16777216.0f);
}

static inline float RandRange(float lo, float hi)
{
    return lo + (hi - lo) * Rand01();
}

static double GetNowSec(void)
{
    static LARGE_INTEGER s_freq = { 0 };
    if (s_freq.QuadPart == 0)
        QueryPerformanceFrequency(&s_freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)(s_freq.QuadPart > 0 ? s_freq.QuadPart : 1);
}

static void VecNorm(float v[3])
{
    float lenSq = v[0]*v[0] + v[1]*v[1] + v[2]*v[2];
    if (lenSq > 1e-8f)
    {
        float inv = 1.0f / sqrtf(lenSq);
        v[0] *= inv; v[1] *= inv; v[2] *= inv;
    }
    else
    {
        v[0] = 1.0f; v[1] = 0.0f; v[2] = 0.0f;
    }
}

static void VecCross(const float a[3], const float b[3], float out[3])
{
    out[0] = a[1]*b[2] - a[2]*b[1];
    out[1] = a[2]*b[0] - a[0]*b[2];
    out[2] = a[0]*b[1] - a[1]*b[0];
}

static void BuildBasisFromDir(const float dir[3], float right[3], float up[3])
{
    float ref[3] = { 0.0f, 0.0f, 1.0f };
    if (fabsf(dir[2]) > 0.92f)
    {
        ref[0] = 1.0f; ref[1] = 0.0f; ref[2] = 0.0f;
    }
    VecCross(dir, ref, right);
    VecNorm(right);
    VecCross(right, dir, up);
    VecNorm(up);
}

static void ResolveCstrikePath(const char* relPath, char* outPath, size_t outSize)
{
    char exePath[MAX_PATH] = { 0 };
    if (GetModuleFileNameA(NULL, exePath, sizeof(exePath)) > 0)
    {
        char* lastSlash = strrchr(exePath, '\\');
        if (!lastSlash) lastSlash = strrchr(exePath, '/');
        if (lastSlash) *lastSlash = '\0';
        snprintf(outPath, outSize, "%s\\cstrike\\%s", exePath, relPath);
    }
    else
    {
        snprintf(outPath, outSize, "cstrike\\%s", relPath);
    }
}

// ============================================================================
// PART 1: CS2 3-LAYER RAW WAV MIXER (44.1 kHz Stereo WinMM, 0% CPU idle)
//   No synthesis, no ducking, never modifies GoldSrc 'volume' cvar.
// ============================================================================
static const int kHsSampleRate = 44100;
static const int kHsBufFrames  = 512;  // ~11.6 ms per buffer
static const int kHsNumBuffers = 3;
static const int kHsMaxVoices  = 6;

enum Cs2ClipId
{
    CS2_CLIP_DINK = 0,        // headshot_armor_e1.wav
    CS2_CLIP_ARMOR_FLESH = 1, // headshot_armor_flesh.wav
    CS2_CLIP_NOARMOR_0 = 2,   // headshot_noarmor_01.wav .. 05.wav
    CS2_CLIP_NOARMOR_1 = 3,
    CS2_CLIP_NOARMOR_2 = 4,
    CS2_CLIP_NOARMOR_3 = 5,
    CS2_CLIP_NOARMOR_4 = 6,
    CS2_CLIP_KILL_DOOF = 7,   // kill_doof_01.wav (dry stereo UI kill sound)
    CS2_CLIP_COUNT
};

struct StereoClip
{
    float* L;
    float* R;
    int length;
};

struct HsVoice
{
    bool active;
    int clipId;
    float pos;
    float pitch;
    float gain;
};

static StereoClip s_Cs2Clips[CS2_CLIP_COUNT];
static int s_iCs2NoArmorCount = 0;
static int s_iCs2RealWavMask = 0; // bit0=dink, bit1=armor_flesh, bit2=noarmor, bit3=kill_doof

static bool s_bAudioLoaded = false;
static bool s_bAudioStarted = false;

static CRITICAL_SECTION s_AudioCS;
static bool s_bAudioCSInit = false;
static HANDLE s_hAudioThread = NULL;
static HANDLE s_hAudioWake = NULL;
static volatile LONG s_bAudioStop = 0;
static HsVoice s_Voices[kHsMaxVoices];
static volatile LONG s_bAnyVoiceActive = 0;
static float s_flEngineVol = 0.75f;

static void FreeStereoClip(StereoClip* c)
{
    if (c->L) { free(c->L); c->L = NULL; }
    if (c->R) { free(c->R); c->R = NULL; }
    c->length = 0;
}

static bool LoadWavStereo44k(const char* path, StereoClip* outClip)
{
    FILE* fp = fopen(path, "rb");
    if (!fp) return false;

    uint8_t hdr[12];
    if (fread(hdr, 1, 12, fp) != 12 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0)
    {
        fclose(fp);
        return false;
    }

    uint16_t audioFmt = 0, numCh = 0, bits = 0;
    uint32_t sampleRate = 0;
    uint8_t* rawData = NULL;
    uint32_t rawSize = 0;

    while (!feof(fp))
    {
        uint8_t chHdr[8];
        if (fread(chHdr, 1, 8, fp) != 8) break;
        uint32_t chSize = (uint32_t)chHdr[4] | ((uint32_t)chHdr[5] << 8) |
                          ((uint32_t)chHdr[6] << 16) | ((uint32_t)chHdr[7] << 24);
        if (memcmp(chHdr, "fmt ", 4) == 0 && chSize >= 16)
        {
            uint8_t fmt[16];
            if (fread(fmt, 1, 16, fp) != 16) break;
            audioFmt   = (uint16_t)(fmt[0] | (fmt[1] << 8));
            numCh      = (uint16_t)(fmt[2] | (fmt[3] << 8));
            sampleRate = (uint32_t)(fmt[4] | (fmt[5] << 8) | (fmt[6] << 16) | (fmt[7] << 24));
            bits       = (uint16_t)(fmt[14] | (fmt[15] << 8));
            if (chSize > 16) fseek(fp, (long)(chSize - 16), SEEK_CUR);
        }
        else if (memcmp(chHdr, "data", 4) == 0 && chSize > 0 && chSize < 16 * 1024 * 1024)
        {
            rawData = (uint8_t*)malloc(chSize);
            if (!rawData) break;
            rawSize = (uint32_t)fread(rawData, 1, chSize, fp);
        }
        else
        {
            fseek(fp, (long)chSize, SEEK_CUR);
        }
        if (chSize & 1) fseek(fp, 1, SEEK_CUR);
    }
    fclose(fp);

    if (!rawData || audioFmt != 1 || (bits != 8 && bits != 16) || numCh < 1 || numCh > 2 || sampleRate < 4000)
    {
        if (rawData) free(rawData);
        return false;
    }

    int bytesPerFrame = numCh * (bits / 8);
    int inFrames = (int)(rawSize / (uint32_t)bytesPerFrame);
    if (inFrames < 16) { free(rawData); return false; }

    float* inL = (float*)malloc(sizeof(float) * (size_t)inFrames);
    float* inR = (float*)malloc(sizeof(float) * (size_t)inFrames);
    if (!inL || !inR) { free(inL); free(inR); free(rawData); return false; }

    for (int i = 0; i < inFrames; i++)
    {
        int idx0 = i * bytesPerFrame;
        int idx1 = (numCh == 2) ? (idx0 + (bits / 8)) : idx0;
        if (bits == 8)
        {
            inL[i] = ((float)rawData[idx0] - 128.0f) / 128.0f;
            inR[i] = ((float)rawData[idx1] - 128.0f) / 128.0f;
        }
        else
        {
            inL[i] = (float)((int16_t)(rawData[idx0] | (rawData[idx0 + 1] << 8))) / 32768.0f;
            inR[i] = (float)((int16_t)(rawData[idx1] | (rawData[idx1 + 1] << 8))) / 32768.0f;
        }
    }
    free(rawData);

    int outFrames = (int)((double)inFrames * (double)kHsSampleRate / (double)sampleRate);
    if (outFrames < 16) outFrames = 16;
    if (outFrames > kHsSampleRate * 2) outFrames = kHsSampleRate * 2;

    float* oL = (float*)calloc((size_t)outFrames, sizeof(float));
    float* oR = (float*)calloc((size_t)outFrames, sizeof(float));
    if (!oL || !oR) { free(inL); free(inR); free(oL); free(oR); return false; }

    double ratio = (double)(inFrames - 1) / (double)(outFrames - 1 > 0 ? outFrames - 1 : 1);
    for (int i = 0; i < outFrames; i++)
    {
        double f = (double)i * ratio;
        int i0 = (int)f;
        int i1 = (i0 + 1 < inFrames) ? (i0 + 1) : i0;
        float frac = (float)(f - (double)i0);
        oL[i] = inL[i0] + (inL[i1] - inL[i0]) * frac;
        oR[i] = inR[i0] + (inR[i1] - inR[i0]) * frac;
    }
    free(inL);
    free(inR);

    FreeStereoClip(outClip);
    outClip->L = oL;
    outClip->R = oR;
    outClip->length = outFrames;
    return true;
}

static void PublishCs2WavMaskCvar(void)
{
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("wm_hs_cs2_wav_mask");
        if (cv)
            cv->value = (float)s_iCs2RealWavMask;
    }
}

static void LoadCs2RawAudioBank(void)
{
    if (s_bAudioLoaded)
        return;

    for (int i = 0; i < CS2_CLIP_COUNT; i++)
        FreeStereoClip(&s_Cs2Clips[i]);
    s_iCs2NoArmorCount = 0;
    s_iCs2RealWavMask = 0;

    char path[MAX_PATH];

    // 1. headshot_armor_e1.wav (fallback: dry unprocessed CS 1.6 bhit_helmet-1.wav)
    ResolveCstrikePath("metahook\\sounds\\headshot_armor_e1.wav", path, sizeof(path));
    if (LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_DINK]))
    {
        s_iCs2RealWavMask |= 1;
    }
    else
    {
        ResolveCstrikePath("sound\\player\\bhit_helmet-1.wav", path, sizeof(path));
        LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_DINK]);
    }

    // 2. headshot_armor_flesh.wav (fallback: dry unprocessed CS 1.6 bhit_flesh-2/1.wav)
    ResolveCstrikePath("metahook\\sounds\\headshot_armor_flesh.wav", path, sizeof(path));
    if (LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_ARMOR_FLESH]))
    {
        s_iCs2RealWavMask |= 2;
    }
    else
    {
        ResolveCstrikePath("sound\\player\\bhit_flesh-2.wav", path, sizeof(path));
        if (!LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_ARMOR_FLESH]))
        {
            ResolveCstrikePath("sound\\player\\bhit_flesh-1.wav", path, sizeof(path));
            LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_ARMOR_FLESH]);
        }
    }

    // 3. headshot_noarmor_01..05.wav (or headshot_noarmor.wav; fallback: CS 1.6 headshot1..3.wav)
    bool foundRealNoArmor = false;
    for (int k = 0; k < 5; k++)
    {
        char rel[64];
        snprintf(rel, sizeof(rel), "metahook\\sounds\\headshot_noarmor_0%d.wav", k + 1);
        ResolveCstrikePath(rel, path, sizeof(path));
        if (LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_NOARMOR_0 + s_iCs2NoArmorCount]))
        {
            s_iCs2NoArmorCount++;
            foundRealNoArmor = true;
        }
    }
    if (!foundRealNoArmor)
    {
        ResolveCstrikePath("metahook\\sounds\\headshot_noarmor.wav", path, sizeof(path));
        if (LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_NOARMOR_0]))
        {
            s_iCs2NoArmorCount = 1;
            foundRealNoArmor = true;
        }
    }
    if (foundRealNoArmor)
    {
        s_iCs2RealWavMask |= 4;
    }
    else
    {
        for (int k = 0; k < 3; k++)
        {
            char rel[64];
            snprintf(rel, sizeof(rel), "sound\\player\\headshot%d.wav", k + 1);
            ResolveCstrikePath(rel, path, sizeof(path));
            if (LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_NOARMOR_0 + s_iCs2NoArmorCount]))
                s_iCs2NoArmorCount++;
        }
    }

    // 4. kill_doof_01.wav (NO fake synthesized substitute)
    ResolveCstrikePath("metahook\\sounds\\kill_doof_01.wav", path, sizeof(path));
    if (LoadWavStereo44k(path, &s_Cs2Clips[CS2_CLIP_KILL_DOOF]))
    {
        s_iCs2RealWavMask |= 8;
    }

    s_bAudioLoaded = true;
    PublishCs2WavMaskCvar();
}

static void ReloadAllAudioClips(void)
{
    if (!s_bAudioCSInit)
    {
        s_bAudioLoaded = false;
        LoadCs2RawAudioBank();
        return;
    }

    EnterCriticalSection(&s_AudioCS);
    memset(s_Voices, 0, sizeof(s_Voices));
    InterlockedExchange(&s_bAnyVoiceActive, 0);
    s_bAudioLoaded = false;
    LoadCs2RawAudioBank();
    LeaveCriticalSection(&s_AudioCS);

    if (gEngfuncs.Con_Printf)
    {
        gEngfuncs.Con_Printf("[CS2 HS] Reloaded WAV bank (mask=0x%X: dink=%d flesh=%d noarmor=%d kill_doof=%d)\n",
                             s_iCs2RealWavMask,
                             (s_iCs2RealWavMask & 1) ? 1 : 0,
                             (s_iCs2RealWavMask & 2) ? 1 : 0,
                             (s_iCs2RealWavMask & 4) ? 1 : 0,
                             (s_iCs2RealWavMask & 8) ? 1 : 0);
    }
}

static DWORD WINAPI HeadshotAudioThread(LPVOID)
{
    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag      = WAVE_FORMAT_PCM;
    wfx.nChannels       = 2;
    wfx.nSamplesPerSec  = kHsSampleRate;
    wfx.wBitsPerSample  = 16;
    wfx.nBlockAlign     = (WORD)(wfx.nChannels * (wfx.wBitsPerSample / 8));
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HANDLE hWaveDone = CreateEventA(NULL, FALSE, FALSE, NULL);
    HWAVEOUT hwo = NULL;
    MMRESULT res = waveOutOpen(&hwo, WAVE_MAPPER, &wfx, (DWORD_PTR)hWaveDone, 0, CALLBACK_EVENT);
    if (res != MMSYSERR_NOERROR || !hwo)
    {
        if (hWaveDone) CloseHandle(hWaveDone);
        return 0;
    }

    int16_t bufs[kHsNumBuffers][kHsBufFrames * 2];
    WAVEHDR hdrs[kHsNumBuffers];
    memset(bufs, 0, sizeof(bufs));
    memset(hdrs, 0, sizeof(hdrs));

    for (int b = 0; b < kHsNumBuffers; b++)
    {
        hdrs[b].lpData = (LPSTR)bufs[b];
        hdrs[b].dwBufferLength = (DWORD)sizeof(bufs[b]);
        hdrs[b].dwFlags = 0;
        waveOutPrepareHeader(hwo, &hdrs[b], sizeof(WAVEHDR));
        hdrs[b].dwFlags |= WHDR_DONE;
    }

    while (InterlockedCompareExchange(&s_bAudioStop, 0, 0) == 0)
    {
        if (InterlockedCompareExchange(&s_bAnyVoiceActive, 0, 0) == 0)
        {
            WaitForSingleObject(s_hAudioWake, INFINITE);
            if (InterlockedCompareExchange(&s_bAudioStop, 0, 0) != 0)
                break;
        }

        bool submittedAny = false;
        bool stillActive = false;

        for (int b = 0; b < kHsNumBuffers; b++)
        {
            if (!(hdrs[b].dwFlags & WHDR_DONE))
            {
                stillActive = true;
                continue;
            }

            float mixL[kHsBufFrames];
            float mixR[kHsBufFrames];
            memset(mixL, 0, sizeof(mixL));
            memset(mixR, 0, sizeof(mixR));

            bool bufHasAudio = false;
            float engVol = 0.75f;

            EnterCriticalSection(&s_AudioCS);
            engVol = s_flEngineVol;
            for (int v = 0; v < kHsMaxVoices; v++)
            {
                HsVoice* vo = &s_Voices[v];
                if (!vo->active) continue;
                StereoClip* cl = &s_Cs2Clips[vo->clipId];
                if (!cl->L || !cl->R || cl->length < 2)
                {
                    vo->active = false;
                    continue;
                }

                bufHasAudio = true;
                stillActive = true;
                for (int i = 0; i < kHsBufFrames; i++)
                {
                    int i0 = (int)vo->pos;
                    if (i0 >= cl->length - 1)
                    {
                        vo->active = false;
                        break;
                    }
                    float frac = vo->pos - (float)i0;
                    float sL = cl->L[i0] + (cl->L[i0 + 1] - cl->L[i0]) * frac;
                    float sR = cl->R[i0] + (cl->R[i0 + 1] - cl->R[i0]) * frac;

                    mixL[i] += sL * vo->gain;
                    mixR[i] += sR * vo->gain;
                    vo->pos += vo->pitch;
                }
            }

            bool anyLeft = false;
            for (int v = 0; v < kHsMaxVoices; v++)
            {
                if (s_Voices[v].active) { anyLeft = true; break; }
            }
            InterlockedExchange(&s_bAnyVoiceActive, anyLeft ? 1 : 0);
            LeaveCriticalSection(&s_AudioCS);

            if (bufHasAudio)
            {
                float masterGain = ClampF(engVol, 0.0f, 1.5f);
                for (int i = 0; i < kHsBufFrames; i++)
                {
                    float oL = tanhf(mixL[i] * masterGain * 1.05f);
                    float oR = tanhf(mixR[i] * masterGain * 1.05f);
                    int32_t iL = (int32_t)(oL * 32000.0f);
                    int32_t iR = (int32_t)(oR * 32000.0f);
                    if (iL > 32767) iL = 32767; else if (iL < -32768) iL = -32768;
                    if (iR > 32767) iR = 32767; else if (iR < -32768) iR = -32768;
                    bufs[b][i * 2 + 0] = (int16_t)iL;
                    bufs[b][i * 2 + 1] = (int16_t)iR;
                }
                hdrs[b].dwFlags &= ~WHDR_DONE;
                waveOutWrite(hwo, &hdrs[b], sizeof(WAVEHDR));
                submittedAny = true;
                stillActive = true;
            }
        }

        if (submittedAny || stillActive)
        {
            WaitForSingleObject(hWaveDone, 18);
        }
    }

    waveOutReset(hwo);
    for (int b = 0; b < kHsNumBuffers; b++)
        waveOutUnprepareHeader(hwo, &hdrs[b], sizeof(WAVEHDR));
    waveOutClose(hwo);
    if (hWaveDone) CloseHandle(hWaveDone);
    return 0;
}

static void StartAudioEngine(void)
{
    if (s_bAudioStarted)
        return;

    LoadCs2RawAudioBank();
    if (!s_bAudioCSInit)
    {
        InitializeCriticalSection(&s_AudioCS);
        s_bAudioCSInit = true;
    }
    memset(s_Voices, 0, sizeof(s_Voices));
    s_bAudioStop = 0;
    s_bAnyVoiceActive = 0;
    s_hAudioWake = CreateEventA(NULL, FALSE, FALSE, NULL);
    s_hAudioThread = CreateThread(NULL, 0, HeadshotAudioThread, NULL, 0, NULL);
    s_bAudioStarted = true;
}

static void StopAudioEngine(void)
{
    if (!s_bAudioStarted)
        return;

    InterlockedExchange(&s_bAudioStop, 1);
    if (s_hAudioWake) SetEvent(s_hAudioWake);
    if (s_hAudioThread)
    {
        WaitForSingleObject(s_hAudioThread, 1500);
        CloseHandle(s_hAudioThread);
        s_hAudioThread = NULL;
    }
    if (s_hAudioWake)
    {
        CloseHandle(s_hAudioWake);
        s_hAudioWake = NULL;
    }
    if (s_bAudioCSInit)
    {
        DeleteCriticalSection(&s_AudioCS);
        s_bAudioCSInit = false;
    }
    for (int i = 0; i < CS2_CLIP_COUNT; i++)
        FreeStereoClip(&s_Cs2Clips[i]);
    s_iCs2NoArmorCount = 0;
    s_iCs2RealWavMask = 0;
    s_bAudioLoaded = false;
    s_bAudioStarted = false;
}

static bool IsAudioForegroundAllowed(void)
{
    HWND hFg = GetForegroundWindow();
    if (hFg)
    {
        DWORD fgPid = 0;
        GetWindowThreadProcessId(hFg, &fgPid);
        if (fgPid != 0 && fgPid != GetCurrentProcessId())
            return false;
    }
    return true;
}

static float ReadEngineVolume(void)
{
    float engVol = 0.75f;
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("volume");
        if (cv) engVol = ClampF(cv->value, 0.0f, 1.50f);
    }
    return engVol;
}

static void QueueMixerVoiceLocked(int clipId, float pitch, float gain)
{
    if (gain <= 0.001f)
        return;

    int slot = -1;
    float maxPos = -1.0f;
    int oldestSlot = 0;
    for (int i = 0; i < kHsMaxVoices; i++)
    {
        if (!s_Voices[i].active) { slot = i; break; }
        if (s_Voices[i].pos > maxPos) { maxPos = s_Voices[i].pos; oldestSlot = i; }
    }
    if (slot < 0) slot = oldestSlot;

    HsVoice* vo = &s_Voices[slot];
    vo->active = true;
    vo->clipId = clipId;
    vo->pos    = 0.0f;
    vo->pitch  = pitch;
    vo->gain   = gain;
    InterlockedExchange(&s_bAnyVoiceActive, 1);
}

// Exact CS2 3-layer playback matching game_sounds_player.vsndevts & game_sounds_ui.vsndevts
static void PlayCs2Headshot(bool isKill, bool hasHelmet)
{
    if (!GetHsBool("wm_hs_sound", true) || !s_bAudioStarted || !IsAudioForegroundAllowed())
        return;
    float volPct = ClampF(GetHsFloat("wm_hs_volume", 115.0f), 0.0f, 200.0f);
    if (volPct <= 0.1f)
        return;

    float userGain = volPct / 100.0f;
    float effVol = ReadEngineVolume();

    EnterCriticalSection(&s_AudioCS);
    s_flEngineVol = effVol;
    if (hasHelmet)
    {
        if (isKill)
        {
            if (s_Cs2Clips[CS2_CLIP_DINK].length > 1)
                QueueMixerVoiceLocked(CS2_CLIP_DINK, 1.1f, 0.60f * userGain);
            if (s_Cs2Clips[CS2_CLIP_ARMOR_FLESH].length > 1)
                QueueMixerVoiceLocked(CS2_CLIP_ARMOR_FLESH, 1.0f, 0.30f * userGain);
            if (s_Cs2Clips[CS2_CLIP_KILL_DOOF].length > 1)
                QueueMixerVoiceLocked(CS2_CLIP_KILL_DOOF, 1.0f, 0.60f * userGain);
        }
        else
        {
            if (s_Cs2Clips[CS2_CLIP_DINK].length > 1)
                QueueMixerVoiceLocked(CS2_CLIP_DINK, 1.0f, 0.50f * userGain);
        }
    }
    else
    {
        if (s_iCs2NoArmorCount > 0)
        {
            int pick = (int)(Rand01() * (float)s_iCs2NoArmorCount);
            if (pick >= s_iCs2NoArmorCount) pick = s_iCs2NoArmorCount - 1;
            float g = isKill ? 0.40f : 0.50f;
            QueueMixerVoiceLocked(CS2_CLIP_NOARMOR_0 + pick, 1.0f, g * userGain);
        }
        if (isKill && s_Cs2Clips[CS2_CLIP_KILL_DOOF].length > 1)
        {
            QueueMixerVoiceLocked(CS2_CLIP_KILL_DOOF, 1.0f, 0.60f * userGain);
        }
    }
    LeaveCriticalSection(&s_AudioCS);

    if (s_hAudioWake) SetEvent(s_hAudioWake);
}

static void PlayCs2KillOnly(void)
{
    if (!GetHsBool("wm_hs_sound", true) || !s_bAudioStarted || !IsAudioForegroundAllowed())
        return;
    if (s_Cs2Clips[CS2_CLIP_KILL_DOOF].length <= 1)
        return;
    float volPct = ClampF(GetHsFloat("wm_hs_volume", 115.0f), 0.0f, 200.0f);
    if (volPct <= 0.1f)
        return;

    float effVol = ReadEngineVolume();
    EnterCriticalSection(&s_AudioCS);
    s_flEngineVol = effVol;
    QueueMixerVoiceLocked(CS2_CLIP_KILL_DOOF, 1.0f, 0.60f * (volPct / 100.0f));
    LeaveCriticalSection(&s_AudioCS);

    if (s_hAudioWake) SetEvent(s_hAudioWake);
}

// ============================================================================
// PART 2: COMPACT 3D WORLD-SPACE VFX (Hairline Helmet Sparks & Blood Spray)
// ============================================================================
struct HsSpark
{
    bool active;
    float pos[3];
    float vel[3];
    float age, life;
    float width;
    float floorZ;
    float colorSeed;
};

struct HsBloodDrop
{
    bool active;
    float pos[3];
    float vel[3];
    float age, life;
    float width;
    float floorZ;
};

struct HsMist
{
    bool active;
    float pos[3];
    float vel[3];
    float age, life;
    float startSize, endSize;
    float alpha;
    float r, g, b;
};

static const int kMaxSparks = 128;
static const int kMaxDrops  = 128;
static const int kMaxMist   = 48;

static HsSpark     s_Sparks[kMaxSparks];
static HsBloodDrop s_Drops[kMaxDrops];
static HsMist      s_Mist[kMaxMist];

static GLuint s_uiGlowTex = 0;

static float  s_flLastCamPos[3] = { 0.0f, 0.0f, 0.0f };
static float  s_flLastCamFwd[3] = { 1.0f, 0.0f, 0.0f };
static double s_dLastFrameTime = 0.0;

static double s_dLastVictimHsh[33];
static double s_dLastVictimKill[33];
static double s_dLastAudioTime = -10.0;
static bool   s_bLastAudioWasKill = false;
static bool   s_bCommandsRegistered = false;

static void DestroyTextures(void)
{
    if (s_uiGlowTex) { glDeleteTextures(1, &s_uiGlowTex); s_uiGlowTex = 0; }
}

static void EnsureTextures(void)
{
    if (s_uiGlowTex)
        return;

    const int sz = 64;
    uint8_t px[64 * 64 * 4];
    for (int y = 0; y < sz; y++)
    {
        for (int x = 0; x < sz; x++)
        {
            float fx = ((float)x + 0.5f) / (float)sz * 2.0f - 1.0f;
            float fy = ((float)y + 0.5f) / (float)sz * 2.0f - 1.0f;
            float r2 = fx * fx + fy * fy;
            float d = sqrtf(r2);
            float a = 0.0f;
            if (d < 1.0f)
            {
                float g = expf(-r2 * 4.6f);
                float edge = 1.0f - d;
                a = g * ClampF(edge * 3.0f, 0.0f, 1.0f);
            }
            int idx = (y * sz + x) * 4;
            px[idx + 0] = 255;
            px[idx + 1] = 255;
            px[idx + 2] = 255;
            px[idx + 3] = (uint8_t)(ClampF(a, 0.0f, 1.0f) * 255.0f);
        }
    }
    glGenTextures(1, &s_uiGlowTex);
    glBindTexture(GL_TEXTURE_2D, s_uiGlowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sz, sz, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static void SpawnSpark(const float origin[3], const float vel[3], float life, float width, float floorZ)
{
    int slot = -1;
    float maxRatio = -1.0f;
    int oldest = 0;
    for (int i = 0; i < kMaxSparks; i++)
    {
        if (!s_Sparks[i].active) { slot = i; break; }
        float r = s_Sparks[i].age / s_Sparks[i].life;
        if (r > maxRatio) { maxRatio = r; oldest = i; }
    }
    if (slot < 0) slot = oldest;
    HsSpark* s = &s_Sparks[slot];
    s->active = true;
    s->pos[0] = origin[0]; s->pos[1] = origin[1]; s->pos[2] = origin[2];
    s->vel[0] = vel[0];    s->vel[1] = vel[1];    s->vel[2] = vel[2];
    s->age = 0.0f;
    s->life = life;
    s->width = width;
    s->floorZ = floorZ;
    s->colorSeed = Rand01();
}

static void SpawnBloodDrop(const float origin[3], const float vel[3], float life, float width, float floorZ)
{
    int slot = -1;
    float maxRatio = -1.0f;
    int oldest = 0;
    for (int i = 0; i < kMaxDrops; i++)
    {
        if (!s_Drops[i].active) { slot = i; break; }
        float r = s_Drops[i].age / s_Drops[i].life;
        if (r > maxRatio) { maxRatio = r; oldest = i; }
    }
    if (slot < 0) slot = oldest;
    HsBloodDrop* d = &s_Drops[slot];
    d->active = true;
    d->pos[0] = origin[0]; d->pos[1] = origin[1]; d->pos[2] = origin[2];
    d->vel[0] = vel[0];    d->vel[1] = vel[1];    d->vel[2] = vel[2];
    d->age = 0.0f;
    d->life = life;
    d->width = width;
    d->floorZ = floorZ;
}

static void SpawnMist(const float origin[3], const float vel[3], float life, float startSz, float endSz,
                      float alpha, float r, float g, float b)
{
    int slot = -1;
    float maxRatio = -1.0f;
    int oldest = 0;
    for (int i = 0; i < kMaxMist; i++)
    {
        if (!s_Mist[i].active) { slot = i; break; }
        float ratio = s_Mist[i].age / s_Mist[i].life;
        if (ratio > maxRatio) { maxRatio = ratio; oldest = i; }
    }
    if (slot < 0) slot = oldest;
    HsMist* m = &s_Mist[slot];
    m->active = true;
    m->pos[0] = origin[0]; m->pos[1] = origin[1]; m->pos[2] = origin[2];
    m->vel[0] = vel[0];    m->vel[1] = vel[1];    m->vel[2] = vel[2];
    m->age = 0.0f;
    m->life = life;
    m->startSize = startSz;
    m->endSize = endSz;
    m->alpha = alpha;
    m->r = r; m->g = g; m->b = b;
}

static void SpawnTestEffect(bool isKill, bool hasHelmet)
{
    float pos[3] = {
        s_flLastCamPos[0] + s_flLastCamFwd[0] * 135.0f,
        s_flLastCamPos[1] + s_flLastCamFwd[1] * 135.0f,
        s_flLastCamPos[2] + s_flLastCamFwd[2] * 135.0f - 4.0f
    };
    float dir[3] = { s_flLastCamFwd[0], s_flLastCamFwd[1], s_flLastCamFwd[2] };
    WorldHeadshot_Trigger(pos, dir, isKill, hasHelmet, 0, 28, isKill ? 112 : 84, true);
}

static void Cmd_TestKill(void)     { SpawnTestEffect(true,  true);  }
static void Cmd_TestDink(void)     { SpawnTestEffect(false, true);  }
static void Cmd_TestFlesh(void)    { SpawnTestEffect(true,  false); }
static void Cmd_TestBodyKill(void) { PlayCs2KillOnly();             }
static void Cmd_ReloadWav(void)    { ReloadAllAudioClips();         }

// ============================================================================
// PUBLIC LIFECYCLE & TRIGGERS
// ============================================================================
void WorldHeadshot_Init(void)
{
    StartAudioEngine();
    PublishCs2WavMaskCvar();
    if (!s_bCommandsRegistered && gEngfuncs.pfnAddCommand)
    {
        gEngfuncs.pfnAddCommand("wm_hs_test_kill",     Cmd_TestKill);
        gEngfuncs.pfnAddCommand("wm_hs_test_dink",     Cmd_TestDink);
        gEngfuncs.pfnAddCommand("wm_hs_test_flesh",    Cmd_TestFlesh);
        gEngfuncs.pfnAddCommand("wm_hs_test_bodykill", Cmd_TestBodyKill);
        gEngfuncs.pfnAddCommand("wm_hs_reload_wav",    Cmd_ReloadWav);
        s_bCommandsRegistered = true;
    }
}

void WorldHeadshot_Reset(void)
{
    memset(s_Sparks, 0, sizeof(s_Sparks));
    memset(s_Drops,  0, sizeof(s_Drops));
    memset(s_Mist,   0, sizeof(s_Mist));
    memset(s_dLastVictimHsh,  0, sizeof(s_dLastVictimHsh));
    memset(s_dLastVictimKill, 0, sizeof(s_dLastVictimKill));
    s_dLastFrameTime = 0.0;
}

void WorldHeadshot_VidInit(void)
{
    DestroyTextures();
    WorldHeadshot_Reset();
    StartAudioEngine();
    PublishCs2WavMaskCvar();
}

void WorldHeadshot_Shutdown(void)
{
    DestroyTextures();
    WorldHeadshot_Reset();
    StopAudioEngine();
}

void WorldHeadshot_Trigger(const float pos[3], const float rawDir[3], bool isKill, bool hasHelmet,
                           int victim, int weaponId, int damage, bool isTest)
{
    (void)weaponId;
    (void)damage;

    if (!isTest && !GetHsBool("wm_hs_enable", true))
        return;

    double now = GetNowSec();

    bool allowAudio = true;
    if (!isTest)
    {
        if (victim >= 1 && victim <= 32)
        {
            s_dLastVictimHsh[victim] = now;
            if (isKill)
                s_dLastVictimKill[victim] = now;
        }

        double dtAud = now - s_dLastAudioTime;
        if (dtAud < 0.038 && !(isKill && !s_bLastAudioWasKill))
            allowAudio = false;
    }
    if (allowAudio)
    {
        s_dLastAudioTime = now;
        s_bLastAudioWasKill = isKill;
        PlayCs2Headshot(isKill, hasHelmet);
    }

    float dir[3] = { rawDir[0], rawDir[1], rawDir[2] };
    float dirLenSq = dir[0]*dir[0] + dir[1]*dir[1] + dir[2]*dir[2];
    if (dirLenSq < 1e-5f)
    {
        dir[0] = pos[0] - s_flLastCamPos[0];
        dir[1] = pos[1] - s_flLastCamPos[1];
        dir[2] = pos[2] - s_flLastCamPos[2];
    }
    VecNorm(dir);

    float basisR[3], basisU[3];
    BuildBasisFromDir(dir, basisR, basisU);
    float refl[3] = { -dir[0], -dir[1], -dir[2] };
    float floorZ = pos[2] - 60.0f;

    // 1. Subtle dry helmet spark pop
    if (GetHsBool("wm_hs_sparks", true) && hasHelmet)
    {
        int sparkCount = isKill ? 9 : 7;
        for (int i = 0; i < sparkCount; i++)
        {
            float spread = RandRange(0.25f, 1.05f);
            float az = RandRange(0.0f, 6.28318f);
            float cs = cosf(az), sn = sinf(az);
            float outDir[3] = {
                refl[0] * 0.75f + (basisR[0] * cs + basisU[0] * sn) * spread,
                refl[1] * 0.75f + (basisR[1] * cs + basisU[1] * sn) * spread,
                refl[2] * 0.75f + (basisR[2] * cs + basisU[2] * sn) * spread + RandRange(0.15f, 0.55f)
            };
            VecNorm(outDir);
            float spd = RandRange(95.0f, isKill ? 215.0f : 175.0f);
            float vel[3] = { outDir[0] * spd, outDir[1] * spd, outDir[2] * spd };
            SpawnSpark(pos, vel, RandRange(0.07f, isKill ? 0.14f : 0.11f), RandRange(0.26f, 0.46f), floorZ);
        }

        float wispVel[3] = {
            refl[0] * RandRange(12.0f, 26.0f),
            refl[1] * RandRange(12.0f, 26.0f),
            RandRange(14.0f, 28.0f)
        };
        SpawnMist(pos, wispVel, 0.18f, 2.0f, 6.5f, 0.14f, 0.80f, 0.78f, 0.72f);
    }

    // 2. Compact directional blood mist & droplets (exit side behind head)
    if (GetHsBool("wm_hs_blood", true))
    {
        int dropCount = isKill ? (hasHelmet ? 7 : 10) : 5;
        for (int i = 0; i < dropCount; i++)
        {
            float az = RandRange(0.0f, 6.28318f);
            float sp = RandRange(0.10f, isKill ? 0.48f : 0.35f);
            float outDir[3] = {
                dir[0] + (basisR[0] * cosf(az) + basisU[0] * sinf(az)) * sp,
                dir[1] + (basisR[1] * cosf(az) + basisU[1] * sinf(az)) * sp,
                dir[2] + (basisR[2] * cosf(az) + basisU[2] * sinf(az)) * sp + RandRange(-0.05f, 0.18f)
            };
            VecNorm(outDir);
            float spd = RandRange(85.0f, isKill ? 195.0f : 145.0f);
            float vel[3] = { outDir[0] * spd, outDir[1] * spd, outDir[2] * spd };
            SpawnBloodDrop(pos, vel, RandRange(0.10f, isKill ? 0.20f : 0.15f), RandRange(0.38f, 0.68f), floorZ);
        }

        int mistCount = isKill ? (hasHelmet ? 2 : 3) : 1;
        for (int i = 0; i < mistCount; i++)
        {
            float mPos[3] = {
                pos[0] + dir[0] * RandRange(2.0f, 6.0f),
                pos[1] + dir[1] * RandRange(2.0f, 6.0f),
                pos[2] + dir[2] * RandRange(2.0f, 6.0f)
            };
            float vel[3] = {
                dir[0] * RandRange(18.0f, 45.0f) + RandRange(-8.0f, 8.0f),
                dir[1] * RandRange(18.0f, 45.0f) + RandRange(-8.0f, 8.0f),
                dir[2] * RandRange(8.0f, 24.0f)  + RandRange(-4.0f, 10.0f)
            };
            SpawnMist(mPos, vel, RandRange(0.16f, isKill ? 0.24f : 0.19f),
                      2.6f, isKill ? 9.0f : 6.5f,
                      isKill ? 0.36f : 0.24f, 0.68f, 0.03f, 0.03f);
        }
    }
}

void WorldHeadshot_DirectorMessage(int iSize, void* pbuf)
{
    if (!pbuf || iSize < 8)
        return;

    const unsigned char* data = (const unsigned char*)pbuf;
    if (data[0] != 6) // DRC_CMD_MESSAGE
        return;

    for (int i = 1; i <= iSize - 8; i++)
    {
        if (data[i] == 'H' && data[i+1] == 'S' && data[i+2] == 'H' && data[i+3] == ':')
        {
            int victim = 0, isKill = 0, hasHelmet = 0, dmg = 0, wpn = 0;
            float px = 0.0f, py = 0.0f, pz = 0.0f;
            float dx = 0.0f, dy = 0.0f, dz = 0.0f;
            int n = sscanf((const char*)(data + i + 4), "%d:%d:%d:%d:%d:%f:%f:%f:%f:%f:%f",
                           &victim, &isKill, &hasHelmet, &dmg, &wpn, &px, &py, &pz, &dx, &dy, &dz);
            if (n >= 8)
            {
                float pos[3] = { px, py, pz };
                float dir[3] = { dx, dy, dz };
                WorldHeadshot_Trigger(pos, dir, isKill != 0, hasHelmet != 0, victim, wpn, dmg, false);
            }
            return;
        }
    }
}

void WorldHeadshot_OnDeathMsg(int killer, int victim, int headshot)
{
    if (!GetHsBool("wm_hs_enable", true))
        return;

    cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
    if (!pLocal || killer != pLocal->index || killer == victim)
        return;

    double now = GetNowSec();

    if (!headshot)
    {
        bool allowKillSnd = (victim < 1 || victim > 32) || (now - s_dLastVictimKill[victim]) > 0.25;
        if (allowKillSnd)
        {
            if (victim >= 1 && victim <= 32)
                s_dLastVictimKill[victim] = now;
            PlayCs2KillOnly();
        }
        return;
    }

    if (victim >= 1 && victim <= 32 && (now - s_dLastVictimHsh[victim]) < 0.22)
        return;

    // Fallback for servers without cs2_headshot.amxx
    float pos[3] = { 0.0f, 0.0f, 0.0f };
    cl_entity_t* pVic = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(victim) : NULL;
    if (pVic)
    {
        pos[0] = pVic->origin[0];
        pos[1] = pVic->origin[1];
        pos[2] = pVic->origin[2] + ((pVic->curstate.usehull == 1) ? 14.0f : 22.0f);
    }
    else
    {
        pos[0] = s_flLastCamPos[0] + s_flLastCamFwd[0] * 260.0f;
        pos[1] = s_flLastCamPos[1] + s_flLastCamFwd[1] * 260.0f;
        pos[2] = s_flLastCamPos[2] + s_flLastCamFwd[2] * 260.0f;
    }

    float dir[3] = {
        pos[0] - s_flLastCamPos[0],
        pos[1] - s_flLastCamPos[1],
        pos[2] - s_flLastCamPos[2]
    };
    VecNorm(dir);
    WorldHeadshot_Trigger(pos, dir, true, true, victim, 0, 100, false);
}

void WorldHeadshot_Update(const struct ref_params_s* pparams)
{
    double now = GetNowSec();
    float dt = (s_dLastFrameTime > 0.0) ? (float)(now - s_dLastFrameTime) : 0.016f;
    s_dLastFrameTime = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;

    if (pparams)
    {
        s_flLastCamPos[0] = pparams->vieworg[0];
        s_flLastCamPos[1] = pparams->vieworg[1];
        s_flLastCamPos[2] = pparams->vieworg[2];
        float pit = pparams->viewangles[0] * ((float)M_PI / 180.0f);
        float yaw = pparams->viewangles[1] * ((float)M_PI / 180.0f);
        float cp = cosf(pit);
        s_flLastCamFwd[0] = cp * cosf(yaw);
        s_flLastCamFwd[1] = cp * sinf(yaw);
        s_flLastCamFwd[2] = -sinf(pit);
    }

    PublishCs2WavMaskCvar();

    const float sparkDrag = expf(-dt * 2.2f);
    for (int i = 0; i < kMaxSparks; i++)
    {
        HsSpark* s = &s_Sparks[i];
        if (!s->active) continue;
        s->age += dt;
        if (s->age >= s->life) { s->active = false; continue; }
        s->vel[0] *= sparkDrag;
        s->vel[1] *= sparkDrag;
        s->vel[2] -= 720.0f * dt;
        s->pos[0] += s->vel[0] * dt;
        s->pos[1] += s->vel[1] * dt;
        s->pos[2] += s->vel[2] * dt;
        if (s->pos[2] < s->floorZ && s->vel[2] < 0.0f)
        {
            s->pos[2] = s->floorZ;
            s->vel[2] *= -0.32f;
            s->vel[0] *= 0.55f;
            s->vel[1] *= 0.55f;
        }
    }

    const float dropDrag = expf(-dt * 1.4f);
    for (int i = 0; i < kMaxDrops; i++)
    {
        HsBloodDrop* d = &s_Drops[i];
        if (!d->active) continue;
        d->age += dt;
        if (d->age >= d->life) { d->active = false; continue; }
        d->vel[0] *= dropDrag;
        d->vel[1] *= dropDrag;
        d->vel[2] -= 660.0f * dt;
        d->pos[0] += d->vel[0] * dt;
        d->pos[1] += d->vel[1] * dt;
        d->pos[2] += d->vel[2] * dt;
        if (d->pos[2] < d->floorZ)
            d->active = false;
    }

    const float mistDrag = expf(-dt * 3.8f);
    for (int i = 0; i < kMaxMist; i++)
    {
        HsMist* m = &s_Mist[i];
        if (!m->active) continue;
        m->age += dt;
        if (m->age >= m->life) { m->active = false; continue; }
        m->vel[0] *= mistDrag;
        m->vel[1] *= mistDrag;
        m->vel[2] *= mistDrag;
        m->pos[0] += m->vel[0] * dt;
        m->pos[1] += m->vel[1] * dt;
        m->pos[2] += m->vel[2] * dt;
    }
}

static bool HasAnyActive3DFX(void)
{
    for (int i = 0; i < kMaxSparks; i++) if (s_Sparks[i].active) return true;
    for (int i = 0; i < kMaxDrops;  i++) if (s_Drops[i].active)  return true;
    for (int i = 0; i < kMaxMist;   i++) if (s_Mist[i].active)   return true;
    return false;
}

void WorldHeadshot_Render3D(void)
{
    if (!HasAnyActive3DFX())
        return;

    EnsureGLProcs();
    EnsureTextures();

    float mv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    float camR[3] = { mv[0], mv[4], mv[8] };
    float camU[3] = { mv[1], mv[5], mv[9] };
    VecNorm(camR);
    VecNorm(camU);

    float camPos[3] = { s_flLastCamPos[0], s_flLastCamPos[1], s_flLastCamPos[2] };
    WorldShader_GetCameraPos(camPos);

    GLint prevProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
    if (s_pglUseProgram) s_pglUseProgram(0);
    if (s_pglActiveTexture) s_pglActiveTexture(GL_TEXTURE0);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);

    // 1. Directional blood mist & tiny helmet wisp
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBindTexture(GL_TEXTURE_2D, s_uiGlowTex);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxMist; i++)
    {
        const HsMist* m = &s_Mist[i];
        if (!m->active) continue;
        float t = ClampF(m->age / m->life, 0.0f, 1.0f);
        float sz = m->startSize + (m->endSize - m->startSize) * (1.0f - (1.0f - t) * (1.0f - t));
        float a = m->alpha * ClampF(t / 0.14f, 0.0f, 1.0f) * (1.0f - t) * (1.0f - t);
        if (a <= 0.005f) continue;

        float rx = camR[0] * sz, ry = camR[1] * sz, rz = camR[2] * sz;
        float ux = camU[0] * sz, uy = camU[1] * sz, uz = camU[2] * sz;

        glColor4f(m->r, m->g, m->b, a);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(m->pos[0] - rx - ux, m->pos[1] - ry - uy, m->pos[2] - rz - uz);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(m->pos[0] + rx - ux, m->pos[1] + ry - uy, m->pos[2] + rz - uz);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(m->pos[0] + rx + ux, m->pos[1] + ry + uy, m->pos[2] + rz + uz);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(m->pos[0] - rx + ux, m->pos[1] - ry + uy, m->pos[2] - rz + uz);
    }
    glEnd();

    // 2. Directional blood droplet streaks
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxDrops; i++)
    {
        const HsBloodDrop* d = &s_Drops[i];
        if (!d->active) continue;
        float t = ClampF(d->age / d->life, 0.0f, 1.0f);
        float a = (1.0f - t * t) * 0.90f;
        float spd = sqrtf(d->vel[0]*d->vel[0] + d->vel[1]*d->vel[1] + d->vel[2]*d->vel[2]);
        if (spd < 5.0f) continue;

        float ax[3] = { d->vel[0] / spd, d->vel[1] / spd, d->vel[2] / spd };
        float toCam[3] = { camPos[0] - d->pos[0], camPos[1] - d->pos[1], camPos[2] - d->pos[2] };
        VecNorm(toCam);
        float side[3];
        VecCross(ax, toCam, side);
        float sideLen = sqrtf(side[0]*side[0] + side[1]*side[1] + side[2]*side[2]);
        if (sideLen < 0.01f) { side[0] = camR[0]; side[1] = camR[1]; side[2] = camR[2]; }
        else { side[0] /= sideLen; side[1] /= sideLen; side[2] /= sideLen; }

        float hw = d->width * (1.0f - 0.35f * t);
        float tailLen = ClampF(spd * 0.014f, 1.4f, 5.2f);
        float headLen = hw * 1.1f;

        glColor4f(0.45f, 0.02f, 0.02f, a * 0.35f);
        glVertex3f(d->pos[0] - ax[0]*tailLen - side[0]*hw, d->pos[1] - ax[1]*tailLen - side[1]*hw, d->pos[2] - ax[2]*tailLen - side[2]*hw);
        glVertex3f(d->pos[0] - ax[0]*tailLen + side[0]*hw, d->pos[1] - ax[1]*tailLen + side[1]*hw, d->pos[2] - ax[2]*tailLen + side[2]*hw);
        glColor4f(0.86f, 0.06f, 0.05f, a);
        glVertex3f(d->pos[0] + ax[0]*headLen + side[0]*hw, d->pos[1] + ax[1]*headLen + side[1]*hw, d->pos[2] + ax[2]*headLen + side[2]*hw);
        glVertex3f(d->pos[0] + ax[0]*headLen - side[0]*hw, d->pos[1] + ax[1]*headLen - side[1]*hw, d->pos[2] + ax[2]*headLen - side[2]*hw);
    }
    glEnd();

    // 3. Hairline helmet sparks
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxSparks; i++)
    {
        const HsSpark* sp = &s_Sparks[i];
        if (!sp->active) continue;
        float t = ClampF(sp->age / sp->life, 0.0f, 1.0f);
        float spd = sqrtf(sp->vel[0]*sp->vel[0] + sp->vel[1]*sp->vel[1] + sp->vel[2]*sp->vel[2]);
        if (spd < 4.0f) continue;

        float ax[3] = { sp->vel[0] / spd, sp->vel[1] / spd, sp->vel[2] / spd };
        float toCam[3] = { camPos[0] - sp->pos[0], camPos[1] - sp->pos[1], camPos[2] - sp->pos[2] };
        VecNorm(toCam);
        float side[3];
        VecCross(ax, toCam, side);
        float sideLen = sqrtf(side[0]*side[0] + side[1]*side[1] + side[2]*side[2]);
        if (sideLen < 0.01f) { side[0] = camR[0]; side[1] = camR[1]; side[2] = camR[2]; }
        else { side[0] /= sideLen; side[1] /= sideLen; side[2] /= sideLen; }

        float cool = ClampF(t * 1.15f + sp->colorSeed * 0.15f, 0.0f, 1.0f);
        float a = ClampF((1.0f - t) * 1.6f, 0.0f, 1.0f);
        float r = 1.0f;
        float g = ClampF(1.0f - cool * 0.56f, 0.28f, 1.0f);
        float b = ClampF(0.88f - cool * 0.85f, 0.03f, 0.88f);

        float tailLen = ClampF(spd * 0.015f, 1.4f, 5.2f);
        float headLen = 0.7f;
        float hwCore = sp->width * (1.0f - 0.35f * t);

        glColor4f(r, g * 0.75f, b * 0.35f, 0.0f);
        glVertex3f(sp->pos[0] - ax[0]*tailLen - side[0]*hwCore, sp->pos[1] - ax[1]*tailLen - side[1]*hwCore, sp->pos[2] - ax[2]*tailLen - side[2]*hwCore);
        glVertex3f(sp->pos[0] - ax[0]*tailLen + side[0]*hwCore, sp->pos[1] - ax[1]*tailLen + side[1]*hwCore, sp->pos[2] - ax[2]*tailLen + side[2]*hwCore);
        glColor4f(1.0f, ClampF(0.95f - cool * 0.35f, 0.45f, 1.0f), ClampF(0.78f - cool * 0.65f, 0.08f, 0.85f), a * 0.88f);
        glVertex3f(sp->pos[0] + ax[0]*headLen + side[0]*hwCore, sp->pos[1] + ax[1]*headLen + side[1]*hwCore, sp->pos[2] + ax[2]*headLen + side[2]*hwCore);
        glVertex3f(sp->pos[0] + ax[0]*headLen - side[0]*hwCore, sp->pos[1] + ax[1]*headLen - side[1]*hwCore, sp->pos[2] + ax[2]*headLen - side[2]*hwCore);
    }
    glEnd();

    glBindTexture(GL_TEXTURE_2D, 0);
    if (s_pglUseProgram) s_pglUseProgram((GLuint)prevProg);
    glPopAttrib();
}
