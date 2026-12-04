#pragma once
#include BACONZERO_BOARD_HEADER
// Old board headers remain buildable. Explicit OLED/button pins opt into UI.
#ifndef BZ_OLED_SDA
#define BZ_OLED_SDA -1
#endif
#ifndef BZ_OLED_SCL
#define BZ_OLED_SCL -1
#endif
#ifndef BZ_OLED_RESET
#define BZ_OLED_RESET -1
#endif
#ifndef BZ_OLED_ADDRESS
#define BZ_OLED_ADDRESS 0x3c
#endif
// Optional switched supply for external modules (nice!nano v2: P0.13 turns
// the VCC pin on). The firmware drives it to "on" at startup.
#ifndef BZ_EXT_POWER
#define BZ_EXT_POWER -1
#endif
#ifndef BZ_EXT_POWER_ACTIVE_LOW
#define BZ_EXT_POWER_ACTIVE_LOW 0
#endif
// 1 = read the battery on the chip's VDDH supply (SAADC VDDH/5 input) instead
// of an AIN pin; set BZ_BATTERY_AIN to -1 and BZ_BATTERY_DIVIDER_MILLI to 5000.
#ifndef BZ_BATTERY_VDDH
#define BZ_BATTERY_VDDH 0
#endif
#ifndef BZ_BUTTON_PREVIOUS
#define BZ_BUTTON_PREVIOUS -1
#endif
#ifndef BZ_BUTTON_NEXT
#define BZ_BUTTON_NEXT -1
#endif
#ifndef BZ_BUTTON_SELECT
#define BZ_BUTTON_SELECT BZ_STATUS_BUTTON
#endif
