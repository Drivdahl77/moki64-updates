# TUEY 64 — work order results (MOKI64 0.15.0-tuey-work-order)

This build starts from 0.14.0-tuey-rich-text. Each item of the work order is below,
with what was done, how to try it, and what was checked.

**Not run on a real VM here.** The build machine has no QEMU, so MOKI64 was not booted.
Everything was checked with the host tests and on a software screen (screenshots in
`docs/evidence/tuey-0.15/`). Please try it on your laptop.

## What to do (about 15 minutes)

1. Unzip into a **new folder**. Open a terminal there.
2. `bash test-tuey.sh` — should end with three "passed" lines.
3. `bash build.sh` then `bash run.sh`. The terminal should say
   "Starting MOKI64 0.15.0-tuey-work-order".
4. Work through `docs/TUEY-0.15-TEST-SHEET.md` (12 short tests).
5. Optional, automatic: `python3 scripts/tuey_rich_acceptance.py` (now also double-clicks the
   desktop icon and double-clicks the document in the Open dialog).

## 1. Double-clicking a file in the Open dialog

- Double-clicking a document opens it, the same as clicking it and clicking **Open**.
- In **Save As**, double-clicking a document saves over it, after the usual "Replace it?" question.
- Folders (and `..`) now open on a **double** click; one click only selects them. Before,
  one click entered a folder at once, so the second click of a double click could land on a
  file in the new folder and open it by accident.
- One click still selects, Enter still opens the selection, and the Open button still works.
- A double click is two clicks on the same row within 1.2 seconds (the desktop's own
  double-click time).

## 2. Double-clicking a word in the editor

- Double-click selects the whole word. Letters, digits and `_` count as a word. Double-clicking
  a space or a symbol such as `!` selects that run of spaces or symbols.
- **Triple-click** selects the whole paragraph.
- The two clicks must be within 1.2 seconds and within 4 pixels of each other; otherwise the
  second click just moves the cursor. Shift+click still extends the selection.
- Typing replaces the selected word, keeping its formatting.

## 3. A more attractive window

- New frame for TUEY: rounded corners, a soft shadow, a shaded blue title bar (grey when
  another window is in front), a light top edge, and the TUEY icon at the left.
- The title is drawn in **bold DejaVu Sans** with a soft shadow instead of the console font.
  A title too long for the window ends in "...".
- The **minimize, maximize and close buttons** are drawn as proper symbols (a bar, a square,
  an X with smooth edges). They light up when the pointer is over them; **close turns red**.
  Pressing darkens them. When maximized, the maximize button shows a "restore" symbol and the
  corners are square.
- The buttons are in exactly the same places as before, so nothing about clicking them changes.
- Only TUEY's window changed. Files, Console and the dialogs keep their frames, so their
  existing QEMU tests are not affected.

## 4. Desktop icon

- A **TUEY 64** icon now sits at the top right of the desktop, clear of where windows open.
- One click selects it (a light blue highlight). A double click starts TUEY. A click on bare
  desktop clears the selection. Windows are drawn over it.
- The artwork is original: a blue tile with a page, a "T" and a pencil. It is drawn by
  `scripts/make_tuey_icon.py` (48 px for the desktop, 16 px for the title bar). The serial log
  says `TUEY: desktop icon` when it starts TUEY.
- The taskbar's TUEY 64 button still works as before.

## 5. More fonts

Eleven fonts now, each with bold, italic and bold italic, at the same eight sizes:

| Font | Like | License |
| --- | --- | --- |
| DejaVu Sans, DejaVu Serif, DejaVu Mono | (as before) | Bitstream Vera / DejaVu |
| Liberation Sans | Arial | SIL Open Font License |
| Liberation Serif | Times New Roman | SIL Open Font License |
| Carlito | Calibri | SIL Open Font License |
| Caladea | Cambria | Apache 2.0 |
| Inter | modern screen sans | SIL Open Font License |
| Fira Sans | friendly humanist sans | SIL Open Font License |
| Crimson Text | book serif | SIL Open Font License |
| Pagella (TeX Gyre) | Palatino | GUST Font License |

