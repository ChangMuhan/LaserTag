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
#include "controls.h"
#include "driverlib/systick.h"
#include "driverlib/interrupt.h"
#include <stdio.h>
#include <string.h>


/* Original geometric wolf badge, 61 x 61 display region. */
static void DrawHitBadge(uint32_t stage)
{
    static const uint16_t colors[] = {
        0x0000, 0x73AE, 0x2108, 0x8410, 0xBDF7, 0xD39F, 0x39E7
    };
    int x, y, dx, dy, radius, side, shade, previous, start;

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
        previous = 0;
        start = -30;
        for (x = -30; x <= 31; ++x) {
            radius = x*x + y*y;
            shade = 0;
            if (x <= 30 && radius >= 676 && radius <= 900) {
                for (arc = 0; arc < (int)stage; ++arc) {
                    dot = x*directions[stage-1][arc][0] +
                          y*directions[stage-1][arc][1];
                    if (dot > 0 && dot*dot >= radius*9200) {
                        shade = 1;
                        break;
                    }
                }
            }
            if (shade != previous) {
                if (previous)
                    ST7735_FillRect(64 + start, 100 + y, x - start, 1, 0xB35F);
                previous = shade;
                start = x;
            }
        }
    }

    for (y = 0; y < 48; ++y) {
        previous = 0;
        start = 0;
        for (x = 0; x <= 48; ++x) {
            shade = 0;
            if (x < 48) {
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
            }
            if (shade != previous || x == 48) {
                if (previous)
                    ST7735_FillRect(40 + start, 76 + y, x - start, 1,
                                    colors[previous]);
                previous = shade;
                start = x;
            }
        }
    }
}

static void DrawScore(uint32_t score, uint16_t color)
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
        ST7735_DrawChar(x, 16, digits[--count], color, ST7735_BLACK, size);
        x += 6U * size;
    }
}

static volatile uint32_t milliseconds;
static void tick(void) { milliseconds++; }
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
    uint16_t old_score=65535,old_session=0;
    uint8_t difficulty=0;
    bool feedback=false;
    char text[22];
    static const char *levels[]={"EASY","NORMAL","HARD"};
    static const char *states[]={"SELECT THEN CONFIRM","CONNECTING GAME","WAIT GUN ACK","PLAY","GAME OVER"};
    SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_OSC_MAIN|SYSCTL_XTAL_16MHZ);
    SysTickPeriodSet(SysCtlClockGet()/1000u);SysTickIntRegister(tick);SysTickIntEnable();SysTickEnable();IntMasterEnable();
    UART_Init();Photoresistor_Init();Photoresistor_Calibrate();ST7735_Init();DFPlayer_Init();
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF)){}
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE,GPIO_PIN_2);GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,0);
    SysCtlDelay(SysCtlClockGet()/3u);DFPlayer_SetVolume(20);
    Controls_Init();ST7735_FillScreen(ST7735_BLACK);TargetNet_Init(milliseconds);
    while(1) {
        unsigned buttons;TargetView v;
        now=milliseconds;TargetNet_Poll(now);buttons=Controls_Poll(now);v=TargetNet_View(now);
        if(v.state==TARGET_IDLE||v.state==TARGET_FINISHED) {
            if(buttons&1u)difficulty=(uint8_t)((difficulty+2u)%3u);
            if(buttons&2u)difficulty=(uint8_t)((difficulty+1u)%3u);
            if(buttons&4u)(void)TargetNet_Start(difficulty,now);
        }
        /* Always sample to rearm optical edge detector even outside a shot. */
        if(Photoresistor_IsHit())TargetNet_SensorHit();
        v=TargetNet_View(now);
        if(v.session!=old_session){old_session=v.session;feedback=false;ST7735_FillRect(34,70,61,61,ST7735_BLACK);GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,0);}
        if(TargetNet_TakeHit()) {
            uint32_t track=((v.score-1u)%6u)+1u;
            DrawHitBadge(track);DFPlayer_PlayTrack((uint16_t)track);
            GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,GPIO_PIN_2);
            feedback=true;feedback_at=now;DrawScore(v.score,ST7735_RED);
        }
        if(feedback && now-feedback_at>=200u) {
            feedback=false;ST7735_FillRect(34,70,61,61,ST7735_BLACK);
            GPIOPinWrite(GPIO_PORTF_BASE,GPIO_PIN_2,0);DrawScore(v.score,ST7735_WHITE);
        }
        if(v.score!=old_score){old_score=v.score;DrawScore(v.score,feedback?ST7735_RED:ST7735_WHITE);}
        if(now-display_at>=200u){
            display_at=now;
            snprintf(text,sizeof(text),"LEVEL %s",levels[difficulty]);small_text(0,0,text);
            snprintf(text,sizeof(text),"TIME %lu AMMO %u",(unsigned long)((v.remaining_ms+999u)/1000u),(unsigned)v.ammo);small_text(1,58,text);
            if(v.shots)snprintf(text,sizeof(text),"ACC %u%% %u/%u",(unsigned)(100u*v.score/v.shots),(unsigned)v.score,(unsigned)v.shots);
            else { snprintf(text,sizeof(text),"ACC -- 0/0"); }
            small_text(2,134,text);
            if(v.state==TARGET_FINISHED)snprintf(text,sizeof(text),"END %u CONFIRM RETRY",(unsigned)v.reason);
            else { snprintf(text,sizeof(text),"%s",states[v.state]); }
            small_text(3,145,text);
        }
    }
}
