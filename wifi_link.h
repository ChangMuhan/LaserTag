#ifndef GUN_WIFI_LINK_H
#define GUN_WIFI_LINK_H
#include <stdbool.h>
#include <stdint.h>
/* Hardware must buffer RX during LCD and audio operations. No ISR callbacks. */
void WifiIO_Init(void);
int WifiIO_Read(void); /* -1 empty; -2 UART/ring overflow */
void WifiIO_Write(const uint8_t *data,unsigned len);
void WifiLink_Init(uint32_t now);
void WifiLink_Poll(uint32_t now);
bool WifiLink_Connected(void);
bool WifiLink_ServerReady(void); /* target only */
bool WifiLink_Send(const uint8_t *data,unsigned len);
void GunNet_Byte(uint8_t byte);
#endif
