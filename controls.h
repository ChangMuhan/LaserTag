#ifndef TARGET_CONTROLS_H
#define TARGET_CONTROLS_H
#include <stdint.h>
typedef enum { CONTROLS_NONE, CONTROLS_PD1, CONTROLS_SW1 } Controls_ResetSource;
void Controls_Init(void);
Controls_ResetSource Controls_Poll(uint32_t now);
#endif
