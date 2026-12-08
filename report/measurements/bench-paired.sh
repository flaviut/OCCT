#!/usr/bin/env bash
set -euo pipefail
cd /home/user/dev/OCCT
scratch=$(dirname "$0")
mode=$1
runs=()
if [[ $mode == snapshot ]]; then
  out="$PWD/build/bench-libs/$2"
  [[ ! -e $out ]]
  mkdir -p "$out"
  cmake --build build --target TKDESTEP TKXCAF > "$out/build.log" 2>&1
  cp -a --reflink=auto build/lin64/gcc/lib/*.so* "$out/"
  git rev-parse HEAD > "$out/commit"
  exit
fi

run_input() {
  local run=$1 input=$2 cpu=$3 variant=$4
  local lib="$PWD/build/bench-libs/$variant" out="$scratch/$run" file
  mkdir -p "$out"
  case "$input" in
    eixoy) file=/tmp/occt-eixoy.N4mtXf/EixoY.STEP ;;
    voron) file="$scratch/Voron_2.4r2_Assembly.step" ;;
  esac
  LD_LIBRARY_PATH="$lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    /usr/bin/env time -f 'peak_rss_kib=%M' timeout 280s taskset -c "$cpu" \
    "$scratch/load" "$file" "$out/$input" > "$out/$input.log" 2>&1
  cmp "$scratch/baseline-$input.labels" "$out/$input.labels"
  "$scratch/geometry-diff" "$scratch/baseline-$input.brep" "$out/$input.brep" \
    "$out/$input.normalized" > "$out/$input.geometry"
  cmp "$out/$input.normalized.old" "$out/$input.normalized.new"
  rm "$out/$input.normalized.old" "$out/$input.normalized.new" "$out/$input.brep" "$out/$input.labels"
}

if [[ $mode == solo ]]; then
  run_input "$2" "$3" "$4" "$5"
  exit
fi

pair_a=$2
pair_b=$3
prefix=$4
pids=()
launch() {
  run_input "$prefix-$1" "$2" "$3" "$4" &
  pids+=("$!")
}

# Mirror both variants across the L3 groups without using SMT siblings.
launch a1 eixoy 1 "$pair_a"
launch b1 eixoy 7 "$pair_b"
launch a2 eixoy 8 "$pair_a"
launch b2 eixoy 2 "$pair_b"
launch a1 voron 3 "$pair_a"
launch b1 voron 9 "$pair_b"
launch a2 voron 10 "$pair_a"
launch b2 voron 4 "$pair_b"

status=0
for pid in "${pids[@]}"; do
  wait "$pid" || status=1
done
exit "$status"
