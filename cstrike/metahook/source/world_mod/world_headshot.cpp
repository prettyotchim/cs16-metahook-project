#include <metahook.h>
#include <cvardef.h>
#include <cl_entity.h>
#include <ref_params.h>
#include <r_efx.h>
#include <dlight.h>
#include <const.h>
#include <event_api.h>
#include <pm_defs.h>
#include <pmtrace.h>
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
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

typedef void   (APIENTRY *PFN_HS_glActiveTexture)(GLenum texture);
typedef void   (APIENTRY *PFN_HS_glUseProgram)(GLuint program);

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
// CVar Helpers (registered & persisted by master_menu.dll)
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

static inline int GetHsInt(const char* name, int defVal)
{
    if (!gEngfuncs.pfnGetCvarPointer) return defVal;
    cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
    return cv ? (int)(cv->value + 0.5f) : defVal;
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
// PART 1: ZERO-LATENCY POLYPHONIC CS2 HEADSHOT AUDIO MIXER (44.1kHz Stereo)
// ============================================================================
static const int kHsSampleRate = 44100;
static const int kHsBufFrames  = 512;  // ~11.6 ms per buffer
static const int kHsNumBuffers = 3;
static const int kHsMaxVoices  = 6;

enum HsClipId
{
    HS_CLIP_HELMET_DINK = 0,
    HS_CLIP_HELMET_KILL = 1,
    HS_CLIP_FLESH_HIT   = 2,
    HS_CLIP_FLESH_KILL  = 3,
    HS_CLIP_COUNT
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
    int style; // 0=Balanced, 1=Heavy Impact, 2=Crisp Dink Only
    float lpStateL, lpStateR;
    float hpPrevInL, hpPrevInR;
    float hpStateL, hpStateR;
};

static StereoClip s_Clips[HS_CLIP_COUNT];

// Authentic CS2 raw WAV bank (Mode 1 — zero fake synthesis!)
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
static StereoClip s_Cs2Clips[CS2_CLIP_COUNT];
static int s_iCs2NoArmorCount = 0;
static int s_iCs2RealWavMask = 0; // bit0=dink, bit1=armor_flesh, bit2=noarmor, bit3=kill_doof

static bool s_bAudioBaked = false;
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

static bool LoadWavMonoResampled44k(const char* path, float** outSamples, int* outLen)
{
    *outSamples = NULL;
    *outLen = 0;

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
    if (inFrames < 16)
    {
        free(rawData);
        return false;
    }

    float* monoIn = (float*)malloc(sizeof(float) * inFrames);
    if (!monoIn) { free(rawData); return false; }

    for (int i = 0; i < inFrames; i++)
    {
        float sum = 0.0f;
        for (int c = 0; c < numCh; c++)
        {
            int idx = i * bytesPerFrame + c * (bits / 8);
            if (bits == 8)
                sum += ((float)rawData[idx] - 128.0f) / 128.0f;
            else
            {
                int16_t s = (int16_t)(rawData[idx] | (rawData[idx + 1] << 8));
                sum += (float)s / 32768.0f;
            }
        }
        monoIn[i] = sum / (float)numCh;
    }
    free(rawData);

    int outFrames = (int)((double)inFrames * (double)kHsSampleRate / (double)sampleRate);
    if (outFrames < 16) outFrames = 16;
    if (outFrames > kHsSampleRate * 2) outFrames = kHsSampleRate * 2;

    float* out = (float*)malloc(sizeof(float) * outFrames);
    if (!out) { free(monoIn); return false; }

    double ratio = (double)(inFrames - 1) / (double)(outFrames - 1 > 0 ? outFrames - 1 : 1);
    for (int i = 0; i < outFrames; i++)
    {
        double f = (double)i * ratio;
        int i0 = (int)f;
        int i1 = (i0 + 1 < inFrames) ? (i0 + 1) : i0;
        float frac = (float)(f - (double)i0);
        out[i] = monoIn[i0] + (monoIn[i1] - monoIn[i0]) * frac;
    }
    free(monoIn);

    *outSamples = out;
    *outLen = outFrames;
    return true;
}

static bool LoadWavStereoOverride44k(const char* path, StereoClip* outClip)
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

    float* inL = (float*)malloc(sizeof(float) * inFrames);
    float* inR = (float*)malloc(sizeof(float) * inFrames);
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

// Simple deterministic noise generator for clip baking
static uint32_t s_BakeRng = 0x13572468u;
static inline float BakeNoise(void)
{
    s_BakeRng = s_BakeRng * 1664525u + 1013904223u;
    return ((float)(int32_t)(s_BakeRng >> 8) / 8388608.0f);
}

// Simple biquad bandpass filter for realistic crunch/snap texture
struct Biquad
{
    float b0, b1, b2, a1, a2, z1, z2;
    void InitBPF(float freq, float q)
    {
        float w0 = 2.0f * (float)M_PI * freq / (float)kHsSampleRate;
        float alpha = sinf(w0) / (2.0f * q);
        float cs = cosf(w0);
        float a0 = 1.0f + alpha;
        b0 =  alpha / a0;
        b1 =  0.0f;
        b2 = -alpha / a0;
        a1 = (-2.0f * cs) / a0;
        a2 = (1.0f - alpha) / a0;
        z1 = z2 = 0.0f;
    }
    float Process(float x)
    {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Mix a mono real CS 1.6 sample into stereo buffers with pitch speed, 1-pole HPF, and tiny Haas delay
static void MixSampleLayer(StereoClip* dst, const float* src, int srcLen, float pitch, float gain,
                           float hpfHz, int startDelaySamples, int stereoSpreadSamples)
{
    if (!src || srcLen < 16 || gain <= 0.001f) return;

    float rc = 1.0f / (2.0f * (float)M_PI * (hpfHz > 10.0f ? hpfHz : 10.0f));
    float dt = 1.0f / (float)kHsSampleRate;
    float alphaHp = rc / (rc + dt);
    float prevIn = 0.0f, prevOut = 0.0f;

    int maxOut = (int)((float)srcLen / pitch);
    if (startDelaySamples + maxOut > dst->length)
        maxOut = dst->length - startDelaySamples;

    for (int i = 0; i < maxOut; i++)
    {
        float f = (float)i * pitch;
        int i0 = (int)f;
        int i1 = (i0 + 1 < srcLen) ? (i0 + 1) : i0;
        float frac = f - (float)i0;
        float s = src[i0] + (src[i1] - src[i0]) * frac;

        // 1-pole HPF removes low-end mud so our tuned sub-punch sits cleanly
        float hp = alphaHp * (prevOut + s - prevIn);
        prevIn = s;
        prevOut = hp;

        // Smooth fade-out on last 15 ms to guarantee zero clicks
        float env = 1.0f;
        int remain = maxOut - i;
        if (remain < 660) env = (float)remain / 660.0f;
        float v = hp * gain * env;

        int iL = startDelaySamples + i;
        int iR = startDelaySamples + i + stereoSpreadSamples;
        if (iL >= 0 && iL < dst->length) dst->L[iL] += v;
        if (iR >= 0 && iR < dst->length) dst->R[iR] += v;
    }
}

static void NormalizeClip(StereoClip* c, float targetPeak)
{
    float peak = 0.001f;
    for (int i = 0; i < c->length; i++)
    {
        float aL = fabsf(c->L[i]);
        float aR = fabsf(c->R[i]);
        if (aL > peak) peak = aL;
        if (aR > peak) peak = aR;
    }
    float g = targetPeak / peak;
    for (int i = 0; i < c->length; i++)
    {
        c->L[i] = tanhf(c->L[i] * g * 1.12f) / tanhf(1.12f);
        c->R[i] = tanhf(c->R[i] * g * 1.12f) / tanhf(1.12f);
    }
}

static void BakeHelmetClip(StereoClip* dst, bool isKill, const float* realHelm, int realHelmLen,
                           const float* realFlesh, int realFleshLen)
{
    float dur = isKill ? 0.39f : 0.25f;
    int len = (int)(dur * (float)kHsSampleRate);
    FreeStereoClip(dst);
    dst->L = (float*)calloc((size_t)len, sizeof(float));
    dst->R = (float*)calloc((size_t)len, sizeof(float));
    dst->length = len;
    if (!dst->L || !dst->R) return;

    // 1. Real CS helmet recording (HPF cleaned so sub-punch breathes, pitched slightly brighter on kill)
    MixSampleLayer(dst, realHelm, realHelmLen, isKill ? 1.17f : 1.13f, isKill ? 0.58f : 0.65f, 360.0f, 0, 12);

    // 2. Subtle real flesh crack behind the helmet on kill
    if (isKill)
    {
        MixSampleLayer(dst, realFlesh, realFleshLen, 1.08f, 0.34f, 480.0f, 220, 16);
    }

    // 3. CS2 metallic ceramic helmet resonator (inharmonic ping + crisp dual-strike FM transient)
    const float freqs[4] = {
        isKill ? 2360.0f : 2120.0f,
        isKill ? 3790.0f : 3390.0f,
        isKill ? 5340.0f : 4860.0f,
        isKill ? 7120.0f : 6410.0f
    };
    const float amps[4]   = { isKill ? 0.36f : 0.34f, isKill ? 0.30f : 0.28f, isKill ? 0.22f : 0.19f, isKill ? 0.13f : 0.11f };
    const float decays[4] = { isKill ? 24.0f : 36.0f, isKill ? 33.0f : 46.0f, isKill ? 46.0f : 60.0f, isKill ? 64.0f : 80.0f };

    float ph[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float ph2[4] = { 0.2f, 0.5f, 0.8f, 1.1f };
    float phSub = 0.0f;
    float phSub2 = 0.0f;

    Biquad bpSnap, bpCrunch;
    bpSnap.InitBPF(isKill ? 4200.0f : 3800.0f, 1.8f);
    bpCrunch.InitBPF(isKill ? 1850.0f : 2100.0f, 1.1f);

    float dt = 1.0f / (float)kHsSampleRate;
    for (int i = 0; i < len; i++)
    {
        float t = (float)i * dt;
        float attack = ClampF(t / 0.0009f, 0.0f, 1.0f);

        // Metallic resonator partials (micro-detuned L vs R for wide headphones imaging)
        float fmDrop = expf(-t * 170.0f) * (isKill ? 260.0f : 180.0f);
        float metalL = 0.0f, metalR = 0.0f;
        for (int p = 0; p < 4; p++)
        {
            float env = expf(-t * decays[p]) * attack;
            // Subtle secondary shatter strike on kill at t=11ms
            if (isKill && t > 0.011f)
            {
                float ts = t - 0.011f;
                env += 0.42f * expf(-ts * (decays[p] * 1.15f)) * ClampF(ts / 0.001f, 0.0f, 1.0f);
            }
            ph[p]  += 2.0f * (float)M_PI * (freqs[p] + fmDrop) * dt;
            ph2[p] += 2.0f * (float)M_PI * (freqs[p] * 1.0045f + fmDrop) * dt;
            metalL += sinf(ph[p])  * amps[p] * env;
            metalR += sinf(ph2[p]) * amps[p] * env;
        }

        // Ceramic/kevlar clack transient (0..22ms)
        float n1 = BakeNoise();
        float snapEnv = expf(-t * (isKill ? 95.0f : 135.0f)) * attack;
        float snap = bpSnap.Process(n1) * snapEnv * (isKill ? 0.72f : 0.62f);

        // Multi-grain visceral crunch (CS2 skull/helmet fracture texture)
        float n2 = BakeNoise();
        float crunchEnv = 0.0f;
        if (isKill)
        {
            crunchEnv = expf(-t * 58.0f) * 0.65f;
            if (t > 0.013f) crunchEnv += expf(-(t - 0.013f) * 75.0f) * 0.55f;
            if (t > 0.028f) crunchEnv += expf(-(t - 0.028f) * 85.0f) * 0.35f;
        }
        else
        {
            crunchEnv = expf(-t * 115.0f) * 0.45f;
        }
        float crunch = bpCrunch.Process(n2) * crunchEnv * attack * (isKill ? 0.85f : 0.52f);

        // Centered sub-bass chest thump (THE CS2 physical impact punch!)
        float subStart = isKill ? 168.0f : 196.0f;
        float subEnd   = isKill ? 47.0f  : 86.0f;
        float subRate  = isKill ? 38.0f  : 58.0f;
        float subFreq  = subEnd + (subStart - subEnd) * expf(-t * subRate);
        phSub  += 2.0f * (float)M_PI * subFreq * dt;
        phSub2 += 2.0f * (float)M_PI * (subFreq * 2.0f) * dt;
        float subEnv = ClampF(t / 0.0022f, 0.0f, 1.0f) * expf(-t * (isKill ? 14.5f : 31.0f));
        float subRaw = (sinf(phSub) + 0.24f * sinf(phSub2)) * subEnv;
        float subPunch = tanhf(subRaw * (isKill ? 1.55f : 1.1f)) * (isKill ? 0.64f : 0.30f);

        float endFade = ClampF((dur - t) / 0.028f, 0.0f, 1.0f);
        dst->L[i] += (metalL + snap * 0.92f + crunch * 0.90f + subPunch) * endFade;
        dst->R[i] += (metalR + snap * 1.08f + crunch * 1.10f + subPunch) * endFade;
    }

    // Subtle crisp early room slap on kill (makes it feel like Source 2 physical space)
    if (isKill)
    {
        int d1 = (int)(0.036f * (float)kHsSampleRate);
        int d2 = (int)(0.068f * (float)kHsSampleRate);
        for (int i = len - 1; i >= d2; i--)
        {
            dst->L[i] += dst->R[i - d1] * 0.09f + dst->L[i - d2] * 0.05f;
            dst->R[i] += dst->L[i - d1] * 0.09f + dst->R[i - d2] * 0.05f;
        }
    }

    NormalizeClip(dst, isKill ? 0.96f : 0.84f);
}

static void BakeFleshClip(StereoClip* dst, bool isKill, const float* realFlesh, int realFleshLen,
                          const float* realHs, int realHsLen)
{
    float dur = isKill ? 0.37f : 0.24f;
    int len = (int)(dur * (float)kHsSampleRate);
    FreeStereoClip(dst);
    dst->L = (float*)calloc((size_t)len, sizeof(float));
    dst->R = (float*)calloc((size_t)len, sizeof(float));
    dst->length = len;
    if (!dst->L || !dst->R) return;

    // 1. Real CS flesh / headshot recordings (blended cleanly, HPF stripped of mud)
    MixSampleLayer(dst, realFlesh, realFleshLen, isKill ? 1.12f : 1.08f, isKill ? 0.62f : 0.68f, 290.0f, 0, 14);
    if (isKill)
    {
        MixSampleLayer(dst, realHs, realHsLen, 1.18f, 0.42f, 520.0f, 160, 18);
    }

    Biquad bpPop, bpGush;
    bpPop.InitBPF(isKill ? 2450.0f : 2100.0f, 1.6f);
    bpGush.InitBPF(isKill ? 1150.0f : 1350.0f, 0.9f);

    float phPop = 0.0f, phSub = 0.0f, phSub2 = 0.0f;
    float dt = 1.0f / (float)kHsSampleRate;
    for (int i = 0; i < len; i++)
    {
        float t = (float)i * dt;
        float attack = ClampF(t / 0.0010f, 0.0f, 1.0f);

        // Iconic CS2 unarmored "POP!" transient
        float popFreq = 420.0f + (isKill ? 1320.0f : 980.0f) * expf(-t * 95.0f);
        phPop += 2.0f * (float)M_PI * popFreq * dt;
        float popTone = sinf(phPop) * expf(-t * (isKill ? 62.0f : 88.0f)) * attack * (isKill ? 0.36f : 0.24f);

        float n1 = BakeNoise();
        float popCrack = bpPop.Process(n1) * expf(-t * (isKill ? 78.0f : 115.0f)) * attack * (isKill ? 0.85f : 0.65f);

        // Wet multi-grain "GUSH / CRUNCH" burst
        float n2 = BakeNoise();
        float gushEnv = expf(-t * (isKill ? 42.0f : 72.0f)) * attack;
        if (isKill && t > 0.015f) gushEnv += expf(-(t - 0.015f) * 58.0f) * 0.55f;
        if (isKill && t > 0.038f) gushEnv += expf(-(t - 0.038f) * 65.0f) * 0.35f;
        float gush = bpGush.Process(n2) * gushEnv * (isKill ? 0.92f : 0.58f);

        // Visceral sub-bass chest thump
        float subStart = isKill ? 156.0f : 178.0f;
        float subEnd   = isKill ? 44.0f  : 74.0f;
        float subFreq  = subEnd + (subStart - subEnd) * expf(-t * (isKill ? 34.0f : 52.0f));
        phSub  += 2.0f * (float)M_PI * subFreq * dt;
        phSub2 += 2.0f * (float)M_PI * (subFreq * 2.0f) * dt;
        float subEnv = ClampF(t / 0.0025f, 0.0f, 1.0f) * expf(-t * (isKill ? 13.5f : 27.0f));
        float subPunch = tanhf((sinf(phSub) + 0.22f * sinf(phSub2)) * subEnv * (isKill ? 1.50f : 1.05f)) * (isKill ? 0.66f : 0.32f);

        float endFade = ClampF((dur - t) / 0.030f, 0.0f, 1.0f);
        dst->L[i] += (popTone + popCrack * 0.90f + gush * 0.94f + subPunch) * endFade;
        dst->R[i] += (popTone + popCrack * 1.10f + gush * 1.06f + subPunch) * endFade;
    }

    NormalizeClip(dst, isKill ? 0.95f : 0.80f);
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

static bool LoadMonoToStereoClip44k(const char* path, StereoClip* outClip)
{
    float* mono = NULL;
    int len = 0;
    if (!LoadWavMonoResampled44k(path, &mono, &len) || !mono || len < 16)
        return false;

    float* oL = (float*)malloc(sizeof(float) * (size_t)len);
    float* oR = (float*)malloc(sizeof(float) * (size_t)len);
    if (!oL || !oR)
    {
        free(oL); free(oR); free(mono);
        return false;
    }
    memcpy(oL, mono, sizeof(float) * (size_t)len);
    memcpy(oR, mono, sizeof(float) * (size_t)len);
    free(mono);

    FreeStereoClip(outClip);
    outClip->L = oL;
    outClip->R = oR;
    outClip->length = len;
    return true;
}

static void LoadCs2RawAudioBank(void)
{
    for (int i = 0; i < CS2_CLIP_COUNT; i++)
        FreeStereoClip(&s_Cs2Clips[i]);
    s_iCs2NoArmorCount = 0;
    s_iCs2RealWavMask = 0;

    char path[MAX_PATH];

    // 1. headshot_armor_e1.wav (fallback: dry unprocessed CS 1.6 bhit_helmet-1.wav)
    ResolveCstrikePath("metahook\\sounds\\headshot_armor_e1.wav", path, sizeof(path));
    if (LoadWavStereoOverride44k(path, &s_Cs2Clips[CS2_CLIP_DINK]))
    {
        s_iCs2RealWavMask |= 1;
    }
    else
    {
        ResolveCstrikePath("sound\\player\\bhit_helmet-1.wav", path, sizeof(path));
        LoadMonoToStereoClip44k(path, &s_Cs2Clips[CS2_CLIP_DINK]);
    }

    // 2. headshot_armor_flesh.wav (fallback: dry unprocessed CS 1.6 bhit_flesh-2/1.wav)
    ResolveCstrikePath("metahook\\sounds\\headshot_armor_flesh.wav", path, sizeof(path));
    if (LoadWavStereoOverride44k(path, &s_Cs2Clips[CS2_CLIP_ARMOR_FLESH]))
    {
        s_iCs2RealWavMask |= 2;
    }
    else
    {
        ResolveCstrikePath("sound\\player\\bhit_flesh-2.wav", path, sizeof(path));
        if (!LoadMonoToStereoClip44k(path, &s_Cs2Clips[CS2_CLIP_ARMOR_FLESH]))
        {
            ResolveCstrikePath("sound\\player\\bhit_flesh-1.wav", path, sizeof(path));
            LoadMonoToStereoClip44k(path, &s_Cs2Clips[CS2_CLIP_ARMOR_FLESH]);
        }
    }

    // 3. headshot_noarmor_01..05.wav (or headshot_noarmor.wav; fallback: CS 1.6 headshot1..3.wav)
    bool foundRealNoArmor = false;
    for (int k = 0; k < 5; k++)
    {
        char rel[64];
        snprintf(rel, sizeof(rel), "metahook\\sounds\\headshot_noarmor_0%d.wav", k + 1);
        ResolveCstrikePath(rel, path, sizeof(path));
        if (LoadWavStereoOverride44k(path, &s_Cs2Clips[CS2_CLIP_NOARMOR_0 + s_iCs2NoArmorCount]))
        {
            s_iCs2NoArmorCount++;
            foundRealNoArmor = true;
        }
    }
    if (!foundRealNoArmor)
    {
        ResolveCstrikePath("metahook\\sounds\\headshot_noarmor.wav", path, sizeof(path));
        if (LoadWavStereoOverride44k(path, &s_Cs2Clips[CS2_CLIP_NOARMOR_0]))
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
            if (LoadMonoToStereoClip44k(path, &s_Cs2Clips[CS2_CLIP_NOARMOR_0 + s_iCs2NoArmorCount]))
                s_iCs2NoArmorCount++;
        }
    }

    // 4. kill_doof_01.wav (NO fake synthesized substitute — honest silence if absent!)
    ResolveCstrikePath("metahook\\sounds\\kill_doof_01.wav", path, sizeof(path));
    if (LoadWavStereoOverride44k(path, &s_Cs2Clips[CS2_CLIP_KILL_DOOF]))
    {
        s_iCs2RealWavMask |= 8;
    }

    PublishCs2WavMaskCvar();
}

static void BakeAllAudioClips(void)
{
    if (s_bAudioBaked)
        return;

    char pHelm[MAX_PATH], pFlesh[MAX_PATH], pHs[MAX_PATH];
    ResolveCstrikePath("sound\\player\\bhit_helmet-1.wav", pHelm, sizeof(pHelm));
    ResolveCstrikePath("sound\\player\\bhit_flesh-2.wav", pFlesh, sizeof(pFlesh));
    ResolveCstrikePath("sound\\player\\headshot2.wav", pHs, sizeof(pHs));

    float* realHelm = NULL;  int realHelmLen = 0;
    float* realFlesh = NULL; int realFleshLen = 0;
    float* realHs = NULL;    int realHsLen = 0;

    LoadWavMonoResampled44k(pHelm, &realHelm, &realHelmLen);
    if (!LoadWavMonoResampled44k(pFlesh, &realFlesh, &realFleshLen))
    {
        ResolveCstrikePath("sound\\player\\bhit_flesh-1.wav", pFlesh, sizeof(pFlesh));
        LoadWavMonoResampled44k(pFlesh, &realFlesh, &realFleshLen);
    }
    if (!LoadWavMonoResampled44k(pHs, &realHs, &realHsLen))
    {
        ResolveCstrikePath("sound\\player\\headshot1.wav", pHs, sizeof(pHs));
        LoadWavMonoResampled44k(pHs, &realHs, &realHsLen);
    }

    BakeHelmetClip(&s_Clips[HS_CLIP_HELMET_DINK], false, realHelm, realHelmLen, realFlesh, realFleshLen);
    BakeHelmetClip(&s_Clips[HS_CLIP_HELMET_KILL], true,  realHelm, realHelmLen, realFlesh, realFleshLen);
    BakeFleshClip(&s_Clips[HS_CLIP_FLESH_HIT],    false, realFlesh, realFleshLen, realHs, realHsLen);
    BakeFleshClip(&s_Clips[HS_CLIP_FLESH_KILL],   true,  realFlesh, realFleshLen, realHs, realHsLen);

    if (realHelm) free(realHelm);
    if (realFlesh) free(realFlesh);
    if (realHs) free(realHs);

    // Optional user WAV overrides in cstrike\metahook\sounds\ (Mode 0 Legacy)
    const char* overrides[HS_CLIP_COUNT] = {
        "metahook\\sounds\\hs_helmet_dink.wav",
        "metahook\\sounds\\hs_helmet_kill.wav",
        "metahook\\sounds\\hs_flesh_hit.wav",
        "metahook\\sounds\\hs_flesh_kill.wav"
    };
    for (int i = 0; i < HS_CLIP_COUNT; i++)
    {
        char ovPath[MAX_PATH];
        ResolveCstrikePath(overrides[i], ovPath, sizeof(ovPath));
        LoadWavStereoOverride44k(ovPath, &s_Clips[i]);
    }

    LoadCs2RawAudioBank();
    s_bAudioBaked = true;
}

static void ReloadAllAudioClips(void)
{
    if (!s_bAudioCSInit)
    {
        s_bAudioBaked = false;
        BakeAllAudioClips();
        return;
    }

    EnterCriticalSection(&s_AudioCS);
    memset(s_Voices, 0, sizeof(s_Voices));
    InterlockedExchange(&s_bAnyVoiceActive, 0);
    s_bAudioBaked = false;
    BakeAllAudioClips();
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
        hdrs[b].dwFlags |= WHDR_DONE; // Mark free for first write
    }

    while (InterlockedCompareExchange(&s_bAudioStop, 0, 0) == 0)
    {
        if (InterlockedCompareExchange(&s_bAnyVoiceActive, 0, 0) == 0)
        {
            // Sleep with 0.00% CPU until a headshot voice is triggered or shutdown requested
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

            // Mix active voices into this buffer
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
                StereoClip* cl = (vo->clipId >= 100)
                    ? &s_Cs2Clips[vo->clipId - 100]
                    : &s_Clips[vo->clipId];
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

                    if (vo->style == 1)
                    {
                        // Heavy Impact: punchy low-end shelf (~150Hz) + gentle saturation drive
                        const float lpA = 0.022f;
                        vo->lpStateL += lpA * (sL - vo->lpStateL);
                        vo->lpStateR += lpA * (sR - vo->lpStateR);
                        sL = tanhf((sL + vo->lpStateL * 1.15f) * 1.18f);
                        sR = tanhf((sR + vo->lpStateR * 1.15f) * 1.18f);
                    }
                    else if (vo->style == 2)
                    {
                        // Crisp Dink Only: 1-pole HPF (~520Hz) trims bass for razor-clean competitive cue
                        const float hpA = 0.928f;
                        float outL = hpA * (vo->hpStateL + sL - vo->hpPrevInL);
                        float outR = hpA * (vo->hpStateR + sR - vo->hpPrevInR);
                        vo->hpPrevInL = sL; vo->hpStateL = outL;
                        vo->hpPrevInR = sR; vo->hpStateR = outR;
                        sL = outL * 1.10f;
                        sR = outR * 1.10f;
                    }

                    mixL[i] += sL * vo->gain;
                    mixR[i] += sR * vo->gain;
                    vo->pos += vo->pitch;
                }
            }

            // Recompute active voice flag under lock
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
    {
        waveOutUnprepareHeader(hwo, &hdrs[b], sizeof(WAVEHDR));
    }
    waveOutClose(hwo);
    if (hWaveDone) CloseHandle(hWaveDone);
    return 0;
}

static void StartAudioEngine(void)
{
    if (s_bAudioStarted)
        return;

    BakeAllAudioClips();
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
    for (int i = 0; i < HS_CLIP_COUNT; i++)
        FreeStereoClip(&s_Clips[i]);
    for (int i = 0; i < CS2_CLIP_COUNT; i++)
        FreeStereoClip(&s_Cs2Clips[i]);
    s_iCs2NoArmorCount = 0;
    s_iCs2RealWavMask = 0;
    s_bAudioBaked = false;
    s_bAudioStarted = false;
}

// ============================================================================
// PART 1B: CS2 MIX LAYER DUCKING (via GoldSrc engine volume cvar)
//   WinMM stream stays un-ducked while hw.dll guns/explosions/ambient dip.
// ============================================================================
static bool   s_bDuckApplied = false;
static float  s_flDuckBaseVol = 0.75f;
static float  s_flDuckLastWritten = 0.75f;
static double s_dDuckHsStart = -10.0;
static double s_dDuckKillStart = -10.0;

static void RestoreDuckVolume(void)
{
    if (!s_bDuckApplied)
        return;
    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("volume");
        if (cv)
            cv->value = s_flDuckBaseVol;
    }
    s_bDuckApplied = false;
}

static void UpdateDuckVolume(double now)
{
    int mode = GetHsInt("wm_hs_mode", 0);
    if (mode != 1 || !GetHsBool("wm_hs_enable", true) || !GetHsBool("wm_hs_duck_enable", true))
    {
        RestoreDuckVolume();
        return;
    }
    if (!gEngfuncs.pfnGetCvarPointer)
        return;
    cvar_t* cv = gEngfuncs.pfnGetCvarPointer("volume");
    if (!cv)
        return;

    // Detect external user volume changes
    if (!s_bDuckApplied)
    {
        s_flDuckBaseVol = ClampF(cv->value, 0.0f, 2.0f);
    }
    else if (fabsf(cv->value - s_flDuckLastWritten) > 0.005f)
    {
        s_flDuckBaseVol = ClampF(cv->value, 0.0f, 2.0f);
    }

    // PlayerAttackerFeedbackLayer curve: 0.000->1.0, 0.104->1.0, 0.178->0.0
    float hsAmt = 0.0f;
    float ageHs = (float)(now - s_dDuckHsStart);
    if (ageHs >= 0.0f && ageHs < 0.1785f)
    {
        if (ageHs <= 0.1037f)
            hsAmt = 1.0f;
        else
            hsAmt = ClampF(1.0f - (ageHs - 0.1037f) / (0.1785f - 0.1037f), 0.0f, 1.0f);
    }

    // KillCardLayer curve: 0.000->1.0, 0.094->1.0, 0.255->0.0
    float killAmt = 0.0f;
    float ageKill = (float)(now - s_dDuckKillStart);
    if (ageKill >= 0.0f && ageKill < 0.2546f)
    {
        if (ageKill <= 0.0945f)
            killAmt = 1.0f;
        else
            killAmt = ClampF(1.0f - (ageKill - 0.0945f) / (0.2546f - 0.0945f), 0.0f, 1.0f);
    }

    float hsDuckFloor   = ClampF(GetHsFloat("wm_hs_duck_hs", 75.0f) / 100.0f, 0.10f, 1.0f);
    float killDuckFloor = ClampF(GetHsFloat("wm_hs_duck_kill", 70.0f) / 100.0f, 0.10f, 1.0f);

    float multHs   = 1.0f - (1.0f - hsDuckFloor) * hsAmt;
    float multKill = 1.0f - (1.0f - killDuckFloor) * killAmt;
    float mult     = (multHs < multKill) ? multHs : multKill;

    if (mult < 0.998f)
    {
        float target = s_flDuckBaseVol * mult;
        cv->value = target;
        s_flDuckLastWritten = target;
        s_bDuckApplied = true;
    }
    else if (s_bDuckApplied)
    {
        cv->value = s_flDuckBaseVol;
        s_bDuckApplied = false;
    }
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

static void QueueMixerVoiceLocked(int clipId, float pitch, float gain, int style)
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
    memset(vo, 0, sizeof(*vo));
    vo->active = true;
    vo->clipId = clipId;
    vo->pos    = 0.0f;
    vo->pitch  = pitch;
    vo->gain   = gain;
    vo->style  = style;
    InterlockedExchange(&s_bAnyVoiceActive, 1);
}

static float GetEffectiveUnDuckedEngineVol(bool boostForLegacy)
{
    float engVol = 0.75f;
    if (s_bDuckApplied)
    {
        engVol = s_flDuckBaseVol;
    }
    else if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer("volume");
        if (cv) engVol = ClampF(cv->value, 0.0f, 2.0f);
    }
    if (boostForLegacy)
        return ClampF(engVol * 1.15f, 0.15f, 1.35f);
    return ClampF(engVol, 0.05f, 1.50f);
}

// Mode 1 (CS2 Authentic) exact 3-layer playback matching game_sounds_player/ui.vsndevts
static void PlayCs2AuthenticHeadshot(bool isKill, bool hasHelmet)
{
    if (!GetHsBool("wm_hs_sound", true) || !s_bAudioStarted || !IsAudioForegroundAllowed())
        return;
    float volPct = ClampF(GetHsFloat("wm_hs_volume", 115.0f), 0.0f, 200.0f);
    if (volPct <= 0.1f)
        return;

    float userGain = volPct / 100.0f;
    float effVol = GetEffectiveUnDuckedEngineVol(false);

    EnterCriticalSection(&s_AudioCS);
    s_flEngineVol = effVol;
    if (hasHelmet)
    {
        if (isKill)
        {
            // DeathHeadShot.AttackerFeedback.Dink (pitch 1.1, vol 0.6)
            // + DeathHeadShot.AttackerFeedback.Flesh (pitch 1.0, vol 0.3)
            // + UI.KillCard.1 kill_doof_01 (pitch 1.0, vol 0.6)
            if (s_Cs2Clips[CS2_CLIP_DINK].length > 1)
                QueueMixerVoiceLocked(100 + CS2_CLIP_DINK, 1.1f, 0.60f * userGain, 0);
            if (s_Cs2Clips[CS2_CLIP_ARMOR_FLESH].length > 1)
                QueueMixerVoiceLocked(100 + CS2_CLIP_ARMOR_FLESH, 1.0f, 0.30f * userGain, 0);
            if (s_Cs2Clips[CS2_CLIP_KILL_DOOF].length > 1)
                QueueMixerVoiceLocked(100 + CS2_CLIP_KILL_DOOF, 1.0f, 0.60f * userGain, 0);
        }
        else
        {
            // DamageHeadShotArmor.AttackerFeedback (pitch 1.0, vol 0.5)
            if (s_Cs2Clips[CS2_CLIP_DINK].length > 1)
                QueueMixerVoiceLocked(100 + CS2_CLIP_DINK, 1.0f, 0.50f * userGain, 0);
        }
    }
    else
    {
        if (s_iCs2NoArmorCount > 0)
        {
            int pick = (int)(Rand01() * (float)s_iCs2NoArmorCount);
            if (pick >= s_iCs2NoArmorCount) pick = s_iCs2NoArmorCount - 1;
            float g = isKill ? 0.40f : 0.50f;
            QueueMixerVoiceLocked(100 + CS2_CLIP_NOARMOR_0 + pick, 1.0f, g * userGain, 0);
        }
        if (isKill && s_Cs2Clips[CS2_CLIP_KILL_DOOF].length > 1)
        {
            QueueMixerVoiceLocked(100 + CS2_CLIP_KILL_DOOF, 1.0f, 0.60f * userGain, 0);
        }
    }
    LeaveCriticalSection(&s_AudioCS);

    if (s_hAudioWake) SetEvent(s_hAudioWake);
}

static void PlayCs2AuthenticKillCardOnly(void)
{
    if (!GetHsBool("wm_hs_sound", true) || !s_bAudioStarted || !IsAudioForegroundAllowed())
        return;
    if (s_Cs2Clips[CS2_CLIP_KILL_DOOF].length <= 1)
        return;
    float volPct = ClampF(GetHsFloat("wm_hs_volume", 115.0f), 0.0f, 200.0f);
    if (volPct <= 0.1f)
        return;

    float effVol = GetEffectiveUnDuckedEngineVol(false);
    EnterCriticalSection(&s_AudioCS);
    s_flEngineVol = effVol;
    QueueMixerVoiceLocked(100 + CS2_CLIP_KILL_DOOF, 1.0f, 0.60f * (volPct / 100.0f), 0);
    LeaveCriticalSection(&s_AudioCS);

    if (s_hAudioWake) SetEvent(s_hAudioWake);
}

static void PlayHeadshotSound(bool isKill, bool hasHelmet)
{
    if (!GetHsBool("wm_hs_sound", true) || !s_bAudioStarted || !IsAudioForegroundAllowed())
        return;

    float volPct = ClampF(GetHsFloat("wm_hs_volume", 110.0f), 0.0f, 200.0f);
    if (volPct <= 0.1f)
        return;

    float effectiveEngVol = GetEffectiveUnDuckedEngineVol(true);

    int style = GetHsInt("wm_hs_sound_style", 0);
    if (style < 0 || style > 2) style = 0;

    int clipId = hasHelmet ? (isKill ? HS_CLIP_HELMET_KILL : HS_CLIP_HELMET_DINK)
                           : (isKill ? HS_CLIP_FLESH_KILL  : HS_CLIP_FLESH_HIT);

    float pitch = 1.0f + RandRange(-0.025f, 0.030f);
    float gain  = (volPct / 100.0f) * (isKill ? 1.0f : 0.84f);

    EnterCriticalSection(&s_AudioCS);
    s_flEngineVol = effectiveEngVol;
    QueueMixerVoiceLocked(clipId, pitch, gain, style);
    LeaveCriticalSection(&s_AudioCS);

    if (s_hAudioWake) SetEvent(s_hAudioWake);
}

// ============================================================================
// PART 2: 3D WORLD-SPACE VFX POOLS (Rendered inside g_uiSceneFBO + HDR Bloom!)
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
    bool additive;
};

