#ifndef KERNEL_FONT_H
#define KERNEL_FONT_H
#include <stddef.h>
#include <stdint.h>
/* Original embedded 5x7 uppercase bitmap, 6x8 cells. Unknown glyph becomes '?'.
 * Opaque clipped rendering; scale 1..4, at most 128 characters, no control codes. */
void font_draw_text(size_t x, size_t y, const char* text, unsigned scale, uint32_t fg, uint32_t bg);
#endif
