#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gun_A/wifi/gun_net.h"
#include "gun_A/wifi/wifi_link.h"
#include "common/protocol.h"
static unsigned char input[8192],output[8192];static unsigned in_n,in_p,out_n;static uint32_t now;
void WifiIO_Init(void){in_n=in_p=out_n=0;}
int WifiIO_Read(void){return in_p<in_n?input[in_p++]:-1;}
void WifiIO_Write(const uint8_t*p,unsigned n){assert(out_n+n<sizeof(output));memcpy(output+out_n,p,n);out_n+=n;output[out_n]=0;}
static void receive(const void*p,unsigned n){assert(in_n+n<sizeof(input));memcpy(input+in_n,p,n);in_n+=n;GunNet_Poll(now);}
static void text(const char*s){receive(s,(unsigned)strlen(s));}
static void packet(const void*p,unsigned n){char h[32];snprintf(h,sizeof(h),"+IPD,%u:",n);text(h);receive(p,n);}
static void send_done(void){text("\r\n> ");text("\r\nSEND OK\r\n");}
static void connected(void){unsigned i;GunNet_Init(0);now=2000;GunNet_Poll(now);assert(strstr((char*)output,"AT\r\n"));for(i=0;i<8;i++)text("\r\nOK\r\n");assert(WifiLink_Connected());assert(!GunNet_RequestShot(now));}
int main(void){msg_reset_t reset;msg_ready_t ready;msg_result_t result;unsigned n;unsigned char stop[]={0xaa,7,3,0,1,0,1};
 connected();protocol_build_reset(&reset,1);packet(&reset,sizeof(reset));assert(GunNet_TakeReset());send_done();
 assert(GunNet_RequestShot(now));send_done();protocol_build_ready(&ready,1,1);packet(&ready,sizeof(ready));assert(GunNet_TakeFire());assert(!GunNet_TakeFire());packet(&ready,sizeof(ready));assert(!GunNet_TakeFire());
 protocol_build_result(&result,1,1,true,1);packet(&result,sizeof(result));send_done();packet(&result,sizeof(result));assert(!GunNet_TakeFire());send_done();assert(GunNet_RequestShot(now));send_done();
 protocol_build_ready(&ready,1,1);packet(&ready,sizeof(ready));assert(!GunNet_TakeFire());
 /* Binary payload contains NUL and newline; parser must use +IPD byte count. */
 protocol_build_reset(&reset,10);packet(&reset,sizeof(reset));assert(GunNet_TakeReset());send_done();
 stop[4]=10;stop[3]=0;for(n=0;n<sizeof(stop);n++)if(n!=3)stop[3]=(uint8_t)(stop[3]+stop[n]);stop[3]=(uint8_t)~stop[3];packet(stop,sizeof(stop));assert(!GunNet_RequestShot(now));send_done();
 protocol_build_reset(&reset,11);packet(&reset,sizeof(reset));assert(GunNet_TakeReset());send_done();assert(GunNet_RequestShot(now));send_done();now+=1000;GunNet_Poll(now);send_done();now+=1000;GunNet_Poll(now);send_done();now+=1000;GunNet_Poll(now);assert(!GunNet_RequestShot(now));assert(!GunNet_TakeFire());
 text("\r\nCLOSED\r\n");assert(!WifiLink_Connected());assert(!GunNet_RequestShot(now));
 now+=2000;GunNet_Poll(now);assert(strstr((char*)output,"AT+CIPSTART=\"TCP\""));
 connected();
 protocol_build_reset(&reset,20);packet(&reset,sizeof(reset));assert(GunNet_TakeReset());send_done();
 protocol_build_reset(&reset,19);packet(&reset,sizeof(reset));assert(!GunNet_TakeReset());
 protocol_build_reset(&reset,21);reset.header.checksum^=1;packet(&reset,sizeof(reset));assert(!GunNet_TakeReset());
 assert(GunNet_RequestShot(now));send_done();
 protocol_build_ready(&ready,20,1);packet(&ready,sizeof(ready));assert(GunNet_TakeFire());
 now+=3000;GunNet_Poll(now);assert(!GunNet_RequestShot(now));assert(!GunNet_TakeFire());
 connected();text("WIFI DISCONNECT\r\n");assert(!WifiLink_Connected());
 connected();protocol_build_reset(&reset,1);packet(&reset,sizeof(reset));assert(GunNet_TakeReset());
 text("ERROR\r\n");assert(!WifiLink_Connected());assert(!GunNet_RequestShot(now));
 puts("gun Wi-Fi tests passed");return 0;}
