#!/bin/sh
# Arguments are directories. The fourth is the XC folder in the output pack.
set -eu
if [ "$#" -ne 4 ]; then
  echo "usage: build.sh pipeline_root simulator_root scratch_dir output_XC_dir" >&2
  exit 2
fi
export LC_ALL=C
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
input=$1
src=$2/src
scratch=$3
dest=$4
mkdir -p "$scratch" "$dest"
stage=$(mktemp -d "$scratch/traffic.XXXXXXXX")
echo "Traffic work directory $stage"
"${PYTHON:-python3}" -B "$here/extract.py" "$input" "$stage"
"${PYTHON:-python3}" -B "$here/merge.py" "$input/extent.json" "$stage"
"${CXX:-clang++}" -O3 -std=c++17 -Wall -Wextra -I"$src" "$here/pack.cpp" -lz -o "$stage/pack"
"$stage/pack" "$dest/Journeys.bin" "$stage"/merged/*.raw
