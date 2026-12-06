#include "interrupt_frame.h"
.code32
.section .text
.extern isr_handler
.extern irq_handler

.macro ISR_NOERR num
.globl isr\num
.type isr\num, @function
isr\num:
    cli
    pushl $0
    pushl $\num
    jmp isr_common_stub
.size isr\num, . - isr\num
.endm

.macro ISR_ERR num
.globl isr\num
.type isr\num, @function
isr\num:
    cli
    pushl $\num
    jmp isr_common_stub
.size isr\num, . - isr\num
.endm

.macro IRQ num
.globl irq\num
.type irq\num, @function
irq\num:
    cli
    pushl $0
    pushl $(\num + 32)
    jmp irq_common_stub
.size irq\num, . - irq\num
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR  10
ISR_ERR  11
ISR_ERR  12
ISR_ERR  13
ISR_ERR  14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21                    # #CP, if CET is supported/enabled
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29                    # #VC on applicable AMD systems (not enabled here)
ISR_ERR  30
ISR_NOERR 31

IRQ 0
IRQ 1
IRQ 2
IRQ 3
IRQ 4
IRQ 5
IRQ 6
IRQ 7
IRQ 8
IRQ 9
IRQ 10
IRQ 11
IRQ 12
IRQ 13
IRQ 14
IRQ 15

# CPU error-code stubs must only receive architectural exceptions, never
# software INT n: INT does not synthesize the exception's error-code word.
.macro COMMON_STUB name, handler
.type \name, @function
\name:
    pushal
    # EAX is already saved. Zero-extend each selector independently.
    xorl %eax, %eax
    movw %ds, %ax
    pushl %eax
    movw %es, %ax
    pushl %eax
    movw %fs, %ax
    pushl %eax
    movw %gs, %ax
    pushl %eax

    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    cld                        # Original DF remains in CPU-saved EFLAGS.

    # EBX is callee-preserved by C; interrupted EBX lives in the frame.
    movl %esp, %ebx
    andl $-16, %esp
    subl $12, %esp
    pushl %ebx                 # cdecl argument; pre-call ESP mod 16 = 0.
    call \handler
    movl %ebx, %esp             # Discard padding using exact saved frame base.

    popl %eax
    movw %ax, %gs
    popl %eax
    movw %ax, %fs
    popl %eax
    movw %ax, %es
    popl %eax
    movw %ax, %ds
    popal
    addl $(IF_EIP - IF_VECTOR), %esp
\name\()_iret:
    iret                       # Restore original EIP, CS, and EFLAGS (DF/IF).
.size \name, . - \name
.endm

COMMON_STUB isr_common_stub, isr_handler
COMMON_STUB irq_common_stub, irq_handler
