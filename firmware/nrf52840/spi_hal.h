#pragma once
#include "baconzero/cc1101.h"
#include "baconzero/nrf24.h"
typedef struct {int cs_;} BoardCc1101Transport;
typedef struct {int cs_,ce_;} BoardNrf24Transport;
bool board_spi_init(void);
Cc1101Transport board_cc_transport(BoardCc1101Transport*);
Nrf24Transport board_nrf_transport(BoardNrf24Transport*);
