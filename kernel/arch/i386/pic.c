#include "pic.h"
#include "io.h"

#define PIC1        0x20
#define PIC2        0xA0
#define PIC1_COMMAND PIC1
#define PIC1_DATA    (PIC1 + 1)
#define PIC2_COMMAND PIC2
#define PIC2_DATA    (PIC2 + 1)

#define PIC_EOI 0x20
static uint8_t pic_master_mask;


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
     * Unmask IRQ0 only; keyboard initialization deliberately enables IRQ1.
     * 0 = enabled, 1 = masked.
     */
    pic_master_mask=0xFE;
    outb(PIC1_DATA, pic_master_mask); io_wait(); /* IRQ0 only until keyboard ready. */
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

void pic_keyboard_enable(bool enable) {
    /* Caller serializes with IF clear; only IRQ1 changes. */
    if(enable) pic_master_mask&=(uint8_t)~2U;else pic_master_mask|=2U;
    outb(PIC1_DATA,pic_master_mask);io_wait();
}
