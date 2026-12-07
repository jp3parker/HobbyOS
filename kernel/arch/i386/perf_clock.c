#include "perf_clock_native.h"
#include <string.h>
#include <kernel/perf_clock.h>
#include <kernel/perf_math.h>
#include <kernel/timer.h>
#include <kernel/log.h>

#ifndef PERF_CALIBRATION_POLLS
#define PERF_CALIBRATION_POLLS 30000000U
#endif
_Static_assert(PERF_CALIBRATION_POLLS>0 && PERF_CALIBRATION_POLLS<=UINT32_MAX/26U,"calibration poll accounting must not wrap");
static struct perf_clock_info info;
static uint64_t fallback_ticks;

static void raw_msr(const char* name, uint32_t number, uint64_t value) {
    klog(LOG_INFO, "PERF MSR %s index=%x raw=%08x%08x", name, (unsigned int)number,
         (unsigned int)(value >> 32), (unsigned int)value);
}
static void diagnose(void) {
    klog(LOG_INFO, "PERF CPU vendor=%s family=%u model=%u stepping=%u hypervisor=%u",
         info.vendor, (unsigned int)info.family, (unsigned int)info.model, (unsigned int)info.stepping, info.hypervisor);
    klog(LOG_INFO, "PERF CPU tsc=%u invariant=%u msr=%u mtrr=%u pat=%u CR0=%08x CD=%u NW=%u PG=%u",
         info.tsc, info.invariant, info.msr, info.mtrr, info.pat, (unsigned int)info.cr0,
         (unsigned int)((info.cr0 >> 30) & 1U), (unsigned int)((info.cr0 >> 29) & 1U), (unsigned int)(info.cr0 >> 31));
    /* Deliberately narrow RDMSR policy: reviewed Intel family 6 with hypervisor bit clear.
     * Unrecognized vendors and virtual CPUs can expose incomplete MSR models.
     * No exception-recovery infrastructure is available for speculative probes. */
    if (!info.cpuid || !info.msr || info.hypervisor || info.family != 6
        || memcmp(info.vendor, "GenuineIntel", 12) != 0) {
        klog(LOG_INFO, "PERF cache MSRs omitted: require Intel family 6, MSR support and hypervisor bit clear");
        return;
    }
    info.cache_msrs_read = true;
    if (info.mtrr) {
        info.mtrr_cap = read_msr(0xFE); info.mtrr_default = read_msr(0x2FF);
        raw_msr("MTRRCAP", 0xFE, info.mtrr_cap);
        raw_msr("MTRR_DEF_TYPE", 0x2FF, info.mtrr_default);
        uint32_t count = (uint32_t)info.mtrr_cap & 255U;
        info.variable_count=count;
        for (uint32_t n = 0; n < count && n < 16; ++n) {
            info.ranges[n].base=read_msr(0x200+2*n);
            info.ranges[n].mask=read_msr(0x201+2*n); ++info.variable_read;
            raw_msr("MTRR_PHYSBASE",0x200+2*n,info.ranges[n].base);
            raw_msr("MTRR_PHYSMASK",0x201+2*n,info.ranges[n].mask);
        }
        klog(LOG_INFO, "PERF MTRR enabled=%u fixed-enabled=%u default-type=%u variable-count=%u dumped-at-most=16",
             (unsigned int)(info.mtrr_default >> 11) & 1U, (unsigned int)(info.mtrr_default >> 10) & 1U,
             (unsigned int)info.mtrr_default & 255U, (unsigned int)count);
    }
    if (info.pat) { info.pat_value = read_msr(0x277); raw_msr("PAT", 0x277, info.pat_value); }
    klog(LOG_INFO, "PERF raw cache data only; fixed ranges/overlap/PAT/CR0 rules not resolved to effective framebuffer type");
}

