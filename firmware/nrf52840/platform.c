#include "platform.h"
#include "board_validate.h"
#include "hardware_device.h"
#include "baconzero/application.h"
#include "baconzero/handheld.h"
#include "baconzero/user_commands.h"
#include "oled_hal.h"
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdatomic.h>

enum {ring_size=512};
static volatile uint8_t rx_ring[ring_size];
static volatile unsigned rx_head=0,rx_tail=0;
static volatile bool rx_lost=false;
typedef struct { char line[APPLICATION_MAX_LINE+1]; bool rejected; } Command;
static QueueHandle_t commands;
static QueueHandle_t button_events;
static atomic_bool accepting_buttons=false;
static NRF_GPIO_Type* port(int pin) {return pin<32?NRF_P0:NRF_P1;}
static void output_pin(int pin,bool high) {
    if(pin<0)return;
    NRF_GPIO_Type *gpio=port(pin); uint32_t bit=1UL<<(pin%32);
    if(high)gpio->OUTSET=bit;else gpio->OUTCLR=bit;
    gpio->DIRSET=bit;
}
static bool input_pin(int pin) {return (port(pin)->IN&(1UL<<(pin%32)))!=0;}
static bool wait_cycles(volatile uint32_t *event,uint32_t timeout_us){
    const uint32_t start=DWT->CYCCNT;
    while(!(*event)) if((uint32_t)(DWT->CYCCNT-start)>=timeout_us*64UL)return false;
    return true;
}
static void uart_put(char c){
 NRF_UART0->EVENTS_TXDRDY=0;NRF_UART0->TXD=(uint8_t)c;
 (void)wait_cycles(&NRF_UART0->EVENTS_TXDRDY,10000);
}
static void uart_write(void *ctx,const char *s){(void)ctx;while(*s){if(*s=='\n')uart_put('\r');uart_put(*s++);}}
static void uart_init(void) {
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
static bool take_byte(char *c){
    if(rx_tail==rx_head)return false;
    (*c)=(char)(rx_ring[rx_tail]);rx_tail=(rx_tail+1)%ring_size;return true;
}
static void console_task(void *arg) {(void)arg;
    Command command = {0};size_t length=0;bool discard=false,last_cr=false;
    while(true) {
        // Drop a damaged stream through its next delimiter; never run its tail.
        NVIC_DisableIRQ(UART0_UARTE0_IRQn);
        if(rx_lost){rx_tail=rx_head;rx_lost=false;discard=true;length=0;}
        NVIC_EnableIRQ(UART0_UARTE0_IRQn);
        char c;
        while(take_byte(&c)) {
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
            if(length==APPLICATION_MAX_LINE){discard=true;continue;}
            command.line[length++]=c;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
static void buttons_task(void *arg) {(void)arg;
    Buttons buttons={0};
    bool blocked=true;
    while(true) {
        uint8_t pressed=0;
        if(BZ_BUTTON_PREVIOUS>=0&&!input_pin(BZ_BUTTON_PREVIOUS))pressed|=1;
        if(BZ_BUTTON_NEXT>=0&&!input_pin(BZ_BUTTON_NEXT))pressed|=2;
        if(BZ_BUTTON_SELECT>=0&&!input_pin(BZ_BUTTON_SELECT))pressed|=4;
        // Ignore presses while commands run; require all buttons released
        // before accepting a new action. No stale transmit after a slow scan.
        if(!atomic_load(&accepting_buttons)) {blocked=true;buttons=(Buttons){0};}
        else if(blocked) {if(!pressed){blocked=false;buttons=(Buttons){0};}}
        else {
            const ButtonEvent event=buttons_sample(&buttons,pressed,(uint32_t)(board_now_ms()));
            if(event!=ButtonEvent_none)(void)xQueueSend(button_events,&event,0);
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
static void application_task(void *arg) {(void)arg;
    // Static lifetime; no large driver/codec buffers on a task stack.
    static HardwareDevice device;hardware_device_init(&device);
    static CommandExtension extensions;extensions=user_commands();
    static Application application;application_init(&application,&device.device,&extensions);
    static BoardOledTransport oled_bus;
    static Ssd1306 oled;ssd1306_init(&oled,board_oled_transport(&oled_bus));
    static Handheld handheld;handheld_init(&handheld,&device.device,&application,ssd1306_display(&oled));
    Output output={NULL,uart_write};
    output_write(&output,"\nBaconZero v1.0.0 booting | " BZ_BOARD_NAME "\n");
    const bool display_ok=board_oled_init(&oled_bus)&&ssd1306_begin(&oled);
    if(display_ok) {
        Screen boot={0};screen_set(&boot,0,"BACONZERO");screen_set(&boot,2,"Starting hardware...");
        (void)ssd1306_show(&oled,&boot);
    } else output_write(&output,"OLED unavailable or disabled; serial console remains active.\n");
    hardware_probe(&device);
    handheld_begin(&handheld);
    application_execute(&application,"status",&output);
    output_write(&output,"Type help. UART 115200 8N1; enable local echo in your terminal.\n");
    // Bound a stalled application independently of the serial task.
    NRF_WDT->CONFIG=1; // Run during CPU sleep, pause while debugger halted.
    NRF_WDT->CRV=15*32768;
    NRF_WDT->RREN=1;
    NRF_WDT->TASKS_START=1;
    Command command = {0};
    uint64_t display_retry_at=0;
    atomic_store(&accepting_buttons,true);
    while(true) {
        NRF_WDT->RR[0]=0x6E524635;
        if(BZ_OLED_SDA>=0 && !oled.ready_ && board_now_ms()>=display_retry_at){
            atomic_store(&accepting_buttons,false);
            if(board_oled_init(&oled_bus)&&ssd1306_begin(&oled)){
                handheld_begin(&handheld); // Reconnect at home, discarding any TX confirmation.
                output_write(&output,"OLED connected; handheld menu ready.\n");
            }
            display_retry_at=board_now_ms()+3000;
            xQueueReset(button_events);atomic_store(&accepting_buttons,true);
        }
        if(xQueueReceive(commands,&command,pdMS_TO_TICKS(10))==pdTRUE){
            atomic_store(&accepting_buttons,false);
            if(command.rejected)output_write(&output,"ERROR input overflow or invalid byte; line discarded\n");
            else handheld_command(&handheld,command.line,&output);
            xQueueReset(button_events);atomic_store(&accepting_buttons,true);
        } else {
            ButtonEvent event;
            if(xQueueReceive(button_events,&event,0)==pdTRUE){
                atomic_store(&accepting_buttons,false);
                if(oled.ready_)handheld_handle(&handheld,event);
                else if(event==ButtonEvent_select)application_execute(&application,"status",&output);
                xQueueReset(button_events);atomic_store(&accepting_buttons,true);
            }
        }
        const bool on=!device_status(&device.device).sleeping;
        output_pin(BZ_STATUS_LED,BZ_STATUS_LED_ACTIVE_LOW?!on:on);
        (void)board_now_ms(); // Maintain tick rollover extension.
    }
}

uint64_t board_now_ms(void) {
    static TickType_t previous=0;static uint64_t total=0;
    taskENTER_CRITICAL();
    const TickType_t now=xTaskGetTickCount();
    total+=(TickType_t)(now-previous);previous=now;
    uint64_t value=total*1000/configTICK_RATE_HZ;
    taskEXIT_CRITICAL();return value;
}
void board_delay_us(uint32_t us) {
    while(us) {
        const uint32_t chunk=us>1000?1000:us;
        const uint32_t start=DWT->CYCCNT;
        while((uint32_t)(DWT->CYCCNT-start)<chunk*64UL)__NOP();
        us-=chunk;
    }
}

void UART0_UARTE0_IRQHandler(void) {
    if(NRF_UART0->EVENTS_ERROR) {
        NRF_UART0->EVENTS_ERROR=0;NRF_UART0->ERRORSRC=NRF_UART0->ERRORSRC;rx_lost=true;
    }
    if(NRF_UART0->EVENTS_RXDRDY) {
        NRF_UART0->EVENTS_RXDRDY=0;
        const uint8_t value=(uint8_t)(NRF_UART0->RXD);
        const unsigned next=(rx_head+1)%ring_size;
        if(next==rx_tail)rx_lost=true;
        else {rx_ring[rx_head]=value;__DMB();rx_head=next;}
    }
    __DSB();
}
void baconzero_assert_failed(const char *file,int line) {(void)file;(void)line;__disable_irq();while(true)__WFE();}
void vApplicationMallocFailedHook(void) {baconzero_assert_failed(__FILE__,__LINE__);}
void vApplicationStackOverflowHook(TaskHandle_t task,char *name) {(void)task;(void)name;baconzero_assert_failed(__FILE__,__LINE__);}
void vApplicationIdleHook(void) {__DSB();__WFI();}

void baconzero_main(void) {
    CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT=0;DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;
    NRF_CLOCK->EVENTS_HFCLKSTARTED=0;NRF_CLOCK->TASKS_HFCLKSTART=1;
    if(!wait_cycles(&NRF_CLOCK->EVENTS_HFCLKSTARTED,20000))baconzero_assert_failed(__FILE__,__LINE__);
    // Switch on the external module supply first so radios/OLED/NFC power up.
    output_pin(BZ_EXT_POWER,BZ_EXT_POWER_ACTIVE_LOW==0);
    output_pin(BZ_STATUS_LED,BZ_STATUS_LED_ACTIVE_LOW!=0);
    const int pins[]={BZ_BUTTON_PREVIOUS,BZ_BUTTON_NEXT,BZ_BUTTON_SELECT};
    for(unsigned i=0;i<BZ_COUNT(pins);i++){int pin=pins[i];if(pin>=0)port(pin)->PIN_CNF[pin%32]=GPIO_PIN_CNF_PULL_Pullup<<GPIO_PIN_CNF_PULL_Pos;}
    uart_init();
    commands=xQueueCreate(4,sizeof(Command));configASSERT(commands);
    button_events=xQueueCreate(4,sizeof(ButtonEvent));configASSERT(button_events);
    configASSERT(xTaskCreate(console_task,"console",512,NULL,2,NULL)==pdPASS);
    configASSERT(xTaskCreate(buttons_task,"buttons",256,NULL,2,NULL)==pdPASS);
    configASSERT(xTaskCreate(application_task,"device",2048,NULL,1,NULL)==pdPASS);
    vTaskStartScheduler();
    baconzero_assert_failed(__FILE__,__LINE__);
}
