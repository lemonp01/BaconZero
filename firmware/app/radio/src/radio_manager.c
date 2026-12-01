#include "bzero/radio/radio_manager.h"

#include "bzero/services/log.h"

static nrf24_t *select_24g(bzero_radio_manager_t *manager, bzero_radio_24g_slot_t slot) {
    if (manager == 0) {
        return 0;
    }

    return slot == BZERO_RADIO_24G_1 ? manager->radio_24g_1 : manager->radio_24g_2;
}

bool bzero_radio_manager_init(bzero_radio_manager_t *manager,
                              const bzero_radio_manager_config_t *config) {
    if (manager == 0) {
        return false;
    }

    manager->radio_24g_1 = config != 0 ? config->radio_24g_1 : 0;
    manager->radio_24g_2 = config != 0 ? config->radio_24g_2 : 0;
    manager->subghz = config != 0 ? config->subghz : 0;

    bool ok = true;
    if (manager->radio_24g_1 != 0) {
        ok = nrf24_init(manager->radio_24g_1) && ok;
    }
    if (manager->radio_24g_2 != 0) {
        ok = nrf24_init(manager->radio_24g_2) && ok;
    }
    if (manager->subghz != 0) {
        ok = cc1101_init(manager->subghz) && ok;
    }

    manager->initialized = ok;
    bzero_log_info("radio", "manager init %s", ok ? "ok" : "failed");
    return ok;
}

bool bzero_radio_manager_set_24g_channel(bzero_radio_manager_t *manager,
                                         bzero_radio_24g_slot_t slot,
                                         uint8_t channel) {
    nrf24_t *radio = select_24g(manager, slot);
    if (radio == 0 || !manager->initialized) {
        return false;
    }

    return nrf24_set_channel(radio, channel);
}

void bzero_radio_manager_handle_event(bzero_radio_manager_t *manager,
                                      const bzero_event_t *event) {
    if (manager == 0 || event == 0) {
        return;
    }

    bzero_log_debug("radio", "event type=%d target=%d code=%lu", (int)event->type,
                    (int)event->target, (unsigned long)event->code);
}
