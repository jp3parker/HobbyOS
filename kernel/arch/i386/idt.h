#ifndef ARCH_I386_IDT_H
#define ARCH_I386_IDT_H

#include <stdint.h>
#include <stddef.h>

struct idt_entry {
    uint16_t base_low;
    uint16_t sel;
    uint8_t  always0;
    uint8_t  flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

_Static_assert(sizeof(struct idt_entry) == 8, "IA-32 IDT gate size");
_Static_assert(offsetof(struct idt_entry, flags) == 5, "IA-32 IDT attributes");
_Static_assert(sizeof(struct idt_ptr) == 6, "IA-32 IDTR operand size");

void idt_install(void);

#endif
