#ifndef ARCH_I386_INTERRUPT_FRAME_H
#define ARCH_I386_INTERRUPT_FRAME_H

/* Shared with preprocessed assembly. All slots are four bytes. */
#define IF_GS          0
#define IF_FS          4
#define IF_ES          8
#define IF_DS         12
#define IF_EDI        16
#define IF_ESI        20
#define IF_EBP        24
#define IF_PUSHAL_ESP 28
#define IF_EBX        32
#define IF_EDX        36
#define IF_ECX        40
#define IF_EAX        44
#define IF_VECTOR     48
#define IF_ERROR      52
#define IF_EIP        56
#define IF_CS         60
#define IF_EFLAGS     64
#define IF_SIZE       68

#ifndef __ASSEMBLER__
#include <stddef.h>
#include <stdint.h>

struct interrupt_frame {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, pushal_esp, ebx, edx, ecx, eax;
    uint32_t vector, error;
    uint32_t eip, cs, eflags;
};

#define CHECK_FIELD(field, offset) \
    _Static_assert(offsetof(struct interrupt_frame, field) == offset, "interrupt frame: " #field)
CHECK_FIELD(gs, IF_GS); CHECK_FIELD(fs, IF_FS);
CHECK_FIELD(es, IF_ES); CHECK_FIELD(ds, IF_DS);
CHECK_FIELD(edi, IF_EDI); CHECK_FIELD(esi, IF_ESI);
CHECK_FIELD(ebp, IF_EBP); CHECK_FIELD(pushal_esp, IF_PUSHAL_ESP);
CHECK_FIELD(ebx, IF_EBX); CHECK_FIELD(edx, IF_EDX);
CHECK_FIELD(ecx, IF_ECX); CHECK_FIELD(eax, IF_EAX);
CHECK_FIELD(vector, IF_VECTOR); CHECK_FIELD(error, IF_ERROR);
CHECK_FIELD(eip, IF_EIP); CHECK_FIELD(cs, IF_CS);
CHECK_FIELD(eflags, IF_EFLAGS);
#undef CHECK_FIELD
_Static_assert(sizeof(uint32_t) == 4, "32-bit interrupt slots required");
_Static_assert(sizeof(struct interrupt_frame) == IF_SIZE, "interrupt frame size");

/* Ring 0 only: pushal captured ESP after CPU frame + vector/error (20 bytes). */
static inline uint32_t interrupt_frame_esp(const struct interrupt_frame* frame) {
    return frame->pushal_esp + (IF_SIZE - IF_VECTOR);
}

void isr_handler(const struct interrupt_frame* frame);
void irq_handler(const struct interrupt_frame* frame);
#endif
#endif
