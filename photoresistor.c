#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/adc.h"
#include "photoresistor.h"

#define SENSOR_COUNT 3U
#define ADC_SEQUENCE 2U

#define HIT_THRESHOLD 650U
#define RELEASE_SAMPLES 250U

static bool armed[SENSOR_COUNT];
static uint32_t release_count[SENSOR_COUNT];

// 依次采样 PB4、PB5、PD0。
static void adc_read(uint32_t samples[4])
{
    ADCIntClear(ADC0_BASE, ADC_SEQUENCE);
    ADCProcessorTrigger(ADC0_BASE, ADC_SEQUENCE);
    while (!ADCIntStatus(ADC0_BASE, ADC_SEQUENCE, false)) {}
    ADCSequenceDataGet(ADC0_BASE, ADC_SEQUENCE, samples);
}

void Photoresistor_Init(void)
{
    uint32_t i;

    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD)) {}

    GPIOPinTypeADC(GPIO_PORTB_BASE, GPIO_PIN_4 | GPIO_PIN_5);
    GPIOPinTypeADC(GPIO_PORTD_BASE, GPIO_PIN_0);
    ADCSequenceDisable(ADC0_BASE, ADC_SEQUENCE);
    ADCSequenceConfigure(ADC0_BASE, ADC_SEQUENCE, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, ADC_SEQUENCE, 0, ADC_CTL_CH10);
    ADCSequenceStepConfigure(ADC0_BASE, ADC_SEQUENCE, 1, ADC_CTL_CH11);
    ADCSequenceStepConfigure(ADC0_BASE, ADC_SEQUENCE, 2,
                             ADC_CTL_CH7 | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, ADC_SEQUENCE);
    for (i = 0; i < SENSOR_COUNT; ++i) {
        armed[i] = true;
        release_count[i] = 0;
    }
}

uint32_t Photoresistor_Read(void)
{
    uint32_t samples[4];
    adc_read(samples);
    return samples[0];
}

uint32_t Photoresistor_GetThreshold(void)
{
    return HIT_THRESHOLD;
}

uint32_t Photoresistor_CountHits(void)
{
    uint32_t samples[4];
    uint32_t i;
    uint32_t hits = 0;

    adc_read(samples);
    for (i = 0; i < SENSOR_COUNT; ++i) {
        if (samples[i] < HIT_THRESHOLD) {
            if (armed[i]) {
                ++hits;
                armed[i] = false;
            }
            release_count[i] = 0;
        } else if (!armed[i] && ++release_count[i] >= RELEASE_SAMPLES) {
            armed[i] = true;
        }
    }
    return hits;
}
