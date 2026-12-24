# TUEY 64 — ruler and tab stops (MOKI64 0.16.0-tuey-ruler)

This build starts from 0.15.0-tuey-work-order.

**Not run on a real VM here.** The build machine has no QEMU, so MOKI64 was not booted.
Everything was checked with the host tests and on a software screen (screenshots in
`docs/evidence/tuey-0.16/`). Please try it on your laptop.

## What to do (about 10 minutes)

1. Unzip into a **new folder**. Open a terminal there.
2. `bash test-tuey.sh` — should end with three "passed" lines.
3. `bash build.sh` then `bash run.sh`. The terminal should say "Starting MOKI64 0.16.0-tuey-ruler".
4. Work through `docs/TUEY-0.16-TEST-SHEET.md` (10 short tests).

## The ruler

- Under the toolbar, lined up with the text: inch numbers, eighth-inch ticks, and the left and
  right margins in grey. **View > Ruler** hides or shows it (until MOKI64 restarts, like the status bar).
- Small grey marks along the bottom are the default tab stops (every half inch) that apply
  after your last stop.
- Your stops are drawn as **L** (left), **reversed L** (right) and **upside-down T** (center).

## Setting tabs

| To | Do this |
| --- | --- |
| Choose the kind of tab | Click the small box at the right end of the ruler (left → center → right), or Format > Left Tab / Center Tab / Right Tab |
| Add a tab | Click the ruler where you want it |
| Move a tab | Drag it along the ruler. The text moves as you drag, and a dotted line runs down the page |
| Remove a tab | Drag it down (or up) off the ruler and let go |
| Change a tab's kind | Double-click it on the ruler |
| Remove all tabs | Format > Clear All Tabs |
| Take a change back | Ctrl+Z (each add, move, removal or change is one step) |

- **Left tab:** the text after the tab starts at the stop.
- **Right tab:** the text after the tab ends at the stop. Good for prices and numbers.
- **Center tab:** the text after the tab is centred on the stop.
- "The text after the tab" runs to the next tab or the end of the paragraph. If it does not fit
  before a right or center stop, it simply follows straight on.
- Tabs snap to 1/16 inch. A document can have up to 32 stops. The status bar confirms each
  change, for example "Right tab at 3.00 in".

## One thing to know

**Tab stops apply to the whole document in this version.** In most word processors each
paragraph has its own stops. TUEY has no paragraph formatting yet; that is the next stage
(alignment, indents, line spacing, lists). When it arrives, each paragraph will get its own
stops, and documents saved now will open with these stops on every paragraph.

## Saving

- A document with tab stops is saved in a new format (version 3). 0.15.0 cannot read it.
  Before using `rollback-to-0.15.0.sh`, clear the tabs from documents you need there.
- Documents without tab stops are saved exactly as in 0.15.0, and unformatted documents are still
  plain text.

## What was checked on the build machine

| Check | Result |
| --- | --- |
| Editing core: 4,251,065 checks (was 3,861,060). Everything from 0.15.0, plus: where text lands for every kind of stop; text too wide for a right stop; default stops after the last stop; 3,000 random documents with random stops (positions and clicks stay consistent); right and center stops with the real fonts (amounts end exactly on the stop); undo of tab changes mixed with typing and formatting; the undo history trimming 1,000+ tab steps; format 3 round trips, the largest possible file, every truncation and 20,000 randomly damaged files | Passed, also under the address and undefined-behaviour checkers |
| TUEY window on a software screen: 9,281 checks (361 before a pixel scan was added). Adding each kind of stop, snapping, the kind selector and menu items, dragging with the text following, the dotted guide, one undo step per drag, a click without moving changing nothing, double-click retyping, dragging off to remove and back on to keep, the 32-stop limit, Clear All Tabs, hiding the ruler, a price list lined up on a right stop, saving and reopening with tabs, and nothing drawn outside the window | Passed, with memory checking |
| Console window | Screenshots pixel-for-pixel identical to before |
| Kernel compiles and links with your flags in all five variants | Passed |
| Your other host tests | Same results as the untouched original |
| `rollback-to-0.15.0.sh`, tried on a copy (without the final build) | Restores the 0.15.0 files exactly; their tests pass |

Found and fixed while testing: in a narrow window, stops beyond the visible width were drawn
outside the window across the desktop.

## What was NOT checked (needs your laptop)

- Booting, and dragging tabs with the real mouse through QEMU.
- The QEMU suites; no new QEMU test was added for the ruler.

## Files

- Changed: `include/tuey.hpp`, `kernel/tuey.inc`, `tests/tuey.cpp`, `tests/tuey_gui.cpp`,
  `VERSION`, `CHANGELOG.md`, `README.md`.
- New: this file, `docs/TUEY-0.16-TEST-SHEET.md`, `docs/evidence/tuey-0.16/`,
  `preserved-0.15.0/`, `rollback-to-0.15.0.sh`.
