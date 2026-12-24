#!/bin/sh
# Host checks for SSH (0.81.0). Needs g++, python3 with "cryptography". For the login also OpenSSH's server and a user with a password here:
#   SSHD=/path/to/sshd TESTUSER=name TESTPASS=word ./test-ssh2.sh      (as root, on a computer that does not matter)
set -eu
cd "$(dirname "$0")"
mkdir -p build/bearssl-host
[ build/bearssl-host/lib.a -nt third_party/bearssl/src/inner.h ] || { find third_party/bearssl/src -name '*.c' | xargs -P 4 -I{} sh -c 'gcc -O2 -w -Ithird_party/bearssl/inc -Ithird_party/bearssl/src -c {} -o build/bearssl-host/$(echo {} | tr / _).o'; ar rcs build/bearssl-host/lib.a build/bearssl-host/*.o; }
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -Iinclude -isystem third_party/bearssl/inc tests/ssh2.cpp build/bearssl-host/lib.a -o build/ssh2-test
python3 tests/ssh2_test.py build/ssh2-test
