#!/bin/sh
# build-app.sh NAME file.c [more.c more.cpp...]  ->  build/apps/NAME.APP
set -eu
here="$(cd "$(dirname "$0")" && pwd)";[ $# -ge 2 ]||{ echo "use: build-app.sh NAME file.c [more files]";exit 1;}
name="$1";shift;out="${OUT:-$here/../build/apps}";tmp="$(mktemp -d)";trap 'rm -rf "$tmp"' EXIT;mkdir -p "$out"
flags="-m64 -ffreestanding -fno-builtin -fPIE -mcmodel=small -mno-red-zone -fno-stack-protector -fno-asynchronous-unwind-tables -O2 -nostdinc -isystem $(gcc -print-file-name=include) -isystem $here/include -Wall -Wextra -Wno-misleading-indentation"
cpp="-std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics"
n=0;for f in "$here/libc.cpp" "$here/moki.cpp" "$@";do n=$((n+1))
 case "$f" in
  *.c) gcc -std=gnu11 $flags -c "$f" -o "$tmp/$n.o";;
  *) g++ $cpp $flags -fno-tree-loop-distribute-patterns -Wno-parentheses -DMAIL_ADDR=0x88010000000ul -c "$f" -o "$tmp/$n.o";;
 esac;done
ld -nostdlib -static -z max-page-size=0x1000 --gc-sections -T "$here/moki.ld" "$tmp"/*.o -o "$tmp/a.elf"
strip -s "$tmp/a.elf" -o "$out/$name.APP";echo "Ready: $out/$name.APP ($(stat -c %s "$out/$name.APP") bytes)"
