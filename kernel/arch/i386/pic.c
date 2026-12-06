#include "pic.h"
#include "io.h"

#define PIC1        0x20
#define PIC2        0xA0
#define PIC1_COMMAND PIC1
#define PIC1_DATA    (PIC1 + 1)
#define PIC2_COMMAND PIC2
#define PIC2_DATA    (PIC2 + 1)

#define PIC_EOI 0x20


void pic_remap(int offset1, int offset2) {
    /* Caller keeps IF clear through IDT, PIC, PIT and device initialization. */
    outb(PIC1_DATA, 0xFF); io_wait();
    outb(PIC2_DATA, 0xFF); io_wait();

    outb(PIC1_COMMAND, 0x11); io_wait();
    outb(PIC2_COMMAND, 0x11); io_wait();

    outb(PIC1_DATA, (uint8_t)offset1); io_wait();
    outb(PIC2_DATA, (uint8_t)offset2); io_wait();

    outb(PIC1_DATA, 4); io_wait();
    outb(PIC2_DATA, 2); io_wait();

    outb(PIC1_DATA, 0x01); io_wait();
    outb(PIC2_DATA, 0x01); io_wait();

    /*
     * Unmask IRQ0 for the timer and IRQ1 for keyboard input.
     * 0 = enabled, 1 = masked.
     */
    outb(PIC1_DATA, 0xFC); io_wait(); /* IRQ0 PIT, IRQ1 keyboard only. */
    outb(PIC2_DATA, 0xFF); io_wait(); /* No slave handlers, cascade masked. */
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= 16) return;
    if (irq >= 8) {
        outb(PIC2_COMMAND, PIC_EOI);
    }
    outb(PIC1_COMMAND, PIC_EOI);
}

bool pic_irq_is_real(uint8_t irq) {
    if (irq == 7) {
        outb(PIC1_COMMAND, 0x0B); /* OCW3: read ISR. */
        return (inb(PIC1_COMMAND) & 0x80) != 0;
    }
    if (irq == 15) {
        outb(PIC2_COMMAND, 0x0B);
        if ((inb(PIC2_COMMAND) & 0x80) == 0) {
            outb(PIC1_COMMAND, PIC_EOI); /* Real cascade, no slave ISR bit. */
            return false;
        }
    }
    return irq < 16;
}