struct HsShard
{
    bool active;
    float pos[3];
    float vel[3];
    float axis[3];
    float angle, angVel;
    float size;
    float age, life;
    float floorZ;
    float tint;
};

struct HsFlare
{
    bool active;
    float pos[3];
    float dir[3];
    float age, life;
    float radius;
    bool isKill;
    bool hasHelmet;
};

static const int kMaxSparks = 192;
static const int kMaxDrops  = 160;
static const int kMaxMist   = 72;
static const int kMaxShards = 64;
static const int kMaxFlares = 20;

static HsSpark     s_Sparks[kMaxSparks];
static HsBloodDrop s_Drops[kMaxDrops];
static HsMist      s_Mist[kMaxMist];
static HsShard     s_Shards[kMaxShards];
static HsFlare     s_Flares[kMaxFlares];

static GLuint s_uiGlowTex = 0;
static GLuint s_uiRingTex = 0;

// Cached camera basis for crisp billboard/screen updates
static float s_flLastCamPos[3] = { 0.0f, 0.0f, 0.0f };
static float s_flLastCamFwd[3] = { 1.0f, 0.0f, 0.0f };
static double s_dLastFrameTime = 0.0;

// Screen impact & camera punch & hitmarker state
static double s_dImpactTime = -10.0;
static bool   s_bImpactKill = false;
static bool   s_bImpactHelmet = false;
static float  s_flImpactStrength = 0.0f; // cached 0..1 at trigger time

