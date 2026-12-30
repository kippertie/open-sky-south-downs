#!/bin/sh
# Exercise the live traffic, resource loaders and receiver in a command-line build.
set -eu
if [ "$#" -lt 2 ] || [ "$#" -gt 4 ]; then
  echo "usage: test-air.sh simulator_root resource_folder [scratch_dir [XC_folder]]" >&2
  exit 2
fi
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=$1/src
assets=$2
tmp=${3:-${TMPDIR:-/tmp}}
mkdir -p "$tmp"
stage=$(mktemp -d "$tmp/air-traffic.XXXXXXXX")
if [ "$#" -eq 4 ]; then
  # Before app assembly, combine the two real inputs under the temporary
  # test directory. Fail fast on missing data. Never fill a missing tile.
  base=$(CDPATH= cd -- "$assets" && pwd)
  pack=$(CDPATH= cd -- "$4" && pwd)
  assets=$stage/Resources
  mkdir "$assets"
  for name in Downs.bin Range.bin LashamHeight.bin Skyline.bin Air50.bin AirSurface.bin Crest.bin LadderFlow.tsv; do
    test -f "$base/$name" || { echo "Missing original resource $name" >&2; exit 1; }
    ln -s "$base/$name" "$assets/$name"
  done
  ln -s "$pack" "$assets/XC"
fi
probe=$stage/flight-test
echo "Air traffic probe $probe"
"${CXX:-clang++}" -O3 -std=c++17 -DSOUTH_DOWNS_PILOT -I"$src" "$here/flight-test.cpp" \
  "$src/Land.cpp" "$src/Weather.cpp" -lz -Wl,-dead_strip -o "$probe"
"$probe" "$assets" wind
"$probe" "$assets" 120 0 2 60
"$probe" "$assets" 3600 -1 3
"$probe" "$assets" 180 -4
"$probe" "$assets" 180 -5
"$probe" "$assets" 180 8
if [ "${EXTENDED:-0}" = 1 ]; then
  for preset in -3 2 -7 -8 9 10 -2 -6 7 11; do
    "$probe" "$assets" 1800 "$preset" 2
  done
fi
echo "Air traffic checks passed"
