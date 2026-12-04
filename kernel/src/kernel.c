#include <stdint.h>

#include <kernel/donut.h>
#include <kernel/gfx.h>
#include <kernel/platform.h>
#include <kernel/tty.h>
#include <kernel/log.h>
#include <kernel/multiboot.h>
#include <kernel/panic.h>
#include <kernel/serial.h>

static inline void enable_interrupts(void) {
    __asm__ volatile ("sti" : : : "memory");
}

void kernel_main(uint32_t multiboot_magic, uintptr_t multiboot_info) {
    (void)serial_initialize();
    klog(LOG_INFO, "Kernel entry: magic=0x%08x mbi=%p", multiboot_magic, (void*)multiboot_info);
    if (multiboot_magic != MULTIBOOT_BOOTLOADER_MAGIC || multiboot_info == 0U) {
        klog(LOG_ERROR, "Multiboot handoff validation failed");
        kernel_panic("Invalid Multiboot handoff");
    }
    klog(LOG_INFO, "Multiboot handoff validated");
    kernel_arch_initialize(multiboot_magic, multiboot_info);
    enable_interrupts();
    klog(LOG_INFO, "Maskable interrupts enabled");

    if (!gfx_has_framebuffer()) {
        klog(LOG_ERROR, "No usable framebuffer; returning to boot halt loop");
        terminal_writestring("No framebuffer available, using text mode.\n");
        return;
    }

    klog(LOG_INFO, "Entering torus demo");
    donut_demo_run();
}
