#include <kernel/present.h>
void present_arch_rep32(volatile uint8_t* destination,const uint8_t* source,size_t words) {
    /* Operand-size 32 string stores; compiler barriers, no SIMD state. No overlap.
     * The CPU may split/coalesce external transactions; this is not a bus-width guarantee. */
    __asm__ volatile("cld; rep movsl" : "+D"(destination),"+S"(source),"+c"(words) : : "memory","cc");
}
