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

BearSSL (secure web pages): https://bearssl.org/, taken from FreeBSD's source tree, contrib/bearssl at commit b7e8f277eb262fdda9618cef1074897c74d55ecc.
MIT license, reproduced in bearssl/LICENSE.txt. The .t0 sources of the generated state machines are left out.

Trusted certificate authorities (include/trust_anchors.inc): Mozilla's list from Debian/Ubuntu's ca-certificates package 20261130 (MPL 2.0),
converted with BearSSL's "brssl ta". To renew it: cat /usr/share/ca-certificates/mozilla/*.crt > all.pem; brssl ta all.pem.
TinyCC (third_party/tinycc, in Moki Code): the Tiny C Compiler by Fabrice Bellard and others, GNU LGPL 2.1 (third_party/tinycc/COPYING). Its source is here, with one line of tcc.h changed; lib/libtcc1.c goes into the
programs Moki Code makes and has an exception that lets those be under any license.
