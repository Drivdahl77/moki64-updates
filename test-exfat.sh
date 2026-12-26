#!/bin/bash
# Tests include/exfat.hpp (0.94.0): random work on three kinds of drives, and power cuts.
# With REFEREE=folder other programs for exFAT judge every drive as well. That folder has fsck.exfat (from github.com/exfatprogs/exfatprogs) and
# rx (tests/exfat_other.c with libexfat from github.com/relan/exfat): see REBUILD.md.
set -e
cd "$(dirname "$0")";mkdir -p build
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/exfat.cpp -o build/exfat-test
T=build/exfat-test;I=build/exfat-t.img
fresh(){ rm -f $I;xz -dc tests/data/exfat-$1.img.xz|cp --sparse=always /dev/stdin $I; }
judge(){ [ -n "$REFEREE" ]||return 0;$REFEREE/fsck.exfat -n $I >/dev/null||{ echo "THE CHECKER FOUND SOMETHING: $1";exit 1; }
 if [ -f build/exfat-t.txt ];then $REFEREE/rx $I tree 2>&1|grep -v '^WARN: dirty'|LC_ALL=C sort>build/exfat-r.txt;LC_ALL=C sort build/exfat-t.txt|cmp - build/exfat-r.txt||{ echo "THE OTHER PROGRAM SEES SOMETHING ELSE: $1";exit 1; };fi; }
for k in 4k 512 128k;do for s in ${SEEDS:-1 2 3 4};do fresh $k;$T $I stress $s 600 build/exfat-t.txt;judge "$k $s";done;done
rm -f build/exfat-t.txt;n=0
for k in 4k 512;do for s in $(seq 1 ${CUTS:-60});do fresh $k;$T $I stress $s 60 /dev/null>/dev/null;$T $I cut $s||{ echo "POWER CUT $k $s";exit 1; };n=$((n+1));done;done
rm -f $I;echo "PASS exFAT${REFEREE:+ (judged by two other programs)}: 12 long runs, $n power cuts"
