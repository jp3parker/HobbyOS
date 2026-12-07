# IA-32 interrupt and exception contract

HobbyOS uses one CPU, flat ring-0 code/data segments, a 32-bit IDT, and the
legacy 8259 PIC/PIT path. Interrupt handlers run on the interrupted kernel
stack. There is no TSS, userspace, scheduler, paging, APIC, or ACPI support.
All installed gates are present DPL-0 32-bit interrupt gates (`0x8e`), targeting
code selector `0x08`; C executes with DS/ES/FS/GS `0x10`. IDT gates 0–31 cover
exceptions and 32–47 cover PIC IRQs. Other gates remain not present.

## Normalized frame

`kernel/arch/i386/interrupt_frame.h` is included by both assembly and C.
Every slot is four bytes; the ring-0 frame is exactly **68 bytes**, naturally
aligned to four bytes. Every C offset and the total size have compile-time
assertions. The following offsets are relative to the pointer passed to C:

| Offset | Field | Meaning |
| ---: | --- | --- |
| 0 | gs | Zero-extended interrupted GS selector |
| 4 | fs | Zero-extended interrupted FS selector |
| 8 | es | Zero-extended interrupted ES selector |
| 12 | ds | Zero-extended interrupted DS selector |
| 16 | edi | Interrupted EDI |
| 20 | esi | Interrupted ESI |
| 24 | ebp | Interrupted EBP |
| 28 | pushal_esp | ESP before PUSHAL, pointing at the normalized vector slot |
| 32 | ebx | Interrupted EBX |
| 36 | edx | Interrupted EDX |
| 40 | ecx | Interrupted ECX |
| 44 | eax | Interrupted EAX |
| 48 | vector | Exception vector or IRQ vector (32 + IRQ number) |
| 52 | error | CPU error code, or synthetic zero for no-error-code entries |
| 56 | eip | CPU-saved interrupted instruction pointer |
| 60 | cs | CPU-saved CS slot; selector is its low 16 bits |
| 64 | eflags | CPU-saved interrupted flags, including original IF/DF |

For same-privilege entry, the CPU pushes EFLAGS, CS, EIP, and (where applicable)
an error code. The stub pushes a zero only for no-error-code entries, then the
vector. PUSHAL saves the GPRs; separate zero-extended selector pushes complete
the frame. The interrupted ESP is **pushal_esp + 20**, equivalently frame base
+ 68. PUSHAL's ESP slot is not the original interrupted ESP, and POPAL does
not restore ESP from that slot.

Current C interfaces are:

```c
void isr_handler(const struct interrupt_frame* frame);
void irq_handler(const struct interrupt_frame* frame);
uint32_t interrupt_frame_esp(const struct interrupt_frame* frame);
```

The saved frame is read-only to these handlers. Exceptions are fatal; IRQs may
return. No exception recovery or saved-register editing API is provided.

### Error codes and software INT

CPU-generated exceptions 8, 10, 11, 12, 13, 14, **17**, 21, 29, and 30 use
error-code stubs. Others in 0–31 use no-error-code stubs. #AC (17) supplies an
error code even though it is normally zero. #CP (21) requires CET support and
enablement; #VC (29) is relevant to applicable AMD encrypted virtualization
environments. Their stack conventions are represented, but HobbyOS neither
enables CET nor supports SEV/SEV-ES, GHCB, or those execution environments.
Other feature-dependent vectors remain fatal diagnostics, not feature support.

**Software `INT n` does not push an exception error code.** Executing `INT 13`
does not reproduce #GP and would violate this stub contract. Do not invoke
error-code exception vectors through software INT. DPL-0 gates prevent future
less-privileged callers from doing so but cannot prevent ring-0 misuse.
The returning-interrupt test uses `INT 0x20`, a no-error-code IRQ-vector stub,
with IF clear; it is a stub/IRET test, not proof of hardware PIC delivery.
Normal PIT delivery and its EOI are verified separately.

The error-code conventions follow the [Intel system programming manual](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf).

### C calls and return

Interrupt gates clear live IF before the stub runs. Assembly preserves each
selector independently, loads the kernel data selector, and clears live DF
before any compiled C executes. CPU-saved EFLAGS is never changed.

EBX holds the exact normalized frame pointer after interrupted EBX has been
saved. The stub aligns ESP downward to 16, reserves twelve bytes, pushes the
frame pointer, and calls C. Thus pre-call ESP mod 16 is 0 and C-entry ESP mod
16 is 12. EBX is callee-preserved by the C ABI. On return, `mov %ebx,%esp`
discards argument/padding space without assuming interrupted alignment.

The stub pops GS, FS, ES, and DS separately, then POPAL restores GPRs. It
discards the vector/error pair and executes IRET on the original CPU frame.
Original EIP, CS, ESP, and EFLAGS—including IF/DF—are restored. Restoration
does not dereference interrupted data selectors; stack operations use SS.

Future privilege transitions add CPU-saved old ESP at offset 68 and old SS at
72, extending the frame to 76 bytes. They also require a TSS/kernel stack and
user GDT descriptors. The current ESP helper is ring-0-only: a future handler
must inspect saved CS.RPL and read the privilege-transition tail instead.

## Floating-point and SIMD policy

Interrupt/exception code and all its helpers must use **integer registers
only**. Handlers do not save/restore x87 state, and must not use x87, MMX,
SSE/AVX, or extended-state management instructions. No handler may call the
renderer, trigonometry, or an unreviewed callback using such state.

