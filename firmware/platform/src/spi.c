#include "bzero/platform/spi.h"

bool bzero_spi_transfer(bzero_spi_device_t *device,
                        const uint8_t *tx,
                        uint8_t *rx,
                        size_t length) {
    if (device == 0 || device->transfer == 0 || length == 0U) {
        return false;
    }

    return device->transfer(device->context, tx, rx, length);
}
