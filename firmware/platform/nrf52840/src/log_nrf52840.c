#include "bzero/platform/log.h"

#include "bzero_config.h"

void bzero_platform_log_write(const char *text) {
    BZERO_UNUSED(text);
}

void bzero_platform_log_vprintf(const char *format, va_list args) {
    BZERO_UNUSED(format);
    BZERO_UNUSED(args);
}
