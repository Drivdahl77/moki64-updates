#!/bin/sh
# Makes Moki Code: the compiler (TinyCC), the toolkit's half of the programs it makes, and the editor -> build/userapps/code.elf
set -eu
cd "$(dirname "$0")/../..";B=build/code;mkdir -p $B build/userapps
F="-m64 -ffreestanding -fno-builtin -fPIE -mcmodel=small -mno-red-zone -fno-stack-protector -fno-asynchronous-unwind-tables -O2 -nostdinc -isystem $(gcc -print-file-name=include) -isystem toolkit/include"
P="-std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-tree-loop-distribute-patterns -Wall -Wextra -Wno-misleading-indentation -Wno-parentheses"
T="-w -Werror=implicit-function-declaration -Werror=int-conversion -Itoolkit/code/shim -Ithird_party/tinycc -DTCC_VERSION=\"0.9.28rc\" -DCONFIG_TCCDIR=\"\" -DCONFIG_TRIPLET=\"moki\" -DONE_SOURCE=1 -DTCC_NOT_NATIVE -DTCC_TARGET_X86_64 -DCONFIG_TCC_PREDEFS=1 -DCONFIG_TCC_STATIC -DCONFIG_TCC_SEMLOCK=0 -DCONFIG_TCC_BACKTRACE=0 -DCONFIG_TCC_BCHECK=0"
: > toolkit/code/shim/config.h
# the half of every program that Moki Code makes
for f in libc moki;do g++ $P $F -DMAIL_ADDR=0x88010000000ul -c toolkit/$f.cpp -o $B/r_$f.o;done
gcc -std=gnu11 $F -w -c third_party/tinycc/lib/libtcc1.c -o $B/r_1.o;gcc -std=gnu11 $F -w -c third_party/tinycc/lib/va_list.c -o $B/r_2.o;gcc -m64 -w -c third_party/tinycc/lib/alloca.S -o $B/r_3.o
printf '.data\n.balign 8\n.globl init_from,init_to\ninit_from:\ninit_to:\n.section .note.GNU-stack,"",@progbits\n' > $B/none.S;gcc -c $B/none.S -o $B/r_4.o
ld -r -T toolkit/code/join.ld $B/r_*.o -o $B/rt.o;strip -g --strip-unneeded $B/rt.o
gcc -std=gnu11 $F -Wall -Wextra -c toolkit/code/main.c -o $B/m.o;ld -r -T toolkit/code/join.ld $B/m.o -o $B/main.o;strip -g --strip-unneeded $B/main.o
# Moki Code itself: part 18
gcc -std=gnu11 $F $T -c toolkit/code/cc.c -o $B/cc.o
gcc -c toolkit/code/files.S -o $B/files.o
[ "${1:-}" = compiler ]&&exit 0
for f in libc moki;do g++ $P $F -DMAIL_ADDR=0x90010000000ul -c toolkit/$f.cpp -o $B/c_$f.o;done
gcc -std=gnu11 $F -Wall -Wextra -Wno-misleading-indentation -c toolkit/code/code.c -o $B/code.o
sed 's/0x88000001000/0x90000001000/' toolkit/moki.ld > $B/code.ld
ld -nostdlib -static -z max-page-size=0x1000 --gc-sections -T $B/code.ld $B/c_libc.o $B/c_moki.o $B/cc.o $B/files.o $B/code.o -o $B/a.elf
strip -s $B/a.elf -o build/userapps/code.elf
echo "Moki Code: $(stat -c %s build/userapps/code.elf) bytes"
