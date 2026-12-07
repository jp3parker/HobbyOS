#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "../kernel/arch/i386/interrupt_frame.h"
#include "../kernel/arch/i386/idt.h"

#define ARCH_I386_IO_H
struct write { uint16_t port; uint8_t value; };
static struct write writes[64];
static unsigned int count, reads;
static uint8_t master_isr, slave_isr;
static void outb(uint16_t port, uint8_t value) {
    assert(count < 64);
    writes[count++] = (struct write){port, value};
}
static uint8_t inb(uint16_t port) {
    ++reads;
    assert(count && writes[count - 1].port == port && writes[count - 1].value == 0x0B);
    assert(port == 0x20 || port == 0xA0);
    return port == 0x20 ? master_isr : slave_isr;
}
static void io_wait(void) { outb(0x80, 0); }
#include "../kernel/arch/i386/pic.c"

static void expect(unsigned int i, uint16_t port, uint8_t value) {
    assert(writes[i].port == port && writes[i].value == value);
}

int main(void) {
    struct interrupt_frame frame = { .pushal_esp = 0x12340000 };
    assert(interrupt_frame_esp(&frame) == 0x12340014);
    pic_remap(0x20, 0x28);
    static const struct write initialization[] = {
        {0x21,0xFF},{0xA1,0xFF}, {0x20,0x11},{0xA0,0x11},
        {0x21,0x20},{0xA1,0x28}, {0x21,0x04},{0xA1,0x02},
        {0x21,0x01},{0xA1,0x01}, {0x21,0xFE},{0xA1,0xFF}
    };
    assert(count == 24 && reads == 0); /* No inherited masks. */
    for (unsigned int i = 0; i < 12; ++i) {
        expect(i*2, initialization[i].port, initialization[i].value);
        expect(i*2+1, 0x80, 0);
    }
    count=0;pic_keyboard_enable(true);assert(count==2);expect(0,0x21,0xfc);expect(1,0x80,0);
    count=0;pic_keyboard_enable(false);assert(count==2);expect(0,0x21,0xfe);expect(1,0x80,0);
    count = 0;
    assert(pic_irq_is_real(0)); pic_send_eoi(0);
    assert(count == 1); expect(0, 0x20, 0x20);
    count = 0; master_isr = 0;
    assert(!pic_irq_is_real(7));
    assert(count == 1); expect(0, 0x20, 0x0B); /* No EOI. */
    count = 0; master_isr = 0x80;
    assert(pic_irq_is_real(7)); pic_send_eoi(7);
    assert(count == 2); expect(1, 0x20, 0x20);
    count = 0; slave_isr = 0;
    assert(!pic_irq_is_real(15));
    assert(count == 2); expect(0, 0xA0, 0x0B); expect(1, 0x20, 0x20);
    count = 0; slave_isr = 0x80;
    assert(pic_irq_is_real(15)); pic_send_eoi(15);
    assert(count == 3); expect(0, 0xA0, 0x0B);
    expect(1, 0xA0, 0x20); expect(2, 0x20, 0x20);
    count = 0;
    assert(!pic_irq_is_real(16)); pic_send_eoi(16);
    assert(count == 0);
    puts("Interrupt frame/IDT layout, deterministic masks, delays, real/spurious IRQ7/15 and EOI ordering passed.");
    return 0;
}
