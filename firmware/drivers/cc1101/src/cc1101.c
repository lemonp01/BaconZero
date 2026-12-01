#include "bzero/drivers/cc1101.h"

#include <string.h>

#include "bzero/platform/time.h"
#include "bzero_config.h"

#define CC1101_READ 0x80U
#define CC1101_BURST 0x40U
#define CC1101_ADDR_MASK 0x3FU

#define CC1101_SRES 0x30U
#define CC1101_SRX 0x34U
#define CC1101_STX 0x35U
#define CC1101_SIDLE 0x36U
#define CC1101_SFRX 0x3AU
#define CC1101_SFTX 0x3BU

#define CC1101_REG_FREQ2 0x0DU
#define CC1101_REG_FREQ1 0x0EU
#define CC1101_REG_FREQ0 0x0FU
#define CC1101_REG_PKTLEN 0x06U
#define CC1101_REG_PKTCTRL0 0x08U

#define CC1101_STATUS_RSSI 0x34U
#define CC1101_STATUS_RXBYTES 0x3BU
#define CC1101_FIFO 0x3FU

static bool cc1101_valid(const cc1101_t *dev) {
    return dev != 0 && dev->spi != 0 && dev->csn_pin != BZERO_GPIO_PIN_UNASSIGNED;
}

static bool cc1101_select(cc1101_t *dev) {
    return bzero_gpio_write(dev->csn_pin, false);
}

static bool cc1101_deselect(cc1101_t *dev) {
    return bzero_gpio_write(dev->csn_pin, true);
}

static bool cc1101_is_status_register(uint8_t reg) {
    return reg >= 0x30U && reg <= 0x3DU;
}

bool cc1101_strobe(cc1101_t *dev, uint8_t strobe) {
    uint8_t rx = 0U;

    if (!cc1101_valid(dev)) {
        return false;
    }

    if (!cc1101_select(dev)) {
        return false;
    }

    bool ok = bzero_spi_transfer(dev->spi, &strobe, &rx, 1U);
    ok = cc1101_deselect(dev) && ok;
    return ok;
}

bool cc1101_read_register(cc1101_t *dev, uint8_t reg, uint8_t *value) {
    uint8_t tx[2];
    uint8_t rx[2] = {0U, 0U};

    if (!cc1101_valid(dev) || value == 0) {
        return false;
    }

    tx[0] = (uint8_t)((reg & CC1101_ADDR_MASK) | CC1101_READ);
    if (cc1101_is_status_register(reg)) {
        tx[0] |= CC1101_BURST;
    }
    tx[1] = 0U;

    if (!cc1101_select(dev)) {
        return false;
    }

    bool ok = bzero_spi_transfer(dev->spi, tx, rx, sizeof(tx));
    ok = cc1101_deselect(dev) && ok;

    if (ok) {
        *value = rx[1];
    }

    return ok;
}

bool cc1101_write_register(cc1101_t *dev, uint8_t reg, uint8_t value) {
    uint8_t tx[2];

    if (!cc1101_valid(dev)) {
        return false;
    }

    tx[0] = reg & CC1101_ADDR_MASK;
    tx[1] = value;

    if (!cc1101_select(dev)) {
        return false;
    }

    bool ok = bzero_spi_transfer(dev->spi, tx, 0, sizeof(tx));
    ok = cc1101_deselect(dev) && ok;
    return ok;
}

bool cc1101_reset(cc1101_t *dev) {
    if (!cc1101_valid(dev)) {
        return false;
    }

    bool ok = bzero_gpio_write(dev->csn_pin, true);
    bzero_delay_us(40U);
    ok = bzero_gpio_write(dev->csn_pin, false) && ok;
    bzero_delay_us(40U);
    ok = bzero_gpio_write(dev->csn_pin, true) && ok;
    bzero_delay_us(40U);
    ok = cc1101_strobe(dev, CC1101_SRES) && ok;
    bzero_delay_ms(1U);
    return ok;
}

