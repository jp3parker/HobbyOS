#ifndef KERNEL_TERMINAL_H
#define KERNEL_TERMINAL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel/font.h>
#include <kernel/display.h>
enum { TERMINAL_SCALE=2, TERMINAL_CELL_WIDTH=FONT_CELL_WIDTH*TERMINAL_SCALE,
       TERMINAL_CELL_HEIGHT=FONT_CELL_HEIGHT*TERMINAL_SCALE,
       TERMINAL_COLUMNS=DISPLAY_WIDTH/TERMINAL_CELL_WIDTH,
       TERMINAL_ROWS=DISPLAY_HEIGHT/TERMINAL_CELL_HEIGHT, TERMINAL_TAB_WIDTH=8 };
struct fbterm_cell { uint32_t foreground,background; unsigned char character; };
/* Foreground-only, serialized ownership of the display/backbuffer until another
 * workload takes over. Reinitialize after rebind. No IRQ/logging/panic sink. */
bool fbterm_initialize(void);
void fbterm_clear(void);
void fbterm_set_colors(uint32_t foreground,uint32_t background);
void fbterm_putc(char c);
void fbterm_write(const char* text);
int fbterm_printf(const char* format,...);
bool fbterm_set_cursor(size_t column,size_t row);
bool fbterm_get_cursor(size_t* column,size_t* row);
bool fbterm_get_cell(size_t column,size_t row,struct fbterm_cell* result);
bool fbterm_flush(void);
__attribute__((noreturn)) void fbterm_demo_run(void);
#endif
