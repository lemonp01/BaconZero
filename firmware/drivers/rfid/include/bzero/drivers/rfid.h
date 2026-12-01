#ifndef BZERO_DRIVERS_RFID_H
#define BZERO_DRIVERS_RFID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    RFID_STATUS_OK = 0,
    RFID_STATUS_FRONTEND_NOT_SELECTED,
    RFID_STATUS_NOT_DETECTED,
    RFID_STATUS_UNSUPPORTED,
    RFID_STATUS_IO_ERROR
} rfid_status_t;

typedef struct {
    const char *label;
    bool frontend_selected;
    bool initialized;
    rfid_status_t last_status;
} rfid_t;

bool rfid_init(rfid_t *dev);
bool rfid_sleep(rfid_t *dev);
rfid_status_t rfid_detect(rfid_t *dev);
rfid_status_t rfid_read(rfid_t *dev, uint8_t *data, size_t max_length, size_t *read_length);
rfid_status_t rfid_write(rfid_t *dev, const uint8_t *data, size_t length);

#endif