All of these licenses allow the fonts to be bundled with MOKI64. Their license texts are in
`assets/fonts/tuey/licenses/`.

- The toolbar's three font buttons are replaced by a **font box** showing the current font's
  name in that font. Click it to open a list of all eleven fonts, each written in itself.
  Click a font, or use Up/Down and Enter; Esc closes. **Format > Font...** opens the same list.
- Clicking another toolbar button while a list is open switches straight to it; clicking the
  page only closes the list and keeps the selection.
- "Sans", "Serif" and "Mono" are now called "DejaVu Sans", "DejaVu Serif" and "DejaVu Mono".

**Saving and compatibility**

- 0.14.0 documents open unchanged.
- A document that uses only DejaVu Sans, Serif, Mono or Liberation Sans is still saved in
  the 0.14.0 format. One that uses any other new font is saved in a newer format, which
  0.14.0 cannot read. `rollback-to-0.14.0.sh` explains what to do first.
- Unformatted documents are still saved as plain text.

**Look and size**

- The font file is now 4.6 MB (was 2.7 MB). To fit eleven fonts, each pixel of a letter now
  has 16 shades of grey instead of 256. At these sizes the difference is very hard to see.
- Letter widths are now measured without rounding to whole pixels, so spacing within words is
  more even. Lines may wrap in slightly different places than in 0.14.0.
- The kernel is about 2 MB bigger than 0.14.0.

## What was checked on the build machine

| Check | Result |
| --- | --- |
| Editing core: 3,861,060 checks (was 3,098,753). Everything from 0.14.0, plus: every one of the 65,536 possible style values is handled safely; all 11 fonts × 4 styles × 8 sizes in the font file (every letter inside its line and inside the file); word and paragraph selection rules, including 2,000 random texts; random edits and undo with all 11 fonts; format 1 written whenever 0.14.0 can read it; format 2 round trips, the largest possible format 2 document, every truncation and 20,000 randomly damaged format 2 files | Passed, also under the address and undefined-behaviour checkers |
| TUEY window code on a software screen: 310 checks (was 217), including double-click open, slow clicks, clicks on different rows, folders, Save As replace; double and triple click in text, clicks too far apart, Shift+click; frame pixels, hover and pressed colours, unfocused, maximized, long titles; the desktop icon selecting, launching and deselecting; every font from the list, keyboard use of the list, saving and reopening a document in Pagella | Passed, with memory checking |
| Console window (shares TUEY's drawing code) | Passed; screenshots pixel-for-pixel identical to 0.13.4 and 0.14.0 |
| Kernel compiles and links with your flags (`-Werror`, freestanding) in all five variants | Passed |
| Your other host tests | Same results as the untouched 0.13.4 original |
| `rollback-to-0.14.0.sh`, tried on a copy (without the final build) | Restores the 0.14.0 files exactly; their tests pass and the kernel compiles |

## What was NOT checked (needs your laptop)

- Booting MOKI64 at all, the real mouse (double-click timing through QEMU especially),
  hovering the title-bar buttons, and drawing speed. The frame and the 16-level fonts do a
  little more work per pixel; tell me if anything feels slower.
- The QEMU suites, including `scripts/tuey_rich_acceptance.py`, have not been run.

## Files

- Changed: `include/tuey.hpp`, `kernel/tuey.inc`, `kernel/desktop.inc` (TUEY frame, desktop icon),
  `arch/x86_64/logo.S` (icons), `assets/fonts/tuey-fonts.bin`, `scripts/make_tuey_fonts.py`,
  `scripts/tuey_rich_acceptance.py`, `tests/tuey.cpp`, `tests/tuey_gui.cpp`,
  `tests/console_window.cpp`, `VERSION`, `CHANGELOG.md`, `README.md`.
- New: 32 font files and `licenses/` in `assets/fonts/tuey/`, `assets/branding/tuey-icon-48.*`
  and `tuey-icon-16.*`, `scripts/make_tuey_icon.py`, this file, `docs/TUEY-0.15-TEST-SHEET.md`,
  `docs/evidence/tuey-0.15/`, `preserved-0.14.0/`, `rollback-to-0.14.0.sh`.
