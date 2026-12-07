#ifndef KERNEL_WORKLOAD_H
#define KERNEL_WORKLOAD_H
#include <stddef.h>
#include <stdbool.h>
/* Missing, duplicate, malformed or unterminated options select the torus. */
bool workload_terminal_requested(const char* command,size_t capacity);
#endif
