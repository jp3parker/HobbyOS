#ifndef KERNEL_PANIC_H
#define KERNEL_PANIC_H
__attribute__((noreturn)) void kernel_panic(const char* format, ...);
#endif
