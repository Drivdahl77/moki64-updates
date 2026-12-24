# JoeFS 64 v1 — Phase 3

This is a new native filesystem, distinct from floppy JoeFS. It uses a whole
128 MiB image with no MBR or GPT. Do not write it onto a physical disk.
The interface uses 64-bit sizes and offsets; this prototype enforces the size
below, rather than claiming larger-device support.

## Inspection of the supplied Phase 2 base

The supplied archive contains a UEFI Limine boot, validated framebuffer and
ACPI RSDP, private GDT/IDT/TSS/IST, polled i8042 keyboard, scrolling console,
HELP/VER/CLS/MEM shell, and a tested physical page allocator. It contains no
block driver or filesystem. The original host tests and five guest boots
passed before changes (see history/phase2/evidence). No prerequisite was missing.

## Disk interface

QEMU stays on q35 with its original AHCI CD-ROM and UEFI boot. A separate
`isa-ide` controller exposes the data disk at legacy ports 0x1F0/0x3F6.
The kernel uses ATA IDENTIFY, LBA28 PIO READ/WRITE and FLUSH CACHE, with bounded
polling, error/timeout detection, and interrupts disabled on the controller.
Only a 262144-sector disk advertising LBA and FLUSH support is accepted.
The selected QEMU drive uses raw format and cache=writethrough; explicit guest
flushes are still issued. There is no host filesystem service inside the guest.
This is an emulator prototype, not tested physical ATA/AHCI/NVMe support.

## Layout (little endian, 512-byte sectors, 4096-byte allocation blocks)

| Allocation blocks | Contents |
| --- | --- |
| 0, 1 | Main and backup superblocks, each 4096 bytes |
| 2–17 | Metadata bank A, 65536 bytes |
| 18–33 | Metadata bank B, 65536 bytes |
| 34–32767 | File data, one contiguous extent per nonempty file |

The superblock contains magic, version=1, block count, block size, feature
flags=0, CRC32, and zero padding. Unsupported versions/features are refused.
Each metadata bank contains a 4096-byte header (magic, generation, CRC32,
version, zero padding), 256 fixed 192-byte records, and 12288 reserved bytes.
The CRC32 covers the entire bank with its checksum field set to zero.
All offsets are defined by the structs and static assertions in joefs64.hpp.

Each record stores kind (free/file/directory), parent index, 64-bit logical size,
64-bit starting block and block count, a 128-byte NUL-terminated name field,
and 32 reserved bytes. Root occupies record zero: 255 additional files and
folders can coexist. Empty files/directories allocate no data blocks. Capacity
is reported as an error rather than overwriting another record. Current metadata
is completely resident in RAM; allocation is reconstructed from checked records.

Names preserve their original bytes: 1–127 bytes of valid UTF-8; ASCII letters
compare without case; non-ASCII bytes compare exactly (no Unicode normalization
or case folding). Slashes, colon, quotes, wildcards, angle brackets, pipe,
control characters, trailing spaces/dots, and invalid UTF-8 are refused. Names
`.` and `..` are reserved. Full canonical paths are limited to 1023 UTF-8 bytes.
The ASCII keyboard/font does not provide Unicode text entry or glyph rendering;
the filesystem API accepts UTF-8 and its tests include Unicode names.
Both path separators, absolute C:\ or / paths, relative paths, . and .. work.
`C:foo` is defined as root-relative, not DOS's remembered per-drive directory.

## Commit and recovery invariants

1. Never overwrite file data referenced by either currently valid snapshot.
2. Allocate a fresh contiguous extent for the whole replacement/copy, write data,
   then flush. Gaps and allocation tails are zero-filled.
3. Write the inactive bank's 15 payload blocks, then flush.
4. Write its checksum-bearing header last, then flush and read back all metadata.
5. Publish that bank in memory only after success. Never touch the active bank.
6. Any I/O failure freezes filesystem access until a restart. No retry allocation
   can accidentally reuse the uncertain transaction's blocks.

Mount reads both superblocks and banks, checks CRCs and structural invariants
(parent trees/cycles, UTF-8/name collisions, file bounds, sizes and allocation
ownership), and selects the newest valid generation. One valid bank can recover
from a damaged/incomplete other bank. Both invalid banks are refused without
writes. A read I/O error is refused rather than mistaken for a missing bank.
No journal replay or metadata repair occurs. This alternate-root COW scheme is
the Phase 3 transaction mechanism; journaling is not claimed.

