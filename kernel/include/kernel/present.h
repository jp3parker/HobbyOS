#ifndef KERNEL_PRESENT_H
#define KERNEL_PRESENT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel/display.h>
enum present_mode { PRESENT_U8, PRESENT_U16, PRESENT_U32, PRESENT_REP32, PRESENT_INVALID };
enum present_fallback { PRESENT_COMPATIBLE, PRESENT_BAD_OPTION, PRESENT_REQUIRE_RGB32, PRESENT_REQUIRE_ALIGNMENT };
const char* present_name(enum present_mode mode);
const char* present_fallback_name(enum present_fallback reason);
#ifdef HOBBYOS_PERF
enum present_mode present_parse(const char* command, size_t capacity);
#endif
enum present_mode present_choose(enum present_mode requested, const struct gfx_framebuffer* fb,
                                 uintptr_t source, uintptr_t destination, enum present_fallback* reason);
/* Disjoint, full pitch*rows accessible spans; byte tails only, padding untouched.
 * Invalid geometry/capacity/alignment returns false without any access. */
bool present_copy(enum present_mode mode, volatile uint8_t* destination, size_t destination_size,
                  const uint8_t* source, size_t source_size, size_t row_bytes, size_t pitch, size_t rows);
#ifdef HOBBYOS_PERF
/* Experimental overrides only; ordinary builds always request U32. */
void display_select_present(enum present_mode requested);
#endif
enum present_mode display_present_requested(void);
enum present_mode display_present_active(void);
enum present_fallback display_present_reason(void);
void present_arch_rep32(volatile uint8_t* destination,const uint8_t* source,size_t words);
#endif
