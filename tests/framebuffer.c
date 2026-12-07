#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <kernel/display.h>
#include <kernel/present.h>
#include <kernel/multiboot.h>

enum { GUARD = 64 };
static _Alignas(16) uint8_t device[DISPLAY_BACKBUFFER_CAPACITY + GUARD * 2];
static uint32_t expected_address;
static unsigned int mappings, rejections, formats;

/* The production platform casts only validated physical addresses. Host tests
 * replace that pointer view with guarded RAM; the IA-32 validator is unchanged. */
volatile uint8_t* kernel_arch_framebuffer_pointer(uint32_t address) {
    assert(address == expected_address);
    ++mappings;
    return device + GUARD;
}
#include "../kernel/src/display.c"
#include "../kernel/src/gfx.c"

/* Real tty guards must suppress all memory/port output before explicit init. */
#define ARCH_I386_IO_H
static inline void outb(uint16_t port, uint8_t value) {
    (void)port; (void)value;
    assert(!"Unexpected VGA port access");
}
#include "../kernel/arch/i386/tty.c"

static struct gfx_framebuffer standard(void) {
    return (struct gfx_framebuffer){
        .address = 0x20000000U, .width = 1024, .height = 768,
        .pitch = 4096, .bits_per_pixel = 32, .framebuffer_type = 1,
        .red_field_position = 16, .red_mask_size = 8,
        .green_field_position = 8, .green_mask_size = 8,
        .blue_field_position = 0, .blue_mask_size = 8
    };
}

static void reject(struct gfx_framebuffer candidate, enum display_status expected) {
    unsigned int before = mappings;
    assert(display_validate_framebuffer(&candidate) == expected);
    assert(display_bind_framebuffer(&candidate) == expected);
    assert(!display_is_ready() && display_width() == 0 && display_height() == 0);
    display_putpixel(0, 0, UINT32_MAX); display_clear(); display_present();
    gfx_putpixel(SIZE_MAX, SIZE_MAX, UINT32_MAX); gfx_clear(); gfx_present();
    assert(mappings == before);
    assert(strcmp(display_status_string(expected), "unknown framebuffer validation status") != 0);
    ++rejections;
}

static void exercise(struct gfx_framebuffer candidate, uint32_t color, uint32_t expected) {
    expected_address = (uint32_t)candidate.address;
    memset(device, 0xCD, sizeof(device));
    assert(display_validate_framebuffer(&candidate) == DISPLAY_OK);
    assert(gfx_bind_framebuffer(&candidate) == DISPLAY_OK);
    assert(display_present_requested()==PRESENT_U32);
    bool aligned=(candidate.address%4==0 && candidate.pitch%4==0);
    assert(display_present_active()==(candidate.bits_per_pixel==32 && aligned ? PRESENT_U32:PRESENT_U8));
    assert(display_width() == DISPLAY_WIDTH && display_height() == DISPLAY_HEIGHT);
    uint32_t pitch = candidate.pitch;
    uint32_t bytes = candidate.bits_per_pixel / 8U;
    uint32_t span = pitch * candidate.height;
    display_clear();
    /* Clear is RAM-only; no access to device memory until present. */
    for (size_t i = 0; i < sizeof(device); ++i) assert(device[i] == 0xCD);
    display_putpixel(0, 0, color);
    display_putpixel(DISPLAY_WIDTH - 1, DISPLAY_HEIGHT - 1, color);
    display_putpixel(DISPLAY_WIDTH, 0, UINT32_MAX);
    display_putpixel(0, DISPLAY_HEIGHT, UINT32_MAX);
    display_putpixel(SIZE_MAX, SIZE_MAX, UINT32_MAX);
    /* Mutating the caller's descriptor cannot change the active validated copy. */
    candidate.pitch = UINT32_MAX; candidate.address = UINT64_MAX;
    display_present();
    for (size_t i = 0; i < GUARD; ++i) assert(device[i] == 0xCD);
    for (size_t i = GUARD + span; i < sizeof(device); ++i) assert(device[i] == 0xCD);
    for (uint32_t y = 0; y < DISPLAY_HEIGHT; ++y) {
        for (uint32_t x = 0; x < pitch; ++x) {
            uint8_t value = 0;
            if (x >= DISPLAY_WIDTH * bytes) value = 0xCD; /* Device padding untouched. */
            else if ((y == 0 && x < bytes) || (y == DISPLAY_HEIGHT - 1 && x >= (DISPLAY_WIDTH - 1) * bytes))
                value = (uint8_t)(expected >> ((x % bytes) * 8U));
            assert(device[GUARD + y * pitch + x] == value);
        }
    }
    ++formats;
}

