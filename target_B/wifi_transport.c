/* Compile the shared transport once in the independent target project. */
#include "uart.h"
#define TARGET_WIFI_SERVER 1
#define LOG_ESP_REPLIES 1
#define GunNet_Byte TargetNet_Byte
#include "../gun_A/wifi/wifi_link.c"
