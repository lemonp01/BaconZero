#ifndef BZERO_PLATFORM_LOG_H
#define BZERO_PLATFORM_LOG_H

#include <stdarg.h>

void bzero_platform_log_write(const char *text);
void bzero_platform_log_vprintf(const char *format, va_list args);

#endif
