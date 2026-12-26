#!/bin/sh
# The toolkit (toolkit/): its C functions beside Linux'
set -eu
cd "$(dirname "$0")";mkdir -p build
g++ -std=c++20 -O2 -g -fno-builtin -fno-exceptions -Wall -Wextra -Wno-parentheses -Wno-misleading-indentation -fno-tree-loop-distribute-patterns -nostdinc++ -include tests/toolkit_names.h -Itoolkit/include -c toolkit/libc.cpp -o build/toolkit_libc.o
g++ -std=c++20 -O1 -g -w tests/toolkit_libc.cpp build/toolkit_libc.o -o build/toolkit_libc
./build/toolkit_libc
