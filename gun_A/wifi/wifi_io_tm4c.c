#include "wifi_link.h"
#include "wifi_config.h"
#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/uart.h"
/* PB0 U1RX <- ESP TX; PB1 U1TX -> ESP RX. DFPlayer remains on PE5/UART5. */
#define RX_SIZE 1024u
static volatile uint8_t rx[RX_SIZE];
static volatile unsigned head,tail;static volatile bool overflow;
static void rx_isr(void){uint32_t s=UARTIntStatus(UART1_BASE,true);UARTIntClear(UART1_BASE,s);
 while(UARTCharsAvail(UART1_BASE)){int32_t c=UARTCharGetNonBlocking(UART1_BASE);unsigned next=(head+1u)%RX_SIZE;if(next==tail)overflow=true;else{rx[head]=(uint8_t)c;head=next;}}
 if(UARTRxErrorGet(UART1_BASE)){UARTRxErrorClear(UART1_BASE);overflow=true;}}
void WifiIO_Init(void){head=tail=0;overflow=false;SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);SysCtlPeripheralEnable(SYSCTL_PERIPH_UART1);
 while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)||!SysCtlPeripheralReady(SYSCTL_PERIPH_UART1)){}
 GPIOPinConfigure(GPIO_PB0_U1RX);GPIOPinConfigure(GPIO_PB1_U1TX);GPIOPinTypeUART(GPIO_PORTB_BASE,GPIO_PIN_0|GPIO_PIN_1);
 UARTConfigSetExpClk(UART1_BASE,SysCtlClockGet(),GUN_WIFI_BAUD,UART_CONFIG_WLEN_8|UART_CONFIG_STOP_ONE|UART_CONFIG_PAR_NONE);
 UARTFIFOEnable(UART1_BASE);UARTIntRegister(UART1_BASE,rx_isr);UARTIntEnable(UART1_BASE,UART_INT_RX|UART_INT_RT);UARTEnable(UART1_BASE);}
int WifiIO_Read(void){int c;if(overflow){overflow=false;tail=head;return -2;}if(head==tail)return -1;c=rx[tail];tail=(tail+1u)%RX_SIZE;return c;}
void WifiIO_Write(const uint8_t *p,unsigned n){while(n--)UARTCharPut(UART1_BASE,*p++);}
