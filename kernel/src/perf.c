#include <kernel/perf.h>
#include <kernel/perf_clock.h>
#include <kernel/display.h>
#include <kernel/font.h>
#include <kernel/present.h>
#include <kernel/perf_memory.h>
#include <kernel/timer.h>
#include <kernel/log.h>
#include <sys/format.h>
#include <stdarg.h>
#include <string.h>

static struct perf_stats regions[PERF_REGION_COUNT];
static const char* names[PERF_REGION_COUNT]={"CLEAR","TRANSFORM","RASTER-SCALE-FORMAT","PRESENT","WAIT","FRAME","OVERLAY","REPORT","EMPTY-API"};
enum { OVERLAY_LINES=24 };
static char lines[OVERLAY_LINES][81];
static uint64_t frame_start, window_start, uptime_ticks, window_frames;
static uint32_t last_refresh,report_sequence;
static struct gfx_framebuffer fb;
static uint64_t bytes_per_frame;
static bool backwards;

struct text_buffer { char* data; size_t used,capacity; };
static bool buffer_emit(char c,void* context) {
    struct text_buffer* b=context;
    if(b->used+1>=b->capacity) return false;
    b->data[b->used++]=c; b->data[b->used]=0; return true;
}
static void line(unsigned n,const char* fmt,...) {
    struct text_buffer b={lines[n],0,sizeof(lines[n])}; lines[n][0]=0;
    va_list args; va_start(args,fmt);
    (void)format_vwrite(buffer_emit,&b,b.capacity-1,FORMAT_DIAGNOSTIC,fmt,args); va_end(args);
}
static const char* number(char* out,uint64_t n,unsigned decimals) {
    return perf_fixed(out,32,n,decimals) ? out : "OVERFLOW";
}
static uint64_t ratio(uint64_t a,uint64_t b,uint64_t d) {
    uint64_t result; return perf_ratio(a,b,d,&result) ? result : UINT64_MAX;
}
static uint64_t microseconds(uint64_t ticks) {
    const struct perf_clock_info* clock=perf_clock_get_info();
    return clock->calibrated ? ratio(ticks,1000000U,clock->hz)
        : ratio(ticks,(uint64_t)TIMER_DIVISOR*1000000U,TIMER_INPUT_HZ);
}
static uint64_t average(unsigned region) {
    return regions[region].count ? microseconds(regions[region].total)/regions[region].count : 0;
}
uint64_t perf_begin(void) { return perf_clock_read(); }
static bool finish(struct perf_stats* stats,uint64_t start) {
    uint64_t end=perf_clock_read(),elapsed;
    if(!perf_elapsed(start,end,&elapsed)) {
        backwards=true;
        if(stats->dropped!=UINT32_MAX) ++stats->dropped;
        return false;
    }
    return perf_accumulate(stats,elapsed);
}
void perf_end(enum perf_region_id id,uint64_t start) {
    if((unsigned)id<PERF_REGION_COUNT) (void)finish(&regions[id],start);
}
bool perf_region_end(struct perf_region* region,uint64_t start) {
    return region ? finish(&region->stats,start) : false;
}
static void log_stats(const char* name,const struct perf_stats* s) {
    char a[32],b[32],c[32],d[32];
    uint64_t avg=s->count ? microseconds(s->total)/s->count : 0;
    klog(LOG_INFO,"PERF region=%s n=%u avg-us=%s min-us=%s max-us=%s total-us=%s dropped=%u",
         name,(unsigned int)s->count,number(a,avg,0),number(b,microseconds(s->minimum),0),
         number(c,microseconds(s->maximum),0),number(d,microseconds(s->total),0),(unsigned int)s->dropped);
}
void perf_region_log(const struct perf_region* region) {
    if(region) log_stats(region->name,&region->stats);
}
const struct perf_stats* perf_get_stats(enum perf_region_id id) {
    return (unsigned)id<PERF_REGION_COUNT ? &regions[id] : 0;
}
static void diagnostic_lines(const struct perf_clock_info* clock) {
    char a[32],b[32],c[32];
    line(8,"FB %uX%u DEPTH=%u PITCH=%u",(unsigned int)fb.width,(unsigned int)fb.height,(unsigned int)fb.bits_per_pixel,(unsigned int)fb.pitch);
    line(9,"FB ADDRESS=0X%08x%08x",(unsigned int)(fb.address>>32),(unsigned int)fb.address);
    line(10,"TSC=%u INV=%u CAL=%u HZ=%s",clock->tsc,clock->invariant,clock->calibrated,number(a,clock->hz,0));
    line(11,"PAIR MIN/AVG/MAX=%s/%s/%s NS",
         number(a,clock->calibrated ? ratio(clock->overhead_min,1000000000U,clock->hz) : 0,0),
         number(b,clock->calibrated&&clock->overhead_samples ? ratio(clock->overhead_total/clock->overhead_samples,1000000000U,clock->hz) : 0,0),
         number(c,clock->calibrated ? ratio(clock->overhead_max,1000000000U,clock->hz) : 0,0));
    if(!clock->calibrated) {
        if(clock->overhead_samples) line(11,"PAIR RAW MIN=%s MAX=%s N=%u",number(a,clock->overhead_min,0),number(b,clock->overhead_max,0),(unsigned int)clock->overhead_samples);
        else line(11,"NATIVE TIMESTAMP PAIR NOT AVAILABLE/REJECTED");
    }
    line(12,"CD=%u NW=%u PG=%u MTRR=%s PAT=%u ERR=%u",(unsigned int)((clock->cr0>>30)&1U),(unsigned int)((clock->cr0>>29)&1U),(unsigned int)(clock->cr0>>31),
         clock->cache_msrs_read&&clock->mtrr ? ((clock->mtrr_default&(1U<<11))?"ON":"OFF") : "UNKNOWN",clock->pat,backwards);
    if(clock->cache_msrs_read)
        line(13,"MTRR DEF=%08x%08x PAT=%08x%08x (RAW)",
             (unsigned int)(clock->mtrr_default>>32),(unsigned int)clock->mtrr_default,
             (unsigned int)(clock->pat_value>>32),(unsigned int)clock->pat_value);
    else line(13,"CACHE MSRS OMITTED - VIRTUAL/UNREVIEWED CPU");
    line(14,"COPY REQUEST=%s ACTIVE=%s %s",present_name(display_present_requested()),
         present_name(display_present_active()),present_fallback_name(display_present_reason()));
    line(15,"TIME=%s CAL=%s TRY=%u GOOD=%u",clock->calibrated ? "TSC":"PIT 10MS",
         perf_cal_reason_name(clock->calibration_reason),(unsigned int)clock->attempts,(unsigned int)clock->accepted);
    unsigned page=report_sequence++;
    unsigned attempt=clock->attempts ? page%clock->attempts:0;
    const struct perf_cal_attempt* cal=&clock->calibration[attempt];
    line(16,"CAL%u %s EDGE=%u PIT=%u",attempt,perf_cal_reason_name(cal->reason),
         (unsigned int)cal->edge_ticks,(unsigned int)cal->pit_ticks);
    line(17,"POLLS EDGE=%u WINDOW=%u CANDIDATE HZ=%s",(unsigned int)cal->edge_polls,(unsigned int)cal->window_polls,number(a,cal->hz,0));
    line(18,"TSC FIRST=%08x%08x LAST=%08x%08x",(unsigned int)(cal->first>>32),(unsigned int)cal->first,
         (unsigned int)(cal->last>>32),(unsigned int)cal->last);
    line(19,"DT=%s BOUNDS PIT25-999 HZ1M-100G",number(a,cal->delta,0));
    line(20,"MTRR CAP=%08x%08x PHYS=%u VAR=%u/%u",(unsigned int)(clock->mtrr_cap>>32),(unsigned int)clock->mtrr_cap,
         (unsigned int)clock->physical_bits,(unsigned int)clock->variable_read,(unsigned int)clock->variable_count);
    if(clock->variable_read) {
        unsigned range=page%clock->variable_read;
        struct perf_mtrr_raw raw=clock->ranges[range];
        struct perf_mtrr_decoded decoded=perf_mtrr_decode(raw,clock->physical_bits,fb.address,fb.address+(uint64_t)fb.pitch*fb.height-1U);
        line(21,"R%u BASE=%08x%08x MASK=%08x%08x",range,(unsigned int)(raw.base>>32),(unsigned int)raw.base,
             (unsigned int)(raw.mask>>32),(unsigned int)raw.mask);
        line(22,"KNOWN=%u V=%u TYPE=%s HIT=%s LO=%08x%08x HI=%08x%08x",decoded.known,decoded.valid,perf_memory_type(decoded.type),
             !decoded.known ? "?":decoded.intersects ? "YES":"NO",(unsigned int)(decoded.first>>32),(unsigned int)decoded.first,
             (unsigned int)(decoded.last>>32),(unsigned int)decoded.last);
    } else {line(21,"VARIABLE MTRRS NOT COLLECTED/ABSENT");line(22,"RAW DATA UNAVAILABLE; NO INFERRED APERTURE TYPE");}
    if(!clock->attempts) {
        line(16,"NO CALIBRATION ATTEMPT - %s",perf_cal_reason_name(clock->calibration_reason));
        line(17,"NO TSC SAMPLE; COARSE PIT ABOUT 10MS");line(18,"TSC FIRST/LAST UNAVAILABLE");
    }
    if(clock->attempts && cal->reason==CAL_EDGE_STALLED) {
        line(18,"NO TSC WINDOW: ALIGNMENT EDGE NOT OBSERVED");line(19,"NO WINDOW DELTA; BOUNDS PIT25-999 HZ1M-100G");
    }
    if(clock->calibration_reason==CAL_OVERHEAD_BACKWARDS||clock->calibration_reason==CAL_OVERHEAD_OVERFLOW) {
        line(18,"PAIR FIRST=%08x%08x LAST=%08x%08x",(unsigned int)(clock->overhead_first>>32),(unsigned int)clock->overhead_first,
             (unsigned int)(clock->overhead_last>>32),(unsigned int)clock->overhead_last);
        line(19,"PAIR DT=%s REJECTED - %s",clock->overhead_last>=clock->overhead_first ? number(a,clock->overhead_last-clock->overhead_first,0):"BACKWARDS",
             perf_cal_reason_name(clock->calibration_reason));
    }
    struct perf_mtrr_summary summary=perf_mtrr_analyze(clock,&fb);
    line(23,"MTRR=%s TYPEBOUND=%s RANGEBOUND=%s EFFECTIVE=UNKNOWN",
         !summary.known ? "UNKNOWN":summary.type_boundary ? "VARIES":perf_memory_type(summary.type),
         !summary.known ? "?":summary.type_boundary ? "YES":"NO",!summary.known ? "?":summary.range_boundary ? "YES":"NO");
}
static void report(uint64_t now) {
    const struct perf_clock_info* clock=perf_clock_get_info();
    uint64_t interval;
    if(!perf_elapsed(window_start,now,&interval)) { backwards=true; interval=0; }
    uint64_t us=microseconds(interval);
    uint64_t fps100=ratio(window_frames,100000000U,us);
    uint64_t avg_frame=window_frames ? us/window_frames : 0;
    uint64_t present_us=average(PERF_PRESENT);
    uint64_t bandwidth=present_us ? ratio(bytes_per_frame,1000000U,present_us) : 0;
    uint64_t up_ms=ratio(uptime_ticks,(uint64_t)TIMER_DIVISOR*1000U,TIMER_INPUT_HZ);
    char a[32],b[32],c[32],d[32];
    line(0,"HOBBYOS PERF %s F%u M%u S%u HV%u",clock->vendor,(unsigned int)clock->family,(unsigned int)clock->model,(unsigned int)clock->stepping,clock->hypervisor);
    line(1,"FPS=%s AVG FRAME=%s MS",us ? number(a,fps100,2) : "N/A",number(b,avg_frame,3));
    line(2,"CLEAR=%s MS XFORM=%s MS",number(a,average(PERF_CLEAR),3),number(b,average(PERF_TRANSFORM),3));
    uint64_t render_us=average(PERF_TRANSFORM),raster_us=average(PERF_RASTER);
    render_us=raster_us>UINT64_MAX-render_us ? UINT64_MAX : render_us+raster_us;
    line(3,"RENDER=%s MS RASTER/SCALE=%s MS",number(a,render_us,3),number(b,raster_us,3));
    line(4,"PRESENT=%s MS WAIT=%s MS",number(a,average(PERF_PRESENT),3),number(b,average(PERF_WAIT),3));
    line(5,"FB=%s MB/S BYTES/FRAME=%s",average(PERF_PRESENT) ? number(a,bandwidth/1000,3) : "N/A",number(b,bytes_per_frame,0));
    line(6,"OVERLAY=%s MS REPORT=%s MS (AVG)",number(a,average(PERF_OVERLAY),3),number(b,average(PERF_REPORT),3));
    line(7,"UPTIME=%s S PIT TICKS=%s",number(a,up_ms,3),number(b,uptime_ticks,0));
    diagnostic_lines(clock);
    klog(LOG_INFO,"PERF window frames=%s elapsed-us=%s fps=%s avg-frame-us=%s",
         number(a,window_frames,0),number(b,us,0),us ? number(c,fps100,2) : "N/A",number(d,avg_frame,0));
    klog(LOG_INFO,"PERF present bytes/frame=%s bandwidth-bytes/s=%s uptime-ms=%s PIT-ticks=%s",
         number(a,bytes_per_frame,0),present_us ? number(b,bandwidth,0) : "N/A",number(c,up_ms,0),number(d,uptime_ticks,0));
    for(unsigned i=0;i<PERF_REGION_COUNT;++i) log_stats(names[i],&regions[i]);
    klog(LOG_DEBUG,"PERF snapshot complete");
    window_start=now; window_frames=0;
}
void perf_initialize(void) {
    memset(regions,0,sizeof(regions)); memset(lines,0,sizeof(lines));
    backwards=false; window_frames=0;report_sequence=0;
    perf_clock_initialize();
    for(unsigned n=0;n<64;++n) { uint64_t start=perf_begin(); perf_end(PERF_PROBE,start); }
    (void)display_get_framebuffer(&fb);
    bytes_per_frame=(uint64_t)fb.width*fb.height*(fb.bits_per_pixel/8U);
    uptime_ticks=timer_ticks(); last_refresh=timer_ticks();
    window_start=perf_begin();
    line(0,"HOBBYOS PERF - COLLECTING FIRST WINDOW");
    diagnostic_lines(perf_clock_get_info());
}
void perf_frame_begin(void) {
    frame_start=perf_begin();
    if(!regions[PERF_FRAME].count) { window_start=frame_start; last_refresh=timer_ticks(); }
}
void perf_frame_end(void) {
    perf_end(PERF_FRAME,frame_start);
    if(window_frames!=UINT64_MAX) ++window_frames;
    uint32_t tick=timer_ticks(); uptime_ticks=perf_extend_ticks(uptime_ticks,tick);
    if((unsigned int)(tick-last_refresh)>=101U) {
        uint64_t begin=perf_begin(); report(begin); perf_end(PERF_REPORT,begin); last_refresh=tick;
    }
}
void perf_overlay_draw(void) {
    uint64_t begin=perf_begin();
    for(unsigned i=0;i<OVERLAY_LINES;++i) font_draw_text(8,i<14 ? 8+i*16 : DISPLAY_HEIGHT-160+(i-14)*16,lines[i],2,0x00FF80,0x000810);
    perf_end(PERF_OVERLAY,begin);
}
