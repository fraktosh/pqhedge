#!/usr/bin/env bash
set -euo pipefail

repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
scratch=$(mktemp -d "${TMPDIR:-/tmp}/pqhedge-generator-test.XXXXXX")
trap 'rm -rf "$scratch"' EXIT

mkdir "$scratch/tools"
ln -s "$repo/Makefile" "$repo/algorithms" "$repo/harness" "$scratch/"
cp "$repo"/tools/{gen_static_test.py,algo_registry.json} "$scratch/tools/"
cd "$scratch"

rsp=vectors/rsp/symmetric/ASCON/asconhashv12.rsp
make test-asconhashv12 > before.log 2>&1
grep -F '100 vectors, 0 failures' before.log
test "$(grep -c '^count = ' "$rsp")" -eq 100
cp "$rsp" expected.rsp

make static-test-asconhashv12
cmp expected.rsp "$rsp"
(
    cd vectors/static/asconhashv12
    cc -O2 -std=c11 -I. ./*.c -o test
    ./test | grep -F 'Test Successful (1 KAT vector(s))'
)

make static-test-asconhashv12 STATIC_KATNUM=3 STATICDIR="$scratch/static-three"
grep -Eq '^#define N_KAT +3$' static-three/asconhashv12/test_vectors_asconhashv12.h
make test-asconhashv12 > after.log 2>&1
grep -F '100 vectors, 0 failures' after.log
cmp expected.rsp "$rsp"
