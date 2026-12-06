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

## Candidates for architecture review

No subsequent implementation task is authorized by this roadmap. Likely next
milestones are:

1. Define physical-memory ownership using the Multiboot memory map, including
   reserved kernel, bootloader, module, and framebuffer ranges.
2. Specify an allocator and paging design before implementing either.
3. Validate the documented framebuffer/firmware contract on a specifically
   identified physical machine after separate boot authorization.
4. Expand reproducible exception/probe tests and emergency-fault handling.
5. Establish a specific physical test machine and firmware/input/graphics
   compatibility plan before any hardware boot attempt.

Scheduling, userspace, filesystems, APIC/ACPI, USB, and broader drivers require
separate architecture specifications. A working QEMU demo does not establish
readiness for those milestones or physical hardware installation.
