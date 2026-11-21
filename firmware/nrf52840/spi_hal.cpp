#include "spi_hal.hpp"
#include "platform.hpp"
#include BACONZERO_BOARD_HEADER
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"

// Legacy SPI2 at 1 MHz allows bounded byte transfers without EasyDMA RAM
// lifetime/alignment constraints. One application task owns all three radios.
// Nordic nRF52840 Product Specification, SPI master chapter.
namespace baconzero {
namespace {
bool ready=false;
bool valid(int pin){return pin>=0&&pin<48;}
NRF_GPIO_Type* port(int pin){return pin<32?NRF_P0:NRF_P1;}
void output(int pin,bool high) {
    if(!valid(pin))return;
    auto p=port(pin);auto bit=1UL<<(pin%32);
    if(high)p->OUTSET=bit;else p->OUTCLR=bit;
    p->PIN_CNF[pin%32]=(GPIO_PIN_CNF_DIR_Output<<GPIO_PIN_CNF_DIR_Pos)|
        (GPIO_PIN_CNF_INPUT_Disconnect<<GPIO_PIN_CNF_INPUT_Pos);
}
bool miso_low(std::uint64_t deadline) {
    while(port(BZ_SPI_MISO)->IN&(1UL<<(BZ_SPI_MISO%32))) {
        if(board_now_ms()>=deadline)return false;
        board_delay_us(2);
    }
    return true;
}
void enable_spi() {
    NRF_SPI2->PSEL.SCK=BZ_SPI_SCK;NRF_SPI2->PSEL.MOSI=BZ_SPI_MOSI;NRF_SPI2->PSEL.MISO=BZ_SPI_MISO;
    NRF_SPI2->CONFIG=0;NRF_SPI2->FREQUENCY=SPI_FREQUENCY_FREQUENCY_M1;
    NRF_SPI2->INTENCLR=0xFFFFFFFF;NRF_SPI2->ENABLE=SPI_ENABLE_ENABLE_Enabled;
}
bool exchange(const std::uint8_t* tx,std::uint8_t* rx,std::size_t size,std::uint64_t deadline) {
    for(std::size_t i=0;i<size;++i) {
        NRF_SPI2->EVENTS_READY=0;NRF_SPI2->TXD=tx[i];
        while(!NRF_SPI2->EVENTS_READY) if(board_now_ms()>=deadline)return false;
        rx[i]=static_cast<std::uint8_t>(NRF_SPI2->RXD);
    }
    return true;
}
bool transfer_frame(int cs,bool wait_so,const std::uint8_t* tx,std::uint8_t* rx,std::size_t size) {
    if(!ready||!valid(cs)||!tx||!rx||!size||size>65)return false;
    auto deadline=board_now_ms()+10;
    output(cs,false);
    bool ok=(!wait_so||miso_low(deadline))&&exchange(tx,rx,size,deadline);
    output(cs,true);
    if(!ok){NRF_SPI2->ENABLE=0;enable_spi();}
    return ok;
}
}
bool board_spi_init() {
    ready=false;
    if(!valid(BZ_SPI_SCK)||!valid(BZ_SPI_MOSI)||!valid(BZ_SPI_MISO))return false;
    output(BZ_CC_CS,true);output(BZ_NRF0_CS,true);output(BZ_NRF1_CS,true);
    output(BZ_NRF0_CE,false);output(BZ_NRF1_CE,false);
    NRF_SPI2->ENABLE=0;output(BZ_SPI_SCK,false);output(BZ_SPI_MOSI,false);
    port(BZ_SPI_MISO)->PIN_CNF[BZ_SPI_MISO%32]=GPIO_PIN_CNF_PULL_Pullup<<GPIO_PIN_CNF_PULL_Pos;
    enable_spi();ready=true;return true;
}
bool BoardCc1101Transport::reset() {
    if(!ready||!valid(cs_))return false;
    NRF_SPI2->ENABLE=0;
    output(BZ_SPI_SCK,true);output(BZ_SPI_MOSI,false);
    output(cs_,true);board_delay_us(5);output(cs_,false);board_delay_us(5);
    output(cs_,true);board_delay_us(50);output(cs_,false);
    const auto deadline=board_now_ms()+10;
    bool ok=miso_low(deadline);
    enable_spi();
    std::uint8_t tx=0x30,rx=0;
    if(ok)ok=exchange(&tx,&rx,1,deadline)&&miso_low(deadline);
    output(cs_,true);return ok;
}
bool BoardCc1101Transport::transfer(const std::uint8_t* tx,std::uint8_t* rx,std::size_t size){return transfer_frame(cs_,true,tx,rx,size);}
std::uint64_t BoardCc1101Transport::now_ms()const{return board_now_ms();}
void BoardCc1101Transport::sleep_ms(std::uint32_t ms){if(ms)vTaskDelay(pdMS_TO_TICKS(ms));}
bool BoardNrf24Transport::transfer(const std::uint8_t* tx,std::uint8_t* rx,std::size_t size){return transfer_frame(cs_,false,tx,rx,size);}
bool BoardNrf24Transport::set_ce(bool high){if(!ready||!valid(ce_)||!valid(cs_))return false;output(ce_,high);return true;}
std::uint64_t BoardNrf24Transport::now_ms()const{return board_now_ms();}
void BoardNrf24Transport::sleep_ms(std::uint32_t ms){if(ms)vTaskDelay(pdMS_TO_TICKS(ms));}
void BoardNrf24Transport::delay_us(std::uint32_t us){board_delay_us(us);}
} // namespace baconzero
