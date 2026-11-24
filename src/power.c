#include "baconzero/power.h"

typedef struct { uint16_t millivolts; uint8_t percent; } Point;
// Deliberately approximate reference curve. Cell chemistry, age, temperature,
// charge/discharge current and board drop all affect the voltage relationship.
// Replace/calibrate these points against the selected battery before relying
// on the display. No claim of measured capacity accuracy is made.
static const Point curve[]={
    {3300, 0}, {3500, 10}, {3600, 20}, {3700, 40},
    {3800, 60}, {3900, 70}, {4000, 80}, {4200, 100},
};

static uint8_t estimate(uint16_t mv)  {
    if (mv <= curve[0].millivolts) return curve[0].percent;
    if (mv >= curve[7].millivolts) return curve[7].percent;
    for (size_t i = 1; i < BZ_COUNT(curve); ++i) {
        if (mv <= curve[i].millivolts) {
            const Point lo = curve[i-1];
            const Point hi = curve[i];
            return (uint8_t)(lo.percent +
                ((uint32_t)(mv - lo.millivolts) * (hi.percent - lo.percent)) /
                (hi.millivolts - lo.millivolts));
        }
    }
    return 100;
}

BatteryState power_update(PowerMonitor *self, uint16_t millivolts) {
    self->state_ = (BatteryState){false, millivolts, 0, BatteryLevel_unknown};
    if (millivolts < 2500 || millivolts > 4350) return self->state_;

    BatteryLevel level = BatteryLevel_normal;
    if (millivolts <= 3350 ||
        (self->last_level_ == BatteryLevel_critical && millivolts < 3450)) {
        level = BatteryLevel_critical;
    } else if (millivolts <= 3550 ||
               ((self->last_level_ == BatteryLevel_low || self->last_level_ == BatteryLevel_critical) &&
                millivolts < 3650)) {
        level = BatteryLevel_low;
    }
    self->state_ = (BatteryState){true, millivolts, estimate(millivolts), level};
    self->last_level_ = level;
    return self->state_;
}

const char* battery_level_name(BatteryLevel level)  {
    switch (level) {
    case BatteryLevel_unknown: return "unknown";
    case BatteryLevel_normal: return "normal";
    case BatteryLevel_low: return "low";
    case BatteryLevel_critical: return "critical";
    }
    return "unknown";
}
