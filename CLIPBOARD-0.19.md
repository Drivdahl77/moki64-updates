# MOKI64 0.19.0: copy between programs, and right-click menus

## One clipboard for the whole desktop

Copying in TUEY 64 or Bookkeeper now also puts plain text on a desktop clipboard that every
program can paste from.

| From | To | What you get |
|---|---|---|
| TUEY 64 | Bookkeeper | Each line becomes a row and each tab a new column. Each piece is read as if typed, so `1200`, `$350.25`, `7.5%` and `=B2*2` become numbers, formats and formulas. The pasted block is selected, and a single Ctrl+Z takes it all away. |
| Bookkeeper | TUEY 64 | The cells as they look (`$350.25`, `7.5%`), with tabs between columns and a line per row. TUEY's tab stops line them up; set your own on the ruler. |
| TUEY 64 | TUEY 64 | As before: the text keeps its fonts and styles. |
| Bookkeeper | Bookkeeper | As before: formulas, formats and relative references come along. |

Notes on the table above:
- TUEY 64 and Bookkeeper each keep their richer copy too. A program pastes its own rich copy
  as long as nothing else has been copied since; otherwise it pastes the plain text.
- When text comes from Bookkeeper, it takes the style at the cursor.
- Cells copied from Bookkeeper paste into TUEY as values, not formulas.

More things you can do:
- **Paste into one cell:** while typing in a Bookkeeper cell, Ctrl+V puts in the first line of
  the clipboard, with tabs turned into spaces.
- **Paste into the Console window:** right-click and choose Paste. The first line is typed onto
  the command line, but not run.
- **Paste is available whenever there is something to paste,** wherever it was copied.

The clipboard holds up to 128 KB of text. A Bookkeeper copy of a whole row, column or sheet
takes only the cells in use, and empty cells at the ends of rows are left off.

## Right-click menus

A right-click opens a menu for whatever is under the pointer:

| Where | Menu |
|---|---|
| TUEY 64 text | Cut, Copy, Paste; Select All; Bold, Italic, Underline, Plain Text; Undo. Clicking outside the selection moves the cursor there first, as in other word processors. |
| Bookkeeper cells | Cut, Copy, Paste, Clear Contents; Insert Function, AutoSum; Bold, Currency, Percent, Clear Formats; Bar Chart of Selection. Clicking outside the selection selects that cell; on a row or column header, that row or column. |
| Bookkeeper chart | Bar Chart, Line Chart, Delete Chart |
| Bookkeeper page tab | New Page, Rename Page, Delete Page, Move Page Left, Move Page Right |
| The desktop | Control Panel, Desktop Background, Files, About MOKI64 |
| The Console window | Paste |
| Files | Its own menu, as before |

- Items that can't be used right now are greyed out.
- To choose an item, click it, or use the arrow keys and Enter. Esc, a click elsewhere or
  another right-click closes the menu.
- Menus stay on the screen near its edges, opening upward or to the left if needed.
- Title bars and the taskbar have no menu.

## Files changed

New:
- `kernel/clipboard.inc`: the desktop clipboard.
- `kernel/context_menu.inc`: the menu itself.
- `kernel/context_actions.inc`: what each menu holds and does.

Changed:
- `include/book.hpp`: `copy_text` and `paste_text`.
- `kernel/book.inc` and `kernel/tuey.inc`: copy to and paste from the desktop clipboard.
- `kernel/desktop.inc`: right-clicks, the menu's keys and painting.

## Tests

- **`tests/book.cpp`**: 77 new checks of plain text in and out of a sheet. They cover formats,
  formulas, empty fields, line endings, too-long fields, the sheet edge and undo.
- **`tests/context_gui.cpp`** (79 checks) drives the real code:
  - TUEY to Bookkeeper and back, own-program rich pastes, and Ctrl+V in a cell.
  - Every right-click menu: what it selects first, greyed items, the keys, edge placement, and
    running each kind of item.
- **Run it with:** `sh test-desktop.sh`.
- **Everything else:** the earlier tests all still pass, and the kernel builds in all five
  configurations.
- **Screenshots:** in `docs/evidence/clipboard-0.19.0/`.
- **Not run in QEMU here.** In QEMU, the right mouse button reaches MOKI64 once the window has
  the mouse.

Rollback: `sh rollback-to-0.18.0.sh`.
