#pragma once
#include "baconzero/common.h"

/* Receive-only 1 MHz center-frequency steps: 2400 through 2483 MHz.
 * hits[] counts RPD threshold detections, not decoded packets or RSSI. */
#define ACTIVITY_CHANNELS 84
#define ACTIVITY_MAX_SAMPLES 16
#define ACTIVITY_DEFAULT_SAMPLES 8
typedef struct {
    uint8_t hits[ACTIVITY_CHANNELS];
    uint8_t samples;
    bool simulated;
} ActivityScan;
