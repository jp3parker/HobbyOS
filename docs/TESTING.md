# Development verification

## Routine commands

```sh
make doctor           # Full tool inventory, no installation
make check            # Incremental build, existing host tests, QEMU smoke
make test-build       # Isolated dependency regression tests
make test-framebuffer-boot # Isolated malformed-handoff boots (slower)
```

`make test` runs the Task 003 observability tests, Task 004 frame/PIC tests,
Task 006 framebuffer tests, and Task 007A performance/font tests,
including their sanitizer checks, assembled-stub checks, and negative controls.
The interrupt-reachable FP/SIMD checker also remains mandatory on every kernel
link. ASan/UBSan remain enabled; existing LeakSanitizer exclusion is retained
because some sandbox/ptrace hosts cannot run it. Host tests clean their temporary
directories on exit. Cross-tool executable overrides are propagated into tests.

`make check` includes smoke and host tests; it does not perform physical hardware
operations or enable production fault injections. `make test-build` is separate
because it builds repeatedly in a temporary source copy. It verifies no-op
builds/ISOs, kernel/libk/header changes, linker/configuration/flag changes,
staged-file synchronization, and restoration. Logs remain under
`.build/dependencies/`; the source copy and its child builds are removed.

## Smoke test

```sh
make smoke
python3 tests/smoke.py  # Also builds the current ISO when invoked directly
```

The tracked standard-library-only harness starts a fresh headless QEMU process
group with serial capture and QMP over pipes. GRUB timeout/default configuration
boots automatically. No GDB or network endpoint is needed for smoke testing.
It verifies the current staged ELF against the symbol image and ISO manifest,
checks ordered boot messages, rejects PANIC output or premature termination,
then obtains two stopped-guest snapshots separated by continued execution.

The snapshots read the existing PIT counter and framebuffer-ready flag through
QMP using target nm symbols. Nonblack PPM screenshots must differ, and ticks
must advance. CPU trace output is checked for post-boot exceptions/resets.
This tests execution beyond the initial torus-entry message without adding
timer/frame logging to production. No Pillow or third-party Python module is
required. A stripped/renamed kernel will require adapting the symbol contract.

The default boot/execution budget is 20 seconds plus bounded shutdown cleanup;
a direct invocation allows up to 180 seconds for its separate build phase.
Use `make smoke SMOKE_TIMEOUT=30` on a slower emulator. QMP waits are bounded.
On success QEMU receives quit; failure/interruption attempts quit and falls back
to process-group termination/kill with bounded waits. SIGINT/SIGTERM are handled;
SIGKILL or host loss cannot run cleanup handlers.

Every run prints its retained artifact directory under `.build/smoke/`, containing
serial/stderr/QMP/CPU logs, screenshots when available, and result.json with
status, errors, guest samples, and process-cleanup state. These are intentional
diagnostic artifacts rather than leaked temporary resources. `make clean`
removes them; save important evidence before cleaning.

To verify the failure path without changing production source:

```sh
make iso
python3 tests/smoke.py --no-build --expect EXPECTED_NEGATIVE_CONTROL
```

This must return nonzero and retain normal serial output plus the missing-text
failure. `--no-build` is for already-current outputs; normal users should use
Make or the default direct build mode. `--timeout 0.1` exercises timeout cleanup.
Fault-injection kernels belong in separate source/output copies, never the normal
ISO. Existing Task 004 probes are test-only and are not linked automatically.

## Framebuffer tests

`sh tests/check-framebuffer.sh` compiles the actual display/graphics/TTY sources
with ASan/UBSan against guarded mocked device memory. It tests valid 16/24/32-bit
layouts, padding and boundary writes, failed-rebind revocation, overflow-safe
address/span rejection, dimensions/capacity, unsupported types/depths, and malformed
fields. A 120-byte raw handoff fixture verifies the GRUB color-union offsets.
The exhaustive red width/position sweep has 65536 combinations; guarded pixel
cases check every active/padding byte and both memory canaries. No real MMIO or
port I/O occurs. These tests are included in make test/check.

