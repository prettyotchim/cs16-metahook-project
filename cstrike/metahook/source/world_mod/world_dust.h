#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void WorldDust_Init(void);
void WorldDust_VidInit(void);
void WorldDust_Frame(void);
void WorldDust_Apply(bool bWinter);
bool WorldDust_IsWinter(void);

#ifdef __cplusplus
}
#endif
