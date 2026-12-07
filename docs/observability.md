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
`%u`, `%%`, graphics sink, and unsupported-format literal-suffix behavior. The current
graphics sink has no text renderer and drops compatibility text output; serial
logging remains independent. Diagnostic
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

Task 004 moves DF clearing and stack alignment into the common assembly
entries and preserves all data selectors independently. The shared normalized
frame reports vector/name, error, EIP, CS, EFLAGS, GPRs, and derived ring-0 ESP;
#PF additionally snapshots CR2. Error-code handling for #AC/#CP/#VC is corrected,
so their old malformed-frame warnings are removed. Feature support is not
implied. Arbitrary software `int n` calls are still not valid substitutes for
architectural error-code exceptions. See [interrupts](interrupts.md) for exact
offsets, processor assumptions, compiler enforcement, and validation.

The interrupt call graph uses integer registers only; x87/SIMD state is not
saved because handlers may not touch it. Emergency stacks, privilege transitions,
and robust double-fault/NMI handling remain future work. A broken stack, nested
CPU fault, or NMI can still defeat reporting. There is no exception recovery
or reboot policy here.

## Boot order and QEMU capture

At the first practical C entry, `kernel_main` initializes COM1, then logs entry
arguments and validates Multiboot magic/non-null information. Invalid handoff
panics before dereferencing it. Architecture initialization logs completed GDT,
IDT/PIC, and PIT programming. Framebuffer discovery logs the full 64-bit address
as two hexadecimal words, dimensions, pitch, depth, type, and direct-RGB field
positions/widths. A specific rejection reason is logged on failure; binding
success is logged only for DISPLAY_OK. Absent/rejected graphics cause a serial
panic before STI, without assuming visible VGA text. Interrupt enablement and
torus entry follow only a successful binding. See [framebuffer](framebuffer.md).
PIT programming does not
claim that a tick has already been received. Production animation remains silent.
The explicitly selected PERF=1 experiment adds startup capability/calibration
logs and aggregate region summaries about once per second, with REPORT cost
measured separately. No per-frame/IRQ log is added; see [performance](performance.md).

```sh
make run QEMU_DISPLAY=gtk QEMU_ARGS='-serial file:/tmp/hobbyos-serial.log'
```

For a host terminal, use `-serial stdio -monitor none`. For automation, use
`QEMU_DISPLAY=none`, `-serial file:...`, and `-qmp stdio`. GRUB selects the default entry automatically. `-serial null` tests a UART whose output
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

The Task 005 workflow runs these tests with `make test` and verifies normal
serial/graphical execution with `make smoke`; see [testing](TESTING.md).


Task 008A's framebuffer terminal is an explicit foreground output API, separate
from serial/logging/panic. It does not receive interrupt-handler diagnostics or
replace early-failure output. The shared font is production code; optional terminal
benchmarks are PERF=1-only. See [terminal](terminal.md).

Task 008B logs keyboard setup status, scan set, translation and IRQ1 masking from
foreground boot code. IRQ1 has no logging/rendering sink. The keyboard demo
updates foreground diagnostics using the existing terminal; serial/panic do not
depend on input readiness. See [keyboard](keyboard.md).
