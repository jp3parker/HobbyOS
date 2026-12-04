# Kernel diagnostics

Diagnostics use polling COM1 independently of VGA, the framebuffer, the PIT,
interrupt delivery, and allocation. A failed serial transport must not prevent
the normal kernel from booting. There is no serial input or interactive shell.

## Hardware and transport API

`kernel/serial.h` exposes:

```c
bool serial_initialize(void);
bool serial_putc(char c);
bool serial_write(const char* text);
```

The implementation lives in `arch/i386/serial.c` and reuses `io.h`. It assumes
a conventional 16550-compatible, byte-wide port-mapped UART at COM1 `0x3f8`,
with a 1.8432 MHz reference clock. Divisor 1 selects 115200 baud; line control
selects eight data bits, no parity, and one stop bit. UART interrupts and
hardware flow control are not used. FIFOs are enabled/cleared and DTR/RTS
are asserted. Initialization owns and reconfigures this UART; it is not a
shared firmware console.

Initialization first clears inherited DLAB, disables UART interrupts, programs
the divisor/line/FIFO state, checks two scratch-register patterns, and performs
an internal byte loopback. Loopback does not require a cable or host output
destination. Normal output polls transmitter-holding-register-empty; startup
also polls receiver-data-ready. Each wait permits at most 100000 port reads.
An all-ones line status is rejected immediately. Timeout disables subsequent
transmission attempts until reinitialization. No timing calibration or PIT is
required: this is an iteration bound, not a guaranteed elapsed-time bound.

Every interface returns false on failure. `serial_write` emits at most 1024
source characters and returns false if that limit is reached. LF expands to
CRLF; other bytes are sent unchanged. No driver failure calls the logger.
Scratch/loopback checks detect common absent or unresponsive devices, but
cannot prove external wiring, clock accuracy, or receipt by another machine.
See the [TI PC16550D register specification](https://media.digikey.com/pdf/Data%20Sheets/Texas%20Instruments%20PDFs/PC16550D.pdf).

## Logging and formatting

`kernel/log.h` exposes:

```c
enum log_level { LOG_DEBUG, LOG_INFO, LOG_WARN, LOG_ERROR, LOG_PANIC };
bool klog(enum log_level level, const char* format, ...);
bool klog_vwrite(enum log_level level, const char* format, va_list args);
```

All levels are enabled. Each call emits `[LEVEL] `, at most 512 formatted
body characters, and a newline. False indicates reentry, output failure, or
truncation. There is no heap, frame-sized buffer, floating point, timestamp,
timer/frame logging, or log-level filtering. Arguments and strings must refer
to readable kernel memory; `%s` maps a null pointer to `(null)`.

Supported conversions are `%d`, `%i`, `%u`, `%x`, `%X`, `%p`, `%c`, `%s`, and
`%%`. Integers use `int`/`unsigned int`; pointers must be passed as `void*`.
Pointers are printed with `0x` and the full pointer width. Numeric decimal/hex
conversions support zero or space padding, with width capped at 32 and at most
three width digits parsed. No length modifiers, precision, floating point,
or general printf flags are supported. Unknown syntax prints the remaining
format literally without consuming further arguments.

The sink-based `format_vwrite` helper in libk implements the shared formatting
logic. `printf` selects compatibility mode, retaining its existing `%c`, `%s`,
`%u`, `%%`, VGA sink, and unsupported-format literal-suffix behavior. Diagnostic
mode enables the additional conversions. Formatting failures return -1; the
caller retains ownership of `va_start`/`va_end`. Output-count overflow is
prevented by the shared character budget.

Logging temporarily saves/disables maskable interrupts and restores the
previous IF state, serializing normal output on the current single CPU. A
reentry guard drops recursive messages without waiting for a lock. These are
not SMP locks; direct serial calls are not serialized with logging.

## Panic and exceptions

`kernel/panic.h` declares the non-returning interface:

```c
void kernel_panic(const char* format, ...);
```

It disables maskable interrupts, attempts a PANIC log, and enters a repeating
`cli; hlt` loop. A failed/reentrant log gets one bounded literal serial fallback;
a recursive panic halts immediately. The UART continues shifting queued output
while the CPU is halted. There is no dependency on an interrupt-driven drain.
No diagnostic can be guaranteed if the UART or readable memory/stack is lost.

The fatal exception C entry clears DF and uses GCC's
[`force_align_arg_pointer`](https://gcc.gnu.org/onlinedocs/gcc/x86-Function-Attributes.html)
to realign this boundary before calling other C functions. Assembly stubs and
their saved-frame layout remain unchanged. Actual exceptions with supported
frames report vector, error code (zero for no-error-code exceptions), EIP, and
EFLAGS. The code never reads the privilege-transition-only user ESP/SS fields.

Vectors 17 (#AC), 21 (#CP), and 29 (#VC on applicable CPUs) have known or
conditional error-code mismatches in the old stubs. For those vectors only the
fixed vector slot is reported, with an unsupported-layout warning; error code,
EIP, and flags are withheld. Arbitrary software `int n` calls are not valid
substitutes for architectural error-code exceptions.

General ISR/IRQ alignment, complete selector preservation, extended processor
state preservation, dedicated emergency stacks, and robust double-fault/NMI
handling remain Task 004 work. The panic/formatter/serial implementations use
integer operations only. A broken stack, nested CPU fault, or NMI can still
defeat fatal reporting. There is no exception recovery or reboot policy here.

## Boot order and QEMU capture

At the first practical C entry, `kernel_main` initializes COM1, then logs entry
arguments and validates Multiboot magic/non-null information. Invalid handoff
panics before dereferencing it. Architecture initialization logs completed GDT,
IDT/PIC, and PIT programming. Framebuffer discovery logs the full 64-bit address
as two hexadecimal words; binding success is logged only if binding returns
true. Interrupt enablement and torus entry follow. PIT programming does not
claim that a tick has already been received. Later animation remains silent.

```sh
./clean.sh
QEMU_DISPLAY=gtk ./qemu.sh -serial file:/tmp/hobbyos-serial.log
```

For a host terminal, use `-serial stdio -monitor none`. For automation, use
`QEMU_DISPLAY=none`, `-serial file:...`, and `-qmp stdio`. Select the GRUB entry
through the monitor when necessary. `-serial null` tests a UART whose output
is discarded; `-serial none` removes the UART entirely.

Run host formatter and mocked-register tests from the repository root:

```sh
sh tests/check-observability.sh
```

These use a host C compiler with AddressSanitizer and UndefinedBehaviorSanitizer.
LeakSanitizer is disabled because some sandbox/ptrace hosts cannot support it.
They exercise formatting compatibility, integer boundaries, sink limits,
recursive logging, IF restoration, UART configuration, missing hardware, and
bounded stuck transmit/receive behavior. They perform no real port I/O.

Task 003 fatal-path verification temporarily inserted a direct panic or `ud2`
immediately before the torus call, built and booted each image, and restored
`kernel.c` in a finally block. A final clean build and normal boot verified
restoration. No intentional fault switch or enabled test path ships in normal
kernel source.
