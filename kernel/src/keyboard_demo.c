#include <kernel/keyboard.h>
#include <kernel/terminal.h>
#include <kernel/log.h>
#include <kernel/panic.h>
/* Bounded debugger-readable history of actual foreground-consumed events. */
static volatile struct keyboard_event keyboard_demo_recent[64];
static volatile uint32_t keyboard_demo_consumed,keyboard_demo_echoed;
static void keyboard_demo_status(const struct keyboard_event* event) {
    size_t x,y;fbterm_get_cursor(&x,&y);
    (void)fbterm_set_cursor(0,1);
    for(unsigned i=0;i<84;++i) fbterm_putc(' ');
    (void)fbterm_set_cursor(0,1);
    struct keyboard_stats stats;struct keyboard_controller_info info;
    keyboard_get_stats(&stats);keyboard_get_controller_info(&info);
    fbterm_printf("LAST key=%03x DOWN=%u MOD=%02x REP=%u Q=%u DROP=%u IRQ=%u",
        (unsigned)event->key,(unsigned)event->pressed,(unsigned)event->modifiers,
        (unsigned)event->repeat,stats.pending,stats.dropped,info.irqs);
    (void)fbterm_set_cursor(x,y);
}
__attribute__((noreturn)) void keyboard_demo_run(void) {
    if(!fbterm_initialize()) kernel_panic("Keyboard demo terminal unavailable");
    struct keyboard_controller_info info;keyboard_get_controller_info(&info);
    fbterm_write("HobbyOS Task 008B - keyboard input demonstration (NO SHELL)\n\n");
    fbterm_printf("PS/2 %s; native set=%u translation=%u. US ASCII; no native USB.\n",
        keyboard_status_name(info.status),info.scanset,(info.config>>6)&1);
    fbterm_write("Type text. Enter/Backspace/Tab edit; other keys update diagnostic row.\n");
    if(info.status!=KBD_READY) fbterm_write("Input unavailable; IRQ1 masked. Other workloads remain available.\n");
    if(!fbterm_flush()) kernel_panic("Keyboard demo flush failed");
    klog(LOG_INFO,"Keyboard demo ready: foreground event echo; queue capacity=64; no shell");
    for(;;) {
        struct keyboard_event event;
        if(!keyboard_wait_event(&event)) kernel_panic("Keyboard wait requires interrupts enabled");
        unsigned batch=0;
        do {
            keyboard_demo_recent[keyboard_demo_consumed&63]=event;++keyboard_demo_consumed;
            if(event.pressed && event.character && event.character!=27
               && !(event.modifiers&(KMOD_LCTRL|KMOD_RCTRL|KMOD_LALT|KMOD_RALT))) {
                fbterm_putc((char)event.character);++keyboard_demo_echoed;
            }
        } while(++batch<32 && keyboard_poll(&event));
        keyboard_demo_status(&event);
        if(!fbterm_flush()) kernel_panic("Keyboard echo flush failed");
    }
}
