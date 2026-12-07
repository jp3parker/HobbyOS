#ifndef _KERNEL_DISPLAY_H
#define _KERNEL_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct gfx_framebuffer {
	/* Preserve the original physical address until IA-32 validation succeeds. */
	uint64_t address;
	uint32_t width;
	uint32_t height;
	uint32_t pitch;
	uint32_t bits_per_pixel;
	uint8_t framebuffer_type;
	uint8_t red_field_position;
	uint8_t red_mask_size;
	uint8_t green_field_position;
	uint8_t green_mask_size;
	uint8_t blue_field_position;
	uint8_t blue_mask_size;
};

enum {
	DISPLAY_WIDTH = 1024,
	DISPLAY_HEIGHT = 768,
	DISPLAY_MAX_PITCH = DISPLAY_WIDTH * 4,
	DISPLAY_BACKBUFFER_CAPACITY = DISPLAY_HEIGHT * DISPLAY_MAX_PITCH
};

enum display_status {
	DISPLAY_OK,
	DISPLAY_INVALID_DESCRIPTOR,
	DISPLAY_INVALID_ADDRESS,
	DISPLAY_UNSUPPORTED_TYPE,
	DISPLAY_UNSUPPORTED_DEPTH,
	DISPLAY_EMPTY_DIMENSIONS,
	DISPLAY_INVALID_PITCH,
	DISPLAY_ADDRESS_SPAN,
	DISPLAY_UNSUPPORTED_DIMENSIONS,
	DISPLAY_BACKBUFFER_LIMIT,
	DISPLAY_INVALID_COLOR_FIELD,
	DISPLAY_OVERLAPPING_COLOR_FIELDS
};

/* Pure metadata checks: no conversion to a pointer, reads or writes to MMIO. */
enum display_status display_validate_framebuffer(const struct gfx_framebuffer* framebuffer);
const char* display_status_string(enum display_status status);

void display_initialize(void);
enum display_status display_bind_framebuffer(const struct gfx_framebuffer* framebuffer);
bool display_is_ready(void);
/* Copy validated metadata only; no pointer exposure or MMIO. */
bool display_get_framebuffer(struct gfx_framebuffer* result);
size_t display_width(void);
size_t display_height(void);
void display_clear(void);
void display_present(void);
/* Nonempty in-bounds rectangle, rejected without accesses on failure. */
bool display_present_rect(size_t x,size_t y,size_t width,size_t height);
void display_putpixel(size_t x, size_t y, uint32_t color);

#endif
