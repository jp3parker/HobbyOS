> Historical Task 007C experiment record. [Task 007D results and policy](framebuffer-results.md) supersede its U8 production-default statements; the U8 instrumented control remains available.

# Task 007C — physical framebuffer presentation experiments

## Supplied physical evidence

The lead developer reports the Task 007A instrumented kernel remained stable on
reference hardware #001 (Computer B, Dell Inspiron 660/i5-3330/HD Graphics 2500)
for at least five minutes. The supplied observations are transcribed below.
They were not newly collected by Codex. The exact source revision/ISO checksum
and raw recording locations were not supplied with this table.

| Metric | Interactive QEMU | Physical Dell, approximately five minutes |
| --- | ---: | ---: |
| FPS | 14.72 | 5.31 |
| Average frame duration | 67.906 ms | 188.320 ms |
| Buffer clearing | 5.148 ms | 1.491 ms |
| Vertex transformation | 3.907 ms | 0.006 ms |
| Total rendering | 42.824 ms | 2.142 ms |
| Rasterization/scaling | 38.917 ms | 2.136 ms |
| Framebuffer presentation | 10.297 ms | 181.635 ms |
| Overlay drawing | 9.989 ms | 1.628 ms |
| Framebuffer bandwidth | 305.499 MB/s | 17.318 MB/s |
| Bytes/frame | 3145728 | 3145728 |
| Framebuffer address | 0xFD000000 | 0xE0000000 |
| Mode | 1024x768x32 | 1024x768x32 |
| Pitch | 4096 | 4096 |

Physical FPS stayed around 5.3 over the observed run. Presentation is about
96.4% of the reported 188.320 ms frame duration: this identifies the dominant
measured region. It does not establish why those stores are expensive.

**Physical TSC calibration failed.** These physical values use coarse nominal
PIT timing (about 10 ms ticks). Aggregation permits fractional-tick displayed
means, but does not establish precise microsecond accuracy for short regions.
In particular the displayed 0.006 ms transform time is not an independent 6-us
measurement. Video timestamps suggest PIT uptime progresses approximately in
real time; that does not measure the precise PIT frequency or eliminate timing
bias. Preserve raw displayed values, timing source and sample interval together.

Reported physical CPU/cache snapshot: GenuineIntel family 6/model 58/stepping 9,
no advertised hypervisor, TSC and invariant TSC supported, CR0.CD=0/NW=0,
paging off, MTRRs enabled, PAT supported. DEF_TYPE=0x0000000000000C00 and
PAT=0x0007040600070406. The default MTRR type field is UC. Variable MTRRs and
applicable rules must be considered before concluding the aperture's type;
**effective framebuffer memory type remains unestablished**. No accessible
native serial interface was identified. See [hardware](HARDWARE.md).

## Calibration investigation and correction

The Task 007A implementation had one 30-million-poll budget for the entire
25-tick (~250 ms) calibration window. It could fail on a fast CPU because the
polls finished before the reference interval elapsed. The supplied physical
result did not record a reason, so this remains a plausible explanation for
that run, not a confirmed retrospective diagnosis.

Current calibration makes up to three attempts. Each aligns to the next PIT
edge, then observes at least 25 tick intervals. A 30-million-poll stall allowance
is renewed on every observed PIT advance; a separate 26× allowance caps the
whole window. Alignment is also capped at 30 million polls. Counter arithmetic
has a compile-time bound preventing poll-count wrap. No HLT is used during
calibration, so a stopped PIT cannot trap calibration in an unbounded halt.
Worst-case polling is bounded by 3×(30 million + 780 million) iterations;
this is not a wall-clock deadline or a promise of short failure latency.

Each attempt preserves reason, alignment progress/polls, window PIT progress/
polls, first/last TSC, raw delta and candidate frequency. The existing nominal
1193182-Hz input and divisor 11931 remain the only frequency reference. A valid
candidate requires 25–999 elapsed ticks, nondecreasing TSC, representable
arithmetic, and 1 MHz–100 GHz estimated rate. The median accepted candidate is
used; a >5% spread between accepted candidates rejects the set. A single valid
candidate is allowed and explicitly shown as GOOD=1. No CPU nominal-frequency
substitution or new timer programming is introduced.

| Reason | Rejection / fallback condition |
| --- | --- |
| NO CPUID | No usable CPUID feature leaf 1 |
| NO TSC | CPUID does not advertise TSC; zero calibration attempts |
| EDGE STALLED | No alignment tick observed within its budget; no window TSC sampled |
| WINDOW STALLED | Fewer than 25 ticks before the per-progress stall or whole-window limit; poll counts distinguish budget exhaustion |
| PIT BOUNDS | Window reaches 1000 or more ticks |
| TSC BACKWARDS | Last TSC is below first |
| ARITHMETIC | Candidate frequency is not representable |
| HZ BOUNDS | Candidate rate outside 1 MHz–100 GHz (including a zero delta) |
| UNSTABLE RATE | Accepted candidate rates disagree by more than 5% |
| PAIR BACKWARDS | Empty timestamp-pair benchmark goes backwards after calibration |
| PAIR OVERFLOW | Empty-pair accumulation would overflow |

