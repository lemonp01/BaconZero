#pragma once
#include "baconzero/pn532.h"
typedef struct {int sda_pin_,scl_pin_,reset_pin_;bool initialized_;} BoardPn532Transport;
bool board_pn_init(BoardPn532Transport*);
Pn532Transport board_pn_transport(BoardPn532Transport*);
Pn532Clock board_pn_clock(void);
