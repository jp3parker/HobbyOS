#ifndef _KERNEL_MULTIBOOT_H
#define _KERNEL_MULTIBOOT_H

#include <stdint.h>
#include <stddef.h>

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002U

#define MULTIBOOT_HEADER_FLAG_ALIGN       (1U << 0)
#define MULTIBOOT_HEADER_FLAG_MEMINFO     (1U << 1)
#define MULTIBOOT_HEADER_FLAG_VIDEO_MODE  (1U << 2)

#define MULTIBOOT_INFO_FLAG_CMDLINE (1U << 2)
#define MULTIBOOT_INFO_FLAG_FRAMEBUFFER   (1U << 12)

#define MULTIBOOT_FRAMEBUFFER_TYPE_INDEXED 0U
#define MULTIBOOT_FRAMEBUFFER_TYPE_RGB     1U
#define MULTIBOOT_FRAMEBUFFER_TYPE_EGA     2U

struct multiboot_info {
	uint32_t flags;
	uint32_t mem_lower;
	uint32_t mem_upper;
	uint32_t boot_device;
	uint32_t cmdline;
	uint32_t mods_count;
	uint32_t mods_addr;
	uint32_t syms[4];
	uint32_t mmap_length;
	uint32_t mmap_addr;
	uint32_t drives_length;
	uint32_t drives_addr;
	uint32_t config_table;
	uint32_t boot_loader_name;
	uint32_t apm_table;
	uint32_t vbe_control_info;
	uint32_t vbe_mode_info;
	uint16_t vbe_mode;
	uint16_t vbe_interface_seg;
	uint16_t vbe_interface_off;
	uint16_t vbe_interface_len;
	uint64_t framebuffer_addr;
	uint32_t framebuffer_pitch;
	uint32_t framebuffer_width;
	uint32_t framebuffer_height;
	uint8_t framebuffer_bpp;
	uint8_t framebuffer_type;
	/* Match the IA-32 GRUB reference C ABI: the color union aligns to 4.
	 * Outer packing must not remove its two padding bytes at 110/111. */
	uint8_t framebuffer_color_padding[2];
	union {
		struct {
			uint32_t framebuffer_palette_addr;
			uint16_t framebuffer_palette_num_colors;
		};
		struct {
			uint8_t framebuffer_red_field_position;
			uint8_t framebuffer_red_mask_size;
			uint8_t framebuffer_green_field_position;
			uint8_t framebuffer_green_mask_size;
			uint8_t framebuffer_blue_field_position;
			uint8_t framebuffer_blue_mask_size;
		};
	};
} __attribute__((packed));

_Static_assert(offsetof(struct multiboot_info, framebuffer_addr) == 88, "Multiboot framebuffer address");
_Static_assert(offsetof(struct multiboot_info, framebuffer_pitch) == 96, "Multiboot framebuffer pitch");
_Static_assert(offsetof(struct multiboot_info, framebuffer_width) == 100, "Multiboot framebuffer width");
_Static_assert(offsetof(struct multiboot_info, framebuffer_height) == 104, "Multiboot framebuffer height");
_Static_assert(offsetof(struct multiboot_info, framebuffer_bpp) == 108, "Multiboot framebuffer depth");
_Static_assert(offsetof(struct multiboot_info, framebuffer_type) == 109, "Multiboot framebuffer type");
_Static_assert(offsetof(struct multiboot_info, framebuffer_red_field_position) == 112, "Multiboot RGB union");
_Static_assert(offsetof(struct multiboot_info, framebuffer_red_mask_size) == 113, "Multiboot red width");
_Static_assert(offsetof(struct multiboot_info, framebuffer_green_field_position) == 114, "Multiboot green position");
_Static_assert(offsetof(struct multiboot_info, framebuffer_green_mask_size) == 115, "Multiboot green width");
_Static_assert(offsetof(struct multiboot_info, framebuffer_blue_field_position) == 116, "Multiboot blue position");
_Static_assert(offsetof(struct multiboot_info, framebuffer_blue_mask_size) == 117, "Multiboot blue width");
_Static_assert(sizeof(struct multiboot_info) == 120, "Multiboot IA-32 info layout");

#endif
