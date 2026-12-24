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

- [x] 0.73.0-dev: programs run on the other cores (kernel/cores.inc: read its first lines). Tested in Bochs with 2 and 4 cores: more busy
      programs than cores, a crash on another core, TASKS STOP, decimal math in two programs at once. Not yet tried on a real laptop.

- [x] 0.74.0-dev: Moki Flight and Hearts run from their finished files (Joe's idea; apps/finished). Flown in Bochs: take-off, steering with held
      keys, the pilot's file is kept after a restart. A busy program's window keeps its last picture. Stray interrupts no longer stop a program.
      Missing: Flight's engine sound (call 108: pitch, loudness, noise; the 0.71.66 kernel shows how, see hdax::synth there).

## Reusing finished programs
The .APP files on `main` are complete programs. Next to try the same way: the browser (BROWSER.APP, BROWSER2.APP), Studio, Files, Console.
The 0.71.66 kernel file (k-0.71.66.0 to .4 joined together) still has all its names: `nm -C` and `objdump -d` show how it answered each call.
They can be used but not changed; what Joe wants changed later has to be rewritten.

## To do (what 0.71.66 has and this does not)
- [ ] Program files over 1 MB; floating point (SSE) and a small C library for programs
- [ ] Shared push-in buttons, UPDATE INSTALL / UPDATE KERNEL from GitHub
- [ ] HTTPS (TLS 1.3 with certificate check); SSH client; DELL command; Wi-Fi watchdog
- [ ] Files: clipboard copy/move, delete several, undelete list; Console: select text, copy
- [ ] Studio 0.68 to 0.70 changes
- [ ] Browser: forms, clicks, JavaScript (QuickJS)
- [ ] Moki Flight: engine sound; later a rewrite, needed for Level 3 (Dallas)

Known before this work: `test-book.sh` stops at tests/book_gui.cpp line 681 in 0.66.90 too.
