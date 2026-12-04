#include <kernel/serial.h>
#include <stddef.h>
#include "io.h"

enum { COM1 = 0x3F8, POLL_LIMIT = 100000, STRING_LIMIT = 1024 };
static bool ready;

static bool wait_status(uint8_t mask) {
    for (unsigned int i = 0; i < POLL_LIMIT; ++i) {
        uint8_t status = inb(COM1 + 5);
        if (status == 0xFF) break;
        if ((status & mask) == mask) return true;
    }
    ready = false;
    return false;
}

bool serial_initialize(void) {
    ready = false;
    outb(COM1 + 3, 0x03);    /* Clear any inherited DLAB before touching IER. */
    outb(COM1 + 1, 0);       /* Disable UART interrupts. */
    outb(COM1 + 3, 0x80);    /* Divisor latch access. */
    outb(COM1 + 0, 1);       /* 1.8432 MHz / 16 / 1 = 115200 baud. */
    outb(COM1 + 1, 0);
    outb(COM1 + 3, 0x03);    /* 8 data bits, no parity, one stop bit. */
    outb(COM1 + 2, 0xC7);    /* Enable and clear FIFOs. */

    uint8_t scratch = inb(COM1 + 7);
    outb(COM1 + 7, 0x5A);
    bool scratch_ok = inb(COM1 + 7) == 0x5A;
    outb(COM1 + 7, 0xA5);
    scratch_ok = scratch_ok && inb(COM1 + 7) == 0xA5;
    outb(COM1 + 7, scratch);
    if (!scratch_ok) return false;

    outb(COM1 + 4, 0x1E);    /* Internal loopback; no cable/host required. */
    bool loopback_ok = wait_status(0x20);
    if (loopback_ok) {
        outb(COM1, 0xAE);
        loopback_ok = wait_status(0x01) && inb(COM1) == 0xAE;
    }
    outb(COM1 + 4, 0x03);    /* Normal operation, DTR/RTS, no IRQ gate. */
    ready = loopback_ok;
    return ready;
}

static bool transmit(char c) {
    if (!ready || !wait_status(0x20)) return false;
    outb(COM1, (uint8_t)c);
    return true;
}

bool serial_putc(char c) {
    if (c == '\n' && !transmit('\r')) return false;
    return transmit(c);
}

bool serial_write(const char* text) {
    if (text == NULL) return false;
    for (size_t i = 0; i < STRING_LIMIT; ++i) {
        if (text[i] == '\0') return true;
        if (!serial_putc(text[i])) return false;
    }
    return false;
}
