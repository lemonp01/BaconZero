#include "bzero/services/log.h"

#include <stdarg.h>

#include "bzero/platform/log.h"

static const char *level_name(bzero_log_level_t level) {
    switch (level) {
    case BZERO_LOG_DEBUG:
        return "DEBUG";
    case BZERO_LOG_INFO:
        return "INFO";
    case BZERO_LOG_WARN:
        return "WARN";
    case BZERO_LOG_ERROR:
        return "ERROR";
    default:
        return "LOG";
    }
}

void bzero_log(bzero_log_level_t level, const char *module, const char *format, ...) {
    va_list args;

    if (format == 0) {
        return;
    }

    bzero_platform_log_write("[");
    bzero_platform_log_write(level_name(level));
    bzero_platform_log_write("]");
    if (module != 0) {
        bzero_platform_log_write("[");
        bzero_platform_log_write(module);
        bzero_platform_log_write("]");
    }
    bzero_platform_log_write(" ");

    va_start(args, format);
    bzero_platform_log_vprintf(format, args);
    va_end(args);
    bzero_platform_log_write("\n");
}
