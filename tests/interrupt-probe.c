/* Test-only caller; no hooks or entry points are added to production code. */
#include <stdint.h>
#include <kernel/log.h>
#include <kernel/panic.h>

extern void interrupt_probe(unsigned int mode);
extern uint32_t probe_before[13], probe_after[13];

void run_interrupt_probe(void) {
    const uint32_t expected_gprs[] = {
        0x66778899, 0x55667788, 0x778899AA, /* ESP is variable. */
        0x22334455, 0x44556677, 0x33445566, 0x11223344
    };
    const uint32_t selectors[2][4] = { {8, 0, 16, 8}, {0, 8, 0, 16} };
    for (unsigned int mode = 0; mode < 2; ++mode) {
        interrupt_probe(mode);
        for (unsigned int i = 0; i < 13; ++i) {
            if (probe_before[i] != probe_after[i])
                kernel_panic("Returning interrupt mismatch mode=%u slot=%u before=%08x after=%08x",
                             mode, i, probe_before[i], probe_after[i]);
        }
        for (unsigned int i = 0; i < 4; ++i)
            if (probe_after[i] != selectors[mode][i]) kernel_panic("Selector probe setup failed");
        for (unsigned int i = 0; i < 7; ++i)
            if (probe_after[i < 3 ? i + 4 : i + 5] != expected_gprs[i])
                kernel_panic("GPR probe setup failed");
        if (probe_after[12] != 0x403) kernel_panic("EFLAGS probe setup failed");
        klog(LOG_INFO, "Returning IRQ probe mode=%u: GPR/ESP/selectors/EFLAGS preserved; DF=1 restored", mode);
    }
}
