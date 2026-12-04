#pragma once
// nice!nano v2 wiring. Uses only pins the nice!nano breaks out.
// Logical pin = port*32 + pin; -1 disables an optional module/sensor.
// Comments give the label printed on the nice!nano (e.g. "022" = P0.22).
// Pinout source: nicekeyboards docs pinout image; low-frequency pins per the
// nRF52840 product spec (aQFN73 "standard drive, low frequency I/O only").
//
// Fast pins (any speed):    006 008 017 020 022 024 100 011, pads 012 026
// Low-frequency pins (<10 kHz recommended): 104 106 111 113 115 002 029 031,
//                           middle holes 101 102 107
// Deliberately unused: 009/010 (NFC pins, need a UICR change), P0.13 (switches
// the VCC output, driven below), P0.15 (onboard blue LED, status LED below),
// P0.04 (internal battery sense on v1, not on the edge of v2).
#define BZ_BOARD_NAME "nice!nano v2"
// P0.13 high switches on the nice!nano's VCC pin (3.3 V for your modules).
#define BZ_EXT_POWER 13          // P0.13, onboard, nothing to wire
#define BZ_EXT_POWER_ACTIVE_LOW 0
// Console UART: Pro Micro TX/RX positions. Fast pins.
#define BZ_UART_TX 6            // "006" (P0.06)
#define BZ_UART_RX 8            // "008" (P0.08)
// Shared radio SPI at 1 MHz: all three on fast pins.
#define BZ_SPI_SCK 22           // "022" (P0.22)
#define BZ_SPI_MOSI 24          // "024" (P0.24)
#define BZ_SPI_MISO 32          // "100" (P1.00)
// Chip selects / CE only toggle per transaction: low-frequency pins are fine.
#define BZ_CC_CS 36             // "104" (P1.04)
#define BZ_NRF0_CS 38           // "106" (P1.06)
#define BZ_NRF0_CE 43           // "111" (P1.11)
// Second nRF24 on two of the three holes in the middle of the board.
#define BZ_NRF1_CS 33           // middle hole "101" (P1.01)
#define BZ_NRF1_CE 34           // middle hole "102" (P1.02)
// PN532 I2C (TWI0, 100 kHz) on the two small solder pads on the BACK.
// They are fast pins; set both to -1 if you skip the PN532.
#define BZ_NFC_SDA 12           // back pad "012" (P0.12)
#define BZ_NFC_SCL 26           // back pad "026" (P0.26)
#define BZ_NFC_RESET -1
// IR TX is a 38 kHz PWM carrier, so it needs a fast pin. RX is an input.
#define BZ_IR_TX 11             // "011" (P0.11)
#define BZ_IR_RX 29             // "029" (P0.29)
// Onboard blue LED, high = on.
#define BZ_STATUS_LED 15        // P0.15, onboard, nothing to wire
#define BZ_STATUS_LED_ACTIVE_LOW 0
#define BZ_STATUS_BUTTON 2      // "002" (P0.02)
// SSD1306 128x64 I2C on TWIM1 (400 kHz): the nice!nano's usual SDA/SCL pins.
#define BZ_OLED_SDA 17          // "017" (P0.17)
#define BZ_OLED_SCL 20          // "020" (P0.20)
#define BZ_OLED_RESET -1
#define BZ_OLED_ADDRESS 0x3c
// Active-low buttons to GND; internal pullups. Select replaces status button.
#define BZ_BUTTON_PREVIOUS 45   // "113" (P1.13)
#define BZ_BUTTON_NEXT 47       // "115" (P1.15)
#define BZ_BUTTON_SELECT BZ_STATUS_BUTTON
// The nice!nano v2 has no battery divider pin: the battery feeds the chip's
// VDDH supply, which the ADC reads internally as VDDH/5. Nothing to wire, and
// do NOT wire the battery to an analog pin. On USB with no battery the reading
// is above 4.35 V and the firmware reports the battery as "unknown".
#define BZ_BATTERY_AIN -1
#define BZ_BATTERY_VDDH 1
#define BZ_BATTERY_DIVIDER_MILLI 5000
// Free: "031" (P0.31, AIN7) and middle hole "107" (P1.07).
