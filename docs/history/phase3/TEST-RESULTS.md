# Phase 3 verification — November 16, 2026

Target: x86-64 Linux, GCC 14.2, QEMU 10.0.13 (TCG), OVMF UEFI, q35,
2 GiB RAM, separate raw 128 MiB legacy IDE disk. Physical hardware was not tested.

## Results

| Check | Result |
| --- | --- |
| Supplied Phase 2 rebuilt and booted before changes | PASS |
| Original framebuffer/range and page allocator host checks | PASS |
| Phase 3 keyboard, Shift, Backspace, overflow, scrolling, CLS, HELP, VER, MEM | PASS |
| Two independent Phase 3 rebuilds and normal boots | PASS |
| Divide error, page fault and missing-framebuffer diagnostic boots | PASS |
| Native file API: binary read/write, append, truncate, close, reopen | PASS |
| Nested paths, 127-byte names, UTF-8 validation, case collisions and invalid input | PASS |
| Full-path limits and refusal of an overlong moved subtree | PASS |
| Byte-exact copy, move, rename and confirmed overwrite | PASS |
| 232 failed write/flush and torn-block cases over six mutation types | PASS |
| Metadata CRC fallback and structurally invalid/cyclic/overlapping metadata rejection | PASS |
| Full data allocation and full directory catalog preserve existing files | PASS |
| Real guest shell operations and confirmation acceptance/cancellation | PASS |
| 9005-byte files exported independently and matched across three boots | PASS |
| Guest SHUTDOWN flushes and QEMU exits successfully | PASS |
| QEMU-injected ATA write error freezes writes; image remains unchanged | PASS |
| Unknown formats and both-corrupt banks refused without changing image | PASS |
| Guest selects older valid metadata after latest bank checksum is damaged | PASS |
| Existing-image preservation, verified backup/reset/restore and corrupt-backup refusal | PASS |
| Session lock and five-copy routine backup rotation | PASS |
| Default filesystem template reproduced byte-for-byte from source | PASS |

The host fault model interrupts each write/flush boundary, with both no-write
and 512-byte torn-write failure modes. A transaction recovers to the complete
old or complete new state. This is bounded fault testing, not a claim of
hardware power-loss certification or exhaustive storage reordering coverage.
Metadata CRCs are not file-data checksums. Recovery can select the previous
committed snapshot, so the latest operation may be absent after damaged metadata.

## Reproduce

Run `bash test.sh` in JoeOS64. All guest tests use disposable images in build/;
they never attach ~/MOKIE64-data/disk.img. See docs/evidence/ for serial logs,
screenshots and summaries. Original Phase 2 baseline results are preserved in
docs/history/phase2/. The Phase 2 source archive is in backups/.

To reproduce the empty filesystem template, run `python3 scripts/make-template.py`.
It compares the generated image to the included one and refuses a differing
existing template. Build and launch remain `bash build.sh` and `bash run.sh`.

## Joe's quick check

1. Start with `bash run.sh`. Expect **VERSION 0.3.0 - PHASE 3** and a **C:\>** prompt.
2. Type `WRITE hello.txt "Hello Joe"`, then `TYPE hello.txt`. Expect **Hello Joe**.
3. Type `SHUTDOWN`, start again, and `TYPE hello.txt`. Expect the same text.
4. Type `DIR` and `FREE` for directories and disk usage.

UNDELETE, protected deletion, FAT32 and physical installation are not included.
