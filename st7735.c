#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/ssi.h"
#include "driverlib/pin_map.h"
#include "st7735.h"
#include "ascii_font.h"

// 引脚分配（按之前定的接线）：
//   SCK  = PA2 (SSI0Clk)
//   MOSI = PA5 (SSI0Tx)
//   CS   = PB1
//   DC   = PB2
//   RST  = PB3
#define TFT_CS_PORT  GPIO_PORTB_BASE
#define TFT_CS_PIN   GPIO_PIN_1
#define TFT_DC_PORT  GPIO_PORTB_BASE
#define TFT_DC_PIN   GPIO_PIN_2
#define TFT_RST_PORT GPIO_PORTB_BASE
#define TFT_RST_PIN  GPIO_PIN_3

#define TFT_WIDTH  128
#define TFT_HEIGHT 160
#define TFT_SPI_HZ 2000000u

#define CS_LOW()   GPIOPinWrite(TFT_CS_PORT, TFT_CS_PIN, 0)
#define CS_HIGH()  GPIOPinWrite(TFT_CS_PORT, TFT_CS_PIN, TFT_CS_PIN)
#define DC_LOW()   GPIOPinWrite(TFT_DC_PORT,  TFT_DC_PIN,  0)
#define DC_HIGH()  GPIOPinWrite(TFT_DC_PORT,  TFT_DC_PIN,  TFT_DC_PIN)
#define RST_LOW()  GPIOPinWrite(TFT_RST_PORT, TFT_RST_PIN, 0)
#define RST_HIGH() GPIOPinWrite(TFT_RST_PORT, TFT_RST_PIN, TFT_RST_PIN)

// Gamma 校正表（文件作用域）
static const uint8_t gamma_pos[16] =
    {0x02,0x1C,0x07,0x12,0x37,0x32,0x29,0x2D,
     0x29,0x25,0x2B,0x39,0x00,0x01,0x03,0x10};
static const uint8_t gamma_neg[16] =
    {0x03,0x1D,0x07,0x06,0x2E,0x2C,0x29,0x2D,
     0x2E,0x2E,0x37,0x3F,0x00,0x00,0x02,0x10};

static void delay_ms(uint32_t ms)
{
    SysCtlDelay(SysCtlClockGet() / 3000 * ms);
}

// 阻塞式发送一个字节
static void ssi_send(uint8_t data)
{
    while (SSIBusy(SSI0_BASE)) {}
    SSIDataPut(SSI0_BASE, data);
    while (SSIBusy(SSI0_BASE)) {}
}

static void begin_command(uint8_t cmd)
{
    DC_LOW();
    CS_LOW();
    ssi_send(cmd);
}

static void write_cmd(uint8_t cmd)
{
    begin_command(cmd);
    CS_HIGH();
}

static void write_register(uint8_t cmd, const uint8_t *data, unsigned count)
{
    unsigned i;
    begin_command(cmd);
    DC_HIGH();
    for (i = 0; i < count; ++i)
        ssi_send(data[i]);
    CS_HIGH();
}

/* Leave CS asserted from RAMWR through the last pixel byte. */
static void begin_pixels(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    const uint8_t columns[] = {x0 >> 8, x0 & 0xffu, x1 >> 8, x1 & 0xffu};
    const uint8_t rows[] = {y0 >> 8, y0 & 0xffu, y1 >> 8, y1 & 0xffu};
    write_register(0x2A, columns, sizeof(columns));
    write_register(0x2B, rows, sizeof(rows));
    begin_command(0x2C);
    DC_HIGH();
}

