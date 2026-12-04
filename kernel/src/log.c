#include <kernel/log.h>
#include <kernel/platform.h>
#include <kernel/serial.h>
#include <sys/format.h>

static volatile bool active;
static const char* const names[] = { "DEBUG", "INFO", "WARN", "ERROR", "PANIC" };
static bool emit(char c, void* context) {
    (void)context;
    return serial_putc(c);
}

bool klog_vwrite(enum log_level level, const char* format, va_list args) {
    uintptr_t flags = kernel_arch_irq_save();
    if (active) {
        kernel_arch_irq_restore(flags);
        return false;
    }
    active = true;
    const char* name = (unsigned int)level < sizeof(names) / sizeof(names[0]) ? names[level] : "UNKNOWN";
    bool ok = serial_putc('[') && serial_write(name) && serial_write("] ");
    if (ok) ok = format_vwrite(emit, NULL, 512, FORMAT_DIAGNOSTIC, format, args) >= 0;
    /* Terminate truncated lines; serial failure itself is never logged. */
    bool newline = serial_putc('\n');
    active = false;
    kernel_arch_irq_restore(flags);
    return ok && newline;
}

bool klog(enum log_level level, const char* format, ...) {
    va_list args;
    va_start(args, format);
    bool ok = klog_vwrite(level, format, args);
    va_end(args);
    return ok;
}
