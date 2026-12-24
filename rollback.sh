#!/bin/sh
set -eu
cd "$(dirname "$0")"
cp rollback-mouse-20261117/kernel/desktop.inc kernel/desktop.inc
cp rollback-mouse-20261117/scripts/vm.py scripts/vm.py
cp rollback-mouse-20261117/VERSION VERSION
./build.sh