static float  s_flScreenVec[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
static float  s_flCamFovPunch  = 0.0f;
static float  s_flCamRollDir   = 1.0f;

// Deduplication against double-fires (shotgun pellets / DeathMsg fallback)
static double s_dLastVictimHsh[33];
static double s_dLastVictimKillCard[33];
static double s_dLastAudioTime = -10.0;
static bool   s_bLastAudioWasKill = false;
static bool   s_bCommandsRegistered = false;

// CS2 Bottom-Center Kill Cards state (Mode 1 only; up to 5 fanned cards, 12 deg step)
struct Cs2KillCard
{
    double birthTime;
    bool isHeadshot;
    float curAngleDeg;
};
static Cs2KillCard s_KillCards[5];
static int s_iKillCardCount = 0;
static int s_iKillCardTotal = 0;
static double s_dLastKillCardUpdate = 0.0;

static void ResetKillCards(void)
{
    memset(s_KillCards, 0, sizeof(s_KillCards));
    s_iKillCardCount = 0;
    s_iKillCardTotal = 0;
    s_dLastKillCardUpdate = 0.0;
}

static void PushKillCard(bool isHeadshot, double now)
{
    s_iKillCardTotal++;
    if (s_iKillCardCount < 5)
    {
        Cs2KillCard* c = &s_KillCards[s_iKillCardCount];
        c->birthTime = now;
        c->isHeadshot = isHeadshot;
        c->curAngleDeg = 0.0f;
        s_iKillCardCount++;
    }
    else
    {
        // Shift left and put the latest kill on the right end
        for (int i = 0; i < 4; i++)
            s_KillCards[i] = s_KillCards[i + 1];
        s_KillCards[4].birthTime = now;
        s_KillCards[4].isHeadshot = isHeadshot;
        s_KillCards[4].curAngleDeg = 24.0f;
    }
}

static void DestroyTextures(void)
{
    if (s_uiGlowTex) { glDeleteTextures(1, &s_uiGlowTex); s_uiGlowTex = 0; }
    if (s_uiRingTex) { glDeleteTextures(1, &s_uiRingTex); s_uiRingTex = 0; }
}

static void EnsureTextures(void)
{
    if (!s_uiGlowTex)
    {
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

    if (!s_uiRingTex)
    {
        const int sz = 64;
        uint8_t px[64 * 64 * 4];
        for (int y = 0; y < sz; y++)
        {
            for (int x = 0; x < sz; x++)
            {
                float fx = ((float)x + 0.5f) / (float)sz * 2.0f - 1.0f;
                float fy = ((float)y + 0.5f) / (float)sz * 2.0f - 1.0f;
                float d = sqrtf(fx * fx + fy * fy);
                float ring = expf(-powf((d - 0.78f) / 0.11f, 2.0f));
                float fade = ClampF((1.0f - d) * 6.0f, 0.0f, 1.0f);
                float a = ring * fade;
                int idx = (y * sz + x) * 4;
                px[idx + 0] = 255;
                px[idx + 1] = 255;
                px[idx + 2] = 255;
                px[idx + 3] = (uint8_t)(ClampF(a, 0.0f, 1.0f) * 255.0f);
            }
        }
        glGenTextures(1, &s_uiRingTex);
        glBindTexture(GL_TEXTURE_2D, s_uiRingTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sz, sz, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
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
                      float alpha, float r, float g, float b, bool additive)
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
    m->additive = additive;
}

static void SpawnShard(const float origin[3], const float vel[3], float life, float size, float floorZ)
{
    int slot = -1;
    float maxRatio = -1.0f;
    int oldest = 0;
    for (int i = 0; i < kMaxShards; i++)
    {
        if (!s_Shards[i].active) { slot = i; break; }
        float r = s_Shards[i].age / s_Shards[i].life;
        if (r > maxRatio) { maxRatio = r; oldest = i; }
    }
    if (slot < 0) slot = oldest;
    HsShard* sh = &s_Shards[slot];
    sh->active = true;
    sh->pos[0] = origin[0]; sh->pos[1] = origin[1]; sh->pos[2] = origin[2];
    sh->vel[0] = vel[0];    sh->vel[1] = vel[1];    sh->vel[2] = vel[2];
    sh->axis[0] = RandRange(-1.0f, 1.0f);
    sh->axis[1] = RandRange(-1.0f, 1.0f);
    sh->axis[2] = RandRange(-1.0f, 1.0f);
    VecNorm(sh->axis);
    sh->angle = RandRange(0.0f, 6.28318f);
    sh->angVel = RandRange(12.0f, 28.0f) * (Rand01() < 0.5f ? -1.0f : 1.0f);
    sh->size = size;
    sh->age = 0.0f;
    sh->life = life;
    sh->floorZ = floorZ;
    sh->tint = RandRange(0.18f, 0.36f);
}

static void SpawnFlare(const float origin[3], const float dir[3], float radius, float life, bool isKill, bool hasHelmet)
{
    int slot = -1;
    float maxRatio = -1.0f;
    int oldest = 0;
    for (int i = 0; i < kMaxFlares; i++)
    {
        if (!s_Flares[i].active) { slot = i; break; }
        float r = s_Flares[i].age / s_Flares[i].life;
        if (r > maxRatio) { maxRatio = r; oldest = i; }
    }
    if (slot < 0) slot = oldest;
    HsFlare* f = &s_Flares[slot];
    f->active = true;
    f->pos[0] = origin[0]; f->pos[1] = origin[1]; f->pos[2] = origin[2];
    f->dir[0] = dir[0];    f->dir[1] = dir[1];    f->dir[2] = dir[2];
    f->age = 0.0f;
    f->life = life;
    f->radius = radius;
    f->isKill = isKill;
    f->hasHelmet = hasHelmet;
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
static void Cmd_ReloadWav(void)    { ReloadAllAudioClips(); }
static void Cmd_TestBodyKill(void)
{
    double now = GetNowSec();
    if (GetHsInt("wm_hs_mode", 0) == 1)
    {
        s_dDuckKillStart = now;
        PlayCs2AuthenticKillCardOnly();
        PushKillCard(false, now);
    }
    else
    {
        SpawnTestEffect(true, false);
    }
}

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
    RestoreDuckVolume();
    ResetKillCards();
    memset(s_Sparks, 0, sizeof(s_Sparks));
    memset(s_Drops,  0, sizeof(s_Drops));
    memset(s_Mist,   0, sizeof(s_Mist));
    memset(s_Shards, 0, sizeof(s_Shards));
    memset(s_Flares, 0, sizeof(s_Flares));
    memset(s_dLastVictimHsh, 0, sizeof(s_dLastVictimHsh));
    memset(s_dLastVictimKillCard, 0, sizeof(s_dLastVictimKillCard));
    s_dImpactTime = -10.0;
    s_dDuckHsStart = -10.0;
    s_dDuckKillStart = -10.0;
    s_flScreenVec[0] = s_flScreenVec[1] = s_flScreenVec[2] = s_flScreenVec[3] = 0.0f;
    s_flCamFovPunch = 0.0f;
    s_dLastFrameTime = 0.0;
}

void WorldHeadshot_OnResetHUD(void)
{
    ResetKillCards();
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
    RestoreDuckVolume();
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

    int mode = GetHsInt("wm_hs_mode", 0);
    double now = GetNowSec();

    // Dedup multi-pellet shotgun bursts (allow instant upgrade from non-kill to kill!)
    bool allowAudio = true;
    if (!isTest)
    {
        if (victim >= 1 && victim <= 32)
            s_dLastVictimHsh[victim] = now;

        double dtAud = now - s_dLastAudioTime;
        if (dtAud < 0.038 && !(isKill && !s_bLastAudioWasKill))
            allowAudio = false;
    }

    if (mode == 1)
    {
        // Authentic CS2 mode: 3-layer raw audio + mix ducking + bottom kill cards (NO fake screen/camera/hitmarker!)
        if (allowAudio)
        {
            s_dLastAudioTime = now;
            s_bLastAudioWasKill = isKill;
            s_dDuckHsStart = now;
            if (isKill)
                s_dDuckKillStart = now;
            PlayCs2AuthenticHeadshot(isKill, hasHelmet);
        }
        if (isKill)
        {
            bool allowCard = isTest || victim < 1 || victim > 32 || (now - s_dLastVictimKillCard[victim]) > 0.25;
            if (allowCard)
            {
                if (victim >= 1 && victim <= 32)
                    s_dLastVictimKillCard[victim] = now;
                PushKillCard(true, now);
            }
        }
    }
    else
    {
        // Legacy Mode 0: 100% identical to original behavior
        if (allowAudio)
        {
            s_dLastAudioTime = now;
            s_bLastAudioWasKill = isKill;
            PlayHeadshotSound(isKill, hasHelmet);
        }

        // Trigger screen pulse & hitmarker & camera punch
        if (allowAudio || isKill)
        {
            s_dImpactTime = now;
            s_bImpactKill = isKill;
            s_bImpactHelmet = hasHelmet;
            s_flImpactStrength = isKill ? 1.0f : 0.62f;
            s_flCamRollDir = -s_flCamRollDir;
        }
    }

    // Normalize bullet direction
    float dir[3] = { rawDir[0], rawDir[1], rawDir[2] };
    float dirLenSq = dir[0]*dir[0] + dir[1]*dir[1] + dir[2]*dir[2];
    if (dirLenSq < 1e-5f)
    {
        dir[0] = pos[0] - s_flLastCamPos[0];
        dir[1] = pos[1] - s_flLastCamPos[1];
        dir[2] = pos[2] - s_flLastCamPos[2];
    }
    VecNorm(dir);

    float fxScale = ClampF(GetHsFloat("wm_hs_fx_scale", 1.0f), 0.4f, 1.8f);
    float basisR[3], basisU[3];
    BuildBasisFromDir(dir, basisR, basisU);

    // Reflected direction back toward shooter (for helmet spark spray!)
    float refl[3] = { -dir[0], -dir[1], -dir[2] };
    float floorZ = pos[2] - 60.0f;

    bool doSparks = GetHsBool("wm_hs_sparks", true);
    bool doBlood  = GetHsBool("wm_hs_blood", true);
    bool doDlight = (mode == 0) && GetHsBool("wm_hs_dlight", true);

    // 1. Subtle localized Dynamic Light Flash (Legacy mode only — CS2 does not spawn fake dlight)
    if (doDlight && hasHelmet && gEngfuncs.pEfxAPI && gEngfuncs.pEfxAPI->CL_AllocDlight)
    {
        dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(0);
        if (dl)
        {
            dl->origin[0] = pos[0] + refl[0] * 3.0f;
            dl->origin[1] = pos[1] + refl[1] * 3.0f;
            dl->origin[2] = pos[2] + 2.0f;
            dl->radius = (isKill ? 42.0f : 32.0f) * fxScale;
            dl->color.r = 255;
            dl->color.g = isKill ? 205 : 220;
            dl->color.b = isKill ? 120 : 140;
            dl->die = (gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0f) + 0.048f;
            dl->decay = dl->radius * 20.0f;
        }
    }

    // 2. Tiny tight core glint (Legacy mode only)
    if (mode == 0 && doSparks && hasHelmet)
    {
        float rad = (isKill ? 5.5f : 4.2f) * fxScale;
        SpawnFlare(pos, refl, rad, isKill ? 0.060f : 0.045f, false, true);
    }

    // 3. Tight CS2 Helmet Spark Pop (short hairline sparks, ~10-25 units travel, 70-140ms)
    if (doSparks && hasHelmet)
    {
        int sparkCount = isKill ? 9 : 7;
        sparkCount = (int)(sparkCount * ClampF(fxScale, 0.7f, 1.4f));
        if (sparkCount < 4) sparkCount = 4;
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
            float life = RandRange(0.07f, isKill ? 0.14f : 0.11f);
            float width = RandRange(0.26f, 0.46f) * fxScale;
            SpawnSpark(pos, vel, life, width, floorZ);
        }

        // Single tiny dust/smoke puff right at the helmet hit
        float wispVel[3] = {
            refl[0] * RandRange(12.0f, 26.0f),
            refl[1] * RandRange(12.0f, 26.0f),
            RandRange(14.0f, 28.0f)
        };
        SpawnMist(pos, wispVel, 0.18f, 2.0f * fxScale, 6.5f * fxScale,
                  0.14f, 0.80f, 0.78f, 0.72f, false);
    }

    // 4. Compact CS2 Directional Blood Mist & Fine Droplets (exit side behind head)
    if (doBlood)
    {
        int dropCount = isKill ? (hasHelmet ? 7 : 10) : 5;
        dropCount = (int)(dropCount * ClampF(fxScale, 0.7f, 1.4f));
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
            SpawnBloodDrop(pos, vel, RandRange(0.10f, isKill ? 0.20f : 0.15f), RandRange(0.38f, 0.68f) * fxScale, floorZ);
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
                      2.6f * fxScale, (isKill ? 9.0f : 6.5f) * fxScale,
                      isKill ? 0.36f : 0.24f, 0.68f, 0.03f, 0.03f, false);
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

    // Locate "HSH:" payload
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
    cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
    if (!pLocal)
        return;

    if (victim == pLocal->index)
    {
        ResetKillCards();
        return;
    }

    if (killer != pLocal->index || killer == victim)
        return;

    if (!GetHsBool("wm_hs_enable", true))
        return;

    int mode = GetHsInt("wm_hs_mode", 0);
    double now = GetNowSec();

    if (!headshot)
    {
        // In CS2 Authentic mode, non-headshot kills also play UI.KillCard.1 + KillCardLayer duck + kill card
        if (mode == 1)
        {
            bool allowCard = (victim < 1 || victim > 32) || (now - s_dLastVictimKillCard[victim]) > 0.25;
            if (allowCard)
            {
                if (victim >= 1 && victim <= 32)
                    s_dLastVictimKillCard[victim] = now;
                s_dDuckKillStart = now;
                PlayCs2AuthenticKillCardOnly();
                PushKillCard(false, now);
            }
        }
        return;
    }

    // Skip if authoritative HSH: packet already fired for this victim recently
    if (victim >= 1 && victim <= 32 && (now - s_dLastVictimHsh[victim]) < 0.22)
        return;

    // Fallback for vanilla servers without cs2_headshot.amxx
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

// ============================================================================
// PART 3: SIMULATION, SCREEN PULSE & VISUAL-ONLY CAMERA PUNCH
// ============================================================================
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

    // Keep live status cvar synced for master_menu (covers load order where world_mod inits before master_menu registers CVars)
    PublishCs2WavMaskCvar();

    // Update CS2 volume ducking (auto-restores cleanly in Legacy mode or when disabled)
    UpdateDuckVolume(now);

    int mode = GetHsInt("wm_hs_mode", 0);

    // Update screen impact envelope & camera punch (Legacy mode 0 only!)
    float age = (float)(now - s_dImpactTime);
    if (mode == 0 && age >= 0.0f && age < 0.28f && GetHsBool("wm_hs_enable", true))
    {
        float atk = ClampF(age / 0.011f, 0.0f, 1.0f);
        float tailDur = s_bImpactKill ? 0.165f : 0.105f;
        float dec = expf(-age * (3.6f / tailDur));
        float env = atk * dec * s_flImpactStrength;

        if (GetHsBool("wm_hs_screen_fx", true))
        {
            float str = ClampF(GetHsFloat("wm_hs_screen_strength", 65.0f) / 100.0f, 0.0f, 1.5f);
            float e = ClampF(env * str, 0.0f, 1.5f);
            s_flScreenVec[0] = e;
            s_flScreenVec[1] = e * (s_bImpactKill ? 1.0f : 0.45f);
            s_flScreenVec[2] = s_bImpactHelmet ? 1.0f : 0.0f;
            s_flScreenVec[3] = e * (s_bImpactKill ? 1.0f : 0.50f);
        }
        else
        {
            s_flScreenVec[0] = s_flScreenVec[1] = s_flScreenVec[2] = s_flScreenVec[3] = 0.0f;
        }

        float camPct = ClampF(GetHsFloat("wm_hs_cam_punch", 60.0f) / 100.0f, 0.0f, 1.5f);
        float punchMax = s_bImpactKill ? 1.35f : 0.42f;
        float punchEnv = ClampF(age / 0.012f, 0.0f, 1.0f) * expf(-age * (s_bImpactKill ? 18.0f : 26.0f));
        s_flCamFovPunch = punchMax * punchEnv * camPct;
    }
    else
    {
        s_flScreenVec[0] = s_flScreenVec[1] = s_flScreenVec[2] = s_flScreenVec[3] = 0.0f;
        s_flCamFovPunch = 0.0f;
    }

    // Step 3D physics pools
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

    const float shardDrag = expf(-dt * 0.9f);
    for (int i = 0; i < kMaxShards; i++)
    {
        HsShard* sh = &s_Shards[i];
        if (!sh->active) continue;
        sh->age += dt;
        if (sh->age >= sh->life) { sh->active = false; continue; }
        sh->vel[0] *= shardDrag;
        sh->vel[1] *= shardDrag;
        sh->vel[2] -= 780.0f * dt;
        sh->pos[0] += sh->vel[0] * dt;
        sh->pos[1] += sh->vel[1] * dt;
        sh->pos[2] += sh->vel[2] * dt;
        sh->angle += sh->angVel * dt;
        if (sh->pos[2] < sh->floorZ && sh->vel[2] < 0.0f)
        {
            sh->pos[2] = sh->floorZ;
            sh->vel[2] *= -0.25f;
            sh->vel[0] *= 0.45f;
            sh->vel[1] *= 0.45f;
            sh->angVel *= 0.45f;
        }
    }

    for (int i = 0; i < kMaxFlares; i++)
    {
        HsFlare* f = &s_Flares[i];
        if (!f->active) continue;
        f->age += dt;
        if (f->age >= f->life) f->active = false;
    }
}

void WorldHeadshot_ApplyCameraPunch(struct ref_params_s* pparams)
{
    if (!pparams || s_flCamFovPunch <= 0.01f)
        return;
    if (pparams->intermission != 0 || pparams->spectator != 0)
        return;

    // Visual-only camera punch (never touches viewangles yaw/pitch aim or server usercmd!)
    // 1. Subtle micro roll snap alternating L/R on each headshot
    float rollKick = s_flCamRollDir * s_flCamFovPunch * 0.42f;
    pparams->viewangles[2] += rollKick;

    // 2. Subtle physical forward dolly lunge (trace-guarded so never clips into walls)
    float lunge = s_flCamFovPunch * 2.6f;
    if (lunge > 0.05f && gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlayerTrace)
    {
        const float* fwd = s_flLastCamFwd;
        float end[3] = {
            pparams->vieworg[0] + fwd[0] * (lunge + 8.0f),
            pparams->vieworg[1] + fwd[1] * (lunge + 8.0f),
            pparams->vieworg[2] + fwd[2] * (lunge + 8.0f)
        };
        if (gEngfuncs.pEventAPI->EV_SetTraceHull)
            gEngfuncs.pEventAPI->EV_SetTraceHull(2);
        pmtrace_t tr;
        gEngfuncs.pEventAPI->EV_PlayerTrace(pparams->vieworg, end, PM_STUDIO_IGNORE, -1, &tr);
        if (!tr.startsolid && !tr.allsolid)
        {
            float safeLunge = lunge * ClampF(tr.fraction, 0.0f, 1.0f);
            pparams->vieworg[0] += fwd[0] * safeLunge;
            pparams->vieworg[1] += fwd[1] * safeLunge;
            pparams->vieworg[2] += fwd[2] * safeLunge;
        }
    }
}

void WorldHeadshot_GetScreenImpact(float outVec4[4])
{
    outVec4[0] = s_flScreenVec[0];
    outVec4[1] = s_flScreenVec[1];
    outVec4[2] = s_flScreenVec[2];
    outVec4[3] = s_flScreenVec[3];
}

bool WorldHeadshot_IsScreenImpactActive(void)
{
    return (s_flScreenVec[0] > 0.002f);
}

// ============================================================================
// PART 4: 3D WORLD-SPACE RENDERING (Depth-tested inside Scene FBO!)
// ============================================================================
static bool HasAnyActive3DFX(void)
{
    for (int i = 0; i < kMaxFlares; i++) if (s_Flares[i].active) return true;
    for (int i = 0; i < kMaxSparks; i++) if (s_Sparks[i].active) return true;
    for (int i = 0; i < kMaxDrops;  i++) if (s_Drops[i].active)  return true;
    for (int i = 0; i < kMaxMist;   i++) if (s_Mist[i].active)   return true;
    for (int i = 0; i < kMaxShards; i++) if (s_Shards[i].active) return true;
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

    // 1. Alpha-blended Volumetric Blood Mist & Impact Smoke Wisps
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBindTexture(GL_TEXTURE_2D, s_uiGlowTex);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxMist; i++)
    {
        const HsMist* m = &s_Mist[i];
        if (!m->active || m->additive) continue;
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

    // 2. High-Speed Directional Blood Droplet Streaks (alpha-blended dark-to-bright crimson)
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

    // 3. Spinning Helmet / Kevlar Shard Debris (tactile metallic fragments)
    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxShards; i++)
    {
        const HsShard* sh = &s_Shards[i];
        if (!sh->active) continue;
        float t = ClampF(sh->age / sh->life, 0.0f, 1.0f);
        float a = ClampF((1.0f - t) * 2.5f, 0.0f, 1.0f);

        float r0[3], u0[3];
        BuildBasisFromDir(sh->axis, r0, u0);
        float c = cosf(sh->angle), s = sinf(sh->angle);
        float sx = (r0[0]*c + u0[0]*s) * sh->size;
        float sy = (r0[1]*c + u0[1]*s) * sh->size;
        float sz = (r0[2]*c + u0[2]*s) * sh->size;
        float vx = (-r0[0]*s + u0[0]*c) * (sh->size * 0.65f);
        float vy = (-r0[1]*s + u0[1]*c) * (sh->size * 0.65f);
        float vz = (-r0[2]*s + u0[2]*c) * (sh->size * 0.65f);

        // Hot glint edge cools quickly to dark helmet kevlar
        float hot = expf(-sh->age * 16.0f);
        float cr = sh->tint + hot * 0.72f;
        float cg = sh->tint * 1.04f + hot * 0.45f;
        float cb = sh->tint * 1.12f + hot * 0.12f;

        glColor4f(ClampF(cr, 0.0f, 1.0f), ClampF(cg, 0.0f, 1.0f), ClampF(cb, 0.0f, 1.0f), a);
        glVertex3f(sh->pos[0] - sx - vx, sh->pos[1] - sy - vy, sh->pos[2] - sz - vz);
        glVertex3f(sh->pos[0] + sx - vx * 0.7f, sh->pos[1] + sy - vy * 0.7f, sh->pos[2] + sz - vz * 0.7f);
        glVertex3f(sh->pos[0] + sx * 0.8f + vx, sh->pos[1] + sy * 0.8f + vy, sh->pos[2] + sz * 0.8f + vz);
        glVertex3f(sh->pos[0] - sx * 0.9f + vx * 0.6f, sh->pos[1] - sy * 0.9f + vy * 0.6f, sh->pos[2] - sz * 0.9f + vz * 0.6f);
    }
    glEnd();

    // 4. Additive Incandescent Helmet Sparks (picked up by HDR Dual Kawase Bloom!)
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

        // Single crisp CS2 hairline spark streak (no bloated halo quad)
        float hwCore = sp->width * (1.0f - 0.35f * t);
        glColor4f(r, g * 0.75f, b * 0.35f, 0.0f);
        glVertex3f(sp->pos[0] - ax[0]*tailLen - side[0]*hwCore, sp->pos[1] - ax[1]*tailLen - side[1]*hwCore, sp->pos[2] - ax[2]*tailLen - side[2]*hwCore);
        glVertex3f(sp->pos[0] - ax[0]*tailLen + side[0]*hwCore, sp->pos[1] - ax[1]*tailLen + side[1]*hwCore, sp->pos[2] - ax[2]*tailLen + side[2]*hwCore);
        glColor4f(1.0f, ClampF(0.95f - cool * 0.35f, 0.45f, 1.0f), ClampF(0.78f - cool * 0.65f, 0.08f, 0.85f), a * 0.88f);
        glVertex3f(sp->pos[0] + ax[0]*headLen + side[0]*hwCore, sp->pos[1] + ax[1]*headLen + side[1]*hwCore, sp->pos[2] + ax[2]*headLen + side[2]*hwCore);
        glVertex3f(sp->pos[0] + ax[0]*headLen - side[0]*hwCore, sp->pos[1] + ax[1]*headLen - side[1]*hwCore, sp->pos[2] + ax[2]*headLen - side[2]*hwCore);
    }
    glEnd();

    // 5. Additive Hot Core Flare & Kill Shock Ring
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, s_uiGlowTex);
    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxFlares; i++)
    {
        const HsFlare* f = &s_Flares[i];
        if (!f->active) continue;
        float t = ClampF(f->age / f->life, 0.0f, 1.0f);
        float a = (1.0f - t) * (1.0f - t);
        float sz = f->radius * (0.60f + 0.55f * t);
        float rx = camR[0] * sz, ry = camR[1] * sz, rz = camR[2] * sz;
        float ux = camU[0] * sz, uy = camU[1] * sz, uz = camU[2] * sz;

        glColor4f(1.0f, 0.90f, 0.58f, a * 0.72f);

        glTexCoord2f(0.0f, 0.0f); glVertex3f(f->pos[0] - rx - ux, f->pos[1] - ry - uy, f->pos[2] - rz - uz);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(f->pos[0] + rx - ux, f->pos[1] + ry - uy, f->pos[2] + rz - uz);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(f->pos[0] + rx + ux, f->pos[1] + ry + uy, f->pos[2] + rz + uz);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(f->pos[0] - rx + ux, f->pos[1] - ry + uy, f->pos[2] - rz + uz);
    }
    glEnd();

    glBindTexture(GL_TEXTURE_2D, s_uiRingTex);
    glBegin(GL_QUADS);
    for (int i = 0; i < kMaxFlares; i++)
    {
        const HsFlare* f = &s_Flares[i];
        if (!f->active || !f->isKill) continue;
        float t = ClampF(f->age / f->life, 0.0f, 1.0f);
        float a = (1.0f - t) * (1.0f - t) * 0.75f;
        float easeOut = 1.0f - (1.0f - t) * (1.0f - t);
        float sz = f->radius * (0.28f + 1.45f * easeOut);
        float rx = camR[0] * sz, ry = camR[1] * sz, rz = camR[2] * sz;
        float ux = camU[0] * sz, uy = camU[1] * sz, uz = camU[2] * sz;

        if (f->hasHelmet)
            glColor4f(1.0f, 0.88f, 0.50f, a);
        else
            glColor4f(1.0f, 0.35f, 0.25f, a);

        glTexCoord2f(0.0f, 0.0f); glVertex3f(f->pos[0] - rx - ux, f->pos[1] - ry - uy, f->pos[2] - rz - uz);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(f->pos[0] + rx - ux, f->pos[1] + ry - uy, f->pos[2] + rz - uz);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(f->pos[0] + rx + ux, f->pos[1] + ry + uy, f->pos[2] + rz + uz);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(f->pos[0] - rx + ux, f->pos[1] - ry + uy, f->pos[2] - rz + uz);
    }
    glEnd();

    glBindTexture(GL_TEXTURE_2D, 0);
    if (s_pglUseProgram) s_pglUseProgram((GLuint)prevProg);
    glPopAttrib();
}

