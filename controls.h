#ifndef TARGET_CONTROLS_H
#define TARGET_CONTROLS_H
#include <stdbool.h>
#include <stdint.h>
void Controls_Init(void);
/* True on a debounced press of the PD1 reset button. */
bool Controls_Poll(uint32_t now);
#endif
