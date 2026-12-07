# Keyboard input contract (Task 008B)

## Audit of the previous implementation

Before this task, `arch/i386/keyboard.c` read 0x60 on every IRQ1 without checking
0x64. It assumed translated set-1 bytes, inherited controller/keyboard mode, and
had no initialization, response filtering or absence handling. Its two Shift
flags and Caps Lock map translated a small subset; Caps toggled on every make,
including repeat. E0 suppressed just the following byte; Pause/Print Screen,
Control/Alt, physical identity and releases were not exposed. It called gfx_putc
inside the IRQ (the current graphics text sink drops that output). There was no
queue or foreground consumer.

PIC initialization deterministically unmasked IRQ0/IRQ1 (0xfc), but there was no
keyboard initialization to establish readiness. IF stayed clear through existing
boot setup and became enabled afterward; the defect was the absent device
contract, rather than a proven interrupt racing a nonexistent initializer.
The shared IRQ dispatcher already supplied one master EOI after IRQ1, and the
normalized frame/integer-only contract was correct. Existing inb/outb helpers
provided architecture-local port access and were reused without replacement.

## Supported controller and initialization

Initial verified target: QEMU's BIOS PC, emulated i8042-compatible first port,
PS/2 keyboard, IRQ1 through the legacy PIC. This is not native USB support.
Controller ports are 0x64 command/status and 0x60 data. Input-buffer-full bit 1
must clear before writes; output-buffer-full bit 0 must be set before data reads.
Auxiliary bit 5 marks data not belonging to this keyboard; parity/timeout bits
7/6 invalidate bytes. 0xff status is treated as absent/unusable.

Initialization saves IF and masks IRQ1. PIC remap initially enables only IRQ0
(master 0xfe, slave 0xff). With IF clear, the driver:

1. Disables only the first controller port (AD), drains at most 64 stale bytes,
   and reads the controller command byte (20).
2. Writes command byte (60), explicitly clearing translation bit 6 and first-port
   IRQ bit 0, preserving auxiliary IRQ/clock and unrelated bits; enables the
   first port (AE).
3. Sends keyboard F5 to disable scanning, then F0/01 to select native set 1,
   then F0/00 to query it. Every command/payload needs ACK (FA); FE retries the
   same byte at most three attempts. The query must return untransformed 01.
4. Verifies translation disabled, first clock enabled, first IRQ still disabled,
   and unrelated command-byte bits preserved while scanning is disabled.
5. Sends F4/ACK to enable scanning, writes first IRQ enable, marks readiness,
   then unmasks PIC IRQ1. The final command byte records the verified settings
   plus the explicitly written IRQ bit; actual IRQ delivery is verified in QEMU.
   Restores the caller's original IF.

No controller reset/self-test, keyboard reset, auxiliary disable/reconfiguration,
mouse command, A20 operation, USB ownership change or LED/typematic programming
is performed. Auxiliary bytes encountered in the shared output register are
consumed/discarded and counted; there is no mouse consumer. First-port inhibition
and stale startup-input discard are deliberate and limited to initialization.
Release keys while booting. Controller replies have no hardware packet tag;
scanning is disabled for query/config verification to avoid mixing those with
ordinary input. Initial F5 may race old scan bytes, which are discarded, never
accepted as ACK. Unexpected failure replies FC/FD fail setup.

Each status/read/write wait has at most 50,000 status polls; stale draining and
unexpected ACK-stream filtering also have explicit bounds. These are iteration
bounds, not a guaranteed wall-time deadline on arbitrary firmware. No PIT,
allocation or interrupt delivery is required for setup. Errors report ABSENT,
TIMEOUT, DRAIN LIMIT, BAD RESPONSE, RESEND LIMIT, SCANSET MISMATCH or CONFIG
MISMATCH; IRQ1 stays masked, with bounded best-effort first-port inhibition.
Other workloads still boot. There is no runtime hotplug/retry/command queue.

