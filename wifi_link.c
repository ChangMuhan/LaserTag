#define TARGET_WIFI_SERVER 1
#define GunNet_Byte TargetNet_Byte
#include "wifi_link.h"
#include "wifi_config.h"
#include <string.h>
#include <stdio.h>
#if defined(TARGET_WIFI_SERVER) && defined(PART_TM4C123GH6PM)
#include "protocol.h"
#include "uart.h"
#define LOG_ESP_REPLIES 1
#endif

static unsigned step, used, remaining, txlen;
static uint32_t started, retry_at, clock_ms;
static bool waiting, connected, payload_accept;
static char line[160];
static uint8_t tx[64];
#ifdef TARGET_WIFI_SERVER
static unsigned client_id;
static bool server_ready;
enum { RESET_ESP_STEP = 1, STOP_SERVER_STEP = 4, SINGLE_CONNECTION_STEP = 5 };
static const char *commands[] = {
    "AT\r\n", "AT+RST\r\n", "ATE0\r\n", "AT+CWMODE=2\r\n",
    "AT+CIPSERVER=0\r\n", "AT+CIPMUX=0\r\n", "AT+CIPMODE=0\r\n",
    "AT+CIPMUX=1\r\n", "AT+CIPDINFO=0\r\n",
    "AT+CIPAP=\"" GUN_WIFI_IP "\"\r\n"
};
#else
static const char *commands[] = {
    "AT\r\n", "ATE0\r\n", "AT+CWMODE=1\r\n", "AT+CIPMUX=0\r\n",
    "AT+CIPMODE=0\r\n", "AT+CIPDINFO=0\r\n"
};
#endif

enum { CONFIG_STEP=sizeof(commands)/sizeof(commands[0]),
       CONNECT_STEP=CONFIG_STEP+1, IDLE_STEP=CONFIG_STEP+2,
       PROMPT_STEP=CONFIG_STEP+3, SENT_STEP=CONFIG_STEP+4 };

