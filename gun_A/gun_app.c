
#include <stdbool.h>
#include <stdint.h>

#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/uart.h"

#include "ammo.h"
#include "gun_app.h"
#include "gun_ui.h"
#include "vibration.h"
#include "wifi/gun_net.h"
extern uint32_t Board_Millis(void);

/*
 * Trigger: PD0, external 10k pulldown.
 *          Pressed = HIGH.
 *
 * Reload : PD1, internal pull-up.
 *          Pressed = LOW.
 *
 * Motor  : PD2, external logic-level MOSFET.
 */

#define INPUT_BASE       GPIO_PORTD_BASE
#define TRIGGER_PIN      GPIO_PIN_0
#define RELOAD_PIN       GPIO_PIN_1

#define DEBOUNCE_MS      25U

/* DFPlayer volume: 0..30 */
#define DFPLAYER_VOLUME  25U

typedef struct {
    bool stable;
    bool raw;
    uint32_t raw_changed_ms;
} Debouncer;

static Debouncer s_trigger = {false, false, 0U};
static Debouncer s_reload = {false, false, 0U};

/* Read trigger state: pressed = HIGH */
static bool TriggerRaw(void)
{
    return (GPIOPinRead(INPUT_BASE, TRIGGER_PIN)
            & TRIGGER_PIN) != 0U;
}

/* Read reload state: pressed = LOW */
static bool ReloadRaw(void)
{
    return (GPIOPinRead(INPUT_BASE, RELOAD_PIN)
            & RELOAD_PIN) == 0U;
}

/*
 * Debounce button input.
 * Returns true only on a stable transition
 * from released to pressed.
 */
static bool Debouncer_Pressed(
    Debouncer *b,
    bool raw,
    uint32_t now_ms)
{
    if (raw != b->raw) {
        b->raw = raw;
        b->raw_changed_ms = now_ms;
    }

    if ((uint32_t)(now_ms - b->raw_changed_ms)
            >= DEBOUNCE_MS &&
        b->stable != b->raw) {

        b->stable = b->raw;
        return b->stable;
    }

    return false;
}

/*
 * DFPlayer Mini UART command format:
 *
 * 7E FF 06 CMD 00 HIGH LOW CS_H CS_L EF
 */
static void DFPlayer_Command(
    uint8_t cmd,
    uint16_t argument)
{
    uint8_t frame[10];
    uint16_t sum;
    unsigned int i;

    frame[0] = 0x7EU;
    frame[1] = 0xFFU;
    frame[2] = 0x06U;
    frame[3] = cmd;
    frame[4] = 0x00U;

    frame[5] = (uint8_t)(argument >> 8);
    frame[6] = (uint8_t)argument;

    sum = (uint16_t)(
        0U - (uint16_t)(
            frame[1] +
            frame[2] +
            frame[3] +
            frame[4] +
            frame[5] +
            frame[6]
        )
    );

    frame[7] = (uint8_t)(sum >> 8);
    frame[8] = (uint8_t)sum;
    frame[9] = 0xEFU;

    for (i = 0U; i < 10U; ++i) {
        UARTCharPut(UART5_BASE, frame[i]);
    }
}

/* Initialize UART5 for DFPlayer */
static void DFPlayer_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART5);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE)) {
    }

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_UART5)) {
    }

    /* PE5 = UART5 TX */
    GPIOPinConfigure(GPIO_PE5_U5TX);

    GPIOPinTypeUART(
        GPIO_PORTE_BASE,
        GPIO_PIN_5
    );

    UARTConfigSetExpClk(
        UART5_BASE,
        SysCtlClockGet(),
        9600U,
        UART_CONFIG_WLEN_8 |
        UART_CONFIG_STOP_ONE |
        UART_CONFIG_PAR_NONE
    );

    UARTEnable(UART5_BASE);

    /* Allow DFPlayer to initialize its SD card. */
    SysCtlDelay(SysCtlClockGet() / 3U);

    /* Set volume */
    DFPlayer_Command(0x06U, DFPLAYER_VOLUME);

    SysCtlDelay(SysCtlClockGet() / 3U / 10U);
}

/* Initialize laser gun */
void GunApp_Init(void)
{
    uint32_t now;

    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD)) {
    }

    /* PD0 trigger, PD1 reload */
    GPIOPinTypeGPIOInput(
        INPUT_BASE,
        TRIGGER_PIN | RELOAD_PIN
    );

    /* Internal pull-up for reload button */
    GPIOPadConfigSet(
        INPUT_BASE,
        RELOAD_PIN,
        GPIO_STRENGTH_2MA,
        GPIO_PIN_TYPE_STD_WPU
    );

    Vibration_Init();
    Ammo_Init();

    GunUI_Init();
    GunUI_ShowAmmo(Ammo_Remaining());

    DFPlayer_Init();

    now = Board_Millis();
    GunNet_Init(now);

    /* Initialize button states */
    s_trigger.stable = s_trigger.raw = TriggerRaw();
    s_reload.stable = s_reload.raw = ReloadRaw();

    s_trigger.raw_changed_ms = now;
    s_reload.raw_changed_ms = now;
}

/* Main application update */
void GunApp_Update(uint32_t now_ms)
{
    bool reload_pressed;
    bool trigger_pressed;

    GunNet_Poll(now_ms);
    if (GunNet_TakeReset()) {
        Ammo_Set(GunNet_ResetAmmo());
        GunUI_ShowAmmo(Ammo_Remaining());
    }
    GunUI_ShowNetwork(GunNet_Status());

    /* Stop motor if pulse duration elapsed */
    Vibration_Update(now_ms);

    /* Read debounced buttons */
    reload_pressed = Debouncer_Pressed(
        &s_reload,
        ReloadRaw(),
        now_ms
    );

    trigger_pressed = Debouncer_Pressed(
        &s_trigger,
        TriggerRaw(),
        now_ms
    );

    /* Reload ammunition */
    if (reload_pressed && GunNet_CanReload()) {
        /* Network rounds reload only on a new target-issued RESET. */
    }

    if (trigger_pressed && !reload_pressed && Ammo_Remaining() > 0U) {
        (void)GunNet_RequestShot(now_ms);
    }

    /* Apply local feedback once for the accepted trigger. */
    if (GunNet_TakeFire() && Ammo_Fire()) {

        /* Start vibration */
        Vibration_Pulse(now_ms);

        /* Play /mp3/0001.mp3 */
        DFPlayer_Command(0x12U, 1U);

        /* Refresh LCD */
        GunUI_ShowAmmo(Ammo_Remaining());
    }
}
