#ifndef BZERO_PLATFORM_TIME_H
#define BZERO_PLATFORM_TIME_H

#include <stdint.h>

void bzero_delay_us(uint32_t delay_us);
void bzero_delay_ms(uint32_t delay_ms);
uint32_t bzero_millis(void);

#endif
