#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <kernel/display.h>
#include <kernel/platform.h>
#include <kernel/present.h>
static enum present_mode requested_mode=PRESENT_U32, active_mode=PRESENT_U8;
static enum present_fallback mode_reason;

_Static_assert(DISPLAY_BACKBUFFER_CAPACITY <= SIZE_MAX, "Backbuffer must fit size_t");
static bool display_ready;
static struct gfx_framebuffer framebuffer;
static uint32_t bytes_per_pixel, framebuffer_span, row_bytes;
static volatile uint8_t* device_memory;
static _Alignas(16) uint8_t backbuffer[DISPLAY_BACKBUFFER_CAPACITY];

/* Called only after all shifts have been bounded by field validation. */
static uint32_t field_mask(uint8_t width, uint8_t position) {
    return ((1U << width) - 1U) << position;
}

static bool valid_field(uint8_t width, uint8_t position, uint32_t depth, uint8_t expected) {
    return width == expected && position < depth && width <= depth - position
        && (depth == 16U || (position % 8U) == 0U);
}

enum display_status display_validate_framebuffer(const struct gfx_framebuffer* candidate) {
    if (candidate == NULL) return DISPLAY_INVALID_DESCRIPTOR;
    if (candidate->address == 0U || candidate->address > UINT32_MAX) return DISPLAY_INVALID_ADDRESS;
    if (candidate->framebuffer_type != 1U) return DISPLAY_UNSUPPORTED_TYPE;
    uint32_t depth = candidate->bits_per_pixel;
    if (depth != 16U && depth != 24U && depth != 32U) return DISPLAY_UNSUPPORTED_DEPTH;
    if (candidate->width == 0U || candidate->height == 0U) return DISPLAY_EMPTY_DIMENSIONS;
    /* uint32 dimensions/pitch: both products are exactly representable in u64. */
    uint64_t minimum_row = (uint64_t)candidate->width * (depth / 8U);
    if (candidate->pitch == 0U || candidate->pitch < minimum_row) return DISPLAY_INVALID_PITCH;
    uint64_t span = (uint64_t)candidate->pitch * candidate->height;
    /* Inclusive last byte may be UINT32_MAX; never form a wrapping end pointer. */
    if (span - 1U > (uint64_t)UINT32_MAX - candidate->address) return DISPLAY_ADDRESS_SPAN;
    if (candidate->width != DISPLAY_WIDTH || candidate->height != DISPLAY_HEIGHT)
        return DISPLAY_UNSUPPORTED_DIMENSIONS;
    if (candidate->pitch > DISPLAY_MAX_PITCH || span > DISPLAY_BACKBUFFER_CAPACITY)
        return DISPLAY_BACKBUFFER_LIMIT;
    uint8_t red_blue = depth == 16U ? 5U : 8U;
    uint8_t green = depth == 16U ? 6U : 8U;
    if (!valid_field(candidate->red_mask_size, candidate->red_field_position, depth, red_blue)
        || !valid_field(candidate->green_mask_size, candidate->green_field_position, depth, green)
        || !valid_field(candidate->blue_mask_size, candidate->blue_field_position, depth, red_blue))
        return DISPLAY_INVALID_COLOR_FIELD;
    uint32_t red = field_mask(candidate->red_mask_size, candidate->red_field_position);
    uint32_t green_mask = field_mask(candidate->green_mask_size, candidate->green_field_position);
    uint32_t blue = field_mask(candidate->blue_mask_size, candidate->blue_field_position);
    if ((red & green_mask) != 0U || (red & blue) != 0U || (green_mask & blue) != 0U)
        return DISPLAY_OVERLAPPING_COLOR_FIELDS;
    return DISPLAY_OK;
}

const char* display_status_string(enum display_status status) {
    switch (status) {
        case DISPLAY_OK: return "accepted";
        case DISPLAY_INVALID_DESCRIPTOR: return "null framebuffer descriptor";
        case DISPLAY_INVALID_ADDRESS: return "address is zero or above IA-32 physical address limit";
        case DISPLAY_UNSUPPORTED_TYPE: return "framebuffer type is not direct RGB";
        case DISPLAY_UNSUPPORTED_DEPTH: return "unsupported pixel depth (require 16, 24 or 32)";
        case DISPLAY_EMPTY_DIMENSIONS: return "zero framebuffer dimension";
        case DISPLAY_INVALID_PITCH: return "zero pitch or pitch smaller than active row";
        case DISPLAY_ADDRESS_SPAN: return "framebuffer span crosses IA-32 physical address limit";
        case DISPLAY_UNSUPPORTED_DIMENSIONS: return "unsupported resolution (require 1024x768)";
        case DISPLAY_BACKBUFFER_LIMIT: return "pitch or span exceeds static backbuffer capacity";
        case DISPLAY_INVALID_COLOR_FIELD: return "invalid color field width, position or depth compatibility";
        case DISPLAY_OVERLAPPING_COLOR_FIELDS: return "overlapping RGB color fields";
    }
    return "unknown framebuffer validation status";
}

