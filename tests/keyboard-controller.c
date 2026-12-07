#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <kernel/keyboard.h>
#include <kernel/platform.h>
#define ARCH_I386_IO_H
static struct {uint8_t byte,status;} pending[1024];
static unsigned front,back,status_reads,data_reads,device_writes,produced,resynced;
static uint8_t config,query_set;
static bool absent,stuck,missing_ack,always_resend,resend_once,config_pending,scan_pending,irq_enabled,noise,bad_response,bad_config;
static uintptr_t flags=1U<<9;
static void push(uint8_t byte,uint8_t status) {assert(back<1024);pending[back].byte=byte;pending[back++].status=status|1;}
static uint8_t inb(uint16_t port) {
    if(port==0x64) {++status_reads;return absent ? 0xff:stuck ? 2:front<back ? pending[front].status:0;}
    assert(port==0x60&&front<back);++data_reads;return pending[front++].byte;
}
static void outb(uint16_t port,uint8_t value) {
    assert(!(flags&(1U<<9)));
    if(port==0x64) {
        if(value==0xad) config|=0x10;
        else if(value==0xae) config&=~0x10;
        else if(value==0x20) push(config|(bad_config ? 0x40:0),0);
        else {assert(value==0x60);config_pending=true;}
        return;
    }
    assert(port==0x60);
    if(config_pending) {config=value;config_pending=false;return;}
    assert(!irq_enabled);++device_writes;
    if(missing_ack) return;
    if(bad_response) {push(0xfc,0);return;}
    if(always_resend||resend_once) {push(0xfe,0);resend_once=false;return;}
    if(noise) {push(0x1e,0);push(0x1e,0x20);push(0x1e,0x80);noise=false;}
    push(0xfa,0);
    if(scan_pending) {if(value==0) push(query_set,0);else assert(value==1);scan_pending=false;}
    else if(value==0xf0) scan_pending=true;
    else assert(value==0xf4||value==0xf5);
}
void pic_keyboard_enable(bool enable) {assert(!(flags&(1U<<9)));irq_enabled=enable;}
uintptr_t kernel_arch_irq_save(void) {uintptr_t old=flags;flags&=~(1U<<9);return old;}
void kernel_arch_irq_restore(uintptr_t old) {if(old&(1U<<9)) flags|=1U<<9;}
void keyboard_input_initialize(void) {assert(!(flags&(1U<<9)));produced=resynced=0;}
void keyboard_input_byte(uint8_t b) {assert(b==0x1e);++produced;}
void keyboard_input_resync(void) {++resynced;}
#include "../kernel/arch/i386/keyboard.c"
static void reset(void) {
    front=back=status_reads=data_reads=device_writes=produced=resynced=0;
    absent=stuck=missing_ack=always_resend=resend_once=config_pending=scan_pending=irq_enabled=noise=bad_response=bad_config=false;
    config=0x62;query_set=1;flags=1U<<9;
}
int main(void) {
    struct keyboard_controller_info info;
    reset();noise=resend_once=true;assert(keyboard_initialize());assert(flags==(1U<<9)&&irq_enabled);
    keyboard_get_controller_info(&info);
    assert(info.status==KBD_READY&&info.scanset==1&&(info.config&0x51)==1&&(config&0x22)==0x22);
    assert(info.responses==1&&info.auxiliary==1&&info.invalid==1&&produced==0);
    push(0x1e,0);flags=0;keyboard_handle_irq();assert(produced==1);
    unsigned reads=data_reads;keyboard_handle_irq();assert(data_reads==reads); /* OBF empty => no data read. */
    push(0x1e,0x20);push(0x1e,0xe0);push(0x1e,0xc0);push(0xfa,0);push(0x1e,0);keyboard_handle_irq();
    assert(produced==2&&resynced==2);
    for(unsigned i=0;i<40;++i) push(0x1e,0);
    reads=data_reads;keyboard_handle_irq();assert(data_reads-reads==16&&controller.budget_exhausted==1);
    keyboard_get_controller_info(&info);assert(flags==0&&info.irqs==4);
    reset();absent=true;assert(!keyboard_initialize());assert(controller.status==KBD_ABSENT&&!irq_enabled&&!data_reads&&flags==(1U<<9));
    reset();stuck=true;assert(!keyboard_initialize());assert(controller.status==KBD_TIMEOUT&&!irq_enabled&&status_reads<=2*KBD_POLL_LIMIT);
    reset();missing_ack=true;assert(!keyboard_initialize());assert(controller.status==KBD_TIMEOUT&&!irq_enabled);
    reset();always_resend=true;assert(!keyboard_initialize());assert(controller.status==KBD_RESEND_LIMIT&&device_writes==3&&!irq_enabled);
    reset();bad_response=true;assert(!keyboard_initialize());assert(controller.status==KBD_RESPONSE&&!irq_enabled);
    reset();bad_config=true;assert(!keyboard_initialize());assert(controller.status==KBD_CONFIG&&!irq_enabled);
    reset();query_set=2;assert(!keyboard_initialize());assert(controller.status==KBD_SCANSET&&!irq_enabled);
    reset();for(unsigned i=0;i<65;++i) push(0x1e,0);assert(!keyboard_initialize());assert(controller.status==KBD_DRAIN_LIMIT&&!irq_enabled);
    reset();flags=0;assert(keyboard_initialize()&&flags==0);keyboard_get_controller_info(NULL);
    puts("Keyboard controller passed: explicit native set 1/translation off, preserved auxiliary config, ACK/RESEND/noise filtering, IF/masking, bounded IRQ/status checks, absent/stuck/missing/wrong-set/drain failures (ASan/UBSan).");
}
