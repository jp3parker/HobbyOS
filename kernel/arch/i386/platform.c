#include <cpuid.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <kernel/gfx.h>
#include <kernel/multiboot.h>
#include <kernel/platform.h>
#include <kernel/timer.h>
#include <kernel/keyboard.h>
#include <kernel/log.h>

#include <kernel/present.h>
#include "gdt.h"
#include "idt.h"

static bool bind_multiboot_framebuffer(uint32_t multiboot_magic, uintptr_t multiboot_info_ptr) {
    if (multiboot_magic != MULTIBOOT_BOOTLOADER_MAGIC || multiboot_info_ptr == 0U) {
        klog(LOG_ERROR, "Framebuffer discovery rejected: invalid Multiboot handoff");
        return false;
    }
    const struct multiboot_info* info = (const struct multiboot_info*)multiboot_info_ptr;
    if ((info->flags & MULTIBOOT_INFO_FLAG_FRAMEBUFFER) == 0U) {
        klog(LOG_WARN, "No Multiboot framebuffer information");
        return false;
    }
    klog(LOG_DEBUG, "Framebuffer discovered: %ux%u bpp=%u pitch=%u address=0x%08x%08x",
         info->framebuffer_width, info->framebuffer_height,
         (unsigned int)info->framebuffer_bpp, info->framebuffer_pitch,
         (unsigned int)(info->framebuffer_addr >> 32), (unsigned int)info->framebuffer_addr);
    klog(LOG_DEBUG, "Framebuffer metadata: type=%u", (unsigned int)info->framebuffer_type);
    if (info->framebuffer_type != MULTIBOOT_FRAMEBUFFER_TYPE_RGB) {
        /* The color union is not RGB metadata for indexed/text framebuffers. */
        klog(LOG_ERROR, "Framebuffer binding rejected: %s", display_status_string(DISPLAY_UNSUPPORTED_TYPE));
        return false;
    }
    klog(LOG_DEBUG, "Framebuffer RGB fields: R=%u/%u G=%u/%u B=%u/%u (position/width)",
         (unsigned int)info->framebuffer_red_field_position, (unsigned int)info->framebuffer_red_mask_size,
         (unsigned int)info->framebuffer_green_field_position, (unsigned int)info->framebuffer_green_mask_size,
         (unsigned int)info->framebuffer_blue_field_position, (unsigned int)info->framebuffer_blue_mask_size);
    const struct gfx_framebuffer framebuffer = {
        .address = info->framebuffer_addr,
        .width = info->framebuffer_width, .height = info->framebuffer_height,
        .pitch = info->framebuffer_pitch, .bits_per_pixel = info->framebuffer_bpp,
        .framebuffer_type = info->framebuffer_type,
        .red_field_position = info->framebuffer_red_field_position, .red_mask_size = info->framebuffer_red_mask_size,
        .green_field_position = info->framebuffer_green_field_position, .green_mask_size = info->framebuffer_green_mask_size,
        .blue_field_position = info->framebuffer_blue_field_position, .blue_mask_size = info->framebuffer_blue_mask_size
    };
    enum display_status status = gfx_bind_framebuffer(&framebuffer);
    if (status != DISPLAY_OK) {
        klog(LOG_ERROR, "Framebuffer binding rejected: %s", display_status_string(status));
        return false;
    }
#ifdef HOBBYOS_PERF
    enum present_mode requested=PRESENT_U8;
    if((info->flags&MULTIBOOT_INFO_FLAG_CMDLINE) && info->cmdline) {
        /* Trusted loader pointer, bounded scan and no IA-32 address wrap. */
        uint64_t available=UINT64_C(0x100000000)-info->cmdline;
        size_t limit=available<160 ? (size_t)available:160;
        requested=present_parse((const char*)(uintptr_t)info->cmdline,limit);
    }
    display_select_present(requested);
#endif
    klog(LOG_INFO,"PRESENT requested=%s active=%s reason=%s",present_name(display_present_requested()),
         present_name(display_present_active()),present_fallback_name(display_present_reason()));
    klog(LOG_INFO, "Framebuffer bound");
    return true;
}

void kernel_arch_initialize(uint32_t multiboot_magic, uintptr_t multiboot_info) {
	gdt_install();
	klog(LOG_INFO, "GDT loaded");
	idt_install();
	klog(LOG_INFO, "IDT loaded; PIC remapped to 0x20/0x28 masks=0xfe/0xff");
	timer_install();
	klog(LOG_INFO, "PIT programmed for approximately 100 Hz");
    bool ready=keyboard_initialize();
    struct keyboard_controller_info keyboard;
    keyboard_get_controller_info(&keyboard);
    klog(ready ? LOG_INFO:LOG_WARN,"Keyboard %s: set=%u translation=%u IRQ1=%s",
         keyboard_status_name(keyboard.status),keyboard.scanset,(keyboard.config>>6)&1,
         ready ? "enabled":"masked");
	gfx_initialize();
	(void) bind_multiboot_framebuffer(multiboot_magic, multiboot_info);
}

uintptr_t kernel_arch_irq_save(void) {
	uintptr_t flags;
	__asm__ volatile ("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
	return flags;
}

void kernel_arch_irq_restore(uintptr_t flags) {
	/* Only IF is ours to restore; callers never enable interrupts from panic. */
	if ((flags & (1U << 9)) != 0U) __asm__ volatile ("sti" : : : "memory");
}

void kernel_arch_halt(void) {
	for (;;) __asm__ volatile ("cli; hlt" : : : "memory");
}

volatile uint8_t* kernel_arch_framebuffer_pointer(uint32_t physical_address) {
    /* Paging is off: this is only a flat pointer view, not an accessibility probe. */
    return (volatile uint8_t*)(uintptr_t)physical_address;
}

bool kernel_arch_cpu_identity(char vendor[13],uint32_t* signature) {
    unsigned a,b,c,d;
    if(!vendor || !signature || __get_cpuid_max(0,NULL)<1) return false;
    __cpuid(0,a,b,c,d);
    for(unsigned i=0;i<4;++i) {
        vendor[i]=(char)(b>>(i*8));vendor[i+4]=(char)(d>>(i*8));vendor[i+8]=(char)(c>>(i*8));
    }
    vendor[12]=0;__cpuid(1,a,b,c,d);*signature=a;return true;
}

void kernel_arch_irq_wait(void) {
    __asm__ volatile("sti; hlt; cli" : : : "memory");
}
