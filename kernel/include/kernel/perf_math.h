#ifndef KERNEL_PERF_MATH_H
#define KERNEL_PERF_MATH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct perf_stats { uint64_t total, minimum, maximum; uint32_t count, dropped; };
/* Exact floor(a*b/divisor); false on zero divisor or unrepresentable result. */
bool perf_ratio(uint64_t a, uint64_t b, uint64_t divisor, uint64_t* result);
bool perf_accumulate(struct perf_stats* stats, uint64_t elapsed);
bool perf_elapsed(uint64_t start, uint64_t end, uint64_t* elapsed);
uint64_t perf_extend_ticks(uint64_t previous, uint32_t current);
bool perf_fixed(char* output, size_t capacity, uint64_t scaled, unsigned decimals);
#endif
