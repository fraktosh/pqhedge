#!/usr/bin/env bash
# Build and run a test on Spike (correctness).
# Usage: rvpqc/scripts/run_spike.sh [smoke|mlkem512]     (run from anywhere)
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"          # .../rvpqc
ROOT="$(cd "$HERE/.." && pwd)"                    # repo root
MODE="${1:-smoke}"
export PATH="$HOME/riscv-tools/gcc/bin:$HOME/riscv-tools/spike/bin:$PATH"
CC=riscv-none-elf-gcc
M=rv32imac_zicsr_zicntr_zba_zbb_zbs_zbc_zbkb_zbkc_zbkx_zknh
P="$HERE/platform/cva6"
OUT="$HERE/build"; mkdir -p "$OUT"
FLAGS=(-O3 -march=$M -mabi=ilp32 -nostartfiles -static -ffreestanding)
LINK=(-T "$P/link.ld" -Wl,--no-warn-rwx-segments)

case "$MODE" in
  smoke)
    $CC "${FLAGS[@]}" -fno-builtin-printf -I"$P" "$P/crt0.S" "$P/hal_io.c" "$HERE/tests/smoke.c" \
        "${LINK[@]}" -lgcc -o "$OUT/smoke.elf"
    ELF="$OUT/smoke.elf" ;;
  mlkem512)
    V="$ROOT/vectors/static/ml-kem-512"
    [ -d "$V" ] || (cd "$ROOT" && make static-test-ml-kem-512 STATIC_KATNUM=1)
    $CC "${FLAGS[@]}" --specs=nosys.specs -Wno-unused-result -I"$P" -I"$V" \
        "$P/crt0.S" "$P/hal_io.c" "$V"/*.c "${LINK[@]}" -lc -lgcc -o "$OUT/mlkem512_spike.elf" 2>/dev/null
    ELF="$OUT/mlkem512_spike.elf" ;;
  *) echo "usage: $0 [smoke|mlkem512]"; exit 2 ;;
esac

spike --isa=$M "$ELF"
