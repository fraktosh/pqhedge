# <picture><source media="(prefers-color-scheme: dark)" srcset="images/pqhedge-icon.svg"><img src="images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> Running things

The commands are run from the repository root, the directory containing the top-level `Makefile`.

Three terms are used throughout these guides:

- **Known-answer test (KAT):** a check that runs a cryptographic operation with fixed inputs and verifies that every output byte matches an expected answer.
- **Test vector:** one recorded set of inputs and expected outputs (for example, one key pair, message, signature, or shared secret).
- **Static test:** a self-contained C program (`main.c`, generated vector headers, and copied algorithm sources) with no file I/O, suited for bare-metal, FPGA, or RISC-V targets.

### Requirements

| Tool | Required for | Notes |
|---|---|---|
| C11 compiler (`gcc` or `cc`) | All dynamic and static tests | On macOS, GNU Make's built-in `CC=cc` overrides `CC ?= gcc` in the `Makefile`, so `cc` (Apple Clang) is used unless `CC=...` is passed explicitly. |
| GNU Make | All `make` targets | Tested with GNU Make 3.81+ (macOS) and 4.3 (Linux). |
| Python 3 | Static-test generation, result tables, figures, and link checks | Not needed for plain dynamic `make test-*` targets. |
| Matplotlib | Plotting benchmark and size figures | Required by `tools/plot_results.py`. |
| GNU Bash 4 or newer | `tools/run_all_static_kat.sh` | Stock macOS ships Bash 3.2, which lacks associative arrays (`declare -A`). |
| Linux and GNU binutils (`ld`) | `tools/bench/` host benchmarks | Uses Linux `/proc`, `sched_setaffinity`, `MAP_STACK`, and GNU `ld --wrap`. |
| RISC-V (`rv64gc_zkne`) | `slhdsa-haraka-aes` | Requires `aes64esm`; skipped on non-`riscv64` hosts. Static builds also require `-DSPX_HARAKA_RVAES_ACCEL` (carried in `tools/algo_registry.json` and `tools/run_all_static_kat.sh` on updated tooling revisions; see [`../tools/README.md`](../tools/README.md)). |

## First run

Start with one small standardized algorithm to confirm the toolchain works:

```bash
make test-ml-kem-512
```

On a clean checkout, 100 vectors are written to `vectors/rsp/kem/ML-KEM/ml-kem-512.rsp` and the test programs are built under `build/`. Key generation and both sides of the exchange are checked for each vector. Success is reported as `100 vectors, 0 failures` with exit status `0`.

## How it works in one minute

Each algorithm is tested in two phases (details: [`kat-format.md`](kat-format.md)):

1. **Generate** — a generator (`harness/gen/PQCgenKAT_*.c`) runs the algorithm with a deterministic AES-256-CTR DRBG starting from a fixed seed and writes a `.rsp` file to `vectors/rsp/`. Because the inputs are fixed, two independent runs with the same `KATNUM` and `MLEN` produce identical `.rsp` files. When generated vectors are replayed, repeatability is checked. The published Falcon round-3 vectors are replayed by their own official targets.
2. **test** — a runner (`harness/gen/main_*.c`) reads the `.rsp` back, replays every operation, and compares each output byte for byte.

Both phases are run by `make test-<x>`. For a **static test**, the vectors are stored in C header files beside a generated `main.c` under `vectors/static/<variant>/`. The resulting program can be run without a filesystem. See [static tests](static-tests.md).

### Changing the vector count safely

`KATNUM`, `MLEN`, and the output path (`RSP_PATH`) are compiled directly into each generator binary under `build/`. Passing a different `KATNUM` without clearing stale artifacts can reuse an old binary or read a shorter `.rsp` file while still exiting `0`. Similarly, passing `RSPDIR=...` alone does **not** redirect output because the old path remains baked into the binary.

When the dynamic vector count is changed, both the old binaries and their generated vector files can be cleared with `make clean clean-rsp`. Fresh output paths can also be passed for both directories:

```bash
test_dir=$(mktemp -d)
make BUILD="$test_dir/build" RSPDIR="$test_dir/rsp" KATNUM=10 test-ml-kem-512
```

Static generation is performed in its own temporary build and vector directories on updated tooling revisions. The dynamic files are left in place. On baseline revisions without that isolation, `make static-test-*` rewrites the matching `vectors/rsp/` file at `STATIC_KATNUM=1`. Because `tools/run_all_static_kat.sh` checks whether `vectors/static/<variant>/main.c` exists rather than whether the current run created it, clearing `build/` and `vectors/` remains recommended before recorded runs.

## Target names

| Pattern | Meaning | Example |
|---|---|---|
| `test-all` | the 23 standardized / standard-pending variants + 2 official Falcon round-3 replays (25 test blocks) | `make test-all` |
| `test-<aggregate>` | a group of families | `test-onramp-ds`, `test-stateful-ds`, `test-ascon`, `test-fndsa-exp`, `test-falcon-fxp` |
| `test-<family>` | all variants of one family | `test-mlkem`, `test-mldsa`, `test-slhdsa`, `test-hqc`, `test-falcon` |
| `test-<variant>` | one parameter set | `test-ml-kem-512`, `test-ML-DSA-44`, `test-SLH-DSA-SHA2-128s`, `test-HQC2025_1` |
| `gen-…` | generate only (same names) | `gen-mlkem`, `gen-all` |
| `static-test-…` | static test (same names) | `static-test-ml-kem-512`, `static-test-all` |

