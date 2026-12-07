#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <kernel/present.h>
#include <kernel/perf_memory.h>
static _Alignas(16) uint8_t source[512],destination[512],expected[512];
static unsigned cases;
int main(void) {
    for(unsigned m=0;m<4;++m) for(size_t row=1;row<=39;++row) for(size_t pitch=40;pitch<=48;pitch+=4) {
        for(size_t i=0;i<sizeof(source);++i) source[i]=(uint8_t)(i*37U+19U);
        memset(destination,0xCD,sizeof(destination));memcpy(expected,destination,sizeof(expected));
        for(size_t y=0;y<5;++y) memcpy(expected+16+y*pitch,source+16+y*pitch,row);
        assert(present_copy((enum present_mode)m,destination+16,5*pitch,source+16,5*pitch,row,pitch,5));
        assert(!memcmp(destination,expected,sizeof(destination)));
        for(size_t i=0;i<sizeof(source);++i) assert(source[i]==(uint8_t)(i*37U+19U));
        ++cases;
    }
    for(unsigned m=1;m<4;++m) {
        assert(!present_copy(m,destination+1,100,source,100,16,16,2));
        assert(!present_copy(m,destination,100,source+1,100,16,16,2));
        assert(!present_copy(m,destination,100,source,100,16,17,2));
    }
    assert(!present_copy(PRESENT_U8,destination,100,source,100,2,SIZE_MAX,2));
    assert(!present_copy(PRESENT_U8,destination,16,source,100,16,16,2));
    assert(!present_copy(PRESENT_U8,destination,100,source,16,16,16,2));
    assert(!present_copy(PRESENT_U8,source,100,source,100,16,16,2));
    assert(!present_copy(PRESENT_INVALID,destination,100,source,100,16,16,2));
    assert(!memcmp(destination,expected,sizeof(destination)));
    for(size_t i=0;i<sizeof(source);++i) assert(source[i]==(uint8_t)(i*37U+19U));
    assert(present_parse(0,0)==PRESENT_U8);
    assert(present_parse("kernel fbcopy=u16",40)==PRESENT_U16);
    assert(present_parse("fbcopy=rep32",13)==PRESENT_REP32);
    assert(present_parse("fbcopy=u32",11)==PRESENT_U32);
    assert(present_parse("abc fbcopy=u8",30)==PRESENT_U8);
    assert(present_parse("fbcopy=bad",20)==PRESENT_INVALID);
    assert(present_parse("fbcopy=u8 fbcopy=u32",25)==PRESENT_INVALID);
    assert(present_parse("fbcopy=u32",4)==PRESENT_INVALID);
    struct gfx_framebuffer fb={.address=0xE0000000,.pitch=4096,.bits_per_pixel=32,.framebuffer_type=1};
    enum present_fallback reason;
    for(unsigned m=0;m<4;++m) assert(present_choose(m,&fb,0x100000,0xE0000000,&reason)==m&&reason==PRESENT_COMPATIBLE);
    for(unsigned bits=16;bits<=24;bits+=8) {fb.bits_per_pixel=bits;assert(present_choose(PRESENT_U32,&fb,16,16,&reason)==PRESENT_U8&&reason==PRESENT_REQUIRE_RGB32);}
    fb.bits_per_pixel=32;fb.address++;assert(present_choose(PRESENT_U32,&fb,16,16,&reason)==PRESENT_U8&&reason==PRESENT_REQUIRE_ALIGNMENT);fb.address--;
    fb.pitch=4097;assert(present_choose(PRESENT_U16,&fb,16,16,&reason)==PRESENT_U8);fb.pitch=4096;
    assert(present_choose(PRESENT_INVALID,&fb,16,16,&reason)==PRESENT_U8&&reason==PRESENT_BAD_OPTION);
    /* Real inaccessible pages bound assembly reads/writes. Source page read-only. */
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    uint8_t* s=mmap(0,page*2,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    uint8_t* d=mmap(0,page*2,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(s!=MAP_FAILED&&d!=MAP_FAILED);memset(s,0x5A,page);
    assert(!mprotect(s,page,PROT_READ)&&!mprotect(s+page,page,PROT_NONE)&&!mprotect(d+page,page,PROT_NONE));
    for(unsigned m=0;m<4;++m) {assert(present_copy(m,d+page-64,64,s+page-64,64,64,64,1));assert(!memcmp(d+page-64,s+page-64,64));}
    assert(!munmap(s,page*2)&&!munmap(d,page*2));
    /* Raw MTRR decode + segmentation/overlap rules, deliberately not effective type. */
    struct perf_clock_info c={.cache_msrs_read=true,.mtrr=true,.physical_bits=36,.mtrr_default=0x800};
    fb.height=768;fb.width=1024;
    struct perf_mtrr_summary result=perf_mtrr_analyze(&c,&fb);assert(result.known&&result.type==0&&!result.type_boundary);
    c.variable_count=c.variable_read=1;
    c.ranges[0]=(struct perf_mtrr_raw){.base=0xE0000006,.mask=UINT64_C(0xFFFE00800)}; /* 2MiB WB */
    struct perf_mtrr_decoded range=perf_mtrr_decode(c.ranges[0],36,fb.address,fb.address+3145727);
    assert(range.known&&range.valid&&range.intersects&&range.last==0xE01FFFFF);
    result=perf_mtrr_analyze(&c,&fb);assert(result.known&&result.range_boundary&&result.type_boundary);
    c.ranges[0].mask=UINT64_C(0xFFFC00800); /* 4MiB covers whole framebuffer */
    result=perf_mtrr_analyze(&c,&fb);assert(result.known&&result.type==6&&!result.type_boundary);
    c.variable_read=c.variable_count=2;c.ranges[1]=c.ranges[0];c.ranges[1].base=0xE0000004;
    result=perf_mtrr_analyze(&c,&fb);assert(result.known&&result.type==4); /* WB+WT */
    c.ranges[1].base=0xE0000000;result=perf_mtrr_analyze(&c,&fb);assert(result.known&&result.type==0); /* UC dominates */
    c.ranges[1].base=0xE0000001;assert(!perf_mtrr_analyze(&c,&fb).known); /* WB+WC undefined */
    c.ranges[1].mask^=1U<<23;assert(!perf_mtrr_decode(c.ranges[1],36,fb.address,fb.address+3145727).known);assert(!perf_mtrr_analyze(&c,&fb).known); /* invalid noncontiguous mask */
    c.variable_count=3;assert(!perf_mtrr_analyze(&c,&fb).known);
    c.mtrr_default=0;assert(perf_mtrr_analyze(&c,&fb).known&&perf_mtrr_analyze(&c,&fb).type==0); /* disabled */
    c.mtrr_default=0xC00;c.variable_read=c.variable_count=0;fb.address=0xA0000;assert(!perf_mtrr_analyze(&c,&fb).known);
    fb.address=0xE0000000;c.physical_bits=0;assert(!perf_mtrr_analyze(&c,&fb).known);
    printf("Presentation tests passed: %u byte-identical guarded row/tail cases, alignment/capacity/fallback/selection, read-only source/guard pages, MTRR segmentation and overlap rules.\n",cases);
}
