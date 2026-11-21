#pragma once
#include BACONZERO_BOARD_HEADER
namespace baconzero {
constexpr int board_pins[] = {BZ_UART_TX,BZ_UART_RX,BZ_SPI_SCK,BZ_SPI_MOSI,BZ_SPI_MISO,
    BZ_CC_CS,BZ_NRF0_CS,BZ_NRF0_CE,BZ_NRF1_CS,BZ_NRF1_CE,BZ_NFC_SDA,BZ_NFC_SCL,
    BZ_NFC_RESET,BZ_IR_TX,BZ_IR_RX,BZ_STATUS_LED,BZ_STATUS_BUTTON};
constexpr bool valid_board_pins() {
    for (unsigned i=0;i<sizeof(board_pins)/sizeof(board_pins[0]);++i) {
        if(board_pins[i]<-1||board_pins[i]>47) return false;
        for(unsigned j=0;j<i;++j) if(board_pins[i]>=0&&board_pins[i]==board_pins[j]) return false;
    }
    if(BZ_UART_TX<0||BZ_UART_RX<0) return false;
    if(BZ_BATTERY_AIN<-1||BZ_BATTERY_AIN>7||BZ_BATTERY_DIVIDER_MILLI<1000||BZ_BATTERY_DIVIDER_MILLI>10000) return false;
    constexpr int analog_pins[]={2,3,4,5,28,29,30,31};
    if(BZ_BATTERY_AIN>=0) for(int pin:board_pins) if(pin==analog_pins[BZ_BATTERY_AIN]) return false;
    return true;
}
static_assert(valid_board_pins(), "Invalid, duplicate or ADC-conflicting board pin assignments");
} // namespace baconzero
