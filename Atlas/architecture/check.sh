#!/bin/sh
set -eu
cd "$(dirname "$0")"
src=${SOURCE:-../sky/src}
data=${1:-preview.bin}
testbin=./architecture-test
flags=-O3
if [ "${SANITIZE:-0}" = 1 ]; then
    flags="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
    testbin="$testbin-san"
fi
set -- test.cpp
if [ -d "$data" ]; then
    set -- "$@" -DARCH_LIVE "$src/Land.cpp"
    testbin="$testbin-live"
fi
clang++ $flags -std=c++17 -I"$src" "$@" -o "$testbin"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$testbin" "$data" "$testbin-bad.bin"
