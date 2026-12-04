#define TARGET_WIFI_SERVER 1
#include "wifi_link.h"
#include "wifi_config.h"
#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/uart.h"
#ifdef TARGET_WIFI_SERVER
#define WIFI_UART UART3_BASE
#define WIFI_PORT GPIO_PORTC_BASE
#define WIFI_GPIO_PERIPH SYSCTL_PERIPH_GPIOC
#define WIFI_UART_PERIPH SYSCTL_PERIPH_UART3
#define WIFI_RX_MUX GPIO_PC6_U3RX
#define WIFI_TX_MUX GPIO_PC7_U3TX
#define WIFI_PINS (GPIO_PIN_6|GPIO_PIN_7)
#else
#define WIFI_UART UART1_BASE
#define WIFI_PORT GPIO_PORTB_BASE
#define WIFI_GPIO_PERIPH SYSCTL_PERIPH_GPIOB
#define WIFI_UART_PERIPH SYSCTL_PERIPH_UART1
#define WIFI_RX_MUX GPIO_PB0_U1RX
#define WIFI_TX_MUX GPIO_PB1_U1TX
#define WIFI_PINS (GPIO_PIN_0|GPIO_PIN_1)
#endif
/* PB0 U1RX <- ESP TX; PB1 U1TX -> ESP RX. DFPlayer remains on PE5/UART5. */
#define RX_SIZE 1024u
static volatile uint8_t rx[RX_SIZE];
static volatile unsigned head,tail;static volatile bool overflow;
static void rx_isr(void){uint32_t s=UARTIntStatus(WIFI_UART,true);UARTIntClear(WIFI_UART,s);
 while(UARTCharsAvail(WIFI_UART)){int32_t c=UARTCharGetNonBlocking(WIFI_UART);unsigned next=(head+1u)%RX_SIZE;if(next==tail)overflow=true;else{rx[head]=(uint8_t)c;head=next;}}
 if(UARTRxErrorGet(WIFI_UART)){UARTRxErrorClear(WIFI_UART);overflow=true;}}
void WifiIO_Init(void){head=tail=0;overflow=false;SysCtlPeripheralEnable(WIFI_GPIO_PERIPH);SysCtlPeripheralEnable(WIFI_UART_PERIPH);
 while(!SysCtlPeripheralReady(WIFI_GPIO_PERIPH)||!SysCtlPeripheralReady(WIFI_UART_PERIPH)){}
 GPIOPinConfigure(WIFI_RX_MUX);GPIOPinConfigure(WIFI_TX_MUX);GPIOPinTypeUART(WIFI_PORT,WIFI_PINS);
 UARTConfigSetExpClk(WIFI_UART,SysCtlClockGet(),GUN_WIFI_BAUD,UART_CONFIG_WLEN_8|UART_CONFIG_STOP_ONE|UART_CONFIG_PAR_NONE);
 UARTFIFOEnable(WIFI_UART);UARTIntRegister(WIFI_UART,rx_isr);UARTIntEnable(WIFI_UART,UART_INT_RX|UART_INT_RT);UARTEnable(WIFI_UART);}
int WifiIO_Read(void){int c;if(overflow){overflow=false;tail=head;return -2;}if(head==tail)return -1;c=rx[tail];tail=(tail+1u)%RX_SIZE;return c;}
void WifiIO_Write(const uint8_t *p,unsigned n){while(n--)UARTCharPut(WIFI_UART,*p++);}
