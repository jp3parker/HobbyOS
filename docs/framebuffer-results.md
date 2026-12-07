# Task 007D — framebuffer performance conclusion

## Physical experiment and outcome

The lead developer tested the same Task 007C experimental ISO on reference
hardware #001: Dell Inspiron 660, Core i5-3330, Intel HD Graphics 2500, 8 GB RAM,
motherboard HDMI. Each run was photographed at approximately 30 seconds uptime.
All five runs confirmed the selected mode active and 3,145,728 active bytes/frame.
These are supplied physical measurements, not new physical tests by Codex.
Photograph paths and a separately confirmed image checksum were not supplied here.

| Mode | FPS | Frame time ms | PRESENT ms | Decimal MB/s |
| --- | ---: | ---: | ---: | ---: |
| U8 initial | 5.31 | 188.224 | 181.633 | 17.319 |
| U16 | 10.21 | 97.861 | 90.795 | 34.646 |
| U32 | 19.06 | 52.439 | 45.375 | 69.327 |
| REP32 | 19.06 | 52.455 | 45.376 | 69.325 |
| U8 repeat | 5.30 | 188.446 | 181.634 | 17.319 |

U16 presentation was approximately twice as fast as U8; U32 approximately four
times as fast. REP32 was effectively identical to scalar U32 on this machine.
Overall FPS improved about 3.59x. The repeated U8 control closely reproduced the
initial result, supporting the controlled comparison. No statistical confidence
interval or individual bus-transaction latency measurement is claimed.

The investigation began with slower physical animation despite much faster
physical software rendering than QEMU. The earlier five-minute Task 007A run
showed about 5.31 FPS and presentation consuming roughly 96% of frame duration.
Its TSC calibration failed, so those earlier short-region figures were coarse
PIT-based estimates. Task 007C added identical-source store-width experiments,
repeated control methodology, better calibration diagnostics, and raw MTRR pages.
The new A/B results above use successfully calibrated invariant TSC on every boot.

All five boots reported TSC support/invariance, successful calibration, three
attempts and three accepted samples, about 2.994174 GHz estimated TSC frequency,
and about 72 ns timestamp-pair overhead. The prior physical calibration failure
is resolved in the current implementation. The old fixed global poll budget was
a plausible cause, but its exact retrospective cause was not conclusively shown.
TSC ticks remain reference-counter ticks, not measured core clock cycles.

## Cache evidence and limits

Supplied physical snapshot: CR0.CD=0, NW=0, paging disabled, MTRRs enabled, PAT
supported, physical address width 36, ten variable MTRRs, DEF_TYPE=0xC00,
PAT=0x0007040600070406, framebuffer at 0xE0000000. An enabled UC variable range
covers 0xE0000000–0xFFFFFFFF; an observed WB range also intersects the framebuffer.
The analyzer reports MTRR-derived UC, consistent with UC dominance over WB.
The profiler continues to display EFFECTIVE=UNKNOWN.

Together, the large presentation cost and nearly exact store-width scaling
support an uncacheable framebuffer access bottleneck. They do not directly
measure individual hardware transaction latency or constitute complete effective
memory-type verification. This task does not change MTRRs, PAT, CR0 cache bits,
framebuffer attributes, PCI registers or GPU configuration. Write-combining,
complete memory-type resolution and any cache-policy changes remain separate,
deferred architecture work requiring their own safety review and measurements.

## Adopted policy

PERF=0 remains the normal production build. After framebuffer validation, binding
requests scalar U32 and enables it only for direct RGB32 with four-byte-aligned
source pointer, mapped destination, original physical base and pitch. The RAM
backbuffer remains explicitly 16-byte aligned. Sixteen-/24-bit RGB, incompatible
alignment or other rejected selection conditions retain the original U8 fallback.
Invalid framebuffer metadata still follows the existing rejection/panic contract.
All previously accepted formats and color layouts remain supported.

