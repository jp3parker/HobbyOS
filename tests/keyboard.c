#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <kernel/keyboard.h>
#include <kernel/platform.h>
static uintptr_t test_flags=1U<<9;
static unsigned waits;
uintptr_t kernel_arch_irq_save(void) {uintptr_t f=test_flags;test_flags&=~(1U<<9);return f;}
void kernel_arch_irq_restore(uintptr_t f) {if(f&(1U<<9)) test_flags|=1U<<9;}
void kernel_arch_irq_wait(void) {
    assert(!(test_flags&(1U<<9)));++waits;
    /* Pending input is delivered at STI-HLT, then returns IF clear. */
    keyboard_input_byte(0x1e);
}
#include "../kernel/src/keyboard_decode.c"
#include "../kernel/src/keyboard_input.c"
static struct keyboard_decoder d;
static struct keyboard_event event;
static struct keyboard_event decode(uint8_t b) {assert(keyboard_decode(&d,b,&event));return event;}
static void bytes(const uint8_t* data,size_t length) {
    for(size_t i=0;i<length;++i) assert(!keyboard_decode(&d,data[i],&event));
}
int main(void) {
    keyboard_decoder_initialize(&d);
    assert(decode(0x1e).character=='a');assert(decode(0x1e).repeat);
    assert(!decode(0x9e).pressed&&event.character==0);
    assert(decode(0x2a).modifiers==KMOD_LSHIFT);assert(decode(0x36).modifiers==(KMOD_LSHIFT|KMOD_RSHIFT));
    assert(decode(0xaa).modifiers==KMOD_RSHIFT);assert(decode(0x1e).character=='A');decode(0x9e);
    decode(0xb6);decode(0x3a);assert(d.modifiers==KMOD_CAPS);
    decode(0x3a);assert(d.modifiers==KMOD_CAPS&&event.repeat);decode(0xba);
    assert(decode(0x1e).character=='A');decode(0x9e);decode(0x2a);
    assert(decode(0x1e).character=='a');decode(0x9e);decode(0xaa);
    decode(0x3a);decode(0xba);assert(d.modifiers==0);
    const char* plain="1234567890-=";const char* shifted="!@#$%^&*()_+";
    for(unsigned i=0;i<12;++i) {
        assert(decode(2+i).character==plain[i]);decode(0x82+i);decode(0x2a);
        assert(decode(2+i).character==shifted[i]);decode(0x82+i);decode(0xaa);
    }
    const uint8_t punct[]={26,27,39,40,41,43,51,52,53};
    const char* lower="[];'`\\,./";const char* upper="{}:\"~|<>?";
    for(unsigned i=0;i<sizeof(punct);++i) {
        assert(decode(punct[i]).character==lower[i]);decode(punct[i]|0x80);decode(0x2a);
        assert(decode(punct[i]).character==upper[i]);decode(punct[i]|0x80);decode(0xaa);
    }
    decode(0x1d);assert(!keyboard_decode(&d,0xe0,&event));decode(0x1d);
    assert(d.modifiers==(KMOD_LCTRL|KMOD_RCTRL));decode(0x9d);assert(d.modifiers==KMOD_RCTRL);
    assert(!keyboard_decode(&d,0xe0,&event));decode(0x9d);assert(!d.modifiers);
    decode(0x38);assert(!keyboard_decode(&d,0xe0,&event));decode(0x38);
    assert(d.modifiers==(KMOD_LALT|KMOD_RALT));decode(0xb8);
    assert(!keyboard_decode(&d,0xe0,&event));decode(0xb8);assert(!d.modifiers);
    const uint8_t nav[]={0x47,0x48,0x4b,0x4d,0x4f,0x50,0x53};
    for(unsigned i=0;i<sizeof(nav);++i) {
        assert(!keyboard_decode(&d,0xe0,&event));assert(decode(nav[i]).key==(0x100|nav[i]));assert(!event.character);
        assert(!keyboard_decode(&d,0xe0,&event));assert(!decode(nav[i]|0x80).pressed);
    }
    const uint8_t special[]={1,14,15,28,57};const char chars[]={27,'\b','\t','\n',' '};
    for(unsigned i=0;i<sizeof(special);++i) {assert(decode(special[i]).character==chars[i]);decode(special[i]|0x80);}
    const uint8_t pause[]={0xe1,0x1d,0x45,0xe1,0x9d,0xc5};bytes(pause,sizeof(pause));assert(!d.modifiers);
    const uint8_t print[]={0xe0,0x2a,0xe0,0x37,0xe0,0xb7,0xe0,0xaa};bytes(print,sizeof(print));assert(!d.modifiers);
    const uint8_t malformed[]={0xe1,0x1d,0x1e,0xe1,0x9d,0xc5,0xe0,0x2a,0x1e,0x1e,0xe0,0xe1,0x1d,0x45,0xe1,0x9d,0xc5};
    bytes(malformed,sizeof(malformed));assert(d.malformed==3&&!d.modifiers);
    assert(!keyboard_decode(&d,0x7f,&event));assert(!keyboard_decode(&d,0xe0,&event));assert(!keyboard_decode(&d,0x5b,&event));
    assert(!keyboard_decode(NULL,0,&event));assert(!keyboard_decode(&d,0,NULL));
    keyboard_input_initialize();struct keyboard_stats stats;
    assert(test_flags==(1U<<9));assert(!keyboard_poll(&event));assert(test_flags==(1U<<9));
    for(unsigned i=0;i<64;++i) keyboard_input_byte(i&1 ? 0x9e:0x1e);
    keyboard_input_byte(0x2a);keyboard_input_byte(0xaa); /* Dropped modifier events still update state. */
    keyboard_get_stats(&stats);assert(stats.pending==64&&stats.dropped==2&&!stats.modifiers);
    for(unsigned i=0;i<64;++i) {assert(keyboard_poll(&event));assert(event.sequence==i+1);}
    assert(!keyboard_poll(&event));
    for(unsigned round=0;round<1000;++round) {
        keyboard_input_byte(0x1e);keyboard_input_byte(0x9e);
        assert(keyboard_poll(&event)&&event.character=='a');assert(keyboard_poll(&event)&&!event.pressed);
    }
    queue_head=queue_tail=UINT32_MAX-1;
    keyboard_input_byte(0x1e);keyboard_input_byte(0x9e);keyboard_input_byte(0x1e);
    for(unsigned i=0;i<3;++i) assert(keyboard_poll(&event));
    assert(!keyboard_poll(&event));
    test_flags=0;assert(!keyboard_wait_event(&event)&&!test_flags);assert(!waits);
    test_flags=1U<<9;assert(keyboard_wait_event(&event)&&event.character=='a');assert(waits==1&&test_flags==(1U<<9));
    keyboard_input_resync();keyboard_get_stats(&stats);assert(stats.resyncs==1&&!stats.modifiers);
    assert(!keyboard_poll(NULL)&&!keyboard_wait_event(NULL));
    puts("Keyboard decoder/queue passed: press/release, US layout, independent modifiers, Caps/repeat, E0/Pause/PrintScreen/malformed, 1000 ring wraps, uint32 wrap, overflow/state, IF preservation and atomic wait (ASan/UBSan).");
}
