
#ifndef GUN_AMMO_H
#define GUN_AMMO_H

#include <stdbool.h>
#include <stdint.h>

#define INITIAL_AMMO 10U

void Ammo_Set(uint8_t amount);
void Ammo_Init(void);
void Ammo_Reload(void);
bool Ammo_Fire(void);
uint8_t Ammo_Remaining(void);

#endif
