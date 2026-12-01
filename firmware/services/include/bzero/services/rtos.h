#ifndef BZERO_SERVICES_RTOS_H
#define BZERO_SERVICES_RTOS_H

#include <stdint.h>

typedef void (*bzero_task_fn_t)(void *context);

typedef struct {
    const char *name;
    bzero_task_fn_t entry;
    void *context;
    uint16_t stack_words;
    uint8_t priority;
} bzero_task_definition_t;

#endif