The post-calibration benchmark can invalidate an otherwise accepted frequency.
Its rejected pair timestamps and raw costs are preserved too. The lower on-screen
panel cycles through all attempted calibration records, including rejected ones;
no-attempt/alignment-failure states explicitly identify unavailable window data.
The initial panel is cached before the first render, so calibration failures
remain visible even if a dead PIT then stalls the unchanged frame pacer; with
no PIT progress, subsequent page refresh/animation is not promised. All records
are logged once at startup. There is no new per-frame/IRQ log.

TSC sampling retains CPUID/RDTSC/save/CPUID plus compiler barriers. PIT fallback
now also brackets counter reads with CPUID when available, ordering CPU stores
consistently even when TSC calibration failed. Without usable CPUID, only compiler
ordering and coarse PIT sampling are available. Neither path observes GPU receipt,
posted chipset completion, scanout, or external bus transaction width. IRQ/SMI/
scheduling effects, nominal PIT frequency and non-invariant clock behavior remain
limits. The original pacing still needs working PIT delivery even if calibration
itself falls back safely.

## Presentation implementations and safety contract

At Task 007C, the original volatile U8 loop was the production default. Task
007D retains it as the control/fallback and adopts compatible scalar U32 in
production. U16, REP32 and boot-time experimental selection require PERF=1. Source pixels, conversion/scaling,
rotation increments, resolution and pacing are unchanged. Every successful
presentation writes exactly width×height×bytes/pixel active bytes, not padding;
no extra presentation is added for diagnostics.

| Selection | Implementation | Eligibility |
| --- | --- | --- |
| u8 | Original volatile uint8_t stores | Every accepted framebuffer configuration |
| u16 | Volatile uint16_t stores | Direct RGB32; source/destination/physical base/pitch aligned to 2 |
| u32 | Volatile uint32_t stores | Direct RGB32; source/destination/physical base/pitch aligned to 4 |
| rep32 | IA-32 CLD; REP MOVSL | Same RGB32 and 4-byte alignment contract |

