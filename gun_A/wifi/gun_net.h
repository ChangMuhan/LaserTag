#ifndef GUN_NET_H
#define GUN_NET_H
#include <stdint.h>
#include <stdbool.h>
uint8_t GunNet_ResetAmmo(void);
void GunNet_Init(uint32_t now);
void GunNet_Poll(uint32_t now);
bool GunNet_RequestShot(uint32_t now);
bool GunNet_TakeFire(void); /* one-shot permission, never replayed */
bool GunNet_TakeReset(void);
bool GunNet_CanReload(void);
const char *GunNet_Status(void);
#endif
