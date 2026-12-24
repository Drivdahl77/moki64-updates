#!/bin/sh
# Host-only Bookkeeper checks. No VM needed; needs g++ only.
set -eu
cd "$(dirname "$0")"
mkdir -p build build/book-shots
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/book.cpp -o build/book-tests
./build/book-tests
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude tests/book_gui.cpp -o build/book-gui
./build/book-gui build/book-shots
echo "Screenshots (PPM) are in build/book-shots/"
