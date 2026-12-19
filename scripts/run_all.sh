#!/usr/bin/env bash
# Solve every *.json in a folder, validate each answer, write a CSV summary.
#   scripts/run_all.sh INPUT_DIR OUTPUT_DIR [SECONDS_PER_FILE=60] [MAX_FILES=0 (all)]
# Exit code 1 if any answer is INVALID (useful in CI).
set -uo pipefail
IN=${1:?input dir}; OUT=${2:?output dir}; T=${3:-60}; MAX=${4:-0}
NESTER=${NESTER:-./nester}; VALIDATE=${VALIDATE:-./validate}
mkdir -p "$OUT"
CSV="$OUT/summary.csv"
echo "file,valid,n,waste_mm2,utilization_pct,seconds" > "$CSV"
count=0; bad=0; tot_n=0
for f in "$IN"/*.json; do
  name=$(basename "$f" .json)
  t0=$(date +%s.%N)
  "$NESTER" "$f" "$OUT/$name.out.json" --time "$T" -q --svg "$OUT/$name.svg"
  t1=$(date +%s.%N)
  line=$("$VALIDATE" "$f" "$OUT/$name.out.json" --quiet)
  status=$?
  n=$(sed -n 's/.* n=\([0-9]*\) .*/\1/p' <<<"$line")
  wa=$(sed -n 's/.*WA=\([0-9.]*\) .*/\1/p' <<<"$line")
  ut=$(sed -n 's/.*utilization=\([0-9.]*\)%.*/\1/p' <<<"$line")
  sec=$(awk "BEGIN{printf \"%.2f\", $t1-$t0}")
  valid=$([ $status -eq 0 ] && echo yes || echo NO)
  [ $status -ne 0 ] && bad=$((bad+1))
  tot_n=$((tot_n + ${n:-0}))
  echo "$name,$valid,$n,$wa,$ut,$sec" >> "$CSV"
  echo "$name  $line  (${sec}s)"
  count=$((count+1))
  if [ "$MAX" -gt 0 ] && [ "$count" -ge "$MAX" ]; then break; fi
done
echo "solved $count file(s), total n = $tot_n, invalid = $bad  ->  $CSV"
[ $bad -eq 0 ]
