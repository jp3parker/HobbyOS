# Framebuffer contract

## Bootloader and supported modes

The current kernel uses the linear framebuffer supplied by GRUB Multiboot 1.
It does not select a hardware video mode, discover a GPU, or allocate/map an
aperture. QEMU's BIOS PC has measured 1024x768x32 direct-RGB metadata. The lead
developer also supplied Dell metadata (1024x768x32, pitch 4096, address
0xE0000000) and physical U8/U16/U32/REP32 A/B results. The formats below are host-tested,
without format-specific physical measurements. See [hardware](HARDWARE.md).

| Property | Accepted contract |
| --- | --- |
| Type | Multiboot direct RGB (1); indexed and text modes rejected |
| Dimensions | Exactly 1024x768 |
| 16-bit pixels | Nonoverlapping R5/G6/B5 fields within 16 bits, including RGB565/BGR565 |
| 24-bit pixels | Three distinct byte-aligned 8-bit RGB fields within 24 bits |
| 32-bit pixels | Three distinct byte-aligned 8-bit RGB fields within 32 bits; unused bits written as zero |
| Pitch | At least width × bytes/pixel and at most 4096 bytes; unaligned row padding allowed |
| Physical address | Nonzero, representable in 32 bits, with the entire pitch × height span below or ending at byte 0xffffffff |
| Backbuffer | Static 3 MiB; no allocation, resolution negotiation, or cropping |

The renderer retains its 512x384 internal resolution and 2x presentation scale.
Compile-time assertions tie these to the display contract. Unexpected resolutions
are rejected, rather than cropped or scaled dynamically. Logical color input is
0xRRGGBB. Components scale using floor(component × field_max / 255); accepted
field widths bound the product to 65025. Pixels are emitted little-endian.

## Handoff layout

