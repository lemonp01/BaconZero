#ifndef BZERO_RFID_RFID_APP_H
#define BZERO_RFID_RFID_APP_H

#include <stdbool.h>

#include "bzero/services/event.h"

bool bzero_rfid_app_init(void);
void bzero_rfid_app_handle_event(const bzero_event_t *event);

#endif
