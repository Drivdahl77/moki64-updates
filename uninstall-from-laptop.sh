#!/bin/bash
# Removes everything install-to-laptop.sh added. Run:  sudo bash uninstall-from-laptop.sh
set -eu
ESP="${MOKI_ESP:-/boot/efi}"; DRY="${MOKI_DRY:-0}"
[ "$DRY" = 1 ] || [ "$(id -u)" = 0 ] || { echo "Please run with sudo."; exit 1; }
if [ "$DRY" != 1 ] && command -v efibootmgr >/dev/null; then
  for n in $(efibootmgr | sed -n 's/^Boot\([0-9A-Fa-f]\{4\}\)\*\? MOKI64$/\1/p'); do efibootmgr -B -b "$n" >/dev/null; echo "Removed boot entry Boot$n"; done
fi
rm -rf "$ESP/EFI/MOKI64" "$ESP/moki64"
if [ -f "$ESP/limine/limine.conf" ] && grep -q MOKIE64 "$ESP/limine/limine.conf"; then rm -f "$ESP/limine/limine.conf"; rmdir "$ESP/limine" 2>/dev/null || true; fi
sync; echo "MOKI 64 removed from the internal drive. Linux boot files were never touched."
