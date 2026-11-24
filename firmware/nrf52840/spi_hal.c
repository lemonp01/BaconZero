#include "spi_hal.h"
#include "platform.h"
#include BACONZERO_BOARD_HEADER
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"

// Legacy SPI2 at 1 MHz allows bounded byte transfers without EasyDMA RAM
// lifetime/alignment constraints. One application task owns all three radios.
// Nordic nRF52840 Product Specification, SPI master chapter.

static bool ready=false;
static bool valid(int pin){return pin>=0&&pin<48;}
static NRF_GPIO_Type* port(int pin){return pin<32?NRF_P0:NRF_P1;}
static void output(int pin,bool high) {
    if(!valid(pin))return;
    NRF_GPIO_Type *p=port(pin);uint32_t bit=1UL<<(pin%32);
    if(high)p->OUTSET=bit;else p->OUTCLR=bit;
    p->PIN_CNF[pin%32]=(GPIO_PIN_CNF_DIR_Output<<GPIO_PIN_CNF_DIR_Pos)|
        (GPIO_PIN_CNF_INPUT_Disconnect<<GPIO_PIN_CNF_INPUT_Pos);
}
static bool miso_low(uint64_t deadline) {
    while(port(BZ_SPI_MISO)->IN&(1UL<<(BZ_SPI_MISO%32))) {
        if(board_now_ms()>=deadline)return false;
        board_delay_us(2);
    }
    return true;
}
static void enable_spi(void) {
    NRF_SPI2->PSEL.SCK=BZ_SPI_SCK;NRF_SPI2->PSEL.MOSI=BZ_SPI_MOSI;NRF_SPI2->PSEL.MISO=BZ_SPI_MISO;
    NRF_SPI2->CONFIG=0;NRF_SPI2->FREQUENCY=SPI_FREQUENCY_FREQUENCY_M1;
    NRF_SPI2->INTENCLR=0xFFFFFFFF;NRF_SPI2->ENABLE=SPI_ENABLE_ENABLE_Enabled;
}
static bool exchange(const uint8_t* tx,uint8_t* rx,size_t size,uint64_t deadline) {
    for(size_t i=0;i<size;++i) {
        NRF_SPI2->EVENTS_READY=0;NRF_SPI2->TXD=tx[i];
        while(!NRF_SPI2->EVENTS_READY) if(board_now_ms()>=deadline)return false;
        rx[i]=(uint8_t)(NRF_SPI2->RXD);
    }
    return true;
}
static bool transfer_frame(int cs,bool wait_so,const uint8_t* tx,uint8_t* rx,size_t size) {
    if(!ready||!valid(cs)||!tx||!rx||!size||size>65)return false;
    uint64_t deadline=board_now_ms()+10;
    output(cs,false);
    bool ok=(!wait_so||miso_low(deadline))&&exchange(tx,rx,size,deadline);
    output(cs,true);
    if(!ok){NRF_SPI2->ENABLE=0;enable_spi();}
    return ok;
}
bool board_spi_init(void) {
    ready=false;
    if(!valid(BZ_SPI_SCK)||!valid(BZ_SPI_MOSI)||!valid(BZ_SPI_MISO))return false;
    output(BZ_CC_CS,true);output(BZ_NRF0_CS,true);output(BZ_NRF1_CS,true);
    output(BZ_NRF0_CE,false);output(BZ_NRF1_CE,false);
    NRF_SPI2->ENABLE=0;output(BZ_SPI_SCK,false);output(BZ_SPI_MOSI,false);
    port(BZ_SPI_MISO)->PIN_CNF[BZ_SPI_MISO%32]=GPIO_PIN_CNF_PULL_Pullup<<GPIO_PIN_CNF_PULL_Pos;
    enable_spi();ready=true;return true;
}
bool board_cc_reset(void *context){BoardCc1101Transport *self=context;(void)self;
    if(!ready||!valid(self->cs_))return false;
    NRF_SPI2->ENABLE=0;
    output(BZ_SPI_SCK,true);output(BZ_SPI_MOSI,false);
    output(self->cs_,true);board_delay_us(5);output(self->cs_,false);board_delay_us(5);
    output(self->cs_,true);board_delay_us(50);output(self->cs_,false);
    const uint64_t deadline=board_now_ms()+10;
    bool ok=miso_low(deadline);
    enable_spi();
    uint8_t tx=0x30,rx=0;
    if(ok)ok=exchange(&tx,&rx,1,deadline)&&miso_low(deadline);
    output(self->cs_,true);return ok;
}
bool board_cc_transfer(void *context, const uint8_t* tx,uint8_t* rx,size_t size){BoardCc1101Transport *self=context;(void)self;return transfer_frame(self->cs_,true,tx,rx,size);}
uint64_t board_cc_now_ms(void *context){BoardCc1101Transport *self=context;(void)self;return board_now_ms();}
void board_cc_sleep_ms(void *context, uint32_t ms){BoardCc1101Transport *self=context;(void)self;if(ms)vTaskDelay(pdMS_TO_TICKS(ms));}
bool board_nrf_transfer(void *context, const uint8_t* tx,uint8_t* rx,size_t size){BoardNrf24Transport *self=context;(void)self;return transfer_frame(self->cs_,false,tx,rx,size);}
bool board_nrf_set_ce(void *context, bool high){BoardNrf24Transport *self=context;(void)self;if(!ready||!valid(self->ce_)||!valid(self->cs_))return false;output(self->ce_,high);return true;}
uint64_t board_nrf_now_ms(void *context){BoardNrf24Transport *self=context;(void)self;return board_now_ms();}
void board_nrf_sleep_ms(void *context, uint32_t ms){BoardNrf24Transport *self=context;(void)self;if(ms)vTaskDelay(pdMS_TO_TICKS(ms));}
void board_nrf_delay_us(void *context, uint32_t us){BoardNrf24Transport *self=context;(void)self;board_delay_us(us);}

Cc1101Transport board_cc_transport(BoardCc1101Transport *s){return (Cc1101Transport){s,board_cc_reset,board_cc_transfer,board_cc_now_ms,board_cc_sleep_ms};}
Nrf24Transport board_nrf_transport(BoardNrf24Transport *s){return (Nrf24Transport){s,board_nrf_transfer,board_nrf_set_ce,board_nrf_now_ms,board_nrf_sleep_ms,board_nrf_delay_us};}
