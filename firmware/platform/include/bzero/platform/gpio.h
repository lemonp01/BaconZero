#ifndef BZERO_PLATFORM_GPIO_H
#define BZERO_PLATFORM_GPIO_H

#include <stdbool.h>
#include <stdint.h>

#define BZERO_GPIO_PIN_UNASSIGNED UINT16_MAX

typedef uint16_t bzero_gpio_pin_t;

typedef enum {
    BZERO_GPIO_INPUT = 0,
    BZERO_GPIO_INPUT_PULLUP,
    BZERO_GPIO_INPUT_PULLDOWN,
    BZERO_GPIO_OUTPUT_LOW,
    BZERO_GPIO_OUTPUT_HIGH
} bzero_gpio_mode_t;

bool bzero_gpio_configure(bzero_gpio_pin_t pin, bzero_gpio_mode_t mode);
bool bzero_gpio_write(bzero_gpio_pin_t pin, bool level);
bool bzero_gpio_read(bzero_gpio_pin_t pin, bool *level);

#endif
