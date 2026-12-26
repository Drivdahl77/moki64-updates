# qrun NAME KERNEL DATA CMDL
N=$1;D=/tmp/q_$N;mkdir -p $D;python3 /home/claude/moki-src/tools/bochs/mkimage.py $2 /home/claude/tools/limine $D/boot.img "$4" 1024x768 || exit 1
cp $3 $D/data.img
MOKI_OUT=$D/out.raw MOKI_VERBOSE=1 nohup /tmp/qb2/qemu-system-x86_64 -M pc -cpu max -smp 2 -m 2048 -L /home/claude/tools/qemu/pc-bios -display none -vga std -serial file:$D/serial.log -monitor unix:/tmp/$N.sock,server,nowait -drive file=$D/data.img,format=raw,if=ide,index=0 -drive file=$D/boot.img,format=raw,if=ide,index=2 -drive file=$D/boot.flp,format=raw,if=floppy -boot a -device intel-hda,id=h -device moki-alc257,bus=h.0 $EXTRA > $D/qemu.log 2>&1 &
sleep 1
