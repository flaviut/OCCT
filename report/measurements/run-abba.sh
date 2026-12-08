#!/usr/bin/env bash
set -euo pipefail
cd /home/user/dev/OCCT
d=$(dirname "$0")
base=$1
candidate=$2
trial=$3
affinity=${4:-0-11}
for model in eixoy voron; do
  for pair in 1:control 1:candidate 2:candidate 2:control; do
    n=${pair%:*}
    lib=$base
    run=$trial-control-$n
    if [[ ${pair#*:} == candidate ]]; then
      lib=$candidate
      run=$trial-$n
    fi
    bash "$d/bench-paired.sh" solo "$run" "$model" "$affinity" "$lib"
  done
done
