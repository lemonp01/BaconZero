#ifndef BZERO_PLATFORM_HOST_SPI_EMULATOR_H
#define BZERO_PLATFORM_HOST_SPI_EMULATOR_H

#include <stddef.h>
#include <stdint.h>

#include "bzero_config.h"
#include "bzero/platform/spi.h"

typedef struct {
    uint8_t registers[0x20];
    uint8_t tx_fifo[BZERO_NRF24_MAX_PAYLOAD_SIZE];
    uint8_t rx_fifo[BZERO_NRF24_MAX_PAYLOAD_SIZE];
    size_t tx_length;
    size_t rx_length;
} bzero_host_nrf24_emulator_t;

typedef struct {
    uint8_t registers[0x40];
    uint8_t tx_fifo[BZERO_CC1101_MAX_PACKET_SIZE];
    uint8_t rx_fifo[BZERO_CC1101_MAX_PACKET_SIZE];
    size_t tx_length;
    size_t rx_length;
    uint8_t marcstate;
} bzero_host_cc1101_emulator_t;

void bzero_host_nrf24_emulator_init(bzero_host_nrf24_emulator_t *emulator,
                                    bzero_spi_device_t *device,
                                    const char *name);

void bzero_host_nrf24_emulator_load_rx(bzero_host_nrf24_emulator_t *emulator,
                                       const uint8_t *payload,
                                       size_t length);

void bzero_host_cc1101_emulator_init(bzero_host_cc1101_emulator_t *emulator,
                                     bzero_spi_device_t *device,
                                     const char *name);

void bzero_host_cc1101_emulator_load_rx(bzero_host_cc1101_emulator_t *emulator,
                                        const uint8_t *payload,
                                        size_t length);

#endif
