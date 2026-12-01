
#include <stdbool.h>
#include <stdint.h>
#include "driverlib/sysctl.h"
#include "driverlib/systick.h"
#include "driverlib/interrupt.h"
#include "gun_app.h"

static volatile uint32_t s_ms = 0;

static void TickISR(void)
{
    ++s_ms;
}

uint32_t Board_Millis(void)
{
    return s_ms;
}

/* Required by the Julian Fell ST7735 driver. */
void delay_ms(uint32_t ms)
{
    while (ms--) {
        SysCtlDelay(SysCtlClockGet() / (3U * 1000U));
    }
}

int main(void)
{
    /* EK-TM4C123GXL uses a 16 MHz external crystal. PLL -> 50 MHz. */
    SysCtlClockSet(SYSCTL_SYSDIV_4 | SYSCTL_USE_PLL |
                   SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);

    SysTickPeriodSet(SysCtlClockGet() / 1000U);
    SysTickIntRegister(TickISR);
    SysTickIntEnable();
    SysTickEnable();
    IntMasterEnable();

    GunApp_Init();

    while (1) {
        GunApp_Update(Board_Millis());
        SysCtlDelay(SysCtlClockGet() / (3U * 1000U));
    }
}
