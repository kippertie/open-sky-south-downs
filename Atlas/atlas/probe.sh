#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
qa="$PWD/../atlas-check"
bin="$qa/Survey.app/Contents"
out="$qa/proof/${1:-check}"
# Keep further full resolution inspection sets alongside the Atlas cache.
if [[ ! -e "$out" && -n "${XC_CACHE:-}" && -d "${XC_CACHE%/cache}/inspect" ]]; then
    store="${XC_CACHE%/cache}/inspect/${1:-check}"
    mkdir -p "$store"
    ln -s "$store" "$out"
fi
mkdir -p "$out"
export OPEN_SKY_SUBSET="${OPEN_SKY_SUBSET:-$qa/subset.bin}"
export MTL_DEBUG_LAYER="${MTL_DEBUG_LAYER:-1}"
exec "$bin/MacOS/Survey" "${ATLAS_RESOURCES:-$bin/Resources}" "${2:-atlas/pilot.txt}" "$out"
