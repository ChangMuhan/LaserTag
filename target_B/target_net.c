#include "target_net.h"
#include "../gun_A/wifi/wifi_link.h"
#include "../common/protocol.h"
#include <string.h>
/* One record per round shot. Events use the target millisecond clock. */
#define MAX_SHOTS 99
#define MATCH_MS 200u
#define SETTLE_MS 450u
static uint32_t shot_time[MAX_SHOTS+1], arrived[MAX_SHOTS+1], edges[MAX_SHOTS];
static unsigned edge_count;
static const uint16_t seconds[3]={60,45,30};
static const uint8_t bullets[3]={20,12,8};
static TargetView view;
static uint32_t clock_ms, began, last_send, last_heartbeat, last_rx;
static uint16_t current, completed;
static bool hit_event, result_pending, stop_acked, linked;
static uint8_t frame[64], result[11];
static unsigned used;
static bool heartbeat_seen;
static uint32_t peer_heartbeat;
static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static void put16(uint8_t *p,uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void seal(uint8_t *p,unsigned n)
{
    unsigned i; uint8_t sum=0;
    for(i=0;i<n;i++) if(i!=3) sum+=p[i];
    p[3]=(uint8_t)~sum;
}
static bool send_frame(uint8_t kind,const uint8_t *payload,unsigned n)
{
    uint8_t p[64]; p[0]=0xaa;p[1]=kind;p[2]=(uint8_t)n;p[3]=0;
    memcpy(p+4,payload,n);seal(p,n+4);return WifiLink_Send(p,n+4);
}
static void finish(uint8_t reason)
{
    view.state=TARGET_FINISHED;view.reason=reason;last_send=clock_ms-500u;stop_acked=false;
}
static void conclude(bool hit)
{
    msg_result_t m;
    if(hit) { view.score++;hit_event=true; }
    protocol_build_result(&m,view.session,current,hit,view.score);
    memcpy(result,&m,sizeof(m));result_pending=true;completed=current;
    last_send=clock_ms-500u;
    if(view.score>=view.goal) finish(1);
    else if(!view.ammo && completed==view.shots) finish(2);
}
static void message(unsigned n)
{
    uint8_t kind=frame[1];
    if(!protocol_verify_checksum(frame,(uint8_t)n)) return;
    if(kind==MSG_HEARTBEAT && n==8) { heartbeat_seen=true;peer_heartbeat=last_rx=clock_ms;return; }
    if(kind==MSG_ACK && n==7) {
        uint16_t id=u16(frame+5);uint8_t ack=frame[4];
        if(ack==MSG_CONFIG && id==view.session && view.state==TARGET_CONFIGURING) {
            view.state=TARGET_RESETTING;last_send=clock_ms-500u;last_rx=clock_ms;
        } else if(ack==MSG_RESET && id==view.session && view.state==TARGET_RESETTING) {
            view.state=TARGET_RUNNING;began=clock_ms;last_rx=clock_ms;
        } else if(ack==MSG_RESULT && id==completed) { result_pending=false;last_rx=clock_ms; }
        else if(ack==MSG_STOP && id==view.session) { stop_acked=true;last_rx=clock_ms; }
        return;
    }
    if(kind!=MSG_SHOT || n!=10 || u16(frame+4)!=view.session)return;
    {
        uint16_t id=u16(frame+6);
        if(id && id==completed){result_pending=true;last_send=clock_ms-500u;return;}
        if(view.state!=TARGET_RUNNING || !view.ammo || id!=view.shots+1u || id>MAX_SHOTS)return;
        shot_time[id]=clock_ms-u16(frame+8);
        arrived[id]=last_rx=clock_ms;
        view.shots++;
        view.ammo--;
    }

}
void TargetNet_Byte(uint8_t b)
{
    unsigned n;
    if(!used && b!=0xaa) return;
    frame[used++]=b;if(used<4)return;
    n=4u+frame[2];if(n>sizeof(frame)){used=0;return;}
    if(used==n){message(n);used=0;}
}
void TargetNet_Init(uint32_t now)
{
    heartbeat_seen=false;
    memset(&view,0,sizeof(view));view.goal=TARGET_HIT_GOAL;
    current=completed=0;used=0;edge_count=0;hit_event=result_pending=stop_acked=linked=false;
    clock_ms=last_rx=last_send=last_heartbeat=now;WifiLink_Init(now);
}
bool TargetNet_PeerReady(uint32_t now)
{
    return WifiLink_Connected() && heartbeat_seen && now-peer_heartbeat < 5000u;
}
bool TargetNet_Start(uint8_t difficulty,uint32_t now)
{
    uint16_t session;
    if(difficulty>2 || !TargetNet_PeerReady(now) || (view.state!=TARGET_IDLE && view.state!=TARGET_FINISHED))return false;
    session=(uint16_t)(view.session+1u);if(!session)session=1;
    memset(&view,0,sizeof(view));view.session=session;view.goal=TARGET_HIT_GOAL;
    view.difficulty=difficulty;view.ammo=bullets[difficulty];view.state=TARGET_CONFIGURING;
    current=completed=0;edge_count=0;hit_event=result_pending=stop_acked=false;
    clock_ms=began=last_rx=now;last_send=now-500u;return true;
}
void TargetNet_Poll(uint32_t now)
{
    uint8_t p[5];clock_ms=now;WifiLink_Poll(now);
    if(!WifiLink_Connected()) {
        if(linked && view.state!=TARGET_IDLE && view.state!=TARGET_FINISHED)finish(4);
        linked=false;heartbeat_seen=false;used=0;return;
    }
    linked=true;
    if(view.state==TARGET_RUNNING) {
        uint32_t elapsed=now-began;
        if(elapsed>=(uint32_t)seconds[view.difficulty]*1000u)finish(3);
        else if(now-last_rx>=5000u)finish(4);
        else if(!result_pending && completed<view.shots && now-arrived[completed+1u]>=SETTLE_MS){
            unsigned e,j;
            bool hit=false;
            current=completed+1u;
            for(e=0;e<edge_count;e++){
                unsigned best=0;
                uint32_t min_distance=MATCH_MS+1u;
                for(j=current;j<=view.shots;j++){
                    uint32_t delta=edges[e]-shot_time[j];
                    uint32_t distance=delta<=0x7fffffffu?delta:0u-delta;
                    if(distance<min_distance){min_distance=distance;best=j;}
                }
                if(best==current){
                    edges[e--]=edges[--edge_count];
                    hit=true;
                }
            }
            conclude(hit);
        }
    } else if((view.state==TARGET_CONFIGURING || view.state==TARGET_RESETTING) && now-began>=10000u)finish(4);
    if(now-last_send>=500u) {
        bool sent=false;put16(p,view.session);
        if(view.state==TARGET_CONFIGURING) {
            p[2]=view.ammo;put16(p+3,seconds[view.difficulty]);sent=send_frame(MSG_CONFIG,p,5);
        } else if(view.state==TARGET_RESETTING)sent=send_frame(MSG_RESET,p,2);
        else if(result_pending)sent=WifiLink_Send(result,sizeof(result));
        else if(view.state==TARGET_FINISHED && !stop_acked) {
            p[2]=view.reason;sent=send_frame(MSG_STOP,p,3);
        }
        if(sent)last_send=now;
    }
    if(now-last_heartbeat>=1000u) {
        p[0]=(uint8_t)now;p[1]=(uint8_t)(now>>8);p[2]=(uint8_t)(now>>16);p[3]=(uint8_t)(now>>24);
        if(send_frame(MSG_HEARTBEAT,p,4))last_heartbeat=now;
    }
}
void TargetNet_SensorHit(void)
{
    if(view.state!=TARGET_RUNNING)return;
    if(edge_count==MAX_SHOTS){
        memmove(edges,edges+1,(MAX_SHOTS-1u)*sizeof(edges[0]));
        edge_count--;
    }
    edges[edge_count++]=clock_ms;
}
bool TargetNet_TakeHit(void) { bool h=hit_event;hit_event=false;return h; }
TargetView TargetNet_View(uint32_t now)
{
    TargetView v=view;
    if(v.state==TARGET_RUNNING) {
        uint32_t duration=(uint32_t)seconds[v.difficulty]*1000u,elapsed=now-began;
        v.remaining_ms=elapsed<duration?duration-elapsed:0;
    }
    return v;
}
