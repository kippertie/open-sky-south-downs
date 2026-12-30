#!/bin/bash
set -eu
qa="$PWD/../atlas-check"
export OPEN_SKY_SUBSET="$qa/subset.bin"
flags=(-O3)
if [[ "${SANITIZE:-0}" == 1 ]]; then flags=(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined);fi
clang++ -std=c++17 -fblocks "${flags[@]}" -DSOUTH_DOWNS_PILOT -DOPEN_SKY_ATLAS_PREVIEW -Isky/src atlas/country/measure.cpp sky/src/Land.cpp -lz -o "$qa/measure"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$qa/measure" "$qa/Survey.app/Contents/Resources" "$qa/$1.csv" "${@:2}"
