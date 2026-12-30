#!/bin/sh
# Native C++ test of the actual XC mesh, collision volumes and terrain pages.
set -eu
if [ "$#" -lt 3 ] || [ "$#" -gt 4 ]; then
    echo "usage: sh test.sh SIMULATOR PACK/XC SCRATCH [--partial]" >&2
    exit 2
fi
root=$(cd "$(dirname "$0")" && pwd)
src="$1/src"
pack=$2
mkdir -p "$3"
build=$(mktemp -d "$3/landmark-test.XXXXXX")
shift 3
case "$(uname -s)" in
    Darwin) link=-Wl,-dead_strip ;;
    *) link=-Wl,--gc-sections ;;
esac
"${CXX:-clang++}" -std=c++17 -O2 -DSOUTH_DOWNS_PILOT -I"$src" "$link" \
    "$root/test.cpp" "$src/Life.cpp" "$src/Land.cpp" -lz -o "$build/check"
"$build/check" "$pack" "$@"
