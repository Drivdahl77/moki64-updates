# MOKIE 64 Phase 5 test results

16 November 2026. Version 0.5.0-phase5. Automated acceptance gates passed;
Joe's Lenovo acceptance test remains the final user check.

## Results

| Gate | Actual result |
| --- | --- |
| Independent normal and clean builds | PASS. Both booted through UEFI and completed the keyboard/shell suite. |
| Boot and shell regressions | PASS. HELP, VER, CLS, MEM, mixed case, Backspace, both Shift keys, punctuation, scrolling, wrapping and 1100-character input rejection. |
| Exception diagnostics | PASS. Divide error, page fault and missing framebuffer handled as expected. |
| Host filesystem and recovery | PASS. File APIs, binary data, nested/long/UTF-8 names, retention, name collisions, missing parents, full disk and full catalogs. |
| Interrupted writes | PASS. 232 general storage, 192 recovery/purge, 44 upgrade and 120 overwrite/torn-write cases: 588 total. Remount recovered old or committed whole-file states. |
| Detailed corruption fixtures | PASS. 16 checksum/structural cases, including ownership overlap, invalid parent/cycle, invalid sizes/extents and malformed recovery metadata. Exact validation reasons matched; read-only checks changed no bytes. |
| FREE accounting | PASS. Unique live, protected, fallback, metadata and available blocks reconciled to 134217728 bytes. Available count matched allocator independently. Expiry retained fallback ownership until a later commit. |
| Guest file commands | PASS. COPY/MOVE/REN/RENAME, overwrites/cancellation, directories, long paths, 9005-byte binary contents and two cold restarts. Independent host exports matched every byte. |
| Persistent UNDELETE | PASS. Protected delete, full shutdowns/cold boots, day 1/day 9/just before day 10 and exact 17013-byte restoration. Expiry after deadline; invalid/backward guest clocks retained recovery. |
| Guest recovery edge cases | PASS. Ambiguous-name selection, occupied destination, alternate restore, confirmed/cancelled existing DELETE /P and unrelated file preservation. |
| Guest I/O failure | PASS. Injected ATA write failure stopped further writes and preserved whole-image hash. Unknown and dual-corrupt images were refused unchanged; one damaged snapshot fell back successfully. |
| Actual Phase 3 upgrade | PASS. Image seeded with original Phase 3 implementation upgraded, protected-deleted, powered off, restarted and restored 17013 exact bytes. Old implementation refused upgraded disk unchanged. |
| Actual Phase 4 compatibility | PASS. Original Phase 4 header/tool seeded live files and a protected record. Two Phase 5 boots with FREE/CHECKDISK left whole-image hashes identical. Restore preserved original path, 30-day future-retention setting, existing ten-day deadline and exact 17013/4099-byte contents. |
| Cancelled overwrites | PASS. Guest COPY/MOVE/REN/RENAME cancellation and cross-directory REN refusal left the whole Phase 4 fixture unchanged. |
| Guest CHECKDISK | PASS. Damaged superblock, dual CRC corruption and checksum-valid malformed recovery paths produced specific reports, even without a mount. SHA-256 before/after matched. |
| Host backup safeguards | PASS. Existing disk preservation, verified backup, reset/restore, corrupted-backup refusal, five routine backup rotation and session exclusion. |
| Normal launcher | PASS. bash run.sh twice booted Phase 5, checked the disk and shut down cleanly. Original Phase 4 fixture was unchanged; both automatic backups matched it. |
| Delivered release image | PASS. ISO/kernel checksums, Phase 5 version, protected listing, restoration, clean shutdown and independent byte-for-byte export. |
| Default disk template | PASS. Reproduced with current code; byte-identical to the existing template. No personal disk accessed. |

## Commands and evidence

Host suites were compiled and executed for validation, pages, storage, recovery
and reliability using this command pattern, with NAME replaced by each suite:

```
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/NAME.cpp -o build/NAME-test
./build/NAME-test
```

Two independent `build()` / `exercise()` passes and all three `fault()` modes
from scripts/test.py ran after the local test firmware was supplied. Guest gates
were then executed with:

```
python3 scripts/storage_acceptance.py
python3 scripts/recovery_acceptance.py
python3 scripts/upgrade_acceptance.py
python3 scripts/reliability_acceptance.py
python3 tests/data_safety.py
python3 scripts/launcher_acceptance.py
python3 scripts/release_acceptance.py
python3 scripts/make-template.py
```

The test.sh wrapper includes the host suites, two normal boots, exception modes,
storage/recovery/upgrade/reliability suites, backup checks and launcher checks.
Release-image acceptance is also provided separately. Evidence logs, guest serial
transcripts, summary files and screenshots are in docs/evidence. Prior Phase 4
results are archived under docs/history/phase4 and are not Phase 5 test evidence.

Environment: x86-64 Linux; GCC 14.2; QEMU 10.0.13 TCG, q35/UEFI, 512 MiB guest
RAM and disposable 128 MiB IDE images; xorriso 1.5.6. Test firmware and emulator
were staged locally for this execution environment. The delivered launcher uses
the installed Linux QEMU/OVMF packages as before.

## Scope and limitations

No disk-format migration is needed from Phase 4. No separate journal or repair
mode was introduced. CHECKDISK is strictly read-only and reports the first error
per metadata copy. A valid fallback can roll back the latest operation; restoring
a backup is the supported route when both copies are unusable. Metadata CRC does
not checksum file contents. Physical hardware, host power failure, arbitrary
controller reordering and secure erasure are not certified by these tests.

Expiry remains lazy on DELETE/UNDELETE; fallback snapshots can temporarily retain
expired blocks. Existing confirmed overwrites are not protected DELETE. FAT32,
the GUI desktop and application loading remain later milestones.
