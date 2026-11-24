#include "test_support.h"
#include "baconzero/power.h"

int main(void) {
    PowerMonitor monitor={0};
    CHECK(!monitor.state_.valid && monitor.state_.level == BatteryLevel_unknown);
    CHECK(!power_update(&monitor,0).valid);
    CHECK(!power_update(&monitor,2499).valid);
    CHECK(!power_update(&monitor,4351).valid);
    CHECK(power_update(&monitor,4200).percent == 100);
    CHECK(power_update(&monitor,4300).percent == 100);
    CHECK(power_update(&monitor,3750).percent == 50);
    CHECK(power_update(&monitor,3300).percent == 0);
    CHECK(monitor.state_.level == BatteryLevel_critical);
    CHECK(power_update(&monitor,3400).level == BatteryLevel_critical);
    // Invalid samples do not erase hysteresis history.
    CHECK(power_update(&monitor,65535).level == BatteryLevel_unknown);
    CHECK(power_update(&monitor,3449).level == BatteryLevel_critical);
    CHECK(power_update(&monitor,3450).level == BatteryLevel_low);
    CHECK(power_update(&monitor,3600).level == BatteryLevel_low);
    CHECK(power_update(&monitor,3650).level == BatteryLevel_normal);
    CHECK(power_update(&monitor,3600).level == BatteryLevel_normal);
    CHECK(power_update(&monitor,3550).level == BatteryLevel_low);
    CHECK(power_update(&monitor,3350).level == BatteryLevel_critical);
    CHECK(power_update(&monitor,3700).level == BatteryLevel_normal);

    monitor=(PowerMonitor){0};
    unsigned previous = 0;
    for (unsigned mv = 2500; mv <= 4350; ++mv) {
        const BatteryState state = power_update(&monitor,(uint16_t)(mv));
        CHECK(state.valid && state.millivolts == mv && state.percent <= 100);
        CHECK(state.percent >= previous);
        previous = state.percent;
    }
    printf("power tests passed\n");
}