Selection runs at binding, with one boot diagnostic reporting requested/active
mode and reason. Production links the common scalar copier, not timestamp,
profiler, bitmap-overlay, MSR diagnostic, argument-parser, U16 or REP32 code paths.
The per-frame span/alignment/capacity guards are safety checks, not profiling.
There are no production frame counters, timestamp calls, overlay draws or
periodic performance logs. Volatile store semantics and compiler barriers remain;
production presentation does not imply GPU receipt or scanout synchronization.

U32 is chosen because it achieved the same physical performance as REP32 while
retaining explicit compiler-visible volatile stores and straightforward scalar
semantics. U16 and REP32 remain available only for explicit PERF=1 experiments.
The instrumented GRUB menu deliberately retains default entry 0 as the U8 control;
entry 2 selects U32. This explicit control override does not change production
policy. All four experiments, calibrated TSC support, original reusable font and
read-only diagnostics remain available for regression comparisons.

Width/access assumptions, source aliasing, checked disjoint spans, word alignment,
byte tails, row padding and limitations are unchanged from
[Task 007C](framebuffer-experiments.md). In particular ordinary linear framebuffer
memory must accept naturally aligned CPU dword writes; no new GPU autodetection
or support for width-restricted register apertures is implied. No SIMD, GPU
acceleration, renderer/pacing change or new memory-management service is added.

## QEMU comparison and interpretation

Task 007C's explicit TCG/max, one-CPU, 128-MiB same-ISO sweep recorded:

| Mode | Last-window FPS | Mean PRESENT ms | Decimal MB/s |
| --- | ---: | ---: | ---: |
| U8 | 13.28 | 9.819 | 320.372 |
| U16 | 14.09 | 6.581 | 478.002 |
| U32 | 15.27 | 3.365 | 934.837 |
| REP32 | 15.56 | 2.582 | 1218.330 |

QEMU favored REP32 modestly; the physical result did not. That is why emulated
throughput alone was not used to choose the default. Timing sources, instrumentation
overhead and sampling windows differ from older interactive QEMU observations.
See the final verification section below for the production build's actual
execution evidence. Do not transfer QEMU results to physical hardware.

## Remaining limits and final hardware verification

Physical testing covers this reference machine and reported configuration, not
all GPUs, formats, firmware modes or monitors. Native UEFI/Secure Boot and USB
kernel input remain unverified; no accessible native UART has been identified.
The kernel still has fixed resolution, software/x87 rendering, one active CPU,
legacy PIC/PIT pacing, no paging/allocator/scheduler/userspace and no GPU driver.
Rotation is still frame-based. Existing roughly 50-FPS pacing can limit gains
once work becomes short enough. None of these restrictions is changed here.

For separately authorized final production verification:

1. Preserve the known-working experimental image and physical results. Run
   make PERF=0 check, retain myos.iso plus its SHA-256, matching staged ELF,
   source revision/diff and tool versions. No build command writes USB media.
2. Any removable-media preparation remains a separately authorized human step
   following [HARDWARE.md](HARDWARE.md). Use the same confirmed boot path and
   machine/display setup; record actual settings without guessing/changing them.
3. Boot the production image and observe the ordinary torus without overlay.
   Check colors, geometry, sustained rotation and stability for at least five
   minutes, and verify normal return to the existing OS afterward. Record video.
4. When a usable native UART is available, capture the boot line
   PRESENT requested=U32 active=U32 reason=SELECTED. With no UART and no overlay,
   production selection is inferred from image identity and compatibility policy,
   not directly measured on screen. Do not invent exact production FPS/latency
   from visual appearance. An instrumented U32 run can provide telemetry while
   remaining distinct from the production test.
5. Retain the U8 control, fallback tests and all benchmark records. A color fault,
   unexpected fallback, hang or instability warrants investigation rather than
   changing cache attributes or assuming another GPU has the same behavior.

## Next specification: Task 008 interactive kernel console

The initial hardware performance investigation is complete following the
production-policy verification recorded below. The next implementation should begin with a console
contract, not cache programming:

- Specify a bounded character-cell model, cursor/newline/backspace semantics,
  static storage, clipping and scrolling using the existing font/display APIs.
  Link the font independently of profiling when the console needs it.
- Keep serial logging and panic independent of console readiness and preserve
  the integer-only interrupt contract. Do not render or format inside IRQ handlers.
