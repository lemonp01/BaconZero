#include "bzero/power/power_manager.h"

#include "bzero/services/log.h"

bool bzero_power_manager_init(void) {
    bzero_log_info("power", "idle hook ready");
    return true;
}

void bzero_power_manager_idle(void) {
}

void bzero_power_manager_handle_event(const bzero_event_t *event) {
    if (event == 0) {
        return;
    }

    bzero_log_debug("power", "event type=%d code=%lu", (int)event->type,
                    (unsigned long)event->code);
}
