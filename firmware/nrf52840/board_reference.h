#pragma once
// BUILD/EXAMPLE WIRING ONLY. The user's custom PCB pin map is still pending.
// Logical pin = port*32 + pin; -1 disables an optional module/sensor.
#define BZ_BOARD_NAME "nRF52840 reference wiring (custom PCB unconfirmed)"
#define BZ_UART_TX 6
#define BZ_UART_RX 8
#define BZ_SPI_SCK 47
#define BZ_SPI_MOSI 45
#define BZ_SPI_MISO 46
#define BZ_CC_CS 26
#define BZ_NRF0_CS 27
#define BZ_NRF0_CE 34
#define BZ_NRF1_CS 28
#define BZ_NRF1_CE 35
#define BZ_NFC_SDA 30
#define BZ_NFC_SCL 31
#define BZ_NFC_RESET -1
#define BZ_IR_TX 4
#define BZ_IR_RX 5
#define BZ_STATUS_LED 13
#define BZ_STATUS_LED_ACTIVE_LOW 1
#define BZ_STATUS_BUTTON 11
// SSD1306 128x64 I2C; separate TWIM1 bus from PN532's TWI0.
#define BZ_OLED_SDA 32
#define BZ_OLED_SCL 33
#define BZ_OLED_RESET -1
#define BZ_OLED_ADDRESS 0x3c
// Active-low buttons to GND; internal pullups. Select replaces status button.
#define BZ_BUTTON_PREVIOUS 24
#define BZ_BUTTON_NEXT 12
#define BZ_BUTTON_SELECT BZ_STATUS_BUTTON
// AIN is the SAADC analog input number 0..7, NOT the GPIO number.
#define BZ_BATTERY_AIN -1
#define BZ_BATTERY_DIVIDER_MILLI 2000