- Define a bounded foreground input queue and explicitly choose supported input.
  Current PS/2 handling does not establish USB wireless receiver support; no USB
  stack is implemented. Decide output-only bring-up versus validated input first.
- Specify how console interaction and the known-working torus are selected, plus
  host sanitizer tests for boundaries/scrolling and QEMU/manual input verification.
  Keep allocation, scheduling, userspace and a broader shell out of the initial
  console unless separately authorized.

These are recommendations only; no console, input queue or shell is implemented
in Task 007D.


## Task 007D implementation verification — December 7, 2026

Both `make PERF=0 check -j4` and `make PERF=1 check -j4` passed. This includes
observability sanitizer checks, interrupt layout/PIC tests, all 48 assembled stubs,
the 70-function integer-only linked-code check, and its compiler/FNOP negative
controls. Framebuffer ASan/UBSan checks passed 40 rejection cases, 65,536 field
combinations and 17 guarded presentations; these now exercise production U32
and U8 fallback for unaligned/16-/24-bit cases. Presentation tests passed 468
byte-identical guarded row/tail cases plus alignment, overlap/capacity, read-only
source/guard-page and selection checks. Profiler/font arithmetic and calibration
fallback tests also passed unchanged. `make test-build` passed all dependency,
ISO stability and PERF-switching checks, including absence of profiler/font/
clock/parser/REP32 symbols from production. All four `present-smoke` modes passed
from one ISO, each with twelve reporting windows, advancing PIT and changing
non-overlay scene pixels; QEMU children were cleaned up.

The final same-ISO QEMU sweep used QEMU 8.2.2, TCG, `-cpu max -smp 1 -m 128M`,
default PC/VGA, headless QMP capture, nominal PIT and TSC calibration. Host load
makes these results different from the historical Task 007C sweep above:

| Mode | Last-window FPS | Mean PRESENT ms | Decimal MB/s |
| --- | ---: | ---: | ---: |
| U8 | 11.67 | 11.191 | 281.094 |
| U16 | 12.10 | 7.317 | 429.920 |
| U32 | 12.63 | 3.964 | 793.574 |
| REP32 | 12.93 | 3.160 | 995.484 |

These are instrumented builds, including substantial overlay cost, not production
performance. All transferred 3,145,728 bytes/frame; timing and source regions are
unchanged. Production was separately observed with the same QEMU CPU/acceleration
settings using a GDB hardware breakpoint at `display_present`: after 20 warm-up
entries, 186 returning-to-entry intervals took 12.0105 host seconds (15.486
entries/s), while PIT advanced 135 to 1284 (about 11.4892 nominal seconds;
16.189 entries/s). Each interval contains the previous presentation and next
frame's work. Debugger stops and remote-protocol handling perturb execution;
this is an intrusive external cadence observation, not unperturbed FPS, internal
presentation timing or a rigorous cross-build speedup benchmark. No production
profiling hooks were added. No physical production performance is claimed.

The uninterrupted production smoke captured this actual serial sequence:

```text
[INFO] Kernel entry: magic=0x2badb002 mbi=0x00010000
[INFO] Multiboot handoff validated
[INFO] GDT loaded
[INFO] IDT loaded; PIC remapped to 0x20/0x28 masks=0xfc/0xff
[INFO] PIT programmed for approximately 100 Hz
[DEBUG] Framebuffer discovered: 1024x768 bpp=32 pitch=4096 address=0x00000000fd000000
[DEBUG] Framebuffer metadata: type=1
[DEBUG] Framebuffer RGB fields: R=16/8 G=8/8 B=0/8 (position/width)
[INFO] PRESENT requested=U32 active=U32 reason=SELECTED
[INFO] Framebuffer bound
[INFO] Maskable interrupts enabled
[INFO] Entering torus demo
```

QMP samples confirmed `active_mode=2` (U32), PIT 16 to 221, and 212,700 changed
screenshot bytes. The automated trace check found no unexpected CPU exceptions,
post-startup resets or triple faults; QEMU quit cleanly. Captured images show the
ordinary torus without an overlay. Final hardware production verification remains
the separate human procedure above; no physical device was accessed here.
