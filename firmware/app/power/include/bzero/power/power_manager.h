#ifndef BZERO_POWER_POWER_MANAGER_H
#define BZERO_POWER_POWER_MANAGER_H

#include <stdbool.h>

#include "bzero/services/event.h"

bool bzero_power_manager_init(void);
void bzero_power_manager_idle(void);
void bzero_power_manager_handle_event(const bzero_event_t *event);

#endif
