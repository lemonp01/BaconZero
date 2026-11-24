#pragma once
#include "baconzero/common.h"
#include "baconzero/command_extension.h"
#include "baconzero/power.h"

#define APPLICATION_MAX_LINE 192
typedef struct {Device *device_;PowerMonitor power_;CommandExtension *extension_;} Application;
/* extension may be NULL; otherwise execute is required and help is optional. */
void application_init(Application*,Device*,CommandExtension*);
bool application_execute(Application*,const char *line,Output*);
