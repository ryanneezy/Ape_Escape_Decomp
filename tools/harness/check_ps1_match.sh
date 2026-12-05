#!/bin/bash
# check_ps1_match.sh: prove the PS1 target is still byte-identical after a port change.
#
# The port lives in the same tree as the matching decomp. Every edit to src/ or include/ must leave the
# PS1 build (APE_NATIVE undefined) producing the retail bytes. This is the guard for that rule.
#
#   bash tools/harness/check_ps1_match.sh          # all images (slow, a few minutes)
#   bash tools/harness/check_ps1_match.sh main     # one image (fast path while iterating)
#
# Needs the toolchain (bash tools/setup_toolchain.sh) and the PAL disc dump in "Ape Escape (Europe)/".
# Exit 0 only if every requested image matches.
set -uo pipefail
cd "$(git rev-parse --show-toplevel 2>/dev/null || pwd)"

target="${1:-all}"
log="build/harness_match_${target}.log"
mkdir -p build

if [ ! -f "Ape Escape (Europe)/Ape Escape (Europe).bin" ]; then
    echo "SKIP: no disc dump in 'Ape Escape (Europe)/' (the PS1 match cannot be checked on this machine)" >&2
    exit 3
fi

if [ "$target" = "all" ]; then
    bash build.sh all 2>&1 | tee "$log"
    if grep -q "FAIL" "$log"; then
        echo "PS1 MATCH BROKEN: see build/logs/ for the failing image(s)" >&2
        exit 1
    fi
else
    if ! bash build.sh "$target" > "$log" 2>&1; then
        tail -40 "$log"
        echo "PS1 MATCH BROKEN for $target (full log: $log)" >&2
        exit 1
    fi
fi

# Native-only code must never reach the PS1 build: every APE_NATIVE block is invisible there by definition,
# but native-only files must not be picked up by the PS1 source globbing either.
native_hits=$(git ls-files src include | grep -E '(^|/)native_|\.(cpp|mm|m|swift|metal)$' | grep -v '^include/native_compat\.h$' || true)
if [ -n "$native_hits" ]; then
    echo "native-only files found under src/ or include/ (they belong in port/):" >&2
    echo "$native_hits" >&2
    exit 1
fi

echo "PS1 match OK ($target)"
