#!/bin/bash
# Moki Code's compiler on Linux: right and wrong programs (0.95.0)
set -e
cd "$(dirname "$0")";toolkit/code/build.sh compiler
F="-m64 -ffreestanding -fno-builtin -fPIE -fno-stack-protector -O2 -nostdinc -isystem $(gcc -print-file-name=include) -isystem toolkit/include"
g++ -std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-tree-loop-distribute-patterns -w $F -c toolkit/libc.cpp -o build/code/h_libc.o
gcc -std=gnu11 $F -w -c tests/code_host.c -o build/code/h.o
ld -nostdlib -static build/code/h.o build/code/h_libc.o build/code/cc.o build/code/files.o -o build/code_host
[ "${1:-}" = only ]&&exit 0
python3 tests/code_check.py
gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -w -idirafter toolkit/include -include toolkit/include/moki.h tests/code_editor.c -o build/code_editor
for s in 1 2 3 4;do ASAN_OPTIONS=detect_leaks=0 ./build/code_editor $s x;done
