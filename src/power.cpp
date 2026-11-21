#include "baconzero/power.hpp"

#include <array>
#include <cstddef>

namespace baconzero {
namespace {
struct Point { std::uint16_t millivolts; std::uint8_t percent; };
// Deliberately approximate reference curve. Cell chemistry, age, temperature,
// charge/discharge current and board drop all affect the voltage relationship.
// Replace/calibrate these points against the selected battery before relying
// on the display. No claim of measured capacity accuracy is made.
constexpr std::array<Point, 8> curve{{
    {3300, 0}, {3500, 10}, {3600, 20}, {3700, 40},
    {3800, 60}, {3900, 70}, {4000, 80}, {4200, 100},
}};

std::uint8_t estimate(std::uint16_t mv) noexcept {
    if (mv <= curve.front().millivolts) return curve.front().percent;
    if (mv >= curve.back().millivolts) return curve.back().percent;
    for (std::size_t i = 1; i < curve.size(); ++i) {
        if (mv <= curve[i].millivolts) {
            const auto& lo = curve[i - 1];
            const auto& hi = curve[i];
            return static_cast<std::uint8_t>(lo.percent +
                (static_cast<std::uint32_t>(mv - lo.millivolts) * (hi.percent - lo.percent)) /
                (hi.millivolts - lo.millivolts));
        }
    }
    return 100;
}
} // namespace

BatteryState PowerMonitor::update(std::uint16_t millivolts) noexcept {
    state_ = {false, millivolts, 0, BatteryLevel::unknown};
    if (millivolts < 2500 || millivolts > 4350) return state_;

    auto level = BatteryLevel::normal;
    if (millivolts <= 3350 ||
        (last_level_ == BatteryLevel::critical && millivolts < 3450)) {
        level = BatteryLevel::critical;
    } else if (millivolts <= 3550 ||
               ((last_level_ == BatteryLevel::low || last_level_ == BatteryLevel::critical) &&
                millivolts < 3650)) {
        level = BatteryLevel::low;
    }
    state_ = {true, millivolts, estimate(millivolts), level};
    last_level_ = level;
    return state_;
}

const char* battery_level_name(BatteryLevel level) noexcept {
    switch (level) {
    case BatteryLevel::unknown: return "unknown";
    case BatteryLevel::normal: return "normal";
    case BatteryLevel::low: return "low";
    case BatteryLevel::critical: return "critical";
    }
    return "unknown";
}
} // namespace baconzero
