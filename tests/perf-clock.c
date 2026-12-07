#include <assert.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <kernel/perf_clock.h>
#include <kernel/log.h>
#define HOBBYOS_PERF_CLOCK_NATIVE_H
#define PERF_CALIBRATION_POLLS 100U
static uint32_t mock_tick,features,ext_features;
static unsigned stamps,msr_reads;
static bool stopped,hypervisor,intel=true,cpuid_available=true;
static uint64_t mock_pit_total,scale=25000000U;
static unsigned period=1,poll_reads,step=1,pattern;
static uint64_t stop_after=UINT64_MAX;
uint32_t timer_ticks(void) { if(!stopped && mock_pit_total<stop_after && ++poll_reads%period==0) { mock_tick+=step; mock_pit_total+=step; } return mock_tick; }
static uint64_t ordered_tsc(void) {
    ++stamps;
    uint64_t value=mock_pit_total*scale+stamps*100U;
    if(pattern==1) return UINT64_MAX-value;
    if(pattern==2) return stamps%2 ? 0:UINT64_MAX;
    if(pattern==3&&stamps>6) return UINT64_MAX-value;
    if(pattern==4&&stamps>6) return stamps%2 ? 0:UINT64_MAX/2+1;
    if(pattern==5) return mock_pit_total*((stamps-1)/2%3==1 ? 27000000U:25000000U)+stamps*100U;
    return value;
}
static void serialize_cpu(void) {}
static uint32_t read_cr0(void) { return 0x60000033U; }
static uint64_t read_msr(uint32_t n) {
    ++msr_reads;
    assert(intel && !hypervisor && (features&(1U<<5)));
    assert((n==0xFE || n==0x2FF || (n>=0x200 && n<=0x203)) ? (features&(1U<<12)) : (n==0x277 && (features&(1U<<16))));
    return n==0xFE ? 2 : n==0x2FF ? 0xC06 : n==0x277 ? UINT64_C(0x0007040600070406) : 0;
}
static unsigned __get_cpuid_max(unsigned leaf,unsigned* signature) { (void)signature;if(!cpuid_available) return 0;return leaf ? 0x80000008U : 1; }
static void mock_cpuid(unsigned leaf,uint32_t* a,uint32_t* b,uint32_t* c,uint32_t* d) {
    *a=*b=*c=*d=0;
    if(leaf==0) { memcpy(b,intel ? "Genu" : "Auth",4);memcpy(d,intel ? "ineI" : "enti",4);memcpy(c,intel ? "ntel" : "cAMD",4); }
    else if(leaf==1) { *a=0x306A9; *c=hypervisor ? 1U<<31 : 0; *d=features; }
    else if(leaf==0x80000008U) *a=36;
    else *d=ext_features;
}
#define __cpuid(leaf,a,b,c,d) mock_cpuid(leaf,&a,&b,&c,&d)
bool klog(enum log_level level,const char* fmt,...) { (void)level;(void)fmt;return true; }
#include "../kernel/arch/i386/perf_clock.c"
int main(void) {
    cpuid_available=false;perf_clock_initialize();assert(!info.cpuid&&!stamps&&!msr_reads&&info.calibration_reason==CAL_NO_CPUID&&!info.attempts);cpuid_available=true;
    features=0; stopped=true;perf_clock_initialize();assert(!info.calibrated && !info.tsc && !msr_reads && !stamps&&info.calibration_reason==CAL_NO_TSC&&!info.attempts);
    assert(perf_clock_read()==mock_tick);
    features=1U<<4; perf_clock_initialize();assert(!info.calibrated && !msr_reads&&info.calibration_reason==CAL_EDGE_STALLED&&info.attempts==3&&info.calibration[0].edge_polls==PERF_CALIBRATION_POLLS); /* stopped PIT, bounded */
    stopped=false; features|=(1U<<5)|(1U<<12)|(1U<<16);ext_features=1U<<8;
    perf_clock_initialize();assert(info.calibrated&&info.invariant&&info.family==6&&info.model==58&&info.stepping==9);
    assert(info.hz>UINT64_C(2490000000)&&info.hz<UINT64_C(2510000000));
    assert(info.overhead_samples==64&&info.overhead_min==100&&info.overhead_max==100);
    assert(msr_reads==7&&info.cache_msrs_read&&info.attempts==3&&info.accepted==3);
    mock_tick=UINT32_MAX-10U;perf_clock_initialize();assert(info.calibrated&&info.calibration_ticks==25);
    hypervisor=true;msr_reads=0;perf_clock_initialize();assert(!msr_reads && !info.cache_msrs_read && info.calibrated);
    hypervisor=false;intel=false;perf_clock_initialize();assert(!msr_reads&&!info.cache_msrs_read);
    intel=true;msr_reads=0;period=50;stamps=0;perf_clock_initialize();
    assert(info.calibrated&&info.calibration[0].window_polls>PERF_CALIBRATION_POLLS); /* former global poll budget would fail */
    period=1;mock_tick=0;mock_pit_total=0;stop_after=3;stamps=0;perf_clock_initialize();
    assert(!info.calibrated&&info.calibration[0].reason==CAL_WINDOW_STALLED&&info.calibration[0].pit_ticks<25);
    stop_after=UINT64_MAX;step=1000;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_PIT_BOUNDS);step=1;
    scale=1;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_HZ_BOUNDS);
    scale=UINT64_C(1000000000000);stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_HZ_BOUNDS);scale=25000000U;
    pattern=1;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_TSC_BACKWARDS);
    pattern=2;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_ARITHMETIC);
    pattern=3;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_OVERHEAD_BACKWARDS);
    pattern=4;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_OVERHEAD_OVERFLOW);
    pattern=5;stamps=0;perf_clock_initialize();assert(!info.calibrated&&info.calibration_reason==CAL_UNSTABLE);
    for(unsigned r=0;r<=CAL_OVERHEAD_OVERFLOW;++r) assert(perf_cal_reason_name(r)[0]);
    puts("Clock tests passed: calibration, bounded stopped PIT, unsupported TSC, capability/MSR guards, hypervisor/vendor omission.");
}
