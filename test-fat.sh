#!/bin/bash
# FAT16, FAT12 and FAT32 (include/fat32.hpp): random work (0.96.0). With REFEREE=folder other programs judge every drive too: fsck.fat
# (github.com/dosfstools/dosfstools) and fx (tests/fat_other.c with FatFs, github.com/abbrev/fatfs).
set -e
cd "$(dirname "$0")";mkdir -p build
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/exfat.cpp -o build/exfat-test
I=build/fat-t.img
for k in fat16 fat16b fat12 fat32;do for s in ${SEEDS:-1 2 3};do rm -f $I;xz -dc tests/data/$k.img.xz|cp --sparse=always /dev/stdin $I;build/exfat-test $I stress $s 500 build/fat-t.txt
 [ -n "$REFEREE" ]||continue
 $REFEREE/fsck.fat -n $I>/dev/null||{ echo "THE CHECKER FOUND SOMETHING: $k $s";exit 1; }
 $REFEREE/fx $I tree|LC_ALL=C sort>build/fat-r.txt;LC_ALL=C sort build/fat-t.txt|cmp - build/fat-r.txt||{ echo "THE OTHER PROGRAM SEES SOMETHING ELSE: $k $s";exit 1; };done;done
rm -f $I;echo "PASS FAT16, FAT12, FAT32${REFEREE:+ (judged by two other programs)}"
