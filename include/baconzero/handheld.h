#pragma once
#include "baconzero/common.h"
#include "baconzero/application.h"
#include "baconzero/buttons.h"
#include "baconzero/screen.h"
typedef enum { View_menu, View_result, View_confirm, View_channel } View;

typedef struct {
 Device *device_;Application *application_;Display display_;Screen screen_;
 View view_;unsigned menu_,selection_,scroll_,log_row_,log_col_;
 char log_[32][SCREEN_COLUMNS+1];bool log_truncated_;Output *mirror_;
 unsigned channel_radio_,channel_value_;const char *pending_;char learned_command_[64];
} Handheld;
void handheld_init(Handheld*,Device*,Application*,Display);
void handheld_begin(Handheld*);
void handheld_handle(Handheld*,ButtonEvent);
void handheld_command(Handheld*,const char *line,Output *mirror);
