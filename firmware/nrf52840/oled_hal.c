#include <string.h>
#include "oled_hal.h"
#include "board_options.h"
#include "platform.h"
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"

static NRF_GPIO_Type* port(int pin) { return pin<32?NRF_P0:NRF_P1; }
static void configure_i2c(int pin) {
    port(pin)->PIN_CNF[pin%32]=(GPIO_PIN_CNF_INPUT_Connect<<GPIO_PIN_CNF_INPUT_Pos)|
        (GPIO_PIN_CNF_PULL_Pullup<<GPIO_PIN_CNF_PULL_Pos)|
        (GPIO_PIN_CNF_DRIVE_S0D1<<GPIO_PIN_CNF_DRIVE_Pos);
}
static bool wait(volatile uint32_t *event, uint32_t ms){
    const uint64_t deadline=board_now_ms()+ms;
    while(!(*event)) {if(board_now_ms()>=deadline)return false;vTaskDelay(1);}
    return true;
}
bool board_oled_init(BoardOledTransport *self) {
    self->initialized_=false;
    if(BZ_OLED_SDA<0||BZ_OLED_SCL<0)return false;
    NRF_TWIM1->ENABLE=0;
    configure_i2c(BZ_OLED_SDA);configure_i2c(BZ_OLED_SCL);
    if(BZ_OLED_RESET>=0) {
        NRF_GPIO_Type *gpio=port(BZ_OLED_RESET);const uint32_t bit=1UL<<((unsigned)(BZ_OLED_RESET)&31U);
        gpio->OUTCLR=bit;gpio->DIRSET=bit;vTaskDelay(pdMS_TO_TICKS(10));
        gpio->OUTSET=bit;vTaskDelay(pdMS_TO_TICKS(10));
    }
    NRF_TWIM1->PSEL.SDA=BZ_OLED_SDA;NRF_TWIM1->PSEL.SCL=BZ_OLED_SCL;
    NRF_TWIM1->FREQUENCY=TWIM_FREQUENCY_FREQUENCY_K400;
    NRF_TWIM1->ADDRESS=BZ_OLED_ADDRESS;
    NRF_TWIM1->INTENCLR=0xffffffff;
    NRF_TWIM1->ENABLE=TWIM_ENABLE_ENABLE_Enabled;
    self->initialized_=true;return true;
}
bool board_oled_write(BoardOledTransport *self, const uint8_t* data, size_t size) {
    if(!self->initialized_||!data||!size||size>129)return false;
    // EasyDMA must read RAM, including command arrays stored in flash.
    _Alignas(4) uint8_t bytes[129] = {0};
    memcpy(bytes,data,size);
    NRF_TWIM1->EVENTS_STOPPED=0;NRF_TWIM1->EVENTS_ERROR=0;
    NRF_TWIM1->EVENTS_LASTTX=0;NRF_TWIM1->ERRORSRC=NRF_TWIM1->ERRORSRC;
    NRF_TWIM1->SHORTS=TWIM_SHORTS_LASTTX_STOP_Msk;
    NRF_TWIM1->TXD.PTR=(uint32_t)((uintptr_t)(bytes));
    NRF_TWIM1->TXD.MAXCNT=size;NRF_TWIM1->TXD.LIST=0;
    __DMB();NRF_TWIM1->TASKS_STARTTX=1;
    const uint64_t deadline=board_now_ms()+20;
    while(!NRF_TWIM1->EVENTS_STOPPED&&!NRF_TWIM1->EVENTS_ERROR&&board_now_ms()<deadline)vTaskDelay(1);
    const bool ok=NRF_TWIM1->EVENTS_STOPPED&&!NRF_TWIM1->EVENTS_ERROR&&NRF_TWIM1->TXD.AMOUNT==size;
    if(!ok) {
        NRF_TWIM1->SHORTS=0;NRF_TWIM1->TASKS_STOP=1;
        (void)wait(&NRF_TWIM1->EVENTS_STOPPED,2);
        // Disable before the local DMA buffer goes out of scope, even on timeout.
        NRF_TWIM1->ENABLE=0;self->initialized_=false;
    }
    return ok;
}

static bool oled_write(void *ctx,const uint8_t *data,size_t n){return board_oled_write(ctx,data,n);}
OledTransport board_oled_transport(BoardOledTransport *s){return (OledTransport){s,oled_write};}
