# MOKI 64 0.19.1: new names

## The logo reads MOKI 64

The new master artwork is `assets/branding/MOKI64-official-logo.png`, 1536 x 1024 like before.
It was made from the original painting, not redrawn:

- The E is cut out along the dark gaps on either side of it.
- That gap becomes the space between MOKI and 64.
- Each of the other letter gaps is widened by 14 pixels. This keeps the lettering exactly as
  wide as before, so the banner ends, dog, mountains, trees and tagline are untouched.

`scripts/respell_logo.py` is the script that made it. The old artwork is kept in
`preserved-0.19.0/source/assets/branding/MOKIE64-official-logo.png`.

`scripts/convert_logo.py` makes the boot splash, the desktop logo (291 x 194) and the
start-menu head icon from the new file. The build runs it.

## The word processor is called Wordsmith

TUEY 64 is now Wordsmith in every place you can see the name:

- the window title ("Wordsmith - Untitled")
- the desktop icon and its label
- the taskbar button, which is 12 pixels wider so the name fits
- the start menu
- File > Close Wordsmith and Help > About Wordsmith
- error messages

The icon (`scripts/make_tuey_icon.py`) shows a W.

## What did not change, on purpose

- Documents are still `.TUI` files, and the default folder is still `C:\DOCS\TUEY`, so
  everything you already wrote opens as before.
- Internal names in the source code (`tuey.inc`, `tuey_window`, `TUEY:` log lines) stay
  the same. The test scripts depend on them.
- The launch scripts still read `MOKIE64_DATA_DIR` and the other `MOKIE64_*` settings,
  and still use the `~/MOKIE64-data` folder, so your disk image is found as before.

## Checks

- **Host test suites:** all pass after the rename.
  - DIR, MORE and storage tests.
  - Wordsmith core and GUI tests.
  - Bookkeeper core and GUI tests.
  - Clock, Control Panel and right-click tests.
- **Expected text in tests:** five checks expected the old names. They now expect the new
  ones: the window title, the HELP heading, the console banner and the DIR /Q message.
- **Kernel:** all five builds compile with `-Werror`, with no undefined symbols.
- **QEMU:** not available here, so not run.

Rollback: `sh rollback-to-0.19.0.sh` restores the 0.19.0 files and rebuilds.
