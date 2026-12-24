# Install MOKI 64 on the laptop's internal drive (0.31.1)

The kernel is unchanged from 0.31.0. This adds two scripts you run from Linux.

install-to-laptop.sh adds only: EFI/MOKI64/BOOTX64.EFI, moki64/kernel.elf, limine/limine.conf on the EFI partition (/boot/efi),
plus one boot entry named MOKI64. Linux stays the default; the next restart tries MOKI 64 once. F12 at power-on picks it later.
uninstall-from-laptop.sh removes all of it.

Steps (in a Linux terminal, inside this folder):
1. bash build.sh
2. sudo bash install-to-laptop.sh
3. sudo reboot

UNVERIFIED on real hardware until Joe tests. If the laptop doesn't start MOKI 64, tap F12 and pick Linux; nothing is harmed.
