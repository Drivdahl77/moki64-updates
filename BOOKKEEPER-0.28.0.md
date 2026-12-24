# MOKI 64 0.28.0: Bookkeeper columns, tabs, Copy Format and recent files

## Changing several columns at once

1. Select the columns: click the letter **A**, then Shift+click **C** (or press the mouse on A and
   drag across to C). The letters turn blue.
2. Then any of these:
   - **Drag** the right-hand border of any of the selected letters. All of them take the new
     width; the status bar shows it ("Columns A to C: 120 pixels wide").
   - **Double-click** that border: each column fits its widest entry.
   - **Right-click** one of the letters and choose **Column Width...**, then type the width.
   - Press **Ctrl+W** (or Format > Column Width...) and type the width.

Dragging the border of a column that is *not* selected changes that column only.
One Ctrl+Z puts all of them back.

## Typing a column width

The Column Width box opens with the current width (in screen pixels) already selected, so you
can type straight over it:

| Key | Does |
|---|---|
| 0 to 9 | type the width (12 to 600; the standard width is 88) |
| Up / Down | 1 pixel wider / narrower |
| PgUp / PgDn | 10 pixels wider / narrower |
| Enter | set it |
| Esc | leave the widths as they were |

If the columns have different widths the box starts empty. With ordinary cells selected (say
B2:D9), the width is for the columns they cover (B to D). **Format > AutoFit Column Width** fits
the same columns to what is in them.

## Tabs inside a cell

- **Ctrl+Tab** puts a tab in the cell you are typing in (or starts a new entry with one, for
  an indent).
- When you are editing *inside* a cell (F2, a double-click, or a click in the formula bar),
  plain **Tab** puts a tab in too. While typing a new entry, Tab still moves to the next cell,
  as before, so typing rows of data is unchanged.
- Tab stops are every 48 pixels from the start of the cell's text, so "Apples(tab)12" and
  "Kiwi(tab)3" line up.
- A formula cannot hold a tab (Bookkeeper says so).
- Tabs are kept when you save (.BKS) and export or open CSV. Printing shows them as spaces.
  Copying cells to another program turns them into spaces, because tabs separate the cells there.

## Copy Format and Paste Format

1. Click the cell (or cells) whose look you want.
2. Click the **brush** on the toolbar (after the fill colour), or Edit > Copy Format, or
   right-click > Copy Format, or press **Ctrl+Shift+C**. A dashed gold frame marks the cells.
3. Drag over the cells to give the format to. It is applied when you let go of the mouse
   button. With the keyboard: Shift+arrows to select, then Enter.

Esc, or clicking the brush again, cancels. **Ctrl+Shift+V** (Edit > Paste Format) gives the last
copied format to the selection at any time, as often as you like.

What is copied: font, size, bold, italic, underline, text and fill colours, number format and
decimals, and alignment. The contents are never changed. A block of formats (say a bold row and a
plain row) repeats to fill the cells you paint. If you copy whole columns and paint whole
columns, the widths come too. Ctrl+Z undoes it in one step.

## Recent files

The **File** menu of Wordsmith and of Bookkeeper starts with the three files you opened or saved
most recently, newest first:

    1  Budget.BKS
    2  Rent.BKS
    3  Taxes 2026.BKS
    ---------------
    New          Ctrl+N
    Open...      Ctrl+O

Click one, or press **Alt+F** and then **1**, **2** or **3**. If the open file has unsaved
changes you are asked first. If a file has been deleted or moved, you get a message and it is
taken off the list. Each program has its own list. Files on B: are listed too.

The lists are kept in C:\SYSTEM\RECENT.TXT, written half a second after they change (like the
Control Panel's settings), so saving does not get slower. Saving the file already at the top
writes nothing at all.

## Also fixed

Bookkeeper's Format menu stopped three items short: Text Color..., Fill Color... and Clear
Formats were never shown. They are there now, with Column Width... and AutoFit Column Width.

## Tests

`sh test-book.sh` (660 GUI checks), `sh test-tuey.sh` and `sh test-desktop.sh` cover all of this
on the host; screenshots go to build/book-shots (50 to 57), build/tuey-shots (59) and
build/context-shots (05). Roll back with `bash rollback-to-0.27.0.sh`.