The exact variant names of each family are listed in the category READMEs under [`../algorithms/`](../algorithms/README.md); `make help` prints a summary.

## Recipes

### Check that everything standardized still passes

```bash
make clean clean-rsp && make test-all KATNUM=5   # quick smoke run (5 vectors per block)
make clean clean-rsp && make test-all            # default 100 vectors per block (25 blocks, 2,500 vectors)
```

### One algorithm

```bash
make test-mlkem KATNUM=10          # a family
make test-ml-kem-512               # one variant
make test-ML-DSA-44 DEBUG=1        # print inputs / outputs on failure
make test-hawk-256 RUN_KEYGEN=0    # skip a phase (uses the keys stored in the .rsp)
```

`KATNUM` must be the same for generation and test, and changing it requires `make clean clean-rsp` or isolated `BUILD` and `RSPDIR` directories. All flags: [`makefile-flags.md`](makefile-flags.md).

### Families outside `test-all`

```bash
make test-onramp-ds                # 232 on-ramp variants (long at default KATNUM=100)
make test-onramp-ds KATNUM=10      # reduced-count sample (label as sample, not default coverage)
make test-faest-decoupled          # 12 decoupled-API FAEST cases (dynamic only; no static target)
make test-stateful-ds              # XMSS, LMS, HSS (3 default variants)
make test-ascon                    # ASCON v1.2 (7 variants, not PQC)
make test-fndsa-exp                # experimental FN-DSA (2 variants)
make test-falcon-fxp               # experimental fixed-point Falcon (2 variants; FXP_FPR_MODE=2 default, or 0)
make test-falcon-fxp-512 KATNUM=10 RUN_KEYGEN=0   # one variant, 10 vectors, keygen skipped
make test-slhdsa-haraka            # legacy SPHINCS+ with Haraka (6 variants)
make test-slhdsa-haraka-aes CFLAGS="-O2 -std=c11 -march=rv64gc_zkne" # on a RISC-V host; from an emulating x86_64 host, see ../tools/README.md (MAKEFLAGS='ARCH=riscv64 ...')
```

Stateful parameter sweeps cover 137 parameter sets across six targets at default `CHECK_KATNUM=1`: `test-xmss-check` (49), `test-xmss-check-slow` (28), `test-lms-check` (8), `test-lms-check-slow` (12), `test-hss-check` (16), and `test-hss-check-slow` (24). The `-check-slow` targets cover tree heights 15–25 with no resume or per-variant selector, so they may not finish in a single bounded session (observed under 6-way host contention: height-15 sets ranged from 35–56 s at W1 to 8.4–12.9 min at W8 for LMS/HSS and 4.9–18.2 min for XMSS; height-20 sets ran 20–40 min for LMS/HSS W1–W4, 2.3 h for `LMS_H20_W8`, and 85 min for `XMSS-SHA2_20_192`; scaling is ~32× per +5 heights, so height-25 sets require ~10–23 h or more each). See [`../algorithms/signatures/stateful/README.md`](../algorithms/signatures/stateful/README.md).

### Static (no file I/O) tests

```bash
make static-test-ml-kem-512                       # generate one folder into vectors/static/ml-kem-512/
make static-test-all STATIC_KATNUM=5              # all 23 standardized variants, 5 vectors each
make static-test-ml-kem-512 PROFILING=cva6        # with RISC-V cycle counters (cva6, xheep, cw305)

# compile and run a generated static folder on the host
(cd vectors/static/ml-kem-512 && cc -O2 -std=c11 -I. *.c -o test && ./test)

# batch runner (requires GNU Bash >= 4.0)
tools/run_all_static_kat.sh                        # generate + compile + run + summary (23 standardized variants)
tools/run_all_static_kat.sh --benchmark-all        # 52 entries covering 50 distinct variants of 281 (2 SLH-DSA aliases repeat; sampling mode)
tools/run_all_static_kat.sh --targets all --benchmark-all --kat-num 3
```

Some SNOVA level-5 static tests need more than the default 8 MiB stack. By default, 65,536 KiB is requested by the batch runner. If a lower hard limit is imposed by the host, the request is clamped and both sizes are logged. A 65,532 KiB limit was observed on the macOS test host. Under stock macOS Bash 3.2, updated revisions of `tools/run_all_static_kat.sh` refuse to start with exit status `1`, so the clamp is reachable only with GNU Bash 4+; otherwise run `make static-test-<variant>` and execute with `ulimit -s 65532`.

### Benchmark, tables and figures

```bash
make bench-fips                    # Linux / GNU-ld host benchmark, idle machine; writes bench/results_fips_<date>/
make results-update                # rebuild results/*.csv, the tables in results/README.md and docs/figures/
python3 -I tools/check_links.py    # verify Markdown links and heading anchors
```

### Clean up

```bash
make clean            # build/
make clean-rsp        # vectors/rsp/
make clean-static     # vectors/static/
make distclean        # all three
```

## Where outputs go

| Path | Content | Tracked in git |
|---|---|---|
| `build/` | compiled generator and test binaries (or override with `BUILD=...`) | no |
| `vectors/rsp/` | generated `.rsp` KAT files (or override with `RSPDIR=...` alongside `BUILD=...`) | no |
| `vectors/static/` | generated static tests (or override with `STATICDIR=...`) | no |
| `bench/` | raw benchmark runs | no |
| `results/`, `docs/figures/` | curated tables, CSVs and figures | yes |

For exact expected counts across all targets, see [`test.md`](test.md); for validation records and provenance notes, see [`../results/validation.md`](../results/validation.md).
