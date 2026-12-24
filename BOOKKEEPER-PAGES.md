# Bookkeeper pages (0.17.4)

A Bookkeeper file is now a workbook with up to 16 pages: one for each month, say, and a
summary page that adds them up.

## Using pages

The page tabs are along the bottom of the window.

| To do this | Do this |
|---|---|
| Show a page | Click its tab, or press Ctrl+PgUp / Ctrl+PgDn for the previous or next page |
| Add a page | Click **+**, press F11, or choose Page > New Page. The new page goes after the current one. |
| Rename a page | Double-click its tab, or choose Page > Rename Page |
| Reorder pages | Page > Move Page Left, or Move Page Right |
| Delete a page | Page > Delete Page. Bookkeeper asks first. |

- Each page has its own cells, column widths and charts, and remembers its own selection and
  scroll position.
- When there are more tabs than fit, arrows appear beside **+** to scroll them. The current tab
  always stays in view.

## Formulas across pages

Put the page name and `!` before a cell or range:

    =January!B12
    =SUM(January!B2:B30)
    ='Rent 2026'!B2/12

- Names with spaces or other signs, or that start with a digit, go in single quotes.
- Page names match in any case.
- A reference without a page name is on the formula's own page, as before.

**Pointing:** you can also point at cells on another page.
1. Start typing the formula, for example `=`.
2. Click the other page's tab.
3. Click a cell, or drag over a range. Bookkeeper writes `Page!A1` for you.
4. Press Enter. The formula goes into the cell you started on, and you are taken back there.

While you point, the tab you started on has a small yellow mark, and the status bar says where
Enter will finish.

**What happens when pages change:**
- **Rename:** every formula that names the page is rewritten to the new name.
- **Delete:** references to the deleted page become `#REF!`.
- **Move:** formulas keep pointing at the same pages.
- **A missing page:** a formula naming a page that doesn't exist shows `#REF!`. It starts working
  as soon as a page with that name is added.

## Names

A page name is 1 to 31 letters, digits, spaces, `_`, `-` or `.`, with no space at either end.
- Two pages can't have the same name, in any case.
- New pages are called Page1, Page2 and so on, using the first number that is free.

## Limits and notes

- **16 pages per workbook.** The 16,384 cells and 16 charts are shared by all the pages.
- **No undo for page changes:** adding, renaming, deleting and moving pages can't be undone, and
  they clear the undo history. Ordinary undo now switches to the page whose cells it changes.
- **CSV:** Export as CSV writes the page you are looking at. Opening a CSV gives a workbook with
  one page.
- **Copy and paste between pages:** works as on one page. References without a page name refer
  to the page you paste on.
- **Files:**
  - Workbooks are saved in the new version 2 `.BKS` format.
  - Files from earlier versions open as a one-page workbook.
  - 0.17.3 and earlier can't open version 2 files.
- **Not in 0.17.4:** 3-D ranges across several pages such as `SUM(Jan:Dec!B5)`. Add the pages
  one by one: `=Jan!B5+Feb!B5+...`.

## Tests

`tests/book.cpp` (254,313 checks) covers:
- Formulas across pages, quoting and any-case names.
- References to missing pages.
- Rename, delete and move, with their formula rewriting.
- Cycles across pages, large ranges on another page, and per-page editing, clearing, copying,
  extents, widths, undo and charts.
- CSV export of the current page.
- Reading version 1 files and round-tripping random multi-page workbooks.
- Every truncation and random damage to a file.
- The largest possible workbook: 16 pages, 31-character names, every cell full, 16 charts.

`tests/book_gui.cpp` (312 checks) drives:
- The tabs, the + button, pointing across pages, Ctrl+PgUp/PgDn, renaming by double-click,
  the Page menu, F11 and the delete question.
- Scrolling with 16 tabs, charts per page, and saving and reopening a 16-page workbook.
- A small window.

Screenshots are in `docs/evidence/bookkeeper-0.17.4/`.

Both test files also pass under AddressSanitizer and UBSan. The TUEY and Console tests all
pass, and the kernel builds in all five configurations. It has not been run in QEMU here.

Rollback: `sh rollback-to-0.17.3.sh`. Read the note in it first: 0.17.3 can't open workbooks
saved with pages.
