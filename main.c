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


#define BADGE_X 34
#define BADGE_Y 70
#define BADGE_SIZE 61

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

int main(void)
{
    uint32_t score = 0;
    uint32_t track = 0;
    uint32_t feedbackTicks = 0;
    uint32_t badgeTicks = 0;

    // 40MHz 系统时钟（TM4C123G 用 16MHz 晶振 + PLL）
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL |
                   SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);

    UART_Init();                 // 调试串口 UART0
    Photoresistor_Init();        // 光敏电阻 ADC
    Photoresistor_Calibrate();   // 采环境光基线
    ST7735_Init();               // 显示屏
    DFPlayer_Init();             // 音效播放模块（UART2）

    // 板载蓝灯 PF2，命中时闪一下
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, GPIO_PIN_2);
    GPIOPinWrite(GPIO_PORTF_BASE, GPIO_PIN_2, 0);

    // 等 DFPlayer 初始化完成（读 SD 卡需要时间），约 1 秒
    SysCtlDelay(SysCtlClockGet() / 3);
    DFPlayer_SetVolume(20);      // Startup volume, 0-30

    // 屏幕初始显示 0 分
    ST7735_FillScreen(ST7735_BLACK);
    DrawScore(score, ST7735_WHITE);

    UART_Send("Ready. Baseline=");
    UART_SendNum(Photoresistor_GetBaseline());
    UART_Send("\r\n");

    while (1)
    {
        // 激光直射 → IsHit 只在「光从暗变亮」时返回一次 true
        if (Photoresistor_IsHit())
        {
            score++;
            track = ((score - 1U) % 6U) + 1U;

            UART_Send("HIT ");
            UART_SendNum(score);
            UART_Send("  track=");
            UART_SendNum(track);
            UART_Send("\r\n");

            // 命中反馈：按循环播不同音效 + 蓝灯闪 + 分数短暂变红
            DrawHitBadge(track);
            badgeTicks = 1000U;                                   // 狼头在最后一次命中后约 1 秒消失
            DFPlayer_PlayTrack(track);                              // 播放对应音效
            GPIOPinWrite(GPIO_PORTF_BASE, GPIO_PIN_2, GPIO_PIN_2);  // 蓝灯亮
            DrawScore(score, ST7735_RED);  // 分数变红
            feedbackTicks = 200U;                                  // 红色分数和蓝灯保持约 200ms
        }

        SysCtlDelay(SysCtlClockGet() / 3000);   // ~1ms，控制主循环速度
        if (feedbackTicks != 0U && --feedbackTicks == 0U)
        {
            GPIOPinWrite(GPIO_PORTF_BASE, GPIO_PIN_2, 0);
            DrawScore(score, ST7735_WHITE);
        }
        if (badgeTicks != 0U && --badgeTicks == 0U)
            ST7735_FillRect(BADGE_X, BADGE_Y, BADGE_SIZE, BADGE_SIZE, ST7735_BLACK);
    }
}
