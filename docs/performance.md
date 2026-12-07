Task 007D has adopted aligned RGB32 U32 presentation for production; see
[physical results and final policy](framebuffer-results.md). The reusable
profiler, calibrated clock and read-only diagnostics remain
PERF=1-only (Task 008A shares the original font with the production terminal), with the explicit U8 control still the instrumented menu default.

# Experimental performance instrumentation (Task 007A)

This is measurement infrastructure, not a framebuffer optimization. Physical Task 007A PIT-fallback measurements have now been supplied; presentation
dominates the Dell run. See [Task 007C](framebuffer-experiments.md) for the table,
calibration correction, boot-selected copy experiments and current limitations. The same instrumented ISO is intended for QEMU and reference hardware
#001 (Computer B, Dell Inspiron 660). Keep the successful production image.

## Build selection and artifact identity

```sh
make PERF=1 iso       # myos-perf.iso
make PERF=1 check     # existing tests, new tests, ordinary smoke
make PERF=1 perf-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make PERF=0 iso       # normal myos.iso, no profiler/overlay
```

PERF accepts only 0 or 1 and defaults to 0. PERF=1 stages into .build/perf/sysroot
and .build/perf/isodir, with manifests and logs in .build/perf. The named ISO is
myos-perf.iso. Existing output overrides remain supported. Object files and the
active symbol ELF kernel/myos.kernel are shared across configurations: configuration
stamps force recompilation/relinking when flags/object lists/sysroots change.
Never run independent builds concurrently in the same checkout. Run Make with the
matching PERF selection before debugging or testing an ISO; a stale symbol ELF
from the other configuration is deliberately rejected by smoke. The ISR checker
is mandatory in both configurations. No profiling objects are linked in PERF=0;
inline hooks compile away. Font code is shared with the production [terminal](terminal.md); its presence
in PERF=0 does not bring in profiler, overlay, clock or MSR diagnostics.

Before further builds, archive the successful ISO under a distinct ordinary file
name outside generated output directories and record its checksum/source revision.
The exact originally booted USB image must be identified by the developer; a local
ISO is not automatically evidence of that image's identity. PERF=1 leaves myos.iso
untouched; PERF=0 rebuilds the production source configuration. Rebuilding does not
promise a byte-identical historical ISO. Neither make target writes physical media.
Default make clean removes .build (including performance logs/staging), while
make PERF=1 clean also removes its owned named image. Save evidence first.

## Clock contract

`kernel/perf_clock.h` exposes perf_clock_initialize(), perf_clock_read(), and
perf_clock_get_info(). This is foreground ring-0, single-CPU infrastructure;
initialize after the PIT is programmed and maskable interrupts are enabled.
No profiling runs in interrupt handlers, and the IRQ0 counter is unchanged.

CPUID availability/leaf limits are checked before feature discovery. RDTSC is
used only when CPUID.1:EDX.TSC is set. Each measurement uses:

```
CPUID(0); RDTSC; save EDX:EAX into EDI:ESI; CPUID(0)
```

