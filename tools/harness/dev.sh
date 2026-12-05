#!/bin/bash
# dev.sh: one entry point for the port's routine checks.
#   bash tools/harness/dev.sh match [image]        PS1 byte-match guard (default: all)
#   bash tools/harness/dev.sh hazards              hazard census vs baseline
#   bash tools/harness/dev.sh tasks [args]         task board (tasks.py)
#   bash tools/harness/dev.sh native               configure + build + unit tests (port/)
#   bash tools/harness/dev.sh parity [--scenario name]
#        run every scenario in traces/scenarios.json natively and diff against the recorded Redux traces
set -uo pipefail
cd "$(git rev-parse --show-toplevel 2>/dev/null || pwd)"
H=tools/harness
cmd="${1:-help}"; shift || true

case "$cmd" in
  match)   exec bash "$H/check_ps1_match.sh" "${1:-all}" ;;
  hazards)
    if [ -f docs/hazards.baseline.json ]; then
      exec python3 "$H/hazard_scan.py" --baseline docs/hazards.baseline.json --md build/hazards.md
    else
      echo "no baseline yet (task T01 creates docs/hazards.baseline.json)"; exec python3 "$H/hazard_scan.py"
    fi ;;
  tasks)   exec python3 "$H/tasks.py" "$@" ;;
  native)
    cmake -S port -B build/native -G Ninja -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Debug}" &&
    cmake --build build/native &&
    ctest --test-dir build/native --output-on-failure ;;
  parity)
    want=""
    if [ "${1:-}" = "--scenario" ]; then want="${2:-}"; fi
    [ -f traces/scenarios.json ] || { echo "traces/scenarios.json missing (task T04)"; exit 2; }
    [ -x build/native/ape_headless ] || { echo "build/native/ape_headless missing (task T16)"; exit 2; }
    cue="Ape Escape (Europe)/Ape Escape (Europe).cue"
    fail=0
    while IFS=$'\t' read -r name ticks args; do
      [ -n "$want" ] && [ "$name" != "$want" ] && continue
      exp="traces/redux_${name}.jsonl"; act="traces/native_${name}.jsonl"
      [ -f "$exp" ] || { echo "  MISSING $exp (record it with redux_trace.lua)"; fail=1; continue; }
      # shellcheck disable=SC2086
      build/native/ape_headless --disc "$cue" --vanilla --ticks "$ticks" --trace "$act" $args >/dev/null 2>"build/parity_${name}.log" \
        || { echo "  CRASH   $name (build/parity_${name}.log)"; fail=1; continue; }
      if python3 "$H/trace/trace_diff.py" "$exp" "$act" > "build/parity_${name}.diff"; then
        echo "  ok      $name"
      else
        echo "  DIVERGE $name (build/parity_${name}.diff)"; fail=1
      fi
    done < <(python3 -c '
import json
for s in json.load(open("traces/scenarios.json"))["scenarios"]:
    print("%s\t%d\t%s" % (s["name"], s["ticks"], s.get("native_args", "")))')
    exit $fail ;;
  *) sed -n 2,9p "$0" ;;
esac
