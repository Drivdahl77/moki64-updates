# MOKIE64 0.12.6 Desktop Branding

Extract the ZIP into a new folder and run `bash run.sh`. The ZIP includes a
bootable desktop build and its source. If dependencies are missing, run
`bash setup.sh`. To rebuild, run `bash build.sh`.

Press **Ctrl+Alt+F** to enter or leave full screen. Click Moki's head in the
bottom-left button to open the desktop menu.

## Artwork and display

The source is the bundled 1536 × 1024 official MOKIE64 PNG. The desktop logo
keeps all of the official artwork and uses a 291 × 194 RGB raster filtered
directly from the original. At 1024 × 768, the prior logo was 341 × 227, so
the new logo is about 15% smaller in both dimensions. MOKIE64 centers the
same raster at each supported guest resolution. The menu button uses a
26 × 26 transparent crop of Moki's head from that PNG. Fine details in the
slogan and the head crop are limited by their display sizes.

The launcher uses QEMU's SDL 2D display. On wider monitors it adds black
side margins so the whole guest desktop scales uniformly. This requires the
QEMU graphical display package, which `bash setup.sh` checks.

## Verification

- QEMU 10.0.13 on a 1600 × 900 virtual monitor entered full screen and returned
  to the original window geometry. The guest display occupied 1024 × 768 in
  the window and 1200 × 900 in full screen, a uniform scale of 1.172.
- The centered logo pixels matched the generated RGB raster at guest
  resolutions of 1024 × 768 and 640 × 480.
- A click on Moki's head opened the original menu. The normal pointer and
  corner-resize cursor matched 0.12.5 pixel for pixel. The cursor test also
  passed with address and undefined-behavior sanitizers enabled.
- Files opened from the taskbar and browsed C: JoeFS and B: FAT32. Window
  movement, resizing, maximize, restore, close, and relaunch passed. Console
  HELP and the DESKTOP return path worked. Tests used disposable disk images.
- Verification ran in QEMU. The Lenovo hardware was outside the test setup.

Actual captures in `docs/evidence/work-order-04/` include
`windowed.png`, `fullscreen.png`, `windowed-restored.png`,
`menu-close-up.png`, and `guest-640x480.png`. The menu close-up is a
2× crop of the guest screenshot.
