#ifndef KERNEL_PERF_H
#define KERNEL_PERF_H
#include <stdint.h>
#include <kernel/perf_math.h>
enum perf_region_id { PERF_CLEAR, PERF_TRANSFORM, PERF_RASTER, PERF_PRESENT,
                      PERF_WAIT, PERF_FRAME, PERF_OVERLAY, PERF_REPORT, PERF_PROBE, PERF_REGION_COUNT };
/* Static caller-owned named regions; foreground only, no nesting state or allocation. */
struct perf_region { const char* name; struct perf_stats stats; };
#ifdef HOBBYOS_PERF
void perf_initialize(void);
bool perf_region_end(struct perf_region* region,uint64_t start);
void perf_region_log(const struct perf_region* region);
uint64_t perf_begin(void);
void perf_end(enum perf_region_id id,uint64_t start);
const struct perf_stats* perf_get_stats(enum perf_region_id id);
void perf_frame_begin(void);
void perf_frame_end(void);
void perf_overlay_draw(void);
#else
static inline void perf_initialize(void) {}
static inline bool perf_region_end(struct perf_region* r,uint64_t s) { (void)r;(void)s;return false; }
static inline void perf_region_log(const struct perf_region* r) { (void)r; }
static inline uint64_t perf_begin(void) { return 0; }
static inline void perf_end(enum perf_region_id id,uint64_t start) { (void)id; (void)start; }
static inline const struct perf_stats* perf_get_stats(enum perf_region_id id) { (void)id;return 0; }
static inline void perf_frame_begin(void) {}
static inline void perf_frame_end(void) {}
static inline void perf_overlay_draw(void) {}
#endif
#endif
