# Third-party components

Limine 8.7.0: https://github.com/limine-bootloader/limine
Pinned commit: aad3edd370955449717a334f0289dee10e2c5f01
Files shipped: BOOTX64.EFI, limine-uefi-cd.bin, limine.h, LICENSE.
Loader license: BSD-2-Clause, reproduced in limine/LICENSE.
Header license: 0BSD, reproduced at the top of limine.h.
SHA-256 checksums are in lock.json and verified before every build.

QEMU, OVMF, GCC/binutils and xorriso are external host tools, not bundled in this release. The test host used privately extracted distribution packages; Joe's machine is unchanged. The embedded font is an original simple 5x7 bitmap font.

Console font: DejaVu Sans Mono, rasterized into 8x16 ASCII cells.
Source font and license: assets/fonts/DejaVuSansMono.ttf and assets/fonts/LICENSE.txt.
