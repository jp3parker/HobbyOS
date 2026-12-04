#ifndef KERNEL_LOG_H
#define KERNEL_LOG_H
#include <stdbool.h>
#include <stdarg.h>
enum log_level { LOG_DEBUG, LOG_INFO, LOG_WARN, LOG_ERROR, LOG_PANIC };
/* One bounded serial line; false on unavailable transport, limit or reentry. */
bool klog(enum log_level level, const char* format, ...);
bool klog_vwrite(enum log_level level, const char* format, va_list args);
#endif
