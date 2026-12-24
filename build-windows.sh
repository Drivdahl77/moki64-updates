#!/bin/sh
# MokiStudio-10 for Windows (0.31.0): builds MokiStudio-10.exe on this Linux computer.
#
#   bash build-windows.sh
#
# The first time, it installs the Windows compiler (mingw-w64; your password is asked for once).
# The finished program goes in the folder "MokiStudio-10 for Windows" in your Home folder: copy
# MokiStudio-10.exe to the Windows computer (a USB stick is fine) and double-click it there.
set -eu
cd "$(dirname "$0")"
find_compiler(){
 for c in x86_64-w64-mingw32-g++ x86_64-w64-mingw32-g++-posix x86_64-w64-mingw32-g++-win32;do
  if command -v "$c" >/dev/null 2>&1;then echo "$c";return 0;fi
 done
 return 1
}
CXX=$(find_compiler || true)
if [ -z "$CXX" ];then
 echo "MokiStudio-10 for Windows needs the Windows compiler (mingw-w64). Installing it now;"
 echo "type your password if it asks."
 if command -v apt-get >/dev/null 2>&1;then sudo apt-get install -y g++-mingw-w64-x86-64
 elif command -v dnf >/dev/null 2>&1;then sudo dnf install -y mingw64-gcc-c++
 elif command -v pacman >/dev/null 2>&1;then sudo pacman -S --needed --noconfirm mingw-w64-gcc
 else echo "Please install mingw-w64 (the Windows C++ compiler) and run this again.";exit 1
 fi
 CXX=$(find_compiler || true)
 if [ -z "$CXX" ];then echo "The Windows compiler did not install. Nothing was built.";exit 1;fi
fi
mkdir -p build/windows
echo "Building MokiStudio-10 for Windows with $CXX. This takes a minute or two..."
"$CXX" -std=c++20 -O2 -static -mwindows -Iinclude \
 windows/host.cpp windows/win32_main.cpp \
 -o build/windows/MokiStudio-10.exe \
 -lwinmm -lgdi32 -lshell32 -lmfplat -lmfreadwrite -lmfuuid -lole32 -Wl,--stack,16777216
OUT="${MOKI_STUDIO_WINDOWS_OUT:-$HOME/MokiStudio-10 for Windows}"
mkdir -p "$OUT"
cp build/windows/MokiStudio-10.exe "$OUT/MokiStudio-10.exe"
cp windows/README-Windows.txt "$OUT/README-Windows.txt"
if [ -d DRUMKITS ];then
 cp -R DRUMKITS "$OUT/"
fi
SIZE=$(du -k "$OUT/MokiStudio-10.exe" | cut -f1)
echo
echo "Done. MokiStudio-10 for Windows is in your Home folder, in \"MokiStudio-10 for Windows\":"
echo "  $OUT/MokiStudio-10.exe  (${SIZE} KB)"
echo "Copy MokiStudio-10.exe to the Windows computer and double-click it."
if [ -d "$OUT/DRUMKITS" ];then echo "For acoustic drums, copy the DRUMKITS folder into Documents\\Moki Studio\\DRUMKITS.";fi
echo "Windows may say it is from an unknown publisher: click More info, then Run anyway."
