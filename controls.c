#include "controls.h"
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

typedef struct {
    bool raw_pressed;
    bool stable_pressed;
    uint32_t changed_at;
} ButtonState;

static ButtonState pd1, sw1;

static void init_button(ButtonState *state, uint32_t peripheral, uint32_t port,
                        uint8_t pin)
{
    SysCtlPeripheralEnable(peripheral);
    while (!SysCtlPeripheralReady(peripheral)) {}
    GPIOPinTypeGPIOInput(port, pin);
    GPIOPadConfigSet(port, pin, GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);
    state->stable_pressed = state->raw_pressed = GPIOPinRead(port, pin) == 0;
    state->changed_at = 0;
}

static bool poll_button(ButtonState *state, bool pressed, uint32_t now)
{
    if (pressed != state->raw_pressed) {
        state->raw_pressed = pressed;
        state->changed_at = now;
    }
    if (now - state->changed_at < 25u || state->stable_pressed == state->raw_pressed)
        return false;

    state->stable_pressed = state->raw_pressed;
    return state->stable_pressed;
}

void Controls_Init(void)
{
    init_button(&pd1, SYSCTL_PERIPH_GPIOD, GPIO_PORTD_BASE, GPIO_PIN_1);
    init_button(&sw1, SYSCTL_PERIPH_GPIOF, GPIO_PORTF_BASE, GPIO_PIN_4);
}

Controls_ResetSource Controls_Poll(uint32_t now)
{
    bool pd1_pressed = poll_button(&pd1, GPIOPinRead(GPIO_PORTD_BASE, GPIO_PIN_1) == 0, now);
    bool sw1_pressed = poll_button(&sw1, GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_4) == 0, now);
    if (pd1_pressed)
        return CONTROLS_PD1;
    if (sw1_pressed)
        return CONTROLS_SW1;
    return CONTROLS_NONE;
}
