# TUEY 64 — Phase 2 summary: fonts and formatting (MOKI64 0.14.0-tuey-rich-text)

TUEY 64 can now format text: three fonts, eight sizes, bold, italic and underline,
mixed freely in one document. This build starts from your `0.13.4-faster-disk-transfer`
project. Nothing outside TUEY was redesigned.

**Not run on a real VM here.** The build machine has no QEMU, so MOKI64 was not booted.
Everything below was checked with the host tests and on a software screen
(screenshots in `docs/evidence/tuey-p2/`). Please try it on your laptop.

## What to do (about 15 minutes)

1. Unzip into a **new folder**. Open a terminal there.
2. `bash test-tuey.sh` — should end with three "passed" lines.
3. `bash build.sh` then `bash run.sh`. The terminal should say
   "Starting MOKI64 0.14.0-tuey-rich-text".
4. Click **TUEY 64** on the taskbar and work through `docs/TUEY-PHASE2-TEST-SHEET.md`.
5. Optional, automatic: `python3 scripts/tuey_rich_acceptance.py`.
6. Tell me which test numbers fail, and anything that looks wrong.

## How to use it

- **Toolbar** (under the menus): **Sans / Serif / Mono** pick the font; the **size box**
  opens a list of sizes (8 to 36 pt); the small and big **A** make text one size smaller
  or bigger; **B**, **I**, **U** switch bold, italic and underline. A highlighted button
  means the whole selection already has that format.
- **Format menu** (Alt+O): the same commands, plus **Plain Text**, which removes all formatting.
- **Shortcuts**: Ctrl+B bold, Ctrl+I italic, Ctrl+U underline, Ctrl+] bigger, Ctrl+[ smaller,
  Ctrl+Space plain text.
- **Select text first** to format it. With nothing selected, the format applies to what
  you type next, like other word processors. Clicking into text picks up the format of the
  character before the cursor.
- Bold, italic and underline toggle: if the whole selection is already bold, B removes it;
  otherwise it makes all of it bold. Bigger/smaller keep the relative sizes in a mixed selection.
- The size box shows `--` when a selection mixes sizes; no font button is lit when it mixes fonts.
- **Undo** (Ctrl+Z) undoes a formatting change and re-selects the text it applied to.
  Copy, cut and paste keep formatting.

## Saving and your old documents

- A document **without** any formatting is saved as plain text, exactly as Phase 1 did,
  so `TYPE` in the Console still shows it.
- A **formatted** document is saved in a new form of `.TUI`: a short header, the text, then
  the formatting. `TYPE` in the Console shows the text with a few dots and stray characters
  before and after it (that is the formatting).
- All Phase 1 `.TUI` files and plain `.TXT` files open as before, in Sans 12 pt.
- If you remove all formatting (Ctrl+A, then Ctrl+Space) and save, the file becomes plain
  text again.
- The status bar says `Saved ...` as before, and the serial log says `TUEY: saved formatted`
  for formatted documents.
- Before rolling back to 0.13.4, remove the formatting from any document you need there:
  0.13.4 would show a formatted file's header and formatting bytes as `?` characters.

## What changed on screen

- Document text uses real proportional fonts instead of the 10-pixel console grid, so lines
  wrap at the real width of the words. Tab stops are every half inch.
- Lines are as tall as their biggest text, with a little extra spacing.
- "Page X of Y" in the status bar is now worked out from real line heights (9-inch pages)
  instead of 40 lines per page. It is still an estimate; there is no print layout yet.
- "Col" in the status bar counts characters from the start of the line.
- The menus, dialogs, status bar and title bar keep the old monospaced font.

## Limits

- Characters outside plain English letters, digits and symbols still show as `?`.
- Only these three fonts. Fonts are pre-drawn into MOKI64 when it is built (about 2.7 MB);
  there is no font picker for other fonts.
- No colours, highlighting, strikethrough, superscript or subscript yet.
- No paragraph formatting yet (alignment, indents, line spacing, lists), and no page layout or
  printing. Those are the next stages.
- Largest document is still 256 KB of text.

## What was checked on the build machine

| Check | Result |
| --- | --- |
| Editing core with formatting: 3,098,753 checks. All 1,299,900 Phase 1 checks still pass unchanged, plus: random edits with formatting compared against a reference model (text and every character's format stay in step), undo through formatting, toggle and size rules, the format picked up when typing, word wrap with the real fonts at mixed sizes, clicking and Up/Down positions, the font file, save/load of formatted and plain documents on a RAM-disk JoeFS with a fresh mount, the largest possible formatted document, every possible truncation of a saved file, and 20,000 randomly damaged files (all refused or loaded safely, never a crash) | Passed, also under the address and undefined-behaviour checkers |
| TUEY's real window code on a software screen with real key codes and mouse calls, memory checking on: 217 checks, including toolbar, size list, Format menu, shortcuts, save, restart and reopen with formatting, plain documents still saved as plain text, mixed line heights with scrolling, clicking and dragging, every font and size painted in small, normal and maximised windows | Passed |
| Console window tests (they share TUEY's text drawing) | Passed; screenshots are pixel-for-pixel identical to 0.13.4 |
| Kernel compiles and links with your exact flags (`-Werror`, freestanding), in normal, task-demo, legacy-terminal and both crash-test modes | Passed |
| Your other host tests | Same results as on your original 0.13.4 zip: 14 pass; `fat32`, `gui_fixture` and five older Python checks fail identically on the untouched original, so they say nothing about this change |

## What was NOT checked (needs your laptop)

- Booting MOKI64 with this kernel at all (it is about 2.7 MB larger), and drawing speed on your
  screen. Text drawing does more work per character than before; tell me if typing feels slow.
- Real keyboard shortcuts through QEMU, especially Ctrl+] and Ctrl+[ on your keyboard layout.
- Saving formatted documents to the real ATA disk and reopening after a real restart (the logic
  is tested on a RAM disk). `scripts/tuey_rich_acceptance.py` has never been run.
- `scripts/tuey_acceptance.py` (Phase 1) and the other QEMU suites were not re-run.

## Files

- Changed: `include/tuey.hpp`, `kernel/tuey.inc`, `arch/x86_64/logo.S` (embeds the fonts),
  `tests/tuey.cpp`, `tests/tuey_gui.cpp`, `tests/console_window.cpp`, `VERSION`, `CHANGELOG.md`, `README.md`.
- New: `assets/fonts/tuey-fonts.bin`, `assets/fonts/tuey/` (the twelve DejaVu font files and their
  license), `scripts/make_tuey_fonts.py`, `scripts/tuey_rich_acceptance.py`,
  `docs/TUEY-PHASE2-TEST-SHEET.md`, `docs/evidence/tuey-p2/`, `preserved-0.13.4/`, `rollback-to-0.13.4.sh`.
- Removed: `build/task-demo/` (an old 0.12.10 build output whose Console window is the empty box;
  `bash build.sh --task-demo` makes a fresh one).
- Rollback: `sh rollback-to-0.13.4.sh` puts TUEY back to plain text and rebuilds.
