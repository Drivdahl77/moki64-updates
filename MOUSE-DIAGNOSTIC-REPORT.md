# Mouse diagnostic candidate

Status: source correction verified by compilation and isolated rendering checks;
user-visible lag and complete GUI regressions remain unverified. This is not a
confirmed fix for the Lenovo's reported stalls.

## Observations from supplied source
- Relative PS/2 input, three-byte packets, one-to-one deltas with clipping.
- Every completed packet previously marked the scene dirty, even movement
  within one control. Each dirty frame regenerated the background/logo/windows
  and copied every pixel to the hardware framebuffer before reading more input.
- Launcher explicitly selects q35, TCG, qemu64, two virtual CPUs and 2048 MB RAM.
  Display backend is left to QEMU; no USB tablet driver exists in this guest.
- No actual Lenovo hardware/session/pressure data was available here. Host
  latency, QEMU display performance, scaling and physical input remain unknown.
  The mouse demonstration video was not reviewed in this run.

## Changes
Scene buffer now excludes the pointer. Ordinary movement restores the old
9-by-17 bounding rectangle and draws the new pointer directly. Hover changes,
selection, dragging and other scene changes still repaint the scene. At
1024-by-768, the old path copied 786432 pixels per packet; restoration now
copies at most 153 pixels for plain movement, plus drawing the new pointer.
These are code-derived work counts, not measured latency or frame rates.

The GUI drains up to 256 controller bytes per iteration, dispatching each
complete mouse packet immediately before processing the next one. It preserves
button edges rather than collapsing a press/release pair. It bounds each batch
to allow painting even during sustained input. No sensitivity, acceleration,
filtering, console font, HELP, branding or filesystem code was changed.

Optional KVM comparison changes only acceleration; default TCG behavior stays
available. USB tablet A/B was not attempted because the guest has no supported
absolute USB input path. Switching the QEMU device alone would not be valid.
The diagnostic launcher records host OS, kernel, CPU, memory, graphics/driver,
session, QEMU version, base flags, kernel warnings when readable, and one-second
load/pressure/memory/QEMU-process snapshots while running. Base flags exclude
run.py's subsequently added data disks and serial arguments. Session display
backend and guest latency are not instrumented; correlate visible stalls with
host samples. No sudo, host tuning, disk formatting or automatic uploads.

## Validation and limits
PASS: kernel/main.cpp compiled with the project's strict freestanding flags,
including -Wall -Wextra -Werror.
PASS: Python syntax checks for diagnostic launcher and VM configuration.
PASS: exact cursor presentation/restoration functions exercised at every one of
3072 positions on a synthetic 64x48 framebuffer, including edge clipping and
pixel-exact restoration; AddressSanitizer/UndefinedBehaviorSanitizer enabled.
Leak checking disabled because this sandbox's tracing prevents LeakSanitizer.
NOT RUN: full ISO build (xorriso absent); QEMU boot or guest integration tests
(QEMU absent); physical mouse/host checks; timing measurements; double-click,
drag, taskbar, HELP/keyboard, terminal round trips, reboot/persistence regressions.
Existing bundled test evidence describes the earlier baseline, not this change.

Conclusion: MOKIE64 has a demonstrated avoidable rendering cost and polling
bottleneck, addressed by this candidate. It is a plausible contributor, not
proof of the reported delay. Neither Lenovo hardware nor QEMU is established
as the root cause. Acceptance remains pending on the user's machine.

## Packaging / rollback
Original upload remains untouched. Before edits a full timestamped scratch
backup was made. Archive includes a small baseline source rollback folder,
rollback.sh, project source, build/launch scripts and required templates/assets.
Old build outputs and historical backup archives are excluded. Version changed
to force rebuilding. Existing release boot images are excluded to prevent
mistaking an old binary for this candidate. Fresh checksums describe this package.
