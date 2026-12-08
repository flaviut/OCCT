#!/usr/bin/env bash
set -euo pipefail

if (( $# != 5 )); then
  printf 'Usage: bash %s ORIGINAL_ROOT PATCHED_ROOT EIXOY_STEP VORON_STEP OUTPUT_DIR\n' "$0" >&2
  exit 2
fi

original=$(realpath "$1")
patched=$(realpath "$2")
eixoy=$(realpath "$3")
voron=$(realpath "$4")
mkdir -p "$5"
out=$(realpath "$5")
src=$(cd "$(dirname "$0")" && pwd)

printf '%s  %s\n' \
  ece26aa23000f7a1e744f605b0d5c29046ca37e1d89acb35f865201867e00bc0 "$eixoy" \
  06b372e40217caa1a7d1f516cb74887247f809e41e1e389f740f290e98441b55 "$voron" |
  sha256sum -c -

compile() {
  local root=$1 name=$2 compiler lib inc
  cmake --build "$root/build" --target TKDESTEP TKXCAF
  compiler=$(awk -F= '/^CMAKE_CXX_COMPILER:FILEPATH=/ {print $2}' "$root/build/CMakeCache.txt")
  lib="$root/build/lin64/gcc/lib"
  inc="$root/build/include/opencascade"
  ccache "$compiler" -std=c++17 -O3 -DNDEBUG -I"$inc" "$src/load.cpp" -L"$lib" \
    -lTKDESTEP -lTKXCAF -lTKXSBase -lTKLCAF -lTKCDF -lTKBRep -lTKMath -lTKernel \
    -o "$out/load-$name"
  ccache "$compiler" -std=c++17 -O3 -DNDEBUG -I"$inc" "$src/geometry-diff.cpp" -L"$lib" \
    -lTKBRep -lTKMath -lTKernel -o "$out/compare-$name"
}

measure() {
  local model=$1 input=$2 variant=$3 root=$4 cpus=$5 trial=$6
  local stem="$out/$model-$variant-$trial"
  LD_LIBRARY_PATH="$root/build/lin64/gcc/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    env time -f 'peak_rss_kib=%M' timeout 280s taskset -c "$cpus" \
    "$out/load-$variant" "$input" "$stem" > "$stem.log" 2>&1
}

compile "$original" original
compile "$patched" patched
for model in eixoy voron; do
  for trial in 1 2; do
    measure "$model" "${!model}" original "$original" "${ORIGINAL_CPU:-6}" "$trial"
  done
  for trial in 1 2; do
    measure "$model" "${!model}" patched "$patched" "${PATCHED_CPUS:-0-11}" "$trial"
    old="$out/$model-original-1"
    new="$out/$model-patched-$trial"
    cmp "$old.labels" "$new.labels"
    LD_LIBRARY_PATH="$original/build/lin64/gcc/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
      "$out/compare-original" "$old.brep" "$new.brep" "$new.normalized" > "$new.geometry"
    cmp "$new.normalized.old" "$new.normalized.new"
  done
done
printf 'Geometry, topology and XCAF fingerprints match. Timings: %s/*.log\n' "$out"
