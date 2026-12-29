#!/bin/bash
# run.sh KERNEL DATADISK WORKDIR SECONDS "commands..."   (cores: CORES=4, resolution: RES=1024x768, cmdline: CMDL=console)
B=${BOCHS:-/home/claude/tools/bochs/bochs};L=${LIMINE:-/home/claude/tools/limine};H=$(cd "$(dirname "$0")"&&pwd)
W=$3;mkdir -p $W;python3 $H/mkimage.py $1 $L $W/boot.img "${CMDL:-}" ${RES:-1024x768}||exit 1
[ -f $W/data.img ]||cp $2 $W/data.img
printf '%s\n' "$5" > $W/ctl
SZ=$(stat -c %s $W/data.img);CY=$((SZ/512/16/63))
cat > $W/bochsrc <<R
display_library: nogui
cpu: model=ryzen, count=${CORES:-2}, ips=${IPS:-60000000}, reset_on_triple_fault=0
megs: ${MEG:-1024}
romimage: file=$B/bios/BIOS-bochs-latest
vgaromimage: file=$B/bios/VGABIOS-lgpl/VGABIOS-lgpl-latest.bin
vga: extension=vbe, update_freq=${UF:-10}
pci: enabled=1, chipset=i440fx${NET:+, slot1=e1000}, slot2=usb_xhci
${NET:+e1000: enabled=1, mac=52:54:00:12:34:56, ethmod=slirp, ethdev=eth0, script=/dev/null}
clock: sync=none, time0=${T0:-1798000000}
ata0-master: type=disk, path=$W/data.img, mode=flat, cylinders=$CY, heads=16, spt=63
ata1: enabled=1, ioaddr1=0x170, ioaddr2=0x370, irq=15
ata1-master: type=disk, path=$W/boot.img, mode=flat, cylinders=130, heads=16, spt=63
${CD:+ata1-slave: type=cdrom, path=$CD, status=inserted}
floppya: 1_44=$W/boot.flp, status=inserted
boot: floppy
com1: enabled=1, mode=file, dev=$W/serial.log
log: $W/bochs.log
panic: action=fatal
error: action=report
info: action=ignore
debug: action=ignore
mouse: enabled=1
usb_xhci: enabled=1, n_ports=4${XP:-}
speaker: enabled=0
R
rm -f $W/serial.log;MOKI_CTL=$W/ctl timeout $4 $B/bochs -q -f $W/bochsrc > $W/out.log 2>&1;echo "exit $?"
