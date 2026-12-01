#include "bzero/app.h"

#include "bzero/infrared/infrared_app.h"
#include "bzero/power/power_manager.h"
#include "bzero/rfid/rfid_app.h"
#include "bzero/services/log.h"
#include "bzero/ui/ui.h"

bool bzero_app_init(bzero_app_t *app, const bzero_radio_manager_config_t *radio_config) {
    if (app == 0) {
        return false;
    }

    bzero_event_queue_init(&app->events);

    bool ok = bzero_ui_init();
    ok = bzero_radio_manager_init(&app->radios, radio_config) && ok;
    ok = bzero_infrared_app_init() && ok;
    ok = bzero_rfid_app_init() && ok;
    ok = bzero_power_manager_init() && ok;

    app->initialized = ok;
    if (ok) {
        bzero_log_info("app", "BaconZero Stage 1 scaffold initialized");
        bzero_event_t boot_event = {
            .type = BZERO_EVENT_BOOT,
            .source = BZERO_SUBSYSTEM_SYSTEM,
            .target = BZERO_SUBSYSTEM_UI,
            .code = 0U,
            .data = 0U,
        };
        (void)bzero_event_push(&app->events, &boot_event);
    }

    return ok;
}

bool bzero_app_post_event(bzero_app_t *app, const bzero_event_t *event) {
    if (app == 0 || event == 0 || !app->initialized) {
        return false;
    }

    return bzero_event_push(&app->events, event);
}

void bzero_app_run_once(bzero_app_t *app) {
    bzero_event_t event;

    if (app == 0 || !app->initialized) {
        return;
    }

    if (!bzero_event_pop(&app->events, &event)) {
        bzero_power_manager_idle();
        return;
    }

    switch (event.target) {
    case BZERO_SUBSYSTEM_UI:
        bzero_ui_handle_event(&event);
        break;
    case BZERO_SUBSYSTEM_RADIO_24G_1:
    case BZERO_SUBSYSTEM_RADIO_24G_2:
    case BZERO_SUBSYSTEM_RADIO_SUBGHZ:
        bzero_radio_manager_handle_event(&app->radios, &event);
        break;
    case BZERO_SUBSYSTEM_INFRARED:
        bzero_infrared_app_handle_event(&event);
        break;
    case BZERO_SUBSYSTEM_RFID:
        bzero_rfid_app_handle_event(&event);
        break;
    case BZERO_SUBSYSTEM_POWER:
        bzero_power_manager_handle_event(&event);
        break;
    default:
        break;
    }
}
