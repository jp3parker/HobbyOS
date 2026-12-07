# Framebuffer terminal contract (Task 008A)

## Ownership, font and cell storage

This is an output-only foreground terminal. It does not receive keyboard input,
interpret commands, replace independent serial/panic diagnostics, or run in IRQ
handlers. The torus and terminal own the same display/backbuffer exclusively;
there is no compositor, concurrent writer, terminal switcher or task scheduler.
Reinitialize the terminal after any framebuffer rebind/workload takeover.

The original HobbyOS embedded 5x7 bitmaps and original attribution are retained.
Hand-authored lowercase and punctuation additions cover every printable ASCII
byte (32–126); lowercase now has distinct glyphs. No third-party font, new font
license, runtime file, or external dependency is introduced. Each opaque glyph
occupies a 6x8 cell: one spacing column and row. `font_draw_char` and
`font_draw_text` support scale 1–4, clip at display edges before arithmetic, and
render unsupported bytes as `?`. Text drawing remains capped at 128 characters.
Font code is shared production infrastructure, independently linked from PERF;
profiler/overlay/timestamp/MSR modules remain optional.

The terminal uses fixed scale 2: 12x16 pixel cells, 85 columns × 48 rows on the
validated 1024x768 framebuffer. Four right-edge pixels are outside the cell grid.
A cell stores a character and independent 0xRRGGBB foreground/background values.
The C struct is asserted to be 12 bytes, including padding: 4,080 cells require
48,960 bytes, plus a few cursor/dirty/color/boolean globals. The font tables total
658 bytes of read-only glyph rows; no duplicate terminal pixel buffer is added.
The existing 3-MiB display backbuffer is reused. There is no heap, paging,
scrollback history or dynamic resolution. Cursor position is logical; there is
no drawn/blinking cursor in this task.

## Public interfaces

`kernel/terminal.h` provides:

```c
bool fbterm_initialize(void);
void fbterm_clear(void);
void fbterm_set_colors(uint32_t foreground, uint32_t background);
void fbterm_putc(char c);
void fbterm_write(const char* text);
int fbterm_printf(const char* format, ...);
bool fbterm_set_cursor(size_t column, size_t row);
bool fbterm_get_cursor(size_t* column, size_t* row);
bool fbterm_get_cell(size_t column, size_t row, struct fbterm_cell* result);
bool fbterm_flush(void);
```

The `fbterm_` prefix avoids collisions with the legacy VGA `terminal_*` API,
which is unchanged and still requires an explicitly established text mode.
Initialization fails safely without the validated display, resets colors to
light gray/black, clears cells and marks a complete first refresh pending.
Operations before initialization do not draw; flush/getters return false.
Readback rejects null/out-of-range outputs. Colors are masked to 24 bits and
apply to subsequent cells; existing cells retain their attributes. Clearing uses
current colors, resets cursor to (0,0), and marks the whole display dirty. The
four-pixel margin receives the background captured at clear time.

String output accepts a valid NUL-terminated kernel string (NULL is a no-op).
It performs no implicit flush. `fbterm_printf` reuses libk `format_vwrite` in
DIAGNOSTIC mode, bounded to 4,096 output characters, returning the formatter's
count or -1. Integer/hex/pointer/character/string formatting follows that existing
contract; there are no floating point or length modifiers. It does not change
printf, logging or panic sinks. Callers decide batching and flushing.

| Input | Behavior |
| --- | --- |
| Printable ASCII | Store at cursor, mark cell dirty, advance |
| Newline | Set column zero, advance row; scroll if needed |
| Carriage return | Set column zero without erasing or changing row |
| Backspace | Move left and erase using current colors; at column zero move to previous row's last cell; top-left is a no-op |
| Tab | Emit spaces to next multiple-of-eight column; spaces can wrap/scroll |
| Last column | Immediately wrap to next row; at bottom immediately scroll |
| Other control/high bytes | Store `?`; no UTF-8 decoding, ANSI sequences or bells |

Scrolling memmoves rows 1–47 to 0–46 with attributes intact, blanks the last row
using current colors, and keeps the cursor on row 47. Filling the bottom-right
cell therefore scrolls immediately; delayed-wrap semantics are not implemented.

## Dirty batching and partial presentation

Cell updates only change the static model and union their coordinates into one
exclusive-end bounding rectangle. A flush rasterizes that rectangle of cells
into RAM, then presents its pixel rectangle once. Several writes followed by one
flush avoid per-character presentation; a clean flush does no drawing or device
copy. Nearby updates combine cheaply; far-apart updates can include unchanged
cells. This deliberately simple policy is not an elaborate damage tracker.
Scroll marks all cells dirty; initialization/clear also clears the margin and
presents the full screen. A normal one-character flush covers 12x16 pixels,
768 active bytes in RGB32 versus 3,145,728 for a full screen. This is a 4,096x
reduction in requested device bytes, not a claim of equivalent latency speedup.

