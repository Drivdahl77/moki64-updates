# MOKI 64 0.28.2: Redo, and Find and Replace in Wordsmith

Wordsmith (TUEY 64) now has the two things it was missing most.

## Redo

Undo a mistake, then change your mind: **Ctrl+Y** (or **Ctrl+Shift+Z**) puts it back.
Also **Edit > Redo**, and Redo in the right-click menu.

- Works for typing, deleting, formatting (bold, size and so on), tab stops, pasting and Replace All.
- As in other programs, Redo is cleared as soon as you make a new change after an Undo.
- The status bar says "Redone", or "Nothing to redo".

## Find and Replace

- **Ctrl+F** (or Edit > Find...) opens the **Find bar** under the page. If words are selected,
  they are put in the box for you. Type what to find and press **Enter**: the next match is selected.
  **Shift+Enter** goes backwards.
- **Ctrl+H** (or Edit > Replace...) adds a second row, **Replace**. Press **Tab** to move
  between the two boxes.
  - **Enter** in the Replace box replaces the selected match and jumps to the next one.
  - **Ctrl+Enter** (or the **Replace All** button) changes every match at once. This is one
    Undo step, and you can Redo it.
- **F3** finds the next match, **Shift+F3** the previous one, even with the bar closed.
- **Match case**: click the box. Normally capital and small letters count as the same.
- **Esc** closes the bar. Click in the page to type again while the bar stays open.
- The search wraps around the ends of the document, and the status bar says when it did.
  "Not found" appears when there is no match.
- Replacement text takes the formatting (font, size, bold...) of the word it replaces.
  Text that is not replaced keeps its own formatting.

Limits: plain letters, digits and symbols only (no line breaks in the box), 255 characters in
each box. Replace All will refuse, and change nothing, if the result would go over the 256 KB
document limit.

## What changed in the code

- `include/tuey.hpp`: the redo stack, and the search, replace and replace-all functions.
  Pure editing code with no screen in it, so it is tested on the host.
- `kernel/tuey.inc`: the Find bar, keys, menu items and help text. `kernel/context_actions.inc`:
  Redo in the right-click menu.
- Memory: Wordsmith holds about 1 MB more (the redo history). The kernel already reserves about
  73 MB, so this is under 2% more.
- Version number and the About text are now 0.28.2.

## Tests (all run here, none needs a VM)

`bash test-tuey.sh` now has 4,264,433 core checks (was 4,251,065) and 9,358 screen checks (was 9,298).
They include random undo/redo sequences compared step by step, and Replace All compared with a
plain reference implementation on 300 random documents. `test-book.sh`, `test-desktop.sh`,
`test-ruth.sh` and `test-net.sh` pass unchanged.

**Not tested:** booting MOKI 64 and using the real keyboard and mouse. Please try it, in this order:
1. Type a few lines, Undo three times, then Ctrl+Y three times.
2. Ctrl+F, type a word that appears twice, press Enter repeatedly, then Esc and F3.
3. Ctrl+H, fill both boxes, press Enter a few times, then try Replace All and Ctrl+Z.

Tell me which step looks wrong. Roll back with `bash rollback-to-0.28.1.sh`.

**Mouse (0.28.3):** the toolbar now has Undo, Redo, Find and Replace buttons, and the right-click menu has Find... and Replace...
