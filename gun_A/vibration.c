
#include <stdbool.h>
#include <stdint.h>

#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"
#include "driverlib/sysctl.h"

#include "vibration.h"

#define MOTOR_GPIO_BASE GPIO_PORTD_BASE
#define MOTOR_PIN       GPIO_PIN_2
#define PULSE_MS        150U

static bool s_running = false;
static uint32_t s_started_ms = 0;

void Vibration_Stop(void)
{
    GPIOPinWrite(
        MOTOR_GPIO_BASE,
        MOTOR_PIN,
        0
    );

    s_running = false;
}

void Vibration_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD)) {
    }

    GPIOPinTypeGPIOOutput(
        MOTOR_GPIO_BASE,
        MOTOR_PIN
    );

    Vibration_Stop();
}

void Vibration_Pulse(uint32_t now_ms)
{
    s_started_ms = now_ms;
    s_running = true;

    GPIOPinWrite(
        MOTOR_GPIO_BASE,
        MOTOR_PIN,
        MOTOR_PIN
    );
}

void Vibration_Update(uint32_t now_ms)
{
    if (s_running &&
        (uint32_t)(now_ms - s_started_ms) >= PULSE_MS) {

        Vibration_Stop();
    }
}