bool cc1101_init(cc1101_t *dev) {
    if (!cc1101_valid(dev)) {
        return false;
    }

    if (!bzero_gpio_configure(dev->csn_pin, BZERO_GPIO_OUTPUT_HIGH)) {
        return false;
    }

    if (dev->gdo0_pin != BZERO_GPIO_PIN_UNASSIGNED &&
        !bzero_gpio_configure(dev->gdo0_pin, BZERO_GPIO_INPUT_PULLUP)) {
        return false;
    }

    if (dev->gdo2_pin != BZERO_GPIO_PIN_UNASSIGNED &&
        !bzero_gpio_configure(dev->gdo2_pin, BZERO_GPIO_INPUT_PULLUP)) {
        return false;
    }

    bool ok = cc1101_reset(dev);
    ok = cc1101_write_register(dev, CC1101_REG_PKTLEN, BZERO_CC1101_MAX_PACKET_SIZE) && ok;
    ok = cc1101_write_register(dev, CC1101_REG_PKTCTRL0, 0x05U) && ok;

    if (dev->frequency_hz != 0UL) {
        ok = cc1101_set_frequency(dev, dev->frequency_hz) && ok;
    }

    dev->initialized = ok;
    return ok;
}

bool cc1101_set_frequency(cc1101_t *dev, uint32_t frequency_hz) {
    if (!cc1101_valid(dev) || frequency_hz == 0UL) {
        return false;
    }

    uint64_t freq_reg = ((uint64_t)frequency_hz << 16U) / BZERO_CC1101_XTAL_HZ;

    bool ok = cc1101_write_register(dev, CC1101_REG_FREQ2, (uint8_t)((freq_reg >> 16U) & 0xFFU));
    ok = cc1101_write_register(dev, CC1101_REG_FREQ1, (uint8_t)((freq_reg >> 8U) & 0xFFU)) && ok;
    ok = cc1101_write_register(dev, CC1101_REG_FREQ0, (uint8_t)(freq_reg & 0xFFU)) && ok;

    if (ok) {
        dev->frequency_hz = frequency_hz;
    }

    return ok;
}

bool cc1101_send(cc1101_t *dev, const uint8_t *data, size_t length) {
    uint8_t tx[1U + BZERO_CC1101_MAX_PACKET_SIZE];

    if (!cc1101_valid(dev) || !dev->initialized || data == 0 || length == 0U ||
        length > BZERO_CC1101_MAX_PACKET_SIZE) {
        return false;
    }

    bool ok = cc1101_strobe(dev, CC1101_SIDLE);
    ok = cc1101_strobe(dev, CC1101_SFTX) && ok;

    tx[0] = CC1101_FIFO | CC1101_BURST;
    memcpy(&tx[1], data, length);

    if (!cc1101_select(dev)) {
        return false;
    }

    ok = bzero_spi_transfer(dev->spi, tx, 0, length + 1U) && ok;
    ok = cc1101_deselect(dev) && ok;
    ok = cc1101_strobe(dev, CC1101_STX) && ok;
    return ok;
}

int cc1101_receive(cc1101_t *dev, uint8_t *data, size_t max_length) {
    uint8_t available = 0U;
    uint8_t tx[1U + BZERO_CC1101_MAX_PACKET_SIZE];
    uint8_t rx[1U + BZERO_CC1101_MAX_PACKET_SIZE];

    if (!cc1101_valid(dev) || !dev->initialized || data == 0 || max_length == 0U) {
        return -1;
    }

    if (!cc1101_read_register(dev, CC1101_STATUS_RXBYTES, &available)) {
        return -1;
    }

    available &= 0x7FU;
    if (available == 0U) {
        return 0;
    }

    if (available > max_length) {
        available = (uint8_t)max_length;
    }

    memset(tx, 0, sizeof(tx));
    tx[0] = CC1101_FIFO | CC1101_READ | CC1101_BURST;

    if (!cc1101_select(dev)) {
        return -1;
    }

    bool ok = bzero_spi_transfer(dev->spi, tx, rx, (size_t)available + 1U);
    ok = cc1101_deselect(dev) && ok;

    if (!ok) {
        return -1;
    }

    memcpy(data, &rx[1], available);
    return available;
}

int16_t cc1101_get_rssi(cc1101_t *dev) {
    uint8_t raw = 0U;

    if (!cc1101_read_register(dev, CC1101_STATUS_RSSI, &raw)) {
        return INT16_MIN;
    }

    int16_t signed_raw = raw >= 128U ? (int16_t)raw - 256 : (int16_t)raw;
    return (int16_t)((signed_raw / 2) - 74);
}
