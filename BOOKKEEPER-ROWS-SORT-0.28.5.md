# 0.28.5 - Bookkeeper rows, columns and sorting; Ruth's lexicon

## Bookkeeper: insert and delete rows and columns
1. Click a row number (or drag across several), or a column letter.
2. Edit menu (or right-click) > **Insert Row**, **Insert Column**, **Delete Row**, **Delete Column**.
   Rows and columns are inserted *before* the ones you selected, as many as you selected.
3. Formulas that point at the moved cells are updated on every page. A formula pointing at something
   you deleted shows #REF!. Charts and column widths move with their columns/rows.
4. **Undo** (Ctrl+Z, or the Undo button) puts everything back in one step.
Bookkeeper won't do it if filled-in cells would be pushed off the end of the sheet (2,048 rows, 64 columns).

## Bookkeeper: sorting
- Click any cell in the column you want to sort by, then **A-Z** or **Z-A** (formula bar, right end),
  or Edit > Sort A to Z / Sort Z to A. The block of cells around the one you clicked is sorted.
  A blank row or column ends the block, so a total row below a blank line stays where it is.
- Or select exactly the cells to sort (the column of the active cell is the key).
- A heading row of text above numbers is left on top. The status line says what was sorted.
- Numbers come before text. Text is alphabetical, capitals and small letters alike.
  Empty cells always go last. Equal rows keep their order.
- Formulas move with their row: `=B2*2` still multiplies the numbers it sits beside.
  (A formula that points at a different row will point at the same row number, as when you copy it.)

## Ruth's lexicon
The file is `C:\SYSTEM\LEXICON.TXT`. Tell Ruth "open your lexicon" and she opens it in Wordsmith
(making it first, with instructions, if it doesn't exist yet). One entry per line:

    say: what's the wifi password | The wifi password is on the fridge.
    define: serendipity | Finding something good by happy accident.
    joke: Why did the scarecrow win an award? He was outstanding in his field.

Save with Ctrl+S and she uses it straight away. Lines starting with # are notes to yourself.
Her answers to `say:` lines are exact whole sentences (capitals, punctuation, "please" and
"Ruth," at the start are ignored). Up to 256 entries.

## Not tested on real hardware here
The test programs cover the engine and the screens (including pictures of the toolbar), and the kernel
compiles, but I can't boot MOKI 64 here. Please try inserting a row inside a SUM, sorting a small list
and undoing it, and "open your lexicon".
