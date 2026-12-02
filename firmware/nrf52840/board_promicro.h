#pragma once

// nice!nano v2 GPIO numbering. Values are port * 32 + pin.
#define BZ_BOARD_NAME "Pro Micro nRF52840 (nice!nano v2 pinout)"
#define BZ_UART_TX 6  // D1 / TX
#define BZ_UART_RX 8  // D0 / RX
#define BZ_STATUS_LED 15
#define BZ_STATUS_LED_ACTIVE_LOW 0
#define BZ_STATUS_BUTTON -1

// Radio wiring from the project's original nice!nano v2 configuration.
#define BZ_SPI_SCK 17
#define BZ_SPI_MOSI 20
#define BZ_SPI_MISO 22
#define BZ_CC_CS 43
#define BZ_NRF0_CS 32
#define BZ_NRF0_CE 24
#define BZ_NRF1_CS 38
#define BZ_NRF1_CE 36

// Set these in a custom board header when the actual connections are known.
#define BZ_NFC_SDA -1
#define BZ_NFC_SCL -1
#define BZ_NFC_RESET -1
#define BZ_IR_TX -1
#define BZ_IR_RX -1
#define BZ_BATTERY_AIN -1
#define BZ_BATTERY_DIVIDER_MILLI 2000
