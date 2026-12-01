#ifndef BZERO_UI_UI_H
#define BZERO_UI_UI_H

#include <stdbool.h>

#include "bzero/services/event.h"

bool bzero_ui_init(void);
void bzero_ui_handle_event(const bzero_event_t *event);

#endif
