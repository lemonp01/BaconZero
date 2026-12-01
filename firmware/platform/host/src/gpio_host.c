#include "bzero/platform/host/gpio_host.h"

#include <string.h>

typedef struct {
    bool configured;
    bzero_gpio_mode_t mode;
    bool level;
} host_gpio_state_t;

static host_gpio_state_t g_pins[256];

void bzero_host_gpio_reset(void) {
    memset(g_pins, 0, sizeof(g_pins));
}

bool bzero_gpio_configure(bzero_gpio_pin_t pin, bzero_gpio_mode_t mode) {
    if (pin == BZERO_GPIO_PIN_UNASSIGNED || pin >= 256U) {
        return false;
    }

    g_pins[pin].configured = true;
    g_pins[pin].mode = mode;
    g_pins[pin].level = (mode == BZERO_GPIO_OUTPUT_HIGH);
    return true;
}

bool bzero_gpio_write(bzero_gpio_pin_t pin, bool level) {
    if (pin == BZERO_GPIO_PIN_UNASSIGNED || pin >= 256U || !g_pins[pin].configured) {
        return false;
    }

    if (g_pins[pin].mode != BZERO_GPIO_OUTPUT_LOW &&
        g_pins[pin].mode != BZERO_GPIO_OUTPUT_HIGH) {
        return false;
    }

    g_pins[pin].level = level;
    return true;
}

bool bzero_gpio_read(bzero_gpio_pin_t pin, bool *level) {
    if (pin == BZERO_GPIO_PIN_UNASSIGNED || pin >= 256U || level == 0 ||
        !g_pins[pin].configured) {
        return false;
    }

    *level = g_pins[pin].level;
    return true;
}