static void failed(void)
{
    connected=false; waiting=false; step=0; txlen=remaining=used=0;
#ifdef TARGET_WIFI_SERVER
    server_ready = false;
#endif
    retry_at=clock_ms+2000u;
}
static void send_command(const char *s)
{
    WifiIO_Write((const uint8_t *)s,(unsigned)strlen(s));
    waiting=true; started=clock_ms;
}
void WifiLink_Init(uint32_t now)
{
    WifiIO_Init(); clock_ms=now; failed();
}
bool WifiLink_Connected(void) { return connected; }
#ifdef TARGET_WIFI_SERVER
bool WifiLink_ServerReady(void) { return server_ready; }
#endif
bool WifiLink_Send(const uint8_t *p,unsigned n)
{
    char cmd[40];
    if(!connected || waiting || txlen || !n || n>sizeof(tx)) return false;
    memcpy(tx,p,n); txlen=n;
#ifdef TARGET_WIFI_SERVER
    snprintf(cmd,sizeof(cmd),"AT+CIPSEND=%u,%u\r\n",client_id,n);
#else
    snprintf(cmd,sizeof(cmd),"AT+CIPSEND=%u\r\n",n);
#endif
    step=PROMPT_STEP; send_command(cmd); return true;
}
static void response(void)
{
#ifdef LOG_ESP_REPLIES
    if (line[0] != '\0') {
        UART_Send("[ESP] ");
        UART_Send(line);
        UART_Send("\r\n");
    }
#endif
#ifndef TARGET_WIFI_SERVER
    if (waiting && step == CONFIG_STEP && !strcmp(line, "WIFI DISCONNECT"))
        return;
#endif
#ifdef TARGET_WIFI_SERVER
    unsigned id; char extra;
    if (waiting && step == RESET_ESP_STEP) {
        // The command's OK can arrive before the old TCP links are gone.
        if (!strcmp(line, "ready")) {
            waiting = false;
            step++;
        } else if (!strcmp(line, "ERROR") || !strcmp(line, "FAIL")) {
            failed();
        }
        return;
    }
    if (waiting && step == STOP_SERVER_STEP && !strcmp(line, "ERROR")) {
        // Some AT firmware returns ERROR when there is no server to stop.
        // CIPMUX=0 must still succeed before we change the transfer mode.
        waiting = false;
        step = SINGLE_CONNECTION_STEP;
        return;
    }
    if (waiting && step == STOP_SERVER_STEP && !strcmp(line, "CLOSED"))
        return;
    if(sscanf(line,"%u,CONNECT%c",&id,&extra)==1 && strstr(line,",CONNECT") && step>=CONNECT_STEP) {
        if(!connected) { client_id=id; connected=true; }
        return;
    }
    if(sscanf(line,"%u,CLOSED%c",&id,&extra)==1 && strstr(line,",CLOSED")) {
        if(connected && id==client_id) {
            connected=false; waiting=false; txlen=0; step=IDLE_STEP;
        }
        return;
    }
#endif
    if(!strcmp(line,"CLOSED") || !strcmp(line,"WIFI DISCONNECT") ||
       !strcmp(line,"ready") || !strcmp(line,"ERROR") || !strcmp(line,"FAIL") ||
       !strcmp(line,"SEND FAIL") || !strncmp(line,"busy",4)) { failed(); return; }
    if(waiting && step<IDLE_STEP && !strcmp(line,"OK")) {
        waiting=false; step++;
#ifdef TARGET_WIFI_SERVER
        if (step == IDLE_STEP)
            server_ready = true;
#endif
#ifdef LOG_ESP_REPLIES
        if (step == IDLE_STEP)
            UART_Send("[MCU] TCP SERVER READY\r\n");
#endif
#ifndef TARGET_WIFI_SERVER
        if(step==IDLE_STEP) connected=true;
#endif
    } else if(waiting && step==SENT_STEP && !strcmp(line,"SEND OK")) {
        waiting=false; txlen=0; step=IDLE_STEP;
    }
}
static void feed(uint8_t c)
{
    if(remaining) { if(payload_accept) GunNet_Byte(c); remaining--; return; }
    if(c=='>' && step==PROMPT_STEP && waiting) {
        WifiIO_Write(tx,txlen);
#ifdef LOG_ESP_REPLIES
        if (txlen == sizeof(msg_reset_t) && tx[0] == MSG_START_MARKER && tx[1] == MSG_RESET) {
            UART_Send("[TX] RESET session=");
            UART_SendNum((uint32_t)tx[4] | ((uint32_t)tx[5] << 8));
            UART_Send("\r\n");
        }
#endif
        step=SENT_STEP; started=clock_ms; used=0; return;
    }
    if(c=='\r') return;
    if(c=='\n') { line[used]=0; response(); used=0; return; }
    if(used>=sizeof(line)-1) { failed(); return; }
    line[used++]=(char)c; line[used]=0;
    if(c==':' && !strncmp(line,"+IPD,",5)) {
        unsigned fields[2]={0,0}, index=0, i;
        bool digit=false, valid=true;
        for(i=5;i+1<used;i++) {
            if(line[i]==',' && index==0 && digit) { index=1; digit=false; continue; }
            if(line[i]<'0' || line[i]>'9' || fields[index]>6553u) { valid=false; break; }
            fields[index]=fields[index]*10u+(unsigned)(line[i]-'0'); digit=true;
        }
#ifdef TARGET_WIFI_SERVER
        valid=valid && index==1;
        payload_accept=connected && fields[0]==client_id;
#else
        valid=valid && index==0;
        payload_accept=connected;
#endif
        if(!valid || !digit || fields[index]>65535u) { failed(); return; }
        remaining=fields[index]; used=0;
    }
}
void WifiLink_Poll(uint32_t now)
{
    int c; char cmd[140]; unsigned budget=2048;
    clock_ms=now;
    while(budget-- && (c=WifiIO_Read())!=-1) {
        if(c==-2) {
#ifdef TARGET_WIFI_SERVER
            // ESP boot output can cause a framing error at the AT baud rate.
            if (waiting && step == RESET_ESP_STEP) {
                used = 0;
                continue;
            }
#endif
            failed();
            break;
        }
        feed((uint8_t)c);
    }
    if(waiting) {
        uint32_t timeout=step==CONFIG_STEP?20000u:5000u;
        if((uint32_t)(now-started)>=timeout) failed();
        return;
    }
    if(step==IDLE_STEP || connected || (int32_t)(now-retry_at)<0) return;
    if(step<CONFIG_STEP) send_command(commands[step]);
#ifdef TARGET_WIFI_SERVER
    else if(step==CONFIG_STEP) {
        snprintf(cmd,sizeof(cmd),"AT+CWSAP=\"%s\",\"%s\",5,3\r\n",GUN_WIFI_SSID,GUN_WIFI_PASSWORD);
        send_command(cmd);
    } else if(step==CONNECT_STEP) {
#ifdef LOG_ESP_REPLIES
        UART_Send("[MCU] START TCP SERVER\r\n");
#endif
        snprintf(cmd,sizeof(cmd),"AT+CIPSERVER=1,%u\r\n",GUN_WIFI_PORT); send_command(cmd);
    }
#else
    else if(step==CONFIG_STEP) {
        snprintf(cmd,sizeof(cmd),"AT+CWJAP=\"%s\",\"%s\"\r\n",GUN_WIFI_SSID,GUN_WIFI_PASSWORD);
        send_command(cmd);
    } else if(step==CONNECT_STEP) {
        snprintf(cmd,sizeof(cmd),"AT+CIPSTART=\"TCP\",\"%s\",%u\r\n",GUN_WIFI_IP,GUN_WIFI_PORT);
        send_command(cmd);
    }
#endif
}
