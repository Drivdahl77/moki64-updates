# Moki Navigator Work Order 06

MOKI64 0.12.7 was built from the supplied
`MOKIE64-0.12.6-Console-Display-Repair(1).zip`.
The archive reports guest version `0.12.6-desktop-branding`.
Its SHA-256 is
`2e5a7912c084409737aa5a5b16f2b591d4e9915845746ff0429cfccb4aa0698f`.
The original archive was retained untouched. The baseline was rebuilt and
booted in QEMU before Navigator source edits.

Run the bundled build with `bash run.sh`. Rebuild with `bash build.sh`.
Exercise Navigator with `python3 scripts/navigator_acceptance.py`
on a host configured for the project's QEMU and OVMF tests. The script
copies the JoeFS template into `build`, and B: is attached with QEMU snapshot
mode. It does not use the user's disks.

## Implementation

- `kernel/navigator.inc` implements the folder tree, address editing, navigation
  history, transactional view updates, toolbars, item counts and pane scrolling.
- `kernel/desktop.inc` connects Navigator to the existing drawing, window,
  focus, pointer and keyboard dispatch.
- `kernel/file_manager.inc` adapts the context menu to the contents pane and
  extends the existing name dialog with JoeFS folder creation.
- `kernel/main.cpp` exposes F5 to desktop input.
- `VERSION` and `scripts/run.py` identify the release. The SDL filtering
  configuration is unchanged. Launchers, branding assets and disk templates
  retain the baseline behavior.
- `scripts/navigator_acceptance.py`, `docs/evidence/wo06-*`, this report,
  `START HERE.txt` and `CHANGELOG.md` provide the test and handoff.

The sidebar is a fixed 176 pixels. Each pane scrolls independently, with a
clickable track. Navigation retains up to 32 visits. The tree can hold 256
visible entries and 24 expanded folders. FAT32 scans for the tree and right
pane have explicit sector budgets and display an error if exceeded. The main
listing accepts up to 256 entries. File opening keeps the baseline details
dialog. New Folder is available on writable C:. B: remains read-only.
Graphical Move was absent in the baseline. Use the existing console MOVE
command for moves across directories.

## Acceptance results

| Test | Result | Evidence |
| --- | --- | --- |
| AT-01 | PASS | Unchanged baseline rebuilt and booted. Candidate rebuilt and booted with the same compiler and bootloader. Both emitted the same Pillow conversion deprecation warning. |
| AT-02 | PASS | Desktop and menu screenshot pixels match after excluding the clock area. Pointer, edge resize and title-bar drag exercised. |
| AT-03 | PASS | Guest HELP pixels match from y=100 through the bottom. The diagnostic above HELP differs because the baseline capture booted without B:. Console wheel input changes the console view. |
| AT-04 | PASS | Normal and reduced-size screenshots show both panes, toolbar, address and status without overlap. |
| AT-05 | PASS | Sidebar, double-click, Up, Backspace and a mixed-case path with slash separators exercised against nested JoeFS folders. |
| AT-06 | PASS | Opened mounted FAT32 B:. Restarted without B: and verified a visible error and working C: refresh. |
| AT-07 | PASS | Back and Forward replayed the visited locations. Navigating from Back cleared Forward. |
| AT-08 | PASS | Mixed fixture contains sorted folder and file groups. Existing color-coded icon drawing reused. |
| AT-09 | PASS | Contents wheel changed the visible rows. Clicking the scrollbar returned to the original row set. Console wheel verified after handoff. |
| AT-10 | PASS | Single selection, double-click, keyboard Down, Enter, Backspace and F5 exercised. |
| AT-11 | PASS | New Folder, Properties, Copy, Rename, canceled Delete and confirmed Delete exercised on the disposable fixture. Graphical Move was absent from the baseline. |
| AT-12 | FAIL | Empty and nested folders, a long name, a missing path, root traversal and absent B: exercised. A transient guest disk-read fault during navigation was not injected. JoeFS host storage fault tests passed. |
| AT-13 | FAIL | Drag, resize, guest maximize, minimize/restore and focus exercised. Host SDL full-screen scaling could not be rerun in this environment. The working baseline launcher scaling settings are unchanged. |
| AT-14 | PASS | Browsing left the disposable C: image byte-identical. Subsequent folder creation and written file contents survived a cold boot. JoeFS storage, recovery and reliability host suites also passed. |
| AT-15 | FAIL | QEMU with 256 MiB was responsive and its block read counters stayed constant during the idle check. The target Lenovo was unavailable for measurement. |

Evidence is under `docs/evidence/wo06-*`. See `wo06-navigator-normal.png`,
`wo06-navigator-resized.png`, `wo06-maximized.png`, `wo06-desktop.png`
and `wo06-help.png` for the primary captures. The corresponding prefix
`wo06-baseline-` identifies the unchanged snapshots.

For rollback, close the guest and launch the original 0.12.6 release folder.
The supplied archive remains available independently of this build.
