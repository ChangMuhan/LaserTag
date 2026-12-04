#include "controls.h"
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

static bool raw_pressed;
static bool stable_pressed;
static uint32_t changed_at;

static bool read_reset_button(void)
{
    return (GPIOPinRead(GPIO_PORTD_BASE, GPIO_PIN_1) & GPIO_PIN_1) == 0;
}

void Controls_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD)) {}
    GPIOPinTypeGPIOInput(GPIO_PORTD_BASE, GPIO_PIN_1);
    GPIOPadConfigSet(GPIO_PORTD_BASE, GPIO_PIN_1, GPIO_STRENGTH_2MA,
                     GPIO_PIN_TYPE_STD_WPU);
    stable_pressed = raw_pressed = read_reset_button();
    changed_at = 0;
}

bool Controls_Poll(uint32_t now)
{
    bool pressed = read_reset_button();
    if (pressed != raw_pressed) {
        raw_pressed = pressed;
        changed_at = now;
    }
    if (now - changed_at < 25u || stable_pressed == raw_pressed)
        return false;

    stable_pressed = raw_pressed;
    return stable_pressed;
}
