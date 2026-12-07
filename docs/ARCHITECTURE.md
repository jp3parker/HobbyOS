# Current architecture

HobbyOS is a statically linked ELF32 i686 kernel loaded at physical/linear 1 MiB
by GRUB using Multiboot 1. It executes on one CPU at ring 0 with paging disabled.
Storage is static BSS/data plus a 16 KiB bootstrap stack; no allocation or
process abstraction exists.

The assembly entry preserves EAX/EBX handoff values, establishes DF/x87/CR0 and
stack alignment, calls runtime initialization, then passes the handoff to
kernel_main. Early C initializes bounded polling COM1 diagnostics and validates
the handoff. Architecture setup loads a flat GDT and 32-bit IDT, initializes
deterministic 8259 masks, programs the PIT, and binds the bootloader framebuffer.
Only afterward does kernel_main enable maskable interrupts and enter the selected
foreground workload (torus by default, output-only framebuffer terminal optionally).

IRQ0 increments a volatile tick counter. IRQ1 filters bounded controller data, decodes verified native set 1, and enqueues
key events. IRQ1 is unmasked only after keyboard readiness; failures leave it
masked without preventing other workloads. Assembly normalizes 68-byte ring-0 frames, saves independent data
selectors/GPRs, clears live DF, aligns C calls, and restores the interrupted
state through IRET. Exceptions log register diagnostics and halt. Interrupt
call graphs are restricted to integer instructions; the renderer retains x87.

The graphics facade routes to a strictly validated direct-RGB framebuffer.
A static backbuffer and 512x384 depth buffer support triangle rendering, scaled
to 1024x768. Torus mesh generation, transformations, shading, rasterization, and
frame presentation run in the foreground. PIT ticks pace the animation; no
per-frame production logging is added for testing. Only 1024x768 with validated
16/24/32-bit RGB fields, pitch, and a complete IA-32 address span is accepted.
Production U32 stores (with byte-store fallback) preserve active pixels and leave row padding
untouched. An absent/rejected framebuffer panics over serial before STI, with
no assumed VGA fallback. See the [framebuffer contract](framebuffer.md).

libk provides a small freestanding subset, including memory/string functions,
integer diagnostic formatting, and approximate trigonometry. Its formatter is
shared by serial logging and the compatibility printf interface (its graphics
text sink currently drops output). Hosted
libc, system calls, filesystems, storage/network/USB drivers, a scheduler, and
userspace are absent.

## Framebuffer terminal

Task 008A adds a statically allocated 85x48-cell output terminal with independent
foreground/background attributes, wrapping, scrolling, control characters and
explicit flush batching. The original font is now shared production code with
hand-authored lowercase/punctuation additions. One dirty cell rectangle is drawn
into the existing backbuffer; bounded rectangular presentation updates only its
active pixels. The torus full-screen path and U32/U8 policy are retained.
Serial logging, panic and the compatibility printf sink are independent. Task 008B adds a separate boot-selected foreground keyboard echo workload
without command interpretation or IRQ rendering. See the
[terminal contract](terminal.md) for storage, APIs, boot selection and limits.

## Optional performance experiment

PERF=1 adds foreground-only serialized, capability-checked TSC timing, bounded
PIT calibration with coarse fallback, static named-region statistics, read-only
CPU/cache diagnostics and an embedded bitmap overlay. Rendering algorithms, rotation increments and pacing remain unchanged.
The default build compiles out timing hooks and links no profiler objects.
See [performance](performance.md) for stage boundaries, units, overhead,
configuration switching and the physical measurement protocol.

Task 007C adds opt-in presentation-width selections in a shared instrumented
GRUB menu, on-screen calibration attempt records and rotating raw variable MTRRs.
Task 007D promotes aligned RGB32 U32 stores to production, preserving the byte
fallback; effective physical aperture type is not completely verified. See [experiments](framebuffer-experiments.md).

## Build graph

GNU Make orchestrates content-preserving header staging, the libk submake,
content-preserving library staging, then the kernel submake. The link directly
depends on the staged archive it consumes. GCC -MD -MP dependency files track
local and staged/system headers. Content-stable configuration stamps record
effective flags, tool identity, and relevant Make/configuration file contents.
These records live beside the shared objects in each project's .build-config/
so switching output locations cannot reuse an obsolete configuration record.
Link-only flags have a separate stamp from compilation flags.

Kernel linking uses a temporary output; Multiboot validation and the mandatory
integer-only checker must succeed before it replaces the production ELF.
Staging retains timestamps when bytes are unchanged and removes previously
managed headers that disappear from the sources. An ISO input/output manifest
checks kernel/configuration contents and selected tooling, so unchanged ISO
requests do not invoke grub-mkrescue. Failed generation does not replace the
last successful image. These are incremental/repeatable workflows, not a
guarantee of byte-identical artifacts across hosts, paths, or tool versions.

The current hardware and ABI details remain in [boot](boot-contract.md),
[interrupts](interrupts.md), [framebuffer](framebuffer.md), and
[observability](observability.md).

## Physical execution evidence

On December 6, 2026, the lead developer booted the existing hybrid GRUB ISO
from USB on a Dell Inspiron 660 (Core i5-3330, Intel HD Graphics 2500, motherboard
HDMI). The torus remained visibly animated for several minutes; developer-supplied
video accompanies the report. This demonstrates integrated boot/render/display
progress on that configuration, with substantially slower animation than QEMU.
It does not independently measure PIT frequency, framebuffer metadata, cache
configuration, frame rate, or keyboard functionality. No physical serial log was
captured, and the final firmware boot mode/settings are unconfirmed. Native UEFI,
Secure Boot, SMP operation, USB input, and general platform compatibility are not
established. See [hardware reference #001](HARDWARE.md) for the observation versus
inference boundary, remaining limitations, and proposed performance investigation.

The later Task 007A physical run supplied for Task 007C remained stable at least
five minutes, around 5.31 FPS. PIT-fallback timing assigns about 96.4% of frame
time to presentation. TSC calibration failed; short regions lack precise
microsecond accuracy. The default MTRR field is UC, while effective framebuffer
type remains unknown. See the full [physical record and experiments](framebuffer-experiments.md).

Task 007D concludes the initial performance investigation after physical A/B
testing: U32 and REP32 both gave about 19.06 FPS versus U8 at about 5.31 FPS.
Scalar U32 is the compatible RGB32 production default, with no profiler overhead.
See [final results and console recommendations](framebuffer-results.md).


## Keyboard input

Task 008B uses architecture-local bounded i8042/PS/2 initialization and IRQ input,
a pure US set-1 decoder, and a 64-event static queue. The controller explicitly
disables translation; device set selection is queried before IRQ1 is unmasked.
The foreground consumer saves IF and uses atomic STI/HLT waiting. Modifier state
updates even when a full FIFO drops newer events. Serial and panic remain
independent; no input rendering runs from interrupts. See [keyboard](keyboard.md).
