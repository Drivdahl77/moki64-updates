#!/bin/sh
# Host checks for secure pages with TLS 1.3 (0.80.0): include/tls13.hpp against OpenSSL. Needs g++, python3 and openssl.
set -eu
cd "$(dirname "$0")"
mkdir -p build/bearssl-host
[ build/bearssl-host/lib.a -nt third_party/bearssl/src/inner.h ] || { find third_party/bearssl/src -name '*.c' | xargs -P 4 -I{} sh -c 'gcc -O2 -w -Ithird_party/bearssl/inc -Ithird_party/bearssl/src -c {} -o build/bearssl-host/$(echo {} | tr / _).o'; ar rcs build/bearssl-host/lib.a build/bearssl-host/*.o; }
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude -Ithird_party/bearssl/inc tests/tls13.cpp build/bearssl-host/lib.a -o build/tls13-test
python3 tests/tls13_test.py build/tls13-test
