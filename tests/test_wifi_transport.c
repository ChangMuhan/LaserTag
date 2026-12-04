#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gun_A/wifi/wifi_link.h"
static unsigned char input[8192],output[8192],payload[256];
static unsigned in_n,in_p,out_n,payload_n;
void WifiIO_Init(void){in_n=in_p=out_n=payload_n=0;}
int WifiIO_Read(void){return in_p<in_n?input[in_p++]:-1;}
void WifiIO_Write(const uint8_t*p,unsigned n){assert(out_n+n<sizeof(output));memcpy(output+out_n,p,n);out_n+=n;output[out_n]=0;}
void GunNet_Byte(uint8_t b){assert(payload_n<sizeof(payload));payload[payload_n++]=b;}
static void receive(const void*p,unsigned n){memcpy(input+in_n,p,n);in_n+=n;WifiLink_Poll(2000);}
static void text(const char*s){receive(s,(unsigned)strlen(s));}
int main(void){unsigned i;uint8_t binary[]={0,10,13,0xaa,0xff};
 WifiLink_Init(0);WifiLink_Poll(2000);assert(strstr((char*)output,"AT\r\n"));
 #ifdef TARGET_WIFI_SERVER
 for(i=0;i<9;i++)text("\r\nOK\r\n");
 assert(strstr((char*)output,"AT+CIPAP=\"192.168.4.1\""));
 assert(strstr((char*)output,"AT+CIPMODE=0") && strstr((char*)output,"AT+CIPMUX=1"));
 assert(strstr((char*)output,"AT+CIPMODE=0") < strstr((char*)output,"AT+CIPMUX=1"));
#else
 for(i=0;i<6;i++)text("\r\nOK\r\n");
 text("WIFI DISCONNECT\r\n");
 text("WIFI CONNECTED\r\nWIFI GOT IP\r\nOK\r\n");
 assert(strstr((char*)output,"AT+CIPSTART=\"TCP\""));
 text("\r\nOK\r\n");
#endif
#ifdef TARGET_WIFI_SERVER
 assert(!WifiLink_Connected());assert(strstr((char*)output,"AT+CIPSERVER=1,8080"));
 text("0,CONNECT\r\n");assert(WifiLink_Connected());text("+IPD,0,5:");
#else
 assert(WifiLink_Connected());assert(strstr((char*)output,"AT+CIPSTART=\"TCP\""));text("+IPD,5:");
#endif
 for(i=0;i<sizeof(binary);i++)receive(binary+i,1);
 assert(payload_n==sizeof(binary)&&!memcmp(binary,payload,sizeof(binary)));
 assert(WifiLink_Send(binary,sizeof(binary)));assert(!WifiLink_Send(binary,sizeof(binary)));
 text("\r\nOK\r\n");assert(!WifiLink_Send(binary,sizeof(binary))); /* OK is not SEND OK */
 text(">");text("\r\nSEND OK\r\n");assert(WifiLink_Send(binary,sizeof(binary)));
 text("\r\nERROR\r\n");assert(!WifiLink_Connected());
#ifndef TARGET_WIFI_SERVER
 WifiLink_Init(0);WifiLink_Poll(2000);
 for(i=0;i<6;i++)text("\r\nOK\r\n");
 text("WIFI DISCONNECT\r\nFAIL\r\n");
 assert(!WifiLink_Connected());
 out_n=0;output[0]=0;
 WifiLink_Poll(4000);
 assert(strstr((char*)output,"AT\r\n"));
#endif
 puts("AT transport test passed");return 0;}
