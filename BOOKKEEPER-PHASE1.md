# Bookkeeper 0.17.0: the MOKI64 spreadsheet, phase 1

Bookkeeper is a native spreadsheet window on the MOKI64 desktop. To start it, double-click
the green Bookkeeper icon at the top right of the desktop or click the Bookkeeper button on
the taskbar (screens 800 pixels wide or more). Double-clicking a .BKS or .CSV file in Files
also opens it in Bookkeeper.

## What it does

**The sheet.** 64 columns (A to BL) by 2,048 rows, up to 16,384 cells in use. Each cell
holds up to 255 typed characters.

**Typing.**
- Click a cell or move to it with the arrows, then type. Enter moves down and Tab moves right.
  After a row of Tabs, Enter returns to the column where you started, so rows of data can
  be entered without the mouse.
- Esc cancels typing.
- F2, a double-click, or a click in the formula bar edits what is already in the cell.
  Left and Right then move inside the text.
- `$1,234.50`, `15%` and `1,500` are read as numbers and set the format to match.
- Start with `'` to keep something as text, such as `'007`.

**Selecting.**
- Drag across cells, Shift+click, or Shift+arrows to select a range.
- Click a column letter or row number for a whole column or row. The top-left corner, or
  Ctrl+A, selects everything.
- The status bar shows the Sum, Average and Count of the numbers selected.

**Formulas** start with `=`.
- Operators: `+ - * / ^ %`, `&` to join text, and comparisons `= <> < > <= >=`.
- References: `A1`, absolute `$A$1`, and ranges `A1:C5`.
- Functions: 90 of them since 0.17.3, listed in BOOKKEEPER-FUNCTIONS.md. Press F3 or click fx to
  pick one.
- While typing a formula, click a cell (or drag over a range) to put its reference in.
- The Σ button (AutoSum) writes `=SUM(...)` of the numbers above the cell, or to its left.
- Errors show as `#DIV/0!`, `#VALUE!`, `#REF!`, `#NAME?`, `#NUM!`, `#N/A`, `#CYCLE!`
  (a formula that depends on itself) and `#ERROR!` (a formula that can't be read).
- Arithmetic is exact decimal with 12 decimal places, so `=0.1+0.2` is exactly 0.3. Numbers
  go up to about 10^26.

**Formatting** (Format menu or toolbar):
- Bold, italic and underline, and any of TUEY's 11 fonts.
- Alignment: left, center or right.
- Number formats: General, Number, Currency ($), Percent, Thousands (1,000), with more or
  fewer decimals.
- 16 text colours and 16 fill colours. Clear Formats removes all of it.
- Drag a column border to resize the column; double-click the border to fit the widest entry.
- A number too wide for its column shows fewer decimals (General format), or `####`.
- Text runs on over empty cells to its right.

**Editing** (Edit menu):
- Cut, Copy and Paste. Formulas pasted elsewhere move their relative references. Pasting
  one copied cell over a selection fills the whole selection.
- Fill Down (Ctrl+D) and Fill Right (Ctrl+R).
- Delete clears the selection.
- Undo (Ctrl+Z) covers typing, formatting, pasting, column widths and chart changes. A cut
  and its paste are two steps.

**Charts** (Chart menu, or the two chart buttons):
- Select the numbers, with their labels if you like, and choose Bar or Line. Bookkeeper
  works out the series and labels and places the chart beside the data.
- Drag a chart to move it, and drag its corner to resize it. Delete removes the selected
  chart; choosing the other chart type changes it.
- Charts update as the numbers change. A sheet holds up to 8 charts.

**Files.**
- Save (Ctrl+S) writes a `.BKS` sheet, which keeps formulas, formats, column widths and charts.
- File > Export as CSV writes plain values for other programs.
- Opening a `.CSV` imports its values. To keep them as a sheet, Save asks for a .BKS name,
  so the CSV is never overwritten by accident.
- Cells that start with `=` are imported from a CSV as text, not run as formulas, and
  exported ones are protected the same way.
- Damaged .BKS files are refused, and the sheet you had open stays as it was.
- Bookkeeper asks before replacing a file, and before closing or opening another sheet with
  unsaved changes.

## Keys

| Keys | Action |
|---|---|
| Arrows, Tab, Enter (Shift to go back) | Move |
| Shift+arrows | Select |
| Home / Ctrl+Home / Ctrl+End | Start of the row / A1 / the last cell in use |
| Page Up / Page Down | Move a screen at a time |
| F2 | Edit the cell |
| Esc | Cancel typing |
| Delete | Clear |
| Backspace | Clear the cell and start typing |
| Ctrl+C / X / V | Copy, cut, paste |
| Ctrl+Z | Undo |
| Ctrl+D / Ctrl+R | Fill down / fill right |
| Ctrl+A | Select all |
| Ctrl+B / I / U | Bold, italic, underline |
| Ctrl+N / O / S, Ctrl+Shift+S | New, Open, Save, Save As |
| Alt+F, E, O, C, H | Open the File, Edit, Format, Chart and Help menus |

## Not in phase 1

- Inserting or deleting rows and columns.
- Sorting.
- Printing.
- Dates.
- Scientific notation.
- Pie charts.
- References from other cells following cells that are cut and moved. They keep pointing
  at the old place, as in a copy.

## Files changed

New:
- `include/book_num.hpp`: exact decimal numbers.
- `include/book.hpp`: the sheet, formulas, undo, clipboard, .BKS and CSV, chart data.
- `kernel/book.inc`: the window.
- `scripts/make_book_icon.py`, `assets/branding/book-icon-*`: the icons.
- Tests: `tests/book.cpp`, `tests/book_vectors.hpp` (generated by
  `scripts/make_book_vectors.py`), `tests/book_gui.cpp`, and `test-book.sh` to run them.

Changed:
- `kernel/desktop.inc`: the window, desktop icon, taskbar button, and opening files from Files.
- `kernel/tuey.inc`: the window frame can be drawn for another window. TUEY looks the same.
- `kernel/main.cpp`: F2.
- `arch/x86_64/logo.S`: the icons.

## Tests

- `sh test-book.sh` runs 252,322 core checks and 226 GUI checks, with screenshots.
  - The core checks include 250,000 generated arithmetic vectors checked against Python's
    exact decimals, formulas, errors, cycles, undo, clipboard, files, and damaged-file and
    limit cases.
  - The GUI checks drive the real window code with keys and mouse calls, and check that
    nothing is drawn outside the window.
  - The core also passes under AddressSanitizer and UBSan.
- `sh test-tuey.sh` still passes: 4,251,065 + 9,281 + 40 checks.
- The kernel compiles and links in all five configurations.
- **Not run in QEMU here:** see docs/BOOKKEEPER-0.17-TEST-SHEET.md for the hands-on checks.
- Screenshots are in docs/evidence/bookkeeper-0.17/.

Rollback: `sh rollback-to-0.16.0.sh`.
