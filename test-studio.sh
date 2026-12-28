#!/bin/sh
# Host-only checks for Moki Studio (0.29.0; mastering 0.29.1). No VM and no sound card needed; needs g++ only.
set -eu
cd "$(dirname "$0")"
mkdir -p build build/studio-shots
# 0.29.1: the mastering chain against floating point (filters, crossovers, compressor, limiter, loudness)
g++ -std=c++20 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_master.cpp -o build/studio-master
./build/studio-master
# 0.29.2: USB sticks through B: (the host tool, the bigger B:, music in, new files out)
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tools/moki_exchange.cpp -o build/moki-exchange
python3 tests/usb_bridge_test.py
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio.cpp -o build/studio-tests
./build/studio-tests
# 0.31.0: Moki Studio for Windows - the shared host, run here with a pretend computer, and the
# Windows part compile-checked against stand-in Windows headers (it is built for real by build-windows.sh)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Iinclude tests/win_host_test.cpp -o build/win-host-test
./build/win-host-test build/win-shots
g++ -std=c++20 -fsyntax-only -Wall -Wextra -Werror -Itests/winstub windows/win32_main.cpp
g++ -std=c++20 -fsyntax-only -Wall -Wextra -Iinclude -D_WIN32 windows/host.cpp
# 0.32.0: the spectrum analyzer
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_spectrum.cpp -o build/studio-spectrum
./build/studio-spectrum
# 0.32.0: Remove time, Trim start, Remove track, song markers
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_edit.cpp -o build/studio-edit
./build/studio-edit
# 0.34.0: the drum machine (styles, kit, bars, swing, rendering in any blocks, the song file) and punch-in
g++ -std=c++20 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_drums.cpp -o build/studio-drums
./build/studio-drums
# 0.33.2: auto-tune (pitch, keys, tuning, singing it)
g++ -std=c++20 -O2 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_pitch.cpp -o build/studio-pitch
./build/studio-pitch
# 0.29.9: the track effects (gate, EQ, compressor, reverb, delay)
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_trackfx.cpp -o build/studio-trackfx
./build/studio-trackfx
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude tests/studio_ac97.cpp -o build/studio-ac97
ASAN_OPTIONS=detect_leaks=0 ./build/studio-ac97
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Wno-misleading-indentation -Iinclude tests/studio_gui.cpp -o build/studio-gui
ASAN_OPTIONS=detect_leaks=0 ./build/studio-gui build/studio-shots
echo "Screenshots (PPM) are in build/studio-shots/"
# 0.101.0: ended in the middle of a recording
sed -n '/^void stp_silence(){/,/^}/p' kernel/stp.inc > build/stp_silence.inc
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/studio_silence.cpp -o build/studio-silence && ASAN_OPTIONS=detect_leaks=0 ./build/studio-silence
