#include <stdint.h>
#include <kernel/timer.h>
#include <kernel/keyboard.h>
#include <kernel/panic.h>
#include "pic.h"

struct register_frame {
    uint32_t ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t int_no;
    uint32_t err_code;
    uint32_t eip, cs, eflags, useresp, ss;
};

/* The old assembly stub has no stack-alignment contract. Realign this fatal
 * C boundary without changing the assembly frame (Task 004). No FP here. */
__attribute__((force_align_arg_pointer))
void isr_handler(struct register_frame* r) {
    __asm__ volatile ("cli; cld" : : : "memory", "cc");
    /* These modern/error-code exceptions are misdeclared by the old stubs.
     * int_no is still in its fixed slot; subsequent CPU fields are not. */
    if (r->int_no == 17U || r->int_no == 21U || r->int_no == 29U) {
        kernel_panic("CPU exception vector=%u; unsupported frame layout; registers withheld", r->int_no);
    }
    kernel_panic("CPU exception vector=%u error=0x%08x eip=0x%08x flags=0x%08x",
                 r->int_no, r->err_code, r->eip, r->eflags);
}

void irq_handler(struct register_frame* r) {

    if (r->int_no == 32) {
        timer_handle_irq();
    }

    if (r->int_no == 33) {
        keyboard_handle_irq();
    }

    pic_send_eoi((uint8_t)(r->int_no - 32));
}
