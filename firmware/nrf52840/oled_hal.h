#pragma once
#include "baconzero/ssd1306.h"
typedef struct {bool initialized_;} BoardOledTransport;
bool board_oled_init(BoardOledTransport*);
OledTransport board_oled_transport(BoardOledTransport*);
