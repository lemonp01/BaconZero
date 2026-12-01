#ifndef BZERO_DRIVERS_NRF24_H
#define BZERO_DRIVERS_NRF24_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bzero/platform/gpio.h"
#include "bzero/platform/spi.h"

typedef struct {
    const char *label;
    bzero_spi_device_t *spi;
    bzero_gpio_pin_t ce_pin;
    bzero_gpio_pin_t csn_pin;
    bzero_gpio_pin_t irq_pin;
    uint8_t address_width;
    uint8_t payload_size;
    uint8_t channel;
    bool initialized;
    bool rx_mode;
} nrf24_t;

bool nrf24_init(nrf24_t *dev);
bool nrf24_power_down(nrf24_t *dev);
bool nrf24_set_channel(nrf24_t *dev, uint8_t channel);
bool nrf24_set_address(nrf24_t *dev, const uint8_t *address);
bool nrf24_send(nrf24_t *dev, const uint8_t *data, size_t length);
int nrf24_receive(nrf24_t *dev, uint8_t *data, size_t max_length);

bool nrf24_read_register(nrf24_t *dev, uint8_t reg, uint8_t *value);
bool nrf24_write_register(nrf24_t *dev, uint8_t reg, uint8_t value);
bool nrf24_read_register_bytes(nrf24_t *dev, uint8_t reg, uint8_t *data, size_t length);
bool nrf24_write_register_bytes(nrf24_t *dev, uint8_t reg, const uint8_t *data, size_t length);

#endif
