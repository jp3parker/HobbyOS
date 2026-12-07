#ifndef ARCH_I386_PIC_H
#define ARCH_I386_PIC_H

#include <stdint.h>
#include <stdbool.h>

void pic_remap(int offset1, int offset2);
void pic_keyboard_enable(bool enable);
void pic_send_eoi(uint8_t irq);
/* False for spurious IRQ7/15. Spurious IRQ15 acknowledges master only. */
bool pic_irq_is_real(uint8_t irq);

#endif
