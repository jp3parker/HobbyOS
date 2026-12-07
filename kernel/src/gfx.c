#include <stddef.h>
#include <stdint.h>

#include <kernel/display.h>
#include <kernel/gfx.h>
#include <kernel/vga.h>

void gfx_initialize(void) {
	display_initialize();
}

enum display_status gfx_bind_framebuffer(const struct gfx_framebuffer* framebuffer) {
	return display_bind_framebuffer(framebuffer);
}

bool gfx_has_framebuffer(void) {
	return display_is_ready();
}

size_t gfx_width(void) {
	return display_width();
}

size_t gfx_height(void) {
	return display_height();
}

void gfx_clear(void) {
	display_clear();
}

void gfx_present(void) {
	display_present();
}

bool gfx_present_rect(size_t x,size_t y,size_t width,size_t height) {
	return display_present_rect(x,y,width,height);
}

void gfx_putc(char c) {
	/* No framebuffer text renderer or verified VGA text mode. */
	(void)c;
}

void gfx_putcell(unsigned char c, uint8_t color, size_t x, size_t y) {
	(void)c; (void)color; (void)x; (void)y;
}

void gfx_putpixel(size_t x, size_t y, uint32_t color) {
	display_putpixel(x, y, color);
}

uint8_t gfx_text_color(enum gfx_color fg, enum gfx_color bg) {
	return vga_entry_color((enum vga_color)fg, (enum vga_color)bg);
}
