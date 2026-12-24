#pragma once

#include <stdbool.h>

void WorldWeatherAudio_Init(void);
void WorldWeatherAudio_Shutdown(void);

// Called from main/render thread each frame while game is running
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
    float rainGainMult = 1.0f,
    float windGainMult = 1.0f);

// Queue a thunder rumble after a lightning bolt flash (delaySec = acoustic travel delay, pan = -1..+1)
void WorldWeatherAudio_TriggerThunder(float delaySec, float pan, float strength);
