#ifndef KERNEL_PERF_MEMORY_H
#define KERNEL_PERF_MEMORY_H
#include <kernel/perf_clock.h>
#include <kernel/display.h>
struct perf_mtrr_decoded { bool valid, known, intersects; uint8_t type; uint64_t first,last; };
struct perf_mtrr_summary { bool known, range_boundary, type_boundary; uint8_t type; };
const char* perf_memory_type(unsigned type);
struct perf_mtrr_decoded perf_mtrr_decode(struct perf_mtrr_raw range,unsigned bits,uint64_t first,uint64_t last);
/* MTRR-derived only. Never claims effective CPU/aperture memory type. */
struct perf_mtrr_summary perf_mtrr_analyze(const struct perf_clock_info* clock,const struct gfx_framebuffer* fb);
#endif
