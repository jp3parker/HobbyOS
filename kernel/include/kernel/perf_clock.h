#ifndef KERNEL_PERF_CLOCK_H
#define KERNEL_PERF_CLOCK_H
#include <stdbool.h>
#include <stdint.h>
enum perf_cal_reason { CAL_OK, CAL_NO_CPUID, CAL_NO_TSC, CAL_EDGE_STALLED, CAL_WINDOW_STALLED,
    CAL_PIT_BOUNDS, CAL_TSC_BACKWARDS, CAL_ARITHMETIC, CAL_HZ_BOUNDS, CAL_UNSTABLE,
    CAL_OVERHEAD_BACKWARDS, CAL_OVERHEAD_OVERFLOW };
enum { PERF_CAL_ATTEMPTS=3, PERF_MTRR_RANGES=16 };
struct perf_cal_attempt {
    enum perf_cal_reason reason;
    uint32_t edge_ticks, pit_ticks, edge_polls, window_polls;
    uint64_t first, last, delta, hz;
};
struct perf_mtrr_raw { uint64_t base, mask; };
struct perf_clock_info {
    char vendor[13];
    uint32_t family, model, stepping, cr0;
    bool cpuid, tsc, invariant, hypervisor, mtrr, pat, msr, calibrated;
    bool cache_msrs_read;
    uint64_t hz, overhead_min, overhead_max, overhead_total, overhead_first, overhead_last;
    uint32_t overhead_samples, calibration_ticks;
    uint64_t mtrr_cap, mtrr_default, pat_value;
    uint32_t physical_bits, variable_count, variable_read, attempts, accepted;
    enum perf_cal_reason calibration_reason;
    struct perf_cal_attempt calibration[PERF_CAL_ATTEMPTS];
    struct perf_mtrr_raw ranges[PERF_MTRR_RANGES];
};
/* Foreground ring-0 only, initialize after PIT/interrupt enablement. */
const char* perf_cal_reason_name(enum perf_cal_reason reason);
void perf_clock_initialize(void);
uint64_t perf_clock_read(void);
const struct perf_clock_info* perf_clock_get_info(void);
#endif
