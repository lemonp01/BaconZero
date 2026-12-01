#include "bzero/platform/host/spi_emulator.h"

#include <string.h>

#define NRF24_CMD_R_REGISTER 0x00U
#define NRF24_CMD_W_REGISTER 0x20U
#define NRF24_CMD_R_RX_PAYLOAD 0x61U
#define NRF24_CMD_W_TX_PAYLOAD 0xA0U
#define NRF24_CMD_FLUSH_TX 0xE1U
#define NRF24_CMD_FLUSH_RX 0xE2U
#define NRF24_CMD_NOP 0xFFU
#define NRF24_REG_STATUS 0x07U
#define NRF24_REG_FIFO_STATUS 0x17U
#define NRF24_REGISTER_MASK 0x1FU

#define CC1101_READ 0x80U
#define CC1101_BURST 0x40U
#define CC1101_ADDR_MASK 0x3FU
#define CC1101_SRES 0x30U
#define CC1101_SRX 0x34U
#define CC1101_STX 0x35U
#define CC1101_SIDLE 0x36U
#define CC1101_SFRX 0x3AU
#define CC1101_SFTX 0x3BU
#define CC1101_STATUS_RSSI 0x34U
#define CC1101_STATUS_MARCSTATE 0x35U
#define CC1101_STATUS_RXBYTES 0x3BU
#define CC1101_FIFO 0x3FU

static bool nrf24_transfer(void *context, const uint8_t *tx, uint8_t *rx, size_t length) {
    bzero_host_nrf24_emulator_t *emulator = (bzero_host_nrf24_emulator_t *)context;

    if (emulator == 0 || tx == 0 || length == 0U) {
        return false;
    }

    if (rx != 0) {
        memset(rx, 0, length);
        rx[0] = emulator->registers[NRF24_REG_STATUS];
    }

    uint8_t command = tx[0];

    if ((command & 0xE0U) == NRF24_CMD_R_REGISTER) {
        uint8_t reg = command & NRF24_REGISTER_MASK;
        for (size_t i = 1U; i < length; ++i) {
            if (rx != 0) {
                rx[i] = emulator->registers[(uint8_t)((reg + i - 1U) & NRF24_REGISTER_MASK)];
            }
        }
        return true;
    }

    if ((command & 0xE0U) == NRF24_CMD_W_REGISTER) {
        uint8_t reg = command & NRF24_REGISTER_MASK;
        for (size_t i = 1U; i < length; ++i) {
            emulator->registers[(uint8_t)((reg + i - 1U) & NRF24_REGISTER_MASK)] = tx[i];
        }
        return true;
    }

    switch (command) {
    case NRF24_CMD_R_RX_PAYLOAD:
        for (size_t i = 1U; i < length; ++i) {
            size_t payload_index = i - 1U;
            if (rx != 0 && payload_index < emulator->rx_length) {
                rx[i] = emulator->rx_fifo[payload_index];
            }
        }
        emulator->rx_length = 0U;
        emulator->registers[NRF24_REG_FIFO_STATUS] |= 0x01U;
        return true;

    case NRF24_CMD_W_TX_PAYLOAD:
        emulator->tx_length = length - 1U;
        if (emulator->tx_length > BZERO_NRF24_MAX_PAYLOAD_SIZE) {
            emulator->tx_length = BZERO_NRF24_MAX_PAYLOAD_SIZE;
        }
        memcpy(emulator->tx_fifo, &tx[1], emulator->tx_length);
        emulator->registers[NRF24_REG_FIFO_STATUS] &= (uint8_t)~0x10U;
        return true;

    case NRF24_CMD_FLUSH_TX:
        emulator->tx_length = 0U;
        emulator->registers[NRF24_REG_FIFO_STATUS] |= 0x10U;
        return true;

    case NRF24_CMD_FLUSH_RX:
        emulator->rx_length = 0U;
        emulator->registers[NRF24_REG_FIFO_STATUS] |= 0x01U;
        return true;

    case NRF24_CMD_NOP:
    default:
        return true;
    }
}

void bzero_host_nrf24_emulator_init(bzero_host_nrf24_emulator_t *emulator,
                                    bzero_spi_device_t *device,
                                    const char *name) {
    if (emulator == 0 || device == 0) {
        return;
    }

    memset(emulator, 0, sizeof(*emulator));
    emulator->registers[NRF24_REG_STATUS] = 0x0EU;
    emulator->registers[NRF24_REG_FIFO_STATUS] = 0x11U;

    device->name = name;
    device->context = emulator;
    device->transfer = nrf24_transfer;
}

