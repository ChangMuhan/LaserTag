
#ifndef GUN_VIBRATION_H
#define GUN_VIBRATION_H

#include <stdint.h>

void Vibration_Init(void);
void Vibration_Pulse(uint32_t now_ms);
void Vibration_Update(uint32_t now_ms);
void Vibration_Stop(void);

#endif

