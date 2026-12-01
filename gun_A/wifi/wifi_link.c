#include "wifi_link.h"
#include "wifi_config.h"
#include <string.h>
#include <stdio.h>
/* Single TCP client, normal receive mode +IPD,<length>:<binary>. */
static unsigned step,used,remaining,txlen;
static uint32_t started,retry_at,clock_ms;
static bool waiting,connected,discard;
static char line[160];static uint8_t tx[64];
static const char *commands[]={"AT\r\n","ATE0\r\n","AT+CWMODE=1\r\n","AT+CIPMUX=0\r\n","AT+CIPMODE=0\r\n","AT+CIPDINFO=0\r\n"};
static void failed(void){connected=false;waiting=false;step=0;txlen=0;remaining=0;used=0;discard=false;retry_at=clock_ms+2000u;}
static void send_command(const char *s){WifiIO_Write((const uint8_t*)s,(unsigned)strlen(s));waiting=true;started=clock_ms;}
void WifiLink_Init(uint32_t now){WifiIO_Init();clock_ms=now;failed();}
bool WifiLink_Connected(void){return connected;}
bool WifiLink_Send(const uint8_t *p,unsigned n){char cmd[40];if(!connected||waiting||txlen||!n||n>sizeof(tx))return false;memcpy(tx,p,n);txlen=n;snprintf(cmd,sizeof(cmd),"AT+CIPSEND=%u\r\n",n);step=9;send_command(cmd);return true;}
static void response(void){
 if(!strcmp(line,"CLOSED")||!strcmp(line,"WIFI DISCONNECT")||!strcmp(line,"ready")||!strcmp(line,"ERROR")||!strcmp(line,"FAIL")||!strcmp(line,"SEND FAIL")||!strncmp(line,"busy",4)){failed();return;}
 if(waiting&&step<8&&!strcmp(line,"OK")){waiting=false;step++;if(step==8)connected=true;}
 else if(waiting&&step==10&&!strcmp(line,"SEND OK")){waiting=false;txlen=0;step=8;}
}
static void feed(uint8_t c){
 if(remaining){GunNet_Byte(c);remaining--;return;}
 if(c=='>'&&step==9&&waiting){WifiIO_Write(tx,txlen);step=10;started=clock_ms;used=0;return;}
 if(c=='\r')return;
 if(c=='\n'){if(!discard){line[used]=0;response();}used=0;discard=false;return;}
 if(discard)return;
 if(used>=sizeof(line)-1){failed();return;}
 line[used++]=(char)c;line[used]=0;
 if(c==':'&&!strncmp(line,"+IPD,",5)){
  unsigned n=0,i;bool ok=used>6;
  for(i=5;i+1<used;i++){if(line[i]<'0'||line[i]>'9'||n>6553u){ok=false;break;}n=n*10u+(unsigned)(line[i]-'0');}
  if(!ok||n>65535u){failed();return;}remaining=n;used=0;
 }
}
void WifiLink_Poll(uint32_t now){int c;char cmd[140];unsigned budget=2048;clock_ms=now;
 while(budget--&&(c=WifiIO_Read())!=-1){if(c==-2){failed();break;}feed((uint8_t)c);}
 if(waiting){uint32_t timeout=step==6?20000u:5000u;if((uint32_t)(now-started)>=timeout)failed();return;}
 if(connected)return;
 if((int32_t)(now-retry_at)<0)return;
 if(step<6)send_command(commands[step]);
 else if(step==6){snprintf(cmd,sizeof(cmd),"AT+CWJAP=\"%s\",\"%s\"\r\n",GUN_WIFI_SSID,GUN_WIFI_PASSWORD);send_command(cmd);}
 else if(step==7){snprintf(cmd,sizeof(cmd),"AT+CIPSTART=\"TCP\",\"%s\",%u\r\n",GUN_WIFI_IP,GUN_WIFI_PORT);send_command(cmd);}
}
