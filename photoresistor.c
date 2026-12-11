#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/adc.h"
#include "photoresistor.h"

#define ADC_SEQUENCE 0U
#define ADC_FIFO_DEPTH 8U

#define HIT_THRESHOLD 650U
#define HIT_SAMPLES 5U
#define RELEASE_SAMPLES 250U

static const uint32_t sensor_channels[] = {
    ADC_CTL_CH10, /* 1: PB4 / AIN10 */
    ADC_CTL_CH11, /* 2: PB5 / AIN11 */
    ADC_CTL_CH7,  /* 3: PD0 / AIN7 */
    ADC_CTL_CH2,  /* 4: PE1 / AIN2 */
    ADC_CTL_CH1,  /* 5: PE2 / AIN1 */
    ADC_CTL_CH0,  /* 6: PE3 / AIN0 */
};
#define SENSOR_COUNT (sizeof(sensor_channels) / sizeof(sensor_channels[0]))

static bool armed[SENSOR_COUNT];
static uint32_t hit_count[SENSOR_COUNT];
static uint32_t release_count[SENSOR_COUNT];
static volatile uint32_t first_sample;

void Photoresistor_Init(void)
{
    uint32_t i;

    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD) ||
           !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE)) {}

    GPIOPinTypeADC(GPIO_PORTB_BASE, GPIO_PIN_4 | GPIO_PIN_5);
    GPIOPinTypeADC(GPIO_PORTD_BASE, GPIO_PIN_0);
    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3);
    ADCSequenceDisable(ADC0_BASE, ADC_SEQUENCE);
    ADCSequenceConfigure(ADC0_BASE, ADC_SEQUENCE, ADC_TRIGGER_PROCESSOR, 0);
    for (i = 0; i < SENSOR_COUNT; ++i) {
        uint32_t control = sensor_channels[i];
        if (i == SENSOR_COUNT - 1u)
            control |= ADC_CTL_IE | ADC_CTL_END;
        ADCSequenceStepConfigure(ADC0_BASE, ADC_SEQUENCE, i, control);
        armed[i] = true;
        hit_count[i] = 0;
        release_count[i] = 0;
    }
    first_sample = 0;
    ADCSequenceEnable(ADC0_BASE, ADC_SEQUENCE);
    ADCIntClear(ADC0_BASE, ADC_SEQUENCE);
    ADCProcessorTrigger(ADC0_BASE, ADC_SEQUENCE);
}

uint32_t Photoresistor_Read(void)
{
    return first_sample;
}

uint32_t Photoresistor_GetThreshold(void)
{
    return HIT_THRESHOLD;
}

uint32_t Photoresistor_CountHits(void)
{
    uint32_t samples[ADC_FIFO_DEPTH];
    uint32_t i;
    uint32_t hits = 0;
    int32_t count;

    /* Read the previous conversion and start the next without waiting in SysTick. */
    if (!ADCIntStatus(ADC0_BASE, ADC_SEQUENCE, false))
        return 0u;
    count = ADCSequenceDataGet(ADC0_BASE, ADC_SEQUENCE, samples);
    ADCIntClear(ADC0_BASE, ADC_SEQUENCE);
    ADCProcessorTrigger(ADC0_BASE, ADC_SEQUENCE);
    if (count != (int32_t)SENSOR_COUNT)
        return 0u;
    first_sample = samples[0];
    for (i = 0; i < SENSOR_COUNT; ++i) {
        if (samples[i] < HIT_THRESHOLD) {
            release_count[i] = 0;
            if (armed[i] && ++hit_count[i] >= HIT_SAMPLES) {
                ++hits;
                armed[i] = false;
            }
        } else {
            hit_count[i] = 0;
            if (!armed[i] && ++release_count[i] >= RELEASE_SAMPLES) {
                armed[i] = true;
            }
        }
    }
    return hits;
}
