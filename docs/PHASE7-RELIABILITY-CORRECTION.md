# Phase 7 reliability correction — 16 November 2026

Status: source implemented, kernel compiled/linked, rebuilt ISO checked. Full QEMU boot/restart and guest latency measurements remain unverified in this environment because QEMU/OVMF are unavailable. Earlier reports in this archive describe earlier builds.

## Findings and changes

The supplied parser accepted WRITE filename "text", whereas the work order specifies WRITE FILE filename "text". Both forms now work. This mismatch is demonstrated in code; it does not establish the cause of Joe's earlier truncated text or missing JOE.TXT. No punctuation delimiter was found in the supplied parser.

New file writes previously committed an empty directory entry before attempting a separate content transaction. A subsequent failure could leave an empty file. WRITE/APPEND now stage data, compare readback bytes, flush data, then publish a single checksummed metadata snapshot. Existing files remain intact until publication. Errors do not print OK. As with the existing filesystem, an I/O failure after metadata publication can leave a complete new version visible after remount even though the operation reported failure; the caller cannot safely claim success in that uncertain state.

Quoted tokens now accept doubled quotes as an embedded quote. Backslashes stay literal for paths. Empty quoted text writes zero bytes. Unmatched quotes and trailing junk after a quote are rejected. The entire command remains limited to 1023 characters. Text beginning A: is no longer altered by the shell's legacy drive-alias normalization. Existing confirmation is preserved.

History really saves after eight distinct new commands, five idle seconds, and shutdown. Each commit synchronously writes 16 metadata blocks, flushes twice, and reads 16 blocks back; ATA transfers each block as eight separate PIO sectors. This is a candidate for periodic lag, not a measured diagnosis. No speculative batching or durability change was made.

PERF toggles optional serial diagnostics. Command records include TSC cycles, block read/write/flush counts and cycle totals, polling counts, and timeout counts. History commits log their own TSC duration. Normal console output stays quiet. TSC cycles are not milliseconds and must not be compared across hosts without calibration. Timing ends before the shell's subsequent batch-history flush, so inspect the separate history record. Shutdown does not return to log its command scope.

## Validation actually performed

- Kernel compiled with production warning/error and freestanding options, then linked successfully.
- Rebuilt release ISO contains the exact newly linked kernel and retains the original EFI boot catalog. ISO assembled by updating the supplied image with pycdlib; a boot test remains necessary.
- Actual storage-shell host harness: both WRITE syntaxes; exact DIR/TYPE; declined and approved overwrite; doubled quotes; empty text; rejection of unmatched quote; literal A: payload; subdirectory navigation and remount.
- New filesystem test: complete sentence, repeated spaces, punctuation, quotes, 900-byte content, empty files, overwrite/append, remount, and 48 injected data/metadata write/flush failures. No partially populated new file was published.
- Existing storage suite: file API, binary copy/move, nested paths, corruption handling, disk/catalog exhaustion, and 232 interrupted/torn cases passed.
- Existing recovery suite: persistent recovery, retention, 192 interruption cases, purge, 44 interrupted upgrades, full disk restore passed.
- Existing reliability suite: accounting, 16 corruption fixtures, 120 interrupted overwrite cases passed.
- Existing history suite: 8-command and idle flush, reload/rollover, failed-save preservation, full serialization passed.
- FAT32 reader compiled and mounted the unchanged exchange-template image. Its first invocation omitted required arguments and was rerun correctly; no FAT32 behavior was changed.

Not performed: real keyboard/framebuffer/UEFI boot, full shutdown/restart, guest I/O timings, before/after typical/max/outlier latency. No numeric guest latency or claim of fixing the lag is made. scripts/write_reliability_acceptance.py provides the QEMU write/restart/history/timing workload for an environment with the normal project dependencies; this new VM script has not been executed here.

## Changed files

kernel/storage_shell.inc; kernel/main.cpp; kernel/history.inc; include/arguments.hpp; include/joefs64.hpp; include/ata.hpp; include/perf.hpp; tests/history.cpp; tests/write_reliability.cpp; tests/shell_write.cpp; scripts/write_reliability_acceptance.py; release/kernel.elf, release/joe64.iso, release/manifest.json; current delivery notes.

No disk format, drive attachment, launcher or history durability policy changes. C: remains JoeFS and B: remains FAT32. Existing A: compatibility aliases from the supplied base are retained, with no additional drive access. Original floppy Joe OS stays separate. Moki mascot and slogan graphics remain reserved for a future graphics phase.
