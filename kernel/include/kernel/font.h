#ifndef KERNEL_FONT_H
#define KERNEL_FONT_H
#include <stddef.h>
#include <stdint.h>
enum { FONT_GLYPH_WIDTH=5, FONT_GLYPH_HEIGHT=7, FONT_CELL_WIDTH=6, FONT_CELL_HEIGHT=8 };
/* Original embedded HobbyOS bitmaps: printable ASCII, opaque 6x8 cells.
 * One blank spacing column/row. Unsupported bytes become '?'. Scale 1..4.
 * Coordinates clip safely, text is capped at 128 characters, no control codes. */
uint8_t font_glyph_row(unsigned char c, unsigned row);
void font_draw_char(size_t x,size_t y,unsigned char c,unsigned scale,uint32_t fg,uint32_t bg);
void font_draw_text(size_t x,size_t y,const char* text,unsigned scale,uint32_t fg,uint32_t bg);
#endif
