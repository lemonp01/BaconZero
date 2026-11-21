#include "platform.hpp"
#include "board_validate.hpp"
#include "hardware_device.hpp"
#include "baconzero/application.hpp"
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {
constexpr std::size_t ring_size=512;
volatile std::uint8_t rx_ring[ring_size];
volatile unsigned rx_head=0,rx_tail=0;
volatile bool rx_lost=false;
struct Command { char line[baconzero::Application::max_line+1]; bool rejected; };
QueueHandle_t commands;
NRF_GPIO_Type* port(int pin) {return pin<32?NRF_P0:NRF_P1;}
void output_pin(int pin,bool high) {
    if(pin<0)return;
    auto gpio=port(pin); auto bit=1UL<<(pin%32);
    if(high)gpio->OUTSET=bit;else gpio->OUTCLR=bit;
    gpio->DIRSET=bit;
}
bool input_pin(int pin) {return (port(pin)->IN&(1UL<<(pin%32)))!=0;}
bool wait_cycles(volatile std::uint32_t& event,std::uint32_t timeout_us) {
    const auto start=DWT->CYCCNT;
    while(!event) if(static_cast<std::uint32_t>(DWT->CYCCNT-start)>=timeout_us*64UL)return false;
    return true;
}
class UartOutput final: public baconzero::Output {
    void put(char c) {
        NRF_UART0->EVENTS_TXDRDY=0;
        NRF_UART0->TXD=static_cast<std::uint8_t>(c);
        (void)wait_cycles(NRF_UART0->EVENTS_TXDRDY,10000);
    }
public:
    void write(const char* s) override {while(*s){if(*s=='\n')put('\r');put(*s++);}}
};
void uart_init() {
    output_pin(BZ_UART_TX,true);
    port(BZ_UART_RX)->PIN_CNF[BZ_UART_RX%32]=(GPIO_PIN_CNF_PULL_Pullup<<GPIO_PIN_CNF_PULL_Pos);
    NRF_UART0->PSEL.TXD=BZ_UART_TX;
    NRF_UART0->PSEL.RXD=BZ_UART_RX;
    NRF_UART0->PSEL.RTS=0xFFFFFFFF;
    NRF_UART0->PSEL.CTS=0xFFFFFFFF;
    NRF_UART0->BAUDRATE=UART_BAUDRATE_BAUDRATE_Baud115200;
    NRF_UART0->CONFIG=0;
    NRF_UART0->ENABLE=UART_ENABLE_ENABLE_Enabled;
    NRF_UART0->EVENTS_RXDRDY=0;
    NRF_UART0->EVENTS_ERROR=0;
    NRF_UART0->INTENSET=UART_INTENSET_RXDRDY_Msk|UART_INTENSET_ERROR_Msk;
    NVIC_SetPriority(UART0_UARTE0_IRQn,2); // ISR never calls FreeRTOS.
    NVIC_EnableIRQ(UART0_UARTE0_IRQn);
    NRF_UART0->TASKS_STARTTX=1;
    NRF_UART0->TASKS_STARTRX=1;
}
bool take_byte(char& c) {
    if(rx_tail==rx_head)return false;
    c=static_cast<char>(rx_ring[rx_tail]);rx_tail=(rx_tail+1)%ring_size;return true;
}
void console_task(void*) {
    Command command{};std::size_t length=0;bool discard=false,last_cr=false;
    unsigned stable_button=0;bool button_down=false;
    while(true) {
        // Drop a damaged stream through its next delimiter; never run its tail.
        NVIC_DisableIRQ(UART0_UARTE0_IRQn);
        if(rx_lost){rx_tail=rx_head;rx_lost=false;discard=true;length=0;}
        NVIC_EnableIRQ(UART0_UARTE0_IRQn);
        char c;
        while(take_byte(c)) {
            if(rx_lost) {
                NVIC_DisableIRQ(UART0_UARTE0_IRQn);
                rx_tail=rx_head;rx_lost=false;
                NVIC_EnableIRQ(UART0_UARTE0_IRQn);
                discard=true;length=0;last_cr=false;
                break;
            }
            if(c=='\r'||c=='\n') {
                if(c=='\n'&&last_cr){last_cr=false;continue;}
                last_cr=c=='\r';
                command.line[length]=0;command.rejected=discard;
                if(length||discard) {
                    // Backpressure keeps complete lines intact while a device
                    // command runs; UART overflow above still rejects its tail.
                    (void)xQueueSend(commands,&command,portMAX_DELAY);
                }
                length=0;discard=false;continue;
            }
            last_cr=false;
            if(discard)continue;
            if(c=='\b'||c==127){if(length)--length;continue;}
            if(c<' '&&c!='\t'){discard=true;continue;}
            if(length==baconzero::Application::max_line){discard=true;continue;}
            command.line[length++]=c;
        }
        if(BZ_STATUS_BUTTON>=0) {
            if(!input_pin(BZ_STATUS_BUTTON)) {
                if(stable_button<4)++stable_button;
                if(stable_button==4&&!button_down) {
                    Command status{};std::strcpy(status.line,"status");
                    (void)xQueueSend(commands,&status,0);button_down=true;
                }
            } else {stable_button=0;button_down=false;}
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
void application_task(void*) {
    // Static lifetime; no large driver/codec buffers on a task stack.
    static baconzero::HardwareDevice device;
    static baconzero::Application application(device);
    UartOutput output;
    output.write("\nBaconZero v1.0.0 booting | " BZ_BOARD_NAME "\n");
    device.init();
    application.execute("status",output);
    output.write("Type help. UART 115200 8N1; enable local echo in your terminal.\n");
    // Bound a stalled application independently of the serial task.
    NRF_WDT->CONFIG=1; // Run during CPU sleep, pause while debugger halted.
    NRF_WDT->CRV=15*32768;
    NRF_WDT->RREN=1;
    NRF_WDT->TASKS_START=1;
    Command command{};
    while(true) {
        NRF_WDT->RR[0]=0x6E524635;
        if(xQueueReceive(commands,&command,pdMS_TO_TICKS(250))==pdTRUE) {
            if(command.rejected)output.write("ERROR input overflow or invalid byte; line discarded\n");
            else application.execute(command.line,output);
        }
        const bool on=!device.status().sleeping;
        output_pin(BZ_STATUS_LED,BZ_STATUS_LED_ACTIVE_LOW?!on:on);
        (void)baconzero::board_now_ms(); // Maintain tick rollover extension.
    }
}
}

namespace baconzero {
std::uint64_t board_now_ms() {
    static TickType_t previous=0;static std::uint64_t total=0;
    taskENTER_CRITICAL();
    const TickType_t now=xTaskGetTickCount();
    total+=static_cast<TickType_t>(now-previous);previous=now;
    auto value=total*1000/configTICK_RATE_HZ;
    taskEXIT_CRITICAL();return value;
}
void board_delay_us(std::uint32_t us) {
    while(us) {
        const auto chunk=us>1000?1000:us;
        const auto start=DWT->CYCCNT;
        while(static_cast<std::uint32_t>(DWT->CYCCNT-start)<chunk*64UL)__NOP();
        us-=chunk;
    }
}
}

extern "C" void UART0_UARTE0_IRQHandler() {
    if(NRF_UART0->EVENTS_ERROR) {
        NRF_UART0->EVENTS_ERROR=0;NRF_UART0->ERRORSRC=NRF_UART0->ERRORSRC;rx_lost=true;
    }
    if(NRF_UART0->EVENTS_RXDRDY) {
        NRF_UART0->EVENTS_RXDRDY=0;
        const auto value=static_cast<std::uint8_t>(NRF_UART0->RXD);
        const unsigned next=(rx_head+1)%ring_size;
        if(next==rx_tail)rx_lost=true;
        else {rx_ring[rx_head]=value;__DMB();rx_head=next;}
    }
    __DSB();
}
extern "C" void baconzero_assert_failed(const char*,int) {__disable_irq();while(true)__WFE();}
extern "C" void vApplicationMallocFailedHook() {baconzero_assert_failed(__FILE__,__LINE__);}
extern "C" void vApplicationStackOverflowHook(TaskHandle_t,char*) {baconzero_assert_failed(__FILE__,__LINE__);}
extern "C" void vApplicationIdleHook() {__DSB();__WFI();}

void baconzero_main() {
    CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT=0;DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;
    NRF_CLOCK->EVENTS_HFCLKSTARTED=0;NRF_CLOCK->TASKS_HFCLKSTART=1;
    if(!wait_cycles(NRF_CLOCK->EVENTS_HFCLKSTARTED,20000))baconzero_assert_failed(__FILE__,__LINE__);
    output_pin(BZ_STATUS_LED,BZ_STATUS_LED_ACTIVE_LOW!=0);
    if(BZ_STATUS_BUTTON>=0) port(BZ_STATUS_BUTTON)->PIN_CNF[BZ_STATUS_BUTTON%32]=GPIO_PIN_CNF_PULL_Pullup<<GPIO_PIN_CNF_PULL_Pos;
    uart_init();
    commands=xQueueCreate(4,sizeof(Command));configASSERT(commands);
    configASSERT(xTaskCreate(console_task,"console",512,nullptr,2,nullptr)==pdPASS);
    configASSERT(xTaskCreate(application_task,"device",2048,nullptr,1,nullptr)==pdPASS);
    vTaskStartScheduler();
    baconzero_assert_failed(__FILE__,__LINE__);
}
