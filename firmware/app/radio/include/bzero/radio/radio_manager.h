#ifndef BZERO_RADIO_RADIO_MANAGER_H
#define BZERO_RADIO_RADIO_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#include "bzero/drivers/cc1101.h"
#include "bzero/drivers/nrf24.h"
#include "bzero/services/event.h"

typedef enum {
    BZERO_RADIO_24G_1 = 0,
    BZERO_RADIO_24G_2
} bzero_radio_24g_slot_t;

typedef struct {
    nrf24_t *radio_24g_1;
    nrf24_t *radio_24g_2;
    cc1101_t *subghz;
} bzero_radio_manager_config_t;

typedef struct {
    nrf24_t *radio_24g_1;
    nrf24_t *radio_24g_2;
    cc1101_t *subghz;
    bool initialized;
} bzero_radio_manager_t;

bool bzero_radio_manager_init(bzero_radio_manager_t *manager,
                              const bzero_radio_manager_config_t *config);
bool bzero_radio_manager_set_24g_channel(bzero_radio_manager_t *manager,
                                         bzero_radio_24g_slot_t slot,
                                         uint8_t channel);
void bzero_radio_manager_handle_event(bzero_radio_manager_t *manager,
                                      const bzero_event_t *event);

#endif
