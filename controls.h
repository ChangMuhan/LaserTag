#ifndef TARGET_CONTROLS_H
#define TARGET_CONTROLS_H
#include <stdint.h>
void Controls_Init(void);
/* bit0 previous PC4, bit1 next PC5, bit2 confirm PE0; debounced press edges. */
unsigned Controls_Poll(uint32_t now);
#endif
