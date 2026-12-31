#!/bin/sh
# Host-only checks for the clock, Control Panel and start menu (0.18.0), and the shared
# clipboard and right-click menus (0.19.0), and the Calculator (0.24.0). Needs g++ only.
set -eu
cd "$(dirname "$0")"
mkdir -p build build/settings-shots
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/clock.cpp -o build/clock-tests
./build/clock-tests
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude tests/settings_gui.cpp -o build/settings-gui
./build/settings-gui build/settings-shots
echo "Screenshots (PPM) are in build/settings-shots/"
mkdir -p build/context-shots
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude tests/context_gui.cpp -o build/context-gui
./build/context-gui build/context-shots
echo "Screenshots (PPM) are in build/context-shots/"
# the Calculator (0.24.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/calc.cpp -o build/calc-tests
./build/calc-tests
mkdir -p build/calc-shots
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude tests/calc_gui.cpp -o build/calc-gui
./build/calc-gui build/calc-shots
echo "Screenshots (PPM) are in build/calc-shots/"
# the engine sound of Moki Flight (0.78.0)
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -Iinclude tests/synth.cpp -o build/synth-tests && ./build/synth-tests build/engine.wav
# only the part of the Dell Browser's picture that is new (0.102.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/rfb_hurt.cpp -o build/rfb-hurt && ./build/rfb-hurt
# stuck or not (0.108.2)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/stuck.cpp -o build/stuck && ./build/stuck
# the Dell's pieces, cut anywhere (0.108.1)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/rfb_link.cpp -o build/rfb-link && ./build/rfb-link
# who answers while a video stands still (0.106.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/witness.cpp -o build/witness && ./build/witness
# when a question to the Dell is said again (0.104.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/nudge.cpp -o build/nudge && ./build/nudge
# why a video in the Dell Browser stood still (0.103.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/waits.cpp -o build/waits && ./build/waits
# the Wi-Fi card's buffers (0.102.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/rxline.cpp -o build/rxline && ./build/rxline
# the Task Manager's sums (0.101.0)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/taskview.cpp -o build/taskview && ./build/taskview
# the Wi-Fi watchdog (0.79.0)
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/wifiwatch.cpp -o build/wifiwatch && ./build/wifiwatch
# the Player (0.60.0)
mkdir -p build/player-shots
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude -Itests tests/player_gui.cpp -o build/player-gui
./build/player-gui build/player-shots
echo "Screenshots (PPM) are in build/player-shots/"
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/wavconv.cpp -o build/wavconv && ./build/wavconv
# 0.84.2: songs on a thumb drive
sed -n '/^uint8_t src_window\[/,/^}/p' kernel/hda.inc > build/song_b_part.inc
python3 tools/mkstick.py build/song-t.img 0.0625 mbr 1
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-variable -Iinclude tests/song_b.cpp -o build/song_b && xz -dc tests/data/exfat-4k.img.xz > build/song-x.img && ./build/song_b build/song-t.img build/song-x.img
# 0.84.2: formatting a drive, small and large (the image is sparse)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Iinclude tests/fat32_format.cpp -o build/fat32-format
for m in 50 256 1024 15000 60000; do rm -f build/ff.img; truncate -s ${m}M build/ff.img; ./build/fat32-format build/ff.img; python3 tests/fat32_check.py build/ff.img | tail -1; done
# 0.84.2: discs, and the disc drive on a SATA port
for k in plain joliet ridge; do python3 tools/mkiso.py build/$k.iso $k; done; python3 tools/mkiso.py build/movie.iso joliet movie
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude -Itests tests/disc.cpp -o build/disc && ./build/disc build/plain.iso build/joliet.iso build/ridge.iso build/movie.iso
# 0.86.0: MP3 songs, compared with what ffmpeg makes of them
if command -v ffmpeg >/dev/null; then
 bash tools/make_mp3s.sh build/mp3s
 g++ -std=c++20 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/mp3.cpp -o build/mp3
 A=(); for f in build/mp3s/*.mp3; do A+=("$f" "${f%.mp3}.pcm"); done; ASAN_OPTIONS=detect_leaks=0 ./build/mp3 "${A[@]}"
fi
# 0.87.0: making MP3s
g++ -std=c++20 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Wno-unused-function -Iinclude tests/mp3_make.cpp -o build/mp3_make && ASAN_OPTIONS=detect_leaks=0 ./build/mp3_make
# 0.88.0: mastering songs, beside what Moki Studio itself makes
g++ -std=c++20 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/song_master.cpp -o build/song_master && ASAN_OPTIONS=detect_leaks=0 ./build/song_master
# 0.85.0: burning, in a strict pretend burner; the disc is then read by a judge that knows nothing of MOKI
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude -Itests tests/burn.cpp -o build/burn && mkdir -p build/titles && ASAN_OPTIONS=detect_leaks=0 ./build/burn build/burnt.iso build/burnsrc build/titles
python3 tests/iso_judge.py build/burnt.iso build/burnsrc
# 0.111.0: the titles of music CDs, read by GNU libcdio (LIBCDIO=its source folder)
if [ -n "${LIBCDIO:-}" ]; then
 mkdir -p build/cdio/cdio; echo '#define CDIO_VERSION "x"
#define LIBCDIO_VERSION_NUM 220' > build/cdio/cdio/version.h
 gcc -w -DHAVE_STDLIB_H -DHAVE_STRING_H -DHAVE_STDINT_H -DHAVE_STDBOOL_H -DHAVE_SYS_TYPES_H -include string.h -include stdlib.h -include stdio.h -Ibuild/cdio -I"$LIBCDIO/include" -I"$LIBCDIO/lib/driver" tests/cdtext_judge.c "$LIBCDIO/lib/driver/cdtext.c" -o build/cdtext_judge && ./build/cdtext_judge build/titles/*.cdt
fi
bash tools/optical_part.sh > build/optical_part.inc
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude -Itests tests/optical.cpp -o build/optical && ASAN_OPTIONS=detect_leaks=0 ./build/optical build/joliet.iso
