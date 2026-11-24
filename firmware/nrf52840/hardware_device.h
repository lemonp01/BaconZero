#pragma once
#include "baconzero/device.h"
#include "spi_hal.h"
#include "pn532_hal.h"
typedef struct {
 Device device;
 BoardCc1101Transport cc_bus_;BoardNrf24Transport nrf_bus0_,nrf_bus1_;
 Cc1101 cc_;Nrf24 nrf0_,nrf1_;BoardPn532Transport nfc_bus_;Pn532 nfc_;
 bool ir_ready_,sleeping_;uint32_t frequency_;uint8_t channels_[2],addresses_[2][5];
} HardwareDevice;
void hardware_device_init(HardwareDevice*);
void hardware_probe(HardwareDevice*);
