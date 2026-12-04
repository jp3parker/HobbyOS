#include <stdbool.h>
#include <stdarg.h>
#include <kernel/log.h>
#include <kernel/panic.h>
#include <kernel/platform.h>
#include <kernel/serial.h>

void kernel_panic(const char* format, ...) {
    (void)kernel_arch_irq_save();
    static volatile bool panicking;
    if (panicking) kernel_arch_halt();
    panicking = true;
    va_list args;
    va_start(args, format);
    bool ok = klog_vwrite(LOG_PANIC, format, args);
    va_end(args);
    if (!ok) (void)serial_write("[PANIC] diagnostic output incomplete or unavailable\n");
    kernel_arch_halt();
}
