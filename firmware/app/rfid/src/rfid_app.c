#include "bzero/rfid/rfid_app.h"

#include "bzero/services/log.h"

bool bzero_rfid_app_init(void) {
    bzero_log_info("rfid-app", "rfid frontend boundary ready");
    return true;
}

void bzero_rfid_app_handle_event(const bzero_event_t *event) {
    if (event == 0) {
        return;
    }

    bzero_log_debug("rfid-app", "event type=%d code=%lu", (int)event->type,
                    (unsigned long)event->code);
}
