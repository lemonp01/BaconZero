#ifndef BZERO_SERVICES_LOG_H
#define BZERO_SERVICES_LOG_H

typedef enum {
    BZERO_LOG_DEBUG = 0,
    BZERO_LOG_INFO,
    BZERO_LOG_WARN,
    BZERO_LOG_ERROR
} bzero_log_level_t;

void bzero_log(bzero_log_level_t level, const char *module, const char *format, ...);

#define bzero_log_debug(module, ...) bzero_log(BZERO_LOG_DEBUG, module, __VA_ARGS__)
#define bzero_log_info(module, ...) bzero_log(BZERO_LOG_INFO, module, __VA_ARGS__)
#define bzero_log_warn(module, ...) bzero_log(BZERO_LOG_WARN, module, __VA_ARGS__)
#define bzero_log_error(module, ...) bzero_log(BZERO_LOG_ERROR, module, __VA_ARGS__)

#endif
