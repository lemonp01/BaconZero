#include "bzero/drivers/nrf24.h"

#include <string.h>

#include "bzero/platform/time.h"
#include "bzero_config.h"

#define NRF24_CMD_R_REGISTER 0x00U
#define NRF24_CMD_W_REGISTER 0x20U
#define NRF24_CMD_R_RX_PAYLOAD 0x61U
#define NRF24_CMD_W_TX_PAYLOAD 0xA0U
#define NRF24_CMD_FLUSH_TX 0xE1U
#define NRF24_CMD_FLUSH_RX 0xE2U
#define NRF24_CMD_NOP 0xFFU

#define NRF24_REGISTER_MASK 0x1FU

#define NRF24_REG_CONFIG 0x00U
#define NRF24_REG_EN_AA 0x01U
#define NRF24_REG_EN_RXADDR 0x02U
#define NRF24_REG_SETUP_AW 0x03U
#define NRF24_REG_RF_CH 0x05U
#define NRF24_REG_RF_SETUP 0x06U
#define NRF24_REG_STATUS 0x07U
#define NRF24_REG_RX_ADDR_P0 0x0AU
#define NRF24_REG_TX_ADDR 0x10U
#define NRF24_REG_RX_PW_P0 0x11U

#define NRF24_CONFIG_PRIM_RX 0x01U
#define NRF24_CONFIG_PWR_UP 0x02U
#define NRF24_CONFIG_EN_CRC 0x08U

#define NRF24_STATUS_RX_DR 0x40U
#define NRF24_STATUS_TX_DS 0x20U
#define NRF24_STATUS_MAX_RT 0x10U

static bool nrf24_valid(const nrf24_t *dev) {
    return dev != 0 && dev->spi != 0 && dev->ce_pin != BZERO_GPIO_PIN_UNASSIGNED &&
           dev->csn_pin != BZERO_GPIO_PIN_UNASSIGNED;
}

static bool nrf24_select(nrf24_t *dev) {
    return bzero_gpio_write(dev->csn_pin, false);
}

static bool nrf24_deselect(nrf24_t *dev) {
    return bzero_gpio_write(dev->csn_pin, true);
}

static bool nrf24_command(nrf24_t *dev, uint8_t command) {
    uint8_t rx = 0U;

    if (!nrf24_select(dev)) {
        return false;
    }

    bool ok = bzero_spi_transfer(dev->spi, &command, &rx, 1U);
    ok = nrf24_deselect(dev) && ok;
    return ok;
}

bool nrf24_read_register_bytes(nrf24_t *dev, uint8_t reg, uint8_t *data, size_t length) {
    uint8_t tx[1U + BZERO_NRF24_MAX_PAYLOAD_SIZE];
    uint8_t rx[1U + BZERO_NRF24_MAX_PAYLOAD_SIZE];

    if (!nrf24_valid(dev) || data == 0 || length == 0U ||
        length > BZERO_NRF24_MAX_PAYLOAD_SIZE) {
        return false;
    }

    memset(tx, NRF24_CMD_NOP, sizeof(tx));
    tx[0] = NRF24_CMD_R_REGISTER | (reg & NRF24_REGISTER_MASK);

    if (!nrf24_select(dev)) {
        return false;
    }

    bool ok = bzero_spi_transfer(dev->spi, tx, rx, length + 1U);
    ok = nrf24_deselect(dev) && ok;

    if (ok) {
        memcpy(data, &rx[1], length);
    }

    return ok;
}

bool nrf24_write_register_bytes(nrf24_t *dev, uint8_t reg, const uint8_t *data, size_t length) {
    uint8_t tx[1U + BZERO_NRF24_MAX_PAYLOAD_SIZE];

    if (!nrf24_valid(dev) || data == 0 || length == 0U ||
        length > BZERO_NRF24_MAX_PAYLOAD_SIZE) {
        return false;
    }

    tx[0] = NRF24_CMD_W_REGISTER | (reg & NRF24_REGISTER_MASK);
    memcpy(&tx[1], data, length);

    if (!nrf24_select(dev)) {
        return false;
    }

    bool ok = bzero_spi_transfer(dev->spi, tx, 0, length + 1U);
    ok = nrf24_deselect(dev) && ok;
    return ok;
}

bool nrf24_read_register(nrf24_t *dev, uint8_t reg, uint8_t *value) {
    return nrf24_read_register_bytes(dev, reg, value, 1U);
}

bool nrf24_write_register(nrf24_t *dev, uint8_t reg, uint8_t value) {
    return nrf24_write_register_bytes(dev, reg, &value, 1U);
}

