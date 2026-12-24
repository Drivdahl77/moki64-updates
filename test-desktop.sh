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
# the Wi-Fi watchdog (0.79.0)
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/wifiwatch.cpp -o build/wifiwatch && ./build/wifiwatch
# the Player (0.60.0)
mkdir -p build/player-shots
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wno-misleading-indentation -Iinclude -Itests tests/player_gui.cpp -o build/player-gui
./build/player-gui build/player-shots
echo "Screenshots (PPM) are in build/player-shots/"
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/wavconv.cpp -o build/wavconv && ./build/wavconv
