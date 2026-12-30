#!/bin/sh
# With optional .pages files, also run an end-to-end mesh smoke test.
set -eu
if [ "$#" -lt 4 ]; then
  echo "usage: test.sh simulator_root original_resources XC_dir scratch_dir [selected.pages ...]" >&2
  exit 2
fi
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$1
base=$2
expanded=$3/Journeys.bin
mkdir -p "$4"
stage=$(mktemp -d "$4/traffic-tests.XXXXXXXX")
shift 4
"${CXX:-clang++}" -O3 -std=c++17 -DSOUTH_DOWNS_PILOT -I"$root/src" "$here/verify.cpp" -lz -o "$stage/verify"
"$stage/verify" "$base" "$expanded"
if [ "$#" -gt 0 ]; then
  obj=$root/build/verify
  "${CXX:-clang++}" -O3 -std=c++17 -DSOUTH_DOWNS_PILOT -I"$root/src" "$here/draw.cpp" \
    "$obj/Life.cpp.o" "$obj/Land.cpp.o" "$obj/Weather.cpp.o" "$obj/Flight.cpp.o" -lz -Wl,-dead_strip -o "$stage/draw"
  "$stage/draw" "$base" "$expanded" "$@"
fi
