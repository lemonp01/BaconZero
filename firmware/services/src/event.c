#include "bzero/services/event.h"

#include <string.h>

void bzero_event_queue_init(bzero_event_queue_t *queue) {
    if (queue == 0) {
        return;
    }

    memset(queue, 0, sizeof(*queue));
}

bool bzero_event_queue_empty(const bzero_event_queue_t *queue) {
    return queue == 0 || queue->count == 0U;
}

bool bzero_event_queue_full(const bzero_event_queue_t *queue) {
    return queue != 0 && queue->count >= BZERO_EVENT_QUEUE_CAPACITY;
}

bool bzero_event_push(bzero_event_queue_t *queue, const bzero_event_t *event) {
    if (queue == 0 || event == 0 || bzero_event_queue_full(queue)) {
        return false;
    }

    queue->items[queue->tail] = *event;
    queue->tail = (uint8_t)((queue->tail + 1U) % BZERO_EVENT_QUEUE_CAPACITY);
    queue->count++;
    return true;
}

bool bzero_event_pop(bzero_event_queue_t *queue, bzero_event_t *event) {
    if (queue == 0 || event == 0 || bzero_event_queue_empty(queue)) {
        return false;
    }

    *event = queue->items[queue->head];
    queue->head = (uint8_t)((queue->head + 1U) % BZERO_EVENT_QUEUE_CAPACITY);
    queue->count--;
    return true;
}