The backbuffer has explicit 16-byte alignment. Wide scalar accesses use GCC
may_alias types on both source and destination, preserving GNU C's aliasing
contract for the underlying byte buffer. This is intentional GNU C behavior,
not a portable ISO-C typed-pointer assumption; see [GCC type attributes](https://gcc.gnu.org/onlinedocs/gcc/Common-Type-Attributes.html).
Assembly REP uses volatile asm with a memory clobber, forward DF, bounded dword
count and compiler-managed ESI/EDI/ECX clobbers. It uses no SIMD/extended state;
interrupts can preserve/restart its register state under the existing contract.
An operand-size-32 string instruction is not a guarantee of 32-bit bus transfers.

The reusable copy helper checks non-null, disjoint source/destination spans,
positive geometry, row_bytes<=pitch, overflow-safe pitch×rows, pointer limits,
capacities, mode and alignment before any access. It copies whole words/dwords
then byte tails, never row padding. Current RGB32 rows are exactly 4096 bytes,
so runtime has no tails; tests exercise partial tails independently. Sixteen- and
24-bit display formats conservatively fall back to U8, as do incompatible physical
bases/pointers/pitches. The overlay shows requested and active modes and reason.
Invalid or duplicate fbcopy options fall back to U8 rather than silently selecting
an experiment. A failed binding still follows the existing serial panic path.

Arithmetic validation is not proof of physical accessibility/ownership or GPU
access-width support. Wide modes are explicit experiments assuming an ordinary
linear framebuffer aperture accepts naturally aligned word/dword CPU writes.
They must not be used on device register blocks or undocumented width-restricted
apertures. No framebuffer readback or hardware capability autodetection is added.

The [Intel Ivy Bridge PRM index](https://www.intel.com/content/www/us/en/docs/graphics-for-linux/developer-reference/1-0/intel-core-processor-2012.html),
[volume 1b memory/programming environment](https://cdrdv2-public.intel.com/690898/ivb-ihd-os-vol1-part2.pdf),
and [volume 3b PCI registers, GMADR section 1.11](https://cdrdv2-public.intel.com/690914/ivb-ihd-os-vol3-part2.pdf)
were reviewed. They distinguish the CPU-visible graphics memory aperture from
MMIO/GTT register interfaces. GMADR describes a linear access view and a
prefetchable BAR; that does not establish CPU cache type or independently certify
every store width of this particular bootloader mapping. No PCI/GTT/display
configuration was read or written. Aperture identity and width acceptance remain
physical-test assumptions, not inferred from address 0xE0000000 alone.

## Read-only MTRR diagnostics

CPUID.80000008:EAX supplies physical address width when available; otherwise
width is unknown. Existing Intel family-6/MSR/feature/hypervisor gates remain.
MTRRCAP, default type, PAT and up to 16 variable base/mask pairs are retained
in RAM at initialization and shown without further MSR reads. Every startup raw
value is also sent through existing bounded serial diagnostics.

The bottom panel cycles one variable pair per statistics refresh, displaying
raw base/mask, validity, decoded type, framebuffer intersection, and inclusive
range bounds. Pagination advances one record per report rather than by wall time,
so slow frames do not systematically skip entries. Capture a long video to
record all indices. Invalid/disabled/unknown-width ranges must not be interpreted
as active zero-address mappings; inspect KNOWN and V before bounds.

The pure decoder accepts 32–52 physical bits, validates reserved bits, contiguous
power-of-two masks and aligned bases. The analyzer partitions the complete
validated framebuffer span at intersecting range endpoints. Identical overlapping
types are accepted, UC dominates, and WB+WT resolves to WT. Other conflicts are
unknown. It separately reports range-coverage boundaries and changes in resolved
MTRR-derived type; a coverage boundary need not change type. Missing/truncated
ranges, malformed data, unavailable width, unknown types or relevant uncollected
fixed ranges yield UNKNOWN. Disabled MTRRs yield MTRR-derived UC. These rules
follow [Intel SDM volume 3A, MTRR sections](https://www.intel.cn/content/dam/www/public/us/en/documents/manuals/64-ia-32-architectures-software-developer-vol-3a-part-1-manual.pdf).

The full pitch×height span includes padding conservatively. The result is labeled
MTRR-derived, never the effective aperture type: CR0/PAT/paging behavior, mapping
identity, other platform controls and accessibility are not fully resolved.
EFFECTIVE=UNKNOWN remains explicit. No MTRR, PAT, cache-control, PCI or graphics
configuration write is performed.

## Building and selecting one image

```sh
make PERF=1 iso
sha256sum myos-perf.iso
make PERF=1 present-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make PERF=0 iso   # current production: compatible U32, otherwise U8
```

Instrumented ISO uses boot/grub-perf.cfg: an eight-second GRUB menu, default
entry 0 U8 control, entries 1 U16, 2 U32, 3 REP32. They load the same kernel with
only fbcopy=u8/u16/u32/rep32 changed. GRUB's editor can also set that argument;
parsing is bounded to 160 trusted bootloader bytes. This is not a kernel shell.
GRUB input uses its own firmware/drivers; the wireless receiver's kernel support
is not implied. Production boot/grub.cfg remains its original automatic entry.

The ISO manifest records the selected GRUB configuration and digest, so menu
changes rebuild the ISO and unchanged requests remain incremental. PERF staging
and named images remain separate as in Task 007A. No physical media is written.

Host copy tests execute x86 string instructions; the verified host is x86-64
Linux Mint. Non-x86 hosts need x86 execution or a reviewed test adaptation.
Host verification is part of make test/check: equivalent guarded copy output,
source immutability, inaccessible pages/read-only source, alignment/capacity/
overflow/overlap/tail/padding cases, all accepted display depths and fallbacks,
boot-option parsing, MTRR decoding/segmentation/overlap, all calibration failure
classes, PIT wrap and the former too-short total-poll-budget scenario. Existing
sanitizers/assertions and interrupt negative controls remain mandatory.

present-smoke uses the current same ISO four times, selects GRUB entries through
bounded QMP key injection after two seconds, and verifies the logged active mode
before accepting results. Slow emulators that miss the menu fail rather than
produce mislabeled measurements. It waits for calibration/reporting readiness,
samples for another 12 seconds per mode, verifies scene changes between y=240
and 599 (excluding both panels), checks rates/totals/bytes/CPU traces, and retains
comparison.json plus each run's logs and screenshots. The ISO hash is checked
between variants. No new build runs between samples.

## Physical A/B collection protocol

After reviewing this patch, the lead developer can prepare the instrumented image
through a separately authorized human procedure in [HARDWARE.md](HARDWARE.md).
No removable-media write is authorized or performed in Task 007C. Preserve the
known-working production image and USB, source revision/diff, exact new ISO/ELF,
checksums and boot settings. Do not invent or change firmware settings here.

1. Use the same instrumented ISO and machine/display configuration for every
   variant. Select U8, U16, U32 and REP32 in GRUB; photograph requested/active
   mode and fallback reason. A fallback is a U8 run, not a wide-store result.
2. Record startup/calibration outcome and all three attempt pages: reasons,
   progress, polls, raw first/last/delta and candidate rates. Record whether
   timing is TSC or PIT. Never substitute the processor's advertised 3.00 GHz.
3. After warmup, capture at least 60 seconds of readable overlay video for each
   variant, and preferably repeat the previous five-minute stability interval.
   Include every MTRR index, cap/default/PAT, physical width, KNOWN/V/HIT/type,
   range/type boundary and unknown flags. No accessible UART is assumed.
4. Record FPS/current cadence separately from cumulative region statistics,
   presentation time/bandwidth, bytes/frame, clear/render/wait, overlay/report
   costs, PIT/uptime and sample duration. With PIT fallback, use long comparable
   intervals and retain the coarse-source caveat for short regions.
5. If FPS approaches the existing roughly 50-FPS pacing target, compare PRESENT
   time/bandwidth and WAIT rather than interpreting the FPS cap as a store-width
   limit. Pacing is intentionally unchanged. Repeat the U8 control after wide runs; repeat/alternate order if possible.
   Check visible colors/tearing/corruption, stalls and stability as well as speed.
   Keep bytes/frame and resolution constant and account for overlay overhead.
6. Review actual physical differences and cache records before choosing any new
   default or considering cache programming. No physical wide-store result or
   improvement is claimed by the QEMU comparisons below.

## Recorded Task 007C QEMU verification

QEMU 8.2.2, explicit TCG, -cpu max -smp 1 -m 128M, default PC/VGA/firmware,
headless CD-ROM ISO, serial file, QMP stdio, no reboot/shutdown, int/cpu_reset
tracing. GRUB entries 0–3 selected by QMP keys; each run verifies its active mode.
Each variant observes another 12 seconds after calibration/first-report readiness.
No concurrent build suite ran during this sweep. Host scheduling is uncontrolled.

All four used this ISO SHA-256: `4d2484170743d76d30c5713a6f6a5bf7521b9cc9af9fe5ad2e618258dae28810`.

| Mode | Last-window FPS | Window cadence ms | Mean PRESENT ms | Decimal MB/s | Mean OVERLAY ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| U8 | 13.28 | 75.256 | 9.819 | 320.372 | 17.027 |
| U16 | 14.09 | 70.922 | 6.581 | 478.002 | 16.988 |
| U32 | 15.27 | 65.461 | 3.365 | 934.837 | 17.072 |
| REP32 | 15.56 | 64.227 | 2.582 | 1218.330 | 17.113 |

Cadence/FPS are last-window estimates; PRESENT/OVERLAY means are cumulative.
Bytes/frame is exactly 3145728 throughout. Default virtual CPU reports invariant
TSC unavailable; PIT-calibrated TSC frequency is around 3.392 GHz, not actual
core cycles. All modes accepted three calibration candidates and passed region/
rate/byte-count checks plus independent scene changes outside both text panels.
Only the two startup CPU resets appear; no CPU exception/triple fault and cleanup
is confirmed in every run. The expanded overlay has measurable cost, so these
numbers are not a direct comparison with the old smaller Task 007A overlay.
QEMU's results do not establish physical speedup or choose a production default.

The separate IvyBridge,hypervisor=off CPU-model probe retains QEMU's default VGA;
it does not emulate an HD Graphics 2500 aperture. It collected physical width 36,
MTRRCAP=0x508, DEF_TYPE=0xc06, eight variable pairs and PAT=0x0007040600070406.
Range 0 is enabled UC, base 0x80000000, mask 0x0000000f80000800; it covers the
QEMU framebuffer at 0xFD000000 through the MTRR-derived rules. No range/type
boundary crosses that framebuffer. On screen EFFECTIVE=UNKNOWN remains explicit.
These are emulated values, not the physical Dell's variable MTRRs.

An isolated source copy forced IRQ-disabled calibration with a one-poll budget,
then restored STI before the demo. TSC remained advertised; three EDGE STALLED
rejections produced observable PIT fallback and continued animation. The copied
source/outputs were removed, production source was untouched, and screenshots/
serial/results retained. Host mocks cover the other rejection branches, including
the former too-short global budget. No fault configuration remains enabled.

Both PERF=1 and PERF=0 make check passed, including existing observability,
interrupt, framebuffer and new ASan/UBSan tests. Presentation tests passed 468
guarded row/tail equivalence cases and real display integration across accepted
formats/fallbacks. The presentation test compiles with -O2 -fstrict-aliasing.
The mandatory 70-function IRQ checker and FNOP/compiler negative controls pass.
make test-build passed, including menu-only ISO regeneration without kernel
recompilation, stable no-op outputs, staging and PERF switching/ISO preservation.
The active final kernel/ISO is production PERF=0; the experimental image remains.
