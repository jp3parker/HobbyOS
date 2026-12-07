#ifndef _KERNEL_TIMER_H
#define _KERNEL_TIMER_H

#include <stdint.h>

#define TIMER_INPUT_HZ 1193182U
#define TIMER_DIVISOR (TIMER_INPUT_HZ / 100U)

void timer_install(void);
void timer_handle_irq(void);
uint32_t timer_ticks(void);
void timer_wait(uint32_t ticks);
void timer_wait_until(uint32_t deadline);

#endif
