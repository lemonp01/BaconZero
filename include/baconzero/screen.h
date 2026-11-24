#pragma once
#include "baconzero/common.h"

#define SCREEN_COLUMNS 21
#define SCREEN_ROWS 8
typedef struct {char lines[SCREEN_ROWS][SCREEN_COLUMNS+1];} Screen;
void screen_set(Screen*,size_t row,const char *text);
typedef struct {void *context;bool (*show)(void*,const Screen*);} Display;
static inline bool display_show(Display *display,const Screen *screen){return display->show(display->context,screen);}