// ============================================================================
// PART 5: 2D HUD — CS2 BOTTOM KILL CARDS (Mode 1) / LEGACY X TICK (Mode 0)
// ============================================================================
static void RenderCs2KillCards2D(int screenW, int screenH)
{
    if (!GetHsBool("wm_hs_killcards", true) || s_iKillCardCount <= 0)
        return;

    double now = GetNowSec();
    float dt = (s_dLastKillCardUpdate > 0.0) ? (float)(now - s_dLastKillCardUpdate) : 0.016f;
    s_dLastKillCardUpdate = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;

    float dpiScale = (screenH >= 1440) ? ((float)screenH / 1080.0f) : ((float)screenH / 1080.0f);
    if (dpiScale < 0.72f) dpiScale = 0.72f;

    float cardW = 42.0f * dpiScale;
    float cardH = 68.0f * dpiScale;
    float pivotX = (float)screenW * 0.5f;
    float pivotY = (float)screenH + 86.0f * dpiScale;
    float fanRadius = 158.0f * dpiScale;

    EnsureGLProcs();
    GLint prevProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
    if (s_pglUseProgram) s_pglUseProgram(0);
    if (s_pglActiveTexture) s_pglActiveTexture(GL_TEXTURE0);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)screenW, (double)screenH, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    int n = s_iKillCardCount;
    float lerpK = ClampF(dt * 12.0f, 0.0f, 1.0f); // ~0.2s smooth fan rotation

    for (int i = 0; i < n; i++)
    {
        Cs2KillCard* c = &s_KillCards[i];
        // Exact CS2 hudhealthammocenter.css fan spacing: 12 deg between neighbors (-24,-12,0,+12,+24 at 5 kills)
        float targetDeg = ((float)i - (float)(n - 1) * 0.5f) * 12.0f;
        c->curAngleDeg += (targetDeg - c->curAngleDeg) * lerpK;

        // Exact CS2 on-kill brightness curve: 0..30% (210ms) bright peak, 30..100% (700ms) ease-out to rest
        float age = (float)(now - c->birthTime);
        float flash = 0.0f;
        if (age >= 0.0f && age < 0.70f)
        {
            if (age <= 0.21f)
                flash = 1.0f;
            else
            {
                float u = ClampF((age - 0.21f) / (0.70f - 0.21f), 0.0f, 1.0f);
                flash = (1.0f - u) * (1.0f - u);
            }
        }

        glPushMatrix();
        glTranslatef(pivotX, pivotY, 0.0f);
        glRotatef(c->curAngleDeg, 0.0f, 0.0f, 1.0f);
        glTranslatef(0.0f, -fanRadius, 0.0f);

        float hw = cardW * 0.5f;
        float hh = cardH * 0.5f;
        float topCut = 5.0f * dpiScale;

        // Outer soft flash glow on kill (0..700ms)
        if (flash > 0.01f)
        {
            float pad = (3.5f + flash * 5.0f) * dpiScale;
            glBegin(GL_QUADS);
            glColor4f(1.0f, c->isHeadshot ? 0.96f : 0.90f, c->isHeadshot ? 0.88f : 0.86f, flash * 0.30f);
            glVertex2f(-hw - pad, -hh - pad);
            glVertex2f( hw + pad, -hh - pad);
            glVertex2f( hw + pad,  hh + pad);
            glVertex2f(-hw - pad,  hh + pad);
            glEnd();
        }

        // Card body (sleek slate with clipped upper corners, flashes bright white on kill!)
        float bgR = 0.09f + flash * 0.82f;
        float bgG = 0.11f + flash * 0.80f;
        float bgB = 0.15f + flash * 0.76f;
        float bgA = 0.82f + flash * 0.14f;

        glBegin(GL_POLYGON);
        glColor4f(bgR, bgG, bgB, bgA);
        glVertex2f(-hw + topCut, -hh);
        glVertex2f( hw - topCut, -hh);
        glVertex2f( hw, -hh + topCut);
        glVertex2f( hw,  hh);
        glVertex2f(-hw,  hh);
        glVertex2f(-hw, -hh + topCut);
        glEnd();

        // Thin crisp card border
        glLineWidth(1.25f * dpiScale);
        glBegin(GL_LINE_LOOP);
        glColor4f(1.0f, 1.0f, 1.0f, 0.32f + flash * 0.68f);
        glVertex2f(-hw + topCut, -hh);
        glVertex2f( hw - topCut, -hh);
        glVertex2f( hw, -hh + topCut);
        glVertex2f( hw,  hh);
        glVertex2f(-hw,  hh);
        glVertex2f(-hw, -hh + topCut);
        glEnd();

        // Top accent bar (subtle warm gold for headshot, crisp light slate for normal kill)
        glBegin(GL_QUADS);
        if (c->isHeadshot)
            glColor4f(1.0f, 0.84f + flash * 0.16f, 0.35f + flash * 0.65f, 0.95f);
        else
            glColor4f(0.88f + flash * 0.12f, 0.92f + flash * 0.08f, 0.98f + flash * 0.02f, 0.82f);
        glVertex2f(-hw + topCut, -hh);
        glVertex2f( hw - topCut, -hh);
        glVertex2f( hw - topCut * 0.6f, -hh + 3.5f * dpiScale);
        glVertex2f(-hw + topCut * 0.6f, -hh + 3.5f * dpiScale);
        glEnd();

        // Center kill pip icon (dark on bright flash, crisp white at rest)
        float icR = (flash > 0.45f) ? 0.10f : 0.96f;
        float icG = (flash > 0.45f) ? 0.11f : (c->isHeadshot ? 0.90f : 0.96f);
        float icB = (flash > 0.45f) ? 0.14f : (c->isHeadshot ? 0.72f : 0.98f);
        float iconY = -4.0f * dpiScale;

        if (c->isHeadshot)
        {
            // Headshot pip: crisp skull/head circle + 4 starburst ticks (matching kill_pip_headshot)
            float rad = 7.2f * dpiScale;
            glBegin(GL_TRIANGLE_FAN);
            glColor4f(icR, icG, icB, 0.95f);
            glVertex2f(0.0f, iconY);
            for (int s = 0; s <= 16; s++)
            {
                float a = (float)s * (2.0f * (float)M_PI / 16.0f);
                glVertex2f(cosf(a) * rad, iconY + sinf(a) * rad * 1.08f);
            }
            glEnd();

            // Crisp diagonal burst lines around head
            glLineWidth(1.5f * dpiScale);
            glBegin(GL_LINES);
            const float d0 = 0.70710678f;
            const float sDirs[4][2] = { { -d0, -d0 }, { d0, -d0 }, { d0, d0 }, { -d0, d0 } };
            for (int k = 0; k < 4; k++)
            {
                float rIn  = 9.5f * dpiScale;
                float rOut = 14.2f * dpiScale;
                glVertex2f(sDirs[k][0] * rIn,  iconY + sDirs[k][1] * rIn);
                glVertex2f(sDirs[k][0] * rOut, iconY + sDirs[k][1] * rOut);
            }
            glEnd();
        }
        else
        {
            // Normal kill pip: clean vertical diamond
            float dw = 6.5f * dpiScale;
            float dh = 9.5f * dpiScale;
            glBegin(GL_QUADS);
            glColor4f(icR, icG, icB, 0.92f);
            glVertex2f(0.0f, iconY - dh);
            glVertex2f( dw,  iconY);
            glVertex2f(0.0f, iconY + dh);
            glVertex2f(-dw,  iconY);
            glEnd();
        }

        glPopMatrix();
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    if (s_pglUseProgram) s_pglUseProgram((GLuint)prevProg);
    glPopAttrib();
}

