# MOKI64 rebuild: read this first

**What this is.** MOKI64 is Joe Drivdahl's own 64-bit operating system (not Linux). The source after 0.66.90 was lost in
December 2026; only finished builds up to 0.71.66 survive (branch `main` of this repository). This branch, `source`, starts
from the 0.66.90 source and rebuilds what is missing, then goes further.

**Rules**
- Commit and push the source to this branch after every finished piece. Never leave it only in a chat's workspace.
- Do not touch branch `main`: Joe's laptop installs updates from it (`latest.txt`). Nothing from here goes there until this
  branch does everything 0.71.66 does, and Joe says yes.
- Joe does not want to be sent anything to install before then. Explain things to him in plain words, one step at a time.
- His laptop keeps the previous kernel as a boot choice. Keep it that way.

**Test it.** `tools/bochs/` boots MOKI in the Bochs PC emulator: types, clicks, takes screenshots.
1. `git clone --depth 1 https://github.com/bochs-emu/Bochs`, apply `tools/bochs/nogui-harness.patch`, then in `bochs/`:
   `./configure --with-nogui --enable-smp --enable-cpu-level=6 --enable-x86-64 --enable-all-optimizations --enable-pci --without-x11 && make`
2. `git clone --depth 1 -b v9.x-binary https://github.com/limine-bootloader/limine`
3. `BOCHS=... LIMINE=... tools/bochs/run.sh build/current/kernel.elf DATADISK WORKDIR SECONDS "commands"` (DATADISK: a 128 MB JoeFS image,
   `release/disk-template.img` in Joe's MOKI64-0.66.83-BluetoothTone.zip, in his Google Drive).
`build.sh` needs xorriso only for the ISO; a stand-in that creates the output file is enough to get kernel.elf.

## Done
- [x] 0.72.0-dev: a slow program no longer freezes the others or gets killed after 3 seconds. The timer pauses it, the desktop
      gives it turns, keys typed meanwhile wait for it. New Console command TASKS (TASKS STOP NAME). Tested in Bochs.

- [ ] 0.73.0-dev, IN PROGRESS: programs run on the other cores (kernel/cores.inc). Boots, CORES TEST passes and three busy programs ran
      on three cores in Bochs. Still to test: more programs than cores, a crash on another core, TASKS STOP, decimal math in two programs.

## Joe's idea (23 December): reuse the finished programs instead of rewriting them
The .APP files on `main` are complete programs. FLIGHT.APP 0.71.66 (link base 0x10000001000, the games' slot; about 26 MB in memory; uses SSE)
asks for kernel calls 1, 2, 4, 5, 17, 22, 23, 83, 107, 108 and four not identified yet. 107 and 108 do not exist here. HEARTS.APP is inside the 0.71.66 kernel file.
Try the same with the browser, Studio, Files and Console.

## To do (what 0.71.66 has and this does not)
- [ ] A paused program's window shows "Working..."; keep its last picture instead
- [ ] Other processor cores: wake them, a stack/tables/timer for each, a kernel lock, CORES command; then run programs on them (new)
- [ ] Program files over 1 MB; floating point (SSE) and a small C library for programs
- [ ] Shared push-in buttons, UPDATE INSTALL / UPDATE KERNEL from GitHub
- [ ] HTTPS (TLS 1.3 with certificate check); SSH client; DELL command; Wi-Fi watchdog
- [ ] Files: clipboard copy/move, delete several, undelete list; Console: select text, copy
- [ ] Studio 0.68 to 0.70 changes; Hearts
- [ ] Browser: forms, clicks, JavaScript (QuickJS)
- [ ] Moki Flight, levels 1 and 2, autopilot (key G); then Level 3 (Dallas)

Known before this work: `test-book.sh` stops at tests/book_gui.cpp line 681 in 0.66.90 too.
