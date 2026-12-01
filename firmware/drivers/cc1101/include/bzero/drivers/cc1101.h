#ifndef BZERO_DRIVERS_CC1101_H
#define BZERO_DRIVERS_CC1101_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bzero/platform/gpio.h"
#include "bzero/platform/spi.h"

typedef struct {
    const char *label;
    bzero_spi_device_t *spi;
    bzero_gpio_pin_t csn_pin;
    bzero_gpio_pin_t gdo0_pin;
    bzero_gpio_pin_t gdo2_pin;
    uint32_t frequency_hz;
    bool initialized;
} cc1101_t;

bool cc1101_init(cc1101_t *dev);
bool cc1101_reset(cc1101_t *dev);
bool cc1101_set_frequency(cc1101_t *dev, uint32_t frequency_hz);
bool cc1101_send(cc1101_t *dev, const uint8_t *data, size_t length);
int cc1101_receive(cc1101_t *dev, uint8_t *data, size_t max_length);
int16_t cc1101_get_rssi(cc1101_t *dev);

bool cc1101_read_register(cc1101_t *dev, uint8_t reg, uint8_t *value);
bool cc1101_write_register(cc1101_t *dev, uint8_t reg, uint8_t value);
bool cc1101_strobe(cc1101_t *dev, uint8_t strobe);

#endif
