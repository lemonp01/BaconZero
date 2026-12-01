#ifndef BZERO_SERVICES_EVENT_H
#define BZERO_SERVICES_EVENT_H

#include <stdbool.h>
#include <stdint.h>

#include "bzero_config.h"

typedef enum {
    BZERO_EVENT_NONE = 0,
    BZERO_EVENT_BOOT,
    BZERO_EVENT_UI_INPUT,
    BZERO_EVENT_RADIO_IRQ,
    BZERO_EVENT_IR_CAPTURE_READY,
    BZERO_EVENT_RFID_DETECTED,
    BZERO_EVENT_POWER_IDLE_REQUEST,
    BZERO_EVENT_ERROR
} bzero_event_type_t;

typedef enum {
    BZERO_SUBSYSTEM_SYSTEM = 0,
    BZERO_SUBSYSTEM_UI,
    BZERO_SUBSYSTEM_RADIO_24G_1,
    BZERO_SUBSYSTEM_RADIO_24G_2,
    BZERO_SUBSYSTEM_RADIO_SUBGHZ,
    BZERO_SUBSYSTEM_INFRARED,
    BZERO_SUBSYSTEM_RFID,
    BZERO_SUBSYSTEM_POWER
} bzero_subsystem_t;

typedef struct {
    bzero_event_type_t type;
    bzero_subsystem_t source;
    bzero_subsystem_t target;
    uint32_t code;
    uintptr_t data;
} bzero_event_t;

typedef struct {
    bzero_event_t items[BZERO_EVENT_QUEUE_CAPACITY];
    uint8_t head;
    uint8_t tail;
    uint8_t count;
} bzero_event_queue_t;

void bzero_event_queue_init(bzero_event_queue_t *queue);
bool bzero_event_push(bzero_event_queue_t *queue, const bzero_event_t *event);
bool bzero_event_pop(bzero_event_queue_t *queue, bzero_event_t *event);
bool bzero_event_queue_empty(const bzero_event_queue_t *queue);
bool bzero_event_queue_full(const bzero_event_queue_t *queue);

#endif
