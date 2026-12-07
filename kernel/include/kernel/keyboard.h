#ifndef KERNEL_KEYBOARD_H
#define KERNEL_KEYBOARD_H
#include <stdbool.h>
#include <stdint.h>
enum { KEYBOARD_QUEUE_CAPACITY=64 };
/* Physical US-position identity = set-1 make code; extended identity adds 0x100. */
enum keyboard_key {
    KEY_ESCAPE=0x01, KEY_BACKSPACE=0x0e, KEY_TAB=0x0f, KEY_ENTER=0x1c,
    KEY_LCTRL=0x1d, KEY_A=0x1e, KEY_LSHIFT=0x2a, KEY_RSHIFT=0x36,
    KEY_LALT=0x38, KEY_SPACE=0x39, KEY_CAPS=0x3a,
    KEY_RCTRL=0x11d, KEY_RALT=0x138, KEY_HOME=0x147, KEY_UP=0x148,
    KEY_LEFT=0x14b, KEY_RIGHT=0x14d, KEY_END=0x14f, KEY_DOWN=0x150, KEY_DELETE=0x153
};
enum keyboard_modifier { KMOD_LSHIFT=1, KMOD_RSHIFT=2, KMOD_LCTRL=4,
    KMOD_RCTRL=8, KMOD_LALT=16, KMOD_RALT=32, KMOD_CAPS=64 };
struct keyboard_event {
    uint16_t key,modifiers;
    uint8_t character,pressed,repeat,reserved;
    uint32_t sequence;
};
_Static_assert(sizeof(struct keyboard_event)==12,"Keyboard event ABI");
struct keyboard_decoder {
    uint8_t down[256];
    uint16_t modifiers;
    uint8_t prefix,position,sequence_kind,damaged;
    uint32_t sequence,unknown,malformed;
};
void keyboard_decoder_initialize(struct keyboard_decoder* decoder);
bool keyboard_decode(struct keyboard_decoder* decoder,uint8_t byte,struct keyboard_event* event);
/* IRQ producer only; hardware-error resync clears held-key state, preserving counters. */
void keyboard_input_initialize(void);
void keyboard_input_byte(uint8_t byte);
void keyboard_input_resync(void);
struct keyboard_stats { uint32_t produced,dropped,pending,unknown,malformed,resyncs; uint16_t modifiers; };
void keyboard_get_stats(struct keyboard_stats* stats);
bool keyboard_poll(struct keyboard_event* event);
/* Blocks using atomic CLI/check/STI-HLT. Returns false for NULL or caller IF=0
 * with an empty queue. Single foreground consumer, no IRQ/NMI/SMP use. */
bool keyboard_wait_event(struct keyboard_event* event);
enum keyboard_status { KBD_NOT_INITIALIZED,KBD_READY,KBD_ABSENT,KBD_TIMEOUT,
    KBD_DRAIN_LIMIT,KBD_RESPONSE,KBD_RESEND_LIMIT,KBD_SCANSET,KBD_CONFIG };
struct keyboard_controller_info {
    enum keyboard_status status;
    uint32_t irqs,bytes,auxiliary,invalid,responses,budget_exhausted;
    uint8_t config,scanset;
};
_Static_assert(sizeof(struct keyboard_controller_info)==32,"Controller diagnostics ABI");
bool keyboard_initialize(void);
void keyboard_handle_irq(void);
void keyboard_get_controller_info(struct keyboard_controller_info* info);
const char* keyboard_status_name(enum keyboard_status status);
__attribute__((noreturn)) void keyboard_demo_run(void);
#endif
