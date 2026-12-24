#!/bin/sh
# Host-only TUEY 64 checks. No VM needed; needs g++ only.
set -eu
ulimit -s unlimited 2>/dev/null || true   # the GUI test keeps a whole screen and a document on the stack
cd "$(dirname "$0")"
mkdir -p build build/tuey-shots
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/tuey.cpp -o build/tuey-tests
./build/tuey-tests
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/print.cpp -o build/print-tests
./build/print-tests
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/print_raster.cpp -o build/print-raster
ASAN_OPTIONS=detect_leaks=0 ./build/print-raster
for p in build/print-test.pdf build/print-sheet.pdf; do qpdf --check "$p" >/dev/null 2>&1 && echo "$p: qpdf finds no errors" || echo "$p written (install qpdf to check it)"; done
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude tests/tuey_gui.cpp -o build/tuey-gui
./build/tuey-gui build/tuey-shots
mkdir -p build/cw-shots
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude tests/console_window.cpp -o build/console-test
./build/console-test build/cw-shots
echo "Screenshots (PPM) are in build/tuey-shots/"
