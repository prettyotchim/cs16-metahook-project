#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "world_mod.h"
#include "world_weather_audio.h"

static const int kSampleRate = 22050;
static const int kNumBuffers = 3;
static const int kFramesPerBuf = 1024; // ~46ms per buffer (glitch-free, responsive)

struct AudioClip
{
    float* samples;
    int length;
};

struct ThunderVoice
{
    bool active;
    int delaySamples;
    float pos;
    float pitch;
    float gain;
    float pan;       // -1.0 (left) .. +1.0 (right)
    float rumbleEnv;
    float rumbleLp;
};

struct WeatherAudioControl
{
    int weatherMode;
    float intensity;
    float windStrength;
    float camExposure;
    bool soundEnable;
    float userVolume;
    bool indoorMuffle;
    float engineMasterVolume;
    bool isActiveInGame;
    bool windowFocused;
    float rainGainMult;
    float windGainMult;
};

static CRITICAL_SECTION s_AudioCS;
static bool s_bCSInit = false;
static HANDLE s_hThread = NULL;
static volatile LONG s_bStopThread = 0;
static bool s_bClipsLoaded = false;

static AudioClip s_ClipRain = { NULL, 0 };
static AudioClip s_ClipWind = { NULL, 0 };
static AudioClip s_ClipThunder = { NULL, 0 };

static WeatherAudioControl s_Control = { 0 };
static ThunderVoice s_ThunderVoices[4];

