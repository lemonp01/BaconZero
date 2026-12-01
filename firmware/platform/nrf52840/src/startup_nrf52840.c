#include <stdint.h>

typedef void (*interrupt_handler_t)(void);

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

int main(void);
void __libc_init_array(void);
void Reset_Handler(void);
void Default_Handler(void);
void SVC_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);

#define WEAK_DEFAULT(name) void name(void) __attribute__((weak, alias("Default_Handler")))

WEAK_DEFAULT(NMI_Handler);
WEAK_DEFAULT(HardFault_Handler);
WEAK_DEFAULT(MemManage_Handler);
WEAK_DEFAULT(BusFault_Handler);
WEAK_DEFAULT(UsageFault_Handler);
WEAK_DEFAULT(DebugMon_Handler);

__attribute__((section(".isr_vector"), used))
const interrupt_handler_t bzero_vector_table[] = {
    (interrupt_handler_t)(uintptr_t)&_estack,
    Reset_Handler,
    NMI_Handler,
    HardFault_Handler,
    MemManage_Handler,
    BusFault_Handler,
    UsageFault_Handler,
    0,
    0,
    0,
    0,
    SVC_Handler,
    DebugMon_Handler,
    0,
    PendSV_Handler,
    SysTick_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler,
};

void Reset_Handler(void) {
    volatile uint32_t *vector_table_offset = (volatile uint32_t *)0xE000ED08UL;
    volatile uint32_t *coprocessor_access = (volatile uint32_t *)0xE000ED88UL;
    volatile uint32_t *systick_control = (volatile uint32_t *)0xE000E010UL;
    volatile uint32_t *nvic_disable = (volatile uint32_t *)0xE000E180UL;
    volatile uint32_t *nvic_clear_pending = (volatile uint32_t *)0xE000E280UL;

    __asm volatile("cpsid i" ::: "memory");
    *systick_control = 0U;
    nvic_disable[0] = UINT32_MAX;
    nvic_disable[1] = UINT32_MAX;
    nvic_clear_pending[0] = UINT32_MAX;
    nvic_clear_pending[1] = UINT32_MAX;

    *vector_table_offset = (uint32_t)(uintptr_t)bzero_vector_table;
    *coprocessor_access |= 0xFUL << 20U;
    __asm volatile("dsb");
    __asm volatile("isb");

    uint32_t *source = &_sidata;
    for (uint32_t *destination = &_sdata; destination < &_edata;) {
        *destination++ = *source++;
    }

    for (uint32_t *destination = &_sbss; destination < &_ebss;) {
        *destination++ = 0U;
    }

    __libc_init_array();
    __asm volatile("cpsie i" ::: "memory");
    (void)main();
    Default_Handler();
}

void Default_Handler(void) {
    __asm volatile("cpsid i" ::: "memory");
    for (;;) {
        __asm volatile("wfe");
    }
}
