#include "target_net.h"
#include "wifi_link.h"
#include "protocol.h"
#include <string.h>
#ifdef PART_TM4C123GH6PM
#include "driverlib/sysctl.h"
#endif
/* CONFIG=8: session:u16, ammo:u8, seconds:u16. SHOT=9: session:u16, shot:u16.
 * One pending optical window. ARM reserves, SHOT confirms actual emission.
 */
static const uint16_t seconds[3]={60,45,30};
static const uint8_t bullets[3]={20,12,8};
#define HIT_WINDOW_MS 1500u
#define HIT_BEFORE_READY_MS 80u
static TargetView view;
/* Keep the last issued round across the board's external RESET. Store both
 * halves in one aligned word before CONFIG can reach the gun. */
#ifdef __TI_COMPILER_VERSION__
#pragma NOINIT(session_record)
#endif
static volatile uint32_t session_record;
static uint32_t clock_ms, began, opened, last_send, last_heartbeat, last_rx;
static uint32_t recent_hit_at;
static uint16_t current, completed;
static bool pending, emitted, sensed, hit_event, result_pending, stop_acked, linked;
static bool config_session_checked;
static bool recent_hit;
static uint8_t frame[64], result[11];
static unsigned used;
static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static void put16(uint8_t *p,uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void advance_session(void)
{
    uint16_t session = (uint16_t)(view.session + 1u);
    if (!session)
        session = 1;
    view.session = session;
    session_record = ((uint32_t)(uint16_t)~session << 16) | session;
}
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
    view.state=TARGET_FINISHED;view.reason=reason;pending=false;last_send=clock_ms-500u;stop_acked=false;
    recent_hit = false;
}
static void conclude(bool hit)
{
    msg_result_t m;
    if(hit) { view.score++;hit_event=true; }
    protocol_build_result(&m,view.session,current,hit,view.score);
    memcpy(result,&m,sizeof(m));result_pending=true;completed=current;
    pending=false;last_send=clock_ms-500u;
    if(!view.ammo) finish(2);
}
static void message(unsigned n)
{
    uint8_t kind=frame[1];
    if(!protocol_verify_checksum(frame,(uint8_t)n)) return;
    if(kind==MSG_HEARTBEAT && n==8) { last_rx=clock_ms;return; }
    if(kind==MSG_ACK && n==7) {
        uint16_t id=u16(frame+5);uint8_t ack=frame[4];
        if(ack==MSG_CONFIG && id==view.session && view.state==TARGET_CONFIGURING) {
            /* Legacy guns ACK CONFIG for their current session too, but
             * RESET activates a round only when its session is newer. */
            if (!config_session_checked) {
                config_session_checked = true;
                advance_session();
            } else {
                view.state = TARGET_RESETTING;
            }
            last_send=clock_ms-500u;last_rx=clock_ms;
        } else if(ack==MSG_RESET && id==view.session && view.state==TARGET_RESETTING) {
            view.state=TARGET_RUNNING;began=clock_ms;last_rx=clock_ms;
        } else if(ack==MSG_RESULT && id==completed) { result_pending=false;last_rx=clock_ms; }
        else if(ack==MSG_STOP && id==view.session) { stop_acked=true;last_rx=clock_ms; }
        return;
    }
    if(n!=8 || u16(frame+4)!=view.session) return;
    if(kind==MSG_ARM) {
        uint16_t id=u16(frame+6);
        if(id==completed && completed) { result_pending=true;last_send=clock_ms-500u;return; }
        if(view.state!=TARGET_RUNNING) return;
        last_rx=clock_ms;
        if(pending && id==current) {
            if(!emitted) (void)send_frame(MSG_READY,frame+4,4);
            return;
        }
        if(pending || result_pending || !view.ammo || id!=(uint16_t)(completed+1u)) return;
        /* Open only after READY has been accepted by the transport queue. */
        if(send_frame(MSG_READY,frame+4,4)) {
            current=id;pending=true;emitted=false;opened=clock_ms;
            sensed = recent_hit && opened - recent_hit_at <= HIT_BEFORE_READY_MS;
            recent_hit = false;
        }
    } else if(kind==MSG_SHOT && pending && u16(frame+6)==current && view.state==TARGET_RUNNING) {
        last_rx=clock_ms;
        if(!emitted) { emitted=true;view.shots++;view.ammo--; }
        if(sensed) conclude(true);
    } else if(kind==MSG_SHOT && u16(frame+6)==completed && completed) {
        result_pending=true;last_send=clock_ms-500u;last_rx=clock_ms;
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
    uint32_t record = session_record;
#ifdef PART_TM4C123GH6PM
    uint32_t cause = SysCtlResetCauseGet();
    SysCtlResetCauseClear(cause);
    if (cause & (SYSCTL_CAUSE_POR | SYSCTL_CAUSE_BOR)) {
        session_record = 0;
        record = 0;
    }
#endif
    memset(&view,0,sizeof(view));
    if ((uint16_t)(record >> 16) == (uint16_t)~record)
        view.session = (uint16_t)record;
    current=completed=0;used=0;pending=emitted=sensed=hit_event=result_pending=stop_acked=linked=false;
    recent_hit = false;
    clock_ms=last_rx=last_send=last_heartbeat=now;WifiLink_Init(now);
}
void TargetNet_ClearRound(void)
{
    uint16_t session = view.session;
    memset(&view,0,sizeof(view));view.session=session;
    current=completed=0;pending=emitted=sensed=hit_event=result_pending=stop_acked=false;
    recent_hit = false;
}
bool TargetNet_Start(uint8_t difficulty,uint32_t now)
{
    if(difficulty>2 || !WifiLink_Connected() || (view.state!=TARGET_IDLE && view.state!=TARGET_FINISHED))return false;
    TargetNet_ClearRound();
    advance_session();
    config_session_checked = false;
    view.difficulty=difficulty;view.ammo=bullets[difficulty];view.state=TARGET_CONFIGURING;
    clock_ms=began=last_rx=now;last_send=now-500u;return true;
}
void TargetNet_Poll(uint32_t now)
{
    uint8_t p[5];clock_ms=now;WifiLink_Poll(now);
    if(!WifiLink_Connected()) {
        if(linked && view.state!=TARGET_IDLE && view.state!=TARGET_FINISHED)finish(4);
        linked=false;used=0;return;
    }
    linked=true;
    if(view.state==TARGET_RUNNING) {
        uint32_t elapsed=now-began;
        if(elapsed>=(uint32_t)seconds[view.difficulty]*1000u)finish(3);
        else if(now-last_rx>=5000u)finish(4);
        else if(pending && now-opened>=HIT_WINDOW_MS) {
            if(emitted)conclude(false);else finish(4);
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
void TargetNet_SensorHit(uint32_t observed_at)
{
    if (view.state != TARGET_RUNNING ||
        observed_at - began >= (uint32_t)seconds[view.difficulty] * 1000u)
        return;

    if (pending) {
        if (observed_at - opened < HIT_WINDOW_MS ||
            opened - observed_at <= HIT_BEFORE_READY_MS) {
            sensed = true;
            if (emitted)
                conclude(true);
        }
    } else if (!result_pending) {
        /* Allow a fresh optical edge just before ARM/READY is processed. */
        recent_hit_at = observed_at;
        recent_hit = true;
    }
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
