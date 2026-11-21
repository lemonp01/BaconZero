#include "nrf.h"
extern "C" void __libc_init_array();
extern void baconzero_main();
extern "C" void _init() {}
extern "C" void _fini() {}
extern "C" {
void* __dso_handle=nullptr;
int __cxa_atexit(void (*)(void*),void*,void*) {return 0;}
void __cxa_pure_virtual() {__disable_irq();while(true)__WFE();}
void baconzero_start() {
    __libc_init_array();
    baconzero_main();
    __disable_irq();while(true)__WFE();
}
}
