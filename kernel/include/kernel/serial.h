#ifndef KERNEL_SERIAL_H
#define KERNEL_SERIAL_H
#include <stdbool.h>
bool serial_initialize(void);
bool serial_putc(char c);
/* At most 1024 source characters; LF is transmitted as CRLF. */
bool serial_write(const char* text);
#endif
