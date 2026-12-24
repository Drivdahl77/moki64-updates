HISTORICAL BASE-RELEASE REPORT. Current GUI candidate results: TEST_RESULTS.md

> Historical results. Current correction results are in TEST_RESULTS.md.

# MOKIE64 Phase 7 verification

Baseline: MOKIE64-Phase6(1).zip, SHA-256
3177eb511fafcf90c93235743b682695c4b55a9b9fcc2d77c05541a48373b364.
No JoeFS, FAT32 reader, ATA driver, or on-disk layout changes.

## Measured command latency

Same QEMU 10.0.13 / TCG / q35 / UEFI environment, 2 vCPUs, 2 GiB RAM,
fresh copies of the supplied JoeFS template. Sixteen alternating VER spellings
avoid consecutive-duplicate filtering. Timing starts when Enter is sent and ends
when the next prompt appears; keyboard typing delays are excluded. Samples include
normal screen scrolling and the two Phase 7 batch saves. These are emulator
measurements, not a guarantee for Joe's Lenovo.

| Measurement | Phase 6 | Phase 7 |
| --- | ---: | ---: |
| Mean Enter-to-prompt | 122.2 ms | 27.0 ms |
| Median Enter-to-prompt | 112.6 ms | 14.9 ms |

Mean response time decreased **77.9%**. Raw samples:
[phase7-latency.json](docs/evidence/phase7-latency.json).

## Verification coverage

- Six host suites: boot-data validation, page allocation, JoeFS storage,
  protected deletion/recovery, accounting/reliability, and actual history code.
- Storage suite: 232 interrupted-write/flush and torn-block cases; disk and
  catalog exhaustion preserve existing files.
- Recovery suite: 44 interrupted/torn metadata upgrade cases; original protected
  extents, full-disk restores, and retention behavior retained.
- Reliability: 16 CRC/structural corruption fixtures and 120 interrupted/torn
  overwrite cases. Read-only diagnostics preserve every input byte.
- History: no writes before the batch boundary, eight-command flush, five-second
  idle flush, duplicate/empty filtering, 16-entry rollover and reload, failed
  saves retain the previously committed file. Startup now reads history in bulk.
- QEMU: normal boot, clean rebuild, keyboard Shift, 1023-character limit,
  overflow rejection, wrapping, scrolling, CLS, memory totals, exception screens.
- Focused Phase 7: all editing keys, Insert toggle, Escape, draft restoration,
  wrapped cursor navigation, ABOUT/VER, populated FAT32 detection/listing/TYPE,
  both filenames imported and exported byte-for-byte after reboot, read-only
  destination rejection, WRITE joe.txt visible in DIR and TYPE, invalid path and
  unknown command handling, FREE/CHECKDISK, shutdown history and Up recall.
- Retained exchange suite: fragmented binary/empty files, nested long names,
  overwrite refusal, COPY/MOVE/REN/DEL, durable UNDELETE and restore.
- FAT32 malformed-input and MBR/fragmentation fixtures; source images unchanged.
- Launcher data safety: exclusive sessions, checksums, verified backups, rotation,
  restore/reset protection; actual normal and FAT32-demo launcher smoke tests.

Current regression logs are under docs/evidence/phase7-*. Historical Phase 1–6
logs remain as baseline evidence. Run `bash test.sh` for the current automated
suite. Replay the timing comparison by providing the original Phase 6 ISO as
build/phase6-baseline/joe64.iso; otherwise it skips just the optional comparison.

## Persistence and limits

History preserves the existing plain-text file and 16-command capacity. Saves
occur after eight new nonduplicate commands, after five idle seconds, and at
SHUTDOWN. A failed save leaves history dirty; a failed shutdown save keeps the
system running. Idle failures are retried no more than once per five seconds.
Invalid RTC readings disable only the idle timer; batching/shutdown still work.
Abrupt exit can lose the latest unsaved batch. Existing copy-on-write extents and
checksummed alternating metadata snapshots protect the prior committed history;
this does not certify every physical power-loss scenario.

The FAT32 demo remains read-only. Existing exchange images are never replaced;
run-fat32.sh explicitly selects the supplied fixture using a disposable overlay.
Canonical JoeFS prompts remain C:, with A: retained as an alias. The system
remains a text shell; graphical desktop and applications are future work.
