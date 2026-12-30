#!/bin/sh
set -eu
src=${SOURCE:?Set SOURCE to the Open Sky src directory}
flags=-O3
name=./garden-check
if [ "${SANITIZE:-0}" = 1 ]; then
    flags="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
    name=./garden-check-san
fi
clang++ -std=c++17 $flags -I"$src" "$(dirname "$0")/verify.cpp" "$src/Land.cpp" -lz -o "$name"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$name" "$@"
