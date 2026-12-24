# JoeFS 64 Phase 5 disk format and transactions

The Phase 3 disk geometry is unchanged: fixed 128 MiB, 4096-byte blocks, two
superblocks at blocks 0/1, two 64 KiB metadata banks at blocks 2..17 and 18..33,
file extents beginning at block 34. There are 256 live records including root.
Each file owns one contiguous extent; file writes/copies use fresh allocations.
Long names and paths retain the Phase 3 limits and ASCII case folding.

## Compatible upgrade, incompatible downgrade

The superblock remains version 1, with feature bit 0 now meaning protected-recovery
metadata. Both guarded superblocks are written and flushed BEFORE the first
version-2 bank is published. Phase 3 rejects that feature; it cannot mistakenly
select an older bank and discard recovery state. Phase 4 accepts feature values
0 or 1 and bank versions 1 or 2. A v1 bank has no recovery records; its formerly
reserved bytes are initialized on the first commit. No live file extents move
as part of conversion. An interrupted upgrade leaves mountable old or new state.
The launcher takes a verified pre-launch disk backup for rollback.

The v2 bank header adds uint64 retention-days and last-observed UTC clock fields
at offsets 24 and 32. The header stays 4096 bytes. The 256 192-byte live entries
remain at their old offsets. Eight 1232-byte recovery records occupy the formerly
reserved tail beginning at offset 53248. Each record contains a full Entry,
1024-byte original-path buffer, deletion seconds and expiration seconds (uint64).
The remaining 2432 tail bytes are reserved. Struct sizes are statically checked.
All fields are little endian; bank CRC32 covers the entire 65536 bytes.

## Allocation and recovery invariants

A normal delete removes the live Entry and adds the recovery record in ONE
metadata transaction. The original file extent is never written. Recovery
metadata includes the original filename/path, exact length and extent ownership.
The allocator marks both valid banks' live and protected extents, including the
fallback bank, so an extent cannot be reused while either valid snapshot needs
it. Each snapshot validates all live/protected bounds, sizes and nonoverlap.

Restore transfers the protected extent to a live record and removes its recovery
record in one transaction. No data copy or free data space is needed, including
on a full disk. A live-record slot and existing destination directory are needed.
Conflicts never overwrite: the user selects an ID or supplies another destination.
Original paths are immutable even if their former directory is moved or removed.
Directory deletion/recovery is explicitly unsupported; RMDIR accepts empty trees
one directory at a time.

## Commit and interruption behavior

Each transaction writes the inactive bank's payload, flushes it, publishes its
header/generation/CRC, flushes again, then reads back and compares every byte.
The old active bank remains untouched. A failed I/O freezes writes until restart.
Mount chooses the newest valid bank; a damaged newest bank falls back to the
previous valid snapshot, potentially rolling back the most recent operation.
Both valid snapshots' extents remain reserved until superseded. Cleanup can
therefore leave expired extents fallback-held until another successful transaction.

COPY and content updates flush fresh file data before publishing references.
MOVE/RENAME and directory changes publish one bank transaction. Protected delete,
restore and expiration use the same transaction mechanism. A failed/full catalog
never silently switches to permanent deletion. Overwriting a file via COPY/MOVE/
RENAME is confirmed and is not itself a protected DELETE.

Permanent DELETE /P first publishes removal to BOTH snapshots, then zeros,
flushes and reads back the old extent before reporting success. This order avoids
zeroing a file that a surviving snapshot still calls live. A crash between removal
and verification leaves a permanently removed file with potentially uncleared
bytes; it does not promise secure erasure or recovery. There is no intervening
allocation or concurrent writer during zero fill. Unrelated allocations are not
touched. Hardware must honor flush ordering; arbitrary media/data corruption is
not covered by metadata CRCs, nor are physical drives/host power failures certified.

## Time and reclamation

CMOS RTC is read twice with update-in-progress checks. BCD/binary and 12/24-hour
modes are handled; invalid dates and years outside 2020..2099 are rejected. RTC
values are interpreted as UTC and stored as Unix seconds, independent of uptime.
Retention defaults to 10 * 86400 seconds, expiring at or after the exact deadline.
RETENTION accepts 1..3650 days and affects only future deletions.

