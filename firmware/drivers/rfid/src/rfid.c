#include "bzero/drivers/rfid.h"

static rfid_status_t rfid_set_status(rfid_t *dev, rfid_status_t status) {
    if (dev != 0) {
        dev->last_status = status;
    }
    return status;
}

bool rfid_init(rfid_t *dev) {
    if (dev == 0) {
        return false;
    }

    dev->initialized = dev->frontend_selected;
    dev->last_status = dev->frontend_selected ? RFID_STATUS_OK : RFID_STATUS_FRONTEND_NOT_SELECTED;
    return dev->initialized;
}

bool rfid_sleep(rfid_t *dev) {
    return dev != 0 && dev->initialized;
}

rfid_status_t rfid_detect(rfid_t *dev) {
    if (dev == 0 || !dev->frontend_selected) {
        return rfid_set_status(dev, RFID_STATUS_FRONTEND_NOT_SELECTED);
    }

    if (!dev->initialized) {
        return rfid_set_status(dev, RFID_STATUS_IO_ERROR);
    }

    return rfid_set_status(dev, RFID_STATUS_NOT_DETECTED);
}

rfid_status_t rfid_read(rfid_t *dev, uint8_t *data, size_t max_length, size_t *read_length) {
    if (read_length != 0) {
        *read_length = 0U;
    }

    if (data == 0 || max_length == 0U) {
        return rfid_set_status(dev, RFID_STATUS_IO_ERROR);
    }

    if (dev == 0 || !dev->frontend_selected) {
        return rfid_set_status(dev, RFID_STATUS_FRONTEND_NOT_SELECTED);
    }

    return rfid_set_status(dev, RFID_STATUS_NOT_DETECTED);
}

rfid_status_t rfid_write(rfid_t *dev, const uint8_t *data, size_t length) {
    if (data == 0 || length == 0U) {
        return rfid_set_status(dev, RFID_STATUS_IO_ERROR);
    }

    if (dev == 0 || !dev->frontend_selected) {
        return rfid_set_status(dev, RFID_STATUS_FRONTEND_NOT_SELECTED);
    }

    return rfid_set_status(dev, RFID_STATUS_UNSUPPORTED);
}
