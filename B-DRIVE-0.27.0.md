# Drive B: can be written (MOKI 64 0.27.0)

Drive B: (the FAT32 exchange disk) is no longer read-only. MOKI 64 can now save, copy, rename,
move and delete files and folders on it, and the disk stays readable by Windows, macOS and
Linux: long names are written with matching 8.3 short names, and both copies of the FAT are
kept identical.

## Your B: disk

`run.sh` now attaches your own exchange disk, `exchange.img` in MOKI 64's data folder
(`~/MOKIE64-GUI-Phase1-data/exchange.img`, or the folder in `MOKIE64_GUI_DATA_DIR`), and keeps
what you write to it. The first start makes it from the packaged test disk. Before 0.27.0
`run.sh` attached the packaged test disk and threw changes away; `bash run.sh --exchange-template`
still does that.

To move files between B: and your computer, close MOKI 64 first, then:

- Linux: `sudo mount -o loop ~/MOKIE64-GUI-Phase1-data/exchange.img /mnt` (and `sudo umount /mnt`),
  or with mtools: `mcopy -i ~/MOKIE64-GUI-Phase1-data/exchange.img ::LETTER.TUI .`
- macOS: `hdiutil attach -imagekey diskimage-class=CRawDiskImage ~/MOKIE64-GUI-Phase1-data/exchange.img`
- Windows (WSL): mount it from WSL as on Linux.

Never open the image on the computer while MOKI 64 is running: two systems writing one disk
corrupts it.

## Where you can write to B:

- **Console:** `COPY C:\DOCS\LETTER.TUI B:\`, `COPY *.TUI B:\LETTERS`, `MOVE B:\OLD.TXT C:\DOCS`,
  `REN B:\A.TXT B.TXT`, `DELETE B:\OLD.TXT`, `DELETE B:\*.BAK`, `MD B:\LETTERS`, `RD B:\EMPTY`,
  `WRITE B:\NOTE.TXT "text"`, `APPEND`, `TOUCH`, `FREE` (real free space now). `DRIVE` says
  "READ AND WRITE".
- **Files:** on B: the right-click menu's Rename, Copy and Delete work, and so does New Folder.
  Double-clicking a Wordsmith document or a sheet on B: opens it.
- **Wordsmith and Bookkeeper:** in Open or Save As, type `B:\` and press Enter to go to drive B:,
  or type a whole path such as `B:\Letters\Smith.TUI`.
- **Ruth:** "save it on drive B", "back up my documents to drive B", "copy budget.bks to drive B".

## Good to know

- **B: has no UNDELETE.** Deleting on B: asks first and is permanent (C: still keeps deleted
  files for UNDELETE).
- A file marked read-only on B: (by another computer) stays read-only.
- Names cannot use `" * / : < > ? \ |` on B:.
- Replacing a file writes the new copy first and frees the old clusters only afterwards, so a
  crash leaves either the old or the new file, not half of one.

## Dates on C:

Drive C: now keeps a created and a modified date for each file saved from 0.27.0 on, in spare
bytes of its directory entries. `DIR` shows them (`DIR /T:C` for created dates, `/O:D` sorts by
date), Files shows them in Details, and Ruth finds documents by them. Older files show no date.
0.26.0 ignores these bytes, so rolling back is safe.

## Tests

- `tests/fat32_write.cpp` writes, replaces, renames, moves and deletes files and folders on a copy
  of the packaged disk; `tests/fat32_check.py` then checks that disk on its own (written apart
  from the writer): matching FAT copies, no lost or shared clusters, sizes matching chains,
  long-name checksums, `..` entries and the free-space count.
- `tests/fat32_stress.cpp` does thousands of random writes, replaces, renames, moves, folders and
  deletes, comparing every file with what it should hold, and the checker runs afterwards.
- `tests/joefs_dates.cpp` checks the C: dates.
- Run them with `sh test-ruth.sh`.
