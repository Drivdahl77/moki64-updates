#!/bin/bash
# For MOKI 64: writes down how this laptop's battery and screen brightness work. Run in Linux Mint:   sudo bash laptop-look.sh
# It reads the laptop's own description of its hardware (ACPI tables), the battery's numbers and the graphics chip's brightness registers.
# The screen goes dimmer and brighter for about 5 seconds and then back to how it was. Nothing is installed and nothing is changed for good.
# Serial numbers and the Windows product key (table MSDM) are left out. The result is one text file in your Home folder.
R=${LOOK_ROOT:-}                                       # only for testing
[ "$(id -u)" = 0 ] || { echo "Please run it like this:  sudo bash laptop-look.sh"; exit 1; }
U=${SUDO_USER:-root};H=$(getent passwd "$U" | cut -d: -f6);[ -n "$H" ] || H=$HOME
OUT=${LOOK_OUT:-$H/moki-laptop-look.txt}
BL=$(ls -d $R/sys/class/backlight/amdgpu_bl* $R/sys/class/backlight/* 2>/dev/null | head -1)
WAS=;[ -n "$BL" ] && WAS=$(cat "$BL/brightness")
back(){ [ -n "$WAS" ] && echo "$WAS" > "$BL/brightness"; }
trap back EXIT
regs(){ python3 - "$R" <<'P'
import glob,os,struct,sys
for d in sorted(glob.glob(sys.argv[1]+'/sys/kernel/debug/dri/*/amdgpu_regs')):
    try:
        f=os.open(d,os.O_RDONLY);print('  '+d.replace(sys.argv[1],''),*('%05x=%08x'%(a,struct.unpack('<I',os.pread(f,4,a))[0]) for a in (0x1750c,0x17510,0x17514,0x17520,0x17524,0x17528,0x1752c)));os.close(f)
    except Exception as e:print('  '+d.replace(sys.argv[1],''),'could not be read:',e)
P
}
{
echo "MOKI LAPTOP LOOK 1"
for f in sys_vendor product_name product_version bios_version;do echo "$f: $(cat $R/sys/class/dmi/id/$f 2>/dev/null)";done
echo "kernel: $(uname -r)"
echo;echo "== BATTERY AND CHARGER"
for d in $R/sys/class/power_supply/*;do [ -e "$d/uevent" ] || continue;echo "[$(basename "$d")]";grep -viE 'serial' "$d/uevent";done
echo;echo "== SCREEN"
for d in $R/sys/class/backlight/*;do [ -e "$d/brightness" ] || continue;echo "[$(basename "$d")] type $(cat "$d/type") now $(cat "$d/brightness") really $(cat "$d/actual_brightness" 2>/dev/null) most $(cat "$d/max_brightness")";done
lspci -nn 2>/dev/null | grep -iE 'vga|display'
echo "at the start:";regs
if [ -n "$BL" ];then M=$(cat "$BL/max_brightness")
 for p in 100 60 30 10;do echo $((M*p/100)) > "$BL/brightness";sleep 1;echo "at $p percent ($((M*p/100)), really $(cat "$BL/actual_brightness" 2>/dev/null)):";regs;done
 back
fi
echo;echo "== TABLES (gzip, base64)"
for t in $R/sys/firmware/acpi/tables/{DSDT,FACP,ECDT,SSDT*};do [ -f "$t" ] || continue;echo "-- $(basename "$t") $(cat "$t" | wc -c)";gzip -9c "$t" | base64;done
echo "END"
} > "$OUT" 2>&1
chown "$U" "$OUT" 2>/dev/null
back;trap - EXIT
if tail -1 "$OUT" | grep -q '^END$' && grep -q '^-- DSDT' "$OUT";then echo;echo "DONE. The file is:  $OUT";echo "Open claude.ai in the browser here and attach that file to our chat."
else echo "Something is missing. Attach $OUT anyway, or send a photo of this.";fi
