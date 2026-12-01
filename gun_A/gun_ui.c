
#include <stdint.h>
#include <string.h>

#include "st7735.h"
#include "gun_ui.h"

void GunUI_Init(void)
{
    LcdInit();

    fillScreen(ST7735_BLACK);

    drawString(
        "LASER GUN",
        12, 18,
        ST7735_WHITE,
        ST7735_BLACK,
        1
    );

    drawString(
        "AMMO",
        46, 43,
        ST7735_YELLOW,
        ST7735_BLACK,
        1
    );
}

void GunUI_ShowAmmo(uint8_t remaining)
{
    char digits[3];

    digits[0] = (char)(
        '0' + ((remaining / 10U) % 10U)
    );

    digits[1] = (char)(
        '0' + (remaining % 10U)
    );

    digits[2] = '\0';

    /* Clear previous ammunition number */
    fillRect(
        26, 65,
        80, 42,
        ST7735_BLACK
    );

    /* Display current ammunition */
    drawString(
        digits,
        39, 68,
        ST7735_WHITE,
        ST7735_BLACK,
        4
    );

    /* Clear status area */
    fillRect(
        0, 121,
        128, 20,
        ST7735_BLACK
    );

    if (remaining == 0U) {

        drawString(
            "EMPTY",
            49, 124,
            ST7735_RED,
            ST7735_BLACK,
            1
        );

    } else {

        drawString(
            "READY",
            49, 124,
            ST7735_GREEN,
            ST7735_BLACK,
            1
        );
    }
}


void GunUI_ShowNetwork(const char *status)
{
    static char previous[24];
    if (strcmp(previous, status) == 0) return;
    strncpy(previous, status, sizeof(previous) - 1);
    previous[sizeof(previous) - 1] = 0;
    fillRect(0, 145, 128, 12, ST7735_BLACK);
    drawString(previous, 3, 146, ST7735_YELLOW, ST7735_BLACK, 1);
}
