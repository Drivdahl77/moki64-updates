# TUEY 64 — Phase 1 summary (MOKI64 0.13.4-faster-disk-transfer)

TUEY 64 is now a real window on the MOKI64 desktop: a word processor you can type in,
save, close, and reopen after restarting MOKI64. This build starts from your
`0.12.10-windowed-console-c1` project. Nothing else was redesigned.

## Update 0.13.4: faster disk transfers, and timing

The write-cache option in 0.13.3 did not help, so the delay was not the host drive. The next suspect is the guest's own disk code: it moved every sector with 256 separate port operations, and each one is a trap into QEMU. 0.13.4 moves a sector with a single `rep insw`/`rep outsw` instruction instead. This changes the disk driver, so please check that MOKI64 still boots, Files still lists C:, and `checkdisk` still reports valid. After every save the status bar now shows `(disk N ms, list M ms)`. Tell me those two numbers (before and after, if you still have the 0.13.3 ZIP). **Not run on a real VM or disk here.**

## Update 0.13.3: save speed

Boot got faster with KVM (`MOKIE64_ACCEL=kvm bash run.sh`) but saving did not, so the cause is the disk path. One save writes 17 blocks, each sent as 8 separate one-sector commands, and the data disk is opened write-through, so QEMU waits for your real drive after each sector. Try: `MOKIE64_ACCEL=kvm MOKIE64_CACHE=writeback bash run.sh`. Trade-off: with writeback, a host crash or power cut right after a save is somewhat more likely to lose that save; MOKI64's own flush commands are still honoured, so the file system's safety checks stay in place. Default is unchanged until you confirm it helps. Not measured on a real VM here.

## Update 0.13.2: the Console window now works

The Console window on the desktop was an empty box in your 0.12.10 project (that was by design: the 07C work order says its client area is empty until stage C2). It now runs the real MOKI64 commands. Open it from the Terminal item in the start menu or the taskbar launcher, type `HELP` and press Enter. Up/Down recalls history, Page Up/Down or the mouse wheel scroll back, and `CLS` clears the window. Output is word-wrapped to the window width, so you can resize it. `SHUTDOWN` still powers off. Typing `DESKTOP` in it just says you are already there; **Exit to Console** and Ctrl+Alt+T still open the full-screen console.

Checked on the build machine: 40 automatic checks (typing, editing, history, scrolling, wrapping, a command that waits for an answer, tiny and huge windows) and screenshots in `docs/evidence/console-window/`; the real kernel compiles and links in all three variants. **Not checked:** booting it in QEMU, running real commands such as DIR/TYPE/CHECKDISK in the window, and your real keyboard. While a long command runs, the window is busy and does not respond until it finishes. Test T16 in the test sheet covers it.

## Update 0.13.1 (after your test of 0.13.0)

You reported that 0.13.0 works, with rough-looking text and slow saves. This update:

- **Smoother text.** TUEY now draws anti-aliased letters instead of 1-bit pixels, in the document, menus, dialogs and status bar. Check the build machine screenshots in `docs/evidence/tuey-p1/`; the real look on your screen is **not yet confirmed** (needs your eyes).
- **Window blur.** Blur comes from QEMU scaling its window, not from TUEY. If the QEMU window is not exactly 1024x768 on your screen (including laptop display scaling), it is smoothed on purpose. Try `MOKIE64_SDL_SCALE=0 bash run.sh` for crisp scaling, or press Ctrl+Alt+F for full screen.
- The window title bar text is still the old pixel font (it belongs to the shared window manager and was left alone).
- **Saving is not changed yet.** I still need to know roughly how many seconds it takes and whether you use KVM.

The notes below describe the whole Phase 1 build. 0.13.0 was tested by you on your laptop and works. The 0.13.1 text change has only been checked on the build machine, which has no QEMU and cannot start MOKI64, so please look at it on your laptop.

## What to do (about 10 minutes)

1. Unzip into a **new folder**. Open a terminal there.
2. `bash test-tuey.sh` — quick check of TUEY's logic, no VM needed (should end with two "passed" lines).
3. `bash build.sh` then `bash run.sh` — builds and starts MOKI64 as before.
4. Click the **TUEY 64** button at the right end of the taskbar (left of the clock).
5. Work through `docs/TUEY-PHASE1-TEST-SHEET.md` (16 short tests).
6. Optional, automatic: `python3 scripts/tuey_acceptance.py` runs the save/restart/reopen test for you.
7. Tell me which test numbers fail, if any, and what you saw.

## What TUEY does