`display_present_rect(x,y,width,height)` and the `gfx_present_rect` facade return
bool. Rectangles must be nonempty and entirely in bounds. Invalid coordinates,
zero sizes and overflow-sized inputs are rejected before memory accesses; no
implicit clipping is performed. Checks use subtraction (`width <= fb.width-x`)
after validating origins, avoiding wrapping end coordinates. All later offset
products are bounded by the validated fixed framebuffer geometry and span.

For each requested row, the implementation selects exactly the pixel byte range
in the existing backbuffer and uses the checked presentation helper on that row.
Passing one row with its exact active byte count avoids pretending a trailing
pitch exists beyond the validated destination span. U32 remains active for
compatible RGB32; x offsets are multiples of four. Explicit PERF U16/REP32 are
retained. The copier handles aligned whole stores and byte tails; if a partial
copy cannot use the selected width it falls back to volatile U8 locally, without
changing global selection. All accepted RGB565/BGR565 and RGB24 layouts use U8.
Row padding, pixels outside the rectangle and the source buffer are untouched.
Full-screen presentation remains unchanged. Compiler barriers/volatile stores
retain prior MMIO assumptions; no cache programming, GPU completion/scanout
synchronization, memory-type or transaction-width guarantee is added.

## Boot demonstration and performance sampling

```sh
make PERF=0 iso
make PERF=0 run           # select second GRUB entry: terminal demo (output only)
make PERF=0 terminal-smoke
make PERF=1 iso
make PERF=1 run           # select fifth entry: terminal demo (output only)
make PERF=1 terminal-smoke
```

Production GRUB now waits five seconds, still defaulting to the torus. PERF keeps
its eight-second menu and first four experiment entries unchanged. The added
terminal entry passes `workload=terminal`; the PERF terminal also passes
`fbcopy=u32`. Editing a GRUB multiboot line can select terminal with any of the
existing experimental copy modes. No new build configuration or incompatible
object cache is introduced. A bounded 256-byte command-line parser selects the
terminal only for one exact `workload=terminal` token; missing, duplicate,
unknown or unterminated workload values default to the torus. GRUB-provided
command-line memory is trusted under the existing handoff contract.

The demo displays development identity, capability-checked CPUID vendor/signature,
validated framebuffer/presentation information, ASCII, colors and control examples.
It visibly scrolls 36 additional lines, then clears to a readable sample including
wrapping and periodically updates uptime/PIT on one row. Uptime uses nominal
100-Hz ticks, not an independent physical wall clock. Unsigned tick deltas handle
one counter wrap between updates. There is no input prompt or interactive command.

Only PERF=1 runs a startup benchmark through existing caller-owned profiler
regions: 64 one-cell glyph draws into RAM (TERM-GLYPH), 64 one-cell device copies
(TERM-PARTIAL), four full-screen copies (TERM-FULL), and eight one-line scrolls of a blank model
including model movement, complete cell rasterization and presentation
(TERM-SCROLL). Results are logged once to serial. These are elapsed costs including
IRQ/timestamp overhead and TCG effects, not hardware guarantees. PIT fallback
can quantize fast operations to zero. Ordinary production performs none of these
samples or timing calls. Scroll is intentionally conservative and comparatively
expensive; optimization is outside this task.

## Verification and limitations

`make test`/`make check` include terminal ASan/UBSan tests in both production and
instrumented compilation, covering twelve format/alignment fixtures, glyphs,
controls, bounds, attributes, scrolling, clear, formatting, batching and guarded
rectangle equivalence. The separate tracked `terminal-smoke` boots the actual
menu entry, verifies ordered diagnostics/PIT/image progression/cleanup, checks
exact uppercase/lowercase/digit/color pixels in two screenshots and stable pixels
outside the uptime row. Existing torus and four-mode smoke checks remain separate.

No physical terminal run is claimed. Early framebuffer rejection/panic still
uses serial only. This terminal is not a crash console, IRQ sink, shell or input
subsystem. Firmware video mode, validated physical accessibility and supported
store-width assumptions remain those in [framebuffer](framebuffer.md). See
[testing](TESTING.md) for recorded runtime evidence and results.

## Recommended Task 008B contract

Specify a bounded foreground-consumed key-event queue, overflow policy,
make/break/modifier translation, supported PS/2 hardware and repeat semantics.
Keep IRQ work bounded and integer-only; do not call this renderer or formatter
from an IRQ. Decide editing/cursor behavior and demo selection separately from
shell parsing. Test queue wrap/overflow, key translation and QEMU event delivery.
The Dell wireless USB receiver needs USB support and is not established by the
existing minimal PS/2 handler; choose a verified input path before a physical
interactive test. No driver, queue, keyboard editing or shell is added here.

Task 008B adds a bounds-checked cursor setter for foreground diagnostic positioning;
it moves the logical cursor without drawing. Keyboard input is consumed by a
separate [keyboard demo](keyboard.md); the output-only terminal API and original
demo remain independent of input and shell parsing.
