#include "controls.h"
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
static bool raw[3],stable[3];static uint32_t changed[3];
static bool pressed(unsigned i) {
    return i<2 ? !(GPIOPinRead(GPIO_PORTC_BASE,(uint8_t)(GPIO_PIN_4<<i))&(GPIO_PIN_4<<i)) : !(GPIOPinRead(GPIO_PORTE_BASE,GPIO_PIN_0)&GPIO_PIN_0);
}
void Controls_Init(void) {
    unsigned i;
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOC);SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOC)||!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE)){}
    GPIOPinTypeGPIOInput(GPIO_PORTC_BASE,GPIO_PIN_4|GPIO_PIN_5);GPIOPinTypeGPIOInput(GPIO_PORTE_BASE,GPIO_PIN_0);
    GPIOPadConfigSet(GPIO_PORTC_BASE,GPIO_PIN_4|GPIO_PIN_5,GPIO_STRENGTH_2MA,GPIO_PIN_TYPE_STD_WPU);
    GPIOPadConfigSet(GPIO_PORTE_BASE,GPIO_PIN_0,GPIO_STRENGTH_2MA,GPIO_PIN_TYPE_STD_WPU);
    for(i=0;i<3;i++){raw[i]=stable[i]=pressed(i);changed[i]=0;}
}
unsigned Controls_Poll(uint32_t now) {
    unsigned i,events=0;for(i=0;i<3;i++){
        bool p=pressed(i);if(p!=raw[i]){raw[i]=p;changed[i]=now;}
        if(now-changed[i]>=25u && raw[i]!=stable[i]){stable[i]=raw[i];if(stable[i])events|=1u<<i;}
    }return events;
}
