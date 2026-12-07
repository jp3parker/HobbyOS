# Boot-time assembly/C contract

HobbyOS targets i686 protected mode with an x87 FPU. The Multiboot 1
bootloader must enter at ring 0 with flat 32-bit segments, paging disabled,
and A20 enabled. The kernel relies on that initial segment environment until
`kernel_arch_initialize` installs its GDT. Optional PERF=1 CPUID/TSC/cache
diagnostics occur later in foreground C after interrupt enablement; they do not
change this entry contract. SSE and alternate entry protocols remain outside it.

## Handoff and initial processor state

Multiboot supplies EAX = `0x2BADB002` and EBX = the physical address of its
information structure. `_start` saves these in ESI and EDI before changing EAX
or calling `_init`. Under the i386 C calling convention, ESI/EDI are
callee-preserved; EAX/ECX/EDX are caller-clobbered. Runtime initialization and
any constructors must obey that convention. `_init` remains enabled.

Before any runtime/compiled code executes, `_start`:

- Disables maskable interrupts and clears DF for forward string operations.
- Establishes the 16-byte-aligned, 16 KiB bootstrap stack and clears EBP.
- Clears CR0.EM (bit 2) and CR0.TS (bit 3), allowing x87 instructions.
- Sets CR0.MP (bit 1), retaining the normal WAIT/FWAIT interaction with TS,
  and CR0.NE (bit 5), selecting native x87 exception delivery through #MF.
- Preserves every other CR0 bit and executes `fninit` without a preceding
  waiting instruction. This discards inherited pending x87 state and sets
  control word `0x037f`: masked exceptions, round-to-nearest, extended
  precision, with an empty x87 stack and cleared status.

No CR4/SSE setup is added. The existing cross-compiler must continue emitting
x87 floating-point code without SSE, as the current i686-elf default does.
There is no FPU emulation or runtime check for a missing FPU. Interrupts stay
disabled until `kernel_main` enables them after architecture initialization.

## Stack alignment

ESP must be divisible by 16 immediately **before** each C/runtime `call`;
the pushed four-byte return address makes callee-entry ESP congruent to 12.
The stack grows downward.

| Location | ESP relative to stack_top | ESP mod 16 |
| --- | ---: | ---: |
| Before `call _init` | 0 | 0 |
| `_init` entry | -4 | 12 |
| After saving EBP and reserving eight bytes | -16 | 0 |
| Before each injected CRT call in `_init` | -16 | 0 |
| After `_init` returns | 0 | 0 |
| After eight padding bytes and two argument pushes | -16 | 0 |
| `kernel_main` entry | -20 | 12 |

`kernel_main` receives cdecl stack arguments: magic at `[ESP+4]` and the
information pointer at `[ESP+8]`. If it returns, `_start` removes all sixteen
argument/padding bytes and disables interrupts before its final halt loop.

`crti.S` reserves eight bytes after saving EBP; `crtn.S` releases them before
restoring EBP. `_fini` uses the same balanced wrapper, although the current
kernel never invokes it. CRT objects must balance their own stack use.
Inspect the final linked `.init`/`.fini` code when changing toolchains:

```sh
i686-elf-objdump -d --section=.init --section=.fini kernel/myos.kernel
```

The alignment policy follows GCC's default
[16-byte preferred stack boundary](https://gcc.gnu.org/onlinedocs/gcc/x86-Options.html).
The CR0/x87 policy follows Intel's initialization requirements in the
[system programming manual](https://www.intel.cn/content/dam/www/public/us/en/documents/manuals/64-ia-32-architectures-software-developer-vol-3a-part-1-manual.pdf).

## Build and run

From the repository root, with i686-elf tools, GRUB, xorriso, and QEMU on PATH:

```sh
make
make run
```

Make builds the current ISO once before launching; unchanged outputs are reused.
The shell entry points delegate to this workflow. Linux uses QEMU's
default display backend; macOS retains `cocoa,zoom-to-fit=on`. Set
`QEMU_DISPLAY=gtk`, `sdl`, or `none` to select an explicit backend. Additional
launcher arguments pass through to QEMU, for example:

```sh
QEMU_DISPLAY=none ./qemu.sh -qmp stdio -serial none -no-reboot -no-shutdown
```

GRUB now automatically boots the default entry without menu interaction.
Use `make smoke` for bounded headless verification; see [testing](TESTING.md).

## Interrupt contract

Task 004 extends the same call-site alignment rule to both ISR and IRQ stubs,
preserves DS/ES/FS/GS independently, and normalizes error-code frames. The
interrupt call graph is integer-only, enforced by compiler flags and a linked
disassembly check; it leaves the renderer's x87 state untouched. See the exact
[interrupt architecture contract](interrupts.md) and [kernel diagnostics](observability.md).
Multitasking, privilege transitions, and emergency fault stacks remain future work.


Task 008A keeps the torus default and adds `workload=terminal` in a second GRUB
entry (fifth in PERF=1). Production waits five seconds for selection, PERF eight.
The bounded foreground option parser and output-only terminal run after existing
initialization/STI; assembly, Multiboot registers, CPU/x87 setup and IRQ contracts
are unchanged. See [terminal](terminal.md).

Task 008B adds `workload=keyboard` (production entry 3, PERF entry 6). PIC starts
with IRQ0 only; keyboard setup logs READY or a bounded failure before STI and
unmasks IRQ1 only on success. Failed keyboard setup does not block framebuffer
workloads. Boot ABI/x87 initialization is unchanged; see [keyboard](keyboard.md).