static void init_display(void)
{
    static const struct {
        uint8_t command, length, data[6];
    } settings[] = {
        {0xB1, 3, {0x01, 0x2C, 0x2D}},             /* FRMCTR1 */
        {0xB2, 3, {0x01, 0x2C, 0x2D}},             /* FRMCTR2 */
        {0xB3, 6, {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D}},
        {0xB4, 1, {0x07}},                         /* INVCTR */
        {0xC0, 3, {0xA2, 0x02, 0x84}},             /* PWCTR1 */
        {0xC1, 1, {0xC5}},
        {0xC2, 2, {0x0A, 0x00}},
        {0xC3, 2, {0x8A, 0x2A}},
        {0xC4, 2, {0x8A, 0xEE}},                    /* PWCTR5 */
        {0xC5, 1, {0x0E}},                         /* VMCTR1 */
    };
    const uint8_t orientation = 0xC0;
    const uint8_t rgb565 = 0x05;
    unsigned i;
    // ---- 初始化序列（ST7735R，128x160）----
    write_cmd(0x01);              // SWRESET
    delay_ms(150);
    write_cmd(0x11);              // SLPOUT
    delay_ms(500);

    for (i = 0; i < sizeof(settings) / sizeof(settings[0]); ++i)
        write_register(settings[i].command, settings[i].data, settings[i].length);
    write_register(0xE0, gamma_pos, sizeof(gamma_pos));
    write_register(0xE1, gamma_neg, sizeof(gamma_neg));

    write_cmd(0x20);              // INVOFF（若颜色反了改成 0x21 INVON）
    write_register(0x36, &orientation, 1); /* MADCTL */
    write_register(0x3A, &rgb565, 1);       /* COLMOD */

    write_cmd(0x13);              // NORON
    delay_ms(10);
    ST7735_FillScreen(ST7735_BLACK);
    write_cmd(0x29);              // DISPON
    delay_ms(100);
}

void ST7735_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_SSI0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_SSI0) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}

    CS_HIGH();
    DC_HIGH();
    RST_LOW();
    GPIOPinTypeGPIOOutput(TFT_CS_PORT, TFT_CS_PIN | TFT_DC_PIN | TFT_RST_PIN);
    GPIOPinConfigure(GPIO_PA2_SSI0CLK);
    GPIOPinConfigure(GPIO_PA5_SSI0TX);
    GPIOPinTypeSSI(GPIO_PORTA_BASE, GPIO_PIN_5 | GPIO_PIN_2);
    SSIConfigSetExpClk(SSI0_BASE, SysCtlClockGet(),
                      SSI_FRF_MOTO_MODE_0, SSI_MODE_MASTER, TFT_SPI_HZ, 8);
    SSIEnable(SSI0_BASE);

    delay_ms(20);
    RST_HIGH();
    delay_ms(120);

    init_display();
}

void ST7735_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;
    uint32_t i;
    uint32_t n = (uint32_t)w * h;

    begin_pixels(x, y, x + w - 1, y + h - 1);
    for (i = 0; i < n; i++)
    {
        SSIDataPut(SSI0_BASE, hi);
        SSIDataPut(SSI0_BASE, lo);
    }
    while (SSIBusy(SSI0_BASE)) {}
    CS_HIGH();
}

void ST7735_DrawBitmap(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                       const uint16_t *pixels)
{
    uint32_t i;
    uint32_t count = (uint32_t)w * h;

    begin_pixels(x, y, x + w - 1, y + h - 1);
    for (i = 0; i < count; ++i)
    {
        SSIDataPut(SSI0_BASE, (uint8_t)(pixels[i] >> 8));
        SSIDataPut(SSI0_BASE, (uint8_t)pixels[i]);
    }
    while (SSIBusy(SSI0_BASE)) {}
    CS_HIGH();
}

void ST7735_FillScreen(uint16_t color)
{
    ST7735_FillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, color);
}

void ST7735_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    ST7735_FillRect(x, y, 1, 1, color);
}

void ST7735_DrawChar(uint16_t x, uint16_t y, uint8_t ch,
                     uint16_t color, uint16_t bg, uint8_t size)
{
    int col, row;
    const uint8_t *glyph;

    if (ch > 127) return;
    glyph = font + ch * 5;
    for (col = 0; col < 5; col++)
    {
        uint8_t line = glyph[col];
        for (row = 0; row < 7; row++)
        {
            uint16_t c = (line & (1 << row)) ? color : bg;
            ST7735_FillRect(x + col * size, y + row * size, size, size, c);
        }
    }
}

void ST7735_PrintInt(uint16_t x, uint16_t y, int32_t num,
                     uint16_t color, uint16_t bg, uint8_t size)
{
    char buf[12];
    int i = 0;
    uint16_t cx = x;

    if (num < 0) num = -num;   // 当前只显示数字，不画负号
    if (num == 0)
    {
        ST7735_DrawChar(x, y, '0', color, bg, size);
        return;
    }
    while (num)
    {
        buf[i++] = '0' + (num % 10);
        num /= 10;
    }
    while (i)
    {
        i--;
        ST7735_DrawChar(cx, y, buf[i], color, bg, size);
        cx += 6 * size;   // 每字符占 5 列 + 1 列间距
    }
}
