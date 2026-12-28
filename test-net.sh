#!/bin/sh
# Host-only network and Browser checks (0.20.0, 0.21.0, 0.22.0). No VM needed; needs gcc/g++.
# The driver and parser tests always run. The whole-stack tests run over a TAP interface
# against Linux when run as root with /dev/net/tun (otherwise they are skipped).
set -eu
cd "$(dirname "$0")"
mkdir -p build/net-objects
SAN="-fsanitize=address,undefined -fno-omit-frame-pointer"
for f in third_party/lwip/src/core/*.c third_party/lwip/src/core/ipv4/*.c third_party/lwip/src/netif/ethernet.c; do
 o=build/net-objects/$(echo "$f" | tr '/' '_').o
 gcc -std=c11 -O1 -g $SAN -Ithird_party/lwip-port/include -Ithird_party/lwip/src/include -c "$f" -o "$o"
done
g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Iinclude -Ithird_party/lwip-port/include -Ithird_party/lwip/src/include \
 tests/net_host.cpp build/net-objects/*.o -o build/net-host
g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Wno-misleading-indentation -Iinclude -Ithird_party/lwip-port/include -Ithird_party/lwip/src/include \
 tests/net_shell.cpp build/net-objects/*.o -o build/net-shell
g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Wno-misleading-indentation -Iinclude tests/html.cpp -o build/html-tests
g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Wno-misleading-indentation -Iinclude tests/css.cpp -o build/css-tests
g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Wno-misleading-indentation -Iinclude -Ithird_party/lwip-port/include -Ithird_party/lwip/src/include \
 tests/web_gui.cpp build/net-objects/*.o -o build/web-gui
g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Iinclude tests/rtw8821c.cpp -o build/rtw-tests
mkdir -p build/web-shots
./build/net-host
./build/html-tests
./build/css-tests
# pictures: needs Pillow and ImageMagick to make the sample files
if python3 -c "import PIL" 2>/dev/null && command -v convert >/dev/null; then
  g++ -std=c++20 -O1 -g $SAN -Wall -Wextra -Werror -Iinclude tests/image.cpp -o build/image-tests
  mkdir -p build/imgt && (cd build/imgt && python3 ../../tests/make_images.py) && ./build/image-tests build/imgt
fi
g++ -std=c++20 -O2 -fsanitize=address,undefined -Iinclude tests/html_fuzz.cpp -o build/html-fuzz
ASAN_OPTIONS=detect_leaks=0 ./build/html-fuzz 20000
./build/rtw-tests
./build/web-gui build/web-shots
# pictures over a bad connection (0.103.0), without the slow address checks
mkdir -p build/net-loss-objects
for f in third_party/lwip/src/core/*.c third_party/lwip/src/core/ipv4/*.c third_party/lwip/src/netif/ethernet.c; do gcc -std=c11 -O2 -Ithird_party/lwip-port/include -Ithird_party/lwip/src/include -c "$f" -o build/net-loss-objects/$(basename "$f").o; done
g++ -std=c++20 -O2 -Wall -Wextra -Wno-misleading-indentation -Iinclude -Ithird_party/lwip-port/include -Ithird_party/lwip/src/include tests/net_loss.cpp build/net-loss-objects/*.o -o build/net-loss
[ "$(id -u)" = 0 ] && [ -e /dev/net/tun ] && python3 scripts/net_loss.py "$PWD/build/net-loss"
python3 scripts/net_tap_test.py build/net-host build/net-shell "build/web-gui build/web-shots"
echo "Browser screenshots (PPM) are in build/web-shots/"
