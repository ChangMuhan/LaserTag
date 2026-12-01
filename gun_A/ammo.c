
#include "ammo.h"

static uint8_t s_ammo = INITIAL_AMMO;

void Ammo_Init(void)
{
    s_ammo = INITIAL_AMMO;
}

void Ammo_Reload(void)
{
    s_ammo = INITIAL_AMMO;
}

bool Ammo_Fire(void)
{
    if (s_ammo == 0U) {
        return false;
    }

    --s_ammo;
    return true;
}

uint8_t Ammo_Remaining(void)
{
    return s_ammo;
}

void Ammo_Set(uint8_t amount) { s_ammo = amount; }