int main(void) {
    /* Independent raw-byte fixture: no C field stores can conceal wrong offsets. */
    const uint8_t raw[120] = {
        [88] = 0x00, [89] = 0x00, [90] = 0x00, [91] = 0xFD, [92] = 0x01,
        [97] = 0x10, [101] = 0x04, [105] = 0x03,
        [108] = 32, [109] = 1, [110] = 0xA5, [111] = 0x5A,
        [112] = 16, [113] = 8, [114] = 8, [115] = 8, [116] = 0, [117] = 8
    };
    struct multiboot_info fixture;
    memcpy(&fixture, raw, sizeof(fixture));
    const struct multiboot_info* info = &fixture;
    assert(info->framebuffer_addr == UINT64_C(0x1FD000000));
    assert(info->framebuffer_width == 1024 && info->framebuffer_height == 768 && info->framebuffer_pitch == 4096);
    assert(info->framebuffer_bpp == 32 && info->framebuffer_type == 1);
    assert(info->framebuffer_red_field_position == 16 && info->framebuffer_red_mask_size == 8);
    assert(info->framebuffer_green_field_position == 8 && info->framebuffer_green_mask_size == 8);
    assert(info->framebuffer_blue_field_position == 0 && info->framebuffer_blue_mask_size == 8);
    gfx_initialize();
    terminal_putchar('x'); terminal_putentryat('x', 7, 0, 0);
    terminal_clear(); terminal_scrolldown(); terminal_move_cursor(0, 0);
    gfx_putc('x'); gfx_putcell('x', 7, 0, 0);
    assert(!display_is_ready() && mappings == 0);
    assert(display_validate_framebuffer(NULL) == DISPLAY_INVALID_DESCRIPTOR);
    assert(display_bind_framebuffer(NULL) == DISPLAY_INVALID_DESCRIPTOR);
    struct gfx_framebuffer base = standard(), candidate;
#define BAD(field, value, reason) do { candidate = base; candidate.field = (value); reject(candidate, reason); } while (0)
    BAD(address, 0, DISPLAY_INVALID_ADDRESS);
    BAD(address, UINT64_C(0x100000000), DISPLAY_INVALID_ADDRESS);
    BAD(address, UINT64_MAX, DISPLAY_INVALID_ADDRESS);
    BAD(address, UINT64_C(0xFFFFFFFF), DISPLAY_ADDRESS_SPAN);
    BAD(address, UINT64_C(0x100000000) - DISPLAY_BACKBUFFER_CAPACITY + 1U, DISPLAY_ADDRESS_SPAN);
    BAD(width, 0, DISPLAY_EMPTY_DIMENSIONS); BAD(height, 0, DISPLAY_EMPTY_DIMENSIONS);
    BAD(width, 1023, DISPLAY_UNSUPPORTED_DIMENSIONS);
    BAD(width, 1025, DISPLAY_INVALID_PITCH);
    BAD(height, 769, DISPLAY_UNSUPPORTED_DIMENSIONS);
    BAD(width, UINT32_MAX, DISPLAY_INVALID_PITCH);
    BAD(height, UINT32_MAX, DISPLAY_ADDRESS_SPAN);
    BAD(pitch, 0, DISPLAY_INVALID_PITCH); BAD(pitch, 4095, DISPLAY_INVALID_PITCH);
    BAD(pitch, 4097, DISPLAY_BACKBUFFER_LIMIT);
    BAD(pitch, UINT32_MAX, DISPLAY_ADDRESS_SPAN);
    candidate = base; candidate.width = candidate.height = candidate.pitch = UINT32_MAX;
    reject(candidate, DISPLAY_INVALID_PITCH);
    candidate = base; candidate.width = 1; candidate.height = candidate.pitch = UINT32_MAX;
    reject(candidate, DISPLAY_ADDRESS_SPAN); /* A 32-bit product would wrap. */
    for (unsigned int i = 0; i < 5; ++i) {
        const uint32_t depths[] = {0, 8, 15, 30, UINT32_MAX};
        BAD(bits_per_pixel, depths[i], DISPLAY_UNSUPPORTED_DEPTH);
    }
    BAD(framebuffer_type, 0, DISPLAY_UNSUPPORTED_TYPE);
    BAD(framebuffer_type, 2, DISPLAY_UNSUPPORTED_TYPE);
    BAD(framebuffer_type, 255, DISPLAY_UNSUPPORTED_TYPE);
    BAD(red_mask_size, 0, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_mask_size, 9, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_mask_size, 31, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_mask_size, 32, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_mask_size, 255, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_field_position, 32, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_field_position, 255, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_field_position, 25, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_field_position, 1, DISPLAY_INVALID_COLOR_FIELD);
    BAD(red_field_position, 8, DISPLAY_OVERLAPPING_COLOR_FIELDS);
    BAD(green_field_position, 0, DISPLAY_OVERLAPPING_COLOR_FIELDS);
    BAD(blue_field_position, 16, DISPLAY_OVERLAPPING_COLOR_FIELDS);
    /* Exhaust all byte-sized width/position inputs for a hostile channel. */
    for (unsigned int width = 0; width < 256; ++width) {
        for (unsigned int position = 0; position < 256; ++position) {
            candidate = base; candidate.red_mask_size = (uint8_t)width;
            candidate.red_field_position = (uint8_t)position;
            enum display_status status = display_validate_framebuffer(&candidate);
            assert((status == DISPLAY_OK) == (width == 8 && (position == 16 || position == 24)));
        }
    }
    exercise(base, 0x123456, 0x00123456);
    exercise(base, 0xFFFFFF, 0x00FFFFFF); /* Reserved X bits are zero, even white. */
    candidate = base; candidate.red_field_position = 0; candidate.blue_field_position = 16;
    exercise(candidate, 0x123456, 0x00563412);
    candidate = base; candidate.red_field_position = 24; candidate.green_field_position = 16; candidate.blue_field_position = 8;
    exercise(candidate, 0x123456, 0x12345600);
    candidate = base; candidate.bits_per_pixel = 24; candidate.pitch = 3072;
    exercise(candidate, 0x123456, 0x123456);
    candidate.pitch = 3077; exercise(candidate, 0x123456, 0x123456); /* Unaligned rows + padding. */
    candidate.pitch = DISPLAY_MAX_PITCH; exercise(candidate, 0xFFFFFF, 0xFFFFFF);
    candidate.red_field_position = 0; candidate.blue_field_position = 16;
    exercise(candidate, 0x123456, 0x563412);
    candidate = base; candidate.bits_per_pixel = 16; candidate.pitch = 2048;
    candidate.red_field_position = 11; candidate.red_mask_size = 5;
    candidate.green_field_position = 5; candidate.green_mask_size = 6;
    candidate.blue_field_position = 0; candidate.blue_mask_size = 5;
    exercise(candidate, 0xFF0000, 0xF800); exercise(candidate, 0x00FF00, 0x07E0);
    exercise(candidate, 0x0000FF, 0x001F); exercise(candidate, 0xFFFFFF, 0xFFFF);
    exercise(candidate, 0x804020, 0x79E3);
    candidate.pitch = 2051; candidate.red_field_position = 0; candidate.blue_field_position = 11;
    exercise(candidate, 0xFF0000, 0x001F);
    candidate.pitch = DISPLAY_MAX_PITCH; exercise(candidate, 0xFFFFFF, 0xFFFF);
    candidate.green_mask_size = 5; reject(candidate, DISPLAY_INVALID_COLOR_FIELD);
    candidate = base; candidate.address = UINT64_C(0x100000000) - DISPLAY_BACKBUFFER_CAPACITY;
    exercise(candidate, 0xFFFFFF, 0xFFFFFF); /* Last declared byte is exactly 0xFFFFFFFF. */
    candidate = base; candidate.address += 1; exercise(candidate, 0x123456, 0x123456);
    /* Failed rebind revokes an existing good binding and permits no further MMIO. */
    candidate = base; candidate.address = UINT64_MAX;
    uint8_t saved = device[GUARD]; reject(candidate, DISPLAY_INVALID_ADDRESS);
    assert(device[GUARD] == saved);
    printf("Framebuffer tests passed: %u rejection cases, 65536 field combinations, %u guarded presentation cases (ASan/UBSan).\n", rejections, formats);
    return 0;
}
