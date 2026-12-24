# Work Order 06A New Folder dialog

MOKI64 0.12.8 is based on the supplied `MOKI64-0.12.7-Navigator(1).zip`.
Baseline SHA-256 is `42896f00225597818ab263202aab6037013da22ddea36e10f0f2eea1501d564b`.

Extract into a new folder and run `bash run.sh` to launch the included build.
Use `bash build.sh` to rebuild or `bash setup.sh` if dependencies are missing.

Open Navigator with the taskbar folder icon and click **New Folder** on C:.
Type a name immediately, then press Enter or click OK. For a clipped parent
path, use Up/Down or PgUp/PgDn to scroll it. The desktop font covers ASCII.
A path labeled **Current location (%XX)** displays non-ASCII UTF-8 bytes and
literal percent signs in reversible percent notation.

## Files changed

| File | Change |
| --- | --- |
| `kernel/new_folder.inc` | Added the dialog. It snapshots Navigator’s canonical parent and uses the same path for the read-only display and JoeFS creation. The empty field has focus on open, supports in-place editing, and repaints only its own rectangle for caret blinking. |
| `kernel/desktop.inc` | Routes New Folder input and painting, advances the timed acknowledgement after a pressed frame has been presented, and updates the GUI build display. The loop continues polling during acknowledgement. |
| `kernel/navigator.inc` | Routes the existing New Folder action to the new dialog. |
| `kernel/file_manager.inc` | Removes New Folder from the shared operation handlers. Other dialogs retain their original handlers. |
| `scripts/new_folder_acceptance.py` | Adds focused QEMU coverage, including a disposable ATA write-fault fixture. |
| `scripts/navigator_acceptance.py`, `scripts/run.py`, `VERSION`, `START HERE.txt` | Identify the 0.12.8 build. |
| `CHANGELOG.md`, `WORK-ORDER-06A.md`, `SHA256SUMS`, `build/current/` | Release notes, verification, checksums, and rebuilt kernel and ISO. |

OK and Cancel darken and inset while pressed. Releasing outside restores the
raised button and discards the click. Mouse and Enter activation use a 120 ms
nonblocking acknowledgement after the pressed frame is presented. A successful
create refreshes the parent and scrolls to the new folder if needed. Empty names,
invalid names, duplicates, and JoeFS errors stay in the dialog with the name
intact. The release uses the existing JoeFS validation and commit path.

## Acceptance results

| Check | Result | QEMU evidence |
| --- | --- | --- |
| 01 | Passed | Root path and two caret phases on open. |
| 02 | Passed | `C:\DOCS\TEST` verified visually. A clipped longer location scrolls and still creates under the full parent path. |
| 03 | Passed | Typed ARCHIVE without focusing the input by mouse. |
| 04 | Passed | Click positioning, arrows, Delete and Backspace edited the name before submission. |
| 05 | Passed | Button face changed while held. Mouse OK refreshed the parent exactly once. |
| 06 | Passed | ARCHIVE appeared with the existing folder icon and opened by double-click. |
| 07 | Passed | SECOND was created under ARCHIVE. The console resolved the resulting full path. |
| 08 | Passed | Mouse Cancel showed its pressed frame. Cancel and Escape left the disk unchanged. |
| 09 | Passed | Enter created TEST and SECOND under their displayed parents. |
| 10 | Passed | Empty, invalid and duplicate inputs were rejected without disk changes. Screen pixels confirmed the invalid text was retained. |
| 11 | Passed | Injected ATA write failure displayed the error, kept the dialog open, and left the fixture byte-identical. Catalog exhaustion was not simulated. |
| 12 | Passed | Dragging off OK restored its raised face and left the disk unchanged. |
| 13 | Passed | Repeated opens reset the input and accepted immediate typing after cancellation and errors. |
| 14 | Passed | Existing Navigator suite checked Copy, Rename, Delete, Properties, tree, folder navigation, scrollbars, and C:/B: handling. A folder and a file survived a cold restart. |
| 15 | Passed in QEMU guest | Desktop, taskbar, resize and window handling were exercised. The HELP comparison matched baseline pixels in the tested region and the console wheel changed the displayed scrollback. Host fullscreen and physical Lenovo testing remain untested. |

Run the QEMU checks with `python3 scripts/new_folder_acceptance.py` and
`python3 scripts/navigator_acceptance.py` after building. Both use disposable
fixtures. See the included QEMU logs and screenshots for the dialog and the
Navigator regressions.
