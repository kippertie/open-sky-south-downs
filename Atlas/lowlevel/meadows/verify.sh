#!/bin/sh
set -eu
src=${SOURCE:?Set SOURCE to the app source directory}
flags=-O3
test=./meadow-check
if [ "${SANITIZE:-0}" = 1 ]; then
    flags="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
    test=./meadow-check-san
fi
clang++ -std=c++17 $flags -I"$src" "$(dirname "$0")/inspect.cpp" "$src/Land.cpp" -lz -o "$test"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$test" "$@"
