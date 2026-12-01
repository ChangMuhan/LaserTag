
#ifndef GUN_UI_H
#define GUN_UI_H

#include <stdint.h>

void GunUI_Init(void);
void GunUI_ShowAmmo(uint8_t remaining);

void GunUI_ShowNetwork(const char *status);

#endif
