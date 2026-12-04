#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/format.h>
#include <kernel/log.h>

static char output[2048];
static size_t used, fail_after = sizeof(output);
int test_putchar(int c) {
    if (used == fail_after) return EOF;
    output[used++] = (char)c;
    output[used] = '\0';
    return c;
}
int diagnostic_printf(const char*, ...);
static bool capture(char c, void* context) {
    (void)context;
    return test_putchar((unsigned char)c) != EOF;
}
static int formatted(size_t limit, const char* format, ...) {
    used = 0;
    output[0] = '\0';
    va_list args;
    va_start(args, format);
    int result = format_vwrite(capture, NULL, limit, FORMAT_DIAGNOSTIC, format, args);
    va_end(args);
    return result;
}

/* Exercise the actual driver with register-level port mocks, never host I/O. */
#define ARCH_I386_IO_H
static uint8_t registers[8], divisor[2], loopback_byte;
static unsigned int mode, reads;
static bool loopback_pending;
static char wire[2048];
static size_t wire_length;
static bool reenter, interrupts_enabled = true;
static uint8_t inb(uint16_t port) {
    ++reads;
    unsigned int reg = port - 0x3F8;
    if (mode == 1) return 0xFF; /* Missing device. */
    if (reg == 5) {
        if (mode == 3) return 0; /* Stuck transmitter. */
        return 0x20 | ((loopback_pending && mode != 2) ? 1 : 0);
    }
    if (reg == 0 && loopback_pending) {
        loopback_pending = false;
        return loopback_byte;
    }
    return registers[reg];
}
static void outb(uint16_t port, uint8_t value) {
    unsigned int reg = port - 0x3F8;
    if (reg < 2 && (registers[3] & 0x80)) { divisor[reg] = value; return; }
    registers[reg] = value;
    if (reg == 0) {
        if (registers[4] & 0x10) { loopback_byte = value; loopback_pending = true; }
        else {
            assert(wire_length < sizeof(wire)); wire[wire_length++] = (char)value;
            if (reenter) { reenter = false; assert(!klog(LOG_ERROR, "recursive")); }
        }
    }
}
#include "../kernel/arch/i386/serial.c"

uintptr_t kernel_arch_irq_save(void) {
    uintptr_t flags = interrupts_enabled ? 512U : 0U;
    interrupts_enabled = false;
    return flags;
}
void kernel_arch_irq_restore(uintptr_t flags) {
    if (flags & 512U) interrupts_enabled = true;
}
#include "../kernel/src/log.c"

int main(void) {
    assert(formatted(512, "%d %i %u %08x %X %c %s %%", INT_MIN, -1, UINT_MAX,
                     0xABU, 0xABU, 'Z', "ok") > 0);
    assert(strcmp(output, "-2147483648 -1 4294967295 000000ab AB Z ok %") == 0);
    assert(formatted(512, "%05d %5u", -12, 7U) == 11);
    assert(strcmp(output, "-0012     7") == 0);
    assert(formatted(512, "%p", (void*)(uintptr_t)0x1234) == (int)(2 + 2 * sizeof(void*)));
    assert(strncmp(output, "0x", 2) == 0 && strcmp(output + used - 4, "1234") == 0);
    assert(formatted(3, "%s", "abcdef") == -1 && strcmp(output, "abc") == 0);
    assert(formatted(0, "a") == -1 && used == 0);
    fail_after = 2;
    assert(formatted(512, "abcd") == -1 && used == 2);
    fail_after = sizeof(output) - 1;
    used = 0;
    assert(diagnostic_printf("%c %s %u %%", 'A', "ok", UINT_MAX) == 17);
    assert(strcmp(output, "A ok 4294967295 %") == 0);
    used = 0;
    assert(diagnostic_printf("%x then %u", 1U, 2U) == 10);
    assert(strcmp(output, "%x then %u") == 0);
    assert(formatted(512, "%s", (const char*)NULL) == 6);
    assert(formatted(512, "trailing%") == 9);

    registers[3] = 0x80; registers[1] = 0x0F;
    assert(serial_initialize());
    assert(divisor[0] == 1 && divisor[1] == 0 && registers[1] == 0);
    assert(registers[3] == 3 && registers[4] == 3 && registers[2] == 0xC7);
    assert(serial_write("ok\n"));
    assert(wire_length == 4 && memcmp(wire, "ok\r\n", 4) == 0);
    mode = 3; reads = 0;
    assert(!serial_putc('x') && reads == POLL_LIMIT);
    reads = 0;
    assert(!serial_putc('x') && reads == 0); /* Sticky failure. */
    mode = 1; reads = 0;
    assert(!serial_initialize() && reads < 10);
    mode = 2; reads = 0;
    assert(!serial_initialize() && reads <= POLL_LIMIT + 10);
    mode = 0;
    loopback_pending = false;
    assert(serial_initialize());
    wire_length = 0;
    char long_string[1026]; memset(long_string, 'x', sizeof(long_string));
    long_string[1025] = '\0';
    assert(!serial_write(long_string) && wire_length == STRING_LIMIT);
    wire_length = 0;
    reenter = true;
    assert(klog(LOG_INFO, "value=%u", 7U));
    assert(interrupts_enabled && !reenter);
    assert(wire_length == 16 && memcmp(wire, "[INFO] value=7\r\n", 16) == 0);
    wire_length = 0;
    interrupts_enabled = false;
    assert(!klog(LOG_WARN, "%s", long_string));
    assert(!interrupts_enabled && wire_length == 7 + 512 + 2);
    assert(!active);
    puts("Formatter compatibility, bounds, and UART configuration/failure tests passed.");
    return 0;
}