static float ClampF(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint32_t s_RngState = 0x51A7C319u;
static inline float FastRandSigned(void)
{
    s_RngState = s_RngState * 1664525u + 1013904223u;
    return ((float)(int32_t)(s_RngState >> 8) / 8388608.0f);
}

static void FreeClip(AudioClip* clip)
{
    if (clip && clip->samples)
    {
        free(clip->samples);
        clip->samples = NULL;
        clip->length = 0;
    }
}

// Bake a smooth crossfade at loop end so looping has zero clicks
static void MakeSeamlessLoop(AudioClip* clip, float fadeSec)
{
    if (!clip || !clip->samples || clip->length < 2048)
        return;

    int fadeLen = (int)(fadeSec * (float)kSampleRate);
    if (fadeLen > clip->length / 4)
        fadeLen = clip->length / 4;
    if (fadeLen < 64)
        return;

    int newLen = clip->length - fadeLen;
    for (int i = 0; i < fadeLen; i++)
    {
        float t = (float)i / (float)fadeLen;
        float wIn = sinf(t * 1.5707963f);
        float wOut = cosf(t * 1.5707963f);
        clip->samples[i] = clip->samples[i] * wIn + clip->samples[newLen + i] * wOut;
    }
    clip->length = newLen;
}

static bool LoadWavFileMono22k(const char* path, AudioClip* outClip, bool makeLoop)
{
    FILE* fp = fopen(path, "rb");
    if (!fp)
        return false;

    uint8_t hdr[12];
    if (fread(hdr, 1, 12, fp) != 12 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0)
    {
        fclose(fp);
        return false;
    }

    uint16_t audioFmt = 0;
    uint16_t numChannels = 0;
    uint32_t srcRate = 0;
    uint16_t bitsPerSample = 0;
    uint8_t* rawData = NULL;
    uint32_t rawBytes = 0;

    while (!feof(fp))
    {
        char chunkId[4];
        uint32_t chunkSize = 0;
        if (fread(chunkId, 1, 4, fp) != 4 || fread(&chunkSize, 4, 1, fp) != 1)
            break;

        if (memcmp(chunkId, "fmt ", 4) == 0 && chunkSize >= 16)
        {
            uint8_t fmt[16];
            if (fread(fmt, 1, 16, fp) != 16)
                break;
            audioFmt = (uint16_t)(fmt[0] | (fmt[1] << 8));
            numChannels = (uint16_t)(fmt[2] | (fmt[3] << 8));
            srcRate = (uint32_t)(fmt[4] | (fmt[5] << 8) | (fmt[6] << 16) | (fmt[7] << 24));
            bitsPerSample = (uint16_t)(fmt[14] | (fmt[15] << 8));
            if (chunkSize > 16)
                fseek(fp, (long)(chunkSize - 16), SEEK_CUR);
        }
        else if (memcmp(chunkId, "data", 4) == 0 && chunkSize > 0)
        {
            if (chunkSize > 32 * 1024 * 1024)
                chunkSize = 32 * 1024 * 1024;
            rawData = (uint8_t*)malloc(chunkSize);
            if (!rawData)
                break;
            rawBytes = (uint32_t)fread(rawData, 1, chunkSize, fp);
            break;
        }
        else
        {
            long skip = (long)chunkSize + (long)(chunkSize & 1u);
            fseek(fp, skip, SEEK_CUR);
        }
    }
    fclose(fp);

    if (!rawData || audioFmt != 1 || (numChannels != 1 && numChannels != 2) ||
        (bitsPerSample != 8 && bitsPerSample != 16) || srcRate < 4000 || srcRate > 96000)
    {
        if (rawData) free(rawData);
        return false;
    }

    int bytesPerFrame = (int)numChannels * ((int)bitsPerSample / 8);
    int srcFrames = (int)(rawBytes / (uint32_t)bytesPerFrame);
    if (srcFrames < 256)
    {
        free(rawData);
        return false;
    }

    float* monoSrc = (float*)malloc((size_t)srcFrames * sizeof(float));
    if (!monoSrc)
    {
        free(rawData);
        return false;
    }

    if (bitsPerSample == 8)
    {
        for (int i = 0; i < srcFrames; i++)
        {
            float sum = 0.0f;
            for (int ch = 0; ch < numChannels; ch++)
                sum += ((float)rawData[i * numChannels + ch] - 128.0f) / 128.0f;
            monoSrc[i] = sum / (float)numChannels;
        }
    }
    else
    {
        const int16_t* s16 = (const int16_t*)rawData;
        for (int i = 0; i < srcFrames; i++)
        {
            float sum = 0.0f;
            for (int ch = 0; ch < numChannels; ch++)
                sum += (float)s16[i * numChannels + ch] / 32768.0f;
            monoSrc[i] = sum / (float)numChannels;
        }
    }
    free(rawData);

    // Resample linearly to kSampleRate (22050 Hz)
    int dstFrames = (int)((double)srcFrames * (double)kSampleRate / (double)srcRate);
    if (dstFrames < 256)
    {
        free(monoSrc);
        return false;
    }

    float* dst = (float*)malloc((size_t)dstFrames * sizeof(float));
    if (!dst)
    {
        free(monoSrc);
        return false;
    }

    double step = (double)(srcFrames - 1) / (double)(dstFrames - 1);
    for (int i = 0; i < dstFrames; i++)
    {
        double pos = (double)i * step;
        int idx = (int)pos;
        float frac = (float)(pos - (double)idx);
        int idx2 = (idx + 1 < srcFrames) ? (idx + 1) : (srcFrames - 1);
        dst[i] = monoSrc[idx] + (monoSrc[idx2] - monoSrc[idx]) * frac;
    }
    free(monoSrc);

    // RMS loudness normalization so clips are full, rich, and consistent even with sharp transients
    double sumSq = 0.0;
    for (int i = 0; i < dstFrames; i++)
        sumSq += (double)dst[i] * (double)dst[i];
    float rms = (float)sqrt(sumSq / (double)dstFrames);
    if (rms > 0.002f)
    {
        float norm = 0.28f / rms;
        if (norm > 6.0f) norm = 6.0f;
        for (int i = 0; i < dstFrames; i++)
            dst[i] = tanhf(dst[i] * norm);
    }

    outClip->samples = dst;
    outClip->length = dstFrames;
    if (makeLoop)
        MakeSeamlessLoop(outClip, 0.45f);
    return true;
}

static bool TryLoadAmbienceWav(const char* relName, AudioClip* outClip, bool makeLoop)
{
    char path[MAX_PATH];
    const char* prefixes[] = {
        "cstrike\\sound\\ambience\\",
        "sound\\ambience\\",
        "valve\\sound\\ambience\\",
        "..\\cstrike\\sound\\ambience\\"
    };
    for (int i = 0; i < 4; i++)
    {
        snprintf(path, sizeof(path), "%s%s", prefixes[i], relName);
        if (LoadWavFileMono22k(path, outClip, makeLoop))
            return true;
    }
    return false;
}

static void SynthesizeFallbackRain(AudioClip* outClip)
{
    int len = kSampleRate * 6;
    float* buf = (float*)calloc((size_t)len, sizeof(float));
    if (!buf) return;
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
    for (int i = 0; i < len; i++)
    {
        float white = FastRandSigned();
        b0 = 0.997f * b0 + white * 0.029f;
        b1 = 0.985f * b1 + white * 0.052f;
        b2 = 0.950f * b2 + white * 0.110f;
        float pink = (b0 + b1 + b2 + white * 0.16f) * 0.45f;
        buf[i] = ClampF(pink, -0.75f, 0.75f);
    }
    outClip->samples = buf;
    outClip->length = len;
    MakeSeamlessLoop(outClip, 0.5f);
}

static void SynthesizeFallbackWind(AudioClip* outClip)
{
    int len = kSampleRate * 8;
    float* buf = (float*)calloc((size_t)len, sizeof(float));
    if (!buf) return;
    float lp1 = 0.0f, lp2 = 0.0f;
    for (int i = 0; i < len; i++)
    {
        float t = (float)i / (float)kSampleRate;
        float cutoff = 0.03f + 0.045f * (0.5f + 0.5f * sinf(t * 0.7854f));
        float white = FastRandSigned();
        lp1 += (white - lp1) * cutoff;
        lp2 += (lp1 - lp2) * (cutoff * 1.4f);
        buf[i] = ClampF(lp2 * 2.4f, -0.70f, 0.70f);
    }
    outClip->samples = buf;
    outClip->length = len;
    MakeSeamlessLoop(outClip, 0.6f);
}

static void SynthesizeFallbackThunder(AudioClip* outClip)
{
    int len = kSampleRate * 4;
    float* buf = (float*)calloc((size_t)len, sizeof(float));
    if (!buf) return;
    float lp1 = 0.0f, lp2 = 0.0f;
    for (int i = 0; i < len; i++)
    {
        float t = (float)i / (float)kSampleRate;
        float env = expf(-t * 1.15f) * (1.0f - expf(-t * 35.0f));
        float crack = expf(-t * 7.5f) * 0.6f;
        float white = FastRandSigned();
        lp1 += (white - lp1) * (0.04f + crack * 0.25f);
        lp2 += (lp1 - lp2) * 0.06f;
        buf[i] = ClampF((lp2 * 3.0f + lp1 * crack) * env, -0.85f, 0.85f);
    }
    outClip->samples = buf;
    outClip->length = len;
}

static void EnsureClipsLoaded(void)
{
    if (s_bClipsLoaded)
        return;
    s_bClipsLoaded = true;

    if (!TryLoadAmbienceWav("rain.wav", &s_ClipRain, true))
        SynthesizeFallbackRain(&s_ClipRain);

    if (!TryLoadAmbienceWav("wind.wav", &s_ClipWind, true))
    {
        if (!TryLoadAmbienceWav("wind2.wav", &s_ClipWind, true))
            SynthesizeFallbackWind(&s_ClipWind);
    }

    if (!TryLoadAmbienceWav("thunder_clap.wav", &s_ClipThunder, false))
        SynthesizeFallbackThunder(&s_ClipThunder);
}

static DWORD WINAPI WeatherAudioThreadProc(LPVOID lpParam)
{
    (void)lpParam;
    EnsureClipsLoaded();

    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = kSampleRate;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HWAVEOUT hWaveOut = NULL;
    if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
    {
        return 0;
    }

    WAVEHDR headers[kNumBuffers];
    int16_t* pcmBufs[kNumBuffers];
    memset(headers, 0, sizeof(headers));
    for (int i = 0; i < kNumBuffers; i++)
    {
        pcmBufs[i] = (int16_t*)calloc((size_t)(kFramesPerBuf * 2), sizeof(int16_t));
        headers[i].lpData = (LPSTR)pcmBufs[i];
        headers[i].dwBufferLength = (DWORD)(kFramesPerBuf * 2 * sizeof(int16_t));
        waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        headers[i].dwFlags |= WHDR_DONE;
    }

    int rainPos = 0;
    int windPos = 0;
    double lfoTime = 0.0;

    // Smoothed DSP state
    float smRainGain = 0.0f;
    float smWindGain = 0.0f;
    float smMasterGain = 0.0f;
    float smLpAlpha = 0.95f;
    float lpStateL = 0.0f;
    float lpStateR = 0.0f;

    while (!InterlockedCompareExchange(&s_bStopThread, 0, 0))
    {
        bool submittedAny = false;

        WeatherAudioControl ctrl;
        EnterCriticalSection(&s_AudioCS);
        ctrl = s_Control;
        LeaveCriticalSection(&s_AudioCS);

        bool shouldPlay = (ctrl.weatherMode > WEATHER_OFF) && ctrl.soundEnable &&
                          ctrl.isActiveInGame && ctrl.windowFocused &&
                          ctrl.userVolume > 0.001f && ctrl.engineMasterVolume > 0.001f;

        float targetRain = 0.0f;
        float targetWind = 0.0f;
        if (shouldPlay)
        {
            float intens = ClampF(ctrl.intensity, 0.1f, 2.0f);
            float wind = ClampF(ctrl.windStrength, 0.0f, 2.0f);
            switch (ctrl.weatherMode)
            {
            case WEATHER_LIGHT_RAIN:
                targetRain = 0.62f * (0.65f + 0.35f * intens);
                targetWind = 0.18f * (0.40f + 0.60f * wind);
                break;
            case WEATHER_HEAVY_STORM:
                targetRain = 1.05f * (0.65f + 0.35f * intens);
                targetWind = 0.52f * (0.45f + 0.55f * wind);
                break;
            case WEATHER_SNOWFALL:
                targetRain = 0.0f;
                targetWind = 0.38f * (0.45f + 0.55f * wind);
                break;
            case WEATHER_BLIZZARD:
                targetRain = 0.0f;
                targetWind = 0.88f * (0.50f + 0.50f * wind);
                break;
            default:
                break;
            }
            targetRain *= ClampF(ctrl.rainGainMult, 0.0f, 1.5f);
            targetWind *= ClampF(ctrl.windGainMult, 0.0f, 1.5f);
        }

        float indoorFactor = ctrl.indoorMuffle ? ClampF(1.0f - ctrl.camExposure, 0.0f, 1.0f) : 0.0f;
        float indoorGainScale = 1.0f - indoorFactor * 0.62f; // 38% volume indoors with deep warm low-pass
        float targetLpAlpha = 0.96f - indoorFactor * 0.84f;  // 0.96 crisp outdoors -> 0.12 muffled indoors
        float engScale = (ctrl.engineMasterVolume > 0.001f) ? (0.25f + 0.75f * sqrtf(ClampF(ctrl.engineMasterVolume, 0.0f, 1.5f))) : 0.0f;
        float normVol = ClampF(ctrl.userVolume, 0.0f, 1.0f);
        // Perceptual exponential curve: soft low range (1%-15%), balanced gameplay mid (25%-45%), strong full storm (100%)
        float volCurve = powf(normVol, 1.65f);
        float targetMaster = shouldPlay ? ClampF(volCurve * 1.15f * engScale, 0.0f, 1.50f) : 0.0f;

        for (int b = 0; b < kNumBuffers; b++)
        {
            if (!(headers[b].dwFlags & WHDR_DONE))
                continue;

            int16_t* out = pcmBufs[b];
            bool anyThunder = false;
            EnterCriticalSection(&s_AudioCS);
            for (int v = 0; v < 4; v++)
            {
                if (s_ThunderVoices[v].active)
                {
                    anyThunder = true;
                    break;
                }
            }
            LeaveCriticalSection(&s_AudioCS);

            // Fast zero-fill when completely silent
            if (targetMaster < 0.0005f && smMasterGain < 0.0005f && !anyThunder)
            {
                memset(out, 0, (size_t)(kFramesPerBuf * 2) * sizeof(int16_t));
                waveOutWrite(hWaveOut, &headers[b], sizeof(WAVEHDR));
                submittedAny = true;
                continue;
            }

            int rainLen = s_ClipRain.length;
            int windLen = s_ClipWind.length;
            int rainOffR = (rainLen > 100) ? (rainLen / 3) : 0;
            int windOffR = (windLen > 100) ? (windLen / 2) : 0;

            for (int i = 0; i < kFramesPerBuf; i++)
            {
                // Smooth parameter ramps (zero zipper noise / clicks)
                smRainGain += (targetRain * indoorGainScale - smRainGain) * 0.0018f;
                smWindGain += (targetWind * indoorGainScale - smWindGain) * 0.0018f;
                smMasterGain += (targetMaster - smMasterGain) * 0.0025f;
                smLpAlpha += (targetLpAlpha - smLpAlpha) * 0.0015f;

                lfoTime += 1.0 / (double)kSampleRate;
                float gustL = 0.72f + 0.28f * sinf((float)lfoTime * 0.43f) * cosf((float)lfoTime * 0.19f);
                float gustR = 0.72f + 0.28f * sinf((float)lfoTime * 0.43f + 0.85f) * cosf((float)lfoTime * 0.21f);

                float sigL = 0.0f;
                float sigR = 0.0f;

                if (rainLen > 0 && smRainGain > 0.0002f)
                {
                    int idxR = rainPos + rainOffR;
                    if (idxR >= rainLen) idxR -= rainLen;
                    sigL += s_ClipRain.samples[rainPos] * smRainGain;
                    sigR += s_ClipRain.samples[idxR] * smRainGain;
                    rainPos++;
                    if (rainPos >= rainLen) rainPos = 0;
                }

                if (windLen > 0 && smWindGain > 0.0002f)
                {
                    int idxR = windPos + windOffR;
                    if (idxR >= windLen) idxR -= windLen;
                    sigL += s_ClipWind.samples[windPos] * smWindGain * gustL;
                    sigR += s_ClipWind.samples[idxR] * smWindGain * gustR;
                    windPos++;
                    if (windPos >= windLen) windPos = 0;
                }

                // 1-pole low-pass indoor muffling filter on rain & wind
                lpStateL += (sigL - lpStateL) * smLpAlpha;
                lpStateR += (sigR - lpStateR) * smLpAlpha;
                float mixL = lpStateL;
                float mixR = lpStateR;

                // Mix active thunder voices (slightly less muffled than rain for deep building rumble)
                if (anyThunder && s_ClipThunder.length > 0)
                {
                    float thIndoor = 1.0f - indoorFactor * 0.34f;
                    for (int v = 0; v < 4; v++)
                    {
                        ThunderVoice* tv = &s_ThunderVoices[v];
                        if (!tv->active)
                            continue;
                        if (tv->delaySamples > 0)
                        {
                            tv->delaySamples--;
                            continue;
                        }
                        int idx = (int)tv->pos;
                        if (idx >= s_ClipThunder.length - 1)
                        {
                            tv->active = false;
                            continue;
                        }
                        float frac = tv->pos - (float)idx;
                        float s = s_ClipThunder.samples[idx] + (s_ClipThunder.samples[idx + 1] - s_ClipThunder.samples[idx]) * frac;
                        tv->pos += tv->pitch;

                        // Deep sub-bass rumble layer
                        tv->rumbleEnv *= 0.99993f;
                        float subNoise = FastRandSigned() * tv->rumbleEnv;
                        tv->rumbleLp += (subNoise - tv->rumbleLp) * 0.018f;
                        float thSample = (s * 1.15f + tv->rumbleLp * 3.1f) * tv->gain * thIndoor;

                        float panL = ClampF(0.75f - tv->pan * 0.35f, 0.25f, 1.0f);
                        float panR = ClampF(0.75f + tv->pan * 0.35f, 0.25f, 1.0f);
                        mixL += thSample * panL;
                        mixR += thSample * panR;
                    }
                }

                mixL = tanhf(mixL * smMasterGain);
                mixR = tanhf(mixR * smMasterGain);

                out[i * 2 + 0] = (int16_t)(mixL * 32000.0f);
                out[i * 2 + 1] = (int16_t)(mixR * 32000.0f);
            }

            waveOutWrite(hWaveOut, &headers[b], sizeof(WAVEHDR));
            submittedAny = true;
        }

        if (!submittedAny)
            Sleep(12);
    }

    waveOutReset(hWaveOut);
    for (int i = 0; i < kNumBuffers; i++)
    {
        waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        free(pcmBufs[i]);
    }
    waveOutClose(hWaveOut);
    return 0;
}

void WorldWeatherAudio_Init(void)
{
    if (!s_bCSInit)
    {
        InitializeCriticalSection(&s_AudioCS);
        s_bCSInit = true;
    }
    memset(&s_Control, 0, sizeof(s_Control));
    memset(s_ThunderVoices, 0, sizeof(s_ThunderVoices));
}

void WorldWeatherAudio_Shutdown(void)
{
    if (s_hThread)
    {
        InterlockedExchange(&s_bStopThread, 1);
        WaitForSingleObject(s_hThread, 1500);
        CloseHandle(s_hThread);
        s_hThread = NULL;
    }
    InterlockedExchange(&s_bStopThread, 0);

    FreeClip(&s_ClipRain);
    FreeClip(&s_ClipWind);
    FreeClip(&s_ClipThunder);
    s_bClipsLoaded = false;

    if (s_bCSInit)
    {
        DeleteCriticalSection(&s_AudioCS);
        s_bCSInit = false;
    }
}

void WorldWeatherAudio_Update(
    int weatherMode,
    float intensity,
    float windStrength,
    float camExposure,
    bool soundEnable,
    float userVolume,
    bool indoorMuffle,
    float engineMasterVolume,
    bool isActiveInGame,
    float rainGainMult,
    float windGainMult)
{
    if (!s_bCSInit)
        WorldWeatherAudio_Init();

    bool wantThread = (weatherMode > WEATHER_OFF) && soundEnable && isActiveInGame && (userVolume > 0.001f);
    if (wantThread && !s_hThread)
    {
        InterlockedExchange(&s_bStopThread, 0);
        s_hThread = CreateThread(NULL, 0, WeatherAudioThreadProc, NULL, 0, NULL);
    }

    if (!s_hThread)
        return;

    DWORD fgPid = 0;
    HWND fgWnd = GetForegroundWindow();
    if (fgWnd)
        GetWindowThreadProcessId(fgWnd, &fgPid);
    bool focused = (fgPid == GetCurrentProcessId());

    EnterCriticalSection(&s_AudioCS);
    s_Control.weatherMode = weatherMode;
    s_Control.intensity = intensity;
    s_Control.windStrength = windStrength;
    s_Control.camExposure = camExposure;
    s_Control.soundEnable = soundEnable;
    s_Control.userVolume = userVolume;
    s_Control.indoorMuffle = indoorMuffle;
    s_Control.engineMasterVolume = engineMasterVolume;
    s_Control.isActiveInGame = isActiveInGame;
    s_Control.windowFocused = focused;
    s_Control.rainGainMult = rainGainMult;
    s_Control.windGainMult = windGainMult;
    LeaveCriticalSection(&s_AudioCS);
}

void WorldWeatherAudio_TriggerThunder(float delaySec, float pan, float strength)
{
    if (!s_bCSInit || !s_hThread)
        return;

    EnterCriticalSection(&s_AudioCS);
    int slot = -1;
    for (int i = 0; i < 4; i++)
    {
        if (!s_ThunderVoices[i].active)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0) slot = 0;

    ThunderVoice* tv = &s_ThunderVoices[slot];
    tv->active = true;
    tv->delaySamples = (int)(ClampF(delaySec, 0.15f, 3.0f) * (float)kSampleRate);
    tv->pos = 0.0f;
    tv->pitch = 0.84f + ((float)(rand() % 100) / 100.0f) * 0.26f;
    tv->gain = ClampF(strength, 0.35f, 1.15f);
    tv->pan = ClampF(pan, -1.0f, 1.0f);
    tv->rumbleEnv = 0.70f;
    tv->rumbleLp = 0.0f;
    LeaveCriticalSection(&s_AudioCS);
}
