#pragma once
#include <stdint.h>
#include "board_options.h"
#define BZ_PIN_MASK(p) ((p)<0 ? UINT64_C(0) : (UINT64_C(1)<<((unsigned)(p)&63)))
_Static_assert(BZ_UART_TX>=-1 && BZ_UART_TX<=47,"Invalid board pin: BZ_UART_TX");
_Static_assert(BZ_UART_RX>=-1 && BZ_UART_RX<=47,"Invalid board pin: BZ_UART_RX");
_Static_assert(BZ_SPI_SCK>=-1 && BZ_SPI_SCK<=47,"Invalid board pin: BZ_SPI_SCK");
_Static_assert(BZ_SPI_MOSI>=-1 && BZ_SPI_MOSI<=47,"Invalid board pin: BZ_SPI_MOSI");
_Static_assert(BZ_SPI_MISO>=-1 && BZ_SPI_MISO<=47,"Invalid board pin: BZ_SPI_MISO");
_Static_assert(BZ_CC_CS>=-1 && BZ_CC_CS<=47,"Invalid board pin: BZ_CC_CS");
_Static_assert(BZ_NRF0_CS>=-1 && BZ_NRF0_CS<=47,"Invalid board pin: BZ_NRF0_CS");
_Static_assert(BZ_NRF0_CE>=-1 && BZ_NRF0_CE<=47,"Invalid board pin: BZ_NRF0_CE");
_Static_assert(BZ_NRF1_CS>=-1 && BZ_NRF1_CS<=47,"Invalid board pin: BZ_NRF1_CS");
_Static_assert(BZ_NRF1_CE>=-1 && BZ_NRF1_CE<=47,"Invalid board pin: BZ_NRF1_CE");
_Static_assert(BZ_NFC_SDA>=-1 && BZ_NFC_SDA<=47,"Invalid board pin: BZ_NFC_SDA");
_Static_assert(BZ_NFC_SCL>=-1 && BZ_NFC_SCL<=47,"Invalid board pin: BZ_NFC_SCL");
_Static_assert(BZ_NFC_RESET>=-1 && BZ_NFC_RESET<=47,"Invalid board pin: BZ_NFC_RESET");
_Static_assert(BZ_IR_TX>=-1 && BZ_IR_TX<=47,"Invalid board pin: BZ_IR_TX");
_Static_assert(BZ_IR_RX>=-1 && BZ_IR_RX<=47,"Invalid board pin: BZ_IR_RX");
_Static_assert(BZ_STATUS_LED>=-1 && BZ_STATUS_LED<=47,"Invalid board pin: BZ_STATUS_LED");
_Static_assert(BZ_BUTTON_PREVIOUS>=-1 && BZ_BUTTON_PREVIOUS<=47,"Invalid board pin: BZ_BUTTON_PREVIOUS");
_Static_assert(BZ_BUTTON_NEXT>=-1 && BZ_BUTTON_NEXT<=47,"Invalid board pin: BZ_BUTTON_NEXT");
_Static_assert(BZ_BUTTON_SELECT>=-1 && BZ_BUTTON_SELECT<=47,"Invalid board pin: BZ_BUTTON_SELECT");
_Static_assert(BZ_OLED_SDA>=-1 && BZ_OLED_SDA<=47,"Invalid board pin: BZ_OLED_SDA");
_Static_assert(BZ_OLED_SCL>=-1 && BZ_OLED_SCL<=47,"Invalid board pin: BZ_OLED_SCL");
_Static_assert(BZ_OLED_RESET>=-1 && BZ_OLED_RESET<=47,"Invalid board pin: BZ_OLED_RESET");
_Static_assert(BZ_EXT_POWER>=-1 && BZ_EXT_POWER<=47,"Invalid board pin: BZ_EXT_POWER");
_Static_assert((BZ_PIN_MASK(BZ_UART_TX) + BZ_PIN_MASK(BZ_UART_RX) + BZ_PIN_MASK(BZ_SPI_SCK) + BZ_PIN_MASK(BZ_SPI_MOSI) + BZ_PIN_MASK(BZ_SPI_MISO) + BZ_PIN_MASK(BZ_CC_CS) + BZ_PIN_MASK(BZ_NRF0_CS) + BZ_PIN_MASK(BZ_NRF0_CE) + BZ_PIN_MASK(BZ_NRF1_CS) + BZ_PIN_MASK(BZ_NRF1_CE) + BZ_PIN_MASK(BZ_NFC_SDA) + BZ_PIN_MASK(BZ_NFC_SCL) + BZ_PIN_MASK(BZ_NFC_RESET) + BZ_PIN_MASK(BZ_IR_TX) + BZ_PIN_MASK(BZ_IR_RX) + BZ_PIN_MASK(BZ_STATUS_LED) + BZ_PIN_MASK(BZ_BUTTON_PREVIOUS) + BZ_PIN_MASK(BZ_BUTTON_NEXT) + BZ_PIN_MASK(BZ_BUTTON_SELECT) + BZ_PIN_MASK(BZ_OLED_SDA) + BZ_PIN_MASK(BZ_OLED_SCL) + BZ_PIN_MASK(BZ_OLED_RESET) + BZ_PIN_MASK(BZ_EXT_POWER)) == (BZ_PIN_MASK(BZ_UART_TX) | BZ_PIN_MASK(BZ_UART_RX) | BZ_PIN_MASK(BZ_SPI_SCK) | BZ_PIN_MASK(BZ_SPI_MOSI) | BZ_PIN_MASK(BZ_SPI_MISO) | BZ_PIN_MASK(BZ_CC_CS) | BZ_PIN_MASK(BZ_NRF0_CS) | BZ_PIN_MASK(BZ_NRF0_CE) | BZ_PIN_MASK(BZ_NRF1_CS) | BZ_PIN_MASK(BZ_NRF1_CE) | BZ_PIN_MASK(BZ_NFC_SDA) | BZ_PIN_MASK(BZ_NFC_SCL) | BZ_PIN_MASK(BZ_NFC_RESET) | BZ_PIN_MASK(BZ_IR_TX) | BZ_PIN_MASK(BZ_IR_RX) | BZ_PIN_MASK(BZ_STATUS_LED) | BZ_PIN_MASK(BZ_BUTTON_PREVIOUS) | BZ_PIN_MASK(BZ_BUTTON_NEXT) | BZ_PIN_MASK(BZ_BUTTON_SELECT) | BZ_PIN_MASK(BZ_OLED_SDA) | BZ_PIN_MASK(BZ_OLED_SCL) | BZ_PIN_MASK(BZ_OLED_RESET) | BZ_PIN_MASK(BZ_EXT_POWER)),"Duplicate board pins");
_Static_assert(BZ_UART_TX>=0 && BZ_UART_RX>=0,"UART pins required");
_Static_assert((BZ_OLED_SDA<0)==(BZ_OLED_SCL<0),"Incomplete OLED bus");
_Static_assert(BZ_OLED_ADDRESS==0x3c || BZ_OLED_ADDRESS==0x3d,"Invalid OLED address");
_Static_assert(BZ_OLED_SDA<0 || (BZ_BUTTON_PREVIOUS>=0 && BZ_BUTTON_NEXT>=0 && BZ_BUTTON_SELECT>=0),"OLED needs buttons");
_Static_assert(BZ_BATTERY_AIN>=-1 && BZ_BATTERY_AIN<=7 && BZ_BATTERY_DIVIDER_MILLI>=1000 && BZ_BATTERY_DIVIDER_MILLI<=10000,"Invalid battery configuration");
_Static_assert(BZ_BATTERY_VDDH==0 || (BZ_BATTERY_VDDH==1 && BZ_BATTERY_AIN<0),"BZ_BATTERY_VDDH needs BZ_BATTERY_AIN -1");
#define BZ_ADC_PIN (BZ_BATTERY_AIN<0 ? -1 : BZ_BATTERY_AIN<4 ? BZ_BATTERY_AIN+2 : BZ_BATTERY_AIN+24)
_Static_assert((BZ_PIN_MASK(BZ_ADC_PIN) & (BZ_PIN_MASK(BZ_UART_TX) | BZ_PIN_MASK(BZ_UART_RX) | BZ_PIN_MASK(BZ_SPI_SCK) | BZ_PIN_MASK(BZ_SPI_MOSI) | BZ_PIN_MASK(BZ_SPI_MISO) | BZ_PIN_MASK(BZ_CC_CS) | BZ_PIN_MASK(BZ_NRF0_CS) | BZ_PIN_MASK(BZ_NRF0_CE) | BZ_PIN_MASK(BZ_NRF1_CS) | BZ_PIN_MASK(BZ_NRF1_CE) | BZ_PIN_MASK(BZ_NFC_SDA) | BZ_PIN_MASK(BZ_NFC_SCL) | BZ_PIN_MASK(BZ_NFC_RESET) | BZ_PIN_MASK(BZ_IR_TX) | BZ_PIN_MASK(BZ_IR_RX) | BZ_PIN_MASK(BZ_STATUS_LED) | BZ_PIN_MASK(BZ_BUTTON_PREVIOUS) | BZ_PIN_MASK(BZ_BUTTON_NEXT) | BZ_PIN_MASK(BZ_BUTTON_SELECT) | BZ_PIN_MASK(BZ_OLED_SDA) | BZ_PIN_MASK(BZ_OLED_SCL) | BZ_PIN_MASK(BZ_OLED_RESET) | BZ_PIN_MASK(BZ_EXT_POWER)))==0,"ADC pin conflict");