void WorldHeadshot_Render2D(int screenW, int screenH)
{
    if (!GetHsBool("wm_hs_enable", true))
        return;

    int mode = GetHsInt("wm_hs_mode", 0);
    if (mode == 1)
    {
        RenderCs2KillCards2D(screenW, screenH);
        return;
    }

    if (!GetHsBool("wm_hs_hitmarker", true))
        return;

    double age = GetNowSec() - s_dImpactTime;
    float dur = s_bImpactKill ? 0.165f : 0.115f;
    if (age < 0.0 || age >= (double)dur)
        return;

    float t = (float)age / dur;
    float ease = 1.0f - (1.0f - t) * (1.0f - t);
    float alpha = (1.0f - t) * (1.0f - t * 0.45f);
    if (alpha <= 0.01f) return;

    float cx = (float)screenW * 0.5f;
    float cy = (float)screenH * 0.5f;
    float dpiScale = (screenH >= 1440) ? ((float)screenH / 1080.0f) : 1.0f;

    float innerR = (s_bImpactKill ? 5.5f : 4.5f) * dpiScale + ease * (s_bImpactKill ? 6.0f : 3.5f) * dpiScale;
    float tickL  = (s_bImpactKill ? 8.5f : 6.0f) * dpiScale;
    float halfW  = (s_bImpactKill ? 1.55f : 1.25f) * dpiScale;

    EnsureGLProcs();
    GLint prevProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
    if (s_pglUseProgram) s_pglUseProgram(0);
    if (s_pglActiveTexture) s_pglActiveTexture(GL_TEXTURE0);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)screenW, (double)screenH, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const float diag = 0.70710678f;
    const float dirs[4][2] = { { -diag, -diag }, { diag, -diag }, { diag, diag }, { -diag, diag } };

    // Crisp subtle dark shadow backing so ticks pop over bright sky / white walls
    glBegin(GL_QUADS);
    glColor4f(0.0f, 0.0f, 0.0f, alpha * 0.65f);
    for (int i = 0; i < 4; i++)
    {
        float dx = dirs[i][0], dy = dirs[i][1];
        float px = -dy * (halfW + 0.85f), py = dx * (halfW + 0.85f);
        float x0 = cx + dx * (innerR - 0.8f), y0 = cy + dy * (innerR - 0.8f);
        float x1 = cx + dx * (innerR + tickL + 0.8f), y1 = cy + dy * (innerR + tickL + 0.8f);
        glVertex2f(x0 - px, y0 - py);
        glVertex2f(x0 + px, y0 + py);
        glVertex2f(x1 + px, y1 + py);
        glVertex2f(x1 - px, y1 - py);
    }

    // Crisp foreground CS2 confirm ticks
    if (s_bImpactKill)
        glColor4f(1.0f, s_bImpactHelmet ? 0.82f : 0.28f, s_bImpactHelmet ? 0.24f : 0.20f, alpha);
    else
        glColor4f(1.0f, 0.96f, 0.76f, alpha * 0.92f);

    for (int i = 0; i < 4; i++)
    {
        float dx = dirs[i][0], dy = dirs[i][1];
        float px = -dy * halfW, py = dx * halfW;
        float x0 = cx + dx * innerR, y0 = cy + dy * innerR;
        float x1 = cx + dx * (innerR + tickL), y1 = cy + dy * (innerR + tickL);
        glVertex2f(x0 - px, y0 - py);
        glVertex2f(x0 + px, y0 + py);
        glVertex2f(x1 + px, y1 + py);
        glVertex2f(x1 - px, y1 - py);
    }

    // Extra subtle outer double-tick on lethal headshot kill
    if (s_bImpactKill)
    {
        float outerIn = innerR + tickL + 3.2f * dpiScale;
        float outerL  = 3.4f * dpiScale;
        float hw2 = halfW * 0.72f;
        glColor4f(1.0f, 1.0f, 1.0f, alpha * 0.85f);
        for (int i = 0; i < 4; i++)
        {
            float dx = dirs[i][0], dy = dirs[i][1];
            float px = -dy * hw2, py = dx * hw2;
            float x0 = cx + dx * outerIn, y0 = cy + dy * outerIn;
            float x1 = cx + dx * (outerIn + outerL), y1 = cy + dy * (outerIn + outerL);
            glVertex2f(x0 - px, y0 - py);
            glVertex2f(x0 + px, y0 + py);
            glVertex2f(x1 + px, y1 + py);
            glVertex2f(x1 - px, y1 - py);
        }
    }
    glEnd();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    if (s_pglUseProgram) s_pglUseProgram((GLuint)prevProg);
    glPopAttrib();
}
