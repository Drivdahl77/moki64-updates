# Current limits

- QEMU/q35/UEFI/legacy ISA IDE only; no physical-machine installation support.
- Fixed 128 MiB whole-disk prototype; no GPT/MBR, USB, AHCI, NVMe or FAT32 data driver.
- 256 records including root (255 additional files and folders combined).
- One contiguous data extent per file; updates require room for a full COW copy.
  Fragmentation or insufficient spare space can refuse writes before the disk is full.
- UTF-8 storage works; case-insensitive comparison covers ASCII only. The keyboard
  and font provide ASCII entry/display. Full paths are limited to 1023 UTF-8 bytes.
- Text shell, no app loader, editor, BASIC, TUEY, Bubba or graphics desktop yet.
- No command history, cursor editing, Unicode input, wildcards or recursive COPY.
- Phase 3 DELETE is permanent after confirmation; no UNDELETE/retention/DELETE /P.
- Metadata CRCs and COW protect transaction consistency, not arbitrary file-data
  corruption or every physical power-loss case. No repair mode or journal replay.
- CHECKDISK validates metadata/ownership, not file-data checksums.
- Five routine launch backups are retained; reset/restore safety copies are retained.
  Each backup requires 128 MiB of host space; launch stops if backup cannot complete.
- No filesystem migration tool. Unknown versions/flags/corrupt formats are refused.
