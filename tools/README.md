# <picture><source media="(prefers-color-scheme: dark)" srcset="../docs/images/pqhedge-icon.svg"><img src="../docs/images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> `tools/` — generators, batch runners, benchmarks and report scripts

Everything here is driven from the repository root (`make …` or `python3 -I tools/<script>`); the long-form
documentation of the static-test flow lives in [`../docs/static-tests.md`](../docs/static-tests.md).

| Script | What it does | Typical use |
|---|---|---|
| [`algo_registry.json`](algo_registry.json) | Registry of 281 variants, with the family, API, source folders and test vector path for each | updated when a family or variant is added |
| [`gen_static_test.py`](gen_static_test.py) | Builds a self-contained, no-file-I/O test folder `vectors/static/<variant>/` (KAT vectors baked into C arrays) | `make static-test-<variant>`; see [`../docs/static-tests.md`](../docs/static-tests.md) |
| [`run_all_static_kat.sh`](run_all_static_kat.sh) | Static tests are generated, compiled and run, with one result recorded per variant. Bash 4 or newer is required. | `bash tools/run_all_static_kat.sh --targets mlkem` |
| [`selftest_run_all_static_kat.sh`](selftest_run_all_static_kat.sh) | Batch runner checks for stack limits, error handling and platform skips | `bash tools/selftest_run_all_static_kat.sh` |
| [`selftest_gen_static_test.sh`](selftest_gen_static_test.sh) | Verification that static test generation leaves the dynamic vectors unchanged | `bash tools/selftest_gen_static_test.sh` |
| [`profiling_commands/`](profiling_commands) | Cycle-counter snippets baked into static tests for RISC-V (CVA6) targets | `make static-test-<variant> PROFILING=cva6` |
| [`bench/`](bench) | Host benchmark: time, heap, stack, RSS and code size per operation (`run_bench.py`, `bench.c`, `report*.py`, variant lists) | `make bench-l1` (additional signatures, level 1), `make bench-fips` (ML-KEM / ML-DSA / SLH-DSA / Falcon / HQC / FN-DSA) |
| [`gen_size_table.py`](gen_size_table.py) | pk / sk / ct-or-signature sizes of every registry variant from its compiled `api.h` constants; writes `results/sizes.csv` and the marked tables in the READMEs | `make results-update` |
| [`collect_results.py`](collect_results.py) | Turns benchmark JSON and static-test logs into `results/benchmark.csv` and `results/static_kat_status.csv` | `make results-update` |
| [`plot_results.py`](plot_results.py) | Draws `docs/figures/time_per_operation.png` and `docs/figures/sizes.png` from `results/benchmark.csv` | `make results-update` |
| [`check_links.py`](check_links.py) | Checks that every relative link and anchor in the Markdown files resolves | `python3 -I tools/check_links.py` |
| `assemble_*.sh`, `build_*_main.sh` | One-off assembly of a ported family from its official package (MQOM, FAEST-R3) and generation of hand-run `main.c` files for older ports | see the header of each script and the family READMEs |

## Haraka-AES static tests on RISC-V

RISC-V binaries must be executable on the test host, either directly or through
an emulator. For example, with RISC-V GNU GCC installed and QEMU user-mode
execution configured on Linux, one known-answer test can be run with:

```bash
QEMU_CPU=rv64,zkne=true \
MAKEFLAGS="ARCH=riscv64 CC=riscv64-linux-gnu-gcc" \
CFLAGS="-O2 -std=c11 -I. -march=rv64gc_zkne -static" \
  bash tools/run_all_static_kat.sh --targets HARAKAAESp128fsimple \
    --kat-num 1 --cc riscv64-linux-gnu-gcc
```

The target architecture and generator compiler are passed through `MAKEFLAGS`.
The instruction-set option is passed through `CFLAGS` so it reaches both the
vector generator and the static test compiler. Settings supplied with
`--cc` and `--cflags` apply to compilation of the static test folder.
All six cases can be selected with `--targets slhdsa-haraka-aes`.

## Regenerating tables and figures

Linux, a C compiler and the GNU linker are required for the host benchmark. Process information and CPU affinity are obtained through Linux interfaces.

```bash
make bench-fips                        # idle machine; writes bench/results_fips_<date>/ (bench/ is git-ignored)
make results-update BENCH_FIPS_OUT=bench/results_fips_<date>
python3 -I tools/check_links.py        # after editing any README
```

The README tables between `<!-- BEGIN sizes:… -->` / `<!-- END sizes:… -->` markers are rewritten by
`tools/gen_size_table.py --update-readmes`; do not edit them by hand.
