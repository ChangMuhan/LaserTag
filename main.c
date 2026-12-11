#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "photoresistor.h"
#include "st7735.h"
#include "uart.h"
#include "dfplayer.h"
#include "target_net.h"
#include "wifi_link.h"
#include "driverlib/systick.h"
#include "driverlib/interrupt.h"
#include <stdio.h>
#include <string.h>


#define BADGE_X 34
#define BADGE_Y 70
#define BADGE_SIZE 61
#define LCD_STARTUP_WAIT_MS 6000u
#define RESET_BUTTON_DEBOUNCE_MS 30u
#define OPTICAL_EVENT_CAPACITY 16u

/* Compose the wolf and arcs before writing the badge's display window. */
static void DrawHitBadge(uint32_t stage)
{
    static uint16_t pixels[BADGE_SIZE * BADGE_SIZE];
    static const uint16_t colors[] = {
        0x0000, 0x73AE, 0x2108, 0x8410, 0xBDF7, 0xD39F, 0x39E7
    };
    int x, y, dx, dy, radius, side, shade;

    /* Arc directions, clockwise from the top, in fixed-point units. */
    static const int directions[6][6][2] = {
        {{0,-100}},
        {{100,0},{-100,0}},
        {{0,-100},{87,50},{-87,50}},
        {{0,-100},{100,0},{0,100},{-100,0}},
        {{0,-100},{95,-31},{59,81},{-59,81},{-95,-31}},
        {{0,-100},{87,-50},{87,50},{0,100},{-87,50},{-87,-50}}
    };
    int arc, dot;

    for (y = -30; y <= 30; ++y) {
        for (x = -30; x <= 30; ++x) {
            radius = x*x + y*y;
            int index = (y + 30) * BADGE_SIZE + x + 30;
            pixels[index] = ST7735_BLACK;
            if (radius >= 676 && radius <= 900) {
                for (arc = 0; arc < (int)stage; ++arc) {
                    dot = x*directions[stage-1][arc][0] +
                          y*directions[stage-1][arc][1];
                    if (dot > 0 && dot*dot >= radius*9200) {
                        pixels[index] = 0xB35F;
                        break;
                    }
                }
            }
        }
    }

    for (y = 0; y < 48; ++y) {
        for (x = 0; x < 48; ++x) {
            shade = 0;
            dx = x - 24;
            dy = y - 24;
            radius = dx * dx + dy * dy;
            side = dx < 0 ? -dx : dx;
            if (radius <= 484) shade = radius >= 400 ? 1 : 2;
            if (y >= 9 && y < 20 && side >= 8 + (20-y)/3 &&
                side <= 16 - (20-y)/4) shade = 3;
            if (y >= 18 && y <= 29 && side <= 16-(23-y>0 ? (23-y)/2 : 0))
                shade = dx < 0 ? 4 : 3;
            if (y > 29 && y <= 39 && side <= 40-y)
                shade = side <= 4 ? 4 : 3;
            if (y >= 23 && y <= 26 && side >= 5 && side <= 12 &&
                y-23 <= (13-side)/2) shade = 5;
            if (y >= 29 && y <= 31 && side <= 3) shade = 6;
            if (shade)
                pixels[(y + 6) * BADGE_SIZE + x + 6] = colors[shade];
        }
    }
    ST7735_DrawBitmap(BADGE_X, BADGE_Y, BADGE_SIZE, BADGE_SIZE, pixels);
}

static void DrawMainNumber(uint32_t score)
{
    static uint16_t previousWidth;
    uint8_t digits[10];
    uint16_t count = 0;
    uint16_t width, x, size;

    do {
        digits[count++] = (uint8_t)('0' + score % 10U);
        score /= 10U;
    } while (score != 0U);

    size = 5;
    while ((6U * count - 1U) * size > 128U)
        --size;

    width = (6U * count - 1U) * size;
    if (previousWidth != 0U && previousWidth != width)
        ST7735_FillRect((128U - previousWidth) / 2U, 16,
                        previousWidth, 40, ST7735_BLACK);
    previousWidth = width;

    x = (128U - width) / 2U;
    while (count != 0U) {
        ST7735_DrawChar(x, 16, digits[--count], ST7735_WHITE, ST7735_BLACK, size);
        x += 6U * size;
    }
}

static volatile uint32_t milliseconds;
/* SysTick writes timestamps. Only the main loop reads and retires them. */
static volatile uint32_t optical_events[OPTICAL_EVENT_CAPACITY];
static volatile unsigned optical_head, optical_tail;

static void tick(void)
{
    uint32_t now = ++milliseconds;
    if (Photoresistor_CountHits() != 0u) {
        unsigned next = (optical_head + 1u) % OPTICAL_EVENT_CAPACITY;
        if (next != optical_tail) {
            optical_events[optical_head] = now - 1u;
            optical_head = next;
        }
    }
}

static bool reset_button_pressed(uint32_t now)
{
    /* Require a stable release after boot, even if PF4 is still held down. */
    static bool last_pressed = true;
    static bool stable_pressed = true;
    static uint32_t changed_at;
    bool pressed = GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_4) == 0;

    if (pressed != last_pressed) {
        last_pressed = pressed;
        changed_at = now;
    }
    if (pressed == stable_pressed || now - changed_at < RESET_BUTTON_DEBOUNCE_MS)
        return false;

    stable_pressed = pressed;
    return pressed;
}

