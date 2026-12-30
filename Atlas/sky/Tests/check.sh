#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests
data="${1:-$PWD/build/Open Sky Atlas.app/Contents/Resources}"
data="$(cd "$data" && pwd)"
out="${2:-build/verify}"
flags=(-std=c++17 -O2 -mmacosx-version-min=13.0 -fblocks -DSOUTH_DOWNS_PILOT -Isrc)
for test in AdaptiveDetail Runner Footpaths Launch; do
    clang++ "${flags[@]}" "Tests/$test.cpp" "$out"/{Land,Flight,Weather,Life}.cpp.o -lz -o "build/tests/$test"
    (
        cd build/tests
        mkdir -p "$test.work"
        cd "$test.work"
        ln -sfn "$data" Data
        if [[ "$test" == Launch ]]; then
            "../$test" "$data" > result.txt
        else
            "../$test" > result.txt
        fi
        tail -n 3 result.txt
    )
done
for test in CrestMorph CrestMap Exterior Woodland; do
    clang++ "${flags[@]}" "Tests/$test.cpp" "$out"/{Land,Flight,Weather,Life,Aircraft,Cockpit}.cpp.o -lz -o "build/tests/$test"
    "build/tests/$test" "$data"
done