`make test-framebuffer-boot` builds in a disposable source copy. It checks source
and shared-header incremental dependencies, then separately injects an address
above 4 GiB, crossing span, missing mask, overlapping fields, wrong resolution,
text type, and missing framebuffer flag. Serial must report the specific reason
and panic; QMP must show stable CLI-HLT, IF clear, no ticks, and null framebuffer
and VGA pointers. CPU traces reject unexpected exceptions/resets. Builds and
QEMU waits are bounded; process groups and the source copy are cleaned up.
Logs and result.json remain under .build/framebuffer-boot/. The copied normal
source is restored and rebuilt before disposal; production source/ISO is never
replaced by these test configurations. The optional suite uses the same Python,
QEMU, cross-toolchain, and GRUB requirements as smoke; no GDB is required.

The normal smoke test also requires the framebuffer metadata/RGB diagnostic
messages before binding. See [framebuffer](framebuffer.md) for accepted formats,
safe failure, arithmetic versus physical accessibility, and Dell preparation.

## Performance instrumentation

```sh
make test
make check
make test-build        # Includes PERF 0/1 switching and ISO preservation probes
make PERF=1 check
make PERF=1 perf-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
```

check-perf.sh adds ASan/UBSan tests for exact overflow-safe conversions, aggregation,
PIT wrap, bounded calibration failure, CPUID/MSR gating, rates, overlay formatting,
and guarded font output in all accepted depths. Architecture reads are mocked in
host tests; this does not assert physical measurements. perf-smoke adds a 12-second
QEMU sample interval and checks complete serial snapshots against their rate,
count, total and byte formulas. It reuses smoke's bounded QMP/process cleanup and
retains perf-result.json with the command, measurements and consistency result.
Production no-op hooks and separate named ISOs are checked by the dependency suite.

For an unsupported-TSC runtime check, build the instrumented ISO first, then use
make PERF=1 smoke with QEMU='qemu-system-i386 -accel tcg -cpu max,tsc=off -smp 1'.
Serial/overlay must report coarse PIT fallback; fast stages/bandwidth may be zero
or N/A. The extended perf-smoke test deliberately requires a calibrated TSC.
See [performance](performance.md) for limitations, overhead and Computer B capture.

## Task 007C presentation experiments

make test/check also run 468 guarded byte-equivalence row/tail cases, real display
integration for accepted depths and fallback modes, read-only source/guard pages,
MTRR decoding/segmentation/overlap and expanded calibration rejection fixtures.
No existing sanitizer/negative control is removed. make PERF=1 present-smoke boots
all four GRUB entries from one ISO, verifies selected modes and retains a
comparison.json plus extended per-run results/screenshots. Its QMP keyboard timing
is bounded; a missed menu selection fails the expected-mode assertion. Existing
smoke adds an optional --boot-entry 0..3 (or SMOKE_BOOT_ENTRY) without changing
normal selection behavior. Production menu remains unchanged.

Use the exact explicit TCG command and physical protocol in
[framebuffer experiments](framebuffer-experiments.md). Compare only matching
selected/active modes, byte counts and timing sources. Detailed cache pages are
read-only; a default UC field is not proof of effective framebuffer type.

## Debugger and graphical/manual verification

```sh
make debug
# In another terminal:
gdb kernel/myos.kernel
(gdb) target remote 127.0.0.1:1234
(gdb) hbreak kernel_main
(gdb) continue
```

QEMU starts with -S and a localhost GDB endpoint. Override the port with
`make debug QEMU_GDB=127.0.0.1:2345`; exposing another interface is an explicit
user choice. This uses the same optimized, symbol-bearing production image,
not a separate fault or low-optimization build. Some locals may be optimized out.

`make run` opens graphical QEMU with COM1 on the terminal and monitor disabled.
Use QEMU_DISPLAY=gtk/sdl/cocoa as supported by the host, or explicit -serial/-monitor
arguments through QEMU_ARGS or qemu.sh. Verify visible rotation and ordered serial
output. Smoke screenshots provide headless evidence of the same graphical output.

## Currently verified environment

Linux Mint 22.3; GNU Make 4.3; Python 3.12.3; i686-elf GCC 15.3.0;
GNU Binutils 2.47.20260726; GRUB utilities 2.12; xorriso 1.5.6;
QEMU 8.2.2; host GCC 13.3.0 with ASan/UBSan; GDB 15.1.

