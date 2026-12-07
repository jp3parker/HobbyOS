#include <kernel/keyboard.h>
#include <kernel/platform.h>
#include "io.h"
#include "pic.h"
enum { KBD_POLL_LIMIT=50000,KBD_DRAIN=64,KBD_IRQ_BUDGET=16 };
static struct keyboard_controller_info controller;
static void kbd_controller_count(uint32_t* n) {if(*n!=UINT32_MAX) ++*n;}
static bool kbd_write(uint16_t port,uint8_t value) {
    for(unsigned i=0;i<KBD_POLL_LIMIT;++i) {
        uint8_t status=inb(0x64);
        if(status==0xff) {controller.status=KBD_ABSENT;return false;}
        if(!(status&2)) {outb(port,value);return true;}
    }
    controller.status=KBD_TIMEOUT;return false;
}
static bool kbd_read(uint8_t* result) {
    for(unsigned i=0;i<KBD_POLL_LIMIT;++i) {
        uint8_t status=inb(0x64);
        if(status==0xff) {controller.status=KBD_ABSENT;return false;}
        if(!(status&1)) continue;
        uint8_t byte=inb(0x60);
        if(status&0xc0) {kbd_controller_count(&controller.invalid);continue;}
        if(status&0x20) {kbd_controller_count(&controller.auxiliary);continue;}
        *result=byte;return true;
    }
    controller.status=KBD_TIMEOUT;return false;
}
static bool kbd_command(uint8_t command) {
    for(unsigned attempt=0;attempt<3;++attempt) {
        if(!kbd_write(0x60,command)) return false;
        /* Old make/break bytes can race the initial F5; they are discarded
         * during setup, never interpreted as acknowledgements or events. */
        for(unsigned i=0;i<KBD_DRAIN;++i) {
            uint8_t byte;if(!kbd_read(&byte)) return false;
            if(byte==0xfa) return true;
            if(byte==0xfe) break;
            if(byte==0xfc || byte==0xfd) {controller.status=KBD_RESPONSE;return false;}
            kbd_controller_count(&controller.responses);
            if(i==KBD_DRAIN-1) {controller.status=KBD_RESPONSE;return false;}
        }
    }
    controller.status=KBD_RESEND_LIMIT;return false;
}
static bool kbd_config_write(uint8_t config) {return kbd_write(0x64,0x60)&&kbd_write(0x60,config);}
bool keyboard_initialize(void) {
    uintptr_t flags=kernel_arch_irq_save();
    pic_keyboard_enable(false);keyboard_input_initialize();
    controller=(struct keyboard_controller_info){.status=KBD_NOT_INITIALIZED};
    bool success=false;
    uint8_t config=0,readback=0;
    if(!kbd_write(0x64,0xad)) goto done; /* First port only; no controller reset/self-test. */
    for(unsigned i=0;i<KBD_DRAIN;++i) {
        uint8_t status=inb(0x64);
        if(status==0xff) {controller.status=KBD_ABSENT;goto done;}
        if(!(status&1)) break;
        (void)inb(0x60);
        if(i==KBD_DRAIN-1) {controller.status=KBD_DRAIN_LIMIT;goto done;}
    }
    if(!kbd_write(0x64,0x20)||!kbd_read(&config)) goto done;
    /* Preserve auxiliary IRQ/clock and unrelated bits. No translation, IRQ1
     * off while commands are in flight. Enable only the first port afterward. */
    if(!kbd_config_write(config&~0x41U)||!kbd_write(0x64,0xae)) goto done;
    if(!kbd_command(0xf5)||!kbd_command(0xf0)||!kbd_command(1)
        ||!kbd_command(0xf0)||!kbd_command(0)) goto done;
    if(!kbd_read(&controller.scanset)) goto done;
    if(controller.scanset!=1) {controller.status=KBD_SCANSET;goto done;}
    config=(config&~0x51U);
    if(!kbd_config_write(config)||!kbd_write(0x64,0x20)||!kbd_read(&readback)) goto done;
    controller.config=readback;
    if((readback&0x51)!=0 || (readback&~0x51U)!=(config&~0x51U)) {controller.status=KBD_CONFIG;goto done;}
    if(!kbd_command(0xf4)||!kbd_config_write(config|1U)) goto done;
    controller.config=config|1U;
    controller.status=KBD_READY;pic_keyboard_enable(true);success=true;
done:
    if(!success) {
        /* No unbounded recovery or device reset. IRQ1 remains masked; other
         * workloads still boot. Best-effort first-port inhibition is bounded. */
        enum keyboard_status reason=controller.status;
        if(reason!=KBD_ABSENT) (void)kbd_write(0x64,0xad);
        controller.status=reason;
    }
    kernel_arch_irq_restore(flags);return success;
}
void keyboard_handle_irq(void) {
    kbd_controller_count(&controller.irqs);
    if(controller.status!=KBD_READY) return;
    for(unsigned i=0;i<KBD_IRQ_BUDGET;++i) {
        uint8_t status=inb(0x64);
        if(status==0xff || !(status&1)) return;
        uint8_t byte=inb(0x60);kbd_controller_count(&controller.bytes);
        if(status&0x20) {
            kbd_controller_count(&controller.auxiliary);
            if(status&0xc0) kbd_controller_count(&controller.invalid);
            continue; /* An auxiliary error must not reset keyboard modifiers. */
        }
        if(status&0xc0) {kbd_controller_count(&controller.invalid);keyboard_input_resync();continue;}
        if(byte==0xfa || byte==0xfe || byte==0xee || byte==0xfc || byte==0xfd || byte==0 || byte==0xff) {
            kbd_controller_count(&controller.responses);keyboard_input_resync();continue;
        }
        keyboard_input_byte(byte);
    }
    kbd_controller_count(&controller.budget_exhausted);
    /* Common IRQ dispatcher sends exactly one master EOI after this returns. */
}
void keyboard_get_controller_info(struct keyboard_controller_info* info) {
    if(!info) return;
    uintptr_t flags=kernel_arch_irq_save();*info=controller;kernel_arch_irq_restore(flags);
}
const char* keyboard_status_name(enum keyboard_status status) {
    /* Indexed data table, not an IRQ-reachable function-pointer dispatch. */
    static const char* const names[]={"NOT INITIALIZED","READY","ABSENT","TIMEOUT",
        "DRAIN LIMIT","BAD RESPONSE","RESEND LIMIT","SCANSET MISMATCH","CONFIG MISMATCH"};
    return (unsigned)status<sizeof(names)/sizeof(names[0]) ? names[status]:"UNKNOWN";
}
