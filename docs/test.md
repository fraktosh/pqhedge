# <picture><source media="(prefers-color-scheme: dark)" srcset="images/pqhedge-icon.svg"><img src="images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> Test commands — all algorithms

All commands are run from the repository root (the directory containing the top-level `Makefile`). Requirements, first-run walkthrough, and troubleshooting are documented in [`running.md`](running.md).

## First run

```bash
make test-ml-kem-512
```

The programs are compiled under `build/` and 100 vectors are saved in `vectors/rsp/kem/ML-KEM/ml-kem-512.rsp`. Key generation, encapsulation, and decapsulation are checked. A passing run is reported as `100 vectors, 0 failures` with exit status `0`.

## Repeatable vector counts

Each generator binary under `build/` compiles in `KATNUM`, `MLEN`, and `RSP_PATH`. When changing `KATNUM` (for example from a quick `KATNUM=5` sample to the default `KATNUM=100`), either run `make clean clean-rsp` first or pass **both** isolated output directories:

```bash
test_dir=$(mktemp -d)
make BUILD="$test_dir/build" RSPDIR="$test_dir/rsp" KATNUM=10 test-ml-kem-512
```

Passing `RSPDIR` alone does not redirect output because the old path remains baked into the compiled generator. Dynamic tests at reduced `KATNUM` values are quick smoke samples and are kept distinct from default `KATNUM=100` runs.

## Dynamic (C11 compiler, `.rsp`-based)

Default `KATNUM=100`, `CHECK_KATNUM=1` (stateful sweeps). Repeatability is checked by replaying generated `.rsp` files. The published Falcon round-3 `.rsp` files are replayed by the two official Falcon targets.

```bash
# aggregate targets (default KATNUM=100 unless overridden)
make test-all                       # 25 blocks: 23 standardized/pending variants + 2 official Falcon replays (2,500 vectors)
make test-onramp-ds                 # 232 on-ramp candidate variants across 18 families (very long at default 100)
make test-faest-decoupled           # 12 decoupled-API FAEST cases (dynamic only; no static target)
make test-stateful-ds               # 3 default stateful variants: XMSS, LMS, HSS
make test-ascon                     # 7 ASCON v1.2 variants (AEAD 3 + hash/XOF 4; not PQC)

# quick smoke sample (explicit reduced count)
make clean clean-rsp && make test-all KATNUM=5

# experimental and legacy targets (outside test-all)
make test-fndsa-exp                 # 2 experimental FN-DSA variants (c-fn-dsa)
make test-falcon-fxp                # 2 experimental fixed-point Falcon variants (FXP_FPR_MODE=2 default, or 0)
make test-slhdsa-haraka             # 6 legacy SPHINCS+ Haraka variants
make test-slhdsa-haraka-aes CFLAGS="-O2 -std=c11 -march=rv64gc_zkne" # 6 legacy variants on RISC-V

# stateful parameter sweeps (137 parameter sets total, default CHECK_KATNUM=1)
make test-xmss-check                # 49 fast XMSS sets
make test-xmss-check-slow           # 28 slow XMSS sets
make test-lms-check                 # 8 fast LMS sets
make test-lms-check-slow            # 12 slow LMS sets
make test-hss-check                 # 16 fast HSS sets
make test-hss-check-slow            # 24 slow HSS sets

# per family
make test-falcon test-mldsa test-slhdsa test-slhdsa-sha2 test-slhdsa-shake test-mlkem test-hqc
make test-cross test-hawk test-less test-faest test-uov test-mayo test-qruov test-snova test-sdith test-sqisign test-mqom
make test-mayo-r3 test-uov-r3 test-snova-r3 test-qruov-r3 test-sdith-r3 test-sqisign-r3 test-faest-r3
make test-xmss test-lms test-hss
make test-ascon-aead test-ascon-hash

# per variant, e.g.
make test-ml-kem-512 test-ML-DSA-44 test-falcon-512 test-hawk-256 test-FAEST_128F
```

## Static (no file I/O, standalone C11)

Static targets embed the vectors as C arrays inside `vectors/static/<variant>/` (`main.c`, `test_vectors_*.h`, and copied algorithm sources) so the compiled program needs no filesystem access. Default `STATIC_KATNUM=1`. Details: [`static-tests.md`](static-tests.md).

```bash
make static-test-all STATIC_KATNUM=5              # 23 standardized/pending variants
make static-test-onramp-ds STATIC_KATNUM=5        # 232 on-ramp candidate variants (18 families)
make static-test-stateful-ds STATIC_KATNUM=5      # 3 default stateful variants (XMSS, LMS, HSS)
make static-test-ascon STATIC_KATNUM=5            # 7 ASCON v1.2 variants

# outside the four aggregates above (281 registry variants total)
make static-test-fndsa-exp                        # 2 variants
make static-test-falcon-fxp                       # 2 variants (compile with -I. -D_GNU_SOURCE ntrugen/src/*.c)
make static-test-slhdsa-haraka                    # 6 variants
make static-test-slhdsa-haraka-aes                # 6 variants (RISC-V only)

# per family / per variant, same naming as above with static-test- prefix
make static-test-mlkem static-test-hawk static-test-FAEST_128F

# batch runner -- generates, compiles, runs and prints one summary (requires GNU Bash >= 4.0)
tools/run_all_static_kat.sh                       # 23 standardized variants only (default)
tools/run_all_static_kat.sh --benchmark-all       # 52 entries covering 50 distinct variants of 281 (2 SLH-DSA aliases repeat; sampling mode)
tools/run_all_static_kat.sh --targets all --benchmark-all --kat-num 3
```

`test-faest-decoupled` (12 cases) and the 137 stateful sweep parameter sets do not have static targets. The batch runner's `--benchmark-all` mode selects 52 entries covering 50 distinct variants (the two SLH-DSA alias families repeat `SLH-DSA-SHA2-128s` and `SLH-DSA-SHAKE-128s`) rather than all 281 registered variants.

## Outputs and cleanup

| Path | Content |
|---|---|
| `build/` | Compiled dynamic generator and runner binaries |
| `vectors/rsp/` | Generated `.rsp` files |
| `vectors/static/` | Generated standalone static test folders |

Clean generated files with `make clean` (`build/`), `make clean-rsp` (`vectors/rsp/`), `make clean-static` (`vectors/static/`), or `make distclean` (all three).