- Window with title "TUEY 64 - <document name>" (a `*` appears when there are unsaved changes), File / Edit / View / Help menus, a large white page, a blinking cursor, a scroll bar, and a status bar showing Page, Line and Column.
- Move, resize, minimize, maximize and close use the same title-bar controls as the Console window.
- Typing, Enter, Backspace, Delete, arrow keys, Home, End, Page Up, Page Down, Ctrl+Left/Right (by word), Ctrl+Home/End. Shift with any movement key selects. Mouse click, drag-select, wheel and scroll bar work too.
- Automatic word wrap and vertical scrolling.
- New, Open, Save, Save As. Shortcuts: Ctrl+N, O, S, Ctrl+Shift+S, A, C, X, V, Z. (Each shortcut also has a menu item.)
- Documents are saved as plain text with the `.TUI` extension (added automatically). The first Save As opens in `C:\DOCS\TUEY`. They are stored through the existing JoeFS file system, with the same verify-then-switch save JoeFS already uses, so a failed save leaves the old version intact.
- Asks "Save changes?" before New, Open or Close would lose work. Double-clicking a `.TUI` file in Moki Navigator opens it in TUEY.

## What is not in Phase 1

- Plain text only: one font, no bold/italic/sizes/colors. (As the work order says, formatting comes later.)
- Undo only; there is no Redo.
- "Page" is an estimate (40 lines per page); there is no real page layout or printing.
- Largest document is 256 KB. Clipboard holds 128 KB and is private to TUEY.
- Only the C: drive. Characters outside plain English letters, digits and symbols are saved unchanged but drawn as `?`.
- If you use **Exit to Console** or Ctrl+Alt+T, the open document stays in memory and is there when you type `DESKTOP`. If you type `SHUTDOWN` with unsaved work, that work is lost, because the Console cannot ask TUEY.
- The TUEY 64 taskbar button is placed at the right end so the existing buttons and tests did not move. At 640x480 it can overlap the window buttons.

## What was checked on the build machine

| Check | Result |
| --- | --- |
| Editing logic: 1,299,900 checks, including random-edit comparison against a reference model, undo, word wrap rules, and save to a RAM-disk JoeFS, "restart" (fresh mount) and reload, a full 256 KB document, and a simulated disk failure mid-save | Passed |
| TUEY's real window code run on a software screen with real key codes and mouse calls, memory-error checking on (121 checks, 26 screenshots in `docs/evidence/tuey-p1/`) | Passed |
| The MOKI64 key decoder, including the new Shift tracking and the existing Ctrl+Esc, Alt+Tab, Ctrl+Alt+T | Passed |
| Kernel compiles and links with your exact flags (`-Werror`, freestanding), also in task-demo and legacy-terminal modes | Passed |
| Your older host tests | The same results as on your original zip: `display` and `data_safety` pass; five older tests fail identically on the untouched original (they are tied to old version strings or this machine), so they say nothing about this change |

## What was NOT checked (needs your laptop)

- Booting MOKI64 with this kernel at all, the taskbar button, and real PS/2 keyboard and mouse behavior.
- Saving to the real ATA disk and reopening after a real restart (the logic is tested on a RAM disk).
- That your existing apps (Files/Moki Navigator, Console, New Folder, task demo) still pass their QEMU suites. The changes to them are small and listed below, but their guest tests were not run.
- `scripts/tuey_acceptance.py` itself has never been run.
- Speed and look at your real screen size.

## Exactly what changed in existing files

- `kernel/desktop.inc`: one more window slot, TUEY's taskbar button, routing of keys/mouse/wheel to TUEY when it has focus, title-bar controls shared with the Console window, `.TUI` double-click in Navigator.
- `kernel/main.cpp`: includes TUEY's header; the key decoder now also records whether Shift is held.
- `kernel/pointer.inc`: one new `key_shift` flag.
- `tests/input_handling.py`: declares that flag in its test copy of the decoder.
- New files: `include/tuey.hpp`, `kernel/tuey.inc`, `tests/tuey.cpp`, `tests/tuey_gui.cpp`, `scripts/tuey_acceptance.py`, `test-tuey.sh`, this summary, the test sheet.

## Going back

Your 07C-C1 kernel and ISO are kept in `preserved-07C-C1/`, together with the original copies of every file listed above. `bash rollback-to-07C-C1.sh` restores those files and rebuilds. Your original ZIP also remains a complete rollback. Your data disk is not touched by the build; TUEY only adds `.TUI` files under `C:\DOCS\TUEY` (or wherever you choose to save).

Per the work order, this stops at the TUEY milestone. Bubba 64 and the browser were not started.
