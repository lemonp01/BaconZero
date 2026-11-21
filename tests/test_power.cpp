#include "baconzero/power.hpp"

#include <cstdlib>
#include <iostream>

using namespace baconzero;

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition "\n"; \
    std::exit(1); } } while (false)

int main() {
    PowerMonitor monitor;
    CHECK(!monitor.state().valid && monitor.state().level == BatteryLevel::unknown);
    CHECK(!monitor.update(0).valid);
    CHECK(!monitor.update(2499).valid);
    CHECK(!monitor.update(4351).valid);
    CHECK(monitor.update(4200).percent == 100);
    CHECK(monitor.update(4300).percent == 100);
    CHECK(monitor.update(3750).percent == 50);
    CHECK(monitor.update(3300).percent == 0);
    CHECK(monitor.state().level == BatteryLevel::critical);
    CHECK(monitor.update(3400).level == BatteryLevel::critical);
    // Invalid samples do not erase hysteresis history.
    CHECK(monitor.update(65535).level == BatteryLevel::unknown);
    CHECK(monitor.update(3449).level == BatteryLevel::critical);
    CHECK(monitor.update(3450).level == BatteryLevel::low);
    CHECK(monitor.update(3600).level == BatteryLevel::low);
    CHECK(monitor.update(3650).level == BatteryLevel::normal);
    CHECK(monitor.update(3600).level == BatteryLevel::normal);
    CHECK(monitor.update(3550).level == BatteryLevel::low);
    CHECK(monitor.update(3350).level == BatteryLevel::critical);
    CHECK(monitor.update(3700).level == BatteryLevel::normal);

    monitor.reset();
    unsigned previous = 0;
    for (unsigned mv = 2500; mv <= 4350; ++mv) {
        const auto state = monitor.update(static_cast<std::uint16_t>(mv));
        CHECK(state.valid && state.millivolts == mv && state.percent <= 100);
        CHECK(state.percent >= previous);
        previous = state.percent;
    }
    std::cout << "power tests passed\n";
}
