# 0.4.0 — Phase 4

- Added durable protected DELETE, UNDELETE listings/restores and retention settings.
- Stored eight recovery records and protected extents inside checksummed snapshots.
- Added UTC RTC dates, ten-day retention, conservative invalid/backwards-clock handling.
- Added ambiguous-name selection and safe alternate restore destinations.
- Added confirmed DELETE /P, zero-write verification and explicit interruption limits.
- Added confirmed RENAME replacement; retained Phase 3 file/directory commands.
- Added guarded v1-to-v2 metadata conversion and automatic pre-launch backup rollback.
- Added recovery, migration, interruption, full-disk and cold-boot guest acceptance tests.
- Kept JoeOS64 layout, run/build/setup commands and persistent data location.

Phase 3 source and documentation are preserved under backups/ and docs/history/phase3/.
