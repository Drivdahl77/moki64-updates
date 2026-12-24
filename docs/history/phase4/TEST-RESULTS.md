# Phase 4 test results — 16 November 2026

**Phase 4 recovery gate: PASS.** A normal guest DELETE, complete QEMU power-off,
multiple cold boots, UNDELETE listing and restore passed with disk-resident
recovery metadata. An independent host export matched every byte of the restored
17,013-byte file. No host clock or personal data disk was changed.

## Executed and passed

- Host framebuffer validation and physical-page allocator boundary/exhaustion tests.
- Two independent kernel builds and UEFI boots: HELP, VER, CLS, MEM, Shift,
  mixed case, punctuation, Backspace, input overflow, scrolling and stable memory.
- Divide-error, page-fault and missing-framebuffer safe fault handling.
- JoeFS nested directories, long/UTF-8 names, binary file read/write/append/truncate,
  copy/move/rename, overwrite confirmation/cancellation and name/path errors.
- 232 original interrupted-write/flush and torn-block cases, disk exhaustion,
  directory-catalog exhaustion, metadata corruption/fallback and disk I/O failures.
- 192 protected-delete/restore/expiration/purge interrupted-write and torn-block
  cases; 44 additional interrupted/torn Phase 3 upgrade cases.
- Host recovery on simulated day 1, day 9 and one second before ten days; exact
  ten-day expiration; invalid/backwards clocks, unchanged existing retention
  deadlines, occupied destinations, missing parents and full recovery catalog.
- Full-disk restore without copying protected data; protected extents excluded from
  allocation. Permanent purge verified zero bytes over its entire old extent.
- Guest Phase 3 file-command regression: known 9,005-byte files exported unchanged
  after multiple cold boots; COPY/MOVE/RENAME overwrite and cancel paths passed.
- Guest protected recovery: clean shutdown/restart at day 1, day 9 and near day 10,
  restoration after four previous full power-offs, and 17,013 exact bytes verified.
- Guest post-ten-day cleanup and invalid/backwards RTC behavior using separate
  disposable VM disks and guest-only clocks. Recovery remained byte-identical
  after restoring under invalid/backwards clock readings.
- Guest ambiguous-name ID selection and safe alternative restore destination;
  occupied file stayed intact. Confirmed/cancelled /P bypassed the catalog and
  left an independently exported neighboring file unchanged.
- Actual Phase 3 archive's filesystem implementation created a binary-file disk;
  Phase 4 upgraded it in the guest, protected-deleted it, powered off, rebooted,
  restored and exported all 17,013 bytes unchanged. The old Phase 3 implementation
  refused the upgraded disk and did not mutate it.
- Injected guest ATA write failure stopped writes with unchanged disk bytes;
  unknown/corrupt disks remained unchanged; valid older metadata fallback mounted.
- Launcher data-preservation, verified backup/restore, reset safety copies, backup
  checksum rejection, rotation and concurrent-session exclusion.
- Final release ISO manifest/checksums, boot/version, protected listing, restore,
  clean power-off and independent exact-byte export.

Evidence is under docs/evidence/, including serial logs, host test output,
full-suite.log, recovery-host.log, upgrade-summary.txt and release-smoke.log.

Tests ran with GCC/G++ 14.2, GNU ld 2.44, QEMU 10.0.13 (TCG/q35), OVMF UEFI,
and xorriso 1.5.6 in the build workspace. Linux launchers use their usual locally
installed tools; no testing-only dependency paths are included in them.

## Limits of these results

Simulated block errors/torn writes and QEMU shutdowns do not certify arbitrary
physical-drive or host power failures. Metadata CRCs do not checksum file data.
FAT32, real USB/media installation, a graphical desktop and bundled applications
are not implemented or claimed tested. See docs/KNOWN-ISSUES.md for remaining limits.
