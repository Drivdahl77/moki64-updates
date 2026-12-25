#!/bin/sh
# With clang as the compiler: NAV_FLAGS="-nostdlib++ -fconstexpr-steps=20000000".
# Moki Navigator for Windows: builds build/windows/MokiNavigator.exe on Linux. Needs mingw-w64 (sudo apt install g++-mingw-w64-x86-64).
set -eu
cd "$(dirname "$0")"
P=x86_64-w64-mingw32
mkdir -p build/windows
(cd windows/navigator && $P-windres navigator.rc -O coff -o ../../build/windows/navigator.res.o)
$P-g++ -std=c++20 -O2 -Wall -Wno-cast-function-type -Iinclude -mwindows -static -fno-exceptions -fno-rtti -fno-threadsafe-statics ${NAV_FLAGS:-} \
 windows/navigator/navigator.cpp build/windows/navigator.res.o -o build/windows/MokiNavigator.exe -lgdi32 -lshell32 -lshlwapi -lmpr -lole32 -lcfgmgr32 -lversion -Wl,-s
echo "Ready: build/windows/MokiNavigator.exe"
