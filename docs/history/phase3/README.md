# MOKIE 64 — Phase 3

Persistent hard-disk storage is here. Keep using the **JoeOS64** folder and the
same launcher as before.

## Start

Open a terminal in the extracted **JoeOS64** folder and run:

```sh
bash run.sh
```

The supplied boot image is ready; no source merging or rebuilding is needed.
If a required Linux package is missing, run `bash setup.sh` once and try again.
This is for an x86-64 Linux computer with QEMU and OVMF, including your Lenovo.

Your 128 MiB data disk is created automatically with the standard folders.
Files stay in **MOKIE64-data** in your Linux home folder when you close QEMU,
restart, or extract a newer ZIP. A verified backup is made before each launch.

## Try it

Type these inside MOKIE 64, one line at a time:

```
DIR
CD DOCS
WRITE hello.txt "Hello Joe"
TYPE hello.txt
MKDIR Examples
COPY hello.txt Examples
DIR Examples
FREE
```

Use `HELP` or `HELP COPY` for more. `CD ..` goes up a folder; `CD C:\` returns
to the root. Use quotes around filenames containing spaces. Type `SHUTDOWN`
to flush the disk and close the emulator. Closing its window also works.

Default folders: SYSTEM, BIN, DOCS\TUEY, DOCS\BUBBA, BASIC, GAMES, TEMP.
These folders do not yet contain working applications.

## What works

DIR, CD/CHDIR, PWD, MD/MKDIR, RD/RMDIR, TYPE, COPY, MOVE, REN/RENAME,
DELETE, FREE, TOUCH, WRITE, APPEND, TRUNCATE, CHECKDISK, SHUTDOWN and HELP.
The Phase 2 VER, CLS, MEM, keyboard, screen and CPU/memory checks remain.
Files can cross sector and allocation-block boundaries; nested directories and
long filenames work. COPY/MOVE ask before overwriting a file.

**Phase 3 DELETE is permanent and asks for YES. UNDELETE comes in Phase 4.**
FAT32 exchange comes in Phase 5. They are not included in this ZIP.
This is a tested QEMU prototype; physical-hardware installation is not ready.

## Backup and restore

With MOKIE closed, use `bash restore-disk.sh` to choose a verified backup.
To start a fresh disk, use `bash reset-disk.sh`. Both ask first and preserve a
verified copy of the current disk. Ordinary launching never resets your disk.
The backups are in **MOKIE64-data/backups** in your Linux home folder.

## For development

`bash build.sh` builds a fresh boot image; `bash test.sh` runs the full tests
on disposable images. Tests never use your personal data disk.
`bash rollback.sh` selects the previous local build without changing data.
The original Phase 2 archive is included in backups/ for a full source rollback.

See TEST-RESULTS.md for results and limits, docs/STORAGE-DESIGN.md for the format,
and docs/KNOWN-ISSUES.md for current limitations. Source and reproducible image
creation are included; `tools/storage_tool.cpp` builds the empty disk template.
