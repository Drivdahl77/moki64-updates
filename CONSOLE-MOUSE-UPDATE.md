# MOKIE64 0.12.2 console mouse update

Run the DOS-style console with `./run-console.sh`. To rebuild the main
image, run `./build.sh`. The existing `./run.sh` starts the desktop build.
The launchers use the existing QEMU and UEFI setup. See `./setup.sh` if the
Linux host still needs those dependencies.

Turn the wheel up for older output and down to return toward the prompt.
Each notch moves three rows. PgUp and PgDn still scroll a page, and Up and
Down still recall commands. A mouse without a wheel can still move and click.

## Changed files

- `kernel/pointer.inc` negotiates IntelliMouse packets, falls back to
  standard PS/2 packets, and draws the dark arrow with its white outline.
- `kernel/main.cpp` connects the wheel to the existing scrollback and restores
  the console pixels underneath the arrow before moving or redrawing.
- `kernel/desktop.inc` uses the same arrow and restores its full footprint.
- `tests/mouse_cursor.py` checks the shared arrow's desktop footprint.
- `VERSION` identifies this archive and its build manifests. The startup
  banner and VER retain their existing 0.11.0 phase-candidate text.

## Test results

- Built and linked both the normal and console recovery boot images.
- QEMU q35 with UEFI booted the console and negotiated a PS/2 wheel.
  Framebuffer comparisons confirmed that a notch shifts exactly three text
  rows, reversing direction restores the original text, and both ends clamp.
  PgUp/PgDn and Up/Down recall worked, and scrolling preserved a partially
  typed command. HELP ran repeatedly, UNDELETE restored a test file with
  its contents intact, and shutdown flushed the disposable test disk.
- Host tests verified left and right button bits, button release, signed
  wheel deltas, standard three-byte packets, and fallback after a simulated
  identification timeout. The desktop cursor test checked pixel restoration
  at all 3,072 positions in its test framebuffer with ASan and UBSan.
- Physical mouse testing and Lenovo performance measurement remain open.

The normal and console recovery boot images are included. JoeFS and FAT32
templates, HELP text, and UNDELETE code are taken from the 0.12.1 base.
