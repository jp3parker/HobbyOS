#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/format.h>

static bool print_character(char c, void* context) {
    (void)context;
    return putchar((unsigned char)c) != EOF;
}

int printf(const char* restrict format, ...) {
    va_list args;
    va_start(args, format);
    int result = format_vwrite(print_character, NULL, INT_MAX, FORMAT_PRINTF, format, args);
    va_end(args);
    return result;
}
