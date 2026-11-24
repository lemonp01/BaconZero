#include "nrf.h"
extern void baconzero_main(void);
void baconzero_start(void){baconzero_main();__disable_irq();for(;;)__WFE();}
