#include "bzero/platform/time.h"

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#define CORTEX_DEMCR (*(volatile uint32_t *)0xE000EDFCUL)
#define CORTEX_DWT_CTRL (*(volatile uint32_t *)0xE0001000UL)
#define CORTEX_DWT_CYCCNT (*(volatile uint32_t *)0xE0001004UL)

static void cycle_counter_enable(void) {
    CORTEX_DEMCR |= 1UL << 24U;
    CORTEX_DWT_CYCCNT = 0U;
    CORTEX_DWT_CTRL |= 1UL;
}

void bzero_delay_us(uint32_t delay_us) {
    static bool counter_ready;
    if (!counter_ready) {
        cycle_counter_enable();
        counter_ready = true;
    }

    uint32_t cycles = delay_us * (configCPU_CLOCK_HZ / 1000000UL);
    uint32_t start = CORTEX_DWT_CYCCNT;
    while ((uint32_t)(CORTEX_DWT_CYCCNT - start) < cycles) {
    }
}

void bzero_delay_ms(uint32_t delay_ms) {
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        return;
    }

    while (delay_ms-- > 0U) {
        bzero_delay_us(1000U);
    }
}

uint32_t bzero_millis(void) {
    if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) {
        return 0U;
    }

    return (uint32_t)(((uint64_t)xTaskGetTickCount() * 1000ULL) / configTICK_RATE_HZ);
}
