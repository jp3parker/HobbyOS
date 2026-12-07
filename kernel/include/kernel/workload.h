#ifndef KERNEL_WORKLOAD_H
#define KERNEL_WORKLOAD_H
#include <stddef.h>
#include <stdbool.h>
/* Missing, duplicate, malformed or unterminated options select the torus. */
enum kernel_workload { WORKLOAD_TORUS,WORKLOAD_TERMINAL,WORKLOAD_KEYBOARD };
enum kernel_workload workload_select(const char* command,size_t capacity);
bool workload_terminal_requested(const char* command,size_t capacity);
#endif
