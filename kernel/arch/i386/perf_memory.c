#include <kernel/perf_memory.h>
const char* perf_memory_type(unsigned type) {
    switch(type) {case 0:return "UC";case 1:return "WC";case 4:return "WT";case 5:return "WP";case 6:return "WB";default:return "UNKNOWN";}
}
static bool type_known(unsigned t) {return t==0||t==1||t==4||t==5||t==6;}
struct perf_mtrr_decoded perf_mtrr_decode(struct perf_mtrr_raw r,unsigned bits,uint64_t first,uint64_t last) {
    struct perf_mtrr_decoded d={.valid=(r.mask&(1U<<11))!=0,.type=(uint8_t)r.base};
    if(!d.valid) {d.known=true;return d;}
    if(bits<32||bits>52||!type_known(d.type)) return d;
    uint64_t physical=(UINT64_C(1)<<bits)-1U,addresses=physical&~UINT64_C(4095);
    if((r.base&~(addresses|UINT64_C(255)))||(r.mask&~(addresses|UINT64_C(0x800)))) return d;
    uint64_t size=((~(r.mask&addresses))&physical)+1U;
    d.first=r.base&addresses;
    if(!size||(size&(size-1U))||(d.first&(size-1U))) return d;
    d.last=d.first+size-1U;
    if(d.last>physical) return d;
    d.known=true;d.intersects=first<=d.last&&d.first<=last;return d;
}
struct perf_mtrr_summary perf_mtrr_analyze(const struct perf_clock_info* c,const struct gfx_framebuffer* f) {
    struct perf_mtrr_summary result={0};
    if(!c||!f||!c->cache_msrs_read||!c->mtrr||!f->height||!f->pitch) return result;
    uint64_t span=(uint64_t)f->pitch*f->height;
    if(span-1>UINT64_MAX-f->address) return result;
    uint64_t first=f->address,last=first+span-1;
    if(!(c->mtrr_default&(1U<<11))) {result.known=true;return result;}
    if(c->physical_bits<32||c->physical_bits>52||last>=(UINT64_C(1)<<c->physical_bits)
       ||c->variable_count!=c->variable_read||c->variable_read>PERF_MTRR_RANGES
       ||((c->mtrr_default&(1U<<10))&&first<UINT64_C(0x100000))||!type_known(c->mtrr_default&255U)) return result;
    struct perf_mtrr_decoded ranges[PERF_MTRR_RANGES];
    uint64_t points[PERF_MTRR_RANGES*2+2];unsigned count=0;points[count++]=first;points[count++]=last+1;
    for(unsigned i=0;i<c->variable_read;++i) {
        ranges[i]=perf_mtrr_decode(c->ranges[i],c->physical_bits,first,last);
        if(!ranges[i].known) return result;
        if(ranges[i].valid&&ranges[i].intersects) {
            if(ranges[i].first>first) {points[count++]=ranges[i].first;result.range_boundary=true;}
            if(ranges[i].last<last) {points[count++]=ranges[i].last+1;result.range_boundary=true;}
        }
    }
    for(unsigned i=1;i<count;++i) for(unsigned j=i;j>0&&points[j]<points[j-1];--j) {
        uint64_t value=points[j];points[j]=points[j-1];points[j-1]=value;
    }
    result.known=true;bool initial=true;
    for(unsigned p=0;p+1<count;++p) {
        if(points[p]==points[p+1]) continue;
        unsigned types=0;
        for(unsigned i=0;i<c->variable_read;++i) if(ranges[i].valid&&points[p]>=ranges[i].first&&points[p]<=ranges[i].last)
            types|=1U<<ranges[i].type;
        unsigned type;
        if(!types) type=(unsigned)c->mtrr_default&255U;
        else if(types&1U) type=0; /* UC dominates */
        else if(types==((1U<<4)|(1U<<6))) type=4; /* WT + WB -> WT */
        else if((types&(types-1U))==0) {type=0;while(!(types&(1U<<type))) ++type;}
        else {result.known=false;return result;}
        if(!initial&&result.type!=type) result.type_boundary=true;
        if(initial) {result.type=(uint8_t)type;initial=false;}
    }
    return result;
}
