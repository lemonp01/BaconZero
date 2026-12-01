#include <stdint.h>
#include <stdio.h>

#include "bzero/app.h"
#include "bzero/platform/gpio.h"
#include "bzero/platform/host/gpio_host.h"
#include "bzero/platform/host/spi_emulator.h"

enum {
    HOST_PIN_NRF24_1_CE = 1,
    HOST_PIN_NRF24_1_CSN = 2,
    HOST_PIN_NRF24_1_IRQ = 3,
    HOST_PIN_NRF24_2_CE = 4,
    HOST_PIN_NRF24_2_CSN = 5,
    HOST_PIN_NRF24_2_IRQ = 6,
    HOST_PIN_CC1101_CSN = 7,
    HOST_PIN_CC1101_GDO0 = 8,
    HOST_PIN_CC1101_GDO2 = 9,
};

int main(void) {
    bzero_host_gpio_reset();

    bzero_host_nrf24_emulator_t nrf24_1_emulator;
    bzero_host_nrf24_emulator_t nrf24_2_emulator;
    bzero_host_cc1101_emulator_t cc1101_emulator;

    bzero_spi_device_t nrf24_1_spi;
    bzero_spi_device_t nrf24_2_spi;
    bzero_spi_device_t cc1101_spi;

    bzero_host_nrf24_emulator_init(&nrf24_1_emulator, &nrf24_1_spi, "nrf24-1");
    bzero_host_nrf24_emulator_init(&nrf24_2_emulator, &nrf24_2_spi, "nrf24-2");
    bzero_host_cc1101_emulator_init(&cc1101_emulator, &cc1101_spi, "cc1101");

    nrf24_t radio_24g_1 = {
        .label = "RADIO_24G_1",
        .spi = &nrf24_1_spi,
        .ce_pin = HOST_PIN_NRF24_1_CE,
        .csn_pin = HOST_PIN_NRF24_1_CSN,
        .irq_pin = HOST_PIN_NRF24_1_IRQ,
        .channel = 10U,
    };

    nrf24_t radio_24g_2 = {
        .label = "RADIO_24G_2",
        .spi = &nrf24_2_spi,
        .ce_pin = HOST_PIN_NRF24_2_CE,
        .csn_pin = HOST_PIN_NRF24_2_CSN,
        .irq_pin = HOST_PIN_NRF24_2_IRQ,
        .channel = 40U,
    };

    cc1101_t subghz = {
        .label = "SUBGHZ",
        .spi = &cc1101_spi,
        .csn_pin = HOST_PIN_CC1101_CSN,
        .gdo0_pin = HOST_PIN_CC1101_GDO0,
        .gdo2_pin = HOST_PIN_CC1101_GDO2,
        .frequency_hz = 433920000UL,
    };

    bzero_radio_manager_config_t radio_config = {
        .radio_24g_1 = &radio_24g_1,
        .radio_24g_2 = &radio_24g_2,
        .subghz = &subghz,
    };

    bzero_app_t app;
    if (!bzero_app_init(&app, &radio_config)) {
        fprintf(stderr, "BaconZero host smoke init failed\n");
        return 1;
    }

    bzero_app_run_once(&app);
    printf("BaconZero host smoke ready: nRF24 channels %u/%u, CC1101 %lu Hz\n",
           (unsigned)radio_24g_1.channel, (unsigned)radio_24g_2.channel,
           (unsigned long)subghz.frequency_hz);

    return 0;
}
