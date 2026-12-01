#ifndef BZERO_DRIVERS_IR_H
#define BZERO_DRIVERS_IR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bzero_config.h"

typedef bool (*ir_drive_fn_t)(bool mark, uint16_t duration_us, void *context);

typedef struct {
    uint16_t carrier_hz;
    uint16_t capture_edges[BZERO_IR_MAX_EDGES];
    size_t capture_count;
    bool initialized;
} ir_t;

bool ir_init(ir_t *dev, uint16_t carrier_hz);
bool ir_capture_reset(ir_t *dev);
bool ir_capture_edge(ir_t *dev, uint16_t duration_us);
size_t ir_capture_read(const ir_t *dev, uint16_t *durations, size_t max_edges);
bool ir_replay(ir_t *dev, const uint16_t *durations, size_t count, ir_drive_fn_t drive,
               void *context);

#endif
