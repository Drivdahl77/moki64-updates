# MOKIE64 GUI Phase One candidate

Build: 0.11.0-gui-phase1-candidate, November 17, 2026.

The supplied MOKIE64-Phase10.2-Crisp-Font-Candidate(1).zip is the base
explicitly selected by Joe for this implementation. Its source VERSION is
0.10.2-phase10-candidate. The original archive remains untouched. This is
not either of the explicitly disregarded Font-Adjustment(1) packages.
There is no checked-out Git revision identifying that working tree; SHA-256
fingerprints identify it. Its historical source-history.bundle is retained.
The supplied source was rebuilt and booted before GUI validation. Its HELP
is the categorized Phase 10 reference. The older Phase 8 header and HELP
shown in Joe's photograph are not the result of rebuilding this source.

## Implemented

- Native framebuffer desktop using the bundled approved Moki logo.
- 44-pixel bottom panel: MOKIE64 menu, Files, Browser, Terminal, window buttons,
  and the existing validated UTC clock. No fabricated status indicators.
- Polling q35 i8042 PS/2 mouse with packet resynchronization, overflow rejection,
  press/release edges, screen clamping, and repaint without pointer trails.
- Two bounded graphical windows: one Files window and one reusable information
  dialog. Focus, stacking, dragging, minimizing, panel restore, maximize/restore,
  and close are supported. Reopening focuses the existing instance.
- Read-only C: JoeFS and B: FAT32 navigation, folders first, alphabetic sorting,
  sizes, selection, keyboard scrolling, Up, Refresh, and file details.
- Browser displays exactly: “Web browsing is planned for a later phase.”
- The real single shell session, its editing, cwd, drive and history are retained.
  Terminal switches to the existing full-screen console; DESKTOP returns.
- Boot menu recovery and run-console.sh operate without a mouse.
- Launching uses a verified, separately retained GUI trial disk copy.

## Explicit limitations

Terminal uses the work order's permitted full-screen handoff. There is no
windowed terminal, terminal window stacking, or terminal minimize control.
The graphical overlap test therefore uses Files plus the information dialog.
The source contains no supported runnable native applications or executable
loader; running an existing application could not be tested. GUI Files does
not launch programs or modify files. Browser networking is not implemented.

Pointer support was tested with QEMU q35's PS/2 mouse, not physical USB mice.
The reference host setup uses QEMU 8.2; these tests used QEMU 10.0.13 under TCG.
The candidate does not require that newer emulator version.

GUI modes are bounded to 640x480 through 1920x1080 RGB32, preferred 1024x768.
Larger or smaller valid framebuffer modes return to the console with a reason.
The single backing buffer is reserved in kernel BSS (8,294,400 bytes maximum),
not dynamically allocated. There are no per-open allocations to accumulate.
Every redraw clips coordinates and copies through the reported framebuffer
pitch and color masks. The existing kernel validates framebuffer bounds.
The GUI retains the kernel's polling/pause idle strategy; timer interrupt
scheduling and lower-power HLT idle are outside this phase.

Files lists at most 256 entries, matching JoeFS capacity; oversized B: listings
are rejected with a readable error instead of silently dropping names. Paths
retain 1023 bytes; FAT32 names retain 255 bytes, JoeFS names 127 bytes. The
bundled ASCII font displays non-ASCII bytes as '?' without altering stored names.
Long file-detail text can be scrolled with arrows or Page Up/Page Down.
Clock is the existing CMOS service interpreted as UTC, with no local conversion.

The official logo is compiled into the kernel and retains its white background.
Missing/corrupt source assets cause the build to fail while preserving the last
bootable build. There is no runtime logo file dependency or graphics allocation
failure path: the bounded buffer is part of the reserved kernel image.

## Recovery and data safety

Use Ctrl+Alt+T or menu → Exit to Console; type DESKTOP to return. At boot choose
Console Recovery, or run bash run-console.sh. SHUTDOWN retains the original
shell behavior and saves history. No drive letters, disk structures, retention
rules, HELP content or console font have been changed. HELP VER/ABOUT retains
the baseline version wording; normal VER and GUI About identify 0.11.0.

Normal launches keep the original MOKIE64-data disk untouched and use
MOKIE64-GUI-Phase1-data. On first launch, an existing disk is copied under its
session lock and verified before publication. Existing trial disks are retained.
MOKIE64_DATA_DIR identifies an alternative source data folder;
MOKIE64_GUI_DATA_DIR overrides the trial folder and must be different.
Trial changes are not automatically copied back over the original disk.

## Changed implementation files

kernel/main.cpp — input routing, desktop entry and DESKTOP command, version.
kernel/pointer.inc — PS/2 packet decoder and bounded initialization.
kernel/desktop.inc — rendering, panel, windows, focus and read-only Files.
boot/limine.conf — desktop and console recovery entries at 1024x768.
VERSION — GUI candidate build identity.
scripts/build.py — console-only build and packaged-directory rebuild handling.
scripts/run.py — safe GUI trial copy and console-only launcher selection.
scripts/setup.py — detect the existing Pillow logo-converter dependency.
run-console.sh — short independent console boot launcher.
scripts/gui_acceptance.py — disposable-image QMP acceptance harness.
README-GUI.txt, GUI-RELEASE-NOTES.md, TEST_RESULTS.md, docs/gui-* — evidence.

Historical Phase 8–10 reports in the archive describe those older releases.
Use README-GUI.txt and TEST_RESULTS.md for this candidate.