One volatile assembly block clobbers memory, flags, and CPUID's GPR outputs.
CPUID serializes execution on both sides of the sample; the preceding CPUID also
orders/drains earlier CPU stores. This deliberately includes CPU architectural
store completion in presentation timing. It does not flush dirty cache lines,
confirm GPU receipt/scanout, or measure display latency. No LFENCE/MFENCE,
RDTSCP, SSE initialization, or extended-state dependency is introduced. See
[Intel's serializing-instruction contract, volume 3A section 8.3](https://www.intel.cn/content/dam/www/public/us/en/documents/manuals/64-ia-32-architectures-software-developer-vol-3a-part-1-manual.pdf).

Task 007C supersedes the original single-window poll budget with up to three
progress-bounded calibration attempts and detailed on-screen failure records.
Frequency still uses delta_TSC * 1193182 / (PIT_ticks * 11931). See the
[calibration contract](framebuffer-experiments.md) for bounds and all rejection
conditions. PIT fallback now serializes CPU stores with CPUID where supported.

CPUID invariant-TSC capability is reported separately. Invariant TSC ticks are
reference-clock ticks, not actual core cycles. When invariant-TSC is absent,
conversion assumes the calibrated rate stays stable; frequency/power-state or
virtual-clock changes can invalidate that estimate. The profiler cannot infer
core utilization or CPU operating frequency from TSC. Counter rollback rejects
samples and sets the overlay ERR flag; it is not interpreted as an enormous
wrapped duration.

Unsupported TSC or failed calibration uses extended PIT ticks (about 10 ms
resolution). Fast regions can measure zero; presentation bandwidth is N/A when
its average quantizes to zero. No unsupported optional timestamp/MSR instruction
is attempted. The existing animation still requires working PIT delivery: this
fallback does not repair a failed timer. Uptime extends unsigned deltas once per
frame; more than one full 32-bit wrap between observations is unsupported.

64 empty native timestamp pairs report minimum, mean, and maximum ticks. The
overlay converts these to nanoseconds; serial retains raw counts. A separate
EMPTY-API region samples 64 empty profiler API pairs. Neither cost is subtracted:
short regions remain biased upward, interrupts can inflate samples, and the
native benchmark is not a bound on worst-case latency. There are 14 timestamp
reads per normal instrumented frame (seven pairs), plus report timestamps about
once per second. Bookkeeping is statically bounded; overlay/report times are
reported independently. Capture these overheads on the Dell too.

## Profiler API and arithmetic

`kernel/perf.h` provides:

```c
uint64_t perf_begin(void);
bool perf_region_end(struct perf_region* region, uint64_t start);
void perf_region_log(const struct perf_region* region);
void perf_end(enum perf_region_id id, uint64_t start);
const struct perf_stats* perf_get_stats(enum perf_region_id id);
```

A reusable caller-owned region needs only static storage:

```c
static struct perf_region work = { .name = "work" };
uint64_t start = perf_begin();
/* measured work */
perf_region_end(&work, start);
/* occasional foreground reporting */
perf_region_log(&work);
```

Count, total, min and max accumulate in raw clock ticks. Average is converted aggregate elapsed time divided by count, preserving
fractional-tick means even with the coarse PIT source. Zero samples yield zero summaries. Counts/totals never
wrap: unrepresentable additions are rejected and the dropped counter saturates.
No heap, nesting stack, interrupts, callback registration, or lock is required;
regions are foreground-only and may not be accessed concurrently. The pipeline
uses fixed named IDs. PERF_FRAME deliberately contains the other stage regions;
do not add it to them. Report overhead and EMPTY-API are separate.

`perf_math.h` contains exact floor(a*b/divisor) using 64-bit quotient/remainder
long arithmetic, with overflow/zero-divisor failure and no target __int128 ABI.
Time/rate conversions reuse this routine. The bounded 64-bit fixed-decimal helper
is for counters the existing formatter cannot represent on IA-32; ordinary line
formatting reuses libk format_vwrite. No existing printf behavior changed.

## Measured regions and rates

| Region | Boundaries |
| --- | --- |
| TRANSFORM | sin/cos setup through all transformed/projected vertex attributes |
| CLEAR | gfx_clear plus the complete depth-buffer clearing loop |
| RASTER-SCALE-FORMAT | Triangle validation/rasterization, material evaluation, depth test, 2x scaled pixel writes and format packing into RAM |
| OVERLAY | Drawing cached diagnostic strings into the same backbuffer |
| PRESENT | The existing single gfx_present/display_present call, including ordered CPU-store completion |
| WAIT | The unchanged timer_wait_until call, including HLT/interrupt latency and a timestamp baseline even when no waiting was needed |
| FRAME | Start of renderer work through rotation updates, existing pacing and deadline correction; includes stage boundaries/bookkeeping and IRQ time |
| REPORT | Once-per-refresh statistics conversion, cached string construction and serial output; outside FRAME |
| EMPTY-API | Startup-only 64 empty perf_begin/perf_end pairs |

Scaling and format conversion are interleaved inside per-pixel rasterization;
they cannot be separated cheaply without restructuring. No per-pixel timestamp
was added. Overlay RENDER is TRANSFORM + RASTER-SCALE-FORMAT average, excluding
clear, overlay, presentation and waiting. Stage min/mean/max/total are cumulative
since profiling initialization, so transient costs are not smoothed away by reset.

FPS is completed presentations/frames per elapsed reporting window, not monitor
refresh rate. AVG FRAME on screen is window elapsed time/frame count (cadence),
including previous reporting overhead; serial FRAME is the separately measured
work interval excluding REPORT. The first window begins with the first rendered
frame after mesh setup. Reports are refreshed after >=101 PIT ticks, so a slow
frame can make the interval longer than a second. FRAME and individual stages
are cumulative summaries; FPS/cadence use the latest window. REPORT is one report
behind when its own statistics are printed. No per-interrupt/frame serial logging
is enabled in production.

Framebuffer bytes/frame = width*height*(bpp/8), excluding device row padding;
it is the exact active byte-store count of the existing presentation loop.
Bandwidth = bytes/frame divided by cumulative mean PRESENT time (rounded to
microseconds), in decimal MB/s on screen and bytes/s over serial. This is CPU
presentation throughput, not independently observed bus traffic or GPU bandwidth.
PIT ticks and uptime are extended IRQ0 counts and nominal divisor/input-clock
conversion since PIT initialization, not power-on time or independently measured
wall time. Interrupts, firmware activity and instrumentation affect elapsed costs.

## Overlay and hardware diagnostics

The original embedded 5x7 font in font.c, extended with lowercase and ASCII
punctuation in Task 008A, uses 6x8 opaque cells,
scales 1–4, clips every edge through display_putpixel, and caps each string at
128 characters. Unknown glyphs become '?'. There are no runtime font files,
allocations or control semantics within the font API. The separate terminal
provides text wrapping/scrolling without input. The overlay caches
24 bounded 80-character lines in two panels, refreshes strings about once per second, and draws
at scale 2 into the cleared backbuffer each frame. It issues no presentation call;
the renderer still presents exactly once per frame. All supported pixel depths
use the existing display packing/validation contract. Full redraw has measurable
cost, which OVERLAY reports rather than hiding. It can cover scene pixels; it
is experimental diagnostic output, not an optimized renderer.

CPUID vendor/family/model/stepping, hypervisor/TSC/invariant/MSR/MTRR/PAT flags,
and read-only CR0.CD/NW/PG are reported. Only GenuineIntel family 6
with CPUID MSR support and the hypervisor bit clear is admitted to the reviewed RDMSR path. Advertised MTRR
support then permits MTRRCAP (0xFE), DEF_TYPE (0x2FF), and up to 16 supported
variable base/mask pairs (0x200+2n, 0x201+2n, bounded by VCNT). PAT (0x277) is
read only with PAT support. Other vendors, advertised hypervisors, and unreviewed families
omit cache MSRs rather than speculative #GP probing; there is no recovery probe.
The raw-read policy follows [Intel SDM volume 4 architectural MSR tables](https://cdrdv2-public.intel.com/774500/335592-sdm-vol-4.pdf).

Serial prints all collected raw values, enabled/fixed-enabled bits, default type
and variable count. On screen the CPU identity, capability/calibration state,
cache-control bits and available raw default/PAT values are concise. If a specific
feature is absent its raw MSR field is zero-initialized, not a register read;
check MTRR/PAT capability/status before interpreting it. No effective framebuffer
memory type is asserted: fixed ranges are not dumped and applicable CR0/MTRR/PAT/paging rules must be
resolved for the whole aperture. Task 007C retains variable pairs and reports a
conservative segmented MTRR-derived classification, while effective type remains
explicitly UNKNOWN.
No WRMSR, cache-control write, power-management write or PCI configuration access
is added. The 16-range display bound may truncate unusual hardware; serial says so.

## Tests and collecting on Computer B

Run make test / make check in the normal configuration and make PERF=1 check.
New host ASan/UBSan tests use 10000 independent host __uint128 arithmetic oracles,
wrap/overflow/rate/aggregation checks, raw formatting assertions, clipped glyphs
and guarded 16/24/32-bit presentation. Mocked architecture tests exercise absent
CPUID/TSC, stopped PIT, calibration across tick wrap, and permitted/omitted MSRs.
make test-build retains every existing assertion and additionally checks PERF
0→1→0 switching, matching staging, stable no-op builds, and preservation of each
other's ISO. The interrupt FP/SIMD checker and its negative controls remain intact.

The extended perf-smoke target uses the existing bounded smoke process/QMP
cleanup in-process, waits for the first complete report before snapshots,
observes another 12 seconds, and verifies changes below the overlay as well as
multiple complete reports. It checks calibration bounds, FPS/cadence formulas, stage
counts/min/mean/max/totals, non-overlap, bytes/bandwidth, PIT-derived uptime, CPU
traces and process cleanup. Its perf-result.json, serial logs and PPM screenshots
are retained next to ordinary smoke artifacts. It is additional to make check.

For Computer B, after review:

1. Build once with make PERF=1 iso, record sha256sum myos-perf.iso and the source
   revision/diff, and run the exact image under the explicit QEMU command above.
   Archive the ISO, symbol ELF and measurements together before switching builds.
2. Preserve the known-working production USB/image. Media preparation is a
   separately authorized human operation following [HARDWARE.md](HARDWARE.md);
   no physical writes are authorized by this task or these commands.
3. Boot the same hashed instrumented ISO on the Dell using the previously
   successful path. Record the actual firmware entry/settings, without guessing
   or changing them based on this document. Capture readable photos/video of the
   whole overlay after warmup, then at several later times (e.g. 10/30/60 seconds).
4. Transcribe FPS/frame, clear/transform/render, presentation/wait, overlay/report,
   bytes/bandwidth, PIT/uptime, address/depth/pitch, TSC Hz/invariant/calibration,
   empty-pair overhead, CPU identity and cache status/raw values. Note unknown/N/A
   or ERR, stalls, visible corruption and the method's video sampling limits.
5. With no accessible native UART, do not expect detailed variable-MTRR serial
   logs or early-failure evidence. Do not attach an unverified motherboard header
   or infer cache type from the concise overlay. Retain raw screenshots and ask
   for a separately reviewed diagnostics method if more data is needed.
6. Compare the same image/configuration and account for measured overlay/report
   cost. Review the actual physical results before authorizing any optimization.

The supplied physical Task 007A measurements are recorded in Task 007C. No
physical wide-store A/B testing, media writes or cache-policy changes have been
performed by Codex. QEMU results do not establish the Dell's TSC rate, cache state or
presentation bottleneck. CPUID/MSR correctness relies on honest architectural
feature reporting (a hidden hypervisor can pass the guard); SMP migration, arbitrary VMM MSR models, frequency changes,
reference-timer failure and damaged-stack diagnostics remain limitations.

## Historical Task 007A QEMU verification — December 6, 2026

Final run: QEMU 8.2.2 (Debian 1:8.2.2+ds-0ubuntu1.20), explicit TCG,
`-cpu max -smp 1 -m 128M`, default PC machine/VGA/firmware for that version,
CD-ROM ISO, headless display, serial file, QMP stdio, no reboot/shutdown and
int/cpu_reset tracing. No KVM or icount option was used. No concurrent build
suite ran during the final sampling interval; other host scheduling remains
uncontrolled. These are elapsed-time estimates, not benchmark guarantees.

ISO SHA-256: `eb9f9b96a51f46d1490370e9368b8a2371c23f7f4495dbc820aba186b6c656b0`.
Staged ELF SHA-256: `ff326150be9bb4d62c70a1072cff4503200658c41d3c1538e0c45a901ec07a97`.

The run passed 12 complete report checks. After calibration and first
report, QMP samples 134→1336 PIT
ticks span a 12-second observation interval. 192204 RGB bytes
below the overlay changed, independently of changing diagnostic text. Screenshots
show different torus orientations and a readable numeric overlay. No unexpected
exceptions, triple faults or resets occurred; only the two QEMU startup reset
records were present. QEMU exited zero with process cleanup confirmed.

TSC estimate: 3392151593 Hz across 25 PIT intervals. The virtual CPU reports
AuthenticAMD family 6/model 6/stepping 3, hypervisor=1, TSC=1, invariant=0,
MSR/MTRR/PAT=1. CR0=0x00000033, CD=0, NW=0, PG=0. Cache MSRs were omitted by
the normal virtual-CPU policy; effective memory type is unknown.

Last window: 14 frames / 1018197 estimated
microseconds = 13.74 FPS, 72728 microseconds mean
cadence. Cumulative region summaries:

| Region | Samples | Mean ms | Minimum ms | Maximum ms | Total ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| CLEAR | 163 | 5.382 | 4.765 | 11.773 | 877.397 |
| TRANSFORM | 163 | 4.101 | 3.707 | 7.752 | 668.485 |
| RASTER-SCALE-FORMAT | 163 | 44.945 | 39.497 | 81.235 | 7326.135 |
| PRESENT | 163 | 11.259 | 9.937 | 23.254 | 1835.352 |
| WAIT | 163 | 0.002 | 0.000 | 0.066 | 0.392 |
| OVERLAY | 163 | 10.249 | 0.824 | 22.547 | 1670.680 |
| FRAME | 163 | 75.970 | 61.710 | 134.605 | 12383.197 |
| REPORT | 11 | 2.125 | 1.597 | 4.028 | 23.375 |

FRAME contains the disjoint stages; REPORT is outside FRAME and is one completed
report behind when printed. Window cadence and cumulative FRAME mean summarize
different intervals. Means use converted aggregate totals/count, preserving
fractional PIT-tick means in the unsupported-TSC fallback.

Active stores/frame = 3145728 bytes; mean presentation throughput
= 279396749 bytes/s (decimal MB/s on screen). Overlay drawing is
about 13.5%
of cumulative FRAME time here, with report cost additional about once per second.
The instrumentation is not claimed to be negligible.

Native empty-pair ticks min/mean/max: 151/1026/52828, approximately
45 ns / 302 ns /
15.57 microseconds. The full API probe accumulated
33 microseconds across 64 empty pairs
(approximately 0.52 microseconds/pair
from rounded totals), maximum 25 microseconds.
Startup/JIT/interrupt outliers remain included; these are not worst-case bounds
and no cost is subtracted from measurements.

The final image also passed max,tsc=off smoke using coarse PIT fallback, and a
separate IvyBridge,hypervisor=off TCG smoke exercising actual emulated RDMSR:
MTRRCAP=0x508, DEF_TYPE=0xc06, eight variable pairs, PAT=0x0007040600070406.
The hypervisor-bit override is an explicit probe, not proof of bare metal or
physical Intel cache settings. Those traces also contain no unexpected CPU
exception/reset records and QEMU cleanup succeeds.

make test, make PERF=0 check, make PERF=1 check and make test-build passed.
Existing observability, PIC/frame, 48 assembled ISR-stub, framebuffer sanitizer,
integer-only checker and negative-control tests remain passing. New host tests
passed 10000 arithmetic oracle cases plus calibration/aggregation/rate/font/
overlay cases. The dependency suite additionally checks PERF 0→1→0, staging,
ISO preservation and no-op outputs. Final active symbol/kernel build is PERF=0;
the performance ISO and matching staged ELF remain separately available.

Generated evidence: `.build/perf/smoke/20261206-235739-51809c57/` contains serial,
CPU/QMP logs, PPM screenshots, result.json and perf-result.json. Archive before
cleanup. These historical QEMU results preceded the now-supplied physical wide-store A/B results; the subsequently supplied
Task 007A physical table is recorded in Task 007C.

Task 008A adds optional TERM-GLYPH/PARTIAL/FULL/SCROLL startup measurements for
the terminal workload only; see [terminal](terminal.md). Torus stage boundaries
and pacing are unchanged.
