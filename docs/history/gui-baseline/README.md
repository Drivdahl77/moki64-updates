GUI PHASE ONE CANDIDATE: begin with README-GUI.txt.
The following is retained historical documentation from the base release.

# MOKIE64 — Phase 10 candidate

Extract the ZIP into a new folder, open a terminal there and run:

```sh
bash run.sh
```

Keep your existing `~/MOKIE64-data` folder. The launcher uses your personal disk
and makes its usual verified backup. Do not reset it or replace it with a template.
Use `SHUTDOWN` inside MOKIE64 to save command history and power off.

See [PHASE10-TEST-SHEET.txt](PHASE10-TEST-SHEET.txt) for a quick visual check,
[PHASE10-CHANGES.txt](PHASE10-CHANGES.txt) for changes and display limits, and
[PHASE10-TEST-REPORT.txt](PHASE10-TEST-REPORT.txt) for verification results.

`bash build.sh` builds the source. `bash test.sh` runs checks on disposable images.
The prebuilt boot image, kernel and build manifest are also in `release/`.

Dependencies: x86-64 Linux, Python 3 with Pillow, g++, gcc, binutils, xorriso,
qemu-system-x86 and ovmf. The FAT32 test suite also uses dosfstools and mtools.
`bash setup.sh` checks for missing packages on Debian/Ubuntu/Linux Mint.

## Historical build and architecture notes

The following notes describe earlier phases; Phase 10 files above are current.

# MOKIE64 Phase 7

**No Windows. No Gates. No Problems.**

Keep the familiar **JoeOS64** folder. Start normally:

```sh
bash run.sh
```

To open the ready-made FAT32 test disk, including on an existing installation:

```sh
bash run-fat32.sh
```

Inside MOKIE64, try:

```text
DIR B:\
TYPE B:\TEST.TXT
TYPE "B:\Long filename test.txt"
COPY B:\TEST.TXT A:\DOCS\TEST.TXT
TYPE A:\DOCS\TEST.TXT
SHUTDOWN
```

Your JoeFS disk is reused and backed up before launch. The FAT32 demo uses a
read-only guest volume backed by a temporary QEMU overlay; existing exchange
images are left alone. New installations get a copy of the populated template
as their separate exchange disk. No manual formatting is necessary.

Phase 7 adds Left/Right, Home/End, Backspace/Delete, Insert overwrite toggle,
Escape to clear, and Up/Down recall with restoration of your unfinished draft.
Input wraps and follows scrolling; DIR columns use eight-column tab stops.
VER and ABOUT show the version and official slogan.

History keeps the previous plain-text format and consecutive-duplicate policy,
with capacity increased to 50 commands.
It saves after eight new commands, five seconds without another shell key, and
SHUTDOWN. **Close with SHUTDOWN to save the last batch.** Abruptly closing QEMU
or losing power can lose the unsaved commands. The existing JoeFS staged-data
and checksummed snapshot commit is retained; no disk-format migration occurs.

Dependencies: `bash setup.sh`. Rebuild: `bash build.sh`. Tests: `bash test.sh`.
The delivered boot image and FAT32 demo are already built. See
[Phase 7 test report](docs/PHASE7-TEST-REPORT.md) and [CHANGELOG](CHANGELOG.md).

# JoeFS features retained from Phase 5

Phase 5 adds detailed read-only disk checks and accurate storage accounting.
File recovery continues to survive shutdown and restart. Keep the **JoeOS64** folder and
use the same launch command from inside that folder:

```sh
bash run.sh
```

The supplied boot image is ready. If Linux dependencies are missing, run
`bash setup.sh` once. To rebuild, use `bash build.sh`; to run all tests, use
`bash test.sh`. This is an x86-64 Linux/QEMU prototype for systems such as your
Lenovo, with no physical-machine installer.

Your existing disk stays in **MOKIE64-data** in your Linux home folder. The
launcher makes a verified backup before every launch and never replaces an
existing disk automatically. New installations get an empty 128 MiB JoeFS disk
with the established SYSTEM, BIN, DOCS/TUEY, DOCS/BUBBA, BASIC, GAMES and TEMP folders.

## What changed in Phase 5

