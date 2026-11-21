#pragma once

#include <cstdint>

namespace baconzero {

enum class BatteryLevel { unknown, normal, low, critical };

struct BatteryState {
    bool valid{};
    std::uint16_t millivolts{};
    std::uint8_t percent{};
    BatteryLevel level{BatteryLevel::unknown};
};

// Display-only estimate for a 4.2 V single-cell Li-ion battery at rest. This is
// not a fuel gauge, charging controller, or battery protection mechanism. A
// calibrated divider/ADC and independent protected battery/charger are required.
class PowerMonitor {
public:
    // Readings outside 2500..4350 mV are marked unknown (never shown as 0%).
    // Critical: <=3350 mV, recovers at >=3450 mV.
    // Low: <=3550 mV, recovers at >=3650 mV.
    BatteryState update(std::uint16_t millivolts) noexcept;
    BatteryState state() const noexcept { return state_; }
    void reset() noexcept { state_ = {}; last_level_ = BatteryLevel::unknown; }

private:
    BatteryState state_{};
    BatteryLevel last_level_{BatteryLevel::unknown};
};

const char* battery_level_name(BatteryLevel level) noexcept;

} // namespace baconzero
