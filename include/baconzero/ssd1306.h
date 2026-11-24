#pragma once
#include "baconzero/common.h"
#include "baconzero/screen.h"

typedef struct {void *context;bool (*write)(void*,const uint8_t*,size_t);} OledTransport;
typedef struct {OledTransport bus_;bool ready_;uint8_t pixels_[1024];} Ssd1306;
void ssd1306_init(Ssd1306*,OledTransport);
bool ssd1306_begin(Ssd1306*);
bool ssd1306_show(Ssd1306*,const Screen*);
Display ssd1306_display(Ssd1306*);
