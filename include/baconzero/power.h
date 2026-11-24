#pragma once
#include "baconzero/common.h"
typedef enum { BatteryLevel_unknown, BatteryLevel_normal, BatteryLevel_low, BatteryLevel_critical } BatteryLevel;

typedef struct { bool valid; uint16_t millivolts; uint8_t percent; BatteryLevel level; } BatteryState;
typedef struct { BatteryState state_; BatteryLevel last_level_; } PowerMonitor;
/* Zero-initialize. Display estimate only: critical 3350/3450 mV; low 3550/3650. */
BatteryState power_update(PowerMonitor *self, uint16_t millivolts);
const char *battery_level_name(BatteryLevel level);