Blocks held only by the previous snapshot remain reserved until a later
successful transaction drops that reference. FREE distinguishes live allocation,
metadata, fallback-held blocks, and available blocks. COW and contiguous extents
can refuse a write even when free space exceeds the new file size: an entire
fresh extent is needed. There is no defragmentation or extent list in v1.

The driver cannot make promises beyond the emulator, OS and storage device's
flush behavior. Metadata CRCs detect corruption; file data has no stored checksum
and CRC32 is not collision-proof. Tests simulate failed writes/flushes and torn
blocks; they do not establish physical power-loss certification. Automatic
verified host backups provide another recovery path.

## File API and shell

File operations are synchronous and durable at each successful mutation.
The API provides create, open, offset read/write, append, truncate, close,
copy, rename/move, and remove. Open handles become stale after an unrelated
metadata transaction and must be reopened; this single-task shell does not
retain handles across commands. close invalidates the handle; no dirty data is
waiting for close. Data and metadata are committed before success is returned.

COPY is for files; MOVE can relocate a file or directory. Directories cannot be
moved into their own descendants. REN stays in the same directory. COPY/MOVE
may target a directory, in which case the source basename is appended.
Overwriting a destination directory is refused. RD refuses nonempty directories
and the current directory. There are no wildcards or recursive directory copies.
WRITE creates/replaces exact text with no implicit newline; APPEND adds exact
text; TRUNCATE grows with zero bytes or confirms before shrinking. Text commands
operate on one quoted argument per text/path. TYPE displays control/binary bytes
as dots; byte-exact validation uses the file API and independent host exports.

Phase 3 DELETE removes a file permanently after explicit YES confirmation. It
does not zero its blocks or offer UNDELETE. Phase 4 must add ten-day protection,
timestamps, retention/catalog rules and DELETE /P; HELP states the current limit.
FAT32 is reserved for Phase 5. Neither phase is represented as already working.

## Formatting, upgrades and rollback

The launcher copies a checked, preformatted template only when disk.img does not
exist, and otherwise preserves it. The fixed default location is ~/MOKIE64-data,
independent of ZIP version or extraction folder. A session lock prevents two
launchers from sharing it. Every launch makes a byte-verified backup; five routine
launch copies are retained. Safety copies before reset/restore are retained.
An optional MOKIE64_DATA_DIR environment setting selects another data folder.

Guest FORMAT YES scans the entire disk and formats only an all-zero disk after
confirmation. Nonblank/unknown/corrupt disks are never reformatted. The host
reset-disk.sh command confirms, backs up, verifies and atomically replaces the
image with the template. restore-disk.sh verifies the selected backup's checksum
and backs up the current disk before replacement. Neither tool touches a system
disk. Filesystem format migrations are not implemented or silently attempted.
The original Phase 2 ZIP remains in backups/ for source/boot rollback; it does
not mount or modify the Phase 3 data disk. build.sh retains previous artifacts;
rollback.sh selects the previous same-format build and does not restore data.

## Later phases and hardware roadmap

Complete Phase 4 with a protected recovery catalog, reliable clock handling,
permanent-delete policy, and broader crash-consistency verification before adding
FAT32. Phase 5 first parses a separate FAT32 exchange image read-only, validates
chains and LFNs, then enables writes only after corruption tests and Linux
byte-for-byte interchange checks. No FAT32 parser is included in this release.

For physical hardware: retain a block-device abstraction, add PCI enumeration
and AHCI/NVMe or tested ATA drivers; honor their flush/barrier semantics; define
GPT partitions rather than using this whole-disk prototype. Retain UEFI boot;
BIOS boot would need a separate tested loader. Add detection, hardware-specific
keyboard/display support, recovery boot media, explicit disk selection and a
backup-first installer. None is implied by a QEMU boot.

Reference: QEMU's drive/cache and device options are documented at
https://www.qemu.org/docs/master/system/invocation.html . ATA opcodes correspond
to the Linux ATA definitions in https://github.com/torvalds/linux/blob/master/include/linux/ata.h .