UNDELETE and normal DELETE run lazy cleanup. A valid observed clock is persisted
as a high-water mark; invalid/backwards readings never reclaim data. A new protected
delete with such a reading fails intact; restore remains possible. Clock corrections
far into the future can expire records: this is RTC trust, not a tamper-proof clock.
Cleanup removes expired records transactionally. No data writes occur until an
unreferenced extent is later allocated. Cleanup failure preserves the prior valid
snapshot and reports an error. Recovery capacity is eight records independent
of the live directory catalog. UTF-8 names store correctly, but the keyboard/font
currently support ASCII display/input only.

## Phase 5 validation and accounting

Phase 5 keeps every Phase 4 structure size, offset, version and feature bit.
The included original Phase 4 header/tool fixtures seed a genuine prior-format
image with live bytes and a protected record for cold-boot compatibility tests.
No migration is required from Phase 4. Existing valid paths, recovery deadlines
and RETENTION settings remain unchanged.

Recovery validation additionally checks every canonical original-path component,
leaf/name agreement, positive deletion time, deletion not beyond the stored
clock high-water mark, strictly later expiry and an interval no greater than
3650 days. Parent entry IDs in recovery are historical and are not used to find
restoration destinations; the saved path controls restoration. Missing paths
require an explicit alternative destination.

FREE uses disjoint categories with this priority: reserved metadata, current live
file allocation, current protected allocation, allocation needed only by another
valid snapshot, then unused blocks. Current live/protected extents are already
validated nonoverlapping. Both snapshots can refer to the same extent, but it is
counted once. Logical byte totals are informational and are not added again to
the allocation sum. The allocator independently marks the union of both valid
snapshots, and tests compare its free count with FREE's available category.

CHECKDISK mounts a separate inspection instance by reading disk bytes only. It
reports validity for both superblocks and the first validation error for each
metadata bank. Entry IDs are zero-based internal indices; recovery IDs are
one-based shell IDs. Related values identify another entry or the conflicting
block depending on the error. This is a bounded first-error report, not a claim
to enumerate all defects in an invalid copy. Unknown superblocks stop metadata
interpretation. Normal mount still chooses a valid fallback without writing.

There is no separate journal: the existing copy-on-write data and alternate
metadata snapshots supply transaction publication. No automatic repair is
provided because choosing between damaged user-data ownership claims is unsafe.
The failure model tested covers individual write/flush failures and a 512-byte
torn metadata write; it does not simulate every possible controller reorder or
certify physical power-loss durability. Hardware/host flush compliance remains
an explicit assumption.

## Phase 6 FAT32 adapter

The JoeFS format above is unchanged. The common bounded ATA sector layer now
selects master (JoeFS) or slave (FAT32). JoeFS retains its 4 KiB adapter; FAT32
uses 512-byte sector reads. FAT32 exposes no write callback. See FAT32.md for
validation rules, name limitations, chain bounds, partition support, and staged,
verified imports. The launcher attaches a separate disposable snapshot over the
exchange image. Shell history is an ordinary JoeFS file, not a format revision.

## Phase 7 history scheduling

The SYSTEM/HISTORY.TXT format and JoeFS metadata format are unchanged. History
loads with one bounded logical read (up to 16 KiB) instead of one device read per
character. The in-memory 16-entry buffer preserves existing duplicate handling.
New commands mark it dirty; eight new entries trigger a save. The polling shell
checks RTC after a bounded group of idle polls and saves after five idle seconds.
Key activity resets that idle deadline. Invalid RTC leaves count/shutdown saves
available. Prompt redraw, cursor navigation and typing never write files.
SHUTDOWN saves history first and refuses poweroff if that save fails. Writes use
the existing staged extents and checksummed alternating snapshot commit. Abrupt
exit may lose the current unsaved batch; it does not change protected-delete
retention, metadata geometry or recovery records.
