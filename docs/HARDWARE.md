# Physical hardware reference

## Reference hardware #001 — Dell Inspiron 660

**Task 007 initial boot objective: completed December 6, 2026.** The lead
developer reports successfully booting the existing hybrid GRUB ISO from USB
and observing the graphical torus animate for several minutes on this machine.
The lead developer supplied video evidence of execution. This record documents
that report; it does not claim a new boot or independent video analysis by Codex.
No video file/location, image checksum, or exact source revision was provided
with this record; retain those with the evidence when available.

| Component | Reported configuration |
| --- | --- |
| Model | Dell Inspiron 660 |
| Windows hostname | HAL2013 |
| CPU | Intel Core i5-3330, Ivy Bridge, 3.00 GHz |
| Processor topology | Four physical cores, four logical processors |
| Installed RAM | 8 GB |
| Graphics | Intel HD Graphics 2500, PCI ID 8086:0152 |
| Display connection | Motherboard HDMI |
| Motherboard | Dell 084J0R |
| BIOS | A09, February 2013 |
| Internal storage | 1 TB Seagate ST1000DM003 |
| Existing OS | Windows 10 Home |
| Input equipment | USB wireless keyboard/mouse receiver |
| Native serial | No externally accessible native serial port identified |

Installed hardware describes the reference machine, not a list of implemented
kernel drivers. The current kernel remains single-CPU IA-32; this boot does not
demonstrate use of all four cores or all 8 GB of RAM.

## Observations and interpretation — initial Task 007 boot

| Evidence | What it establishes / does not establish |
| --- | --- |
| USB boot using the existing hybrid ISO succeeded | This image and the machine's selected boot path reached the kernel; final firmware settings and BIOS versus UEFI boot mode were not recorded |
| Graphical torus was visible over motherboard HDMI | The bootloader-to-kernel execution path, software rendering, and visible display presentation worked together in this run; no Intel GPU driver or general graphics support is implied |
| Animation continued for several minutes | Sustained visible progress was observed during that interval; no exact duration, frame rate, interrupt count, or long-term stability measurement is available |
| Animation was substantially slower than under QEMU | At the first boot this was qualitative only; later measurements and the Task 007D conclusion are recorded below |
| No internal storage modification was required by the procedure | No internal-disk installation was needed; this is not an independent disk-integrity audit or evidence of kernel storage-driver support |

The production code depends on its boot-time GDT/IDT setup, foreground x87
renderer, framebuffer binding, and timer-based frame pacing. Reaching sustained
animation is consistent with those paths functioning sufficiently for the demo.
It is not an independent physical validation of each contract or a measurement
of actual PIT frequency. The tested image's exact revision/checksum should be
recorded before making stronger source-specific conclusions.

No physical serial output was captured during the first boot. Its framebuffer
metadata and timer counts were not recorded then. A subsequent instrumented run
reported address 0xE0000000, 1024x768x32 and pitch 4096 through the overlay; see
Task 007C. Physical RGB masks and serial validation/exception logs remain
unavailable. The supplied later run includes coarse frame-rate estimates and
CR0/default-MTRR/PAT values, not a resolved aperture memory type or measured
core frequency. Initial boot claims remain distinct from that later dataset.
Keyboard/mouse functionality has not been established. A USB input receiver being
present does not establish kernel USB support or firmware input emulation.
No claim of an exception-free run can be made from video alone.

## Hybrid ISO and removable-media procedure

The reported preparation used the existing hybrid GRUB ISO written to a USB
drive by the lead developer. The exact writing utility/options, USB model, ISO
checksum, selected firmware boot entry, final boot-mode settings, and Secure
Boot state were not supplied. No alternate installation process is asserted.
The repository's existing `make iso` / `./iso.sh` workflow produces `myos.iso`
using grub-mkrescue; no separate kernel or internal-disk installation is required.

For a future separately authorized reproduction:

