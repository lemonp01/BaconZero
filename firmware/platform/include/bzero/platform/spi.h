#ifndef BZERO_PLATFORM_SPI_H
#define BZERO_PLATFORM_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef bool (*bzero_spi_transfer_fn)(void *context,
                                      const uint8_t *tx,
                                      uint8_t *rx,
                                      size_t length);

typedef struct {
    const char *name;
    void *context;
    bzero_spi_transfer_fn transfer;
} bzero_spi_device_t;

bool bzero_spi_transfer(bzero_spi_device_t *device,
                        const uint8_t *tx,
                        uint8_t *rx,
                        size_t length);

#endif