static uint32_t scale_component(uint8_t component, uint8_t width) {
    /* Accepted widths are 5, 6, or 8: the product is at most 65025. */
    return ((uint32_t)component * ((1U << width) - 1U)) / 255U;
}

static uint32_t pack_color(uint32_t color) {
    return (scale_component((uint8_t)(color >> 16), framebuffer.red_mask_size) << framebuffer.red_field_position)
        | (scale_component((uint8_t)(color >> 8), framebuffer.green_mask_size) << framebuffer.green_field_position)
        | (scale_component((uint8_t)color, framebuffer.blue_mask_size) << framebuffer.blue_field_position);
}

void display_initialize(void) {
    display_ready = false;
    device_memory = NULL;
    bytes_per_pixel = framebuffer_span = row_bytes = 0U;
    active_mode=PRESENT_U8;
}

enum display_status display_bind_framebuffer(const struct gfx_framebuffer* candidate) {
    display_initialize(); /* Failed rebinds revoke the previous framebuffer too. */
    enum display_status status = display_validate_framebuffer(candidate);
    if (status != DISPLAY_OK) return status;
    framebuffer = *candidate;
    bytes_per_pixel = framebuffer.bits_per_pixel / 8U;
    row_bytes = framebuffer.width * bytes_per_pixel;
    framebuffer_span = (uint32_t)((uint64_t)framebuffer.pitch * framebuffer.height);
    memset(backbuffer, 0, framebuffer_span);
    /* The only address narrowing/pointer conversion follows successful validation. */
    device_memory = kernel_arch_framebuffer_pointer((uint32_t)framebuffer.address);
    display_ready = true;
    active_mode=present_choose(requested_mode,&framebuffer,(uintptr_t)backbuffer,(uintptr_t)device_memory,&mode_reason);
    return DISPLAY_OK;
}

bool display_is_ready(void) { return display_ready; }
bool display_get_framebuffer(struct gfx_framebuffer* result) {
    if (!display_ready || result == NULL) return false;
    *result = framebuffer; return true;
}
size_t display_width(void) { return display_ready ? framebuffer.width : 0U; }
size_t display_height(void) { return display_ready ? framebuffer.height : 0U; }

void display_clear(void) {
    if (display_ready) memset(backbuffer, 0, framebuffer_span);
}

#ifdef HOBBYOS_PERF
void display_select_present(enum present_mode requested) {
    requested_mode=requested;
    active_mode=present_choose(requested,&framebuffer,(uintptr_t)backbuffer,(uintptr_t)device_memory,&mode_reason);
}
#endif
enum present_mode display_present_requested(void) { return requested_mode; }
enum present_mode display_present_active(void) { return active_mode; }
enum present_fallback display_present_reason(void) { return mode_reason; }
void display_present(void) {
    if (!display_ready) return;
    if(active_mode!=PRESENT_U8) {
        if(present_copy(active_mode,device_memory,framebuffer_span,backbuffer,sizeof(backbuffer),row_bytes,framebuffer.pitch,framebuffer.height)) return;
        active_mode=PRESENT_U8; mode_reason=PRESENT_REQUIRE_ALIGNMENT;
    }
    /* Byte-wide volatile stores preserve MMIO accesses, including unaligned
     * apertures. Do not memcpy to device memory or touch device row padding.
     * This is not cache-policy programming or a hardware write-combining fence. */
    __asm__ volatile ("" : : : "memory");
    for (uint32_t y = 0; y < framebuffer.height; ++y) {
        uint32_t offset = y * framebuffer.pitch;
        for (uint32_t x = 0; x < row_bytes; ++x)
            device_memory[offset + x] = backbuffer[offset + x];
    }
    __asm__ volatile ("" : : : "memory");
}

bool display_present_rect(size_t x,size_t y,size_t width,size_t height) {
    if (!display_ready || !width || !height || x>=framebuffer.width || y>=framebuffer.height
        || width>framebuffer.width-x || height>framebuffer.height-y) return false;
    /* All operands bounded by validated geometry; no wrapping x+width/y+height.
     * Pass exactly one active row, not a fictitious final pitch beyond the span. */
    size_t count=width*bytes_per_pixel;
    __asm__ volatile ("" : : : "memory");
    for (size_t row=0;row<height;++row) {
        size_t offset=(y+row)*framebuffer.pitch+x*bytes_per_pixel;
        if (!present_copy(active_mode,device_memory+offset,count,backbuffer+offset,count,count,count,1)) {
            /* Byte fallback is also valid for a partial row with odd alignment. */
            for(size_t i=0;i<count;++i) device_memory[offset+i]=backbuffer[offset+i];
        }
    }
    __asm__ volatile ("" : : : "memory");
    return true;
}

void display_putpixel(size_t x, size_t y, uint32_t color) {
    if (!display_ready || x >= framebuffer.width || y >= framebuffer.height) return;
    size_t offset = y * framebuffer.pitch + x * bytes_per_pixel;
    uint32_t packed = pack_color(color);
    for (uint32_t byte = 0; byte < bytes_per_pixel; ++byte)
        backbuffer[offset + byte] = (uint8_t)(packed >> (byte * 8U));
}
