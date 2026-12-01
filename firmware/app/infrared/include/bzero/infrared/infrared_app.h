#ifndef BZERO_INFRARED_INFRARED_APP_H
#define BZERO_INFRARED_INFRARED_APP_H

#include <stdbool.h>

#include "bzero/services/event.h"

bool bzero_infrared_app_init(void);
void bzero_infrared_app_handle_event(const bzero_event_t *event);

#endif