1. Build with `make iso` and run `make check` on the development host. Retain the
   source revision, tool versions, ISO checksum (`sha256sum myos.iso` on Linux),
   and results alongside the video. These file-only commands do not write media.
2. The operator must explicitly authorize preparation of a disposable USB drive
   and independently confirm its identity/capacity in a trusted imaging utility.
   Write the ISO as a whole hybrid disk image, rather than copying the ISO file
   into a filesystem. This overwrites the selected USB; never select the Dell's
   internal Seagate drive or another device containing needed data. Record the
   actual utility/options and verify the written image where supported.
3. Finish/safely eject the prepared USB. Boot it through the machine's one-time
   boot selection rather than installing GRUB or HobbyOS on internal storage.
   Record the entry actually selected and confirmed firmware settings. Do not
   prescribe or silently change BIOS/UEFI, CSM, Secure Boot, or storage settings
   based on this report; the successful run's final settings remain unknown.
4. Observe the display, record timed video and any diagnostic evidence, and note
   how the run ends. No shell, installer, or keyboard test is implied by the demo.
   After the run, power off and remove the USB before returning to normal boot.

These are procedural notes, not authorization for an agent to write media,
access physical devices, install a bootloader, or alter firmware. No such action
was performed for this documentation task.

## Remaining hardware limitations

- This is one successful machine/configuration, not a general Dell/Intel
  compatibility guarantee or a validation of native UEFI/Secure Boot.
- No externally accessible native serial port was identified. UART existence,
  internal headers, electrical levels, pinout, and usability remain unconfirmed.
  A USB serial device on the target cannot replace COM1 without kernel USB
  support. Serial-free failures can leave only a frozen/unchanged display;
  there is no independent framebuffer crash console or persistent crash log.
  Task 008A adds an output-only foreground terminal after successful display
  initialization; it has not been physically tested.
- Legacy PIC/PIT assumptions have not been independently timed or exhaustively
  tested on this machine. Exception paths and absent-UART behavior have host/
  QEMU tests, not physical fault-injection results here.
- Framebuffer arithmetic validation does not establish memory ownership or cache
  policy. No paging, allocator, GPU acceleration, SMP startup, USB driver,
  storage driver, or broader platform discovery was introduced or demonstrated.

## Investigation history — slower animation than QEMU

Initial Task 007 status: qualitative discrepancy, cause unknown. Tasks 007A/007C
subsequently measured and tested presentation; Task 007D concludes the initial
investigation below. No optimization was implemented during Task 007 itself.

Task 007A adds the selectable measurement image and overlay described in
[performance](performance.md). The lead developer has now supplied a stable, at-least-five-minute physical run
with PIT-fallback metrics: about 5.31 FPS, 188.320 ms frame cadence and
181.635 ms presentation (about 96.4%). TSC calibration failed despite TSC and
invariant-TSC support. The [Task 007C record](framebuffer-experiments.md) contains
the complete comparison, raw cache snapshot, precision limits and planned A/B
procedure. At that stage no physical wide-store result was available. Task 007D
adds it below; complete effective aperture type remains unverified.

Original investigation plan, retained as history (subsequent evidence below):

1. Preserve the successful baseline. Identify/hash the exact booted ISO and ELF;
   collect the video, firmware boot entry/settings, USB preparation details, and
   comparable QEMU version, machine/CPU/acceleration settings and host workload.
2. Establish a repeatable comparison using the same image and defined observation
   intervals. Count displayed updates or track orientation changes against video
   wall time, stating capture/sampling limits; do not label angular speed as FPS.
3. Decide on a diagnostic transport first. Investigate documented native-UART
   availability without assuming a usable header; otherwise specify a small,
   separately reviewed measurement mechanism. Do not add per-frame production
   logging or require a framebuffer terminal merely to investigate performance.
4. Measure PIT ticks against an independent elapsed-time reference, effective
   frame/presentation cadence, and time spent waiting versus rendering versus
   framebuffer transfer. Use bounded summaries/test builds with recorded overhead,
   and retain the normal production image. Collect actual framebuffer metadata
   and read-only CPU/cache configuration through an approved diagnostic path.
