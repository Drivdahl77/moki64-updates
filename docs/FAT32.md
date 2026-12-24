# Phase 7 ready-made exchange test

Run `bash run-fat32.sh`. It attaches `release/exchange-template.img` to B: using
a temporary overlay. The guest remains read-only. Both TEST.TXT and
"Long filename test.txt" contain known text, also supplied in tests/fixtures.
The regular launcher uses an existing exchange image unchanged; if absent,
it creates one by copying this template. The demo launcher always selects the
fixture so an older empty exchange image cannot hide the test files.

Use DIR B:\, TYPE B:\TEST.TXT, and
COPY B:\TEST.TXT A:\DOCS\TEST.TXT. Quotes surround names containing spaces.
FAT32 destinations are rejected. Import stages and rereads bytes before JoeFS
metadata publication; overwrite requires YES. Shutdown/reboot tests export both
imported files and compare exact bytes with the fixtures.

## Previous reader design

# Phase 6 compatibility and interchange

JoeFS stays on the original 128 MiB master IDE disk. Its on-disk format is unchanged.
C: remains the canonical JoeFS path shown in prompts and recovery records, preserving
Phase 5 compatibility. A: is an alias for C:. B: is the separate FAT32 exchange disk.
Each drive retains its current directory. Absolute B: paths start at its root;
unqualified paths use the selected drive. Use DRIVE to list volumes.

Supported: 512-byte sectors; FAT32 superfloppy or exactly one MBR type 0B/0C
partition; 1 or 2 FATs; power-of-two 1..128-sector clusters; 65,525..262,142
clusters. ATA exchange disk: 64 MiB through 128 GiB with LBA28 and FLUSH support.
The cluster-count bound further limits supported volume sizes. GPT and non-512-byte
logical sectors are rejected. Mirrored FAT links must agree; active-FAT layouts
are respected. FSInfo signatures and hints are validated; hints never allocate data.

Standard 8.3 aliases and validated ASCII VFAT long names are supported, ignoring
ASCII case. Invalid sequence/checksum/UTF-16 or non-ASCII long names fall back to
the short alias. No Unicode case folding. Names up to 255 bytes are readable;
JoeFS imports require valid JoeFS names of at most 127 UTF-8 bytes.
Hidden/system/read-only files can be read; volume labels and deleted entries are
skipped. Permissions and timestamps are not translated. Imported timestamps are
not preserved. No FAT repair, formatting command, UNDELETE, or write operations.

DIR, CD/CHDIR, PWD, TYPE and COPY from B: are supported. FREE on B: reports data
capacity, not a guessed free-space count. TYPE substitutes dots for binary bytes.
COPY preserves every byte, including zero-length files. Destination directories
are accepted; existing files require YES. The whole import is staged in a free
JoeFS extent, flushed and compared against a second FAT32 read before metadata
commit. Failed source reads leave the prior destination entry unchanged. I/O
failures follow JoeFS's existing stop-writes/reboot policy. This does not promise
power-loss atomicity beyond the existing JoeFS snapshot design.

The launcher creates `~/MOKIE64-data/exchange.img` only if absent, using mkfs.fat. It never
reformats an existing image. QEMU attaches it through a disposable snapshot so its
backing bytes remain unchanged, and the FAT32 kernel exposes reads only. Close
QEMU before modifying this image from Linux. Do not edit any image while QEMU or
a host mount has it open. Exchange contents do not use JoeFS ten-day UNDELETE.

## Linux exchange

Run `bash setup.sh` once if dosfstools/mtools are missing. `bash run.sh` creates
the empty exchange image on the first launch. Close QEMU, then from JoeOS64:

```sh
mcopy -i ~/MOKIE64-data/exchange.img notes.txt ::
```

Launch again, then inside MOKIE:

```
B:
DIR
COPY notes.txt A:\DOCS\notes.txt
A:
TYPE /DOCS/notes.txt
```

For long names, quote the full path. Linux mtools reads or writes the image without
root or host mounting. Export from JoeFS to FAT32 and FAT32 CREATE/DELETE/REN/MKDIR
are deferred. Full-volume and interrupted FAT32 write tests are not applicable
because no FAT32 writes are provided. JoeFS retains its existing COPY/MOVE,
protected deletion, verified permanent zero fill, and CHECKDISK/FREE behavior.

## Command recall

Up/Down recalls the newest 16 submitted commands. They persist in
C:\SYSTEM\HISTORY.TXT after each command and before SHUTDOWN. Consecutive duplicates
are omitted. A failure to save is reported; commands still run normally. History
uses normal JoeFS space and writes, so otherwise read-only shell sessions now
update this one system file. Do not edit it while the shell is running. No
automatic execution of history occurs. The prompt continues to show C: for JoeFS.