`FREE` separates live allocation, UNDELETE-protected allocation, filesystem
metadata, fallback-held allocation, and available space. Those five categories
add up to the full disk. Logical file bytes are shown separately because a file
uses whole 4096-byte blocks. Expired data can remain fallback-held until the
next successful metadata transaction; it is never counted as free prematurely.

`CHECKDISK` reads both superblocks and metadata snapshots from disk. It reports
the first problem in each damaged copy, with an entry, recovery ID or related
block where applicable. It works even when the shell cannot mount the disk.
It validates recovery paths, timestamps, allocation ownership and file lengths,
and reports file/directory/recovery counts. It never writes or repairs the disk.
There is no speculative repair mode; use a verified backup for unrecoverable
metadata damage.

Phase 4 disk layout, recovery capacity, saved retention settings and existing
recovery records remain compatible. Extract this complete release and launch
normally; it reuses your existing data folder and backs it up first. No merging,
file replacement or migration command is needed.

## Try recovery

Inside MOKIE 64, enter these one line at a time:

```
WRITE /DOCS/hello.txt "Hello Joe"
DELETE /DOCS/hello.txt
UNDELETE
SHUTDOWN
```

Start it again with `bash run.sh`, then enter:

```
UNDELETE hello.txt
TYPE /DOCS/hello.txt
```

Normal DELETE hides a file immediately and protects its contents for ten full
days. UNDELETE lists eight available recovery slots, original paths, byte sizes,
UTC deletion/expiration dates and remaining seconds. If all eight slots are
occupied, DELETE refuses and leaves the file intact.

Use `UNDELETE 1` to select a displayed recovery ID. Ambiguous names prompt for an
ID; occupied destinations or missing parent folders prompt for a different full
path. Enter a blank answer to cancel. `UNDELETE 1 /DOCS/alternate.txt` supplies a
new destination directly. Restore never overwrites another file.

`RETENTION 30` changes future deletions to thirty days; existing deadlines stay
unchanged. `RETENTION` displays the setting. Invalid or backwards RTC readings
retain protection and refuse new protected deletions. Recovery remains available.
The guest RTC is interpreted as UTC; no host-clock setting is changed.

`DELETE filename /P` asks for YES, bypasses UNDELETE, and attempts verified zero
fill. Interrupted zero fill can leave old bytes; this is not secure erasure.
Directories are removed only with RMDIR when empty; recursive deletion is refused.

## Files and commands

DIR, CD/CHDIR, PWD, MD/MKDIR, RD/RMDIR, TYPE, COPY, MOVE, REN/RENAME,
DELETE, UNDELETE, RETENTION, FREE, TOUCH, WRITE, APPEND, TRUNCATE, CHECKDISK,
SHUTDOWN and HELP work alongside VER, CLS and MEM. COPY/MOVE/RENAME ask before
replacing a file. Use `HELP` or `HELP UNDELETE` for details.

Quote paths with spaces: `COPY "/DOCS/My file.txt" "/TEMP/Other file.txt"`.
Both slash styles, absolute C: paths, relative paths, . and .. work. Filenames
allow 127 UTF-8 bytes; full paths allow 1023. Names preserve case; ASCII name
matching ignores case. No 8.3 restriction. Control characters and
`/ \ : " * ? < > |`, trailing spaces/dots and . / .. names are disallowed.

## Upgrade and rollback

Phase 3 disks upgrade in place on their first metadata change. Live file contents
stay in place. The launcher has already backed up the disk before this happens.
**After upgrade, Phase 3 kernels refuse the disk.** To return to Phase 3, close
MOKIE, use `bash restore-disk.sh` to restore the pre-upgrade backup, and use the
included `backups/MOKIE64-Phase3.zip`. No manual disk repair is needed.

`bash reset-disk.sh` and `bash restore-disk.sh` ask first and preserve verified
safety copies. Ordinary launching never resets the disk. `bash rollback.sh`
selects a previous local build; it does not undo a disk-format upgrade.

FAT32 read-only exchange is included; FAT32 writing is a later milestone. The default app folders do not contain applications
yet. See TEST-RESULTS.md and docs/KNOWN-ISSUES.md for tested scope and limitations.
