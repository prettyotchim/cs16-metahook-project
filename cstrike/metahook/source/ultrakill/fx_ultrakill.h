#ifndef FX_ULTRAKILL_H
#define FX_ULTRAKILL_H

#include <stdint.h>

void UK_FxInit(void);
void UK_FxReset(void);
void UK_FxShutdown(void);
void UK_FxSpawn(uint8_t fx_type, const float p1[3], const float p2[3], uint8_t r, uint8_t g, uint8_t b);
void UK_FxDrawTransparentTriangles(void);

#endif /* FX_ULTRAKILL_H */
