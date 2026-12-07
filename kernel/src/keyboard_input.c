#include <kernel/keyboard.h>
#include <kernel/platform.h>
static struct keyboard_decoder decoder;
static struct keyboard_event queue[KEYBOARD_QUEUE_CAPACITY];
static volatile uint32_t queue_head,queue_tail;
static uint32_t dropped,resyncs;
_Static_assert((KEYBOARD_QUEUE_CAPACITY&(KEYBOARD_QUEUE_CAPACITY-1))==0,"Power of two queue");
void keyboard_input_initialize(void) {
    uintptr_t flags=kernel_arch_irq_save();
    keyboard_decoder_initialize(&decoder);queue_head=queue_tail=dropped=resyncs=0;
    kernel_arch_irq_restore(flags);
}
void keyboard_input_resync(void) {
    uint32_t seq=decoder.sequence,unknown=decoder.unknown,malformed=decoder.malformed;
    keyboard_decoder_initialize(&decoder);
    decoder.sequence=seq;decoder.unknown=unknown;decoder.malformed=malformed;
    if(resyncs!=UINT32_MAX) ++resyncs;
}
void keyboard_input_byte(uint8_t byte) {
    struct keyboard_event event;
    if(!keyboard_decode(&decoder,byte,&event)) return;
    if((uint32_t)(queue_head-queue_tail)==KEYBOARD_QUEUE_CAPACITY) {
        if(dropped!=UINT32_MAX) ++dropped;
        return; /* Drop newest AFTER updating decoder/modifier state. */
    }
    queue[queue_head&(KEYBOARD_QUEUE_CAPACITY-1)]=event;
    __asm__ volatile("" : : : "memory");++queue_head;
}
static bool kbd_pop_locked(struct keyboard_event* event) {
    if(queue_tail==queue_head) return false;
    *event=queue[queue_tail&(KEYBOARD_QUEUE_CAPACITY-1)];
    __asm__ volatile("" : : : "memory");++queue_tail;return true;
}
bool keyboard_poll(struct keyboard_event* event) {
    if(!event) return false;
    uintptr_t flags=kernel_arch_irq_save();bool found=kbd_pop_locked(event);
    kernel_arch_irq_restore(flags);return found;
}
bool keyboard_wait_event(struct keyboard_event* event) {
    if(!event) return false;
    for(;;) {
        uintptr_t flags=kernel_arch_irq_save();
        if(kbd_pop_locked(event)) {kernel_arch_irq_restore(flags);return true;}
        if(!(flags&(1U<<9))) {kernel_arch_irq_restore(flags);return false;}
        kernel_arch_irq_wait(); /* STI; HLT; CLI, no interruptible gap before HLT. */
        kernel_arch_irq_restore(flags);
    }
}
void keyboard_get_stats(struct keyboard_stats* stats) {
    if(!stats) return;
    uintptr_t flags=kernel_arch_irq_save();
    *stats=(struct keyboard_stats){decoder.sequence,dropped,queue_head-queue_tail,
        decoder.unknown,decoder.malformed,resyncs,decoder.modifiers};
    kernel_arch_irq_restore(flags);
}
