#include <stdint.h>

#include <kernel/donut.h>
#include <kernel/terminal.h>
#include <kernel/keyboard.h>
#include <kernel/workload.h>
#include <kernel/gfx.h>
#include <kernel/platform.h>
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
    if (!gfx_has_framebuffer()) {
        kernel_panic("No usable framebuffer; graphics disabled; no VGA fallback assumed");
    }
    enable_interrupts();
    klog(LOG_INFO, "Maskable interrupts enabled");

    const struct multiboot_info* info=(const struct multiboot_info*)multiboot_info;
    if ((info->flags & (1U<<2)) && info->cmdline) {
        size_t bound=UINT32_MAX-info->cmdline;
        if(bound>256) bound=256;
        enum kernel_workload workload=workload_select((const char*)(uintptr_t)info->cmdline,bound);
        if(workload==WORKLOAD_KEYBOARD) {
            klog(LOG_INFO,"Entering keyboard demo (no shell)");keyboard_demo_run();
        }
        if(workload==WORKLOAD_TERMINAL) {
            klog(LOG_INFO,"Entering terminal demo (output only)");
            fbterm_demo_run();
        }
    }
    klog(LOG_INFO, "Entering torus demo");
    donut_demo_run();
}
