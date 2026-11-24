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
#ifndef BZ_BUTTON_PREVIOUS
#define BZ_BUTTON_PREVIOUS -1
#endif
#ifndef BZ_BUTTON_NEXT
#define BZ_BUTTON_NEXT -1
#endif
#ifndef BZ_BUTTON_SELECT
#define BZ_BUTTON_SELECT BZ_STATUS_BUTTON
#endif
