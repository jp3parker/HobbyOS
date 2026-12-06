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
Only afterward does kernel_main enable maskable interrupts and enter the torus.

IRQ0 increments a volatile tick counter. IRQ1 uses the existing minimal translated
PS/2 handler. Assembly normalizes 68-byte ring-0 frames, saves independent data
selectors/GPRs, clears live DF, aligns C calls, and restores the interrupted
state through IRET. Exceptions log register diagnostics and halt. Interrupt
call graphs are restricted to integer instructions; the renderer retains x87.

The graphics facade routes to a strictly validated direct-RGB framebuffer.
A static backbuffer and 512x384 depth buffer support triangle rendering, scaled
to 1024x768. Torus mesh generation, transformations, shading, rasterization, and
frame presentation run in the foreground. PIT ticks pace the animation; no
per-frame production logging is added for testing. Only 1024x768 with validated
16/24/32-bit RGB fields, pitch, and a complete IA-32 address span is accepted.
Byte-wide volatile device stores preserve active pixels and leave row padding
untouched. An absent/rejected framebuffer panics over serial before STI, with
no assumed VGA fallback. See the [framebuffer contract](framebuffer.md).

libk provides a small freestanding subset, including memory/string functions,
integer diagnostic formatting, and approximate trigonometry. Its formatter is
shared by serial logging and the compatibility printf interface (its graphics
text sink currently drops output). Hosted
libc, system calls, filesystems, storage/network/USB drivers, a scheduler, and
userspace are absent.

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
[observability](observability.md). Physical
hardware, Secure Boot, and native UEFI execution remain unverified.
