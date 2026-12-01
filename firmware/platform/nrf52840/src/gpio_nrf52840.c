#include "bzero/platform/gpio.h"

#include <stddef.h>

enum {
    NRF_GPIO_PORT_STRIDE = 0x300U,
    NRF_GPIO_OUTSET_OFFSET = 0x508U,
    NRF_GPIO_OUTCLR_OFFSET = 0x50CU,
    NRF_GPIO_IN_OFFSET = 0x510U,
    NRF_GPIO_DIRSET_OFFSET = 0x518U,
    NRF_GPIO_DIRCLR_OFFSET = 0x51CU,
    NRF_GPIO_PIN_CNF_OFFSET = 0x700U,
    NRF_GPIO_PIN_COUNT = 48U,
};

#define NRF_GPIO_BASE 0x50000000UL

static volatile uint32_t *gpio_register(bzero_gpio_pin_t pin, uintptr_t offset) {
    uintptr_t port_offset = ((uintptr_t)pin / 32U) * NRF_GPIO_PORT_STRIDE;
    return (volatile uint32_t *)(NRF_GPIO_BASE + port_offset + offset);
}

static bool gpio_pin_valid(bzero_gpio_pin_t pin) {
    return pin != BZERO_GPIO_PIN_UNASSIGNED && pin < NRF_GPIO_PIN_COUNT;
}

bool bzero_gpio_configure(bzero_gpio_pin_t pin, bzero_gpio_mode_t mode) {
    if (!gpio_pin_valid(pin)) {
        return false;
    }

    uint32_t bit = 1UL << ((uint32_t)pin % 32U);
    uint32_t pin_config = 0U;

    switch (mode) {
    case BZERO_GPIO_INPUT:
        break;
    case BZERO_GPIO_INPUT_PULLUP:
        pin_config = 3UL << 2U;
        break;
    case BZERO_GPIO_INPUT_PULLDOWN:
        pin_config = 1UL << 2U;
        break;
    case BZERO_GPIO_OUTPUT_LOW:
        *gpio_register(pin, NRF_GPIO_OUTCLR_OFFSET) = bit;
        pin_config = (1UL << 0U) | (1UL << 1U);
        break;
    case BZERO_GPIO_OUTPUT_HIGH:
        *gpio_register(pin, NRF_GPIO_OUTSET_OFFSET) = bit;
        pin_config = (1UL << 0U) | (1UL << 1U);
        break;
    default:
        return false;
    }

    *gpio_register(pin, NRF_GPIO_PIN_CNF_OFFSET +
                            (((uintptr_t)pin % 32U) * sizeof(uint32_t))) = pin_config;

    if (mode == BZERO_GPIO_OUTPUT_LOW || mode == BZERO_GPIO_OUTPUT_HIGH) {
        *gpio_register(pin, NRF_GPIO_DIRSET_OFFSET) = bit;
    } else {
        *gpio_register(pin, NRF_GPIO_DIRCLR_OFFSET) = bit;
    }

    return true;
}

bool bzero_gpio_write(bzero_gpio_pin_t pin, bool level) {
    if (!gpio_pin_valid(pin)) {
        return false;
    }

    uint32_t bit = 1UL << ((uint32_t)pin % 32U);
    *gpio_register(pin, level ? NRF_GPIO_OUTSET_OFFSET : NRF_GPIO_OUTCLR_OFFSET) = bit;
    return true;
}

bool bzero_gpio_read(bzero_gpio_pin_t pin, bool *level) {
    if (!gpio_pin_valid(pin) || level == NULL) {
        return false;
    }

    uint32_t bit = 1UL << ((uint32_t)pin % 32U);
    *level = (*gpio_register(pin, NRF_GPIO_IN_OFFSET) & bit) != 0U;
    return true;
}
