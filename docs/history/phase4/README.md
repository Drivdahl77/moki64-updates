# MOKIE 64 — Phase 4

File recovery now survives shutdown and restart. Keep the **JoeOS64** folder and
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

FAT32 is a later milestone. The default app folders do not contain applications
yet. See TEST-RESULTS.md and docs/KNOWN-ISSUES.md for tested scope and limitations.
