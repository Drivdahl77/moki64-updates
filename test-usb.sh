#!/bin/sh
# Host test of the USB (xHCI) driver against a simulated controller. Needs only g++.
set -eu
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Itests/btfw -Iinclude tests/usb.cpp -o build/usb-test
ASAN_OPTIONS=detect_leaks=0 ./build/usb-test
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/aicset.cpp -o build/aicset-test
./build/aicset-test
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Iinclude tests/disks.cpp -o build/disks-test
./build/disks-test
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Iinclude tests/power.cpp -o build/power-test
./build/power-test
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/ahci.cpp -o build/ahci-test
ASAN_OPTIONS=detect_leaks=0 ./build/ahci-test
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Wno-misleading-indentation -Iinclude tests/partitions.cpp -o build/partitions-test
./build/partitions-test
g++ -std=c++20 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -Iinclude tests/i2c.cpp -o build/i2c-test
ASAN_OPTIONS=detect_leaks=0 ./build/i2c-test
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined tests/wpa.cpp -o build/wpa-test
ASAN_OPTIONS=detect_leaks=0 ./build/wpa-test | grep -E "^(hmac1|psk_ieee)=" | grep -q -e "b617318655057264e28bc0b6fb378c8ef146be00" && echo "WPA primitive tests passed"
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined tests/wpa_hs.cpp -o build/wpa-hs-test
ASAN_OPTIONS=detect_leaks=0 python3 tests/wpa_check.py ./build/wpa-hs-test
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -D_GNU_SOURCE tests/wifikey.cpp -o build/wifikey-test && ./build/wifikey-test
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -D_GNU_SOURCE -Iinclude tests/smbkey.cpp -o build/smbkey-test && ./build/smbkey-test
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined tests/aicframe.cpp -o build/aicframe-test
ASAN_OPTIONS=detect_leaks=0 ./build/aicframe-test tests/aic_frames.bin
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined tests/hidmouse.cpp -o build/hidmouse-test
ASAN_OPTIONS=detect_leaks=0 ./build/hidmouse-test
g++ -std=c++20 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -Iinclude tests/attrib.cpp -o build/attrib-test && ASAN_OPTIONS=detect_leaks=0 ./build/attrib-test
g++ -std=c++20 -O1 -Wall -Wextra -fsanitize=address,undefined -Iinclude -Ikernel -Ithird_party/limine tests/attrib_shell.cpp -o build/attrib-shell-test && ASAN_OPTIONS=detect_leaks=0 ./build/attrib-shell-test
g++ -std=c++20 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -Iinclude tests/smb_host.cpp -o build/smb-host && ASAN_OPTIONS=detect_leaks=0 python3 tests/smb_test.py ./build/smb-host
