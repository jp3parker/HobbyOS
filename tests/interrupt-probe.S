/* Test-only object, linked by the temporary QEMU harness, never normal builds. */
.code32
.section .bss
.align 4
.global probe_before, probe_after
probe_before: .skip 52
probe_after: .skip 52

.section .text
.macro SAVE_SELECTORS
    xorl %eax, %eax
    movw %ds, %ax
    pushl %eax
    movw %es, %ax
    pushl %eax
    movw %fs, %ax
    pushl %eax
    movw %gs, %ax
    pushl %eax
.endm
.macro RESTORE_SELECTORS
    popl %eax
    movw %ax, %gs
    popl %eax
    movw %ax, %fs
    popl %eax
    movw %ax, %es
    popl %eax
    movw %ax, %ds
.endm
.macro SNAPSHOT destination
    pushfl
    pushal
    SAVE_SELECTORS
    movl %esp, %esi
    movl $\destination, %edi
    movl $13, %ecx
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    cld
    rep movsl
    RESTORE_SELECTORS
    popal
    popfl
.endm

.global interrupt_probe
.type interrupt_probe, @function
interrupt_probe:
    pushfl
    cli
    pushal
    SAVE_SELECTORS
    cmpl $0, 56(%esp)           /* cdecl mode, above the 52 saved bytes. */
    jne 1f
    movw $0x08, %ax            /* Readable code selector is legal as data. */
    movw %ax, %ds
    movw %ax, %gs
    movw $0x10, %ax
    movw %ax, %es
    xorw %ax, %ax
    movw %ax, %fs
    jmp 2f
1:
    movw $0x10, %ax
    movw %ax, %ds
    movw $0x08, %ax
    movw %ax, %fs
    xorw %ax, %ax
    movw %ax, %es
    movw %ax, %gs
2:
    pushl $0x403               /* DF=1, IF=0, CF=1. */
    popfl
    movl $0x11223344, %eax
    movl $0x22334455, %ebx
    movl $0x33445566, %ecx
    movl $0x44556677, %edx
    movl $0x55667788, %esi
    movl $0x66778899, %edi
    movl $0x778899AA, %ebp
    SNAPSHOT probe_before
    int $0x20                  /* No-error-code IRQ stub, not an exception test. */
    SNAPSHOT probe_after
    cld
    RESTORE_SELECTORS
    popal
    popfl                      /* Restore caller IF/DF and all original state. */
    ret
.size interrupt_probe, . - interrupt_probe
.section .note.GNU-stack,"",@progbits
