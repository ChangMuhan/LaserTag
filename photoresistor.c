#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/adc.h"
#include "photoresistor.h"

// 光敏电阻 AO 引脚：PB4 = ADC0 的 AIN10
#define LDR_PORT   GPIO_PORTB_BASE
#define LDR_PIN    GPIO_PIN_4
#define LDR_ADC_CH ADC_CTL_CH10

// 注意：这个模块光越强，AO 电压越低，所以「命中」是 ADC 明显下降。
#define HIT_MARGIN 300   // ADC 读数比环境光基线下降至少 300 时触发命中
#define NEAR_BAND  150   // 正常环境光允许的波动范围，超出说明被遮住或被打中
#define RELEASE_SAMPLES 30U  // 连续约 30ms 回到环境光范围后才允许下一次计分

static uint32_t baseline   = 0;    // 环境光基线
static bool     armed      = true; // 是否允许计分（光离开后才重新允许）
static uint32_t upd_count  = 0;    // 基线更新计数器
static uint32_t release_count = 0;

// 读一次 ADC（序列 3，处理器触发）
static uint32_t adc_read(void)
{
    uint32_t v[1];
    ADCIntClear(ADC0_BASE, 3);
    ADCProcessorTrigger(ADC0_BASE, 3);
    while (!ADCIntStatus(ADC0_BASE, 3, false)) {}
    ADCSequenceDataGet(ADC0_BASE, 3, v);
    return v[0];
}

void Photoresistor_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    GPIOPinTypeADC(LDR_PORT, LDR_PIN);
    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0,
                             LDR_ADC_CH | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 3);
}

void Photoresistor_Calibrate(void)
{
    uint32_t sum = 0;
    int i;

    for (i = 0; i < 200; i++)
    {
        sum += adc_read();
        SysCtlDelay(SysCtlClockGet() / 3000);  // ~1ms
    }
    baseline = sum / 200;
}

uint32_t Photoresistor_Read(void)
{
    return adc_read();
}

uint32_t Photoresistor_GetBaseline(void)
{
    return baseline;
}

void Photoresistor_SetMargin(uint32_t margin)
{
    // 供外部调命中阈值用（当前 main 里未调用）
}

// 边沿触发命中判断：
//   - 读数明显低于基线（更亮）→ 命中一次
//   - 光持续亮着 → 不再计
//   - 连续多次读数回到基线附近 → 重新允许计分
bool Photoresistor_IsHit(void)
{
    uint32_t now = adc_read();
    bool bright = (now < baseline && baseline - now >= HIT_MARGIN);

    if (!armed)
    {
        uint32_t difference = now < baseline ? baseline - now : now - baseline;

        if (difference > NEAR_BAND)
            release_count = 0;
        else if (++release_count >= RELEASE_SAMPLES)
            armed = true;

        return false;
    }

    if (bright)
    {
        armed = false;
        release_count = 0;
        upd_count = 0;
        return true;
    }

    // 遮挡时读数远高于基线，不更新基线，以免移开遮挡时误触发。
    if (now < baseline + NEAR_BAND)
    {
        upd_count++;
        if (upd_count >= 200)   // 主循环约 1ms，约 200ms 更新一次
        {
            upd_count = 0;
            if (now < baseline)
                baseline -= (baseline - now) / 8;
            else
                baseline += (now - baseline) / 8;
        }
    }
    return false;
}
