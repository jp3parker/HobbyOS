#include <kernel/timer.h>
#include <kernel/keyboard.h>
#include <kernel/log.h>
#include <kernel/panic.h>
#include "interrupt_frame.h"
#include "pic.h"

static const char* const exception_names[32] = {
    "Divide error", "Debug", "NMI", "Breakpoint", "Overflow", "BOUND range",
    "Invalid opcode", "Device not available", "Double fault", "Coprocessor segment overrun",
    "Invalid TSS", "Segment not present", "Stack fault", "General protection",
    "Page fault", "Reserved", "x87 floating-point", "Alignment check", "Machine check",
    "SIMD floating-point", "Virtualization", "Control protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved", "Hypervisor injection",
    "VMM communication", "Security", "Reserved"
};

void isr_handler(const struct interrupt_frame* frame) {
    /* Assembly has already disabled IF, cleared DF and aligned the C call. */
    uint32_t cr2 = 0;
    if (frame->vector == 14U) __asm__ volatile ("movl %%cr2, %0" : "=r"(cr2));
    const char* name = frame->vector < 32U ? exception_names[frame->vector] : "Unknown";
    klog(LOG_PANIC, "CPU exception vector=%u (%s) error=0x%08x eip=0x%08x cs=0x%04x flags=0x%08x",
         frame->vector, name, frame->error, frame->eip, frame->cs, frame->eflags);
    klog(LOG_PANIC, "eax=0x%08x ebx=0x%08x ecx=0x%08x edx=0x%08x",
         frame->eax, frame->ebx, frame->ecx, frame->edx);
    klog(LOG_PANIC, "esi=0x%08x edi=0x%08x ebp=0x%08x esp=0x%08x",
         frame->esi, frame->edi, frame->ebp, interrupt_frame_esp(frame));
    klog(LOG_PANIC, "ds=0x%04x es=0x%04x fs=0x%04x gs=0x%04x",
         frame->ds, frame->es, frame->fs, frame->gs);
    if (frame->vector == 14U) klog(LOG_PANIC, "cr2=0x%08x", cr2);
    kernel_panic("Fatal CPU exception; halted");
}

void irq_handler(const struct interrupt_frame* frame) {
    if (frame->vector < 32U || frame->vector > 47U) return;
    uint8_t irq = (uint8_t)(frame->vector - 32U);
    if (!pic_irq_is_real(irq)) return;
    if (irq == 0) timer_handle_irq();
    else if (irq == 1) keyboard_handle_irq();
    pic_send_eoi(irq);
}
