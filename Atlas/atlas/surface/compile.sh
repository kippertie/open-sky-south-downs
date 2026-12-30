#!/bin/bash
# Build outside the source tree. Keep the old library in place until a
# complete replacement is ready, so a failed rebuild is recoverable.
set -eu
cd "$(dirname "$0")/../.."
dst="${ATLAS_LIBFIELD:-${XC_CACHE%/cache}/tmp/libfield.dylib}"
mkdir -p "$(dirname "$dst")"
clang++ -std=c++17 -O3 -fno-math-errno -DNDEBUG -Wall -Wextra -dynamiclib \
    -DSOUTH_DOWNS_PILOT -Isky/src atlas/surface/paint.cpp atlas/surface/swatches.cpp -o "$dst.new"
mv "$dst.new" "$dst"
