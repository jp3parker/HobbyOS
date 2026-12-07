# HobbyOS

HobbyOS is an early IA-32 operating-system engineering project. Its current
QEMU baseline boots through GRUB Multiboot 1, initializes flat ring-0 segments,
exceptions and legacy PIC/PIT interrupts, and displays a rotating software-rendered
torus. Independent bounded COM1 logging and fatal exception diagnostics support
development. A boot-selectable, output-only framebuffer terminal provides text,
colors, wrapping and scrolling; a separate PS/2-compatible keyboard demo provides event-driven text echo without
a shell or native USB input. There is no allocator, paging, scheduler, userspace, filesystem,
USB stack, or shell.

The lead developer successfully booted the hybrid ISO from USB on a Dell
Inspiron 660 on December 6, 2026, with the torus animating for several minutes.
Animation was substantially slower than QEMU. Later PIT-fallback measurements
identify presentation as the dominant region; physical A/B testing now supports aligned RGB32 U32 presentation, improving
reported FPS from about 5.31 to 19.06 on that machine.
Routine automated verification continues to target QEMU's BIOS PC environment.
See [reference hardware #001](docs/HARDWARE.md) for the reported configuration,
evidence limits, and safe removable-media procedure. The final physical boot
mode/settings were not confirmed; native UEFI and Secure Boot remain unvalidated.

## Prerequisites

Use GNU Make and Python 3.8 or newer. Put an **i686-elf GCC/binutils cross-toolchain**
on PATH, including target libgcc, crtbegin.o, and crtend.o. Host GCC is not a
replacement. For example, if already installed there:

```sh
export PATH="$HOME/opt/cross/bin:$PATH"
make doctor
```

| Workflow | Additional requirements |
| --- | --- |
| Kernel build | i686-elf GCC/binutils; grub-file for Multiboot validation |
| ISO | grub-mkrescue, xorriso, GRUB i386-pc platform modules |
| Run/smoke | qemu-system-i386 |
| Host tests | Host C compiler with working AddressSanitizer and UndefinedBehaviorSanitizer |
| Debug | GDB; symbols are already included in the normal build |

On Linux Mint these host utilities are normally supplied by build-essential,
grub-common, grub-pc-bin, xorriso, qemu-system-x86, python3, and gdb, with the
host compiler's sanitizer runtimes. The cross-toolchain is separate. The build
does not install packages or change host configuration.

`make doctor` checks the complete development environment. For a smaller subset,
use `make doctor PROFILE=build`, `iso`, `test`, `run`, `debug`, or `smoke`.
GDB and the host compiler are optional for ordinary builds, but required for
their respective workflows. See [TESTING](docs/TESTING.md) for verified versions.

## Developer commands

```sh
make                 # Incremental libk + kernel build and sysroot staging
make iso             # Build current kernel; regenerate ISO only when needed
make run             # Graphical QEMU, COM1 on this terminal
make debug           # Same ISO, paused CPU, GDB at 127.0.0.1:1234
make test            # Observability, interrupts, framebuffer host tests
make smoke           # Bounded headless boot, ticks and displayed-frame checks
make check           # Host tests plus smoke test
make test-build      # Dependency regressions in a disposable source copy
make test-framebuffer-boot # Isolated invalid-handoff boots and dependencies
make PERF=1 iso      # Experimental profiler/overlay: myos-perf.iso
make PERF=1 perf-smoke # Extended performance sampling and consistency checks
make PERF=1 present-smoke # All four copy modes, same ISO and GRUB menu
make clean           # Remove generated outputs, including retained smoke logs
```

Performance instrumentation is off by default. See [performance](docs/performance.md)
for timestamp/calibration limits, exact QEMU settings, artifact selection and
Computer B measurement instructions. Physical PIT-fallback measurements now identify presentation as the dominant
region; see [Task 007C experiments](docs/framebuffer-experiments.md). U32 is now the compatible production default with U8 fallback; full effective
physical memory-type verification remains incomplete.

The default `make` neither cleans nor launches QEMU. `make check` supports `-j`;
the shared kernel prerequisite is built once. GRUB automatically boots the first
entry without menu interaction. No fault-injection path is enabled in production.
Objects, dependency files, and per-project .build-config records are ignored
and removed by make clean.

Existing entry points remain: `build.sh`, `headers.sh`, `iso.sh`, `clean.sh`, and
`qemu.sh`. They delegate to Make. QEMU arguments still work, for example:

```sh
QEMU_DISPLAY=gtk ./qemu.sh -serial file:/tmp/hobbyos-serial.log
make run QEMU_DISPLAY=sdl
make run QEMU_ARGS='-serial file:/tmp/hobbyos-serial.log'
make debug QEMU_GDB=127.0.0.1:2345
```

Linux uses QEMU's default graphical backend unless overridden. macOS retains
Cocoa; use GNU Make (`gmake` where necessary) and compatible cross/GRUB tools.
macOS execution has not been retested. QEMU_DISPLAY=none selects headless mode;
automated verification should normally use `make smoke`.

Defaults live in [mk/config.mk](mk/config.mk). Environment or Make command-line
overrides are supported for HOST, CC, AR, OBJDUMP, NM, PYTHON, HOST_CC, CFLAGS,
CPPFLAGS, LDFLAGS, QEMU, QEMU_ARGS, QEMU_DISPLAY, QEMU_GDB, GRUB_MKRESCUE,
GRUB_FLAGS, GRUB_PLATFORM_DIR, SYSROOT, ISO_DIR, ISO_IMAGE, and BUILD_DIR.
Compiler/QEMU command strings are supported; binutils and HOST_CC overrides
should name executables. Output directories must be empty or generator-owned.
For nondefault output locations, prefer paths under ignored .build/ or outside
the checkout; arbitrary output names need corresponding local ignore rules.
Use checkout/output paths without whitespace. Independent concurrent builds in
the same tree are unsupported; use one parallel Make invocation or separate copies.

## Architecture and project guidance

- [Architecture](docs/ARCHITECTURE.md)
- [Final framebuffer policy and physical results](docs/framebuffer-results.md)
- [Performance instrumentation](docs/performance.md)
- [Physical hardware results and open investigations](docs/HARDWARE.md)
- [Testing, toolchain, and debugging](docs/TESTING.md)
- [Roadmap](docs/ROADMAP.md)
- [Boot assembly/C contract](docs/boot-contract.md)
- [Interrupt and PIC contract](docs/interrupts.md)
- [Framebuffer contract and Dell preparation](docs/framebuffer.md)
- [Serial logging and panic APIs](docs/observability.md)
- [Engineering instructions](AGENTS.md)


Task 008A: `make PERF=0 run` offers a five-second GRUB menu; choose the second
entry for the output-only terminal, or let the default torus boot. In PERF=1 the
terminal is the fifth entry; the four presentation experiments are unchanged.
`make terminal-smoke` verifies the terminal separately from `make smoke` (torus).
See [terminal APIs, controls and partial updates](docs/terminal.md).


Task 008B: select the third production GRUB entry (sixth in PERF=1) for the
keyboard demo. `make keyboard-smoke` verifies real QEMU IRQ delivery/translation/
echo; `make test-keyboard-overflow` tests real overflow in an isolated build.
See [keyboard/controller contract and limitations](docs/keyboard.md). The Dell
USB receiver's kernel compatibility remains unverified.
