#ifndef TARGET_NET_H
#define TARGET_NET_H
#include <stdint.h>
#define TARGET_HIT_GOAL 6u
#include <stdbool.h>
typedef enum { TARGET_IDLE, TARGET_CONFIGURING, TARGET_RESETTING, TARGET_RUNNING, TARGET_FINISHED } TargetState;
typedef struct {
    uint16_t session, score, shots;
    uint8_t difficulty, ammo, goal, reason;
    uint32_t remaining_ms;
    TargetState state;
} TargetView;
void TargetNet_Init(uint32_t now);
void TargetNet_Poll(uint32_t now);
/* Return to idle, preserving the connection and last session number. */
void TargetNet_ClearRound(void);
/* Begin a new session while idle or after the previous round ends. */
bool TargetNet_Start(uint8_t difficulty,uint32_t now);
void TargetNet_SensorHit(void);
bool TargetNet_TakeHit(void);
TargetView TargetNet_View(uint32_t now);
void TargetNet_Byte(uint8_t byte);
#endif
