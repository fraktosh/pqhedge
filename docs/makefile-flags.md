# <picture><source media="(prefers-color-scheme: dark)" srcset="images/pqhedge-icon.svg"><img src="images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> Makefile flags and targets

All flags can be set on the command line and override the defaults. `make help` prints a target summary; the category READMEs under
[`../algorithms/`](../algorithms/README.md) list every per-family and per-variant target name.

| Flag | Default | Description |
|------|---------|-------------|
| `KATNUM` | `100` | Number of KAT vectors to generate / test (dynamic tests) |
| `CHECK_KATNUM` | `1` | Vectors per variant for XMSS / LMS / HSS `-check` / `-check-slow` sweeps |
| `RUN_KEYGEN` | `1` | Test key generation |
| `RUN_SIGN` / `RUN_VERIFY` | `1` | Test signing / verification (signatures only) |
| `RUN_ENCAPS` / `RUN_DECAPS` | `1` | Test encapsulation / decapsulation (KEM), and ASCON's encrypt / decrypt |
| `DEBUG` | `0` | Print hex of inputs / outputs on failure |
| `MLEN` | `33` | Message length (bytes) used during generation |
| `CC` / `CFLAGS` | Make's default `cc` / `-O2 -std=c11 …` | Compiler and flags. A specific compiler can be selected with `CC=gcc` or `CC=clang`. |
| `BUILD` | `build` | Directory for compiled generator and runner binaries |
| `RSPDIR` | `vectors/rsp` | Directory for generated `.rsp` vector files (must be overridden together with `BUILD`) |
| `FXP_FPR_MODE` | `2` | Fixed-point Falcon arithmetic mode: `2` fixed-point (default) or `0` native double |
| `STATIC_KATNUM` | `1` | Vectors baked into a static test (see [`static-tests.md`](static-tests.md)) |
| `STATICDIR` | `vectors/static` | Output directory of static tests |
| `PROFILING` | `none` | Cycle-counter profile baked into a static test (see [`static-tests.md`](static-tests.md)) |
| `BENCH_TIME`, `BENCH_OUT`, `BENCH_FIPS_OUT` | `3`, `bench/results`, `bench/results_fips_<date>` | seconds per operation and output directories of `make bench-l1` / `make bench-fips` |

```bash
# Run only 10 vectors, verbose output on failure
make test-CROSS_1_RSDP_b KATNUM=10 DEBUG=1

# Test sign+verify only, skip keygen (uses stored keys from the .rsp)
make test-hawk-256 RUN_KEYGEN=0 RUN_SIGN=1 RUN_VERIFY=1

# Cross-compile
make test-all CC=arm-linux-gnueabihf-gcc CFLAGS="-O2 -std=c11"

# Change vector count in an isolated pair of output directories
test_dir=$(mktemp -d)
make BUILD="$test_dir/build" RSPDIR="$test_dir/rsp" KATNUM=10 test-ml-kem-512
```

> `KATNUM`, `MLEN`, and `RSP_PATH` are compiled into each generator binary under `build/`, and the test binary stops after reading `KATNUM` entries from the `.rsp` file. When changing `KATNUM` (or `MLEN`), run `make clean clean-rsp` first or override **both** `BUILD` and `RSPDIR` together. Overriding `RSPDIR` alone is ignored by an already-compiled generator binary.
>
> For a quick first run, use `make test-ml-kem-512` (100 vectors, expected output `Total : 100 vectors, 0 failures`).

## Aggregate targets

| Target | Covers | In `test-all`? | Separate verification |
|---|---|---| --- |
| `test-all` / `gen-all` / `static-test-all` | the 23 standardized and standard-pending variants (ML-KEM 3, ML-DSA 3, SLH-DSA 12, Falcon 2, HQC 3); `test-all` also runs `test-falcon-512-official` and `test-falcon-1024-official` (the official Falcon round-3 KAT, 25 dynamic blocks / 2,500 vectors at default `KATNUM=100`) | — | — |
| `test-ds`, `test-kem` | signatures (`mldsa`, `slhdsa`, `falcon`) / KEMs (`mlkem`, `hqc`) of the above | part of it | — |
| `test-fndsa-exp` | experimental FN-DSA (2 variants) | no | **2/2 dynamic and static** |
| `test-falcon-fxp` (+ `gen-falcon-fxp`, `static-test-falcon-fxp`) | experimental fixed-point Falcon (2 variants); `FXP_FPR_MODE=2` fixed point (default) or `0` native double | no | **2/2 dynamic** in each of the fixed-point and native-double modes |
| `test-onramp-ds` (alias `test-additional-ds`, deprecated) | the on-ramp candidates (232 variants across 18 families) | no | **232/232 dynamic and static** (Apple Clang for static), with LESS_548_345 completed in a standalone dynamic run |
| `test-faest-decoupled` (+ `gen-faest-decoupled`) | decoupled-API FAEST signing cases (12 cases, dynamic only; no static target) | no | **12/12 dynamic** |
| `test-stateful-ds` | XMSS, LMS, HSS default variants (3 variants) | no | Three default variants passed the post-restructure smoke run |
| `test-ascon` | ASCON (7 variants: AEAD 3, hash/XOF 4; not PQC) | no | **7/7 dynamic and static** for Ascon v1.2 |
| `test-slhdsa-haraka`, `test-slhdsa-haraka-aes` | legacy SPHINCS+ with Haraka (6 variants each; Haraka-AES requires a RISC-V compiler and the `zkne` extension) | no | **6/6 dynamic and static** for ordinary Haraka, plus **6/6 in each mode** for Haraka-AES under RISC-V functional emulation |

Each has `gen-` and (where it exists) `static-test-` equivalents. The [stateful sweep snapshot](../results/validation.md#2026-12-29-snapshot-137137-mixed-revision-coverage) records **137/137 dynamic** parameter sets verified (106 portable, 31 accelerated). The six sweep targets use `CHECK_KATNUM=1` by default: `test-xmss-check` (49), `test-xmss-check-slow` (28), `test-lms-check` (8), `test-lms-check-slow` (12), `test-hss-check` (16), and `test-hss-check-slow` (24) (see [`../algorithms/signatures/stateful/README.md`](../algorithms/signatures/stateful/README.md)).