5. Evaluate competing hypotheses only after obtaining data: timer/pacing behavior,
   software/x87 rendering cost, byte-wise framebuffer transfer cost and inherited
   cache/memory type, CPU power/frequency behavior, or differences in QEMU's
   execution/display model. None is an established cause. Do not assume access to
   unused cores or installed RAM will improve this single-CPU renderer.
6. Propose one focused change only when measurements isolate a cause. Any later
   cache programming or presentation optimization requires its own hardware and
   memory-ordering review. Re-run host/sanitizer, interrupt integer-only, QEMU
   smoke, and separately authorized Dell comparisons before accepting a change.

See [framebuffer](framebuffer.md), [architecture](ARCHITECTURE.md), and
[testing](TESTING.md) for the current software contracts and existing evidence.

## Task 007D physical A/B conclusion

The lead developer supplied five same-ISO runs photographed at about 30 seconds:
U8 initial/repeat 5.31/5.30 FPS, U16 10.21, U32/REP32 19.06 FPS each. All active
modes and 3145728 bytes/frame were confirmed. Every run successfully calibrated
invariant TSC (three accepted attempts, about 2.994174 GHz, roughly 72 ns pair
overhead). The current calibration implementation resolves the prior failure;
its exact retrospective cause was not conclusively demonstrated.

The physical cache record now includes 36-bit addressing and ten variable MTRRs.
An enabled UC range covers 0xE0000000–0xFFFFFFFF and a WB range also intersects
the framebuffer; the analyzer reports MTRR-derived UC, EFFECTIVE=UNKNOWN.
The full supplied table, limitations and production verification procedure are
in [final framebuffer results](framebuffer-results.md). The initial investigation
is complete after verified U32 adoption; new production hardware boot validation
remains a separate human activity. No disk/media changes occurred in this task.


## Task 008B input preparation (no physical test performed)

The lead developer reports Task 007D production behavior physically verified and
committed. This is display/performance evidence, not keyboard-driver validation.
The Dell wireless USB keyboard/mouse receiver works in firmware and GRUB. Native
USB/Bluetooth and mouse support remain absent. Firmware may emulate i8042/PS/2
services for USB keys, but may stop or reject native-set-1 commands after handoff.
Task 008B tests QEMU's emulated PS/2 controller/keyboard; it does not prove that
this receiver remains available to the kernel. No firmware setting is inferred.

For a separately authorized lead-developer test on Computer B:

1. Preserve the known-working image; build/hash the new ISO and retain matching
   ELF/source diff. Media preparation remains a separately authorized human step;
   no repository command writes a physical device.
2. Use the existing successful removable-media boot path. Select the keyboard
   demo (third production/sixth instrumented menu entry); record a full photo of
   READY/failure status, scan set, translation and IRQ/drop diagnostics.
3. On READY, try lower/uppercase, Caps+Shift, digits/punctuation, Enter, Backspace,
   Tab, both Shift/Ctrl/Alt and arrows/Home/End/Delete. Confirm release diagnostics,
   text echo and another key after a pause; record video. No displayed text is
   executed as a command. Do not interpret firmware typing as kernel input proof.
4. If input is unavailable, record the status and whether other workloads
   remain usable; reboot to torus/output-only terminal and observe animation or
   the terminal uptime counter for timer evidence. No serial port is currently
   identified, so early failures still lack detailed physical logs. Do not change
   USB ownership, firmware settings or connect an undocumented motherboard header
   as an improvised fix. Choose a separately verified native PS/2/emulation path
   before claiming compatibility; there is no automatic USB fallback.
5. End the test via the established power-off/removal procedure, then confirm the
   existing OS boots normally. No internal storage driver or installation is added.

Known limits include finite poll budgets rather than universal hardware deadlines,
no hotplug/reset recovery, no LED synchronization, US-only text and unsupported
keypad/function/Pause/Print Screen events. See [keyboard](keyboard.md).
