# Phase 7 additions

Batched/idle/shutdown history saves, bulk history load, Left/Right/Home/End,
Backspace/Delete, Insert toggle, Escape, wrapped redraw, unfinished-draft recall,
tab-aligned DIR, and ABOUT/VER with the official slogan. Ready-made FAT32
TEST.TXT and long-filename text fixtures, normal and demo launchers, and automated
exact-byte import/reboot checks. No filesystem format change. Abrupt exits can
lose the unsaved history batch; SHUTDOWN saves it.

# Phase 6 additions

FAT32 B: read-only DIR/CD/PWD/TYPE and COPY into JoeFS; fragmented, binary, empty
files; 8.3 plus ASCII VFAT names; single MBR FAT32 partition or superfloppy.
A: aliases C:. DRIVE lists volumes. DEL aliases DELETE. Up/Down history persists
for 16 commands. FAT32 writes are deferred. See FAT32.md.

# Phase 5

64-bit UEFI boot, graphical text console, physical-page allocator and diagnostics;
persistent 128 MiB JoeFS with nested directories and long names; ten-day durable
UNDELETE with eight protected records; configurable future retention; file APIs
and safe COPY/MOVE/REN; explicit overwrite confirmations; disjoint FREE storage
accounting; detailed read-only CHECKDISK including recovery integrity; automatic
verified host backups, reset/restore helpers and clean guest SHUTDOWN.

See README.md for commands, storage policy and compatibility. No desktop, FAT32 writing
interchange, application loader or bundled BASIC/TUEY/Bubba is included yet.