const char* perf_cal_reason_name(enum perf_cal_reason r) {
    switch(r) {
        case CAL_OK:return "OK";case CAL_NO_CPUID:return "NO CPUID";case CAL_NO_TSC:return "NO TSC";
        case CAL_EDGE_STALLED:return "EDGE STALLED";case CAL_WINDOW_STALLED:return "WINDOW STALLED";
        case CAL_PIT_BOUNDS:return "PIT BOUNDS";case CAL_TSC_BACKWARDS:return "TSC BACKWARDS";
        case CAL_ARITHMETIC:return "ARITHMETIC";case CAL_HZ_BOUNDS:return "HZ BOUNDS";
        case CAL_UNSTABLE:return "UNSTABLE RATE";case CAL_OVERHEAD_BACKWARDS:return "PAIR BACKWARDS";
        default:return "PAIR OVERFLOW";
    }
}
static void calibrate(struct perf_cal_attempt* s) {
    uint32_t initial=timer_ticks(),start=initial,now=initial;
    while(s->edge_polls<PERF_CALIBRATION_POLLS) {
        ++s->edge_polls;start=timer_ticks();if(start!=initial) break;
        __asm__ volatile("pause");
    }
    s->edge_ticks=start-initial;
    if(!s->edge_ticks) {s->reason=CAL_EDGE_STALLED;return;}
    s->first=ordered_tsc();now=start;uint32_t last=start,stalled=0;
    /* Renew the stall budget on each PIT advance. A fast CPU cannot consume
     * the entire 250-ms window's quota early. The independent total ceiling
     * keeps continuously erratic PIT progress bounded too. */
    const uint64_t total_limit=(uint64_t)PERF_CALIBRATION_POLLS*26U;
    while((uint32_t)(now-start)<25U && s->window_polls<total_limit && stalled<PERF_CALIBRATION_POLLS) {
        ++s->window_polls;now=timer_ticks();
        if(now==last) ++stalled;else {last=now;stalled=0;}
        __asm__ volatile("pause");
    }
    s->last=ordered_tsc();s->pit_ticks=now-start;
    if(s->last>=s->first) s->delta=s->last-s->first;
    if(s->pit_ticks<25U) {s->reason=CAL_WINDOW_STALLED;return;}
    if(s->pit_ticks>=1000U) {s->reason=CAL_PIT_BOUNDS;return;}
    if(!perf_elapsed(s->first,s->last,&s->delta)) {s->reason=CAL_TSC_BACKWARDS;return;}
    if(!perf_ratio(s->delta,TIMER_INPUT_HZ,(uint64_t)s->pit_ticks*TIMER_DIVISOR,&s->hz)) {s->reason=CAL_ARITHMETIC;return;}
    s->reason=s->hz<1000000U||s->hz>UINT64_C(100000000000) ? CAL_HZ_BOUNDS:CAL_OK;
}

