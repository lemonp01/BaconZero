#ifndef BZERO_APP_H
#define BZERO_APP_H

#include <stdbool.h>

#include "bzero/radio/radio_manager.h"
#include "bzero/services/event.h"

typedef struct {
    bzero_event_queue_t events;
    bzero_radio_manager_t radios;
    bool initialized;
} bzero_app_t;

bool bzero_app_init(bzero_app_t *app, const bzero_radio_manager_config_t *radio_config);
bool bzero_app_post_event(bzero_app_t *app, const bzero_event_t *event);
void bzero_app_run_once(bzero_app_t *app);

#endif
