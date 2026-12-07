#ifndef HOBBYOS_PERF_CLOCK_NATIVE_H
#define HOBBYOS_PERF_CLOCK_NATIVE_H
#include <stdint.h>
#include <cpuid.h>
/* CPUID drains earlier stores and serializes execution. The second CPUID stops
 * later instructions crossing the timestamp. No SSE/LFENCE/RDTSCP dependency.
 * Completion is CPU architectural completion, not monitor scanout/GPU acknowledgement. */
static uint64_t ordered_tsc(void) {
    uint32_t low, high;
    __asm__ volatile("xorl %%eax,%%eax; cpuid; rdtsc; movl %%eax,%0; movl %%edx,%1; xorl %%eax,%%eax; cpuid"
                     : "=S"(low), "=D"(high) : : "eax", "ebx", "ecx", "edx", "memory", "cc");
    return ((uint64_t)high << 32) | low;
}
static void serialize_cpu(void) {
    uint32_t a=0,b,c,d;
    __asm__ volatile("cpuid" : "+a"(a),"=b"(b),"=c"(c),"=d"(d) : : "memory","cc");
}
static uint64_t read_msr(uint32_t number) {
    uint32_t low, high;
    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(number) : "memory");
    return ((uint64_t)high << 32) | low;
}
static uint32_t read_cr0(void) { uint32_t value; __asm__ volatile("mov %%cr0,%0" : "=r"(value)); return value; }
#endif
