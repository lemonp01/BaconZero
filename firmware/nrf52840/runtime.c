#include "nrf.h"

extern const uint32_t __isr_vector[];
extern void baconzero_main(void);

void baconzero_start(void) {
    SCB->VTOR = (uint32_t)(uintptr_t)__isr_vector;
    __DSB();
    __ISB();
    baconzero_main();
    __disable_irq();
    for (;;) __WFE();
}