The native-set choice deliberately rejects devices/emulators that cannot select
and report set 1; translation is not silently guessed. See the
[IBM keyboard command reference](https://www.ardent-tool.com/docs/pdf/ps2_50-60_techref_ch6_keyboard.pdf)
and [PS/2 keyboard protocol reference](https://wiki.osdev.org/PS/2_Keyboard).
QEMU execution, not these references alone, establishes the tested contract.

## Decoder and event interface

The pure `keyboard_decode(decoder, byte, event)` interface is independently
testable and does no I/O. Its state contains held-key flags, separate left/right
modifier bits, Caps state, sequence prefixes and diagnostics. The initial layout
is US ASCII. Each 12-byte event contains:

| Offset | Field |
| ---: | --- |
| 0 | uint16 key: physical set-1 make identity; E0 identities add 0x100 |
| 2 | uint16 modifiers: left/right Shift, Ctrl, Alt and software Caps Lock |
| 4 | uint8 character: translated byte on make, zero on release |
| 5 | uint8 pressed |
| 6 | uint8 repeat: make while that physical key is already held |
| 7 | uint8 reserved (zero) |
| 8 | uint32 sequence, including subsequently dropped events; wraps modulo 2^32 |

Alphabetic case uses Shift XOR Caps; Shift chooses digit/punctuation variants.
Ctrl/Alt remain modifiers without inventing control characters or changing key
identity. Enter, Backspace, Tab, Escape and Space have their expected character
bytes. Left/right modifiers are independent. Caps toggles once per physical
press; repeated makes emit repeat events without toggling it again. Ordinary
breaks emit releases even when a prior make was not observed.

E0 handles arrows, Home, End, Delete, right Ctrl/Alt, keypad Enter and slash.
Unsupported keys (including function keys, most keypad keys and Windows keys)
are ignored/counted. Complete Pause and Print Screen sequences are swallowed
without fake Ctrl/Shift events; they are not supported key events. Recognized
multi-byte sequences consume their complete fixed tail even after mismatch;
malformed sequences are counted and discarded. Nested E0/E1 handling prevents
Pause payload from becoming an ordinary Control make. A truncated sequence can
consume subsequent bytes while completing its fixed tail; there is no timed
prefix expiry. Malformed/unknown traffic never executes commands.

The hardware IRQ driver reads at most 16 pending bytes per call, checking status
for every byte. Auxiliary and invalid data are counted/discarded. Unexpected
ACK/RESEND/echo/error bytes at runtime are not passed to the decoder. Invalid keyboard-channel or
response traffic resets held-key/prefix/Caps state (and increments resync count)
to avoid silently retaining a corrupted modifier. This cannot reconstruct keys
physically held through lost input. AA is a valid native left-Shift break and
cannot be distinguished from unsolicited BAT completion; hotplug/reset recovery
is unsupported. An auxiliary-channel error never resets keyboard modifiers. No device command
is sent from IRQ1.

The existing common dispatcher sends one master EOI after IRQ1; the driver never
sends a duplicate EOI. PIC spurious IRQ7/15 and slave/master policy are unchanged.
IRQ1 invokes only integer-only filtering, decoder and queue code. No terminal,
formatter, UART, blocking wait or user command is reachable from IRQ1.

## Queue, synchronization and wakeup

`kernel/keyboard.h` exposes `keyboard_poll`, `keyboard_wait_event`,
`keyboard_get_stats`, `keyboard_get_controller_info` and status names. Poll returns
false for NULL/empty; stats readback is atomic under saved interrupt state.
Initialization/controller access and IRQ producer functions are driver APIs;
ordinary foreground consumers must not feed bytes or reset the decoder.

The static 64-event FIFO uses 768 bytes. One IRQ producer and one foreground
consumer use unsigned 32-bit head/tail counters, indexed with &63. Pending is
head-tail modulo 2^32; capacity remains <=64 even across index wrap. Producer
publishes a complete event before head with a compiler memory barrier. Consumer
copies/pop/stats with IF saved/cleared and restores the caller's IF. This is a
single-CPU interrupt-exclusion contract, not a portable lock-free/SMP algorithm.

A full queue drops the newest event and saturates its dropped counter. Decoding
and held/modifier updates happen before enqueue, so dropped Shift releases or
Caps events cannot freeze decoder state. Events retain modifier snapshots; a
consumer can detect sequence gaps and consult current stats/resync counters
rather than reconstructing state solely from potentially dropped transitions.
Unknown/malformed/resync counters are also available. Sequence/produced wraps;
diagnostic error/drop counters saturate. No overwrite, allocation or blocking
backpressure is used. Torus/output-only terminal may leave the queue full; this
does not affect their execution or stop decoding.

Waiting disables IF, checks/pops, then uses one architecture block
`STI; HLT; CLI` if empty and original IF was set. The STI interrupt shadow makes
the empty-check-to-HLT transition atomic with respect to maskable IRQ handlers;
a pending key wakes HLT instead of arriving in a lost gap. After wake, saved IF
is restored and the queue is rechecked. PIT or unrelated wakeups can return with
no key; it sleeps again without indefinite busy polling. With caller IF clear
and an empty queue, wait returns false instead of enabling interrupts or halting.
NMI must not use these APIs. SMP/multiple consumers will require proper atomics,
ordering, ownership/locking and revised interrupt/wait infrastructure.

## Keyboard demonstration

```sh
make PERF=0 iso
make PERF=0 run     # third GRUB entry: keyboard demo (no shell)
make PERF=0 keyboard-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make PERF=1 iso
make PERF=1 run     # sixth entry; first four experiments and output-only terminal retained
make PERF=1 keyboard-smoke QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
make test-keyboard-overflow QEMU='qemu-system-i386 -accel tcg -cpu max -smp 1 -m 128M'
```

Torus stays default. The new exact `workload=keyboard` boot token uses the same
bounded parser; output-only `workload=terminal` remains available. Initialization
runs for all workloads before STI, with concise serial success/failure diagnostics.

The foreground demo echoes printable characters, Enter/Backspace/Tab, suppresses
ordinary Ctrl/Alt text, and shows the latest physical key, press/release, modifiers,
repeat, queue/drop and actual IRQ counts in a diagnostic row. Escape/navigation
are diagnostic events, not command editing. Up to 32 events are processed per
flush, with the diagnostic row formatted once per batch. A bounded terminal cursor setter supports the status row and restores the
text cursor; scrolling still uses the complete terminal, so the status row can
overwrite old text after scrolling. This is a demonstration, not a protected
viewport or shell editor. Last 64 consumed events are retained in a volatile
foreground debugger history; no continuous IRQ/serial event logging is added.

Unsupported hardware is shown as unavailable/IRQ1 masked; the demo sleeps safely
and other workloads remain available on reboot. Caps LEDs are not synchronized.
No input queue, decoder or rendering function implements a command interpreter.

## Tests and physical limitations

Host ASan/UBSan tests cover layout/translation, independent modifiers, repeats,
E0/multi-byte/malformed traffic, ordering/capacity/wrap/overflow, IF and wait,
mocked controller ACK/RESEND/noise/status/configuration and failure bounds.
`keyboard-smoke` uses real QMP PS/2 events, target symbols/history/cells, screenshots,
PIC and CPU traces to verify integration beyond simulated bytes. The isolated
`test-keyboard-overflow` delays only its copied foreground consumer for 300 PIT
ticks while real IRQs fill/drop events, then verifies recovery. Its source/ISO
is disposable and never becomes the production build. See [testing](TESTING.md).

The Dell receiver works in firmware/GRUB as reported by the lead developer, but
that does not establish kernel compatibility. Firmware legacy emulation may
persist, stop, or reject native-set commands after handoff. There is no native
USB/Bluetooth driver or USB legacy handoff code here. No physical keyboard run
is claimed. Follow the separately authorized [hardware procedure](HARDWARE.md);
never infer keyboard readiness from the older torus/performance boot evidence.
