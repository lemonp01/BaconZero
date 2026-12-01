#include "bzero/platform/log.h"

#include <stdio.h>

void bzero_platform_log_write(const char *text) {
    if (text != 0) {
        fputs(text, stdout);
    }
}

void bzero_platform_log_vprintf(const char *format, va_list args) {
    if (format != 0) {
        vprintf(format, args);
    }
}
