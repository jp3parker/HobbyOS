#ifndef SYS_FORMAT_H
#define SYS_FORMAT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>

typedef bool (*format_emit_fn)(char c, void* context);
enum format_style { FORMAT_PRINTF, FORMAT_DIAGNOSTIC };
/* Returns characters or -1 on sink failure/limit. No allocation or FP.
 * PRINTF preserves the old subset and unsupported-suffix behavior.
 * DIAGNOSTIC adds d/i/x/X/p and numeric zero/space widths up to 32.
 * No length modifiers. Caller owns va_start/va_end. */
int format_vwrite(format_emit_fn emit, void* context, size_t limit,
                 enum format_style style, const char* format, va_list args);
#endif
