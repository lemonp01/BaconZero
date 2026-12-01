#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "bzero/drivers/cc1101.h"
#include "bzero/drivers/ir.h"
#include "bzero/drivers/nrf24.h"
#include "bzero/drivers/rfid.h"
#include "bzero/platform/gpio.h"
#include "bzero/platform/host/gpio_host.h"
#include "bzero/platform/host/spi_emulator.h"
#include "bzero/services/event.h"

enum {
    PIN_R1_CE = 10,
    PIN_R1_CSN = 11,
    PIN_R1_IRQ = 12,
    PIN_R2_CE = 13,
    PIN_R2_CSN = 14,
    PIN_R2_IRQ = 15,
    PIN_CC_CSN = 16,
};

static void test_dual_nrf24_instances_are_independent(void) {
    bzero_host_gpio_reset();

    bzero_host_nrf24_emulator_t emu1;
    bzero_host_nrf24_emulator_t emu2;
    bzero_spi_device_t spi1;
    bzero_spi_device_t spi2;
    bzero_host_nrf24_emulator_init(&emu1, &spi1, "radio-1");
    bzero_host_nrf24_emulator_init(&emu2, &spi2, "radio-2");

    nrf24_t radio1 = {
        .label = "RADIO_24G_1",
        .spi = &spi1,
        .ce_pin = PIN_R1_CE,
        .csn_pin = PIN_R1_CSN,
        .irq_pin = PIN_R1_IRQ,
        .channel = 3U,
    };
    nrf24_t radio2 = {
        .label = "RADIO_24G_2",
        .spi = &spi2,
        .ce_pin = PIN_R2_CE,
        .csn_pin = PIN_R2_CSN,
        .irq_pin = PIN_R2_IRQ,
        .channel = 71U,
    };

    assert(nrf24_init(&radio1));
    assert(nrf24_init(&radio2));
    assert(nrf24_set_channel(&radio1, 12U));
    assert(nrf24_set_channel(&radio2, 88U));

    uint8_t channel1 = 0U;
    uint8_t channel2 = 0U;
    assert(nrf24_read_register(&radio1, 0x05U, &channel1));
    assert(nrf24_read_register(&radio2, 0x05U, &channel2));
    assert(channel1 == 12U);
    assert(channel2 == 88U);

    const uint8_t address[5] = {0xB0U, 0xC0U, 0x01U, 0x02U, 0x03U};
    assert(nrf24_set_address(&radio1, address));

    const uint8_t tx_payload[4] = {1U, 2U, 3U, 4U};
    assert(nrf24_send(&radio1, tx_payload, sizeof(tx_payload)));
    assert(emu1.tx_length == sizeof(tx_payload));
    assert(memcmp(emu1.tx_fifo, tx_payload, sizeof(tx_payload)) == 0);
    assert(emu2.tx_length == 0U);

    uint8_t rx_payload[BZERO_NRF24_DEFAULT_PAYLOAD_SIZE] = {0U};
    uint8_t loaded[BZERO_NRF24_DEFAULT_PAYLOAD_SIZE] = {0U};
    loaded[0] = 0x42U;
    loaded[1] = 0x43U;
    bzero_host_nrf24_emulator_load_rx(&emu2, loaded, sizeof(loaded));
    assert(nrf24_receive(&radio2, rx_payload, sizeof(rx_payload)) ==
           (int)BZERO_NRF24_DEFAULT_PAYLOAD_SIZE);
    assert(rx_payload[0] == 0x42U);
    assert(rx_payload[1] == 0x43U);
}

static void test_cc1101_register_send_receive_path(void) {
    bzero_host_gpio_reset();

    bzero_host_cc1101_emulator_t emu;
    bzero_spi_device_t spi;
    bzero_host_cc1101_emulator_init(&emu, &spi, "subghz");

    cc1101_t radio = {
        .label = "CC1101",
        .spi = &spi,
        .csn_pin = PIN_CC_CSN,
        .gdo0_pin = BZERO_GPIO_PIN_UNASSIGNED,
        .gdo2_pin = BZERO_GPIO_PIN_UNASSIGNED,
        .frequency_hz = 433920000UL,
    };

    assert(cc1101_init(&radio));
    assert(cc1101_set_frequency(&radio, 315000000UL));

    uint8_t freq2 = 0U;
    assert(cc1101_read_register(&radio, 0x0DU, &freq2));
    assert(freq2 != 0U);

    const uint8_t tx_payload[3] = {0xAAU, 0xBBU, 0xCCU};
    assert(cc1101_send(&radio, tx_payload, sizeof(tx_payload)));
    assert(emu.tx_length == sizeof(tx_payload));
    assert(memcmp(emu.tx_fifo, tx_payload, sizeof(tx_payload)) == 0);

    const uint8_t loaded[5] = {9U, 8U, 7U, 6U, 5U};
    uint8_t rx_payload[8] = {0U};
    bzero_host_cc1101_emulator_load_rx(&emu, loaded, sizeof(loaded));
    assert(cc1101_receive(&radio, rx_payload, sizeof(rx_payload)) == (int)sizeof(loaded));
    assert(memcmp(rx_payload, loaded, sizeof(loaded)) == 0);
    assert(cc1101_get_rssi(&radio) < 0);
}

static bool replay_capture(bool mark, uint16_t duration_us, void *context) {
    uint32_t *accumulator = (uint32_t *)context;
    assert(duration_us > 0U);
    *accumulator += mark ? duration_us : (uint32_t)duration_us * 2U;
    return true;
}

static void test_ir_capture_and_replay(void) {
    ir_t ir;
    assert(ir_init(&ir, 38000U));
    assert(ir_capture_edge(&ir, 9000U));
    assert(ir_capture_edge(&ir, 4500U));

    uint16_t capture[4] = {0U};
    assert(ir_capture_read(&ir, capture, 4U) == 2U);
    assert(capture[0] == 9000U);
    assert(capture[1] == 4500U);

    uint32_t replay_sum = 0U;
    assert(ir_replay(&ir, capture, 2U, replay_capture, &replay_sum));
    assert(replay_sum == 18000U);
}

static void test_rfid_frontend_boundary(void) {
    rfid_t rfid = {
        .label = "rfid",
        .frontend_selected = false,
    };

    assert(!rfid_init(&rfid));
    assert(rfid_detect(&rfid) == RFID_STATUS_FRONTEND_NOT_SELECTED);
}

static void test_event_queue(void) {
    bzero_event_queue_t queue;
    bzero_event_queue_init(&queue);

    bzero_event_t event = {
        .type = BZERO_EVENT_BOOT,
        .source = BZERO_SUBSYSTEM_SYSTEM,
        .target = BZERO_SUBSYSTEM_UI,
        .code = 123U,
        .data = 0U,
    };

    assert(bzero_event_push(&queue, &event));
    assert(!bzero_event_queue_empty(&queue));

    bzero_event_t popped;
    assert(bzero_event_pop(&queue, &popped));
    assert(popped.type == BZERO_EVENT_BOOT);
    assert(popped.code == 123U);
    assert(bzero_event_queue_empty(&queue));
}

int main(void) {
    test_dual_nrf24_instances_are_independent();
    test_cc1101_register_send_receive_path();
    test_ir_capture_and_replay();
    test_rfid_frontend_boundary();
    test_event_queue();
    return 0;
}