The target remains GNU C11, -O2 -g, -ffreestanding -Wall -Wextra, with
-mgeneral-regs-only for interrupt-safe objects and x87 for renderer/trigonometry.
-MD -MP includes system/staged header dependencies; -MMD would omit important
sysroot headers. See the [GCC dependency-option documentation](https://gcc.gnu.org/onlinedocs/gcc/Preprocessor-Options.html).
Other optimization/toolchain choices can expose additional indirect helper
calls and deliberately fail the finite interrupt-call-graph check. Review that
contract instead of bypassing it. Only the stated configuration is runtime-verified.

GRUB i386-pc modules are required for the verified BIOS path. Optional EFI modules
may affect ISO packaging, but native UEFI execution is not validated. On macOS,
use GNU Make and matching cross/GRUB tools; current execution evidence is Linux.
No claim of cross-host byte-for-byte reproducible ISOs is made: timestamps,
absolute debug paths, and external tool versions can affect bytes.

## Task 007D production policy verification

Production make check requires ordered boot diagnostics selecting U32 and samples
active_mode=2 during continued animation. Existing framebuffer sanitizer/guard
cases now exercise the normal compiled U32 default and assert U8 fallback for
16/24-bit formats and unaligned addresses. Instrumented equality tests and all
four same-ISO GRUB smoke selections remain enabled. Build switching also asserts
that production links the scalar copier but no profiler, font, parser or REP32
helper. No existing test or interrupt negative control is removed.

See [final policy/results](framebuffer-results.md) for physical validation and
how external production cadence observations differ from instrumented timing.

## Task 008A framebuffer terminal

`make test` (and therefore `make check`) runs `tests/check-terminal.sh` with ASan
and UBSan in both production and instrumented compilation. It adds cell/control/
attribute/scroll/clear/batching/formatting/ASCII tests and twelve framebuffer
format/alignment fixtures: 144 guarded production rectangles, 240 instrumented
rectangles including explicit U8/U16/U32/REP32, and tiled/full-screen equivalence.
Rejected zero/outside/SIZE_MAX requests do not touch device memory. Valid copies
preserve source, guards, outside pixels and padding. Existing tests and negative
controls remain enabled. Configuration tests now require the explicitly shared
font and terminal in production while still rejecting profiler/clock/parser/REP32.

```sh
make PERF=0 check
make PERF=0 terminal-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make PERF=1 check
make PERF=1 terminal-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make PERF=1 present-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make test-build
```

Terminal smoke is additional to ordinary torus smoke. It selects GRUB entry 1
in production or 4 in PERF, waits for the actual output-only demo ready marker,
checks ordered diagnostics, snapshots/PIT advancement and clean QEMU termination,
then checks exact A/a/0/colored-G pixels against independent bitmap fixtures in
both screenshots. Pixels outside the uptime row must remain unchanged. Artifacts remain in
the selected `.build[/perf]/smoke/<run>/` including terminal-result.json. No keyboard
event is sent to the kernel; QMP keys only select the GRUB menu entry.

Actual December 7, 2026 verification: clean production and instrumented `check`
passed, as did both terminal smokes, the existing four-mode torus comparison and
dependency/configuration checks. Production terminal PIT progressed 230→432;
instrumented terminal 392→595. Color/glyph pixel checks and changing uptime
passed; no unexpected kernel exceptions/resets/triple faults were found and
process cleanup passed. Captures show uppercase/lowercase/digits/punctuation,
colors, tab alignment, a corrected backspace example, carriage-return overwrite
and a wrapped line. The foreground scroll loop precedes the final readable
sample; scrolling/attribute semantics also have host assertions.

QEMU 8.2.2, TCG/max, one CPU and 128 MiB, headless default PC/VGA, calibrated TSC:

| Optional terminal benchmark | Samples | Mean us | Min us | Max us |
| --- | ---: | ---: | ---: | ---: |
| One 12x16 glyph drawn into RAM | 64 | 25 | 19 | 365 |
| One 12x16 partial device presentation | 64 | 8 | 3 | 305 |
| Full-screen presentation | 4 | 3659 | 3577 | 3729 |
| One-row scroll + full cell rasterization/presentation | 8 | 92565 | 90586 | 94904 |

These are optional startup elapsed-time estimates with timestamp/IRQ/TCG/JIT
noise, not physical measurements or guaranteed latencies. The model-only putc
cost is not independently measured. No benchmark/timestamp hooks run in PERF=0;
only shared font/terminal/presentation code is linked. See [terminal](terminal.md)
for exact regions, APIs, batching and limitations. No physical terminal test or
media write was performed.

## Task 008B keyboard integration

```sh
make PERF=0 check
make PERF=0 keyboard-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make PERF=1 check
make PERF=1 keyboard-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make test-keyboard-overflow QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make test-build
```

`test`/`check` add ASan/UBSan pure decoder/queue tests and mocked controller tests:
ordinary/extended make/break, US letters/digits/punctuation, independent modifiers,
Caps+Shift/repeat, Pause/Print Screen swallowing and damaged prefixes, 1,000 FIFO
wraps plus uint32 counter rollover, full-queue modifier consistency, caller IF and
atomic-wait behavior. Mocked I/O covers explicit native set-1/query/translation,
ACK/RESEND filtering, preserved auxiliary settings, empty/auxiliary/error status,
16-byte IRQ bounds, absent/stuck/missing responses, invalid configuration and
scan set, and bounded drain/retry failures. Existing PIC expectations now assert
initial 0xfe, transition to 0xfc only for ready keyboard and masking back to 0xfe;
all EOI/spurious/frame/compiler/FNOP negative-control assertions remain.

The tracked `keyboard-smoke` uses the same ISO/ELF manifest checks and bounded QMP
process group as other smokes, selecting menu index 2 (production) or 5 (PERF).
It verifies ordered READY/setup diagnostics, actual IRQ1/byte counts, consumed
events and exact terminal cells from QMP target memory, screenshots, PIC master
ISR bit 1 cleared after dispatch, PIT progression, HLT with IF enabled and a
subsequent key waking the consumer. The bounded debugger history contains real
foreground-consumed events, with physical identity, character/modifier snapshots
and sequence numbers. QMP inputs traverse the emulated PS/2 device and IRQ path;
these are not calls to the host decoder or synthetic INT instructions.

Inputs cover `a`, Shift-A, Caps/A, Caps+Shift/A, digit/Shift-digit, printable X
then Backspace, Enter, B, all requested navigation keys, Ctrl-C/Alt-D, independent
right Ctrl/Alt, Escape and Tab, idle, then Z. Expected text begins `aAAa1!` on
one line and `b` on the next, without Ctrl/Alt text; the final Z follows a tab.
Results/screenshots/serial/CPU/QMP traces remain in `.build[/perf]/keyboard/<id>/`.
SIGTERM/SIGINT cleanup returns failure and terminates QEMU; no network endpoint
or optional image library is required by the tests.

The separate `test-keyboard-overflow` copies sources into a disposable directory,
delays only that copy's foreground consumer for 300 PIT ticks and injects real
keyboard input while IRQs run. It asserts capacity 64, positive drops, safe recovery
and lowercase B after an overflowed Shift make/break, with a sequence gap. The
copy and child builds are removed and diagnostics kept under keyboard-overflow/.
No delay/test hook is enabled in the production source or ISO.

Actual December 7, 2026, QEMU 8.2.2, explicit TCG/max, one CPU, 128 MiB:
production and instrumented checks, both existing terminal smokes, keyboard
smokes and dependency tests passed. Each keyboard run observed IRQ1 0→80,
62 consumed events and 12 echoed control/printable actions. Production PIT
advanced 11→353 and PERF 11→352. Exact make-A characters were a/A/A/a with stable
physical key 0x1e, and E0 navigation/right modifiers were observed. Idle snapshots
showed HLT=1/IF=1, no consumption during idle, then successful wake/echo. Master
PIC mask was 0xfc with ISR=00 after handling. No unexpected kernel CPU exceptions,
post-startup resets or triple faults were detected; processes were cleaned up.

The isolated flood queued 64, dropped 138 while its consumer was held, then
consumed 66 total after a later B press/release; B's event had character 98,
modifiers 0 and sequence 203. PIT advanced 177→508 across held/recovered snapshots.
Temporary source was removed. A separate real QEMU `-machine pc,i8042=off` torus
smoke logged `Keyboard ABSENT: set=0 translation=0 IRQ1=masked`, advanced PIT
14→218 and changed displayed pixels. This establishes graceful missing-controller
boot on that emulator, not arbitrary physical compatibility.

No physical keyboard test or USB support is claimed. See the complete
[keyboard/controller contract](keyboard.md) and [hardware procedure](HARDWARE.md).
