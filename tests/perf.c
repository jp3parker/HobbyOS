#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <kernel/perf_clock.h>
#include <kernel/log.h>
#include <kernel/display.h>
#include <kernel/perf.h>
static _Alignas(16) uint8_t guard[DISPLAY_BACKBUFFER_CAPACITY+128];
static uint8_t comparison[sizeof(guard)];
static uint64_t mock_now;
static uint32_t mock_tick;
static struct perf_clock_info test_clock={.tsc=true,.calibrated=true,.hz=1000000};
volatile uint8_t* kernel_arch_framebuffer_pointer(uint32_t address) { assert(address==0x20000000);return guard+64; }
const char* perf_cal_reason_name(enum perf_cal_reason r) { (void)r;return "MOCK"; }
void perf_clock_initialize(void) {}
uint64_t perf_clock_read(void) { return mock_now; }
const struct perf_clock_info* perf_clock_get_info(void) { return &test_clock; }
uint32_t timer_ticks(void) { return mock_tick; }
bool klog(enum log_level level,const char* fmt,...) {(void)level;(void)fmt;return true;}
#include "../kernel/src/display.c"
#include "../kernel/src/font.c"
#include "../kernel/src/perf.c"
static uint64_t rng=9;
static uint64_t random64(void) { rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }
int main(void) {
    uint64_t n;
    assert(!perf_ratio(1,1,0,&n)); assert(!perf_ratio(UINT64_MAX,UINT64_MAX,1,&n));
    assert(perf_ratio(UINT64_MAX,UINT64_MAX,UINT64_MAX,&n)&&n==UINT64_MAX);
    assert(perf_ratio(1,0,1,&n)&&n==0);
    for(unsigned i=0;i<10000;++i) {
        uint64_t a=random64(),b=random64(),d=random64()|1;
        __uint128_t expected=(__uint128_t)a*b/d;
        bool ok=perf_ratio(a,b,d,&n);
        assert(ok==(expected<=UINT64_MAX)); if(ok) assert(n==(uint64_t)expected);
    }
    assert(perf_elapsed(1,9,&n)&&n==8);assert(!perf_elapsed(UINT64_MAX,1,&n));
    assert(perf_extend_ticks(UINT32_MAX-2U,3)==UINT64_C(0x100000003));
    assert(perf_extend_ticks(UINT64_MAX-1,0)==UINT64_MAX);
    struct perf_stats s={0};assert(perf_accumulate(&s,20));assert(perf_accumulate(&s,10));assert(perf_accumulate(&s,30));
    assert(s.count==3&&s.total==60&&s.minimum==10&&s.maximum==30);
    s.total=UINT64_MAX;assert(!perf_accumulate(&s,1)&&s.dropped==1);
    s.count=UINT32_MAX;s.total=0;assert(!perf_accumulate(&s,0));
    char text[32];assert(perf_fixed(text,sizeof(text),12345,3)&&!strcmp(text,"12.345"));
    assert(perf_fixed(text,sizeof(text),1,3)&&!strcmp(text,"0.001"));
    assert(perf_fixed(text,sizeof(text),UINT64_MAX,0)&&!strcmp(text,"18446744073709551615"));
    assert(!perf_fixed(text,3,1234,0)&&text[0]==0);assert(!perf_fixed(text,sizeof(text),0,7));
    struct gfx_framebuffer f={.address=0x20000000,.width=1024,.height=768,.pitch=4096,.bits_per_pixel=32,.framebuffer_type=1,
        .red_mask_size=8,.red_field_position=16,.green_mask_size=8,.green_field_position=8,.blue_mask_size=8};
    for(unsigned mode=0;mode<3;++mode) {
        if(mode==1) { f.bits_per_pixel=24;f.pitch=3077; }
        if(mode==2) { f.bits_per_pixel=16;f.pitch=2051;f.red_mask_size=5;f.red_field_position=11;f.green_mask_size=6;f.green_field_position=5;f.blue_mask_size=5; }
        memset(guard,0xCD,sizeof(guard));assert(display_bind_framebuffer(&f)==DISPLAY_OK);
        font_draw_text(1020,765,"BOUNDARY",4,0xFFFFFF,0);
        font_draw_text(SIZE_MAX,SIZE_MAX,"NO",2,1,0);font_draw_text(0,0,0,2,1,0);
        font_draw_text(0,0,"NO",0,1,0);font_draw_text(0,0,"NO",5,1,0);
        font_draw_text(0,0,"ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 :./%-=()",2,0xFFFFFF,0);
        for(unsigned mode=0;mode<4;++mode) {
            display_select_present(mode);
            assert(display_present_active()==(f.bits_per_pixel==32 ? mode:PRESENT_U8));
            memset(guard,0xCD,sizeof(guard));display_present();
            if(!mode) memcpy(comparison,guard,sizeof(guard));
            else assert(!memcmp(comparison,guard,sizeof(guard)));
        }
        for(unsigned i=0;i<64;++i) assert(guard[i]==0xCD&&guard[sizeof(guard)-1-i]==0xCD);
        for(unsigned y=0;y<768;++y) for(unsigned x=1024*(f.bits_per_pixel/8);x<f.pitch;++x) assert(guard[64+y*f.pitch+x]==0xCD);
    }
    f.bits_per_pixel=32;f.pitch=4096;f.red_mask_size=f.green_mask_size=f.blue_mask_size=8;f.red_field_position=16;f.green_field_position=8;
    assert(display_bind_framebuffer(&f)==DISPLAY_OK);perf_initialize();
    assert(strstr(lines[15],"TIME=TSC")&&strstr(lines[20],"MTRR CAP="));
    mock_now=1000;perf_end(PERF_CLEAR,0);mock_now=2000;perf_end(PERF_PRESENT,1000);
    mock_now=1000000;window_frames=50;uptime_ticks=100;report(mock_now);
    assert(strstr(lines[1],"FPS=50.00 AVG FRAME=20.000 MS"));
    assert(strstr(lines[2],"CLEAR=1.000 MS"));assert(strstr(lines[5],"3145.728 MB/S"));
    assert(strstr(lines[8],"1024X768 DEPTH=32 PITCH=4096"));
    for(unsigned i=0;i<OVERLAY_LINES;++i) assert(strlen(lines[i])<81);
    struct perf_region custom={.name="custom"};
    mock_now=100;assert(perf_region_end(&custom,40)&&custom.stats.total==60);perf_region_log(&custom);
    assert(!perf_region_end(0,0));assert(perf_get_stats((enum perf_region_id)-1)==0);
    perf_overlay_draw();display_present();
    perf_initialize();assert(regions[PERF_CLEAR].count==0&&regions[PERF_PROBE].count==64&&!backwards);
    mock_now=1;perf_end(PERF_CLEAR,2);assert(backwards&&regions[PERF_CLEAR].dropped==1);
    test_clock.calibrated=false;assert(microseconds(1)==9999);
    regions[PERF_PRESENT]=(struct perf_stats){.total=1,.count=2,.minimum=0,.maximum=1};
    assert(average(PERF_PRESENT)==4999); /* preserve fractional PIT-tick means */
    puts("Profiler/font tests passed: 10000 128-bit arithmetic oracles, wrap/overflow, aggregation, rates, formatting, clipped 16/24/32-bit glyphs and overlay.");
}
