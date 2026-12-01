#include "bzero/ui/ui.h"

#include "bzero/services/log.h"

bool bzero_ui_init(void) {
    bzero_log_info("ui", "serial UI placeholder ready");
    return true;
}

void bzero_ui_handle_event(const bzero_event_t *event) {
    if (event == 0) {
        return;
    }

    bzero_log_debug("ui", "event type=%d code=%lu", (int)event->type,
                    (unsigned long)event->code);
}
