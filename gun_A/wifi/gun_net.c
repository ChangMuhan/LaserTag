#include "gun_net.h"
#include "wifi_link.h"
#include "../../common/protocol.h"
#include <string.h>
/* Compatible legacy ARM/READY/RESULT wire format; STOP=7 is session-scoped. */
static uint8_t frame[64],ack[9];static unsigned used,acklen;
static uint16_t session,shot;static uint32_t since,clock_ms,last_rx;
static uint16_t config_session;static uint8_t config_ammo=10;
static bool shot_notice;static uint32_t shot_sent,heartbeat_sent;
static unsigned phase,attempts;static bool active,fire,reset,was_connected;
static uint16_t read16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static void stop(void){active=false;fire=false;phase=0;shot_notice=false;}
static void make_ack(uint8_t type,uint16_t id){unsigned i;uint8_t sum=0;ack[0]=0xaa;ack[1]=MSG_ACK;ack[2]=3;ack[3]=0;ack[4]=type;ack[5]=(uint8_t)id;ack[6]=(uint8_t)(id>>8);for(i=0;i<7;i++)if(i!=3)sum+=ack[i];ack[3]=(uint8_t)~sum;acklen=7;}
static void message(unsigned n){
 uint8_t type=frame[1];
 if(!protocol_verify_checksum(frame,(uint8_t)n))return;
 if(type==MSG_CONFIG&&n==9){uint16_t s=read16(frame+4);
  if(!s||!frame[6]||frame[6]>99||!read16(frame+7))return;
  if(session && s!=session && (uint16_t)(s-session)>=32768u)return;
  if(s!=session){config_session=s;config_ammo=frame[6];}
  make_ack(type,s);last_rx=clock_ms;return;}
 if(type==MSG_RESET&&n==6){uint16_t s=read16(frame+4);if(!s)return;
  if(session && s!=session && (uint16_t)(s-session)>=32768u)return;
  if(s!=session){session=s;shot=0;phase=0;fire=false;shot_notice=false;active=true;reset=true;}
  last_rx=clock_ms;make_ack(type,s);return;}
 if(type==MSG_HEARTBEAT&&n==8){last_rx=clock_ms;return;}
 if(n<6||read16(frame+4)!=session)return;
 if(type==MSG_STOP&&n==7){last_rx=clock_ms;stop();make_ack(type,session);return;}
 if(type==MSG_READY&&n==8&&read16(frame+6)==shot&&phase==1&&active){last_rx=clock_ms;phase=2;since=clock_ms;fire=true;return;}
 if(type==MSG_RESULT&&n==11&&read16(frame+6)==shot&&phase==2&&frame[8]<=1){last_rx=clock_ms;phase=0;shot_notice=false;make_ack(type,shot);return;}
 /* Re-ACK retransmitted result without firing or applying it twice. */
 if(type==MSG_RESULT&&n==11&&read16(frame+6)==shot&&phase==0&&frame[8]<=1){last_rx=clock_ms;make_ack(type,shot);}
}
void GunNet_Byte(uint8_t b){unsigned n;if(!used&&b!=0xaa)return;frame[used++]=b;if(used<4)return;n=4u+frame[2];if(n>sizeof(frame)){used=0;return;}if(used==n){message(n);used=0;}}
void GunNet_Init(uint32_t now){used=acklen=0;session=shot=0;phase=0;active=fire=reset=was_connected=false;clock_ms=last_rx=now;config_session=0;config_ammo=10;shot_notice=false;heartbeat_sent=now;WifiLink_Init(now);}
static bool arm(void){msg_arm_t m;protocol_build_arm(&m,session,shot);return WifiLink_Send((const uint8_t*)&m,sizeof(m));}
bool GunNet_RequestShot(uint32_t now){if(!active||phase||acklen||!WifiLink_Connected()||shot==65535u)return false;shot++;if(!arm()){shot--;return false;}phase=1;attempts=1;since=now;return true;}
void GunNet_Poll(uint32_t now){bool connected;clock_ms=now;WifiLink_Poll(now);connected=WifiLink_Connected();
 if(!connected){stop();used=acklen=0;reset=false;}else if(!was_connected){last_rx=now;}
 was_connected=connected;
 if(acklen&&WifiLink_Send(ack,acklen))acklen=0;
 if(shot_notice && phase==2 && now-shot_sent>=300u){msg_arm_t m;unsigned i;uint8_t sum=0;uint8_t *p=(uint8_t*)&m;
  protocol_build_arm(&m,session,shot);m.header.msg_type=MSG_SHOT;
  for(i=0;i<sizeof(m);i++)if(i!=3)sum+=p[i];m.header.checksum=(uint8_t)~sum;
  if(WifiLink_Send(p,sizeof(m)))shot_sent=now;}
 if(connected && now-heartbeat_sent>=1000u){uint8_t p[8]={0xaa,5,4,0,0,0,0,0};unsigned i;uint8_t sum=0;
  for(i=0;i<4;i++)p[4+i]=(uint8_t)(now>>(i*8u));for(i=0;i<8;i++)if(i!=3)sum+=p[i];p[3]=(uint8_t)~sum;
  if(WifiLink_Send(p,8))heartbeat_sent=now;}
 if(active&&(uint32_t)(now-last_rx)>=5000u)stop();
 if(phase==1&&(uint32_t)(now-since)>=1000u){if(attempts>=3){stop();}else if(arm()){attempts++;since=now;}}
 if(phase==2&&(uint32_t)(now-since)>=3000u)stop();
}
bool GunNet_TakeFire(void){bool f=fire&&active;fire=false;if(f){shot_notice=true;shot_sent=clock_ms-300u;}return f;}
uint8_t GunNet_ResetAmmo(void){return config_session==session?config_ammo:10;}
bool GunNet_TakeReset(void){bool r=reset;reset=false;return r;}
bool GunNet_CanReload(void){return active&&phase==0;}
const char *GunNet_Status(void){if(!WifiLink_Connected())return "WIFI CONNECTING";if(!active)return "WAIT NEW GAME";if(phase==1)return "WAIT READY";if(phase==2)return "WAIT RESULT";return "ONLINE";}