The original 64-bit address is retained through validation. Multiboot framebuffer
fields begin at offset 88. The GRUB reference C ABI aligns the color-information
union to four bytes: two padding bytes follow bpp/type at offsets 108/109;
RGB fields occupy 112–117, and the structure is 120 bytes. The previous packed
layout incorrectly read the union at 110; guessed masks concealed this defect.
Explicit padding, compile-time offset/size assertions, and a raw-byte host fixture
now enforce the layout. See the [GRUB reference header](https://chromium.googlesource.com/chromiumos/third_party/grub2/+/refs/heads/stabilize-9901.77.B/include/multiboot.h).
Union members are interpreted only after checking framebuffer_type.

## Validation and interfaces

`kernel/display.h` exposes the metadata descriptor and these interfaces:

```c
enum display_status display_validate_framebuffer(const struct gfx_framebuffer* fb);
const char* display_status_string(enum display_status status);
enum display_status display_bind_framebuffer(const struct gfx_framebuffer* fb);
```

Validation is pure: no pointer conversion or device-memory accesses. It checks
address/type/depth, nonzero dimensions, minimum pitch, complete address span,
fixed resolution, static capacity, then field widths/positions/overlap. Products
use uint64_t; a product of two uint32_t values cannot overflow it. With nonzero
pitch and height, the inclusive-last-byte check is:

```
span = (uint64_t)pitch * height
span - 1 <= UINT32_MAX - address
```

No wrapping end pointer is formed. Exact accepted widths are checked before any
shift, positions and widths must fit depth, and RGB masks must be disjoint. No
missing mask is guessed. Bytes/pixel are derived only from accepted depths.

Binding first revokes any old binding. On failure all display operations are
no-ops and dimensions report zero. On success it copies validated metadata,
clears the RAM backbuffer, and obtains the flat physical-address pointer through
`kernel_arch_framebuffer_pointer`. That architecture helper performs no mapping
or validation itself; only the validated binding path may call it. Binding does
not write device memory. Pixel coordinates are checked before offset arithmetic.
Presentation writes only active pixel bytes in each row, leaving device padding
untouched. Every offset fits the validated device span and static backbuffer.
These APIs assume serialized foreground use, as in the existing single-CPU demo;
concurrent rebind/presentation is unsupported.

Production requests volatile U32 stores for aligned RGB32, with original byte
stores for incompatible alignments and 16/24-bit formats.
Compiler memory barriers bracket presentation; ordinary memcpy is never used for
device writes. These constrain compiler optimization, not cache policy, CPU
write-combining completion, or GPU synchronization. See [GCC volatile semantics](https://gcc.gnu.org/onlinedocs/gcc/Volatiles.html).
No PAT/MTRR/cache changes or acceleration are introduced. Task 007C adds
explicit experimental widths; Task 007D promotes scalar U32 to the compatible
production path while retaining U8 fallback and instrumented controls. See
[presentation experiments](framebuffer-experiments.md). The optional
[performance experiment](performance.md) brackets the unchanged presentation
call with serialized timestamps; that changes measurement overhead, not cache policy or the number of presentations per frame. Explicit experimental overrides remain labeled in PERF=1. See the
[final policy](framebuffer-results.md).

Arithmetic validation cannot prove that a physical range is present, writable,
owned by the GPU, or safe to access. The kernel trusts GRUB's handoff and the
firmware's linear aperture/cache setup, with flat segments and paging disabled.
It does not cross-check a physical-memory ownership map or probe accessibility.
Byte-wide writes must be supported by the supplied aperture. A malicious loader
can still describe accessible ordinary RAM or inaccessible MMIO. Broader physical
memory ownership and mapping policy require a separate task.

## Diagnostics and failure

Serial discovery reports the full 64-bit address, dimensions, pitch, depth, type,
and RGB field positions/widths for direct RGB. An invalid type is rejected before
interpreting the union. The first failed validation is reported with a specific
reason. Binding success is logged only after acceptance.

An absent or rejected framebuffer causes kernel_panic before STI: maskable
interrupts remain disabled and the CPU enters the bounded diagnostic/CLI-HLT
path. Neither a rejected address nor VGA text memory is written. VGA text is not
a fallback for an unknown active mode. Compatibility graphics text calls drop
output; legacy TTY calls are guarded until explicitly initialized by a caller
that has established a real text mode. Serial remains independent of graphics.
Without a usable UART, this failure can appear as an unchanged bootloader screen
or a silent halt; no visible on-screen error is promised.

## Preparing a Dell test

The first Dell Inspiron 660 boot succeeded on December 6, 2026; see the
[reference hardware record](HARDWARE.md). It establishes visible animation, not
measured framebuffer metadata or final firmware settings. For a separately
authorized follow-up, retain the recorded model/CPU/BIOS and confirm settings,
available legacy BIOS/CSM support, Secure Boot state, GPU (integrated/discrete), display
connector, and monitor. Confirm GRUB can supply a supported 1024x768 direct-RGB
mode with the required pitch/masks and an aperture fully below 4 GiB. GOP/BGRT
or a high-address aperture does not establish compatibility with this IA-32
Multiboot 1 kernel.

The instrumented QEMU handoff is legacy BIOS GRUB i386-pc, protected-mode ring 0,
flat addressing, and legacy PIC/PIT. Optional EFI content in an ISO does not establish
native UEFI support. A UEFI-only machine requires a separately verified loader
and mode/firmware contract; Secure Boot is unverified. No firmware setting should
be changed as part of this task.

Determine whether the machine has a real enabled 16550-compatible COM1 at 0x3f8.
For a motherboard header, obtain its pinout and electrical specification before
connecting equipment; TTL and RS-232 are not interchangeable. Diagnostics use
115200 8N1. A USB serial adapter attached to the kernel machine cannot substitute
for a supported UART because there is no USB driver. If no UART is available,
arrange external observation and accept that early failures lack serial evidence;
the output-only terminal cannot report failures before successful binding. PS/2/legacy interrupt routing and
firmware aperture accessibility also remain physical-platform assumptions.
Do not write disks/removable media, install a bootloader, or change firmware
without separate explicit authorization.


## Bounded partial presentation

Task 008A adds display_present_rect and gfx_present_rect. Nonempty rectangles
must fit entirely within the validated active display; invalid/overflow-sized
requests return false without accesses. Per-row copies reuse the existing
U32/U8 safety policy and leave outside pixels/padding untouched. Full-screen
presentation remains intact. See [terminal](terminal.md) for the exact algorithm,
batching, alignment, tails and ownership contract.
