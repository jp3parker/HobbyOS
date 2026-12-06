# HobbyOS engineering instructions

- Make small, focused changes within the requested task. Preserve the working
  QEMU torus and independent serial diagnostics. Do not add kernel services or
  architectural frameworks without an explicit specification.
- Read the relevant contracts in docs/boot-contract.md, docs/interrupts.md,
  docs/observability.md, and docs/TESTING.md before changing their implementation.
  Document design decisions, dependencies, and remaining limitations.
- IA-32 ring 0, Multiboot 1, flat segments, and the legacy PIC/PIT are the current
  target. Do not claim physical hardware, userspace, paging, APIC, or UEFI support
  without implementation and actual verification.
- Preserve exact assembly/C frame layouts, error-code rules, independent
  selectors, interrupted EFLAGS, and 16-byte pre-call stack alignment. Use static
  assertions and actual execution evidence. Software INT is not a substitute for
  an error-code CPU exception.
- Interrupt-reachable code is integer-only. Keep -mgeneral-regs-only and the
  mandatory linked-code checker. Never bypass a checker failure or weaken test
  assertions, sanitizer checks, or negative controls to make a build pass.
- Prefer incremental make. Correct dependency tracking instead of relying on
  unconditional clean builds. Use make test and make smoke as appropriate; use
  make test-build for dependency changes. make check combines routine tests.
  A clean build is also appropriate for explicit clean-build verification.
- Keep temporary fault builds in isolated copies, or restore temporary hooks in
  a finally block and verify the production image afterward. Never leave fault
  injection enabled in the normal build.
- Preserve useful failure diagnostics. Generated artifacts belong in ignored
  output locations. Do not make assertions about graphics or hardware based only
  on a successful compile or a demo-entry log.
- No unsolicited commits or pushes. Leave a reviewable diff, actual test results,
  limitations, and a suggested commit message.
- Never write raw block devices, install bootloaders on physical hardware, alter
  firmware, install packages, or replace the host toolchain without explicit user
  authorization. Ordinary repository/generated-file writes are part of authorized
  implementation and testing work.