Kernel objects other than renderer/torus/donut, and libk objects other than
trigonometry, compile with `-mgeneral-regs-only`. No public interrupt-reachable
interface accepts or returns floating-point values. Compiler restrictions alone
are insufficient: they may lower floating-point expressions into helper calls,
and inline assembly can bypass register allocation restrictions.

Every kernel link also runs `tests/check-interrupt-code.py` over the linked
image. It scans exception/IRQ stubs, C roots, direct callees and cross-function
branches, rejecting FP/vector instructions and unreviewed indirect transfers.
The shared formatter's reviewed indirect callback is fixed to `log.c:emit` on
this graph and is explicitly scanned; formatter-local dispatch tables are
allowed. Changing callbacks or adding indirect dispatch requires reviewing and
updating this finite call-graph contract. This is not general C pointer analysis.

The renderer may continue using x87: an asynchronous handler leaves its live
register stack, control word, and status untouched. Boot's FNINIT remains
intentional and outside the interrupt call graph. With multitasking, tasks will
need defined x87/extended-state ownership and context save/restore, appropriate
CPUID/control-register policy, and a revised rule before handlers can use FP.

## PIC/PIT contract

The hardware contract is a PC-compatible master/slave 8259 pair at command/data
ports `0x20/0x21` and `0xa0/0xa1`, with slave on master IRQ2, and a conventional
PIT at `0x40/0x43` driving IRQ0. PIT channel 0 remains mode 3, divisor 11931,
approximately 100 Hz. Task 008B initializes a PS/2-compatible first-port keyboard before enabling IRQ1;
no USB initialization is added.

PIC initialization masks both controllers first, programs ICW1–4 for cascaded
8086 mode without auto-EOI, then writes deterministic masks:

- Master initially `0xfe`: IRQ0 enabled; IRQ1 stays masked through keyboard setup.
  Successful keyboard initialization changes only IRQ1, yielding `0xfc`; failure
  retains `0xfe`. IRQ2–7 remain masked.
- Slave `0xff`: all slave IRQs masked. Master cascade stays masked because
  no slave device handler is implemented.

Every initialization write is followed by a legacy port-`0x80` I/O delay. This
assumes a conventional PC POST/delay port. Firmware masks are never inherited.
IDT initialization explicitly clears IF; boot already holds IF clear. No code
enables maskable interrupts until GDT/IDT/PIC/PIT, bounded keyboard setup and graphics initialization
complete in `kernel_main`.

`pic_irq_is_real(irq)` classifies before device dispatch. IRQ7 reads master ISR
through OCW3 `0x0b`; if bit 7 is clear it returns false **without EOI**. IRQ15
reads slave ISR; if bit 7 is clear it sends **master-only EOI** for the cascade,
then returns false. Real master IRQs get one master EOI after dispatch. Real
slave IRQs get slave EOI first, then master EOI. Invalid IRQ indices are ignored.
The caller must not send another EOI after false from `pic_irq_is_real`.

This follows the fully nested, non-auto-EOI rules of the [8259A datasheet](https://www.scs.stanford.edu/23wi-cs212/pintos/specs/8259A.pdf).
There is no APIC/ACPI routing or interrupt-controller mode negotiation. Supporting
a slave device requires implementing its handler and deliberately enabling both
its line and master IRQ2.

## Fatal diagnostics and limitations

The corrected frame feeds allocation-free serial PANIC lines containing vector,
name, error, EIP, CS, EFLAGS, GPRs, derived ring-0 ESP, and selectors. #PF reads
CR2 before logging, so a later diagnostic operation does not overwrite the
recorded fault address. All exceptions then enter the bounded Task 003 panic
halt path. Previous malformed-frame warnings for #AC/#CP/#VC are removed because
their error-code slots are now correctly normalized; feature enablement is
still unsupported. Paging is off, so CR2 reporting is implemented but no page
fault test enables paging in this task.

There is one shared kernel stack and no dedicated double-fault/emergency stack.
A double fault caused by bad SS/ESP, a damaged frame, recursive fault, NMI during
logging, machine-check conditions, or unsupported processor features can still
defeat diagnostics or cause a triple fault. Exception output depends on readable
memory and the bounded serial transport. There is no recovery guarantee.

## Verification

```sh
make
make test
make smoke
```

Building now also requires Python 3 for the linked-code check. Host tests use
ASan/UBSan and mocked port I/O to verify initialization sequencing/delays,
deterministic masks, real/spurious IRQ7/IRQ15, and EOI order. Negative controls
verify that the compiler rejects an x87 register constraint and the linked-code
checker rejects FNOP injected into a disposable image copy.

`tests/interrupt-probe.S` and `.c` are test-only, absent from normal link lists.
Temporary QEMU verification linked these objects and called their probe before
the torus. Two modes compare all GPRs/ESP/EFLAGS and independent code/data/null
selector combinations before and after returning INT 0x20, with DF=1 and IF=0.
The wrapper restores the C caller's full state. GDB also verifies live DF=0,
C-entry alignment, frame contents, pre/post-IRET state, and actual PIT ISR/EOI.

Temporary fault builds use UD2 and a DS load of invalid selector `0x18` (past
the three-entry GDT), producing genuine #UD and error-code #GP respectively.
They never use software INT to simulate an error-code exception. Source and
link lists are restored in a finally block, followed by a final clean production
build/boot. The probes and fault injections are not enabled in production.

Task 008B preserves this frame/EOI contract and adds integer-only keyboard
decode/queue/filter callees, covered by the mandatory checker and unchanged
negative controls. See [keyboard synchronization and IRQ bounds](keyboard.md).