void bzero_host_nrf24_emulator_load_rx(bzero_host_nrf24_emulator_t *emulator,
                                       const uint8_t *payload,
                                       size_t length) {
    if (emulator == 0 || payload == 0) {
        return;
    }

    if (length > BZERO_NRF24_MAX_PAYLOAD_SIZE) {
        length = BZERO_NRF24_MAX_PAYLOAD_SIZE;
    }

    memcpy(emulator->rx_fifo, payload, length);
    emulator->rx_length = length;
    emulator->registers[NRF24_REG_FIFO_STATUS] &= (uint8_t)~0x01U;
}

static bool cc1101_transfer(void *context, const uint8_t *tx, uint8_t *rx, size_t length) {
    bzero_host_cc1101_emulator_t *emulator = (bzero_host_cc1101_emulator_t *)context;

    if (emulator == 0 || tx == 0 || length == 0U) {
        return false;
    }

    if (rx != 0) {
        memset(rx, 0, length);
        rx[0] = emulator->marcstate;
    }

    uint8_t command = tx[0];
    bool read = (command & CC1101_READ) != 0U;
    bool burst = (command & CC1101_BURST) != 0U;
    uint8_t address = command & CC1101_ADDR_MASK;

    if (!read && !burst && length == 1U && command >= 0x30U && command <= 0x3DU) {
        switch (command) {
        case CC1101_SRES:
            memset(emulator->registers, 0, sizeof(emulator->registers));
            emulator->registers[0x30] = 0x00U;
            emulator->registers[0x31] = 0x14U;
            emulator->registers[CC1101_STATUS_RSSI] = 0x80U;
            emulator->tx_length = 0U;
            emulator->rx_length = 0U;
            emulator->marcstate = 0x01U;
            break;
        case CC1101_SRX:
            emulator->marcstate = 0x0DU;
            break;
        case CC1101_STX:
            emulator->marcstate = 0x13U;
            break;
        case CC1101_SIDLE:
            emulator->marcstate = 0x01U;
            break;
        case CC1101_SFRX:
            emulator->rx_length = 0U;
            break;
        case CC1101_SFTX:
            emulator->tx_length = 0U;
            break;
        default:
            break;
        }
        return true;
    }

    if (read) {
        if (address == CC1101_FIFO) {
            for (size_t i = 1U; i < length; ++i) {
                size_t payload_index = i - 1U;
                if (rx != 0 && payload_index < emulator->rx_length) {
                    rx[i] = emulator->rx_fifo[payload_index];
                }
            }
            emulator->rx_length = 0U;
            return true;
        }

        for (size_t i = 1U; i < length; ++i) {
            uint8_t reg = burst ? (uint8_t)(address + i - 1U) : address;
            if (rx != 0) {
                if (reg == CC1101_STATUS_RXBYTES) {
                    rx[i] = (uint8_t)emulator->rx_length;
                } else {
                    rx[i] = emulator->registers[reg & CC1101_ADDR_MASK];
                }
            }
        }
        return true;
    }

    if (address == CC1101_FIFO) {
        emulator->tx_length = length - 1U;
        if (emulator->tx_length > BZERO_CC1101_MAX_PACKET_SIZE) {
            emulator->tx_length = BZERO_CC1101_MAX_PACKET_SIZE;
        }
        memcpy(emulator->tx_fifo, &tx[1], emulator->tx_length);
        return true;
    }

    for (size_t i = 1U; i < length; ++i) {
        uint8_t reg = burst ? (uint8_t)(address + i - 1U) : address;
        emulator->registers[reg & CC1101_ADDR_MASK] = tx[i];
    }
    return true;
}

void bzero_host_cc1101_emulator_init(bzero_host_cc1101_emulator_t *emulator,
                                     bzero_spi_device_t *device,
                                     const char *name) {
    if (emulator == 0 || device == 0) {
        return;
    }

    memset(emulator, 0, sizeof(*emulator));
    emulator->registers[0x30] = 0x00U;
    emulator->registers[0x31] = 0x14U;
    emulator->registers[CC1101_STATUS_RSSI] = 0x80U;
    emulator->marcstate = 0x01U;

    device->name = name;
    device->context = emulator;
    device->transfer = cc1101_transfer;
}

void bzero_host_cc1101_emulator_load_rx(bzero_host_cc1101_emulator_t *emulator,
                                        const uint8_t *payload,
                                        size_t length) {
    if (emulator == 0 || payload == 0) {
        return;
    }

    if (length > BZERO_CC1101_MAX_PACKET_SIZE) {
        length = BZERO_CC1101_MAX_PACKET_SIZE;
    }

    memcpy(emulator->rx_fifo, payload, length);
    emulator->rx_length = length;
}
