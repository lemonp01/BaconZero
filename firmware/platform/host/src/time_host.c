#include "bzero/platform/time.h"

#include <time.h>

static uint32_t g_elapsed_ms;

void bzero_delay_us(uint32_t delay_us) {
    g_elapsed_ms += delay_us / 1000U;
}

void bzero_delay_ms(uint32_t delay_ms) {
    g_elapsed_ms += delay_ms;
}

uint32_t bzero_millis(void) {
    return g_elapsed_ms;
}
