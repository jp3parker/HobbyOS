#include <kernel/present.h>
#include <string.h>

typedef uint16_t alias16 __attribute__((__may_alias__));
typedef uint32_t alias32 __attribute__((__may_alias__));
const char* present_name(enum present_mode m) {
    switch(m) {case PRESENT_U8:return "U8";case PRESENT_U16:return "U16";case PRESENT_U32:return "U32";case PRESENT_REP32:return "REP32";default:return "INVALID";}
}
const char* present_fallback_name(enum present_fallback r) {
    switch(r) {case PRESENT_COMPATIBLE:return "SELECTED";case PRESENT_BAD_OPTION:return "BAD OPTION";case PRESENT_REQUIRE_RGB32:return "REQUIRE RGB32";default:return "REQUIRE ALIGNMENT";}
}
#ifdef HOBBYOS_PERF
enum present_mode present_parse(const char* command,size_t capacity) {
    if(!command) return PRESENT_U8;
    size_t n=0; while(n<capacity && command[n]) ++n;
    if(n==capacity) return PRESENT_INVALID;
    enum present_mode mode=PRESENT_U8; bool seen=false;
    for(size_t i=0;i<n;) {
        while(i<n && (command[i]==' '||command[i]=='\t')) ++i;
        size_t begin=i;while(i<n && command[i]!=' '&&command[i]!='\t') ++i;
        size_t length=i-begin;
        if(length>=7 && memcmp(command+begin,"fbcopy=",7)==0) {
            if(seen) return PRESENT_INVALID;
            seen=true;
            const char* v=command+begin+7;size_t len=length-7;
            if(len==2 && memcmp(v,"u8",2)==0) mode=PRESENT_U8;
            else if(len==3 && memcmp(v,"u16",3)==0) mode=PRESENT_U16;
            else if(len==3 && memcmp(v,"u32",3)==0) mode=PRESENT_U32;
            else if(len==5 && memcmp(v,"rep32",5)==0) mode=PRESENT_REP32;
            else return PRESENT_INVALID;
        }
    }
    return mode;
}
#endif
enum present_mode present_choose(enum present_mode m,const struct gfx_framebuffer* f,
                                 uintptr_t source,uintptr_t destination,enum present_fallback* r) {
    *r=PRESENT_COMPATIBLE;
    if((unsigned)m>=PRESENT_INVALID) {*r=PRESENT_BAD_OPTION;return PRESENT_U8;}
    if(m==PRESENT_U8) return m;
    if(!f || f->framebuffer_type!=1 || f->bits_per_pixel!=32) {*r=PRESENT_REQUIRE_RGB32;return PRESENT_U8;}
    unsigned width=m==PRESENT_U16 ? 2:4;
    if((source|destination|f->address|f->pitch)%width) {*r=PRESENT_REQUIRE_ALIGNMENT;return PRESENT_U8;}
    return m;
}
bool present_copy(enum present_mode m,volatile uint8_t* dst,size_t dst_size,const uint8_t* src,size_t src_size,
                  size_t row_bytes,size_t pitch,size_t rows) {
    if(!dst||!src||!row_bytes||!pitch||!rows||row_bytes>pitch||rows>SIZE_MAX/pitch||(unsigned)m>=PRESENT_INVALID) return false;
#ifndef HOBBYOS_PERF
    /* Only the measured production policy is compiled into ordinary builds. */
    if(m!=PRESENT_U8 && m!=PRESENT_U32) return false;
#endif
    size_t span=rows*pitch;
    uintptr_t d=(uintptr_t)dst,s=(uintptr_t)src;
    if(span>dst_size||span>src_size||span-1>UINTPTR_MAX-d||span-1>UINTPTR_MAX-s) return false;
    if(d<=s ? s-d<span : d-s<span) return false;
    unsigned width=m==PRESENT_U8 ? 1:m==PRESENT_U16 ? 2:4;
    if((s|d|pitch)%width) return false;
    __asm__ volatile("" : : : "memory");
    for(size_t y=0;y<rows;++y) {
        volatile uint8_t* to=dst+y*pitch; const uint8_t* from=src+y*pitch;
        size_t x=0,whole=row_bytes-row_bytes%width;
#ifdef HOBBYOS_PERF
        if(m==PRESENT_REP32) {present_arch_rep32(to,from,whole/4);x=whole;}
        else
#endif
        if(m==PRESENT_U32) for(;x<whole;x+=4) *(volatile alias32*)(to+x)=*(const alias32*)(from+x);
#ifdef HOBBYOS_PERF
        else if(m==PRESENT_U16) for(;x<whole;x+=2) *(volatile alias16*)(to+x)=*(const alias16*)(from+x);
#endif
        for(;x<row_bytes;++x) to[x]=from[x];
    }
    __asm__ volatile("" : : : "memory");
    return true;
}