static void small_text(unsigned row,unsigned y,const char *text)
{
    static char previous[5][22];unsigned i;
    if(!strcmp(previous[row],text))return;
    strncpy(previous[row],text,21);previous[row][21]=0;
    ST7735_FillRect(0,(uint16_t)y,128,8,ST7735_BLACK);
    for(i=0;previous[row][i];i++)ST7735_DrawChar((uint16_t)(i*6),(uint16_t)y,(uint8_t)previous[row][i],ST7735_WHITE,ST7735_BLACK,1);
}
int main(void)
{
    uint32_t now, feedback_at=0, display_at=0;
    uint32_t wifi_started_at;
    uint32_t displayed_number = UINT32_MAX;
    uint16_t old_session = 0;
    bool feedback = false, badgeVisible = false;
    bool first_round_pending = true;
    char text[22];
    static const char *setup_states[]={"WAIT FOR GUN","CONNECTING GAME","WAIT GUN ACK"};
    SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_OSC_MAIN|SYSCTL_XTAL_16MHZ);
    Photoresistor_Init();
    SysTickPeriodSet(SysCtlClockGet()/1000u);SysTickIntRegister(tick);SysTickIntEnable();SysTickEnable();IntMasterEnable();
    UART_Init();
    UART_Send("[MCU] TARGET BOOT\r\n");
    DFPlayer_Init();
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF)){}
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE,GPIO_PIN_2);GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,0);
    GPIOPinTypeGPIOInput(GPIO_PORTF_BASE, GPIO_PIN_4);
    GPIOPadConfigSet(GPIO_PORTF_BASE, GPIO_PIN_4, GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);
    SysCtlDelay(SysCtlClockGet()/3u);DFPlayer_SetVolume(20);
    wifi_started_at = milliseconds;
    TargetNet_Init(wifi_started_at);
    /* Let the ESP finish its reboot before resetting and configuring the LCD.
     * Still bring up the LCD if the ESP is absent or needs more retries. */
    while (!WifiLink_ServerReady() && milliseconds - wifi_started_at < LCD_STARTUP_WAIT_MS)
        TargetNet_Poll(milliseconds);
    ST7735_Init();
    small_text(0, 0, setup_states[TARGET_IDLE]);
    UART_Send("[MCU] LCD WAIT SCREEN DRAWN\r\n");
    optical_tail = optical_head;
    while(1) {
        TargetView v;
        bool hit;
        uint32_t seconds_left, main_number;
        unsigned optical_end;
        do {
            now = milliseconds;
            optical_end = optical_head;
        } while (now != milliseconds);
        if (reset_button_pressed(now)) {
            UART_Send("[MCU] PF4 PRESSED - ROUND RESTART\r\n");
            TargetNet_ClearRound();
            first_round_pending = true;
        }
        /* Classify sampled hits before polling can close an expired window. */
        while (optical_tail != optical_end) {
            uint32_t observed_at = optical_events[optical_tail];
            optical_tail = (optical_tail + 1u) % OPTICAL_EVENT_CAPACITY;
            TargetNet_SensorHit(observed_at);
        }
        TargetNet_Poll(now);
        if (first_round_pending) {
            TargetState state = TargetNet_View(now).state;
            if (state == TARGET_RUNNING) {
                first_round_pending = false;
                UART_Send("[MCU] RESET ACK - ROUND START\r\n");
            } else if (state == TARGET_IDLE || state == TARGET_FINISHED) {
                (void)TargetNet_Start(0u, now);
            }
        }
        v=TargetNet_View(now);
        if (v.session != old_session) {
            old_session = v.session;
            feedback = false;
            badgeVisible = false;
            ST7735_FillRect(BADGE_X, BADGE_Y, BADGE_SIZE, BADGE_SIZE, ST7735_BLACK);
            GPIOPinWrite(GPIO_PORTF_BASE, GPIO_PIN_2, 0);
        }
        hit = TargetNet_TakeHit();
        if(hit) {
            uint32_t track=((v.score-1u)%6u)+1u;
            DrawHitBadge(track);DFPlayer_PlayTrack((uint16_t)track);
            GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,GPIO_PIN_2);
            feedback = true;
            badgeVisible = true;
            feedback_at = now;
        }
        if(feedback && now-feedback_at>=200u) {
            feedback = false;
            GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,0);
        }
        if (badgeVisible && now - feedback_at >= 1000u) {
            badgeVisible = false;
            ST7735_FillRect(BADGE_X, BADGE_Y, BADGE_SIZE, BADGE_SIZE, ST7735_BLACK);
        }
        seconds_left = (v.remaining_ms + 999u) / 1000u;
        main_number = UINT32_MAX;
        if (v.state == TARGET_FINISHED)
            main_number = v.score;
        else if (v.state == TARGET_RUNNING)
            main_number = seconds_left;
        if (main_number != displayed_number) {
            if (main_number == UINT32_MAX)
                ST7735_FillRect(0, 16, 128, 40, ST7735_BLACK);
            else
                DrawMainNumber(main_number);
            displayed_number = main_number;
        }
        if(now-display_at>=200u){
            display_at=now;
            if (v.state == TARGET_RUNNING) {
                small_text(0, 0, "TIME (SEC)");
                snprintf(text, sizeof(text), "SCORE %u", (unsigned)v.score);
                small_text(1, 58, text);
                small_text(2, 145, "");
            } else if (v.state == TARGET_FINISHED) {
                small_text(0, 0, "FINAL SCORE");
                small_text(1, 58, "");
                small_text(2, 145, "PRESS RESET");
            } else {
                small_text(0, 0, setup_states[v.state]);
                small_text(1, 58, "");
                small_text(2, 145, "");
            }
        }
    }
}