void perf_clock_initialize(void) {
    memset(&info, 0, sizeof(info)); fallback_ticks = timer_ticks();
    info.cr0=read_cr0();
    unsigned int signature = 0;
    uint32_t a, b, c, d;
    uint32_t maximum = __get_cpuid_max(0, &signature);
    info.cpuid = maximum != 0;
    if (info.cpuid) {
        __cpuid(0, a,b,c,d); memcpy(info.vendor,&b,4); memcpy(info.vendor+4,&d,4); memcpy(info.vendor+8,&c,4);
        __cpuid(1,a,b,c,d);
        info.stepping=a&15U; info.family=(a>>8)&15U; info.model=(a>>4)&15U;
        if (info.family == 6 || info.family == 15) info.model |= ((a>>16)&15U)<<4;
        if (info.family == 15) info.family += (a>>20)&255U;
        info.tsc=(d&(1U<<4))!=0; info.msr=(d&(1U<<5))!=0;
        info.mtrr=(d&(1U<<12))!=0; info.pat=(d&(1U<<16))!=0; info.hypervisor=(c>>31)!=0;
        if (__get_cpuid_max(0x80000000U,0) >= 0x80000007U) {
            __cpuid(0x80000007U,a,b,c,d); info.invariant=(d&(1U<<8))!=0;
        }
    }
    if(info.cpuid && __get_cpuid_max(0x80000000U,0)>=0x80000008U) {
        __cpuid(0x80000008U,a,b,c,d);info.physical_bits=a&255U;
    }
    diagnose();
    klog(LOG_INFO,"PERF physical-address-bits=%u",(unsigned int)info.physical_bits);
    info.calibration_reason=!info.cpuid ? CAL_NO_CPUID:!info.tsc ? CAL_NO_TSC:CAL_OK;
    if(info.tsc) {
        uint64_t accepted[PERF_CAL_ATTEMPTS];
        for(unsigned n=0;n<PERF_CAL_ATTEMPTS;++n) {
            struct perf_cal_attempt* sample=&info.calibration[n];++info.attempts;
            calibrate(sample);
            info.calibration_reason=sample->reason;
            char raw[32],hz[32];perf_fixed(raw,sizeof(raw),sample->delta,0);perf_fixed(hz,sizeof(hz),sample->hz,0);
            klog(LOG_INFO,"CAL attempt=%u reason=%s edge=%u pit=%u polls=%u/%u delta=%s hz=%s bounds=PIT25-999/Hz1M-100G",
                 n,perf_cal_reason_name(sample->reason),(unsigned int)sample->edge_ticks,(unsigned int)sample->pit_ticks,
                 (unsigned int)sample->edge_polls,(unsigned int)sample->window_polls,raw,hz);
            klog(LOG_INFO,"CAL raw first=%08x%08x last=%08x%08x",(unsigned int)(sample->first>>32),(unsigned int)sample->first,
                 (unsigned int)(sample->last>>32),(unsigned int)sample->last);
            if(sample->reason==CAL_OK) accepted[info.accepted++]=sample->hz;
        }
        if(info.accepted) {
            for(unsigned i=1;i<info.accepted;++i) for(unsigned j=i;j>0 && accepted[j]<accepted[j-1];--j) {
                uint64_t value=accepted[j];accepted[j]=accepted[j-1];accepted[j-1]=value;
            }
            /* Retain isolated successful samples, but reject a >5% spread when
             * multiple candidates exist. No guessed core frequency. */
            if(accepted[info.accepted-1]-accepted[0] > accepted[0]/20U) info.calibration_reason=CAL_UNSTABLE;
            else {info.calibrated=true;info.hz=accepted[info.accepted/2];info.calibration_reason=CAL_OK;}
        }
        if(info.calibrated) {
            info.overhead_min=UINT64_MAX;
            for(unsigned n=0;n<64;++n) {
                uint64_t first=ordered_tsc(),last=ordered_tsc(),delta;
                info.overhead_first=first;info.overhead_last=last;
                if(!perf_elapsed(first,last,&delta)) {info.calibrated=false;info.calibration_reason=CAL_OVERHEAD_BACKWARDS;break;}
                if(delta>UINT64_MAX-info.overhead_total) {info.calibrated=false;info.calibration_reason=CAL_OVERHEAD_OVERFLOW;break;}
                if(delta<info.overhead_min) info.overhead_min=delta;
                if(delta>info.overhead_max) info.overhead_max=delta;
                info.overhead_total+=delta;++info.overhead_samples;
            }
        }
        info.calibration_ticks=info.calibration[info.attempts-1].pit_ticks;
    }
    if (!info.calibrated) info.hz=0;
    char hz[32],cost[32]; perf_fixed(hz,sizeof(hz),info.hz,0); perf_fixed(cost,sizeof(cost),info.overhead_min,0);
    klog(LOG_INFO,"PERF clock calibrated=%u hz=%s PIT-intervals=%u empty-pair-min-ticks=%s samples=%u",
         info.calibrated,hz,(unsigned int)info.calibration_ticks,cost,(unsigned int)info.overhead_samples);
    char maximum_cost[32],average_cost[32];
    perf_fixed(maximum_cost,sizeof(maximum_cost),info.overhead_max,0);
    perf_fixed(average_cost,sizeof(average_cost),info.overhead_samples ? info.overhead_total/info.overhead_samples : 0,0);
    klog(LOG_INFO,"PERF timestamp empty-pair ticks min=%s avg=%s max=%s (not subtracted)",cost,average_cost,maximum_cost);
    klog(LOG_INFO,"PERF clock source=%s; elapsed estimates include IRQs; no core-cycle claim",
         info.calibrated ? "serialized TSC (PIT calibrated)" : "coarse PIT fallback (about 10 ms)");
}
uint64_t perf_clock_read(void) {
    if (info.calibrated) return ordered_tsc();
    if(info.cpuid) serialize_cpu();
    fallback_ticks=perf_extend_ticks(fallback_ticks,timer_ticks());
    if(info.cpuid) serialize_cpu();
    return fallback_ticks;
}
const struct perf_clock_info* perf_clock_get_info(void) { return &info; }
