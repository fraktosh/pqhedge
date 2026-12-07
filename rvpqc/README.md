# rvpqc — RISC-V scalar assembly for NIST PQC (thesis work)

Thesis work on top of pqhedge (formerly VLSPQC), based on upstream commit `6aa402d`.
Goal: hand-written RV32 assembly using the scalar crypto extensions
(`Zbkb/Zbkc/Zbkx/Zknh`), verified on Spike and measured in cycles on CVA6.

## Layout

```
rvpqc/
├── platform/cva6/   bare-metal runtime: crt0.S, link.ld, hal_io.c/.h (HTIF or -DHAL_UART), hal_perf.h (mcycle/minstret)
├── tests/smoke.c    runtime smoke test (startup, printing, counters, clmul)
├── scripts/         run_spike.sh (correctness), run_cva6.sh (cycle counts)
└── cva6/            everything needed to rebuild the CVA6 simulator on macOS
    ├── target-rvpqc32_axi/   copy into cva6/config/target/rvpqc32_axi (profile_perf32_axi + ZKN=1)
    ├── spike-macos.patch     2 fixes to CVA6's vendored Spike (apply in verif/core-v-verif)
    ├── compiler-yml.patch    toolchain path + rvpqc32_axi toolchain entry
    └── setenv-sh.patch       Verilator / Spike / venv paths
```

## Status (2026-12-07): Step 0

| Check | Result |
|---|---|
| `scripts/run_spike.sh smoke` | `[smoke] PASS` |
| `scripts/run_spike.sh mlkem512` | `Test Successful (1 KAT vector(s))` |
| `scripts/run_cva6.sh` | `*** SUCCESS ***` after 1,762,964 cycles (whole program incl. startup and UART printing) |

Toolchain: xPack GCC 14.2.0 (`riscv-none-elf-`), Spike 1.1.1-dev, Verilator 5.050,
CVA6 `27a2760ee` target `rvpqc32_axi`. Host: Intel Mac, macOS 13.

Next: per-operation cycle counts (keygen / encaps / decaps) with `read_mcycle()`.
