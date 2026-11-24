#pragma once
#include "baconzero/command_extension.h"
/* Keep this state alive for as long as the Application uses its extension. */
typedef struct {unsigned calls;} MyApp;
CommandExtension my_app_init(MyApp *state);
