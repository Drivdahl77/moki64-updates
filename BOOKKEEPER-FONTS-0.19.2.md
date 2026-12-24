# Bookkeeper 0.19.2: fonts and text sizes

## Fonts

Bookkeeper can use the same 11 fonts as Wordsmith:

- DejaVu Sans, DejaVu Serif and DejaVu Mono
- Liberation Sans and Liberation Serif
- Carlito (the default) and Caladea
- Inter and Fira Sans
- Crimson Text and Pagella

The first box on the toolbar picks one; so does Format > Font.... Each font name in the list is
written in that font.

## Sizes (new)

Every cell can have its own size: 8, 10, 11, 12, 14, 18, 24 or 36 pt. The default is 11 pt.
Select the cells first, then use any of these:

| To | Do this |
|---|---|
| Pick a size | Click the size box next to the font box (it shows "11 pt"), then click a size. Or use Format > Font Size..., then the arrow keys and Enter. |
| Go one size up | Click the big **A**, press **Ctrl+]**, or use Format > Bigger Text. |
| Go one size down | Click the small **A**, press **Ctrl+[**, or use Format > Smaller Text. |

Bigger and Smaller step each selected cell from its own size, as in Wordsmith.

To make a whole sheet bigger, click the corner box above row 1 (or press Ctrl+A), then pick a
size.

## Rows grow to fit

A row is as tall as the biggest text in it. All the text in a row sits along the bottom, as in
other spreadsheets.

- Rows with text of 12 pt or less stay 22 pixels tall, so existing sheets look the same.
- The row heights fit the tallest letters of all 11 fonts, in bold and italic too. A test
  checks this against the font file.

| Size (pt) | Row height (pixels) |
|---|---|
| 8 to 12 | 22 |
| 14 | 29 |
| 18 | 36 |
| 24 | 46 |
| 36 | 67 |

## Files

- Sizes are saved in .BKS files.
- A workbook that uses a size other than 11 pt is saved in a new version 3 format. It has one
  more format byte per cell.
- Workbooks that use only 11 pt are still saved as version 2, so Bookkeeper 0.17.4 to 0.19.1
  can still open them.
- Version 1, 2 and 3 files all open in 0.19.2.
- CSV files hold no formatting, as before.

## Checks

- **Core tests:** cover the size field (0 means 11 pt), the largest size used in each row, and
  undo.
  - They also cover saving to version 3 and to version 2, and rejecting a damaged size byte.
  - Copy and paste keep sizes, and the largest possible workbook still fits.
- **GUI tests:**
  - The size box and its list work with the mouse and the keyboard.
  - The A buttons and Ctrl+] / Ctrl+[ work, with sizes stopping at 8 and 36 pt.
  - The Format menu has the new items.
  - Row positions and clicks are right with tall rows.
  - Scrolling keeps the current cell on screen.
  - Save and open, undo, copy and paste, and Clear Formats keep sizes right.
  - A small window still draws correctly.
- **Screenshots:** in `docs/evidence/fonts-0.19.2/`.
