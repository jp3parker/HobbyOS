#include <limits.h>
#include <stdint.h>
#include <sys/format.h>

struct output {
    format_emit_fn emit;
    void* context;
    size_t limit, written;
};

static bool put(struct output* out, char c) {
    if (out->written >= out->limit || !out->emit(c, out->context)) return false;
    ++out->written;
    return true;
}

static bool text(struct output* out, const char* s) {
    if (s == NULL) s = "(null)";
    while (*s) if (!put(out, *s++)) return false;
    return true;
}

static bool number(struct output* out, uintptr_t value, unsigned int base,
                   bool upper, unsigned int width, char padding, bool negative,
                   bool pointer) {
    char digits[sizeof(uintptr_t) * 8];
    const char* alphabet = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    size_t n = 0;
    do { digits[n++] = alphabet[value % base]; value /= base; } while (value);
    size_t length = n + (negative ? 1U : 0U) + (pointer ? 2U : 0U);
    if (padding == ' ') while (length < width) {
        if (!put(out, ' ')) return false;
        ++length;
    }
    if (negative && !put(out, '-')) return false;
    if (pointer && (!put(out, '0') || !put(out, 'x'))) return false;
    while (length < width) {
        if (!put(out, '0')) return false;
        ++length;
    }
    while (n) if (!put(out, digits[--n])) return false;
    return true;
}

int format_vwrite(format_emit_fn emit, void* context, size_t limit,
                 enum format_style style, const char* format, va_list args) {
    if (emit == NULL || format == NULL) return -1;
    struct output out = { emit, context, limit > INT_MAX ? INT_MAX : limit, 0 };
    while (*format) {
        if (*format != '%') {
            if (!put(&out, *format++)) return -1;
            continue;
        }
        const char* start = format++;
        unsigned int width = 0;
        char padding = ' ';
        if (style == FORMAT_DIAGNOSTIC) {
            if (*format == '0') padding = '0';
            unsigned int scanned = 0;
            while (*format >= '0' && *format <= '9' && scanned < 3) {
                width = width * 10U + (unsigned int)(*format++ - '0');
                ++scanned;
            }
            if (width > 32U) width = 32U;
        }
        char spec = *format;
        if (spec == '%') {
            if (!put(&out, '%')) return -1;
        } else if (spec == 'c') {
            if (!put(&out, (char)va_arg(args, int))) return -1;
        } else if (spec == 's') {
            if (!text(&out, va_arg(args, const char*))) return -1;
        } else if (spec == 'u') {
            if (!number(&out, va_arg(args, unsigned int), 10, false, width, padding, false, false)) return -1;
        } else if (style == FORMAT_DIAGNOSTIC && (spec == 'd' || spec == 'i')) {
            int value = va_arg(args, int);
            unsigned int magnitude = value < 0 ? 0U - (unsigned int)value : (unsigned int)value;
            if (!number(&out, magnitude, 10, false, width, padding, value < 0, false)) return -1;
        } else if (style == FORMAT_DIAGNOSTIC && (spec == 'x' || spec == 'X')) {
            if (!number(&out, va_arg(args, unsigned int), 16, spec == 'X', width, padding, false, false)) return -1;
        } else if (style == FORMAT_DIAGNOSTIC && spec == 'p') {
            if (!number(&out, (uintptr_t)va_arg(args, void*), 16, false,
                        2U + sizeof(uintptr_t) * 2U, '0', false, true)) return -1;
        } else {
            /* Preserve printf's historical literal remainder on unknown syntax. */
            if (!text(&out, start)) return -1;
            break;
        }
        ++format;
    }
    return (int)out.written;
}
