#include <kernel/perf_math.h>
#include <limits.h>

bool perf_ratio(uint64_t a, uint64_t b, uint64_t d, uint64_t* result) {
    if (!d || !result) return false;
    uint64_t q = 0, r = 0, aq = a / d, ar = a % d;
    /* Long multiplication/division, keeping a remainder < d. No 128-bit ABI. */
    for (unsigned i = 64; i-- > 0;) {
        if (q > UINT64_MAX / 2) return false;
        q *= 2;
        if (r >= d - r) { r -= d - r; if (q == UINT64_MAX) return false; ++q; }
        else r += r;
        if ((b >> i) & 1U) {
            if (q > UINT64_MAX - aq) return false;
            q += aq;
            if (r >= d - ar) { r -= d - ar; if (q == UINT64_MAX) return false; ++q; }
            else r += ar;
        }
    }
    *result = q;
    return true;
}
bool perf_accumulate(struct perf_stats* s, uint64_t elapsed) {
    if (s->count == UINT32_MAX || elapsed > UINT64_MAX - s->total) {
        if (s->dropped != UINT32_MAX) ++s->dropped;
        return false;
    }
    if (!s->count || elapsed < s->minimum) s->minimum = elapsed;
    if (!s->count || elapsed > s->maximum) s->maximum = elapsed;
    s->total += elapsed; ++s->count;
    return true;
}
bool perf_elapsed(uint64_t start, uint64_t end, uint64_t* delta) {
    if (!delta || end < start) return false; /* TSC rollback/wrap is not plausible elapsed time. */
    *delta = end - start;
    return true;
}
uint64_t perf_extend_ticks(uint64_t previous, uint32_t current) {
    uint32_t delta = current - (uint32_t)previous;
    return delta > UINT64_MAX - previous ? UINT64_MAX : previous + delta;
}
bool perf_fixed(char* out, size_t capacity, uint64_t value, unsigned decimals) {
    if (!out || !capacity) return false;
    out[0] = 0;
    if (decimals > 6) return false;
    char reverse[32]; size_t n = 0;
    do { reverse[n++] = (char)('0' + value % 10); value /= 10; } while (value);
    while (n <= decimals) reverse[n++] = '0';
    size_t length = n + (decimals ? 1U : 0U);
    if (length >= capacity) return false;
    size_t j = 0;
    while (n) { if (decimals && n == decimals) out[j++] = '.'; out[j++] = reverse[--n]; }
    out[j] = 0; return true;
}
