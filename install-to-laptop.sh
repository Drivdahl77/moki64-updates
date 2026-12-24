#!/bin/bash
# MOKI 64 -> internal drive installer. Run from Linux:  sudo bash install-to-laptop.sh
# Adds ONLY: /EFI/MOKI64/BOOTX64.EFI, /moki64/kernel.elf, /limine/limine.conf on the EFI partition,
# plus one new UEFI boot entry. Linux's own boot files are never touched. Undo: uninstall-from-laptop.sh
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
ESP="${MOKI_ESP:-/boot/efi}"
KERNEL="${MOKI_KERNEL:-$HERE/build/current/kernel.elf}"
LIMINE="$HERE/third_party/limine/BOOTX64.EFI"
DRY="${MOKI_DRY:-0}"
[ "$DRY" = 1 ] || [ "$(id -u)" = 0 ] || { echo "Please run with sudo:  sudo bash install-to-laptop.sh"; exit 1; }
[ -f "$KERNEL" ] || { echo "Cannot find $KERNEL. Run  bash build.sh  first."; exit 1; }
[ -f "$LIMINE" ] || { echo "Cannot find $LIMINE"; exit 1; }
[ -d "$ESP/EFI" ] || { echo "$ESP does not look like the EFI partition. Nothing changed."; exit 1; }
if [ "$DRY" != 1 ]; then
  [ "$(findmnt -n -o FSTYPE "$ESP")" = vfat ] || { echo "$ESP is not a FAT partition. Nothing changed."; exit 1; }
  command -v efibootmgr >/dev/null || { echo "efibootmgr is missing. Install it:  sudo apt install efibootmgr"; exit 1; }
fi
need=$(( ($(stat -c %s "$KERNEL") + $(stat -c %s "$LIMINE")) / 1024 + 512 ))
avail=$(df -Pk "$ESP" | awk 'NR==2{print $4}')
[ "$avail" -gt "$need" ] || { echo "Not enough free space on the EFI partition. Nothing changed."; exit 1; }
if [ -e "$ESP/EFI/MOKI64" ] || [ -e "$ESP/moki64" ]; then echo "MOKI 64 is already installed here. This will update it."; fi
if [ -e "$ESP/limine/limine.conf" ] && ! grep -q MOKIE64 "$ESP/limine/limine.conf"; then
  echo "A different $ESP/limine/limine.conf already exists. Not touching it. Nothing changed."; exit 1; fi
BACK="$HERE/install-backup"; mkdir -p "$BACK"
[ "$DRY" = 1 ] || { efibootmgr -v > "$BACK/boot-entries-before.txt" 2>&1 || true; }
mkdir -p "$ESP/EFI/MOKI64" "$ESP/moki64" "$ESP/limine"
cp "$LIMINE" "$ESP/EFI/MOKI64/BOOTX64.EFI"
cp "$KERNEL" "$ESP/moki64/kernel.elf"
cat > "$ESP/limine/limine.conf" <<'CONF'
timeout: 3
/MOKIE64 Desktop
    protocol: limine
    path: boot():/moki64/kernel.elf
    resolution: 1366x768x32
/MOKIE64 Desktop (4:3 safe mode)
    protocol: limine
    path: boot():/moki64/kernel.elf
    resolution: 1024x768x32
/MOKIE64 Console Recovery
    protocol: limine
    path: boot():/moki64/kernel.elf
    cmdline: console
    resolution: 1024x768x32
/MOKIE64 Previous version (kernel.old, made by UPDATE KERNEL)
    protocol: limine
    path: boot():/moki64/kernel.old
    resolution: 1366x768x32
CONF
sync
cmp -s "$KERNEL" "$ESP/moki64/kernel.elf" && cmp -s "$LIMINE" "$ESP/EFI/MOKI64/BOOTX64.EFI" || { echo "Copy check FAILED."; exit 1; }
echo "Files copied and checked."
[ "$DRY" = 1 ] && { echo "(dry run: no boot entry made)"; exit 0; }
if efibootmgr | grep -q ' MOKI64$'; then
  echo "A MOKI64 boot entry already exists; keeping it."
else
  SRC="$(findmnt -n -o SOURCE "$ESP")"
  PART="$(cat /sys/class/block/$(basename "$SRC")/partition)"
  DISK="/dev/$(basename "$(readlink -f /sys/class/block/$(basename "$SRC")/..)")"
  ORDER="$(efibootmgr | sed -n 's/^BootOrder: //p')"
  efibootmgr -c -d "$DISK" -p "$PART" -L MOKI64 -l '\EFI\MOKI64\BOOTX64.EFI' >/dev/null
  NEW="$(efibootmgr | sed -n 's/^Boot\([0-9A-Fa-f]\{4\}\)\*\? MOKI64$/\1/p' | head -1)"
  [ -n "$ORDER" ] && efibootmgr -o "$ORDER" >/dev/null   # keep Linux first
  efibootmgr -n "$NEW" >/dev/null                        # but try MOKI64 on the next restart only
  echo "Boot entry Boot$NEW created. Linux stays the normal default."
fi
echo "DONE. Restart now:  sudo reboot   (it will try MOKI 64 once; to choose later, tap F12 at power-on)."
