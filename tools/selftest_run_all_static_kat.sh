#!/usr/bin/env bash
set -euo pipefail

repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
scratch=$(mktemp -d "${TMPDIR:-/tmp}/pqhedge-runner-test.XXXXXX")
trap 'rm -rf "$scratch"' EXIT

if (( BASH_VERSINFO[0] < 4 )); then
    if "$BASH" "$repo/tools/run_all_static_kat.sh" --list > "$scratch/guard.log" 2>&1; then
        exit 1
    fi
    grep -F 'GNU Bash 4 or newer is required' "$scratch/guard.log"
    exit 0
fi

mkdir "$scratch/tools"
ln -s "$repo/Makefile" "$repo/algorithms" "$repo/harness" "$scratch/"
cp "$repo"/tools/{run_all_static_kat.sh,gen_static_test.py,algo_registry.json} "$scratch/tools/"
runner="$scratch/tools/run_all_static_kat.sh"

(
    ulimit -Ss 4096
    ulimit -Hs 4096
    "$BASH" "$runner" --targets asconhashv12 --log "$scratch/pass.log"
) > "$scratch/pass.out" 2>&1
grep -F 'clamping to 4096 KiB' "$scratch/pass.out"
grep -F 'Stack (KiB): requested 65536, effective 4096' "$scratch/pass.log"
grep -F 'result: 1 passed, 0 skipped, 0 failures' "$scratch/pass.log"

if "$BASH" "$runner" --targets asconhashv12 --cc /bin/false --log "$scratch/fail.log"; then
    exit 1
fi
grep -F 'result: FAILED -- 1 of 1 target(s) did not pass' "$scratch/fail.log"

if [[ $(uname -m) != riscv64 ]]; then
    stale="$scratch/vectors/static/HARAKAAESp128fsimple"
    mkdir -p "$stale"
    printf '#error stale output was compiled\n' > "$stale/main.c"
    "$BASH" "$runner" --targets HARAKAAESp128fsimple --log "$scratch/skip.log"
    grep -F 'result: 0 passed, 1 skipped, 0 failures' "$scratch/skip.log"
fi
