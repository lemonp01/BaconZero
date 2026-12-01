#include "bzero/drivers/ir.h"

#include <string.h>

bool ir_init(ir_t *dev, uint16_t carrier_hz) {
    if (dev == 0 || carrier_hz == 0U) {
        return false;
    }

    memset(dev, 0, sizeof(*dev));
    dev->carrier_hz = carrier_hz;
    dev->initialized = true;
    return true;
}

bool ir_capture_reset(ir_t *dev) {
    if (dev == 0 || !dev->initialized) {
        return false;
    }

    dev->capture_count = 0U;
    memset(dev->capture_edges, 0, sizeof(dev->capture_edges));
    return true;
}

bool ir_capture_edge(ir_t *dev, uint16_t duration_us) {
    if (dev == 0 || !dev->initialized || duration_us == 0U ||
        dev->capture_count >= BZERO_IR_MAX_EDGES) {
        return false;
    }

    dev->capture_edges[dev->capture_count++] = duration_us;
    return true;
}

size_t ir_capture_read(const ir_t *dev, uint16_t *durations, size_t max_edges) {
    if (dev == 0 || !dev->initialized || durations == 0 || max_edges == 0U) {
        return 0U;
    }

    size_t count = dev->capture_count < max_edges ? dev->capture_count : max_edges;
    memcpy(durations, dev->capture_edges, count * sizeof(uint16_t));
    return count;
}

bool ir_replay(ir_t *dev, const uint16_t *durations, size_t count, ir_drive_fn_t drive,
               void *context) {
    if (dev == 0 || !dev->initialized || durations == 0 || count == 0U || drive == 0) {
        return false;
    }

    for (size_t i = 0U; i < count; ++i) {
        bool mark = (i % 2U) == 0U;
        if (!drive(mark, durations[i], context)) {
            return false;
        }
    }

    return true;
}
