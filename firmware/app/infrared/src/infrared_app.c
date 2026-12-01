#include "bzero/infrared/infrared_app.h"

#include "bzero/services/log.h"

bool bzero_infrared_app_init(void) {
    bzero_log_info("ir-app", "infrared app boundary ready");
    return true;
}

void bzero_infrared_app_handle_event(const bzero_event_t *event) {
    if (event == 0) {
        return;
    }

    bzero_log_debug("ir-app", "event type=%d code=%lu", (int)event->type,
                    (unsigned long)event->code);
}
