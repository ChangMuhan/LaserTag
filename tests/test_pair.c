#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gun_A/wifi/gun_net.h"
#include "target_B/target_net.h"
void GunNet_Byte(uint8_t b);
static uint8_t to_gun[8192],to_target[8192];
static unsigned ng,nt;static uint32_t now;static bool online=true;
static bool drop_result,drop_ready;
void GunLink_Init(uint32_t t){(void)t;}
void GunLink_Poll(uint32_t t){(void)t;}
bool GunLink_Connected(void){return online;}
bool GunLink_Send(const uint8_t *p,unsigned n){assert(nt+n<sizeof(to_target));memcpy(to_target+nt,p,n);nt+=n;return true;}
void WifiLink_Init(uint32_t t){(void)t;}
void WifiLink_Poll(uint32_t t){(void)t;}
bool WifiLink_Connected(void){return online;}
bool WifiLink_Send(const uint8_t *p,unsigned n){
 if(p[1]==2&&drop_result){drop_result=false;return true;}
 if(p[1]==1&&drop_ready){drop_ready=false;return true;}
 assert(ng+n<sizeof(to_gun));memcpy(to_gun+ng,p,n);ng+=n;return true;
}
static void advance(unsigned ms){unsigned t,i,n;uint8_t copy[8192];
 for(t=0;t<ms;t+=10){now+=10;GunNet_Poll(now);TargetNet_Poll(now);
 n=ng;memcpy(copy,to_gun,n);ng=0;for(i=0;i<n;i++)GunNet_Byte(copy[i]);
 n=nt;memcpy(copy,to_target,n);nt=0;for(i=0;i<n;i++)TargetNet_Byte(copy[i]);}
}
static void start(unsigned difficulty){assert(TargetNet_Start((uint8_t)difficulty,now));advance(100);assert(TargetNet_View(now).state==TARGET_RUNNING);assert(GunNet_TakeReset());assert(GunNet_ResetAmmo()==(difficulty==0?10:difficulty==1?12:8));}
static void shot(bool hit){unsigned wait;assert(GunNet_RequestShot(now));for(wait=0;wait<2000;wait+=10){advance(10);if(GunNet_TakeFire())break;}assert(wait<2000);assert(!GunNet_TakeFire());if(hit)TargetNet_SensorHit();advance(hit?800:1800);}
int main(void){unsigned i;TargetView v;GunNet_Init(0);TargetNet_Init(0);start(0);
 shot(true);assert(TargetNet_View(now).score==1);
 start(0);v=TargetNet_View(now);assert(v.score==0&&v.shots==0&&v.ammo==10&&v.remaining_ms>59000);
 drop_ready=true;shot(true);assert(TargetNet_View(now).shots==1);assert(TargetNet_View(now).score==1);
 drop_result=true;shot(true);assert(TargetNet_View(now).score==2);
 for(i=2;i<6;i++)shot(true);advance(1000);v=TargetNet_View(now);assert(v.state==TARGET_FINISHED&&v.reason==1&&v.score==6&&v.shots==6);assert(!GunNet_RequestShot(now));
 start(2);for(i=0;i<8;i++)shot(false);advance(1000);v=TargetNet_View(now);assert(v.reason==2&&v.shots==8&&v.score==0);assert(!GunNet_RequestShot(now));
 start(1);advance(46000);assert(TargetNet_View(now).reason==3);assert(!GunNet_RequestShot(now));
 start(0);online=false;advance(20);assert(TargetNet_View(now).reason==4);assert(!GunNet_RequestShot(now));online=true;advance(50);assert(!GunNet_RequestShot(now));start(2);
 /* Last bullet hits goal: last-shot result must win over empty-ammo stop. */
 shot(false);shot(false);for(i=0;i<6;i++)shot(true);advance(1000);v=TargetNet_View(now);assert(v.reason==1&&v.ammo==0&&v.shots==8&&v.score==6);
 puts("paired gun/target tests passed");return 0;}
