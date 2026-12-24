# Current limits

- QEMU/q35/UEFI/legacy ISA IDE prototype; no physical-machine installation.
- Fixed 128 MiB whole-disk JoeFS; no partitions, USB, AHCI, NVMe or FAT32.
- 256 live records including root, plus eight durable protected-deletion records.
  A full recovery catalog refuses DELETE without changing the live file.
- Contiguous extents and copy-on-write require spare contiguous space for writes.
- Recovery supports files only. RMDIR accepts empty directories; no recursive delete.
- Clock is UTC CMOS RTC, accepted for years 2020..2099. Invalid/backwards values
  retain protection. A wrongly advanced valid RTC can expire data; no trusted clock.
- Expiry is checked by UNDELETE or normal DELETE, not by a background timer.
  Fallback snapshots may temporarily hold expired allocations until the next commit.
- Permanent /P can be interrupted after logical removal and before complete zero
  verification. It is not secure erasure. Confirmed overwrite is not protected delete.
- Metadata CRCs do not checksum file data or certify all physical power-loss behavior.
  A damaged newest bank can roll back the last operation through the fallback bank.
- ASCII keyboard/font and case folding; names permit 127 UTF-8 bytes, paths 1023.
- No wildcard commands, recursive COPY, command history or app loader/desktop yet.
- HELP lists implemented commands; BASIC/TUEY/Bubba applications are not included.
- Upgraded disks cannot be used by Phase 3. Restore a pre-upgrade disk backup for
  downgrade. The launcher makes verified backups automatically before each launch.
- Five routine launch backups are retained; reset/restore safety copies are retained.
  Each requires 128 MiB host space; launch stops if a backup fails.