bool nrf24_init(nrf24_t *dev) {
    if (!nrf24_valid(dev)) {
        return false;
    }

    if (dev->address_width == 0U) {
        dev->address_width = BZERO_NRF24_DEFAULT_ADDRESS_WIDTH;
    }

    if (dev->payload_size == 0U) {
        dev->payload_size = BZERO_NRF24_DEFAULT_PAYLOAD_SIZE;
    }

    if (dev->address_width < 3U || dev->address_width > 5U ||
        dev->payload_size > BZERO_NRF24_MAX_PAYLOAD_SIZE) {
        return false;
    }

    if (!bzero_gpio_configure(dev->ce_pin, BZERO_GPIO_OUTPUT_LOW) ||
        !bzero_gpio_configure(dev->csn_pin, BZERO_GPIO_OUTPUT_HIGH)) {
        return false;
    }

    if (dev->irq_pin != BZERO_GPIO_PIN_UNASSIGNED &&
        !bzero_gpio_configure(dev->irq_pin, BZERO_GPIO_INPUT_PULLUP)) {
        return false;
    }

    bzero_delay_ms(5U);

    uint8_t setup_aw = (uint8_t)(dev->address_width - 2U);
    bool ok = true;
    ok = nrf24_write_register(dev, NRF24_REG_CONFIG, NRF24_CONFIG_EN_CRC) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_EN_AA, 0x01U) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_EN_RXADDR, 0x01U) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_SETUP_AW, setup_aw) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_RF_CH, dev->channel) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_RF_SETUP, 0x06U) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_RX_PW_P0, dev->payload_size) && ok;
    ok = nrf24_write_register(dev, NRF24_REG_STATUS,
                              NRF24_STATUS_RX_DR | NRF24_STATUS_TX_DS | NRF24_STATUS_MAX_RT) &&
         ok;
    ok = nrf24_command(dev, NRF24_CMD_FLUSH_RX) && ok;
    ok = nrf24_command(dev, NRF24_CMD_FLUSH_TX) && ok;

    dev->initialized = ok;
    dev->rx_mode = false;
    return ok;
}

bool nrf24_power_down(nrf24_t *dev) {
    if (!nrf24_valid(dev) || !dev->initialized) {
        return false;
    }

    bool ok = bzero_gpio_write(dev->ce_pin, false);
    ok = nrf24_write_register(dev, NRF24_REG_CONFIG, NRF24_CONFIG_EN_CRC) && ok;
    dev->rx_mode = false;
    return ok;
}

bool nrf24_set_channel(nrf24_t *dev, uint8_t channel) {
    if (!nrf24_valid(dev) || channel > 125U) {
        return false;
    }

    bool ok = nrf24_write_register(dev, NRF24_REG_RF_CH, channel);
    if (ok) {
        dev->channel = channel;
    }

    return ok;
}

bool nrf24_set_address(nrf24_t *dev, const uint8_t *address) {
    if (!nrf24_valid(dev) || address == 0 || dev->address_width < 3U ||
        dev->address_width > 5U) {
        return false;
    }

    bool ok = nrf24_write_register_bytes(dev, NRF24_REG_TX_ADDR, address, dev->address_width);
    ok = nrf24_write_register_bytes(dev, NRF24_REG_RX_ADDR_P0, address, dev->address_width) && ok;
    return ok;
}

bool nrf24_send(nrf24_t *dev, const uint8_t *data, size_t length) {
    uint8_t tx[1U + BZERO_NRF24_MAX_PAYLOAD_SIZE];

    if (!nrf24_valid(dev) || !dev->initialized || data == 0 || length == 0U ||
        length > BZERO_NRF24_MAX_PAYLOAD_SIZE) {
        return false;
    }

    bool ok = bzero_gpio_write(dev->ce_pin, false);
    ok = nrf24_write_register(dev, NRF24_REG_CONFIG, NRF24_CONFIG_PWR_UP | NRF24_CONFIG_EN_CRC) &&
         ok;
    ok = nrf24_command(dev, NRF24_CMD_FLUSH_TX) && ok;

    tx[0] = NRF24_CMD_W_TX_PAYLOAD;
    memcpy(&tx[1], data, length);

    if (!nrf24_select(dev)) {
        return false;
    }

    ok = bzero_spi_transfer(dev->spi, tx, 0, length + 1U) && ok;
    ok = nrf24_deselect(dev) && ok;

    if (ok) {
        ok = bzero_gpio_write(dev->ce_pin, true) && ok;
        bzero_delay_us(15U);
        ok = bzero_gpio_write(dev->ce_pin, false) && ok;
        dev->rx_mode = false;
    }

    return ok;
}

int nrf24_receive(nrf24_t *dev, uint8_t *data, size_t max_length) {
    uint8_t tx[1U + BZERO_NRF24_MAX_PAYLOAD_SIZE];
    uint8_t rx[1U + BZERO_NRF24_MAX_PAYLOAD_SIZE];

    if (!nrf24_valid(dev) || !dev->initialized || data == 0 ||
        max_length < dev->payload_size || dev->payload_size == 0U) {
        return -1;
    }

    bool ok = nrf24_write_register(dev, NRF24_REG_CONFIG,
                                   NRF24_CONFIG_PWR_UP | NRF24_CONFIG_EN_CRC |
                                       NRF24_CONFIG_PRIM_RX);
    ok = bzero_gpio_write(dev->ce_pin, true) && ok;
    if (!ok) {
        return -1;
    }

    memset(tx, NRF24_CMD_NOP, sizeof(tx));
    tx[0] = NRF24_CMD_R_RX_PAYLOAD;

    if (!nrf24_select(dev)) {
        return -1;
    }

    ok = bzero_spi_transfer(dev->spi, tx, rx, dev->payload_size + 1U);
    ok = nrf24_deselect(dev) && ok;

    if (!ok) {
        return -1;
    }

    memcpy(data, &rx[1], dev->payload_size);
    (void)nrf24_write_register(dev, NRF24_REG_STATUS, NRF24_STATUS_RX_DR);
    dev->rx_mode = true;
    return (int)dev->payload_size;
}
