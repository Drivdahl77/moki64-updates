# TUEY 64 Phase 1 test sheet

Run on your laptop after `bash build.sh` and `bash run.sh`. Write PASS or FAIL for each
line. "Status here" says what was already checked on the build machine without booting MOKI64.

| # | Do this | Expect | Status here |
| --- | --- | --- | --- |
| T01 | Click **TUEY 64** at the right end of the taskbar | A window titled "TUEY 64 - Untitled" with File/Edit/View/Help, a white page, a blinking cursor, a status bar "Page 1 of 1  Line 1  Col 1" | Drawing checked on a software screen; real boot not run |
| T02 | Type three paragraphs, pressing Enter between them. Make one very long so it wraps | Text appears as typed; long lines wrap at the right edge at word boundaries; the title gains a `*` | Logic and drawing checked; real keyboard not run |
| T03 | Press Backspace, Delete, arrow keys, Home, End, Page Up, Page Down | Each does the usual thing; the status bar Line/Col follow the cursor | Logic checked; real keyboard not run |
| T04 | Paste or type about 100 lines | The page scrolls to keep the cursor visible; the scroll bar thumb moves; the mouse wheel scrolls; dragging the thumb scrolls | Logic and drawing checked; real mouse not run |
| T05 | Click in the text; drag across text; hold Shift and press arrows | Cursor moves to the click; dragging highlights in blue; Shift+arrows extend the highlight | Checked on software screen; real mouse not run |
| T06 | Ctrl+A, Ctrl+C, click elsewhere, Ctrl+V; then Ctrl+X on a selection; then Ctrl+Z | Select all; copy; paste inserts; cut removes; undo puts things back | Logic checked; real keyboard not run |
| T07 | Ctrl+S on a new document. Type a name such as `letter`, press Enter | "Save Document As" appears in `C:\DOCS\TUEY`, with the suggested name highlighted (typing replaces it). After Enter the title reads "TUEY 64 - letter.TUI" with no `*`, and the status bar says "Saved letter.TUI" | Logic and drawing checked; real disk not run |
| T08 | Type more, press Ctrl+S again | Saves at once, no dialog, `*` disappears | Logic checked |
| T09 | Close TUEY with the **X** button | Window closes (no question if nothing is unsaved) and you are back at the desktop | Logic checked; real window manager not run |
| T10 | Open Moki Navigator, go to `C:\DOCS\TUEY` | `letter.TUI` is listed; double-click it: TUEY opens with the contents | Navigator link not run |
| T11 | **Shut MOKI64 down** (`SHUTDOWN` in Terminal / Exit to Console), run `bash run.sh` again. Open TUEY, press Ctrl+O, choose `letter.TUI`, press Enter | Document reopens with every paragraph intact | RAM-disk restart checked; real restart not run |
| T12 | Type something, then press Ctrl+N (or click X) | "Save changes to ...?" with Save / Don't Save / Cancel; Cancel keeps your text; Don't Save discards it | Logic and drawing checked |
| T13 | Move, resize, minimize (and restore with the TUEY 64 taskbar button), maximize TUEY | Behaves like the Console window; text re-wraps when resized | Re-wrap checked; real window manager not run |
| T14 | Use Files (Moki Navigator), Console (type `HELP`), New Folder, the About dialog | All still work as in 0.12.10 | Not run |
| T15 | Look at the document text, the menus and a dialog | Letters have smooth edges (0.13.1). If the window still looks blurry, try `MOKIE64_SDL_SCALE=0 bash run.sh` or Ctrl+Alt+F | Smoothing checked on a software screen; your real display not run |
| T16 | Open the Console window (Terminal in the start menu, or the taskbar launcher). Type `help`, press Enter. Then `dir`, `type c:\\docs\\tuey\\letter.tui`, `checkdisk`, `cls` | A prompt like `C:\\>` appears inside the window; each command prints its normal output there; arrows recall earlier commands; Page Up / mouse wheel scroll back; resizing re-wraps the text; the window controls and the full-screen **Exit to Console** still work | Logic and drawing checked with fake commands; the real commands and keyboard not run |

## Automatic version of T01, T02, T07-T11

```
python3 scripts/tuey_acceptance.py
```

It boots MOKI64 twice on a disposable copy of the disk, types, saves, closes, restarts,
reopens, compares, and then reads the file back from the Console. It has not been run yet.

## Host-only checks (no VM)

```
bash test-tuey.sh
```

Expect "TUEY core tests passed: 1299900 checks" and "TUEY GUI tests passed: 121 checks".
Screenshots from this run are written to `build/tuey-shots/`; the ones from the build machine
are in `docs/evidence/tuey-p1/`.

## If something fails

Note the test number, what you typed, and what you saw. If the serial log is handy, lines
starting `TUEY:` and `GUI:` show what the program thought happened (`TUEY: saved ...`,
`TUEY: loaded ...`, `TUEY: closed`). To go back: `bash rollback-to-07C-C1.sh`.
