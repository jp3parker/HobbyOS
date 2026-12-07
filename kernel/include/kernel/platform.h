#ifndef _KERNEL_PLATFORM_H
#define _KERNEL_PLATFORM_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* CPUID availability checked; vendor includes NUL, signature is leaf 1 EAX. */
bool kernel_arch_cpu_identity(char vendor[13],uint32_t* signature);
void kernel_arch_initialize(uint32_t multiboot_magic, uintptr_t multiboot_info);
uintptr_t kernel_arch_irq_save(void);
void kernel_arch_irq_restore(uintptr_t flags);
/* IF must be clear: returns IF clear after one interrupt wakeup. */
void kernel_arch_irq_wait(void);
__attribute__((noreturn)) void kernel_arch_halt(void);
/* Flat, paging-off pointer view only; caller must validate address and span. */
volatile uint8_t* kernel_arch_framebuffer_pointer(uint32_t physical_address);

#endif
