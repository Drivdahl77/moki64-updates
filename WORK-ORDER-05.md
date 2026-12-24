# MOKIE64 Console Display Repair

Extract this ZIP into a new folder and run `bash run.sh`. The repair is
in the launcher. The bundled 0.12.6 guest is ready to start.

## Baseline and diagnosis

- Supplied ZIP: `MOKIE64-0.12.6-Desktop-Branding(1).zip`
- Guest version: `0.12.6-desktop-branding`
- SHA-256: `e72907360757ce1bcc07b30905b11c14593191934b88f2c40a643c2c57b8c79d`
- The supplied archive was byte-identical to the original
  `MOKIE64-0.12.6-Desktop-Branding.zip` delivery. The baseline was copied
  read-only before work. The 0.12.5 resize-pointer build served as the
  good-console reference.

QEMU's guest screenshots had complete glyphs, while the host SDL screenshots
showed broken stems and missing horizontal strokes. The 0.12.6 launcher
switched to SDL 2D to preserve the logo's proportions when full-screen.
SDL's default nearest-neighbor sampling skipped one-pixel strokes when
fitting the 1024 × 768 guest into smaller host displays. Guest framebuffer
pitch, glyph indexing, grid width, and HELP content did not cause the damage.

The launcher now selects SDL linear filtering for its QEMU process.
Fractional scaling blends neighboring pixels, preserving those strokes.
At 1:1, the host image still matches the guest pixel for pixel. SDL
continues to preserve the aspect ratio with borders where needed.
The bundled boot image and kernel, guest sources, artwork, and both
disk templates are byte-identical to the branding release.

## Changed files

- `scripts/run.py` sets SDL filtering for QEMU and identifies the repair
  in the launcher message.
- `START HERE.txt` identifies this package and links to this report.
- `WORK-ORDER-05.md` and `docs/evidence/work-order-05/` record this work.
- `SHA256SUMS` covers the delivered package.

## Acceptance results

| Check | Result | Evidence |
| --- | --- | --- |
| Desktop, branding, menu button and boot diagnostics | Pass | Guest logo pixels match the official reduced raster. Moki-head click opens the menu. Three launches reached the desktop with boot diagnostics and both drives mounted. |
| Root and mixed-directory DIR | Pass | Root output, mixed folder/file order, counts and bytes available verified. Guest DIR pixels match baseline. Host captures show complete text after scaling. |
| HELP overview, DIR and COPY | Pass | All groups and columns fit the 1024 × 768 guest. Overview matches the 0.12.5 reference pixel for pixel. Topic descriptions and examples were visible. Page scrolling and return verified. |
| Editing, recall, wrapping and scrollback | Pass | Backspace correction, command recall, a command spanning two lines, PgUp/PgDn and mouse wheel exercised. Before/after captures include a typed path. |
| Move and resize, full-screen and return | Pass | Terminal is an existing full-display console. Its QEMU window was moved and resized to 880 × 640. Tested downscaling on a 1366 × 700 display and upscaling on a 1600 × 900 display. Native 1024 × 768 pixels matched again after leaving full screen. |
| File manager, pointer and file operations | Pass | Files opened and navigated C:, B: and C:\BASIC. Captures show file and folder icons and the resize cursor. Drag and resize worked. Shell write, copy, rename, delete and UNDELETE passed on a disposable disk. |
| Restarts and performance | Pass in QEMU | Three consecutive starts through `bash run.sh`. Comparable SDL test runs reached desktop in 9.02 s before and 9.39 s after. Editing and GUI actions responded during both runs. Physical Lenovo performance was outside the test setup. |

The PNGs in `docs/evidence/work-order-05/` include paired `before` and
`after` captures for DIR, HELP and a typed command. The `window` and `full`
files show what the host displayed. The `guest` files show the native
framebuffer. `after-desktop.png` and `after-files.png` show the desktop and
file manager. Serial logs record the command output and boot diagnostics.

## Rollback

Close the repaired session and run `bash run.sh` from your original
0.12.6 folder. Leave the existing data folder in place.
