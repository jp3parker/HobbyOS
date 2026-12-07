# Roadmap

## Established baseline

| Task | Result |
| --- | --- |
| 001 — Repository audit | Documented architecture, defects, build requirements, and hardware limitations |
| 002 — Development baseline | Restored Multiboot handoff, boot ABI/x87 setup, Linux QEMU operation, and torus rendering |
| 003 — Observability | Added bounded COM1 diagnostics, kernel logging, panic, and fatal exception reporting |
| 004 — Interrupt infrastructure | Normalized frames, preserved register/selector/DF state, hardened PIC handling, and enforced integer-only handlers |
| 005 — Build/development infrastructure | Implemented incremental dependency graph, developer commands, tool checks, tracked smoke harness, and project documentation; verified and accepted |
| 006 — Framebuffer hardening | Strict address/span/format/dimension validation, corrected GRUB color-union layout, bounded rendering and safe failure; host/QEMU verification, review pending |
| 007 — First physical hardware boot | Completed initial boot objective December 6, 2026: developer-reported USB hybrid-ISO boot and sustained torus animation on Dell Inspiron 660; no physical serial capture; slower-than-QEMU performance investigated through Tasks 007A/007C/007D |
| 007A — Performance instrumentation | Selectable serialized TSC/PIT timing, static region profiler, read-only diagnostics and bitmap overlay; host/sanitizer, configuration-switching and QEMU verification complete; physical PIT-fallback measurements supplied in Task 007C; TSC failure investigated there; no new presentation default chosen |
| 007C — Framebuffer performance investigation | Physical baseline documented; progress-bounded calibration diagnostics, boot-selected U8/U16/U32/REP32 experiments and read-only MTRR pages implemented; host/sanitizer, dependency/menu and same-ISO QEMU verification passed; physical A/B supplied; scalar U32 adoption and completion recorded in Task 007D |
| 007D — Final framebuffer policy | Aligned RGB32 U32 adopted with U8 fallback; physical A/B and TSC/MTRR findings documented; production/instrumented checks, dependency switching, guarded equivalence, four-mode QEMU smoke and interrupt negative controls passed; initial hardware performance investigation complete; final production hardware validation remains manual |
| 008A — Framebuffer terminal | Static cells, shared ASCII font, bounded partial presentation, boot-selected output-only demo; clean production/PERF checks, guarded sanitizer tests, terminal/four-mode torus QEMU smoke and configuration-switching verified; no keyboard or shell |
| 008B — Keyboard input | Bounded PS/2/native-set-1 initialization, decoder, static queue and boot-selected foreground echo; host sanitizer, controller/queue, production/PERF IRQ/echo/idle, isolated real-overflow, absent-controller and build-switching checks passed; no shell or USB |

## Candidates for architecture review

No subsequent implementation task is authorized by this roadmap. Likely next
milestones are:

1. Specify Task 008C bounded line editing and shell command dispatch on the
   foreground keyboard/terminal APIs; define overflow recovery and a small command
   set first. Physical USB-receiver compatibility remains unverified.
   Write-combining and memory-type changes remain deferred, separate work.
2. Define physical-memory ownership using the Multiboot memory map, including
   reserved kernel, bootloader, module, and framebuffer ranges.
3. Specify an allocator and paging design before implementing either.
4. Expand reproducible exception/probe tests and emergency-fault handling.
5. Extend the reference #001 record with the exact image, confirmed firmware
   settings, diagnostic transport, and measured framebuffer/timing data before
   expanding physical compatibility claims. Further boots require authorization.

Scheduling, userspace, filesystems, APIC/ACPI, USB, and broader drivers require
separate architecture specifications. The successful QEMU baseline and initial
Dell boot do not establish readiness for those milestones or internal-disk
installation. Task 007 completes its initial
boot objective; the initial performance investigation concludes in Task 007D.
Final production hardware validation and broader compatibility remain open.
