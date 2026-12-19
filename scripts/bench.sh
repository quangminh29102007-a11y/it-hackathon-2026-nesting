#!/usr/bin/env bash
# Benchmark the solver on a list of dataset files.
#   scripts/bench.sh DATA_DIR "file ids" TIME [extra nester options...]
# Prints one line per file and the total n / WA (lower WA is better).
set -euo pipefail
DATA=${1:?data dir}; IDS=${2:?ids}; T=${3:-20}; shift 3 || true
OUT=$(mktemp -d)
tot_n=0; tot_wa=0
for id in $IDS; do
  f="$DATA/set_${id}.json"
  ./nester "$f" "$OUT/$id.json" --time "$T" -q "$@" || true
  line=$(./validate "$f" "$OUT/$id.json" --quiet || true)
  n=$(sed -n 's/.* n=\([0-9]*\) .*/\1/p' <<<"$line")
  wa=$(sed -n 's/.*WA=\([0-9.]*\) .*/\1/p' <<<"$line")
  echo "$id $line"
  tot_n=$((tot_n + n)); tot_wa=$(python3 -c "print($tot_wa + $wa)")
done
echo "TOTAL n=$tot_n WA=$tot_wa"
