#!/usr/bin/env bash
# Build and run ML-KEM-512 on the CVA6 Verilator TestHarness (cycle counts).
# Needs the CVA6 simulator for target rvpqc32_axi (see rvpqc/cva6/ for the target and macOS patches).
# Usage: rvpqc/scripts/run_cva6.sh [max_cycles]
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
MAXCYC="${1:-50000000}"
export PATH="$HOME/riscv-tools/gcc/bin:$PATH"
M=rv32imac_zicsr_zicntr_zba_zbb_zbs_zbc_zbkb_zbkc_zbkx_zknh
P="$HERE/platform/cva6"
V="$ROOT/vectors/static/ml-kem-512"
SIM="${CVA6_SIM:-$HOME/riscv-tools/cva6/build/rvpqc32_axi/elab/sim_rtl_verilator_testharness/Variane_testharness}"
OUT="$HERE/build"; mkdir -p "$OUT/cva6_run"
[ -x "$SIM" ] || { echo "CVA6 simulator not found: $SIM"; exit 1; }
[ -d "$V" ] || (cd "$ROOT" && make static-test-ml-kem-512 STATIC_KATNUM=1)

# -DHAL_UART: the TestHarness does not answer HTIF print requests, so print via UART.
riscv-none-elf-gcc -O3 -march=$M -mabi=ilp32 -nostartfiles -static -ffreestanding \
  --specs=nosys.specs -Wno-unused-result -DHAL_UART -I"$P" -I"$V" \
  "$P/crt0.S" "$P/hal_io.c" "$V"/*.c -T "$P/link.ld" -Wl,--no-warn-rwx-segments \
  -lc -lgcc -o "$OUT/mlkem512_cva6.elf" 2>/dev/null

cd "$OUT/cva6_run"     # the simulator writes a large trace_rvfi_hart_00.dasm here
"$SIM" --seed 1 +debug_disable=1 "$OUT/mlkem512_cva6.elf" +tb_performance_mode \
  +elf_file="$OUT/mlkem512_cva6.elf" +time_out="$MAXCYC"
