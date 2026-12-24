# MOKIE 64 architecture

Limine UEFI boots the freestanding x86-64 C++ kernel. Existing framebuffer console,
keyboard, exception diagnostics and physical-page allocator remain. ISA IDE ATA PIO
provides bounded 4096-byte disk I/O and flushes. The shared include/joefs64.hpp
implements checksummed alternate metadata snapshots and copy-on-write file extents;
kernel/storage_shell.inc connects the file/recovery commands and UTC CMOS clock.
Host tools and tests use the same filesystem with in-memory or image-file devices.
The Linux launcher keeps the persistent disk outside release folders and takes a
verified backup before boot. See STORAGE-DESIGN.md for format and crash behavior.
