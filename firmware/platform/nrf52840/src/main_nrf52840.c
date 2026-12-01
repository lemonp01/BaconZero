#include <stdbool.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"

#include "bzero/app.h"
#include "bzero/platform/gpio.h"
#include "bzero/platform/nrf52840/board.h"

static bzero_app_t app;

static void fatal_stop(void) {
    __asm volatile("cpsid i" ::: "memory");
    for (;;) {
        __asm volatile("wfe");
    }
}

static void app_task(void *context) {
    (void)context;

    if (!bzero_app_init(&app, NULL)) {
        fatal_stop();
    }

    for (;;) {
        bzero_app_run_once(&app);
        vTaskDelay(pdMS_TO_TICKS(10U));
    }
}

static void status_task(void *context) {
    (void)context;
    bool led_on = false;

    for (;;) {
        led_on = !led_on;
        (void)bzero_gpio_write(BZERO_BOARD_STATUS_LED_PIN,
                               led_on == BZERO_BOARD_STATUS_LED_ACTIVE_HIGH);
        vTaskDelay(pdMS_TO_TICKS(10000U));
    }
}

int main(void) {
    if (!bzero_gpio_configure(BZERO_BOARD_STATUS_LED_PIN, BZERO_GPIO_OUTPUT_LOW)) {
        fatal_stop();
    }

    BaseType_t app_created = xTaskCreate(app_task, "app", 384U, NULL, 2U, NULL);
    BaseType_t status_created = xTaskCreate(status_task, "status", 192U, NULL, 1U, NULL);
    if (app_created != pdPASS || status_created != pdPASS) {
        fatal_stop();
    }

    vTaskStartScheduler();
    fatal_stop();
}

void vApplicationIdleHook(void) {
    __asm volatile("wfe");
}

void vApplicationMallocFailedHook(void) {
    fatal_stop();
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name) {
    (void)task;
    (void)task_name;
    fatal_stop();
}

void bzero_freertos_assert(const char *file, uint32_t line) {
    (void)file;
    (void)line;
    fatal_stop();
}
